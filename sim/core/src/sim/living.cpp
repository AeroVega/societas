// Living Resources (sim/living.h): the wild ancestors of crops and herds,
// their native areas, taming, spread along trade, and the power that lets
// one cross into new land.
#include "societas/sim/living.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

#include "societas/sim/powers.h"
#include "societas/sim/society.h"
#include "society_internal.h"

namespace societas {

using namespace detail;

namespace living {

namespace {

// Yields are against the land's own (people.h): each kind's best use is 1, as the one
// crop of the game before Living Resources was; the others less.
// name, wild, role, animal, fields, floodplain, herd, draught,
// temperature lo0 lo1 hi1 hi0 (C, annual mean), rain lo0 lo1 hi1 hi0 (mm a year).
const Kind kKindTable[kKinds] = {
    {"cool-country grain", "a wild grass with heavy, brittle seed heads", "a cereal of cool and dry-summer lands", false,
     1.0, 1.0, 0.0, false, -1.0, 5.0, 16.0, 22.0, 200.0, 300.0, 900.0, 1500.0},
    {"hot-country grain", "a tall wild grass that ripens in the heat", "a drought-hardy cereal of hot lands", false,
     0.9, 0.9, 0.0, false, 10.0, 16.0, 28.0, 33.0, 200.0, 350.0, 1000.0, 1700.0},
    {"marsh grain", "a wild grass of warm marshes and flooded ground", "a cereal of wet, warm land and floodplains", false,
     1.0, 1.0, 0.0, false, 12.0, 18.0, 30.0, 34.0, 800.0, 1300.0, 4000.0, 6000.0},
    {"root crop", "a wild vine with a swollen, starchy root", "a root crop of the wet tropics", false,
     1.0, 0.7, 0.0, false, 4.0, 12.0, 27.0, 31.0, 700.0, 1100.0, 4000.0, 6000.0},
    {"hill flock", "small wild goats and sheep of rough, dry hills", "milk and wool on dry hills", true,
     0.0, 0.0, 0.9, false, -6.0, 0.0, 22.0, 30.0, 120.0, 200.0, 800.0, 1400.0},
    {"great grazer", "a great wild ox of open grassland", "milk, meat and a plough's draught", true,
     0.0, 0.0, 1.0, true, -2.0, 4.0, 26.0, 32.0, 250.0, 400.0, 1300.0, 2000.0},
    {"cold-country herd", "a wild deer that crosses the cold grassland in great herds", "milk, meat and hides in the cold", true,
     0.0, 0.0, 0.8, false, -16.0, -10.0, 4.0, 10.0, 100.0, 180.0, 900.0, 1500.0},
    {"garden plants", "the land's own seeds, roots and greens", "lesser crops any settled people may come to tend", false,
     0.65, 0.65, 0.0, false, -2.0, 6.0, 30.0, 36.0, 250.0, 450.0, 4000.0, 7000.0},
};

double smooth01(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}

// 0 outside lo0..hi0, 1 within lo1..hi1, smooth between.
double band(double v, double lo0, double lo1, double hi1, double hi0) {
    return smooth01((v - lo0) / std::max(1e-9, lo1 - lo0)) * (1.0 - smooth01((v - hi1) / std::max(1e-9, hi0 - hi1)));
}

double cell_km(const SocietyWorld &world) { return std::sqrt(4.0 * kPi / world.grid().cell_count()) * world.radius_km(); }

std::string label(const Group &g) { return g.name.empty() ? g.place : g.name; }

}  // namespace

const Kind &kind(int k) { return kKindTable[std::clamp(k, 0, kKinds - 1)]; }

// A kind's best on a cell, times its yield, for the kinds in `bits`.
double best_factor(SocietyWorld &world, uint8_t bits, int cell, int which) {
    double best = 0.0;
    for (int k = 0; k < kKinds; ++k) {
        if (!((bits >> k) & 1u)) continue;
        const Kind &kd = kind(k);
        const double y = which == 0 ? kd.field_yield : which == 1 ? kd.flood_yield : kd.herd_yield;
        if (y <= 0.0) continue;
        const double f = fit_at(world, k, cell);
        if (f < kUseFit) continue;
        best = std::max(best, y * fit_share(f));
    }
    return best;
}

int best_kind(SocietyWorld &world, uint8_t bits, int cell, bool animal) {
    int best = -1;
    double best_v = 0.0;
    const LandYield &y = world.land(cell);
    for (int k = 0; k < kKinds; ++k) {
        if (!((bits >> k) & 1u) || is_animal(k) != animal) continue;
        const double f = fit_at(world, k, cell);
        if (f < kUseFit) continue;
        const Kind &kd = kind(k);
        const double v = (animal ? kd.herd_yield : y.fields * kd.field_yield + y.floodplain * kd.flood_yield + 1e-6) * fit_share(f);
        if (v > best_v) {
            best_v = v;
            best = k;
        }
    }
    return best;
}


double fit(int k, double temp_c, double rain_mm, bool floodplain) {
    const Kind &kd = kind(k);
    const double t = band(temp_c, kd.temp_lo0, kd.temp_lo1, kd.temp_hi1, kd.temp_hi0);
    double r = band(rain_mm, kd.rain_lo0, kd.rain_lo1, kd.rain_hi1, kd.rain_hi0);
    // A river's floods water a crop whatever the rain; the marsh grain wants them.
    if (floodplain && !kd.animal) r = std::max(r, k == kMarshGrain ? 1.0 : 0.85);
    return t * r;
}

double fit_at(SocietyWorld &world, int k, int cell) {
    const LandYield &y = world.land(cell);
    if (!y.land) return 0.0;
    return fit(k, y.temp_c, y.rain_mm, y.floodplain > 0.0);
}

// --- Saves -----------------------------------------------------------------------------------------

void State::save(ByteWriter &w, const std::vector<Group> &groups) const {
    w.put<uint8_t>(placed ? 1 : 0);
    w.put(static_cast<uint32_t>(ranges.size()));
    for (const Range &r : ranges) {
        w.put(r.kind);
        w.put(r.cell);
        w.put(r.radius_km);
        w.put(r.years);
        w.put(r.from);
        w.put(r.record);
        w.put(r.living_before);
        w.put<uint8_t>(r.told ? 1 : 0);
    }
    w.put(static_cast<uint32_t>(firsts.size()));
    for (const FirstTame &f : firsts) {
        w.put(f.kind);
        w.put(f.cell);
        w.put(f.group);
        w.put(f.people);
        w.put(f.years);
    }
    w.put(static_cast<uint32_t>(groups.size()));
    for (const Group &g : groups) w.put(g.tamed);
}

bool State::load(ByteReader &r, int cells, std::vector<Group> &groups) {
    uint8_t p = 0;
    uint32_t n = 0;
    if (!r.get(p) || p > 1 || !r.get(n) || n > kKinds * kMaxHearths + kMaxSpreads) return false;
    placed = p != 0;
    ranges.assign(n, Range{});
    for (size_t i = 0; i < ranges.size(); ++i) {
        Range &x = ranges[i];
        uint8_t told = 0;
        if (!r.get(x.kind) || x.kind < 0 || x.kind >= kWildKinds || !r.get(x.cell) || x.cell < 0 || x.cell >= cells ||
            !r.get(x.radius_km) || !std::isfinite(x.radius_km) || x.radius_km <= 0.0f || x.radius_km > 5000.0f || !r.get(x.years) ||
            !std::isfinite(x.years) || !r.get(x.from) || x.from >= static_cast<int32_t>(i) || x.from < -1 || !r.get(x.record) ||
            !r.get(x.living_before) || x.living_before < 0 || !r.get(told) || told > 1)
            return false;
        x.told = told != 0;
    }
    if (!r.get(n) || n > kKinds) return false;
    firsts.assign(n, FirstTame{});
    for (FirstTame &f : firsts)
        if (!r.get(f.kind) || f.kind < 0 || f.kind >= kKinds || !r.get(f.cell) || f.cell < 0 || f.cell >= cells || !r.get(f.group) ||
            !r.get(f.people) || !r.get(f.years) || !std::isfinite(f.years))
            return false;
    if (!r.get(n) || n != groups.size()) return false;
    for (Group &g : groups)
        if (!r.get(g.tamed) || (g.tamed & ~kAll)) return false;
    wild.clear();
    wild_ranges = static_cast<size_t>(-1);
    return true;
}

// --- Native areas ----------------------------------------------------------------------------------

void place_ranges(State &st, SocietyWorld &world, double now, int home_cell, const std::vector<int32_t> &bands) {
    st.ranges.clear();
    st.firsts.clear();
    st.placed = true;
    st.wild_ranges = static_cast<size_t>(-1);
    if (!world.ready()) return;
    const HexGrid &grid = world.grid();
    const int n = grid.cell_count();
    const uint64_t seed = world.seed() ^ 0x11F1A7E5ull;
    // Land cells and their climate once.
    std::vector<int32_t> land;
    land.reserve(static_cast<size_t>(n) / 3);
    for (int c = 0; c < n; ++c)
        if (world.height_m(c) > 0.0) land.push_back(c);
    // The homeland's own: the land that bred tool users has the wild plant
    // that would feed most on its fields, growing where they live.
    int home_kind = -1, home_at = -1;
    if (home_cell >= 0 && home_cell < n) {
        double feeds[kFirstAnimal] = {};
        const int reach = static_cast<int>(std::ceil(kHomeLandKm / cell_km(world)));
        for (const int32_t c : world.rings(home_cell, reach)) {
            const LandYield &y = world.land(c);
            if (!y.land || !y.settle || world.distance_km(home_cell, c) > kHomeLandKm) continue;
            for (int k = 0; k < kFirstAnimal; ++k) {
                const double f = fit_at(world, k, c);
                if (f >= kWildFit) feeds[k] += fit_share(f) * (y.fields * kind(k).field_yield + y.floodplain * kind(k).flood_yield);
            }
        }
        // One that grows wild at the start and where every band lives first;
        // failing that, the best near it.
        auto grows_at_start = [&](int k) {
            if (fit_at(world, k, home_cell) < kWildFit) return false;
            for (const int32_t c : bands)
                if (fit_at(world, k, c) < kWildFit) return false;
            return true;
        };
        for (int pass = 0; pass < 2 && home_kind < 0; ++pass)
            for (int k = 0; k < kFirstAnimal; ++k)
                if (feeds[k] > 0.0 && (pass == 1 || grows_at_start(k)) && (home_kind < 0 || feeds[k] > feeds[home_kind]))
                    home_kind = k;
        // Its hearth: at the start where it thrives there, or else where it fits
        // best near the start, the nearer the better.
        double best_v = -1.0;
        const int near = static_cast<int>(std::ceil(kHomeHearthKm / cell_km(world)));
        if (home_kind >= 0 && fit_at(world, home_kind, home_cell) >= kHearthFit) home_at = home_cell;
        else if (home_kind >= 0)
            for (const int32_t c : world.rings(home_cell, near)) {
                const double d = world.distance_km(home_cell, c);
                if (d > kHomeHearthKm || world.height_m(c) <= 0.0) continue;
                const double v = fit_at(world, home_kind, c) * (1.0 - 0.5 * d / kHomeHearthKm);
                if (v > best_v) {
                    best_v = v;
                    home_at = c;
                }
            }
        if (home_at < 0) home_kind = -1;
    }
    for (int k = 0; k < kWildKinds; ++k) {
        const double u = unit(key_of(seed, 0xC0u, static_cast<uint64_t>(k), 0));
        const int hearths = u < 0.15 ? 0 : u < 0.55 ? 1 : u < 0.85 ? 2 : 3;
        std::vector<int32_t> chosen;
        if (k == home_kind) {
            chosen.push_back(home_at);
            Range r;
            r.kind = k;
            r.cell = home_at;
            r.radius_km = static_cast<float>(kRangeMinKm + (kRangeMaxKm - kRangeMinKm) * unit(key_of(seed, 0x40A1u, static_cast<uint64_t>(k), 0)));
            r.years = static_cast<float>(now);
            st.ranges.push_back(r);
        }
        for (int h = static_cast<int>(chosen.size()); h < hearths; ++h) {
            // Weighted by fit, one draw per cell (the largest u^(1/fit) wins): order-free.
            int best = -1;
            double best_key = -std::numeric_limits<double>::infinity();
            for (const int32_t c : land) {
                const double f = fit(k, world.normal_temp(c), world.normal_rain(c), false);
                if (f < kHearthFit) continue;
                bool near = false;
                for (const int32_t o : chosen) near = near || world.distance_km(c, o) < kHearthApartKm;
                if (near) continue;
                const double v = unit(key_of(seed, 0xBEu ^ (static_cast<uint64_t>(k) << 8), static_cast<uint64_t>(h), static_cast<uint64_t>(c)));
                const double key = std::log(std::max(v, 1e-300)) / f;
                if (key > best_key) {
                    best_key = key;
                    best = c;
                }
            }
            if (best < 0) break;
            chosen.push_back(best);
            Range r;
            r.kind = k;
            r.cell = best;
            r.radius_km = static_cast<float>((kRangeMinKm + (kRangeMaxKm - kRangeMinKm) *
                                                               unit(key_of(seed, 0x4AD1u, static_cast<uint64_t>(k), static_cast<uint64_t>(h)))) *
                                             (is_animal(k) ? kAnimalRange : 1.0));
            r.years = static_cast<float>(now);
            st.ranges.push_back(r);
        }
    }
}

void sync_living(Society &s, SocietyWorld &world, double now) {
    if (!world.ready()) return;
    State &st = s.living;
    const bool fresh = !st.placed && !s.groups.empty();
    if (fresh) place_ranges(st, world, now, world.grid().cell_at(world.home()));
    const int n = world.grid().cell_count();
    if (st.wild.size() != static_cast<size_t>(n) || st.wild_generation != world.generation() || st.wild_ranges != st.ranges.size()) {
        st.wild.assign(static_cast<size_t>(n), 0);
        const double km = living::cell_km(world);
        for (const Range &r : st.ranges) {
            if (r.cell < 0 || r.cell >= n) continue;
            const int reach = static_cast<int>(std::ceil(r.radius_km / km)) + 1;
            for (const int32_t c : world.rings(r.cell, reach)) {
                if (world.distance_km(r.cell, c) > r.radius_km) continue;
                if (fit_at(world, r.kind, c) >= kWildFit) st.wild[static_cast<size_t>(c)] |= static_cast<uint8_t>(1u << r.kind);
            }
        }
        st.wild_generation = world.generation();
        st.wild_ranges = st.ranges.size();
    }
    // A game from before Living Resources: each farming or herding group
    // holds the kinds its land takes, as if they had spread to it already.
    if (fresh)
        for (Group &g : s.groups) {
            if (g.way == Way::Foraging) continue;
            for (int k = 0; k < kKinds; ++k)
                if ((g.way == Way::Farming || is_animal(k)) && fit_at(world, k, g.cell) >= kUseFit) g.tamed |= static_cast<uint8_t>(1u << k);
            if (g.way == Way::Farming && !(g.tamed & kPlants)) {
                int best = 0;
                for (int k = 1; k < kFirstAnimal; ++k)
                    if (fit_at(world, k, g.cell) > fit_at(world, best, g.cell)) best = k;
                g.tamed |= static_cast<uint8_t>(1u << best);
            }
        }
    for (Group &g : s.groups) {
        g.crop = static_cast<int8_t>(crop_of(world, g));
        g.herd = static_cast<int8_t>(herd_of(world, g));
    }
}

uint8_t wild_at(const Society &s, int cell) {
    return cell >= 0 && static_cast<size_t>(cell) < s.living.wild.size() ? s.living.wild[static_cast<size_t>(cell)] : 0;
}

// --- What a group's kinds give -------------------------------------------------------------------

double field_factor(SocietyWorld &world, const Group &g, int cell) { return best_factor(world, g.tamed, cell, 0); }
double flood_factor(SocietyWorld &world, const Group &g, int cell) { return best_factor(world, g.tamed, cell, 1); }
double herd_factor(SocietyWorld &world, const Group &g, int cell) { return best_factor(world, g.tamed, cell, 2); }
int crop_of(SocietyWorld &world, const Group &g) { return g.cell < 0 ? -1 : best_kind(world, g.tamed, g.cell, false); }
int herd_of(SocietyWorld &world, const Group &g) { return g.cell < 0 ? -1 : best_kind(world, g.tamed, g.cell, true); }

bool draught(SocietyWorld &world, const Group &g) {
    for (int k = kFirstAnimal; k < kKinds; ++k)
        if (((g.tamed >> k) & 1u) && kind(k).draught && fit_at(world, k, g.cell) >= kPloughFit) return true;
    return false;
}

bool lives_by(const Group &g, int k) {
    return is_animal(k) ? g.way != Way::Foraging && g.herd == k : g.way == Way::Farming && g.crop == k;
}

int living_by(const Society &s, SocietyWorld &world, const Range &r) {
    int n = 0;
    for (const Group &g : s.groups)
        if (lives_by(g, r.kind) && world.distance_km(r.cell, g.cell) <= kFollowReach * r.radius_km) ++n;
    return n;
}

std::string kinds_words(uint8_t bits) {
    std::vector<std::string> names;
    for (int k = 0; k < kKinds; ++k)
        if ((bits >> k) & 1u) names.push_back(std::string("the ") + kind(k).name);
    std::string out;
    for (size_t i = 0; i < names.size(); ++i) out += (i ? (i + 1 == names.size() ? " and " : ", ") : "") + names[i];
    return out.empty() ? std::string("nothing tamed") : out;
}

// --- The power ---------------------------------------------------------------------------------

namespace {

// What a group's land would feed with these kinds: the best of gathering, fields and herds.
double land_with(SocietyWorld &world, const Group &g, uint8_t bits) {
    const LandYield &y = world.land(g.cell);
    const double gather = people::kGatherAlongside * y.forage;
    const double farm = y.fields * best_factor(world, bits, g.cell, 0) + y.floodplain * best_factor(world, bits, g.cell, 1) + gather;
    const double herd = y.herd * best_factor(world, bits, g.cell, 2) + gather;
    return std::max({y.forage, (bits & kPlants) ? farm : 0.0, (bits & kAnimals) ? herd : 0.0});
}

}  // namespace

PowerPlan plan_spread(const Society &s, SocietyWorld &world, PowerPlan pv, bool plant) {
    pv.name = plant ? "Let a wild plant spread" : "Let a wild herd spread";
    pv.open = plant;
    const int cell = pv.cell;
    const LandYield &y = world.land(cell);
    if (!y.land || !y.settle) {
        pv.reason = "Point at land where things can grow.";
        return pv;
    }
    size_t spreads = 0;
    for (const Range &r : s.living.ranges) spreads += !r.native();
    if (spreads >= kMaxSpreads) {
        pv.reason = "You have let " + thousands(static_cast<double>(kMaxSpreads)) + " wild kinds spread already: the world's life is its own now.";
        return pv;
    }
    const uint8_t here = wild_at(s, cell);
    const double reach = plant ? kSeedReachKm : kHerdReachKm;
    int best_k = -1, best_r = -1;
    double best_score = 0.0, best_gap = 0.0;
    bool any_fit = false, any_here = false;
    // The people within the new range who would take a kind up: it grows where they
    // live and they lack it; those it would feed better count ten times as much.
    auto takers = [&](int k) {
        const uint8_t bit = static_cast<uint8_t>(1u << k);
        double n = 0.0;
        for (const Group &g : s.groups)
            if (g.population > 0.0 && !(g.tamed & bit) && world.distance_km(cell, g.cell) <= kSpreadRadiusKm &&
                fit_at(world, k, g.cell) >= kUseFit)
                n += g.population * (land_with(world, g, g.tamed | bit) > land_with(world, g, g.tamed) ? 1.0 : 0.1);
        return n;
    };
    for (int k = plant ? 0 : kFirstAnimal; k < (plant ? kFirstAnimal : kWildKinds); ++k) {
        const double f = fit_at(world, k, cell);
        if (f < kWildFit) continue;
        any_fit = true;
        if ((here >> k) & 1u) {
            any_here = true;
            continue;
        }
        // A kind that would feed people near by first, then the nearest and best fitting.
        const double want = 1.0 + std::log1p(takers(k) / 100.0);
        for (size_t i = 0; i < s.living.ranges.size(); ++i) {
            const Range &r = s.living.ranges[i];
            if (r.kind != k) continue;
            const double gap = world.distance_km(cell, r.cell) - r.radius_km;
            if (gap < kBarrierKm || gap > reach) continue;
            const double score = want * f * (1.0 - 0.5 * gap / reach);
            if (score > best_score) {
                best_score = score;
                best_k = k;
                best_r = static_cast<int>(i);
                best_gap = gap;
            }
        }
    }
    if (best_k < 0) {
        if (!any_fit)
            pv.reason = std::string("No wild ") + (plant ? "plant" : "herd") + " that could be tamed would thrive in this climate.";
        else if (any_here)
            pv.reason = std::string("The wild ") + (plant ? "plants" : "herds") + " that would thrive here already grow here.";
        else
            pv.reason = std::string("No wild ") + (plant ? "plant" : "herd") + " that would thrive here lives within " +
                        thousands(std::round(reach / 100.0) * 100.0) + " km.";
        return pv;
    }
    const Range &src = s.living.ranges[static_cast<size_t>(best_r)];
    const Kind &kd = kind(best_k);
    pv.kind = best_k;
    pv.source = best_r;
    pv.center = world.grid().center(cell);
    pv.radius_km = kSpreadRadiusKm;
    pv.base_cost = kSpreadCost;
    // How it gets there: over the sea or over land, by its own means.
    const bool sea = world.landmass(cell) != world.landmass(src.cell);
    const bool cold = std::min(world.land(cell).temp_c, world.land(src.cell).temp_c) < 3.0;
    std::string how;
    if (plant)
        how = sea ? "its seed carried across the sea by a current and by birds" : "its seed carried over the barrier on the wind and by birds";
    else
        how = sea ? (cold ? "a herd crossing the strait on winter ice" : "a herd crossing a land bridge the sea bares for a few dry years")
                  : (cold ? "a herd wandering over the high, cold ground in a hard winter" : "a herd wandering across in a run of wet years");
    // Who could take it up: the places in the new range where it would grow.
    const uint8_t bit = static_cast<uint8_t>(1u << best_k);
    std::vector<std::pair<double, const Group *>> gain;
    double people_n = 0.0;
    for (const Group &g : s.groups) {
        if (g.population <= 0.0 || world.distance_km(cell, g.cell) > kSpreadRadiusKm) continue;
        if (fit_at(world, best_k, g.cell) < kUseFit || (g.tamed & bit)) continue;
        people_n += g.population;
        const double before = land_with(world, g, g.tamed), after = land_with(world, g, g.tamed | bit);
        gain.emplace_back(after - before, &g);
    }
    std::sort(gain.begin(), gain.end(), [](const auto &a, const auto &b) { return a.first > b.first || (a.first == b.first && a.second->id < b.second->id); });
    pv.people = people_n;
    pv.cost = scaled_cost(pv.base_cost, people_n);
    pv.name = std::string("The wild ") + kd.name + " into " + world.place_of(cell);
    int gainers = 0;
    for (const auto &[d, g] : gain) {
        if (d > 0.0) ++gainers;
        if (pv.effects.size() >= 6) continue;
        PowerPlan::Effect fx;
        fx.group = g->id;
        fx.place = label(*g);
        fx.people = g->population;
        fx.before = land_with(world, *g, g->tamed);
        fx.after = land_with(world, *g, g->tamed | bit);
        fx.note = d > 0.0 ? std::string("could live by it: land for ") + people_words(fx.after) + " where it feeds " + people_words(fx.before)
                          : std::string("would gain little from it");
        pv.effects.push_back(fx);
    }
    pv.summary = sentence(kd.wild) + " (" + kd.role + ") would come from " + thousands(std::round(best_gap / 10.0) * 10.0) +
                 " km away, " + how + ", and grow wild within " + thousands(kSpreadRadiusKm) + " km. ";
    if (gain.empty())
        pv.summary += "No one there lacks it and could take it up; it will grow wild, waiting for those who come.";
    else
        pv.summary += thousands(static_cast<double>(gain.size())) + (gain.size() == 1 ? " place" : " places") + " (" + people_words(people_n) +
                      ") could tame it" + (gainers ? ", " + thousands(static_cast<double>(gainers)) + " of them to more food than now." : ".") +
                      " Whether they do is theirs; those who do will grow and press on their neighbours.";
    // The new range, drawn.
    const double km = cell_km(world);
    for (const int32_t c : world.rings(cell, static_cast<int>(std::ceil(kSpreadRadiusKm / km))))
        if (world.distance_km(cell, c) <= kSpreadRadiusKm && fit_at(world, best_k, c) >= kWildFit) pv.cells.push_back(c);
    pv.valid = true;
    return pv;
}

}  // namespace living

// --- Each year ----------------------------------------------------------------------------------

namespace detail {

namespace {

void tell_tamed(Ctx &x, const Group &g, int k, bool world_first, bool wild) {
    Society &s = x.s;
    const living::Kind &kd = living::kind(k);
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Culture;
    e.has_place = true;
    e.place = x.world.grid().center(g.cell);
    const std::string where = g.name.empty() ? g.place : g.name;
    if (world_first) {
        e.title = std::string(kd.animal ? "The first tamed " : "The first sown ") + kd.name;
        e.text = "At " + where + ", " + who(x, g.people) + (kd.animal ? " keep " : " sow ") + kd.wild + ": " + kd.role + ".";
        e.cause = "It grows wild here, and their need pushed them to keep it close.";
        e.next = "It can travel with their migrants and along trade, and take root wherever the climate suits it.";
    } else {
        e.title = sentence(who(x, g.people)) + (kd.animal ? " keep the " : " sow the ") + kd.name;
        e.text = std::string(wild ? "At " + where + ", they tame it from the wild." : "It reached " + where + " along their trade.") +
                 " " + sentence(kd.role) + ".";
        e.cause = wild ? "It grows wild in their land." : "Their neighbours had it, and it grows in their land.";
    }
    s.add(e);
    news::Event ev;
    ev.kind = kInterruptCulture;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = e.place;
    ev.group_id = g.id;
    ev.people_id = g.people;
    ev.people = g.population;
    ev.place_name = where;
    ev.first = world_first ? news::FirstScope::World : news::FirstScope::People;
    notify_event(x, std::move(ev));
}

}  // namespace

int usable_kind(Ctx &x, const Group &g, bool animal, bool *wild) {
    const uint8_t bits = static_cast<uint8_t>(g.tamed | living::wild_at(x.s, g.cell));
    const int k = living::best_kind(x.world, bits, g.cell, animal);
    if (wild) *wild = k >= 0 && !((g.tamed >> k) & 1u);
    return k;
}

double kind_factor(SocietyWorld &world, int k, int cell, int which) {
    if (k < 0) return 0.0;
    const double f = living::fit_at(world, k, cell);
    if (f < living::kUseFit) return 0.0;
    const living::Kind &kd = living::kind(k);
    return living::fit_share(f) * (which == 0 ? kd.field_yield : which == 1 ? kd.flood_yield : kd.herd_yield);
}

void tame(Ctx &x, Group &g, int k, bool wild, std::vector<uint8_t> *people_bits) {
    const uint8_t bit = static_cast<uint8_t>(1u << k);
    if (g.tamed & bit) return;
    g.tamed |= bit;
    living::State &st = x.s.living;
    bool first = true;
    for (const living::FirstTame &f : st.firsts) first = first && f.kind != k;
    if (first) {
        st.firsts.push_back({k, g.cell, g.id, g.people, static_cast<float>(x.now)});
        tell_tamed(x, g, k, true, wild);
    } else {
        bool known = false;
        if (people_bits && g.people >= 0 && static_cast<size_t>(g.people) < people_bits->size())
            known = ((*people_bits)[static_cast<size_t>(g.people)] & bit) != 0;
        else
            for (const Group &o : x.s.groups) known = known || (o.id != g.id && o.people == g.people && (o.tamed & bit));
        if (!known) tell_tamed(x, g, k, false, wild);
    }
    if (people_bits && g.people >= 0 && static_cast<size_t>(g.people) < people_bits->size())
        (*people_bits)[static_cast<size_t>(g.people)] |= bit;
}

void yearly_living(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    living::sync_living(s, world, x.now);
    if (s.groups.empty()) return;
    const uint64_t seed = world.seed() ^ 0x7A3E11ull;
    const uint64_t year = static_cast<uint64_t>(s.year_index());
    std::vector<uint8_t> people_bits(static_cast<size_t>(std::max(s.next_people, 0)), 0);
    for (const Group &g : s.groups)
        if (g.people >= 0 && static_cast<size_t>(g.people) < people_bits.size()) people_bits[static_cast<size_t>(g.people)] |= g.tamed;
    // Taming: those who live among a wild kind that fits their land may keep it.
    // Plants are tended by settled people; animals by anyone.
    for (Group &g : s.groups) {
        if (g.population <= 0.0) continue;
        const uint8_t wild = static_cast<uint8_t>(living::wild_at(s, g.cell) & ~g.tamed);
        if (!wild) continue;
        for (int k = 0; k < living::kKinds; ++k) {
            if (!((wild >> k) & 1u)) continue;
            if (!living::is_animal(k) && g.survival.home != Home::Village) continue;
            if (living::fit_at(world, k, g.cell) < living::kUseFit) continue;
            if (unit(key_of(seed, year, static_cast<uint64_t>(g.id), static_cast<uint64_t>(k))) < living::kTameChance)
                tame(x, g, k, true, &people_bits);
        }
    }
    // From neighbours: people learn a kind from those who hold it nearby, as
    // farming spread by marriage, raids and copying more than by trade.
    {
        std::unordered_map<int32_t, uint8_t> held;
        for (const Group &g : s.groups)
            if (g.population > 0.0 && g.tamed) held[g.cell] |= g.tamed;
        const double km = living::cell_km(world);
        const int reach = std::max(1, static_cast<int>(std::ceil(living::kNeighbourKm / km)));
        for (Group &g : s.groups) {
            if (g.population <= 0.0 || (g.tamed & living::kAll) == living::kAll) continue;
            uint8_t want = 0;
            for (int k = 0; k < living::kKinds; ++k)
                if (!((g.tamed >> k) & 1u) && living::fit_at(world, k, g.cell) >= living::kUseFit) want |= static_cast<uint8_t>(1u << k);
            if (!want) continue;
            uint8_t near = 0;
            for (const int32_t c : world.rings(g.cell, reach)) {
                const auto it = held.find(c);
                if (it == held.end() || !(it->second & want)) continue;
                if (world.distance_km(g.cell, c) <= living::kNeighbourKm) near |= it->second & want;
            }
            for (int k = 0; k < living::kKinds; ++k) {
                if (!((near >> k) & 1u)) continue;
                const double f = living::fit_at(world, k, g.cell);
                if (unit(key_of(seed ^ 0x3B9Full, year, static_cast<uint64_t>(g.id), static_cast<uint64_t>(k))) < living::kNeighbourSpread * f)
                    tame(x, g, k, false, &people_bits);
            }
        }
    }
    // Garden plants: a wintered village with field land that no crop it holds
    // or finds wild will grow on comes, in time, to tend what the land has.
    for (Group &g : s.groups) {
        if (g.population <= 0.0 || g.survival.home != Home::Village || ((g.tamed >> living::kGardenPlants) & 1u)) continue;
        const LandYield &y = world.land(g.cell);
        if (y.fields <= 0.0 && y.floodplain <= 0.0) continue;
        const uint8_t plants = static_cast<uint8_t>((g.tamed | living::wild_at(s, g.cell)) & living::kPlants);
        if (living::best_factor(world, plants, g.cell, 0) > 0.0 || living::best_factor(world, plants, g.cell, 1) > 0.0) continue;
        if (living::fit_at(world, living::kGardenPlants, g.cell) < living::kUseFit) continue;
        if (unit(key_of(seed ^ 0x6A7Dull, year, static_cast<uint64_t>(g.id), 0)) < living::kGardenChance)
            tame(x, g, living::kGardenPlants, true, &people_bits);
    }
    // Along trade: a kind one end holds and the other's land takes.
    for (const TradeLink &l : s.links) {
        Group *a = s.group(l.a), *b = s.group(l.b);
        if (!a || !b) continue;
        for (int dir = 0; dir < 2; ++dir) {
            const Group &from = dir ? *b : *a;
            Group &to = dir ? *a : *b;
            const uint8_t carried = static_cast<uint8_t>(from.tamed & ~to.tamed);
            if (!carried) continue;
            for (int k = 0; k < living::kKinds; ++k) {
                if (!((carried >> k) & 1u)) continue;
                const double f = living::fit_at(world, k, to.cell);
                if (f < living::kUseFit) continue;
                const double u = unit(key_of(seed ^ 0x5D1Eull, year, (static_cast<uint64_t>(from.id) << 32) | static_cast<uint32_t>(to.id),
                                             static_cast<uint64_t>(k)));
                if (u < living::kTradeSpread * f) tame(x, to, k, false, &people_bits);
            }
        }
    }
    for (Group &g : s.groups) {
        g.crop = static_cast<int8_t>(living::crop_of(world, g));
        g.herd = static_cast<int8_t>(living::herd_of(world, g));
    }
    // What came of the kinds the player let in.
    for (living::Range &r : s.living.ranges) {
        if (r.native() || r.told || x.now - r.years < living::kFollowYears) continue;
        r.told = true;
        RecordEntry *e = s.entry(r.record);
        if (!e) continue;
        const int living_by = living::living_by(s, world, r);
        double people_n = 0.0;
        for (const Group &g : s.groups)
            if (living::lives_by(g, r.kind) && world.distance_km(r.cell, g.cell) <= living::kFollowReach * r.radius_km)
                people_n += g.population;
        const living::Kind &kd = living::kind(r.kind);
        const int gained = living_by - r.living_before;
        e->effect = thousands(living::kFollowYears) + " years on: " +
                    (gained > 0 ? thousands(static_cast<double>(living_by)) + (living_by == 1 ? " place lives" : " places live") + " by the " + kd.name +
                                      " near where it came (" + people_words(people_n) + "), " + thousands(static_cast<double>(gained)) +
                                      " more than when it came."
                                : std::string("no more places live by the ") + kd.name + " near where it came than before; it grows wild, waiting.");
        e->has_after = true;
        e->after_people = people_n;
        e->open = false;
        e->updated_years = x.now;
    }
}

}  // namespace detail

}  // namespace societas
