#include "societas/terrain/terrain.h"

#include "societas/terrain/fluvial.h"

#include <algorithm>
#include <cmath>

#include "societas/util/parallel.h"

#include "societas/util/noise.h"

namespace societas {

namespace {

// Generator parameters. Kept here so the algorithm reads in one place.
constexpr double kLandShare = 0.30;           // share of the reference sphere that is land
constexpr double kContinentFrequency = 1.15;  // continents a few thousand km across
constexpr double kWarpFrequency = 1.7;
constexpr double kWarpStrength = 0.35;
constexpr double kMountainFrequency = 2.6;
constexpr int kReferenceLevel = 5;            // fixed sample set for the land threshold

}  // namespace

void generate_blank(const HexGrid &grid, std::vector<float> &elevation) {
    elevation.assign(grid.cell_count(), kBlankElevationM);
}

TerrainGenerator::TerrainGenerator(uint64_t seed)
    : warp_(seed * 3 + 1), base_(seed * 3 + 2), mountains_(seed * 3 + 3) {
    // Pick the land threshold from a fixed reference sample set (level 5
    // centers), never from the grid being filled, so every level splits land
    // and ocean in the same place.
    const auto ref = HexGrid::get(kReferenceLevel);
    std::vector<double> values(ref->cell_count());
    double mean = 0.0;
    for (int c = 0; c < ref->cell_count(); ++c) {
        values[c] = continent_signal(ref->center(c));
        mean += values[c];
    }
    mean /= values.size();
    double var = 0.0;
    for (double v : values) var += (v - mean) * (v - mean);
    spread_ = std::sqrt(var / values.size());
    if (spread_ < 1e-9) spread_ = 1.0;
    const size_t k = static_cast<size_t>((1.0 - kLandShare) * (values.size() - 1));
    std::nth_element(values.begin(), values.begin() + k, values.end());
    threshold_ = values[k];
}

double TerrainGenerator::continent_signal(const Vec3 &dir) const {
    // Domain-warped fractal noise: large smooth blobs with ragged coasts.
    const GradientNoise &warp = warp_, &base = base_;
    const Vec3 w{warp.fbm(dir * kWarpFrequency, 3), warp.fbm(dir * kWarpFrequency + Vec3{5.2, 1.3, 7.7}, 3),
                 warp.fbm(dir * kWarpFrequency + Vec3{-3.1, 8.4, 2.6}, 3)};
    return base.fbm(dir * kContinentFrequency + w * kWarpStrength, 6, 2.0, 0.5);
}

double TerrainGenerator::elevation_at(const Vec3 &dir_in) const {
    const Vec3 dir = normalize(dir_in);
    const double z = (continent_signal(dir) - threshold_) / spread_;  // > 0 is land
    const GradientNoise &mountains = mountains_;
    if (z > 0.0) {
        // Lowlands rising inland, plus ridged ranges strongest well inside continents.
        const double lowland = 80.0 + 380.0 * std::pow(std::min(z, 2.5), 1.2);
        const double ridge = mountains.ridged(dir * kMountainFrequency, 6);
        const double range_mask = smoothstep(0.1, 0.9, z) * smoothstep(0.45, 0.85, ridge);
        const double detail = 150.0 * mountains.fbm(dir * 18.0, 3);
        return lowland + 3600.0 * range_mask * ridge + detail;
    }
    // Continental shelf near the coast, then the abyssal plain with mid-ocean rises.
    const double depth = -z;
    const double shelf = -60.0 - 140.0 * smoothstep(0.0, 0.12, depth);
    const double slope = -4000.0 * smoothstep(0.08, 0.6, depth);
    const double rises = 1200.0 * smoothstep(0.55, 0.9, mountains.ridged(dir * 1.9 + Vec3{4, 4, 4}, 4)) *
                         smoothstep(0.4, 1.0, depth);
    return shelf + slope + rises + 250.0 * mountains.fbm(dir * 9.0, 3);
}

void generate_seeded(const HexGrid &grid, uint64_t seed, std::vector<float> &elevation, double sea_m) {
    const TerrainGenerator gen(seed);
    FluvialStyle style;
    style.sea_m = sea_m;
    generate_carved(grid, seed, elevation, [&](const HexGrid &g, std::vector<float> &out) {
        out.resize(static_cast<size_t>(g.cell_count()));
        parallel_for(g.cell_count(), parallel_threads(), [&](int b, int e) {
            for (int c = b; c < e; ++c) out[static_cast<size_t>(c)] = static_cast<float>(gen.elevation_at(g.center(c)));
        }, 256);
    }, style);
}

double Heightmap::sample_m(double latitude, double longitude) const {
    if (width <= 0 || height <= 0) return 0.0;
    // Pixel centers: row r at latitude 90 - (r + 0.5) * 180 / height.
    const double fy = (0.5 - latitude / kPi) * height - 0.5;
    double fx = (longitude + kPi) / kTwoPi * width - 0.5;
    const double y0f = std::floor(fy), x0f = std::floor(fx);
    const double ty = fy - y0f, tx = fx - x0f;
    auto at = [&](int x, int y) {
        y = std::clamp(y, 0, height - 1);
        x = ((x % width) + width) % width;
        return static_cast<double>(samples[static_cast<size_t>(y) * width + x]);
    };
    const int x0 = static_cast<int>(x0f), y0 = static_cast<int>(y0f);
    const double v = (1 - ty) * ((1 - tx) * at(x0, y0) + tx * at(x0 + 1, y0)) +
                     ty * ((1 - tx) * at(x0, y0 + 1) + tx * at(x0 + 1, y0 + 1));
    return kTemplateMinM + v / 65535.0 * (kTemplateMaxM - kTemplateMinM);
}

void sample_template(const HexGrid &grid, const Heightmap &map, std::vector<float> &elevation, uint64_t seed, double sea_m) {
    FluvialStyle style;
    style.sea_m = sea_m;
    style.strength = 0.6;
    generate_carved(grid, seed, elevation, [&](const HexGrid &g, std::vector<float> &out) {
        out.resize(static_cast<size_t>(g.cell_count()));
        parallel_for(g.cell_count(), parallel_threads(), [&](int b, int e) {
            for (int c = b; c < e; ++c) out[static_cast<size_t>(c)] = static_cast<float>(map.sample_m(g.latitude(c), g.longitude(c)));
        }, 256);
    }, style);
}

double ocean_level_for_share(const HexGrid &grid, const std::vector<float> &elevation, double share) {
    const int n = grid.cell_count();
    if (n == 0) return 0.0;
    std::vector<int> order(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) order[i] = i;
    // Ties break by cell id, so the result never depends on the sort.
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        return elevation[a] != elevation[b] ? elevation[a] < elevation[b] : a < b;
    });
    const double target = std::clamp(share, 0.0, 1.0) * 4.0 * kPi;
    double area = 0.0;
    for (int c : order) {
        area += grid.area(c);
        if (area >= target) return elevation[c];
    }
    return elevation[order.back()];
}

double land_fraction(const HexGrid &grid, const std::vector<float> &elevation, double ocean_level_m) {
    double land = 0.0;
    for (int c = 0; c < grid.cell_count(); ++c)
        if (elevation[c] > ocean_level_m) land += grid.area(c);
    return land / (4.0 * kPi);
}

}  // namespace societas
