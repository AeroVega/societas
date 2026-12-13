#include "societas/sim/region.h"

#include <algorithm>
#include <cmath>

#include "societas/util/binary_io.h"
#include "societas/util/noise.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"

namespace societas {

namespace {

// Barycentric weights of direction d in the flat triangle (a, b, c); false
// when d lies outside it (as GridMapping does for the levels' links).
bool barycentric(const Vec3 &d, const Vec3 &a, const Vec3 &b, const Vec3 &c, double w[3]) {
    const Vec3 n = cross(b - a, c - a);
    const double denom = dot(d, n);
    if (denom <= 0.0) return false;
    const Vec3 p = d * (dot(a, n) / denom);
    const double nn = dot(n, n);
    w[1] = dot(cross(p - a, c - a), n) / nn;
    w[2] = dot(cross(b - a, p - a), n) / nn;
    w[0] = 1.0 - w[1] - w[2];
    const double eps = -1e-9;
    return w[0] >= eps && w[1] >= eps && w[2] >= eps;
}

double smooth01(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}

// The detail field is fixed for the planet: one noise per seed.
GradientNoise detail_noise(uint64_t seed) { return GradientNoise(hash64(seed ^ 0xDE7A11ull)); }

double height_with(const GradientNoise &noise, const HexGrid &grid, const std::vector<float> &elevation,
                   double planet_radius_km, const Vec3 &dir, double edge);

}  // namespace

void cell_weights(const HexGrid &grid, const Vec3 &dir, int cells[3], double weights[3]) {
    const Vec3 d = normalize(dir);
    const int p = grid.cell_at(d);
    const int b = grid.neighbor_begin(p), cnt = grid.neighbor_count(p);
    for (int k = 0; k < cnt; ++k) {
        const int q = grid.neighbor(b + k);
        const int r = grid.neighbor(b + (k + 1) % cnt);
        double w[3];
        if (barycentric(d, grid.center(p), grid.center(q), grid.center(r), w)) {
            double sum = 0.0;
            for (double &v : w) {
                v = std::max(0.0, v);
                sum += v;
            }
            cells[0] = p;
            cells[1] = q;
            cells[2] = r;
            for (int i = 0; i < 3; ++i) weights[i] = w[i] / sum;
            return;
        }
    }
    cells[0] = cells[1] = cells[2] = p;
    weights[0] = 1.0;
    weights[1] = weights[2] = 0.0;
}

double region_height_m(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed, double planet_radius_km,
                       const Vec3 &dir, double edge) {
    return height_with(detail_noise(seed), grid, elevation, planet_radius_km, dir, edge);
}

namespace {

double height_with_weights(const GradientNoise &noise, const std::vector<float> &elevation, double planet_radius_km,
                           const Vec3 &dir, double edge, const int ids[3], const double w[3]) {
    double h = 0.0, lo = 1e9, hi = -1e9;
    for (int i = 0; i < 3; ++i) {
        const double e = elevation[ids[i]];
        h += w[i] * e;
        lo = std::min(lo, e);
        hi = std::max(hi, e);
    }
    const double fade = 1.0 - smooth01((edge - region::kEdgeFadeStart) / (1.0 - region::kEdgeFadeStart));
    if (fade <= 0.0) return h;  // no detail at the edge: skip its eleven octaves
    // Rougher where the cells already differ (mountains), gentle on plains.
    const double amp =
        std::min(region::kDetailMaxM, region::kDetailBaseM + region::kDetailReliefShare * (hi - lo));
    const Vec3 p = normalize(dir) * (planet_radius_km / region::kDetailWavelengthKm);
    const double rolling = noise.fbm(p, 6);
    const double ridges = noise.ridged(p * 1.7 + Vec3{3.1, 7.4, 1.9}, 5) - 0.5;
    const double ridged_share = smooth01((hi - lo - 300.0) / 1500.0);  // ridges where the relief is high
    const double detail = amp * ((1.0 - ridged_share) * rolling + ridged_share * 1.6 * ridges);
    return h + detail * fade;
}

double height_with(const GradientNoise &noise, const HexGrid &grid, const std::vector<float> &elevation,
                   double planet_radius_km, const Vec3 &dir, double edge) {
    int ids[3];
    double w[3];
    cell_weights(grid, dir, ids, w);
    return height_with_weights(noise, elevation, planet_radius_km, dir, edge, ids, w);
}

double globe_height_m(const HexGrid &grid, const std::vector<float> &elevation, const Vec3 &dir) {
    int ids[3];
    double w[3];
    cell_weights(grid, dir, ids, w);
    return w[0] * elevation[ids[0]] + w[1] * elevation[ids[1]] + w[2] * elevation[ids[2]];
}

}  // namespace

RegionPatch build_region_patch(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed,
                               double planet_radius_km, const Vec3 &center, double radius_km, int side) {
    RegionPatch patch;
    side = std::max(2, side);
    patch.side = side;
    const Vec3 c = normalize(center);
    // The local east and north at the centre (z is the spin axis).
    Vec3 east = cross(Vec3{0.0, 0.0, 1.0}, c);
    if (length(east) < 1e-9) east = Vec3{1.0, 0.0, 0.0};
    east = normalize(east);
    const Vec3 north = cross(c, east);
    const size_t n = static_cast<size_t>(side) * side;
    patch.dirs.resize(n);
    patch.height_m.resize(n);
    patch.cells.resize(3 * n);
    patch.weights.resize(3 * n);
    patch.reach.resize(n);
    const double angle_radius = radius_km / planet_radius_km;
    const GradientNoise noise = detail_noise(seed);
    parallel_for(
        side, parallel_threads(),
        [&](int j_begin, int j_end) {
            for (int j = j_begin; j < j_end; ++j) {
                const double y = (2.0 * j / (side - 1) - 1.0) * angle_radius;
                for (int i = 0; i < side; ++i) {
                    const size_t v = static_cast<size_t>(j) * side + i;
                    // A square of the plane mapped onto the sphere by distance and bearing.
                    const double x = (2.0 * i / (side - 1) - 1.0) * angle_radius;
                    const double r = std::sqrt(x * x + y * y);
                    Vec3 d = c;
                    if (r > 1e-12) {
                        const Vec3 toward = (east * x + north * y) / r;
                        d = normalize(c * std::cos(r) + toward * std::sin(r));
                    }
                    int ids[3];
                    double w[3];
                    cell_weights(grid, d, ids, w);
                    patch.dirs[v] = d;
                    patch.reach[v] = static_cast<float>(r / angle_radius);
                    patch.height_m[v] = static_cast<float>(
                        height_with_weights(noise, elevation, planet_radius_km, d, r / angle_radius, ids, w));
                    for (int k = 0; k < 3; ++k) {
                        patch.cells[3 * v + k] = ids[k];
                        patch.weights[3 * v + k] = static_cast<float>(w[k]);
                    }
                }
            }
        },
        16);
    patch.indices.reserve(static_cast<size_t>(side - 1) * (side - 1) * 6);
    for (int j = 0; j + 1 < side; ++j) {
        for (int i = 0; i + 1 < side; ++i) {
            const int a = j * side + i, b = a + 1, cc = a + side, d = cc + 1;
            // Counter-clockwise seen from outside the sphere (east = +i, north = +j).
            patch.indices.insert(patch.indices.end(), {a, b, d, a, d, cc});
        }
    }
    return patch;
}

namespace {

double surface_with(const GradientNoise &noise, const HexGrid &grid, const std::vector<float> &elevation,
                    double planet_radius_km, const Vec3 &center, double radius_km, int side, const Vec3 &dir,
                    double sea_m) {
    const Vec3 c = normalize(center), d = normalize(dir);
    const double angle_radius = radius_km / planet_radius_km;
    const double r = angle_between(c, d);
    if (side < 2 || angle_radius <= 0.0 || r > angle_radius * 1.42)
        return std::max(height_with(noise, grid, elevation, planet_radius_km, d, 1.0), sea_m);
    Vec3 east = cross(Vec3{0.0, 0.0, 1.0}, c);
    if (length(east) < 1e-9) east = Vec3{1.0, 0.0, 0.0};
    east = normalize(east);
    const Vec3 north = cross(c, east);
    // Back from the sphere to the patch's plane (the inverse of its mapping).
    double x = 0.0, y = 0.0;
    const Vec3 t = d - c * dot(c, d);
    if (length(t) > 1e-12) {
        const Vec3 u = normalize(t);
        x = r * dot(u, east);
        y = r * dot(u, north);
    }
    const double fi = (x / angle_radius + 1.0) * 0.5 * (side - 1), fj = (y / angle_radius + 1.0) * 0.5 * (side - 1);
    if (fi < 0.0 || fj < 0.0 || fi > side - 1 || fj > side - 1)
        return std::max(height_with(noise, grid, elevation, planet_radius_km, d, 1.0), sea_m);
    const int i0 = std::clamp(static_cast<int>(std::floor(fi)), 0, side - 2);
    const int j0 = std::clamp(static_cast<int>(std::floor(fj)), 0, side - 2);
    const double fx = fi - i0, fy = fj - j0;
    // A vertex's height as the patch builds it, the sea flat as the shader draws it.
    auto vertex = [&](int i, int j) {
        const double vx = (2.0 * i / (side - 1) - 1.0) * angle_radius;
        const double vy = (2.0 * j / (side - 1) - 1.0) * angle_radius;
        const double vr = std::sqrt(vx * vx + vy * vy);
        Vec3 vd = c;
        if (vr > 1e-12) {
            const Vec3 toward = (east * vx + north * vy) / vr;
            vd = normalize(c * std::cos(vr) + toward * std::sin(vr));
        }
        return std::max(static_cast<double>(static_cast<float>(height_with(noise, grid, elevation, planet_radius_km, vd, vr / angle_radius))), sea_m);
    };
    // The mesh's two triangles in the square, split along a-d (a, b, d and a, d, cc).
    const double ha = vertex(i0, j0), hd = vertex(i0 + 1, j0 + 1);
    if (fx >= fy) {
        const double hb = vertex(i0 + 1, j0);
        return ha + fx * (hb - ha) + fy * (hd - hb);
    }
    const double hc = vertex(i0, j0 + 1);
    return ha + fy * (hc - ha) + fx * (hd - hc);
}

}  // namespace

double region_surface_m(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed, double planet_radius_km,
                        const Vec3 &center, double radius_km, int side, const Vec3 &dir, double sea_m) {
    return surface_with(detail_noise(seed), grid, elevation, planet_radius_km, center, radius_km, side, dir, sea_m);
}

void region_heights_m(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed, double planet_radius_km,
                      const std::vector<Vec3> &dirs, const std::vector<double> &edges, std::vector<double> &out) {
    const GradientNoise noise = detail_noise(seed);
    out.resize(dirs.size());
    // Each point depends only on its own direction, so the points split over the
    // pool (the view places tens of thousands at once on a crowded world).
    parallel_for(static_cast<int>(dirs.size()), 16, [&](int b, int e) {
        for (int i = b; i < e; ++i) {
            const size_t k = static_cast<size_t>(i);
            out[k] = height_with(noise, grid, elevation, planet_radius_km, dirs[k], k < edges.size() ? edges[k] : 0.0);
        }
    }, 512);
}

void region_surfaces_m(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed, double planet_radius_km,
                       const Vec3 &center, double radius_km, int side, const std::vector<Vec3> &dirs, double sea_m,
                       std::vector<double> &out) {
    const GradientNoise noise = detail_noise(seed);
    out.resize(dirs.size());
    parallel_for(static_cast<int>(dirs.size()), 16, [&](int b, int e) {
        for (int i = b; i < e; ++i) {
            const size_t k = static_cast<size_t>(i);
            out[k] = surface_with(noise, grid, elevation, planet_radius_km, center, radius_km, side, dirs[k], sea_m);
        }
    }, 512);
}

void region_surfaces_from_heights(const HexGrid &grid, const std::vector<float> &elevation, double planet_radius_km,
                                  const Vec3 &center, double radius_km, int side,
                                  const std::vector<float> &patch_heights_m, const std::vector<Vec3> &dirs,
                                  double sea_m, std::vector<double> &out) {
    out.resize(dirs.size());
    if (dirs.empty()) return;
    const Vec3 c = normalize(center);
    const double angle_radius = radius_km / planet_radius_km;
    Vec3 east = cross(Vec3{0.0, 0.0, 1.0}, c);
    if (length(east) < 1e-9) east = Vec3{1.0, 0.0, 0.0};
    east = normalize(east);
    const Vec3 north = cross(c, east);
    const bool valid_patch =
        side >= 2 && angle_radius > 0.0 && patch_heights_m.size() == static_cast<size_t>(side) * static_cast<size_t>(side);
    const double inv_angle = valid_patch ? 1.0 / angle_radius : 0.0;
    const double half_span = 0.5 * (side - 1);
    const double max_r = angle_radius * 1.42;

    auto sample_range = [&](int b, int e) {
        for (int idx = b; idx < e; ++idx) {
            const Vec3 d = normalize(dirs[static_cast<size_t>(idx)]);
            if (!valid_patch) {
                out[static_cast<size_t>(idx)] = std::max(globe_height_m(grid, elevation, d), sea_m);
                continue;
            }
            const double r = angle_between(c, d);
            if (r > max_r) {
                out[static_cast<size_t>(idx)] = std::max(globe_height_m(grid, elevation, d), sea_m);
                continue;
            }
            double x = 0.0, y = 0.0;
            const Vec3 t = d - c * dot(c, d);
            const double tl = length(t);
            if (tl > 1e-12) {
                const double scale = r / tl;
                x = scale * dot(t, east);
                y = scale * dot(t, north);
            }
            const double fi = (x * inv_angle + 1.0) * half_span;
            const double fj = (y * inv_angle + 1.0) * half_span;
            if (fi < 0.0 || fj < 0.0 || fi > side - 1 || fj > side - 1) {
                out[static_cast<size_t>(idx)] = std::max(globe_height_m(grid, elevation, d), sea_m);
                continue;
            }
            const int i0 = std::clamp(static_cast<int>(std::floor(fi)), 0, side - 2);
            const int j0 = std::clamp(static_cast<int>(std::floor(fj)), 0, side - 2);
            const double fx = fi - i0, fy = fj - j0;
            const size_t row0 = static_cast<size_t>(j0) * static_cast<size_t>(side);
            const size_t row1 = row0 + static_cast<size_t>(side);
            const double ha = std::max(static_cast<double>(patch_heights_m[row0 + i0]), sea_m);
            const double hd = std::max(static_cast<double>(patch_heights_m[row1 + i0 + 1]), sea_m);
            if (fx >= fy) {
                const double hb = std::max(static_cast<double>(patch_heights_m[row0 + i0 + 1]), sea_m);
                out[static_cast<size_t>(idx)] = ha + fx * (hb - ha) + fy * (hd - hb);
            } else {
                const double hc = std::max(static_cast<double>(patch_heights_m[row1 + i0]), sea_m);
                out[static_cast<size_t>(idx)] = ha + fy * (hc - ha) + fx * (hd - hc);
            }
        }
    };

    if (dirs.size() < 2048) {
        sample_range(0, static_cast<int>(dirs.size()));
    } else {
        parallel_for(static_cast<int>(dirs.size()), parallel_threads(), sample_range, 1024);
    }
}

uint64_t RegionPatch::fingerprint() const {
    uint64_t h = kFnvOffset;
    fnv1a(h, dirs.data(), dirs.size() * sizeof(Vec3));
    fnv1a(h, height_m.data(), height_m.size() * sizeof(float));
    fnv1a(h, cells.data(), cells.size() * sizeof(int32_t));
    fnv1a(h, weights.data(), weights.size() * sizeof(float));
    fnv1a(h, indices.data(), indices.size() * sizeof(int32_t));
    return h;
}

}  // namespace societas
