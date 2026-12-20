// A view-only refinement of one resident L6 tile. The river mask, grid and
// snapshot are read-only. No new terrain state in the world or its save.
#include "sim_core.h"

#include <algorithm>
#include <cmath>
#include <godot_cpp/classes/mesh.hpp>
#include "societas/util/noise.h"
#include "societas/util/rng.h"

using namespace godot;
using namespace societas_bindings;
using societas::Vec3;
namespace core = societas;

namespace {
double ramp(double a, double b, double value) {
    double t = std::clamp((value - a) / (b - a), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

uint64_t edge(int a, int b) {
    return (uint64_t(std::min(a, b)) << 32) | uint32_t(std::max(a, b));
}
} // namespace

struct SimCore::Valley {
    core::TerrainTileKey key;
    int side;
    double scale;
    // a,b span the hypotenuse, c is the opposite corner. Interior nodes
    // separate rays by the plane through c and the hypotenuse midpoint.
    struct Triangle {
        int a, b, c;
        int child = -1;
        Vec3 plane;
    };
    std::vector<Triangle> tree;
    std::vector<Vec3> positions;
    std::vector<double> us, vs;
};

bool SimCore::sample_valley(const Valley &p, const CachedTileHeights &tile, const Vec3 &ray,
                            double scale, double &height) {
    if (!(tile.key == p.key) || tile.side != p.side || scale != p.scale) return false;
    int face;
    double u, v;
    core::dir_to_cube_face(ray, face, u, v);
    const int i = int(std::upper_bound(p.us.begin(), p.us.end(), u) - p.us.begin()) - 1;
    const int j = int(std::upper_bound(p.vs.begin(), p.vs.end(), v) - p.vs.begin()) - 1;
    if (i < 1 || j < 1 || i >= p.side - 2 || j >= p.side - 2) return false;
    int root = 2 * ((j - 1) * (p.side - 3) + i - 1);
    const auto &first = p.tree[root];
    if (dot(cross(p.positions[first.a], p.positions[first.b]), ray) < 0) ++root;
    const Valley::Triangle *t = &p.tree[root];
    while (t->child >= 0) t = &p.tree[t->child + (dot(t->plane, ray) < 0)];
    const Vec3 &a = p.positions[t->a];
    height = (dot(t->plane, a) / dot(t->plane, ray) - 1.0) / scale;
    return true;
}

void SimCore::show_valley(bool enabled) {
    std::lock_guard<std::mutex> lock(patch_mutex_);
    show_valley_ = enabled && valley_;
}

Dictionary SimCore::prepare_valley(int cell, const Vector3 &site, double exaggeration) {
    const auto s = current_snapshot();
    if (!s || !s->grid || cell < 0 || cell >= s->grid->cell_count() ||
        !site.is_finite() || !site.is_normalized() || exaggeration != 12.0) return {};
    std::shared_ptr<const RiverMaskMirror> rivers;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rivers = river_mask_;
    }
    const Vec3 center = s->grid->center(cell);
    if (!rivers || rivers->clearance_dir(to_godot(center)) > 0) return {};
    int face;
    double u, v;
    core::dir_to_cube_face(center, face, u, v);
    core::TerrainTileKey key{face, 6, int((u + 1) * 32), int((v + 1) * 32)};
    std::shared_ptr<const CachedTileHeights> tile;
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        auto it = tile_heights_cache_.find(key.pack());
        if (it == tile_heights_cache_.end()) return {};
        tile = it->second;
    }
    const int side = tile->side, n = side - 1;
    const double radius = s->params.radius_km, scale = exaggeration / (1000 * radius);
    if (side < 9 || side > 65 || radius < 5000 || radius > 8000) return {};
    const double sea = s->params.ocean_level_m;
    auto live = [&](double x, double y) {
        return core::sample_terrain_tile_m(key, side, tile->height_m, x, y, sea, scale, 0);
    };
    const double datum = live(u, v);
    const Vec3 town = normalize(to_core(site));
    const double town_km = length(normalize(to_core(rivers->nearest_dir(site).middle)) - center) * radius;
    if (town_km < 1 || town_km > 4) return {};
    core::dir_to_cube_face(town, face, u, v);
    const double lot = live(u, v);
    auto p = std::make_shared<Valley>();
    p->key = key;
    p->side = side;
    p->scale = scale;
    double u0, u1, v0, v1;
    core::tile_uv_bounds(key, u0, u1, v0, v1);
    std::vector<Vec3> dirs;
    for (int i = 0; i <= n; ++i) {
        p->us.push_back(u0 + (u1 - u0) * i / n);
        p->vs.push_back(v0 + (v1 - v0) * i / n);
    }
    for (double y : p->vs)
        for (double x : p->us) dirs.push_back(core::cube_face_dir(face, x, y));

    // Keep the entire stitched perimeter live. Bisect the same edge on both
    // sides, independent of camera distance. Close any hanging edges before
    // publishing. The innermost samples are about two metres apart.
    for (int j = 1; j < n - 1; ++j) {
        for (int i = 1; i < n - 1; ++i) {
            int a = j * side + i, b = a + side + 1;
            p->tree.push_back({a, b, a + side});
            p->tree.push_back({b, a, a + 1});
        }
    }
    std::unordered_map<uint64_t, int> mids;
    bool changed;
    do {
        changed = false;
        for (size_t k = 0; k < p->tree.size(); ++k) {
            const auto t = p->tree[k];
            if (t.child >= 0) continue;
            const int a = t.a, b = t.b, c = t.c;
            const Vec3 mid = normalize(dirs[a] + dirs[b]);
            const double d = length(mid - center) * radius;
            const double span = length(dirs[a] - dirs[b]) * radius;
            bool needed = mids.count(edge(a, b)) || mids.count(edge(a, c)) || mids.count(edge(b, c));
            if (!needed && d < 10.0) {
                const double bank = std::abs(rivers->clearance_dir(to_godot(mid)));
                const double spacing = std::min(0.22, 0.003 + 0.008 * d + std::min(0.12, bank * 0.11));
                needed = span > spacing;
            }
            if (!needed) continue;
            if (a < side * side && b < side * side) {
                if ((a % side == b % side && (a % side == 1 || a % side == n - 1)) ||
                    (a / side == b / side && (a / side == 1 || a / side == n - 1))) continue;
            }
            if (dirs.size() > 350000) return {};
            auto [it, inserted] = mids.emplace(edge(a, b), int(dirs.size()));
            if (inserted) dirs.push_back(mid);
            const int m = it->second;
            p->tree[k].child = int(p->tree.size());
            p->tree[k].plane = cross(mid, dirs[c]);
            p->tree.push_back({c, a, m});
            p->tree.push_back({b, c, m});
            changed = true;
        }
    } while (changed);

    const Vec3 anchor = core::terrain_tile_anchor(key);
    const core::GradientNoise noise(core::hash64(s->config.seed ^ 0xDE7A11ull));
    const int count = int(dirs.size());
    PackedVector3Array vertices, normals;
    PackedFloat32Array data, weights;
    PackedVector2Array banks;
    banks.resize(count);
    PackedInt32Array indices;
    vertices.resize(count);
    normals.resize(count);
    data.resize(4 * count);
    weights.resize(4 * count);
    std::vector<Vec3> sums(count);
    auto *vert = vertices.ptrw();
    auto *custom = data.ptrw();
    auto *w = weights.ptrw();
    for (int i = 0; i < count; ++i) {
        const Vec3 dir = dirs[i];
        int ids[3];
        double bary[3];
        core::cell_weights(*s->grid, dir, ids, bary);
        for (int j = 0; j < 3; ++j) {
            custom[4*i+j] = float(ids[j]);
            w[4*i+j] = float(bary[j]);
        }
        double x, y;
        core::dir_to_cube_face(dir, face, x, y);
        double h = i < side * side ? tile->height_m[i] : live(x, y);
        const double d = length(dir - center) * radius;
        const double fade = 1 - ramp(5.6, 9.6, d);
        w[4*i+3] = float(fade);
        if (fade > 0) {
            const auto hit = rivers->nearest_dir(to_godot(dir));
            const Vec3 km = dir * radius;
            const double spur = noise.ridged(km / 3.4, 3);
            const double roll = noise.fbm(km / 0.9, 3);
            const double fold = noise.fbm(km / 2.9, 3);
            const double grit = noise.fbm(km / 0.052, 3);
            // Shoals leave irregular dry margins *inside* the saved mask.
            // The centreline and the full width under the bridge stay fixed.
            const double rough = ramp(0.075, 0.19, d);
            const double shoal = ramp(0.21, 0.79, noise.at(km / 0.21) + 0.4 + grit * 0.28);
            const double gap = hit.dist + rough * (0.021 * shoal);
            const double bank = std::max(0.0, gap);
            banks.set(i, Vector2(std::clamp(gap * 1000.0, -60.0, 500.0), grit));
            // Preserve the longitudinal fall of the saved channel. Soften it at
            // the crossing, then grade a short agricultural bench at Lihish.
            const Vec3 middle = normalize(to_core(hit.middle));
            const double station = length(middle - center) * radius;
            double floor = h;
            if (bank < 4.5) {
                core::dir_to_cube_face(middle, face, x, y);
                const double course = live(x, y);
                floor = datum + (course - datum) * ramp(0.18, 1.7, station);
                if ((course - datum) * (lot - datum) > 0) {
                    const double shelf = datum + (lot - 16 / exaggeration - datum) *
                        ramp(0.14, town_km - 0.12, station);
                    floor += (1 - ramp(town_km + 0.12, town_km + 1.2, station)) * (shelf - floor);
                }
                floor += ramp(0.5, 4.5, bank) * (h - floor);
            }
            // Distances along the surface are km, relief here is displayed m.
            const double lip = ramp(0.001 + rough * shoal * 0.009, 0.018 + rough * (0.012 * shoal + 0.009 * grit), bank);
            const double bench = ramp(0.04, 0.15, bank);
            const double upland = ramp(0.29 + 0.36 * fold, 3.5 + 1.3 * fold, bank);
            double rise = lip * (7 + rough * (5 * grit + 5 * roll)) + bench * (9 + 3 * roll);
            rise += upland * (230 + 420 * spur + 90 * roll + 260 * fold);
            double surface = floor + rise / exaggeration;
            surface += (1 - ramp(0.083, 0.15, length(town - dir) * radius)) * (lot - surface);
            h += fade * (surface - h);
        }
        custom[4*i+3] = float(h);
        vert[i] = to_godot(dir * (1 + scale * std::max(h, sea)) - anchor);
        p->positions.push_back(anchor + to_core(vert[i]));
    }
    std::vector<int32_t> faces;
    for (auto &t : p->tree) {
        if (t.child >= 0) continue;
        const Vec3 &a = p->positions[t.a];
        t.plane = cross(p->positions[t.b] - a, p->positions[t.c] - a);
        for (int i : {t.a, t.c, t.b}) {
            faces.push_back(i);
            sums[i] += t.plane;
        }
    }
    for (int i = 0; i < count; ++i) normals.set(i, to_godot(normalize(sums[i])));
    indices.resize(faces.size());
    std::copy(faces.begin(), faces.end(), indices.ptrw());
    Array arrays;
    arrays.resize(Mesh::ARRAY_MAX);
    arrays[Mesh::ARRAY_VERTEX] = vertices;
    arrays[Mesh::ARRAY_NORMAL] = normals;
    arrays[Mesh::ARRAY_TEX_UV] = banks;
    arrays[Mesh::ARRAY_CUSTOM0] = data;
    arrays[Mesh::ARRAY_CUSTOM1] = weights;
    arrays[Mesh::ARRAY_INDEX] = indices;
    Dictionary result;
    result["arrays"] = arrays;
    result["face"] = key.face;
    result["tx"] = key.tx;
    result["ty"] = key.ty;
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        valley_ = p;
    }
    return result;
}
