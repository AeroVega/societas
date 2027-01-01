#include "society_internal.h"
#include "societas/sim/settlements.h"
#include "societas/util/parallel.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <unordered_map>

namespace societas {

double Survival::cached_food() const { return std::accumulate(cache.begin(), cache.end(), 0.0); }

void Survival::save(ByteWriter &w) const {
    w.put(static_cast<uint8_t>(home));
    w.put<uint8_t>((fire ? 1 : 0) | (insulated ? 2 : 0) | (preserve ? 4 : 0) | (wintered ? 8 : 0));
    w.put(work);
    w.put(cache_cell);
    // The original seven slots, ending with wild food. Minerals never go in food caches.
    for (int k = 0; k <= economy::kFiber; ++k) w.put(cache[k]);
    w.put(cache[economy::kWild]);
    w.put(static_cast<uint8_t>(provision));
}

bool Survival::load(ByteReader &r, int cells) {
    uint8_t site = 0, flags = 0, food_event = 0;
    if (!r.get(site) || site < static_cast<uint8_t>(Home::Band) || site > static_cast<uint8_t>(Home::Village) || !r.get(flags) || flags > 15 ||
        !detail::get_finite(r, work) || work < 0.0 || work > 1.0 ||
        !r.get(cache_cell) || cache_cell < -1 || cache_cell >= cells)
        return false;
    cache.fill(0);
    for (int k = 0; k < economy::kKinds; ++k) {
        if (k >= economy::kCopper && k != economy::kWild) continue;
        if (!detail::get_finite(r, cache[k]) || cache[k] < 0.0 || (!economy::is_food(k) && cache[k] != 0.0))
            return false;
    }
    if (!r.get(food_event) ||
        food_event > static_cast<uint8_t>(Provision::Recovered) || (cache_cell < 0) != (cached_food() == 0.0) ||
        !std::isfinite(cached_food()))
        return false;
    home = static_cast<Home>(site);
    fire = (flags & 1) != 0;
    insulated = (flags & 2) != 0;
    preserve = (flags & 4) != 0;
    wintered = (flags & 8) != 0;
    provision = static_cast<Provision>(food_event);
    return true;
}

namespace detail {
namespace {

constexpr double kPackYears = 0.16;  // food a band can carry in addition to its shelter
constexpr double kCampYears = 0.55;
constexpr double kHearthCost = 0.025;
constexpr double kInsulationCost = 0.035;
constexpr double kCampWork = 0.10;
constexpr double kVillageWork = 0.43;
constexpr double kSpoilCache = 0.14;  // a sealed cache still loses some food every season

double cold(const LandYield &y, const SeasonWeather &w, int sy) {
    // Day length and annual temperature already shape the planet's climate.
    // The lean season shifts the local temperature that the shelter has to withstand.
    constexpr double swing[] = {0.0, 6.0, 1.0, -9.0};
    return std::clamp((6.0 - y.temp_c - w.warm_c - swing[sy]) / 18.0, 0.0, 1.25);
}

double flood(const LandYield &y, const SeasonWeather &w) {
    return y.river ? std::clamp((w.river - 1.45) / 1.2, 0.0, 1.0) : 0.0;
}

bool fuel(SocietyWorld &world, int cell, const LandYield &y, const SeasonWeather &w) {
    // Timber, scrub, dry grass and dung can all keep a fire. Heavy rain
    // makes sparse fuel unreliable until the band can keep some dry.
    const double biomass = y.forage - y.forage_water + 0.25 * y.herd;
    return make_rate(world, cell, economy::kTimber) > 0.15 ||
           (biomass > 3.0 && w.rain < 1.8);
}

bool fuel(Ctx &x, int cell, const LandYield &y, const SeasonWeather &w) { return fuel(x.world, cell, y, w); }

void record(Ctx &x, const Group &g, RecordKind kind, const std::string &title, const std::string &what,
            const std::string &cause, const std::string &next, int cell = -1) {
    RecordEntry e;
    e.years = x.now;
    e.kind = kind;
    e.title = title;
    e.text = what;
    e.cause = cause;
    e.next = next;
    e.people = g.people;
    e.has_place = true;
    e.place = x.world.grid().center(cell < 0 ? g.cell : cell);
    x.s.add(e);
}

// `herd`: what the group's herds make of the grass (Living Resources: 0 with none that fits).
Way mobile_way(const LandYield &y, double herd) {
    const double h = y.herd * herd;
    return h > 0.0 && h > 1.5 * y.forage && h > y.fields + y.floodplain ? Way::Herding : Way::Foraging;
}

bool invest(Group &g, double cost, double keep) {
    if (g.stores < (keep + cost) * g.population) return false;
    // Food supports the time spent cutting poles, fitting hides and laying foundations.
    econ_take(g, cost * g.population, false);
    return true;
}

double stored_at(const Group &g, int cell) {
    return g.survival.cache_cell == cell ? g.survival.cached_food() : 0.0;
}

}  // namespace

void survival_opening(SocietyWorld &world, int cell, Survival &h, double &stores_years, double &winter, bool chosen) {
    // The opening band is a band in every land (hearths and hides are learned
    // as the winter asks, as before). A people that appeared where winters are
    // hard arrives with provisions for them: a share of a year's food in hand
    // that grows with the cold past the point where shelter alone fails (only
    // for a start the player chose; the unchosen opening is unchanged).
    h = Survival{};
    h.home = Home::Band;
    winter = cold(world.land(cell), SeasonWeather{}, 3);
    stores_years = 0.15 + (chosen ? 0.2 * std::clamp(winter - 0.35, 0.0, 0.9) : 0.0);
}

double survival_capacity(const Group &g) {
    if (g.life->rules.gradual) return dawn_room(g);
    switch (g.survival.home) {
        case Home::Band: return kPackYears;
        case Home::Camp: return kCampYears;
        case Home::Village: return std::max(0.9, way_store_years(g.way));
        default: return way_store_years(g.way);
    }
}

double survival_need(const Group &g, const LandYield &y, const SeasonWeather &w, int sy) {
    const Survival &h = g.survival;
    // Wool clothes keep out more of the cold (economy.h, kWoolWarmth).
    const double protection = (h.home == Home::Village ? 0.60 : h.insulated ? 0.44 : 0.12) + (h.fire ? 0.23 : 0.0) +
                              economy::kWoolWarmth * g.econ.wool_met * (g.econ.year->used[economy::kWool] + g.econ.last->used[economy::kWool] > 0.0 ? 1.0 : 0.0) +
                              felt_warmth(g);
    return 1.0 + 0.32 * cold(y, w, sy) * (1.0 - protection);
}

double survival_catch(const Group &g, const LandYield &y, const SeasonWeather &w, int sy,
                      std::array<double, economy::kKinds> *parts, double herd) {
    using namespace economy;
    constexpr double wild_season[] = {0.24, 0.33, 0.29, 0.14};
    constexpr double fish_season[] = {0.25, 0.28, 0.30, 0.17};
    constexpr double herd_season[] = {0.27, 0.31, 0.25, 0.17};
    const double chill = cold(y, w, sy);
    const double high_water = flood(y, w);
    std::array<double, kKinds> food{};
    food[kWild] = std::max(0.0, y.forage - y.forage_water) * g.animals.game * wild_season[sy] * forage_ratio(w.rain) * (1.0 - 0.32 * chill);
    const double open_water = 1.0 - (y.coast ? 0.30 : 0.48) * chill;
    food[kFish] = y.forage_water * g.animals.fishery * fish_season[sy] * open_water * (1.0 - 0.45 * high_water) * dawn_low_water(g, y, w);
    const bool mixed = g.plots.share > 0;
    const Way source = mixed ? g.plots.alternative : g.way;
    if (source == Way::Herding) {
        food[kWild] *= people::kGatherAlongside;
        food[kFish] *= people::kGatherAlongside;
        food[kLivestock] = y.herd * herd * g.animals.pasture * herd_season[sy] * season_food(y, Way::Herding, w).total *
                           (1.0 - 0.22 * chill);
    }
    const double total = std::accumulate(food.begin(), food.end(), 0.0);
    if (parts && total > 0.0)
        for (int k = 0; k < kKinds; ++k) (*parts)[k] = food[k] / total;
    return total;
}

double survival_hands(const Group &g, const LandYield &y, const SeasonWeather &w, int sy) {
    const bool mixed = g.plots.share > 0;
    const double high_water = flood(y, w);
    const double labour = mixed ? way_labour(g.plots.alternative) * g.population * hands_free(g) :
                          (g.way == Way::Farming ? 1.25 : way_labour(g.way)) * g.population * (1.0 - g.econ.craft);
    // Less food fits in a day's work when part of it goes to keeping warm or off the water.
    return labour * (0.25 + (sy == 3 ? -0.035 : 0.02)) / (survival_need(g, y, w, sy) + 0.14 * high_water) * hands_left(g);
}

// Richer land lets each hand gather more: a share of what the land offers beyond the hands' day counts.
double gathered(double offered, double hands) {
    return std::min(offered, hands + people::kLandHandShare * std::max(0.0, offered - hands));
}

double survival_gather(const Group &g, const LandYield &y, const SeasonWeather &w, int sy,
                       std::array<double, economy::kKinds> *parts, double herd) {
    const double total = survival_catch(g, y, w, sy, parts, herd);
    return (g.life->on ? 1.0 : 1 - g.plots.share) * gathered(total, survival_hands(g, y, w, sy));
}

void survival_prepare(Ctx &x, Group &g, const LandYield &y, const SeasonWeather &w, int sy) {
    Survival &h = g.survival;
    if (h.cache_cell >= 0) {
        const SeasonWeather away = x.world.season_weather(h.cache_cell, x.s.year_index(), x.s.season,
                                    x.s.season_start_years, x.s.season_end_years(), x.s.events);
        const double wet = flood(x.world.land(h.cache_cell), away);
        for (double &food : h.cache) food *= (1.0 - kSpoilCache) * (1.0 - 0.65 * wet);
        if (h.cached_food() < 0.01) {
            h.cache = {};
            h.cache_cell = -1;
        }
    }
    h.provision = Provision::None;
    if (!h.fire && fuel(x, g.cell, y, w) && invest(g, kHearthCost, 0.08)) {
        h.fire = true;
        record(x, g, RecordKind::Survival, "A hearth at " + town(g),
               "The band sets stones and tends a fire.", "They have fuel nearby and food enough to spare hands.",
               "The fire reduces the cost of cold seasons. Surplus fish and game can be smoked over it.");
    }
    if (!h.insulated && cold(y, w, sy) > 0.35 && invest(g, kInsulationCost, 0.08)) {
        h.insulated = true;
        record(x, g, RecordKind::Survival, "Shelters banked against the cold",
               "The band lines hides and packs earth around the shelters at " + town_in(g) + ".",
               "Cold had made it harder to find enough food and stay warm.",
               "The shelter cuts that cost as long as they stay here.");
    }
}

// A camp has come to be a lasting village: the record, the news and the hearth's own goals.
void village_founded(Ctx &x, const Group &g, const std::string &cause) {
    x.s.challenges.witness_event(challenges::Board::Hearth, g.id, g.cell, x.world);
    const std::string title = "A permanent village at " + town(g);
    record(x, g, RecordKind::Settled, title,
           "Durable homes and a larger food store go up around the hearth.", cause,
           "They carry more food through shortages here, but have more to lose if the land floods or fails.");
    news::Event ev;
    ev.kind = kInterruptSettled;
    ev.text = title;
    ev.has_place = true;
    ev.place = x.world.grid().center(g.cell);
    ev.group_id = g.id;
    ev.people_id = g.people;
    ev.people = g.population;
    ev.place_name = town(g);
    int villages = 0;
    for (const Group &o : x.s.groups) villages += o.survival.home == Home::Village;
    ev.first = villages <= 1 ? news::FirstScope::World : news::FirstScope::None;
    notify_event(x, std::move(ev));
}

void survival_finish(Ctx &x, Group &g, const LandYield &y, const SeasonWeather &w, int sy) {
    Survival &h = g.survival;
    const double n = g.population;
    const double water = flood(y, w);
    const double stored = g.stores / n;
    // Living Resources: only a herd they hold, or one that runs wild here, can be kept.
    bool wild_herd = false;
    const int herd_kind = !g.life->rules.ecology && h.mobile() && g.way == Way::Foraging ? usable_kind(x, g, true, &wild_herd) : -1;
    if (herd_kind >= 0 && mobile_way(y, kind_factor(x.world, g, herd_kind, g.cell, 2)) == Way::Herding && invest(g, 0.02, 0.11)) {
        tame(x, g, herd_kind, wild_herd, nullptr);
        g.way = Way::Herding;
        g.herd = static_cast<int8_t>(herd_kind);
        record(x, g, RecordKind::Survival, "The band keeps herds",
               "The band at " + town_in(g) + " feeds itself from the " + living::kind(herd_kind).name + " on the grass.",
               "Pasture offers more food here than what they gather.", "Animals can travel with the band.");
    }
    if (h.mobile() && water > 0.5 && !g.above_flood()) {
        h.work *= 1.0 - 0.65 * water;
        h.insulated = false;
        h.wintered = false;
    }
    const double pitch = g.life->rules.gradual ? dawn::kCampCost : kCampWork;
    if (h.home == Home::Band && water < 0.4 && (h.fire || h.insulated) && invest(g, pitch, g.life->rules.gradual ? 0.08 : 0.13)) {
        h.home = Home::Camp;
        h.work = pitch;
        h.provision = Provision::Stored;
        record(x, g, RecordKind::Survival, "A seasonal camp at " + town(g),
               "The band puts food in a raised store and anchors shelters around it.",
               "A surplus fed the people while they built. The ground stayed dry enough to keep supplies.",
               "They can keep more than they can carry, or leave the surplus behind and come back.");
    }
    if (!h.preserve && h.home >= Home::Camp && h.fire && stored > 0.19 &&
        g.econ.stock[economy::kWild] + g.econ.stock[economy::kFish] + g.econ.stock[economy::kLivestock] > n * 0.06) {
        h.preserve = true;
        h.provision = Provision::Stored;
        record(x, g, RecordKind::Survival, "Food smoked for the lean season",
               "The surplus at " + town_in(g) + " goes from the hearth to storage.",
               "They kept the fire going when more fish or game came in than the band could eat.",
               "Smoked food keeps longer, including in a cache the band leaves behind.");
    }
    if (sy == 3 && h.home == Home::Camp && !h.wintered && g.hunger < 0.06 && stored > 0.08) {
        h.wintered = true;
        record(x, g, RecordKind::Survival, "The camp weathers the lean season",
               "The people at " + town_in(g) + " came through the lean season with food left.",
               "The season's food and the camp's stores covered their needs.", "They can put work into staying here.");
    }
    if (g.life->rules.gradual) {
        dawn_settle(x, g, y, sy, water >= 0.35 && !g.above_flood());
        dawn_gardens(x, g, y, w, sy);
        return;
    }
    // Research only: once a year a camp weighs staying against moving on. Without the rounds rule it is only counted.
    const bool rounds = x.world.research_rules().rounds;
    mobility::Ledger &ledger = x.world.mobility;
    if (sy == 3 && h.home == Home::Camp && (rounds || ledger.on)) {
        const mobility::Choice c = weigh_settling(x, g, 0);
        if (rounds) g.rounds.write().choice = c;
        if (ledger.on) ++ledger.weighed[static_cast<size_t>(c)];
    }
    const double winter = cold(y, SeasonWeather{}, 3);
    const double building_cost = 0.075 * (1.0 + 0.65 * winter);
    const double winter_reserve = 0.25 + 0.31 * winter;
    if (h.home == Home::Camp && (!rounds || mobility::settles(g.rounds->choice)) && h.wintered && (water < 0.35 || g.above_flood()) && g.hunger < 0.06 &&
        (sy != 3 || winter < 0.50 || (h.fire && h.insulated)) && invest(g, building_cost, winter_reserve)) {
        h.work += 0.075;
        h.provision = Provision::Stored;
        if (h.work >= kVillageWork) {
            if (ledger.on) ++ledger.settled[static_cast<size_t>(rounds ? g.rounds->choice : weigh_settling(x, g, (sy + 1) % people::kSeasons))];
            h.home = Home::Village;
            village_founded(x, g, "A lean season proved the site could feed them, and later surpluses paid for foundations and storage.");
        }
    }

    // Start sowing after the site can keep enough of one harvest to reach
    // the next one. Villages can also live off fishing, gathering or herds.
    // Phase 3: a village that thrives on wild land with weirs or tended groves
    // keeps its way of life unless crowding or hunger pushes it to domesticate,
    // or (when it already carries seed) fields clearly outproduce its wild food.
    // Living Resources: only a crop they hold, or one that grows wild here, can be sown.
    const double rate = x.world.research_rules().plots;
    Plots &p = g.plots;
    if (sy == 3 && p.share > 0) {
        // Compare a year's receipts per assigned worker. Crowded ground also makes
        // reliable grain worth growing when a free gatherer could collect more.
        const double crop_return = g.last_harvest / (n * p.share);
        const double other_return = p.gathered / (n * (1 - p.share));
        p.last_food = g.last_harvest + p.gathered;
        p.gathered = 0;
        if (crop_return < 0.75 || !(g.tamed & living::kFood)) {
            p.skill *= 0.8;
            p.share = std::max(0.0, p.share * 0.8 - rate);
        } else {
            p.skill += 0.1 * (1 - p.skill);
            const double add = std::min(rate * p.efficiency(), 0.95 - p.share);
            if (add > 0 && crop_return >= 1 && (crop_return >= other_return || crowding(x.world, g) >= 0.85) &&
                invest(g, 0.35 * add, 0.24))
                p.share += add;
        }
        g.way = p.share >= 0.5 ? Way::Farming : p.alternative;
        if (p.share == 0) {
            p = {};
            g.last_harvest = 0;
        }
        return;
    }
    if (sy != 3 || h.home != Home::Village || g.way == Way::Farming || !h.wintered) return;
    const bool wild_way = g.way == Way::Foraging && (g.culture.uses(culture::kWeirs) || g.culture.uses(culture::kTendedWild) ||
                                                     g.culture.uses(culture::kGardens) || g.culture.uses(culture::kSmokeHouses));
    const double forage = y.forage + garden_food(y, g);
    if (wild_way && !(g.tamed & living::kFood) && !g.econ.hungry_year && forage >= n * 1.5) return;
    bool wild_crop = false;
    const int crop = usable_kind(x, g, false, &wild_crop);
    if (crop < 0) return;
    const double grain = y.fields * kind_factor(x.world, g, crop, g.cell, 0) + y.floodplain * kind_factor(x.world, g, crop, g.cell, 1);
    const double herd_food = y.herd * (g.way == Way::Herding ? living::herd_factor(x.world, g, g.cell) *
                                                                    (1.0 + culture::kMilk * g.culture.use[culture::kMilkFelt])
                                                              : 1.0);
    const double forage_bar = wild_way ? forage * 1.5 : y.forage * 0.7;
    if (grain > std::max(n * x.world.research_rules().sow_people, forage_bar) && grain > herd_food &&
        y.rain_mm * w.rain + (y.river ? 160.0 : 0.0) >= people::kDryFarmMinMm && invest(g, rate > 0 ? 0.35 * rate : 0.035, 0.24)) {
        tame(x, g, crop, wild_crop, nullptr);
        if (rate > 0) {
            p.alternative = g.way;
            p.share = rate;
        } else {
            g.way = Way::Farming;
        }
        g.first_crop = true;
        g.crop = static_cast<int8_t>(crop);
        const living::Kind &kd = living::kind(crop);
        record(x, g, RecordKind::Survival, "The first plots at " + town(g),
               std::string("The people save seed of the ") + kd.name + " and prepare plots for spring.",
               std::string(wild_crop ? "It grows wild here, and " : "They have it from their own people or their neighbours, and ") +
                   "the soil and water can support it; their stores can feed workers before harvest.",
               "They will gather alongside the first crop. Leaving now would cost them the crop.");
    }
}

void survival_harvest(Ctx &x, const Group &g, double grain) {
    if (x.s.cultivation || !(grain > 0.0)) return;
    x.s.cultivation = true;
    x.s.first_harvest_years = x.now;
    record(x, g, RecordKind::Harvest, "The first harvest",
           "The ripe crop at " + town_in(g) + " goes into their store.",
           "The seed they put in the ground had enough water and warmth to ripen.",
           "The crop feeds the people who raised it. Other bands still live on what their own land provides.");
    const Vec3 at = x.world.grid().center(g.cell);
    award(x, kEarnedFirstHarvest, "The people remember the first crop they raised and stored.", &at);
    news::Event ev;
    ev.kind = kInterruptHarvest;
    ev.text = "The first harvest";
    ev.has_place = true;
    ev.place = at;
    ev.group_id = g.id;
    ev.people_id = g.people;
    ev.people = g.population;
    ev.place_name = town(g);
    ev.first = news::FirstScope::World;
    notify_event(x, std::move(ev));
}

void survival_relocate(Ctx &x, Group &g, int cell) {
    Survival &h = g.survival;
    const bool rounds = x.world.research_rules().rounds;
    if (rounds) leave_camp(g, x.now);
    g.extent.clear();  // Towns and Cities: a place that moves leaves its footprint behind
    g.rank = 0;
    g.cell = cell;
    g.place = x.world.place_of(cell);
    g.site_rule = towns::kSiteRule;  // new ground, chosen as new places are
    g.toward = market_next_door(x.s, x.world.grid(), cell);
    g.peak = g.population;
    g.founded_years = x.now;
    g.way = g.way == Way::Herding ? mobile_way(x.world.land(cell), living::herd_factor(x.world, g, cell)) : Way::Foraging;
    g.plots = {};
    g.first_crop = false;
    g.grown = g.grown_natural = 0.0;
    econ_forget_crop(g);
    h.home = Home::Band;
    h.fire = h.insulated = h.wintered = false;
    h.work = 0.0;
    h.provision = Provision::None;
    if (rounds) reach_camp(g, x.now);
    dawn_arrived(x, g, nullptr);
    if (h.cache_cell == cell) {
        econ_follow(g);
        econ_recover_cache(g);
        h.provision = Provision::Recovered;
    }
    build_above_flood(x, g);
}

void survival_moves(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const int sy = (s.season_of_year() + 1) % people::kSeasons;
    if (std::none_of(s.groups.begin(), s.groups.end(), [](const Group &g) { return g.survival.mobile(); })) return;
    // Research only: a band on its rounds weighs the coming season wherever it is, by what a camp's range gives.
    const auto on_rounds = [&](const Group &g) { return world.research_rules().rounds && !mobility::settles(g.rounds->choice); };
    TakenLand taken = taken_land(s);  // kept as the bands move
    // Planetwide: the season's outlook at a cell is the same for every band
    // that weighs it, so each cell's is worked out once.
    std::unordered_map<int32_t, SeasonWeather> outlooks;
    const auto outlook = [&](int cell) -> const SeasonWeather & {
        auto it = outlooks.find(cell);
        if (it == outlooks.end())
            it = outlooks.emplace(cell, world.season_weather(cell, 0, 0, x.now, x.now + s.season_years, s.events, true)).first;
        return it->second;
    };
    // Simulation Pace: each band's search out from its camp, on the worker
    // threads. A band's camp and the ground's costs don't change before its
    // turn below (only its own move changes its camp), so each is the same as
    // searched in turn. Every cell reached, in the search's order, and its days.
    std::vector<int32_t> mover_of(s.groups.size(), -1);
    std::vector<int32_t> movers;
    for (size_t i = 0; i < s.groups.size(); ++i)
        if (s.groups[i].survival.mobile() && !s.groups[i].merged) {  // an aggregate's bands stay where they are
            mover_of[i] = static_cast<int32_t>(movers.size());
            movers.push_back(static_cast<int32_t>(i));
        }
    std::vector<std::vector<std::pair<int32_t, double>>> reach(movers.size());
    parallel_for(static_cast<int>(movers.size()), 64, [&](int begin, int end) {
        const SocietyWorld::ThreadSearch own(world);
        for (int m = begin; m < end; ++m) {
            // The society's usual foot travel costs account for which ridges and waters a band can cross.
            const std::vector<int32_t> &reached = world.search({s.groups[movers[m]].cell}, 12.0);
            reach[m].reserve(reached.size());
            for (const int32_t c : reached) reach[m].emplace_back(c, world.searched_cost(c));
        }
    }, 8);
    // Then the season's outlook at every cell a band could camp on, side by
    // side, and what each band would find at each: these read only the ground
    // and the band itself, which no other band's move changes. Which cells are
    // free, and a host's offer, are weighed in turn below.
    struct Camp {
        int32_t cell;
        double days, food, need, flood, cold, stored;
    };
    std::vector<int32_t> slot(static_cast<size_t>(world.grid().cell_count()), -1);
    std::vector<int32_t> camp_cells;
    for (const auto &r : reach)
        for (const auto &[c, days] : r)
            if (slot[c] < 0 && world.land(c).settle) {
                slot[c] = static_cast<int32_t>(camp_cells.size());
                camp_cells.push_back(c);
            }
    std::vector<SeasonWeather> camp_weather(camp_cells.size());
    parallel_for(static_cast<int>(camp_cells.size()), 64, [&](int begin, int end) {
        for (int j = begin; j < end; ++j)
            camp_weather[j] = world.season_weather(camp_cells[j], 0, 0, x.now, x.now + s.season_years, s.events, true);
    }, 64);
    std::vector<std::vector<Camp>> camps(movers.size());
    parallel_for(static_cast<int>(movers.size()), 64, [&](int begin, int end) {
        for (int m = begin; m < end; ++m) {
            const Group &g = s.groups[movers[m]];
            if (g.life->on) continue;  // (weighed in turn below, by the ground others work)
            Group traveller;
            traveller.population = g.population;
            traveller.survival.home = Home::Band;
            traveller.tamed = g.tamed;
            camps[m].reserve(reach[m].size());
            for (const auto &[cell, days] : reach[m]) {
                const LandYield &there = world.land(cell);
                if (!there.settle) continue;
                const SeasonWeather &weather = camp_weather[slot[cell]];
                const double herd = living::herd_factor(world, traveller, cell);
                traveller.way = g.way == Way::Herding ? mobile_way(there, herd) : Way::Foraging;
                double food = survival_gather(traveller, there, weather, sy, nullptr, herd);
                if (on_rounds(g))
                    food = std::min({food, round_food(traveller, there, weather, sy, herd, fresh_ground(g, there, cell, x.now), shores_of(there)),
                                     g.population * (0.25 * survival_need(traveller, there, weather, sy) + kPackYears)});
                camps[m].push_back(Camp{cell, days, food / g.population,
                                        survival_need(traveller, there, weather, sy), flood(there, weather),
                                        cold(there, weather, sy), stored_at(g, cell)});
            }
        }
    }, 8);
    for (size_t gi = 0; gi < s.groups.size(); ++gi) {
        Group &g = s.groups[gi];
        Survival &h = g.survival;
        if (!h.mobile() || g.merged) continue;
        const int here = g.cell;
        const LandYield &land = world.land(here);
        const SeasonWeather w = outlook(here);
        // Water high this season is a reason to leave even if the event expires before next season.
        const double water = std::max(flood(land, w), land.river ? std::clamp((g.season_river - 1.45) / 1.2, 0.0, 1.0) : 0.0);
        const double stores = g.stores / g.population;
        double land_food = (g.life->on ? dawn_camp_food(x, g, here, w, sy)
                                      : survival_gather(g, land, w, sy, nullptr, living::herd_factor(world, g, here))) / g.population;
        const double need = 0.25 * survival_need(g, land, w, sy);
        const bool rounds = on_rounds(g);
        int camps_here = 1;
        if (rounds)
            land_food = std::min({land_food, round_food(g, land, w, sy, living::herd_factor(world, g, here),
                                                       fresh_ground(g, land, here, x.now), shores_of(land), &camps_here) / g.population,
                                  need + survival_capacity(g)});
        const double shelter = h.work * 0.27 + (h.insulated ? 0.035 : 0.0) + (h.fire ? 0.024 : 0.0);
        const double risk = g.above_flood() ? 0.0 : water;
        const bool returning = h.cache_cell >= 0 && stored_at(g, h.cache_cell) > g.population * 0.06;
        const double chill = cold(land, w, sy);
        const bool exposed = risk > 0.25 || chill > 0.65;
        if (!rounds && land.settle && land_food + stores >= need * 1.15 && !returning && !exposed &&
            g.hunger < 0.12)
            continue;
        const double crop = g.way == Way::Farming ? std::min(0.25, g.grown / g.population + 0.13) : 0.0;
        const double stay = land.settle ? land_food + stores - need + shelter + crop - 0.26 * risk - 0.12 * chill : -1.0;
        const double can_cache = h.home == Home::Camp && h.cache_cell < 0 && risk < 0.30
                                     ? std::max(0.0, stores - kPackYears) * (h.preserve ? 0.75 : 0.45) : 0.0;
        double best = stay + 0.035;
        int target = here;
        auto pact = std::find_if(s.projects.begin(), s.projects.end(), [&](const auto &p) {
            return p.kind == Society::RefugeCompact && p.a == g.id && p.reading == 0;
        });
        Group *host = pact == s.projects.end() ? nullptr : s.group(pact->site);
        if (host && (host->survival.mobile() || host->population <= 0.0 || host->hunger > 0.1)) host = nullptr;
        if (host && host->people != g.people) {
            const int a = std::min(host->people, g.people), b = std::max(host->people, g.people);
            if (std::none_of(s.contacts.begin(), s.contacts.end(), [&](const auto &c) {
                    return c.a == a && c.b == b && c.current && !c.war &&
                           x.now - c.last_raid_years >= peoples::kRaidYears;
                })) host = nullptr;
        }
        const double aid = host ? std::max(0.0, std::min({g.population * 0.125, host->econ.stock[economy::kGrain],
                                                       host->stores - 0.75 * host->population})) : 0.0;
        auto offered_near = [&](int cell) {
            if (aid <= 0.0) return false;
            const auto &grid = world.grid();
            for (int e = grid.neighbor_begin(host->cell); e < grid.neighbor_end(host->cell); ++e)
                if (grid.neighbor(e) == cell) return true;
            return false;
        };
        double target_days = 0.0;
        if (g.life->on)
            for (const auto &[cell, days] : reach[mover_of[gi]]) {
                const LandYield &there = world.land(cell);
                if (cell == here || !there.settle || taken.holds(cell) || !(dawn_knows(x, g, cell) || offered_near(cell))) continue;
                const SeasonWeather &weather = outlook(cell);
                camps[mover_of[gi]].push_back(Camp{cell, days, dawn_camp_food(x, g, cell, weather, sy) / g.population,
                                                   survival_need(g, there, weather, sy), flood(there, weather), cold(there, weather, sy), stored_at(g, cell)});
            }
        taken.release(here);  // their own camp doesn't stand in their way
        for (const Camp &c : camps[mover_of[gi]]) {
            if (c.cell == here || taken.holds(c.cell)) continue;
            const double score = c.food + std::min(stores, kPackYears) + can_cache + c.stored / g.population -
                                 0.25 * c.need - 0.26 * c.flood - 0.12 * c.cold - 0.006 * c.days +
                                 (offered_near(c.cell) ? aid / g.population : 0.0) +
                                 (rounds ? mobility::kShelterWorth * camp_standing(g, c.cell, x.now) : 0.0);
            // Among settled people who sow, a camp grows into a village: it needs the country a village does,
            // unless a host has asked them in or their own cache waits there.
            if (score > best && (!taken.established || g.life->rules.branch || c.stored > 0.0 || (rounds && camp_standing(g, c.cell, x.now) > 0.0) || offered_near(c.cell) ||
                                 open_to_settlers(world, taken, c.cell))) {
                best = score;
                target = c.cell;
                target_days = c.days;
            }
        }
        taken.take(target);
        if (target == here) {
            if (rounds) use_ground(g, camps_here);
            continue;
        }
        const bool welcomed = offered_near(target);
        const double travel = welcomed ? target_days : 0.0;
        const double recovered = stored_at(g, target);
        const std::string from = g.place;
        const bool had_camp = h.home == Home::Camp;
        const bool had_preservation = h.preserve;
        // Move with only what can be carried. A dry, prepared camp can hold
        // the rest, provided it does not replace a cache the band still uses.
        const double excess = std::max(0.0, g.stores - kPackYears * g.population);
        double left = 0.0;
        if (excess > 0.0 && had_camp && risk < 0.30 && h.cache_cell < 0) {
            left = econ_cache_food(g, excess * (had_preservation ? 1.0 : 0.65));
            if (left > 0.0) h.cache_cell = here;
        }
        econ_take(g, excess - left, false);
        survival_relocate(x, g, target);
        dawn_moved(x, g, here, false);
        if (world.mobility.on) {
            ++world.mobility.moves;
            world.mobility.returns += recovered > 0.0 || g.rounds->returned;
        }
        if (welcomed) {
            double &grain = host->econ.stock[economy::kGrain];
            host->econ.flow.write().imported_stock[economy::kGrain] *= (grain - aid) / grain;
            grain -= aid;
            host->stores -= aid;
            host->econ.year.write().out[economy::kGrain] += aid;
            g.econ.stock[economy::kGrain] += aid;
            g.econ.flow.write().imported_stock[economy::kGrain] += aid;
            g.econ.year.write().in[economy::kGrain] += aid;
            g.stores += aid;
            pact->reading = 1;
            RecordEntry e;
            e.kind = RecordKind::Moved;
            e.years = x.now;
            e.title = "The displaced find refuge";
            e.text = "The band from " + from + " chose a camp near " + town(*host) + " after about " +
                     mana_text(travel) + " days on foot. Its hosts provided " + mana_text(aid * 12.0) +
                     " person-months of grain.";
            e.cause_record = pact->record;
            e.has_place = true;
            e.place = world.grid().center(target);
            s.add(e);
        }
        if (left > 0.0)
            record(x, g, RecordKind::Survival, "A cache left at " + from,
                   "The band leaves " + months_words(left / g.population) + " in the raised store.",
                   "They could carry only part of their supplies.", "The band can return for it before it spoils.", here);
        record(x, g, RecordKind::Moved, recovered > 0.0 ? "The band returns to its cache" : "The band moves camp",
               "The band leaves " + from + " for " + g.place + ".",
               recovered > 0.0 ? "The cache still holds " + months_words(recovered / g.population) + "." :
               risk > 0.25 ? "High water threatened their camp and the stores they could keep there." :
               cold(land, w, sy) > 0.40 ? "Cold and the coming season's food made the other site safer." :
               "The next season offered more food there, after allowing for travel and what they could carry.",
               "They put portable shelters up at the new site.");
        // Only one band can occupy a district. Someone else's cache remains
        // their property, and is available once the district is free again.
        firsts_for(x, g);
    }
}

}  // namespace detail
}  // namespace societas
