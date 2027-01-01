#include "societas/sim/region.h"

#include "societas/sim/carved.h"

#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <queue>
#include <type_traits>

#include "societas/sim/fine_relief.h"
#include "societas/sim/coast.h"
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

// The detail field is fixed for the planet: one noise per seed.
GradientNoise detail_noise(uint64_t seed) { return GradientNoise(hash64(seed ^ 0xDE7A11ull)); }

double height_with(const GradientNoise &noise, const HexGrid &grid, const std::vector<float> &elevation,
                   double planet_radius_km, const Vec3 &dir, double edge, const FineRelief *fine);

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
                       const Vec3 &dir, double edge, const FineRelief *fine) {
    if (edge >= 1.0) {
        int ids[3];
        double w[3];
        cell_weights(grid, dir, ids, w);
        double h = 0.0;
        for (int i = 0; i < 3; ++i) h += w[i] * elevation[ids[i]];
        double shaped = 0.0, rough = 1.0;
        if (fine && fine->at(dir, shaped, rough)) h += shaped;
        return h;
    }
    return height_with(detail_noise(seed), grid, elevation, planet_radius_km, dir, edge, fine);
}

namespace {

// The most a cell differs from a neighbour, against the range over one triangle: about this much more.
constexpr double kRangeShare = 0.7;

double height_with_fade(const GradientNoise &noise, const HexGrid &grid, const std::vector<float> &elevation, double planet_radius_km,
                        const Vec3 &dir, double fade, const int ids[3], const double w[3], const FineRelief *fine,
                        double fine_fade) {
    double h = 0.0;
    for (int i = 0; i < 3; ++i) h += w[i] * elevation[ids[i]];
    // The ground shaped below a cell's size, and how much of the seeded detail it left.
    double shaped = 0.0, rough = 1.0;
    if (fine && fine_fade > 0.0 && fine->at(dir, shaped, rough)) h += fine_fade * shaped;
    if (fade <= 0.0 || rough <= 0.0) return h;  // no detail at the edge: skip its eleven octaves
    // Rougher where the cells already differ (mountains), gentle on plains. Each corner brings the
    // relief round it, so the detail's strength never jumps where two of the globe's triangles meet.
    double relief = 0.0;
    for (int i = 0; i < 3; ++i) {
        const double z = elevation[ids[i]];
        double range = 0.0;
        for (int e = grid.neighbor_begin(ids[i]); e < grid.neighbor_end(ids[i]); ++e)
            range = std::max(range, std::fabs(z - elevation[grid.neighbor(e)]));
        relief += w[i] * range;
    }
    relief *= kRangeShare;
    const double amp = std::min(region::kDetailMaxM, region::kDetailBaseM + region::kDetailReliefShare * relief);
    const Vec3 p = normalize(dir) * (planet_radius_km / region::kDetailWavelengthKm);
    const double rolling = noise.fbm(p, 6);
    const double ridges = noise.ridged(p * 1.7 + Vec3{3.1, 7.4, 1.9}, 5) - 0.5;
    const double ridged_share = smooth01((relief - 300.0) / 1500.0);  // ridges where the relief is high
    const double detail = amp * ((1.0 - ridged_share) * rolling + ridged_share * 1.6 * ridges);
    return h + detail * fade * rough;
}

double height_with_weights(const GradientNoise &noise, const HexGrid &grid, const std::vector<float> &elevation, double planet_radius_km,
                           const Vec3 &dir, double edge, const int ids[3], const double w[3], const FineRelief *fine) {
    const double fade = 1.0 - smooth01((edge - region::kEdgeFadeStart) / (1.0 - region::kEdgeFadeStart));
    return height_with_fade(noise, grid, elevation, planet_radius_km, dir, fade, ids, w, fine, 1.0);
}

double height_with(const GradientNoise &noise, const HexGrid &grid, const std::vector<float> &elevation,
                   double planet_radius_km, const Vec3 &dir, double edge, const FineRelief *fine) {
    int ids[3];
    double w[3];
    cell_weights(grid, dir, ids, w);
    return height_with_weights(noise, grid, elevation, planet_radius_km, dir, edge, ids, w, fine);
}

double globe_height_local(const HexGrid &grid, const std::vector<float> &elevation, const Vec3 &dir) {
    int ids[3];
    double w[3];
    cell_weights(grid, dir, ids, w);
    return w[0] * elevation[ids[0]] + w[1] * elevation[ids[1]] + w[2] * elevation[ids[2]];
}

}  // namespace

double globe_height_m(const HexGrid &grid, const std::vector<float> &elevation, const Vec3 &dir, const FineRelief *fine) {
    return globe_height_local(grid, elevation, dir) + (fine ? fine->height_m(dir) : 0.0);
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

namespace {

// The greater of two heights, eased together within `k` metres of each other.
double soft_max(double a, double b, double k) {
    const double x = a - b;
    if (x >= k) return a;
    if (x <= -k) return b;
    return b + (x + k) * (x + k) / (4.0 * k);
}

}  // namespace

// Tells one land's cells from another's in the cache of DrawnLand::stepped.
static uint64_t next_serial() {
    static std::atomic<uint64_t> last{0};
    return ++last;
}

DrawnLand::DrawnLand(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed, double radius_km,
                     double sea_m, const ChannelQuery &channel, const LakeWater *water, const FineRelief *fine)
    : grid_(grid), elevation_(elevation), noise_(detail_noise(seed)), radius_km_(radius_km), sea_m_(sea_m),
      cell_km_(cell_spacing_km(grid, radius_km)), channel_(channel), water_(water && !water->empty() ? water : nullptr),
      fine_(fine && !fine->empty() ? fine : nullptr), serial_(next_serial()) {}

// How deep a river has cut below its bed's own height. By that height alone, so that water running down its bed
// runs down the ground: cut by how hilly the country is, a river climbed out of its trench as it left the hills.
double channel_cut_m(double bed_m) {
    return std::clamp(bed_m * 0.23, 0.0, 12.0 + 30.0 * smooth01((bed_m - 500.0) / 1500.0));
}

double bed_of_floor_m(double floor_m) {
    if (floor_m <= 0.0) return floor_m;
    double bed = floor_m / 0.77;
    if (bed * 0.23 > 12.0)
        for (int k = 0; k < 8; ++k) bed = floor_m + channel_cut_m(bed);  // (the cut hardly changes with it)
    return bed;
}

// How far the water has come down a waterfall, `x` km from the river's bank. Its lip is worn back furthest where the
// river runs over it, so the cliff bends downstream to either side; it drops in ledges, but clear in one leap under
// the water.
static double fallen_m(const ChannelSample &water, double x, double bars, double fold) {
    const double lip = 1000.0 * (water.fall_km - 0.75 * x / (1.0 + 0.35 * x)) + (90.0 * bars + 260.0 * fold) * smooth01(x / 0.12);
    const double t = std::clamp(lip / (12.0 + 1.7 * water.fall_m), 0.0, 1.0);
    const double steps = t - 0.8 * std::sin(kTwoPi * 2.0 * t) / (kTwoPi * 2.0);
    return water.fall_m * (t + (steps - t) * smooth01(x / 0.02));
}

// The land's own relief round a smooth height `base`, with the valley its river has cut. It depends on
// the place alone, not on the camera, the tile's level or the order of visits.
// `rough` is the relief's strength where the player or nature set it (FineRelief), 1 elsewhere.
double DrawnLand::relief(const Vec3 &p, double base, const Shores &shores, const Vec3 &slope, double rough,
                         const ChannelSample &water) const {
    const GradientNoise &noise = noise_;
    const double coast = smooth01((base - sea_m_) / 90.0);
    const double hills = smooth01((shores.rise_m - 100) / 1350.0);
    const double rolling = noise.fbm(p, 4);
    // Water's work, and the small unevenness no stream has had a say in.
    const Carved carved = carve_land(p * region::kDetailWavelengthKm, slope, base - sea_m_,
                                      std::max(-shores.coast.shore_km, (base - sea_m_) / 12.0), rough);
    // (no range stands right over the sea or a lake: the shore keeps its own shape)
    const double from_shore = smooth01((-shores.coast.shore_km - 2.0) / 14.0) *
                              (shores.lake_near ? smooth01((-shores.lake.shore_km - 0.5) / 7.0) : 1.0);
    const double range = from_shore > 0.0 ? from_shore * mountains_m(p * region::kDetailWavelengthKm, base - sea_m_, shores.rise_m, rough) : 0.0;
    const double upland = carved.add_m + range + coast * rough * ((8.0 + 10.0 * hills) * noise.fbm(p * 9.0, 4));
    const double ground = base + upland;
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
    double bed = water.bed_m;
    if (water.fall_m > 0.0) bed -= fallen_m(water, x, bars, fold);
    // The deeper a river lies under the country, the wider it has opened its valley: a narrow slot would fall
    // between the ground's triangles.
    const double deep = smooth01((base + std::max(0.0, upland) - water.bed_m - 60.0) / 260.0);
    const double floor = bed + (base - bed) * (unfurl + (smooth01(x / 5.9) - unfurl) * deep);
    const double valley = floor - channel_cut_m(floor - sea_m_) + shelf + (coast * (flank + bars * 2.0) + upland * 0.34) * spur;
    return valley + (ground - valley) * merge;
}

// How far above water high country stands right beside it, and one cell further from it.
constexpr double kBrinkM = 280.0;
constexpr double kNextM = 1050.0;

struct DrawnLand::CellLand {
    uint64_t land = 0;  // whose cell it is (serial_)
    int cell = -1;
    bool sea_near = false, land_near = false, lake_near = false;  // it or a neighbour
    double z = 0.0, range = 0.0;  // its height as drawn, and the most a neighbour's differs
    Vec3 slope{};
};

struct DrawnLand::SteppedCell {
    uint64_t land = 0;
    int cell = -1;
    float z = 0.0f;
};

DrawnLand::SteppedCell *DrawnLand::known_stepped() {
    static_assert(std::is_trivially_destructible_v<SteppedCell>);
    static thread_local std::array<SteppedCell, kKnownCells> known;
    return known.data();
}

// A cell's height as the land is drawn: high country comes down to a sea or a lake over two cells, so that the
// whole height of one is never dropped in a wall at the shore.
double DrawnLand::stepped(int c, SteppedCell *known) const {
    const double z = elevation_[c];
    if (z <= sea_m_ + kBrinkM || (water_ && water_->kind[c] == LakeWater::kWater)) return z;
    SteppedCell &k = known[c & (kKnownCells - 1)];
    if (k.land == serial_ && k.cell == c) return k.z;
    double beside = 0.0, beyond = 0.0, level = sea_m_;
    const auto wet = [&](int n) {
        if (elevation_[n] <= sea_m_) return true;
        if (!water_ || water_->kind[n] != LakeWater::kWater) return false;
        level = std::max<double>(level, water_->level_m[n]);
        return true;
    };
    for (int e = grid_.neighbor_begin(c); e < grid_.neighbor_end(c); ++e) {
        const int n = grid_.neighbor(e);
        if (wet(n)) {
            beside += 0.5;
            continue;
        }
        for (int f = grid_.neighbor_begin(n); f < grid_.neighbor_end(n); ++f)
            if (wet(grid_.neighbor(f))) beyond += 0.25;
    }
    const auto held = [&](double height, double step, double share) {
        const double over = height - level - step;
        return over > 0.0 ? level + step + over / (1.0 + std::min(share, 1.0) * over / 600.0) : height;
    };
    k = {serial_, c, static_cast<float>(held(held(z, kNextM, beside + beyond), kBrinkM, beside))};
    return k.z;
}

// What each thread last worked out, a cell a place. (Asked for once for each point drawn: finding a thread's own
// memory is a call on MinGW, and there was one for each cell and neighbour, some fifty a point.)
DrawnLand::CellLand *DrawnLand::known_cells() {
    static_assert(std::is_trivially_destructible_v<CellLand>);
    static thread_local std::array<CellLand, kKnownCells> known;
    return known.data();
}

DrawnLand::BroadCursor DrawnLand::broad_cursor() {
    return BroadCursor{-1, known_cells(), known_stepped()};
}

// What a point reads of a cell and the cells round it, which is the same for every point.
const DrawnLand::CellLand &DrawnLand::of_cell(int c, CellLand *known, SteppedCell *stepped_known) const {
    CellLand &k = known[c & (kKnownCells - 1)];
    if (k.land == serial_ && k.cell == c) return k;
    k = CellLand{};
    k.land = serial_;
    k.cell = c;
    auto look = [&](int o) {
        (elevation_[o] <= sea_m_ ? k.sea_near : k.land_near) = true;
        k.lake_near = k.lake_near || (water_ && water_->kind[o] != LakeWater::kDry);
    };
    look(c);
    k.z = stepped(c, stepped_known);
    const double over = std::max(k.z, sea_m_);
    for (int j = grid_.neighbor_begin(c); j < grid_.neighbor_end(c); ++j) {
        const int n = grid_.neighbor(j);
        // The drop to the sea floor is no roughness of the land's.
        const double rise = std::max(stepped(n, stepped_known), sea_m_) - over;
        k.range = std::max(k.range, std::abs(rise));
        if (elevation_[n] > sea_m_) k.slope = k.slope + (grid_.center(n) - grid_.center(c)) * rise;
        look(n);
    }
    return k;
}

DrawnLand::Shores DrawnLand::shores(const Vec3 &d, const ChannelSample &water, BroadCursor *chart) const {
    Shores out;
    // The land's shape is read a little to one side, by slow noise: ranges and valleys then wind between the
    // cells instead of running along them.
    const Vec3 slow = shore_noise_at(d, radius_km_, cell_km_) * 0.8;
    const Vec3 aside{noise_.fbm(slow + Vec3{3.3, 7.1, 1.9}, 2), noise_.fbm(slow + Vec3{8.7, 2.2, 6.4}, 2),
                     noise_.fbm(slow + Vec3{5.1, 9.6, 4.2}, 2)};
    const double cell_rad = cell_km_ / radius_km_;
    const Vec3 at = normalize(d + aside * (0.7 * cell_rad));
    const CellBlend near = blend_cells(grid_, cell_rad, at, chart ? chart->cell : -1, false);
    if (chart) chart->cell = near.own;
    CellLand *const known = chart && chart->known ? chart->known : known_cells();
    SteppedCell *const stepped_known = chart && chart->stepped ? chart->stepped : known_stepped();
    double dry = 0.0, wet = 0.0, coast_most = 1e9;
    // How the blend changes with the place gives the slope that water runs down (d_*: by the place, a radian).
    const double per = 1.0 / (CellBlend::kReach * CellBlend::kReach * cell_rad * cell_rad);
    Vec3 d_dry{}, d_height{};
    for (int i = 0; i < near.n; ++i) {
        const int c = near.cells[i];
        const CellLand &cell = of_cell(c, known, stepped_known);
        const double z = cell.z, range = cell.range;
        const Vec3 &slope = cell.slope;
        out.sea_near = out.sea_near || cell.sea_near;
        out.land_near = out.land_near || cell.land_near;
        out.lake_near = out.lake_near || cell.lake_near;
        const double w = near.weights[i];
        if (!chart) {
            if (water_ && water_->kind[c] == LakeWater::kWater) {
                out.lake_share += w;
                out.fill_m += w * std::max(0.0, water_->level_m[c] - z);
            }
            out.rise_m += w * range;
        }
        if (z > sea_m_) {
            // Each cell leans as its neighbours stand, so that no slope is made of steps.
            const double lean = dot(slope, at - grid_.center(c)) / (3.0 * cell_rad * cell_rad);
            const double own = std::max(z + 0.85 * std::clamp(lean, -range, range), sea_m_ + 0.35 * (z - sea_m_));
            dry += w;
            out.dry_m += w * own;
            if (chart) continue;  // the shader derives slope from the chart's heights
            const Vec3 off = at - grid_.center(c);
            const Vec3 d_w = off * (-6.0 * per * w / std::max(1.0 - dot(off, off) * per, 1e-3));
            d_dry = d_dry + d_w;
            d_height = d_height + d_w * own + slope * (0.85 * w * (1.0 - smooth01(std::abs(lean) / std::max(range, 1.0))) / (3.0 * cell_rad * cell_rad));
        } else {
            wet += w;
            out.wet_m += w * z;
        }
    }
    out.dry_share = dry;
    if (dry > 0.0) {
        out.dry_m /= dry;
        if (!chart) {
            out.slope = (d_height - d_dry * out.dry_m) / (dry * radius_km_);
            out.slope = out.slope - d * dot(out.slope, d);
        }
    }
    if (wet > 0.0) out.wet_m /= wet;
    // High country comes down to the sea over a cell's width, not in one wall at the water's edge.
    constexpr double kLowCoast = 180.0;
    if (wet > 0.0 && dry > 0.0 && out.dry_m - sea_m_ > kLowCoast) {
        const double t = std::clamp((dry - 0.40) / 0.58, 0.0, 1.0), over = out.dry_m - sea_m_ - kLowCoast;
        const double stands = 0.12 + 0.88 * t * t * (3.0 - 2.0 * t);
        if (!chart) {
            const Vec3 d_dry_flat = d_dry - d * dot(d_dry, d);
            out.slope = out.slope * stands + d_dry_flat * (over * 0.88 * 6.0 * t * (1.0 - t) / 0.58 / radius_km_);
        }
        out.dry_m = sea_m_ + kLowCoast + over * stands;
        coast_most = out.dry_m - sea_m_;
    }
    if (!out.land_near) {
        out.coast.shore_km = coasts::kFarKm;
        return out;
    }
    if (out.sea_near || out.lake_near) {
        const CellBlend shore = shore_cells(grid_, noise_, radius_km_, cell_km_, d, near.own);
        if (out.sea_near) out.coast = coast_shore(elevation_, sea_m_, noise_, radius_km_, cell_km_, d, shore);
        out.coast.land_m = std::min<double>(out.coast.land_m, coast_most);
        if (out.lake_near) out.lake = lake_shore(*water_, noise_, d, shore);
    }
    // A river that carries more than the sea takes away builds its banks out into it.
    if (water.built_km > -1e6) {
        const Vec3 p = d * (radius_km_ / region::kDetailWavelengthKm);
        // (how wide it is here: as the arm at hand has it, which passes evenly from one arm's land to the next's)
        const double bank_km = std::max(water.bank_km, 0.0);
        const double wide_km = std::max(0.0, water.built_km + bank_km);
        const double silt = wide_km * (1.0 + 0.55 * noise_.fbm(p * 38.0 + Vec3{4.0, 4.0, 1.0}, 3));
        // (what thins out to nothing at its end leaves the channel itself open, through the bar of sand off its mouth)
        // and it ends before the farthest a river is looked for (RiverMaskMirror::kReachKm)
        const double out_km = wide_km - silt - water.built_km + 0.3 * (1.0 - smooth01(silt / 0.08)) * (1.0 - smooth01(bank_km / (0.04 + 0.6 * water.half_km))) + 9.0 * smooth01((bank_km - 3.4) / 2.2);
        if (out.coast.mixed || out.coast.shore_km > 0.0) out.coast.shore_km = std::min(out.coast.shore_km, out_km);
        if (out.lake.shore_km > lakes::kNoShoreKm) out.lake.shore_km = std::min(out.lake.shore_km, out_km);
        out.silt_km = silt;
        out.marsh = smooth01((0.6 * silt + 0.5 + water.built_km) / (silt + 0.5));
    }
    // Where both are in reach the sea comes first.
    if (out.lake.shore_km > 0.0 && out.coast.shore_km > -out.coast.inland_km)
        out.lake.shore_km = std::min(out.lake.shore_km, -out.coast.shore_km - 0.4);
    return out;
}

// The farthest a shore is measured beside ground that was shaped, km.
constexpr double kMostShoreKm = 200.0;
// How a shore slopes where it is only painted: about as a shelf goes down.
constexpr double kShelfMPerKm = 5.0;

// Ground that was shaped below a cell's size has a surface of its own, the cells' and the fine relief's
// together, and the sea stands wherever that lies below it. Round it, and where the shaping came to a few
// metres, the ground passes back to the land's own, whose shore is bent from the cells' line.
// What was shaped is read from a little to one side, so that no edge of it runs as straight as the stroke
// that made it: a few kilometres, less than any tool's own reach.
Vec3 DrawnLand::strayed(const Vec3 &d) const {
    if (!fine_ || fine_->reach_m(d) <= 0.0) return d;
    const Vec3 q = d * (radius_km_ / 46.0), r = d * (radius_km_ / 13.0);
    const Vec3 push = Vec3{noise_.fbm(q + Vec3{1.1, 5.2, 8.4}, 2), noise_.fbm(q + Vec3{6.3, 0.4, 2.9}, 2), noise_.fbm(q + Vec3{3.8, 9.7, 4.6}, 2)} * 13.0 +
                      Vec3{noise_.fbm(r + Vec3{2.1, 7.7, 0.3}, 4), noise_.fbm(r + Vec3{8.8, 1.5, 6.1}, 4), noise_.fbm(r + Vec3{4.9, 3.2, 9.4}, 4)} * 5.0;
    return normalize(d + push * (1.0 / radius_km_));
}

// What was shaped, as weather leaves it: a wall raised or cut taller than rock can stand comes down in a long
// slope, half worn back from its brink and half built out from its foot. Gentler shapes are kept as they were made.
bool DrawnLand::shaped_at(const Vec3 &aside, double &shaped, double &rough) const {
    if (!fine_ || !fine_->at(aside, shaped, rough)) return false;
    constexpr double kStandsMPerKm = 60.0;   // the steepest that stands
    constexpr double kFarKm = 21.0;
    const Vec3 east = normalize(std::abs(aside.z) < 0.9 ? Vec3{-aside.y, aside.x, 0.0} : Vec3{0.0, -aside.z, aside.y});
    const Vec3 north = cross(aside, east);
    // (the cells' own height changes slowly: four of its values about the place give the rest)
    const auto cells = [&](const Vec3 &side) { return globe_height_local(grid_, elevation_, normalize(aside + side * (kFarKm / radius_km_))); };
    const double here = globe_height_local(grid_, elevation_, aside);
    const double e = cells(east) - here, w = cells(east * -1.0) - here, n = cells(north) - here, s = cells(north * -1.0) - here;
    const double own = here + shaped;
    double low = own, high = own;
    constexpr double kRings[4] = {4.0, 8.5, 14.0, kFarKm};
    for (int ring = 0; ring < 4; ++ring) {
        const double far = kRings[ring], share = far / kFarKm;
        for (int k = 0; k < 10; ++k) {
            const double turn = (k + 0.5 * (ring & 1)) * 0.6283185, c = std::cos(turn), t = std::sin(turn);
            double m = 0.0, r = 1.0;
            fine_->at(normalize(aside + (east * c + north * t) * (far / radius_km_)), m, r);
            const double there = here + m + share * ((c > 0.0 ? c * e : -c * w) + (t > 0.0 ? t * n : -t * s));
            low = std::min(low, std::max(there, sea_m_ - 150.0) + kStandsMPerKm * far);
            high = std::max(high, there - kStandsMPerKm * far);
        }
    }
    // (no land goes under for it, and no sea floor sinks)
    const double least = own > sea_m_ ? sea_m_ + 0.6 * (own - sea_m_) : own;
    shaped += std::max(0.5 * (low + high), least) - own;
    return true;
}

// Near the sea's level the cells' flat triangles would show as teeth in the shore: there the ground is the mean
// of what lies round it.
double DrawnLand::shore_ease(const Vec3 &aside, double own) const {
    const double near_sea = 1.0 - smooth01((std::abs(own - sea_m_) - 40.0) / 160.0);
    if (near_sea <= 0.0) return 0.0;
    const Vec3 east = normalize(std::abs(aside.z) < 0.9 ? Vec3{-aside.y, aside.x, 0.0} : Vec3{0.0, -aside.z, aside.y});
    const Vec3 north = cross(aside, east);
    double sum = own;
    for (int k = 0; k < 8; ++k) {
        const double turn = k * 0.785398, far = (k & 1 ? 5.0 : 10.0) / radius_km_;
        const Vec3 at = normalize(aside + (east * std::cos(turn) + north * std::sin(turn)) * far);
        double m = 0.0, r = 1.0;
        fine_->at(at, m, r);
        sum += std::clamp(globe_height_local(grid_, elevation_, at) + m, own - 220.0, own + 220.0);
    }
    return 0.85 * near_sea * (sum / 9.0 - own);
}

DrawnLand::Ground DrawnLand::at(const Vec3 &d) const {
    const ChannelSample water = channel_ ? channel_(d) : ChannelSample{};
    const Shores shores = this->shores(d, water);
    double shaped = 0.0, rough = 1.0, smooth = 0.0;
    const Vec3 aside = strayed(d);
    const bool touched = shaped_at(aside, shaped, rough);
    Ground out = unshaped(d, water, shores, rough, smooth);
    bool open = out.height_m < sea_m_;
    const double share = touched ? smooth01(fine_->reach_m(aside) / 16.0) : 0.0;
    if (share > 0.0) {
        const Vec3 p = d * (radius_km_ / region::kDetailWavelengthKm);
        // (the cells are read where the stroke is: it was shaped on them, and only the two together are its form)
        double own = globe_height_local(grid_, elevation_, aside) + shaped;
        own += shore_ease(aside, own);
        // Flat ground close to the sea's level, as a delta is, would show the lattice it is stored on in its
        // shore: a little unevenness, a metre or two, gives it one of its own.
        // (and where the shaping came down steeply into the sea, coves and heads)
        const double ragged = 1.0 - smooth01(std::abs(own - sea_m_) / 240.0);
        if (ragged > 0.0) own += 85.0 * ragged * noise_.fbm(p * (region::kDetailWavelengthKm / 13.0) + Vec3{7.0, 1.0, 3.0}, 5);
        const double low = 1.0 - smooth01(std::abs(own - sea_m_) / 12.0);
        if (low > 0.0) own += 3.2 * low * noise_.fbm(p * (region::kDetailWavelengthKm / 7.0) + Vec3{2.0, 9.0, 5.0}, 5);
        // It rises from the water as a beach does, slowly at first.
        if (own > sea_m_ + 4.0) {
            const double over = own - sea_m_ - 4.0;
            own = sea_m_ + 4.0 + over * over / (over + 110.0);
        }
        double ground = own;
        if (own > sea_m_) {
            // The shaped ground's own slope, over the width the planet's chart sees.
            const Vec3 east = normalize(std::abs(d.z) < 0.9 ? Vec3{-d.y, d.x, 0.0} : Vec3{0.0, -d.z, d.y}), north = cross(d, east);
            const double a = 6.0 / radius_km_;
            auto lifted = [&](const Vec3 &side) {
                double m = 0.0, r = 1.0;
                fine_->at(normalize(aside + side * a), m, r);
                return m;
            };
            const Vec3 lean = shores.slope + (east * (lifted(east) - lifted(east * -1.0)) + north * (lifted(north) - lifted(north * -1.0))) / 12.0;
            ground = relief(p, own, shores, lean, rough, water);
        }
        const double beside = out.height_m + shaped;
        out.height_m = beside + (ground - beside) * share;
        smooth += shaped;
        smooth += (own - smooth) * share;
        const bool was_open = open;
        open = out.height_m < sea_m_;
        // How far off its waterline is, as if it sloped like a shelf: so painted (build_terrain_tile), it keeps
        // the height it has. Where the coast the cells have is not near, or is on the other side, only this counts.
        const double shelf_km = std::clamp((sea_m_ - own) / kShelfMPerKm, -kMostShoreKm, kMostShoreKm);
        const bool agree = open == (out.shore_km > 0.0) && std::abs(out.shore_km) < kMostShoreKm;
        out.shore_km = agree ? out.shore_km + (shelf_km - out.shore_km) * share : shelf_km;
        if (open != (out.shore_km > 0.0)) out.shore_km = (sea_m_ - out.height_m) / kShelfMPerKm;
        out.surface_m = std::max(out.height_m, sea_m_);
        if (was_open && !open) out.edge = static_cast<float>(-kDryShoreKm);
    }
    // Whatever the shores and the country do beside it, the floor of a river's channel is the river's own: it was
    // laid from its source to its mouth and never rises.
    const auto floored = [&]() {
        constexpr double kSideKm = 0.05;
        if (water.bank_km >= kSideKm) return;
        double bed = water.bed_m - sea_m_;
        if (water.fall_m > 0.0) {
            const Vec3 p = d * (radius_km_ / region::kDetailWavelengthKm);
            bed -= fallen_m(water, std::max(0.0, water.bank_km), noise_.fbm(p * 86.0, 3), noise_.fbm(p * 7.0, 4));  // (as relief has it)
        }
        const double floor = sea_m_ + std::max(0.05, bed - channel_cut_m(bed));
        out.height_m = floor + (out.height_m - floor) * smooth01(water.bank_km / kSideKm);
        out.surface_m = out.height_m;
    };
    if (open) return out;
    if (!shores.lake_near) {
        floored();
        return out;
    }
    if (shores.lake.shore_km <= 0.0) {
        // Round a lake the country stands at the water's height or above it, and only by degrees goes back to its
        // own hollows: no lake is held up on a pedestal.
        const double hollow = std::min(0.0, out.height_m - smooth), by_river = smooth01(water.bank_km / 1.5);
        const double near_it = smooth01(shores.lake_share / 0.30) * by_river;
        out.height_m += shores.fill_m * by_river - hollow * near_it;
        smooth += shores.fill_m * by_river;
        out.surface_m = std::max(out.height_m, sea_m_);
    }
    out.edge = lake_edge_value(shores.lake);
    if (out.edge == static_cast<float>(-kDryShoreKm)) {
        floored();
        return out;
    }
    out.height_m = lake_ground(shores.lake, out.height_m, smooth, water.bank_km);
    // A lake's bed can lie below the sea, but is not drawn there: the sea's own water would show in it.
    out.height_m = std::max(out.height_m, sea_m_ + 0.3);
    out.surface_m = shores.lake.shore_km > 0.0 ? std::max(out.height_m, shores.lake.level_m) : out.height_m;
    if (shores.lake.shore_km <= 0.0) floored();
    return out;
}

double DrawnLand::country_m(const Vec3 &d) const {
    const Shores near = shores(d, ChannelSample{});
    const double off = -near.coast.shore_km;
    double high = near.dry_share > 0.0 ? near.dry_m : sea_m_;
    if (off < near.coast.inland_km) {
        const double own = near.dry_share > 0.0 ? smooth01(2.0 * off / near.coast.inland_km - 1.0) * smooth01(near.dry_share / 0.2) : 0.0;
        high = sea_m_ + near.coast.land_m + (high - sea_m_ - near.coast.land_m) * own;
    }
    double shaped = 0.0, rough = 1.0;
    const Vec3 aside = strayed(d);
    if (shaped_at(aside, shaped, rough)) {
        const double own = globe_height_local(grid_, elevation_, aside) + shaped;
        high += shaped;
        high += (own + shore_ease(aside, own) - high) * smooth01(fine_->reach_m(aside) / 16.0);
    }
    if (near.lake_near && near.lake.shore_km > lakes::kNoShoreKm) {
        if (near.lake.shore_km > 0.0) return near.lake.level_m;
        high = lake_rim_m(near.lake.level_m, -near.lake.shore_km, high + near.fill_m);
    }
    return std::max(high, sea_m_);
}

// The ground as the cells alone have it, before any lake. `smooth` is its height without the relief.
DrawnLand::Ground DrawnLand::unshaped(const Vec3 &d, const ChannelSample &water, const Shores &shores, double rough,
                                      double &smooth) const {
    const double dry_share = shores.dry_share, dry_m = shores.dry_m * dry_share;
    const double base = dry_m + shores.wet_m * (1.0 - dry_share);
    CoastShore shore = shores.coast;
    const LakeShore &lake = shores.lake;
    smooth = base;
    const Vec3 p = d * (radius_km_ / region::kDetailWavelengthKm);
    Ground out;
    out.edge = static_cast<float>(-kDryShoreKm);
    // A river's silt: a shoal off its mouth, and its colour in the sea.
    auto silted = [&](double shore_km) {
        if (water.plume <= 0.0 || out.height_m >= sea_m_) return;
        out.edge = static_cast<float>(-kDryShoreKm * (1.0 + kMostSilt * water.plume * smooth01(shore_km / 0.03)));
        out.height_m = sea_m_ - (sea_m_ - out.height_m) / (1.0 + 0.9 * water.plume);
    };
    if (!shores.land_near) {
        out.height_m = base;
        silted(coasts::kFarKm);
        out.surface_m = std::max(base, sea_m_);
        return out;
    }
    const double off = -shore.shore_km;
    out.shore_km = shore.shore_km;
    if (off <= 0.0 && !shore.mixed) {
        out.height_m = std::min(dry_share < 1.0 ? (base - dry_m) / (1.0 - dry_share) : base, sea_m_ - 0.5);
        silted(coasts::kFarKm);
        out.surface_m = sea_m_;
    } else if (off <= 0.0) {
        // Out from the shelf the sea floor is the cells' own.
        const double wet = 1.0 - dry_share;
        const double own = wet > 0.0 ? smooth01((shore.shore_km - 6.0) / 6.0) * smooth01(wet / 0.2) : 0.0;
        if (own > 0.0) shore.depth_m += ((sea_m_ - (base - dry_m) / wet) - shore.depth_m) * own;
        out.height_m = sea_m_ + coast_profile_m(shore, cliff_height_m(shore, noise_, radius_km_, d), 0.0, water.bank_km, noise_, radius_km_, d);
        silted(shore.shore_km);
        out.surface_m = std::max(out.height_m, sea_m_);
        return out;
    } else {
        // Near the shore the land's height is that of the dry cells here; farther in it is its own.
        if (off < shore.inland_km) {
            const double own = dry_share > 0.0 ? smooth01(2.0 * off / shore.inland_km - 1.0) * smooth01(dry_share / 0.2) : 0.0;
            smooth = sea_m_ + shore.land_m;
            if (own > 0.0) smooth += (dry_m / dry_share - smooth) * own;
        } else if (dry_share > 0.0) {
            smooth = dry_m / dry_share;
        }
        double h = relief(p, smooth, shores, shores.slope, rough, water) - sea_m_;
        // Nothing dry lies as low as the sea, whatever hollows its relief has.
        // A river's channel does come down to it.
        const double bank = smooth01(water.bank_km / 0.15);
        const double least = 0.05 + bank * (0.55 + std::min(4.0, 0.03 * (smooth - sea_m_)));
        h = soft_max(h, least, 0.2 + 4.8 * bank);
        const double water_m = lake.shore_km > lakes::kNoShoreKm ? std::max(0.0, lake.level_m - sea_m_) : 0.0;
        double marsh = 0.0;
        if (shores.marsh > 0.0) {
            // The silt lies a little above the water that laid it down, all the way up to the head of the delta,
            // and laps gently onto higher country.
            const double stands = std::max(0.0, water.bed_m - sea_m_);
            const double level = std::max(water_m, stands - std::min(0.23 * stands, 12.0)) + 1.5 + 0.4 * noise_.fbm(p * 60.0, 2) + 0.4 * smooth01(water.bank_km / 0.1);
            const double over = std::max(0.0, h - level);
            marsh = shores.marsh * smooth01(shores.silt_km / (0.25 + 0.022 * over));
            h -= over * marsh;
        }
        if (off < shore.inland_km) {
            const double cliff = cliff_height_m(shore, noise_, radius_km_, d) * (1.0 - marsh);
            h = coast_profile_m(shore, cliff, h, water.bank_km, noise_, radius_km_, d);
        }
        out.height_m = sea_m_ + h;
        out.surface_m = out.height_m;
    }
    return out;
}

DrawnLand::Broad DrawnLand::broad(const Vec3 &dir, BroadCursor &cursor) const {
    const Vec3 d = normalize(dir);
    Broad out;
    const Shores shores = this->shores(d, ChannelSample{}, &cursor);
    if (shores.land_near) {
        out.shore_km = shores.coast.shore_km;
        out.lake_km = shores.lake.shore_km;
        out.pan = shores.lake.pan;
    }
    out.land_m = shores.dry_share > 0.0 ? shores.dry_m - sea_m_ : shores.coast.land_m;
    out.depth_m = shores.dry_share < 1.0 ? sea_m_ - shores.wet_m : shores.coast.depth_m;
    if (fine_) {
        double shaped = 0.0;
        const Vec3 aside = strayed(d);
        if (shaped_at(aside, shaped, out.rough)) {  // (as at() joins the two)
            const double share = smooth01(fine_->reach_m(aside) / 16.0);
            double own = globe_height_local(grid_, elevation_, aside) + shaped;
            own += shore_ease(aside, own) - sea_m_;
            out.land_m += shaped + (own - out.land_m - shaped) * share;
            out.depth_m += -shaped + (-own - out.depth_m + shaped) * share;
            out.shore_km = std::clamp(out.shore_km, -kMostShoreKm, kMostShoreKm);
            out.shore_km += (std::clamp(-own / kShelfMPerKm, -kMostShoreKm, kMostShoreKm) - out.shore_km) * share;
        }
    }
    return out;
}

double DrawnLand::standing_m(const Vec3 &dir) const {
    const Ground g = at(normalize(dir));
    return g.edge > 0.0f ? -5.0 : g.height_m - sea_m_;
}

bool DrawnLand::wet(const Vec3 &dir) const {
    const Vec3 d = normalize(dir);
    double shaped, rough;
    if (fine_ && fine_->at(strayed(d), shaped, rough)) {
        const Ground g = at(d);
        return g.height_m < sea_m_ || g.edge > 0.0f;
    }
    const Shores near = shores(d, channel_ ? channel_(d) : ChannelSample{});
    return near.coast.shore_km > 0.0 || near.lake.shore_km > 0.0;
}

TerrainTile build_terrain_tile(const HexGrid &grid, const std::vector<float> &elevation,
                               const std::vector<uint8_t> &known_mask, uint64_t seed,
                               double planet_radius_km, double sea_m, double exaggeration,
                               const TerrainTileKey &key, int side, const ChannelQuery &channel,
                               const LakeWater *water, const FineRelief *fine) {
    TerrainTile tile;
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
    const DrawnLand land(grid, elevation, seed, planet_radius_km, sea_m, channel, water, fine);
    const double step_km = du * 0.25 * kPi * planet_radius_km;
    constexpr double kCoarseShoreKm = 0.1;
    // Painted heights only place the waterline, by their ratio along an edge. Over the widest tiles' long edges
    // they stay low all the same: ground painted far above its cell's mean would be coloured as bare crag.
    constexpr double kMostPaintedM = 40.0;
    const double painted_m_per_km = std::min(kShelfMPerKm, kMostPaintedM / step_km);
    const bool valid_mask = known_mask.size() >= static_cast<size_t>(grid.cell_count());

    // Evaluate a 1-ring halo around the tile so border normals agree across adjacent tiles.
    const int hside = side + 2;
    std::vector<Vec3> halo_pos(static_cast<size_t>(hside) * static_cast<size_t>(hside));
    std::vector<float> halo_m(halo_pos.size()), halo_shore(halo_pos.size());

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
            cell_weights(grid, d, ids, w);
            double kn = 0.0;
            if (valid_mask)
                for (int k = 0; k < 3; ++k) kn += w[k] * (known_mask[ids[k]] / 255.0);
            const DrawnLand::Ground ground = land.at(d);
            const float hf = static_cast<float>(ground.height_m);
            const float edge = ground.edge;
            const double surf_h = ground.surface_m;
            halo_pos[static_cast<size_t>(hj) * static_cast<size_t>(hside) + static_cast<size_t>(hi)] =
                d * (1.0 + scale * surf_h);
            halo_m[static_cast<size_t>(hj) * static_cast<size_t>(hside) + static_cast<size_t>(hi)] = hf;
            halo_shore[static_cast<size_t>(hj) * static_cast<size_t>(hside) + static_cast<size_t>(hi)] = static_cast<float>(ground.shore_km);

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
            const bool open = tile.height_m[idx] < sea_m;
            float beside = tile.height_m[idx];
            bool by_shore = false;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const float near = halo_m[hcenter + dy * hside + dx];
                    beside = std::max(beside, near);
                    by_shore = by_shore || (near < sea_m) != open;
                }
            if (!by_shore) continue;
            if (step_km > kCoarseShoreKm) {
                // (every vertex beside the shore alike, or the two ends of an edge would disagree on where it is)
                const double off_km = std::abs(static_cast<double>(halo_shore[hcenter]));
                const double shore_km = off_km < kMostShoreKm ? off_km : step_km;
                // Seen from high up a tile's edges are longer than a shore is wide. On both sides of the shore
                // the painted height goes by the way to the waterline, so that it passes the sea's level there
                // and not near one end of the edge, which would draw the coast in steps. The ground stays as it is.
                if (!open && !tile.shore_km.empty() && tile.shore_km[idx] != static_cast<float>(-kDryShoreKm)) continue;
                if (tile.shore_km.empty()) {
                    tile.shore_km.assign(n, static_cast<float>(-kDryShoreKm));
                    tile.surface_m.resize(n);
                    for (size_t k = 0; k < n; ++k)
                        tile.surface_m[k] = static_cast<float>(std::max(static_cast<double>(tile.height_m[k]), sea_m));
                }
                const double rise_m = std::max(0.25, painted_m_per_km * shore_km);
                tile.height_m[idx] = static_cast<float>(open ? sea_m - rise_m : sea_m + rise_m);
            } else if (open && beside > sea_m + 5.0 && tile.height_m[idx] < sea_m - 0.25) {
                // Between a deep vertex and one high on a cliff the height passes the sea's level part way up
                // the drawn face, and the sea would be painted that far up it. Keep the bed at its foot shallow.
                tile.height_m[idx] = static_cast<float>(sea_m - 0.25);
            }
        }
    }

    // The globe gives way to whole tiles of the coarsest close-up level, so a finer piece of one is
    // always drawn, even where it is all open sea: without it the sea would have a hole.
    tile.has_known = any_known || key.level > region::kTileMaxLevel;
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
