#include "societas/grid/hex_grid.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include "societas/util/check.h"

namespace societas {

namespace {

// Spherical triangle area (Van Oosterom and Strackee) for unit vectors.
double spherical_triangle_area(const Vec3 &a, const Vec3 &b, const Vec3 &c) {
    const double num = std::fabs(dot(a, cross(b, c)));
    const double den = 1.0 + dot(a, b) + dot(b, c) + dot(c, a);
    return 2.0 * std::atan2(num, den);
}

void fnv_bytes(uint64_t &h, const void *data, size_t size) {
    const auto *p = static_cast<const unsigned char *>(data);
    for (size_t i = 0; i < size; ++i) {
        h ^= p[i];
        h *= 0x100000001B3ull;
    }
}

}  // namespace

HexGrid::HexGrid(int level) : level_(level), n_(1 << level) {
    SOCIETAS_CHECK(level >= 0 && level <= kMaxLevel, "HexGrid level out of range");
    build();
}

std::shared_ptr<const HexGrid> HexGrid::get(int level) {
    static std::mutex mutex;
    static std::map<int, std::shared_ptr<const HexGrid>> cache;
    std::lock_guard<std::mutex> lock(mutex);
    auto it = cache.find(level);
    if (it != cache.end()) return it->second;
    auto grid = std::make_shared<const HexGrid>(level);
    cache[level] = grid;
    return grid;
}

int HexGrid::face_point_index(int i, int j) const {
    return i * (n_ + 1) - i * (i - 1) / 2 + j;
}

void HexGrid::build() {
    const int n = n_;
    const int cell_total = cell_count_for_level(level_);

    // --- Icosahedron with vertices at the poles -------------------------
    std::array<Vec3, 12> ico;
    ico[0] = {0.0, 0.0, 1.0};
    ico[11] = {0.0, 0.0, -1.0};
    const double ring_z = 1.0 / std::sqrt(5.0);
    const double ring_r = 2.0 / std::sqrt(5.0);
    for (int k = 0; k < 5; ++k) {
        const double up = kTwoPi * k / 5.0;
        const double lo = up + kPi / 5.0;
        ico[1 + k] = {ring_r * std::cos(up), ring_r * std::sin(up), ring_z};
        ico[6 + k] = {ring_r * std::cos(lo), ring_r * std::sin(lo), -ring_z};
    }
    // Point with integer barycentric weights (wa, wb, wc) summing to n. Sine
    // weights make edges exact great-circle slerps and keep cell areas far
    // more even than normalized linear interpolation.
    const double edge_angle = angle_between(ico[0], ico[1]);
    auto subdivide = [&](const Vec3 &A, const Vec3 &B, const Vec3 &C, int wa, int wb, int wc) {
        const double sa = std::sin(edge_angle * wa / n);
        const double sb = std::sin(edge_angle * wb / n);
        const double sc = std::sin(edge_angle * wc / n);
        return normalize(A * sa + B * sb + C * sc);
    };
    std::vector<std::array<int, 3>> ico_faces;
    for (int k = 0; k < 5; ++k) {
        const int u0 = 1 + k, u1 = 1 + (k + 1) % 5;
        const int l0 = 6 + k, l1 = 6 + (k + 1) % 5;
        ico_faces.push_back({0, u0, u1});
        ico_faces.push_back({u0, l0, u1});
        ico_faces.push_back({u1, l0, l1});
        ico_faces.push_back({11, l1, l0});
    }
    // Orient every face counter-clockwise seen from outside.
    for (auto &f : ico_faces) {
        const Vec3 &a = ico[f[0]], &b = ico[f[1]], &c = ico[f[2]];
        if (dot(cross(b - a, c - a), a + b + c) < 0.0) std::swap(f[1], f[2]);
    }

    // --- Vertex ids -------------------------------------------------------
    // 0..11 icosahedron vertices, then n-1 points per edge, then the
    // interior points of each face.
    std::map<std::pair<int, int>, int> edge_index;
    for (const auto &f : ico_faces) {
        for (int e = 0; e < 3; ++e) {
            int u = f[e], v = f[(e + 1) % 3];
            if (u > v) std::swap(u, v);
            edge_index.emplace(std::make_pair(u, v), 0);
        }
    }
    {
        int idx = 0;
        for (auto &kv : edge_index) kv.second = idx++;  // sorted by (u, v): deterministic
    }
    const int edge_base = 12;
    const int interior_base = edge_base + 30 * (n - 1);
    const int interior_per_face = (n - 1) * (n - 2) / 2;

    centers_.assign(cell_total, Vec3{});
    std::vector<char> assigned(cell_total, 0);
    for (int v = 0; v < 12; ++v) {
        centers_[v] = ico[v];
        assigned[v] = 1;
    }

    const int points_per_face = (n + 1) * (n + 2) / 2;
    face_point_ids_.assign(static_cast<size_t>(points_per_face) * 20, -1);
    faces_.clear();

    for (int fi = 0; fi < 20; ++fi) {
        const auto &f = ico_faces[fi];
        const int va = f[0], vb = f[1], vc = f[2];
        const Vec3 &A = ico[va], &B = ico[vb], &C = ico[vc];
        Face face;
        face.v[0] = va; face.v[1] = vb; face.v[2] = vc;
        face.a = A; face.b = B; face.c = C;
        face.normal = cross(B - A, C - A);
        face.centroid = normalize(A + B + C);
        faces_.push_back(face);

        auto edge_point = [&](int from, int to, int t) {
            // Point t steps from `from` toward `to` on the shared edge.
            int u = from, v = to, k = t;
            if (u > v) { std::swap(u, v); k = n - t; }
            const int e = edge_index.at({u, v});
            const int id = edge_base + e * (n - 1) + (k - 1);
            if (!assigned[id]) {
                centers_[id] = subdivide(ico[u], ico[v], ico[v], n - k, k, 0);
                assigned[id] = 1;
            }
            return id;
        };

        int interior_counter = 0;
        for (int i = 0; i <= n; ++i) {
            for (int j = 0; j <= n - i; ++j) {
                int id;
                if (i == 0 && j == 0) id = va;
                else if (i == n) id = vb;
                else if (j == n) id = vc;
                else if (j == 0) id = edge_point(va, vb, i);
                else if (i == 0) id = edge_point(va, vc, j);
                else if (i + j == n) id = edge_point(vb, vc, j);
                else {
                    id = interior_base + fi * interior_per_face + interior_counter++;
                    centers_[id] = subdivide(A, B, C, n - i - j, i, j);
                    assigned[id] = 1;
                }
                face_point_ids_[static_cast<size_t>(fi) * points_per_face + face_point_index(i, j)] = id;
            }
        }
    }
    for (int v = 0; v < cell_total; ++v) {
        SOCIETAS_CHECK(assigned[v], "HexGrid: unassigned vertex");
    }

    // --- Triangles (each becomes one cell corner) ------------------------
    const int tri_total = 20 * n * n;
    std::vector<int> tris(static_cast<size_t>(tri_total) * 3);
    {
        int t = 0;
        for (int fi = 0; fi < 20; ++fi) {
            const int *ids = &face_point_ids_[static_cast<size_t>(fi) * points_per_face];
            for (int i = 0; i < n; ++i) {
                for (int j = 0; j < n - i; ++j) {
                    const int p00 = ids[face_point_index(i, j)];
                    const int p10 = ids[face_point_index(i + 1, j)];
                    const int p01 = ids[face_point_index(i, j + 1)];
                    tris[3 * t + 0] = p00; tris[3 * t + 1] = p10; tris[3 * t + 2] = p01;
                    ++t;
                    if (j < n - i - 1) {
                        const int p11 = ids[face_point_index(i + 1, j + 1)];
                        tris[3 * t + 0] = p10; tris[3 * t + 1] = p11; tris[3 * t + 2] = p01;
                        ++t;
                    }
                }
            }
        }
        SOCIETAS_CHECK(t == tri_total, "HexGrid: triangle count mismatch");
    }

    corners_.resize(tri_total);
    corner_cells_.resize(static_cast<size_t>(tri_total) * 3);
    for (int t = 0; t < tri_total; ++t) {
        const Vec3 &a = centers_[tris[3 * t]], &b = centers_[tris[3 * t + 1]], &c = centers_[tris[3 * t + 2]];
        corners_[t] = normalize(cross(b - a, c - a));  // circumcenter, outward for CCW triangles
        for (int k = 0; k < 3; ++k) corner_cells_[3 * t + k] = tris[3 * t + k];
    }

    // Incident triangles per vertex (compressed rows).
    std::vector<int> inc_off(cell_total + 1, 0);
    for (int t = 0; t < tri_total * 3; ++t) inc_off[tris[t] + 1]++;
    for (int v = 0; v < cell_total; ++v) inc_off[v + 1] += inc_off[v];
    std::vector<int> inc(inc_off.back());
    {
        std::vector<int> fill(inc_off.begin(), inc_off.end() - 1);
        for (int t = 0; t < tri_total; ++t)
            for (int k = 0; k < 3; ++k) inc[fill[tris[3 * t + k]]++] = t;
    }

    // --- Ordered neighbors and corners ----------------------------------
    offsets_.assign(cell_total + 1, 0);
    for (int v = 0; v < cell_total; ++v) offsets_[v + 1] = offsets_[v] + (inc_off[v + 1] - inc_off[v]);
    neighbors_.resize(offsets_.back());
    cell_corners_.resize(offsets_.back());
    for (int v = 0; v < cell_total; ++v) {
        const int count = inc_off[v + 1] - inc_off[v];
        SOCIETAS_CHECK(count == 5 || count == 6, "HexGrid: vertex valence not 5 or 6");
        int next_of[6][2];  // (p -> q) with triangle id
        int tri_of[6];
        for (int k = 0; k < count; ++k) {
            const int t = inc[inc_off[v] + k];
            int p, q;
            if (tris[3 * t] == v) { p = tris[3 * t + 1]; q = tris[3 * t + 2]; }
            else if (tris[3 * t + 1] == v) { p = tris[3 * t + 2]; q = tris[3 * t]; }
            else { p = tris[3 * t]; q = tris[3 * t + 1]; }
            next_of[k][0] = p; next_of[k][1] = q; tri_of[k] = t;
        }
        // Start the ring at the smallest neighbor id for a canonical order.
        int start = 0;
        for (int k = 1; k < count; ++k)
            if (next_of[k][0] < next_of[start][0]) start = k;
        int cur = start;
        for (int step = 0; step < count; ++step) {
            neighbors_[offsets_[v] + step] = next_of[cur][0];
            cell_corners_[offsets_[v] + step] = tri_of[cur];
            const int q = next_of[cur][1];
            int nxt = -1;
            for (int k = 0; k < count; ++k)
                if (next_of[k][0] == q) { nxt = k; break; }
            SOCIETAS_CHECK(nxt >= 0, "HexGrid: broken neighbor ring");
            cur = nxt;
        }
    }

    // --- Per-cell and per-neighbor geometry -----------------------------
    lat_.resize(cell_total);
    lon_.resize(cell_total);
    area_.resize(cell_total);
    const int entries = offsets_.back();
    ndist_.resize(entries);
    ndir_e_.resize(entries);
    ndir_n_.resize(entries);
    edge_len_.resize(entries);
    for (int v = 0; v < cell_total; ++v) {
        const Vec3 &c = centers_[v];
        lat_[v] = static_cast<float>(std::asin(std::max(-1.0, std::min(1.0, c.z))));
        lon_[v] = static_cast<float>(std::atan2(c.y, c.x));
        const Vec3 e = east(v), nn = north(v);
        const int b = offsets_[v], cnt = offsets_[v + 1] - b;
        double a = 0.0;
        for (int k = 0; k < cnt; ++k) {
            const Vec3 &k0 = corners_[cell_corners_[b + k]];
            const Vec3 &k1 = corners_[cell_corners_[b + (k + 1) % cnt]];
            a += spherical_triangle_area(c, k0, k1);
            const Vec3 &nb = centers_[neighbors_[b + k]];
            ndist_[b + k] = static_cast<float>(angle_between(c, nb));
            const Vec3 tangent = normalize(nb - c * dot(c, nb));
            ndir_e_[b + k] = static_cast<float>(dot(tangent, e));
            ndir_n_[b + k] = static_cast<float>(dot(tangent, nn));
            // Edge shared with neighbor k runs from corner k-1 to corner k.
            const Vec3 &prev = corners_[cell_corners_[b + (k + cnt - 1) % cnt]];
            edge_len_[b + k] = static_cast<float>(angle_between(prev, k0));
        }
        area_[v] = a;
    }
}

Vec3 HexGrid::east(int cell) const {
    const Vec3 &c = centers_[cell];
    const Vec3 e = cross(Vec3{0.0, 0.0, 1.0}, c);
    const double l = length(e);
    if (l < 1e-12) return Vec3{0.0, 1.0, 0.0};  // at a pole any tangent will do
    return e / l;
}

Vec3 HexGrid::north(int cell) const { return cross(centers_[cell], east(cell)); }

namespace {
// Greedy walk on the Delaunay triangulation from a canonical face seed.
int walk_canonical(const HexGrid &grid, const Vec3 &d, int cell) {
    double cur = dot(d, grid.center(cell));
    for (;;) {
        int next = cell;
        for (int k = grid.neighbor_begin(cell); k < grid.neighbor_end(cell); ++k) {
            const int n = grid.neighbor(k);
            const double dd = dot(d, grid.center(n));
            if (dd > cur) { cur = dd; next = n; }
        }
        if (next == cell) return cell;
        cell = next;
    }
}
}  // namespace

int HexGrid::cell_near(const Vec3 &direction, int previous) const {
    return cell_near_unit(normalize(direction), previous);
}

int HexGrid::cell_at(const Vec3 &direction) const {
    return cell_at_unit(normalize(direction));
}

int HexGrid::cell_at_unit(const Vec3 &d) const {
    // The face whose centroid is nearest contains the direction (regular icosahedron).
    int best = 0;
    double best_dot = -2.0;
    for (int f = 0; f < 20; ++f) {
        const double dd = dot(d, faces_[f].centroid);
        if (dd > best_dot) { best_dot = dd; best = f; }
    }
    const Face &face = faces_[best];
    // Ray-plane intersection gives an approximate (i, j) lattice position;
    // the greedy walk below corrects the small error from the sine weights.
    const Vec3 &N = face.normal;
    const double t = dot(face.a, N) / dot(d, N);
    const Vec3 p = d * t - face.a;
    const Vec3 ab = face.b - face.a, ac = face.c - face.a;
    const double nn = dot(N, N);
    double u = dot(cross(p, ac), N) / nn * n_;
    double v = dot(cross(ab, p), N) / nn * n_;
    int i = static_cast<int>(std::floor(u));
    int j = static_cast<int>(std::floor(v));
    i = std::max(0, std::min(n_, i));
    j = std::max(0, std::min(n_ - i, j));
    const int points_per_face = (n_ + 1) * (n_ + 2) / 2;
    return walk_canonical(*this, d, face_point_ids_[static_cast<size_t>(best) * points_per_face + face_point_index(i, j)]);
}

int HexGrid::cell_at_brute_force(const Vec3 &direction) const {
    const Vec3 d = normalize(direction);
    int best = 0;
    double best_dot = -2.0;
    for (int c = 0; c < cell_count(); ++c) {
        const double dd = dot(d, centers_[c]);
        if (dd > best_dot) { best_dot = dd; best = c; }
    }
    return best;
}

uint64_t HexGrid::fingerprint() const {
    uint64_t h = 0xCBF29CE484222325ull;
    fnv_bytes(h, centers_.data(), centers_.size() * sizeof(Vec3));
    fnv_bytes(h, offsets_.data(), offsets_.size() * sizeof(int));
    fnv_bytes(h, neighbors_.data(), neighbors_.size() * sizeof(int));
    fnv_bytes(h, area_.data(), area_.size() * sizeof(double));
    fnv_bytes(h, cell_corners_.data(), cell_corners_.size() * sizeof(int));
    return h;
}

}  // namespace societas
