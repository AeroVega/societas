// Sandbox and Chronicles: the resource editor (sim/play.h). Natural sources
// (forest, ore, salt, fishing grounds, wild kinds) change the land the people
// work; goods (Sandbox only) change what a village holds. Neither decides
// what people do next: they still have to find a bed, reach it, know how to
// work it and want what it gives, and trade carries what others ask for.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <unordered_set>

#include "societas/sim/play.h"
#include "society_internal.h"

namespace societas {

using namespace detail;
using namespace economy;

namespace {

std::string name_of(const Group &g) { return g.name.empty() ? g.place : g.name; }

double district_km(const SocietyWorld &world) {
    return 1.0746 * std::sqrt(4.0 * kPi / world.grid().cell_count()) * world.radius_km();
}

const char *mineral_sign(int k) {
    switch (k) {
        case kCopper: return "green-stained rock";
        case kIron: return "rust-red bands in the rock";
        case kGuano: return "white crusts on the cliffs";
        case kLead: return "blue-grey veins";
        case kSilver: return "bright veins";
        case kGold: return "flecks in the river gravel";
        case kCoal: return "a dark seam";
        case kSulfur: return "a yellow crust round the vents";
        case kTin: return "heavy dark grains in the stream gravel";
        case kObsidian: return "black glass along the lava flow";
        case kLodestone: return "heavy black stone that pulls on iron";
        default: return "a stain in the rock";
    }
}

std::string pct_words(double share) { return thousands(std::round(100.0 * share)) + "%"; }

std::string forest_words(double f) {
    if (f >= 0.75) return "deep forest (" + pct_words(f) + ")";
    if (f >= 0.45) return "woodland (" + pct_words(f) + ")";
    if (f >= 0.15) return "scattered trees (" + pct_words(f) + ")";
    return "almost bare (" + pct_words(f) + ")";
}

// A good's word for an amount: "41 timber, half a year of what they use".
std::string stock_words(const Group &g, int k) {
    const double held = g.econ.stock[static_cast<size_t>(k)];
    std::string t = counted(std::round(held), is_food(k) ? "person-year" : "unit");
    const double use = std::max(0.0, g.econ.last->used[static_cast<size_t>(k)]);
    if (held >= 0.5 && use > 0.5) t += ", " + duration_words(held / use) + " of what they use";
    return t;
}

// The groups whose land the cells are part of, the largest first.
std::vector<const Group *> local_groups(const Society &s, const SocietyWorld &world, const std::vector<int32_t> &cells) {
    std::vector<const Group *> out = groups_at(s, world, cells);
    std::sort(out.begin(), out.end(), [](const Group *a, const Group *b) { return a->population > b->population; });
    return out;
}

std::string share_words(double factor) {
    if (factor <= 0.05) return "none";
    if (factor < 0.75) return "poor (" + pct_words(factor) + ")";
    if (factor <= 1.25) return "ordinary";
    return "rich (" + pct_words(factor) + ")";
}

// What a district's land gives by fields, floodplain and pasture, and by gathering on the land.
double farmed(const LandYield &y) { return y.fields + y.floodplain + y.herd; }
double gathered(const LandYield &y) { return std::max(0.0, y.forage - y.forage_water); }

double base_cost(ResourceKind k) {
    switch (k) {
        case ResourceKind::Forest: return resources::kForestCost;
        case ResourceKind::Deposit: return resources::kDepositCost;
        case ResourceKind::Salt: return resources::kSaltCost;
        case ResourceKind::Fish: return resources::kFishCost;
        case ResourceKind::Wild: return resources::kWildCost;
        case ResourceKind::Soil: return resources::kSoilCost;
        case ResourceKind::Game: return resources::kGameCost;
        default: return 0.0;
    }
}

// One edit on top of what the edits before it made of a district.
void add_edit(SourceEdit &x, ResourceKind kind, int32_t good, bool add, double amount) {
    switch (kind) {
        case ResourceKind::Forest: x.forest = static_cast<float>(std::clamp(x.forest + amount, -1.0, 1.0)); break;
        case ResourceKind::Fish: x.fish = static_cast<float>(std::clamp(x.fish + amount, -1.0, resources::kMaxFish - 1.0)); break;
        case ResourceKind::Deposit: x.mineral = static_cast<int8_t>(add ? good : -2); break;
        case ResourceKind::Salt: x.salt = static_cast<int8_t>(add ? 1 : -1); break;
        case ResourceKind::Soil:
            x.soil = static_cast<float>(std::clamp(x.soil + amount, resources::kMinSoil, resources::kMaxSoil));
            break;
        case ResourceKind::Game:
            x.game = static_cast<float>(std::clamp(x.game + amount, resources::kMinGame, resources::kMaxGame));
            break;
        default: break;
    }
}

// The food a village on the plan's land can expect, as the land is and as the edit would make it.
void look_ahead(const Society &s, SocietyWorld &world, ResourcePlan &p, const Group *g) {
    if (p.kind != ResourceKind::Fish && p.kind != ResourceKind::Soil && p.kind != ResourceKind::Game) return;
    if (!g || g->merged || !(g->population > 0.0)) return;
    const FoodOutlook now = food_outlook(s, world, *g);
    std::vector<std::pair<int32_t, SourceEdit>> trial = world.sources();
    for (const int32_t c : p.cells) {
        const auto it = std::lower_bound(trial.begin(), trial.end(), c, [](const auto &e, int32_t cell) { return e.first < cell; });
        const auto at = it != trial.end() && it->first == c ? it : trial.insert(it, {c, SourceEdit{}});
        add_edit(at->second, p.kind, p.good, p.add, p.amount);
    }
    std::vector<std::pair<int32_t, SourceEdit>> kept = world.swap_sources(std::move(trial), p.cells);
    const FoodOutlook then = food_outlook(s, world, *g);
    world.swap_sources(std::move(kept), p.cells);

    p.has_food = true;
    p.food_group = g->id;
    p.food_before = now.food_year;
    p.food_after = then.food_year;
    p.feeds_before = now.feeds;
    p.feeds_after = then.feeds;
    p.when = food_when(s, *g);
    const double change = then.food_year - now.food_year;
    const bool more = then.feeds > 1.01 * now.feeds, less = then.feeds < 0.99 * now.feeds;
    p.hands = p.add && more && change < modes::kWeatherGain;
    p.forecast = sentence(name_of(*g)) + " can expect enough food in the year ahead to last " + months_text(now.food_year);
    if (std::fabs(change) >= 0.01) p.forecast += "; with this, " + months_text(then.food_year) + ", " + p.when + ".";
    else p.forecast += ". This would hardly change it.";
    const std::string land = "The land could feed about " + thousands(std::round(now.feeds)) + " people now and " +
                             thousands(std::round(then.feeds)) + " after";
    if (p.hands) p.forecast += " They already bring in about all their hands can. " + land + ", so it counts as they grow in number.";
    else if (more || less) p.forecast += " " + land + ".";
    else if (std::fabs(change) < 0.01) p.forecast += " Little of their food comes from this.";
}

// The edits' sum at a cell for one kind (what the world reads now).
const SourceEdit *edit_at(const SocietyWorld &world, int cell) { return world.source(cell); }

}  // namespace

SaltReading read_salt(const Society &s, SocietyWorld &world, int32_t group) {
    SaltReading reading;
    const Group *g = s.group(group);
    if (!world.ready() || !g || !(g->population > 0.0)) return reading;
    reading.valid = true;
    reading.here = world.land(g->cell).salt;
    reading.basin = salt_basin(world, g->cell) > 0.0;
    reading.source = salt_source(world, g->cell);
    reading.regional = g->merged;
    constexpr int k = economy::kSalt;
    const auto &e = g->econ;
    reading.buys = ((e.buys >> k) & 1u) != 0;
    reading.stock = e.stock[k];
    reading.need_met = e.salt_met;
    reading.made = e.flow->season_made[k];
    reading.used = e.flow->season_used[k];
    reading.received = e.flow->season_land_in[k] + e.flow->season_sea_in[k] + e.flow->season_river_in[k];
    reading.sent = e.flow->season_land_out[k] + e.flow->season_sea_out[k] + e.flow->season_river_out[k];
    if (!reading.buys && !reading.regional) {
        const Route *closed = nullptr;
        for (const Route &r : s.routes) {
            if (r.to != group || r.good != k || r.total <= 0.0) continue;
            if (r.open) return reading;
            if (!r.closed_why.empty() && (!closed || r.closed_years > closed->closed_years)) closed = &r;
        }
        if (closed) reading.closed_why = closed->closed_why;
    }
    return reading;
}

std::vector<std::pair<int32_t, SourceEdit>> source_edits(const Society &s) {
    std::map<int32_t, SourceEdit> by;
    for (const ResourceEdit &e : s.play.edits) {
        if (!natural_source(e.kind) || e.kind == ResourceKind::Wild) continue;
        for (const int32_t c : e.cells) {
            add_edit(by[c], e.kind, e.good, e.add, e.amount);
        }
    }
    return {by.begin(), by.end()};
}

void apply_wild_edits(const Society &s, SocietyWorld &world, std::vector<living::Bits> &wild) {
    for (const ResourceEdit &e : s.play.edits) {
        if (e.kind != ResourceKind::Wild) continue;
        for (const int32_t c : e.cells) {
            if (c < 0 || static_cast<size_t>(c) >= wild.size()) continue;
            if (!e.add) wild[static_cast<size_t>(c)] &= static_cast<living::Bits>(~living::bit(e.good));
            else if (living::fit_at(world, e.good, c) >= living::kWildFit) wild[static_cast<size_t>(c)] |= living::bit(e.good);
        }
    }
}

ResourcePlan plan_resource(const Society &s, SocietyWorld &world, ResourceKind kind, int32_t good, bool add, const Vec3 &where,
                           int rings, double amount, int32_t group_id, double now) {
    ResourcePlan p;
    p.kind = kind;
    p.good = good;
    p.add = add;
    if (!world.ready() || !(length(where) > 1e-9)) {
        p.reason = "The world is not ready.";
        return p;
    }
    const ModeRules rules = s.rules();
    const HexGrid &grid = world.grid();
    p.center = normalize(where);
    p.cell = grid.cell_at(p.center);
    p.rings = rules.broad_land ? std::clamp(rings, 0, resources::kMaxRings) : 0;
    if (const std::string far = out_of_reach(s, world, PlayerTool::Resources, p.center); !far.empty()) {
        p.reason = far;
        return p;
    }
    const LandYield &y0 = world.land(p.cell);
    const std::string here = world.place_of(p.cell);
    // The cells it reaches. Salt taken away takes the shore round it too (a
    // coast's salt comes from every cell beside the sea).
    const int reach = kind == ResourceKind::Salt && !add ? std::max(1, p.rings) : p.rings;
    if (kind == ResourceKind::Wild) {
        const int r = static_cast<int>(std::ceil(resources::kWildRadiusKm / district_km(world))) + p.rings;
        for (const int32_t c : world.rings(p.cell, r))
            if (world.distance_km(p.cell, c) <= resources::kWildRadiusKm + p.rings * district_km(world) && world.land(c).land)
                p.cells.push_back(c);
    } else if (kind != ResourceKind::Stock) {
        for (const int32_t c : world.rings(p.cell, reach))
            if (world.land(c).land) p.cells.push_back(c);
    }
    auto local = local_groups(s, world, kind == ResourceKind::Stock ? std::vector<int32_t>{p.cell} : p.cells);
    p.group = local.empty() ? -1 : local.front()->id;
    const int k = resource_good(kind, good);

    auto refuse = [&](std::string why) {
        p.reason = std::move(why);
        p.cells.clear();
        return p;
    };

    switch (kind) {
        case ResourceKind::Forest: {
            if (!y0.land || !y0.settle) return refuse("Point at dry land: forest grows on land, not on lakes or ice.");
            p.amount = add ? resources::kForestStep : -1.0;  // planting thickens the cover a step; clearing takes it all
            const double after = std::clamp(y0.forest + p.amount, 0.0, 1.0);
            if (add && y0.forest >= 0.98) return refuse("This land is already deep forest.");
            if (!add && y0.forest <= 0.03) return refuse("There is no forest here to clear.");
            p.name = std::string(add ? "Plant forest at " : "Clear the forest at ") + here;
            p.before = forest_words(y0.forest);
            p.after = forest_words(after);
            const double rate0 = kTimberBase + kTimberForest * y0.forest, rate1 = kTimberBase + kTimberForest * after;
            p.summary = std::string(add ? "Trees take the land: " : "The trees go: ") + "a hand here cuts " + thousands(std::round(rate0)) +
                        " timber a year now, " + thousands(std::round(rate1)) + " after. Timber builds their granaries and houses, "
                        "and boats where there is fibre too. What they cut, and whom they sell it to, is theirs.";
            break;
        }
        case ResourceKind::Deposit: {
            if (!is_mineral(good)) return refuse("Choose a mineral: copper, iron, guano, lead, silver, gold, coal, sulfur, tin, obsidian or lodestone.");
            if (!y0.land) return refuse("Point at land: a bed of ore lies under the ground.");
            const SocietyWorld::Outcrop rock = world.outcrop(p.cell);
            if (add && rock.good == good) return refuse(std::string("A workable bed of ") + good_name(good) + " already lies here.");
            if (!add && rock.good < kCopper) return refuse("No workable ore lies under this ground.");
            if (!add) p.good = rock.good;
            p.name = add ? std::string("Lay ") + good_name(good) + " under " + here
                         : std::string("Take away the ") + good_name(rock.good) + " under " + here;
            p.before = rock.good >= kCopper ? std::string("a workable bed of ") + good_name(rock.good) : "no workable ore";
            p.after = add ? std::string("a bed of ") + good_name(good) + " close under the surface, " + mineral_sign(good) + " showing"
                          : "no workable ore";
            p.summary = add ? std::string("It is not a mine. People must find it (those who dig and those who trade look harder), "
                                          "have a use for it or a buyer, and the skill to work it.")
                            : std::string("Whoever works it now loses it: they keep what they have dug, and must buy more or do without.");
            break;
        }
        case ResourceKind::Salt: {
            if (!y0.land) return refuse("Point at land.");
            bool any = false;
            for (const int32_t c : p.cells) any = any || world.land(c).salt;
            if (add && y0.salt) return refuse("Salt is already at hand here.");
            if (!add && !any) return refuse("There is no salt source here.");
            p.name = std::string(add ? "Open a salt pan at " : "Remove the salt source at ") + here;
            p.before = any ? "a source of salt" : "no salt";
            p.after = add ? "a source of salt" : "no salt";
            p.summary = add ? "This adds a source to the district. Making salt takes time and work."
                            : "This removes the source. Any salt already held stays in store.";
            for (const Group *g : local) {
                const bool touches_home = std::find(p.cells.begin(), p.cells.end(), g->cell) != p.cells.end();
                const HexGrid &grid = world.grid();
                bool touches = touches_home;
                for (int e = grid.neighbor_begin(g->cell); !touches && e < grid.neighbor_end(g->cell); ++e)
                    touches = std::find(p.cells.begin(), p.cells.end(), grid.neighbor(e)) != p.cells.end();
                if (!touches || !(g->population > 0.0)) continue;
                const bool basin = salt_basin(world, g->cell) > 0.0;
                p.salt_access.push_back({g->id, name_of(*g),
                    basin || salt_source(world, g->cell) >= 0,
                    basin || salt_source(world, g->cell, p.cells, add) >= 0});
            }
            // Give changed access priority in the short list, even where many communities share these districts.
            std::stable_partition(p.salt_access.begin(), p.salt_access.end(), [](const auto &a) { return a.before != a.after; });
            if (p.salt_access.size() > 6) p.salt_access.resize(6);
            break;
        }
        case ResourceKind::Fish: {
            if (!(y0.forage_water > 0.0)) return refuse("Point at a river bank, a lake shore or a coast: fish need water.");
            const SourceEdit *ed = edit_at(world, p.cell);
            const double now_f = std::clamp(1.0 + (ed ? ed->fish : 0.0), 0.0, resources::kMaxFish);
            p.amount = add ? resources::kFishStep : -resources::kFishStep;
            const double next = std::clamp(now_f + p.amount, 0.0, resources::kMaxFish);
            if (add && now_f >= resources::kMaxFish - 1e-6) return refuse("These waters are already as rich as they can be.");
            if (!add && now_f <= 1e-6) return refuse("The fish are already gone from these waters.");
            p.name = std::string(add ? "Bring fish to the waters of " : "Empty the waters of ") + here;
            p.before = now_f <= 0.0 ? "no fish" : now_f < 1.5 ? "ordinary fishing" : "rich fishing (" + pct_words(now_f) + ")";
            p.after = next <= 0.0 ? "no fish" : next < 1.5 ? "ordinary fishing" : "rich fishing (" + pct_words(next) + ")";
            p.summary = add ? "Fishers here catch more; a catch they can dry or salt can be traded."
                            : "The shoals leave. Fishers here must farm, herd, gather or move.";
            break;
        }
        case ResourceKind::Wild: {
            if (good < 0 || good >= living::kWildKinds) return refuse("Choose a wild kind.");
            if (!y0.land) return refuse("Point at land.");
            const bool wild_here = (living::wild_at(s, p.cell) & living::bit(good)) != 0;
            const living::Kind &kd = living::kind(good);
            if (add && wild_here) return refuse(std::string("The wild ") + kd.name + " already grows here.");
            if (!add && !wild_here) return refuse(std::string("The wild ") + kd.name + " does not grow here.");
            if (add && living::fit_at(world, good, p.cell) < living::kWildFit)
                return refuse(std::string("The wild ") + kd.name + " would not live here: the land is too " +
                              (y0.temp_c < kd.temp_lo1 ? "cold" : y0.temp_c > kd.temp_hi1 ? "hot" : y0.rain_mm < kd.rain_lo1 ? "dry" : "wet") + ".");
            int fits = 0;
            for (const int32_t c : p.cells) fits += add ? living::fit_at(world, good, c) >= living::kWildFit : 1;
            p.name = std::string(add ? "Bring the wild " : "Take the wild ") + kd.name + (add ? " to " : " from ") + here;
            p.before = wild_here ? std::string("the wild ") + kd.name + " grows here" : std::string("no wild ") + kd.name;
            p.after = add ? std::string("the wild ") + kd.name + " in " + counted(fits, "district") + " round it"
                          : std::string("no wild ") + kd.name + " within " + thousands(std::round(resources::kWildRadiusKm)) + " km";
            p.summary = add ? std::string("It grows wild: ") + kd.wild + ". Whether anyone tames it is theirs."
                            : rules.edit_stocks ? "The wild stands go. Whatever people already sow or keep of it stays theirs: "
                                                  "take that under Kept."
                                                : "The wild stands go. Whatever people already sow or keep of it stays theirs.";
            break;
        }
        case ResourceKind::Soil:
        case ResourceKind::Game: {
            const bool soil = kind == ResourceKind::Soil;
            if (!y0.land || !y0.settle) return refuse("Point at dry land.");
            const SourceEdit *ed = edit_at(world, p.cell);
            const double now_x = ed ? (soil ? ed->soil : ed->game) : 0.0;
            const double lo = soil ? resources::kMinSoil : resources::kMinGame, hi = soil ? resources::kMaxSoil : resources::kMaxGame;
            p.amount = add ? (soil ? resources::kSoilStep : resources::kGameStep) : -(soil ? resources::kSoilStep : resources::kGameStep);
            const double next = std::clamp(now_x + p.amount, lo, hi);
            if (add && now_x >= hi - 1e-6) return refuse(soil ? "This soil is already as rich as it can be." : "Game is already as plentiful here as it can be.");
            if (!add && now_x <= lo + 1e-6) return refuse(soil ? "This soil is already worn out." : "The game is already gone from here.");
            const double base = soil ? farmed(y0) / std::max(0.1, 1.0 + now_x) : gathered(y0) / std::max(0.1, 1.0 + now_x);
            p.name = soil ? std::string(add ? "Enrich the soil of " : "Wear out the soil of ") + here
                          : std::string(add ? "Bring game to " : "Take the game from ") + here;
            p.before = share_words(1.0 + now_x);
            p.after = share_words(1.0 + next);
            p.summary = soil ? "Fields, floodplain and pasture here feed about " + thousands(std::round(base * (1.0 + now_x))) +
                                   " people now, " + thousands(std::round(base * (1.0 + next))) + " after. " +
                                   (add ? "Who farms it, and what they do with more, is theirs."
                                        : "They may farm harder, move, buy food or go hungry.")
                             : "Gathering on this land (game and wild plants, not the water's catch) feeds about " +
                                   thousands(std::round(base * (1.0 + now_x))) + " now, " + thousands(std::round(base * (1.0 + next))) +
                                   " after. " + (add ? "Foragers and lean-year gatherers find more." : "Foragers must move or find other food.");
            break;
        }
        case ResourceKind::Kept: {
            if (!rules.edit_stocks)
                return refuse("In Chronicles, what people sow and keep is theirs. Bring the wild kind near them instead, "
                              "and they may take it up.");
            if (good < 0 || good >= living::kKinds) return refuse("Choose a crop or a herd.");
            const living::Kind &kd = living::kind(good);
            // The villages it would change: those that don't keep it and could (added), or do (taken).
            std::vector<const Group *> changed;
            for (const Group *g : local) {
                const bool keeps = (g->tamed >> good) & 1u;
                if (add ? (!keeps && living::fit_for(world, g, good, g->cell) >= living::kUseFit) : keeps) changed.push_back(g);
            }
            if (changed.empty())
                return refuse(add ? std::string("No village here could keep the ") + kd.name + ": none near, or the land doesn't suit it."
                                  : std::string("No village here keeps the ") + kd.name + ".");
            local = changed;
            p.cells.clear();
            for (const Group *g : changed) p.cells.push_back(g->cell);
            p.group = changed.front()->id;
            p.name = std::string(add ? "Give the " : "Take the ") + kd.name + (add ? " to " : " from ") + name_of(*changed.front()) +
                     (changed.size() > 1 ? " and " + thousands(static_cast<double>(changed.size() - 1)) + " more" : "");
            p.before = add ? std::string("not kept") : std::string("kept by ") + thousands(static_cast<double>(changed.size()));
            p.after = add ? std::string("kept by ") + thousands(static_cast<double>(changed.size())) : std::string("not kept");
            p.summary = add ? std::string("They have it as if they had tamed it: ") + kd.wild +
                                  ". Whether they sow or herd it, and trade it on, is theirs."
                            : "Their fields or flocks of it are gone. A farming village falls back on what else it sows; "
                              "a herding one may starve or change its ways. Neighbours may bring it back in time.";
            break;
        }
        case ResourceKind::Stock: {
            if (!rules.edit_stocks)
                return refuse("In Chronicles, what a village holds changes only by its own work and trade. "
                              "Change the land instead: a forest, a bed of ore, the fish in its waters.");
            if (good < 0 || good >= kKinds) return refuse("Choose a good.");
            const Group *g = group_id >= 0 ? s.group(group_id) : (local.empty() ? nullptr : local.front());
            if (!g) return refuse("Point at a village: goods belong to the people who hold them.");
            p.group = g->id;
            p.cells = {g->cell};
            const double held = g->econ.stock[static_cast<size_t>(good)];
            double n = std::isfinite(amount) && amount > 0.0 ? amount : std::max(10.0, 0.5 * g->population * (is_food(good) ? 1.0 : std::max(0.1, need_of(good))));
            n = std::min(n, resources::kStockMax);
            if (!add) n = std::min(n, held);
            if (!add && n <= 1e-6) return refuse(sentence(name_of(*g)) + " holds no " + good_name(good) + ".");
            p.amount = add ? n : -n;
            p.name = std::string(add ? "Give " : "Take ") + thousands(std::round(n)) + " " + good_name(good) + (add ? " to " : " from ") + name_of(*g);
            p.before = stock_words(*g, good);
            p.after = counted(std::round(held + p.amount), is_food(good) ? "person-year" : "unit");
            p.summary = add ? "It is theirs: they eat it, use it, keep it or sell it as they would their own."
                            : "It is gone from their stores. They make it again, buy it, or go without.";
            break;
        }
    }

    // Who it touches: those who work the land here, and those who buy from them.
    for (const Group *g : local) {
        if (p.affected.size() >= 6) break;
        ResourcePlan::Affected a;
        a.group = g->id;
        a.place = name_of(*g);
        a.people = g->population;
        a.loses = !add;
        switch (kind) {
            case ResourceKind::Forest:
                a.how = add ? "more timber close at hand" : "less timber close at hand (" + pct_words(g->econ.timber_met) + " of their need met last year)";
                break;
            case ResourceKind::Deposit:
                a.maybe = add;
                a.how = add ? std::string("may find the ") + good_name(good) + (g->culture.stone.any() || g->culture.knows(culture::kCanals) ||
                                                                                    g->culture.knows(culture::kPlough)
                                                                                    ? " (they dig: likelier)" : " (they rarely dig: in time)")
                            : "loses the bed it could work";
                break;
            case ResourceKind::Salt:
                continue;  // production access and its possible knock-on effects are reported separately
            case ResourceKind::Fish:
                a.how = add ? "a richer catch" : "loses its fishing";
                break;
            case ResourceKind::Wild:
                a.maybe = add;
                a.how = add ? "could tame it, if it suits their way of life" : "loses the wild stands (what they hold stays)";
                break;
            case ResourceKind::Stock:
                a.how = add ? "holds more" : "holds less";
                break;
            case ResourceKind::Soil:
                a.how = add ? "richer fields and pasture" : "poorer fields and pasture";
                break;
            case ResourceKind::Game:
                a.how = add ? "more game to hunt and plants to gather" : "less to hunt and gather";
                break;
            case ResourceKind::Kept:
                a.how = add ? "keeps it now" : "loses its own (" + std::string(g->way == Way::Herding ? "they herd" : g->way == Way::Farming ? "they farm" : "they forage") + ")";
                break;
        }
        p.affected.push_back(std::move(a));
    }
    if (k >= 0) {
        // Those who buy it from them now.
        for (const Route &r : s.routes) {
            if (p.affected.size() >= 9) break;
            if (!r.open || r.good != k || r.arrived_last < 1.0) continue;
            if (kind == ResourceKind::Salt) {
                if (add || std::none_of(p.salt_access.begin(), p.salt_access.end(), [&](const auto &a) {
                        return a.group == r.from && a.before && !a.after;
                    })) continue;
            } else if (std::none_of(local.begin(), local.end(), [&](const Group *g) { return g->id == r.from; })) continue;
            const Group *to = s.group(r.to);
            if (!to || std::any_of(p.affected.begin(), p.affected.end(), [&](const auto &a) { return a.group == to->id; })) continue;
            ResourcePlan::Affected a;
            a.group = to->id;
            a.place = name_of(*to);
            a.people = to->population;
            a.loses = !add;
            a.maybe = add || kind == ResourceKind::Salt;
            a.how = std::string("buys ") + good_name(k) + " from " + (s.group(r.from) ? name_of(*s.group(r.from)) : "them") + " (" +
                    thousands(std::round(r.arrived_last)) + " a year)";
            p.affected.push_back(std::move(a));
        }
        // Taken away: their trade partners who make it well could sell it to them.
        if (!add && kind != ResourceKind::Salt && natural_source(kind) && !local.empty()) {
            const int32_t main = local.front()->id;
            for (const TradeLink &l : s.links) {
                if (p.affected.size() >= 10) break;
                if (l.a != main && l.b != main) continue;
                const Group *other = s.group(l.a == main ? l.b : l.a);
                if (!other || std::any_of(p.affected.begin(), p.affected.end(), [&](const auto &a) { return a.group == other->id; })) continue;
                const bool makes = k == kWild     ? false
                                   : k == kTimber ? world.land(other->cell).forest >= 0.45
                                   : k == kFish  ? world.land(other->cell).forage_water > 0.0
                                                 : other->econ.year->made[static_cast<size_t>(k)] + other->econ.last->made[static_cast<size_t>(k)] > 0.0;
                if (!makes) continue;
                ResourcePlan::Affected a;
                a.group = other->id;
                a.place = name_of(*other);
                a.people = other->population;
                a.maybe = true;
                a.how = std::string("could sell them ") + good_name(k) + " (a trade partner, " +
                        counted(std::round(l.land + l.river + l.sea), "day") + " away)";
                p.affected.push_back(std::move(a));
            }
        }
    }
    if (p.affected.empty() && kind != ResourceKind::Salt && natural_source(kind))
        p.summary += " No one works this land yet.";

    const int n_cells = std::max<int>(1, static_cast<int>(kind == ResourceKind::Wild ? 1 : p.cells.size()));
    p.cost = rules.pays ? base_cost(kind) * (kind == ResourceKind::Wild ? 1.0 + p.rings : static_cast<double>(n_cells)) : 0.0;
    p.affordable = s.can_pay(p.cost);
    p.valid = true;
    const Watch goal = goal_of(s, world, p, now);
    p.goal = goal.goal;
    p.caveat = goal.caveat;
    // The village asked about, where it works this land; else the one the edit touches most.
    const auto asked = std::find_if(local.begin(), local.end(), [&](const Group *g) { return g->id == group_id; });
    look_ahead(s, world, p, asked != local.end() ? *asked : s.group(p.group));
    return p;
}

std::string refuse_edit(const Society &s, const ResourcePlan &plan, const ResourceQuote &quote) {
    if (!plan.valid) return plan.reason.empty() ? "This can't be done here." : plan.reason;
    if (s.play.edits.size() >= modes::kMaxEdits) return "The land has been changed as many times as the game can keep.";
    if (quote.edits >= 0)
        for (size_t i = static_cast<size_t>(quote.edits); i < s.play.edits.size(); ++i) {
            const ResourceEdit &e = s.play.edits[i];
            if (e.cell == plan.cell && e.kind == plan.kind && e.good == plan.good && e.add == plan.add)
                return "This was already done. It was not done or paid for twice.";
        }
    if (quote.cost >= 0.0 && std::fabs(quote.cost - plan.cost) > 0.005)
        return "The price changed to " + mana_text(plan.cost) + " Mana since you looked. Nothing was spent.";
    if (!plan.affordable) return "It costs " + mana_text(plan.cost) + " Mana and you have " + mana_text(s.mana) + ". Nothing was spent.";
    return {};
}

std::string months_text(double years) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f", 12.0 * std::max(0.0, years));
    std::string text = buf;
    if (text.compare(text.size() - 2, 2, ".0") == 0) text.resize(text.size() - 2);
    return text + (text == "1" ? " month" : " months");
}

std::string edit_change(const Society &s, const ResourceEdit &edit) {
    for (auto it = s.record.rbegin(); it != s.record.rend(); ++it)
        if (it->id == edit.record) return it->text.substr(0, it->text.find(". "));  // "before → after. summary"
    return {};
}

bool edit_resource(Society &s, SocietyWorld &world, const ResourcePlan &plan, double now) {
    if (!plan.valid || !s.can_pay(plan.cost) || s.play.edits.size() >= modes::kMaxEdits) return false;
    const double paid = s.pay(plan.cost);
    ResourceEdit e;
    e.id = s.play.next_edit++;
    e.cell = plan.cell;
    e.kind = plan.kind;
    e.good = plan.good;
    e.add = plan.add;
    e.amount = plan.amount;
    e.rings = plan.rings;
    e.group = plan.group;
    e.years = now;
    e.cost = paid;
    e.cells = plan.cells;
    const Group *g = s.group(plan.group);
    e.place = g ? name_of(*g) : world.place_of(plan.cell);
    if (plan.kind == ResourceKind::Kept) {
        // Each village the plan named, as it stands now.
        int n = 0;
        for (Group &v : s.groups) {
            if (std::find(plan.cells.begin(), plan.cells.end(), v.cell) == plan.cells.end()) continue;
            const bool keeps = (v.tamed >> plan.good) & 1u;
            if (plan.add && !keeps && living::fit_for(world, &v, plan.good, v.cell) >= living::kUseFit) {
                v.tamed = static_cast<living::Bits>(v.tamed | living::bit(plan.good));
                ++n;
            } else if (!plan.add && keeps) {
                v.tamed = static_cast<living::Bits>(v.tamed & ~living::bit(plan.good));
                ++n;
            }
        }
        if (n == 0) return false;
    }
    if (plan.kind == ResourceKind::Stock) {
        Group *v = s.group(plan.group);
        if (!v) return false;
        const size_t k = static_cast<size_t>(plan.good);
        const double before = v->econ.stock[k];
        v->econ.stock[k] = std::max(0.0, before + plan.amount);
        const double moved = v->econ.stock[k] - before;
        v->econ.year.write().other[k] += moved;
        if (is_food(plan.good)) v->stores = std::max(0.0, v->stores + moved);
        v->econ.flow.write().imported_stock[k] = std::min(v->econ.flow->imported_stock[k], v->econ.stock[k]);
    }
    RecordEntry rec;
    rec.years = now;
    rec.kind = RecordKind::Intervention;
    rec.title = plan.name;
    rec.text = sentence(plan.before) + " → " + plan.after + ". " + plan.summary;
    rec.cause = "Your choice (" + paid_words(s, paid) + ").";
    rec.has_place = true;
    rec.place = plan.center;
    if (g) {
        rec.has_before = true;
        rec.before_people = g->population;
        rec.before_food_year = g->food_year;
        rec.before_harvest = g->harvest_outlook;
        rec.people = g->people;
    }
    if (plan.kind == ResourceKind::Salt) {
        rec.effect = "Nearby communities keep the same local access to salt.";
        if (plan.salt_access.empty()) rec.effect = "No community is close enough to work this source.";
        else if (const auto &first = plan.salt_access.front(); first.before != first.after)
            rec.effect = sentence(first.place) + (first.after ? " gains a local source of salt." : " loses local access to salt.");
    } else {
        std::string who;
        for (size_t i = 0; i < plan.affected.size() && i < 4; ++i)
            who += (i ? (i + 1 == std::min<size_t>(plan.affected.size(), 4) ? " and " : ", ") : "") + plan.affected[i].place;
        rec.effect = who.empty() ? "No one works this land yet." : "It touches " + who + ".";
    }
    rec.next = plan.kind == ResourceKind::Deposit && plan.add ? "Whether anyone finds it, and what they do with it, is theirs."
                                                              : "What they do about it is theirs.";
    e.record = s.add(rec).id;
    s.play.edits.push_back(std::move(e));
    (void)world;
    return true;
}

ResourceSite resource_site(const Society &s, SocietyWorld &world, const Vec3 &where, int rings, double now) {
    ResourceSite site;
    if (!world.ready() || !(length(where) > 1e-9)) {
        site.reason = "The world is not ready.";
        return site;
    }
    site.center = normalize(where);
    site.cell = world.grid().cell_at(site.center);
    site.place = world.place_of(site.cell);
    if (const std::string far = out_of_reach(s, world, PlayerTool::Resources, site.center); !far.empty()) {
        site.reason = far;
        return site;
    }
    const LandYield &y = world.land(site.cell);
    const auto local = local_groups(s, world, {site.cell});
    const Group *g = local.empty() ? nullptr : local.front();
    if (g) {
        site.group = g->id;
        site.group_name = name_of(*g);
    }
    auto row = [&](ResourceKind kind, int good, std::string label, std::string state, bool present, bool can_add = true) {
        ResourceRow r;
        r.kind = kind;
        r.good = good;
        r.label = std::move(label);
        r.state = std::move(state);
        r.present = present;
        if (can_add) r.add = plan_resource(s, world, kind, good, true, site.center, rings, 0.0, site.group, now);
        r.remove = plan_resource(s, world, kind, good, false, site.center, rings, 0.0, site.group, now);
        site.rows.push_back(std::move(r));
    };
    if (y.land) {
        row(ResourceKind::Forest, -1, "Forest", forest_words(y.forest), y.forest >= 0.15);
        const SocietyWorld::Outcrop rock = world.outcrop(site.cell);
        for (int k = 0; k < kKinds; ++k) {
            if (!is_mineral(k)) continue;
            const bool here = rock.good == k;
            std::string state = here ? "a workable bed" : rock.sign == k ? "a stain, but thin" : "none";
            if (here) {
                const bool found = std::any_of(s.finds.begin(), s.finds.end(), [&](const Society::Find &f) { return f.cell == site.cell && f.good == k; });
                state += found ? ", found and known" : ", not yet found";
            }
            row(ResourceKind::Deposit, k, sentence(good_name(k)), state, here);
        }
        row(ResourceKind::Salt, -1, "Salt", y.salt ? "a source of salt" : "none", y.salt);
        if (y.settle) {
            const SourceEdit *ed = world.source(site.cell);
            const double soil = 1.0 + (ed ? ed->soil : 0.0), game = 1.0 + (ed ? ed->game : 0.0);
            row(ResourceKind::Soil, -1, "Soil", share_words(soil) + ": feeds about " + thousands(std::round(farmed(y))) + " by fields and herds",
                farmed(y) > 0.5);
            row(ResourceKind::Game, -1, "Game", share_words(game) + ": feeds about " + thousands(std::round(gathered(y))) + " by gathering",
                gathered(y) > 0.5);
        }
    }
    if (y.forage_water > 0.0) {
        const SourceEdit *ed = world.source(site.cell);
        const double f = std::clamp(1.0 + (ed ? ed->fish : 0.0), 0.0, resources::kMaxFish);
        row(ResourceKind::Fish, -1, "Fish", f <= 0.0 ? "emptied" : f < 1.5 ? "ordinary" : "rich (" + pct_words(f) + ")", f > 0.0);
    }
    if (y.land) {
        const living::Bits wild = living::wild_at(s, site.cell);
        for (int k = 0; k < living::kWildKinds; ++k) {
            const bool here = (wild & living::bit(k)) != 0;
            const double fit = living::fit_at(world, k, site.cell);
            row(ResourceKind::Wild, k, std::string("Wild ") + living::kind(k).name,
                here ? "grows wild here" : fit >= living::kWildFit ? "could grow here" : "can't live here", here);
        }
    }
    if (g) {
        for (int k = 0; k < living::kKinds; ++k) {
            const bool keeps = (g->tamed >> k) & 1u;
            const double fit = living::fit_for(world, g, k, g->cell);
            row(ResourceKind::Kept, k, std::string("Kept ") + living::kind(k).name,
                keeps ? "kept here" : fit >= living::kUseFit ? "could be kept here" : "would not thrive here", keeps);
        }
        for (int k = 0; k < kKinds; ++k) {
            const double held = g->econ.stock[static_cast<size_t>(k)];
            row(ResourceKind::Stock, k, sentence(good_name(k)) + " held", stock_words(*g, k), held > 0.5);
        }
    }
    site.valid = true;
    return site;
}

// --- A route, from both ends ------------------------------------------------------------

namespace {
constexpr double kNearVoiceKm = 400.0;  // a voice of the same people this near can speak for an end with none of its own
}

RouteStory route_story(const Society &s, SocietyWorld &world, int32_t a, int32_t b, double now) {
    RouteStory st;
    const Group *ga = s.group(a), *gb = s.group(b);
    if (!ga || !gb || a == b || !world.ready()) return st;
    auto end_of = [&](const Group &g, RouteEnd &e) {
        e.group = g.id;
        e.place = name_of(g);
        e.people = g.population;
        e.level = g.rank >= static_cast<int>(SettlementLevel::Town) ? g.rank
                                                                   : static_cast<int>(settlement_level(g, world.land(g.cell), now));
        e.where = world.grid().center(g.cell);
    };
    end_of(*ga, st.a);
    end_of(*gb, st.b);
    st.title = st.a.place + " and " + st.b.place;
    const Route *biggest = nullptr;
    for (const Route &r : s.routes) {
        const bool ab = r.from == a && r.to == b, ba = r.from == b && r.to == a;
        if (!(ab || ba)) continue;
        if (r.cargo_sent >= 0.5 && (r.cargo_years > st.load.years || (r.cargo_years == st.load.years && r.cargo_arrived > st.load.arrived)))
            st.load = {r.id, r.from, r.to, r.good, r.cargo_years, r.cargo_sent, r.cargo_arrived, r.land, r.river, r.sea, r.hops};
        if (r.open) {
            if (r.arrived_last + r.arrived >= 1.0) st.status = RouteStory::Status::Active;
            else if (st.status != RouteStory::Status::Active) st.status = RouteStory::Status::Quiet;
        } else {
            if (st.status == RouteStory::Status::None) st.status = RouteStory::Status::Closed;
            if (r.closed_years > st.closed_years) {
                st.closed_years = r.closed_years;
                st.closed_why = r.closed_why;
            }
            continue;
        }
        if (!biggest || r.arrived_last > biggest->arrived_last) biggest = &r;
        const Group &giver = ab ? *ga : *gb, &taker = ab ? *gb : *ga;
        RouteEnd &give_end = ab ? st.a : st.b, &take_end = ab ? st.b : st.a;
        const size_t k = static_cast<size_t>(r.good);
        const std::string good = good_name(r.good);
        // The taker: how much of what they use this brings, and who else sells it to them.
        const double used = std::max(0.0, taker.econ.last->used[k]);
        double others = 0.0;
        int other_sellers = 0;
        for (const Route &o : s.routes)
            if (o.open && o.to == taker.id && o.good == r.good && o.id != r.id) {
                others += o.arrived_last;
                ++other_sellers;
            }
        std::string t = "Takes " + thousands(std::round(r.arrived_last)) + " " + good + " a year from " + name_of(giver);
        if (used > 0.5) t += ": " + pct_words(std::min(1.0, r.arrived_last / used)) + " of what they use";
        t += ".";
        if (other_sellers == 0)
            t += taker.econ.last->made[k] > 0.5 ? " They make some themselves; no one else sells it to them."
                                               : " No one else sells it to them: without it they go without.";
        else
            t += " " + thousands(other_sellers) + (other_sellers == 1 ? " other seller brings " : " other sellers bring ") +
                 thousands(std::round(others)) + " more.";
        take_end.lines.push_back(t);
        // The giver: what share of what they make leaves this way.
        const double made = std::max(0.0, giver.econ.last->made[k]);
        std::string g = "Sends " + thousands(std::round(r.sent_last)) + " " + good + " a year to " + name_of(taker);
        if (made > 0.5) g += ": " + pct_words(std::min(1.0, r.sent_last / made)) + " of what they make";
        g += ".";
        if (r.delivered < 0.97) g += " " + pct_words(1.0 - r.delivered) + " is lost on the way.";
        give_end.lines.push_back(g);
    }
    for (RouteEnd *e : {&st.a, &st.b})
        if (e->lines.empty()) e->lines.push_back("Nothing goes from here on this way now.");
    // The way: the link between them, or the biggest route's own.
    const std::vector<int32_t> *cells = nullptr;
    for (const TradeLink &l : s.links)
        if ((l.a == a && l.b == b) || (l.a == b && l.b == a)) {
            cells = &l.path;
            st.land_days = l.land;
            st.river_days = l.river;
            st.sea_days = l.sea;
            if (l.a == b && !l.path.empty()) {
                for (auto it = l.path.rbegin(); it != l.path.rend(); ++it) st.path.push_back(world.grid().center(*it));
                cells = nullptr;
            }
            break;
        }
    if (biggest) {
        st.route = biggest->id;
        st.from = biggest->from;
        st.to = biggest->to;
        st.good = biggest->good;
        st.amount = biggest->arrived_last;
        st.delivered = biggest->delivered;
        st.cargo_years = biggest->cargo_years;
        st.cargo = std::string(good_name(biggest->good)) + " from " + name_of(*s.group(biggest->from)) + " to " +
                   name_of(*s.group(biggest->to));
        if (!cells && st.path.empty()) {
            st.land_days = biggest->land;
            st.river_days = biggest->river;
            st.sea_days = biggest->sea;
            const bool reversed = biggest->from == b;
            if (reversed)
                for (auto it = biggest->path.rbegin(); it != biggest->path.rend(); ++it) st.path.push_back(world.grid().center(*it));
            else
                cells = &biggest->path;
        }
    }
    if (biggest) {
        // Each end's trader on the main cargo: the taker and the giver, in their own words, from the numbers.
        const Route &r = *biggest;
        const size_t k = static_cast<size_t>(r.good);
        const std::string good = good_name(r.good);
        const Group &giver = r.from == a ? *ga : *gb, &taker = r.from == a ? *gb : *ga;
        const double years = std::max(0.0, now - r.since);
        const std::string lost = r.delivered < 0.9 ? " Of every load, " + pct_words(1.0 - r.delivered) + " is lost on the way." : "";
        const std::string fresh = years < 6.0 ? " It only began " + (years < 1.5 ? std::string("last year") : thousands(std::round(years)) + " years ago") + "."
                                              : "";
        {
            const double used = std::max(0.0, taker.econ.last->used[k]);
            const double share = used > 0.5 ? std::min(1.0, r.arrived_last / used) : 0.0;
            int others = 0;
            for (const Route &o : s.routes) others += o.open && o.to == taker.id && o.good == r.good && o.id != r.id;
            std::string t;
            if (share >= 0.5 && others == 0)
                t = (share >= 0.97 ? "All the " + good + " we use comes from " + name_of(giver) + "."
                                   : "Most of the " + good + " we use comes from " + name_of(giver) + " (" + pct_words(share) + ").") +
                    " If that way closes, no one else sells it to us.";
            else if (share > 0.0)
                t = name_of(giver) + " brings us " + pct_words(share) + " of the " + good + " we use" +
                    (others > 0 ? "; " + thousands(others) + (others == 1 ? " other place sells" : " other places sell") + " to us too."
                                : taker.econ.last->made[k] > 0.5 ? ". The rest we make ourselves." : ". No one else sells it to us.");
            else
                t = "We take " + thousands(std::round(r.arrived_last)) + " " + good + " a year from " + name_of(giver) + ".";
            t += fresh + lost;
            RouteEnd &e = r.from == a ? st.b : st.a;
            e.trader = {t, person_name(world.seed(), key_of(world.seed(), static_cast<uint64_t>(taker.id), static_cast<uint64_t>(r.id), 0x7EAD)) + ", trader",
                        now, true, name_of(taker)};
        }
        {
            const double made = std::max(0.0, giver.econ.last->made[k]);
            const double share = made > 0.5 ? std::min(1.0, r.sent_last / made) : 0.0;
            std::string t = share > 0.0 ? pct_words(share) + " of the " + good + " we make goes to " + name_of(taker) + "." +
                                              (share >= 0.5 ? " They are our best buyer." : "")
                                        : "We send " + thousands(std::round(r.sent_last)) + " " + good + " a year to " + name_of(taker) + ".";
            t += fresh;
            if (r.delivered < 0.9) t += " We lose " + pct_words(1.0 - r.delivered) + " of it before it gets there.";
            RouteEnd &e = r.from == a ? st.a : st.b;
            e.trader = {t, person_name(world.seed(), key_of(world.seed(), static_cast<uint64_t>(giver.id), static_cast<uint64_t>(r.id), 0x7EAD)) + ", trader",
                        now, true, name_of(giver)};
        }
    }
    if (cells)
        for (const int32_t c : *cells) st.path.push_back(world.grid().center(c));
    if (st.path.empty()) {
        st.path.push_back(st.a.where);
        st.path.push_back(st.b.where);
    }
    // What they said lately, at each end (newest first).
    // Only what bears on this way: trade itself, or a good that goes along it, and no line twice.
    std::vector<int32_t> heard;  // voices shown already: each end speaks for itself
    std::unordered_set<std::string> lines_said;
    std::vector<std::string> carried;
    for (const Route &r : s.routes)
        if (r.open && ((r.from == a && r.to == b) || (r.from == b && r.to == a))) carried.push_back(good_name(r.good));
    if (carried.empty() && st.load.good >= 0) carried.push_back(good_name(st.load.good));
    auto bears = [&](const Voice &v) {
        std::string text = v.text;
        for (char &c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const bool named = std::any_of(carried.begin(), carried.end(), [&](const std::string &good) {
            for (size_t at = text.find(good); at != std::string::npos; at = text.find(good, at + 1))
                if ((at == 0 || !std::isalpha(static_cast<unsigned char>(text[at - 1]))) &&
                    (at + good.size() == text.size() || !std::isalpha(static_cast<unsigned char>(text[at + good.size()]))))
                    return true;
            return false;
        });
        return (named || v.topic == VoiceTopic::Trade) && lines_said.insert(v.text).second;
    };
    for (auto it = s.voices.rbegin(); it != s.voices.rend(); ++it) {
        RouteEnd *e = it->group == a ? &st.a : it->group == b ? &st.b : nullptr;
        if (!e || e->said.size() >= 3 || !bears(*it)) continue;
        e->said.push_back({it->text, it->speaker, it->years, true, it->where});
        heard.push_back(it->id);
    }
    // An end no one has spoken from lately: the nearest recent voices of its own people,
    // said as theirs, from where they were said (never another people's words for them).
    for (RouteEnd *e : {&st.a, &st.b}) {
        const Group *g = s.group(e->group);
        if (!e->said.empty() || !g) continue;
        std::vector<std::pair<double, const Voice *>> near;
        for (const Voice &v : s.voices) {
            if (v.group == g->id || v.text.empty() || v.people != g->people ||
                std::find(heard.begin(), heard.end(), v.id) != heard.end())
                continue;
            const double km = world.distance_km(e->where, v.place);
            if (km <= kNearVoiceKm) near.push_back({km, &v});
        }
        std::sort(near.begin(), near.end(), [](const auto &x, const auto &y) {
            return x.first != y.first ? x.first < y.first : x.second->years > y.second->years;
        });
        for (size_t i = 0; i < near.size() && e->said.size() < 2; ++i) {
            if (!bears(*near[i].second)) continue;
            e->said.push_back({near[i].second->text, near[i].second->speaker, near[i].second->years, false, near[i].second->where});
            heard.push_back(near[i].second->id);
        }
    }
    st.valid = true;
    return st;
}

}  // namespace societas
