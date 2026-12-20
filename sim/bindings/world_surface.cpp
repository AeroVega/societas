#include "sim_core.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

using namespace godot;
using namespace societas_bindings;
namespace core = societas;
using Key = core::TerrainTileKey;

namespace {
constexpr int kRoot = core::region::kTileMaxLevel;
constexpr int kFinest = 16;  // 153 m across on Earth, 3.8 m intervals on High

Key parent(const Key &k) { return {k.face, k.level - 1, k.tx >> 1, k.ty >> 1}; }

Key at(int face, int level, double u, double v) {
    const int n = 1 << level;
    auto index = [n](double x) { return std::clamp(int((x + 1.0) * (n / 2)), 0, n - 1); };
    return {face, level, index(u), index(v)};
}
}  // namespace

int SimCore::ActiveTerrainTiles::find(int face, double u, double v) const {
    const Key k = at(face, kRoot, u, v);
    const int root = slot_l6[(face * 64 + k.ty) * 64 + k.tx];
    if (root != -2) return root;
    for (int l = kRoot + 1; l <= kFinest; ++l) {
        auto it = leaves.find(at(face, l, u, v).pack());
        if (it != leaves.end()) return it->second;
    }
    return -1;
}

// Extend the planet's visible cut without allocating a world-sized fine grid.
// Traverse breadth first: sibling sets are atomic and no split can introduce
// a 4:1 edge, even when jobs on opposite sides of a cube face finish out of order.
// Request descendants ahead of publication so a fast descent can keep up.
Array SimCore::surface_cut(const PackedInt64Array &roots, const PackedInt64Array &resident,
                           const Vector3 &target, double distance) const {
    std::unordered_set<uint64_t> drawn, ready;
    std::vector<Key> queue;
    PackedInt64Array wanted, leaves;
    for (auto id : resident) ready.insert(id);
    for (auto id : roots) {
        const Key k = Key::unpack(id);
        if (k.face >= 6 || k.level < 3 || k.level > kRoot ||
            k.tx >= (1 << k.level) || k.ty >= (1 << k.level)) continue;
        if (drawn.insert(k.pack()).second && k.level == kRoot) queue.push_back(k);
    }
    const auto focus = core::normalize(to_core(target));
    for (size_t i = 0; i < queue.size(); ++i) {
        const Key k = queue[i];
        if (k.level >= kFinest) continue;
        const double span = core::kPi * 0.5 / (1 << k.level);
        if (distance > 2.4 * span || core::length(core::tile_center_dir(k) - focus) > 1.55 * span) continue;
        bool split = drawn.count(k.pack()) != 0;
        for (int j = 0; j < 4; ++j) {
            const Key child{k.face, k.level + 1, 2 * k.tx + j % 2, 2 * k.ty + j / 2};
            wanted.push_back(child.pack());
            queue.push_back(child);
            if (!ready.count(child.pack())) split = false;
        }
        for (int edge = 0; split && edge < 4; ++edge) {
            auto nb = core::tile_neighbor(k, edge);
            while (nb.level > core::region::kTileMinLevel) {
                nb = parent(nb);
                if (drawn.count(nb.pack())) { split = false; break; }
            }
        }
        if (!split) continue;
        drawn.erase(k.pack());
        for (size_t j = queue.size() - 4; j < queue.size(); ++j) drawn.insert(queue[j].pack());
    }
    for (auto id : drawn) leaves.push_back(id);
    return Array::make(leaves, wanted);
}

void SimCore::discard_terrain_tile(int64_t key) {
    std::lock_guard<std::mutex> lock(patch_mutex_);
    tile_heights_cache_.erase(key);  // active readers retain their own shared_ptr
}

// First intersection, including the near lip of a bank in front of another
// hit. Preserve the two parts of the camera position until we are tile-local.
Vector3 SimCore::surface_hit(const Vector3 &origin, const Vector3 &offset, const Vector3 &ray,
                             double exaggeration, double limit) const {
    std::shared_ptr<const ActiveTerrainTiles> tiles;
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        tiles = active_tiles_;
    }
    if (!tiles || !origin.is_finite() || !offset.is_finite() || !ray.is_finite()) return {};
    const auto eye = to_core(origin) + to_core(offset);
    const auto dir = core::normalize(to_core(ray));
    double best = limit;
    for (size_t i = 0; i < tiles->entries.size(); ++i) {
        const auto &tile = *tiles->entries[i];
        if (tile.vertices.is_empty() || tile.exaggeration != exaggeration) continue;
        const auto pos = eye - core::terrain_tile_anchor(tile.key);
        if (!tile.bounds.intersects_segment(to_godot(pos), to_godot(pos + dir * best))) continue;
        const auto indices = core::build_tile_indices(tile.side, tiles->stitches[i]);
        const Vector3 *v = tile.vertices.ptr();
        for (size_t j = 0; j < indices.size(); j += 3) {
            const auto a = to_core(v[indices[j]]);
            const auto e = to_core(v[indices[j + 1]]) - a;
            const auto f = to_core(v[indices[j + 2]]) - a;
            const auto p = cross(dir, f);
            const double det = dot(e, p);
            if (std::abs(det) < 1e-22) continue;
            const auto s = pos - a;
            const double u = dot(s, p) / det;
            if (u < 0 || u > 1) continue;
            const auto q = cross(s, e);
            const double w = dot(dir, q) / det;
            if (w < 0 || u + w > 1) continue;
            const double t = dot(f, q) / det;
            if (t > 0 && t < best) best = t;
        }
    }
    return best < limit ? to_godot(core::normalize(eye + dir * best)) : Vector3{};
}
