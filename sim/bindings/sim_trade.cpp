#include "sim_core.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/mesh.hpp>

#include "societas/sim/settlements.h"
#include "societas/sim/region.h"
#include "societas/util/parallel.h"

using namespace godot;
namespace core = societas;

namespace societas_bindings {

namespace {

inline int64_t hash_pair(int a, int b) {
    uint64_t h = (static_cast<uint64_t>(a) * 73856093ULL) ^ (static_cast<uint64_t>(b) * 19349663ULL) ^ 0x5bd1e995ULL;
    h = (h ^ (h >> 13)) * 1274126177LL;
    h = h ^ (h >> 16);
    return h & 0xFFFFLL;
}

inline float g_hash(int a, int b) { return static_cast<float>(hash_pair(a, b)) / 65535.0f; }

inline float smoothstep01(float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

inline int traffic_count(double amount, int most) {
    if (amount < 1.0) return 0;
    return std::clamp(static_cast<int>(std::llround(std::log1p(amount) / std::log(10.0) * 1.5)) - 1, 1, most);
}

inline float fposmod_f(float x, float y) {
    float r = std::fmod(x, y);
    if (r < 0.0f) r += y;
    return r;
}

// The pose at `x` along the path, in planet space. With `local`, also its origin less `anchor`,
// interpolated about the anchor: in planet space float32 steps 0.4 m, so a mover would jump along.
Transform3D on_path(const std::vector<Vector3> &pts, float x, float size, bool back, float lane_offset_world,
                    float lift_factor, const Vector3 &anchor = Vector3(), Vector3 *local = nullptr) {
    const int max_k = static_cast<int>(pts.size()) - 2;
    const int k = std::clamp(static_cast<int>(x), 0, max_k);
    const float t = x - static_cast<float>(k);
    Vector3 p = pts[static_cast<size_t>(k)].lerp(pts[static_cast<size_t>(k + 1)], t);
    Vector3 pl = (pts[static_cast<size_t>(k)] - anchor).lerp(pts[static_cast<size_t>(k + 1)] - anchor, t);
    const Vector3 up = p.normalized();
    Vector3 fwd = pts[static_cast<size_t>(k + 1)] - pts[static_cast<size_t>(k)];
    if (back) fwd = -fwd;
    fwd = fwd - up * fwd.dot(up);
    fwd.normalize();
    if (fwd.length_squared() < 1e-8f) fwd = up.cross(Vector3(0, 1, 0)).normalized();
    const Vector3 right = fwd.cross(up).normalized();
    if (lane_offset_world != 0.0f) {
        p += right * lane_offset_world;
        pl += right * lane_offset_world;
    }
    if (local) *local = pl + up * (size * lift_factor);
    Basis basis;
    basis.set_column(0, right * size);
    basis.set_column(1, up * size);
    basis.set_column(2, -fwd * size);
    return Transform3D(basis, p + up * (size * lift_factor));
}

bool includes_frustum(const std::vector<Plane> &planes, const Vector3 &cp, const Vector3 &centre, double radius,
                      double turn_margin) {
    const double margin = radius + static_cast<double>(cp.distance_to(centre)) * turn_margin;
    for (const Plane &pl : planes)
        if (pl.distance_to(centre) > margin) return false;
    return true;
}

inline Vector2 closest_point_on_segment_2d(const Vector2 &p, const Vector2 &a, const Vector2 &b) {
    const Vector2 ab = b - a;
    const float len2 = ab.length_squared();
    if (len2 <= 0.0f) return a;
    const float t = std::clamp((p - a).dot(ab) / len2, 0.0f, 1.0f);
    return a + ab * t;
}

inline float dist2_segment_segment_2d(const Vector2 &p1, const Vector2 &q1, const Vector2 &p2, const Vector2 &q2) {
    const Vector2 d1 = q1 - p1;
    const Vector2 d2 = q2 - p2;
    const Vector2 r = p1 - p2;
    const float a = d1.dot(d1);
    const float e = d2.dot(d2);
    const float f = d2.dot(r);
    float s = 0.0f, t = 0.0f;
    if (a <= 1e-12f && e <= 1e-12f) return p1.distance_squared_to(p2);
    if (a <= 1e-12f) {
        s = 0.0f;
        t = std::clamp(f / e, 0.0f, 1.0f);
    } else {
        const float c = d1.dot(r);
        if (e <= 1e-12f) {
            t = 0.0f;
            s = std::clamp(-c / a, 0.0f, 1.0f);
        } else {
            const float b = d1.dot(d2);
            const float denom = a * e - b * b;
            if (denom != 0.0f)
                s = std::clamp((b * f - c * e) / denom, 0.0f, 1.0f);
            else
                s = 0.0f;
            t = (b * s + f) / e;
            if (t < 0.0f) {
                t = 0.0f;
                s = std::clamp(-c / a, 0.0f, 1.0f);
            } else if (t > 1.0f) {
                t = 1.0f;
                s = std::clamp((b - c) / a, 0.0f, 1.0f);
            }
        }
    }
    const Vector2 c1 = p1 + d1 * s;
    const Vector2 c2 = p2 + d2 * t;
    return c1.distance_squared_to(c2);
}

inline bool point_in_quad_2d(const Vector2 &pt, const Vector2 corners[4]) {
    int pos = 0, neg = 0;
    for (int i = 0; i < 4; ++i) {
        const Vector2 &a = corners[i];
        const Vector2 &b = corners[(i + 1) & 3];
        const float cr = (b.x - a.x) * (pt.y - a.y) - (b.y - a.y) * (pt.x - a.x);
        if (cr > 0.0f) ++pos;
        if (cr < 0.0f) ++neg;
        if (pos > 0 && neg > 0) return false;
    }
    return true;
}

const Color kGoodColours[15] = {
    Color(0.97f, 0.80f, 0.36f),
    Color(0.80f, 0.56f, 0.38f),
    Color(0.56f, 0.80f, 0.96f),
    Color(0.78f, 0.76f, 0.86f),
    Color(0.47f, 0.72f, 0.36f),
    Color(0.78f, 0.92f, 0.46f),
    Color(0xbc / 255.0f, 0x77 / 255.0f, 0x51 / 255.0f),
    Color(0xa0 / 255.0f, 0x4b / 255.0f, 0x32 / 255.0f),
    Color(0xef / 255.0f, 0xe8 / 255.0f, 0xc9 / 255.0f),
    Color(0x75 / 255.0f, 0x86 / 255.0f, 0xa2 / 255.0f),
    Color(0xc6 / 255.0f, 0xd6 / 255.0f, 0xec / 255.0f),
    Color(0xff / 255.0f, 0xc4 / 255.0f, 0x51 / 255.0f),
    Color(0x49 / 255.0f, 0x45 / 255.0f, 0x46 / 255.0f),
    Color(0xe8 / 255.0f, 0xdc / 255.0f, 0x43 / 255.0f),
    Color(0.7f, 0.7f, 0.7f),
};
const Color kSeaColour(0.80f, 0.92f, 1.0f);
const Color kClosedColour(0.75f, 0.70f, 0.66f);
constexpr float kRestAlpha = 0.38f;
constexpr int kBoatsMax = 48;
constexpr int kBoatsRoute = 6;
constexpr int kDotsMax = 80;
constexpr int kDotsRoute = 6;
constexpr int kRiverBoatsMax = 32;
constexpr float kModelBoatM = 14.0f;
constexpr float kKmPerM = 0.001f;  // SceneryAssets.KM_PER_M

struct MMInstance {
    Transform3D xf;
    Color extra;  // color or custom
};

void upload_mm(const Ref<MultiMesh> &mm, const std::vector<MMInstance> &items, bool is_custom_val,
               PackedFloat32Array &scratch) {
    if (mm.is_null()) return;
    const int64_t count = static_cast<int64_t>(items.size());
    if (count == 0) {
        if (mm->get_instance_count() != 0) mm->set_instance_count(0);
        return;
    }
    const bool use_col = mm->is_using_colors();
    const bool use_cust = mm->is_using_custom_data();
    const int64_t stride = 12 + (use_col ? 4 : 0) + (use_cust ? 4 : 0);
    if (mm->get_instance_count() != count) mm->set_instance_count(count);
    if (scratch.size() != count * stride) scratch.resize(count * stride);
    float *w = scratch.ptrw();
    for (int64_t i = 0; i < count; ++i) {
        const Transform3D &xf = items[static_cast<size_t>(i)].xf;
        const Color &ex = items[static_cast<size_t>(i)].extra;
        float *o = w + i * stride;
        o[0] = xf.basis.rows[0].x;
        o[1] = xf.basis.rows[0].y;
        o[2] = xf.basis.rows[0].z;
        o[3] = xf.origin.x;
        o[4] = xf.basis.rows[1].x;
        o[5] = xf.basis.rows[1].y;
        o[6] = xf.basis.rows[1].z;
        o[7] = xf.origin.y;
        o[8] = xf.basis.rows[2].x;
        o[9] = xf.basis.rows[2].y;
        o[10] = xf.basis.rows[2].z;
        o[11] = xf.origin.z;
        int64_t off = 12;
        if (use_col) {
            const Color col = is_custom_val ? Color(1, 1, 1, 1) : ex;
            o[off + 0] = col.r;
            o[off + 1] = col.g;
            o[off + 2] = col.b;
            o[off + 3] = col.a;
            off += 4;
        }
        if (use_cust) {
            o[off + 0] = ex.r;
            o[off + 1] = ex.g;
            o[off + 2] = ex.b;
            o[off + 3] = ex.a;
        }
    }
    mm->set_buffer(scratch);
}

void build_footprint_dirs(const Transform3D &xf, const AABB &model, std::vector<core::Vec3> &out) {
    out.clear();
    out.reserve(5);
    const real_t xs[2] = {model.position.x, model.position.x + model.size.x};
    const real_t zs[2] = {model.position.z, model.position.z + model.size.z};
    const real_t y = model.position.y;
    for (int xi = 0; xi < 2; ++xi)
        for (int zi = 0; zi < 2; ++zi)
            out.push_back(core::normalize(to_core(xf.xform(Vector3(xs[xi], y, zs[zi])))));
    const Vector3 ctr = model.get_center();
    out.push_back(core::normalize(to_core(xf.xform(Vector3(ctr.x, 0.0f, ctr.z)))));
}

}  // namespace

void RiverMaskMirror::rebuild(int64_t new_serial, const Vector3 &centre, double new_planet_km,
                              const PackedFloat32Array &seg_floats, const PackedVector3Array &style_vec) {
    up = centre.normalized();
    Vector3 n = Vector3(0, 1, 0) - up * up.dot(Vector3(0, 1, 0));
    if (n.length() < 1e-5f) n = Vector3(0, 0, -1);
    north = n.normalized();
    east = north.cross(up);
    const int64_t n_seg = seg_floats.size() / 5;
    PackedVector3Array seg_a, seg_b;
    PackedFloat32Array seg_half;
    PackedInt32Array seg_reach;
    seg_a.resize(n_seg);
    seg_b.resize(n_seg);
    seg_half.resize(n_seg);
    seg_reach.resize(n_seg);
    const float *sp = seg_floats.ptr();
    const Vector3 *stp = style_vec.ptr();
    const int64_t n_st = style_vec.size();
    planet_km = std::max(new_planet_km, 1.0);
    for (int64_t k = 0; k < n_seg; ++k) {
        seg_a.set(k, dir_of(Vector2(sp[k * 5 + 0], sp[k * 5 + 1])));
        seg_b.set(k, dir_of(Vector2(sp[k * 5 + 2], sp[k * 5 + 3])));
        seg_half.set(k, sp[k * 5 + 4]);
        seg_reach.set(k, k < n_st ? static_cast<int32_t>(stp[k].x) : -1);
    }
    rebuild_global(new_serial, new_planet_km, seg_a, seg_b, seg_half, seg_reach);
}

void RiverMaskMirror::rebuild_global(int64_t new_serial, double new_planet_km, const PackedVector3Array &seg_a,
                                     const PackedVector3Array &seg_b, const PackedFloat32Array &seg_half,
                                     const PackedInt32Array &seg_reach) {
    const int64_t n_seg = std::min<int64_t>({seg_a.size(), seg_b.size(), seg_half.size()});
    std::vector<Vector3> va(static_cast<size_t>(n_seg));
    std::vector<Vector3> vb(static_cast<size_t>(n_seg));
    std::vector<Vector2> vh(static_cast<size_t>(n_seg));
    std::vector<int32_t> vr(static_cast<size_t>(seg_reach.size()));
    if (n_seg > 0) {
        std::memcpy(va.data(), seg_a.ptr(), static_cast<size_t>(n_seg) * sizeof(Vector3));
        std::memcpy(vb.data(), seg_b.ptr(), static_cast<size_t>(n_seg) * sizeof(Vector3));
        for (int64_t i = 0; i < n_seg; ++i) vh[i] = Vector2(seg_half[i], seg_half[i]);
    }
    if (!vr.empty()) std::memcpy(vr.data(), seg_reach.ptr(), vr.size() * sizeof(int32_t));
    rebuild_global_vecs(new_serial, new_planet_km, va, vb, vh, vr);
}

void RiverMaskMirror::rebuild_global_vecs(int64_t new_serial, double new_planet_km,
                                          const std::vector<Vector3> &seg_a, const std::vector<Vector3> &seg_b,
                                          const std::vector<Vector2> &seg_half, const std::vector<int32_t> &seg_reach) {
    serial = new_serial;
    planet_km = std::max(new_planet_km, 1.0);
    step_world = kCellKm / planet_km;
    const size_t n_seg = std::min({seg_a.size(), seg_b.size(), seg_half.size()});
    segments.resize(n_seg);
    buckets.clear();
    const size_t n_r = seg_reach.size();
    for (size_t k = 0; k < n_seg; ++k) {
        Segment s;
        s.a = seg_a[k].normalized();
        s.b = seg_b[k].normalized();
        s.half_km = seg_half[k];
        s.reach = k < n_r ? seg_reach[k] : -1;
        segments[k] = s;
        const double pad = (static_cast<double>(std::max(s.half_km.x, s.half_km.y)) + kReachKm) / planet_km;
        const int x0 = static_cast<int>(std::floor((std::min(s.a.x, s.b.x) - pad) / step_world));
        const int x1 = static_cast<int>(std::floor((std::max(s.a.x, s.b.x) + pad) / step_world));
        const int y0 = static_cast<int>(std::floor((std::min(s.a.y, s.b.y) - pad) / step_world));
        const int y1 = static_cast<int>(std::floor((std::max(s.a.y, s.b.y) + pad) / step_world));
        const int z0 = static_cast<int>(std::floor((std::min(s.a.z, s.b.z) - pad) / step_world));
        const int z1 = static_cast<int>(std::floor((std::max(s.a.z, s.b.z) + pad) / step_world));
        for (int x = x0; x <= x1; ++x)
            for (int y = y0; y <= y1; ++y)
                for (int z = z0; z <= z1; ++z)
                    buckets[pack_cell(x, y, z)].push_back(static_cast<int32_t>(k));
    }
}

Vector2 RiverMaskMirror::local_of(const Vector3 &dir) const {
    const Vector3 d = dir.normalized();
    const Vector2 t(d.dot(east), d.dot(north));
    const float s = t.length();
    if (s < 1e-9f) return Vector2(0, 0);
    return t * (std::atan2(s, d.dot(up)) * static_cast<float>(planet_km) / s);
}

Vector3 RiverMaskMirror::dir_of(const Vector2 &p) const {
    const float r = p.length();
    if (r < 1e-6f) return up;
    const float a = r / static_cast<float>(planet_km);
    return (up * std::cos(a) + (east * p.x + north * p.y) * (std::sin(a) / r)).normalized();
}

RiverMaskMirror::NearestDirHit RiverMaskMirror::nearest_dir(const Vector3 &dir) const {
    NearestDirHit out;
    const Vector3 p = dir.normalized();
    out.middle = p;
    if (segments.empty() || step_world <= 1e-12) return out;
    const int cx = static_cast<int>(std::floor(static_cast<double>(p.x) / step_world));
    const int cy = static_cast<int>(std::floor(static_cast<double>(p.y) / step_world));
    const int cz = static_cast<int>(std::floor(static_cast<double>(p.z) / step_world));
    const auto it = buckets.find(pack_cell(cx, cy, cz));
    if (it == buckets.end()) return out;
    for (const int32_t idx : it->second) {
        const Segment &s = segments[static_cast<size_t>(idx)];
        const Vector3 ab = s.b - s.a;
        const float ab2 = ab.length_squared();
        const float t = ab2 > 1e-16f ? std::clamp((p - s.a).dot(ab) / ab2, 0.0f, 1.0f) : 0.0f;
        const Vector3 q = (s.a + ab * t).normalized();
        const float dist_pq = static_cast<float>(std::atan2(p.cross(q).length(), p.dot(q)) * planet_km);
        const float half = s.half_km.x + t * (s.half_km.y - s.half_km.x);
        const float d = dist_pq - half;
        if (d < out.dist) {
            out.dist = d;
            out.middle = q;
            out.bed_m = s.start_m + double(t) * (s.end_m - s.start_m);
            out.half_km = half;
            out.reach = s.reach;
            Vector3 away = p - q * p.dot(q);
            if (away.length_squared() > 1e-14f) {
                out.away = away.normalized();
            } else {
                const Vector3 tang = q.cross(ab);
                out.away = tang.length_squared() > 1e-14f ? tang.normalized() : Vector3(0, 1, 0).cross(q).normalized();
            }
        }
    }
    return out;
}

bool RiverMaskMirror::covers_footprint_dir(const Vector3 *corners, int count, float margin) const {
    if (segments.empty() || count < 3) return false;
    Vector3 centre_acc;
    for (int i = 0; i < count; ++i) centre_acc += corners[i];
    const Vector3 u = centre_acc.normalized();
    Vector3 n = Vector3(0, 1, 0) - u * u.y;
    if (n.length_squared() < 1e-10f) n = Vector3(0, 0, -1);
    n = n.normalized();
    const Vector3 e = n.cross(u);
    auto to2d = [&](const Vector3 &d) -> Vector2 {
        return Vector2(d.dot(e), d.dot(n)) * static_cast<float>(planet_km);
    };
    Vector2 c2[4];
    for (int k = 0; k < 4; ++k) c2[k] = to2d(corners[std::min(k, count - 1)].normalized());
    const Vector2 centre2 = (c2[0] + c2[2]) * 0.5f;
    const float reach = std::max(centre2.distance_to(c2[0]), centre2.distance_to(c2[1])) + margin;
    const float gap = clearance_dir(u);
    if (gap <= margin) return true;
    if (reach <= static_cast<float>(kReachKm) && gap > reach) return false;

    Vector3 lo = corners[0].normalized(), hi = lo;
    for (int k = 1; k < count; ++k) {
        const Vector3 v = corners[k].normalized();
        lo = Vector3(std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z));
        hi = Vector3(std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z));
    }
    const double pad = (static_cast<double>(margin) + kReachKm) / planet_km;
    const int x0 = static_cast<int>(std::floor((lo.x - pad) / step_world));
    const int x1 = static_cast<int>(std::floor((hi.x + pad) / step_world));
    const int y0 = static_cast<int>(std::floor((lo.y - pad) / step_world));
    const int y1 = static_cast<int>(std::floor((hi.y + pad) / step_world));
    const int z0 = static_cast<int>(std::floor((lo.z - pad) / step_world));
    const int z1 = static_cast<int>(std::floor((hi.z + pad) / step_world));
    std::vector<int32_t> seen;
    seen.reserve(32);
    for (int x = x0; x <= x1; ++x) {
        for (int y = y0; y <= y1; ++y) {
            for (int z = z0; z <= z1; ++z) {
                const auto it = buckets.find(pack_cell(x, y, z));
                if (it == buckets.end()) continue;
                for (const int32_t idx : it->second) {
                    if (std::find(seen.begin(), seen.end(), idx) != seen.end()) continue;
                    seen.push_back(idx);
                    const Segment &s = segments[static_cast<size_t>(idx)];
                    const Vector2 a = to2d(s.a), b = to2d(s.b);
                    const float width = std::max(s.half_km.x, s.half_km.y) + margin;
                    if (point_in_quad_2d(a, c2) || point_in_quad_2d(b, c2)) return true;
                    const float w2 = width * width;
                    for (int k = 0; k < 4; ++k) {
                        if (dist2_segment_segment_2d(a, b, c2[k], c2[(k + 1) & 3]) <= w2) return true;
                    }
                }
            }
        }
    }
    return false;
}

Vector3 RiverMaskMirror::pushed_dir(const Vector3 &dir, float margin_km) const {
    Vector3 at = dir.normalized();
    const double inv_r = 1.0 / std::max(planet_km, 1.0);
    for (int step = 0; step < 4; ++step) {
        const NearestDirHit n = nearest_dir(at);
        if (n.dist >= margin_km) break;
        const float shift = (margin_km - n.dist + 0.05f) * static_cast<float>(inv_r);
        at = (at + n.away * shift).normalized();
    }
    return at;
}

std::vector<Vector3> RiverMaskMirror::banks_dir(const Vector3 &dir, float margin_km) const {
    const Vector3 p = dir.normalized();
    const NearestDirHit n = nearest_dir(p);
    if (n.dist >= margin_km) return {p};
    const double inv_r = 1.0 / std::max(planet_km, 1.0);
    const float off = (n.half_km + margin_km + 0.05f) * static_cast<float>(inv_r);
    const Vector3 a = pushed_dir((n.middle + n.away * off).normalized(), margin_km);
    const Vector3 b = pushed_dir((n.middle - n.away * off).normalized(), margin_km);
    if (p.distance_squared_to(b) < p.distance_squared_to(a)) return {b, a};
    return {a, b};
}

void ClearanceMirror::reset(int64_t new_serial, double new_step) {
    serial = new_serial;
    step = new_step > 1e-12 ? new_step : 1.0;
    entries.clear();
    buckets.clear();
    dirty_keys.clear();
}

void ClearanceMirror::fast_reset(int64_t new_serial, double new_step) {
    serial = new_serial;
    const double s = new_step > 1e-12 ? new_step : 1.0;
    entries.clear();
    if (std::fabs(s - step) > 1e-12) {
        step = s;
        buckets.clear();
        dirty_keys.clear();
        return;
    }
    for (const uint64_t k : dirty_keys) {
        if (auto it = buckets.find(k); it != buckets.end()) it->second.clear();
    }
    dirty_keys.clear();
}

void ClearanceMirror::add(int32_t id, const AABB &box) {
    const int32_t idx = static_cast<int32_t>(entries.size());
    entries.push_back(Entry{id, box});
    const Vector3 end = box.position + box.size;
    const int x0 = static_cast<int>(std::floor(box.position.x / step));
    const int y0 = static_cast<int>(std::floor(box.position.y / step));
    const int z0 = static_cast<int>(std::floor(box.position.z / step));
    const int x1 = static_cast<int>(std::floor(end.x / step));
    const int y1 = static_cast<int>(std::floor(end.y / step));
    const int z1 = static_cast<int>(std::floor(end.z / step));
    for (int x = x0; x <= x1; ++x)
        for (int y = y0; y <= y1; ++y)
            for (int z = z0; z <= z1; ++z) {
                const uint64_t k = pack_cell(x, y, z);
                auto &vec = buckets[k];
                if (vec.empty()) dirty_keys.push_back(k);
                vec.push_back(idx);
            }
}

void ClearanceMirror::rebuild(int64_t new_serial, double new_step, const PackedVector3Array &mins,
                              const PackedVector3Array &sizes) {
    reset(new_serial, new_step);
    const int64_t n = std::min(mins.size(), sizes.size());
    entries.reserve(static_cast<size_t>(n));
    const Vector3 *mp = mins.ptr();
    const Vector3 *sp = sizes.ptr();
    for (int64_t i = 0; i < n; ++i) add(static_cast<int32_t>(i), AABB(mp[i], sp[i]));
}

bool ClearanceMirror::overlaps(const AABB &box) const {
    if (entries.empty()) return false;
    const Vector3 end = box.position + box.size;
    const int x0 = static_cast<int>(std::floor(box.position.x / step));
    const int y0 = static_cast<int>(std::floor(box.position.y / step));
    const int z0 = static_cast<int>(std::floor(box.position.z / step));
    const int x1 = static_cast<int>(std::floor(end.x / step));
    const int y1 = static_cast<int>(std::floor(end.y / step));
    const int z1 = static_cast<int>(std::floor(end.z / step));
    for (int x = x0; x <= x1; ++x)
        for (int y = y0; y <= y1; ++y)
            for (int z = z0; z <= z1; ++z) {
                const auto it = buckets.find(pack_cell(x, y, z));
                if (it == buckets.end() || it->second.empty()) continue;
                for (const int32_t idx : it->second)
                    if (box.intersects(entries[static_cast<size_t>(idx)].box)) return true;
            }
    return false;
}

RiverCoursesCache::EdgeKey RiverCoursesCache::make_key(const Vector3 &a, const Vector3 &b) {
    const Vector3 an = a.normalized();
    const Vector3 bn = b.normalized();
    return EdgeKey{
        static_cast<int64_t>(std::llround(static_cast<double>(an.x) * 100000.0)),
        static_cast<int64_t>(std::llround(static_cast<double>(an.y) * 100000.0)),
        static_cast<int64_t>(std::llround(static_cast<double>(an.z) * 100000.0)),
        static_cast<int64_t>(std::llround(static_cast<double>(bn.x) * 100000.0)),
        static_cast<int64_t>(std::llround(static_cast<double>(bn.y) * 100000.0)),
        static_cast<int64_t>(std::llround(static_cast<double>(bn.z) * 100000.0)),
    };
}

bool RiverCoursesCache::find_path(const Vector3 &a, const Vector3 &b, const std::vector<uint8_t> *passages,
                                  std::vector<Vector3> &out, bool &reversed) const {
    out.clear();
    reversed = false;
    if (auto it = by_endpoints.find(make_key(a, b)); it != by_endpoints.end()) {
        const size_t idx = it->second;
        const uint8_t pas = (passages && idx < passages->size()) ? (*passages)[idx] : 0;
        if (pas == 3 || pas == 4) {  // RiverPassage::OPEN (3), RiverPassage::LAKE (4)
            out = edges[idx].points;
            return !out.empty();
        }
        return false;
    }
    if (auto it = by_endpoints.find(make_key(b, a)); it != by_endpoints.end()) {
        const size_t idx = it->second;
        const uint8_t pas = (passages && idx < passages->size()) ? (*passages)[idx] : 0;
        if (pas == 3 || pas == 4) {
            out = edges[idx].points;
            std::reverse(out.begin(), out.end());
            reversed = true;
            return !out.empty();
        }
        return false;
    }
    return false;
}

}  // namespace societas_bindings

using namespace societas_bindings;

void SimCore::sync_river_mask(int64_t serial, const Vector3 &centre, double planet_km,
                              const PackedFloat32Array &seg_floats, const PackedVector3Array &style_vec) {
    auto next = std::make_shared<RiverMaskMirror>();
    next->rebuild(serial, centre, planet_km, seg_floats, style_vec);
    std::lock_guard<std::mutex> lock(spatial_mu_);
    river_mask_ = std::move(next);
}

void SimCore::sync_river_mask_global(int64_t serial, double planet_km, const PackedVector3Array &seg_a,
                                     const PackedVector3Array &seg_b, const PackedFloat32Array &seg_half,
                                     const PackedInt32Array &seg_reach) {
    auto next = std::make_shared<RiverMaskMirror>();
    next->rebuild_global(serial, planet_km, seg_a, seg_b, seg_half, seg_reach);
    std::lock_guard<std::mutex> lock(spatial_mu_);
    river_mask_ = std::move(next);
}

double SimCore::river_clearance(const Vector3 &dir) const {
    std::shared_ptr<const RiverMaskMirror> rmask;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rmask = river_mask_;
    }
    if (!rmask || rmask->is_empty()) return RiverMaskMirror::kFar;
    return static_cast<double>(rmask->clearance_dir(dir));
}

Array SimCore::river_nearest(const Vector3 &dir) const {
    Array out;
    std::shared_ptr<const RiverMaskMirror> rmask;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rmask = river_mask_;
    }
    if (!rmask || rmask->is_empty()) {
        out.push_back(RiverMaskMirror::kFar);
        out.push_back(Vector3());
        out.push_back(dir.normalized());
        out.push_back(0.0);
        out.push_back(-1);
        return out;
    }
    const auto hit = rmask->nearest_dir(dir);
    out.push_back(static_cast<double>(hit.dist));
    out.push_back(hit.away);
    out.push_back(hit.middle);
    out.push_back(static_cast<double>(hit.half_km));
    out.push_back(static_cast<int>(hit.reach));
    return out;
}

PackedVector3Array SimCore::river_banks(const Vector3 &dir, double margin_km) const {
    PackedVector3Array out;
    std::shared_ptr<const RiverMaskMirror> rmask;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rmask = river_mask_;
    }
    if (!rmask || rmask->is_empty()) {
        out.push_back(dir.normalized());
        return out;
    }
    const auto res = rmask->banks_dir(dir, static_cast<float>(margin_km));
    out.resize(static_cast<int64_t>(res.size()));
    for (size_t i = 0; i < res.size(); ++i) out.set(static_cast<int64_t>(i), res[i]);
    return out;
}

bool SimCore::river_covers_footprint(const PackedVector3Array &corners, double margin_km) const {
    if (corners.size() < 3) return false;
    std::shared_ptr<const RiverMaskMirror> rmask;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rmask = river_mask_;
    }
    if (!rmask || rmask->is_empty()) return false;
    return rmask->covers_footprint_dir(corners.ptr(), static_cast<int>(corners.size()), static_cast<float>(margin_km));
}

void SimCore::sync_river_courses(int64_t geo_serial, int64_t passage_serial, const PackedVector3Array &from_dirs,
                                 const PackedVector3Array &to_dirs, const PackedVector3Array &points_flat,
                                 const PackedInt32Array &course_starts, const PackedByteArray &passages) {
    auto next = std::make_shared<RiverCoursesCache>();
    next->geometry_serial = geo_serial;
    auto next_pas = std::make_shared<std::vector<uint8_t>>();
    const int64_t n = std::min<int64_t>({from_dirs.size(), to_dirs.size(), course_starts.size() - 1});
    if (n > 0) {
        next->edges.resize(static_cast<size_t>(n));
        next_pas->resize(static_cast<size_t>(n), 0);
        next->by_endpoints.reserve(static_cast<size_t>(n) * 2);
        const Vector3 *fp = from_dirs.ptr();
        const Vector3 *tp = to_dirs.ptr();
        const Vector3 *pp = points_flat.ptr();
        const int32_t *sp = course_starts.ptr();
        const uint8_t *pas = passages.ptr();
        const int64_t np = passages.size();
        const int64_t npts = points_flat.size();
        for (int64_t i = 0; i < n; ++i) {
            RiverCoursesCache::CourseEdge &e = next->edges[static_cast<size_t>(i)];
            e.from = fp[i];
            e.to = tp[i];
            e.reach_index = static_cast<int32_t>(i);
            (*next_pas)[static_cast<size_t>(i)] = i < np ? pas[i] : 0;
            const int32_t b = std::clamp<int32_t>(sp[i], 0, static_cast<int32_t>(npts));
            const int32_t end = std::clamp<int32_t>(sp[i + 1], b, static_cast<int32_t>(npts));
            e.points.assign(pp + b, pp + end);
            next->by_endpoints[RiverCoursesCache::make_key(e.from, e.to)] = static_cast<size_t>(i);
        }
    }
    std::lock_guard<std::mutex> lock(spatial_mu_);
    river_courses_ = std::move(next);
    river_passages_ = std::move(next_pas);
    river_passage_serial_ = passage_serial;
}

namespace {

inline float smoothstep_f(float e0, float e1, float x) {
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline Vector2 local_of_frame(const Vector3 &dir, const Vector3 &up, const Vector3 &north, const Vector3 &east,
                              double planet_km) {
    const Vector3 d = dir.normalized();
    const Vector2 t(d.dot(east), d.dot(north));
    const float s = t.length();
    if (s < 1e-9f) return Vector2(0.0f, 0.0f);
    return t * (std::atan2(s, d.dot(up)) * static_cast<float>(planet_km) / s);
}

inline Vector3 dir_of_frame(const Vector2 &p, const Vector3 &up, const Vector3 &north, const Vector3 &east,
                            double planet_km) {
    const float r = p.length();
    if (r < 1e-6f) return up;
    const float a = r / static_cast<float>(planet_km);
    return (up * std::cos(a) + (east * p.x + north * p.y) * (std::sin(a) / r)).normalized();
}

inline float river_width_km(float flow_km3) {
    return 0.024f * std::sqrt(std::max(flow_km3, 1.5f));
}

inline float course_slope(const Vector2 &direction, const Vector2 &forward, const Vector2 &side) {
    return std::clamp(direction.dot(side) / std::max(0.45f, direction.dot(forward)), -0.85f, 0.85f);
}

inline Vector2 course_point(const Vector2 &a, const Vector2 &axis, float axis_len, const Vector2 &side, float t,
                            float s0, float s1, float amplitude, float cycles, float phase) {
    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kTau = 6.28318530717958647692f;
    const float u = 1.0f - t;
    const float join = axis_len * t * u * (s0 * u - s1 * t);
    const float env = std::sin(kPi * t);
    const float bends = std::sin(kTau * cycles * t + phase) + 0.22f * std::sin(kTau * (cycles + 1.0f) * t - phase);
    return a + axis * t + side * (join + amplitude * env * env * bends);
}

template <class Sample>
void refine_course(std::vector<Vector2> &out, const Sample &sample, float t0, float t1,
                   Vector2 p0, Vector2 p1, float error, int depth) {
    if (depth < 6) {
        const float tm = (t0 + t1) * 0.5f;
        const Vector2 mid = sample(tm);
        const Vector2 q1 = sample(t0 + (t1 - t0) * 0.25f);
        const Vector2 q3 = sample(t0 + (t1 - t0) * 0.75f);
        const float d_mid = mid.distance_to(p0.lerp(p1, 0.5f));
        const float d_q1 = q1.distance_to(p0.lerp(p1, 0.25f));
        const float d_q3 = q3.distance_to(p0.lerp(p1, 0.75f));
        if (std::max(d_mid, std::max(d_q1, d_q3)) > error) {
            refine_course(out, sample, t0, tm, p0, mid, error, depth + 1);
            refine_course(out, sample, tm, t1, mid, p1, error, depth + 1);
            return;
        }
    }
    out.push_back(p1);
}

void meander_course(const Vector2 &a, const Vector2 &b, const Vector2 &start, const Vector2 &finish, float half_km,
                    float phase, float grade_m_per_km, bool world_surface, std::vector<Vector2> &out) {
    out.clear();
    const Vector2 axis = b - a;
    const float length = axis.length();
    if (length < 0.001f) {
        out.push_back(a);
        out.push_back(b);
        return;
    }
    const Vector2 forward = axis / length;
    const Vector2 side(forward.y, -forward.x);  // Godot Vector2.orthogonal()
    const float s0 = course_slope(start, forward, side);
    const float s1 = course_slope(finish, forward, side);
    const float width_km = half_km * 2.0f;
    float amplitude = std::min(length * 0.15f, std::clamp(width_km * 10.0f, 0.35f, 6.5f));
    amplitude *= (0.45f + 0.55f * (1.0f - smoothstep_f(1.0f, 14.0f, grade_m_per_km)));
    amplitude *= 0.83f + 0.17f * std::sin(phase * 0.73f);
    const float wavelength = std::clamp(width_km * 300.0f, 18.0f, 53.0f);
    const float cycles = std::clamp(length / wavelength + 0.32f * std::sin(phase * 1.58f), 0.65f, 7.0f);
    // A second scale of bends within the floodplain. Limit the number of
    // segments on long reaches and leave small streams on the coarse course.
    const float strength = world_surface ? smoothstep_f(0.045f, 0.095f, width_km) : 0.0f;
    const float waves = strength > 0 ? std::min(18.0f, length / std::clamp(width_km * 29, 3.1f, 9.0f)) : 0;
    const auto sample = [&](float t) {
        Vector2 centre = course_point(a, axis, length, side, t, s0, s1, amplitude, cycles, phase);
        if (waves > 0) {
            const float angle = 6.2831853f * waves * t;
            const float bend = std::sin(angle + phase + 0.94f * std::sin(angle * 0.43f - phase))
                             + 0.31f * std::sin(angle * 1.69f - phase);
            // Preserve position and tangent at confluences and crossings.
            const float fade = smoothstep_f(0, 1.7f, std::min(t, 1 - t) * length);
            centre += side * (strength * fade * amplitude * 0.15f * bend);
        }
        return centre;
    };
    const float error = std::max(0.008f, half_km * 0.12f);
    out.push_back(a);
    const int parts = std::max(4, static_cast<int>(std::ceil(std::max(cycles * 6.0f, waves * 4.0f))));
    for (int i = 0; i < parts; ++i) {
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(parts);
        const Vector2 p1 = (i == parts - 1) ? b : sample(t1);
        refine_course(out, sample, static_cast<float>(i) / parts, t1, out.back(), p1, error, 0);
    }
}

Dictionary prepare_river_gpu_window_from(const CachedRiverSphere &sphere, const Vector3 &cam_target, double planet_km,
                                         double window_km) {
    constexpr float kShaderCellKm = 6.0f;
    constexpr float kCellKm = 12.0f;
    constexpr float kShaderPadKm = 2.6f;
    constexpr int kDataWidth = 512;

    Dictionary out;
    const Vector3 up = cam_target.length_squared() > 1e-12f ? cam_target.normalized() : Vector3(0, 1, 0);
    Vector3 north = Vector3(0, 1, 0) - up * up.y;
    if (north.length() < 1e-5f) north = Vector3(0, 0, -1);
    north.normalize();
    const Vector3 east = north.cross(up);

    const double pkm = std::max(planet_km, 1.0);
    const float cos_lim = static_cast<float>(std::cos(std::clamp(window_km / pkm, 0.01, core::kPi * 0.85)));

    const size_t total = std::min({sphere.seg_a.size(), sphere.seg_b.size(), sphere.seg_half.size(), sphere.seg_style.size()});
    std::vector<float> local_segs;
    std::vector<Vector3> local_styles;
    std::vector<float> width_deltas;
    float min_x = 1e30f, min_y = 1e30f, max_x = -1e30f, max_y = -1e30f;

    for (size_t i = 0; i < total; ++i) {
        const Vector3 &va = sphere.seg_a[i];
        const Vector3 &vb = sphere.seg_b[i];
        if (va.dot(up) < cos_lim && vb.dot(up) < cos_lim) continue;
        const Vector2 a = local_of_frame(va, up, north, east, pkm);
        const Vector2 b = local_of_frame(vb, up, north, east, pkm);
        const Vector2 radii = sphere.seg_half[i];
        const float half_km = std::max(radii.x, radii.y);
        width_deltas.push_back(radii.y - radii.x);
        local_segs.push_back(a.x);
        local_segs.push_back(a.y);
        local_segs.push_back(b.x);
        local_segs.push_back(b.y);
        local_segs.push_back(half_km);
        local_styles.push_back(sphere.seg_style[i]);
        const float pad = half_km * 1.6f + kShaderPadKm;
        min_x = std::min(min_x, std::min(a.x, b.x) - pad);
        max_x = std::max(max_x, std::max(a.x, b.x) + pad);
        min_y = std::min(min_y, std::min(a.y, b.y) - pad);
        max_y = std::max(max_y, std::max(a.y, b.y) + pad);
    }

    const size_t seg_count = local_styles.size();
    if (seg_count == 0) {
        out["empty"] = true;
        out["up"] = up;
        out["east"] = east;
        out["north"] = north;
        out["center"] = up;
        return out;
    }

    const float cell_km = std::clamp(std::max(max_x - min_x, max_y - min_y) / 1024.0f, kShaderCellKm, kCellKm);
    const int box_lo_x = static_cast<int>(std::floor(min_x / cell_km));
    const int box_hi_x = static_cast<int>(std::floor(max_x / cell_km));
    const int box_lo_y = static_cast<int>(std::floor(min_y / cell_km));
    const int box_hi_y = static_cast<int>(std::floor(max_y / cell_km));
    const int box_w = std::max(1, box_hi_x - box_lo_x + 1);
    const int box_h = std::max(1, box_hi_y - box_lo_y + 1);

    const size_t n_box = static_cast<size_t>(box_w) * static_cast<size_t>(box_h);
    std::vector<int32_t> cell_head(n_box, -1);
    std::vector<int32_t> cell_count(n_box, 0);
    std::vector<int32_t> node_next;
    std::vector<int32_t> node_seg;
    node_next.reserve(seg_count * 4);
    node_seg.reserve(seg_count * 4);
    int low_x = std::numeric_limits<int>::max(), low_y = std::numeric_limits<int>::max();
    int high_x = std::numeric_limits<int>::min(), high_y = std::numeric_limits<int>::min();
    // Push in reverse segment index order so traversing head -> next preserves ascending index order.
    for (size_t ri = seg_count; ri > 0; --ri) {
        const size_t i = ri - 1;
        const size_t o = i * 5;
        const float ax = local_segs[o], ay = local_segs[o + 1];
        const float bx = local_segs[o + 2], by = local_segs[o + 3];
        const float half_km = local_segs[o + 4];
        const float pad = half_km * 1.6f + kShaderPadKm;
        const int i0 = std::max(box_lo_x, static_cast<int>(std::floor((std::min(ax, bx) - pad) / cell_km)));
        const int i1 = std::min(box_hi_x, static_cast<int>(std::floor((std::max(ax, bx) + pad) / cell_km)));
        const int j0 = std::max(box_lo_y, static_cast<int>(std::floor((std::min(ay, by) - pad) / cell_km)));
        const int j1 = std::min(box_hi_y, static_cast<int>(std::floor((std::max(ay, by) + pad) / cell_km)));
        for (int cy = j0; cy <= j1; ++cy) {
            for (int cx = i0; cx <= i1; ++cx) {
                const size_t idx = static_cast<size_t>(cy - box_lo_y) * static_cast<size_t>(box_w) +
                                   static_cast<size_t>(cx - box_lo_x);
                const int32_t node = static_cast<int32_t>(node_seg.size());
                node_seg.push_back(static_cast<int32_t>(i));
                node_next.push_back(cell_head[idx]);
                cell_head[idx] = node;
                ++cell_count[idx];
                low_x = std::min(low_x, cx);
                low_y = std::min(low_y, cy);
                high_x = std::max(high_x, cx);
                high_y = std::max(high_y, cy);
            }
        }
    }
    if (low_x > high_x) {
        out["empty"] = true;
        out["up"] = up;
        out["east"] = east;
        out["north"] = north;
        out["center"] = up;
        return out;
    }

    const int size_x = high_x - low_x + 1;
    const int size_y = high_y - low_y + 1;
    Ref<Image> grid_img = Image::create_empty(size_x, size_y, false, Image::FORMAT_RGF);
    float *grid_ptr = reinterpret_cast<float *>(grid_img->ptrw());
    std::memset(grid_ptr, 0, static_cast<size_t>(size_x) * static_cast<size_t>(size_y) * 2 * sizeof(float));

    std::vector<float> data;
    data.reserve(seg_count * 8 + seg_count * 8);
    for (size_t i = 0; i < seg_count; ++i) {
        const size_t o = i * 5;
        data.push_back(local_segs[o]);
        data.push_back(local_segs[o + 1]);
        data.push_back(local_segs[o + 2]);
        data.push_back(local_segs[o + 3]);
        data.push_back(local_segs[o + 4]);
        data.push_back(local_styles[i].x);
        data.push_back(local_styles[i].y);
        data.push_back(local_styles[i].z);
    }

    for (int cy = low_y; cy <= high_y; ++cy) {
        for (int cx = low_x; cx <= high_x; ++cx) {
            const size_t idx = static_cast<size_t>(cy - box_lo_y) * static_cast<size_t>(box_w) +
                               static_cast<size_t>(cx - box_lo_x);
            const int32_t cnt = cell_count[idx];
            if (cnt == 0) continue;
            const size_t at = (static_cast<size_t>(cy - low_y) * static_cast<size_t>(size_x) +
                               static_cast<size_t>(cx - low_x)) *
                              2;
            grid_ptr[at] = static_cast<float>(data.size() / 4);
            grid_ptr[at + 1] = static_cast<float>(cnt);
            for (int32_t node = cell_head[idx]; node >= 0; node = node_next[static_cast<size_t>(node)]) {
                // Keep the larger radius in the bounds. The list entry has a spare
                // channel for the signed change in radius, zero for legacy capsules.
                const int32_t index = node_seg[static_cast<size_t>(node)];
                data.push_back(static_cast<float>(index * 2));
                data.push_back(width_deltas[index]);
                data.push_back(0.0f);
                data.push_back(0.0f);
            }
        }
    }

    const int rows = static_cast<int>((data.size() + kDataWidth * 4 - 1) / (kDataWidth * 4));
    data.resize(static_cast<size_t>(rows) * kDataWidth * 4, 0.0f);
    Ref<Image> segs_img = Image::create_empty(kDataWidth, rows, false, Image::FORMAT_RGBAF);
    std::memcpy(segs_img->ptrw(), data.data(), data.size() * sizeof(float));

    out["empty"] = false;
    out["grid_img"] = grid_img;
    out["segs_img"] = segs_img;
    out["origin"] = Vector2i(low_x, low_y);
    out["cell_km"] = cell_km;
    out["up"] = up;
    out["east"] = east;
    out["north"] = north;
    out["center"] = up;
    return out;
}

}  // namespace

Dictionary SimCore::build_river_geometry(int64_t serial, double planet_km, const Vector3 &cam_target,
                                        double window_km, bool world_surface) {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    auto sphere = std::make_shared<CachedRiverSphere>();
    sphere->serial = serial;
    sphere->planet_km = std::max(planet_km, 1.0);

    if (!s.has_planet || !s.grid) {
        {
            std::lock_guard<std::mutex> lock(spatial_mu_);
            river_sphere_ = sphere;
            river_mask_ = std::make_shared<RiverMaskMirror>();
        }
        out["gpu"] = prepare_river_gpu_window_from(*sphere, cam_target, planet_km, window_km);
        out["reach_count"] = 0;
        out["has_segments"] = false;
        return out;
    }

    const int n_cells = s.grid->cell_count();
    struct ReachSpec {
        int32_t cell = 0;
        int32_t to = 0;
        Vector3 from_dir;
        Vector3 to_dir;
        float flow = 0.0f;
        bool mouth = false;
    };
    std::vector<ReachSpec> reaches;
    reaches.reserve(s.rivers.size());
    for (const auto &r : s.rivers) {
        if (r.cell < 0 || r.cell >= n_cells || r.to < 0 || r.to >= n_cells) continue;
        ReachSpec rs;
        rs.cell = r.cell;
        rs.to = r.to;
        rs.from_dir = to_godot(s.grid->center(r.cell));
        rs.to_dir = to_godot(s.grid->center(r.to));
        rs.flow = r.flow_km3;
        rs.mouth = s.elevation[static_cast<size_t>(r.to)] <= s.society.sea_level_m;
        reaches.push_back(rs);
    }

    const int rcount = static_cast<int>(reaches.size());
    sphere->from_dirs.resize(reaches.size());
    sphere->to_dirs.resize(reaches.size());
    std::vector<int32_t> upstream(static_cast<size_t>(n_cells), -1);
    std::vector<int32_t> downstream(static_cast<size_t>(n_cells), -1);
    for (int i = 0; i < rcount; ++i) {
        const ReachSpec &rs = reaches[static_cast<size_t>(i)];
        sphere->from_dirs[static_cast<size_t>(i)] = rs.from_dir;
        sphere->to_dirs[static_cast<size_t>(i)] = rs.to_dir;
        downstream[static_cast<size_t>(rs.cell)] = i;
        const int32_t prior = upstream[static_cast<size_t>(rs.to)];
        if (prior < 0 || rs.flow > reaches[static_cast<size_t>(prior)].flow) upstream[static_cast<size_t>(rs.to)] = i;
    }

    // Compute per-endpoint detail elevation cleanly (caching by cell so shared nodes compute once).
    std::vector<int32_t> unique_cells;
    std::vector<uint8_t> cell_seen(static_cast<size_t>(n_cells), 0);
    unique_cells.reserve(reaches.size() * 2);
    for (const ReachSpec &rs : reaches) {
        if (!cell_seen[static_cast<size_t>(rs.cell)]) {
            cell_seen[static_cast<size_t>(rs.cell)] = 1;
            unique_cells.push_back(rs.cell);
        }
        if (!cell_seen[static_cast<size_t>(rs.to)]) {
            cell_seen[static_cast<size_t>(rs.to)] = 1;
            unique_cells.push_back(rs.to);
        }
    }
    std::vector<float> cell_height(static_cast<size_t>(n_cells), 0.0f);
    const double R = s.params.radius_km;
    const double sea = s.params.ocean_level_m;
    core::parallel_for(
        static_cast<int>(unique_cells.size()), core::parallel_threads(),
        [&](int begin, int end) {
            for (int idx = begin; idx < end; ++idx) {
                const int32_t cid = unique_cells[static_cast<size_t>(idx)];
                const core::Vec3 v = core::normalize(s.grid->center(cid));
                cell_height[static_cast<size_t>(cid)] =
                    static_cast<float>(core::region_height_m(*s.grid, s.elevation, s.config.seed, R, v, 1.0) - sea);
            }
        },
        64);

    struct ReachOut {
        std::vector<Vector3> course_dirs;
        std::vector<Vector3> seg_a;
        std::vector<Vector3> seg_b;
        std::vector<Vector2> seg_half;
        std::vector<Vector3> seg_style;
    };
    std::vector<ReachOut> per_reach(reaches.size());
    const double pkm = sphere->planet_km;
    core::parallel_for(
        rcount, core::parallel_threads(),
        [&](int begin, int end) {
            std::vector<Vector2> centreline;
            std::vector<Vector3> seg_dirs;
            std::vector<float> spans;
            for (int i = begin; i < end; ++i) {
                const ReachSpec &rs = reaches[static_cast<size_t>(i)];
                const Vector3 &source = rs.from_dir;
                const Vector3 &outlet = rs.to_dir;
                const Vector3 mid_dir = (source + outlet).normalized();
                const Vector3 up = mid_dir;
                Vector3 north = Vector3(0, 1, 0) - up * up.y;
                if (north.length() < 1e-5f) north = Vector3(0, 0, -1);
                north.normalize();
                const Vector3 east = north.cross(up);

                const Vector2 a = local_of_frame(source, up, north, east, pkm);
                const Vector2 b = local_of_frame(outlet, up, north, east, pkm);
                const Vector2 forward = (b - a).normalized();
                Vector2 enter = forward;
                Vector2 leave = forward;
                const int32_t prior = upstream[static_cast<size_t>(rs.cell)];
                const int32_t next_r = downstream[static_cast<size_t>(rs.to)];
                if (prior >= 0) {
                    const Vector2 fp = local_of_frame(reaches[static_cast<size_t>(prior)].from_dir, up, north, east, pkm);
                    enter = ((a - fp).normalized() + forward).normalized();
                }
                if (next_r >= 0) {
                    const int32_t trunk = upstream[static_cast<size_t>(rs.to)];
                    const Vector2 ft = local_of_frame(reaches[static_cast<size_t>(trunk)].from_dir, up, north, east, pkm);
                    const Vector2 nt = local_of_frame(reaches[static_cast<size_t>(next_r)].to_dir, up, north, east, pkm);
                    const Vector2 trunk_dir = (b - ft).normalized();
                    leave = (trunk_dir + (nt - b).normalized()).normalized();
                }
                const bool coast = rs.mouth;
                const Vector3 end_dir = coast ? source.slerp(outlet, 0.5f).normalized() : outlet;
                const float width = river_width_km(rs.flow);
                const float half_km = width * 0.5f;
                const float width_in =
                    prior < 0 ? width * 0.8f : 0.5f * (width + river_width_km(reaches[static_cast<size_t>(prior)].flow));
                const float width_out =
                    coast ? width * 2.0f
                          : (next_r < 0 ? width : 0.5f * (width + river_width_km(reaches[static_cast<size_t>(next_r)].flow)));
                const float phase = source.x * 773.0f + source.z * 439.0f;
                const float grade = std::abs(cell_height[static_cast<size_t>(rs.cell)] -
                                             cell_height[static_cast<size_t>(rs.to)]) /
                                    std::max(1.0f, a.distance_to(b));
                const Vector2 end_2d = local_of_frame(end_dir, up, north, east, pkm);
                meander_course(a, end_2d, enter, coast ? forward : leave, half_km, phase, grade, world_surface, centreline);

                ReachOut &ro = per_reach[static_cast<size_t>(i)];
                ro.course_dirs.resize(centreline.size());
                for (size_t k = 0; k < centreline.size(); ++k)
                    ro.course_dirs[k] = dir_of_frame(centreline[k], up, north, east, pkm);
                ro.course_dirs.front() = source;
                ro.course_dirs.back() = end_dir;

                seg_dirs = ro.course_dirs;
                if (coast) seg_dirs.push_back(outlet);
                double total_len = 0.0;
                spans.resize(seg_dirs.size() > 0 ? seg_dirs.size() - 1 : 0);
                for (size_t k = 0; k + 1 < seg_dirs.size(); ++k) {
                    const float sp = static_cast<float>(seg_dirs[k].angle_to(seg_dirs[k + 1]) * pkm);
                    spans[k] = sp;
                    total_len += sp;
                }
                if (total_len >= 0.001) {
                    // Sample both ends so adjoining segments agree even where
                    // the channel narrows. Ease back to the flow width at nodes.
                    auto radius_at = [&](double distance) {
                        const float t = static_cast<float>(distance / total_len);
                        const float radius = 0.5f * (width_in + (width_out - width_in) * t);
                        const float fade = smoothstep_f(0, 1.2f, static_cast<float>(std::min(distance, total_len - distance)));
                        const float angle = static_cast<float>(distance) * 6.2831853f / std::clamp(width * 22, 2.4f, 8.0f);
                        return radius * (1 + fade * (0.23f * std::sin(angle + phase) + 0.13f * std::sin(angle * 1.87f - phase)));
                    };
                    double dist_acc = 0.0;
                    for (size_t k = 0; k + 1 < seg_dirs.size(); ++k) {
                        const float sp = spans[k];
                        if (sp <= 0.00001f) continue;
                        ro.seg_a.push_back(seg_dirs[k]);
                        ro.seg_b.push_back(seg_dirs[k + 1]);
                        if (world_surface) {
                            ro.seg_half.emplace_back(radius_at(dist_acc), radius_at(dist_acc + sp));
                        } else {
                            const float t_mid = static_cast<float>((dist_acc + sp * 0.5) / total_len);
                            const float radius = 0.5f * (width_in + (width_out - width_in) * t_mid);
                            ro.seg_half.emplace_back(radius, radius);
                        }
                        ro.seg_style.push_back(Vector3(static_cast<float>(i), static_cast<float>(dist_acc / total_len),
                                                       static_cast<float>(sp / total_len)));
                        dist_acc += sp;
                    }
                }
            }
        },
        32);

    size_t total_pts = 0, total_segs = 0;
    for (const ReachOut &ro : per_reach) {
        total_pts += ro.course_dirs.size();
        total_segs += ro.seg_a.size();
    }
    sphere->course_dirs_flat.reserve(total_pts);
    sphere->course_starts.reserve(reaches.size() + 1);
    sphere->course_starts.push_back(0);
    sphere->seg_a.reserve(total_segs);
    sphere->seg_b.reserve(total_segs);
    sphere->seg_half.reserve(total_segs);
    sphere->seg_style.reserve(total_segs);
    sphere->seg_reach.reserve(total_segs);

    for (int i = 0; i < rcount; ++i) {
        const ReachOut &ro = per_reach[static_cast<size_t>(i)];
        sphere->course_dirs_flat.insert(sphere->course_dirs_flat.end(), ro.course_dirs.begin(), ro.course_dirs.end());
        sphere->course_starts.push_back(static_cast<int32_t>(sphere->course_dirs_flat.size()));
        sphere->seg_a.insert(sphere->seg_a.end(), ro.seg_a.begin(), ro.seg_a.end());
        sphere->seg_b.insert(sphere->seg_b.end(), ro.seg_b.begin(), ro.seg_b.end());
        sphere->seg_half.insert(sphere->seg_half.end(), ro.seg_half.begin(), ro.seg_half.end());
        sphere->seg_style.insert(sphere->seg_style.end(), ro.seg_style.begin(), ro.seg_style.end());
        sphere->seg_reach.insert(sphere->seg_reach.end(), ro.seg_a.size(), static_cast<int32_t>(i));
    }

    auto next_mask = std::make_shared<RiverMaskMirror>();
    next_mask->rebuild_global_vecs(serial, sphere->planet_km, sphere->seg_a, sphere->seg_b, sphere->seg_half,
                                   sphere->seg_reach);
    // Grade along the same arc length the shader uses for flow. Ease into
    // shared nodes so a cell junction doesn't put adjacent lots on a ramp.
    for (size_t i = 0; i < next_mask->segments.size(); ++i) {
        auto &seg = next_mask->segments[i];
        const auto &reach = reaches[seg.reach];
        const Vector3 style = sphere->seg_style[i];
        auto level = [&](double t) {
            const double a = cell_height[reach.cell], b = cell_height[reach.to];
            const double f = t * t * (3 - 2 * t);
            return static_cast<float>(sea + a + (b - a) * f);
        };
        seg.start_m = level(style.y);
        seg.end_m = level(style.y + style.z);
    }
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        river_sphere_ = sphere;
        river_mask_ = std::move(next_mask);
    }

    out["gpu"] = prepare_river_gpu_window_from(*sphere, cam_target, sphere->planet_km, window_km);
    out["reach_count"] = rcount;
    out["has_segments"] = !sphere->seg_a.empty();
    return out;
}

Dictionary SimCore::prepare_river_gpu_window(const Vector3 &cam_target, double planet_km, double window_km) const {
    std::shared_ptr<const CachedRiverSphere> sphere;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        sphere = river_sphere_;
    }
    if (!sphere || sphere->seg_a.empty()) {
        Dictionary empty;
        const Vector3 up = cam_target.length_squared() > 1e-12f ? cam_target.normalized() : Vector3(0, 1, 0);
        Vector3 north = Vector3(0, 1, 0) - up * up.y;
        if (north.length() < 1e-5f) north = Vector3(0, 0, -1);
        north.normalize();
        const Vector3 east = north.cross(up);
        empty["empty"] = true;
        empty["up"] = up;
        empty["east"] = east;
        empty["north"] = north;
        empty["center"] = up;
        return empty;
    }
    return prepare_river_gpu_window_from(*sphere, cam_target, planet_km, window_km);
}

Array SimCore::project_river_courses(int64_t geo_serial, int64_t passage_serial, const Vector3 &known_center,
                                     double known_radius_km, double exaggeration, double lift) {
    Array courses;
    std::shared_ptr<const CachedRiverSphere> sphere;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        sphere = river_sphere_;
    }
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!sphere || sphere->course_starts.size() <= 1 || !s.has_planet || !s.grid) {
        auto next = std::make_shared<RiverCoursesCache>();
        next->geometry_serial = geo_serial;
        auto next_pas = std::make_shared<std::vector<uint8_t>>();
        std::lock_guard<std::mutex> lock(spatial_mu_);
        river_courses_ = std::move(next);
        river_passages_ = std::move(next_pas);
        river_passage_serial_ = passage_serial;
        return courses;
    }

    const size_t npts = sphere->course_dirs_flat.size();
    std::vector<core::Vec3> core_dirs(npts);
    for (size_t i = 0; i < npts; ++i) core_dirs[i] = core::normalize(to_core(sphere->course_dirs_flat[i]));
    const std::vector<core::Vec3> placed =
        place_on_land_snap(s, known_center, known_radius_km, std::move(core_dirs), exaggeration, true);

    std::vector<Vector3> lifted(npts);
    const float lift_f = static_cast<float>(lift);
    core::parallel_for(
        static_cast<int>(npts), core::parallel_threads(),
        [&](int begin, int end) {
            for (int i = begin; i < end; ++i) {
                const Vector3 p = to_godot(placed[static_cast<size_t>(i)]);
                lifted[static_cast<size_t>(i)] = lift_f != 0.0f ? p + p.normalized() * lift_f : p;
            }
        },
        4096);

    auto next_pas = std::make_shared<std::vector<uint8_t>>();
    next_pas->reserve(sphere->from_dirs.size());
    const int n_cells = s.grid->cell_count();
    for (const auto &r : s.rivers) {
        if (r.cell < 0 || r.cell >= n_cells || r.to < 0 || r.to >= n_cells) continue;
        next_pas->push_back(static_cast<uint8_t>(r.passage));
    }

    const size_t n_reaches = sphere->course_starts.size() - 1;
    auto next = std::make_shared<RiverCoursesCache>();
    next->geometry_serial = geo_serial;
    next->edges.resize(n_reaches);
    next->by_endpoints.reserve(n_reaches * 2);
    if (next_pas->size() < n_reaches) next_pas->resize(n_reaches, 0);

    for (size_t i = 0; i < n_reaches; ++i) {
        const int32_t b = sphere->course_starts[i];
        const int32_t e = sphere->course_starts[i + 1];
        const int32_t cnt = std::max(0, e - b);
        PackedVector3Array arr;
        arr.resize(cnt);
        if (cnt > 0) std::memcpy(arr.ptrw(), lifted.data() + b, static_cast<size_t>(cnt) * sizeof(Vector3));
        courses.push_back(arr);

        RiverCoursesCache::CourseEdge &edge = next->edges[i];
        edge.from = sphere->from_dirs[i];
        edge.to = sphere->to_dirs[i];
        edge.reach_index = static_cast<int32_t>(i);
        if (cnt > 0) edge.points.assign(lifted.data() + b, lifted.data() + e);
        next->by_endpoints[RiverCoursesCache::make_key(edge.from, edge.to)] = i;
    }

    std::lock_guard<std::mutex> lock(spatial_mu_);
    river_courses_ = std::move(next);
    river_passages_ = std::move(next_pas);
    river_passage_serial_ = passage_serial;
    return courses;
}

bool SimCore::update_river_passages(int64_t passage_serial, const PackedByteArray &passages) {
    std::shared_ptr<const RiverCoursesCache> courses;
    std::shared_ptr<const std::vector<uint8_t>> next_pas;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        if (!river_courses_) return false;
        const size_t n = river_courses_->edges.size();
        auto pas_vec = std::make_shared<std::vector<uint8_t>>(n, 0);
        const size_t copy_n = std::min(n, static_cast<size_t>(passages.size()));
        if (copy_n > 0) std::memcpy(pas_vec->data(), passages.ptr(), copy_n);
        river_passages_ = pas_vec;
        river_passage_serial_ = passage_serial;
        courses = river_courses_;
        next_pas = std::move(pas_vec);
    }
    bool any_disabled = false;
    std::lock_guard<std::mutex> tlock(trade_mu_);
    if (active_trade_ && courses) {
        std::vector<Vector3> tmp;
        bool rev = false;
        for (RiverRunEntry &run : active_trade_->river_runs) {
            if (!run.active || run.cell_dirs.size() < 2) continue;
            for (size_t i = 0; i + 1 < run.cell_dirs.size(); ++i) {
                if (!courses->find_path(run.cell_dirs[i], run.cell_dirs[i + 1], next_pas.get(), tmp, rev)) {
                    run.active = false;
                    any_disabled = true;
                    break;
                }
            }
        }
    }
    return any_disabled;
}

bool SimCore::sync_river_passages_from_snapshot() {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return false;
    const int n = s.grid->cell_count();
    PackedByteArray pas;
    for (const auto &r : s.rivers) {
        if (r.cell < 0 || r.cell >= n || r.to < 0 || r.to >= n) continue;
        pas.push_back(static_cast<uint8_t>(r.passage));
    }
    return update_river_passages(static_cast<int64_t>(s.version), pas);
}

void SimCore::sync_solid_clearance(int64_t serial, double cell_step, const PackedVector3Array &mins,
                                   const PackedVector3Array &sizes) {
    auto next = std::make_shared<ClearanceMirror>();
    next->rebuild(serial, cell_step, mins, sizes);
    std::lock_guard<std::mutex> lock(spatial_mu_);
    solid_clearance_ = std::move(next);
}

void SimCore::sync_road_clearance(int64_t serial, double cell_step, const PackedVector3Array &mins,
                                  const PackedVector3Array &sizes) {
    auto next = std::make_shared<ClearanceMirror>();
    next->rebuild(serial, cell_step, mins, sizes);
    std::lock_guard<std::mutex> lock(spatial_mu_);
    road_clearance_ = std::move(next);
}

static Array trade_line_arrays_from_data(const TradeViewData &data, int band, double planet_km,
                                         uint64_t *out_hash = nullptr) {
    Array out;
    if (out_hash) *out_hash = 0;
    if (band == 2 || data.pairs.empty()) return out;
    size_t est_segs = 0;
    for (const TradePairEntry &p : data.pairs) {
        if (p.points.size() < 2) continue;
        if (band == 1 && p.open && p.traffic < 10.0) continue;
        est_segs += p.points.size() - 1;
    }
    std::vector<Vector3> verts_tmp;
    std::vector<Color> cols_tmp;
    std::vector<int32_t> idx_tmp;
    verts_tmp.reserve(est_segs * 4);
    cols_tmp.reserve(est_segs * 4);
    idx_tmp.reserve(est_segs * 6);
    const float inv_km = 1.0f / static_cast<float>(planet_km);
    const double log10 = std::log(10.0);
    std::unordered_set<uint64_t> painted;
    std::unordered_set<uint64_t> painted_sea;
    for (const TradePairEntry &p : data.pairs) {
        const size_t n = p.points.size();
        if (n < 2) continue;
        if (band == 1 && p.open && p.traffic < 10.0) continue;
        const float raw_w =
            (band == 0 ? 0.105f : 0.55f) *
            (1.0f + 0.3f * std::clamp(static_cast<float>(std::log1p(p.traffic) / log10 - 1.0), 0.0f, 3.0f));
        // Quantize width to 0.025 km steps so minor seasonal volume ticks keep line_hash stable.
        const float width_km = std::round(raw_w * 40.0f) * 0.025f;
        const float half_w = 0.5f * width_km * inv_km;
        Color col = p.open ? kGoodColours[std::clamp(p.main_good, 0, 14)] : kClosedColour;
        col.a = p.open ? (band == 0 ? kRestAlpha * 0.65f : kRestAlpha) : kRestAlpha * 0.6f;
        const Color sea_col(kSeaColour.r, kSeaColour.g, kSeaColour.b, col.a);

        auto emit_seg = [&](const Vector3 &a, const Vector3 &b, const Color &c) {
            const Vector3 cross = a.normalized().cross(b - a);
            const float len = cross.length();
            const Vector3 side = len > 1e-12f ? cross * (half_w / len) : Vector3();
            const int32_t base = static_cast<int32_t>(verts_tmp.size());
            verts_tmp.push_back(a - side);
            verts_tmp.push_back(a + side);
            verts_tmp.push_back(b - side);
            verts_tmp.push_back(b + side);
            cols_tmp.push_back(c);
            cols_tmp.push_back(c);
            cols_tmp.push_back(c);
            cols_tmp.push_back(c);
            idx_tmp.push_back(base + 0);
            idx_tmp.push_back(base + 1);
            idx_tmp.push_back(base + 2);
            idx_tmp.push_back(base + 1);
            idx_tmp.push_back(base + 3);
            idx_tmp.push_back(base + 2);
        };

        const size_t step = (kWaySteps >= 2) ? 2 : 1;
        for (size_t i = 0; i + 1 < n; i += step) {
            const size_t next_i = std::min(i + step, n - 1);
            const uint8_t mode = i / kWaySteps < p.modes.size() ? p.modes[i / kWaySteps] : 0;
            if (mode == 1) continue;  // RIVER
            const bool at_sea = mode == 2;
            // Shared road and sea edges are drawn once, regardless of how many routes share them.
            if (p.open && i % kWaySteps == 0) {
                const size_t j = i / kWaySteps;
                const int a = p.cells[j], b = p.cells[j + 1];
                const uint64_t key = (uint64_t(std::min(a,b)) << 32) | uint32_t(std::max(a,b));
                auto &set_ref = at_sea ? painted_sea : painted;
                if (!set_ref.insert(key).second) {
                    i += kWaySteps - step;
                    continue;
                }
            }
            const Vector3 pa = p.points[i] * (1.0f + 0.035f * inv_km);
            const Vector3 pb = p.points[next_i] * (1.0f + 0.035f * inv_km);
            if (!p.open) {
                const double seg_km = static_cast<double>(pa.distance_to(pb)) * planet_km;
                const int n_sub = std::max(2, std::min(8, static_cast<int>(std::llround(seg_km / 10.0))));
                for (int si = 0; si < n_sub; si += 2) {
                    const float u0 = static_cast<float>(si) / n_sub;
                    const float u1 = static_cast<float>(si + 1) / n_sub;
                    emit_seg(pa.lerp(pb, u0), pa.lerp(pb, u1), col);
                }
            } else {
                emit_seg(pa, pb, at_sea ? sea_col : col);
            }
        }
    }
    if (verts_tmp.empty()) return out;
    if (out_hash) {
        uint64_t h = 0xcbf29ce484222325ull;
        const size_t nv = verts_tmp.size();
        core::fnv1a(h, &nv, sizeof(nv));
        // Sampled fast hash over vertices & colours (or full when small) for exact change detection.
        core::fnv1a(h, verts_tmp.data(), nv * sizeof(Vector3));
        core::fnv1a(h, cols_tmp.data(), cols_tmp.size() * sizeof(Color));
        *out_hash = h | 1ull;
    }
    PackedVector3Array verts;
    PackedColorArray cols;
    PackedInt32Array indices;
    verts.resize(static_cast<int64_t>(verts_tmp.size()));
    cols.resize(static_cast<int64_t>(cols_tmp.size()));
    indices.resize(static_cast<int64_t>(idx_tmp.size()));
    std::memcpy(verts.ptrw(), verts_tmp.data(), verts_tmp.size() * sizeof(Vector3));
    std::memcpy(cols.ptrw(), cols_tmp.data(), cols_tmp.size() * sizeof(Color));
    std::memcpy(indices.ptrw(), idx_tmp.data(), idx_tmp.size() * sizeof(int32_t));
    out.resize(Mesh::ARRAY_MAX);
    out[Mesh::ARRAY_VERTEX] = verts;
    out[Mesh::ARRAY_COLOR] = cols;
    out[Mesh::ARRAY_INDEX] = indices;
    return out;
}

constexpr int kTradeLineChunks = 24;

inline int trade_chunk_of_dir(const Vector3 &d) {
    const float ax = std::fabs(d.x), ay = std::fabs(d.y), az = std::fabs(d.z);
    int face = 0;
    float u = 0.0f, v = 0.0f;
    if (ax >= ay && ax >= az) {
        face = d.x >= 0.0f ? 0 : 1;
        u = ax > 1e-9f ? d.y / ax : 0.0f;
        v = ax > 1e-9f ? d.z / ax : 0.0f;
    } else if (ay >= az) {
        face = d.y >= 0.0f ? 2 : 3;
        u = ay > 1e-9f ? d.x / ay : 0.0f;
        v = ay > 1e-9f ? d.z / ay : 0.0f;
    } else {
        face = d.z >= 0.0f ? 4 : 5;
        u = az > 1e-9f ? d.x / az : 0.0f;
        v = az > 1e-9f ? d.y / az : 0.0f;
    }
    return face * 4 + (u >= 0.0f ? 1 : 0) + (v >= 0.0f ? 2 : 0);
}

static Dictionary trade_line_chunks_from_data(const TradeViewData &data, int band, double planet_km,
                                              const PackedInt64Array &prev_hashes) {
    Dictionary out;
    PackedInt64Array hashes;
    hashes.resize(kTradeLineChunks);
    int64_t *hp = hashes.ptrw();
    std::memset(hp, 0, kTradeLineChunks * sizeof(int64_t));
    Array dirty;
    if (band == 2 || data.pairs.empty()) {
        for (int c = 0; c < kTradeLineChunks; ++c) {
            const int64_t prev = c < prev_hashes.size() ? prev_hashes[c] : -1;
            if (prev != 0) {
                Array entry;
                entry.push_back(c);
                entry.push_back(static_cast<int64_t>(0));
                entry.push_back(Array());
                entry.push_back(AABB());
                dirty.push_back(entry);
            }
        }
        out["hashes"] = hashes;
        out["dirty"] = dirty;
        return out;
    }
    struct ChunkBuf {
        std::vector<Vector3> verts;
        std::vector<Color> cols;
        std::vector<int32_t> idx;
        Vector3 bmin = Vector3(1e30f, 1e30f, 1e30f);
        Vector3 bmax = Vector3(-1e30f, -1e30f, -1e30f);
    };
    std::array<ChunkBuf, kTradeLineChunks> chunks;
    const float inv_km = 1.0f / static_cast<float>(planet_km);
    const double log10 = std::log(10.0);
    std::unordered_set<uint64_t> painted;
    std::unordered_set<uint64_t> painted_sea;
    for (const TradePairEntry &p : data.pairs) {
        const size_t n = p.points.size();
        if (n < 2) continue;
        if (band == 1 && p.open && p.traffic < 10.0) continue;
        const float raw_w =
            (band == 0 ? 0.105f : 0.55f) *
            (1.0f + 0.3f * std::clamp(static_cast<float>(std::log1p(p.traffic) / log10 - 1.0), 0.0f, 3.0f));
        // Quantize width to 0.025 km steps so minor seasonal volume ticks keep chunk hashes stable.
        const float width_km = std::round(raw_w * 40.0f) * 0.025f;
        const float half_w = 0.5f * width_km * inv_km;
        Color col = p.open ? kGoodColours[std::clamp(p.main_good, 0, 14)] : kClosedColour;
        col.a = p.open ? (band == 0 ? kRestAlpha * 0.65f : kRestAlpha) : kRestAlpha * 0.6f;
        const Color sea_col(kSeaColour.r, kSeaColour.g, kSeaColour.b, col.a);

        auto emit_seg = [&](const Vector3 &a, const Vector3 &b, const Color &c) {
            ChunkBuf &cb = chunks[static_cast<size_t>(trade_chunk_of_dir(a))];
            const Vector3 cross = a.normalized().cross(b - a);
            const float len = cross.length();
            const Vector3 side = len > 1e-12f ? cross * (half_w / len) : Vector3();
            const Vector3 v0 = a - side, v1 = a + side, v2 = b - side, v3 = b + side;
            const int32_t base = static_cast<int32_t>(cb.verts.size());
            cb.verts.push_back(v0);
            cb.verts.push_back(v1);
            cb.verts.push_back(v2);
            cb.verts.push_back(v3);
            cb.cols.push_back(c);
            cb.cols.push_back(c);
            cb.cols.push_back(c);
            cb.cols.push_back(c);
            cb.idx.push_back(base + 0);
            cb.idx.push_back(base + 1);
            cb.idx.push_back(base + 2);
            cb.idx.push_back(base + 1);
            cb.idx.push_back(base + 3);
            cb.idx.push_back(base + 2);
            for (const Vector3 &v : {v0, v1, v2, v3}) {
                cb.bmin.x = std::min(cb.bmin.x, v.x);
                cb.bmin.y = std::min(cb.bmin.y, v.y);
                cb.bmin.z = std::min(cb.bmin.z, v.z);
                cb.bmax.x = std::max(cb.bmax.x, v.x);
                cb.bmax.y = std::max(cb.bmax.y, v.y);
                cb.bmax.z = std::max(cb.bmax.z, v.z);
            }
        };

        const size_t step = (kWaySteps >= 2) ? 2 : 1;
        for (size_t i = 0; i + 1 < n; i += step) {
            const size_t next_i = std::min(i + step, n - 1);
            const uint8_t mode = i / kWaySteps < p.modes.size() ? p.modes[i / kWaySteps] : 0;
            if (mode == 1) continue;  // RIVER
            const bool at_sea = mode == 2;
            if (p.open && i % kWaySteps == 0) {
                const size_t j = i / kWaySteps;
                const int a = p.cells[j], b = p.cells[j + 1];
                const uint64_t key = (uint64_t(std::min(a, b)) << 32) | uint32_t(std::max(a, b));
                auto &set_ref = at_sea ? painted_sea : painted;
                if (!set_ref.insert(key).second) {
                    i += kWaySteps - step;
                    continue;
                }
            }
            const Vector3 pa = p.points[i] * (1.0f + 0.035f * inv_km);
            const Vector3 pb = p.points[next_i] * (1.0f + 0.035f * inv_km);
            if (!p.open) {
                const double seg_km = static_cast<double>(pa.distance_to(pb)) * planet_km;
                const int n_sub = std::max(2, std::min(8, static_cast<int>(std::llround(seg_km / 10.0))));
                for (int si = 0; si < n_sub; si += 2) {
                    const float u0 = static_cast<float>(si) / n_sub;
                    const float u1 = static_cast<float>(si + 1) / n_sub;
                    emit_seg(pa.lerp(pb, u0), pa.lerp(pb, u1), col);
                }
            } else {
                emit_seg(pa, pb, at_sea ? sea_col : col);
            }
        }
    }

    for (int c = 0; c < kTradeLineChunks; ++c) {
        const ChunkBuf &cb = chunks[static_cast<size_t>(c)];
        int64_t chash = 0;
        if (!cb.verts.empty()) {
            uint64_t h = 0xcbf29ce484222325ull;
            const size_t nv = cb.verts.size();
            core::fnv1a(h, &nv, sizeof(nv));
            core::fnv1a(h, cb.verts.data(), nv * sizeof(Vector3));
            core::fnv1a(h, cb.cols.data(), cb.cols.size() * sizeof(Color));
            chash = static_cast<int64_t>(h | 1ull);
        }
        hp[c] = chash;
        const int64_t prev = c < prev_hashes.size() ? prev_hashes[c] : -1;
        if (chash == prev) continue;
        Array arr;
        AABB box;
        if (!cb.verts.empty()) {
            PackedVector3Array verts;
            PackedColorArray cols;
            PackedInt32Array indices;
            verts.resize(static_cast<int64_t>(cb.verts.size()));
            cols.resize(static_cast<int64_t>(cb.cols.size()));
            indices.resize(static_cast<int64_t>(cb.idx.size()));
            std::memcpy(verts.ptrw(), cb.verts.data(), cb.verts.size() * sizeof(Vector3));
            std::memcpy(cols.ptrw(), cb.cols.data(), cb.cols.size() * sizeof(Color));
            std::memcpy(indices.ptrw(), cb.idx.data(), cb.idx.size() * sizeof(int32_t));
            arr.resize(Mesh::ARRAY_MAX);
            arr[Mesh::ARRAY_VERTEX] = verts;
            arr[Mesh::ARRAY_COLOR] = cols;
            arr[Mesh::ARRAY_INDEX] = indices;
            box = AABB(cb.bmin, cb.bmax - cb.bmin).grow(0.01f);
        }
        Array entry;
        entry.push_back(c);
        entry.push_back(chash);
        entry.push_back(arr);
        entry.push_back(box);
        dirty.push_back(entry);
    }
    out["hashes"] = hashes;
    out["dirty"] = dirty;
    return out;
}

Dictionary SimCore::prepare_trade_view(double now_years, double shown_closed_years, const Vector3 &known_center,
                                       double known_radius_km, double exaggeration, double lift, bool close, int band,
                                       int64_t land_serial, int grid_generation,
                                       const PackedInt64Array &prev_chunk_hashes) {
    Dictionary summary;
    if (!close) {
        std::lock_guard<std::mutex> lock(trade_mu_);
        pending_trade_.reset();
        summary["pair_count"] = 0;
        summary["route_count"] = 0;
        summary["line_arrays"] = Array();
        summary["band"] = band;
        return summary;
    }

    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) {
        summary["pair_count"] = 0;
        summary["route_count"] = 0;
        summary["line_arrays"] = Array();
        summary["band"] = band;
        return summary;
    }

    const core::Society &so = s.society;
    const int cells = s.grid->cell_count();
    const double planet_km = s.params.radius_km;
    // Water a boat sails: the sea and the lakes (the simulation sends boats only over the large ones).
    auto open_water = [&](int c) {
        return s.elevation[c] <= so.sea_level_m || core::lake_cell(s.lake_water.get(), c);
    };
    const core::GroupsByCell by_cell(so);
    std::unordered_set<int32_t> road_cells;  // Capabilities You Can See: the roads peoples built
    road_cells.reserve(so.roads.size());
    for (const auto &r : so.roads) road_cells.insert(r.cell);

    // Group ID -> cell dir map for sea landing ownership & river fallback.
    std::unordered_map<int32_t, Vector3> group_dir_by_id;
    std::unordered_map<int32_t, double> port_flow_by_id;
    group_dir_by_id.reserve(so.groups.size());
    port_flow_by_id.reserve(so.groups.size());
    std::vector<Vector3> all_village_dirs;
    {
        std::lock_guard<std::mutex> slock(settle_mu_);
        all_village_dirs.reserve(so.groups.size());
        for (const core::Group &g : so.groups) {
            if (g.cell < 0 || g.cell >= cells) continue;
            Vector3 d;
            if (auto ov = village_site_overrides_.find(g.id); ov != village_site_overrides_.end()) {
                d = ov->second;
            } else {
                d = to_godot(s.grid->center(g.cell));
                if (g.above_flood() && g.uphill >= 0 && g.uphill < cells) {
                    const Vector3 up = to_godot(s.grid->center(g.uphill));
                    if (up != Vector3()) d = d.slerp(up, 0.46f);
                }
                d.normalize();
            }
            group_dir_by_id[g.id] = d;
            all_village_dirs.push_back(d);
            double pf = 0.0;
            for (int k = 0; k < core::economy::kKinds; ++k)
                pf += g.econ.flow.port_sea_in[k] + g.econ.flow.port_sea_out[k];
            port_flow_by_id[g.id] = pf;
        }
    }

    auto data = std::make_shared<TradeViewData>();
    data->planet_km = planet_km;
    data->exaggeration = exaggeration;
    data->known_center = known_center;
    data->known_angle = known_radius_km;

    std::unordered_map<uint64_t, std::vector<int32_t>> by_hash;
    std::vector<int32_t> way_cells;
    std::vector<uint8_t> way_modes;
    std::vector<std::vector<TradeRouteSummary>> pair_routes;

    for (const core::Route &r : so.routes) {
        if (!r.open && now_years - r.closed_years > shown_closed_years) continue;
        const int32_t a = std::min(r.from, r.to), b = std::max(r.from, r.to);
        const bool flip = r.from != a;
        way_cells.clear();
        way_cells.reserve(r.path.size());
        for (const int32_t c : r.path)
            if (c >= 0 && c < cells) way_cells.push_back(c);
        if (way_cells.size() < 2) continue;
        way_modes.clear();
        way_modes.reserve(r.modes.size());
        for (core::TravelMode m : r.modes) way_modes.push_back(static_cast<uint8_t>(m));
        if (flip) {
            std::reverse(way_cells.begin(), way_cells.end());
            std::reverse(way_modes.begin(), way_modes.end());
        }

        uint64_t h = core::kFnvOffset;
        core::fnv1a(h, &a, sizeof a);
        core::fnv1a(h, &b, sizeof b);
        core::fnv1a(h, way_cells.data(), way_cells.size() * sizeof(int32_t));
        const uint64_t cells_hash = h;
        core::fnv1a(h, way_modes.data(), way_modes.size());

        std::vector<int32_t> &same = by_hash[h];
        int32_t way_idx = -1;
        for (const int32_t idx : same) {
            const TradePairEntry &cand = data->pairs[static_cast<size_t>(idx)];
            if (cand.a == a && cand.b == b && cand.cells == way_cells && cand.modes == way_modes) {
                way_idx = idx;
                break;
            }
        }
        if (way_idx < 0) {
            way_idx = static_cast<int32_t>(data->pairs.size());
            same.push_back(way_idx);
            TradePairEntry p;
            p.a = a;
            p.b = b;
            p.sea = r.sea > 0.0;
            p.cells_hash = cells_hash;
            p.pair_hash = h;
            p.dup_index = static_cast<int32_t>(same.size());
            p.cells = way_cells;
            p.modes = way_modes;
            p.path_dirs.reserve(way_cells.size());
            p.wet.reserve(way_cells.size());
            int32_t wf = -1, wl = -1;
            for (int32_t ci = 0; ci < static_cast<int32_t>(way_cells.size()); ++ci) {
                const int32_t c = way_cells[static_cast<size_t>(ci)];
                p.path_dirs.push_back(to_godot(s.grid->center(c)));
                const uint8_t is_wet = open_water(c) ? 1 : 0;
                p.wet.push_back(is_wet);
                if (is_wet == 1) {
                    if (wf < 0) wf = ci;
                    wl = ci;
                }
            }
            p.wet_first = wf;
            p.wet_last = wl;
            char kbuf[64];
            if (p.dup_index > 1)
                std::snprintf(kbuf, sizeof(kbuf), "%d-%d-%llx-%d", a, b, static_cast<unsigned long long>(h),
                              p.dup_index);
            else
                std::snprintf(kbuf, sizeof(kbuf), "%d-%d-%llx", a, b, static_cast<unsigned long long>(h));
            p.key = kbuf;
            data->pairs.push_back(std::move(p));
            pair_routes.emplace_back();
        }

        TradeRouteSummary rs;
        rs.id = r.id;
        rs.from = r.from;
        rs.to = r.to;
        rs.good = r.good;
        rs.open = r.open;
        rs.carried_last_season = (r.carried_bits & 1u) != 0;
        rs.storm_closed = r.closed_why == "storms close the sea";
        rs.arrived = r.arrived;
        rs.arrived_last = r.arrived_last;
        rs.delivered = r.delivered;
        rs.land_days = r.land;
        rs.river_days = r.river;
        rs.sea_days = r.sea;
        rs.closed_years = r.closed_years;
        rs.closed_why = r.closed_why;
        {
            const core::Group *ga = so.group(r.from), *gb = so.group(r.to);
            rs.carts = ga && gb && ga->culture.uses(core::culture::kWheel) && gb->culture.uses(core::culture::kWheel);
        }
        rs.from_port = r.from;
        rs.to_port = r.to;
        if (r.sea > 0.0 && !r.path.empty()) {
            int32_t embark_cell = -1, land_cell = -1;
            core::route_port_cells(r, s.elevation, so.sea_level_m, embark_cell, land_cell);
            rs.from_port = core::resolve_port_group(so, *s.grid, embark_cell, r.from, &by_cell);
            rs.to_port = core::resolve_port_group(so, *s.grid, land_cell, r.to, &by_cell);
        }
        pair_routes[static_cast<size_t>(way_idx)].push_back(std::move(rs));

        TradePairEntry &pair = data->pairs[static_cast<size_t>(way_idx)];
        const double amount = r.arrived_last + r.arrived;
        if (r.open) {
            pair.open = true;
            pair.traffic += amount;
            if (amount > pair.main_amount) {
                pair.main_amount = amount;
                pair.main_good = r.good;
            }
        }
    }

    // Flatten pair_routes into data->routes
    size_t total_routes = 0;
    for (const auto &v : pair_routes) total_routes += v.size();
    data->routes.reserve(total_routes);
    for (size_t i = 0; i < data->pairs.size(); ++i) {
        data->pairs[i].route_begin = static_cast<uint32_t>(data->routes.size());
        for (auto &rs : pair_routes[i]) data->routes.push_back(std::move(rs));
        data->pairs[i].route_end = static_cast<uint32_t>(data->routes.size());
    }

    // One junction per place, even where several trades share a road.
    // River reaches keep the original endpoints for find_path(). At sea,
    // round the run through open water, keeping the actual landing cells.
    std::unordered_map<int, Vector3> nodes;
    for (const auto &g : so.groups)
        if (auto it = group_dir_by_id.find(g.id); it != group_dir_by_id.end()) nodes.emplace(g.cell, it->second);
    auto junction = [&](int cell) {
        if (auto it = nodes.find(cell); it != nodes.end()) return it->second;
        const Vector3 center = to_godot(s.grid->center(cell));
        const bool wet = open_water(cell);
        Vector3 best = center;
        double lowest = 1e30;
        for (int j = s.grid->neighbor_begin(cell); j < s.grid->neighbor_end(cell); ++j) {
            const int other = s.grid->neighbor(j);
            if (open_water(other) != wet) continue;
            // Prefer sheltered grades on land and deeper water offshore.
            const double cost = wet ? s.elevation[other] : std::abs(s.elevation[cell] - s.elevation[other]);
            if (cost < lowest) {
                lowest = cost;
                best = center.lerp(to_godot(s.grid->center(other)), 0.12f + 0.14f * g_hash(cell, 19)).normalized();
            }
        }
        nodes.emplace(cell, best);
        return best;
    };
    // Pick a saddle or channel for each shared span. Store a signed bend
    // in a canonical orientation so both directions use the same track.
    std::unordered_map<uint64_t, Vector3> bends;
    auto bend = [&](int a, int b, bool sea) {
        const uint64_t key = (uint64_t(sea) << 63) | (uint64_t(std::min(a, b)) << 32) | uint32_t(std::max(a, b));
        if (auto it = bends.find(key); it != bends.end()) return it->second;
        const Vector3 x = junction(std::min(a, b)), y = junction(std::max(a, b));
        const Vector3 mid = (x + y).normalized();
        const Vector3 side = mid.cross(y - x).normalized() * x.distance_to(y);
        const double level = (s.elevation[a] + s.elevation[b]) * 0.5;
        double best = 1e30;
        Vector3 offset;
        const float bias = (g_hash(std::min(a,b), std::max(a,b)) - 0.5f) * 0.24f;
        for (float u : {-0.15f, -0.065f, 0.065f, 0.15f}) {
            const Vector3 d = (mid + side * u).normalized();
            const double h = core::in_lake(s.lake_water.get(), *s.grid, to_core(d))
                ? so.sea_level_m - 5.0 : core::globe_height_m(*s.grid, s.elevation, to_core(d));
            const double cost = (sea ? 0.05 * h : std::abs(h - level)) + std::abs(u - bias) * 45
                              + ((h <= so.sea_level_m) != sea ? 10000 : 0);
            if (cost < best) {
                best = cost;
                offset = side * u;
            }
        }
        bends.emplace(key, offset);
        return offset;
    };
    // Derive junction tangents from every land route sharing this site.
    std::unordered_map<int, std::vector<int>> joins;
    for (const auto &p : data->pairs) {
        for (size_t i = 0; i < p.modes.size() && i+1 < p.cells.size(); ++i) {
            if (p.modes[i] != 0) continue;
            for (size_t j : {i, i+1}) {
                auto &links = joins[p.cells[j]];
                int other = p.cells[j == i ? i+1 : i];
                if (std::find(links.begin(), links.end(), other) == links.end()) links.push_back(other);
            }
        }
    }
    auto tangent = [&](int c, int toward) {
        const Vector3 a = junction(c), b = junction(toward);
        const auto &links = joins[c];
        if (links.size() < 2) return b - a;
        // At forks continue the straightest pair through the junction,
        // letting the minor branch join them without turning the trunk.
        int left = -1, right = -1;
        float best = 2.0f;
        for (size_t j = 0; j < links.size(); ++j) {
            for (size_t k = j + 1; k < links.size(); ++k) {
                const float dot = (junction(links[j]) - a).normalized().dot((junction(links[k]) - a).normalized());
                if (dot < best) {
                    best = dot;
                    left = links[j];
                    right = links[k];
                }
            }
        }
        if (toward != left && toward != right) return b - a;
        return (b - junction(toward == left ? right : left)).normalized() * a.distance_to(b);
    };
    auto trace = [&](const TradePairEntry &p, std::vector<core::Vec3> &out) {
        const int last = static_cast<int>(p.cells.size()) - 1;
        auto point = [&](int i) { return junction(p.cells[std::clamp(i, 0, last)]); };
        auto sea_node = [&](int i) {
            Vector3 d = point(i);
            if (i > 0 && i < last && p.wet[i] && p.wet[i-1] && p.wet[i+1]) {
                const auto q = (d * 0.50f + (point(i-1) + point(i+1)) * 0.25f).normalized();
                if (core::in_lake(s.lake_water.get(), *s.grid, to_core(q)) ||
                    core::globe_height_m(*s.grid, s.elevation, to_core(q)) < so.sea_level_m) d = q;
            }
            return d;
        };
        for (int i = 0; i < last; ++i) {
            const bool sea = i < int(p.modes.size()) && p.modes[i] == 2;
            const Vector3 a = sea ? sea_node(i) : point(i);
            const Vector3 b = sea ? sea_node(i+1) : point(i+1);
            const Vector3 offset = bend(p.cells[i], p.cells[i+1], sea);
            Vector3 m0 = b - a, m1 = b - a;
            if (sea) {
                if (i > 0 && p.wet[i]) m0 = (b - sea_node(i-1)) * 0.5f;
                if (i+1 < last && p.wet[i+1]) m1 = (sea_node(i+2) - a) * 0.5f;
            } else {
                m0 = tangent(p.cells[i], p.cells[i+1]);
                m1 = -tangent(p.cells[i+1], p.cells[i]);
            }
            for (int k = 0; k < kWaySteps; ++k) {
                const float u = float(k) / kWaySteps, v = 1 - u;
                const Vector3 d = a.lerp(b, u*u*(3-2*u)) + (m0*v - m1*u)*(u*v)
                                + offset * (sea ? 2.0f : 16.0f) * (u*v*u*v);
                out.push_back(core::normalize(to_core(d)));
            }
        }
        out.push_back(to_core(point(last)));
    };

    // Place uncached ways using place_on_land_snap in one batch!
    uint64_t tile_rev = 0;
    {
        std::lock_guard<std::mutex> plock(patch_mutex_);
        if (active_tiles_) tile_rev = active_tiles_->revision;
    }
    const String geo_key = vformat("%.3f|%llu|%d|%d", exaggeration, static_cast<unsigned long long>(tile_rev),
                                   land_serial, grid_generation);
    std::unordered_map<uint64_t, std::vector<Vector3>> local_cached;
    std::unordered_map<uint64_t, std::vector<Vector3>> local_new_placed;
    std::vector<core::Vec3> flat_dirs;
    struct PendingWay {
        uint64_t sig;
        size_t pair_idx;
        size_t begin;
        size_t count;
    };
    std::vector<PendingWay> to_place;
    for (TradePairEntry &p : data->pairs) {
        // The same path may be reached by different modes, or its
        // settlement may have moved uphill since it was cached.
        p.cells_hash = p.pair_hash;
        for (int c : p.cells) {
            const Vector3 d = junction(c);
            core::fnv1a(p.cells_hash, &d, sizeof(d));
            const auto &links = joins[c];
            const int through = links.size() >= 2;
            core::fnv1a(p.cells_hash, &through, sizeof(through));
            if (through) for (int other : links) {
                const Vector3 q = junction(other);
                core::fnv1a(p.cells_hash, &q, sizeof(q));
            }
        }
    }
    std::unordered_set<uint64_t> missing_hashes;
    {
        std::lock_guard<std::mutex> tlock(trade_cache_mu_);
        if (geo_key != trade_placed_geo_key_) {
            trade_placed_geo_key_ = geo_key;
            trade_placed_cache_.clear();
        }
        for (size_t pi = 0; pi < data->pairs.size(); ++pi) {
            const TradePairEntry &p = data->pairs[pi];
            if (local_cached.count(p.cells_hash) || missing_hashes.count(p.cells_hash)) continue;
            auto cit = trade_placed_cache_.find(p.cells_hash);
            if (cit != trade_placed_cache_.end()) {
                local_cached.emplace(p.cells_hash, cit->second);
            } else {
                missing_hashes.insert(p.cells_hash);
                to_place.push_back(PendingWay{p.cells_hash, pi, 0, 0});
            }
        }
    }
    for (PendingWay &pw : to_place) {
        const size_t first = flat_dirs.size();
        trace(data->pairs[pw.pair_idx], flat_dirs);
        pw.begin = first;
        pw.count = flat_dirs.size() - first;
        local_new_placed[pw.sig] = {};
    }
    if (!flat_dirs.empty()) {
        const std::vector<core::Vec3> placed =
            place_on_land_snap(s, known_center, known_radius_km, std::move(flat_dirs), exaggeration, true);
        for (const PendingWay &pw : to_place) {
            std::vector<Vector3> &vec = local_new_placed[pw.sig];
            vec.reserve(pw.count);
            for (size_t k = 0; k < pw.count && pw.begin + k < placed.size(); ++k) {
                const Vector3 v = to_godot(placed[pw.begin + k]);
                vec.push_back(v);
            }
        }
        std::lock_guard<std::mutex> tlock(trade_cache_mu_);
        if (geo_key == trade_placed_geo_key_) {
            for (const auto &kv : local_new_placed) trade_placed_cache_.emplace(kv.first, kv.second);
        }
    }

    // Populate placed points, mid, half_km, reach, road edges, and sea landings.
    std::unordered_map<uint64_t, size_t> road_idx_by_key;
    std::unordered_map<int32_t, size_t> landing_by_cell;
    uint64_t roads_key = 0xcbf29ce484222325ull;
    uint64_t sea_key = 0xcbf29ce484222325ull;

    for (TradePairEntry &p : data->pairs) {
        const std::vector<Vector3> *pts_ptr = nullptr;
        if (auto it = local_cached.find(p.cells_hash); it != local_cached.end())
            pts_ptr = &it->second;
        else if (auto it2 = local_new_placed.find(p.cells_hash); it2 != local_new_placed.end())
            pts_ptr = &it2->second;
        if (!pts_ptr || pts_ptr->size() != (p.cells.size() - 1) * kWaySteps + 1) continue;
        {
            p.points = *pts_ptr;
            const Vector3 &p0 = p.points.front();
            const Vector3 &p1 = p.points.back();
            const Vector3 sump = p0 + p1;
            p.mid = sump.length_squared() > 1e-6f ? sump.normalized() : p0.normalized();
            p.half_km = static_cast<float>(static_cast<double>(p0.distance_to(p1)) * planet_km * 0.55 + 35.0);
            float reach = 0.0f;
            for (const Vector3 &pt : p.points) reach = std::max(reach, pt.distance_to(p.mid));
            p.reach = reach;
        }
        // Hash roads_key identically in spirit to PlacesView land dependency
        if (p.open && p.cells.size() >= 2) {
            core::fnv1a(roads_key, &p.a, sizeof(p.a));
            core::fnv1a(roads_key, &p.b, sizeof(p.b));
            core::fnv1a(roads_key, &p.cells_hash, sizeof(p.cells_hash));
            for (size_t i = 0; i + 1 < p.cells.size(); ++i) {
                if (i >= p.modes.size() || p.modes[i] != 0) continue;  // LAND = 0
                const int32_t c0 = p.cells[i], c1 = p.cells[i + 1];
                // Capabilities You Can See: a step is paved where a people built a road (Society::roads)
                // at both its ends; elsewhere the way is a beaten track, however busy.
                const uint8_t paved = road_cells.count(c0) && road_cells.count(c1) ? 1 : 0;
                core::fnv1a(roads_key, &paved, 1);
                const uint64_t ha = static_cast<uint64_t>(std::min(c0, c1));
                const uint64_t hb = static_cast<uint64_t>(std::max(c0, c1));
                const uint64_t ek = (ha << 32) | hb;
                if (auto rit = road_idx_by_key.find(ek); rit != road_idx_by_key.end()) {
                    if (paved) data->road_edges[rit->second].paved = true;
                } else {
                    road_idx_by_key[ek] = data->road_edges.size();
                    const auto first = p.points.begin() + i * kWaySteps;
                    data->road_edges.push_back(RoadEdgeEntry{ek, c0, c1, *first, first[kWaySteps], paved != 0,
                                                            {first, first + kWaySteps + 1}});
                }
            }
        }
        if (p.sea && p.wet_first >= 1 && p.wet_last >= 0 &&
            static_cast<size_t>(p.wet_last + 1) < p.path_dirs.size()) {
            core::fnv1a(sea_key, &p.a, sizeof(p.a));
            core::fnv1a(sea_key, &p.b, sizeof(p.b));
            core::fnv1a(sea_key, &p.cells_hash, sizeof(p.cells_hash));
            const uint8_t op = p.open ? 1 : 0;
            core::fnv1a(sea_key, &op, 1);

            const TradeRouteSummary *rep = &data->routes[p.route_begin];
            for (uint32_t ri = p.route_begin; ri < p.route_end; ++ri) {
                if (data->routes[ri].open) {
                    rep = &data->routes[ri];
                    break;
                }
            }
            const auto g_from_it = group_dir_by_id.find(rep->from);
            const auto g_to_it = group_dir_by_id.find(rep->to);
            const bool start_is_from =
                (g_from_it == group_dir_by_id.end() || g_to_it == group_dir_by_id.end()) ||
                (p.path_dirs[0].distance_to(g_from_it->second) <= p.path_dirs[0].distance_to(g_to_it->second));
            const int32_t p_first_id = start_is_from ? rep->from_port : rep->to_port;
            const int32_t p_last_id = start_is_from ? rep->to_port : rep->from_port;

            const size_t wf = static_cast<size_t>(p.wet_first);
            const size_t wl = static_cast<size_t>(p.wet_last);
            const struct {
                int32_t cell;
                Vector3 land;
                Vector3 sea;
                int32_t gid;
            } ends[2] = {
                {p.cells[wf - 1], p.path_dirs[wf - 1].normalized(), p.path_dirs[wf].normalized(), p_first_id},
                {p.cells[wl + 1], p.path_dirs[wl + 1].normalized(), p.path_dirs[wl].normalized(), p_last_id},
            };
            for (const auto &end : ends) {
                double e_dist = 1e9;
                if (auto git = group_dir_by_id.find(end.gid); git != group_dir_by_id.end())
                    e_dist = static_cast<double>(end.land.angle_to(git->second));
                auto lit = landing_by_cell.find(end.cell);
                if (lit == landing_by_cell.end()) {
                    landing_by_cell[end.cell] = data->sea_landings.size();
                    data->sea_landings.push_back(SeaLandingEntry{end.cell, end.land, end.sea, end.gid, e_dist, false,
                                                                 false, 0.0, 0u,
                                                                 port_flow_by_id.count(end.gid) ? port_flow_by_id[end.gid] : 0.0});
                    lit = landing_by_cell.find(end.cell);
                }
                SeaLandingEntry &le = data->sea_landings[lit->second];
                if (e_dist < le.group_dist) {
                    le.group_id = end.gid;
                    le.group_dist = e_dist;
                    le.port_flow = port_flow_by_id.count(end.gid) ? port_flow_by_id[end.gid] : 0.0;
                }
                if (p.open) le.busy = true;
                for (uint32_t ri = p.route_begin; ri < p.route_end; ++ri) {
                    const TradeRouteSummary &rr = data->routes[ri];
                    if (rr.open && rr.good >= 0 && rr.good < 30)
                        le.goods_mask |= (1u << static_cast<uint32_t>(rr.good));
                    else if (!rr.open && rr.storm_closed)
                        le.storm_closed = true;
                }
                le.amount += p.traffic;
            }
        }
    }
    data->roads_key = roads_key;
    data->sea_landings_key = sea_key;

    // Build coarse spatial buckets for open pairs so step_trade_traffic culls
    // ~13K+ planetwide pairs down to the handful in/near the camera frustum.
    {
        std::unordered_map<uint64_t, size_t> bucket_map;
        std::vector<Vector3> bucket_sums;
        constexpr float kCellScale = 6.0f;
        for (size_t i = 0; i < data->pairs.size(); ++i) {
            const TradePairEntry &p = data->pairs[i];
            if (!p.open || p.points.size() < 2) continue;
            if (p.wet_first >= 0 && p.wet_last > p.wet_first) {
                data->sea_pair_indices.push_back(static_cast<uint32_t>(i));
            }
            if (p.reach > 0.18f) {
                data->large_pair_indices.push_back(static_cast<uint32_t>(i));
                continue;
            }
            const int32_t bx = static_cast<int32_t>(std::floor(p.mid.x * kCellScale));
            const int32_t by = static_cast<int32_t>(std::floor(p.mid.y * kCellScale));
            const int32_t bz = static_cast<int32_t>(std::floor(p.mid.z * kCellScale));
            const uint64_t bk = ClearanceMirror::pack_cell(bx, by, bz);
            auto it = bucket_map.find(bk);
            if (it == bucket_map.end()) {
                const size_t bi = data->pair_buckets.size();
                bucket_map[bk] = bi;
                data->pair_buckets.push_back(TradeSpatialBucket{});
                bucket_sums.push_back(p.mid);
                data->pair_buckets[bi].pair_indices.push_back(static_cast<uint32_t>(i));
            } else {
                bucket_sums[it->second] += p.mid;
                data->pair_buckets[it->second].pair_indices.push_back(static_cast<uint32_t>(i));
            }
        }
        for (size_t bi = 0; bi < data->pair_buckets.size(); ++bi) {
            TradeSpatialBucket &b = data->pair_buckets[bi];
            b.center = bucket_sums[bi].length_squared() > 1e-8f
                           ? bucket_sums[bi].normalized()
                           : data->pairs[b.pair_indices[0]].mid;
            float r = 0.0f;
            for (const uint32_t pi : b.pair_indices) {
                const TradePairEntry &p = data->pairs[pi];
                r = std::max(r, b.center.distance_to(p.mid) + p.reach);
            }
            b.radius = r;
        }
    }

    // Release any previous retired TradeViewData on this worker thread (never on the main thread).
    {
        std::shared_ptr<TradeViewData> garbage;
        {
            std::lock_guard<std::mutex> lock(trade_mu_);
            garbage = std::move(retiring_trade_);
        }
    }
    // Collect river runs and dock/cargo landings off the main thread!
    std::shared_ptr<const RiverCoursesCache> courses;
    std::shared_ptr<const std::vector<uint8_t>> passages;
    std::shared_ptr<const RiverMaskMirror> rmask;
    {
        std::lock_guard<std::mutex> slock(spatial_mu_);
        courses = river_courses_;
        passages = river_passages_;
        rmask = river_mask_;
    }
    if (courses && !courses->edges.empty()) {
        struct RLanding {
            Vector3 cell;
            Vector3 outward;
            bool transfer = false;
        };
        std::unordered_map<int32_t, RLanding> r_landings;
        auto add_rlanding = [&](int32_t cell_id, const Vector3 &cell_dir, const Vector3 &water, const Vector3 &land_in,
                                bool transfer) {
            auto it = r_landings.find(cell_id);
            if (it != r_landings.end() && (it->second.transfer || !transfer)) return;
            Vector3 side = cell_dir.cross(water.normalized() - cell_dir).normalized();
            Vector3 land = land_in;
            if (land == Vector3()) {
                const auto site = nodes.find(cell_id);
                if (site != nodes.end()) land = site->second;
            }
            if (land == Vector3()) {
                float best = 1e10f;
                for (const Vector3 &vd : all_village_dirs) {
                    const float d2 = cell_dir.distance_squared_to(vd);
                    if (d2 < best) {
                        best = d2;
                        land = vd;
                    }
                }
            }
            if (side.dot(land - cell_dir) < 0.0f) side = -side;
            r_landings[cell_id] = RLanding{cell_dir, side, transfer};
        };

        std::vector<Vector3> edge_pts;
        for (const TradePairEntry &p : data->pairs) {
            if (p.modes.empty()) continue;
            bool has_river = false;
            for (uint8_t m : p.modes)
                if (m == 1) {
                    has_river = true;
                    break;
                }
            if (!has_river) continue;
            double tr[2] = {0.0, 0.0};
            for (uint32_t ri = p.route_begin; ri < p.route_end; ++ri) {
                const TradeRouteSummary &rr = data->routes[ri];
                if (rr.open && rr.carried_last_season) {
                    const int dir = rr.from == p.a ? 0 : 1;
                    tr[dir] += rr.arrived_last + rr.arrived;
                }
            }
            const bool active = p.open && tr[0] + tr[1] >= 1.0;
            size_t i = 0;
            while (i < p.modes.size()) {
                if (p.modes[i] != 1) {
                    ++i;
                    continue;
                }
                const size_t first = i;
                std::vector<Vector3> pts;
                bool valid = true;
                while (i < p.modes.size() && p.modes[i] == 1) {
                    bool rev = false;
                    if (i + 1 >= p.path_dirs.size() || !courses->find_path(p.path_dirs[i], p.path_dirs[i + 1], passages.get(), edge_pts, rev)) {
                        valid = false;
                    } else if (valid) {
                        if (pts.empty())
                            pts.insert(pts.end(), edge_pts.begin(), edge_pts.end());
                        else if (edge_pts.size() > 1)
                            pts.insert(pts.end(), edge_pts.begin() + 1, edge_pts.end());
                    }
                    ++i;
                }
                if (!valid || pts.size() < 2) continue;
                RiverRunEntry run;
                run.traffic[0] = tr[0];
                run.traffic[1] = tr[1];
                run.active = active;
                run.cell_dirs.assign(p.path_dirs.begin() + first, p.path_dirs.begin() + std::min(i + 1, p.path_dirs.size()));
                run.points = pts;
                const Vector3 rsum = pts.front() + pts.back();
                run.mid = rsum.length_squared() > 1e-6f ? rsum.normalized() : pts.front().normalized();
                float rreach = 0.0f;
                for (const Vector3 &rp : pts) rreach = std::max(rreach, rp.distance_to(run.mid));
                run.reach = rreach;
                if (first < p.cells.size())
                    add_rlanding(p.cells[first], pts.front(), pts[1],
                                 first > 0 ? p.path_dirs[first - 1] : Vector3(), active && first > 0);
                if (i < p.cells.size())
                    add_rlanding(p.cells[i], pts.back(), pts[pts.size() - 2],
                                 i + 1 < p.path_dirs.size() ? p.path_dirs[i + 1] : Vector3(), active && i < p.modes.size());
                if (active) data->river_runs.push_back(std::move(run));
            }
        }
        if (!r_landings.empty() && rmask && !rmask->is_empty()) {
            const float metre = kKmPerM / static_cast<float>(planet_km);
            std::vector<core::Vec3> l_dirs;
            struct PlaceMeta {
                Vector3 outward;
                bool transfer;
            };
            std::vector<PlaceMeta> l_meta;
            l_dirs.reserve(r_landings.size() * 2);
            l_meta.reserve(r_landings.size());
            for (const auto &kv : r_landings) {
                const RLanding &rl = kv.second;
                const auto shore = rmask->nearest_dir(rl.cell + rl.outward * 0.00001f);
                if (shore.away.is_zero_approx()) continue;
                const Vector3 outward = shore.away.dot(rl.outward) < 0.0f ? -shore.away : shore.away;
                const Vector3 bank = (shore.middle + outward * (shore.half_km / static_cast<float>(planet_km))).normalized();
                const Vector3 cargo = (bank + outward * (metre * 4.5f)).normalized();
                l_dirs.push_back(core::normalize(to_core(bank)));
                l_dirs.push_back(core::normalize(to_core(cargo)));
                l_meta.push_back(PlaceMeta{outward, rl.transfer});
            }
            const std::vector<core::Vec3> ground =
                place_on_land_snap(s, known_center, known_radius_km, std::move(l_dirs), exaggeration, true);
            for (size_t i = 0; i < l_meta.size() && i * 2 + 1 < ground.size(); ++i) {
                const Vector3 p = to_godot(ground[i * 2]);
                const Vector3 up = p.normalized();
                const Vector3 side = l_meta[i].outward;
                Basis basis;
                basis.set_column(0, up.cross(side).normalized() * metre);
                basis.set_column(1, up * metre);
                basis.set_column(2, side * metre);
                data->dock_transforms.push_back(Transform3D(basis, p));
                if (l_meta[i].transfer) data->cargo_transforms.push_back(Transform3D(basis, to_godot(ground[i * 2 + 1])));
            }
        }
    }

    Dictionary line_chunks = trade_line_chunks_from_data(*data, band, planet_km, prev_chunk_hashes);
    summary["pair_count"] = static_cast<int>(data->pairs.size());
    summary["route_count"] = static_cast<int>(data->routes.size());
    summary["line_chunks"] = line_chunks;
    summary["band"] = band;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        pending_trade_ = std::move(data);
    }
    return summary;
}

Dictionary SimCore::commit_trade_view_step(const Ref<MultiMesh> &mm_landings, const Ref<MultiMesh> &mm_landings1,
                                           const Ref<MultiMesh> &mm_transfers, const Ref<MultiMesh> &mm_transfers1,
                                           int step_mask) {
    Dictionary out;
    std::shared_ptr<TradeViewData> active;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        if ((step_mask & 1) != 0) {
            retiring_trade_ = std::move(active_trade_);
            active_trade_ = std::move(pending_trade_);
        }
        active = active_trade_;
    }
    auto hash_xfs = [](const std::vector<Transform3D> &xfs) -> uint64_t {
        uint64_t h = 0xcbf29ce484222325ull;
        const size_t n = xfs.size();
        core::fnv1a(h, &n, sizeof(n));
        if (n > 0) core::fnv1a(h, xfs.data(), n * sizeof(Transform3D));
        return h | 1ull;
    };
    auto upload_river_xf = [&](const Ref<MultiMesh> &mm, const std::vector<Transform3D> &xfs, int salt) {
        if (mm.is_null() || mm->get_mesh().is_null()) return;
        std::vector<MMInstance> insts(xfs.size());
        for (size_t i = 0; i < xfs.size(); ++i) {
            insts[i].xf = xfs[i];
            insts[i].extra = Color(-1.0f, 8.0f, g_hash(static_cast<int>(i), salt), 0.0f);
        }
        upload_mm(mm, insts, true, mm_scratch_[12]);
    };
    if (!active) {
        const bool docks_dirty = dock_mm_hash_ != 0;
        const bool cargo_dirty = cargo_mm_hash_ != 0;
        if ((step_mask & 2) != 0 && docks_dirty) {
            dock_mm_hash_ = 0;
            std::vector<Transform3D> empty;
            upload_river_xf(mm_landings, empty, 19);
            upload_river_xf(mm_landings1, empty, 19);
        }
        if ((step_mask & 4) != 0 && cargo_dirty) {
            cargo_mm_hash_ = 0;
            std::vector<Transform3D> empty;
            upload_river_xf(mm_transfers, empty, 31);
            upload_river_xf(mm_transfers1, empty, 31);
        }
        out["pair_count"] = 0;
        out["docks_dirty"] = docks_dirty && ((step_mask & 2) == 0);
        out["cargo_dirty"] = cargo_dirty && ((step_mask & 4) == 0);
        return out;
    }
    const uint64_t dh = hash_xfs(active->dock_transforms);
    const uint64_t ch = hash_xfs(active->cargo_transforms);
    const bool docks_dirty = dh != dock_mm_hash_;
    const bool cargo_dirty = ch != cargo_mm_hash_;
    if ((step_mask & 2) != 0 && docks_dirty) {
        dock_mm_hash_ = dh;
        upload_river_xf(mm_landings, active->dock_transforms, 19);
        upload_river_xf(mm_landings1, active->dock_transforms, 19);
    }
    if ((step_mask & 4) != 0 && cargo_dirty) {
        cargo_mm_hash_ = ch;
        upload_river_xf(mm_transfers, active->cargo_transforms, 31);
        upload_river_xf(mm_transfers1, active->cargo_transforms, 31);
    }
    out["pair_count"] = static_cast<int>(active->pairs.size());
    out["docks_dirty"] = docks_dirty && ((step_mask & 2) == 0);
    out["cargo_dirty"] = cargo_dirty && ((step_mask & 4) == 0);
    return out;
}

int SimCore::commit_trade_view(const Ref<MultiMesh> &mm_landings, const Ref<MultiMesh> &mm_landings1,
                               const Ref<MultiMesh> &mm_transfers, const Ref<MultiMesh> &mm_transfers1) {
    Dictionary r = commit_trade_view_step(mm_landings, mm_landings1, mm_transfers, mm_transfers1, 7);
    return static_cast<int>(r["pair_count"]);
}

void SimCore::clear_trade_view() {
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        pending_trade_.reset();
        active_trade_.reset();
        retiring_trade_.reset();
        dock_mm_hash_ = 0;
        cargo_mm_hash_ = 0;
    }
    std::lock_guard<std::mutex> lock(trade_cache_mu_);
    trade_placed_geo_key_ = String();
    trade_placed_cache_.clear();
}

Array SimCore::build_trade_line_arrays(int band, double planet_km) const {
    std::shared_ptr<TradeViewData> data;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        data = active_trade_;
    }
    if (!data) return Array();
    return trade_line_arrays_from_data(*data, band, planet_km);
}

Dictionary SimCore::build_trade_line_chunks(int band, double planet_km,
                                            const PackedInt64Array &prev_chunk_hashes) const {
    std::shared_ptr<TradeViewData> data;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        data = active_trade_;
    }
    if (!data) {
        Dictionary empty;
        empty["hashes"] = PackedInt64Array();
        empty["dirty"] = Array();
        return empty;
    }
    return trade_line_chunks_from_data(*data, band, planet_km, prev_chunk_hashes);
}

// TownActivityView supplies terrain-fitted paths and the detail levels in
// range. Keep the actor order stable: it decides who gets a clear spot.
PackedInt32Array SimCore::step_town_activity(const Array &towns, const Array &bounds, const Array &meshes,
    double phase, bool moving, double planet_km, double sea, const Vector3 &eye, const Array &planes,
    double turn_margin, const Vector3 &anchor) {
    PackedInt32Array counts;
    if (bounds.size() != 5 || meshes.size() != 10 || planet_km <= 0) return counts;
    std::shared_ptr<const RiverMaskMirror> rivers;
    std::shared_ptr<const ClearanceMirror> solids;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rivers = river_mask_;
        solids = solid_clearance_;
    }
    town_occupied_.fast_reset(0, 2.0 / planet_km);
    ClearanceMirror &occupied = town_occupied_;
    std::vector<Plane> frustum;
    for (int i = 0; i < planes.size(); ++i) frustum.push_back(planes[i]);
    std::array<std::vector<MMInstance>, 10> batches;
    const float unit = kKmPerM / planet_km;
    constexpr int max_actors = 160;
    constexpr int per_town = 24;
    struct TownKeys {
        const Variant paths{String("paths")};
        const Variant id{String("id")};
        const Variant biome{String("biome")};
        const Variant outbound{String("outbound")};
        const Variant cart0{String("cart0")};
        const Variant cart1{String("cart1")};
        const Variant person0{String("person0")};
        const Variant person1{String("person1")};
        const Variant villager_routes{String("villager_routes")};
        const Variant local_routes{String("local_routes")};
        const Variant import_lifts{String("import_lifts")};
        const Variant import_pts{String("import_pts")};
        const Variant do_import{String("do_import")};
        const Variant n_ic{String("n_ic")};
        const Variant n_ip{String("n_ip")};
        const Variant do_local{String("do_local")};
        const Variant n_lc{String("n_lc")};
        const Variant n_lp{String("n_lp")};
        const Variant villagers{String("villagers")};
    };
    static const TownKeys *tk_ptr = new TownKeys();
    const TownKeys &TK = *tk_ptr;
    int total = 0;
    for (int i = 0; i < towns.size() && total < max_actors; ++i) {
        const Dictionary town = towns[i];
        const Dictionary paths = town[TK.paths];
        const int gid = town[TK.id];
        const int biome = town[TK.biome];
        const bool outbound = paths[TK.outbound];
        int used = 0;
        // Import carts, import porters, local carts, local porters, villagers.
        auto draw = [&](int kind, int count, double speed, double salt, double lane, int seed,
                        double gait = 0, double stride = 0) {
            const bool cart = kind == 0 || kind == 2;
            const bool port = kind < 2;
            const bool near_lod = town[cart ? TK.cart0 : TK.person0];
            const bool far_lod = town[cart ? TK.cart1 : TK.person1];
            if (!near_lod && !far_lod) return;
            const float scale = unit * (cart ? 1.0f : 0.73f);
            const AABB model = bounds[kind];
            const Array routes = paths[kind == 4 ? TK.villager_routes : TK.local_routes];
            if (!port && routes.is_empty()) return;
            const PackedFloat32Array lifts = paths[TK.import_lifts];
            const PackedVector3Array imp_pts = port ? PackedVector3Array(paths[TK.import_pts]) : PackedVector3Array();
            for (int k = 0; k < count && total < max_actors && used < per_town; ++k) {
                const PackedVector3Array pts = port ? imp_pts : PackedVector3Array(routes[(k + (kind == 3)) % routes.size()]);
                if (pts.size() < 2) continue;
                const double u = std::fmod(phase * speed + (k + (port ? 0.5 : 0.37)) / count + salt, 1.0);
                const bool back = port ? outbound : u > 0.5;
                const double t = (back ? 1.0 - u : u) * (port ? 1.0 : 2.0);
                const double at = std::clamp(t, 0.0, 0.9999) * (pts.size() - 1);
                const int j = static_cast<int>(at);
                const float f = at - j;
                Vector3 p = pts[j].lerp(pts[j + 1], f);
                // Also about the anchor, where float32 doesn't step the walker along by 0.4 m.
                Vector3 pl = (pts[j] - anchor).lerp(pts[j + 1] - anchor, f);
                const Vector3 up = p.normalized();
                Vector3 forward = pts[j + 1] - pts[j];
                if (back) forward = -forward;
                forward -= up * forward.dot(up);
                if (forward.length_squared() < 1e-12f) forward = up.cross(Vector3(0, 1, 0));
                forward.normalize();
                const Vector3 right = up.cross(forward).normalized();
                const float lift = port && lifts.size() == pts.size() ? lifts[j] + (lifts[j + 1] - lifts[j]) * f : 0;
                const float bob = cart ? 0.04 : (moving ? std::abs(std::sin((phase * gait + k * stride) *
                    6.283185307179586)) * (kind == 4 ? 0.12 : 0.14) : 0.0);
                const Vector3 shift = right * (lane * 4.0 * unit) + up * (lift * unit + bob * scale);
                p += shift;
                pl += shift;
                if (!includes_frustum(frustum, eye, p, 1.5 / planet_km, turn_margin)) continue;
                const Transform3D xf(Basis(right * scale, up * scale, -forward * scale), p);
                const AABB box = xf.xform(model);
                if (occupied.overlaps(box) || (solids && solids->overlaps(box))) continue;
                if (!port && (p.length() <= sea || (rivers && !rivers->is_empty() &&
                    rivers->clearance_dir(p) < box.size.length() * planet_km * 0.5))) continue;
                occupied.add(0, box);
                const MMInstance actor{Transform3D(xf.basis, pl), Color(-1, biome, g_hash(gid * 131 + k, seed), 0)};
                if (near_lod) batches[kind * 2].push_back(actor);
                if (far_lod) batches[kind * 2 + 1].push_back(actor);
                ++total;
                ++used;
            }
        };
        if (paths[TK.do_import]) {
            draw(0, paths[TK.n_ic], 0.45, 0.07, 0.35, 11);
            draw(1, paths[TK.n_ip], 0.65, 0.19, -0.35, 23, 22, 1.7);
        }
        if (paths[TK.do_local]) {
            draw(2, paths[TK.n_lc], 0.55, 0.11, 0.25, 37);
            draw(3, paths[TK.n_lp], 0.78, 0.29, -0.22, 41, 22, 2.3);
        }
        draw(4, town[TK.villagers], 0.62, 0.37, 0.18, 53, 20, 3.1);
    }
    for (int i = 0; i < 10; ++i) {
        const Ref<MultiMesh> mm = meshes[i];
        if (mm.is_valid() && mm->get_mesh().is_null()) batches[i].clear();
        upload_mm(mm, batches[i], true, mm_scratch_[9]);
        counts.push_back(static_cast<int>(batches[i].size()));
    }
    return counts;
}

PackedInt32Array SimCore::step_trade_traffic(
    double phase, double planet_km, double range_scale, double sea_r, double exaggeration,
    const Vector3 &known_center, double known_radius_km, bool /*close*/, bool show_dots, bool has_hull0,
    const AABB &sea_hull_bounds, const AABB &wagon_bounds, const AABB &skiff_bounds, const Vector3 &cam_pos,
    const Array &frustum_planes, double turn_margin, const Ref<MultiMesh> &mm_boats0, const Ref<MultiMesh> &mm_boats1,
    const Ref<MultiMesh> &mm_wakes, const Ref<MultiMesh> &mm_dots, const Ref<MultiMesh> &mm_wagons0,
    const Ref<MultiMesh> &mm_wagons1, const Ref<MultiMesh> &mm_skiffs0, const Ref<MultiMesh> &mm_skiffs1,
    const Ref<MultiMesh> &mm_skiff_wakes, const Vector3 &anchor) {
    PackedInt32Array counts;
    counts.resize(11);
    for (int i = 0; i < 11; ++i) counts.set(i, 0);

    std::shared_ptr<TradeViewData> data;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        data = active_trade_;
    }
    std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    std::shared_ptr<const RiverMaskMirror> rmask;
    std::shared_ptr<const ClearanceMirror> solids;
    {
        std::lock_guard<std::mutex> slock(spatial_mu_);
        rmask = river_mask_;
        solids = solid_clearance_;
    }
    if (!data || !snap || !snap->has_planet || !snap->grid) return counts;
    const core::Snapshot &s = *snap;

    std::vector<Plane> planes;
    planes.reserve(frustum_planes.size());
    for (int64_t k = 0; k < frustum_planes.size(); ++k)
        if (frustum_planes[k].get_type() == Variant::PLANE) planes.push_back(frustum_planes[k]);
    const bool has_cam = !planes.empty() && cam_pos != Vector3();

    const float actor_radius = 4.0f / static_cast<float>(planet_km);
    trade_occupied_.fast_reset(0, 4.0 / planet_km);
    ClearanceMirror &occupied = trade_occupied_;

    // 1. River skiffs (_move_skiffs)
    std::vector<MMInstance> hulls0, hulls1, skiff_wakes;
    {
        const float boat_m = kKmPerM / static_cast<float>(planet_km);
        const float lod0_max = (660.0f + 40.0f + 22.0f) * static_cast<float>(range_scale);
        const float lod1_min = std::max(0.0f, (660.0f - 40.0f - 22.0f) * static_cast<float>(range_scale));
        const float far_max = (1200.0f + 90.0f + 22.0f) * static_cast<float>(range_scale);
        const bool has_rmask = rmask && !rmask->is_empty();
        const float tm_scale_r = 1.0f + static_cast<float>(turn_margin);
        const float r_pad = 5.0f / static_cast<float>(planet_km);
        for (size_t run_idx = 0; run_idx < data->river_runs.size(); ++run_idx) {
            if (static_cast<int>(skiff_wakes.size()) >= kRiverBoatsMax) break;
            const RiverRunEntry &run = data->river_runs[run_idx];
            if (!run.active || run.points.size() < 2) continue;
            if (has_cam) {
                const float view_r = actor_radius + (run.reach + r_pad) * tm_scale_r;
                const float near_r = std::max(0.0f, cam_pos.distance_to(run.mid) - view_r) * static_cast<float>(planet_km);
                if (near_r > far_max || !includes_frustum(planes, cam_pos, run.mid, view_r, turn_margin)) continue;
            }
            for (int dir = 0; dir < 2; ++dir) {
                const int n = std::min(traffic_count(run.traffic[dir], 3),
                                       kRiverBoatsMax - static_cast<int>(skiff_wakes.size()));
                for (int j = 0; j < n; ++j) {
                    const float ph =
                        fposmod_f(static_cast<float>(phase) * 0.75f + (static_cast<float>(j) + 0.28f + dir * 0.18f) / n,
                                  1.0f);
                    const float progress = smoothstep01(ph);
                    const float t = dir == 0 ? progress : 1.0f - progress;
                    const float clamp_t = std::clamp(t, 0.015f, 0.985f) * static_cast<float>(run.points.size() - 1);
                    Vector3 local;
                    const Transform3D pose = on_path(run.points, clamp_t, boat_m * 8.0f, dir != 0, 0.0f, 0.15f, anchor, &local);
                    const float d = has_cam ? static_cast<float>(cam_pos.distance_to(pose.origin)) * static_cast<float>(planet_km) : 0.0f;
                    if (d > far_max || (has_cam && !includes_frustum(planes, cam_pos, pose.origin, actor_radius, turn_margin)))
                        continue;
                    const float sd = g_hash(static_cast<int>(run_idx) * 37 + dir, j * 11);
                    const Transform3D scaled(pose.basis.scaled_local(Vector3(1.0f / 8.0f, 1.0f / 8.0f, 1.0f / 8.0f)),
                                             pose.origin);
                    const AABB box = scaled.xform(skiff_bounds);
                    if (occupied.overlaps(box) || (solids && solids->overlaps(box))) continue;
                    bool afloat = true;
                    if (has_rmask) {
                        const real_t xs[2] = {skiff_bounds.position.x, skiff_bounds.position.x + skiff_bounds.size.x};
                        const real_t zs[2] = {skiff_bounds.position.z, skiff_bounds.position.z + skiff_bounds.size.z};
                        const real_t y = skiff_bounds.position.y;
                        for (int xi = 0; xi < 2 && afloat; ++xi)
                            for (int zi = 0; zi < 2 && afloat; ++zi) {
                                const Vector3 fp = scaled.xform(Vector3(xs[xi], y, zs[zi])).normalized();
                                if (rmask->clearance_dir(fp) > 0.0f) afloat = false;
                            }
                        if (afloat) {
                            const Vector3 ctr = skiff_bounds.get_center();
                            const Vector3 fp = scaled.xform(Vector3(ctr.x, 0.0f, ctr.z)).normalized();
                            if (rmask->clearance_dir(fp) > 0.0f) afloat = false;
                        }
                    }
                    if (!afloat) continue;
                    occupied.add(0, box);
                    const Color cust(-1.0f, 8.0f, sd, 0.0f);
                    const Transform3D scaled_l(scaled.basis, local), pose_l(pose.basis, local);
                    if (d <= lod0_max) hulls0.push_back(MMInstance{scaled_l, cust});
                    if (d >= lod1_min) hulls1.push_back(MMInstance{scaled_l, cust});
                    skiff_wakes.push_back(MMInstance{pose_l, Color(1, 1, 1, 1)});
                }
            }
        }
    }

    // 2. Sea boats, wagons, and goods dots
    std::vector<MMInstance> boats0, boats1, wakes, dots, wagons0, wagons1, packs0, packs1;
    const float boat_km = kModelBoatM * kKmPerM;
    const float boat_size = boat_km / static_cast<float>(planet_km);
    const float dot_s = 0.45f / static_cast<float>(planet_km);
    const float wagon_s = kKmPerM * 0.95f / static_cast<float>(planet_km);
    const float boat_lod0_max = (780.0f + 45.0f + 22.0f) * static_cast<float>(range_scale);
    const float boat_lod1_min = std::max(0.0f, (780.0f - 45.0f - 22.0f) * static_cast<float>(range_scale));
    const float boat_far_max = (1800.0f + 120.0f + 22.0f) * static_cast<float>(range_scale);
    const float wagon_lod0_max = (660.0f + 40.0f + 22.0f) * static_cast<float>(range_scale);
    const float wagon_lod1_min = std::max(0.0f, (660.0f - 40.0f - 22.0f) * static_cast<float>(range_scale));
    const float wagon_far_max = (760.0f + 55.0f + 22.0f) * static_cast<float>(range_scale);
    const float dot_min_km = 330.0f * static_cast<float>(range_scale);
    const float per_m = has_hull0 ? (1.0f / 14.0f) : 1.0f;
    const float pad_world = 5.0f / static_cast<float>(planet_km);
    const float tm_scale = 1.0f + static_cast<float>(turn_margin);
    const bool has_rmask = rmask && !rmask->is_empty();
    const bool has_wagons = !mm_wagons0.is_null();
    std::vector<core::Vec3> fp_dirs;
    fp_dirs.reserve(5);

    // 2A. Sea boats: iterate only data->sea_pair_indices (a small subset of pairs)
    // and hoist the region height-cache snapshot once outside the boat loop.
    if (!data->sea_pair_indices.empty()) {
        std::shared_ptr<const ActiveTerrainTiles> active_tiles;
        Vector3 patch_center;
        double patch_radius_km = 0.0;
        int patch_side = 0;
        std::shared_ptr<const CachedRegionHeights> cached_heights;
        {
            std::lock_guard<std::mutex> plock(patch_mutex_);
            active_tiles = active_tiles_;
            patch_center = patch_center_;
            patch_radius_km = patch_radius_km_;
            patch_side = patch_side_;
            cached_heights = patch_heights_;
        }
        const double R = s.params.radius_km;
        const double sea_m = s.params.ocean_level_m;
        const double h_scale = exaggeration / (R * 1000.0);
        const bool has_tiles = active_tiles && !active_tiles->entries.empty();
        const bool fast_patch =
            !has_tiles && patch_side >= 2 && std::fabs(patch_radius_km - known_radius_km) < 1e-6 &&
            (patch_center - known_center).length() < 1e-6 && cached_heights &&
            cached_heights->seed == s.config.seed && cached_heights->grid_generation == s.grid_generation &&
            cached_heights->terrain_serial == s.terrain_serial &&
            std::fabs(cached_heights->planet_radius_km - R) < 1e-6 && cached_heights->side == patch_side &&
            std::fabs(cached_heights->radius_km - patch_radius_km) < 1e-6 &&
            (cached_heights->center - patch_center).length() < 1e-6 &&
            cached_heights->height_m.size() == static_cast<size_t>(patch_side) * static_cast<size_t>(patch_side);
        const core::Vec3 pc = core::normalize(to_core(patch_center));
        std::vector<double> hs;
        hs.reserve(5);

        for (const uint32_t pi : data->sea_pair_indices) {
            if (static_cast<int>(wakes.size()) >= kBoatsMax) break;
            const TradePairEntry &p = data->pairs[pi];
            if (!p.open || p.points.size() < 2 || p.wet_first < 0 || p.wet_last <= p.wet_first) continue;
            if (has_cam) {
                const float view_r = actor_radius + (p.reach + pad_world) * tm_scale;
                const float near_km = std::max(0.0f, cam_pos.distance_to(p.mid) - view_r) * static_cast<float>(planet_km);
                if (near_km > boat_far_max || !includes_frustum(planes, cam_pos, p.mid, view_r, turn_margin)) continue;
            }
            const int n = traffic_count(p.traffic, kBoatsRoute);
            for (int j = 0; j < n; ++j) {
                if (static_cast<int>(wakes.size()) >= kBoatsMax) break;
                const float f = fposmod_f(static_cast<float>(phase) + (static_cast<float>(j) + 0.5f) / n, 1.0f);
                const float u = (j % 2 == 0) ? f : 1.0f - f;
                const float pos_idx = kWaySteps * (p.wet_first + u * static_cast<float>(p.wet_last - p.wet_first));
                const int seg = std::clamp(static_cast<int>(pos_idx), 0, static_cast<int>(p.points.size()) - 2) / kWaySteps;
                if (seg >= static_cast<int>(p.modes.size()) || p.modes[static_cast<size_t>(seg)] != 2) continue;
                Transform3D bt = on_path(p.points, pos_idx, boat_size, j % 2 == 1, 0.008f / static_cast<float>(planet_km), 0.15f);
                // On a lake the water stands at the lake's own level.
                double water_r = sea_r;
                if (has_tiles && s.lake_water) {
                    int tf = 0;
                    double tu = 0.0, tv = 0.0;
                    core::dir_to_cube_face(core::normalize(to_core(bt.origin)), tf, tu, tv);
                    const int32_t eidx = active_tiles->find(tf, tu, tv);
                    if (eidx >= 0) {
                        const auto &entry = active_tiles->entries[static_cast<size_t>(eidx)];
                        double raw = sea_m;
                        const double top = entry->sample(tu, tv, sea_m, h_scale, active_tiles->stitches[eidx], &raw,
                                                         entry->world_surface);
                        if (raw < sea_m) water_r = 1.0 + h_scale * top;
                    }
                }
                bt.origin = bt.origin.normalized() *
                            (static_cast<float>(water_r) + bt.basis.get_column(1).length() * 0.15f);
                const float d = has_cam ? cam_pos.distance_to(bt.origin) * static_cast<float>(planet_km) : 0.0f;
                if (d > boat_far_max || (has_cam && !includes_frustum(planes, cam_pos, bt.origin, actor_radius, turn_margin)))
                    continue;
                const Transform3D hb(bt.basis.scaled_local(Vector3(per_m, per_m, per_m)), bt.origin);
                const AABB box = hb.xform(sea_hull_bounds);
                if (occupied.overlaps(box) || (solids && solids->overlaps(box))) continue;
                build_footprint_dirs(hb, sea_hull_bounds, fp_dirs);
                bool below = true;
                if (has_tiles) {
                    if (fp_dirs.size() != 5) continue;
                    for (const core::Vec3 &fd : fp_dirs) {
                        int tf = 0;
                        double tu = 0.0, tv = 0.0;
                        core::dir_to_cube_face(fd, tf, tu, tv);
                        const int32_t eidx = active_tiles->find(tf, tu, tv);
                        double hv = sea_m;
                        if (eidx >= 0) {
                            const auto &entry = active_tiles->entries[static_cast<size_t>(eidx)];
                            // A boat needs both a wet pixel and room above the displaced mesh.
                            double elevation = sea_m;
                            hv = entry->sample(tu, tv, sea_m, h_scale, active_tiles->stitches[eidx], &elevation,
                                               entry->world_surface);
                            if (elevation > sea_m) {
                                below = false;
                                break;
                            }
                        } else {
                            hv = std::max(core::globe_height_m(*s.grid, s.elevation, fd), sea_m);
                        }
                        if (1.0 + h_scale * hv > water_r + 0.0000002) {
                            below = false;
                            break;
                        }
                    }
                } else if (fast_patch) {
                    core::region_surfaces_from_heights(*s.grid, s.elevation, R, pc, patch_radius_km, patch_side,
                                                       cached_heights->height_m, fp_dirs, sea_m, hs);
                    if (hs.size() != 5) continue;
                    for (double hv : hs) {
                        if (1.0 + h_scale * hv > sea_r + 0.0000002) {
                            below = false;
                            break;
                        }
                    }
                } else {
                    const std::vector<core::Vec3> ground =
                        place_on_land_snap(s, known_center, known_radius_km, fp_dirs, exaggeration, true);
                    if (ground.size() != 5) continue;
                    for (const core::Vec3 &gv : ground) {
                        if (core::length(gv) > sea_r + 0.0000002) {
                            below = false;
                            break;
                        }
                    }
                }
                if (!below) continue;
                occupied.add(0, box);
                // Set on the sea's radius in planet space; drawn about the anchor.
                const Vector3 local = bt.origin - anchor;
                wakes.push_back(MMInstance{Transform3D(bt.basis, local), Color(1, 1, 1, 1)});
                const float sd = g_hash(p.a * 73 + p.b, j * 13);
                const Color cust(-1.0f, 8.0f, sd, 0.0f);
                const Transform3D boat_xf((has_hull0 ? hb : bt).basis, local);
                if (d <= boat_lod0_max) boats0.push_back(MMInstance{boat_xf, cust});
                if (d >= boat_lod1_min) boats1.push_back(MMInstance{boat_xf, cust});
            }
        }
    }

    // 2B. Wagons & goods dots: collect only spatial buckets within wagon_far_max
    // (437 km, ~1/20th the area of boat_far_max). Buckets beyond wagon_far_max can
    // only emit distant goods dots and are touched only if show_dots && dots < kDotsMax.
    trade_cand_pairs_.clear();
    trade_far_buckets_.clear();
    if (has_cam) {
        for (const uint32_t pi : data->large_pair_indices) trade_cand_pairs_.push_back(pi);
        for (size_t bi = 0; bi < data->pair_buckets.size(); ++bi) {
            const TradeSpatialBucket &b = data->pair_buckets[bi];
            const float view_r = actor_radius + (b.radius + pad_world) * tm_scale;
            if (!includes_frustum(planes, cam_pos, b.center, view_r, turn_margin)) continue;
            const float near_b = std::max(0.0f, cam_pos.distance_to(b.center) - view_r) * static_cast<float>(planet_km);
            if (near_b <= wagon_far_max) {
                trade_cand_pairs_.insert(trade_cand_pairs_.end(), b.pair_indices.begin(), b.pair_indices.end());
            } else if (show_dots) {
                trade_far_buckets_.push_back(static_cast<uint32_t>(bi));
            }
        }
        if (trade_cand_pairs_.size() > 1) std::sort(trade_cand_pairs_.begin(), trade_cand_pairs_.end());
    } else {
        trade_cand_pairs_.reserve(data->pairs.size());
        for (size_t i = 0; i < data->pairs.size(); ++i) trade_cand_pairs_.push_back(static_cast<uint32_t>(i));
    }

    for (const uint32_t pi : trade_cand_pairs_) {
        const bool wagons_full = (wagons0.size() + wagons1.size() + packs0.size() + packs1.size()) >= kDotsMax * 2;
        const bool dots_full = !show_dots || static_cast<int>(dots.size()) >= kDotsMax;
        if (wagons_full && dots_full) break;
        const TradePairEntry &p = data->pairs[pi];
        if (!p.open || p.points.size() < 2) continue;
        float near_km = 0.0f;
        if (has_cam) {
            const float dist_cam = cam_pos.distance_to(p.mid);
            const float view_r = actor_radius + (p.reach + pad_world) * tm_scale;
            if (!includes_frustum(planes, cam_pos, p.mid, view_r, turn_margin)) continue;
            near_km = std::max(0.0f, dist_cam - view_r) * static_cast<float>(planet_km);
        }
        if (has_cam && dots_full &&
            (cam_pos.distance_to(p.mid) * static_cast<float>(planet_km) - p.half_km) > wagon_far_max)
            continue;
        if (dots_full && near_km > wagon_far_max) continue;

        int pair_wagons = 0;
        const bool want_wagons = has_wagons && !wagons_full && near_km <= wagon_far_max;
        if (!want_wagons && dots_full) continue;

        for (uint32_t ri = p.route_begin; ri < p.route_end; ++ri) {
            const TradeRouteSummary &r = data->routes[ri];
            if (!r.open) continue;
            if ((!want_wagons || pair_wagons >= kDotsMax) && (!show_dots || static_cast<int>(dots.size()) >= kDotsMax))
                break;
            if (pair_wagons + wagons0.size() + wagons1.size() >= kDotsMax * 2 && dots.size() >= kDotsMax)
                break;
            const int n2 = traffic_count(r.arrived_last + r.arrived, kDotsRoute);
            if (n2 <= 0) continue;
            const bool forward = r.from == p.a;
            const Color col = kGoodColours[std::clamp(r.good, 0, 14)];
            const float max_idx = static_cast<float>(p.points.size() - 1);
            for (int j = 0; j < n2; ++j) {
                const float f2 =
                    fposmod_f(static_cast<float>(phase) * 1.6f + (static_cast<float>(j) + 0.5f + 0.13f * r.good) / n2,
                              1.0f);
                const float x = forward ? f2 : 1.0f - f2;
                const float at = x * max_idx;
                const int k = std::min(static_cast<int>(at), static_cast<int>(p.points.size()) - 2);
                if (k / kWaySteps < static_cast<int>(p.modes.size()) && p.modes[k / kWaySteps] != 0) continue;
                // Reject distant/off-screen traffic before constructing a basis.
                // One kilometre covers the wagon's lane offset and lift.
                const Vector3 point = p.points[k].lerp(p.points[k + 1], at - k);
                if (has_cam) {
                    if ((!show_dots || dots.size() >= kDotsMax) &&
                        cam_pos.distance_to(point) * planet_km > wagon_far_max + 1.0) continue;
                    if (!includes_frustum(planes, cam_pos, point, actor_radius + 2.0 / planet_km, turn_margin))
                        continue;
                }
                if (!want_wagons) {
                    if (show_dots && static_cast<int>(dots.size()) < kDotsMax) {
                        const float d = has_cam ? cam_pos.distance_to(point) * static_cast<float>(planet_km) : 0.0f;
                        if (d > dot_min_km && (!has_cam || includes_frustum(planes, cam_pos, point, actor_radius, turn_margin))) {
                            dots.push_back(MMInstance{
                                Transform3D(Basis().scaled(Vector3(dot_s, dot_s, dot_s)), point + point.normalized() * dot_s - anchor), col});
                        }
                    }
                    continue;
                }
                Vector3 local;
                const Transform3D wt = on_path(p.points, at, wagon_s, !forward, 0.001f / static_cast<float>(planet_km), 0.22f,
                                               anchor, &local);
                const float d = has_cam ? cam_pos.distance_to(wt.origin) * static_cast<float>(planet_km) : 0.0f;
                if (has_cam && !includes_frustum(planes, cam_pos, wt.origin, actor_radius, turn_margin)) continue;
                // The wheel: carts where both ends cart their loads, a pack train where they don't.
                const bool pack = !r.carts && pack_mm0_.is_valid();
                if (d <= wagon_far_max && pair_wagons < kDotsMax) {
                    const AABB box = wt.xform(pack ? pack_bounds_ : wagon_bounds);
                    if (occupied.overlaps(box) || (solids && solids->overlaps(box))) continue;
                    if (has_rmask && rmask->clearance_dir(wt.origin) <
                                         box.size.length() * static_cast<float>(planet_km) * 0.5f)
                        continue;
                    occupied.add(0, box);
                    const float wseed = g_hash(r.from * 131 + r.to, j * 7 + r.good);
                    const Color cust(-1.0f, 8.0f, wseed, 0.0f);
                    const Transform3D wt_l(wt.basis, local);
                    if (d <= wagon_lod0_max) (pack ? packs0 : wagons0).push_back(MMInstance{wt_l, cust});
                    if (d >= wagon_lod1_min) (pack ? packs1 : wagons1).push_back(MMInstance{wt_l, cust});
                    ++pair_wagons;
                } else if (show_dots && d > dot_min_km && static_cast<int>(dots.size()) < kDotsMax) {
                    const Vector3 &pt = point;
                    dots.push_back(MMInstance{
                        Transform3D(Basis().scaled(Vector3(dot_s, dot_s, dot_s)), pt + pt.normalized() * dot_s - anchor), col});
                }
            }
        }
    }

    // 2C. Far buckets (beyond wagon_far_max) can only contribute distant goods dots.
    if (show_dots && !trade_far_buckets_.empty() && static_cast<int>(dots.size()) < kDotsMax) {
        for (const uint32_t bi : trade_far_buckets_) {
            if (static_cast<int>(dots.size()) >= kDotsMax) break;
            for (const uint32_t pi : data->pair_buckets[bi].pair_indices) {
                if (static_cast<int>(dots.size()) >= kDotsMax) break;
                const TradePairEntry &p = data->pairs[pi];
                if (!p.open || p.points.size() < 2) continue;
                const float view_r = actor_radius + (p.reach + pad_world) * tm_scale;
                if (!includes_frustum(planes, cam_pos, p.mid, view_r, turn_margin)) continue;
                const float max_idx = static_cast<float>(p.points.size() - 1);
                for (uint32_t ri = p.route_begin; ri < p.route_end && static_cast<int>(dots.size()) < kDotsMax; ++ri) {
                    const TradeRouteSummary &r = data->routes[ri];
                    if (!r.open) continue;
                    const int n2 = traffic_count(r.arrived_last + r.arrived, kDotsRoute);
                    if (n2 <= 0) continue;
                    const bool forward = r.from == p.a;
                    const Color col = kGoodColours[std::clamp(r.good, 0, 14)];
                    for (int j = 0; j < n2 && static_cast<int>(dots.size()) < kDotsMax; ++j) {
                        const float f2 = fposmod_f(
                            static_cast<float>(phase) * 1.6f + (static_cast<float>(j) + 0.5f + 0.13f * r.good) / n2,
                            1.0f);
                        const float x = forward ? f2 : 1.0f - f2;
                        const float at = x * max_idx;
                        const int k = std::min(static_cast<int>(at), static_cast<int>(p.points.size()) - 2);
                        if (k / kWaySteps < static_cast<int>(p.modes.size()) && p.modes[k / kWaySteps] != 0) continue;
                        const Vector3 pt = p.points[k].lerp(p.points[k + 1], at - k);
                        if (!includes_frustum(planes, cam_pos, pt, actor_radius, turn_margin)) continue;
                        const float d = cam_pos.distance_to(pt) * static_cast<float>(planet_km);
                        if (d <= dot_min_km) continue;
                        dots.push_back(MMInstance{
                            Transform3D(Basis().scaled(Vector3(dot_s, dot_s, dot_s)), pt + pt.normalized() * dot_s - anchor), col});
                    }
                }
            }
        }
    }

    if (!has_hull0) wakes.clear();
    upload_mm(mm_boats0, boats0, true, mm_scratch_[0]);
    upload_mm(mm_boats1, boats1, true, mm_scratch_[1]);
    upload_mm(mm_wakes, wakes, false, mm_scratch_[2]);
    upload_mm(mm_dots, dots, false, mm_scratch_[3]);
    upload_mm(mm_wagons0, wagons0, true, mm_scratch_[4]);
    upload_mm(mm_wagons1, wagons1, true, mm_scratch_[5]);
    upload_mm(mm_skiffs0, hulls0, true, mm_scratch_[6]);
    upload_mm(mm_skiffs1, hulls1, true, mm_scratch_[7]);
    upload_mm(mm_skiff_wakes, skiff_wakes, false, mm_scratch_[8]);
    if (pack_mm0_.is_valid()) upload_mm(pack_mm0_, packs0, true, mm_scratch_[13]);
    if (pack_mm1_.is_valid()) upload_mm(pack_mm1_, packs1, true, mm_scratch_[14]);

    counts.set(0, static_cast<int32_t>(boats0.size()));
    counts.set(1, static_cast<int32_t>(boats1.size()));
    counts.set(2, static_cast<int32_t>(wakes.size()));
    counts.set(3, static_cast<int32_t>(dots.size()));
    counts.set(4, static_cast<int32_t>(wagons0.size()));
    counts.set(5, static_cast<int32_t>(wagons1.size()));
    counts.set(6, static_cast<int32_t>(hulls0.size()));
    counts.set(7, static_cast<int32_t>(hulls1.size()));
    counts.set(8, static_cast<int32_t>(skiff_wakes.size()));
    counts.set(9, static_cast<int32_t>(packs0.size()));
    counts.set(10, static_cast<int32_t>(packs1.size()));
    return counts;
}

void SimCore::set_trade_pack_meshes(const Ref<MultiMesh> &mm0, const Ref<MultiMesh> &mm1, const AABB &bounds) {
    pack_mm0_ = mm0;
    pack_mm1_ = mm1;
    pack_bounds_ = bounds;
}

Dictionary SimCore::hover_trade_route(const Vector2 &screen, const Transform3D &camera, const Projection &projection,
                                      const Vector2 &viewport_size, double near_plane, double px,
                                      const Vector3 &ray_origin, const Vector3 &ray_dir, double ray_angle) const {
    Dictionary out;
    std::shared_ptr<TradeViewData> data;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        data = active_trade_;
    }
    if (!data || data->pairs.empty()) return out;

    const Vector3 rd = ray_dir.normalized();
    const bool use_ray = ray_angle > 0.0;
    const Vector3 eye = camera.origin;
    const Vector3 forward = -camera.basis.get_column(2).normalized();
    const Transform3D to_camera = camera.affine_inverse();
    auto on_screen = [&](const Vector3 &at, Vector2 &sp) {
        if (forward.dot(at - eye) < near_plane) return false;
        if (at.normalized().dot((eye - at).normalized()) < -0.05f) return false;
        const Vector3 cpos = to_camera.xform(at);
        const Vector4 v = projection.xform(Vector4(cpos.x, cpos.y, cpos.z, 1.0f));
        if (v.w == 0.0f) return false;
        sp = Vector2((v.x / v.w * 0.5f + 0.5f) * viewport_size.x, (-v.y / v.w * 0.5f + 0.5f) * viewport_size.y);
        return true;
    };

    int hit = -1;
    for (size_t i = 0; i < data->pairs.size(); ++i) {
        const TradePairEntry &p = data->pairs[i];
        if (p.points.size() < 2) continue;
        if (use_ray) {
            const Vector3 v = p.mid - ray_origin;
            const double dist = v.length();
            const double r = p.reach;
            if (dist > r && static_cast<double>(rd.angle_to(v)) - std::asin(r / dist) > ray_angle) continue;
        }
        bool have_prev = false;
        Vector2 prev;
        for (const Vector3 &pt : p.points) {
            Vector2 at;
            const bool shown = on_screen(pt, at);
            if (shown && have_prev) {
                const Vector2 seg = at - prev;
                const real_t len2 = seg.length_squared();
                const real_t t =
                    len2 > 0.0f ? std::clamp((screen - prev).dot(seg) / len2, real_t(0), real_t(1)) : real_t(0);
                if ((prev + seg * t).distance_to(screen) < px) {
                    hit = static_cast<int>(i);
                    break;
                }
            }
            have_prev = shown;
            if (shown) prev = at;
        }
        if (hit >= 0) break;
    }
    if (hit < 0) return out;

    const TradePairEntry &hp = data->pairs[static_cast<size_t>(hit)];
    out["hit"] = true;
    out["a"] = hp.a;
    out["b"] = hp.b;
    out["sea"] = hp.sea;
    out["open"] = hp.open;
    out["main_good"] = hp.main_good;
    bool has_wet = false;
    for (uint8_t w : hp.wet)
        if (w == 1) {
            has_wet = true;
            break;
        }
    out["has_wet"] = has_wet;
    PackedVector3Array pts;
    pts.resize(static_cast<int64_t>(hp.points.size()));
    std::memcpy(pts.ptrw(), hp.points.data(), hp.points.size() * sizeof(Vector3));
    out["points"] = pts;
    Array rlist;
    for (uint32_t ri = hp.route_begin; ri < hp.route_end; ++ri) {
        const TradeRouteSummary &r = data->routes[ri];
        Dictionary rd_entry;
        rd_entry["id"] = r.id;
        rd_entry["from"] = r.from;
        rd_entry["to"] = r.to;
        rd_entry["good"] = r.good;
        rd_entry["open"] = r.open;
        rd_entry["arrived_last"] = r.arrived_last;
        rd_entry["delivered"] = r.delivered;
        rd_entry["land_days"] = r.land_days;
        rd_entry["river_days"] = r.river_days;
        rd_entry["sea_days"] = r.sea_days;
        rd_entry["closed_years"] = r.closed_years;
        rd_entry["closed_why"] = String::utf8(r.closed_why.c_str());
        rlist.push_back(rd_entry);
    }
    out["routes"] = rlist;
    return out;
}

// kind: 0 ford, 1 ferry, 2 bridge, 3 raft crossing (CrossingKind). `dir` is the river cell's centre and `far` the
// centre of a neighbouring cell on the far bank, so `far - dir` runs across the river there.
Array SimCore::get_river_crossings() const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap || !snap->has_planet || !snap->grid) return out;
    const core::HexGrid &grid = *snap->grid;
    for (const core::RouteCrossing &c : snap->crossings) {
        Dictionary d;
        d["cell"] = c.cell;
        d["dir"] = to_godot(grid.center(c.cell));
        d["far"] = to_godot(grid.center(c.far));
        d["kind"] = static_cast<int>(c.kind);
        d["busy"] = c.busy;
        d["traffic"] = c.traffic;
        d["days"] = c.days;
        d["group"] = c.group;
        d["flow_km3"] = static_cast<double>(c.flow_km3);
        d["width_m"] = core::crossings::river_width_m(c.flow_km3);
        out.push_back(d);
    }
    return out;
}

Array SimCore::get_sea_landings() const {
    Array out;
    std::shared_ptr<TradeViewData> data;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        data = active_trade_;
    }
    std::unordered_set<int32_t> ports, landing_cells;
    if (data) for (const SeaLandingEntry &e : data->sea_landings) {
        ports.insert(e.group_id);
        landing_cells.insert(e.land_cell);
        Dictionary d;
        d["cell"] = e.land_cell;
        d["land"] = e.land_dir;
        d["sea"] = e.sea_dir;
        d["group_id"] = e.group_id;
        d["busy"] = e.busy;
        d["storm_closed"] = e.storm_closed;
        d["amount"] = e.amount;
        d["goods_mask"] = static_cast<int64_t>(e.goods_mask);
        out.push_back(d);
    }
    // A recognised port keeps a quay through a lull between voyages.
    const auto snap = current_snapshot();
    if (snap->grid) {
        const auto &grid = *snap->grid;
        std::lock_guard<std::mutex> lock(settle_mu_);
        for (const core::Group &g : snap->society.groups) {
            if (!(g.roles & core::towns::kPort) || ports.count(g.id) || landing_cells.count(g.cell)) continue;
            const Vector3 land = to_godot(grid.center(g.cell));
            const auto site = village_site_overrides_.find(g.id);
            const Vector3 from = site == village_site_overrides_.end() ? land : site->second;
            Vector3 sea;
            for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e) {
                const int c = grid.neighbor(e);
                if (snap->elevation[c] > snap->params.ocean_level_m) continue;
                const Vector3 d = to_godot(grid.center(c));
                if (sea.is_zero_approx() || d.distance_squared_to(from) < sea.distance_squared_to(from)) sea = d;
            }
            if (sea.is_zero_approx()) continue;
            Dictionary d;
            d["cell"] = g.cell;
            d["land"] = land;
            d["sea"] = sea;
            d["group_id"] = g.id;
            d["busy"] = false;
            d["storm_closed"] = false;
            d["amount"] = 0.0;
            d["goods_mask"] = 0;
            out.push_back(d);
        }
    }
    return out;
}

PackedFloat32Array SimCore::harbour_bearings(const Vector3 &site_dir, double planet_km, double max_km) const {
    PackedFloat32Array out;
    std::shared_ptr<TradeViewData> data;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        data = active_trade_;
    }
    if (!data || data->sea_landings.empty()) return out;
    const Vector3 c = site_dir.normalized();
    // RegionView.frame_at
    const Vector3 up = c;
    Vector3 n = Vector3(0, 1, 0) - up * up.dot(Vector3(0, 1, 0));
    if (n.length() < 1e-5f) n = Vector3(0, 0, -1);
    n.normalize();
    const Vector3 east = n.cross(up);
    for (const SeaLandingEntry &e : data->sea_landings) {
        const Vector3 &d = e.land_dir;
        if (static_cast<double>(d.angle_to(c)) * planet_km > max_km) continue;
        const Vector3 to = d - c;
        const float x = to.dot(east);
        const float y = to.dot(n);
        if (std::fabs(x) + std::fabs(y) > 0.0f) out.push_back(std::atan2(y, x));
    }
    return out;
}

Array SimCore::get_trade_road_edges() const {
    Array out;
    std::shared_ptr<TradeViewData> data;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        data = active_trade_;
    }
    if (!data) return out;
    const size_t n = data->road_edges.size();
    out.resize(static_cast<int64_t>(n));
    for (size_t i = 0; i < n; ++i) {
        const RoadEdgeEntry &e = data->road_edges[i];
        Array item;
        item.resize(5);
        PackedVector3Array points;
        points.resize(e.points.size());
        std::memcpy(points.ptrw(), e.points.data(), e.points.size() * sizeof(Vector3));
        item[4] = points;
        item[0] = static_cast<int64_t>(e.edge_key);
        item[1] = e.dir_a;
        item[2] = e.dir_b;
        item[3] = e.paved;
        out[static_cast<int64_t>(i)] = item;
    }
    return out;
}
