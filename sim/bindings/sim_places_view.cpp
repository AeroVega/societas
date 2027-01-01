#include "sim_core.h"
#include "settlement_sites.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <limits>
#include <unordered_map>
#include <unordered_set>

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/time.hpp>

#include "societas/sim/region.h"
#include "societas/sim/ruins.h"
#include "societas/sim/settlements.h"
#include "societas/sim/street_life.h"
#include "societas/util/parallel.h"

using namespace godot;
using namespace societas_bindings;
namespace core = societas;

namespace {

inline uint64_t corner_key_10k(const Vector3 &v) {
    const int64_t x = static_cast<int64_t>(std::round(static_cast<double>(v.x) * 10000.0));
    const int64_t y = static_cast<int64_t>(std::round(static_cast<double>(v.y) * 10000.0));
    const int64_t z = static_cast<int64_t>(std::round(static_cast<double>(v.z) * 10000.0));
    return static_cast<uint64_t>(x & 0x1FFFFF) | (static_cast<uint64_t>(y & 0x1FFFFF) << 21) |
           (static_cast<uint64_t>(z & 0x1FFFFF) << 42);
}

inline Vector3 offset_dir(const Vector3 &c, const Vector3 &north, const Vector3 &east, double x, double y,
                          double place_scale, double planet_km) {
    const double s = place_scale / planet_km;
    return (c + (east * static_cast<real_t>(x) + north * static_cast<real_t>(y)) * static_cast<real_t>(s))
        .normalized();
}

inline int pop_tier_of(double pop) {
    return pop >= 900.0 ? 3 : (pop >= 380.0 ? 2 : (pop >= 160.0 ? 1 : 0));
}

inline int residential_count_of(int level, double pop, int way) {
    const int tier = std::max(std::clamp(level, 0, 5), pop_tier_of(pop));
    const double p = std::max(pop, 950.0);
    const int extra = std::min(15, static_cast<int>(std::floor(std::log(p / 950.0) * 5.5)));
    static constexpr int kBase[6] = {1, 4, 7, 11, 15, 19};  // matches PlacesView.HOMES_BASE
    return std::max(1, kBase[tier] + extra - (way == 0 ? 1 : 0));
}

inline bool project_to_screen(const Vector3 &at, const Vector3 &eye, const Vector3 &forward, const Transform3D &to_camera,
                              const Projection &projection, const Vector2 &viewport_size, double near_plane,
                              Vector2 &out) {
    if (static_cast<double>(forward.dot(at - eye)) < near_plane) return false;
    if (at.normalized().dot((eye - at).normalized()) < -0.05f) return false;
    const Vector3 cp = to_camera.xform(at);
    const Vector4 v = projection.xform(Vector4(cp.x, cp.y, cp.z, 1.0f));
    if (v.w == 0.0f) return false;
    out = Vector2((v.x / v.w * 0.5f + 0.5f) * viewport_size.x, (-v.y / v.w * 0.5f + 0.5f) * viewport_size.y);
    return true;
}

inline float fposmod_f(float x, float y) {
    float r = std::fmod(x, y);
    if (r < 0.0f) r += y;
    return r;
}

void append_chaikin_border(const std::deque<Vector3> &pts, bool closed, std::vector<Vector3> &out) {
    out.clear();
    const size_t n = pts.size();
    if (n < 3) {
        out.assign(pts.begin(), pts.end());
        return;
    }
    if (closed) {
        const size_t m = n - 1;
        out.reserve(m * 2 + 1);
        for (size_t k = 0; k < m; ++k) {
            const Vector3 &a = pts[k];
            const Vector3 &b = pts[(k + 1) % m];
            out.push_back(a.lerp(b, 0.22f).normalized());
            out.push_back(a.lerp(b, 0.78f).normalized());
        }
        if (!out.empty()) out.push_back(out.front());
    } else {
        out.reserve(n * 2);
        out.push_back(pts.front());
        for (size_t k = 0; k + 1 < n; ++k) {
            const Vector3 &a = pts[k];
            const Vector3 &b = pts[k + 1];
            out.push_back(a.lerp(b, 0.22f).normalized());
            out.push_back(a.lerp(b, 0.78f).normalized());
        }
        out.push_back(pts.back());
    }
}

void append_uv_ribbon_no_uv2(const std::vector<Vector3> &pts, double width_km, double planet_km, const Color &col,
                             PackedVector3Array &verts, PackedColorArray &cols, PackedVector2Array &uvs) {
    const size_t n = pts.size();
    if (n < 2) return;
    const float half = static_cast<float>(width_km * 0.5 / planet_km);
    std::vector<Vector3> left_pts(n), right_pts(n);
    std::vector<float> arc(n);
    float dist = 0.0f;
    for (size_t k = 0; k < n; ++k) {
        const Vector3 &p = pts[k];
        if (k > 0) dist += pts[k - 1].distance_to(p) * 100.0f;
        arc[k] = dist;
        const Vector3 up = p.normalized();
        Vector3 tan_v;
        if (k > 0) tan_v += (p - pts[k - 1]).normalized();
        if (k + 1 < n) tan_v += (pts[k + 1] - p).normalized();
        if (tan_v.length_squared() < 1e-10f)
            tan_v = up.cross(std::fabs(up.y) < 0.9f ? Vector3(0, 1, 0) : Vector3(1, 0, 0));
        const Vector3 side = up.cross(tan_v).normalized() * half;
        left_pts[k] = p - side;
        right_pts[k] = p + side;
    }
    const int64_t base_v = verts.size();
    const int64_t add_v = static_cast<int64_t>((n - 1) * 6);
    verts.resize(base_v + add_v);
    cols.resize(base_v + add_v);
    uvs.resize(base_v + add_v);
    Vector3 *wv = verts.ptrw() + base_v;
    Color *wc = cols.ptrw() + base_v;
    Vector2 *wu = uvs.ptrw() + base_v;
    for (size_t k = 0; k + 1 < n; ++k) {
        const Vector3 &a0 = left_pts[k];
        const Vector3 &a1 = right_pts[k];
        const Vector3 &b0 = left_pts[k + 1];
        const Vector3 &b1 = right_pts[k + 1];
        const float ua = arc[k];
        const float ub = arc[k + 1];
        const size_t o = k * 6;
        wv[o + 0] = a0;
        wv[o + 1] = a1;
        wv[o + 2] = b0;
        wv[o + 3] = a1;
        wv[o + 4] = b1;
        wv[o + 5] = b0;
        wu[o + 0] = Vector2(ua, 0.0f);
        wu[o + 1] = Vector2(ua, 1.0f);
        wu[o + 2] = Vector2(ub, 0.0f);
        wu[o + 3] = Vector2(ua, 1.0f);
        wu[o + 4] = Vector2(ub, 1.0f);
        wu[o + 5] = Vector2(ub, 0.0f);
        for (size_t v = 0; v < 6; ++v) wc[o + v] = col;
    }
}

inline uint64_t quantize_dir_hash(const Vector3 &v) {
    const int64_t x = static_cast<int64_t>(std::llround(static_cast<double>(v.x) * 100000.0));
    const int64_t y = static_cast<int64_t>(std::llround(static_cast<double>(v.y) * 100000.0));
    const int64_t z = static_cast<int64_t>(std::llround(static_cast<double>(v.z) * 100000.0));
    uint64_t h = core::kFnvOffset;
    core::fnv1a(h, &x, sizeof(x));
    core::fnv1a(h, &y, sizeof(y));
    core::fnv1a(h, &z, sizeof(z));
    return h;
}

inline void append_footprint_dirs_xf(const float *m, const AABB &model, std::vector<core::Vec3> &out) {
    // Column vectors from 16-float column-major/row-major MultiMesh buffer (rows of basis + origin):
    // m[0..2], m[3] = origin.x; m[4..6], m[7] = origin.y; m[8..10], m[11] = origin.z
    auto xform = [&](real_t lx, real_t ly, real_t lz) -> Vector3 {
        return Vector3(m[0] * lx + m[1] * ly + m[2] * lz + m[3],
                       m[4] * lx + m[5] * ly + m[6] * lz + m[7],
                       m[8] * lx + m[9] * ly + m[10] * lz + m[11]);
    };
    const real_t xs[2] = {model.position.x, model.position.x + model.size.x};
    const real_t zs[2] = {model.position.z, model.position.z + model.size.z};
    const real_t y = model.position.y;
    for (int xi = 0; xi < 2; ++xi)
        for (int zi = 0; zi < 2; ++zi) out.push_back(core::normalize(to_core(xform(xs[xi], y, zs[zi]))));
    const Vector3 ctr = model.get_center();
    out.push_back(core::normalize(to_core(xform(ctr.x, 0.0f, ctr.z))));
}

inline Transform3D transform_from_buf(const float *m) {
    return Transform3D(Vector3(m[0], m[4], m[8]), Vector3(m[1], m[5], m[9]), Vector3(m[2], m[6], m[10]),
                       Vector3(m[3], m[7], m[11]));
}

}  // namespace

Dictionary SimCore::build_territory_meshes(const Vector3 &center, double radius_km, double exaggeration, bool detail,
                                           double lift, const String &cache_key, const PackedColorArray &palette,
                                           double outline_width_km) {
    Dictionary out;
    out["wash"] = Array();
    out["outline"] = Array();
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    const core::LandUse &lu = s.society.land;
    const size_t n = lu.cell.size();
    if (!s.has_planet || !s.grid || n == 0 || lu.people.size() != n || lu.other.size() != n || palette.is_empty())
        return out;

    const core::HexGrid &grid = *s.grid;
    const int cell_count = grid.cell_count();
    String key;
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        if (active_tiles_ && !active_tiles_->entries.empty()) {
            key = cache_key + vformat("|q:%llu", static_cast<unsigned long long>(active_tiles_->revision));
        } else {
            key = cache_key + String("|globe");
        }
    }

    // Each corner gets ONE sample shared by every adjacent triangle.
    // Pull nearby samples onto banks or toward the higher side of a divide.
    std::shared_ptr<const RiverMaskMirror> water;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        water = river_mask_;
    }
    auto contour = [&](const Vector3 &at) {
        if (water) {
            const auto hit = water->nearest_dir(at);
            if (hit.dist < 6.0f)
                return at.lerp(hit.middle, 0.85f * std::clamp(1 - hit.dist / 6.0f, 0.0f, 1.0f)).normalized();
        }
        const int c = grid.cell_at(to_core(at));
        Vector3 high = at;
        float rise = 0;
        for (int j = grid.neighbor_begin(c); j < grid.neighbor_end(c); ++j) {
            const int other = grid.neighbor(j);
            const Vector3 d = to_godot(grid.center(other));
            const float slope = (s.elevation[other] - s.elevation[c]) /
                                (1.0f + at.distance_squared_to(d) * 80000.0f);
            if (slope > rise) {
                rise = slope;
                high = d;
            }
        }
        return at.lerp(high, 0.09f * rise / (rise + 32)).normalized();
    };

    // 1. Wash fan mesh (using wash_mu_ cache)
    {
        std::lock_guard<std::mutex> wlock(wash_mu_);
        if (key != wash_key_) {
            wash_key_ = key;
            wash_at_.clear();
            wash_points_.clear();
        }
        std::vector<int32_t> missing;
        std::vector<core::Vec3> dirs;
        for (size_t i = 0; i < n; ++i) {
            const int32_t c = lu.cell[i];
            if (c < 0 || c >= cell_count || wash_at_.count(c)) continue;
            wash_at_[c] = -1;
            missing.push_back(c);
            dirs.push_back(core::normalize(grid.center(c)));
            const int b = grid.neighbor_begin(c), k = grid.neighbor_count(c);
            for (int j = 0; j < k; ++j) dirs.push_back(to_core(contour(to_godot(grid.corner(grid.cell_corner(b + j))))));
        }
        if (!dirs.empty()) {
            const std::vector<core::Vec3> placed =
                place_on_land_snap(s, center, radius_km, std::move(dirs), exaggeration, detail);
            size_t at = 0;
            for (const int32_t c : missing) {
                wash_at_[c] = static_cast<int32_t>(wash_points_.size());
                const size_t k = 1 + static_cast<size_t>(grid.neighbor_count(c));
                for (size_t j = 0; j < k && at < placed.size(); ++j) wash_points_.push_back(to_godot(placed[at++]));
            }
        }

        std::unordered_set<uint64_t> border;
        border.reserve(lu.edge_a.size() * 2);
        for (const core::Vec3 &v : lu.edge_a) border.insert(corner_key_10k(to_godot(v)));
        for (const core::Vec3 &v : lu.edge_b) border.insert(corner_key_10k(to_godot(v)));

        const int64_t colours = palette.size();
        auto colour_of = [&](int32_t id) { return palette[((id % colours) + colours) % colours]; };
        std::unordered_map<int, size_t> ownership;
        for (size_t i = 0; i < n; ++i) ownership[lu.cell[i]] = i;
        int64_t tris = 0;
        for (size_t i = 0; i < n; ++i) {
            const int32_t c = lu.cell[i];
            if (c >= 0 && c < cell_count) tris += grid.neighbor_count(c);
        }
        PackedVector3Array verts;
        PackedColorArray cols;
        PackedVector2Array uvs;
        PackedFloat32Array custom0;
        verts.resize(tris * 3);
        cols.resize(tris * 3);
        uvs.resize(tris * 3);
        custom0.resize(tris * 12);
        Vector3 *wv = verts.ptrw();
        Color *wc = cols.ptrw();
        Vector2 *wu = uvs.ptrw();
        float *w0 = custom0.ptrw();
        const real_t up = static_cast<real_t>(lift);
        auto raised = [&](const Vector3 &v) { return v + v.normalized() * up; };
        int64_t at = 0;
        bool on_border[16];
        for (size_t i = 0; i < n; ++i) {
            const int32_t c = lu.cell[i];
            if (c < 0 || c >= cell_count) continue;
            const auto found = wash_at_.find(c);
            if (found == wash_at_.end() || found->second < 0) continue;
            const Vector3 *pts = wash_points_.data() + found->second;
            const int b = grid.neighbor_begin(c), k = std::min(grid.neighbor_count(c), 16);
            bool any_border = false;
            for (int j = 0; j < k; ++j) {
                on_border[j] = border.count(corner_key_10k(to_godot(grid.corner(grid.cell_corner(b + j))))) > 0;
                any_border = any_border || on_border[j];
            }
            const Color c1 = colour_of(lu.people[i]);
            const bool contested = lu.other[i] >= 0;
            const Color c2 = contested ? colour_of(lu.other[i]) : c1;
            const Color tint(c1.r, c1.g, c1.b, 1.0f);
            const Vector3 mid = raised(pts[0]);
            const float centre_bw = any_border ? 0.25f : 0.0f;
            for (int j = 0; j < k; ++j) {
                const int jb = (j + 1) % k;
                wv[at] = mid;
                wv[at + 1] = raised(pts[1 + j]);
                wv[at + 2] = raised(pts[1 + jb]);
                wu[at] = Vector2(0.0f, centre_bw);
                wu[at + 1] = Vector2(1.0f, on_border[j] ? 1.0f : 0.0f);
                wu[at + 2] = Vector2(1.0f, on_border[jb] ? 1.0f : 0.0f);
                wc[at] = tint;
                w0[at*4] = c2.r;
                w0[at*4+1] = c2.g;
                w0[at*4+2] = c2.b;
                w0[at*4+3] = contested ? 1.0f : 0.0f;
                for (int v = 1; v <= 2; ++v) {
                    const int *around = grid.corner_cells(grid.cell_corner(b + (v == 1 ? j : jb)));
                    Color primary(0,0,0,0), secondary(0,0,0,0);
                    int count = 0, shared = 0;
                    for (int k = 0; k < 3; ++k) {
                        auto it = ownership.find(around[k]);
                        if (it == ownership.end()) continue;
                        const auto idx = it->second;
                        primary += colour_of(lu.people[idx]);
                        if (lu.other[idx] >= 0) {
                            secondary += colour_of(lu.other[idx]);
                            ++shared;
                        }
                        ++count;
                    }
                    primary = primary / float(std::max(count, 1));
                    primary.a = count == 3 ? 1.0f : 0.0f;
                    wc[at+v] = primary;
                    secondary = shared ? secondary / float(shared) : primary;
                    float *x = w0 + (at+v)*4;
                    x[0] = secondary.r;
                    x[1] = secondary.g;
                    x[2] = secondary.b;
                    x[3] = shared / 3.0f;
                }
                at += 3;
            }
        }
        if (at != tris * 3) {
            verts.resize(at);
            cols.resize(at);
            uvs.resize(at);
            custom0.resize(at * 4);
        }
        if (!verts.is_empty()) {
            Array wash;
            wash.resize(Mesh::ARRAY_MAX);
            wash[Mesh::ARRAY_VERTEX] = verts;
            wash[Mesh::ARRAY_COLOR] = cols;
            wash[Mesh::ARRAY_TEX_UV] = uvs;
            wash[Mesh::ARRAY_CUSTOM0] = custom0;
            out["wash"] = wash;
        }
    }

    // 2. Cartographic outline ribbon mesh (outside wash_mu_)
    const size_t ne = lu.edge_a.size();
    if (ne > 0 && lu.edge_b.size() == ne && lu.edge_inside.size() == ne && lu.edge_people.size() == ne) {
        struct BorderSeg {
            uint64_t ka, kb;
            Vector3 a, b;
        };
        std::unordered_map<int32_t, std::vector<BorderSeg>> by_people;
        constexpr float kInset = 0.12f;
        for (size_t i = 0; i < ne; ++i) {
            const Vector3 ea = to_godot(lu.edge_a[i]);
            const Vector3 eb = to_godot(lu.edge_b[i]);
            const Vector3 ein = to_godot(grid.center(lu.edge_inside[i]));
            // The shore already bounds the land. An averaged parallel
            // line offshore makes an invented, angular second coastline.
            const Vector3 outside = (ea + eb - ein).normalized();
            const int other = grid.cell_at(to_core(outside));
            if (s.elevation[other] <= s.params.ocean_level_m) continue;
            const int32_t pid = lu.edge_people[i];
            by_people[pid].push_back(BorderSeg{corner_key_10k(ea), corner_key_10k(eb), contour(ea).lerp(ein, kInset).normalized(),
                                               contour(eb).lerp(ein, kInset).normalized()});
        }
        struct ChainMeta {
            size_t begin;
            size_t count;
            int32_t people;
        };
        std::vector<core::Vec3> all_dirs;
        std::vector<ChainMeta> metas;
        std::vector<Vector3> softened;
        std::unordered_map<uint64_t, std::vector<size_t>> adj;
        for (const auto &kv : by_people) {
            const int32_t pid = kv.first;
            const std::vector<BorderSeg> &segs = kv.second;
            adj.clear();
            adj.reserve(segs.size() * 2);
            for (size_t i = 0; i < segs.size(); ++i) {
                adj[segs[i].ka].push_back(i);
                adj[segs[i].kb].push_back(i);
            }
            std::vector<uint8_t> used(segs.size(), 0);
            for (size_t i = 0; i < segs.size(); ++i) {
                if (used[i]) continue;
                used[i] = 1;
                std::deque<Vector3> pts;
                pts.push_back(segs[i].a);
                pts.push_back(segs[i].b);
                uint64_t start_k = segs[i].ka;
                uint64_t end_k = segs[i].kb;
                while (true) {
                    const auto ait = adj.find(end_k);
                    if (ait == adj.end()) break;
                    size_t next_idx = std::numeric_limits<size_t>::max();
                    for (size_t cand : ait->second) {
                        if (!used[cand]) {
                            next_idx = cand;
                            break;
                        }
                    }
                    if (next_idx == std::numeric_limits<size_t>::max()) break;
                    used[next_idx] = 1;
                    const BorderSeg &sn = segs[next_idx];
                    if (sn.ka == end_k) {
                        pts.push_back(sn.b);
                        end_k = sn.kb;
                    } else {
                        pts.push_back(sn.a);
                        end_k = sn.ka;
                    }
                }
                while (true) {
                    const auto ait = adj.find(start_k);
                    if (ait == adj.end()) break;
                    size_t prev_idx = std::numeric_limits<size_t>::max();
                    for (size_t cand : ait->second) {
                        if (!used[cand]) {
                            prev_idx = cand;
                            break;
                        }
                    }
                    if (prev_idx == std::numeric_limits<size_t>::max()) break;
                    used[prev_idx] = 1;
                    const BorderSeg &sp = segs[prev_idx];
                    if (sp.kb == start_k) {
                        pts.push_front(sp.a);
                        start_k = sp.ka;
                    } else {
                        pts.push_front(sp.b);
                        start_k = sp.kb;
                    }
                }
                const bool closed = (start_k == end_k) && pts.size() >= 4;
                // Relax the staircase over several spans before rounding
                // it, retaining endpoints where three territories meet.
                for (int pass = 0; pass < 2; ++pass) {
                    const auto old = pts;
                    const size_t end = pts.size() - 1;
                    for (size_t j = closed ? 0 : 1; j < end; ++j)
                        pts[j] = (old[j] * 2 + old[j ? j-1 : end-1] + old[j+1]).normalized();
                    if (closed) pts.back() = pts.front();
                }
                for (int pass = 0; pass < 3; ++pass) {
                    append_chaikin_border(pts, closed, softened);
                    if (pass < 2) pts.assign(softened.begin(), softened.end());
                }
                metas.push_back(ChainMeta{all_dirs.size(), softened.size(), pid});
                for (const Vector3 &pt : softened) all_dirs.push_back(core::normalize(to_core(pt)));
            }
        }
        if (!all_dirs.empty()) {
            const std::vector<core::Vec3> placed =
                place_on_land_snap(s, center, radius_km, std::move(all_dirs), exaggeration, detail);
            PackedVector3Array lverts;
            PackedColorArray lcols;
            PackedVector2Array luvs;
            const double planet_km = std::max(s.params.radius_km, 1.0);
            const int64_t colours = palette.size();
            const real_t line_lift = static_cast<real_t>(lift * 1.6);
            std::vector<Vector3> poly;
            for (const ChainMeta &cm : metas) {
                poly.resize(cm.count);
                for (size_t k = 0; k < cm.count && cm.begin + k < placed.size(); ++k) {
                    const Vector3 p = to_godot(placed[cm.begin + k]);
                    poly[k] = p + p.normalized() * line_lift;
                }
                const Color pc = palette[((cm.people % colours) + colours) % colours];
                const Color lc = lightened_color(pc, 0.22f);
                append_uv_ribbon_no_uv2(poly, outline_width_km, planet_km, Color(lc.r, lc.g, lc.b, 0.96f), lverts,
                                        lcols, luvs);
            }
            if (!lverts.is_empty()) {
                Array outline;
                outline.resize(Mesh::ARRAY_MAX);
                outline[Mesh::ARRAY_VERTEX] = lverts;
                outline[Mesh::ARRAY_COLOR] = lcols;
                outline[Mesh::ARRAY_TEX_UV] = luvs;
                out["outline"] = outline;
            }
        }
    }
    return out;
}

Ref<ImageTexture> SimCore::sync_settlements_full(const Ref<MultiMesh> &mm, const Ref<ImageTexture> &cluster_tex,
                                                 const Vector3 &known_center, double known_radius_km,
                                                 double exaggeration, bool close, const String &place_key,
                                                 int64_t look_serial, const PackedInt32Array &look_people_ids,
                                                 const PackedColorArray &wall_colours,
                                                 const PackedColorArray &roof_colours) {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    const auto &groups = s.society.groups;
    const size_t n = groups.size();

    if (!s.has_planet || !s.grid) {
        if (mm.is_valid() && mm->get_instance_count() != 0) mm->set_instance_count(0);
        return cluster_tex;
    }

    // 1. Update cluster_look texture if people or look serial changed.
    Ref<ImageTexture> out_tex = cluster_tex;
    {
        constexpr int W = 256;
        constexpr int kMinRows = 8;
        const int rows = std::max(kMinRows, 2 * static_cast<int>((n + W - 1) / W));
        uint64_t h = core::kFnvOffset;
        core::fnv1a(h, &look_serial, sizeof(look_serial));
        const uint64_t tid = cluster_tex.is_valid() ? static_cast<uint64_t>(cluster_tex->get_instance_id()) : 0u;
        core::fnv1a(h, &tid, sizeof(tid));
        core::fnv1a(h, &n, sizeof(n));
        for (const core::Group &g : groups) core::fnv1a(h, &g.people, sizeof(g.people));
        const bool need_grow = cluster_tex.is_null() || cluster_look_tex_.image.is_null() ||
                               cluster_look_rows_ < rows || cluster_tex->get_height() < rows ||
                               cluster_tex->get_width() != W;
        if (h != cluster_look_hash_ || need_grow) {
            cluster_look_hash_ = h;
            if (cluster_look_tex_.image.is_null() || cluster_look_rows_ < rows || cluster_look_tex_.width != W) {
                cluster_look_tex_.image = Image::create_empty(W, rows, false, Image::FORMAT_RGBA8);
                cluster_look_tex_.width = W;
                cluster_look_tex_.height = rows;
                cluster_look_tex_.format = Image::FORMAT_RGBA8;
                cluster_look_rows_ = rows;
            }
            const int64_t ln = std::min<int64_t>({look_people_ids.size(), wall_colours.size(), roof_colours.size()});
            std::unordered_map<int32_t, std::pair<Color, Color>> colour_map;
            colour_map.reserve(static_cast<size_t>(ln));
            const int32_t *lp = look_people_ids.ptr();
            const Color *wp = wall_colours.ptr();
            const Color *rp = roof_colours.ptr();
            for (int64_t i = 0; i < ln; ++i) colour_map[lp[i]] = {wp[i], rp[i]};

            uint8_t *dst = cluster_look_tex_.image->ptrw();
            std::memset(dst, 0, static_cast<size_t>(W) * cluster_look_rows_ * 4);
            for (size_t i = 0; i < n; ++i) {
                const auto it = colour_map.find(groups[i].people);
                if (it == colour_map.end()) continue;
                const int x = static_cast<int>(i % W);
                const int y = static_cast<int>(i / W) * 2;
                const Color &wc = it->second.first;
                const Color &rc = it->second.second;
                uint8_t *pw = dst + (static_cast<size_t>(y) * W + x) * 4;
                pw[0] = static_cast<uint8_t>(std::clamp(wc.r, 0.0f, 1.0f) * 255.0f);
                pw[1] = static_cast<uint8_t>(std::clamp(wc.g, 0.0f, 1.0f) * 255.0f);
                pw[2] = static_cast<uint8_t>(std::clamp(wc.b, 0.0f, 1.0f) * 255.0f);
                pw[3] = 255;
                uint8_t *pr = dst + (static_cast<size_t>(y + 1) * W + x) * 4;
                pr[0] = static_cast<uint8_t>(std::clamp(rc.r, 0.0f, 1.0f) * 255.0f);
                pr[1] = static_cast<uint8_t>(std::clamp(rc.g, 0.0f, 1.0f) * 255.0f);
                pr[2] = static_cast<uint8_t>(std::clamp(rc.b, 0.0f, 1.0f) * 255.0f);
                pr[3] = 255;
            }
            if (need_grow) {
                out_tex = ImageTexture::create_from_image(cluster_look_tex_.image);
            } else {
                out_tex->update(cluster_look_tex_.image);
            }
        }
    }

    // 2. Place group directions on land using persistent per-leaf settle_pos_cache_.
    // Including the settlement's own active tile leaf key in its cache key means tile
    // streaming only invalidates the handful of settlements under changed tiles, not all groups.
    std::shared_ptr<const ActiveTerrainTiles> active_tiles;
    if (close) {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        if (active_tiles_ && !active_tiles_->entries.empty()) active_tiles = active_tiles_;
    }
    const String base_key = vformat("%llu|%d|%llu|%lld|%d",
                                    static_cast<unsigned long long>(s.planet_serial), s.grid_generation,
                                    static_cast<unsigned long long>(s.terrain_serial),
                                    static_cast<long long>(std::llround(exaggeration * 10000.0)), close ? 1 : 0);
    // The caller's key names what else moves the ground: rivers, lakes and land tools.
    const String full_key = base_key + String("|") + place_key;
    auto leaf_key = [&](const Vector3 &d) -> uint64_t {
        if (!active_tiles) return 0ull;
        int face = 0;
        double u = 0.0, v = 0.0;
        core::dir_to_cube_face(core::normalize(to_core(d)), face, u, v);
        const int32_t eidx = active_tiles->find(face, u, v);
        if (eidx < 0) return 0ull;
        const auto &entry = active_tiles->entries[static_cast<size_t>(eidx)];
        const uint64_t stitch = static_cast<uint64_t>(active_tiles->stitches[static_cast<size_t>(eidx)] & 0xFu);
        const uint64_t ex_match = entry->exaggeration == exaggeration ? 1ull : 0ull;
        uint64_t lk = (entry->key.pack() << 6) | (ex_match << 5) | (stitch << 1) | 1ull;
        const uintptr_t ptr_id = reinterpret_cast<uintptr_t>(entry.get());
        core::fnv1a(lk, &ptr_id, sizeof(ptr_id));
        return lk;
    };

    const int cells = s.grid->cell_count();
    std::vector<Vector3> group_dirs(n);
    std::vector<uint64_t> cache_keys(n);
    std::vector<Vector3> pts(n);
    std::vector<size_t> missing_idx;
    std::vector<core::Vec3> missing_dirs;
    {
        std::lock_guard<std::mutex> slock(settle_mu_);
        if (full_key != settle_pos_key_ || settle_pos_cache_.size() > 32768) {
            settle_pos_key_ = full_key;
            settle_pos_base_ = base_key;
            settle_pos_cache_.clear();
        }
        for (size_t i = 0; i < n; ++i) {
            const core::Group &g = groups[i];
            Vector3 d;
            if (auto ov = village_site_overrides_.find(g.id); ov != village_site_overrides_.end())
                d = ov->second;
            else
                d = default_village_dir(*s.grid, g, cells);
            group_dirs[i] = d;
            uint64_t gk = core::kFnvOffset;
            core::fnv1a(gk, &g.id, sizeof(g.id));
            core::fnv1a(gk, &g.cell, sizeof(g.cell));
            const uint8_t af = g.above_flood() ? 1 : 0;
            core::fnv1a(gk, &af, 1);
            const uint64_t dh = quantize_dir_hash(d);
            core::fnv1a(gk, &dh, sizeof(dh));
            const uint64_t lk = leaf_key(d);
            core::fnv1a(gk, &lk, sizeof(lk));
            cache_keys[i] = gk;
            auto cit = settle_pos_cache_.find(gk);
            if (cit != settle_pos_cache_.end()) {
                pts[i] = cit->second;
            } else {
                missing_idx.push_back(i);
                missing_dirs.push_back(core::normalize(to_core(d)));
            }
        }
    }

    if (!missing_dirs.empty()) {
        const std::vector<core::Vec3> placed =
            place_on_land_snap(s, known_center, known_radius_km, std::move(missing_dirs), exaggeration, close);
        std::lock_guard<std::mutex> slock(settle_mu_);
        const bool keep = full_key == settle_pos_key_;
        for (size_t m = 0; m < missing_idx.size() && m < placed.size(); ++m) {
            const size_t gi = missing_idx[m];
            const Vector3 pv = to_godot(placed[m]);
            pts[gi] = pv;
            if (keep) settle_pos_cache_[cache_keys[gi]] = pv;
        }
    }

    {
        std::lock_guard<std::mutex> slock(settle_mu_);
        placed_settlements_.resize(n);
        for (size_t i = 0; i < n; ++i) {
            placed_settlements_[i] = PlacedSettlement{groups[i].id, groups[i].cell, group_dirs[i], pts[i]};
        }
    }

    fill_settlement_buffer(s, pts, exaggeration, close, mm);
    return out_tex;
}

constexpr double kFieldsPerPersonKm2 = 0.016;  // fields and their fallow
constexpr double kFieldsFill = 0.6;            // of the ground round a place, the share it works

// How far from a place of this many people its fields reach, km.
double field_reach_km(double people) { return std::sqrt(kFieldsPerPersonKm2 * std::max(people, 20.0) / (kFieldsFill * Math_PI)); }

// A step up to 8% above `n`: the drawn ground of a growing place moves a few times a generation.
int stepped(int n) { return static_cast<int>(std::ceil(std::pow(1.08, std::ceil(std::log(std::max(n, 1)) / std::log(1.08))) - 1e-6)); }

// Sparse RGBA32F table shared by both terrain passes. The first N floats
// point to the first texel of a district's record, or zero for untouched
// land. The shaders fetch actual fields, pasture and crop from texture G.
// prepare_farm_layout() builds the CPU image off the main thread; commit_farm_layout()
// uploads it on the main thread.
// `ease`: time runs, and fields reach their new bounds little by little. A reach is stored with the one it
// comes from (packed_reach), and the shaders go from the one to the other by fields_shown(): the image,
// some megabytes of it, is sent again only when a place changes.
namespace {
// Two reaches in one float, exactly: 12 bits each, in tens of metres (farm_layout.gdshaderinc, farm_reach).
float packed_reach(float from_km, float to_km) {
    const auto units = [](float km) { return km <= 0.0f ? 0.0f : std::clamp(std::round(km * 100.0f), 1.0f, 4095.0f); };
    return units(from_km) * 4096.0f + units(to_km);
}
}  // namespace

double SimCore::fields_shown() const {
    constexpr double kSpreadS = 1.6;  // two thirds of the way there in this time
    const double since_s = 0.001 * static_cast<double>(Time::get_singleton()->get_ticks_msec() - reach_since_ms_);
    const double shown = 1.0 - std::exp(-since_s / kSpreadS);
    return shown > 0.996 ? 1.0 : shown;
}

bool SimCore::prepare_farm_layout(bool ease) {
    std::lock_guard<std::mutex> flock(farm_mu_);
    const auto snap = current_snapshot();
    const auto &s = *snap;
    if (!s.grid) return false;
    const auto &grid = *s.grid;
    const int cells = grid.cell_count();
    const float radius = static_cast<float>(s.params.radius_km);
    std::shared_ptr<const RiverMaskMirror> water;
    std::shared_ptr<const ClearanceMirror> solids;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        water = river_mask_;
        solids = solid_clearance_;
    }
    struct Plot {
        int cell, flags, people;
        Vector3 site;
        float fields = 0.0f;           // how far its fields reach round the site, km (0: all over the district)
        int group = -1, homes = 0;     // the main place's
        uint64_t ground = 0;
        std::vector<Vector4> outlying;  // the other places: direction, how far their fields reach
        std::vector<Vector4> built;     // the built-up ground no field is laid on: direction, radius in km
        const BuiltGround *town = nullptr;  // the main place's part of it
    };
    std::vector<Plot> plots;
    uint64_t key = core::kFnvOffset;
    auto hash = [&](auto value) { core::fnv1a(key, &value, sizeof(value)); };
    hash(cells);
    hash(radius);
    hash(s.config.seed);
    // Bearings must survive re-tessellation, camera changes and a reload
    // before the first road mesh arrives. Use the same route endpoints.
    if (farm_roads_cells_ != cells || farm_roads_routes_key_ != s.routes_key) {
        farm_roads_cache_.clear();
        for (const auto &route : s.society.routes) {
            if (!route.open) continue;
            for (size_t j = 0; j < route.modes.size() && j + 1 < route.path.size(); ++j) {
                if (route.modes[j] != core::TravelMode::Land) continue;
                const int a = route.path[j], b = route.path[j + 1];
                if (a < 0 || a >= cells || b < 0 || b >= cells) continue;
                farm_roads_cache_.emplace(a, b);
                farm_roads_cache_.emplace(b, a);
            }
        }
        farm_roads_routes_key_ = s.routes_key;
        farm_roads_cells_ = cells;
    }
    const std::unordered_map<int, int> &roads = farm_roads_cache_;
    {
        std::lock_guard<std::mutex> lock(settle_mu_);
        for (size_t i = 0; i < s.society.groups.size(); ++i) {
            const auto &g = s.society.groups[i];
            const auto it = village_site_overrides_.find(g.id);
            if (it == village_site_overrides_.end() || g.cell < 0 || g.cell >= cells) continue;
            Plot at{g.cell, 0, g.people, it->second};
            at.group = g.id;
            if (g.survival.mobile()) {
                at.built.emplace_back(at.site.x, at.site.y, at.site.z, 0.07f);  // the open ground of a camp
                // Farmers still on the move break ground round their camp, as the village it becomes will. Only herds
                // roam a whole district.
                if (g.way == core::Way::Farming)
                    at.fields = static_cast<float>(field_reach_km(stepped(static_cast<int>(core::main_place_people(g.population)))));
            } else {
                const double here = core::main_place_people(g.population);
                at.homes = stepped(core::home_plots(here));
                at.fields = static_cast<float>(field_reach_km(stepped(static_cast<int>(here))));
                if (const auto o = outlying_sites_.find(g.id); o != outlying_sites_.end()) {
                    const int n = std::min(core::outlying_places(g.population), static_cast<int>(o->second.size()));
                    for (int k = 0; k < n; ++k) {
                        const double people = stepped(static_cast<int>(core::outlying_people(g.population, n, k)));
                        const Vector3 &d = o->second[static_cast<size_t>(k)];
                        at.outlying.emplace_back(d.x, d.y, d.z, static_cast<float>(field_reach_km(people)));
                        at.built.emplace_back(d.x, d.y, d.z, static_cast<float>(0.030 + 0.0105 * std::sqrt(core::home_plots(people))));
                    }
                }
            }
            int &flags = at.flags;
            if (g.culture.use[core::culture::kCanals] >= core::culture::kShown) flags |= 1;
            if (g.culture.use[core::culture::kPlough] >= core::culture::kShown) flags |= 2;
            if (g.culture.use[core::culture::kTerraces] >= core::culture::kShown) flags |= 4;  // the shader terraces only slopes
            // Living Resources: the crop the fields grow (living::kind + 1, plants only), bits 3 to 5.
            if (g.way == core::Way::Farming && g.crop >= 0 && g.crop < core::living::kFirstAnimal) flags |= (g.crop + 1) << 3;
            hash(g.cell);
            hash(roads.count(g.cell) ? roads.at(g.cell) : -1);
            hash(flags);
            hash(g.people);
            hash(it->second);
            at.ground = site_keys_[g.id];
            hash(at.ground);
            hash(at.homes);
            hash(at.fields);
            for (const Vector4 &o : at.outlying) hash(o);
            const int own = flags;
            plots.push_back(std::move(at));
            for (int c : g.extent) {
                if (c < 0 || c >= cells) continue;
                hash(c);
                hash(roads.count(c) ? roads.at(c) : -1);
                plots.push_back({c, own, g.people, to_godot(grid.center(c))});
            }
        }
    }

    // The streets and plots each main place covers, where it has been laid out: the places within sight of
    // the camera are, before they are drawn (PlacesView). The others are a round of about their size.
    const auto piece = [&](const Vector4 &d) {
        const Vector3 half = Vector3(1, 1, 1) * (0.92f * d.w / radius);
        return AABB(Vector3(d.x, d.y, d.z) - half, half * 2.0f);
    };
    bool rebuilt = false;
    for (Plot &p : plots) {
        if (p.homes <= 0) continue;
        uint64_t own = p.ground;
        core::fnv1a(own, &p.site, sizeof(p.site));
        core::fnv1a(own, &p.homes, sizeof(p.homes));
        BuiltGround &b = built_ground_[p.cell];
        p.town = &b;
        if (b.key == own && b.laid_out) continue;
        const auto plan = place_plans_.peek(s, p.cell, -1, p.site, p.ground, p.homes);
        if (b.key == own && !plan) continue;
        b.key = own;
        b.laid_out = plan != nullptr;
        b.discs.clear();
        b.gap_km.clear();
        b.side = 0;
        if (plan) {
            Vector3 up, north, east;
            frame_at(p.site, up, north, east);
            const std::vector<Vector3> covered = footprint(*plan, p.homes);
            for (const Vector3 &d : covered) {
                const Vector3 at = offset_dir(p.site, north, east, d.x, d.y, 0.001, radius);
                b.discs.emplace_back(at.x, at.y, at.z, 0.001f * d.z);
            }
            b.gap_km = built_gaps(covered, b.side, b.step_km);
        } else {
            b.discs.emplace_back(p.site.x, p.site.y, p.site.z, static_cast<float>(0.030 + 0.0105 * std::sqrt(p.homes)));
        }
        auto pieces = std::make_shared<std::vector<AABB>>();
        for (const Vector4 &d : b.discs) pieces->push_back(piece(d));
        b.pieces = std::move(pieces);
        rebuilt = true;
    }
    if (rebuilt || town_ground_key_ != key) {
        auto ground = std::make_shared<TownGround>();  // no wild tree stands here, and a click here is the place's
        ground->boxes.reset(static_cast<int64_t>(key), 2.0 / radius);
        for (const Plot &p : plots) {
            if (!p.built.empty()) {
                auto built_boxes = std::make_shared<std::vector<AABB>>();
                built_boxes->reserve(p.built.size());
                for (const Vector4 &d : p.built) built_boxes->push_back(piece(d));
                ground->add(p.group, std::move(built_boxes));
            }
            if (p.town) ground->add(p.group, p.town->pieces);
        }
        town_ground_key_ = key;
        std::lock_guard<std::mutex> lock(spatial_mu_);
        town_ground_ = std::move(ground);
        ++town_ground_serial_;
    }
    hash(solids ? solids->serial : 0);
    if (!rebuilt && farm_layout_.is_valid() && farm_key_ == key) {
        pending_farm_img_.unref();  // prepared for a state since left, and never committed
        return false;
    }
    if (!rebuilt && pending_farm_img_.is_valid() && pending_farm_key_ == key) return true;
    {
        constexpr float kFirstFields = 0.35f;  // a new place breaks its first ground close round its homes
        const float shown = static_cast<float>(fields_shown());
        pending_reach_.clear();
        bool moving = false;
        auto reach = [&](int group, size_t place, float &km) {
            const uint64_t id = (static_cast<uint64_t>(static_cast<uint32_t>(group)) << 32) | place;
            float from = km;
            if (ease && !reach_.empty()) {
                const auto it = reach_.find(id);
                from = it == reach_.end() ? kFirstFields * km : it->second.from + (it->second.to - it->second.from) * shown;
                if (std::fabs(km - from) < 0.02f) from = km;
            }
            pending_reach_[id] = {from, km};
            moving = moving || from != km;
            km = packed_reach(from, km);
        };
        for (Plot &p : plots) {
            if (p.group < 0 || p.fields <= 0.0f) continue;
            reach(p.group, 0, p.fields);
            for (size_t k = 0; k < p.outlying.size(); ++k) reach(p.group, k + 1, p.outlying[k].w);
        }
        pending_moving_ = moving;
    }

    // Include secondary sites (quays, ruins, outlying stores). Merge
    // neighbouring reservations so the fragment loop stays local.
    std::unordered_map<int, const Plot *> by_cell;
    std::unordered_map<int, std::vector<Vector4>> reserves;
    for (Plot &p : plots) {
        by_cell[p.cell] = &p;
        auto &list = reserves[p.cell];
        list = std::move(p.built);
        if (p.town && p.town->side == 0) list.insert(list.end(), p.town->discs.begin(), p.town->discs.end());
    }
    if (solids) {
        if (farm_solid_serial_ != solids->serial || farm_solid_cells_n_ != cells ||
            farm_solid_cells_.size() != solids->entries.size()) {
            farm_solid_cells_.resize(solids->entries.size());
            core::parallel_for(
                static_cast<int>(solids->entries.size()), core::parallel_threads(),
                [&](int begin, int end) {
                    for (int si = begin; si < end; ++si) {
                        const Vector3 at = solids->entries[static_cast<size_t>(si)].box.get_center().normalized();
                        farm_solid_cells_[static_cast<size_t>(si)] = grid.cell_at(to_core(at));
                    }
                },
                512);
            farm_solid_serial_ = solids->serial;
            farm_solid_cells_n_ = cells;
        }
        for (size_t si = 0; si < solids->entries.size(); ++si) {
            const int cell = farm_solid_cells_[si];
            auto it = by_cell.find(cell);
            if (it == by_cell.end()) continue;
            const auto &entry = solids->entries[si];
            const Vector3 at = entry.box.get_center().normalized();
            const float r = 0.007f + entry.box.size.length() * radius * 0.70f;
            auto &list = reserves[cell];
            const BuiltGround *town = it->second->town;
            bool covered = town && town->side > 0 && std::any_of(town->discs.begin(), town->discs.end(), [&](const Vector4 &disk) {
                return at.distance_to(Vector3(disk.x, disk.y, disk.z)) * radius + 0.6f * r < disk.w;
            });
            if (covered) continue;
            for (auto &disk : list) {
                const float d = at.distance_to(Vector3(disk.x, disk.y, disk.z)) * radius;
                if (d + 0.6f * r < disk.w) {
                    covered = true;
                    break;
                }
                if (d > 0.040f) continue;
                disk.w = std::max(disk.w, d + r);
                covered = true;
                break;
            }
            if (!covered) list.emplace_back(at.x, at.y, at.z, r);
        }
    }
    // Cache per-(cell, site) static plot geometry (center, neighbor reach, river bank normal)
    // across solids->serial and growth rebuilds; fill misses in parallel.
    uint64_t geo_key = core::kFnvOffset;
    core::fnv1a(geo_key, &s.planet_serial, sizeof(s.planet_serial));
    core::fnv1a(geo_key, &s.grid_generation, sizeof(s.grid_generation));
    core::fnv1a(geo_key, &radius, sizeof(radius));
    const int64_t wser = water ? water->serial : -1;
    core::fnv1a(geo_key, &wser, sizeof(wser));
    if (farm_geo_key_ != geo_key) {
        farm_geo_cache_.clear();
        farm_geo_key_ = geo_key;
    }
    std::vector<uint64_t> plot_gkeys(plots.size());
    std::vector<size_t> geo_misses;
    for (size_t pi = 0; pi < plots.size(); ++pi) {
        uint64_t gk = core::kFnvOffset;
        core::fnv1a(gk, &plots[pi].cell, sizeof(plots[pi].cell));
        const uint64_t sh = quantize_dir_hash(plots[pi].site);
        core::fnv1a(gk, &sh, sizeof(sh));
        plot_gkeys[pi] = gk;
        if (farm_geo_cache_.find(gk) == farm_geo_cache_.end()) geo_misses.push_back(pi);
    }
    if (!geo_misses.empty()) {
        std::vector<FarmGeoEntry> computed(geo_misses.size());
        core::parallel_for(
            static_cast<int>(geo_misses.size()), core::parallel_threads(),
            [&](int begin, int end) {
                for (int mi = begin; mi < end; ++mi) {
                    const Plot &p = plots[geo_misses[static_cast<size_t>(mi)]];
                    FarmGeoEntry e;
                    e.center = to_godot(grid.center(p.cell));
                    float reach = 1e9f;
                    for (int j = grid.neighbor_begin(p.cell); j < grid.neighbor_end(p.cell); ++j)
                        reach = std::min(reach, e.center.distance_to(to_godot(grid.center(grid.neighbor(j)))) * radius * 0.495f);
                    e.reach = reach;
                    if (water) {
                        const auto bank = water->nearest_dir(p.site);
                        if (bank.dist < 4.0f && !bank.away.is_zero_approx()) {
                            e.bank_away = bank.away;
                            e.has_bank = 1;
                        }
                    }
                    computed[static_cast<size_t>(mi)] = e;
                }
            },
            128);
        for (size_t mi = 0; mi < geo_misses.size(); ++mi) {
            farm_geo_cache_.emplace(plot_gkeys[geo_misses[mi]], computed[mi]);
        }
    }

    constexpr int width = 1024;
    const size_t header_floats = static_cast<size_t>(((cells + 3) / 4) * 4);
    std::vector<float> &data = farm_data_buf_;
    data.clear();
    data.resize(header_floats, 0.0f);
    auto write = [&](Vector3 d, float w) {
        data.push_back(d.x);
        data.push_back(d.y);
        data.push_back(d.z);
        data.push_back(w);
    };
    for (size_t pi = 0; pi < plots.size(); ++pi) {
        const auto &p = plots[pi];
        const FarmGeoEntry &geo = farm_geo_cache_.at(plot_gkeys[pi]);
        const Vector3 &center = geo.center;
        const float reach = geo.reach;
        Vector3 up, north, east;
        frame_at(p.site, up, north, east);
        const float phase = (static_cast<uint32_t>(p.cell) * 2654435761u >> 16) * (6.2831853f / 65536);
        Vector3 axis = north * std::cos(phase) + east * std::sin(phase);
        Vector3 lane;
        if (auto it = roads.find(p.cell); it != roads.end()) {
            const auto next = by_cell.find(it->second);
            Vector3 toward = next != by_cell.end() ? next->second->site : to_godot(grid.center(it->second));
            lane = up.cross(toward - p.site).normalized();
            if (!lane.is_zero_approx()) axis = lane;
        }
        if (geo.has_bank) axis = geo.bank_away;
        axis = (axis - up * axis.dot(up)).normalized();
        auto &list = reserves[p.cell];
        data[p.cell] = static_cast<float>(data.size() / 4);
        write(center, reach);
        write(p.site, p.fields);  // (packed_reach, and the other places' too)
        write(axis, static_cast<float>(p.flags));
        write(lane, static_cast<float>(p.people));
        float farthest = 0.0f;
        for (const auto &d : list) farthest = std::max(farthest, Vector3(d.x, d.y, d.z).distance_to(p.site) * radius + d.w);
        const BuiltGround *town = p.town && p.town->side > 0 ? p.town : nullptr;
        if (town)
            for (const auto &d : town->discs) farthest = std::max(farthest, Vector3(d.x, d.y, d.z).distance_to(p.site) * radius + d.w);
        write(Vector3(static_cast<float>(p.outlying.size()), farthest, 0.0065f * std::sqrt(static_cast<float>(p.homes))),
              static_cast<float>(list.size()));
        write(town ? Vector3(static_cast<float>(town->side), town->step_km, 0.0f) : Vector3(), 0.0f);
        for (const auto &d : list) write(Vector3(d.x, d.y, d.z), d.w);
        for (const auto &d : p.outlying) write(Vector3(d.x, d.y, d.z), d.w);
        if (town) {
            data.insert(data.end(), town->gap_km.begin(), town->gap_km.end());
            data.resize((data.size() + 3) / 4 * 4);
        }
    }
    // Quantize height to 64-row buckets (and keep current height if it still fits within
    // one bucket) so minor town growth updates farm_layout_ in-place instead of reallocating
    // a new ImageTexture RID and forcing descriptor-set rebuilds across all materials.
    int rows = static_cast<int>((data.size() + 4 * width - 1) / (4 * width));
    rows = std::max(64, ((rows + 63) / 64) * 64);
    if (farm_layout_.is_valid() && farm_layout_->get_width() == width) {
        const int cur_h = farm_layout_->get_height();
        if (cur_h >= rows && cur_h <= rows + 64) rows = cur_h;
    }
    Ref<Image> img = Image::create_empty(width, rows, false, Image::FORMAT_RGBAF);
    const size_t total_bytes = static_cast<size_t>(width) * static_cast<size_t>(rows) * 4 * sizeof(float);
    const size_t used_bytes = data.size() * sizeof(float);
    uint8_t *dst = img->ptrw();
    std::memcpy(dst, data.data(), used_bytes);
    if (total_bytes > used_bytes) std::memset(dst + used_bytes, 0, total_bytes - used_bytes);
    pending_farm_img_ = img;
    pending_farm_key_ = key;
    return true;
}

Ref<ImageTexture> SimCore::commit_farm_layout() {
    Ref<Image> img;
    uint64_t key = 0;
    {
        std::lock_guard<std::mutex> flock(farm_mu_);
        if (pending_farm_img_.is_valid()) {
            img = pending_farm_img_;
            key = pending_farm_key_;
            pending_farm_img_.unref();
            reach_.swap(pending_reach_);
            reach_since_ms_ = pending_moving_ ? Time::get_singleton()->get_ticks_msec() : 0;
        }
    }
    if (img.is_valid()) {
        farm_img_ = img;
        if (farm_layout_.is_null() || farm_layout_->get_height() != farm_img_->get_height() ||
            farm_layout_->get_width() != farm_img_->get_width())
            farm_layout_ = ImageTexture::create_from_image(farm_img_);
        else
            farm_layout_->update(farm_img_);
        farm_key_ = key;
    }
    return farm_layout_;
}

Ref<ImageTexture> SimCore::sync_farm_layout() {
    prepare_farm_layout();
    return commit_farm_layout();
}

namespace {

uint64_t mark_site_key(const core::Mark &m, int64_t land, int64_t rivers) {
    uint64_t key = core::kFnvOffset;
    const int64_t v[6] = {m.cell, m.site_rule, m.market, m.uphill, land, rivers};
    core::fnv1a(key, v, sizeof(v));
    return key;
}

constexpr double kRuinTownKm = 1.2;  // a ruin this near a living place is kept off its streets; none reach farther

// The homes a ruin is kept clear of: rounded up in steps of a half, so that it stands still while the
// town grows toward it.
int homes_step(double population) {
    int homes = 12;
    while (homes < core::home_plots(core::main_place_people(population))) homes += homes / 2;
    return homes;
}

}  // namespace

static uint64_t land_site_key(const core::Group &g, int64_t land_serial, int64_t river_moves) {
    const int uphill = g.above_flood() ? g.uphill : -1;
    uint64_t key = core::kFnvOffset;
    core::fnv1a(key, &g.cell, sizeof(g.cell));
    core::fnv1a(key, &uphill, sizeof(uphill));
    core::fnv1a(key, &land_serial, sizeof(land_serial));
    core::fnv1a(key, &river_moves, sizeof(river_moves));
    core::fnv1a(key, &g.site_rule, sizeof(g.site_rule));
    core::fnv1a(key, &g.toward, sizeof(g.toward));
    const uint8_t settled = g.survival.mobile() ? 0 : 1;  // a camp that settles gets its outlying places
    core::fnv1a(key, &settled, 1);
    return key;
}

void SimCore::prefetch_land_sites() {
    const auto snap = current_snapshot();
    if (!snap || !snap->grid) return;
    std::shared_ptr<const RiverMaskMirror> water;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        water = river_mask_;
    }
    if (!water) return;
    const auto &groups = snap->society.groups;
    const auto land = snap->society.land_serial();
    std::vector<SiteChoice> choices(groups.size());
    core::parallel_for(static_cast<int>(groups.size()), core::parallel_threads(), [&](int begin, int end) {
        for (int i = begin; i < end; ++i) {
            const auto &g = groups[i];
            if (g.cell < 0 || g.cell >= snap->grid->cell_count()) continue;
            choices[i].group_id = g.id;
            choices[i].key = land_site_key(g, land, snap->society.next_river_move);
            choose_site_and_outlying(*snap, g, water.get(), !g.survival.mobile(), choices[i].site, choices[i].outlying);
        }
    }, 8);
    std::lock_guard<std::mutex> lock(settle_mu_);
    prefetched_sites_ = std::move(choices);
    prefetched_planet_ = snap->planet_serial;
    prefetched_grid_ = snap->grid_generation;
    prefetched_water_ = water;
}

bool SimCore::prepare_land_sites(int64_t land_serial, int64_t river_moves) {
    const auto snap = current_snapshot();
    if (!snap->grid) return false;
    std::shared_ptr<const RiverMaskMirror> water;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        water = river_mask_;
    }
    const int n_cells = snap->grid->cell_count();
    const auto &groups = snap->society.groups;
    {
        const auto &marks = snap->society.marks;
        std::unordered_map<uint64_t, Vector3> sites;
        std::vector<std::pair<uint64_t, const core::Mark *>> fresh;
        bool marks_changed = false;
        {
            std::lock_guard<std::mutex> lock(settle_mu_);
            marks_changed = sites_land_ != land_serial || sites_rivers_ != river_moves || marks.size() != mark_sites_.size();
            if (!marks_changed) {
                for (const core::Mark &m : marks) {
                    if (m.cell < 0 || m.cell >= n_cells) continue;
                    const uint64_t key = mark_site_key(m, land_serial, river_moves);
                    if (mark_sites_.find(key) == mark_sites_.end()) {
                        marks_changed = true;
                        break;
                    }
                }
            }
            if (marks_changed) {
                sites.reserve(marks.size() * 2);
                for (const core::Mark &m : marks) {
                    if (m.cell < 0 || m.cell >= n_cells) continue;
                    const uint64_t key = mark_site_key(m, land_serial, river_moves);
                    const auto known = mark_sites_.find(key);
                    if (sites.emplace(key, known == mark_sites_.end() ? Vector3() : known->second).second && known == mark_sites_.end())
                        fresh.emplace_back(key, &m);
                }
            }
        }
        if (marks_changed) {
            std::vector<Vector3> found(fresh.size());
            core::parallel_for(
                static_cast<int>(fresh.size()), core::parallel_threads(),
                [&](int begin, int end) {
                    for (int i = begin; i < end; ++i)
                        found[static_cast<size_t>(i)] = site_of(*snap, *fresh[static_cast<size_t>(i)].second, water.get());
                },
                4);
            for (size_t i = 0; i < fresh.size(); ++i) sites[fresh[i].first] = found[i];
            std::lock_guard<std::mutex> lock(settle_mu_);
            mark_sites_ = std::move(sites);
            sites_land_ = land_serial;
            sites_rivers_ = river_moves;
        }
    }
    struct DirtySite {
        size_t group_idx;
        int32_t group_id;
        uint64_t key;
        Vector3 site;
        std::vector<Vector3> outlying;
    };
    std::vector<SiteChoice> choices;
    std::vector<DirtySite> dirty;
    std::vector<int32_t> removed_ids;
    std::unordered_set<int32_t> alive_ids;
    alive_ids.reserve(groups.size() * 2);
    {
        std::lock_guard<std::mutex> lock(settle_mu_);
        // Paused worlds still publish snapshots. Reuse only the same planet,
        // grid and river mirror, then validate each group with the normal key.
        choices.swap(prefetched_sites_);
        if (!water || prefetched_planet_ != snap->planet_serial || prefetched_grid_ != snap->grid_generation ||
            prefetched_water_.lock() != water)
            choices.clear();
        for (size_t gi = 0; gi < groups.size(); ++gi) {
            const auto &g = groups[gi];
            if (g.cell < 0 || g.cell >= n_cells) continue;
            alive_ids.insert(g.id);
            const uint64_t key = land_site_key(g, land_serial, river_moves);
            auto kit = site_keys_.find(g.id);
            if (kit == site_keys_.end() || kit->second != key) {
                dirty.push_back(DirtySite{gi, g.id, key, Vector3(), {}});
            }
        }
        if (site_keys_.size() != alive_ids.size()) {
            for (auto it = site_keys_.begin(); it != site_keys_.end();) {
                if (alive_ids.count(it->first)) {
                    ++it;
                } else {
                    removed_ids.push_back(it->first);
                    village_site_overrides_.erase(it->first);
                    outlying_sites_.erase(it->first);
                    it = site_keys_.erase(it);
                }
            }
        }
        if (dirty.empty() && removed_ids.empty() && land_sites_cache_valid_) return false;
    }

    if (!dirty.empty()) {
        core::parallel_for(
            static_cast<int>(dirty.size()), core::parallel_threads(),
            [&](int begin, int end) {
                for (int i = begin; i < end; ++i) {
                    DirtySite &d = dirty[static_cast<size_t>(i)];
                    if (d.group_idx < choices.size()) {
                        auto &choice = choices[d.group_idx];
                        if (choice.group_id == d.group_id && choice.key == d.key) {
                            d.site = choice.site;
                            d.outlying = std::move(choice.outlying);
                            continue;
                        }
                    }
                    const core::Group &g = groups[d.group_idx];
                    choose_site_and_outlying(*snap, g, water.get(), !g.survival.mobile(), d.site, d.outlying);
                }
            },
            8);
    }

    std::lock_guard<std::mutex> lock(settle_mu_);
    for (DirtySite &d : dirty) {
        site_keys_[d.group_id] = d.key;
        village_site_overrides_[d.group_id] = d.site;
        outlying_sites_[d.group_id] = std::move(d.outlying);
        pending_sites_updated_.emplace_back(d.group_id, d.site);
    }
    for (int32_t rid : removed_ids) pending_sites_removed_.push_back(rid);
    if (!dirty.empty() || !removed_ids.empty()) {
        ++village_site_revision_;
        pending_sites_dirty_ = true;
    }
    return true;
}

Dictionary SimCore::commit_land_sites() {
    std::lock_guard<std::mutex> lock(settle_mu_);
    if (!land_sites_cache_valid_) {
        Dictionary result;
        for (const auto &kv : village_site_overrides_) result[kv.first] = kv.second;
        land_sites_cache_ = result;
        land_sites_cache_valid_ = true;
        pending_sites_dirty_ = false;
        pending_sites_removed_.clear();
        pending_sites_updated_.clear();
        return land_sites_cache_;
    }
    if (pending_sites_dirty_) {
        // Callers hold the last one and the place workers read it: change a copy.
        land_sites_cache_ = land_sites_cache_.duplicate();
        for (int32_t rid : pending_sites_removed_) land_sites_cache_.erase(rid);
        for (const auto &kv : pending_sites_updated_) land_sites_cache_[kv.first] = kv.second;
        pending_sites_dirty_ = false;
        pending_sites_removed_.clear();
        pending_sites_updated_.clear();
    }
    return land_sites_cache_;
}

Dictionary SimCore::sync_land_sites(int64_t land_serial, int64_t river_moves) {
    prepare_land_sites(land_serial, river_moves);
    return commit_land_sites();
}

Array SimCore::outlying_places(int group_id) const {
    PackedVector3Array dirs;
    PackedFloat32Array people;
    const auto snap = current_snapshot();
    std::lock_guard<std::mutex> lock(settle_mu_);
    const auto it = outlying_sites_.find(group_id);
    const core::Group *g = snap->society.group(group_id);
    if (it != outlying_sites_.end() && g && !g->survival.mobile()) {
        const int n = std::min(core::outlying_places(g->population), static_cast<int>(it->second.size()));
        for (int k = 0; k < n; ++k) {
            dirs.push_back(it->second[static_cast<size_t>(k)]);
            people.push_back(static_cast<float>(core::outlying_people(g->population, n, k)));
        }
    }
    return Array::make(dirs, people);
}

Dictionary SimCore::town_plan(int group_id, int k) const {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = places_diff_.snapshot ? places_diff_.snapshot : current_snapshot();
    const core::Group *g = snap->grid ? snap->society.group(group_id) : nullptr;
    if (!g || g->survival.mobile()) return out;
    Vector3 site;
    uint64_t ground = 0;
    double people = core::main_place_people(g->population), once = core::main_place_people(std::max(g->peak, g->population));
    {
        std::lock_guard<std::mutex> lock(settle_mu_);
        const auto main_site = village_site_overrides_.find(group_id);
        const auto key = site_keys_.find(group_id);
        if (main_site == village_site_overrides_.end() || key == site_keys_.end()) return out;
        site = main_site->second;
        ground = key->second;
        if (k >= 0) {
            const auto it = outlying_sites_.find(group_id);
            if (it == outlying_sites_.end()) return out;
            const int most = static_cast<int>(it->second.size());
            const int n = std::min(core::outlying_places(g->population), most);
            const int before = std::min(core::outlying_places(std::max(g->peak, g->population)), most);
            if (k >= before) return out;
            site = it->second[static_cast<size_t>(k)];
            people = k < n ? core::outlying_people(g->population, n, k) : 0.0;
            once = std::max(people, core::outlying_people(std::max(g->peak, g->population), before, k));
        }
    }
    std::shared_ptr<const RiverMaskMirror> water;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        water = river_mask_;
    }
    const int homes = core::home_plots(people), before = std::max(homes, core::home_plots(once));
    // The farm layout reads the same plan a step ahead of the people (sync_farm_layout).
    const auto kept = place_plans_.get(*snap, g->cell, k, site, water.get(), ground, std::max(before, stepped(homes)));
    const core::TownPlan &plan = kept->plan;
    const auto plots = [](const std::vector<core::TownPlot> &from, size_t most) {
        PackedFloat32Array a;
        const size_t n = std::min(from.size(), most);
        a.resize(static_cast<int64_t>(n * 7));
        float *w = a.ptrw();
        for (size_t i = 0; i < n; ++i) {
            const core::TownPlot &p = from[i];
            const int about = static_cast<int>(p.kind) | (p.on_square ? 8 : 0) | (p.on_main ? 16 : 0) | (p.by_water ? 32 : 0);
            const float v[7] = {p.x, p.y, p.face, p.age, static_cast<float>(about), static_cast<float>(p.serial), p.water_m};
            std::copy_n(v, 7, w + i * 7);
        }
        return a;
    };
    Array streets;
    PackedInt32Array ranks;
    for (const core::TownStreet &t : plan.streets) {
        PackedVector3Array nodes;
        for (const core::StreetNode &n : t.nodes) nodes.push_back(Vector3(n.x, n.y, n.age));
        streets.push_back(nodes);
        ranks.push_back(t.rank);
    }
    out["site"] = site;
    out["people"] = people;
    out["homes"] = plots(plan.homes, static_cast<size_t>(before));
    out["lived"] = std::min(homes, static_cast<int>(plan.homes.size()));
    out["age"] = plan.age_of(homes);
    out["age_before"] = plan.age_of(before);
    // The gardens and paddocks behind and between them.
    const float now = plan.age_of(homes);
    std::vector<core::TownPlot> closes;
    std::copy_if(plan.closes.begin(), plan.closes.end(), std::back_inserter(closes),
                 [now](const core::TownPlot &p) { return p.since <= now && p.age > now; });
    out["closes"] = plots(closes, closes.size());
    out["yards"] = plots(plan.yards, plan.yards.size());
    out["compounds"] = plots(plan.compounds, plan.compounds.size());
    out["streets"] = streets;
    out["ranks"] = ranks;
    out["front"] = static_cast<int>(kept->site.front);
    out["to_water"] = Vector2(static_cast<real_t>(kept->site.to_water_x), static_cast<real_t>(kept->site.to_water_y));
    if (plan.has_landing) out["landing"] = Vector3(plan.landing_x, plan.landing_y, plan.landing_age);
    return out;
}

int SimCore::place_on_ground(const Vector3 &dir) const {
    std::shared_ptr<const TownGround> ground;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        ground = town_ground_;
    }
    return ground ? ground->group_at(dir.normalized()) : -1;
}

void SimCore::lay_out_places(const PackedInt32Array &group_ids) const {
    const std::shared_ptr<const core::Snapshot> snap = places_diff_.snapshot ? places_diff_.snapshot : current_snapshot();
    if (!snap->grid) return;
    struct Place {
        int cell, homes;
        Vector3 site;
        uint64_t ground;
    };
    std::vector<Place> places;
    std::shared_ptr<const RiverMaskMirror> water;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        water = river_mask_;
    }
    {
        std::lock_guard<std::mutex> lock(settle_mu_);
        for (int64_t i = 0; i < group_ids.size(); ++i) {
            const core::Group *g = snap->society.group(group_ids[i]);
            if (!g || g->survival.mobile()) continue;
            const auto site = village_site_overrides_.find(g->id);
            const auto ground = site_keys_.find(g->id);
            if (site == village_site_overrides_.end() || ground == site_keys_.end()) continue;
            const int homes = core::home_plots(core::main_place_people(g->population));
            const int before = core::home_plots(core::main_place_people(std::max(g->peak, g->population)));
            places.push_back({g->cell, std::max(before, stepped(homes)), site->second, ground->second});
        }
    }
    core::parallel_for(
        static_cast<int>(places.size()), core::parallel_threads(),
        [&](int begin, int end) {
            for (int i = begin; i < end; ++i) {
                const Place &p = places[static_cast<size_t>(i)];
                place_plans_.get(*snap, p.cell, -1, p.site, water.get(), p.ground, p.homes, &place_layout_cancelled_);
            }
        },
        1);
}

Array SimCore::near_places(const Vector3 &focus, double range_km) const {
    const std::shared_ptr<const core::Snapshot> snap = places_diff_.snapshot ? places_diff_.snapshot : current_snapshot();
    const double radius = snap->params.radius_km;
    std::shared_ptr<const ActiveTerrainTiles> ground;
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        if (active_tiles_ && !active_tiles_->entries.empty()) ground = active_tiles_;
    }
    struct Near {
        double km;
        int gid, k;
        int64_t sig;
        Vector3 dir;
    };
    std::vector<Near> found;
    {
        std::lock_guard<std::mutex> lock(settle_mu_);
        for (const core::Group &g : snap->society.groups) {
            const auto style = places_diff_.style_sigs.find(g.id);
            const auto site = village_site_overrides_.find(g.id);
            if (style == places_diff_.style_sigs.end() || site == village_site_overrides_.end()) continue;
            if (site->second.distance_to(focus) * radius > range_km + 60.0) continue;
            const auto add = [&](int k, const Vector3 &dir, double people, double once) {
                const double km = dir.distance_to(focus) * radius;
                if (km > range_km) return;
                // A few new roofs are no reason to lay a town out again.
                const auto coarse = [](int homes) {
                    const int step = std::max(1, homes / 24);
                    return homes / step * step;
                };
                uint64_t h = style->second;
                const int now = coarse(core::home_plots(people)), before = coarse(core::home_plots(once));
                core::fnv1a(h, &now, sizeof(now));
                core::fnv1a(h, &before, sizeof(before));
                const auto key = site_keys_.find(g.id);
                if (key != site_keys_.end()) core::fnv1a(h, &key->second, sizeof(key->second));
                if (ground) {
                    int face;
                    double u, v;
                    core::dir_to_cube_face(to_core(dir), face, u, v);
                    const int i = ground->find(face, u, v);
                    if (i >= 0) {
                        const uint64_t tile = (ground->entries[i]->key.pack() << 4) | ground->stitches[i];
                        core::fnv1a(h, &tile, sizeof(tile));
                    }
                }
                found.push_back({km, g.id, k, static_cast<int64_t>(h), dir});
            };
            const double most = std::max(g.peak, g.population);
            add(-1, site->second, core::main_place_people(g.population), core::main_place_people(most));
            const auto out = outlying_sites_.find(g.id);
            if (out == outlying_sites_.end()) continue;
            const int room = static_cast<int>(out->second.size());
            const int n = std::min(core::outlying_places(g.population), room), before = std::min(core::outlying_places(most), room);
            for (int k = 0; k < before; ++k)
                add(k, out->second[static_cast<size_t>(k)], k < n ? core::outlying_people(g.population, n, k) : 0.0,
                    core::outlying_people(most, before, k));
        }
    }
    std::sort(found.begin(), found.end(), [](const Near &a, const Near &b) { return a.km < b.km; });
    PackedInt32Array ids, ks;
    PackedInt64Array sigs;
    PackedVector3Array dirs;
    for (const Near &n : found) {
        ids.push_back(n.gid);
        ks.push_back(n.k);
        sigs.push_back(n.sig);
        dirs.push_back(n.dir);
    }
    return Array::make(ids, ks, sigs, dirs);
}

int SimCore::land_people_at(const Vector3 &dir) const {
    const auto snap = current_snapshot();
    if (!snap->grid || !dir.is_finite() || dir.length_squared() < 1e-10f) return -1;
    const int cell = snap->grid->cell_at(to_core(dir.normalized()));
    const auto &land = snap->society.land;
    for (size_t i = 0; i < land.cell.size(); ++i)
        if (land.cell[i] == cell) return land.people[i];
    return -1;
}

void SimCore::clear_village_sites() {
    {
        std::lock_guard<std::mutex> flock(farm_mu_);
        std::lock_guard<std::mutex> lock(settle_mu_);
        village_site_overrides_.clear();
        outlying_sites_.clear();
        site_keys_.clear();
        prefetched_sites_.clear();
        mark_sites_.clear();
        sites_land_ = -1;
        sites_rivers_ = -1;
        place_plans_.clear();
        built_ground_.clear();
        placed_settlements_.clear();
        settle_pos_cache_.clear();
        settle_pos_key_ = String();
        settle_pos_base_ = String();
        farm_roads_cache_.clear();
        farm_roads_routes_key_ = 0;
        farm_roads_cells_ = 0;
        farm_solid_cells_.clear();
        farm_solid_serial_ = -1;
        farm_solid_cells_n_ = 0;
        farm_geo_cache_.clear();
        farm_geo_key_ = 0;
        farm_data_buf_.clear();
        farm_key_ = 0;
        reach_.clear();
        reach_since_ms_ = 0;
        pending_farm_img_.unref();
        pending_farm_key_ = 0;
        town_ground_key_ = 0;
        farm_layout_.unref();  // the fields of homes that are gone: laid out anew with the next ones
        farm_img_.unref();
        land_sites_cache_ = Dictionary();
        land_sites_cache_valid_ = false;
        pending_sites_dirty_ = false;
        pending_sites_removed_.clear();
        pending_sites_updated_.clear();
        ++village_site_revision_;
    }
    std::lock_guard<std::mutex> lock(spatial_mu_);
    town_ground_.reset();
    ++town_ground_serial_;
}

Dictionary SimCore::get_label_candidates(int64_t cached_key, const Vector3 &known_center, double known_radius_km,
                                         double exaggeration, bool close) const {
    Dictionary out;
    const auto snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) {
        out["unchanged"] = false;
        out["key"] = int64_t(0);
        out["ids"] = PackedInt32Array();
        out["cells"] = PackedInt32Array();
        out["names"] = PackedStringArray();
        out["peoples"] = PackedInt32Array();
        out["pop_norms"] = PackedFloat32Array();
        out["anchors"] = PackedVector3Array();
        return out;
    }

    static constexpr double kNameRange[8] = {0.0, 0.0, 0.012, 0.16, 2.8, 12.0, 0.0, 0.0};
    constexpr double kLog10 = 2.302585092994046;
    const int n_cells = s.grid->cell_count();
    std::shared_ptr<const ActiveTerrainTiles> active_tiles;
    if (close) {
        std::lock_guard<std::mutex> plock(patch_mutex_);
        if (active_tiles_ && !active_tiles_->entries.empty()) active_tiles = active_tiles_;
    }
    auto leaf_key = [&](const Vector3 &d) -> uint64_t {
        if (!active_tiles) return 0ull;
        int face = 0;
        double u = 0.0, v = 0.0;
        core::dir_to_cube_face(core::normalize(to_core(d)), face, u, v);
        const int32_t eidx = active_tiles->find(face, u, v);
        if (eidx < 0) return 0ull;
        const auto &entry = active_tiles->entries[static_cast<size_t>(eidx)];
        const uint64_t stitch = static_cast<uint64_t>(active_tiles->stitches[static_cast<size_t>(eidx)] & 0xFu);
        const uint64_t ex_match = entry->exaggeration == exaggeration ? 1ull : 0ull;
        uint64_t lk = (entry->key.pack() << 6) | (ex_match << 5) | (stitch << 1) | 1ull;
        const uintptr_t ptr_id = reinterpret_cast<uintptr_t>(entry.get());
        core::fnv1a(lk, &ptr_id, sizeof(ptr_id));
        return lk;
    };

    uint64_t sig = core::kFnvOffset;
    const uint64_t close_flag = close ? 1u : 0u;
    const int64_t exag_q = static_cast<int64_t>(std::llround(exaggeration * 1000.0));
    core::fnv1a(sig, &s.planet_serial, sizeof(s.planet_serial));
    core::fnv1a(sig, &s.terrain_serial, sizeof(s.terrain_serial));
    core::fnv1a(sig, &s.grid_generation, sizeof(s.grid_generation));
    core::fnv1a(sig, &close_flag, sizeof(close_flag));
    core::fnv1a(sig, &exag_q, sizeof(exag_q));

    struct Cand {
        int32_t id = 0;
        int32_t cell = 0;
        uint8_t above_flood = 0;
        int32_t sym_cell = 0;
        int32_t people = 0;
        double pop = 0.0;
        float pop_norm = 0.0f;
        const std::string *name = nullptr;
        Vector3 dir;
        uint64_t leaf = 0;
    };
    std::vector<Cand> cands;
    {
        std::lock_guard<std::mutex> lock(settle_mu_);
        core::fnv1a(sig, &village_site_revision_, sizeof(village_site_revision_));
        const auto &groups = s.society.groups;
        const size_t n_groups = groups.size();
        core::fnv1a(sig, &n_groups, sizeof(n_groups));
        cands.reserve(n_groups / 2);
        for (size_t gi = 0; gi < n_groups; ++gi) {
            const core::Group &g = groups[gi];
            if (g.name.empty() || g.cell < 0 || g.cell >= n_cells) continue;
            int sym_cell = 2;
            if (g.survival.home == core::Home::Band) {
                sym_cell = 7;
            } else if (g.survival.home == core::Home::Camp || g.way == core::Way::Herding) {
                sym_cell = 6;
            } else {
                const int lvl = gi < s.settlement_levels.size() ? s.settlement_levels[gi] : 2;
                sym_cell = std::clamp(lvl, 0, 5);
            }
            if (kNameRange[sym_cell] <= 0.0) continue;

            Cand c;
            c.id = g.id;
            c.cell = g.cell;
            c.above_flood = g.above_flood() ? 1 : 0;
            c.sym_cell = sym_cell;
            c.people = g.people;
            c.pop = g.population;
            c.pop_norm = static_cast<float>(std::clamp(std::log(std::max(g.population, 10.0) / 10.0) / kLog10 / 4.0, 0.0, 1.0));
            c.name = &g.name;
            auto it = village_site_overrides_.find(g.id);
            c.dir = it != village_site_overrides_.end() ? it->second : default_village_dir(*s.grid, g, n_cells);
            c.leaf = leaf_key(c.dir);
            cands.push_back(c);

            const int64_t pop_q = static_cast<int64_t>(std::llround(c.pop_norm * 50.0f));
            const int32_t meta[4] = {g.id, sym_cell, g.people, static_cast<int32_t>(pop_q)};
            core::fnv1a(sig, meta, sizeof(meta));
            core::fnv1a(sig, &c.leaf, sizeof(c.leaf));
            core::fnv1a(sig, g.name.data(), g.name.size());
        }
    }
    sig |= 1u;
    if (cached_key != 0 && static_cast<int64_t>(sig) == cached_key) {
        out["unchanged"] = true;
        return out;
    }

    const String base_key = vformat("%llu|%d|%llu|%lld|%d",
                                    static_cast<unsigned long long>(s.planet_serial), s.grid_generation,
                                    static_cast<unsigned long long>(s.terrain_serial),
                                    static_cast<long long>(std::llround(exaggeration * 10000.0)), close ? 1 : 0);
    std::vector<Vector3> pts(cands.size());
    std::vector<size_t> missing_idx;
    std::vector<core::Vec3> missing_dirs;
    {
        std::lock_guard<std::mutex> lock(settle_mu_);
        const bool can_read = base_key == settle_pos_base_;
        for (size_t i = 0; i < cands.size(); ++i) {
            const Cand &c = cands[i];
            if (can_read) {
                uint64_t gk = core::kFnvOffset;
                core::fnv1a(gk, &c.id, sizeof(c.id));
                core::fnv1a(gk, &c.cell, sizeof(c.cell));
                core::fnv1a(gk, &c.above_flood, 1);
                const uint64_t dh = quantize_dir_hash(c.dir);
                core::fnv1a(gk, &dh, sizeof(dh));
                core::fnv1a(gk, &c.leaf, sizeof(c.leaf));
                auto cit = settle_pos_cache_.find(gk);
                if (cit != settle_pos_cache_.end()) {
                    pts[i] = cit->second;
                    continue;
                }
            }
            missing_idx.push_back(i);
            missing_dirs.push_back(core::normalize(to_core(c.dir)));
        }
    }
    if (!missing_dirs.empty()) {
        const std::vector<core::Vec3> placed =
            place_on_land_snap(s, known_center, known_radius_km, std::move(missing_dirs), exaggeration, close);
        for (size_t m = 0; m < missing_idx.size() && m < placed.size(); ++m) {
            pts[missing_idx[m]] = to_godot(placed[m]);
        }
    }

    std::vector<size_t> order(cands.size());
    for (size_t i = 0; i < cands.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        if (cands[a].sym_cell != cands[b].sym_cell) return cands[a].sym_cell > cands[b].sym_cell;
        return cands[a].pop > cands[b].pop;
    });

    const int64_t m = static_cast<int64_t>(order.size());
    PackedInt32Array ids, cells, peoples;
    PackedStringArray names;
    PackedFloat32Array pop_norms;
    PackedVector3Array anchors;
    ids.resize(m);
    cells.resize(m);
    names.resize(m);
    peoples.resize(m);
    pop_norms.resize(m);
    anchors.resize(m);
    for (int64_t i = 0; i < m; ++i) {
        const size_t oi = order[static_cast<size_t>(i)];
        const Cand &c = cands[oi];
        ids.set(i, c.id);
        cells.set(i, c.sym_cell);
        names.set(i, String::utf8(c.name->c_str()));
        peoples.set(i, c.people);
        pop_norms.set(i, c.pop_norm);
        anchors.set(i, oi < pts.size() ? pts[oi] : c.dir);
    }

    out["unchanged"] = false;
    out["key"] = static_cast<int64_t>(sig);
    out["ids"] = ids;
    out["cells"] = cells;
    out["names"] = names;
    out["peoples"] = peoples;
    out["pop_norms"] = pop_norms;
    out["anchors"] = anchors;
    return out;
}

Dictionary SimCore::nearest_settlement_on_screen(const Vector2 &screen, const Transform3D &camera,
                                                 const Projection &projection, const Vector2 &viewport_size,
                                                 double near_plane, double max_px) const {
    Dictionary out;
    const Vector3 eye = camera.origin;
    const Vector3 forward = -camera.basis.get_column(2).normalized();
    const Transform3D to_camera = camera.affine_inverse();
    double best_d = max_px;
    int32_t best_id = -1;
    std::lock_guard<std::mutex> lock(settle_mu_);
    for (const PlacedSettlement &ps : placed_settlements_) {
        Vector2 sp;
        if (!project_to_screen(ps.pos, eye, forward, to_camera, projection, viewport_size, near_plane, sp)) continue;
        const double d = static_cast<double>(sp.distance_to(screen));
        if (d < best_d) {
            best_d = d;
            best_id = ps.id;
        }
    }
    if (best_id >= 0) {
        out["id"] = best_id;
        out["dist"] = best_d;
    }
    return out;
}

int SimCore::nearest_point_on_screen(const PackedVector3Array &points, const Vector2 &screen, const Transform3D &camera,
                                     const Projection &projection, const Vector2 &viewport_size, double near_plane,
                                     double max_px) {
    const Vector3 eye = camera.origin;
    const Vector3 forward = -camera.basis.get_column(2).normalized();
    const Transform3D to_camera = camera.affine_inverse();
    double best_d = max_px;
    int best_idx = -1;
    const int64_t n = points.size();
    const Vector3 *ptr = points.ptr();
    for (int64_t i = 0; i < n; ++i) {
        Vector2 sp;
        if (!project_to_screen(ptr[i], eye, forward, to_camera, projection, viewport_size, near_plane, sp)) continue;
        const double d = static_cast<double>(sp.distance_to(screen));
        if (d < best_d) {
            best_d = d;
            best_idx = static_cast<int>(i);
        }
    }
    return best_idx;
}

void SimCore::places_reset_diff() {
    places_diff_.snapshot.reset();
    places_diff_.geo_key = String();
    places_diff_.roads_key = 0;
    places_diff_.sea_landings_key = 0;
    places_diff_.group_sigs.clear();
    places_diff_.style_sigs.clear();
    places_diff_.cache_sigs.clear();
    places_diff_.ruin_sigs.clear();
}

Dictionary SimCore::places_diff(const String &geo_key, const Vector3 &focus, double range_km) {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) {
        out["changed"] = false;
        return out;
    }
    const core::Society &so = s.society;
    const int cells = s.grid->cell_count();
    const double planet_km = std::max(s.params.radius_km, 1.0);
    const CharString geo_utf8 = geo_key.utf8();
    uint64_t geo_h = core::kFnvOffset;
    core::fnv1a(geo_h, geo_utf8.get_data(), static_cast<size_t>(geo_utf8.length()));
    const bool geo_changed = geo_key != places_diff_.geo_key;
    const double range = range_km / planet_km;
    const auto nearby = [&](const Vector3 &dir) { return dir.distance_squared_to(focus) <= range * range; };

    uint64_t active_roads_key = 0, active_sea_key = 0;
    uint8_t has_active_trade = 0;
    {
        std::lock_guard<std::mutex> tlock(trade_mu_);
        if (active_trade_) {
            has_active_trade = 1;
            active_roads_key = active_trade_->roads_key;
            active_sea_key = active_trade_->sea_landings_key;
        }
    }

    std::unordered_map<int32_t, Vector3> site_overrides;
    std::unordered_map<uint64_t, Vector3> mark_sites;
    int64_t sites_land, sites_rivers;
    {
        std::lock_guard<std::mutex> slock(settle_mu_);
        site_overrides = village_site_overrides_;
        mark_sites = mark_sites_;
        sites_land = sites_land_;
        sites_rivers = sites_rivers_;
    }

    // A finer tile under one village shouldn't rebuild every village
    // within 1,200 km. Include the actual leaf and its seam pattern in
    // each layout signature. A course or quality change still changes geo.
    std::shared_ptr<const ActiveTerrainTiles> ground;
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        if (active_tiles_ && !active_tiles_->entries.empty())
            ground = active_tiles_;
    }
    const auto ground_key = [&](uint64_t &hash, const Vector3 &dir) {
        if (!ground) return;
        int face;
        double u, v;
        core::dir_to_cube_face(to_core(dir), face, u, v);
        const int i = ground->find(face, u, v);
        if (i < 0) return;
        const uint64_t key = (ground->entries[i]->key.pack() << 4) | ground->stitches[i];
        core::fnv1a(hash, &key, sizeof(key));
    };

    std::unordered_map<int32_t, const core::PeopleLook *> looks;
    looks.reserve(s.people_looks.size());
    for (const auto &k : s.people_looks) looks[k.people] = &k;

    std::unordered_map<int32_t, const core::People *> peoples_map;
    peoples_map.reserve(so.peoples.size());
    for (const auto &p : so.peoples) peoples_map[p.id] = &p;

    struct TownInfo {
        Vector3 dir;
        int32_t id;
        int homes;
    };
    std::vector<TownInfo> towns;
    towns.reserve(so.groups.size());

    std::unordered_map<int32_t, uint64_t> next_groups, next_styles;
    std::unordered_map<int32_t, uint64_t> next_caches;
    next_groups.reserve(so.groups.size());

    PackedInt32Array dirty_groups, removed_groups, dirty_caches, removed_caches;
    Array dirty_group_sigs, dirty_group_centres, dirty_cache_sigs, dirty_cache_centres;

    for (size_t i = 0; i < so.groups.size(); ++i) {
        const core::Group &g = so.groups[i];
        const Vector3 centre = default_village_dir(*s.grid, g, cells);
        if (g.survival.cache_cell >= 0 && g.survival.cache_cell < cells) {
            const Vector3 cache = to_godot(s.grid->center(g.survival.cache_cell));
            if (nearby(cache)) {
                uint64_t ch = geo_h;
                core::fnv1a(ch, &g.survival.cache_cell, sizeof(g.survival.cache_cell));
                ground_key(ch, cache);
                next_caches[g.id] = ch;
                const auto old = places_diff_.cache_sigs.find(g.id);
                if (old == places_diff_.cache_sigs.end() || old->second != ch) {
                    dirty_caches.push_back(g.id);
                    dirty_cache_sigs.push_back(static_cast<int64_t>(ch));
                    dirty_cache_centres.push_back(cache);
                }
            }
        }
        if (!nearby(centre)) continue;
        const int level = i < s.settlement_levels.size() ? s.settlement_levels[i] : 2;
        const int ptier = pop_tier_of(g.population);
        const int way = static_cast<int>(g.way);
        const int res_count = residential_count_of(level, g.population, way);
        const double stores_yr = g.population > 0.0 ? g.stores / g.population : 0.0;
        const int32_t empty_stores = stores_yr < 0.08 ? 1 : 0;

        core::culture::Known shown;
        uint32_t held = 0;
        for (int k = 0; k < core::culture::kPractices; ++k)
            if (g.culture.use[k] >= core::culture::kShown) shown.set(static_cast<size_t>(k));
        const auto pit = peoples_map.find(g.people);
        const core::People *gp = pit != peoples_map.end() ? pit->second : nullptr;
        if (gp)
            for (int b = 0; b < core::culture::kBeliefs; ++b)
                if (gp->culture.belief[b] >= core::culture::kBeliefHeld) held |= 1u << b;
        // (A league looks like any councils' village.)
        const uint32_t polity = !gp ? 0u : gp->culture.polity == core::culture::Polity::League ? 1u : static_cast<uint32_t>(gp->culture.polity);
        const uint32_t seat = (gp && gp->culture.polity == core::culture::Polity::Chiefs && gp->culture.seat == g.id) ? 1u : 0u;
        const uint32_t culture_sig[] = {g.culture.stone.any() ? 1u : 0u, held | (polity << 14) | (seat << 16)};

        uint64_t gh = geo_h;
        core::fnv1a(gh, &g.id, sizeof(g.id));
        core::fnv1a(gh, &level, sizeof(level));
        core::fnv1a(gh, &ptier, sizeof(ptier));
        core::fnv1a(gh, &way, sizeof(way));
        core::fnv1a(gh, &g.cell, sizeof(g.cell));
        const uint8_t af = g.above_flood() ? 1 : 0;
        core::fnv1a(gh, &af, 1);
        core::fnv1a(gh, &empty_stores, sizeof(empty_stores));
        const int home_i = static_cast<int>(g.survival.home);
        const uint8_t fire_b = g.survival.fire ? 1 : 0;
        const uint8_t ins_b = g.survival.insulated ? 1 : 0;
        const int prov_i = static_cast<int>(g.survival.provision);
        core::fnv1a(gh, &home_i, sizeof(home_i));
        core::fnv1a(gh, &fire_b, 1);
        core::fnv1a(gh, &ins_b, 1);
        core::fnv1a(gh, &prov_i, sizeof(prov_i));
        core::fnv1a(gh, &g.survival.cache_cell, sizeof(g.survival.cache_cell));
        core::fnv1a(gh, culture_sig, sizeof(culture_sig));
        for (size_t p = 0; p < shown.size(); ++p)
            if (shown[p]) core::fnv1a(gh, &p, sizeof(p));
        core::fnv1a(gh, &res_count, sizeof(res_count));
        core::fnv1a(gh, &g.roles, sizeof(g.roles));
        const uint32_t civics = core::civic::seen(g, s.era_years) | core::industry::seen(g);
        core::fnv1a(gh, &civics, sizeof(civics));

        // Style sig from snap->people_looks
        core::fnv1a(gh, &g.people, sizeof(g.people));
        const auto lit = looks.find(g.people);
        const core::PeopleLook *lk = lit != looks.end() ? lit->second : nullptr;
        const int skey = lk ? std::clamp(static_cast<int>(lk->roof), 0, 3) * 8 +
                                  std::clamp(static_cast<int>(lk->wall), 0, 3)
                            : -1;
        core::fnv1a(gh, &skey, sizeof(skey));
        for (int p = 0; p < core::culture::kPractices; ++p) {
            if (shown[static_cast<size_t>(p)]) {
                const int ps = lk ? (lk->practice_from[p] >= 0 ? lk->practice_from[p] : g.people) : -1;
                core::fnv1a(gh, &ps, sizeof(ps));
            }
        }

        // TownFlow bits matching PlacesView._village_sig
        if (!g.survival.mobile()) {
            const core::street::StormHomes torn = core::street::storm_homes(so, g, s.era_years);
            if (torn.share > 0.0) {
                core::fnv1a(gh, &torn.season, sizeof(torn.season));
                core::fnv1a(gh, &torn.storm, sizeof(torn.storm));
            }
            next_styles[g.id] = gh;
            const auto &fl = g.econ.flow.read();
            const auto &st = g.econ.stock;
            uint32_t bits = 0;
            static constexpr int kTradeGoods[3] = {3, 5, 4};
            for (int bidx = 0; bidx < 3; ++bidx) {
                const int gk = kTradeGoods[bidx];
                if (st[gk] >= 12.0) bits |= 1u << bidx;
                if (fl.imported_stock[gk] > 3.0) bits |= 1u << (bidx + 3);
            }
            static constexpr int kSpecGoods[3] = {4, 5, 3};
            for (int bidx = 0; bidx < 3; ++bidx) {
                if (g.econ.specialty == kSpecGoods[bidx]) bits |= 1u << (bidx + 6);
            }
            if (st[0] > 16.0) bits |= 1u << 9;
            if (st[2] > 5.0) bits |= 1u << 10;
            core::fnv1a(gh, &fl.sea_closed_by_storm, sizeof(fl.sea_closed_by_storm));
            core::fnv1a(gh, &fl.local_work_shift, sizeof(fl.local_work_shift));
            core::fnv1a(gh, &fl.storm_blocked_goods, sizeof(fl.storm_blocked_goods));
            core::fnv1a(gh, &fl.storm_draw_goods, sizeof(fl.storm_draw_goods));
            core::fnv1a(gh, &fl.local_shift_goods, sizeof(fl.local_shift_goods));
            core::fnv1a(gh, &bits, sizeof(bits));
        }

        const auto site = site_overrides.find(g.id);
        const Vector3 vd = site == site_overrides.end() ? centre : site->second.normalized();
        ground_key(gh, vd);
        next_groups[g.id] = gh;
        const auto old_g = places_diff_.group_sigs.find(g.id);
        if (old_g == places_diff_.group_sigs.end() || old_g->second != gh) {
            dirty_groups.push_back(g.id);
            dirty_group_sigs.push_back(static_cast<int64_t>(gh));
            dirty_group_centres.push_back(centre);
        }

        if (!g.survival.mobile()) {
            towns.push_back(TownInfo{vd, g.id, homes_step(g.population)});
        }
    }

    for (const auto &kv : places_diff_.group_sigs)
        if (!next_groups.count(kv.first)) removed_groups.push_back(kv.first);
    for (const auto &kv : places_diff_.cache_sigs)
        if (!next_caches.count(kv.first)) removed_caches.push_back(kv.first);

    // Roads and harbours sigs
    uint64_t roads_sig = geo_h;
    core::fnv1a(roads_sig, &has_active_trade, 1);
    core::fnv1a(roads_sig, &active_roads_key, sizeof(active_roads_key));
    const bool roads_dirty = geo_changed || places_diff_.roads_key != roads_sig;

    uint64_t harbours_sig = geo_h;
    core::fnv1a(harbours_sig, &has_active_trade, 1);
    core::fnv1a(harbours_sig, &active_sea_key, sizeof(active_sea_key));
    const bool harbours_dirty = geo_changed || places_diff_.sea_landings_key != harbours_sig;

    // Ruins (spatial-hash towns so proximity check is O(M) instead of O(M * T))
    const double near_cos = std::cos(kRuinTownKm / planet_km);
    const double town_step = std::max(kRuinTownKm / planet_km, 1e-4);
    std::unordered_map<uint64_t, std::vector<uint32_t>> town_grid;
    town_grid.reserve(towns.size() * 2);
    for (size_t ti = 0; ti < towns.size(); ++ti) {
        const Vector3 &td = towns[ti].dir;
        const int32_t tx = static_cast<int32_t>(std::floor(static_cast<double>(td.x) / town_step));
        const int32_t ty = static_cast<int32_t>(std::floor(static_cast<double>(td.y) / town_step));
        const int32_t tz = static_cast<int32_t>(std::floor(static_cast<double>(td.z) / town_step));
        town_grid[ClearanceMirror::pack_cell(tx, ty, tz)].push_back(static_cast<uint32_t>(ti));
    }
    std::vector<uint32_t> near_town_idx;
    std::unordered_set<std::string> seen_slots;
    std::unordered_map<int32_t, int> per_cell;
    std::unordered_map<std::string, uint64_t> next_ruins;
    seen_slots.reserve(so.marks.size() * 2);
    next_ruins.reserve(so.marks.size());
    Array dirty_ruins;
    PackedStringArray removed_ruins, live_ruin_keys;
    live_ruin_keys.resize(static_cast<int64_t>(so.marks.size()));
    for (size_t mi = 0; mi < so.marks.size(); ++mi) {
        const core::Mark &m = so.marks[mi];
        const int64_t yr_i = static_cast<int64_t>(m.years);
        const int kind_i = static_cast<int>(m.kind);
        char rbuf[64];
        std::snprintf(rbuf, sizeof(rbuf), "%d_%lld_%d", m.cell, static_cast<long long>(yr_i), kind_i);
        live_ruin_keys.set(static_cast<int64_t>(mi), String(rbuf));

        const std::string base = std::string("ruin_") + rbuf;
        std::string slot = base;
        int dup = 1;
        while (seen_slots.count(slot)) {
            ++dup;
            char dbuf[80];
            std::snprintf(dbuf, sizeof(dbuf), "%s_%d", base.c_str(), dup);
            slot = dbuf;
        }
        seen_slots.insert(slot);

        const int rank = per_cell[m.cell]++;
        const auto stood = mark_sites.find(mark_site_key(m, sites_land, sites_rivers));
        const Vector3 at = stood != mark_sites.end() ? stood->second.normalized()
            : (m.cell >= 0 && m.cell < cells) ? to_godot(s.grid->center(m.cell)).normalized() : Vector3(0, 1, 0);
        const double age = std::max(0.0, s.era_years - m.years);
        const core::ruins::StageAt house = core::ruins::ruin_stage(age, m.material, m.reclaim);
        const core::ruins::StageAt works = core::ruins::works_stage(age, m.reclaim);
        const int hs_i = static_cast<int>(house.stage);
        const int ht_i = static_cast<int>(house.t * 8.0f);
        const int ws_i = static_cast<int>(works.stage);
        const int wt_i = static_cast<int>(works.t * 8.0f);

        uint64_t rh = geo_h;
        core::fnv1a(rh, &hs_i, sizeof(hs_i));
        core::fnv1a(rh, &ht_i, sizeof(ht_i));
        core::fnv1a(rh, &ws_i, sizeof(ws_i));
        core::fnv1a(rh, &wt_i, sizeof(wt_i));
        core::fnv1a(rh, &m.homes, sizeof(m.homes));
        core::fnv1a(rh, &rank, sizeof(rank));
        near_town_idx.clear();
        const int32_t cx = static_cast<int32_t>(std::floor(static_cast<double>(at.x) / town_step));
        const int32_t cy = static_cast<int32_t>(std::floor(static_cast<double>(at.y) / town_step));
        const int32_t cz = static_cast<int32_t>(std::floor(static_cast<double>(at.z) / town_step));
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dz = -1; dz <= 1; ++dz) {
                    const auto it = town_grid.find(ClearanceMirror::pack_cell(cx + dx, cy + dy, cz + dz));
                    if (it == town_grid.end()) continue;
                    for (const uint32_t ti : it->second) {
                        if (static_cast<double>(at.dot(towns[ti].dir)) >= near_cos) near_town_idx.push_back(ti);
                    }
                }
        std::sort(near_town_idx.begin(), near_town_idx.end());
        for (const uint32_t ti : near_town_idx) {
            const TownInfo &tw = towns[ti];
            core::fnv1a(rh, &tw.id, sizeof(tw.id));
            core::fnv1a(rh, &tw.homes, sizeof(tw.homes));
        }
        ground_key(rh, at);
        next_ruins[slot] = rh;
        const auto old_r = places_diff_.ruin_sigs.find(slot);
        if (old_r == places_diff_.ruin_sigs.end() || old_r->second != rh) {
            Array entry;
            entry.resize(5);
            entry[0] = String(slot.c_str());
            entry[1] = static_cast<int64_t>(rh);
            entry[2] = static_cast<int>(mi);
            entry[3] = rank;
            entry[4] = at;
            dirty_ruins.push_back(entry);
        }
    }
    for (const auto &kv : places_diff_.ruin_sigs)
        if (!next_ruins.count(kv.first)) removed_ruins.push_back(String(kv.first.c_str()));

    const bool changed = geo_changed || !dirty_groups.is_empty() || !removed_groups.is_empty() ||
                         !dirty_caches.is_empty() || !removed_caches.is_empty() || roads_dirty || harbours_dirty ||
                         !dirty_ruins.is_empty() || !removed_ruins.is_empty();

    {
        places_diff_.snapshot = snap;
        places_diff_.geo_key = geo_key;
        places_diff_.roads_key = roads_sig;
        places_diff_.sea_landings_key = harbours_sig;
        places_diff_.group_sigs = std::move(next_groups);
        places_diff_.style_sigs = std::move(next_styles);
        places_diff_.cache_sigs = std::move(next_caches);
        places_diff_.ruin_sigs = std::move(next_ruins);
    }

    out["changed"] = changed;
    out["geo_changed"] = geo_changed;
    out["dirty_groups"] = dirty_groups;
    out["dirty_group_sigs"] = dirty_group_sigs;
    out["dirty_group_centres"] = dirty_group_centres;
    out["removed_groups"] = removed_groups;
    out["dirty_caches"] = dirty_caches;
    out["dirty_cache_sigs"] = dirty_cache_sigs;
    out["dirty_cache_centres"] = dirty_cache_centres;
    out["removed_caches"] = removed_caches;
    out["roads_dirty"] = roads_dirty;
    out["roads_sig"] = static_cast<int64_t>(roads_sig);
    out["harbours_dirty"] = harbours_dirty;
    out["harbours_sig"] = static_cast<int64_t>(harbours_sig);
    out["dirty_ruins"] = dirty_ruins;
    out["removed_ruins"] = removed_ruins;
    out["live_ruin_keys"] = live_ruin_keys;
    return out;
}

Array SimCore::build_far_road_buckets(double planet_km, int bucket_count) {
    const int n_buckets = std::clamp(bucket_count, 1, 64);
    Array out;
    out.resize(n_buckets);
    for (int bi = 0; bi < n_buckets; ++bi) {
        Dictionary empty;
        empty["sig"] = String("0");
        empty["arrays"] = Array();
        out[bi] = empty;
    }
    std::shared_ptr<TradeViewData> trade;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        trade = active_trade_;
    }
    if (!trade || trade->road_edges.empty()) return out;
    const std::shared_ptr<const LaidRoads> laid = lay_roads(*trade);

    std::shared_ptr<const RiverMaskMirror> rmask;
    std::shared_ptr<const ClearanceMirror> solids;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rmask = river_mask_;
        solids = solid_clearance_;
    }
    const bool has_rmask = rmask && !rmask->is_empty();
    const bool has_solids = solids != nullptr;
    const float track_half = 0.42f / static_cast<float>(planet_km);
    const float paved_half = 0.56f / static_cast<float>(planet_km);
    const float block_lift = 0.75f / static_cast<float>(planet_km);
    constexpr float kLiftR = 0.000080f;

    struct Bucket {
        std::vector<Vector3> verts;
        std::vector<Vector3> norms;
        std::vector<Vector2> uvs;
        std::vector<Color> cols;
        std::vector<int32_t> indices;
        AABB box;
        bool has_box = false;
        uint64_t hash = core::kFnvOffset;
    };
    std::vector<Bucket> buckets(static_cast<size_t>(n_buckets));

    for (size_t at = 0; at < trade->road_edges.size(); ++at) {
        const RoadEdgeEntry &e = trade->road_edges[at];
        const std::vector<Vector3> &pts = laid && laid->roads.size() == trade->road_edges.size() ? laid->roads[at].points : e.points;
        const float hw = e.paved ? paved_half : track_half;
        const Color col(1.0f, 1.0f, 1.0f, e.paved ? 1.0f : 0.0f);
        const uint8_t paved_byte = e.paved ? 1u : 0u;
        auto over_water = [&](const Vector3 &a, const Vector3 &b) {
            const Vector3 rside = (a + b).cross(b - a).normalized() * hw;
            const Vector3 corners[4] = {
                (a - rside).normalized(),
                (a + rside).normalized(),
                (b + rside).normalized(),
                (b - rside).normalized(),
            };
            return rmask->covers_footprint_dir(corners, 4, 0.02f);
        };
        // A step that meets a river (some 3 km of road) is laid in short lengths, and only the water left out:
        // the road comes down to both banks.
        std::vector<std::pair<Vector3, Vector3>> lengths;
        for (size_t s = 0; s + 1 < pts.size(); ++s) {
            if (!has_rmask || pts[s].is_equal_approx(pts[s + 1]) || !over_water(pts[s], pts[s + 1])) {
                lengths.emplace_back(pts[s], pts[s + 1]);
                continue;
            }
            const int shorts = std::clamp(static_cast<int>(std::ceil(pts[s].distance_to(pts[s + 1]) * planet_km / 0.12)), 1, 24);
            for (int k = 0; k < shorts; ++k) {
                const Vector3 a = pts[s].lerp(pts[s + 1], static_cast<float>(k) / shorts);
                const Vector3 b = pts[s].lerp(pts[s + 1], static_cast<float>(k + 1) / shorts);
                if (!over_water(a, b)) lengths.emplace_back(a, b);
            }
        }
        for (const auto &[a, b] : lengths) {
            const Vector3 mid = (a + b) * 0.5f;
            const Vector3 up = mid.normalized();
            const Vector3 fwd = b - a;
            if (fwd.length_squared() < 1e-16f) continue;
            const Vector3 side = up.cross(fwd).normalized() * hw;
            const Vector3 al = a + a.normalized() * kLiftR;
            const Vector3 bl = b + b.normalized() * kLiftR;
            const Vector3 a0 = al - side;
            const Vector3 a1 = al + side;
            const Vector3 b0 = bl - side;
            const Vector3 b1 = bl + side;
            if (has_solids) {
                AABB road_box(a0, Vector3());
                road_box.expand_to(a1);
                road_box.expand_to(b0);
                road_box.expand_to(b1);
                const AABB raised(road_box.position + up * block_lift, road_box.size);
                if (solids->overlaps(road_box.merge(raised))) continue;
            }
            const uint32_t ix = static_cast<uint32_t>(static_cast<int32_t>(std::floor((mid.x + 2.0f) * 80.0f)));
            const uint32_t iy = static_cast<uint32_t>(static_cast<int32_t>(std::floor((mid.y + 2.0f) * 80.0f)));
            const uint32_t iz = static_cast<uint32_t>(static_cast<int32_t>(std::floor((mid.z + 2.0f) * 80.0f)));
            const int bi = n_buckets == 1
                               ? 0
                               : static_cast<int>((ix * 73856093u ^ iy * 19349663u ^ iz * 83492791u) %
                                                  static_cast<uint32_t>(n_buckets));
            Bucket &bk = buckets[static_cast<size_t>(bi)];
            // Share the diagonal within each ribbon quad. Keep separate ends
            // across segments because the normals and UVs change there.
            const int32_t base_v = static_cast<int32_t>(bk.verts.size());
            bk.indices.push_back(base_v);
            bk.indices.push_back(base_v + 1);
            bk.indices.push_back(base_v + 2);
            bk.indices.push_back(base_v + 1);
            bk.indices.push_back(base_v + 3);
            bk.indices.push_back(base_v + 2);
            bk.verts.push_back(a0);
            bk.verts.push_back(a1);
            bk.verts.push_back(b0);
            bk.verts.push_back(b1);
            for (int v = 0; v < 4; ++v) {
                bk.norms.push_back(up);
                bk.cols.push_back(col);
            }
            bk.uvs.push_back(Vector2(-1.0f, 0.0f));
            bk.uvs.push_back(Vector2(1.0f, 0.0f));
            bk.uvs.push_back(Vector2(-1.0f, 1.0f));
            bk.uvs.push_back(Vector2(1.0f, 1.0f));
            if (!bk.has_box) {
                bk.box = AABB(a0, Vector3());
                bk.has_box = true;
            } else {
                bk.box.expand_to(a0);
            }
            bk.box.expand_to(a1);
            bk.box.expand_to(b0);
            bk.box.expand_to(b1);
            const Vector3 quad[4] = {a0, a1, b0, b1};
            core::fnv1a(bk.hash, quad, sizeof(quad));
            core::fnv1a(bk.hash, &paved_byte, 1);
        }
    }

    for (int bi = 0; bi < n_buckets; ++bi) {
        const Bucket &bk = buckets[static_cast<size_t>(bi)];
        if (bk.verts.empty()) continue;
        const int64_t nv = static_cast<int64_t>(bk.verts.size());
        const int64_t ni = static_cast<int64_t>(bk.indices.size());
        PackedVector3Array verts, norms;
        PackedVector2Array uvs;
        PackedColorArray cols;
        PackedInt32Array indices;
        verts.resize(nv);
        norms.resize(nv);
        uvs.resize(nv);
        cols.resize(nv);
        indices.resize(ni);
        std::memcpy(verts.ptrw(), bk.verts.data(), static_cast<size_t>(nv) * sizeof(Vector3));
        std::memcpy(norms.ptrw(), bk.norms.data(), static_cast<size_t>(nv) * sizeof(Vector3));
        std::memcpy(uvs.ptrw(), bk.uvs.data(), static_cast<size_t>(nv) * sizeof(Vector2));
        std::memcpy(cols.ptrw(), bk.cols.data(), static_cast<size_t>(nv) * sizeof(Color));
        std::memcpy(indices.ptrw(), bk.indices.data(), static_cast<size_t>(ni) * sizeof(int32_t));
        Array mesh_arrays;
        mesh_arrays.resize(Mesh::ARRAY_MAX);
        mesh_arrays[Mesh::ARRAY_VERTEX] = verts;
        mesh_arrays[Mesh::ARRAY_NORMAL] = norms;
        mesh_arrays[Mesh::ARRAY_TEX_UV] = uvs;
        mesh_arrays[Mesh::ARRAY_COLOR] = cols;
        mesh_arrays[Mesh::ARRAY_INDEX] = indices;
        Dictionary entry;
        entry["sig"] = String::num_uint64(bk.hash) + ":" + String::num_int64(nv);
        entry["arrays"] = mesh_arrays;
        entry["aabb"] = bk.box.grow(0.005f);
        out[bi] = entry;
    }
    return out;
}

Array SimCore::build_far_road_mesh(double planet_km) {
    const Array buckets = build_far_road_buckets(planet_km, 1);
    if (buckets.is_empty()) return Array();
    const Dictionary first = buckets[0];
    return first.get("arrays", Array());
}

Dictionary SimCore::ruin_placement(const Vector3 &mark_dir, int mark_cell, int rank, double extent, double rot,
                                     const Vector3 &toward_dir, double planet_km, double place_scale, bool compute_way,
                                     double near_limit, double road_limit, const Vector3 &known_center,
                                     double known_radius_km, double exaggeration) const {
    (void)near_limit;
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    std::shared_ptr<const RiverMaskMirror> rmask;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rmask = river_mask_;
    }
    const bool has_rmask = rmask && !rmask->is_empty();
    const double sea_m = s.has_planet ? s.params.ocean_level_m : 0.0;
    const double per_m = exaggeration / (planet_km * 1000.0);
    constexpr double kDryMinM = 1.5;
    const float bank_km = static_cast<float>(extent * place_scale + 0.02);

    auto dry_site = [&](const Vector3 &c0) -> Vector3 {
        if (!has_rmask) return c0;
        if (rmask->clearance_dir(c0) >= bank_km) return c0;
        const std::vector<Vector3> options = rmask->banks_dir(c0, bank_km);
        std::vector<core::Vec3> dirs;
        dirs.reserve(options.size());
        for (const Vector3 &gd : options) dirs.push_back(core::normalize(to_core(gd)));
        const std::vector<core::Vec3> pts =
            place_on_land_snap(s, known_center, known_radius_km, std::move(dirs), exaggeration, true, false);
        for (size_t i = 0; i < pts.size() && i < options.size(); ++i) {
            if ((core::length(pts[i]) - 1.0) / per_m - sea_m >= kDryMinM) return options[i];
        }
        return c0;
    };

    Vector3 at = dry_site(mark_dir.normalized());
    if (rank > 0) {
        Vector3 up, north, east;
        frame_at(at, up, north, east);
        const double b = rot + 2.4 * static_cast<double>(rank);
        const double r_off = extent * 1.6 * static_cast<double>(rank);
        at = dry_site(offset_dir(at, north, east, std::cos(b) * r_off, std::sin(b) * r_off, place_scale, planet_km));
    }

    const core::Society &so = s.society;
    const int cells = s.grid ? s.grid->cell_count() : 0;
    std::unordered_map<int32_t, Vector3> site_overrides;
    std::unordered_map<int32_t, uint64_t> site_keys;
    std::unordered_map<uint64_t, Vector3> mark_sites;
    int64_t sites_land, sites_rivers;
    {
        std::lock_guard<std::mutex> lock(settle_mu_);
        site_overrides = village_site_overrides_;
        site_keys = site_keys_;
        mark_sites = mark_sites_;
        sites_land = sites_land_;
        sites_rivers = sites_rivers_;
    }

    struct LivingTown {
        Vector3 dir;
        const core::Group *group;
    };
    std::vector<LivingTown> living;
    living.reserve(so.groups.size());
    if (s.has_planet && s.grid) {
        for (const core::Group &g : so.groups) {
            if (g.survival.mobile()) continue;
            const auto ov = site_overrides.find(g.id);
            living.push_back(LivingTown{ov != site_overrides.end() ? ov->second.normalized() : default_village_dir(*s.grid, g, cells), &g});
        }
    }

    // Beside a living town, not under it: out from its square, past the last plot on that side.
    for (const LivingTown &lt : living) {
        double out_km = static_cast<double>(at.angle_to(lt.dir)) * planet_km;
        const auto key = site_keys.find(lt.group->id);
        if (out_km > kRuinTownKm || key == site_keys.end()) continue;
        const int homes = homes_step(lt.group->population);
        // A ruin may be the first request for this neighbour's full footprint.
        // It belongs to the same discardable layout as the village prefetch.
        const auto plan = place_plans_.get(s, lt.group->cell, -1, lt.dir, rmask.get(), key->second, homes,
                                            &place_layout_cancelled_);
        if (!plan) return {};
        const std::vector<Vector3> discs = footprint(*plan, homes);
        Vector3 up, north, east;
        frame_at(lt.dir, up, north, east);
        const auto built = [&](const Vector3 &d) {
            const Vector3 off = d - lt.dir;
            const double x = off.dot(east) * planet_km * 1000.0, y = off.dot(north) * planet_km * 1000.0;
            return std::any_of(discs.begin(), discs.end(), [&](const Vector3 &c) {
                return std::hypot(x - c.x, y - c.y) < c.z + 800.0 * extent * place_scale;
            });
        };
        if (!built(at)) continue;
        double b = rot;
        if (out_km > 0.002) {
            const Vector3 away = at - lt.dir;
            b = std::atan2(static_cast<double>(away.dot(north)), static_cast<double>(away.dot(east)));
        } else if (toward_dir != Vector3()) {
            const Vector3 from_toward = lt.dir - toward_dir;
            b = std::atan2(static_cast<double>(from_toward.dot(north)), static_cast<double>(from_toward.dot(east)));
        }
        while (out_km < kRuinTownKm && built(at)) {
            if (place_layout_cancelled()) return {};
            out_km += 0.02;
            at = dry_site(offset_dir(lt.dir, north, east, std::cos(b) * out_km, std::sin(b) * out_km, 1.0, planet_km));
        }
    }

    double way = std::numeric_limits<double>::infinity();
    if (compute_way) {
        double best = road_limit;
        Vector3 to;
        for (const LivingTown &lt : living) {
            const double d = static_cast<double>(at.angle_to(lt.dir)) * planet_km / place_scale;
            if (d > extent + 4.0 && d < best) {
                best = d;
                to = lt.dir;
            }
        }
        if (s.has_planet && s.grid) {
            for (const core::Mark &m : so.marks) {
                if (m.cell == mark_cell || m.cell < 0 || m.cell >= cells) continue;
                const auto stood = mark_sites.find(mark_site_key(m, sites_land, sites_rivers));
                const Vector3 op = stood != mark_sites.end() ? stood->second : to_godot(s.grid->center(m.cell)).normalized();
                const double d = static_cast<double>(at.angle_to(op)) * planet_km / place_scale;
                if (d > extent + 4.0 && d < best) {
                    best = d;
                    to = op;
                }
            }
        }
        if (to != Vector3()) {
            Vector3 up, north, east;
            frame_at(at, up, north, east);
            const Vector3 away = to - at;
            way = std::atan2(static_cast<double>(away.dot(north)), static_cast<double>(away.dot(east)));
        }
    }

    out["at"] = at;
    out["way"] = way;
    return out;
}

Dictionary SimCore::scenery_fit_tile(const Vector3 &known_center, double known_radius_km, double exaggeration,
                                     double sea_m, double dry_min_m, double planet_km,
                                     const PackedStringArray &ordered_keys, const PackedVector3Array &bound_pos,
                                     const PackedVector3Array &bound_size, const PackedByteArray &broad_flags,
                                     const PackedByteArray &reeds_flags, const Dictionary &items_in,
                                     const Vector3 &anchor) const {
    Dictionary out;
    out["items"] = items_in;
    out["bounds"] = AABB();
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return out;

    const int64_t nk = std::min<int64_t>({ordered_keys.size(), bound_pos.size(), bound_size.size(),
                                          broad_flags.size(), reeds_flags.size()});
    struct ActiveKey {
        String key;
        PackedFloat32Array source;
        AABB model;
        bool broad;
        bool reeds;
        int64_t count;
    };
    std::vector<ActiveKey> active;
    active.reserve(static_cast<size_t>(nk));
    std::vector<core::Vec3> core_dirs;
    std::vector<Vector3> gdirs;

    for (int64_t ki = 0; ki < nk; ++ki) {
        const String key = ordered_keys[ki];
        if (!items_in.has(key)) continue;
        const PackedFloat32Array src = items_in[key];
        const int64_t cnt = src.size() / 16;
        if (cnt <= 0) continue;
        const float *sp = src.ptr();
        for (int64_t j = 0; j < cnt; ++j) {
            const Vector3 d = Vector3(sp[j * 16 + 3], sp[j * 16 + 7], sp[j * 16 + 11]).normalized();
            gdirs.push_back(d);
            core_dirs.push_back(core::normalize(to_core(d)));
        }
        active.push_back(ActiveKey{key, src, AABB(bound_pos[ki], bound_size[ki]), broad_flags[ki] != 0,
                                   reeds_flags[ki] != 0, cnt});
    }
    if (core_dirs.empty()) return out;

    const size_t total_items = core_dirs.size();
    std::vector<double> elevations;
    const std::vector<core::Vec3> placed =
        place_on_land_snap(s, known_center, known_radius_km, std::move(core_dirs), exaggeration, true, true, &elevations);
    if (placed.size() != total_items) return out;

    std::vector<Vector3> points(total_items);
    for (size_t i = 0; i < total_items; ++i) points[i] = to_godot(placed[i]);

    const double sea = 1.0 + (sea_m + dry_min_m) * exaggeration / (planet_km * 1000.0);
    const double dry_m = sea_m + dry_min_m;

    std::vector<size_t> shore_indices;
    std::vector<core::Vec3> shore_probe;
    size_t sample_idx = 0;
    for (const ActiveKey &ak : active) {
        const float *sp = ak.source.ptr();
        for (int64_t j = 0; j < ak.count; ++j, ++sample_idx) {
            if (elevations[sample_idx] >= dry_m && elevations[sample_idx] < dry_m + 90.0) {
                shore_indices.push_back(sample_idx);
                append_footprint_dirs_xf(sp + j * 16, ak.model, shore_probe);
            }
        }
    }

    std::vector<uint8_t> shore_rejected(total_items, 0);
    if (!shore_probe.empty()) {
        const std::vector<core::Vec3> edge_ground =
            place_on_land_snap(s, known_center, known_radius_km, std::move(shore_probe), exaggeration, true, false);
        for (size_t i = 0; i < edge_ground.size(); ++i) {
            if (core::length(edge_ground[i]) < sea) shore_rejected[shore_indices[i / 5]] = 1;
        }
    }

    std::shared_ptr<const RiverMaskMirror> rmask;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rmask = river_mask_;
    }
    const bool has_rmask = rmask && !rmask->is_empty();

    ClearanceMirror occupied;
    occupied.reset(0, 2.0 / planet_km);
    size_t at = 0;
    AABB tile_box;
    bool has_box = false;
    Dictionary out_items;
    std::vector<float> buf;
    // The origins are stored relative to `anchor` (the tile's centre, exact in float32), subtracted in
    // doubles: in planet space float32 would round them to 0.4 m. While the playtest audit asks
    // (set_placement_audit): how far the stored origin sits from the origin meant in doubles, the
    // radial part and the whole distance in metres.
    const core::Vec3 core_anchor = to_core(anchor);
    const bool audit = placement_audit_.load();
    std::vector<double> rounding;
    const double m_per_unit = planet_km * 1000.0;

    for (const ActiveKey &ak : active) {
        const float *sp = ak.source.ptr();
        buf.clear();
        buf.reserve(static_cast<size_t>(ak.count * 16));
        const float reach_xy = std::hypot(std::max(std::fabs(ak.model.position.x), std::fabs(ak.model.position.x + ak.model.size.x)),
                                          std::max(std::fabs(ak.model.position.z), std::fabs(ak.model.position.z + ak.model.size.z)));
        const bool is_bank_stones = ak.key.begins_with("bank_stones/");
        const float sink = (ak.broad || is_bank_stones) ? 0.30f : 0.08f;

        for (int64_t j = 0; j < ak.count; ++j) {
            const Vector3 &p = points[at];
            const Vector3 &up = gdirs[at];
            const bool wet = elevations[at] < dry_m || shore_rejected[at];
            ++at;
            if (wet) continue;
            const float *m = sp + j * 16;
            Transform3D xf = transform_from_buf(m);
            const float scale = xf.basis.get_column(0).length();
            const float reach = reach_xy * scale * static_cast<float>(planet_km);
            if (!ak.reeds && has_rmask && rmask->clearance_dir(p) < reach + 0.02f) continue;
            xf.origin = p - up * (scale * sink);
            const AABB bounds = xf.xform(ak.model);
            if (occupied.overlaps(bounds)) continue;
            occupied.add(0, bounds);
            tile_box = !has_box ? bounds : tile_box.merge(bounds);
            has_box = true;
            const size_t prev = buf.size();
            buf.resize(prev + 16);
            std::memcpy(buf.data() + prev, m, 16 * sizeof(float));
            const core::Vec3 d = core::normalize(to_core(up));
            const core::Vec3 meant = placed[at - 1] - d * (static_cast<double>(scale) * sink);
            const Vector3 local = to_godot(meant - core_anchor);
            buf[prev + 3] = local.x;
            buf[prev + 7] = local.y;
            buf[prev + 11] = local.z;
            if (audit) {
                const core::Vec3 e = core_anchor + to_core(local) - meant;
                rounding.push_back(core::dot(e, d) * m_per_unit);
                rounding.push_back(core::length(e) * m_per_unit);
            }
        }
        PackedFloat32Array res;
        res.resize(static_cast<int64_t>(buf.size()));
        if (!buf.empty()) std::memcpy(res.ptrw(), buf.data(), buf.size() * sizeof(float));
        out_items[ak.key] = res;
    }

    out["items"] = out_items;
    out["bounds"] = has_box ? tile_box : AABB();
    if (audit) {
        PackedFloat64Array rounded;
        rounded.resize(static_cast<int64_t>(rounding.size()));
        if (!rounding.empty()) std::memcpy(rounded.ptrw(), rounding.data(), rounding.size() * sizeof(double));
        out["rounding"] = rounded;
    }
    return out;
}

Dictionary SimCore::scenery_filter_clearances(const AABB &tile_bounds, const PackedStringArray &keys,
                                              const PackedVector3Array &bound_pos, const PackedVector3Array &bound_size,
                                              const Dictionary &items_in, const Vector3 &anchor) const {
    Dictionary out;
    std::shared_ptr<const ClearanceMirror> solids, roads;
    std::shared_ptr<const TownGround> towns;
    std::shared_ptr<const std::vector<std::pair<Vector3, float>>> kept;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        solids = solid_clearance_;
        roads = road_clearance_;
        towns = town_ground_;
        kept = kept_clear_;
    }
    const bool has_box = tile_bounds.size != Vector3();
    std::vector<std::pair<Vector3, float>> bare;  // those near this tile
    if (kept && has_box)
        for (const auto &c : *kept)
            if (tile_bounds.grow(c.second).has_point(c.first * tile_bounds.get_center().length())) bare.push_back(c);
    const auto kept_clear = [&](const Vector3 &p) {
        const Vector3 d = p.normalized();
        return std::any_of(bare.begin(), bare.end(), [&](const auto &c) { return d.distance_squared_to(c.first) < c.second * c.second; });
    };
    const bool solid_hit = solids && has_box && solids->overlaps(tile_bounds);
    const bool town_hit = towns && has_box && towns->overlaps(tile_bounds);
    const bool road_hit = roads && has_box && roads->overlaps(tile_bounds);
    const bool hit = solid_hit || road_hit || town_hit || !bare.empty();

    const int64_t nk = std::min<int64_t>({keys.size(), bound_pos.size(), bound_size.size()});
    Dictionary result_items;
    Dictionary far_items;
    std::vector<float> filtered_buf;
    std::vector<float> thin_buf;

    for (int64_t ki = 0; ki < nk; ++ki) {
        const String key = keys[ki];
        if (!items_in.has(key)) continue;
        const PackedFloat32Array source = items_in[key];
        const int64_t cnt = source.size() / 16;
        const float *sp = source.ptr();

        PackedFloat32Array active_buf = source;
        if (hit) {
            const AABB model(bound_pos[ki], bound_size[ki]);
            filtered_buf.clear();
            filtered_buf.reserve(static_cast<size_t>(cnt * 16));
            for (int64_t j = 0; j < cnt; ++j) {
                const float *m = sp + j * 16;
                Transform3D xf = transform_from_buf(m);
                xf.origin += anchor;  // the clearances are in planet space; the tile's origins about its anchor
                const AABB box = xf.xform(model);
                if ((solid_hit && solids->overlaps(box)) || (road_hit && roads->overlaps(box)) ||
                    (town_hit && towns->overlaps(box)) || (!bare.empty() && kept_clear(xf.origin)))
                    continue;
                const size_t prev = filtered_buf.size();
                filtered_buf.resize(prev + 16);
                std::memcpy(filtered_buf.data() + prev, m, 16 * sizeof(float));
            }
            PackedFloat32Array f;
            f.resize(static_cast<int64_t>(filtered_buf.size()));
            if (!filtered_buf.empty()) std::memcpy(f.ptrw(), filtered_buf.data(), filtered_buf.size() * sizeof(float));
            result_items[key] = f;
            active_buf = f;
        }
        if (key.begins_with("tree_")) {
            const int64_t acnt = active_buf.size() / 16;
            const float *ap = active_buf.ptr();
            thin_buf.clear();
            thin_buf.reserve(static_cast<size_t>(acnt * 8));
            for (int64_t j = 0; j < acnt; ++j) {
                const float *m = ap + j * 16;
                if (fposmod_f(m[14] * 7.31f + 0.19f, 1.0f) <= 0.5f) {
                    const size_t prev = thin_buf.size();
                    thin_buf.resize(prev + 16);
                    std::memcpy(thin_buf.data() + prev, m, 16 * sizeof(float));
                }
            }
            PackedFloat32Array tf;
            tf.resize(static_cast<int64_t>(thin_buf.size()));
            if (!thin_buf.empty()) std::memcpy(tf.ptrw(), thin_buf.data(), thin_buf.size() * sizeof(float));
            far_items[key] = tf;
        }
    }

    out["items"] = hit ? result_items : items_in;
    out["far"] = far_items;
    out["filtered"] = hit;
    return out;
}

PackedFloat32Array SimCore::offset_instances(const PackedFloat32Array &buffer, const Vector3 &offset) {
    PackedFloat32Array out = buffer;
    float *w = out.ptrw();
    for (int64_t i = 0; i + 16 <= out.size(); i += 16) {
        w[i + 3] += offset.x;
        w[i + 7] += offset.y;
        w[i + 11] += offset.z;
    }
    return out;
}

int SimCore::upload_place_multimesh(const Ref<MultiMesh> &mm, const Array &buffers, const PackedVector3Array &offsets) {
    if (mm.is_null()) return 0;
    int64_t total_floats = 0;
    const int64_t nb = buffers.size();
    for (int64_t i = 0; i < nb; ++i) {
        const PackedFloat32Array arr = buffers[i];
        total_floats += arr.size();
    }
    const int64_t count = total_floats / 16;
    if (mm->get_instance_count() != count) mm->set_instance_count(count);
    if (count == 0) return 0;
    const int64_t want = count * 16;
    if (place_upload_scratch_.size() != want) place_upload_scratch_.resize(want);
    float *dst = place_upload_scratch_.ptrw();
    int64_t off = 0;
    for (int64_t i = 0; i < nb; ++i) {
        const PackedFloat32Array arr = buffers[i];
        const int64_t sz = arr.size();
        if (sz > 0 && off + sz <= want) {
            std::memcpy(dst + off, arr.ptr(), static_cast<size_t>(sz) * sizeof(float));
            if (i < offsets.size() && offsets[i] != Vector3()) {
                const Vector3 d = offsets[i];
                for (int64_t k = off; k + 16 <= off + sz; k += 16) {
                    dst[k + 3] += d.x;
                    dst[k + 7] += d.y;
                    dst[k + 11] += d.z;
                }
            }
            off += sz;
        }
    }
    mm->set_buffer(place_upload_scratch_);
    return static_cast<int>(count);
}

Array SimCore::merge_road_meshes(const Array &geos, const PackedVector3Array &offsets) {
    Array out;
    const int64_t n = geos.size();
    if (n <= 0) return out;
    int64_t total_verts = 0;
    for (int64_t i = 0; i < n; ++i) {
        const Array geo = geos[i];
        if (geo.size() < 4) continue;
        const PackedVector3Array v = geo[0];
        total_verts += v.size();
    }
    if (total_verts <= 0) return out;
    PackedVector3Array verts, norms;
    PackedVector2Array uvs;
    PackedColorArray cols;
    verts.resize(total_verts);
    norms.resize(total_verts);
    uvs.resize(total_verts);
    cols.resize(total_verts);
    Vector3 *wv = verts.ptrw();
    Vector3 *wn = norms.ptrw();
    Vector2 *wu = uvs.ptrw();
    Color *wc = cols.ptrw();
    const Vector3 *off_ptr = offsets.ptr();
    const int64_t n_off = offsets.size();
    int64_t dst = 0;
    for (int64_t i = 0; i < n; ++i) {
        const Array geo = geos[i];
        if (geo.size() < 4) continue;
        const PackedVector3Array gv = geo[0];
        const int64_t sz = gv.size();
        if (sz <= 0 || dst + sz > total_verts) continue;
        const PackedVector3Array gn = geo[1];
        const PackedVector2Array gu = geo[2];
        const PackedColorArray gc = geo[3];
        const Vector3 *sv = gv.ptr();
        const Vector3 off = (i < n_off) ? off_ptr[i] : Vector3();
        if (off == Vector3()) {
            std::memcpy(wv + dst, sv, static_cast<size_t>(sz) * sizeof(Vector3));
        } else {
            for (int64_t k = 0; k < sz; ++k) {
                wv[dst + k] = sv[k] + off;
            }
        }
        if (gn.size() == sz) std::memcpy(wn + dst, gn.ptr(), static_cast<size_t>(sz) * sizeof(Vector3));
        if (gu.size() == sz) std::memcpy(wu + dst, gu.ptr(), static_cast<size_t>(sz) * sizeof(Vector2));
        if (gc.size() == sz) std::memcpy(wc + dst, gc.ptr(), static_cast<size_t>(sz) * sizeof(Color));
        dst += sz;
    }
    if (dst < total_verts) {
        verts.resize(dst);
        norms.resize(dst);
        uvs.resize(dst);
        cols.resize(dst);
    }
    out.resize(Mesh::ARRAY_MAX);
    out[Mesh::ARRAY_VERTEX] = verts;
    out[Mesh::ARRAY_NORMAL] = norms;
    out[Mesh::ARRAY_TEX_UV] = uvs;
    out[Mesh::ARRAY_COLOR] = cols;
    return out;
}

void SimCore::sync_place_chunk_index(const PackedInt32Array &key_tier_bits, const PackedInt32Array &chunk_ids,
                                     const PackedVector3Array &centres, const PackedFloat32Array &radii,
                                     const PackedInt32Array &tier_masks, const PackedByteArray &flags,
                                     const PackedInt32Array &chunk_key_starts, const PackedInt32Array &chunk_keys) {
    PlaceBandIndex &pb = place_bands_;
    const int32_t kcount = static_cast<int32_t>(key_tier_bits.size());
    if (kcount != pb.key_count) {
        pb.key_count = kcount;
        pb.key_tier_bit.assign(key_tier_bits.ptr(), key_tier_bits.ptr() + kcount);
        pb.prev_mid_sig.assign(static_cast<size_t>(kcount), 0ull);
        pb.prev_near_sig.assign(static_cast<size_t>(kcount), 0ull);
        pb.mid_buckets.resize(static_cast<size_t>(kcount));
        pb.near_buckets.resize(static_cast<size_t>(kcount));
    } else if (kcount > 0) {
        std::memcpy(pb.key_tier_bit.data(), key_tier_bits.ptr(), static_cast<size_t>(kcount) * sizeof(int32_t));
    }
    const int64_t n = std::min<int64_t>({chunk_ids.size(), centres.size(), radii.size(), tier_masks.size(), flags.size()});
    pb.chunk_ids.assign(chunk_ids.ptr(), chunk_ids.ptr() + n);
    pb.centres.assign(centres.ptr(), centres.ptr() + n);
    pb.radii.assign(radii.ptr(), radii.ptr() + n);
    pb.tier_masks.assign(tier_masks.ptr(), tier_masks.ptr() + n);
    pb.flags.assign(flags.ptr(), flags.ptr() + n);
    pb.chunk_key_starts.assign(chunk_key_starts.ptr(), chunk_key_starts.ptr() + chunk_key_starts.size());
    pb.chunk_keys.assign(chunk_keys.ptr(), chunk_keys.ptr() + chunk_keys.size());
}

void SimCore::reset_place_band_sigs(bool clear_all) {
    PlaceBandIndex &pb = place_bands_;
    std::fill(pb.prev_mid_sig.begin(), pb.prev_mid_sig.end(), 0ull);
    std::fill(pb.prev_near_sig.begin(), pb.prev_near_sig.end(), 0ull);
    if (clear_all) {
        pb.chunk_ids.clear();
        pb.centres.clear();
        pb.radii.clear();
        pb.tier_masks.clear();
        pb.flags.clear();
        pb.chunk_key_starts.clear();
        pb.chunk_keys.clear();
        pb.prev_mid.clear();
        pb.prev_near.clear();
    }
}

Dictionary SimCore::assign_place_bands(const Array &planes, const Vector3 &eye, double turn_margin, double planet_km,
                                       const PackedFloat32Array &limits_km, const PackedFloat32Array &lod0_in_km,
                                       const PackedFloat32Array &lod0_out_km, const PackedFloat32Array &lod1_min_km,
                                       double near_road_km, bool force, bool initial) {
    Dictionary out;
    PlaceBandIndex &pb = place_bands_;
    const size_t n = pb.chunk_ids.size();
    const int64_t tcount = std::min<int64_t>({limits_km.size(), lod0_in_km.size(), lod0_out_km.size(), lod1_min_km.size()});
    std::vector<Plane> ps;
    ps.reserve(static_cast<size_t>(planes.size()));
    for (int64_t k = 0; k < planes.size(); ++k) {
        if (planes[k].get_type() == Variant::PLANE) ps.push_back(planes[k]);
    }

    const float *lim = limits_km.ptr();
    const float *in_lim = lod0_in_km.ptr();
    const float *out_lim = lod0_out_km.ptr();
    const float *min_lim = lod1_min_km.ptr();
    float max_lim_km = 0.0f;
    for (int64_t t = 0; t < tcount; ++t) max_lim_km = std::max(max_lim_km, lim[t]);

    std::unordered_map<int32_t, int32_t> mid_map;
    std::unordered_map<int32_t, int32_t> near_map;
    mid_map.reserve(256);
    near_map.reserve(256);
    std::vector<std::pair<int32_t, int32_t>> mid_list;
    std::vector<std::pair<int32_t, int32_t>> near_list;
    std::vector<int32_t> road_indices;
    mid_list.reserve(256);
    near_list.reserve(256);
    road_indices.reserve(128);

    double min_town_d = std::numeric_limits<double>::infinity();
    double min_road_d = std::numeric_limits<double>::infinity();

    for (size_t i = 0; i < n; ++i) {
        const int32_t avail = pb.tier_masks[i];
        if (avail == 0) continue;
        const int32_t id = pb.chunk_ids[i];
        const bool was_mid = !initial && pb.prev_mid.find(id) != pb.prev_mid.end();
        const bool was_near = !initial && pb.prev_near.find(id) != pb.prev_near.end();
        const bool was_in = was_mid || was_near;
        const Vector3 &c = pb.centres[i];
        const double r = static_cast<double>(pb.radii[i]);
        const double dist = eye.distance_to(c);
        const double near_km = std::max(0.0, dist - r) * planet_km;
        const double lim_scale = was_in ? 1.12 : 1.0;
        if (near_km > static_cast<double>(max_lim_km) * lim_scale) continue;
        int32_t mask = 0;
        for (int64_t t = 0; t < tcount; ++t) {
            if ((avail & (1 << t)) && near_km <= static_cast<double>(lim[t]) * lim_scale) mask |= (1 << t);
        }
        if (mask == 0) continue;
        // Hysteresis on frustum membership prevents MultiMesh buffer churn during camera orbits
        // (GPU frustum clipping handles the small extra margin cheaply while eliminating per-frame uploads).
        const bool keep_orbit_ring = was_in && near_km <= 95.0;
        if (!keep_orbit_ring) {
            const double extra_margin = was_in ? 0.55 : 0.14;
            const double margin = r + dist * (turn_margin + extra_margin);
            bool inside = true;
            for (const Plane &pl : ps) {
                if (pl.distance_to(c) > margin) {
                    inside = false;
                    break;
                }
            }
            if (!inside) continue;
        }

        const uint8_t fl = pb.flags[i];
        if ((fl & 2u) != 0 && near_km <= near_road_km) {
            road_indices.push_back(static_cast<int32_t>(i));
        }
        if ((fl & 1u) != 0) {
            if (near_km < min_road_d) min_road_d = near_km;
        } else {
            if (near_km < min_town_d) min_town_d = near_km;
        }

        const double ch_diam_km = r * 2.0 * planet_km;
        int32_t near_mask = 0;
        int32_t mid_mask = 0;
        for (int64_t t = 0; t < tcount; ++t) {
            const int32_t bit = 1 << t;
            if ((mask & bit) == 0) continue;
            if (near_km <= static_cast<double>(was_near ? out_lim[t] : in_lim[t])) near_mask |= bit;
            if (near_km + ch_diam_km >= static_cast<double>(min_lim[t])) mid_mask |= bit;
        }
        if (mid_mask != 0) {
            mid_map.emplace(id, mid_mask);
            mid_list.emplace_back(static_cast<int32_t>(i), mid_mask);
        }
        if (near_mask != 0) {
            near_map.emplace(id, near_mask);
            near_list.emplace_back(static_cast<int32_t>(i), near_mask);
        }
    }

    const bool mid_changed = force || initial || (mid_map != pb.prev_mid);
    const bool near_changed = force || initial || (near_map != pb.prev_near);

    out["min_town_d"] = min_town_d;
    out["min_road_d"] = min_road_d;
    out["mid_changed"] = mid_changed;
    out["near_changed"] = near_changed;
    if (!mid_changed && !near_changed) {
        return out;
    }

    if (mid_changed) pb.prev_mid = std::move(mid_map);
    if (near_changed) pb.prev_near = std::move(near_map);

    if (initial) {
        std::fill(pb.prev_mid_sig.begin(), pb.prev_mid_sig.end(), 0ull);
        std::fill(pb.prev_near_sig.begin(), pb.prev_near_sig.end(), 0ull);
    }

    const size_t kc = static_cast<size_t>(pb.key_count);
    const size_t n_starts = pb.chunk_key_starts.size();
    const size_t n_ckeys = pb.chunk_keys.size();

    auto build_dirty = [&](const std::vector<std::pair<int32_t, int32_t>> &list,
                           std::vector<std::vector<int32_t>> &buckets,
                           std::vector<uint64_t> &prev_sigs,
                           PackedInt32Array &dirty_keys_out,
                           Array &dirty_chunks_out) {
        for (size_t k = 0; k < kc; ++k) buckets[k].clear();
        for (const auto &entry : list) {
            const size_t ci = static_cast<size_t>(entry.first);
            const int32_t mask = entry.second;
            if (ci + 1 >= n_starts) continue;
            const int32_t kb = pb.chunk_key_starts[ci];
            const int32_t ke = pb.chunk_key_starts[ci + 1];
            for (int32_t p = kb; p < ke && static_cast<size_t>(p) < n_ckeys; ++p) {
                const int32_t kid = pb.chunk_keys[static_cast<size_t>(p)];
                if (kid < 0 || static_cast<size_t>(kid) >= kc) continue;
                if ((mask & pb.key_tier_bit[static_cast<size_t>(kid)]) == 0) continue;
                buckets[static_cast<size_t>(kid)].push_back(entry.first);
            }
        }
        std::vector<int32_t> dkeys;
        dkeys.reserve(64);
        for (size_t k = 0; k < kc; ++k) {
            const auto &b = buckets[k];
            uint64_t sig = 1ull;  // sentinel for empty list (distinct from 0 = never-uploaded)
            if (!b.empty()) {
                uint64_t h = static_cast<uint64_t>(pb.chunk_ids[static_cast<size_t>(b[0])]) * 1000003ull;
                for (size_t j = 1; j < b.size(); ++j) {
                    h = h * 31ull + static_cast<uint64_t>(pb.chunk_ids[static_cast<size_t>(b[j])]);
                }
                sig = (h ^ (static_cast<uint64_t>(b.size()) << 40)) | 2ull;
            }
            if (sig == prev_sigs[k]) continue;
            prev_sigs[k] = sig;
            dkeys.push_back(static_cast<int32_t>(k));
            PackedInt32Array arr;
            arr.resize(static_cast<int64_t>(b.size()));
            if (!b.empty()) std::memcpy(arr.ptrw(), b.data(), b.size() * sizeof(int32_t));
            dirty_chunks_out.push_back(arr);
        }
        dirty_keys_out.resize(static_cast<int64_t>(dkeys.size()));
        if (!dkeys.empty()) std::memcpy(dirty_keys_out.ptrw(), dkeys.data(), dkeys.size() * sizeof(int32_t));
    };

    if (mid_changed) {
        PackedInt32Array dmk;
        Array dmc;
        build_dirty(mid_list, pb.mid_buckets, pb.prev_mid_sig, dmk, dmc);
        out["dirty_mid_keys"] = dmk;
        out["dirty_mid_chunks"] = dmc;
        PackedInt32Array ridx;
        ridx.resize(static_cast<int64_t>(road_indices.size()));
        if (!road_indices.empty()) std::memcpy(ridx.ptrw(), road_indices.data(), road_indices.size() * sizeof(int32_t));
        out["road_indices"] = ridx;
        PackedInt32Array mids;
        mids.resize(static_cast<int64_t>(mid_list.size()));
        int32_t *mw = mids.ptrw();
        for (size_t i = 0; i < mid_list.size(); ++i) mw[i] = pb.chunk_ids[static_cast<size_t>(mid_list[i].first)];
        out["mid_ids"] = mids;
    }
    if (near_changed) {
        PackedInt32Array dnk;
        Array dnc;
        build_dirty(near_list, pb.near_buckets, pb.prev_near_sig, dnk, dnc);
        out["dirty_near_keys"] = dnk;
        out["dirty_near_chunks"] = dnc;
        PackedInt32Array nids;
        nids.resize(static_cast<int64_t>(near_list.size()));
        int32_t *nw = nids.ptrw();
        for (size_t i = 0; i < near_list.size(); ++i) nw[i] = pb.chunk_ids[static_cast<size_t>(near_list[i].first)];
        out["near_ids"] = nids;
    }
    return out;
}

namespace {

inline uint32_t glyph_hash(int64_t a, int64_t b, int64_t c) {
    int64_t x = (a * 73856093LL) ^ (b * 19349663LL) ^ (c * 83492791LL);
    x = ((x ^ (x >> 13)) * 1274126177LL) & 0xFFFFFFFFLL;
    x = (x ^ (x >> 16)) & 0xFFFFFFFFLL;
    return static_cast<uint32_t>((static_cast<uint64_t>(x) * 2246822519ULL) & 0xFFFFFFFFULL);
}

inline uint64_t pack_2d_cell(int32_t x, int32_t y) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32) | static_cast<uint32_t>(y);
}

}  // namespace

Dictionary SimCore::build_map_glyphs(int level, const Vector3 &center, double rho, double planet_km) const {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    std::shared_ptr<const RiverMaskMirror> rmask;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rmask = river_mask_;
    }
    const size_t need_cells = s.grid ? static_cast<size_t>(s.grid->cell_count()) : 0;
    if (!s.has_planet || !s.grid || s.elevation.size() < need_cells || s.climate.biome.size() < need_cells ||
        s.climate.annual_temperature_c.size() < need_cells ||
        s.climate.annual_precipitation_mm.size() < need_cells || s.climate.ice.size() < need_cells) {
        out["count"] = 0;
        out["buffer"] = PackedFloat32Array();
        return out;
    }

    constexpr double kS0Km = 2.0;
    constexpr double kStep = 1.4142135;
    constexpr double kPerScreen = 22.0;
    constexpr size_t kMaxNodes = 9000;
    constexpr uint32_t kGlyphVariants = 3;  // as drawn in the atlas (tools/map_atlas.py GLYPH_VARIANTS)
    constexpr float kSizeMul[12] = {0.95f, 1.0f, 1.0f, 1.15f, 1.15f, 0.85f, 1.2f, 0.95f, 0.85f, 1.05f, 1.15f, 0.85f};
    constexpr float kSymSize[8] = {0.0125f, 0.016f, 0.021f, 0.030f, 0.043f, 0.058f, 0.021f, 0.0165f};
    const double pkm = std::max(planet_km, 1.0);
    const Vector3 c_norm = center.length_squared() > 1e-12f ? center.normalized() : Vector3(0, 1, 0);

    // 1. Make lattice nodes inside disc `rho` around `center`.
    const double spacing = kS0Km * std::pow(kStep, level);
    const double s_ang = spacing / pkm;
    const double lat_c = std::asin(std::clamp(static_cast<double>(c_norm.y), -1.0, 1.0));
    const double lon_c = std::atan2(static_cast<double>(c_norm.z), static_cast<double>(c_norm.x));
    const double max_lat = 86.0 * (core::kPi / 180.0);
    const int i0 = static_cast<int>(std::floor((lat_c - rho) / s_ang));
    const int i1 = static_cast<int>(std::ceil((lat_c + rho) / s_ang));

    std::vector<Vector3> nodes;
    nodes.reserve(2048);
    for (int i = i0; i <= i1 && nodes.size() < kMaxNodes; ++i) {
        const double lat = (static_cast<double>(i) + 0.5) * s_ang;
        if (std::abs(lat) > max_lat) continue;
        const double cl = std::cos(lat);
        const int n_ring = std::max(static_cast<int>(std::llround(core::kTwoPi * cl / s_ang)), 1);
        const double dlon = core::kTwoPi / static_cast<double>(n_ring);
        const double span = rho / std::max(cl, 0.05);
        int j0 = static_cast<int>(std::floor((lon_c - span) / dlon));
        int j1 = static_cast<int>(std::ceil((lon_c + span) / dlon));
        if (j1 - j0 > n_ring) {
            j0 = 0;
            j1 = n_ring - 1;
        }
        for (int j = j0; j <= j1; ++j) {
            int jm = j % n_ring;
            if (jm < 0) jm += n_ring;
            const uint32_t h = glyph_hash(level, i, jm);
            const double lat_n = lat + ((static_cast<double>(h & 0xFFu) / 255.0) - 0.5) * 0.9 * s_ang;
            const double lon_n =
                (static_cast<double>(j) + ((static_cast<double>((h >> 8) & 0xFFu) / 255.0) - 0.5) * 0.9 + 0.5) *
                dlon;
            const double cn = std::cos(lat_n);
            const Vector3 dir(static_cast<float>(cn * std::cos(lon_n)), static_cast<float>(std::sin(lat_n)),
                              static_cast<float>(cn * std::sin(lon_n)));
            if (static_cast<double>(dir.angle_to(c_norm)) <= rho) {
                nodes.push_back(dir);
                if (nodes.size() >= kMaxNodes) break;
            }
        }
    }

    if (nodes.empty()) {
        out["count"] = 0;
        out["buffer"] = PackedFloat32Array();
        return out;
    }

    // 2. Frame & settlement avoidance buckets + used land lookup.
    Vector3 f_up, f_north, f_east;
    frame_at(c_norm, f_up, f_north, f_east);
    const double bucket = spacing * 1.5;
    std::unordered_map<uint64_t, std::vector<Vector3>> avoid;
    const int n_cells = s.grid->cell_count();
    for (size_t gi = 0; gi < s.society.groups.size(); ++gi) {
        const core::Group &g = s.society.groups[gi];
        if (g.cell < 0 || g.cell >= n_cells) continue;
        const Vector3 dir = to_godot(s.grid->center(g.cell)).normalized();
        if (static_cast<double>(dir.angle_to(c_norm)) > rho + 0.02) continue;
        int sym_cell = 2;
        if (g.survival.home == core::Home::Band) {
            sym_cell = 7;
        } else if (g.survival.home == core::Home::Camp || g.way == core::Way::Herding) {
            sym_cell = 6;
        } else {
            const int lvl = gi < s.settlement_levels.size() ? s.settlement_levels[gi] : 2;
            sym_cell = std::clamp(lvl, 0, 5);
        }
        const float clear =
            static_cast<float>((0.5 * static_cast<double>(kSymSize[sym_cell]) * kPerScreen + 0.55) * spacing);
        const Vector2 p(dir.dot(f_east) * static_cast<float>(pkm), dir.dot(f_north) * static_cast<float>(pkm));
        const int32_t kx = static_cast<int32_t>(std::floor(p.x / bucket));
        const int32_t ky = static_cast<int32_t>(std::floor(p.y / bucket));
        avoid[pack_2d_cell(kx, ky)].push_back(Vector3(p.x, p.y, clear));
    }

    std::vector<uint8_t> used_cell(static_cast<size_t>(n_cells), 0);
    for (const int32_t lc : s.society.land.cell) {
        if (lc >= 0 && lc < n_cells) used_cell[static_cast<size_t>(lc)] = 1;
    }

    // 3. Classify all lattice nodes in parallel.
    struct GlyphEmit {
        uint8_t keep = 0;
        uint8_t glyph = 0;
        uint8_t variant = 0;
        float height_m = 0.0f;
        float scale = 0.0f;
    };
    const size_t n_nodes = nodes.size();
    std::vector<GlyphEmit> emits(n_nodes);
    const double R = s.params.radius_km;
    const double sea = s.params.ocean_level_m;
    const bool has_rmask = rmask && !rmask->is_empty();
    const float river_clear_req = static_cast<float>(0.34 * spacing);
    const float spacing_r = static_cast<float>(s_ang);

    auto pick_glyph = [](int biome, float elev, float temp, float rain, float ice, float h, float r1, float r2,
                         bool used, int &out_glyph, float &out_scale) -> bool {
        if (h < -30.0f) {
            if (r1 < 0.035f) {
                out_glyph = 10;  // WAVES
                out_scale = 0.75f + 0.25f * r2;
                return true;
            }
            return false;
        }
        if (h < 0.0f) return false;
        if (h >= 1350.0f || elev >= 1500.0f) {
            if (r1 < 0.4f) {
                const bool snow = ice > 0.3f || (temp - 6.5e-3f * std::max(h - elev, 0.0f)) < -3.0f;
                out_glyph = snow ? 4 : 3;  // SNOW_PEAK : PEAK
                out_scale = 0.85f + 0.55f * std::clamp((std::max(h, elev) - 1350.0f) / 2600.0f, 0.0f, 1.0f);
                return true;
            }
            return false;
        }
        if (h >= 520.0f && elev >= 380.0f && biome != 10 && biome != 6) {
            if (r1 < 0.2f) {
                out_glyph = 5;  // HILLS
                out_scale = 0.9f + 0.25f * r2;
                return true;
            }
            return false;
        }
        if (h < 10.0f && rain > 650.0f &&
            (biome == 7 || biome == 8 || biome == 11 || biome == 12 || biome == 13 || biome == 14) && r2 < 0.55f &&
            r1 < 0.6f) {
            out_glyph = 7;  // MARSH
            out_scale = 0.9f + 0.2f * r1;
            return true;
        }
        auto pick_tree = [&](int glyph) -> bool {
            float dens = 0.5f;
            if (biome == 4) dens = 1.05f;
            else if (biome == 8) dens = 0.95f;
            else if (biome == 9 || biome == 14) dens = 1.2f;
            else if (biome == 13) dens = 0.9f;
            const float p = std::clamp(dens * 0.8f, 0.0f, 0.92f) * (used ? 0.4f : 1.0f);
            if (r1 < p) {
                out_glyph = glyph;
                out_scale = 0.85f + 0.3f * r2;
                return true;
            }
            return false;
        };
        switch (biome) {
            case 4:
            case 9:
                return pick_tree(0);  // CONIFER
            case 8:
            case 13:
                return pick_tree(1);  // BROADLEAF
            case 14: {
                if (pick_tree(1)) {
                    if (r2 > 0.62f) out_glyph = 2;  // PALM
                    return true;
                }
                return false;
            }
            case 11:
                if (r1 < 0.26f) { out_glyph = 8; out_scale = 0.8f + 0.4f * r2; return true; }
                return false;
            case 12:
                if (r1 < 0.2f) { out_glyph = 9; out_scale = 0.8f + 0.4f * r2; return true; }
                if (r1 < 0.36f) { out_glyph = 11; out_scale = 0.9f; return true; }
                return false;
            case 7:
                if (r1 < (used ? 0.1f : 0.2f)) { out_glyph = 11; out_scale = 0.8f + 0.4f * r2; return true; }
                return false;
            case 3:
                if (r1 < 0.16f) { out_glyph = 11; out_scale = 0.7f + 0.3f * r2; return true; }
                return false;
            case 10:
                if (r1 < 0.5f) { out_glyph = 6; out_scale = 0.9f + 0.3f * r2; return true; }
                return false;
            case 6:
                if (r1 < 0.28f) { out_glyph = 6; out_scale = 0.85f + 0.25f * r2; return true; }
                return false;
            case 5:
                if (r1 < 0.08f) { out_glyph = 11; out_scale = 0.7f; return true; }
                return false;
            default:
                return false;
        }
    };

    core::parallel_for(
        static_cast<int>(n_nodes), core::parallel_threads(),
        [&](int begin, int end) {
            for (int i = begin; i < end; ++i) {
                const Vector3 &dir = nodes[static_cast<size_t>(i)];
                const core::Vec3 cv = core::normalize(to_core(dir));
                const int cid = s.grid->cell_at(cv);
                if (cid < 0 || cid >= n_cells) continue;
                const float h = static_cast<float>(core::region_height_m(*s.grid, s.elevation, s.config.seed, R, cv, 1.0, s.fine.get()) - sea);
                const uint32_t hh = glyph_hash(level, i, 7);
                const float r1 = static_cast<float>(hh & 0xFFFFu) / 65535.0f;
                const float r2 = static_cast<float>((hh >> 16) & 0xFFFFu) / 65535.0f;
                const int biome = static_cast<int>(s.climate.biome[static_cast<size_t>(cid)]);
                const float elev = s.elevation[static_cast<size_t>(cid)];
                const float temp = s.climate.annual_temperature_c[static_cast<size_t>(cid)];
                const float rain = s.climate.annual_precipitation_mm[static_cast<size_t>(cid)];
                const float ice = s.climate.ice[static_cast<size_t>(cid)];
                int glyph = -1;
                float gscale = 0.0f;
                if (!pick_glyph(biome, elev, temp, rain, ice, h, r1, r2, used_cell[static_cast<size_t>(cid)] != 0, glyph,
                                gscale))
                    continue;

                const Vector2 p(dir.dot(f_east) * static_cast<float>(pkm), dir.dot(f_north) * static_cast<float>(pkm));
                const int32_t kx = static_cast<int32_t>(std::floor(p.x / bucket));
                const int32_t ky = static_cast<int32_t>(std::floor(p.y / bucket));
                bool blocked = false;
                for (int dx = -1; dx <= 1 && !blocked; ++dx) {
                    for (int dy = -1; dy <= 1 && !blocked; ++dy) {
                        const auto it = avoid.find(pack_2d_cell(kx + dx, ky + dy));
                        if (it == avoid.end()) continue;
                        for (const Vector3 &e : it->second) {
                            if (Vector2(e.x, e.y).distance_to(p) < e.z) {
                                blocked = true;
                                break;
                            }
                        }
                    }
                }
                if (blocked) continue;
                if (glyph < 10 && has_rmask && rmask->clearance_dir(dir) < river_clear_req) continue;

                GlyphEmit &ge = emits[static_cast<size_t>(i)];
                ge.keep = 1;
                ge.glyph = static_cast<uint8_t>(glyph);
                ge.variant = static_cast<uint8_t>((hh >> 8) % kGlyphVariants);
                ge.height_m = h;
                ge.scale = gscale;
            }
        },
        128);

    size_t kept = 0;
    for (const GlyphEmit &ge : emits) kept += ge.keep;
    PackedFloat32Array buf;
    buf.resize(static_cast<int64_t>(kept) * 20);
    float *w = buf.ptrw();
    size_t oi = 0;
    for (size_t i = 0; i < n_nodes; ++i) {
        const GlyphEmit &ge = emits[i];
        if (!ge.keep) continue;
        const Vector3 &dir = nodes[i];
        float *o = w + oi * 20;
        std::memset(o, 0, 20 * sizeof(float));
        o[0] = 1.0f;
        o[5] = 1.0f;
        o[10] = 1.0f;
        o[3] = dir.x;
        o[7] = dir.y;
        o[11] = dir.z;
        o[12] = dir.x;
        o[13] = dir.y;
        o[14] = dir.z;
        o[15] = 1.0f;
        o[16] = spacing_r * kSizeMul[ge.glyph] * ge.scale;
        o[17] = static_cast<float>(ge.glyph);
        o[18] = ge.height_m;
        o[19] = static_cast<float>(ge.variant);
        ++oi;
    }

    out["count"] = static_cast<int>(kept);
    out["buffer"] = buf;
    return out;
}
