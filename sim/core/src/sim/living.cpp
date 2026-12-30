// Living Resources (sim/living.h): the wild ancestors of crops and herds,
// their native areas, taming, spread along trade, and the power that lets
// one cross into new land.
#include "societas/sim/living.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <unordered_map>

#include "societas/sim/powers.h"
#include "societas/sim/society.h"
#include "societas/sim/play.h"
#include "societas/util/parallel.h"
#include "society_internal.h"

namespace societas {

using namespace detail;

namespace living {

namespace {

// Yields are against the land's own (people.h): each kind's best use is 1, as the one
// crop of the game before Living Resources was; the others less.
// name, wild, role, animal, fields, floodplain, herd, draught, fibre,
// temperature lo0 lo1 hi1 hi0 (C, annual mean), rain lo0 lo1 hi1 hi0 (mm a year).
const Kind kKindTable[kKinds] = {
    {"cool-country grain", "a wild grass with heavy, brittle seed heads", "a cereal of cool and dry-summer lands", false,
     1.0, 1.0, 0.0, false, 0.0, -1.0, 5.0, 16.0, 22.0, 200.0, 300.0, 900.0, 1500.0},
    {"hot-country grain", "a tall wild grass that ripens in the heat", "a drought-hardy cereal of hot lands", false,
     0.9, 0.9, 0.0, false, 0.0, 10.0, 16.0, 28.0, 33.0, 200.0, 350.0, 1000.0, 1700.0},
    {"marsh grain", "a wild grass of warm marshes and flooded ground", "a cereal of wet, warm land and floodplains", false,
     1.0, 1.0, 0.0, false, 0.0, 12.0, 18.0, 30.0, 34.0, 800.0, 1300.0, 4000.0, 6000.0},
    {"root crop", "a wild vine with a swollen, starchy root", "a root crop of the wet tropics", false,
     1.0, 0.7, 0.0, false, 0.0, 4.0, 12.0, 27.0, 31.0, 700.0, 1100.0, 4000.0, 6000.0},
    {"hill flock", "small wild goats and sheep of rough, dry hills", "milk and wool on dry hills", true,
     0.0, 0.0, 0.9, false, 0.0, -6.0, 0.0, 22.0, 30.0, 120.0, 200.0, 800.0, 1400.0},
    {"great grazer", "a great wild ox of open grassland", "milk, meat and a plough's draught", true,
     0.0, 0.0, 1.0, true, 0.0, -2.0, 4.0, 26.0, 32.0, 250.0, 400.0, 1300.0, 2000.0},
    {"cold-country herd", "a wild deer that crosses the cold grassland in great herds", "milk, meat and hides in the cold", true,
     0.0, 0.0, 0.8, false, 0.0, -16.0, -10.0, 4.0, 10.0, 100.0, 180.0, 900.0, 1500.0},
    {"cool-country fibre", "a slender wild plant with a tough, pale stem", "linen and rope from cool, moist lands", false,
     0.0, 0.0, 0.0, false, 1.0, -2.0, 3.0, 15.0, 21.0, 350.0, 500.0, 1300.0, 2200.0},
    {"hot-country fibre", "a wild shrub whose seeds sit in a boll of soft down", "cloth from hot lands with a dry season", false,
     0.0, 0.0, 0.0, false, 1.0, 14.0, 19.0, 30.0, 34.0, 250.0, 500.0, 1600.0, 2600.0},
    {"garden plants", "the land's own seeds, roots and greens", "lesser crops any settled people may come to tend", false,
     0.65, 0.65, 0.0, false, 0.0, -2.0, 6.0, 30.0, 36.0, 250.0, 450.0, 4000.0, 7000.0},
};

// 0 outside lo0..hi0, 1 within lo1..hi1, smooth between.
double band(double v, double lo0, double lo1, double hi1, double hi0) {
    return smooth01((v - lo0) / std::max(1e-9, lo1 - lo0)) * (1.0 - smooth01((v - hi1) / std::max(1e-9, hi0 - hi1)));
}

double cell_km(const SocietyWorld &world) { return std::sqrt(4.0 * kPi / world.grid().cell_count()) * world.radius_km(); }

std::string label(const Group &g) { return g.name.empty() ? g.place : g.name; }

}  // namespace

const Kind &kind(int k) { return kKindTable[std::clamp(k, 0, kKinds - 1)]; }

// A kind's best on a cell, times its yield, for the kinds in `bits`.
double best_factor(SocietyWorld &world, Bits bits, int cell, int which, const Group *g) {
    double best = 0.0;
    for (int k = 0; k < kKinds; ++k) {
        if (!((bits >> k) & 1u)) continue;
        const Kind &kd = kind(k);
        const double y = which == 0 ? kd.field_yield : which == 1 ? kd.flood_yield : kd.herd_yield;
        if (y <= 0.0) continue;
        const double f = fit_for(world, g, k, cell);
        if (f < kUseFit) continue;
        best = std::max(best, y * fit_share(f));
    }
    return best;
}

int best_kind(SocietyWorld &world, Bits bits, int cell, bool animal, const Group *g) {
    int best = -1;
    double best_v = 0.0;
    const LandYield &y = world.land(cell);
    for (int k = 0; k < kKinds; ++k) {
        if (!((bits >> k) & 1u) || is_animal(k) != animal || is_fibre(k)) continue;
        const double f = fit_for(world, g, k, cell);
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

double strain_shift(int16_t a) { return std::trunc(static_cast<double>(a) / kAdaptUnits / kAdaptStep) * kAdaptStep; }

double shift_of(const Group &g, int k) {
    if (k < 0 || k >= kKinds || !((g.tamed >> k) & 1u)) return 0.0;
    return strain_shift(g.adapt[static_cast<size_t>(k)]);
}

double fit_shifted(SocietyWorld &world, int k, int cell, double shift) {
    const LandYield &y = world.land(cell);
    if (!y.land) return 0.0;
    return fit(k, y.temp_c - shift, y.rain_mm, y.floodplain > 0.0);
}

double fit_for(SocietyWorld &world, const Group *g, int k, int cell) {
    const double shift = g ? shift_of(*g, k) : 0.0;
    return shift == 0.0 ? fit_at(world, k, cell) : fit_shifted(world, k, cell, shift);
}

double fit_reach(SocietyWorld &world, int k, int cell) {
    const LandYield &y = world.land(cell);
    if (!y.land) return 0.0;
    const Kind &kd = kind(k);
    // The temperature nearest the band that a strain within kAdaptMax could see this land as.
    const double t = std::clamp(std::clamp(y.temp_c, kd.temp_lo1, kd.temp_hi1), y.temp_c - kAdaptMax, y.temp_c + kAdaptMax);
    return fit(k, t, y.rain_mm, y.floodplain > 0.0);
}

int goods_kind(const Society &s, int good, int32_t from_group) {
    if (good != economy::kGrain && good != economy::kLivestock) return -1;
    const Group *g = s.group(from_group);
    if (!g) return -1;
    return good == economy::kGrain ? g->crop : g->herd;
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
    w.put(static_cast<uint32_t>(sicknesses.size()));
    for (const FirstSick &f : sicknesses) {
        w.put(f.kind);
        w.put(f.cell);
        w.put(f.group);
        w.put(f.people);
        w.put(f.years);
        w.put(f.dead);
    }
    w.put(static_cast<uint32_t>(breds.size()));
    for (const FirstBred &f : breds) {
        w.put(f.kind);
        w.put(f.cell);
        w.put(f.group);
        w.put(f.people);
        w.put(f.years);
        w.put<uint8_t>(f.colder ? 1 : 0);
    }
    w.put(static_cast<uint32_t>(groups.size()));
    for (const Group &g : groups) {
        w.put(g.tamed);
        w.put(g.ills);
        for (const uint8_t v : g.among) w.put(v);    // version 39
        for (const uint8_t v : g.ill_ago) w.put(v);
        // Version 38: each kind's strain, only those bred.
        uint16_t bred = 0;
        for (int k = 0; k < kKinds; ++k)
            if (g.adapt[static_cast<size_t>(k)] != 0) bred |= bit(k);
        w.put(bred);
        for (int k = 0; k < kKinds; ++k)
            if ((bred >> k) & 1u) w.put(g.adapt[static_cast<size_t>(k)]);
    }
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
    for (FirstTame &f : firsts) {
        if (!r.get(f.kind) || f.kind < 0 || f.kind >= kKinds || !r.get(f.cell) || f.cell < 0 || f.cell >= cells ||
            !r.get(f.group) || !r.get(f.people) || !r.get(f.years) || !std::isfinite(f.years))
            return false;
    }
    if (!r.get(n) || n > kKinds) return false;
    sicknesses.assign(n, FirstSick{});
    for (FirstSick &f : sicknesses)
        if (!r.get(f.kind) || !is_animal(f.kind) || !r.get(f.cell) || f.cell < 0 || f.cell >= cells || !r.get(f.group) ||
            !r.get(f.people) || !r.get(f.years) || !std::isfinite(f.years) || !r.get(f.dead) || !std::isfinite(f.dead) || f.dead < 0.0)
            return false;
    if (!r.get(n) || n > 2 * kKinds) return false;
    breds.assign(n, FirstBred{});
    for (FirstBred &f : breds) {
        uint8_t colder = 0;
        if (!r.get(f.kind) || f.kind < 0 || f.kind >= kKinds || !r.get(f.cell) || f.cell < 0 || f.cell >= cells || !r.get(f.group) ||
            !r.get(f.people) || !r.get(f.years) || !std::isfinite(f.years) || !r.get(colder) || colder > 1)
            return false;
        f.colder = colder != 0;
    }
    if (!r.get(n) || n != groups.size()) return false;
    for (Group &g : groups) {
        g.adapt.fill(0);
        if (!r.get(g.tamed) || (g.tamed & ~kAll) || !r.get(g.ills) || (g.ills & ~kAnimals)) return false;
        for (uint8_t &v : g.among)
            if (!r.get(v)) return false;
        for (uint8_t &v : g.ill_ago)
            if (!r.get(v)) return false;
        uint16_t bred = 0;
        if (!r.get(bred) || (bred & ~kAll)) return false;
        for (int k = 0; k < kKinds; ++k) {
            if (!((bred >> k) & 1u)) continue;
            int16_t a = 0;
            if (!r.get(a) || std::abs(static_cast<int>(a)) > static_cast<int>(kAdaptMax * kAdaptUnits)) return false;
            g.adapt[static_cast<size_t>(k)] = a;
        }
    }
    wild.clear();
    wild_ranges = static_cast<size_t>(-1);
    return true;
}

// --- Native areas ----------------------------------------------------------------------------------

namespace {

std::vector<int32_t> land_cells(SocietyWorld &world) {
    const int n = world.grid().cell_count();
    std::vector<int32_t> land;
    land.reserve(static_cast<size_t>(n) / 3);
    for (int c = 0; c < n; ++c)
        if (world.height_m(c) > 0.0) land.push_back(c);
    return land;
}

// A kind's hearths beyond those `chosen` already (the homeland's), up to its
// seeded count: each where it fits from kHearthFit, apart from the others.
void place_hearths(State &st, SocietyWorld &world, double now, int k, std::vector<int32_t> chosen, const std::vector<int32_t> &land) {
    const uint64_t seed = world.seed() ^ 0x11F1A7E5ull;
    const double u = unit(key_of(seed, 0xC0u, static_cast<uint64_t>(k), 0));
    const int hearths = u < 0.15 ? 0 : u < 0.55 ? 1 : u < 0.85 ? 2 : 3;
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

}  // namespace

void place_ranges(State &st, SocietyWorld &world, double now, int home_cell, const std::vector<int32_t> &bands) {
    st.ranges.clear();
    st.firsts.clear();
    st.placed = true;
    st.wild_ranges = static_cast<size_t>(-1);
    if (!world.ready()) return;
    const int n = world.grid().cell_count();
    const uint64_t seed = world.seed() ^ 0x11F1A7E5ull;
    const std::vector<int32_t> land = land_cells(world);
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
        place_hearths(st, world, now, k, chosen, land);
    }
}

void sync_living(Society &s, SocietyWorld &world, double now) {
    if (!world.ready()) return;
    State &st = s.living;
    const bool fresh = !st.placed && !s.groups.empty();
    if (fresh) place_ranges(st, world, now, world.grid().cell_at(world.home()));
    const int n = world.grid().cell_count();
    if (st.wild.size() != static_cast<size_t>(n) || st.wild_generation != world.generation() || st.wild_ranges != st.ranges.size() ||
        st.wild_edits != s.play.edits.size()) {
        st.wild.assign(static_cast<size_t>(n), 0);
        const double km = living::cell_km(world);
        for (const Range &r : st.ranges) {
            if (r.cell < 0 || r.cell >= n) continue;
            const int reach = static_cast<int>(std::ceil(r.radius_km / km)) + 1;
            for (const int32_t c : world.rings(r.cell, reach)) {
                if (world.distance_km(r.cell, c) > r.radius_km) continue;
                if (fit_at(world, r.kind, c) >= kWildFit) st.wild[static_cast<size_t>(c)] |= bit(r.kind);
            }
        }
        apply_wild_edits(s, world, st.wild);  // Sandbox and Chronicles: wild kinds brought or taken away
        st.wild_generation = world.generation();
        st.wild_ranges = st.ranges.size();
        st.wild_edits = s.play.edits.size();
    }
    // A game from before Living Resources: each farming or herding group
    // holds the food crops and herds its land takes, as if they had spread to
    // it already (the fibre plants it must find).
    if (fresh)
        for (Group &g : s.groups) {
            if (g.way == Way::Foraging) continue;
            for (int k = 0; k < kKinds; ++k)
                if (((kFoodAndHerds >> k) & 1u) && (g.way == Way::Farming || is_animal(k)) && fit_at(world, k, g.cell) >= kUseFit)
                    g.tamed |= bit(k);
            if (g.way == Way::Farming && !(g.tamed & kFood)) {
                int best = 0;
                for (int k = 1; k < kFirstAnimal; ++k)
                    if (fit_at(world, k, g.cell) > fit_at(world, best, g.cell)) best = k;
                g.tamed |= bit(best);
            }
        }
    for (Group &g : s.groups) {
        g.crop = static_cast<int8_t>(crop_of(world, g));
        g.herd = static_cast<int8_t>(herd_of(world, g));
        int fibre = -1;
        fibre_factor(world, g, &fibre);
        g.fibre = static_cast<int8_t>(fibre);
    }
}

Refuge find_refuge(const Society &s, SocietyWorld &world) {
    Refuge best;
    int most = 0;
    // Use the first camps as samples of the future homeland. Prefer a site
    // with several viable lineages. Stable group and kind order break ties.
    for (const Group &g : s.groups) {
        const Bits present = wild_at(s, g.cell);
        Bits kinds = 0;
        int count = 0;
        for (Bits family : {kFood, kAnimals, kFibres}) {
            int pick = -1;
            double strongest = 0.0;
            for (int k = 0; k < kWildKinds; ++k) {
                if (!(family & bit(k)) || (present & bit(k))) continue;
                const double f = fit_at(world, k, g.cell);
                if (f >= kHearthFit && f > strongest) {
                    strongest = f;
                    pick = k;
                }
            }
            if (pick >= 0) {
                kinds |= bit(pick);
                ++count;
            }
        }
        if (count > most) {
            best = {g.cell, kinds};
            most = count;
            if (most == 3) break;
        }
    }
    return best;
}

Bits wild_at(const Society &s, int cell) {
    return cell >= 0 && static_cast<size_t>(cell) < s.living.wild.size() ? s.living.wild[static_cast<size_t>(cell)] : 0;
}

// --- What a group's kinds give -------------------------------------------------------------------

double field_factor(SocietyWorld &world, const Group &g, int cell) { return best_factor(world, g.tamed, cell, 0, &g); }
double flood_factor(SocietyWorld &world, const Group &g, int cell) { return best_factor(world, g.tamed, cell, 1, &g); }
double herd_factor(SocietyWorld &world, const Group &g, int cell) { return best_factor(world, g.tamed, cell, 2, &g); }
int crop_of(SocietyWorld &world, const Group &g) { return g.cell < 0 ? -1 : best_kind(world, g.tamed, g.cell, false, &g); }
int herd_of(SocietyWorld &world, const Group &g) { return g.cell < 0 ? -1 : best_kind(world, g.tamed, g.cell, true, &g); }

double fibre_factor(SocietyWorld &world, const Group &g, int *which) {
    if (which) *which = -1;
    if (g.cell < 0 || g.way != Way::Farming) return 0.0;
    double best = 0.0;
    for (int k = 0; k < kKinds; ++k) {
        const Kind &kd = kind(k);
        if (!((g.tamed >> k) & 1u) || kd.fibre_yield <= 0.0) continue;
        const double f = fit_for(world, &g, k, g.cell);
        if (f >= kUseFit && kd.fibre_yield * fit_share(f) > best) {
            best = kd.fibre_yield * fit_share(f);
            if (which) *which = k;
        }
    }
    return best;
}

bool knows_farming(const Group &g) { return g.way == Way::Farming || (g.tamed & kFood) != 0; }
bool knows_herding(const Group &g) { return g.way == Way::Herding || (g.tamed & kAnimals) != 0; }

double settle_value(const Society &s, SocietyWorld &world, const Group &g, int cell, Way *way) {
    const LandYield &y = world.land(cell);
    Way dummy;
    Way &w = way ? *way : dummy;
    w = Way::Foraging;
    const double water = y.forage_water * (1.0 + culture::kWeirFish * g.culture.use[culture::kWeirs]);
    const double wild = (y.forage - y.forage_water) * (1.0 + culture::kTendedFood * g.culture.use[culture::kTendedWild]);
    const double forage = g.way == Way::Foraging ? water + wild + detail::garden_food(y, g) : y.forage;
    // Phase 3: farming and herding are local (what this group knows or holds), not a global world flag.
    const bool can_farm = knows_farming(g);
    const bool can_herd = knows_herding(g);
    if (!can_farm && !can_herd) return forage;
    const Bits bits = static_cast<Bits>(g.tamed | wild_at(s, cell));
    const double gather = people::kGatherAlongside * y.forage;
    const double farm = can_farm && (bits & kFood)
                            ? y.fields * best_factor(world, bits, cell, 0, &g) + y.floodplain * best_factor(world, bits, cell, 1, &g) + gather
                            : 0.0;
    const double milk = 1.0 + culture::kMilk * g.culture.use[culture::kMilkFelt];
    const double herd = can_herd && (bits & kAnimals) ? y.herd * best_factor(world, bits, cell, 2, &g) * milk + gather : 0.0;
    // Foragers who thrive on weirs, tended wild land, gardens or smoked stores stay with their way unless fields
    // clearly beat it.
    const double farm_bar = g.way == Way::Foraging && (g.culture.uses(culture::kWeirs) || g.culture.uses(culture::kTendedWild) ||
                                                       g.culture.uses(culture::kGardens) || g.culture.uses(culture::kSmokeHouses))
                                ? 1.5 : 1.2;
    if (farm > farm_bar * forage && farm >= herd) {
        w = Way::Farming;
        return farm;
    }
    if (herd > 1.2 * forage) {
        w = Way::Herding;
        return herd;
    }
    return forage;
}

bool draught(SocietyWorld &world, const Group &g) {
    for (int k = kFirstAnimal; k < kKinds; ++k)
        if (((g.tamed >> k) & 1u) && kind(k).draught && fit_for(world, &g, k, g.cell) >= kPloughFit) return true;
    return false;
}

bool exposed(const Group &g, int k) {
    return is_animal(k) && (((g.tamed >> k) & 1u) || g.among[herd_slot(k)] >= kExposedYears);
}
bool going(const Group &g, int k) { return is_animal(k) && ((g.ills >> k) & 1u) && g.ill_ago[herd_slot(k)] == 0; }
bool open_to(const Group &g, int k) {
    return is_animal(k) && (!((g.ills >> k) & 1u) || g.ill_ago[herd_slot(k)] >= kSickReturn);
}
double unguarded(const Group &g, int k) {
    if (!is_animal(k)) return 0.0;
    return ((g.ills >> k) & 1u) ? std::min(1.0, g.ill_ago[herd_slot(k)] / kSickMemory) : 1.0;
}

double wool_factor(SocietyWorld &world, const Group &g) {
    // The herd they live by, worked out from what they hold (saved), not Group::herd (derived
    // each year and not saved): a loaded game shears as the running one did.
    if (g.cell < 0 || g.way == Way::Foraging || !(g.tamed & (bit(kHillFlock) | bit(kColdHerd)))) return 0.0;
    const int k = herd_of(world, g);
    if (k < 0 || wool_yield(k) <= 0.0) return 0.0;
    const double f = fit_for(world, &g, k, g.cell);
    return f >= kUseFit ? wool_yield(k) * fit_share(f) : 0.0;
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

std::string kinds_words(Bits bits) {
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
double land_with(SocietyWorld &world, const Group &g, Bits bits) {
    const LandYield &y = world.land(g.cell);
    const double gather = people::kGatherAlongside * y.forage;
    const double farm = y.fields * best_factor(world, bits, g.cell, 0, &g) + y.floodplain * best_factor(world, bits, g.cell, 1, &g) + gather;
    const double herd = y.herd * best_factor(world, bits, g.cell, 2, &g) + gather;
    return std::max({y.forage, (bits & kFood) ? farm : 0.0, (bits & kAnimals) ? herd : 0.0});
}

// The fibre a group's kinds would give it, as a farmer (0 to 1).
double fibre_with(SocietyWorld &world, const Group &g, Bits bits) {
    Group h = g;
    h.tamed = bits;
    h.way = Way::Farming;
    return fibre_factor(world, h);
}

// Whether a kind would do a group more good than what it holds: more food, or more fibre.
bool gains(SocietyWorld &world, const Group &g, int k) {
    const Bits with = static_cast<Bits>(g.tamed | bit(k));
    return is_fibre(k) ? fibre_with(world, g, with) > fibre_with(world, g, g.tamed) : land_with(world, g, with) > land_with(world, g, g.tamed);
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
    const Bits here = wild_at(s, cell);
    const double reach = plant ? kSeedReachKm : kHerdReachKm;
    int best_k = -1, best_r = -1;
    double best_score = 0.0, best_gap = 0.0;
    bool any_fit = false, any_here = false;
    // The people within the new range who would take a kind up: it grows where they
    // live and they lack it; those it would do more good (food, or fibre) count ten times as much.
    auto takers = [&](int k) {
        double n = 0.0;
        for (const Group &g : s.groups)
            if (g.population > 0.0 && !(g.tamed & bit(k)) && world.distance_km(cell, g.cell) <= kSpreadRadiusKm &&
                fit_at(world, k, g.cell) >= kUseFit)
                n += g.population * (gains(world, g, k) ? 1.0 : 0.1);
        return n;
    };
    for (int k = 0; k < kWildKinds; ++k) {
        if (is_animal(k) == plant) continue;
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
    const Bits kbit = bit(best_k);
    const bool fibre = is_fibre(best_k);
    std::vector<std::pair<double, const Group *>> gain;
    double people_n = 0.0;
    for (const Group &g : s.groups) {
        if (g.population <= 0.0 || world.distance_km(cell, g.cell) > kSpreadRadiusKm) continue;
        if (fit_at(world, best_k, g.cell) < kUseFit || (g.tamed & kbit)) continue;
        people_n += g.population;
        const Bits with = static_cast<Bits>(g.tamed | kbit);
        const double d = fibre ? (fibre_with(world, g, with) - fibre_with(world, g, g.tamed)) * g.population
                               : land_with(world, g, with) - land_with(world, g, g.tamed);
        gain.emplace_back(d, &g);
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
        fx.after = fibre ? fx.before : land_with(world, *g, static_cast<Bits>(g->tamed | kbit));
        if (fibre) {
            const double wild = make_rate(world, g->cell, economy::kFiber);
            const double sown = wild + kFibreCrop * fibre_with(world, *g, static_cast<Bits>(g->tamed | kbit));
            const double now_rate = wild + kFibreCrop * fibre_with(world, *g, g->tamed);
            fx.note = d > 0.0 ? "could sow it for cloth and rope: " + thousands(std::round(10.0 * sown / std::max(now_rate, 0.1)) / 10.0) +
                                    " times the fibre a hand makes now"
                              : std::string("has fibre enough");
        } else {
            fx.note = d > 0.0 ? std::string("could live by it: land for ") + people_words(fx.after) + " where it feeds " + people_words(fx.before)
                              : std::string("would gain little from it");
        }
        pv.effects.push_back(fx);
    }
    pv.summary = sentence(kd.wild) + " (" + kd.role + ") would come from " + thousands(std::round(best_gap / 10.0) * 10.0) +
                 " km away, " + how + ", and grow wild within " + thousands(kSpreadRadiusKm) + " km. ";
    if (gain.empty())
        pv.summary += "No one there lacks it and could take it up; it will grow wild, waiting for those who come.";
    else
        pv.summary += thousands(static_cast<double>(gain.size())) + (gain.size() == 1 ? " place" : " places") + " (" + people_words(people_n) +
                      ") could tame it" + (gainers ? ", " + thousands(static_cast<double>(gainers)) + (fibre ? " of them to more cloth and rope than now." : " of them to more food than now.") : ".") +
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

// Herd sickness: a sickness from the kind `k`'s herds strikes these groups
// this year; told once for the world (where it rose), once for each people it
// first reaches, and again each time it comes back to a people among whom it
// had died out.
struct Struck {
    size_t group;
    int kind;
    bool rose;      // it rose here, among their own herds
    int ago = living::kAgoNever;  // years since it last went round here (kAgoNever: never)
};

void tell_sickness(Ctx &x, const std::vector<Struck> &struck, const std::vector<double> &dead) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    living::State &st = s.living;
    // Per people and kind: the dead, the places, and whether any of theirs had it before.
    struct Told {
        int32_t people;
        int kind;
        double dead = 0.0;
        int places = 0;
        size_t first = 0;
        bool rose = false;
        int ago = 0;  // the longest it had been away from any of the places it strikes
    };
    std::vector<Told> told;
    for (size_t i = 0; i < struck.size(); ++i) {
        const Struck &k = struck[i];
        const Group &g = s.groups[k.group];
        Told *t = nullptr;
        for (Told &o : told)
            if (o.people == g.people && o.kind == k.kind) t = &o;
        if (!t) {
            told.push_back({g.people, k.kind, 0.0, 0, i, false, 0});
            t = &told.back();
        }
        t->dead += dead[i];
        ++t->places;
        t->rose = t->rose || k.rose;
        if (k.ago != living::kAgoNever) t->ago = std::max(t->ago, k.ago);
    }
    for (const Told &t : told) {
        const Struck &k = struck[t.first];
        const Group &g = s.groups[k.group];
        const living::Kind &kd = living::kind(t.kind);
        bool world_first = true;
        for (const living::FirstSick &f : st.sicknesses) world_first = world_first && f.kind != t.kind;
        // Told once a people when it first reaches any of theirs (none came through it
        // before), and again when it comes back to them (it goes round none of theirs).
        bool seen = false, round = false;
        for (const Group &o : s.groups)
            if (o.people == t.people) {
                seen = seen || ((o.ills >> t.kind) & 1u);
                round = round || living::going(o, t.kind);
            }
        if (world_first) st.sicknesses.push_back({t.kind, g.cell, g.id, g.people, static_cast<float>(x.now), 0.0});
        if (!world_first && (round || (seen && t.ago <= 0))) continue;
        const bool back = seen && !world_first;
        const bool keep = living::exposed(g, t.kind);
        const std::string where = g.name.empty() ? g.place : g.name;
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Problem;
        e.has_place = true;
        e.place = world.grid().center(g.cell);
        e.people = g.people;
        // The people, before it struck and after.
        double after = 0.0;
        for (const Group &o : s.groups) after += o.people == t.people ? o.population : 0.0;
        e.has_before = e.has_after = true;
        e.before_people = after + t.dead;
        e.after_people = after;
        const std::string more = t.places > 1 ? " and " + thousands(static_cast<double>(t.places - 1)) + " more of their places" : "";
        if (world_first) {
            e.title = std::string("A sickness from the ") + kd.name;
            e.text = "At " + where + ", crowded among the " + kd.name + " they keep, " + who(x, g.people) +
                     " fall sick of a fever their herds gave them. " + sentence(people_words(t.dead)) + " die.";
            e.cause = "Many people living close beside their herds: a sickness of the animals has learned to pass to people.";
            e.next = "Those who live through it are seasoned. It will travel along their trade and to their neighbours; those who "
                     "never lived near the " + std::string(kd.name) + " will lose far more. Where too few people live joined "
                     "together, it will die out, and come back to children who never met it.";
        } else if (back) {
            e.title = std::string("The ") + kd.name + "'s sickness returns to " + who(x, g.people);
            e.text = "After " + thousands(static_cast<double>(t.ago)) + (t.ago >= living::kAgoNever ? " years or more" : " years") +
                     " without it, it comes back to " + where + more + ". " + sentence(people_words(t.dead)) + " die.";
            e.cause = "Too few people live joined to them by trade and neighbourhood for it to keep going round: it died out "
                      "among them, and those born since have no defence against it.";
            e.next = "Those who live through it are seasoned again, until it dies out once more.";
        } else {
            e.title = std::string("The ") + kd.name + "'s sickness reaches " + who(x, g.people);
            e.text = "It comes to " + where + more + ". " + sentence(people_words(t.dead)) + " die.";
            e.cause = keep ? "They have long lived among keepers of the " + std::string(kd.name) + ", and with its lesser ills."
                           : "They have never lived among the " + std::string(kd.name) + ": the sickness finds them strangers to it.";
            e.next = "Those who live through it are seasoned against it while it goes round among them.";
        }
        s.add(e);
        news::Event ev;
        ev.kind = kInterruptWarning;
        ev.text = e.title;
        ev.has_place = true;
        ev.place = e.place;
        ev.group_id = g.id;
        ev.people_id = g.people;
        ev.people = t.dead;
        ev.place_name = where;
        ev.first = world_first ? news::FirstScope::World : news::FirstScope::People;
        notify_event(x, std::move(ev));
    }
    for (size_t i = 0; i < struck.size(); ++i)
        for (living::FirstSick &f : st.sicknesses)
            if (f.kind == struck[i].kind) f.dead += dead[i];
}

// Contact and persistence, every kSickStep years (living.h). Each place's
// years among keepers of each herd grow while it keeps that herd or a trade
// link or a place within kNeighbourKm does, and shrink otherwise. Places
// joined by trade links or neighbourhood (a band or herders' camp keeps no
// links, so it is joined to the places near it) make one body of people: a
// sickness that goes round anywhere in a body of kEndemicPeople keeps going
// round all its seasoned places (those where it went round within
// kSickReturn years); elsewhere it dies out, and each year away adds to how
// long ago it last went round.
void reckon_sickness(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const size_t n = s.groups.size();
    if (n == 0) return;
    std::vector<size_t> up(n);
    for (size_t i = 0; i < n; ++i) up[i] = i;
    auto root = [&](size_t i) {
        while (up[i] != i) i = up[i] = up[up[i]];
        return i;
    };
    auto join = [&](size_t a, size_t b) {
        a = root(a);
        b = root(b);
        if (a != b) up[std::max(a, b)] = std::min(a, b);
    };
    std::vector<living::Bits> met(n, 0);  // keepers' herds each place lived among, these years
    int32_t top_id = 0;
    for (size_t i = 0; i < n; ++i) {
        met[i] = s.groups[i].tamed & living::kAnimals;
        top_id = std::max(top_id, s.groups[i].id);
    }
    std::vector<int32_t> index(static_cast<size_t>(top_id) + 1, -1);
    for (size_t i = 0; i < n; ++i) index[static_cast<size_t>(s.groups[i].id)] = static_cast<int32_t>(i);
    for (const TradeLink &l : s.links) {
        if (l.a < 0 || l.a > top_id || l.b < 0 || l.b > top_id) continue;
        const int32_t ia = index[static_cast<size_t>(l.a)], ib = index[static_cast<size_t>(l.b)];
        if (ia < 0 || ib < 0) continue;
        join(static_cast<size_t>(ia), static_cast<size_t>(ib));
        met[static_cast<size_t>(ia)] |= s.groups[static_cast<size_t>(ib)].tamed & living::kAnimals;
        met[static_cast<size_t>(ib)] |= s.groups[static_cast<size_t>(ia)].tamed & living::kAnimals;
    }
    // Neighbours: within kNeighbourKm each place meets the keepers' herds; bands
    // and camps are joined to every place near them, and places on one cell to each other.
    const GroupsByCell by_cell(s);
    const HexGrid &grid = world.grid();
    const int n_cells = grid.cell_count();
    const double km = living::cell_km(world);
    const int reach = std::max(1, static_cast<int>(std::ceil(living::kNeighbourKm / km)));
    const double nb_ang = living::kNeighbourKm / world.radius_km();
    const double nb_cos_hi = nb_ang < kPi ? std::cos(std::max(0.0, nb_ang - 1e-9)) : -2.0;
    const double nb_cos_lo = nb_ang < kPi ? std::cos(std::min(kPi, nb_ang + 1e-9)) : -2.0;
    std::vector<int32_t> cell_begin(static_cast<size_t>(n_cells), -1);
    std::vector<int32_t> cells;
    for (size_t idx = 0; idx < by_cell.at.size(); ++idx) {
        const int32_t c = by_cell.at[idx].first;
        if (c >= 0 && c < n_cells && cell_begin[static_cast<size_t>(c)] < 0) {
            cell_begin[static_cast<size_t>(c)] = static_cast<int32_t>(idx);
            cells.push_back(c);
        }
    }
    for (const int32_t c : cells) {
        const size_t lo_idx = static_cast<size_t>(cell_begin[static_cast<size_t>(c)]);
        living::Bits here = 0;
        bool roaming = false;
        const size_t first_g = static_cast<size_t>(by_cell.at[lo_idx].second);
        for (size_t hi_idx = lo_idx; hi_idx < by_cell.at.size() && by_cell.at[hi_idx].first == c; ++hi_idx) {
            const Group &g = s.groups[static_cast<size_t>(by_cell.at[hi_idx].second)];
            if (g.population <= 0.0) continue;
            here |= g.tamed & living::kAnimals;
            roaming = roaming || g.survival.mobile();
            if (hi_idx != lo_idx) join(first_g, static_cast<size_t>(by_cell.at[hi_idx].second));
        }
        if (!here && !roaming) continue;  // nothing to give the places near, and joined to them only by links
        const Vec3 pc = grid.center(c);
        for (const int32_t c2 : world.rings(c, reach)) {
            if (c2 == c || c2 < 0 || c2 >= n_cells) continue;
            const int32_t b2 = cell_begin[static_cast<size_t>(c2)];
            if (b2 < 0) continue;
            const double dp = dot(pc, grid.center(c2));
            if (dp < nb_cos_lo) continue;
            if (dp <= nb_cos_hi && world.distance_km(c, c2) > living::kNeighbourKm) continue;
            for (size_t it_idx = static_cast<size_t>(b2); it_idx < by_cell.at.size() && by_cell.at[it_idx].first == c2; ++it_idx) {
                const size_t j = static_cast<size_t>(by_cell.at[it_idx].second);
                if (s.groups[j].population <= 0.0) continue;
                met[j] |= here;
                if (roaming || s.groups[j].survival.mobile()) join(first_g, j);
            }
        }
    }
    // Each body's people, and the sicknesses going round in it.
    std::vector<double> people(n, 0.0);
    std::vector<living::Bits> round(n, 0);
    for (size_t i = 0; i < n; ++i) {
        const Group &g = s.groups[i];
        const size_t r = root(i);
        people[r] += std::max(0.0, g.population);
        for (int k = living::kFirstAnimal; k <= living::kColdHerd; ++k)
            if (living::going(g, k)) round[r] |= living::bit(k);
    }
    for (size_t i = 0; i < n; ++i) {
        Group &g = s.groups[i];
        const size_t r = root(i);
        for (int k = living::kFirstAnimal; k <= living::kColdHerd; ++k) {
            const size_t slot = living::herd_slot(k);
            const int among = static_cast<int>(g.among[slot]) + (((met[i] >> k) & 1u) ? living::kSickStep : -living::kSickStep);
            g.among[slot] = static_cast<uint8_t>(std::clamp(among, 0, living::kAgoNever));
            if (!((g.ills >> k) & 1u)) continue;
            // Where it keeps going round, the seasoned stay seasoned; a place where it died out
            // long enough ago must be struck again (yearly_sickness) to be seasoned again.
            if (((round[r] >> k) & 1u) && people[r] >= living::kEndemicPeople && g.ill_ago[slot] < living::kSickReturn)
                g.ill_ago[slot] = 0;
            else
                g.ill_ago[slot] = static_cast<uint8_t>(std::min(living::kAgoNever, static_cast<int>(g.ill_ago[slot]) + living::kSickStep));
        }
    }
}

}  // namespace

// Herd sickness (living.h): rises among crowded herd-keepers, passes along
// trade and to neighbours from places where it goes round, kills, and leaves
// the struck seasoned while it keeps going round among them.
void yearly_sickness(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const uint64_t seed = world.seed() ^ 0x51C4E55ull;
    const uint64_t year = static_cast<uint64_t>(s.year_index());
    if (s.year_index() % living::kSickStep == 0) reckon_sickness(x);
    std::vector<Struck> struck;
    // Where it rises.
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const Group &g = s.groups[i];
        if (g.population < living::kSickCrowd || g.survival.mobile()) continue;  // settled and crowded
        for (int k = living::kFirstAnimal; k <= living::kColdHerd; ++k) {
            if (!((g.tamed >> k) & 1u) || !living::open_to(g, k) || living::fit_for(world, &g, k, g.cell) < living::kUseFit) continue;
            if (unit(key_of(seed, year, static_cast<uint64_t>(g.id), static_cast<uint64_t>(k))) < living::kSickRise)
                struck.push_back({i, k, true});
        }
    }
    // Where it passes: from places where it goes round, as they were at the year's start.
    auto going_bits = [](const Group &g) {
        living::Bits b = 0;
        for (int k = living::kFirstAnimal; k <= living::kColdHerd; ++k)
            if (living::going(g, k)) b |= living::bit(k);
        return b;
    };
    auto open_bits = [](const Group &g) {
        living::Bits b = 0;
        for (int k = living::kFirstAnimal; k <= living::kColdHerd; ++k)
            if (living::open_to(g, k)) b |= living::bit(k);
        return b;
    };
    std::vector<living::Bits> goes(s.groups.size(), 0), open(s.groups.size(), 0);
    bool any = !struck.empty();
    for (size_t i = 0; i < s.groups.size(); ++i) {
        goes[i] = s.groups[i].population > 0.0 ? going_bits(s.groups[i]) : 0;
        open[i] = s.groups[i].population > 0.0 ? open_bits(s.groups[i]) : 0;
        any = any || goes[i];
    }
    if (!any) return;
    auto already = [&](size_t i, int k) {
        for (const Struck &q : struck)
            if (q.group == i && q.kind == k) return true;
        return false;
    };
    std::unordered_map<int32_t, size_t> index;
    for (size_t i = 0; i < s.groups.size(); ++i) index[s.groups[i].id] = i;
    for (const TradeLink &l : s.links) {
        const auto ia = index.find(l.a), ib = index.find(l.b);
        if (ia == index.end() || ib == index.end()) continue;
        for (int dir = 0; dir < 2; ++dir) {
            const size_t fi = dir ? ib->second : ia->second, ti = dir ? ia->second : ib->second;
            const living::Bits carried = static_cast<living::Bits>(goes[fi] & open[ti]);
            if (!carried) continue;
            for (int k = living::kFirstAnimal; k <= living::kColdHerd; ++k) {
                if (!((carried >> k) & 1u) || already(ti, k)) continue;
                const double u = unit(key_of(seed ^ 0x7Dull, year, (static_cast<uint64_t>(s.groups[fi].id) << 32) | static_cast<uint32_t>(s.groups[ti].id),
                                             static_cast<uint64_t>(k)));
                if (u < living::kSickTrade) struck.push_back({ti, k, false});
            }
        }
    }
    // With the herds: a livestock route from a place where its herd's sickness goes round carries it.
    // Phase 4: long multi-hop rare-good roads also carry contagion hop-by-hop between markets.
    for (const Route &r : s.routes) {
        if (!r.open || (r.arrived <= 0.0 && r.arrived_last <= 0.0)) continue;
        if (r.good == economy::kLivestock) {
            const auto fi = index.find(r.from), ti = index.find(r.to);
            if (fi == index.end() || ti == index.end()) continue;
            const int k = s.groups[fi->second].herd;
            if (k < 0 || !((goes[fi->second] >> k) & 1u) || !((open[ti->second] >> k) & 1u) || already(ti->second, k)) continue;
            if (unit(key_of(seed ^ 0x11F3ull, year, static_cast<uint64_t>(r.id), static_cast<uint64_t>(k))) < living::kSickLivestock)
                struck.push_back({ti->second, k, false});
        } else if (economy::is_rare(r.good) && r.hops.size() >= 3) {
            for (size_t h = 1; h < r.hops.size(); ++h) {
                const auto ia = index.find(r.hops[h - 1]), ib = index.find(r.hops[h]);
                if (ia == index.end() || ib == index.end()) continue;
                for (int dir = 0; dir < 2; ++dir) {
                    const size_t fi = dir ? ib->second : ia->second, ti = dir ? ia->second : ib->second;
                    const living::Bits carried = static_cast<living::Bits>(goes[fi] & open[ti]);
                    if (!carried) continue;
                    for (int k = living::kFirstAnimal; k <= living::kColdHerd; ++k) {
                        if (!((carried >> k) & 1u) || already(ti, k)) continue;
                        const double u = unit(key_of(seed ^ 0x51C5ull, year,
                                                     (static_cast<uint64_t>(r.id) << 16) ^ static_cast<uint64_t>(h * 4 + dir),
                                                     static_cast<uint64_t>(k)));
                        if (u < living::kSickTrade * 0.5) struck.push_back({ti, k, false});
                    }
                }
            }
        }
    }
    {
        std::unordered_map<int32_t, living::Bits> sick;
        living::Bits present = 0;  // the sicknesses going round: only places open to one look about them
        for (size_t i = 0; i < s.groups.size(); ++i)
            if (goes[i]) {
                sick[s.groups[i].cell] |= goes[i];
                present |= goes[i];
            }
        if (!sick.empty()) {
            const double km = living::cell_km(world);
            const int reach = std::max(1, static_cast<int>(std::ceil(living::kNeighbourKm / km)));
            // The sick near each place open to one of their sicknesses; looked for from
            // whichever side is fewer (the rings are symmetric, so either finds the same).
            std::vector<living::Bits> near(s.groups.size(), 0);
            std::unordered_map<int32_t, std::vector<size_t>> open_at;
            for (size_t i = 0; i < s.groups.size(); ++i)
                if (present & open[i]) open_at[s.groups[i].cell].push_back(i);
            size_t opened = 0;
            for (const auto &entry : open_at) opened += entry.second.size();
            if (sick.size() < opened) {
                for (const auto &[c, ills] : sick)
                    for (const int32_t c2 : world.rings(c, reach)) {
                        const auto it = open_at.find(c2);
                        if (it == open_at.end() || world.distance_km(c, c2) > living::kNeighbourKm) continue;
                        for (const size_t i : it->second) near[i] |= ills & open[i];
                    }
            } else {
                for (const auto &[c, list] : open_at)
                    for (const int32_t c2 : world.rings(c, reach)) {
                        const auto it = sick.find(c2);
                        if (it == sick.end() || world.distance_km(c, c2) > living::kNeighbourKm) continue;
                        for (const size_t i : list) near[i] |= it->second & open[i];
                    }
            }
            for (size_t i = 0; i < s.groups.size(); ++i) {
                const Group &g = s.groups[i];
                if (!near[i]) continue;
                for (int k = living::kFirstAnimal; k <= living::kColdHerd; ++k) {
                    if (!((near[i] >> k) & 1u) || already(i, k)) continue;
                    if (unit(key_of(seed ^ 0xA1Bull, year, static_cast<uint64_t>(g.id), static_cast<uint64_t>(k))) < living::kSickNeighbour)
                        struck.push_back({i, k, false});
                }
            }
        }
    }
    if (struck.empty()) return;
    // The toll: light where they have long lived among the herd, heavy among strangers
    // to it; of those born since it last went round, where it died out.
    std::vector<double> dead(struck.size(), 0.0);
    for (size_t j = 0; j < struck.size(); ++j) {
        Group &g = s.groups[struck[j].group];
        const int k = struck[j].kind;
        if ((g.ills >> k) & 1u) struck[j].ago = g.ill_ago[living::herd_slot(k)];
        const double share = std::min(living::kSickMaxShare, (living::exposed(g, k) ? living::kSickKeeper : living::kSickStranger) *
                                                                 plague_crowding(g) * living::unguarded(g, k) *
                                                                 (1.0 - 0.25 * g.culture.use[culture::kTending]));
        const double d = std::clamp(g.population * share, 0.0, std::max(0.0, g.population - people::kMinGroup));
        g.population -= d;
        lose_people(s, g, d, 0.0);
        dead[j] = d;
    }
    tell_sickness(x, struck, dead);
    for (const Struck &q : struck) {
        Group &g = s.groups[q.group];
        g.ills |= living::bit(q.kind);
        g.ill_ago[living::herd_slot(q.kind)] = 0;
    }
}

int usable_kind(Ctx &x, const Group &g, bool animal, bool *wild) {
    // (Where the planet's animals are counted, a herd takes generations to win: wildlife_people.cpp.)
    const living::Bits ready = static_cast<living::Bits>(living::wild_at(x.s, g.cell) & (x.s.wildlife.born ? living::kAll & ~living::kAnimals : living::kAll));
    const living::Bits bits = static_cast<living::Bits>(g.tamed | ready);
    const int k = living::best_kind(x.world, bits, g.cell, animal, &g);
    if (wild) *wild = k >= 0 && !((g.tamed >> k) & 1u);
    return k;
}

double kind_factor(SocietyWorld &world, const Group &g, int k, int cell, int which) {
    if (k < 0) return 0.0;
    const double f = living::fit_for(world, &g, k, cell);
    if (f < living::kUseFit) return 0.0;
    const living::Kind &kd = living::kind(k);
    return living::fit_share(f) * (which == 0 ? kd.field_yield : which == 1 ? kd.flood_yield : kd.herd_yield);
}

void tame(Ctx &x, Group &g, int k, bool wild, std::vector<living::Bits> *people_bits, int16_t strain) {
    const living::Bits bit = living::bit(k);
    if (g.tamed & bit) return;
    g.tamed |= bit;
    g.adapt[static_cast<size_t>(k)] = wild ? 0 : strain;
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

// Kinds adapt (living.h): each kind a place lives by, grown outside the
// climate it thrives in, is bred a little each year toward the place's own.
// The first time a kind grows where its wild ancestor could not is told.
void yearly_breeding(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const int max_units = static_cast<int>(living::kAdaptMax * living::kAdaptUnits);
    const int base_rate = static_cast<int>(std::lround(living::kAdaptRate * living::kAdaptUnits));
    for (Group &g : s.groups) {
        if (g.population <= 0.0 || g.cell < 0) continue;
        const int used[3] = {g.way == Way::Farming ? g.crop : -1, g.way != Way::Foraging ? g.herd : -1, g.fibre};
        const double t = world.land(g.cell).temp_c;
        for (const int k : used) {
            if (k < 0) continue;
            const int rate = k == g.crop && s.active_project(Society::OrchardKeeper, g.id) ? 2 * base_rate : base_rate;
            const living::Kind &kd = living::kind(k);
            int16_t &a = g.adapt[static_cast<size_t>(k)];
            const double c = static_cast<double>(a) / living::kAdaptUnits;
            // Toward the band that would hold this land's temperature, never past it.
            int to = a;
            if (t < kd.temp_lo1 + c)
                to = std::max(static_cast<int>(a) - rate, static_cast<int>(std::floor((t - kd.temp_lo1) * living::kAdaptUnits)));
            else if (t > kd.temp_hi1 + c)
                to = std::min(static_cast<int>(a) + rate, static_cast<int>(std::ceil((t - kd.temp_hi1) * living::kAdaptUnits)));
            a = static_cast<int16_t>(std::clamp(to, -max_units, max_units));
            // Grown where the wild kind could not grow.
            if (living::fit_at(world, k, g.cell) >= living::kUseFit || living::fit_for(world, &g, k, g.cell) < living::kUseFit) continue;
            const bool colder = living::shift_of(g, k) < 0.0;
            bool told = false;
            for (const living::FirstBred &f : s.living.breds) told = told || (f.kind == k && f.colder == colder);
            if (told) continue;
            s.living.breds.push_back({k, g.cell, g.id, g.people, static_cast<float>(x.now), colder});
            const std::string where = g.name.empty() ? g.place : g.name;
            RecordEntry e;
            e.years = x.now;
            e.kind = RecordKind::Culture;
            e.has_place = true;
            e.place = world.grid().center(g.cell);
            e.people = g.people;
            e.title = std::string("The ") + kd.name + ", bred for " + (colder ? "colder" : "hotter") + " land";
            e.text = "At " + where + ", " + who(x, g.people) + (kd.animal ? " keep the " : " grow the ") + kd.name + " where its wild ancestor " +
                     (kd.animal ? "could never live" : "could never grow") + ": generations of choosing what did best have made it " +
                     counted(std::fabs(living::shift_of(g, k)), "degree") + " " + (colder ? "hardier to cold" : "fonder of heat") + ".";
            e.cause = "Kinds grown at the edge of their climate are bred, a little each generation, for the land they are grown on.";
            e.next = "The bred kind travels with their migrants and their trade, and can go on into land beyond.";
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
            ev.first = news::FirstScope::World;
            notify_event(x, std::move(ev));
        }
    }
}

void yearly_living(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    living::sync_living(s, world, x.now);
    if (s.groups.empty()) return;
    const uint64_t seed = world.seed() ^ 0x7A3E11ull;
    const uint64_t year = static_cast<uint64_t>(s.year_index());
    std::vector<living::Bits> people_bits(static_cast<size_t>(std::max(s.next_people, 0)), 0);
    for (const Group &g : s.groups)
        if (g.people >= 0 && static_cast<size_t>(g.people) < people_bits.size()) people_bits[static_cast<size_t>(g.people)] |= g.tamed;
    // Taming: those who live among a wild kind that fits their land may keep it.
    // Plants are tended by settled people; animals by anyone (on and off screen).
    for (Group &g : s.groups) {
        if (g.population <= 0.0) continue;
        const living::Bits wild = static_cast<living::Bits>(living::wild_at(s, g.cell) & ~g.tamed);
        if (!wild) continue;
        for (int k = 0; k < living::kKinds; ++k) {
            if (!((wild >> k) & 1u)) continue;
            if (!living::is_animal(k) && g.survival.home != Home::Village) continue;
            if (!wildlife::tamed_at_once(s.wildlife, k)) continue;
            if (living::fit_at(world, k, g.cell) < living::kUseFit) continue;
            if (unit(key_of(seed, year, static_cast<uint64_t>(g.id), static_cast<uint64_t>(k))) < living::kTameChance)
                tame(x, g, k, true, &people_bits);
        }
    }
    // From neighbours: people learn a kind from those who hold it nearby, as
    // farming spread by marriage, raids and copying more than by trade. Of the
    // strains near by, the one that fits their land best.
    {
        struct Held {
            living::Bits bits = 0;
            std::array<int16_t, living::kKinds> lo{}, hi{};  // the coldest and hottest strain of each kind here
        };
        const HexGrid &grid = world.grid();
        const int n_cells = grid.cell_count();
        std::vector<int32_t> held_slot(static_cast<size_t>(n_cells), -1);
        std::vector<Held> held_list;
        held_list.reserve(s.groups.size());
        for (const Group &g : s.groups) {
            if (g.population <= 0.0 || !g.tamed || g.cell < 0 || g.cell >= n_cells) continue;
            int32_t &slot = held_slot[static_cast<size_t>(g.cell)];
            if (slot < 0) {
                slot = static_cast<int32_t>(held_list.size());
                held_list.emplace_back();
            }
            Held &h = held_list[static_cast<size_t>(slot)];
            for (int k = 0; k < living::kKinds; ++k) {
                if (!((g.tamed >> k) & 1u)) continue;
                const int16_t a = g.adapt[static_cast<size_t>(k)];
                const size_t i = static_cast<size_t>(k);
                if (!((h.bits >> k) & 1u)) h.lo[i] = h.hi[i] = a;
                h.lo[i] = std::min(h.lo[i], a);
                h.hi[i] = std::max(h.hi[i], a);
            }
            h.bits |= g.tamed;
        }
        const double km = living::cell_km(world);
        const int reach = std::max(1, static_cast<int>(std::ceil(living::kNeighbourKm / km)));
        const double nb_ang = living::kNeighbourKm / world.radius_km();
        const double nb_cos_hi = nb_ang < kPi ? std::cos(std::max(0.0, nb_ang - 1e-9)) : -2.0;
        const double nb_cos_lo = nb_ang < kPi ? std::cos(std::min(kPi, nb_ang + 1e-9)) : -2.0;
        // Phase 3: per-region summary for off-screen (merged) crop and herd spread.
        const HexGrid &regions = world.regions();
        const size_t nr = static_cast<size_t>(regions.cell_count());
        std::vector<Held> reg_held;
        std::vector<int32_t> reg_lm;
        if (s.aggregates.any) {
            reg_held.resize(nr);
            reg_lm.assign(nr, -1);
            for (const Group &g : s.groups) {
                if (g.population <= 0.0 || !g.tamed) continue;
                const int32_t r = world.region_of(g.cell);
                if (r < 0 || static_cast<size_t>(r) >= nr) continue;
                Held &h = reg_held[static_cast<size_t>(r)];
                if (reg_lm[static_cast<size_t>(r)] < 0) reg_lm[static_cast<size_t>(r)] = world.landmass(g.cell);
                for (int k = 0; k < living::kKinds; ++k) {
                    if (!((g.tamed >> k) & 1u)) continue;
                    const int16_t a = g.adapt[static_cast<size_t>(k)];
                    const size_t i = static_cast<size_t>(k);
                    if (!((h.bits >> k) & 1u)) h.lo[i] = h.hi[i] = a;
                    h.lo[i] = std::min(h.lo[i], a);
                    h.hi[i] = std::max(h.hi[i], a);
                }
                h.bits |= g.tamed;
            }
        }
        struct SpreadPick {
            living::Bits near = 0;
            std::array<double, living::kKinds> best_f{};
            std::array<int16_t, living::kKinds> best_a{};
        };
        const size_t n_groups = s.groups.size();
        std::vector<SpreadPick> picks(n_groups);
        auto scan_group = [&](size_t gi, std::vector<int32_t> &ring_buf) {
            const Group &g = s.groups[gi];
            if (g.population <= 0.0 || (g.tamed & living::kAll) == living::kAll) return;
            if (g.merged && !reg_held.empty()) return;  // merged groups handled sequentially below
            living::Bits want = 0;
            for (int k = 0; k < living::kKinds; ++k)
                if (!((g.tamed >> k) & 1u) && living::fit_reach(world, k, g.cell) >= living::kUseFit) want |= living::bit(k);
            if (!want) return;
            SpreadPick &pick = picks[gi];
            const Vec3 pg = grid.center(g.cell);
            world.rings_into(g.cell, reach, ring_buf);
            for (const int32_t c : ring_buf) {
                const int32_t slot = held_slot[static_cast<size_t>(c)];
                if (slot < 0) continue;
                const Held &h = held_list[static_cast<size_t>(slot)];
                if (!(h.bits & want)) continue;
                const double dp = dot(pg, grid.center(c));
                if (dp < nb_cos_lo) continue;
                if (dp <= nb_cos_hi && world.distance_km(g.cell, c) > living::kNeighbourKm) continue;
                for (int k = 0; k < living::kKinds; ++k) {
                    if (!(((h.bits & want) >> k) & 1u)) continue;
                    const size_t i = static_cast<size_t>(k);
                    for (const int16_t a : {h.lo[i], h.hi[i]}) {
                        const double sh = living::strain_shift(a);
                        const double f = sh == 0.0 ? living::fit_at(world, k, g.cell) : living::fit_shifted(world, k, g.cell, sh);
                        if (f >= living::kUseFit && f > pick.best_f[i]) {
                            pick.best_f[i] = f;
                            pick.best_a[i] = a;
                            pick.near |= living::bit(k);
                        }
                    }
                }
            }
        };
        parallel_for(static_cast<int>(n_groups), 16, [&](int begin, int end) {
            std::vector<int32_t> ring_buf;
            for (int gi = begin; gi < end; ++gi) scan_group(static_cast<size_t>(gi), ring_buf);
        }, 32);
        for (size_t gi = 0; gi < n_groups; ++gi) {
            Group &g = s.groups[gi];
            if (g.population <= 0.0 || (g.tamed & living::kAll) == living::kAll) continue;
            SpreadPick &pick = picks[gi];
            if (g.merged && !reg_held.empty()) {
                living::Bits want = 0;
                for (int k = 0; k < living::kKinds; ++k)
                    if (!((g.tamed >> k) & 1u) && living::fit_reach(world, k, g.cell) >= living::kUseFit) want |= living::bit(k);
                if (!want) continue;
                auto offer = [&](const Held &h) {
                    for (int k = 0; k < living::kKinds; ++k) {
                        if (!(((h.bits & want) >> k) & 1u)) continue;
                        const size_t i = static_cast<size_t>(k);
                        for (const int16_t a : {h.lo[i], h.hi[i]}) {
                            const double sh = living::strain_shift(a);
                            const double f = sh == 0.0 ? living::fit_at(world, k, g.cell) : living::fit_shifted(world, k, g.cell, sh);
                            if (f >= living::kUseFit && f > pick.best_f[i]) {
                                pick.best_f[i] = f;
                                pick.best_a[i] = a;
                                pick.near |= living::bit(k);
                            }
                        }
                    }
                };
                const int32_t r = world.region_of(g.cell);
                if (r >= 0 && static_cast<size_t>(r) < nr) {
                    if (reg_held[static_cast<size_t>(r)].bits & want) offer(reg_held[static_cast<size_t>(r)]);
                    const int32_t lm = world.landmass(g.cell);
                    for (int e = regions.neighbor_begin(r); e < regions.neighbor_end(r); ++e) {
                        const size_t nb = static_cast<size_t>(regions.neighbor(e));
                        if ((reg_held[nb].bits & want) && (lm < 0 || reg_lm[nb] == lm)) offer(reg_held[nb]);
                    }
                }
            }
            if (!pick.near) continue;
            for (int k = 0; k < living::kKinds; ++k) {
                if (!((pick.near >> k) & 1u)) continue;
                const double f = pick.best_f[static_cast<size_t>(k)];
                if (unit(key_of(seed ^ 0x3B9Full, year, static_cast<uint64_t>(g.id), static_cast<uint64_t>(k))) < living::kNeighbourSpread * f)
                    tame(x, g, k, false, &people_bits, pick.best_a[static_cast<size_t>(k)]);
            }
        }
    }
    // Garden plants: a wintered village with field land that no crop it holds
    // or finds wild will grow on comes, in time, to tend what the land has.
    for (Group &g : s.groups) {
        if (g.population <= 0.0 || g.survival.home != Home::Village || ((g.tamed >> living::kGardenPlants) & 1u)) continue;
        const LandYield &y = world.land(g.cell);
        if (y.fields <= 0.0 && y.floodplain <= 0.0) continue;
        const living::Bits plants = static_cast<living::Bits>((g.tamed | living::wild_at(s, g.cell)) & living::kFood);
        if (living::best_factor(world, plants, g.cell, 0) > 0.0 || living::best_factor(world, plants, g.cell, 1) > 0.0) continue;
        if (living::fit_at(world, living::kGardenPlants, g.cell) < living::kUseFit) continue;
        if (unit(key_of(seed ^ 0x6A7Dull, year, static_cast<uint64_t>(g.id), 0)) < living::kGardenChance)
            tame(x, g, living::kGardenPlants, true, &people_bits);
    }
    // Along trade: a kind one end holds and the other's land takes.
    int32_t top_gid = 0;
    for (const Group &g : s.groups) top_gid = std::max(top_gid, g.id);
    std::vector<int32_t> group_idx(static_cast<size_t>(top_gid) + 1, -1);
    for (size_t i = 0; i < s.groups.size(); ++i) group_idx[static_cast<size_t>(s.groups[i].id)] = static_cast<int32_t>(i);
    auto group_fast = [&](int32_t id) -> Group * {
        if (id < 0 || id > top_gid) return nullptr;
        const int32_t gi = group_idx[static_cast<size_t>(id)];
        return gi >= 0 ? &s.groups[static_cast<size_t>(gi)] : nullptr;
    };
    for (const TradeLink &l : s.links) {
        Group *a = group_fast(l.a), *b = group_fast(l.b);
        if (!a || !b) continue;
        for (int dir = 0; dir < 2; ++dir) {
            const Group &from = dir ? *b : *a;
            Group &to = dir ? *a : *b;
            if (to.merged) continue;
            const living::Bits carried = static_cast<living::Bits>(from.tamed & ~to.tamed);
            if (!carried) continue;
            for (int k = 0; k < living::kKinds; ++k) {
                if (!((carried >> k) & 1u)) continue;
                const double f = living::fit_shifted(world, k, to.cell, living::shift_of(from, k));
                if (f < living::kUseFit) continue;
                const double u = unit(key_of(seed ^ 0x5D1Eull, year, (static_cast<uint64_t>(from.id) << 32) | static_cast<uint32_t>(to.id),
                                             static_cast<uint64_t>(k)));
                if (u < living::kTradeSpread * f) tame(x, to, k, false, &people_bits, from.adapt[static_cast<size_t>(k)]);
            }
        }
    }
    // With the goods: a grain route carries seed of the sender's crop, a
    // livestock route breeding stock of its herd, to the taker.
    for (const Route &r : s.routes) {
        if (!r.open || (r.good != economy::kGrain && r.good != economy::kLivestock) || (r.arrived <= 0.0 && r.arrived_last <= 0.0)) continue;
        const Group *from = group_fast(r.from);
        Group *to = group_fast(r.to);
        const int k = living::goods_kind(s, r.good, r.from);
        if (!from || !to || k < 0 || to->merged || to->population <= 0.0 || ((to->tamed >> k) & 1u)) continue;
        const double f = living::fit_shifted(world, k, to->cell, living::shift_of(*from, k));
        if (f < living::kUseFit) continue;
        if (unit(key_of(seed ^ 0x600Dull, year, static_cast<uint64_t>(r.id), static_cast<uint64_t>(k))) < living::kGoodsSpread * f)
            tame(x, *to, k, false, &people_bits, from->adapt[static_cast<size_t>(k)]);
    }
    for (Group &g : s.groups) {
        g.crop = static_cast<int8_t>(living::crop_of(world, g));
        g.herd = static_cast<int8_t>(living::herd_of(world, g));
        int fibre = -1;
        living::fibre_factor(world, g, &fibre);
        g.fibre = static_cast<int8_t>(fibre);
    }
    yearly_breeding(x);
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
    yearly_sickness(x);
}

}  // namespace detail

}  // namespace societas
