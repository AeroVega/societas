#include "society_internal.h"
#include "societas/sim/coast.h"
#include "societas/sim/living.h"

#include <algorithm>
#include <cmath>

// Research only: societas/sim/mobility.h says what the two rules are, docs/sprints/before-the-village.md why.
namespace societas::detail {

using namespace mobility;

namespace {

// What one camp's range gives, as land: `ground` ranges of wild food and pasture, `shores` of water.
LandYield camp_range(const LandYield &y, double ground, double shores) {
    LandYield r = y;
    const double area = std::max(y.area_km2, 1.0);
    r.forage_water = y.forage_water * std::min(1.0, kWaterKm2 / area) * shores;
    r.forage = std::max(0.0, y.forage - y.forage_water) * std::min(1.0, kWildKm2 / area) * ground + r.forage_water;
    r.herd = y.herd * std::min(1.0, kHerdKm2 / area) * ground;
    return r;
}

struct Year {
    double shortage = 0.0;  // of what they need in a year like this, once it repeats (years of food a head)
    double surplus = 0.0;
};

// The second of two like years: what a place or a round gives when it is all they have.
template <class Food> Year repeated(double stores, double room, double n, int next, Food food) {
    Year out;
    for (int i = 0; i < 2 * people::kSeasons; ++i) {
        const auto [got, need] = food((next + i) % people::kSeasons);
        stores += got / n - need;
        if (i >= people::kSeasons) {
            out.shortage += std::max(0.0, -stores);
            out.surplus += got / n - need;
        }
        stores = std::clamp(stores, 0.0, room);
    }
    return out;
}

// The crop is worth a village here: survival_finish's own tests for sowing.
bool fields_feed(Ctx &x, const Group &g, bool held_only) {
    bool wild = false;
    const int crop = usable_kind(x, g, false, &wild);
    if (crop < 0 || (held_only && wild)) return false;
    const LandYield &y = x.world.land(g.cell);
    const double grain = y.fields * kind_factor(x.world, g, crop, g.cell, 0) + y.floodplain * kind_factor(x.world, g, crop, g.cell, 1);
    return grain > std::max(g.population * x.world.research_rules().sow_people, 0.7 * y.forage) &&
           y.rain_mm + (y.river ? 160.0 : 0.0) >= people::kDryFarmMinMm;
}

// Camps an ordinary season takes, over the number they manage without strain.
double strain(const LandYield &y, double n, bool herds) {
    const LandYield r = camp_range(y, kFreshSeasons, 1.0);
    const double camp = r.forage + (herds ? r.herd : 0.0);
    return camp > 0.0 ? n / (camp * kEasyCamps) : 1e9;
}

}  // namespace

double round_food(const Group &g, const LandYield &y, const SeasonWeather &w, int sy, double herd, double fresh, double shores,
                  int *camps) {
    const double ground = survival_catch(g, camp_range(y, 1.0, 0.0), w, sy, nullptr, herd);
    const double shore = survival_catch(g, camp_range(y, 0.0, 1.0), w, sy, nullptr, herd);
    const double hands = survival_hands(g, y, w, sy);
    double best = 0.0;
    for (int k = 1; k <= kMostCamps; ++k) {
        const double untouched = std::min<double>(k, fresh);
        const double got = gathered(ground * (kFreshSeasons * untouched + (k - untouched)) + shore * std::min<double>(k, shores),
                                    hands * (1.0 - k * kMoveDays / kDaysInSeason));
        if (got <= best) continue;
        best = got;
        if (camps) *camps = k;
    }
    return best;
}

double fresh_ground(const Group &g, const LandYield &y, int cell, double now) {
    double used = 0.0;
    if (cell == g.cell) used = g.rounds->used;
    else if (const KnownCamp *c = g.rounds->at(cell)) used = c->used * std::max(0.0, 1.0 - (now - c->left));
    return std::max(0.0, y.area_km2 / kDiscKm2 - used);
}

double shores_of(const LandYield &y) { return std::max(1.0, y.area_km2 / kWaterKm2); }

void use_ground(Group &g, int camps) {
    g.rounds.write().used = g.rounds->used * (1.0 - 1.0 / kFreshSeasons) + camps;  // a year's growth comes back over the year
}

Choice weigh_settling(Ctx &x, const Group &g, int next) {
    SocietyWorld &world = x.world;
    const LandYield y = worked_land(world.land(g.cell), g);
    if (!(y.river || y.lake_shore) && y.rain_mm * kLeanRain < kLeastRainMm) return Choice::Dry;
    if (living::knows_farming(g) && fields_feed(x, g, true)) return Choice::KnownFields;

    const double n = g.population;
    const double herd = living::herd_factor(world, g, g.cell);
    SeasonWeather lean;
    lean.rain = lean.rain_natural = lean.river = lean.river_natural = kLeanRain;
    lean.warm_c = lean.warm_natural_c = kLeanWarmC;
    Group resident = g, mover = g;
    resident.survival.home = Home::Village;
    resident.survival.fire = true;
    mover.survival.home = Home::Camp;
    mover.survival.fire = true;
    const LandYield here = camp_range(y, 1.0, 1.0);
    const auto stay = [&](const SeasonWeather &w) {
        return repeated(g.stores / n, survival_capacity(resident), n, next, [&](int sy) {
            return std::pair<double, double>{survival_gather(resident, here, w, sy, nullptr, herd), 0.25 * survival_need(resident, y, w, sy)};
        });
    };
    Group band = g;
    band.survival.home = Home::Band;
    const Year round = repeated(g.stores / n, survival_capacity(band), n, next, [&](int sy) {
        return std::pair<double, double>{round_food(mover, y, {}, sy, herd, kMostCamps, kMostCamps), 0.25 * survival_need(mover, y, {}, sy)};
    });
    const Year staying = stay({});
    if (staying.shortage > 0.0) {
        if (round.shortage <= 0.0) return Choice::LeanSeason;
        return fields_feed(x, g, false) ? Choice::Packed : Choice::NoGround;
    }
    if (stay(lean).shortage > 0.0) return Choice::LeanYear;
    // More than the engine's own prudent margin is no reason to go or to stay.
    const double margin = people::kPrudentSurplus - 1.0;
    const double gain = std::min(round.surplus, margin) - std::min(staying.surplus, margin);
    return round.shortage <= 0.0 && gain > kShelterWorth * g.survival.work ? Choice::Better : Choice::Food;
}

void leave_camp(Group &g, double now) {
    Rounds &r = g.rounds.write();
    r.choice = Choice::None;
    r.returned = false;
    const double used = r.used;
    r.used = 0.0;
    if (g.survival.home != Home::Camp) return;
    KnownCamp *slot = nullptr;
    for (KnownCamp &c : r.camps)
        if (c.cell == g.cell) slot = &c;
    if (!slot)
        slot = &*std::min_element(r.camps.begin(), r.camps.end(), [](const KnownCamp &a, const KnownCamp &b) {
            return (a.cell < 0 ? -1e18 : a.left) < (b.cell < 0 ? -1e18 : b.left);
        });
    *slot = {g.cell, g.survival.work, now, g.survival.wintered, used};
}

double camp_standing(const Group &g, int cell, double now) {
    const KnownCamp *c = g.rounds->at(cell);
    if (!c) return 0.0;
    const double work = c->work * std::pow(kCampKeeps, std::max(0.0, now - c->left));
    return work >= kCampGone ? work : 0.0;
}

void reach_camp(Group &g, double now) {
    if (const KnownCamp *c = g.rounds->at(g.cell)) g.rounds.write().used = c->used * std::max(0.0, 1.0 - (now - c->left));
    const double work = camp_standing(g, g.cell, now);
    if (work <= 0.0) return;
    g.survival.home = Home::Camp;
    g.survival.work = work;
    g.survival.wintered = g.rounds->at(g.cell)->wintered;
    g.rounds.write().returned = true;
}

void part_bands(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    Ledger &ledger = world.mobility;
    const auto tell = [&](Part p) {
        if (ledger.on) ++ledger.parted[static_cast<size_t>(p)];
    };
    const size_t n_groups = s.groups.size();
    TakenLand taken = taken_land(s);
    const auto open = [&](int c) { return !taken.holds(c) && (!taken.established || open_to_settlers(world, taken, c)); };
    for (size_t i = 0; i < n_groups; ++i) {
        Group &g = s.groups[i];
        if (!g.survival.mobile() || g.merged || !(g.population > 0.0)) continue;
        const double n = g.population, leaving = n * kDaughterShare;
        if (leaving < kLeastBand || n - leaving < kLeastBand) { tell(Part::Few); continue; }
        if (x.now - g.rounds->parted_years < people::kSplitCooldownYears || x.now < g.rounds->look_years) { tell(Part::Cooling); continue; }
        const bool herds = g.way == Way::Herding;
        const LandYield &home = world.land(g.cell);
        const double here = strain(home, n, herds);
        // Food for the way at half as much again as at rest, and a month in hand for those who stay.
        const auto fare = [](double days) { return 1.5 * days / 365.0; };
        if (g.hunger >= 0.06 || g.stores < n * 0.08) { tell(Part::Unready); continue; }
        const bool pressed = here >= 1.0;
        const double as_good = kAsGood * strain(home, leaving, herds);
        int best = -1;
        double best_score = 0.0, best_days = 0.0;
        bool ground = false, free = false, feeds = false;
        for (const int32_t c : world.search({g.cell}, kRound)) {
            const LandYield &y = world.land(c);
            if (c == g.cell || !y.settle) continue;
            ground = true;
            if (!open(c)) continue;
            free = true;
            const double days = world.searched_cost(c), there = strain(y, leaving, herds);
            if (std::max(y.forage, herds ? y.herding() : 0.0) < 1.5 * leaving || there > 1.0) continue;
            feeds = true;
            if (there >= here || (!pressed && there > as_good) || g.stores < n * (0.08 + fare(days))) continue;
            const double score = (1.0 - days / (1.5 * kRound)) / there;
            if (score > best_score || (score == best_score && c < best)) {
                best_score = score;
                best = c;
                best_days = days;
            }
        }
        if (best < 0) {
            g.rounds.write().look_years = x.now + kLookAgain;
            tell(feeds ? Part::NoBetter : free ? Part::Poor : ground ? Part::Taken : Part::Unreachable);
            // Land they could have lived on, in sight of the engine's near shore and off their own landmass.
            if (ledger.on) {
                const int32_t mass = world.landmass(g.cell);
                const int rings = static_cast<int>(culture::kNearShoreKm / cell_spacing_km(world.grid(), world.radius_km())) + 1;
                for (const int c : world.rings(g.cell, rings)) {
                    const LandYield &y = world.land(c);
                    if (y.settle && world.landmass(c) != mass && y.forage >= 1.5 * leaving && strain(y, leaving, herds) <= 1.0 &&
                        open(c)) {
                        ++ledger.sea_blocked;
                        break;
                    }
                }
            }
            continue;
        }
        tell(pressed ? Part::Pressure : Part::Opportunity);
        taken.take(best);
        x.story_chosen = x.story_shunned = -1;
        const bool sea = world.landmass(best) != world.landmass(g.cell);
        g.last_split_years = x.now;
        Group &d = found_group(x, s.groups[i], best, kDaughterShare, x.now);
        // They eat on the way, and carry no more than a band can: the rest stays in the parent's camp.
        const double eaten = std::min(d.stores, fare(best_days) * d.population);
        econ_take(d, eaten, false);
        const double most = survival_capacity(d) * d.population;
        if (d.stores > most) {
            Group &from = s.groups[i];
            const double share = (d.stores - most) / d.stores, back = d.stores * share;
            const auto start = from.econ.flow->season_start_stock;
            econ_split(d, from, share);
            from.econ.flow.write().season_start_stock = start;
            d.stores -= back;
            from.stores += back;
        }
        if (ledger.on) {
            ledger.provisions += eaten;
            ledger.sea_parted += sea;
            ledger.daughters.push_back(d.id);
        }
        d.rounds.write().parted_years = s.groups[i].rounds.write().parted_years = x.now;
        const Group copy = d;
        firsts_for(x, copy);
    }
}

void watch_season(const Society &s, SocietyWorld &world) {
    Ledger &m = world.mobility;
    m.visits.resize(static_cast<size_t>(world.regions().cell_count()));
    for (Ledger::Visit &v : m.visits) v.here = false;
    for (const Group &g : s.groups) {
        if (!(g.population > 0.0) || g.cell < 0) continue;
        const size_t home = g.survival.home == Home::Band ? 0 : g.survival.home == Home::Village ? 3 : g.rounds->returned ? 2 : 1;
        m.people_years[home] += 0.25 * g.population;
        m.visits[static_cast<size_t>(world.region_of(g.cell))].here = true;
    }
    for (Ledger::Visit &v : m.visits) {
        if (!v.here) {
            v.run = 0;
            continue;
        }
        ++v.seasons;
        v.arrivals += v.run == 0;
        v.longest = std::max(v.longest, ++v.run);
    }
}

}  // namespace societas::detail
