#include "societas/sim/coast.h"

#include <algorithm>
#include <cmath>

#include "societas/sim/region.h"

namespace societas {

namespace {

double mix(double a, double b, double t) { return a + (b - a) * t; }
// Rises from 0 at an even slope and levels off at 1.
double eased_out(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * (1.5 - 0.5 * x * x);
}

// A rise from 0 to 1 in `n` ledges.
double ledges(double t, double n) {
    t = std::clamp(t, 0.0, 1.0);
    return t - 0.82 * std::sin(kTwoPi * n * t) / (kTwoPi * n);
}

}  // namespace

double cell_spacing_km(const HexGrid &grid, double radius_km) {
    return 1.0746 * std::sqrt(4.0 * kPi / grid.cell_count()) * radius_km;
}

Vec3 shore_noise_at(const Vec3 &dir, double radius_km, double cell_km) { return dir * (radius_km / (1.6 * cell_km)); }

CellBlend blend_cells(const HexGrid &grid, double cell_rad, const Vec3 &dir, int previous, bool need_off) {
    CellBlend out;
    const int p = grid.cell_near_unit(dir, previous);
    const double per = 1.0 / (CellBlend::kReach * CellBlend::kReach * cell_rad * cell_rad);
    double sum = 0.0;
    auto add = [&](int c) {
        const Vec3 off = dir - grid.center(c);
        const double t = 1.0 - dot(off, off) * per;
        if (t <= 0.0) return;
        out.cells[out.n] = c;
        const double w = t * t * t;
        out.weights[out.n++] = w;
        sum += w;
    };
    add(p);
    if (out.n == 0) {  // (a grid far coarser than its mean here)
        out.cells[out.n] = p;
        out.weights[out.n++] = sum = 1.0;
    }
    for (int e = grid.neighbor_begin(p); e < grid.neighbor_end(p); ++e) add(grid.neighbor(e));
    for (int i = 0; i < out.n; ++i) out.weights[i] /= sum;
    out.own = p;
    if (need_off) out.off = length(dir - grid.center(p)) / cell_rad;
    return out;
}

CellBlend shore_cells(const HexGrid &grid, const GradientNoise &noise, double radius_km, double cell_km, const Vec3 &dir, int previous) {
    const Vec3 p = shore_noise_at(dir, radius_km, cell_km);
    // Long bends first, then arms and bights within them, each kind of place with its own share of either.
    const Vec3 broad{noise.fbm(p * 0.62 + Vec3{2.7, 9.1, 5.3}, 2), noise.fbm(p * 0.62 + Vec3{7.9, 1.2, 0.6}, 2),
                     noise.fbm(p * 0.62 + Vec3{4.1, 6.8, 3.7}, 2)};
    const Vec3 q = p * 1.9 + broad * 1.1;
    const Vec3 push = broad * 1.5 + Vec3{noise.fbm(q + Vec3{1.7, 3.1, 8.3}, 4), noise.fbm(q + Vec3{6.9, 0.2, 2.6}, 4),
                                         noise.fbm(q + Vec3{3.1, 5.8, 9.7}, 4)};
    const double long_as = 2.4 * length(push);
    const double reach = coasts::kWarp * cell_km / radius_km * 2.4 / std::max(1.0, long_as);  // together at most kWarp
    CellBlend out = blend_cells(grid, cell_km / radius_km, normalize(dir + push * reach), previous, false);
    out.own = grid.cell_near_unit(dir, previous);
    out.off = length(dir - grid.center(out.own)) * radius_km / cell_km;
    return out;
}

double own_side(double x, const CellBlend &at, double is) {
    const double keep = 1.0 - smooth01(at.off / coasts::kOwn);
    if (keep <= 0.0) return x;
    // Only as much as is needed: where the line lies well away, nothing is moved.
    const double want = 0.5 + (is - 0.5) * (0.10 + 0.5 * keep);
    const double kept = is > 0.5 ? std::max(x, want) : std::min(x, want);
    return x + (kept - x) * smooth01(keep * 1.6);
}

CoastShore coast_shore(const std::vector<float> &elevation, double sea_m, const GradientNoise &noise,
                       double radius_km, double cell_km, const Vec3 &dir, const CellBlend &at) {
    CoastShore out;
    out.inland_km = coasts::kInland * cell_km;
    double share = 0.0, land = 0.0, depth = 0.0;
    for (int i = 0; i < at.n; ++i) {
        const double z = elevation[at.cells[i]] - sea_m, w = at.weights[i];
        if (z <= 0.0) {
            share += w;
            depth -= w * z;
        } else {
            land += w * z;
        }
    }
    if (share > 1.0 - 1e-6) share = 1.0;
    if (share <= 0.0) {
        out.land_m = land;
        return out;
    }
    if (share >= 1.0) {
        out.shore_km = coasts::kFarKm;
        out.depth_m = depth;
        return out;
    }
    out.mixed = true;
    out.land_m = land / (1.0 - share);
    out.depth_m = depth / share;
    const Vec3 p = dir * (radius_km / 45.0);
    const double bays = noise.fbm(shore_noise_at(dir, radius_km, cell_km) * 2.6 + Vec3{1.9, 3.3, 8.2}, 5);
    out.headland = std::clamp(-2.6 * bays, -1.0, 1.0);
    // Where the land is low the sea finds its way far in; high land stands against it.
    const double low = 0.05 * (1.0 - smooth01(out.land_m / 220.0));
    const double bent = share + 4.0 * share * (1.0 - share) * std::clamp(1.25 * bays + low, -0.30, 0.30);
    double km = (own_side(bent, at, elevation[at.own] <= sea_m ? 1.0 : 0.0) - 0.5) * cell_km;
    if (std::abs(km) < 5.0) {
        // Coves and points, down to tens of metres, finer and sharper where the shore is rock.
        const double near = 1.0 - std::abs(km) / 5.0;
        const double rocky = smooth01((out.land_m - 30.0) / 160.0);
        km += near * ((1.25 + 0.45 * rocky) * noise.fbm(p * 15.0 + Vec3{6.1, 0.4, 2.2}, 4) +
                      (0.05 + 0.11 * rocky) * noise.fbm(p * 210.0, 3));
    }
    out.shore_km = km;
    return out;
}

double cliff_height_m(const CoastShore &shore, const GradientNoise &noise, double radius_km, const Vec3 &dir) {
    if (!shore.mixed || shore.land_m < 45.0 || std::abs(shore.shore_km) > 7.0) return 0.0;
    const Vec3 p = dir * (radius_km / 45.0);
    const double high = smooth01((shore.land_m - 45.0) / 120.0);
    // High ground meets the sea in cliffs except in its bays; low hills only at their headlands.
    const double stands = 0.75 * shore.headland + 1.5 * noise.fbm(p * 4.3 + Vec3{0.8, 5.5, 7.1}, 2) +
                          0.55 * smooth01((shore.land_m - 90.0) / 260.0) - 0.22;
    const double cliff = high * smooth01(stands / 0.38);
    if (cliff <= 0.0) return 0.0;
    const double uneven = 1.0 + 0.55 * noise.fbm(p * 24.0 + Vec3{3.6, 2.4, 9.9}, 3);
    // The clifftop falls away inland to the land's own height.
    const double kept = 1.0 - smooth01((-shore.shore_km - 1.6) / 4.4);
    return cliff * kept * uneven * std::clamp(8.0 + 0.10 * shore.land_m, 8.0, 34.0);
}

double coast_profile_m(const CoastShore &shore, double cliff_m, double inland_m, double bank_km,
                       const GradientNoise &noise, double radius_km, const Vec3 &dir) {
    const double off_km = -shore.shore_km;
    const Vec3 p = dir * (radius_km / 45.0);
    if (off_km <= 0.0) {
        // Under water: a sandy shelf that shelves gently off a beach and drops at once under a cliff.
        const double k = shore.shore_km, m = 1000.0 * k;
        const double steep = smooth01(cliff_m / 14.0);
        double shelf = 6.5 * std::pow(k, 0.85);
        if (k < 1.2) {
            const double sand = noise.fbm(p * 70.0 + Vec3{5.0, 5.0, 1.0}, 3);
            // Bars lie along the beach where the waves first break.
            const double line = (m - 210.0 - 260.0 * sand) / 55.0;
            shelf -= 0.75 * std::exp(-line * line) * (1.0 - steep);
            shelf = std::max(shelf * (1.0 + 0.5 * sand), 0.004 * m) + 0.01;
        }
        const double wall = 5.0 * smooth01(m / 45.0) + 9.0 * k + 0.01;
        const double near = mix(shelf, wall, steep);
        const double depth = near + (shore.depth_m - near) * smooth01(k / 11.0);
        if (steep > 0.35 && m > 45.0 && m < 900.0) {
            // Stacks the sea has cut off from the headland.
            const double stack = noise.fbm(p * 170.0 + Vec3{1.0, 8.0, 4.0}, 2) - 0.36 - 0.12 * smooth01(k / 0.8);
            if (stack > 0.0)
                return mix(-depth, cliff_m * (0.35 + 0.35 * noise.fbm(p * 20.0, 2)), ledges(stack / 0.055, 2.0) * smooth01((steep - 0.35) / 0.3) * smooth01((m - 45.0) / 40.0));
        }
        return -std::max(depth, 0.01);
    }

    // Dry land. The sand goes on up at the slope it has under the water: a tile's straight edges then
    // cross the sea's level where the waterline is, and not at one of their ends. Sand to the storm line, a low dune behind it, then the land's own height, eased in over
    // a distance that grows with it.
    const double m = 1000.0 * off_km;
    const double bay = 1.0 - smooth01(0.5 + 0.8 * shore.headland);
    const double width = 70.0 + 160.0 * bay;
    const double sand = noise.fbm(p * 95.0 + Vec3{2.0, 7.0, 7.0}, 3);
    const double dune = smooth01((m - 0.8 * width) / (0.7 * width)) * (1.0 - smooth01((m - 2.4 * width) / (2.0 * width)));
    double beach = 0.01 + 0.99 * eased_out(m / width) + 0.9 * smooth01((m - width) / (4.0 * width)) +
                   dune * std::max(0.0, 0.3 + 1.6 * sand) * bay;
    const double channel = smooth01(bank_km / 0.05);
    beach = mix(std::min(beach, 0.08 + 0.12 * off_km), beach, channel);
    const double reach = std::clamp(std::max(inland_m, 0.6 * shore.land_m) / 45.0, 3.0, std::max(3.0, shore.inland_km));
    const double height = mix(beach, std::max(inland_m, beach * channel), smooth01(off_km / reach));
    if (cliff_m <= 0.0) return height;
    // The cliff: rubble at its foot, a face of two or three ledges, a level top.
    const double top = std::min(cliff_m, inland_m);
    if (top <= 0.0) return height;
    // Buttresses stand out of it and gullies run back into it.
    const double cut = 1.0 - 2.0 * std::abs(noise.fbm(p * 150.0 + Vec3{9.0, 3.0, 6.0}, 3));
    const double toe = 8.0 + 40.0 * std::max(0.0, 0.5 + 1.6 * sand) + 1.5 * top * (1.0 - std::max(0.0, cut));
    const double face = 20.0 + 3.4 * top;
    const double wall = top * ledges((m - toe) / face, top > 16.0 ? 3.0 : 2.0);
    return std::max(height, wall);
}

}  // namespace societas
