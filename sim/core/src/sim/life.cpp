#include "societas/sim/life.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include "societas/util/parallel.h"

namespace societas {

namespace {

double smoothstep(double e0, double e1, double x) {
    const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

// The chemistry slows in cold water and its long molecules fall apart in hot
// water: full speed in seas of 15 to 32 C.
double warmth_of(double sea_c) { return smoothstep(0.0, 15.0, sea_c) * (1.0 - smoothstep(32.0, 60.0, sea_c)); }

// Open water beside a coast: liquid through the year and free of sea ice.
double open_water(double sea_c, double ice) { return smoothstep(-1.8, 1.0, sea_c) * (1.0 - ice); }

// Wet-dry cycles need rain to refill the pools; deserts still have some,
// from the tides and the spray (mm per day, annual mean).
double wetness(double rain_mm_day) { return 0.3 + 0.7 * smoothstep(0.1, 1.2, rain_mm_day); }

// Smaller planets lose their inner heat sooner, and with it the vents
// (Mars cooled within a billion or two years); Earth-sized and larger keep it.
double inner_heat(double radius_km) { return smoothstep(0.4, 1.0, radius_km / constants::kEarthRadiusKm); }

}  // namespace

std::vector<float> cradle_scores(const Climate &climate, const ShoreMap &shores, const LifeTuning &tu) {
    const int n = climate.coarse().cell_count();
    std::vector<float> v(n, 0.0f);
    if (static_cast<int>(shores.coarse_share.size()) != n) return v;
    const auto &sea = climate.annual_ocean_temperature();
    const auto &ice = climate.sea_ice();
    const auto &rain = climate.annual_precipitation();
    for (int c = 0; c < n; ++c) {
        const double density = std::min(1.0, shores.coarse_share[c] / tu.full_shore_share);
        v[c] = static_cast<float>(density * open_water(sea[c], ice[c]) * wetness(rain[c]) * warmth_of(sea[c]));
    }
    return v;
}

const char *life_factor_id(int factor) {
    static const char *ids[kLifeFactorCount] = {"water", "warmth", "shores", "vents", "steady"};
    return factor >= 0 && factor < kLifeFactorCount ? ids[factor] : "";
}

ShoreMap find_shores(const GridMapping &mapping, const std::vector<float> &elevation, double ocean_level_m,
                     double radius_km) {
    const HexGrid &fg = mapping.fine();
    const HexGrid &cg = mapping.coarse();
    const int nf = fg.cell_count();
    ShoreMap s;
    s.fine.assign(nf, 0);
    parallel_for(nf, parallel_threads(), [&](int b, int e) {
        for (int f = b; f < e; ++f) {
            const double h = elevation[f] - ocean_level_m;
            if (std::fabs(h) > kShoreBandM) continue;
            const bool land = h > 0.0;
            for (int k = fg.neighbor_begin(f); k < fg.neighbor_end(f); ++k) {
                if ((elevation[fg.neighbor(k)] - ocean_level_m > 0.0) != land) {
                    s.fine[f] = 1;
                    break;
                }
            }
        }
    });
    s.coarse_share.assign(cg.cell_count(), 0.0f);
    parallel_for(cg.cell_count(), parallel_threads(), [&](int b, int e) {
        for (int c = b; c < e; ++c) {
            double total = 0.0, shore = 0.0;
            for (int k = mapping.child_begin(c); k < mapping.child_end(c); ++k) {
                const int f = mapping.child(k);
                total += fg.area(f);
                if (s.fine[f]) shore += fg.area(f);
            }
            s.coarse_share[c] = total > 0.0 ? static_cast<float>(shore / total) : 0.0f;
        }
    }, 1024);
    for (int f = 0; f < nf; ++f)
        if (s.fine[f]) s.fine_cells.push_back(f);
    s.cell_km = std::sqrt(4.0 * kPi * radius_km * radius_km / nf);
    return s;
}

LifeOdds assess_life(const Climate &climate, const ShoreMap &shores, double radius_km, const History &history,
                     double time_years, double tide, const LifeTuning &tu) {
    LifeOdds o;
    const HexGrid &g = climate.coarse();
    const int n = g.cell_count();
    const auto &land = climate.land_share();
    const auto &sea = climate.annual_ocean_temperature();
    const auto &ice = climate.sea_ice();
    const auto &rain = climate.annual_precipitation();
    const double liquid = climate.liquid_ocean_share();

    // The sea's mean temperature where it is liquid, and the coast that
    // can hold pools: low coast beside open water, counted by length.
    double sea_sum = 0.0, sea_area = 0.0, shore_km = 0.0, best = 0.0;
    const double km2 = radius_km * radius_km;
    for (int c = 0; c < n; ++c) {
        const double a = g.area(c) * (1.0 - land[c]);
        if (sea[c] > -1.8f) {
            sea_sum += a * sea[c];
            sea_area += a;
        }
        if (shores.coarse_share.empty() || shores.cell_km <= 0.0) continue;
        // A coastline has a low cell on each side: half the strip's area
        // over a cell's width is its length.
        const double shore_area_km2 = shores.coarse_share[c] * g.area(c) * km2;
        const double quality = open_water(sea[c], ice[c]) * wetness(rain[c]) * warmth_of(sea[c]);
        shore_km += 0.5 * shore_area_km2 / shores.cell_km * quality;
        best = std::max(best, std::min(1.0, shores.coarse_share[c] / tu.full_shore_share) * quality);
    }
    o.best_cradle = best;
    o.sea_temperature_c = sea_area > 0.0 ? sea_sum / sea_area : -1.8;
    o.shore_km = shore_km;

    o.factor[kLifeWater] = smoothstep(0.15, 0.75, liquid);
    o.factor[kLifeWarmth] = sea_area > 0.0 ? warmth_of(o.sea_temperature_c) : 0.0;
    // Every stretch of low coast beside open, wet, mild water is another
    // chance: the more of it, the better the odds.
    // And the best bay is a chance of its own: two independent chances, so
    // one perfect warm bay counts alongside miles of average coast.
    const double coast = std::min(1.0, shore_km / tu.full_coast_km);
    o.factor[kLifeShores] = 1.0 - (1.0 - coast) * (1.0 - tu.best_bay_weight * best * best);
    // A moon's tides fill tidal pools along those coasts.
    o.tide = std::max(0.0, tide);
    o.factor[kLifeShores] = std::min(1.0, o.factor[kLifeShores] * (1.0 + tu.tide_gain * std::min(o.tide, 2.0)));
    // Vents need a sea floor; they work under ice too, more slowly once
    // most of the sea has frozen.
    const double ocean = climate.ocean_area_share();
    o.factor[kLifeVents] =
        inner_heat(radius_km) * std::min(1.0, ocean / 0.4) * (0.5 + 0.5 * smoothstep(0.0, 0.6, liquid));

    // A steady climate lets the chemistry build up: the range of the global
    // annual mean over the window (a game rule, not a measured rate).
    double lo = 1e9, hi = -1e9;
    for (const auto &s : history.samples()) {
        if (time_years - s.time_years > tu.steady_window_years) continue;
        lo = std::min(lo, s.mean_temperature_c);
        hi = std::max(hi, s.mean_temperature_c);
    }
    o.climate_swing_c = hi >= lo ? hi - lo : 0.0;
    o.factor[kLifeSteady] = 1.0 - 0.5 * smoothstep(1.5, 8.0, o.climate_swing_c);

    const auto &f = o.factor;
    const double ponds = tu.pond_weight * f[kLifeWater] * f[kLifeWarmth] * f[kLifeShores];
    const double vents = tu.vent_weight * f[kLifeVents];
    const double earth = tu.pond_weight * tu.earth_shore_score + tu.vent_weight;
    o.pace = f[kLifeSteady] * (ponds + vents) / earth;
    o.progress_per_myr = o.pace / tu.earth_myr;

    // What holds the pace back most. A frozen or cold sea comes first: it
    // zeroes the other factors of the shore route too, so improving any one
    // of them alone would show no gain. Otherwise, the factor whose
    // improvement to 1 would raise the pace most.
    if (f[kLifeWater] < 0.5) {
        o.weakest = kLifeWater;
        return o;
    }
    if (f[kLifeWarmth] < 0.5) {
        o.weakest = kLifeWarmth;
        return o;
    }
    std::array<double, kLifeFactorCount> gain{};
    const double route = tu.pond_weight * f[kLifeSteady];
    gain[kLifeWater] = route * f[kLifeWarmth] * f[kLifeShores] * (1.0 - f[kLifeWater]);
    gain[kLifeWarmth] = route * f[kLifeWater] * f[kLifeShores] * (1.0 - f[kLifeWarmth]);
    gain[kLifeShores] = route * f[kLifeWater] * f[kLifeWarmth] * (1.0 - f[kLifeShores]);
    gain[kLifeVents] = tu.vent_weight * f[kLifeSteady] * (1.0 - f[kLifeVents]);
    gain[kLifeSteady] = (1.0 - f[kLifeSteady]) * (ponds + vents);
    o.weakest = static_cast<int>(std::max_element(gain.begin(), gain.end()) - gain.begin());
    return o;
}

float cradle_value(const Climate &climate, const ShoreMap &shores, int fine_cell, const LifeTuning &tu) {
    if (fine_cell < 0 || fine_cell >= static_cast<int>(shores.fine.size()) || !shores.fine[fine_cell]) return 0.0f;
    return cradle_scores(climate, shores, tu)[climate.mapping().parent(fine_cell)];
}

std::vector<float> cradle_values(const Climate &climate, const ShoreMap &shores, const LifeTuning &tu) {
    const std::vector<float> coarse = cradle_scores(climate, shores, tu);
    std::vector<float> out(shores.fine.size(), -1.0f);
    for (int f : shores.fine_cells) out[f] = coarse[climate.mapping().parent(f)];
    return out;
}

namespace {

// The sea cells of the open seas: those bodies of water, joined below the sea level, that hold a
// fair share of all the sea there is (or the largest, where none does).
std::vector<uint8_t> open_seas(const HexGrid &g, const std::vector<float> &elevation, double ocean_level_m) {
    constexpr double kOpenShare = 0.02;
    const int n = g.cell_count();
    std::vector<int> body(n, -1), queue;
    std::vector<double> area;
    double total = 0.0;
    for (int s = 0; s < n; ++s) {
        if (body[s] >= 0 || elevation[s] - ocean_level_m > 0.0) continue;
        const int id = static_cast<int>(area.size());
        double a = 0.0;
        body[s] = id;
        queue.assign(1, s);
        for (size_t q = 0; q < queue.size(); ++q) {
            const int c = queue[q];
            a += g.area(c);
            for (int k = g.neighbor_begin(c); k < g.neighbor_end(c); ++k) {
                const int m = g.neighbor(k);
                if (body[m] >= 0 || elevation[m] - ocean_level_m > 0.0) continue;
                body[m] = id;
                queue.push_back(m);
            }
        }
        area.push_back(a);
        total += a;
    }
    std::vector<uint8_t> open(n, 0);
    if (area.empty()) return open;
    const double need = std::min(kOpenShare * total, *std::max_element(area.begin(), area.end()));
    for (int c = 0; c < n; ++c) open[c] = body[c] >= 0 && area[body[c]] >= need;
    return open;
}

}  // namespace

int first_life_cell(const Climate &climate, const ShoreMap &shores, const std::vector<float> &elevation,
                    double ocean_level_m, const LifeOdds &odds, const LifeTuning &tu) {
    const double ponds = tu.pond_weight * odds.factor[kLifeWater] * odds.factor[kLifeWarmth] *
                         odds.factor[kLifeShores];
    const double vents = tu.vent_weight * odds.factor[kLifeVents];
    if (ponds >= vents && !shores.fine_cells.empty()) {
        // The best cradle region; within it, its first low-coast cell. On an open sea wherever
        // one has such a coast: what begins in an inland sea could not spread from it.
        const std::vector<float> scores = cradle_scores(climate, shores, tu);
        const HexGrid &g = climate.mapping().fine();
        const std::vector<uint8_t> open = open_seas(g, elevation, ocean_level_m);
        int best = -1, inland = -1;
        float best_v = 0.0f, inland_v = 0.0f;
        for (int f : shores.fine_cells) {
            const float v = scores[climate.mapping().parent(f)];
            bool at_sea = open[f] != 0;
            for (int k = g.neighbor_begin(f); k < g.neighbor_end(f) && !at_sea; ++k) at_sea = open[g.neighbor(k)] != 0;
            if (at_sea && v > best_v) {
                best_v = v;
                best = f;
            } else if (!at_sea && v > inland_v) {
                inland_v = v;
                inland = f;
            }
        }
        if (best < 0) best = inland;
        if (best >= 0) return best;
    }
    // The vents: the deepest sea floor under liquid water.
    const auto &sea = climate.annual_ocean_temperature();
    int best = -1;
    double depth = 0.0;
    for (int f = 0; f < static_cast<int>(elevation.size()); ++f) {
        const double d = ocean_level_m - elevation[f];
        if (d <= 0.0) continue;
        const bool liquid = sea[climate.mapping().parent(f)] > -1.8f;
        if (best < 0 || (liquid && d > depth)) {
            if (!liquid && best >= 0) continue;
            best = f;
            depth = d;
        }
    }
    return best;
}

}  // namespace societas
