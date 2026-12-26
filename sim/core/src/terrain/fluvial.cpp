#include "societas/terrain/fluvial.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <queue>

#include "societas/grid/grid_mapping.h"
#include "societas/hydrology/drainage.h"
#include "societas/hydrology/flood.h"
#include "societas/util/noise.h"
#include "societas/util/parallel.h"

namespace societas::fluvial {

namespace {

constexpr double kCatchmentSr = 1.0e-4;  // about 4,000 km2 on an Earth: a stream this size cuts at the base rate
constexpr double kRate = 0.10;           // how much of its drop such a stream takes off a cell in a pass
constexpr double kCreep = 0.045;          // how much of the way to its neighbours' mean a slope slides in a pass
constexpr double kFill = 0.10;           // how much of a shallow hollow silts up in a pass
constexpr double kDeepHollowM = 90.0;    // deeper than this stays a basin
constexpr size_t kPuddleCells = 3;       // a hollow of this many cells or fewer is not left as a lake
// A shallow hollow that gathers from a country this many times its own size is on a river that carries
// enough silt to fill it: it becomes a stretch of valley floor, not a lake.
constexpr double kSiltRatio = 8.0;
constexpr double kRiverSilt = 0.5;       // how much of such a hollow fills in a pass

std::shared_ptr<const GridMapping> mapping(int fine, int coarse) {
    static std::mutex mu;
    static std::map<std::pair<int, int>, std::shared_ptr<const GridMapping>> cache;
    std::lock_guard<std::mutex> lock(mu);
    auto &slot = cache[{fine, coarse}];
    if (!slot) slot = std::make_shared<GridMapping>(HexGrid::get(fine), HexGrid::get(coarse));
    return slot;
}

double cell_rad(const HexGrid &g) { return std::sqrt(4.0 * kPi / g.cell_count()); }

// Each connected hollow the water fills (more than a metre deep), one call per hollow with its cells.
template <class Fn>
void each_hollow(const HexGrid &g, const std::vector<float> &h, const std::vector<uint8_t> &land, const FloodRoute &route,
                 Fn fn) {
    std::vector<uint8_t> seen(g.cell_count(), 0);
    std::vector<int32_t> pool;
    for (int c = 0; c < g.cell_count(); ++c) {
        if (seen[c] || !land[c] || route.filled[c] - h[c] <= 1.0f) continue;
        pool.assign(1, c);
        seen[c] = 1;
        for (size_t i = 0; i < pool.size(); ++i)
            for (int e = g.neighbor_begin(pool[i]); e < g.neighbor_end(pool[i]); ++e) {
                const int k = g.neighbor(e);
                if (seen[k] || !land[k] || route.filled[k] - h[k] <= 1.0f) continue;
                seen[k] = 1;
                pool.push_back(k);
            }
        fn(pool);
    }
}

// Whether the river through a hollow fills it: it is shallow, and its catchment dwarfs it.
bool silts_up(const HexGrid &g, const std::vector<float> &h, const FloodRoute &route, const std::vector<double> &area,
              const std::vector<int32_t> &pool) {
    double own = 0.0, gathers = 0.0, depth = 0.0;
    for (const int32_t p : pool) {
        own += g.area(p);
        gathers = std::max(gathers, area[p]);
        depth = std::max<double>(depth, route.filled[p] - h[p]);
    }
    return depth < kDeepHollowM && gathers > kSiltRatio * own;
}

// The hollows a river fills, and the rims the other basins spill over. A river leaving a basin would in
// time cut through its rim and drain it; leaving those rims alone keeps the closed basins and lakes a land
// has (and the salt they leave).
void find_basins(const HexGrid &g, const std::vector<float> &h, const std::vector<uint8_t> &land, const FloodRoute &route,
                 const std::vector<double> &area, std::vector<uint8_t> &rim, std::vector<uint8_t> &silting) {
    rim.assign(g.cell_count(), 0);
    silting.assign(g.cell_count(), 0);
    each_hollow(g, h, land, route, [&](const std::vector<int32_t> &pool) {
        if (silts_up(g, h, route, area, pool)) {
            for (const int32_t p : pool) silting[p] = 1;
            return;
        }
        if (pool.size() < 2) return;
        for (const int32_t p : pool) {
            const int r = route.receiver[p];
            if (r >= 0 && route.filled[r] - h[r] <= 1.0f) rim[r] = 1;
        }
    });
}

// Each cell's catchment on a flood route, from the divides down.
void catchments(const HexGrid &g, const std::vector<uint8_t> &land, const FloodRoute &route, std::vector<double> &area) {
    for (int c = 0; c < g.cell_count(); ++c) area[c] = g.area(c);
    for (auto it = route.order.rbegin(); it != route.order.rend(); ++it) {
        const int r = route.receiver[*it];
        if (r >= 0 && land[r]) area[r] += area[*it];
    }
}

// What is left at the end: puddles of a cell or two, and the hollows on the rivers, levelled.
void fill_hollows(const HexGrid &g, std::vector<float> &h, const std::vector<uint8_t> &land, double sea) {
    FloodRoute route;
    flood_route(g, h, land, sea, route);
    wander(g, h, route, drainage::kWanderSeed, drainage::kWander);
    std::vector<double> area(g.cell_count());
    catchments(g, land, route, area);
    each_hollow(g, h, land, route, [&](const std::vector<int32_t> &pool) {
        if (pool.size() > kPuddleCells && !silts_up(g, h, route, area, pool)) return;
        for (const int32_t p : pool) h[p] = route.filled[p] + 0.02f;
    });
}

}  // namespace

int passes_for(int level) { return level <= 5 ? 14 : level == 6 ? 10 : level == 7 ? 7 : 4; }

void carry(const HexGrid &coarse, const std::vector<float> &carving, const HexGrid &fine, std::vector<float> &elevation,
           double sea_m) {
    const auto map = mapping(fine.level(), coarse.level());
    // A coarse grid's valleys run along its own axes: laid on the finer grid through a wandering lens, they wind.
    const GradientNoise warp(0x5eed0000ull + static_cast<uint64_t>(coarse.level()));
    const double wave = 1.0 / (2.6 * cell_rad(coarse)), reach = 1.1 * cell_rad(coarse);
    parallel_for(fine.cell_count(), parallel_threads(), [&](int b, int e) {
        for (int c = b; c < e; ++c) {
            float &h = elevation[c];
            if (h <= sea_m) continue;
            const Vec3 p = fine.center(c);
            const Vec3 q = p * wave;
            const Vec3 off{warp.fbm(q, 2), warp.fbm(q + Vec3{13.1, 2.7, 5.3}, 2), warp.fbm(q + Vec3{-4.2, 9.9, -7.4}, 2)};
            const int at = fine.cell_at(normalize(p + off * reach));
            h = std::max(static_cast<float>(sea_m) + 1.0f, h + map->interpolate_at(carving.data(), at));
        }
    }, 1024);
}

void erode(const HexGrid &g, std::vector<float> &h, uint64_t seed, int passes, const FluvialStyle &style) {
    const int n = g.cell_count();
    const double strength = style.strength, sea = style.sea_m;
    const float shore = static_cast<float>(sea) + 1.0f;
    // Roughness new at this size, for the streams of this size to gather along.
    const GradientNoise noise(seed * 7 + 40 + static_cast<uint64_t>(g.level()));
    const double freq = 1.0 / (4.0 * cell_rad(g));
    parallel_for(n, parallel_threads(), [&](int b, int e) {
        for (int c = b; c < e; ++c) {
            if (h[c] <= sea) continue;
            const Vec3 p = g.center(c) * freq;
            const double amp = std::min(240.0, 38.0 + 0.11 * (h[c] - sea)) * strength;
            h[c] = std::max(shore, h[c] + static_cast<float>(amp * noise.fbm(p, 3, 2.0, 0.6) * 1.8));
        }
    }, 1024);
    std::vector<uint8_t> land(n);
    for (int c = 0; c < n; ++c) land[c] = h[c] > sea;
    // Each region's mean height before the rivers cut it, on a grid broad enough to hold a basin: what they
    // take is made up as they go (the land rising as it is worn), so ranges stay high and lowlands low.
    const auto map = mapping(g.level(), std::max(3, g.level() - 3));
    const HexGrid &cg = map->coarse();
    std::vector<float> over(n), then(cg.cell_count()), now(cg.cell_count()), ratio(cg.cell_count());
    auto broad_mean = [&](std::vector<float> &out) {
        for (int c = 0; c < n; ++c) over[c] = land[c] ? static_cast<float>(h[c] - sea) : 0.0f;
        map->restrict_mean(over.data(), out.data());
        std::vector<float> a(out);
        for (int c = 0; c < cg.cell_count(); ++c) {
            float sum = out[c];
            for (int e = cg.neighbor_begin(c); e < cg.neighbor_end(c); ++e) sum += out[cg.neighbor(e)];
            a[c] = sum / (1.0f + static_cast<float>(cg.neighbor_count(c)));
        }
        out.swap(a);
    };
    broad_mean(then);
    const std::vector<float> ceiling(h);  // no ridge rises above the land it was cut from

    FloodRoute route;
    std::vector<double> area(n);
    std::vector<float> next(n);
    std::vector<uint8_t> rim, silting;
    for (int pass = 0; pass < passes; ++pass) {
        flood_route(g, h, land, sea, route);
        wander(g, h, route, drainage::kWanderSeed, drainage::kWander);
        catchments(g, land, route, area);
        find_basins(g, h, land, route, area, rim, silting);
        // Each cell cut toward the one it drains to, outlets first, so a whole valley deepens at once.
        for (const int c : route.order) {
            const int r = route.receiver[c];
            if (r < 0 || rim[c]) continue;
            const float hollow = route.filled[c] - h[c];
            if (hollow > 1.0f) {
                if (hollow < kDeepHollowM) h[c] += static_cast<float>((silting[c] ? kRiverSilt : kFill) * hollow);
                continue;
            }
            const double target = land[r] ? h[r] : sea;
            if (h[c] <= target) continue;
            const double f = kRate * strength * std::sqrt(area[c] / kCatchmentSr);
            h[c] = static_cast<float>(std::max({sea + 1.0, target + 0.05, (h[c] + f * target) / (1.0 + f)}));
        }
        // Slopes creep.
        parallel_for(n, parallel_threads(), [&](int b, int e) {
            for (int c = b; c < e; ++c) {
                if (!land[c]) {
                    next[c] = h[c];
                    continue;
                }
                double sum = 0.0;
                for (int k = g.neighbor_begin(c); k < g.neighbor_end(c); ++k)
                    sum += std::max(static_cast<float>(sea), h[g.neighbor(k)]);
                const double mean = sum / g.neighbor_count(c);
                next[c] = static_cast<float>(std::max(sea + 1.0, h[c] + kCreep * strength * (mean - h[c])));
            }
        }, 1024);
        h.swap(next);
        // Puddles of a cell or two silt up (the noise leaves many, and they read as holes, not lakes).
        if (pass == passes - 1) fill_hollows(g, h, land, sea);
        // The land rises again by what it lost, region by region, as a plateau does when its valleys are cut.
        broad_mean(now);
        for (int c = 0; c < cg.cell_count(); ++c) ratio[c] = now[c] > 0.5f ? std::clamp(then[c] / now[c], 0.8f, 3.0f) : 1.0f;
        parallel_for(n, parallel_threads(), [&](int b, int e) {
            for (int c = b; c < e; ++c)
                if (land[c]) {
                    const double up = sea + (h[c] - sea) * map->interpolate_at(ratio.data(), c);
                    h[c] = std::max(shore, static_cast<float>(std::min<double>(up, std::max(h[c], ceiling[c]))));
                }
        }, 1024);
    }
}

}  // namespace societas::fluvial
