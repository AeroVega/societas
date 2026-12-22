#include "societas/sim/region.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <queue>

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

GradientNoise terrain_noise(uint64_t seed) { return detail_noise(seed); }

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

double height_with_fade(const GradientNoise &noise, const std::vector<float> &elevation, double planet_radius_km,
                        const Vec3 &dir, double fade, const int ids[3], const double w[3]) {
    double h = 0.0, lo = 1e9, hi = -1e9;
    for (int i = 0; i < 3; ++i) {
        const double e = elevation[ids[i]];
        h += w[i] * e;
        lo = std::min(lo, e);
        hi = std::max(hi, e);
    }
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

double height_with_weights(const GradientNoise &noise, const std::vector<float> &elevation, double planet_radius_km,
                           const Vec3 &dir, double edge, const int ids[3], const double w[3]) {
    const double fade = 1.0 - smooth01((edge - region::kEdgeFadeStart) / (1.0 - region::kEdgeFadeStart));
    return height_with_fade(noise, elevation, planet_radius_km, dir, fade, ids, w);
}

double height_with(const GradientNoise &noise, const HexGrid &grid, const std::vector<float> &elevation,
                   double planet_radius_km, const Vec3 &dir, double edge) {
    int ids[3];
    double w[3];
    cell_weights(grid, dir, ids, w);
    return height_with_weights(noise, elevation, planet_radius_km, dir, edge, ids, w);
}

double globe_height_local(const HexGrid &grid, const std::vector<float> &elevation, const Vec3 &dir) {
    int ids[3];
    double w[3];
    cell_weights(grid, dir, ids, w);
    return w[0] * elevation[ids[0]] + w[1] * elevation[ids[1]] + w[2] * elevation[ids[2]];
}

}  // namespace

double globe_height_m(const HexGrid &grid, const std::vector<float> &elevation, const Vec3 &dir) {
    return globe_height_local(grid, elevation, dir);
}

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

// --- Equiangular cube-sphere tiles & known-land mask ---------------------------

Vec3 cube_face_dir(int face, double u, double v) {
    const double a = std::tan(u * (kPi * 0.25));
    const double b = std::tan(v * (kPi * 0.25));
    Vec3 p;
    switch (face) {
        case 0: p = {1.0, a, b}; break;     // +X
        case 1: p = {-1.0, -a, b}; break;   // -X
        case 2: p = {-a, 1.0, b}; break;    // +Y
        case 3: p = {a, -1.0, b}; break;    // -Y
        case 4: p = {a, b, 1.0}; break;     // +Z
        default: p = {a, -b, -1.0}; break;  // -Z
    }
    return normalize(p);
}

void dir_to_cube_face(const Vec3 &dir, int &face, double &u, double &v) {
    const Vec3 d = normalize(dir);
    const double ax = std::fabs(d.x), ay = std::fabs(d.y), az = std::fabs(d.z);
    double a = 0.0, b = 0.0;
    if (ax >= ay && ax >= az) {
        if (d.x >= 0.0) {
            face = 0;
            a = d.y / ax;
            b = d.z / ax;
        } else {
            face = 1;
            a = -d.y / ax;
            b = d.z / ax;
        }
    } else if (ay >= ax && ay >= az) {
        if (d.y >= 0.0) {
            face = 2;
            a = -d.x / ay;
            b = d.z / ay;
        } else {
            face = 3;
            a = d.x / ay;
            b = d.z / ay;
        }
    } else {
        if (d.z >= 0.0) {
            face = 4;
            a = d.x / az;
            b = d.y / az;
        } else {
            face = 5;
            a = d.x / az;
            b = -d.y / az;
        }
    }
    constexpr double kInvQuarterPi = 4.0 / kPi;
    u = std::clamp(std::atan(a) * kInvQuarterPi, -1.0, 1.0);
    v = std::clamp(std::atan(b) * kInvQuarterPi, -1.0, 1.0);
}

void tile_uv_bounds(const TerrainTileKey &key, double &u0, double &u1, double &v0, double &v1) {
    const int n = 1 << key.level;
    const double step = 2.0 / static_cast<double>(n);
    u0 = -1.0 + static_cast<double>(key.tx) * step;
    u1 = u0 + step;
    v0 = -1.0 + static_cast<double>(key.ty) * step;
    v1 = v0 + step;
}

Vec3 terrain_tile_anchor(const TerrainTileKey &key) {
    const Vec3 c = tile_center_dir(key);
    return {static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.z)};
}

Vec3 tile_center_dir(const TerrainTileKey &key) {
    double u0, u1, v0, v1;
    tile_uv_bounds(key, u0, u1, v0, v1);
    return cube_face_dir(key.face, 0.5 * (u0 + u1), 0.5 * (v0 + v1));
}

double tile_angular_radius(const TerrainTileKey &key) {
    double u0, u1, v0, v1;
    tile_uv_bounds(key, u0, u1, v0, v1);
    const Vec3 c = cube_face_dir(key.face, 0.5 * (u0 + u1), 0.5 * (v0 + v1));
    double r = 0.0;
    for (int cu = 0; cu < 2; ++cu) {
        for (int cv = 0; cv < 2; ++cv) {
            const Vec3 k = cube_face_dir(key.face, cu ? u1 : u0, cv ? v1 : v0);
            r = std::max(r, angle_between(c, k));
        }
    }
    return r;
}

TerrainTileKey tile_neighbor(const TerrainTileKey &key, int edge) {
    const int n = 1 << key.level;
    if (edge == 0 && key.tx > 0) return {key.face, key.level, key.tx - 1, key.ty};
    if (edge == 1 && key.tx + 1 < n) return {key.face, key.level, key.tx + 1, key.ty};
    if (edge == 2 && key.ty > 0) return {key.face, key.level, key.tx, key.ty - 1};
    if (edge == 3 && key.ty + 1 < n) return {key.face, key.level, key.tx, key.ty + 1};

    double u0, u1, v0, v1;
    tile_uv_bounds(key, u0, u1, v0, v1);
    const double um = 0.5 * (u0 + u1);
    const double vm = 0.5 * (v0 + v1);
    double ue = um, ve = vm;
    double u_axis = 0.0, v_axis = 0.0;
    if (edge == 0) {
        ue = -1.0;
        u_axis = -1.0;
    } else if (edge == 1) {
        ue = 1.0;
        u_axis = 1.0;
    } else if (edge == 2) {
        ve = -1.0;
        v_axis = -1.0;
    } else {
        ve = 1.0;
        v_axis = 1.0;
    }
    // Direction pointing toward the adjacent cube face center.
    Vec3 adj = cube_face_dir(key.face, u_axis, v_axis);
    if (key.face == 0 || key.face == 1) adj.x = 0.0;
    else if (key.face == 2 || key.face == 3) adj.y = 0.0;
    else adj.z = 0.0;
    adj = normalize(adj);

    const Vec3 p_edge = cube_face_dir(key.face, ue, ve);
    // Stay within the first row, including the fine tiles beside cube corners.
    const Vec3 p_in = normalize(p_edge + adj * std::min(1e-4, 0.1 / n));
    int nface = 0;
    double nu = 0.0, nv = 0.0;
    dir_to_cube_face(p_in, nface, nu, nv);

    const double step = 2.0 / static_cast<double>(n);
    const double half = 0.5 * step;
    // Pull whichever coordinate sits right on the crossed cube edge inward to the center of the border row/col.
    if (1.0 - std::fabs(nu) < 0.5 * half) nu = std::copysign(1.0 - half, nu);
    if (1.0 - std::fabs(nv) < 0.5 * half) nv = std::copysign(1.0 - half, nv);

    const int ntx = std::clamp(static_cast<int>(std::floor((nu + 1.0) * 0.5 * n)), 0, n - 1);
    const int nty = std::clamp(static_cast<int>(std::floor((nv + 1.0) * 0.5 * n)), 0, n - 1);
    return {nface, key.level, ntx, nty};
}

double known_detail_fade(double known01) {
    return smooth01((known01 - 0.25) / 0.75);
}

std::vector<uint8_t> build_known_mask(const HexGrid &grid, const std::vector<uint8_t> &known_flags,
                                      const Vec3 &home, double known_km, double planet_radius_km) {
    const int n = grid.cell_count();
    std::vector<uint8_t> mask(static_cast<size_t>(n), 0);
    if (n <= 0) return mask;
    const double r_km = std::max(planet_radius_km, 1.0);
    const double cos_known = known_km > 0.0 ? std::cos(std::clamp(known_km / r_km, 0.0, kPi)) : 2.0;
    const Vec3 home_dir = normalize(home);
    const bool has_flags = known_flags.size() == static_cast<size_t>(n);

    std::vector<uint8_t> is_known(static_cast<size_t>(n), 0);
    for (int c = 0; c < n; ++c) {
        const double dot_v = dot(home_dir, grid.center(c));
        const bool by_dist = known_km > 0.0 && (dot_v > cos_known + 1e-7 ||
            (dot_v >= cos_known - 1e-7 && angle_between(home_dir, grid.center(c)) * r_km <= known_km));
        if ((has_flags && (known_flags[c] & 1u)) || by_dist)
            is_known[c] = 1;
    }

    // BFS inward from known cells bordering unknown land, up to kKnownFadeRings.
    std::vector<uint8_t> dist(static_cast<size_t>(n), 255);
    std::queue<int> q;
    for (int c = 0; c < n; ++c) {
        if (!is_known[c]) continue;
        bool boundary = false;
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            if (!is_known[grid.neighbor(e)]) {
                boundary = true;
                break;
            }
        }
        if (boundary) {
            dist[c] = 1;
            q.push(c);
        }
    }
    while (!q.empty()) {
        const int c = q.front();
        q.pop();
        if (dist[c] >= region::kKnownFadeRings) continue;
        const uint8_t next_d = static_cast<uint8_t>(dist[c] + 1);
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int nb = grid.neighbor(e);
            if (!is_known[nb] || dist[nb] <= next_d) continue;
            dist[nb] = next_d;
            q.push(nb);
        }
    }

    for (int c = 0; c < n; ++c) {
        if (!is_known[c]) continue;
        if (dist[c] == 1) mask[c] = 64;
        else if (dist[c] == 2) mask[c] = 128;
        else if (dist[c] == 3) mask[c] = 192;
        else mask[c] = 255;
    }
    return mask;
}

std::vector<uint8_t> build_terrain_mask(const HexGrid &grid, const std::vector<float> &elevation, double sea_m) {
    const int n = grid.cell_count();
    std::vector<uint8_t> mask(static_cast<size_t>(n), 0);
    if (n <= 0 || elevation.size() < static_cast<size_t>(n)) return mask;
    std::queue<std::pair<int, int>> q;
    for (int c = 0; c < n; ++c) {
        if (elevation[static_cast<size_t>(c)] <= sea_m) continue;
        mask[static_cast<size_t>(c)] = 255;
        q.push({c, 0});
    }
    while (!q.empty()) {
        const auto [c, ring] = q.front();
        q.pop();
        if (ring >= region::kTerrainMarginRings) continue;
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int nb = grid.neighbor(e);
            if (mask[static_cast<size_t>(nb)]) continue;
            mask[static_cast<size_t>(nb)] = 255;
            q.push({nb, ring + 1});
        }
    }
    return mask;
}

namespace {

int tile_grid_offset(int face, int level, int tx, int ty) {
    const int n = 1 << level;
    return (face * n + ty) * n + tx;
}

uint8_t merge_children(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    if (a == 0 && b == 0 && c == 0 && d == 0) return 0;
    if (a == 2 && b == 2 && c == 2 && d == 2) return 2;
    return 1;
}

void mipmap_level(const std::vector<uint8_t> &fine, int fine_level, std::vector<uint8_t> &coarse) {
    const int nf = 1 << fine_level;
    const int nc = nf >> 1;
    coarse.assign(static_cast<size_t>(6 * nc * nc), 0);
    for (int f = 0; f < 6; ++f) {
        for (int y = 0; y < nc; ++y) {
            for (int x = 0; x < nc; ++x) {
                const int fx = x * 2, fy = y * 2;
                const uint8_t s00 = fine[(f * nf + fy) * nf + fx];
                const uint8_t s10 = fine[(f * nf + fy) * nf + fx + 1];
                const uint8_t s01 = fine[(f * nf + fy + 1) * nf + fx];
                const uint8_t s11 = fine[(f * nf + fy + 1) * nf + fx + 1];
                coarse[(f * nc + y) * nc + x] = merge_children(s00, s10, s01, s11);
            }
        }
    }
}

}  // namespace

uint8_t KnownTileGrid::tile_state(int face, int level, int tx, int ty) const {
    if (face < 0 || face >= 6) return 0;
    const int n = 1 << level;
    if (tx < 0 || tx >= n || ty < 0 || ty >= n) return 0;
    const int idx = tile_grid_offset(face, level, tx, ty);
    if (level == 6 && idx < static_cast<int>(l6.size())) return l6[idx];
    if (level == 5 && idx < static_cast<int>(l5.size())) return l5[idx];
    if (level == 4 && idx < static_cast<int>(l4.size())) return l4[idx];
    if (level == 3 && idx < static_cast<int>(l3.size())) return l3[idx];
    return 0;
}

KnownTileGrid build_known_tile_grid(const HexGrid &grid, const std::vector<uint8_t> &known_mask) {
    KnownTileGrid out;
    constexpr int kTotalL6 = 6 * 64 * 64;
    out.l6.assign(kTotalL6, 0);
    std::vector<uint8_t> has_known(kTotalL6, 0);
    std::vector<uint8_t> has_unknown(kTotalL6, 0);

    const int n = grid.cell_count();
    const bool valid_mask = known_mask.size() >= static_cast<size_t>(n);
    // Conservative pad in cube-face UV (~half hex radius at level 8 so straddling triangles mark every overlapped L6 tile).
    const double cell_uv_pad = std::clamp(4.0 * std::sqrt(4.0 * kPi / std::max(1, n)), 0.016, 0.06);

    auto mark = [&](int f, int tx, int ty, bool kn) {
        const int idx = (f * 64 + ty) * 64 + tx;
        if (kn) has_known[idx] = 1;
        else has_unknown[idx] = 1;
    };

    for (int c = 0; c < n; ++c) {
        const bool kn = valid_mask && known_mask[c] > 0;
        int face = 0;
        double u = 0.0, v = 0.0;
        dir_to_cube_face(grid.center(c), face, u, v);
        const int tx0 = std::clamp(static_cast<int>(std::floor((u - cell_uv_pad + 1.0) * 32.0)), 0, 63);
        const int tx1 = std::clamp(static_cast<int>(std::floor((u + cell_uv_pad + 1.0) * 32.0)), 0, 63);
        const int ty0 = std::clamp(static_cast<int>(std::floor((v - cell_uv_pad + 1.0) * 32.0)), 0, 63);
        const int ty1 = std::clamp(static_cast<int>(std::floor((v + cell_uv_pad + 1.0) * 32.0)), 0, 63);
        for (int ty = ty0; ty <= ty1; ++ty) {
            for (int tx = tx0; tx <= tx1; ++tx) {
                mark(face, tx, ty, kn);
            }
        }
        // Cross-face spill along cube edges.
        if (u - cell_uv_pad < -1.0) {
            for (int ty = ty0; ty <= ty1; ++ty) {
                const TerrainTileKey nb = tile_neighbor({face, 6, 0, ty}, 0);
                mark(nb.face, nb.tx, nb.ty, kn);
            }
        }
        if (u + cell_uv_pad > 1.0) {
            for (int ty = ty0; ty <= ty1; ++ty) {
                const TerrainTileKey nb = tile_neighbor({face, 6, 63, ty}, 1);
                mark(nb.face, nb.tx, nb.ty, kn);
            }
        }
        if (v - cell_uv_pad < -1.0) {
            for (int tx = tx0; tx <= tx1; ++tx) {
                const TerrainTileKey nb = tile_neighbor({face, 6, tx, 0}, 2);
                mark(nb.face, nb.tx, nb.ty, kn);
            }
        }
        if (v + cell_uv_pad > 1.0) {
            for (int tx = tx0; tx <= tx1; ++tx) {
                const TerrainTileKey nb = tile_neighbor({face, 6, tx, 63}, 3);
                mark(nb.face, nb.tx, nb.ty, kn);
            }
        }
    }

    for (int i = 0; i < kTotalL6; ++i) {
        if (!has_known[i]) out.l6[i] = 0;
        else if (!has_unknown[i]) out.l6[i] = 2;
        else out.l6[i] = 1;
    }

    mipmap_level(out.l6, 6, out.l5);
    mipmap_level(out.l5, 5, out.l4);
    mipmap_level(out.l4, 4, out.l3);
    return out;
}

// Relief at a place, independent of camera, tile level and visit order.
// Interpolate roughness from the cells themselves. Switching the third
// corner of a triangle must not introduce a cliff on its opposite edge.
static double landscape(const HexGrid &grid, const std::vector<float> &z, const GradientNoise &noise,
                        double radius, double sea, const Vec3 &d, const int ids[3], const double w[3],
                        const ChannelQuery &channel) {
    double base = 0, relief = 0;
    for (int i = 0; i < 3; ++i) {
        const int c = ids[i];
        base += z[c] * w[i];
        double range = 0;
        for (int j = grid.neighbor_begin(c); j < grid.neighbor_end(c); ++j)
            range = std::max(range, std::abs(double(z[c]) - z[grid.neighbor(j)]));
        relief += w[i] * range;
    }
    if (base <= sea) return base;
    const double coast = smooth01((base - sea) / 90.0);
    const Vec3 p = d * (radius / region::kDetailWavelengthKm);
    const double hills = smooth01((relief - 100) / 1350.0);
    const double amplitude = std::min(720.0, region::kDetailBaseM + 0.29 * relief);
    const double rolling = noise.fbm(p, 6);
    const double ridges = noise.ridged(p * 1.7 + Vec3{3.1, 7.4, 1.9}, 5);
    double upland = amplitude * ((1 - hills) * rolling + hills * 1.35 * (ridges - 0.39));
    // High country breaks into peaks: sharp crests standing in groups, cut by deep valleys, with
    // spurs running off them. Only the drawn ground of the high land, well above where people live.
    const double high = smooth01((base - 2250.0) / 850.0) * (0.35 + 0.65 * smooth01((relief - 60.0) / 500.0));
    if (high > 0.0) {
        const double massif = smooth01((noise.fbm(p * 0.9 + Vec3{5.7, 1.3, 8.8}, 3) + 0.34) / 0.62);
        const Vec3 bent = p + Vec3{noise.fbm(p * 2.1, 3), noise.fbm(p * 2.1 + Vec3{9.2, 0.0, 4.1}, 3), rolling} * 0.16;
        const double crest = noise.ridged(bent * 2.6 + Vec3{2.2, 6.1, 0.4}, 6);
        const double spurs = noise.ridged(bent * 9.0 + Vec3{7.7, 0.9, 3.3}, 4);
        const double peak = crest * crest * (0.62 + 0.38 * spurs);
        upland = upland * (1.0 - 0.6 * high) + high * massif * (1150.0 * peak - 170.0);
    }
    const double ground = base + coast * upland;
    const auto water = channel(d);
    if (water.bank_km >= 5.9) return ground;

    // Lower the channel relative to its shoulders. The flat apron is wide
    // on slow plains. An incised reach leaves less room for fields. Shape
    // the spur spacing with the same seed in 3-D so folds cross tile edges.
    const double x = std::max(0.0, water.bank_km);
    const double size = smooth01(water.half_km / 0.09);
    const double bench = (0.36 + 0.42 * size) * (1 - 0.56 * hills);
    const double bars = noise.fbm(p * 86.0, 3);
    const double bank = (0.21 + 0.36 * size) * smooth01(x / ((0.010 + 0.009 * size) * (1 + bars * 0.68)));
    const double shelf = bank + (0.32 + size) * smooth01(x / bench);
    // Incision alternates with tributary fans. Break the valley wall
    // along its length, keeping the waterline and the low apron continuous.
    const double ribs = noise.ridged(p * 14.0 + Vec3{0.7, 3.2, 1.3}, 4);
    const double fold = noise.fbm(p * 7.0, 4);
    const double spur = smooth01((x - bench * (1.07 + fold)) / (1.45 + 2.2 * ribs));
    // Cut smaller gullies through the flanks. Warp the drainage lines with
    // the broader folds and let them die into the flat floodplain. Evaluate
    // in sphere space so the silhouettes survive changes of tile and zoom.
    const Vec3 ravines = p * 32.0 + Vec3{fold, bars * 0.12, rolling};
    const double gully = 1 - smooth01(std::abs(noise.fbm(ravines, 3)) / 0.19);
    const double flank = (18 + 27 * size + 60 * hills) * (0.09 + ribs * ribs * 1.6)
                         * (1 - 0.29 * gully) * spur;
    const double merge = smooth01((x - 1.5) / 4.4);
    const double unfurl = smooth01((x - bench * (1 + 0.8 * fold)) / (3.2 + fold));
    const double floor = water.bed_m + (base - water.bed_m) * unfurl;
    const double cut = std::clamp((floor - sea) * 0.23, 0.0, 12.0 + 30 * hills);
    const double valley = floor - cut + shelf + coast * (flank + (upland * 0.34 + bars * 2.0) * spur);
    return valley + (ground - valley) * merge;
}

static float terrain_vertex(const HexGrid &grid, const std::vector<float> &elevation,
                            const std::vector<uint8_t> &known_mask, const GradientNoise &noise,
                            double planet_radius_km, const Vec3 &d, int ids[3], double w[3], double &kn) {
    const bool valid_mask = known_mask.size() >= static_cast<size_t>(grid.cell_count());
    cell_weights(grid, d, ids, w);
    kn = 0.0;
    if (valid_mask) {
        for (int k = 0; k < 3; ++k) kn += w[k] * (static_cast<double>(known_mask[ids[k]]) / 255.0);
    }
    const double fade = known_detail_fade(kn);
    const double h = height_with_fade(noise, elevation, planet_radius_km, d, fade, ids, w);
    return static_cast<float>(h);
}

TerrainTile build_terrain_tile(const HexGrid &grid, const std::vector<float> &elevation,
                               const std::vector<uint8_t> &known_mask, uint64_t seed,
                               double planet_radius_km, double sea_m, double exaggeration,
                               const TerrainTileKey &key, int side, const ChannelQuery &channel,
                               const LakeWater *water) {
    TerrainTile tile;
    if (water && water->empty()) water = nullptr;
    tile.key = key;
    side = std::max(3, side);
    if ((side & 1) == 0) ++side;
    tile.side = side;

    const size_t n = static_cast<size_t>(side) * static_cast<size_t>(side);
    tile.dirs.resize(n);
    tile.height_m.resize(n);
    tile.normals.resize(n);
    tile.cells.resize(3 * n);
    tile.weights.resize(3 * n);
    tile.known.resize(n);

    double u0, u1, v0, v1;
    tile_uv_bounds(key, u0, u1, v0, v1);
    const double du = (u1 - u0) / static_cast<double>(side - 1);
    const double dv = (v1 - v0) / static_cast<double>(side - 1);
    const double scale = exaggeration / (planet_radius_km * 1000.0);
    const GradientNoise noise = detail_noise(seed);
    const bool valid_mask = known_mask.size() >= static_cast<size_t>(grid.cell_count());

    // Evaluate a 1-ring halo around the tile so border normals agree across adjacent tiles.
    const int hside = side + 2;
    std::vector<Vec3> halo_pos(static_cast<size_t>(hside) * static_cast<size_t>(hside));

    bool any_known = false;
    bool all_int = valid_mask;
    for (int hj = 0; hj < hside; ++hj) {
        const int j = hj - 1;
        const double v = v0 + static_cast<double>(j) * dv;
        for (int hi = 0; hi < hside; ++hi) {
            const int i = hi - 1;
            const double u = u0 + static_cast<double>(i) * du;
            const Vec3 d = cube_face_dir(key.face, u, v);
            int ids[3];
            double w[3];
            double kn;
            float hf;
            if (channel) {
                cell_weights(grid, d, ids, w);
                kn = 0;
                if (valid_mask)
                    for (int k = 0; k < 3; ++k) kn += w[k] * (known_mask[ids[k]] / 255.0);
                hf = static_cast<float>(landscape(grid, elevation, noise, planet_radius_km, sea_m, d, ids, w, channel));
            } else {
                hf = terrain_vertex(grid, elevation, known_mask, noise, planet_radius_km, d, ids, w, kn);
            }
            double surf_h = std::max(static_cast<double>(hf), sea_m);
            float edge = static_cast<float>(-kDryShoreKm);
            if (water) {
                const LakeShore shore = lake_shore(*water, noise, d, ids, w);
                edge = lake_edge_value(shore);
                if (edge != static_cast<float>(-kDryShoreKm)) {
                    const double smooth = w[0] * elevation[ids[0]] + w[1] * elevation[ids[1]] + w[2] * elevation[ids[2]];
                    hf = static_cast<float>(lake_ground(shore, hf, smooth));
                    surf_h = std::max(static_cast<double>(hf), sea_m);
                    if (shore.shore_km > 0.0) surf_h = std::max(surf_h, shore.level_m);
                }
            }
            halo_pos[static_cast<size_t>(hj) * static_cast<size_t>(hside) + static_cast<size_t>(hi)] =
                d * (1.0 + scale * surf_h);

            if (i >= 0 && i < side && j >= 0 && j < side) {
                const size_t idx = static_cast<size_t>(j) * static_cast<size_t>(side) + static_cast<size_t>(i);
                tile.dirs[idx] = d;
                tile.height_m[idx] = hf;
                if (edge != static_cast<float>(-kDryShoreKm) && tile.shore_km.empty()) {
                    tile.shore_km.assign(n, static_cast<float>(-kDryShoreKm));
                    tile.surface_m.resize(n);
                    for (size_t k = 0; k < idx; ++k)
                        tile.surface_m[k] = static_cast<float>(std::max(static_cast<double>(tile.height_m[k]), sea_m));
                }
                if (!tile.shore_km.empty()) {
                    tile.shore_km[idx] = edge;
                    tile.surface_m[idx] = static_cast<float>(surf_h);
                }
                tile.known[idx] = static_cast<float>(kn);
                for (int k = 0; k < 3; ++k) {
                    tile.cells[3 * idx + k] = ids[k];
                    tile.weights[3 * idx + k] = static_cast<float>(w[k]);
                }
                if (kn > 1e-4) any_known = true;
                if (kn < 0.24 || (valid_mask && (known_mask[ids[0]] == 0 || known_mask[ids[1]] == 0 ||
                                                known_mask[ids[2]] == 0))) {
                    all_int = false;
                }
            }
        }
    }

    for (int j = 0; j < side; ++j) {
        const int hj = j + 1;
        for (int i = 0; i < side; ++i) {
            const int hi = i + 1;
            const size_t hcenter = static_cast<size_t>(hj) * static_cast<size_t>(hside) + static_cast<size_t>(hi);
            const Vec3 e = halo_pos[hcenter + 1] - halo_pos[hcenter - 1];
            const Vec3 nn = halo_pos[hcenter + hside] - halo_pos[hcenter - hside];
            const size_t idx = static_cast<size_t>(j) * static_cast<size_t>(side) + static_cast<size_t>(i);
            Vec3 normal = normalize(cross(e, nn));
            if (dot(normal, tile.dirs[idx]) < 0.0) normal = -normal;
            tile.normals[idx] = normal;
        }
    }

    tile.has_known = any_known;
    tile.all_interior = any_known && all_int;
    return tile;
}

float lake_edge_value(const LakeShore &shore) {
    // Where a pan lies beside a lake, the lake's own bank gives way to it a little way up the shore.
    if (shore.shore_km > lakes::kNoShoreKm && (shore.shore_km > -1.5 || shore.pan < 0.3))
        return static_cast<float>(std::clamp(shore.shore_km, -kDryShoreKm, kDryShoreKm));
    return static_cast<float>(-kDryShoreKm * (1.0 + shore.pan));
}

uint64_t TerrainTile::fingerprint() const {
    uint64_t h = kFnvOffset;
    fnv1a(h, &key.face, sizeof(key.face));
    fnv1a(h, &key.level, sizeof(key.level));
    fnv1a(h, &key.tx, sizeof(key.tx));
    fnv1a(h, &key.ty, sizeof(key.ty));
    fnv1a(h, dirs.data(), dirs.size() * sizeof(Vec3));
    fnv1a(h, height_m.data(), height_m.size() * sizeof(float));
    fnv1a(h, surface_m.data(), surface_m.size() * sizeof(float));
    fnv1a(h, shore_km.data(), shore_km.size() * sizeof(float));
    fnv1a(h, normals.data(), normals.size() * sizeof(Vec3));
    fnv1a(h, cells.data(), cells.size() * sizeof(int32_t));
    fnv1a(h, weights.data(), weights.size() * sizeof(float));
    fnv1a(h, known.data(), known.size() * sizeof(float));
    return h;
}

template <typename Height>
static double sample_triangle(const TerrainTileKey &key, int side, Height height,
                              double u, double v, double sea_m, double scale, uint8_t stitch_mask,
                              double *elevation_m, bool float32_vertices = false) {
    double u0, u1, v0, v1;
    tile_uv_bounds(key, u0, u1, v0, v1);
    const double fi = std::clamp((u - u0) / (u1 - u0) * static_cast<double>(side - 1), 0.0, static_cast<double>(side - 1));
    const double fj = std::clamp((v - v0) / (v1 - v0) * static_cast<double>(side - 1), 0.0, static_cast<double>(side - 1));
    const int i0 = std::clamp(static_cast<int>(std::floor(fi)), 0, side - 2);
    const int j0 = std::clamp(static_cast<int>(std::floor(fj)), 0, side - 2);
    // On the cube face, rays project to tan(angle). Undo perspective using
    // the displaced vertices' depths to recover the shader's barycentrics.
    const int n = side - 1;
    const double du = (u1 - u0) / n, dv = (v1 - v0) / n;
    auto project = [](double x) { return std::tan(x * (kPi * 0.25)); };
    const double x = project(std::clamp(u, u0, u1)), y = project(std::clamp(v, v0, v1));
    struct Vertex { double x, y, inv_depth, h; int i, j; };
    auto vertex = [&](int i, int j) {
        const double a = project(u0 + i * du), b = project(v0 + j * dv);
        const double h = height(i, j, u0 + i * du, v0 + j * dv);
        return Vertex{a, b, std::sqrt(1 + a*a + b*b) / (1 + scale * std::max(h, sea_m)), h, i, j};
    };
    // The vertex as build_terrain_tile_arrays stores it: float32, about the tile's anchor.
    const Vec3 anchor = float32_vertices ? terrain_tile_anchor(key) : Vec3{};
    auto stored = [&](const Vertex &p) {
        const Vec3 d = cube_face_dir(key.face, u0 + p.i * du, v0 + p.j * dv) * (1.0 + scale * std::max(p.h, sea_m)) - anchor;
        return anchor + Vec3{static_cast<float>(d.x), static_cast<float>(d.y), static_cast<float>(d.z)};
    };
    auto sample = [&](Vertex a, Vertex b, Vertex c, double wa, double wb, double wc) {
        wa *= a.inv_depth;
        wb *= b.inv_depth;
        wc *= c.inv_depth;
        const double sum = wa + wb + wc;
        if (elevation_m) *elevation_m = (wa*a.h + wb*b.h + wc*c.h) / sum;
        if (scale == 0.0)
            return (wa*std::max(a.h, sea_m) + wb*std::max(b.h, sea_m) + wc*std::max(c.h, sea_m)) / sum;
        if (float32_vertices) {
            // Intersect the ray from the centre with the plane of the triangle as stored.
            const Vec3 pa = stored(a), pb = stored(b), pc = stored(c);
            const Vec3 nrm = cross(pb - pa, pc - pa);
            const Vec3 ray = cube_face_dir(key.face, std::clamp(u, u0, u1), std::clamp(v, v0, v1));
            return (dot(nrm, pa) / dot(nrm, ray) - 1.0) / scale;
        }
        return (std::sqrt(1 + x*x + y*y) / sum - 1.0) / scale;
    };
    // Each stitched fan fits in a 2x2 block. Reuse the mesh topology,
    // including the corner shared by two stitched edges.
    if (stitch_mask && n % 2 == 0) {
        const int ox = i0 & ~1, oy = j0 & ~1;
        const int mask = stitch_mask & ((ox == 0) | ((ox + 2 == n) << 1) |
                                        ((oy == 0) << 2) | ((oy + 2 == n) << 3));
        if (mask) {
            static const auto fans = [] {
                std::array<std::vector<int32_t>, 16> blocks;
                for (int m = 1; m < 16; ++m) blocks[m] = build_tile_indices(3, m);
                return blocks;
            }();
            const auto &idx = fans[mask];
            auto at = [&](int t) { return vertex(ox + idx[t] % 3, oy + idx[t] / 3); };
            for (size_t t = 0; t < idx.size(); t += 3) {
                const auto a = at(t), b = at(t+1), c = at(t+2);
                const double det = (b.x-a.x)*(c.y-a.y) - (b.y-a.y)*(c.x-a.x);
                const double wb = ((x-a.x)*(c.y-a.y) - (y-a.y)*(c.x-a.x)) / det;
                const double wc = ((b.x-a.x)*(y-a.y) - (b.y-a.y)*(x-a.x)) / det;
                if (wb >= -1e-10 && wc >= -1e-10 && wb + wc <= 1.0 + 1e-10)
                    return sample(a, b, c, 1.0 - wb - wc, wb, wc);
            }
        }
    }
    const auto a = vertex(i0, j0), d = vertex(i0 + 1, j0 + 1);
    const double fx = (x - a.x) / (d.x - a.x), fy = (y - a.y) / (d.y - a.y);
    if (fx >= fy) return sample(a, vertex(i0 + 1, j0), d, 1 - fx, fx - fy, fy);
    return sample(a, vertex(i0, j0 + 1), d, 1 - fy, fy - fx, fx);
}

double sample_terrain_tile_m(const TerrainTileKey &key, int side, const std::vector<float> &height_m,
                             double u, double v, double sea_m, double scale, uint8_t stitch_mask,
                             double *elevation_m, bool float32_vertices) {
    if (side < 2 || height_m.size() != static_cast<size_t>(side) * static_cast<size_t>(side)) return sea_m;
    auto height = [&](int i, int j, double, double) { return height_m[j * side + i]; };
    return sample_triangle(key, side, height, u, v, sea_m, scale, stitch_mask, elevation_m, float32_vertices);
}

double terrain_elevation_m(const HexGrid &grid, const std::vector<float> &elevation,
                           const std::vector<uint8_t> &mask, uint64_t seed, double radius_km,
                           double sea_m, double exaggeration, const Vec3 &dir, int side, const LakeWater *water) {
    int face;
    double u, v;
    dir_to_cube_face(dir, face, u, v);
    constexpr int n = 1 << region::kTileMaxLevel;
    auto index = [](double x) { return std::clamp(int((x + 1) * (n / 2)), 0, n - 1); };
    const TerrainTileKey key{face, region::kTileMaxLevel, index(u), index(v)};
    const auto noise = detail_noise(seed);
    auto height = [&](int, int, double a, double b) {
        int ids[3];
        double w[3], coverage;
        const Vec3 d = cube_face_dir(face, a, b);
        const double h = terrain_vertex(grid, elevation, mask, noise, radius_km, d, ids, w, coverage);
        if (!water) return h;
        const double smooth = w[0] * elevation[ids[0]] + w[1] * elevation[ids[1]] + w[2] * elevation[ids[2]];
        return lake_ground(lake_shore(*water, noise, d, ids, w), h, smooth);
    };
    if (water && water->empty()) water = nullptr;
    const double scale = exaggeration / (radius_km * 1000);
    if (water) {
        auto shore = [&](int, int, double a, double b) {
            int ids[3];
            double w[3];
            const Vec3 d = cube_face_dir(face, a, b);
            cell_weights(grid, d, ids, w);
            return static_cast<double>(lake_edge_value(lake_shore(*water, noise, d, ids, w)));
        };
        double km;
        sample_triangle(key, side, shore, u, v, sea_m, scale, 0, &km);
        if (km > 0.0) return sea_m - 5.0;
    }
    double raw;
    sample_triangle(key, side, height, u, v, sea_m, scale, 0, &raw);
    return raw;
}

std::vector<SelectedTile> select_terrain_tiles(const KnownTileGrid &known_tiles, const Vec3 &cam_pos, double cam_dist,
                                               const std::array<std::array<double, 4>, 6> &frustum_planes,
                                               bool use_frustum, double split_factor, double disp_margin) {
    const double r_cam = std::max(1.001, length(cam_pos));
    const Vec3 cam_dir = cam_pos / r_cam;
    const double horizon_ang = std::acos(std::clamp(1.0 / r_cam, -1.0, 1.0));
    const double margin = std::max(0.015, disp_margin);

    auto is_visible = [&](const TerrainTileKey &k) -> bool {
        const Vec3 c = tile_center_dir(k);
        const double ang_r = tile_angular_radius(k);
        if (angle_between(c, cam_dir) > horizon_ang + ang_r + 0.14) return false;
        if (use_frustum) {
            const Vec3 sc = c * (1.0 + 0.5 * margin);
            const double sr = 2.0 * std::sin(std::min(kPi * 0.5, ang_r)) + margin * 2.0 + 0.03;
            for (const auto &pl : frustum_planes) {
                // Godot planes have outward normals: pl.n . p - pl.d > sr means strictly outside.
                const double dist = pl[0] * sc.x + pl[1] * sc.y + pl[2] * sc.z - pl[3];
                if (dist > sr) return false;
            }
        }
        return true;
    };

    auto wants_split = [&](const TerrainTileKey &k) -> bool {
        if (k.level >= region::kTileMaxLevel || cam_dist >= 0.65) return false;
        const Vec3 c = tile_center_dir(k);
        const double ang_r = tile_angular_radius(k);
        const double span_rad = 0.5 * kPi / static_cast<double>(1 << k.level);
        const Vec3 surface_c = c;
        const double d_center = length(cam_pos - surface_c);
        const double d_near = std::max(0.0, d_center - ang_r);
        return d_near < split_factor * span_rad;
    };

    std::vector<TerrainTileKey> leaves;
    auto traverse = [&](auto &self, const TerrainTileKey &k) -> void {
        const uint8_t state = known_tiles.tile_state(k.face, k.level, k.tx, k.ty);
        if (state == 0) return;
        if (!is_visible(k)) return;
        if (wants_split(k)) {
            bool any_child = false;
            for (int cy = 0; cy < 2; ++cy) {
                for (int cx = 0; cx < 2; ++cx) {
                    const TerrainTileKey ch{k.face, k.level + 1, k.tx * 2 + cx, k.ty * 2 + cy};
                    if (known_tiles.tile_state(ch.face, ch.level, ch.tx, ch.ty) != 0) any_child = true;
                }
            }
            if (any_child) {
                for (int cy = 0; cy < 2; ++cy) {
                    for (int cx = 0; cx < 2; ++cx) {
                        self(self, TerrainTileKey{k.face, k.level + 1, k.tx * 2 + cx, k.ty * 2 + cy});
                    }
                }
                return;
            }
        }
        leaves.push_back(k);
    };

    const int n_min = 1 << region::kTileMinLevel;
    for (int f = 0; f < 6; ++f) {
        for (int ty = 0; ty < n_min; ++ty) {
            for (int tx = 0; tx < n_min; ++tx) {
                traverse(traverse, TerrainTileKey{f, region::kTileMinLevel, tx, ty});
            }
        }
    }
    if (leaves.empty()) return {};

    // Quadtree occupancy grid at L6 (6 * 64 * 64) storing the selected level covering each L6 slot (0 = uncovered/unknown).
    constexpr int kL6Total = 6 * 64 * 64;
    std::vector<uint8_t> level_at_l6(kL6Total, 0);
    auto fill_l6 = [&](const TerrainTileKey &k, uint8_t val) {
        const int shift = region::kTileMaxLevel - k.level;
        const int span = 1 << shift;
        const int x0 = k.tx << shift, y0 = k.ty << shift;
        for (int y = y0; y < y0 + span; ++y)
            for (int x = x0; x < x0 + span; ++x)
                level_at_l6[(k.face * 64 + y) * 64 + x] = val;
    };
    for (const TerrainTileKey &k : leaves) fill_l6(k, static_cast<uint8_t>(k.level));

    // Enforce 2:1 balance across all visible leaves (split coarse neighbors until adjacent levels differ by at most 1).
    std::vector<TerrainTileKey> next_leaves;
    auto pack_less = [](const TerrainTileKey &a, const TerrainTileKey &b) { return a.pack() < b.pack(); };
    for (int pass = 0; pass < region::kTileMaxLevel - region::kTileMinLevel; ++pass) {
        std::vector<TerrainTileKey> must_split;
        for (const TerrainTileKey &k : leaves) {
            if (k.level < region::kTileMinLevel + 2) continue;
            for (int edge = 0; edge < 4; ++edge) {
                const TerrainTileKey nb = tile_neighbor(k, edge);
                const int shift = region::kTileMaxLevel - nb.level;
                const uint8_t nb_l = level_at_l6[(nb.face * 64 + (nb.ty << shift)) * 64 + (nb.tx << shift)];
                if (nb_l != 0 && static_cast<int>(nb_l) < k.level - 1) {
                    const int coarse_shift = k.level - static_cast<int>(nb_l);
                    must_split.push_back(
                        {nb.face, static_cast<int>(nb_l), nb.tx >> coarse_shift, nb.ty >> coarse_shift});
                }
            }
        }
        if (must_split.empty()) break;
        std::sort(must_split.begin(), must_split.end(), pack_less);
        must_split.erase(std::unique(must_split.begin(), must_split.end()), must_split.end());
        next_leaves.clear();
        for (const TerrainTileKey &k : leaves) {
            if (std::binary_search(must_split.begin(), must_split.end(), k, pack_less)) {
                fill_l6(k, 0);
                for (int cy = 0; cy < 2; ++cy) {
                    for (int cx = 0; cx < 2; ++cx) {
                        const TerrainTileKey ch{k.face, k.level + 1, k.tx * 2 + cx, k.ty * 2 + cy};
                        if (known_tiles.tile_state(ch.face, ch.level, ch.tx, ch.ty) != 0) {
                            next_leaves.push_back(ch);
                            fill_l6(ch, static_cast<uint8_t>(ch.level));
                        }
                    }
                }
            } else {
                next_leaves.push_back(k);
            }
        }
        leaves.swap(next_leaves);
    }

    std::vector<SelectedTile> out;
    out.reserve(leaves.size());
    for (const TerrainTileKey &k : leaves) {
        SelectedTile st;
        st.key = k;
        st.known_state = known_tiles.tile_state(k.face, k.level, k.tx, k.ty);
        uint8_t mask = 0;
        if (k.level > region::kTileMinLevel) {
            const int shift = region::kTileMaxLevel - k.level;
            for (int edge = 0; edge < 4; ++edge) {
                const TerrainTileKey nb = tile_neighbor(k, edge);
                const uint8_t nb_l = level_at_l6[(nb.face * 64 + (nb.ty << shift)) * 64 + (nb.tx << shift)];
                if (nb_l != 0 && nb_l < static_cast<uint8_t>(k.level)) mask |= static_cast<uint8_t>(1u << edge);
            }
        }
        st.stitch_mask = mask;
        out.push_back(st);
    }
    return out;
}

std::vector<int32_t> build_tile_indices(int side, uint8_t stitch_mask) {
    if (side < 3) return {};
    const int n = side - 1;
    std::vector<int32_t> idx;
    idx.reserve(static_cast<size_t>(n) * static_cast<size_t>(n) * 6);
    auto at = [side](int i, int j) -> int32_t { return static_cast<int32_t>(j * side + i); };
    auto tri = [&](int32_t a, int32_t b, int32_t c) {
        idx.push_back(a);
        idx.push_back(b);
        idx.push_back(c);
    };
    auto quad = [&](int i, int j) {
        const int32_t a = at(i, j), b = at(i + 1, j), c = at(i, j + 1), d = at(i + 1, j + 1);
        tri(a, b, d);
        tri(a, d, c);
    };

    const bool su0 = (stitch_mask & 1u) != 0;  // -u (i=0)
    const bool su1 = (stitch_mask & 2u) != 0;  // +u (i=n)
    const bool sv0 = (stitch_mask & 4u) != 0;  // -v (j=0)
    const bool sv1 = (stitch_mask & 8u) != 0;  // +v (j=n)

    // 1. Interior quads [1 .. n-2] x [1 .. n-2].
    for (int j = 1; j < n - 1; ++j)
        for (int i = 1; i < n - 1; ++i) quad(i, j);

    // 2. Bottom ring (j = 0): owns corners unless stitched by left/right.
    if (sv0) {
        for (int i = 0; i < n; i += 2) {
            tri(at(i, 0), at(i + 2, 0), at(i + 1, 1));
            if (!(i == 0 && su0)) tri(at(i, 0), at(i + 1, 1), at(i, 1));
            if (!(i + 2 == n && su1)) tri(at(i + 2, 0), at(i + 2, 1), at(i + 1, 1));
        }
    } else {
        const int i_begin = su0 ? 1 : 0;
        const int i_end = su1 ? n - 1 : n;
        for (int i = i_begin; i < i_end; ++i) quad(i, 0);
    }

    // 3. Top ring (j = n - 1): owns corners unless stitched by left/right.
    if (sv1) {
        for (int i = 0; i < n; i += 2) {
            tri(at(i, n), at(i + 1, n - 1), at(i + 2, n));
            if (!(i == 0 && su0)) tri(at(i, n), at(i, n - 1), at(i + 1, n - 1));
            if (!(i + 2 == n && su1)) tri(at(i + 2, n), at(i + 1, n - 1), at(i + 2, n - 1));
        }
    } else {
        const int i_begin = su0 ? 1 : 0;
        const int i_end = su1 ? n - 1 : n;
        for (int i = i_begin; i < i_end; ++i) quad(i, n - 1);
    }

    // 4. Left ring (i = 0): corners already handled by top/bottom when not stitched.
    if (su0) {
        for (int j = 0; j < n; j += 2) {
            tri(at(0, j), at(1, j + 1), at(0, j + 2));
            if (!(j == 0 && sv0)) tri(at(0, j), at(1, j), at(1, j + 1));
            if (!(j + 2 == n && sv1)) tri(at(0, j + 2), at(1, j + 1), at(1, j + 2));
        }
    } else {
        for (int j = 1; j < n - 1; ++j) quad(0, j);
    }

    // 5. Right ring (i = n - 1): corners already handled by top/bottom when not stitched.
    if (su1) {
        for (int j = 0; j < n; j += 2) {
            tri(at(n, j), at(n, j + 2), at(n - 1, j + 1));
            if (!(j == 0 && sv0)) tri(at(n, j), at(n - 1, j + 1), at(n - 1, j));
            if (!(j + 2 == n && sv1)) tri(at(n, j + 2), at(n - 1, j + 2), at(n - 1, j + 1));
        }
    } else {
        for (int j = 1; j < n - 1; ++j) quad(n - 1, j);
    }

    return idx;
}

}  // namespace societas
