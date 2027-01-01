// Technology web Phase 8: workshops, engines, and the lines and ships that carry for them (sim/industry.h).
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "society_internal.h"

namespace societas {
namespace industry {

const char *idle_words(Idle why) {
    switch (why) {
        case Idle::Material: return "nothing to work reaches them";
        case Idle::Fuel: return "there is no fuel to burn";
        case Idle::Hands: return "no hands can be spared from the fields";
        case Idle::Demand: return "no one asks for more";
        case Idle::Upkeep: return "there is no timber or iron to mend them";
        case Idle::Water: return "there is no water for them";
        default: return "at work";
    }
}

void Works::note(double years, Kind kind, uint8_t why, int32_t other) {
    // Past the limit, the founding is kept and the oldest after it goes.
    if (history.size() >= kMostEvents) history.erase(history.begin() + 1);
    history.push_back(Event{static_cast<float>(years), static_cast<uint8_t>(kind), why, other});
}

namespace {

// The saved amounts, in one order for both ways.
template <class W>
auto amounts(W &s) {
    return std::array{&s.rooms,  &s.rooms_kept, &s.engines,   &s.engines_kept, &s.hands, &s.skill,  &s.fleet,     &s.steam,
                      &s.powered, &s.smoke,     &s.made,      &s.made_last,    &s.could, &s.burned, &s.rail_iron, &s.rail_timber};
}

}  // namespace

void Works::save(ByteWriter &w) const {
    for (const float *v : amounts(*this)) w.put(*v);
    w.put(static_cast<uint8_t>(recipe));
    w.put(static_cast<uint8_t>(drive));
    w.put(static_cast<uint8_t>(idle));
    w.put(stood);
    w.put(line);
    w.put(static_cast<uint8_t>(ships));
    w.put(static_cast<uint8_t>(history.size()));
    for (const Event &e : history) {
        w.put(e.years);
        w.put(e.kind);
        w.put(e.why);
        w.put(e.other);
    }
}

bool Works::load(ByteReader &r, uint32_t version) {
    for (float *v : amounts(*this))
        if (!r.get(*v) || !std::isfinite(*v) || *v < 0.0f) return false;
    uint8_t rc = 0, d = 0, i = 0, n = 0;
    if (!r.get(rc) || rc > 2 || !r.get(d) || d > 3 || !r.get(i) || i > kLastIdle || !r.get(stood) || stood > 1 || !r.get(line) ||
        line > 2)
        return false;
    // Version 70 (never released) did not keep it: its fleets count as paid until the next reckoning.
    uint8_t sh = 0;
    if (version >= 71 && (!r.get(sh) || sh > kLastIdle)) return false;
    ships = static_cast<Idle>(sh);
    if (!r.get(n) || n > kMostEvents) return false;
    recipe = static_cast<Recipe>(rc);
    drive = static_cast<Drive>(d);
    idle = static_cast<Idle>(i);
    history.assign(n, Event{});
    for (Event &e : history)
        if (!r.get(e.years) || !std::isfinite(e.years) || !r.get(e.kind) || e.kind > kLastKind || !r.get(e.why) || !r.get(e.other))
            return false;
    return true;
}

void State::save(ByteWriter &w) const {
    w.put(static_cast<uint32_t>(rails.size()));
    for (const Rail &l : rails) {
        w.put(l.a);
        w.put(l.b);
        w.put(l.cells);
        w.put(l.built);
        w.put(l.kept);
        w.put(l.running);
        w.put(l.why);
        w.put(l.carried);
        w.put(l.carried_last);
    }
    w.put(told);
    w.put(wares_made);
}

bool State::load(ByteReader &r) {
    uint32_t n = 0;
    if (!r.get(n) || n > r.remaining() / 26) return false;
    rails.assign(n, Rail{});
    for (Rail &l : rails)
        if (!r.get(l.a) || !r.get(l.b) || l.a >= l.b || !r.get(l.cells) || !(l.cells >= 0.0f && std::isfinite(l.cells)) ||
            !r.get(l.built) || !std::isfinite(l.built) || !r.get(l.kept) || !(l.kept >= 0.0f && l.kept <= 1.0f) || !r.get(l.running) ||
            l.running > 1 || !r.get(l.why) || l.why > kLastIdle || !r.get(l.carried) || !(l.carried >= 0.0f) ||
            !r.get(l.carried_last) || !(l.carried_last >= 0.0f))
            return false;
    return r.get(told) && r.get(wares_made) && std::isfinite(wares_made) && wares_made >= 0.0;
}

double hands_share(const Group &g) { return std::min(kMostShare, static_cast<double>(g.works.hands) / std::max(1.0, g.population)); }

double wares_saving(const Group &g) {
    if (g.way != Way::Farming) return 0.0;
    const double want = kNeedWares * std::max(1.0, g.population);
    return kWaresSave * std::clamp(g.econ.last->used[economy::kWares] / want, 0.0, 1.0);
}

double input_wanted(const Group &g, int good) {
    const Works &w = g.works;
    if (good == economy::kIron) {
        const double shop = w.recipe == Recipe::Iron ? w.could * kIronPer : 0.0;
        return shop + w.engines * kEngineKeep;
    }
    const double wood = (w.recipe == Recipe::Iron ? w.could * kTimberPer : 0.0) + w.engines * kEngineWood;
    if (good == economy::kTimber) return wood + (w.open() ? w.rooms * kKeepTimber : 0.0);
    if (good == economy::kCoal) return 0.4 * wood;  // (where it can be had, it spares the woods)
    if (good == economy::kFiber || good == economy::kWool) return w.recipe == Recipe::Cloth ? w.could * kFibrePer : 0.0;
    return 0.0;
}

uint32_t seen(const Group &g) {
    using namespace culture;
    const Works &w = g.works;
    if (g.survival.mobile()) return 0u;
    uint32_t v = 0u;
    if (w.open()) v |= (w.hands >= kFirstHands ? 2u : 1u) << kSeenShopsShift;
    if (w.open() && g.culture.uses(kWaterForges) && w.hands > 0.0f) v |= kSeenForge;
    if (g.culture.uses(kBlastFurnaces)) v |= kSeenBlast | (w.made_last > 0.0f && w.recipe == Recipe::Iron ? kSeenBlastLit : 0u);
    if (w.engines >= 1.0f) v |= kSeenEngine | (w.steam > 0.1f ? kSeenEngineRuns : 0u);
    if (w.line > 0) v |= kSeenHalt | (w.line == 2 ? kSeenTrains : 0u);
    return v;
}

}  // namespace industry

namespace detail {

using namespace industry;
using culture::kBlastFurnaces;
using culture::kIronWork;
using culture::kMachineTools;
using culture::kPumps;
using culture::kRailways;
using culture::kStandardParts;
using culture::kSteamEngines;
using culture::kSteamships;
using culture::kWaterForges;
using culture::kWatermill;
using culture::kWeaving;
using culture::kWindmill;
using culture::kWorkshops;

namespace {

double take(Group &g, int k, double want) {
    const double before = g.econ.stock[static_cast<size_t>(k)];
    const double got = std::clamp(before, 0.0, std::max(0.0, want));
    if (got <= 0.0) return 0.0;
    g.econ.stock[static_cast<size_t>(k)] = before - got;
    g.econ.flow.write().imported_stock[static_cast<size_t>(k)] =
        std::min(g.econ.flow->imported_stock[static_cast<size_t>(k)], g.econ.stock[static_cast<size_t>(k)]);
    g.econ.year.write().used[static_cast<size_t>(k)] += got;
    g.econ.flow.write().season_used[static_cast<size_t>(k)] += got;
    return got;
}

// Fuel, reckoned in timber: coal first (a measure of it does the work of two and a half of wood).
double burn(Group &g, double timber) {
    const double coal = take(g, economy::kCoal, 0.4 * timber);
    return 2.5 * coal + take(g, economy::kTimber, timber - 2.5 * coal);
}

double fuel_at_hand(const Group &g) { return g.econ.stock[economy::kTimber] + 2.5 * g.econ.stock[economy::kCoal]; }

double cloth_at_hand(const Group &g) { return g.econ.stock[economy::kFiber] + g.econ.stock[economy::kWool]; }

// How many of its people the fields can do without: what tools add to a plain farm, and what bought food
// stands behind.
double hands_spare(const Group &g) {
    if (g.way != Way::Farming || g.survival.mobile() || g.econ.hungry_year) return 0.0;
    const double n = std::max(1.0, g.population);
    const double grows = way_labour(g.way) * culture_labour(g) * farm_saving(g);
    const double tools = std::max(0.0, 1.0 - culture::kFarmKept / std::max(0.1, grows) - g.econ.craft - g.culture.war_hands);
    const double bought = std::clamp(g.econ.food_in / n, 0.0, kFedShare);
    return n * std::min(kMostShare, tools + bought);
}

// Wares a year a hand makes here, with what it has.
double per_hand(const Group &g, double powered) {
    const auto &use = g.culture.use;
    const Works &w = g.works;
    double made = kPerHand * (0.6 + 0.4 * w.skill) * (1.0 + kPowered * powered);
    made *= 1.0 + kTools * use[kMachineTools] + kStandard * use[kStandardParts];
    if (w.recipe == Recipe::Iron) made *= 1.0 + kBlastMore * use[kBlastFurnaces];
    return made;
}

}  // namespace

// A season at the works: what hands, power and the stocks on hand allow, and no more.
void works_season(Ctx &x, Group &g) {
    Works &w = g.works;
    Society &s = x.s;
    const auto &use = g.culture.use;
    if (g.survival.mobile()) {
        w.hands = w.steam = w.powered = 0.0f;
        return;
    }
    const double n = std::max(1.0, g.population);
    // Mending, a season's worth at a time, before anything is made: roofs and benches take timber while
    // there is work to keep them for, and engines take iron.
    if (w.rooms > 0.0f) {
        const double upkeep = w.rooms * kKeepTimber * 0.25;
        const bool mended = use[kWorkshops] > 0.0f && n >= kFromPeople && take(g, economy::kTimber, upkeep) >= 0.8 * upkeep;
        w.rooms_kept = static_cast<float>(std::clamp(w.rooms_kept + (mended ? 0.06 : -0.03), 0.0, 1.0));
    }
    bool engines_mended = false;
    if (w.engines > 0.0f) {
        const double upkeep = w.engines * kEngineKeep * (1.0 - 0.4 * use[kStandardParts]) * 0.25;
        engines_mended = use[kSteamEngines] > 0.0f && take(g, economy::kIron, upkeep) >= 0.8 * upkeep;
        w.engines_kept = static_cast<float>(std::clamp(w.engines_kept + (engines_mended ? 0.06 : -0.05), 0.0, 1.0));
        if (w.engines_kept <= 0.0f) w.engines = 0.0f;
    }
    const bool shops = w.open() && use[kWorkshops] > 0.0f;
    const double sound = shops ? w.rooms * w.rooms_kept * use[kWorkshops] : 0.0;

    // Power first: what a stream or the wind gives, then engines for the rest.
    const double water = std::max(use[kWatermill], use[kWaterForges]) * civic::stream_power(x.world, g) *
                         std::clamp(g.harvest_river, 0.0, 1.0) * kStreamHands;
    const double wind = use[kWindmill] * civic::wind_power(x.world, g) * kWindHands;
    const LandYield &y = x.world.land(g.cell);
    const bool wet = y.river || y.lake_shore || g.civics.supply >= 0.7f;

    // What the orders call for: their own want of wares, and what others have asked for.
    const double stock = g.econ.stock[economy::kWares];
    const double wanted = n * kNeedWares + 1.2 * std::max(g.econ.last->asked[economy::kWares], g.econ.year->asked[economy::kWares]);
    const double order = std::max(0.0, 0.25 * wanted + 0.5 * (0.5 * wanted - stock));

    double hands = std::min(sound, hands_spare(g));
    double powered_hands = std::min(hands, water + wind);
    double steam_hands = 0.0;
    // Engines not mended this season stand, however sound they still are.
    const double engines = engines_mended ? w.engines * w.engines_kept * use[kSteamEngines] : 0.0;
    if (engines > 0.0 && wet) steam_hands = std::min(std::max(0.0, hands - powered_hands), engines);
    double powered = hands > 0.0 ? (powered_hands + steam_hands) / hands : 0.0;
    const double each = per_hand(g, powered);
    const double could = hands * each * 0.25;
    double make = std::min(could, order);
    // Only as many hands as the orders need.
    if (make < could && could > 0.0) {
        hands *= make / could;
        powered_hands = std::min(hands, water + wind);
        steam_hands = engines > 0.0 && wet ? std::min(std::max(0.0, hands - powered_hands), engines) : 0.0;
        powered = hands > 0.0 ? (powered_hands + steam_hands) / hands : 0.0;
    }

    // The engines' own fuel: without it they stop, and only the hands and the wheels work on.
    double ran = 0.0;
    const bool pumps = use[kPumps] > 0.0f && use[kSteamEngines] > 0.0f && engines > 0.0 && wet;
    const double drawn = std::max(steam_hands, pumps ? std::min(engines, 50.0) : 0.0);
    if (drawn > 0.0) {
        const double want = drawn * kEngineWood * 0.25;
        const double got = burn(g, want);
        ran = want > 0.0 ? got / want : 0.0;
        w.burned += static_cast<float>(got);
        if (steam_hands > 0.0 && ran < 1.0) {
            const double lost = steam_hands * (1.0 - ran);
            make *= std::max(0.0, 1.0 - kPowered * lost / std::max(1.0, hands * (1.0 + kPowered * powered)));
            steam_hands -= lost;
            powered = hands > 0.0 ? (powered_hands + steam_hands) / hands : 0.0;
        }
    }

    // Then what they work: never more wares than the stocks allow.
    double short_of = 0.0;  // the share of the order the stocks could not meet
    Idle missing = Idle::Working;
    if (make > 0.0) {
        const double asked = make;
        if (w.recipe == Recipe::Iron) {
            const double iron = kIronPer * (1.0 - (1.0 - kBlastIron) * use[kBlastFurnaces]);
            const double forge = w.drive == Drive::Water ? (1.0 - (1.0 - kWaterForge) * use[kWaterForges]) : 1.0;
            const double fuel = kTimberPer * (1.0 + (kBlastFuel - 1.0) * use[kBlastFurnaces]) * forge;
            const double by_iron = g.econ.stock[economy::kIron] / iron, by_fuel = fuel_at_hand(g) / fuel;
            make = std::min({make, by_iron, by_fuel});
            if (make < asked) missing = by_iron <= by_fuel ? Idle::Material : Idle::Fuel;
            take(g, economy::kIron, make * iron);
            w.burned += static_cast<float>(burn(g, make * fuel));
        } else if (w.recipe == Recipe::Cloth) {
            make = std::min(make, cloth_at_hand(g) / kFibrePer);
            if (make < asked) missing = Idle::Material;
            const double wool = take(g, economy::kWool, make * kFibrePer);
            take(g, economy::kFiber, make * kFibrePer - wool);
        } else {
            make = 0.0;
            missing = Idle::Material;
        }
        short_of = 1.0 - make / asked;
    }
    if (make > 0.0) {
        g.econ.stock[economy::kWares] += make;
        g.econ.year.write().made[economy::kWares] += make;
        g.econ.flow.write().season_made[economy::kWares] += make;
        w.made += static_cast<float>(make);
        s.industry.wares_made += make;
    }
    hands *= 1.0 - short_of;
    w.hands = static_cast<float>(hands);
    w.could += static_cast<float>(could);
    w.powered = static_cast<float>(std::clamp(powered, 0.0, 1.0));
    w.steam = static_cast<float>(std::clamp(engines > 0.0 ? std::max(steam_hands, pumps ? 50.0 * ran : 0.0) / engines : 0.0, 0.0, 1.0));
    if (pumps && ran > 0.0) w.steam = std::max(w.steam, static_cast<float>(ran * use[kPumps]));
    const double by_water = std::min(hands, water), by_wind = std::min(std::max(0.0, hands - by_water), wind);
    w.drive = steam_hands > std::max(by_water, by_wind) ? Drive::Steam
              : by_water > 0.0 && by_water >= by_wind   ? Drive::Water
              : by_wind > 0.0                           ? Drive::Wind
                                                        : Drive::Hand;
    if (w.open())
        w.idle = w.rooms_kept < 0.3f                  ? Idle::Upkeep
                 : hands_spare(g) < kFirstHands       ? Idle::Hands
                 : order <= 0.0                       ? Idle::Demand
                 : short_of > 0.5                     ? missing
                                                      : Idle::Working;
}

namespace {

bool made_record(Ctx &x, Group &g, const std::string &title, const std::string &text, const std::string &cause,
                 const std::string &effect, RecordKind kind = RecordKind::Culture) {
    RecordEntry e;
    e.years = x.now;
    e.kind = kind;
    e.title = title;
    e.text = text;
    e.cause = cause;
    e.effect = effect;
    e.has_place = true;
    e.place = x.world.grid().center(g.cell);
    e.people = g.people;
    x.s.add(e);
    return true;
}

std::string power_words(const Works &w) {
    return w.drive == Drive::Steam ? "engines" : w.drive == Drive::Water ? "the stream" : w.drive == Drive::Wind ? "the wind" : "hand";
}

// Rooms and engines: built while they are wanted and can be paid for, and lost unmended.
void keep_up(Ctx &x, Group &g) {
    Works &w = g.works;
    Society &s = x.s;
    const auto &use = g.culture.use;
    const double n = std::max(1.0, g.population);

    // What they work: the one of the two they have more of.
    const bool iron_way = use[kIronWork] > 0.0f || use[kBlastFurnaces] > 0.0f || use[kWaterForges] > 0.0f;
    const double iron = iron_way ? (g.econ.stock[economy::kIron] + g.econ.last->in[economy::kIron]) / kIronPer +
                                       (mineral_share(g, economy::kIron) > 0.05 ? n : 0.0)
                                 : 0.0;
    const double cloth = use[kWeaving] > 0.0f ? (cloth_at_hand(g) + g.econ.last->in[economy::kFiber]) / kFibrePer : 0.0;
    const Recipe was = w.recipe;
    if (iron > 0.0 || cloth > 0.0) {
        const bool change = was == Recipe::None || (was == Recipe::Iron ? cloth > 2.0 * iron : iron > 2.0 * cloth);
        if (change) w.recipe = iron >= cloth ? Recipe::Iron : Recipe::Cloth;
    } else if (was == Recipe::None) {
        w.recipe = iron_way ? Recipe::Iron : use[kWeaving] > 0.0f ? Recipe::Cloth : Recipe::None;
    }

    // Rooms: toward the hands that could be spared and that the orders would keep busy.
    const bool wants = use[kWorkshops] > 0.0f && w.recipe != Recipe::None && n >= kFromPeople;
    const double orders = n * kNeedWares + g.econ.last->asked[economy::kWares];
    const double busy = orders / std::max(1.0, per_hand(g, w.powered));
    const double target = wants ? std::min({1.25 * busy, hands_spare(g), kMostShare * n}) : 0.0;
    if (wants && target >= kFirstHands && target > w.rooms * 1.05 && !g.econ.hungry_year) {
        double more = std::min(target - w.rooms, std::max(kFirstHands, 0.15 * w.rooms));
        more = std::min(more, g.econ.stock[economy::kTimber] / kBuildTimber);
        if (w.recipe == Recipe::Iron) more = std::min(more, std::max(0.0, g.econ.stock[economy::kIron] / kBuildIron));
        if (more > 0.0 && (w.rooms > 0.0f || more >= kFirstHands)) {
            take(g, economy::kTimber, more * kBuildTimber);
            take(g, economy::kIron, more * kBuildIron);
            w.rooms_kept = static_cast<float>((w.rooms_kept * w.rooms + more) / (w.rooms + more));
            w.rooms = static_cast<float>(w.rooms + more);
        }
    }
    if (w.rooms > 0.0f && w.rooms_kept <= 0.0f) {
        if (!w.history.empty()) {
            w.note(x.now, Kind::Closed, static_cast<uint8_t>(w.idle));
            if (w.rooms >= 200.0f)
                made_record(x, g, sentence(town(g)) + "'s workshops fall to ruin", "The roofs are gone and nothing is made there now.",
                            sentence(std::string(idle_words(w.idle))) + ".", "Those who worked there have gone back to the land.",
                            RecordKind::Problem);
        }
        w.rooms = 0.0f;
        w.made_last = 0.0f;
    }

    // Engines: for workshops their wheels cannot drive, and for drowned mines.
    const double driven = std::max(use[kWatermill], use[kWaterForges]) * civic::stream_power(x.world, g) * kStreamHands +
                          use[kWindmill] * civic::wind_power(x.world, g) * kWindHands;
    const bool engine = use[kSteamEngines] > 0.0f;
    const double needed = engine ? std::max(w.open() ? static_cast<double>(w.rooms) - driven : 0.0,
                                            use[kPumps] > 0.0f && mineral_share(g, economy::kIron) + mineral_share(g, economy::kCoal) +
                                                                          mineral_share(g, economy::kCopper) > 0.05
                                                ? 50.0 : 0.0)
                                 : 0.0;
    if (needed > w.engines * 1.05 && fuel_at_hand(g) >= needed * kEngineWood * 0.25 && !g.econ.hungry_year) {
        double more = std::min(needed - w.engines, std::max(50.0, 0.2 * w.engines));
        more = std::min({more, g.econ.stock[economy::kIron] / kEngineIron, g.econ.stock[economy::kTimber] / kEngineTimber});
        if (more >= 10.0) {
            take(g, economy::kIron, more * kEngineIron);
            take(g, economy::kTimber, more * kEngineTimber);
            w.engines_kept = static_cast<float>((w.engines_kept * w.engines + more) / (w.engines + more));
            const bool first = w.engines <= 0.0f;
            w.engines = static_cast<float>(w.engines + more);
            if (first) {
                w.note(x.now, Kind::Engines);
                if (!(s.industry.told & 2)) {
                    s.industry.told |= 2;
                    made_record(x, g, sentence(town(g)) + " raises the first engine", "A fire boils water, and the steam does the work of many arms.",
                                "There was more to drive than stream and wind could, and fuel to hand.",
                                "Work goes on where no wheel would turn, for as long as it is fed with fuel and mended with iron.");
                }
            }
        }
    }

    // The year's account.
    const bool opened = !w.history.empty() &&
                        std::any_of(w.history.begin(), w.history.end(), [](const Event &e) { return e.kind == static_cast<uint8_t>(Kind::Opened); });
    w.made_last = w.made;
    w.skill = static_cast<float>(std::clamp(w.skill + (w.made > 0.0f ? 0.05 * (1.0 - w.skill) : -0.04), 0.0, 1.0));
    if (w.made > 0.0f && w.open() && !opened) {
        w.note(x.now, Kind::Opened, static_cast<uint8_t>(w.recipe));
        if (!(s.industry.told & 1)) {
            s.industry.told |= 1;
            made_record(x, g, sentence(town(g)) + " opens workshops",
                        std::string("Many hands work in one place, making ") + (w.recipe == Recipe::Iron ? "ironware" : "cloth") +
                            " for others as well as themselves.",
                        "Enough people, hands the fields could spare, and " +
                            std::string(w.recipe == Recipe::Iron ? "iron and fuel" : "fibre") + " to work.",
                        "What they make goes out along the roads. The work stops if what it is made from stops coming.");
        }
    }
    const bool short_now = w.open() && w.idle != Idle::Working && w.idle != Idle::Demand;
    if (short_now && !w.stood && opened) {
        w.stood = 1;
        w.note(x.now, Kind::Stood, static_cast<uint8_t>(w.idle));
        if (w.rooms >= 200.0f)
            made_record(x, g, "The workshops of " + town(g) + " stand idle", "What was made there is made no more.",
                        sentence(std::string(idle_words(w.idle))) + ".",
                        "The hands go back to the fields, and those who bought from them must make do.", RecordKind::Problem);
    } else if (w.stood && w.open() && w.idle == Idle::Working && w.made > 0.0f) {
        w.stood = 0;
        w.note(x.now, Kind::Resumed, static_cast<uint8_t>(w.drive));
        if (w.rooms >= 200.0f)
            made_record(x, g, "The workshops of " + town(g) + " are at work again", "They work by " + power_words(w) + " once more.",
                        "What was missing came back, or something else took its place.", "Their wares go out again.");
    }
    w.smoke = static_cast<float>(std::clamp(w.burned / 4000.0, 0.0, 1.0));
    w.made = w.could = w.burned = 0.0f;
}

// A year's fuel, all of it or none: a part ration runs nothing and is left in the store.
bool fuel_year(Group &g, double fuel) {
    if (fuel_at_hand(g) < fuel) return false;
    g.works.burned += static_cast<float>(burn(g, fuel));
    return true;
}

// The same for a line, from the two villages it joins, half each where both can.
bool fuel_year(Group &a, Group &b, double fuel) {
    if (fuel_at_hand(a) + fuel_at_hand(b) < fuel) return false;
    double from_a = burn(a, 0.5 * fuel);
    const double from_b = burn(b, fuel - from_a);
    from_a += burn(a, fuel - from_a - from_b);
    a.works.burned += static_cast<float>(from_a);
    b.works.burned += static_cast<float>(from_b);
    return true;
}

// What is gathered toward a line or a fleet: true once there is enough.
bool gather(Group &g, double iron, double timber) {
    Works &w = g.works;
    w.rail_iron += static_cast<float>(take(g, economy::kIron, std::min(iron - w.rail_iron, 0.5 * g.econ.stock[economy::kIron])));
    w.rail_timber += static_cast<float>(take(g, economy::kTimber, std::min(timber - w.rail_timber, 0.3 * g.econ.stock[economy::kTimber])));
    if (w.rail_iron + 0.5f < iron || w.rail_timber + 0.5f < timber) return false;
    w.rail_iron -= static_cast<float>(iron);
    w.rail_timber -= static_cast<float>(timber);
    w.rail_iron = std::max(0.0f, w.rail_iron);
    w.rail_timber = std::max(0.0f, w.rail_timber);
    return true;
}

void yearly_lines(Ctx &x) {
    Society &s = x.s;
    State &st = s.industry;
    for (Group &g : s.groups) g.works.line = 0;

    // Mend, fuel and lose what is laid.
    std::vector<Rail> kept;
    kept.reserve(st.rails.size());
    for (Rail &l : st.rails) {
        Group *a = s.group(l.a), *b = s.group(l.b);
        if (!a || !b) continue;  // a village at its end is gone, and the line with it
        const bool mobile = a->survival.mobile() || b->survival.mobile();
        const bool wanted = !mobile && (a->culture.uses(kRailways) || b->culture.uses(kRailways));
        const double iron = l.cells * kRailKeepIron, timber = l.cells * kRailKeepTimber, fuel = l.cells * kRailFuel;
        Idle why = Idle::Working;
        if (!wanted)
            why = Idle::Hands;
        else {
            double got_iron = take(*a, economy::kIron, 0.5 * iron), got_timber = take(*a, economy::kTimber, 0.5 * timber);
            got_iron += take(*b, economy::kIron, iron - got_iron);
            got_timber += take(*b, economy::kTimber, timber - got_timber);
            if (got_iron < 0.8 * iron || got_timber < 0.8 * timber) why = Idle::Upkeep;
        }
        l.kept = static_cast<float>(std::clamp(l.kept + (why == Idle::Working ? 0.25 : -0.15), 0.0, 1.0));
        if (why == Idle::Working && l.kept < 0.5f) why = Idle::Upkeep;  // too broken to run: no fuel is burned
        if (why == Idle::Working && !fuel_year(*a, *b, fuel)) why = Idle::Fuel;
        const bool ran = l.running != 0;
        l.running = why == Idle::Working ? 1 : 0;
        l.why = static_cast<uint8_t>(why);
        l.carried_last = l.carried;
        l.carried = 0.0f;
        if (l.kept <= 0.0f) {
            a->works.note(x.now, Kind::LineLost, l.why, b->id);
            b->works.note(x.now, Kind::LineLost, l.why, a->id);
            made_record(x, *a, "The line from " + town(*a) + " to " + town(*b) + " is given up", "Grass grows between the rails.",
                        why == Idle::Fuel ? "There was nothing to burn in the engines." : "No one could keep it mended.",
                        "Loads go by road again, and less of them arrives.", RecordKind::Problem);
            continue;
        }
        if (ran && !l.running)
            made_record(x, *a, "No trains run from " + town(*a) + " to " + town(*b), "The line lies idle.",
                        why == Idle::Fuel ? "There is nothing to burn." : "It could not be mended.",
                        "Loads go by road, at road speed and road cost.", RecordKind::Problem);
        kept.push_back(l);
    }
    st.rails = std::move(kept);

    // Where loads went last year, village to neighbour.
    std::vector<std::pair<uint64_t, double>> ways;
    for (const Route &r : s.routes) {
        if (r.arrived_last <= 0.0) continue;
        for (size_t h = 0; h + 1 < r.hops.size(); ++h) {
            const uint32_t a = static_cast<uint32_t>(std::min(r.hops[h], r.hops[h + 1]));
            const uint32_t b = static_cast<uint32_t>(std::max(r.hops[h], r.hops[h + 1]));
            ways.emplace_back((static_cast<uint64_t>(a) << 32) | b, r.arrived_last);
        }
    }
    std::sort(ways.begin(), ways.end(), [](const auto &p, const auto &q) { return p.first < q.first; });
    size_t merged = 0;
    for (size_t i = 0; i < ways.size(); ++i) {
        if (merged > 0 && ways[merged - 1].first == ways[i].first) ways[merged - 1].second += ways[i].second;
        else ways[merged++] = ways[i];
    }
    ways.resize(merged);
    std::stable_sort(ways.begin(), ways.end(), [](const auto &p, const auto &q) { return p.second > q.second; });

    // The busiest way a village that lays lines has no rails on yet: it gathers iron and timber for one.
    std::vector<int32_t> busy;  // villages with a project this year
    for (const auto &[key, units] : ways) {
        if (units < kRailFrom) break;
        const int32_t a = static_cast<int32_t>(key >> 32), b = static_cast<int32_t>(key & 0xffffffffu);
        if (std::any_of(st.rails.begin(), st.rails.end(), [&](const Rail &l) { return l.a == a && l.b == b; })) continue;
        Group *ga = s.group(a), *gb = s.group(b);
        if (!ga || !gb || ga->survival.mobile() || gb->survival.mobile()) continue;
        Group *builder = ga->culture.uses(kRailways) && (!gb->culture.uses(kRailways) || ga->population >= gb->population) ? ga
                         : gb->culture.uses(kRailways)                                                                  ? gb
                                                                                                                        : nullptr;
        if (!builder || std::find(busy.begin(), busy.end(), builder->id) != busy.end()) continue;
        const TradeLink *link = nullptr;
        for (const TradeLink &l : s.links)
            if (l.a == a && l.b == b && l.land > 0.0 && l.sea <= 0.0 && l.path.size() >= 2) {
                link = &l;
                break;
            }
        if (!link) continue;
        busy.push_back(builder->id);
        const double cells = static_cast<double>(link->path.size() - 1);
        if (!gather(*builder, cells * kRailIron, cells * kRailTimber)) continue;
        Rail l;
        l.a = a;
        l.b = b;
        l.cells = static_cast<float>(cells);
        l.built = static_cast<float>(x.now);
        l.running = fuel_year(*ga, *gb, cells * kRailFuel) ? 1 : 0;  // trains wait for fuel like any other year
        if (!l.running) l.why = static_cast<uint8_t>(Idle::Fuel);
        st.rails.push_back(l);
        ga->works.note(x.now, Kind::Line, 0, b);
        gb->works.note(x.now, Kind::Line, 0, a);
        if (!(st.told & 4)) {
            st.told |= 4;
            made_record(x, *builder, "The first line is laid, from " + town(*ga) + " to " + town(*gb),
                        "Iron rails on timber, and an engine that hauls what a hundred carts could not.",
                        "So much went that way, year after year.",
                        "Far less of a load is lost on the road, while the line is mended and its engines fed.");
        }
    }
    for (const Rail &l : st.rails)
        for (const int32_t id : {l.a, l.b})
            if (Group *g = s.group(id)) g->works.line = std::max<uint8_t>(g->works.line, l.running ? 2 : 1);

    // Steamers, at the ports that sail them. Mending keeps the hull; only mending and fuel together send it out.
    for (Group &g : s.groups) {
        Works &w = g.works;
        const bool sails = !g.survival.mobile() && g.culture.uses(kSteamships) && x.world.land(g.cell).coast;
        if (w.fleet > 0.0f) {
            const bool mended = sails && take(g, economy::kIron, kFleetKeepIron) >= 0.8 * kFleetKeepIron;
            w.fleet = static_cast<float>(std::clamp(w.fleet + (mended ? 0.25 : -0.2), 0.0, 1.0));
            w.ships = !mended || w.fleet < 0.5f ? Idle::Upkeep : fuel_year(g, kFleetFuel) ? Idle::Working : Idle::Fuel;
            if (w.fleet <= 0.0f) {
                w.note(x.now, Kind::FleetLost, static_cast<uint8_t>(Idle::Upkeep));
                made_record(x, g, "The steamers of " + town(g) + " are laid up", "They rot at their moorings.",
                            "No one could keep them mended.", "Only boats under sail cross now.", RecordKind::Problem);
            }
        } else if (sails && gather(g, kFleetIron, kFleetTimber)) {
            w.fleet = 1.0f;
            w.ships = fuel_year(g, kFleetFuel) ? Idle::Working : Idle::Fuel;
            w.note(x.now, Kind::Fleet);
        }
        if (w.sailing() && !(st.told & 8)) {
            st.told |= 8;
            made_record(x, g, "A ship without sails puts out from " + town(g), "It goes against the wind.",
                        "Engines that could be carried in a hull, iron to build it and fuel to burn.",
                        "While it is mended and fed, more of a load arrives and ordinary storms no longer stop the crossing.");
        }
    }
}

}  // namespace

void yearly_industry(Ctx &x) {
    for (Group &g : x.s.groups) {
        Works &w = g.works;
        if (g.survival.mobile()) {
            // A camp leaves its works behind and keeps the memory of them.
            const std::vector<Event> history = w.history;
            w = Works{};
            w.history = history;
            continue;
        }
        keep_up(x, g);
    }
    yearly_lines(x);
}

}  // namespace detail
}  // namespace societas
