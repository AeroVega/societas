#include "societas/terrain/terrain.h"

#include "societas/terrain/fluvial.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "societas/util/parallel.h"

#include "societas/util/noise.h"
#include "societas/util/rng.h"

namespace societas {

namespace {

// Generator parameters. Kept here so the algorithm reads in one place.
constexpr double kLandShare = 0.30;           // share of the reference sphere that is land
constexpr double kContinentFrequency = 1.25;  // continents a few thousand km across
constexpr int kPlates = 11, kOldPlates = 9;
constexpr int kReferenceLevel = 5;            // fixed sample set for the land threshold

double bell(double x, double width) { return std::exp(-0.5 * x * x / (width * width)); }

Vec3 any_direction(Rng &rng) {
    const double z = rng.uniform(-1.0, 1.0), turn = rng.uniform(0.0, kTwoPi), r = std::sqrt(1.0 - z * z);
    return {r * std::cos(turn), r * std::sin(turn), z};
}

}  // namespace

void generate_blank(const HexGrid &grid, std::vector<float> &elevation) {
    elevation.assign(grid.cell_count(), kBlankElevationM);
}

TerrainGenerator::Era TerrainGenerator::make_era(uint64_t seed, int count, double sharp, const std::vector<double> &crust) {
    Era era;
    era.sharp = sharp;
    Rng rng(hash64(seed));
    double apart = 0.85 * std::sqrt(4.0 * kPi / count);
    while (static_cast<int>(era.plates.size()) < count) {
        const Vec3 at = any_direction(rng);
        const bool clear = std::all_of(era.plates.begin(), era.plates.end(), [&](const Vec3 &o) { return length(at - o) >= apart; });
        if (clear) era.plates.push_back(at);
        else apart *= 0.998;
    }
    std::vector<Vec3> spin;
    for (int i = 0; i < count; ++i) spin.push_back(any_direction(rng) * rng.uniform(0.5, 1.0));
    for (int a = 0; a < count; ++a) {
        for (int b = a + 1; b < count; ++b) {
            Seam s;
            s.a = a;
            s.b = b;
            s.across = normalize(era.plates[a] - era.plates[b]);
            const Vec3 middle = normalize(era.plates[a] + era.plates[b]);
            s.closing = std::clamp(-1.1 * dot(cross(spin[a] - spin[b], middle), s.across), -1.0, 1.0);
            s.lean = std::clamp(crust[a] - crust[b], -1.0, 1.0);
            s.high = std::clamp(crust[a] + crust[b], -1.0, 1.0);
            era.seams.push_back(s);
        }
    }
    return era;
}

TerrainGenerator::TerrainGenerator(uint64_t seed)
    : warp_(seed * 3 + 1), base_(seed * 3 + 2), mountains_(seed * 3 + 3), country_(hash64(seed ^ 0xC0A57ull)) {
    Rng rng(hash64(seed ^ 0x01DBEDull));
    for (int i = 0; i < kPlates; ++i) crust_.push_back(i % 2 ? rng.uniform(0.15, 0.7) : rng.uniform(-0.7, -0.05));
    young_ = make_era(seed ^ 0xA11CEull, kPlates, 9.0, crust_);
    old_ = make_era(seed ^ 0x01DE2ull, kOldPlates, 9.0, std::vector<double>(kOldPlates, 0.5));
    // Plumes, each with the islands it left as its plate rode over it.
    for (int i = 0; i < 4; ++i) {
        Chain chain;
        Vec3 at = any_direction(rng);
        Vec3 way = normalize(cross(at, any_direction(rng)));
        const int count = 5 + static_cast<int>(rng.below(5));
        for (int k = 0; k < count; ++k) {
            chain.at.push_back(at);
            const Vec3 aside = cross(at, way);
            at = normalize(at + way * rng.uniform(0.028, 0.055) + aside * rng.uniform(-0.016, 0.016));
            way = normalize(way - at * dot(at, way) + aside * 0.09);
        }
        chains_.push_back(std::move(chain));
    }
    // Pick the land threshold from a fixed reference sample set (level 5
    // centers), never from the grid being filled, so every level splits land
    // and ocean in the same place.
    const auto ref = HexGrid::get(kReferenceLevel);
    std::vector<double> values(ref->cell_count());
    parallel_for(ref->cell_count(), parallel_threads(), [&](int b, int e) {
        for (int c = b; c < e; ++c) {
            const Vec3 dir = ref->center(c);
            values[c] = continent_signal(dir, built(young_, bent(dir), dir));
        }
    }, 256);
    double mean = 0.0;
    for (double v : values) mean += v;
    mean /= values.size();
    double var = 0.0;
    for (double v : values) var += (v - mean) * (v - mean);
    spread_ = std::sqrt(var / values.size());
    if (spread_ < 1e-9) spread_ = 1.0;
    const size_t k = static_cast<size_t>((1.0 - kLandShare) * (values.size() - 1));
    std::nth_element(values.begin(), values.begin() + k, values.end());
    threshold_ = values[k];
}

// Plates' edges are no straight lines: they bow and swing.
Vec3 TerrainGenerator::bent(const Vec3 &dir) const {
    const Vec3 slow = dir * 1.6, quick = dir * 6.5;
    return dir + Vec3{warp_.fbm(slow, 2), warp_.fbm(slow + Vec3{5.2, 1.3, 7.7}, 2), warp_.fbm(slow + Vec3{-3.1, 8.4, 2.6}, 2)} * 0.30 +
           Vec3{warp_.fbm(quick + Vec3{1.7, 9.2, 4.4}, 3), warp_.fbm(quick + Vec3{8.3, 2.8, 6.1}, 3), warp_.fbm(quick + Vec3{4.9, 6.6, 0.7}, 3)} * 0.045;
}

TerrainGenerator::Built TerrainGenerator::built(const Era &era, const Vec3 &at, const Vec3 &dir) const {
    Built out;
    // Each plate's share of the place. Two shares near a half mean the seam between them runs here.
    std::array<double, 16> share{};
    double most = -1e9, sum = 0.0;
    for (size_t i = 0; i < era.plates.size(); ++i) most = std::max(most, share[i] = dot(at, era.plates[i]));
    for (size_t i = 0; i < era.plates.size(); ++i) sum += share[i] = std::exp(era.sharp * (share[i] - most));
    const double along = 0.62 + 0.75 * country_.fbm(dir * 5.2 + Vec3{3.3, 1.9, 7.1}, 3);  // high massifs and low passes
    double weight = 0.0, ridges = 0.0;
    for (const Seam &s : era.seams) {
        const double here = 4.0 * share[s.a] * share[s.b] / (sum * sum);
        if (here < 0.02) continue;
        const double d = dot(at, s.across), near = smoothstep(0.02, 0.45, here);  // (radians: 0.1 is 640 km on an Earth)
        if (s.closing > 0.0) {
            const double force = near * std::min(1.0, 1.7 * s.closing);
            // The higher crust rides up: its range stands back from the edge, and the trench lies before it. Where
            // both are high they pile up over the seam itself.
            const double side = std::clamp(2.5 * s.lean, -1.0, 1.0), pile = smoothstep(0.1, 0.8, s.high) * (1.0 - std::abs(side));
            const double back = side * d - 0.050 * std::abs(side);
            const double wide = 0.040 + 0.040 * pile;
            const double belt = force * (bell(back, wide) + 0.35 * bell(back - 1.9 * wide, 0.8 * wide)) * std::max(0.0, along);
            out.lift += force * (0.55 * bell(back, 0.075) + 0.30 * pile * bell(d, 0.12)) * (0.5 + 0.8 * along);
            out.trench += force * std::abs(side) * bell(side * d + 0.012, 0.011) + force * (1.0 - std::abs(side)) * (1.0 - pile) * bell(d + 0.012, 0.011);
            out.arc += force * (1.0 - smoothstep(-0.5, 0.2, s.high)) * bell((side >= 0.0 ? d : -d) - 0.030, 0.012);
            if (belt > 0.004) {
                // Folds run along the belt: across it the pattern is squeezed.
                const Vec3 q = at + s.across * (1.9 * d);
                ridges += belt * mountains_.ridged(q * 7.5, 6, 2.05, 0.55);
                weight += belt;
                out.plateau += belt * bell(back, 0.55 * wide) * (0.35 + 0.65 * pile);
            }
        } else if (s.closing < -0.12) {
            const double force = near * std::min(1.0, -1.6 * s.closing) * smoothstep(-0.15, 0.25, along - 0.35);
            out.rift += force * bell(d, 0.0085);
            out.shoulder += force * bell(std::abs(d) - 0.024, 0.014);
            out.ridge += near * bell(d, 0.055);
            out.lift -= 0.22 * force * bell(d, 0.020);
        }
    }
    out.range = std::min(weight, 1.25);
    out.peaks = weight > 1e-6 ? ridges / weight : 0.0;
    return out;
}

double TerrainGenerator::continent_signal(const Vec3 &dir, const Built &young) const {
    // Domain-warped fractal noise, higher where the plate's crust is: coasts that follow a plate's edge here and
    // cross it there. Some coasts are smooth and some torn into bays and islands.
    const Vec3 slow = dir * 1.7;
    const Vec3 w{warp_.fbm(slow, 3), warp_.fbm(slow + Vec3{5.2, 1.3, 7.7}, 3), warp_.fbm(slow + Vec3{-3.1, 8.4, 2.6}, 3)};
    const Vec3 at = bent(dir);
    double crust = 0.0, sum = 0.0;
    for (size_t i = 0; i < young_.plates.size(); ++i) {
        const double share = std::exp(6.0 * dot(at, young_.plates[i]));
        crust += share * crust_[i];
        sum += share;
    }
    const double torn = smoothstep(-0.05, 0.40, country_.fbm(dir * 2.7 + Vec3{9.1, 2.2, 5.5}, 2));
    return base_.fbm(dir * kContinentFrequency + w * 0.42, 5, 2.0, 0.52) + 0.30 * crust / sum + 0.22 * young.lift +
           (0.022 + 0.15 * torn) * country_.fbm(dir * 12.0 + w * 1.5, 5, 2.0, 0.6);
}

double TerrainGenerator::elevation_at(const Vec3 &dir_in) const {
    const Vec3 dir = normalize(dir_in);
    const Vec3 at = bent(dir);
    const Built young = built(young_, at, dir);
    const double z = (continent_signal(dir, young) - threshold_) / spread_;  // > 0 is land
    double island = -1e9;
    for (const Chain &chain : chains_) {
        double size = 1.0;
        for (const Vec3 &peak : chain.at) {
            const double off = length(at - normalize(peak)) / (0.016 + 0.012 * size);
            if (off < 4.0) island = std::max(island, -4600.0 + (5200.0 + 2600.0 * size) * std::exp(-0.55 * std::pow(off, 1.35)));
            size *= 0.80;
        }
    }
    double height;
    if (z > 0.0) {
        const double inland = smoothstep(0.0, 0.55, z);
        // Shields and basins, and tablelands that end in a scarp.
        const double broad = country_.fbm(dir * 3.1 + Vec3{2.2, 6.1, 0.4}, 3), local = country_.fbm(dir * 9.0 + Vec3{7.7, 0.3, 3.8}, 4);
        height = 25.0 + 230.0 * std::pow(std::min(z, 2.0), 0.9) + inland * (330.0 * std::max(broad, -0.12) + 90.0 * local);
        const double step = broad + 0.45 * local + 0.05;
        height += inland * (430.0 * smoothstep(0.16, 0.20, step) + 520.0 * smoothstep(0.34, 0.38, step));
        // Old ranges: long low ridges, side by side, worn round.
        const Built old = built(old_, bent(dir * 1.0 + Vec3{0.02, 0.05, -0.03}), dir);
        height += std::min(1.0, z * 2.5) * old.range * (260.0 + 1150.0 * old.peaks * old.peaks);
        // Young ones.
        const double rises = smoothstep(-0.05, 0.40, z), crag = std::pow(young.peaks, 1.5);
        height += rises * young.range * (520.0 + 4700.0 * crag) + rises * 1900.0 * std::min(young.plateau, 1.0);
        height += inland * (850.0 * young.shoulder - 900.0 * young.rift);
        height += 60.0 * inland * country_.fbm(dir * 22.0, 3);
        height = std::max(height, 6.0 + 20.0 * inland);
    } else {
        // The shelf, narrow before a range and wide before a plain, the slope, and the floor with its ridges and trenches.
        const double depth = -z, shelf = 0.05 + 0.13 * smoothstep(-0.25, 0.35, country_.fbm(dir * 2.3, 2)) * (1.0 - std::min(young.range, 1.0));
        height = -20.0 - 150.0 * smoothstep(0.0, shelf, depth) - 4100.0 * smoothstep(shelf, shelf + 0.42, depth);
        const double deep = smoothstep(shelf + 0.1, shelf + 0.5, depth);
        height += deep * (1500.0 * std::min(young.ridge, 1.0) + 330.0 * mountains_.fbm(dir * 9.0, 4) - 700.0 * young.rift);
        height += young.arc * (2600.0 + 3600.0 * std::pow(mountains_.ridged(dir * 16.0, 3), 1.6)) * deep;
        height -= 3300.0 * std::min(young.trench, 1.0) * smoothstep(0.02, 0.35, depth);
    }
    return std::max(height, island);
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
