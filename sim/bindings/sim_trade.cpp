#include "sim_core.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/time.hpp>

#include "societas/sim/settlements.h"
#include "societas/sim/region.h"
#include "societas/sim/river_course.h"
#include "societas/sim/buildable.h"
#include "societas/sim/river_beds.h"
#include "societas/terrain/road_line.h"
#include "societas/util/parallel.h"
#include "societas/util/thread_scratch.h"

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

inline float smoothstep_f(float e0, float e1, float x) {
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

bool includes_frustum(const std::vector<Plane> &planes, const Vector3 &cp, const Vector3 &centre, double radius,
                      double turn_margin) {
    const double margin = radius + static_cast<double>(cp.distance_to(centre)) * turn_margin;
    for (const Plane &pl : planes)
        if (pl.distance_to(centre) > margin) return false;
    return true;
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
constexpr float kWalkersKm = 4.0f;  // how near a load's people are drawn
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
    std::array<int, 6> last{};
    std::vector<std::vector<int32_t> *> into;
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
        // (the next segment of a river is mostly in the same cells as the last)
        const std::array<int, 6> box{x0, x1, y0, y1, z0, z1};
        if (box != last || k == 0) {
            last = box;
            into.clear();
            for (int x = x0; x <= x1; ++x)
                for (int y = y0; y <= y1; ++y)
                    for (int z = z0; z <= z1; ++z) into.push_back(&buckets[pack_cell(x, y, z)]);
        }
        for (std::vector<int32_t> *bucket : into) bucket->push_back(static_cast<int32_t>(k));
    }
}

void RiverMaskMirror::add_plume(const Plume &plume) {
    const int32_t index = static_cast<int32_t>(plumes.size());
    plumes.push_back(plume);
    const double pad = 1.3 * plume.long_km / planet_km;
    int low[3], high[3];
    for (int k = 0; k < 3; ++k) {
        low[k] = static_cast<int>(std::floor((plume.at[k] - pad) / step_world));
        high[k] = static_cast<int>(std::floor((plume.at[k] + pad) / step_world));
    }
    for (int x = low[0]; x <= high[0]; ++x)
        for (int y = low[1]; y <= high[1]; ++y)
            for (int z = low[2]; z <= high[2]; ++z) plume_buckets[pack_cell(x, y, z)].push_back(index);
}

double RiverMaskMirror::plume_at(const Vector3 &dir) const {
    if (plume_buckets.empty()) return 0.0;
    const auto it = plume_buckets.find(pack_cell(static_cast<int>(std::floor(dir.x / step_world)), static_cast<int>(std::floor(dir.y / step_world)),
                                                 static_cast<int>(std::floor(dir.z / step_world))));
    if (it == plume_buckets.end()) return 0.0;
    double clear = 1.0;
    for (const int32_t index : it->second) {
        const Plume &p = plumes[static_cast<size_t>(index)];
        const Vector3 d = dir - p.at;
        const double out = d.dot(p.out) * planet_km, t = out / p.long_km;
        if (t > 1.0 || t < -0.25) continue;
        // It spreads as it goes, thins, and drifts along the coast.
        const double across = d.dot(p.side) * planet_km - 0.34 * p.long_km * std::max(t, 0.0) * t;
        const double wide = p.wide_km + 0.36 * std::max(out, 0.0);
        const double here = p.strength * std::exp(-across * across / (wide * wide)) * (1.0 - smoothstep_f(0.0f, 1.0f, static_cast<float>(t))) *
                            smoothstep_f(-0.25f, 0.0f, static_cast<float>(t));
        clear *= 1.0 - std::min(here, 1.0);
    }
    return 1.0 - clear;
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
    // On the inside of a bend two stretches of the river are as near as each other, and one can lie well below
    // the other. The ground between them takes its height from both, or the valley would step where they change over.
    struct Beside {
        float dist, bed_m;
    };
    static const core::ThreadScratch<std::vector<Beside>> beside_scratch;
    std::vector<Beside> &beside = beside_scratch.get();
    beside.clear();
    auto as_near = [](float dist) { return 0.02f + std::min(0.5f * std::max(dist, 0.0f), 0.45f); };  // km farther than the nearest
    // The height of the water past a waterfall, which the bed itself leaves out (DrawnLand::relief takes it off).
    auto fallen = [&](const Segment &s, float t) {
        if (s.water < 0) return 0.0f;
        const Water &w = waters[static_cast<size_t>(s.water)];
        return w.fall_m > 0.0f && w.fall_km.x + t * (w.fall_km.y - w.fall_km.x) > 0.0f ? w.fall_m : 0.0f;
    };
    for (const int32_t idx : it->second) {
        const Segment &s = segments[static_cast<size_t>(idx)];
        const Vector3 ab = s.b - s.a;
        const float ab2 = ab.length_squared();
        const float t = ab2 > 1e-16f ? std::clamp((p - s.a).dot(ab) / ab2, 0.0f, 1.0f) : 0.0f;
        const float half = s.half_km.x + t * (s.half_km.y - s.half_km.x);
        // The chord is never longer than the way round: most of a bucket falls out here.
        const float most = (out.dist + as_near(out.dist) + half) / static_cast<float>(planet_km);
        const Water *w = s.water >= 0 ? &waters[static_cast<size_t>(s.water)] : nullptr;
        const float silt = w ? w->silt_km.x + t * (w->silt_km.y - w->silt_km.x) : 0.0f;
        // (past the tip of an arm, where its silt has thinned to nothing, the water still shoals towards it)
        const bool builds = w && std::max(w->silt_km.x, w->silt_km.y) > 0.0f;
        if (!builds && out.dist < static_cast<float>(kFar) && (most <= 0.0f || (p - s.a - ab * t).length_squared() > most * most * 1.0001f)) continue;
        if (!builds) {
            // (over a kilometre or two the chord is the distance, to well within a metre)
            const float about = (p - s.a - ab * t).length() * static_cast<float>(planet_km) - half;
            if (about > out.dist + 0.002f && about < 4.0f) {
                if (about < out.dist + as_near(out.dist)) beside.push_back({about, s.start_m + t * (s.end_m - s.start_m) - fallen(s, t)});
                continue;
            }
        }
        const Vector3 q = (s.a + ab * t).normalized();
        const float dist_pq = static_cast<float>(std::atan2(p.cross(q).length(), p.dot(q)) * planet_km);
        const float d = dist_pq - half;
        if (d < out.dist + as_near(out.dist)) beside.push_back({d, s.start_m + t * (s.end_m - s.start_m) - fallen(s, t)});
        // The land that several arms have built is the most any of them has.
        if (builds && silt - d > out.built_km) {
            out.built_km = silt - d;
            out.silt_km = silt;
        }
        if (d < out.dist) {
            out.dist = d;
            out.middle = q;
            out.bed_m = s.start_m + double(t) * (s.end_m - s.start_m);
            out.half_km = half;
            out.reach = s.reach;
            out.water = s.water;
            out.t = t;
            out.past = s.past.x + t * (s.past.y - s.past.x);
            Vector3 away = p - q * p.dot(q);
            if (away.length_squared() > 1e-14f) {
                out.away = away.normalized();
            } else {
                const Vector3 tang = q.cross(ab);
                out.away = tang.length_squared() > 1e-14f ? tang.normalized() : Vector3(0, 1, 0).cross(q).normalized();
            }
        }
    }
    if (beside.size() > 1) {
        double sum = 0.0, weight = 0.0;
        const float within = as_near(out.dist);
        for (const Beside &b : beside) {
            const double w = std::max(0.0f, 1.0f - (b.dist - out.dist) / within);
            sum += w * w * b.bed_m;
            weight += w * w;
        }
        // (a waterfall's own lip stays as it is)
        double share = 1.0, down = 0.0;
        if (out.water >= 0 && waters[static_cast<size_t>(out.water)].fall_m > 0.0f) {
            const Water &w = waters[static_cast<size_t>(out.water)];
            const double past = w.fall_km.x + out.t * (w.fall_km.y - w.fall_km.x);
            share = smoothstep_f(0.4f, 1.0f, static_cast<float>(std::abs(past)));
            down = past > 0.0 ? w.fall_m : 0.0;
        }
        out.bed_m += (sum / weight + down - out.bed_m) * share;
    }
    return out;
}

core::ChannelQuery channel_query(std::shared_ptr<const RiverMaskMirror> mask) {
    return [mask = std::move(mask)](const core::Vec3 &dir) {
        core::ChannelSample out;
        if (!mask) return out;
        const Vector3 at = to_godot(dir);
        const auto hit = mask->nearest_dir(at);
        out.plume = mask->plume_at(at);
        out.bank_km = hit.dist;
        out.half_km = hit.half_km;
        out.bed_m = hit.bed_m;
        out.silt_km = hit.silt_km;
        out.built_km = hit.built_km;
        if (hit.water >= 0) {
            const RiverMaskMirror::Water &w = mask->waters[static_cast<size_t>(hit.water)];
            auto along = [&](const Vector2 &v) { return v.x + hit.t * (v.y - v.x); };
            out.fall_m = w.fall_m;
            out.fall_km = along(w.fall_km);
        }
        return out;
    };
}

core::DrawnLand drawn_land(const core::Snapshot &s, const RiverMaskMirror *rivers) {
    return core::DrawnLand(*s.grid, s.elevation, s.config.seed, s.params.radius_km, s.params.ocean_level_m,
                           rivers ? channel_query(std::shared_ptr<const RiverMaskMirror>(std::shared_ptr<const RiverMaskMirror>(), rivers))
                                  : core::ChannelQuery{},
                           s.lake_water.get(), s.fine.get());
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
    return any_over(box, [](int32_t) { return true; });
}

void TownGround::add(int32_t group, std::shared_ptr<const std::vector<AABB>> pieces) {
    if (!pieces || pieces->empty()) return;
    AABB all = pieces->front();
    for (const AABB &p : *pieces) all = all.merge(p);
    boxes.add(static_cast<int32_t>(places.size()), all);
    places.push_back({group, std::move(pieces)});
}

bool TownGround::overlaps(const AABB &box) const {
    return boxes.any_over(box, [&](int32_t i) {
        const auto &pieces = *places[static_cast<size_t>(i)].pieces;
        return std::any_of(pieces.begin(), pieces.end(), [&](const AABB &p) { return box.intersects(p); });
    });
}

int32_t TownGround::group_at(const Vector3 &point) const {
    int32_t found = -1;
    boxes.any_over(AABB(point, Vector3()), [&](int32_t i) {
        const Place &place = places[static_cast<size_t>(i)];
        if (std::none_of(place.pieces->begin(), place.pieces->end(), [&](const AABB &p) { return p.has_point(point); })) return false;
        found = place.group;
        return true;
    });
    return found;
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

namespace {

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

Dictionary prepare_river_gpu_window_from(const CachedRiverSphere &sphere, const Vector3 &cam_target, double planet_km,
                                         double window_km) {
    constexpr float kShaderCellKm = 2.5f;
    constexpr float kCellKm = 12.0f;
    constexpr float kShaderPadKm = 2.4f;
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
    std::vector<float> falls;  // how far along its reach the waterfall is, km; below 0 for none
    std::vector<float> width_deltas;
    std::vector<std::pair<size_t, const CachedRiverSphere::Meeting *>> meetings;  // (which local segment each is)
    auto meeting = sphere.meetings.begin();
    float min_x = 1e30f, min_y = 1e30f, max_x = -1e30f, max_y = -1e30f;

    for (size_t i = 0; i < total; ++i) {
        const Vector3 &va = sphere.seg_a[i];
        const Vector3 &vb = sphere.seg_b[i];
        while (meeting != sphere.meetings.end() && static_cast<size_t>(meeting->segment) < i) ++meeting;
        if (va.dot(up) < cos_lim && vb.dot(up) < cos_lim) continue;
        if (meeting != sphere.meetings.end() && static_cast<size_t>(meeting->segment) == i) meetings.emplace_back(local_styles.size(), &*meeting);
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
        const size_t reach = static_cast<size_t>(sphere.seg_style[i].x);
        falls.push_back(reach < sphere.fall_km.size() ? sphere.fall_km[reach] : -1.0f);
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
    std::vector<float> cell_max_half(n_box, 0.0f);
    std::vector<int32_t> node_next;
    std::vector<int32_t> node_seg;
    node_next.reserve(seg_count * 4);
    node_seg.reserve(seg_count * 4);
    int low_x = std::numeric_limits<int>::max(), low_y = std::numeric_limits<int>::max();
    int high_x = std::numeric_limits<int>::min(), high_y = std::numeric_limits<int>::min();
    const float cell_rad = cell_km * 0.707107f;
    // Push in reverse segment index order so traversing head -> next preserves ascending index order.
    for (size_t ri = seg_count; ri > 0; --ri) {
        const size_t i = ri - 1;
        const size_t o = i * 5;
        const float ax = local_segs[o], ay = local_segs[o + 1];
        const float bx = local_segs[o + 2], by = local_segs[o + 3];
        const float half_km = local_segs[o + 4];
        const float pad = half_km * 1.6f + kShaderPadKm;
        const float lim = pad + cell_rad;
        const float lim2 = lim * lim;
        const float abx = bx - ax, aby = by - ay;
        const float ab2 = abx * abx + aby * aby;
        const int i0 = std::max(box_lo_x, static_cast<int>(std::floor((std::min(ax, bx) - pad) / cell_km)));
        const int i1 = std::min(box_hi_x, static_cast<int>(std::floor((std::max(ax, bx) + pad) / cell_km)));
        const int j0 = std::max(box_lo_y, static_cast<int>(std::floor((std::min(ay, by) - pad) / cell_km)));
        const int j1 = std::min(box_hi_y, static_cast<int>(std::floor((std::max(ay, by) + pad) / cell_km)));
        for (int cy = j0; cy <= j1; ++cy) {
            const float cpy = (static_cast<float>(cy) + 0.5f) * cell_km;
            for (int cx = i0; cx <= i1; ++cx) {
                const float cpx = (static_cast<float>(cx) + 0.5f) * cell_km;
                const float t = ab2 > 1e-8f ? std::clamp(((cpx - ax) * abx + (cpy - ay) * aby) / ab2, 0.0f, 1.0f) : 0.0f;
                const float dx = cpx - (ax + t * abx);
                const float dy = cpy - (ay + t * aby);
                if (dx * dx + dy * dy > lim2) continue;
                const size_t idx = static_cast<size_t>(cy - box_lo_y) * static_cast<size_t>(box_w) +
                                   static_cast<size_t>(cx - box_lo_x);
                const int32_t node = static_cast<int32_t>(node_seg.size());
                node_seg.push_back(static_cast<int32_t>(i));
                node_next.push_back(cell_head[idx]);
                cell_head[idx] = node;
                ++cell_count[idx];
                if (half_km > cell_max_half[idx]) cell_max_half[idx] = half_km;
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
    Ref<Image> grid_img = Image::create_empty(size_x, size_y, false, Image::FORMAT_RGBAF);
    float *grid_ptr = reinterpret_cast<float *>(grid_img->ptrw());
    std::memset(grid_ptr, 0, static_cast<size_t>(size_x) * static_cast<size_t>(size_y) * 4 * sizeof(float));

    // Base style table (1 texel per segment): fetched once after the loop for the winning segment. Its x says
    // where the texel about its mouth is, 0 for none and below 0 where it runs into a lake.
    std::vector<float> data;
    data.reserve((seg_count + meetings.size()) * 4 + node_seg.size() * 8);
    for (size_t i = 0; i < seg_count; ++i) {
        data.push_back(0.0f);
        data.push_back(local_styles[i].y);
        data.push_back(local_styles[i].z);
        data.push_back(falls[i]);
    }
    for (const auto &[segment, m] : meetings) {
        data[segment * 4] = static_cast<float>(data.size() / 4) * (m->lake ? -1.0f : 1.0f);
        for (const float v : {m->meet.x, m->meet.y, m->beyond.x, m->beyond.y}) data.push_back(v);
    }

    // Inline sequential 2-texel cell entries: (ax, ay, bx, by) then (half_km, width_delta, reach_idx, seg_idx).
    for (int cy = low_y; cy <= high_y; ++cy) {
        for (int cx = low_x; cx <= high_x; ++cx) {
            const size_t idx = static_cast<size_t>(cy - box_lo_y) * static_cast<size_t>(box_w) +
                               static_cast<size_t>(cx - box_lo_x);
            const int32_t cnt = cell_count[idx];
            if (cnt == 0) continue;
            const size_t at = (static_cast<size_t>(cy - low_y) * static_cast<size_t>(size_x) +
                               static_cast<size_t>(cx - low_x)) *
                              4;
            grid_ptr[at] = static_cast<float>(data.size() / 4);
            grid_ptr[at + 1] = static_cast<float>(cnt);
            grid_ptr[at + 2] = cell_max_half[idx];
            grid_ptr[at + 3] = 0.0f;
            for (int32_t node = cell_head[idx]; node >= 0; node = node_next[static_cast<size_t>(node)]) {
                const int32_t index = node_seg[static_cast<size_t>(node)];
                const size_t o = static_cast<size_t>(index) * 5;
                data.push_back(local_segs[o]);
                data.push_back(local_segs[o + 1]);
                data.push_back(local_segs[o + 2]);
                data.push_back(local_segs[o + 3]);
                data.push_back(local_segs[o + 4]);
                data.push_back(width_deltas[index]);
                data.push_back(local_styles[index].x);
                data.push_back(static_cast<float>(index));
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
                                        double window_km) {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    auto sphere = std::make_shared<CachedRiverSphere>();
    sphere->serial = serial;
    sphere->planet_km = std::max(planet_km, 1.0);

    if (!s.has_planet || !s.grid) {
        std::shared_ptr<const CachedRiverSphere> old_sphere;
        std::shared_ptr<const RiverMaskMirror> old_mask;
        {
            std::lock_guard<std::mutex> lock(spatial_mu_);
            old_sphere = std::move(river_sphere_);
            river_sphere_ = sphere;
            old_mask = std::move(river_mask_);
            river_mask_ = std::make_shared<RiverMaskMirror>();
            note_river_change(river_prints_of(*river_mask_));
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
    std::vector<int32_t> incoming(static_cast<size_t>(n_cells), 0);
    for (int i = 0; i < rcount; ++i) {
        const ReachSpec &rs = reaches[static_cast<size_t>(i)];
        sphere->from_dirs[static_cast<size_t>(i)] = rs.from_dir;
        sphere->to_dirs[static_cast<size_t>(i)] = rs.to_dir;
        downstream[static_cast<size_t>(rs.cell)] = i;
        ++incoming[static_cast<size_t>(rs.to)];
        const int32_t prior = upstream[static_cast<size_t>(rs.to)];
        if (prior < 0 || rs.flow > reaches[static_cast<size_t>(prior)].flow) upstream[static_cast<size_t>(rs.to)] = i;
    }

    // Where each reach's water stands at its two ends, metres above the sea: the land's own height, but
    // never higher than the water that comes to it. Where the way out of a hollow crosses a rise the river
    // has cut down through it, so no river is drawn running uphill. A lake's water stands at its drawn level.
    const double R = s.params.radius_km;
    const double sea = s.params.ocean_level_m;
    const core::LakeWater *lakes = s.lake_water && !s.lake_water->empty() ? s.lake_water.get() : nullptr;
    // A cell's height with what was shaped below its size.
    auto ground_m = [&](int32_t c) {
        return s.elevation[static_cast<size_t>(c)] + (s.fine ? s.fine->height_m(s.grid->center(c)) : 0.0);
    };
    std::vector<float> node_m(static_cast<size_t>(n_cells), 0.0f);
    std::vector<int32_t> waiting(static_cast<size_t>(n_cells), 0);
    for (const ReachSpec &rs : reaches) {
        for (const int32_t c : {rs.cell, rs.to}) {
            const double own = core::lake_cell(lakes, c) ? lakes->level_m[static_cast<size_t>(c)] : ground_m(c);
            node_m[static_cast<size_t>(c)] = static_cast<float>(std::max(0.0, own - sea));
        }
        ++waiting[static_cast<size_t>(rs.to)];
    }
    constexpr float kDeepestGorgeM = 110.0f;
    std::vector<int32_t> order;  // every reach before the one it runs into
    std::vector<uint8_t> sunk(reaches.size(), 0);
    order.reserve(reaches.size());
    for (int i = 0; i < rcount; ++i)
        if (waiting[static_cast<size_t>(reaches[static_cast<size_t>(i)].cell)] == 0) order.push_back(i);
    for (size_t k = 0; k < order.size(); ++k) {
        const ReachSpec &rs = reaches[static_cast<size_t>(order[k])];
        const float from = node_m[static_cast<size_t>(rs.cell)];
        float &to = node_m[static_cast<size_t>(rs.to)];
        if (!core::lake_cell(lakes, rs.to) && to > from) {
            // Out of a hollow too deep to cut a way from, the water goes underground and comes up beyond.
            const float own = static_cast<float>(ground_m(rs.to) - sea);
            if (own - from > kDeepestGorgeM) sunk[static_cast<size_t>(order[k])] = 1;
            else to = from;
        }
        const int32_t next = downstream[static_cast<size_t>(rs.to)];
        if (--waiting[static_cast<size_t>(rs.to)] == 0 && next >= 0) order.push_back(next);
    }
    // A river that comes to a lake lying a little higher than its own bed has silted that bed up.
    for (size_t k = order.size(); k > 0; --k) {
        const int32_t i = order[k - 1];
        const ReachSpec &rs = reaches[static_cast<size_t>(i)];
        float &from = node_m[static_cast<size_t>(rs.cell)];
        const float to = node_m[static_cast<size_t>(rs.to)];
        if (!sunk[static_cast<size_t>(i)] && from < to && !core::lake_cell(lakes, rs.cell)) from = std::min(to + 0.2f, from + 40.0f);
    }

    // Out of a lake that lies lower than the next one on its way no water is drawn: it finds its way underground.
    if (lakes) {
        std::vector<float> ahead(static_cast<size_t>(n_cells), 0.0f);  // the level of the next lake
        for (size_t k = order.size(); k > 0; --k) {
            const int32_t i = order[k - 1];
            const ReachSpec &rs = reaches[static_cast<size_t>(i)];
            const float level = core::lake_cell(lakes, rs.to) ? node_m[static_cast<size_t>(rs.to)] : ahead[static_cast<size_t>(rs.to)];
            if (core::lake_cell(lakes, rs.cell) && level > node_m[static_cast<size_t>(rs.cell)] + 1.0f) sunk[static_cast<size_t>(i)] = 1;
            if (!sunk[static_cast<size_t>(i)]) ahead[static_cast<size_t>(rs.cell)] = level;
        }
    }

    struct ReachOut {
        std::vector<Vector3> course_dirs;
        std::vector<Vector3> seg_a;
        std::vector<Vector3> seg_b;
        std::vector<Vector2> seg_half;
        std::vector<Vector3> seg_style;
        std::vector<Vector2> seg_bed;  // metres above the sea at each end
        std::vector<Vector2> seg_km;   // how far down the reach each end is
        size_t course_segs = 0;        // the first of them: the river's own course, without its arms and old bends
        double fall_m = 0.0, past_fall_km = 0.0;  // its waterfall, and where that stops being reckoned apart from the bed
        std::vector<RiverMaskMirror::Water> seg_water;
        std::vector<RiverMaskMirror::Plume> plumes;
        std::vector<CachedRiverSphere::Meeting> meetings;
        std::vector<CachedRiverSphere::Fall> falls;
        float fall_km = -1.0f;         // along the reach, where it has a waterfall
    };
    std::vector<ReachOut> per_reach(reaches.size());
    std::vector<core::river_beds::Reach> bed_reaches(reaches.size());
    const auto past_fall = [](const ReachOut &ro, size_t k) { return ro.fall_m > 0.0 && 0.5 * (ro.seg_km[k].x + ro.seg_km[k].y) > ro.past_fall_km; };
    const core::DrawnLand country = drawn_land(s, nullptr);
    constexpr double kCountryCarriesM = 4.0;  // a river stands no higher than this over the land beside it
    const double pkm = sphere->planet_km;
    const core::GradientNoise noise = core::terrain_noise(s.config.seed);
    const double cell_km = core::cell_spacing_km(*s.grid, R);
    auto shore_at = [&](const Vector3 &dir, bool sea_shore) {
        const core::Vec3 d = core::normalize(to_core(dir));
        const core::CellBlend near = core::shore_cells(*s.grid, noise, R, cell_km, d);
        core::CoastShore shore;
        if (sea_shore) shore = core::coast_shore(s.elevation, sea, noise, R, cell_km, d, near);
        else shore.shore_km = core::lake_shore(*lakes, noise, d, near).shore_km;
        return shore;
    };
    // The level of the lake at a place, metres above the sea, or below 0 where there is none.
    auto lake_level_m = [&](const Vector3 &dir) {
        if (!lakes) return -1.0;
        const core::Vec3 d = core::normalize(to_core(dir));
        const core::LakeShore shore = core::lake_shore(*lakes, noise, d, core::shore_cells(*s.grid, noise, R, cell_km, d));
        return shore.shore_km > 0.0 ? shore.level_m - sea : -1.0;
    };
    // How far inside standing water of any kind a place is, km; below 0 outside. And whether there is any near a cell.
    constexpr double kOffWaterKm = 0.5;
    auto in_water_km = [&](const Vector3 &dir) {
        const core::Vec3 d = core::normalize(to_core(dir));
        const core::CellBlend near = core::shore_cells(*s.grid, noise, R, cell_km, d);
        const double at_sea = core::coast_shore(s.elevation, sea, noise, R, cell_km, d, near).shore_km;
        return lakes ? std::max(at_sea, core::lake_shore(*lakes, noise, d, near).shore_km) : at_sea;
    };
    auto by_water = [&](int32_t c, bool lakes_alone = false) {
        const auto wet = [&](int32_t n) { return (!lakes_alone && s.elevation[static_cast<size_t>(n)] <= sea) || core::lake_cell(lakes, n); };
        if (wet(c)) return true;
        for (int e = s.grid->neighbor_begin(c); e < s.grid->neighbor_end(c); ++e)
            if (wet(s.grid->neighbor(e))) return true;
        return false;
    };
    std::vector<uint8_t> cut;  // cells on a course the player cut: the water keeps to its channel there
    // The water passes through each district, not through its middle (core::river_node). Every reach
    // meeting in a district shares the one point. Lakes and the sea keep their centres; the route lookups
    // keep cells.
    {
        cut = s.craft ? core::cut_cells(s.craft->guides, s.elevation) : std::vector<uint8_t>(static_cast<size_t>(n_cells), 0);
        auto node = [&](int32_t c) {
            if (s.elevation[static_cast<size_t>(c)] <= s.society.sea_level_m || core::lake_cell(lakes, c))
                return to_godot(s.grid->center(c));
            const int32_t in = upstream[static_cast<size_t>(c)], out_r = downstream[static_cast<size_t>(c)];
            const Vector3 at = to_godot(core::river_node(*s.grid, s.config.seed, c, in >= 0 ? reaches[static_cast<size_t>(in)].cell : -1,
                                                         out_r >= 0 ? reaches[static_cast<size_t>(out_r)].to : -1, &s.elevation,
                                                         cut[static_cast<size_t>(c)] ? s.fine.get() : nullptr));
            if (!by_water(c) || in_water_km(at) < -kOffWaterKm) return at;
            // A bay or a lake next door reaches over it: to the nearest ground that is dry.
            const Vector3 east = Vector3(-at.z, 0.0f, at.x).normalized(), north = east.cross(at);
            for (double away = 1.0; away <= 13.0; away += 1.0)
                for (int k = 0; k < 16; ++k) {
                    const double turn = core::kTwoPi * k / 16.0;
                    const Vector3 to = (at + (east * static_cast<float>(std::cos(turn)) + north * static_cast<float>(std::sin(turn))) * static_cast<float>(away / pkm)).normalized();
                    if (in_water_km(to) < -kOffWaterKm) return to;
                }
            return at;
        };
        // (once for each district, whatever number of reaches meet there)
        std::vector<int32_t> met;
        std::vector<uint8_t> seen(static_cast<size_t>(n_cells), 0);
        for (const ReachSpec &rs : reaches)
            for (const int32_t c : {rs.cell, rs.to})
                if (!std::exchange(seen[static_cast<size_t>(c)], uint8_t{1})) met.push_back(c);
        std::vector<Vector3> at(static_cast<size_t>(n_cells));
        core::parallel_for(static_cast<int>(met.size()), core::parallel_threads(), [&](int begin, int end) {
            for (int k = begin; k < end; ++k) at[static_cast<size_t>(met[static_cast<size_t>(k)])] = node(met[static_cast<size_t>(k)]);
        }, 64);
        for (ReachSpec &rs : reaches) {
            rs.from_dir = at[static_cast<size_t>(rs.cell)];
            rs.to_dir = at[static_cast<size_t>(rs.to)];
        }
    }

    core::parallel_for(
        rcount, core::parallel_threads(),
        [&](int begin, int end) {
            namespace courses = core::courses;
            for (int i = begin; i < end; ++i) {
                const ReachSpec &rs = reaches[static_cast<size_t>(i)];
                const Vector3 &source = rs.from_dir;
                const Vector3 &outlet = rs.to_dir;
                const Vector3 up = (source + outlet).normalized();
                Vector3 north = Vector3(0, 1, 0) - up * up.y;
                if (north.length() < 1e-5f) north = Vector3(0, 0, -1);
                north.normalize();
                const Vector3 east = north.cross(up);
                auto flat = [&](const Vector3 &d) { return local_of_frame(d, up, north, east, pkm); };
                auto round = [&](const courses::Point &p) {
                    return dir_of_frame(Vector2(static_cast<float>(p.x), static_cast<float>(p.y)), up, north, east, pkm);
                };
                auto point = [](const Vector2 &v) { return courses::Point{v.x, v.y}; };

                const Vector2 a = flat(source), b = flat(outlet);
                const Vector2 forward = (b - a).normalized();
                Vector2 enter = forward, leave = forward;
                bool from_below = false;  // the trunk runs back the way this stream came
                const int32_t prior = upstream[static_cast<size_t>(rs.cell)];
                const int32_t next_r = downstream[static_cast<size_t>(rs.to)];
                if (prior >= 0)
                    enter = ((a - flat(reaches[static_cast<size_t>(prior)].from_dir)).normalized() + forward).normalized();
                if (next_r >= 0) {
                    const int32_t trunk = upstream[static_cast<size_t>(rs.to)];
                    const Vector2 trunk_dir = (b - flat(reaches[static_cast<size_t>(trunk)].from_dir)).normalized();
                    leave = (trunk_dir + (flat(reaches[static_cast<size_t>(next_r)].to_dir) - b).normalized()).normalized();
                    if (i != trunk) {
                        // A side stream comes in on its own line, and never at less than a fair angle to the trunk:
                        // turned to run with it, the two would lie side by side before meeting, and one that
                        // comes from downstream would hook back and tangle with it.
                        from_below = forward.dot(leave) < -0.25f;
                        const float off = leave.angle_to(forward), least = 0.6f;
                        leave = std::abs(off) < least ? leave.rotated(off < 0.0f ? -least : least) : forward;
                    }
                }
                const uint32_t seed = static_cast<uint32_t>(rs.cell) * 2654435761u ^ static_cast<uint32_t>(s.config.seed);
                auto chance = [&](uint32_t k) {
                    uint32_t h = (seed + k * 0x9E3779B9u) * 0x2C1B3C6Du;
                    h ^= h >> 14;
                    h *= 0x297A2D39u;
                    return (h ^ (h >> 15)) / 4294967296.0;
                };
                const float phase = static_cast<float>(core::kTwoPi * chance(1));
                const float width = river_width_km(rs.flow);
                const float half_km = width * 0.5f;
                const float width_in =
                    prior < 0 ? width * 0.8f : 0.5f * (width + river_width_km(reaches[static_cast<size_t>(prior)].flow));
                const bool to_lake = !rs.mouth && core::lake_cell(lakes, rs.to);
                const bool ends_in_water = rs.mouth || to_lake;
                const float width_out = ends_in_water || next_r < 0
                                            ? width : 0.5f * (width + river_width_km(reaches[static_cast<size_t>(next_r)].flow));

                // A river that comes out of a lake begins at its shore, and one that never leaves it is not drawn:
                // land another river has built out into the lake would show it.
                double leaves_t = 0.0;
                bool drowned = false;
                if (core::lake_cell(lakes, rs.cell)) {
                    int k = 0;
                    while (k <= 24 && shore_at(dir_of_frame(a.lerp(b, k / 24.0f), up, north, east, pkm), false).shore_km > 0.0) ++k;
                    leaves_t = std::min(k, 24) / 24.0;
                    drowned = k > 24;
                }

                // Where the reach meets standing water, and what it does there.
                Vector2 finish = b;
                double shore_t = 1.0;
                core::CoastShore shore;
                if (ends_in_water) {
                    double dry = leaves_t, wet = 1.0;
                    for (int k = static_cast<int>(std::lround(24.0 * leaves_t)) + 1; k <= 24; ++k)
                        if (shore_at(dir_of_frame(a.lerp(b, k / 24.0f), up, north, east, pkm), rs.mouth).shore_km > 0.0) {
                            wet = k / 24.0;
                            break;
                        } else dry = k / 24.0;
                    for (int k = 0; k < 9; ++k) {
                        const double mid = 0.5 * (dry + wet);
                        (shore_at(dir_of_frame(a.lerp(b, static_cast<float>(mid)), up, north, east, pkm), rs.mouth).shore_km > 0.0 ? wet : dry) = mid;
                    }
                    shore_t = dry;
                    finish = a.lerp(b, static_cast<float>(shore_t));
                    // It turns to face the open water for its last few kilometres.
                    Vector2 open = forward * 1.5f;
                    for (int k = 0; k < 8; ++k) {
                        const Vector2 look = Vector2(1, 0).rotated(static_cast<float>(core::kTwoPi * k / 8.0));
                        open += look * static_cast<float>(std::clamp(shore_at(dir_of_frame(finish + look * 4.0f, up, north, east, pkm), rs.mouth).shore_km, -4.0, 4.0) * 0.25);
                    }
                    leave = open.length_squared() > 0.01f ? open.normalized() : forward;
                    // Beside a second shore that can be a way along the land: then the way to the deepest water near by.
                    auto depth_that_way = [&](const Vector2 &way) {
                        return shore_at(dir_of_frame(finish + way * 1.2f, up, north, east, pkm), rs.mouth).shore_km;
                    };
                    double best = depth_that_way(leave);
                    if (best < 0.4)
                        for (int k = 0; k < 16; ++k) {
                            const Vector2 look = Vector2(1, 0).rotated(static_cast<float>(core::kTwoPi * k / 16.0));
                            const double depth = depth_that_way(look);
                            if (depth > best) {
                                best = depth;
                                leave = look;
                            }
                        }
                }
                const double reach_km = std::max(1.0f, a.distance_to(finish));
                const float from_m = node_m[static_cast<size_t>(rs.cell)];
                float to_m = rs.mouth ? 0.0f : node_m[static_cast<size_t>(rs.to)];
                double cliff = 0.0;
                bool leaps = false;
                if (rs.mouth) {
                    const Vector3 brink = dir_of_frame(finish - forward * 0.12f, up, north, east, pkm);
                    cliff = core::cliff_height_m(shore_at(brink, true), noise, R, core::normalize(to_core(brink)));
                    // A stream is too weak to cut the cliff down as fast as the sea wears it back: it leaps off.
                    leaps = half_km < 0.045f && cliff > 4.0;
                    if (leaps) to_m = std::min(static_cast<float>(cliff), 0.85f * from_m);
                }

                double rise = 0.0;
                for (int e = s.grid->neighbor_begin(rs.cell); e < s.grid->neighbor_end(rs.cell); ++e)
                    rise = std::max(rise, std::abs(std::max<double>(s.elevation[static_cast<size_t>(rs.cell)], sea) -
                                                   std::max<double>(s.elevation[static_cast<size_t>(s.grid->neighbor(e))], sea)));
                const double rock = std::clamp((rise - 90.0) / 700.0, 0.0, 1.0);
                const double drop = std::max(0.0f, from_m - to_m);

                // A waterfall, where a river comes down hard ground: a good part of its drop at one place.
                double fall_m = 0.0, fall_t = 0.0;
                if (drop > 45.0 && width > 0.030f && reach_km > 14.0 && chance(2) < 0.15 + 0.5 * rock) {
                    fall_m = std::clamp(0.30 * drop, 12.0, 42.0) * (0.75 + 0.4 * chance(3));
                    fall_t = 0.34 + 0.32 * chance(4);
                }
                const double slope = (drop - fall_m) / reach_km;
                // In a channel cut for it the river has no room to swing.
                const bool confined = cut[static_cast<size_t>(rs.cell)] && cut[static_cast<size_t>(rs.to)];
                // (one that comes back beside the trunk has no room to swing either)
                const double turn = std::min(courses::turning(slope, half_km, rock), confined || from_below ? 0.3 : 10.0);

                // A river that brings its silt to open water builds land there: a great slow one a delta of many
                // arms, a small one a blunt point about its channel. Under a high coast, and where the tide
                // keeps it clear, it ends in a widening mouth.
                double delta_km = 0.0, back_km = 0.0;
                std::vector<courses::Arm> arms;
                if (ends_in_water && !drowned && !leaps && width > (rs.mouth ? 0.036f : 0.07f) && slope < (rs.mouth ? 9.0 : 5.0) && cliff < 14.0 &&
                    chance(5) < (rs.mouth ? 0.92 : 0.85)) {
                    delta_km = std::clamp(0.8 + 13.0 * width, 1.2, 8.5) * (0.8 + 0.4 * chance(6)) * (to_lake ? 0.7 : 1.0);
                    back_km = std::min(0.34 * delta_km + 0.4, 0.45 * reach_km);
                    // Its main arm has to come to the water, or there is no delta. Another that does not is no
                    // arm, and nor is one that starts from it.
                    auto dry_end = [&](const courses::Arm &arm) { return shore_at(round(arm.points.back()), rs.mouth).shore_km < 0.3; };
                    const courses::Point apex = point(finish - leave * static_cast<float>(back_km));
                    for (uint32_t k = 0; k < 4 && (arms.empty() || dry_end(arms.front())); ++k)
                        arms = courses::delta(apex, point(leave), back_km + delta_km, half_km, seed + k);
                    if (dry_end(arms.front())) {
                        arms.clear();
                        delta_km = back_km = 0.0;
                    }
                    for (size_t k = 1; k < arms.size();) {
                        bool joined = false;
                        for (size_t o = 0; o < k && !joined; ++o)
                            for (const courses::Point &q : arms[o].points)
                                joined = joined || (q.x == arms[k].points.front().x && q.y == arms[k].points.front().y);
                        if (joined && !dry_end(arms[k])) ++k;
                        else arms.erase(arms.begin() + static_cast<ptrdiff_t>(k));
                    }
                }
                const courses::Point head = point(finish - leave * static_cast<float>(back_km));
                std::vector<std::vector<courses::Point>> oxbows;
                std::vector<courses::Point> line = courses::course(
                    point(a), head, point(enter), point(leave), half_km, turn, seed, rock < 0.4 && slope < 1.6 ? &oxbows : nullptr,
                    incoming[static_cast<size_t>(rs.to)] > 1 ? 1.2 : 0.85);  // (calmer into a meeting of waters)
                // It goes round a bay or a lake that is not its own, where there is a way round.
                if (!drowned && (by_water(rs.cell) || by_water(rs.to))) {
                    double long_km = 0.0;
                    for (size_t k = 1; k < line.size(); ++k) long_km += std::hypot(line[k].x - line[k - 1].x, line[k].y - line[k - 1].y);
                    const double off_km = 0.15 + half_km;
                    line = courses::around_water(std::move(line), leaves_t > 0.0 ? leaves_t * long_km + 1.0 : 0.0, ends_in_water ? long_km - 1.5 : long_km,
                                                 off_km, [&](const courses::Point &p) { return in_water_km(round(p)); });
                }

                ReachOut &ro = per_reach[static_cast<size_t>(i)];
                for (const courses::Point &p : line) ro.course_dirs.push_back(round(p));
                ro.course_dirs.front() = source;
                const size_t shore_at_point = ro.course_dirs.size() - 1;
                if (delta_km > 0.0) {
                    for (size_t k = 1; k < arms.front().points.size(); ++k) ro.course_dirs.push_back(round(arms.front().points[k]));
                } else if (!ends_in_water) {
                    ro.course_dirs.back() = outlet;
                }
                std::vector<Vector3> dirs = ro.course_dirs;
                // Out past its mouth its water runs on for a way, spreading, as far as there is water to run into.
                auto run_out = [&](const courses::Point &mouth, const courses::Point &way, double wide_km) {
                    const double most = std::clamp(9.0 * wide_km, 0.7, 2.8);
                    double out = 0.3;
                    while (out < most && shore_at(round({mouth.x + way.x * (out + 0.2), mouth.y + way.y * (out + 0.2)}), rs.mouth).shore_km > 0.05) out += 0.2;
                    return round({mouth.x + way.x * out, mouth.y + way.y * out});
                };
                auto last_way = [](const courses::Arm &arm) {
                    const courses::Point &p = arm.points[arm.points.size() - 2], &q = arm.points.back();
                    const double l = std::max(std::hypot(q.x - p.x, q.y - p.y), 1e-9);
                    return courses::Point{(q.x - p.x) / l, (q.y - p.y) / l};
                };
                if (ends_in_water)
                    dirs.push_back(delta_km > 0.0 ? run_out(arms.front().points.back(), last_way(arms.front()), 2.0 * arms.front().half_out)
                                                  : run_out(point(finish), point(leave), 2.0 * width));
                std::vector<double> at(dirs.size(), 0.0);
                for (size_t k = 1; k < dirs.size(); ++k) at[k] = at[k - 1] + dirs[k - 1].angle_to(dirs[k]) * pkm;
                const double total = at.back();
                if (sunk[static_cast<size_t>(i)] || drowned || total < 0.001) continue;
                double start_km = 0.0;
                if (leaves_t > 0.0) {
                    for (size_t k = 0; k + 1 < dirs.size() && start_km >= at[k]; ++k)
                        for (double km = at[k]; km < at[k + 1]; km += 0.25) {
                            const float t = static_cast<float>((km - at[k]) / (at[k + 1] - at[k]));
                            start_km = km;
                            if (shore_at(dirs[k].slerp(dirs[k + 1], t).normalized(), false).shore_km <= 0.0) {
                                start_km = -km;
                                break;
                            }
                        }
                    start_km = std::max(0.0, std::abs(start_km) - 0.5);
                    // (where it comes back to the same lake further on, past an island or a head, it begins there)
                    const double most_km = at[ro.course_dirs.size() - 1] - (ends_in_water ? 2.0 : 0.0);
                    for (size_t k = 0; k + 1 < dirs.size(); ++k)
                        for (double km = std::max(at[k], start_km + 0.5); km < std::min(at[k + 1], most_km); km += 0.25)
                            if (std::abs(lake_level_m(dirs[k].slerp(dirs[k + 1], static_cast<float>((km - at[k]) / (at[k + 1] - at[k]))).normalized()) - from_m) < 0.5) start_km = km;
                }
                const double land_km = std::max(at[ro.course_dirs.size() - 1], 1e-6);  // to the end of its dry course
                const double apex_km = at[shore_at_point];
                // (a waterfall's reach ends above the head of its delta)
                const double fall_km = delta_km > 0.0 ? std::min(fall_t * land_km, apex_km - 3.2) : fall_t * land_km;
                if (fall_m > 0.0) ro.fall_km = static_cast<float>(fall_km);
                const double foot_km = fall_km + 0.008 + 0.0017 * fall_m;  // (DrawnLand::relief sets how far out the drop runs)
                // The pool a fall has dug at its foot. A great river's opens more slowly, and less for its size: one
                // that widened faster than it runs would reach round behind the lip and bend it into an arc.
                const double pool = std::clamp(0.5 * (width_in + (width_out - width_in) * fall_t) / 0.03, 1.0, 8.0);
                const double pool_wide = 1.1 / std::sqrt(pool);

                // How far the river's water has turned into the sea's or the lake's, and past its mouth how far it
                // has spread and died away in it.
                const double turns_km = std::min(std::clamp(14.0 * width, 0.8, 8.0), 0.5 * land_km);
                auto of_delta = [](double out) { return std::clamp(out / 0.8, 0.0, 1.0); };
                // (how far out across its delta the main arm is)
                auto out_at = [&](double km) {
                    if (km <= apex_km) return 0.0;
                    if (km >= land_km) return 1.0;
                    size_t k = 1;
                    while (k + 1 < arms.front().out.size() && at[shore_at_point + k] < km) ++k;
                    const double from = at[shore_at_point + k - 1], to = at[shore_at_point + k];
                    const double out0 = arms.front().out[k - 1], out1 = arms.front().out[k];
                    return out0 + (out1 - out0) * std::clamp((km - from) / std::max(to - from, 1e-9), 0.0, 1.0);
                };
                const double apex_m = std::min<double>(to_m + 0.7 * (back_km + delta_km), from_m);
                auto meet_at = [&](double km) {
                    if (!ends_in_water || leaps) return 0.0;
                    if (delta_km <= 0.0) return std::clamp((km - land_km) / turns_km + 1.0, 0.0, 1.0);
                    return of_delta(out_at(km));
                };
                // (a delta's arms open from the end of their banks on)
                constexpr double kOpening = 0.3;
                auto spread = [](double beyond) { return 1.0 + 3.4 * beyond; };
                const double tip_km = delta_km > 0.0 ? at[at.size() - 3] : land_km;
                auto beyond_at = [&](double km) {
                    const double past = total > land_km + 1e-6 ? std::clamp((km - land_km) / (total - land_km), 0.0, 1.0) : 0.0;
                    if (delta_km <= 0.0) return past;
                    return km <= tip_km ? 0.0 : km < land_km ? kOpening * (km - tip_km) / (land_km - tip_km) : kOpening + (1.0 - kOpening) * past;
                };
                auto widened = [&](double beyond) { return delta_km > 0.0 ? spread(beyond) : 1.0 + 1.4 * beyond; };
                auto meets = [&](double meet0, double meet1, double beyond0, double beyond1) {
                    if (meet0 <= 0.0 && meet1 <= 0.0) return;
                    CachedRiverSphere::Meeting m;
                    m.segment = static_cast<int32_t>(ro.seg_a.size()) - 1;
                    m.lake = to_lake;
                    m.meet = Vector2(static_cast<float>(meet0), static_cast<float>(meet1));
                    m.beyond = Vector2(static_cast<float>(beyond0), static_cast<float>(beyond1));
                    m.spread = Vector2(static_cast<float>(widened(beyond0)), static_cast<float>(widened(beyond1)));
                    ro.meetings.push_back(m);
                };

                // Sample both ends so adjoining segments agree even where the channel narrows. Ease back to
                // the flow's own width at nodes. The outside of a bend is worn wide.
                auto radius_at = [&](double km) {
                    const double t = std::min(1.0, km / land_km);
                    double radius = 0.5 * (width_in + (width_out - width_in) * t);
                    const double fade = smoothstep_f(0, 1.2f, static_cast<float>(std::min(km, total - km)));
                    const double angle = km * core::kTwoPi / std::clamp(width * 22.0f, 2.4f, 8.0f);
                    if (fall_m > 0.0) {
                        const float below = static_cast<float>((km - foot_km) / pool);
                        radius *= 1.0 + pool_wide * smoothstep_f(0.0f, 0.05f, below) * (1.0 - smoothstep_f(0.09f, 0.28f, below));
                    }
                    radius *= 1.0 + fade * (0.17 * std::sin(angle + phase) + 0.10 * std::sin(angle * 1.87 - phase));
                    if (delta_km > 0.0) {
                        const double main = 2.0 * arms.front().half_in / width;
                        radius *= 1.0 + (main - 1.0) * smoothstep_f(-0.4f, 0.4f, static_cast<float>(km - apex_km));
                        radius *= spread(beyond_at(km));
                    } else if (ends_in_water) {
                        const double flare = std::min(6.0, 26.0 * width);
                        const double open = smoothstep_f(static_cast<float>(-flare), 0.4f, static_cast<float>(km - land_km));
                        radius *= (1.0 + (leaps ? 0.0 : 2.1) * open * open) * widened(beyond_at(km));
                    }
                    return radius;
                };
                auto bed_at = [&](double km) {
                    // The bed falls quickly in its upper course and hardly at all near its end.
                    // Over a delta it has all but come down already: only its silt's own gentle slope is left.
                    if (delta_km > 0.0 && km >= apex_km) return to_m + (apex_m - to_m) * (1.0 - out_at(km));
                    const double end_km = delta_km > 0.0 ? std::max(apex_km, 1e-6) : land_km, end_m = delta_km > 0.0 ? apex_m : to_m;
                    const double t = std::clamp(km / end_km, 0.0, 1.0);
                    const double f = 0.5 * t * t * (3 - 2 * t) + 0.5 * (1.0 - (1.0 - t) * (1.0 - t));
                    double bed = from_m + (end_m + fall_m - from_m) * f;
                    if (fall_m > 0.0 && km > fall_km + 3.0) bed -= fall_m;
                    return bed;
                };
                auto silt_at = [&](double km) {
                    if (delta_km <= 0.0) return 0.0;
                    const std::vector<double> &silt = arms.front().silt_km;
                    if (km >= land_km) return 0.0;
                    if (km < apex_km) return silt.front() * std::max(0.0, 1.0 + (km - apex_km) / 1.5);
                    size_t k = 1;
                    while (k + 1 < silt.size() && at[shore_at_point + k] < km) ++k;
                    const double from = at[shore_at_point + k - 1], to = at[shore_at_point + k];
                    return silt[k - 1] + (silt[k] - silt[k - 1]) * std::clamp((km - from) / std::max(to - from, 1e-9), 0.0, 1.0);
                };
                auto add = [&](const Vector3 &p, const Vector3 &q, double km, double span, float r0, float r1, double silt0,
                               double silt1, double bed0, double bed1, bool own) {
                    if (span <= 0.00001) return;
                    ro.seg_a.push_back(p);
                    ro.seg_b.push_back(q);
                    ro.seg_half.emplace_back(r0, r1);
                    ro.seg_style.push_back(Vector3(static_cast<float>(i), static_cast<float>(std::min(km / total, 1.0)),
                                                   static_cast<float>(span / total)));
                    ro.seg_bed.emplace_back(static_cast<float>(bed0), static_cast<float>(bed1));
                    ro.seg_km.emplace_back(static_cast<float>(km), static_cast<float>(km + span));
                    RiverMaskMirror::Water water;
                    water.silt_km = Vector2(static_cast<float>(silt0), static_cast<float>(silt1));
                    if (own && fall_m > 0.0 && std::abs(km + 0.5 * span - fall_km) < 3.0) {
                        water.fall_m = static_cast<float>(fall_m);
                        water.fall_km = Vector2(static_cast<float>(km - fall_km), static_cast<float>(km + span - fall_km));
                    }
                    ro.seg_water.push_back(water);
                };
                for (size_t k = 0; k + 1 < dirs.size(); ++k) {
                    // Break the course at the edges of a waterfall's reach, and long straights into shorter ones.
                    std::vector<double> cuts{at[k], at[k + 1]};
                    if (fall_m > 0.0)
                        for (const double edge : {fall_km - 3.0, foot_km, foot_km + 0.025 * pool, foot_km + 0.05 * pool, foot_km + 0.09 * pool, foot_km + 0.15 * pool, foot_km + 0.21 * pool, foot_km + 0.28 * pool, fall_km + 3.0})
                            if (edge > at[k] + 1e-4 && edge < at[k + 1] - 1e-4) cuts.push_back(edge);
                    if (ends_in_water && delta_km <= 0.0)
                        for (const double back : {0.75, 0.5, 0.3, 0.14, 0.0}) {
                            const double edge = land_km - back * std::min(6.0, 26.0 * width);  // its mouth opens in an even curve
                            if (edge > at[k] + 0.05 && edge < at[k + 1] - 0.05) cuts.push_back(edge);
                        }
                    if (start_km > at[k] + 1e-4 && start_km < at[k + 1] - 1e-4) cuts.push_back(start_km);
                    std::sort(cuts.begin(), cuts.end());
                    if (fall_m > 0.0 && fall_km >= at[k] && fall_km < at[k + 1]) {
                        const Vector3 lip = dirs[k].slerp(dirs[k + 1], static_cast<float>((fall_km - at[k]) / std::max(at[k + 1] - at[k], 1e-9))).normalized();
                        ro.falls.push_back({lip, (dirs[k + 1] - dirs[k]).normalized(), static_cast<float>(radius_at(fall_km)), false});
                    }
                    for (size_t c = 0; c + 1 < cuts.size(); ++c) {
                        if (cuts[c + 1] <= start_km + 1e-4) continue;
                        const double long_km = std::max(at[k + 1] - at[k], 1e-9);
                        const Vector3 p = c == 0 ? dirs[k] : dirs[k].slerp(dirs[k + 1], static_cast<float>((cuts[c] - at[k]) / long_km)).normalized();
                        const Vector3 q = c + 2 == cuts.size() ? dirs[k + 1] : dirs[k].slerp(dirs[k + 1], static_cast<float>((cuts[c + 1] - at[k]) / long_km)).normalized();
                        const double inside = 1e-6;  // which side of a waterfall's far edge each end is on
                        add(p, q, cuts[c], cuts[c + 1] - cuts[c], static_cast<float>(radius_at(cuts[c])), static_cast<float>(radius_at(cuts[c + 1])),
                            silt_at(cuts[c]), silt_at(cuts[c + 1]), bed_at(cuts[c] + inside), bed_at(cuts[c + 1] - inside), true);
                        if (cuts[c + 1] - cuts[c] > 0.00001) meets(meet_at(cuts[c]), meet_at(cuts[c + 1]), beyond_at(cuts[c]), beyond_at(cuts[c + 1]));
                    }
                }
                ro.course_segs = ro.seg_a.size();
                ro.fall_m = fall_m;
                ro.past_fall_km = fall_km + 3.0;
                bed_reaches[static_cast<size_t>(i)].fall_m = fall_m;
                bed_reaches[static_cast<size_t>(i)].fall_km = fall_km;
                // Where the country it is drawn on can carry it, and level with the lake it comes out of.
                const double leaves_bed = leaves_t > 0.0 || core::lake_cell(lakes, rs.cell) ? core::bed_of_floor_m(from_m) - from_m : 0.0;
                bed_reaches[static_cast<size_t>(i)].km.reserve(2 * ro.course_segs);
                const bool wades = lakes && (by_water(rs.cell, true) || by_water(rs.to, true));
                for (size_t k = 0; k < ro.course_segs; ++k) {
                    double lake_m = -1.0;  // the highest it meets in this stretch
                    if (wades)
                        for (const float t : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) lake_m = std::max(lake_m, lake_level_m(ro.seg_a[k].lerp(ro.seg_b[k], t)));
                    for (int e = 0; e < 2; ++e) {
                        core::river_beds::Reach &settled = bed_reaches[static_cast<size_t>(i)];
                        const double km = ro.seg_km[k][e];
                        const double fallen = past_fall(ro, k) ? fall_m : 0.0;  // (bed_at leaves it out near by)
                        const double rising = leaves_bed * (1.0 - core::smooth01((km - start_km) / 4.0));
                        settled.km.push_back(km);
                        settled.bed_m.push_back(ro.seg_bed[k][e] + fallen + rising);
                        const double stands = country.country_m(core::normalize(to_core(e == 0 ? ro.seg_a[k] : ro.seg_b[k]))) - sea;
                        settled.most_m.push_back(core::bed_of_floor_m(stands + kCountryCarriesM));
                        if (!wades) continue;
                        // A lake on its way that it found no way round: it comes in level with that, if it lies little lower.
                        const double level = !ends_in_water || km < land_km - 1.5 ? lake_m : -1.0;
                        settled.least_m.push_back(level >= 0.0 && level <= from_m + 40.0 ? core::bed_of_floor_m(level) : -1.0);
                    }
                }
                // Rivers bring the sea their silt; one that has built a delta sends a little out of every arm.
                auto send_plume = [&](const Vector3 &mouth, const Vector3 &before, double half, double share) {
                    RiverMaskMirror::Plume plume;
                    plume.at = mouth;
                    plume.out = (mouth - before - mouth * (mouth - before).dot(mouth)).normalized();
                    plume.side = plume.out.cross(mouth).normalized() * (mouth.y < 0.0f ? -1.0f : 1.0f);
                    // (the arms' run together soon after they leave: one bloom off the delta, not a ray from each)
                    const bool one_of_many = arms.size() > 1;
                    plume.wide_km = static_cast<float>((0.16 + 2.2 * half) * (one_of_many ? 1.9 : 1.0));
                    plume.long_km = static_cast<float>(std::clamp(3.5 + 70.0 * half * share, 3.5, 13.0));
                    plume.strength = static_cast<float>(smoothstep_f(0.015f, 0.10f, static_cast<float>(half)) * (1.0 - 0.7 * rock) * (one_of_many ? 0.36 : 0.80));
                    if (plume.strength > 0.02f) ro.plumes.push_back(plume);
                };
                if (rs.mouth && ro.course_dirs.size() > 1)
                    send_plume(ro.course_dirs.back(), ro.course_dirs[ro.course_dirs.size() - 2], half_km, arms.empty() ? 1.0 : 0.7);
                if (rs.mouth && arms.size() > 1 && !ro.plumes.empty()) {
                    // What they bring together clouds the water all along the front of the delta.
                    RiverMaskMirror::Plume all = ro.plumes.front();
                    all.at = round(point(finish + leave * static_cast<float>(0.45 * delta_km)));
                    const Vector3 ahead = round(point(finish + leave * static_cast<float>(0.55 * delta_km)));
                    all.out = (ahead - all.at - all.at * (ahead - all.at).dot(all.at)).normalized();
                    all.side = all.out.cross(all.at).normalized() * (all.at.y < 0.0f ? -1.0f : 1.0f);
                    all.strength = std::min(1.0f, 1.8f * all.strength);
                    all.wide_km = static_cast<float>(0.85 * delta_km);
                    all.long_km = static_cast<float>(1.9 * delta_km);
                    ro.plumes.push_back(all);
                }
                for (size_t n = 1; n < arms.size(); ++n) {
                    const courses::Arm &arm = arms[n];
                    if (rs.mouth) send_plume(round(arm.points.back()), round(arm.points[arm.points.size() - 2]), arm.half_out, 1.0);
                    double km = apex_km;
                    double arm_km = 0.0;
                    for (size_t k = 0; k + 1 < arm.points.size(); ++k) arm_km += round(arm.points[k]).angle_to(round(arm.points[k + 1])) * pkm;
                    arm_km = std::max(arm_km, 1e-6);
                    for (size_t k = 0; k + 1 < arm.points.size(); ++k) {
                        const Vector3 p = round(arm.points[k]), q = round(arm.points[k + 1]);
                        const double span = p.angle_to(q) * pkm, t0 = (km - apex_km) / arm_km, t1 = (km + span - apex_km) / arm_km;
                        const double beyond1 = k + 2 == arm.points.size() ? kOpening : 0.0;
                        add(p, q, km, span, static_cast<float>(arm.half_in + (arm.half_out - arm.half_in) * t0),
                            static_cast<float>((arm.half_in + (arm.half_out - arm.half_in) * t1) * spread(beyond1)), arm.silt_km[k], arm.silt_km[k + 1], to_m + (apex_m - to_m) * (1.0 - arm.out[k]),
                            to_m + (apex_m - to_m) * (1.0 - arm.out[k + 1]), false);
                        if (span > 0.00001) meets(of_delta(arm.out[k]), of_delta(arm.out[k + 1]), 0.0, beyond1);
                        km += span;
                    }
                    const Vector3 p = round(arm.points.back()), q = run_out(arm.points.back(), last_way(arm), 2.0 * arm.half_out);
                    add(p, q, km, p.angle_to(q) * pkm, static_cast<float>(spread(kOpening) * arm.half_out), static_cast<float>(spread(1.0) * arm.half_out), 0.0, 0.0, to_m, to_m, false);
                    meets(1.0, 1.0, kOpening, 1.0);
                }
                if (leaps && to_m > 4.0f)
                    ro.falls.push_back({round(point(finish)), (round(point(finish + leave)) - round(point(finish))).normalized(), static_cast<float>(radius_at(land_km)), true});
                for (const auto &loop : oxbows) {
                    // (one that a lake or the sea has reached is no longer a pool of its own)
                    if (std::any_of(loop.begin(), loop.end(), [&](const courses::Point &p) { return in_water_km(round(p)) > -0.1; })) continue;
                    // Still water at the height of the river beside it.
                    const Vector3 beside = round(loop[loop.size() / 2]);
                    size_t near = 0;
                    for (size_t k = 1; k < ro.course_dirs.size(); ++k)
                        if (ro.course_dirs[k].distance_squared_to(beside) < ro.course_dirs[near].distance_squared_to(beside)) near = k;
                    const double bed = bed_at(at[near]) + 0.4;
                    const double count = static_cast<double>(loop.size() - 1);
                    for (size_t k = 0; k + 1 < loop.size(); ++k) {
                        const Vector3 p = round(loop[k]), q = round(loop[k + 1]);
                        auto broad = [&](double t) { return static_cast<float>(half_km * (0.18 + 0.46 * std::sin(core::kPi * t))); };
                        add(p, q, at[near], p.angle_to(q) * pkm, broad(k / count), broad((k + 1) / count), 0.0, 0.0, bed, bed, false);
                    }
                }
            }
        },
        32);

    for (size_t i = 0; i < reaches.size(); ++i) {
        bed_reaches[i].from = reaches[i].cell;
        bed_reaches[i].to = reaches[i].to;
        bed_reaches[i].sunk = sunk[i] != 0;
    }
    {
        std::vector<float> lake_bed(static_cast<size_t>(n_cells), -1.0f);
        for (const ReachSpec &rs : reaches)
            for (const int32_t c : {rs.cell, rs.to})
                if (core::lake_cell(lakes, c)) lake_bed[static_cast<size_t>(c)] = static_cast<float>(core::bed_of_floor_m(node_m[static_cast<size_t>(c)]));
        core::river_beds::settle(bed_reaches, lake_bed);
    }
    for (size_t i = 0; i < reaches.size(); ++i) {
        ReachOut &ro = per_reach[i];
        const std::vector<double> &bed = bed_reaches[i].bed_m;
        if (ro.fall_m > 0.0 && bed_reaches[i].fall_m < ro.fall_m) {
            ro.fall_m = bed_reaches[i].fall_m;
            for (RiverMaskMirror::Water &water : ro.seg_water)
                if (water.fall_m > 0.0f) water.fall_m = static_cast<float>(ro.fall_m);
            if (ro.fall_m <= 0.0) {
                ro.fall_km = -1.0f;
                ro.falls.erase(std::remove_if(ro.falls.begin(), ro.falls.end(), [](const CachedRiverSphere::Fall &f) { return !f.to_sea; }), ro.falls.end());
            }
        }
        std::vector<float> raised(ro.course_segs, 0.0f);  // where it is held up by the water it comes to
        for (size_t k = 0; k < ro.course_segs; ++k)
            for (int e = 0; e < 2; ++e) {
                const double fallen = past_fall(ro, k) ? ro.fall_m : 0.0;
                if (e == 0) raised[k] = std::max(0.0f, static_cast<float>(bed[2 * k] - fallen) - ro.seg_bed[k].x);
                ro.seg_bed[k][e] = static_cast<float>(bed[2 * k + static_cast<size_t>(e)] - fallen);
            }
        // Its arms and the bends it has left go up and down with it.
        for (size_t k = ro.course_segs; k < ro.seg_a.size(); ++k) {
            size_t beside = 0;
            while (beside + 1 < ro.course_segs && ro.seg_km[beside].y < ro.seg_km[k].x) ++beside;
            if (ro.course_segs > 0) ro.seg_bed[k] += Vector2(raised[beside], raised[beside]);
            const bool runs_on = k > ro.course_segs && ro.seg_b[k - 1] == ro.seg_a[k];
            const float most = runs_on ? ro.seg_bed[k - 1].y : ro.seg_bed[beside].x + 0.4f;
            ro.seg_bed[k].x = std::min(ro.seg_bed[k].x, most);
            ro.seg_bed[k].y = std::min(ro.seg_bed[k].y, ro.seg_bed[k].x);
        }
    }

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
    sphere->fall_km.reserve(reaches.size());

    for (int i = 0; i < rcount; ++i) {
        const ReachOut &ro = per_reach[static_cast<size_t>(i)];
        for (CachedRiverSphere::Meeting m : ro.meetings) {
            m.segment += static_cast<int32_t>(sphere->seg_a.size());
            sphere->meetings.push_back(m);
        }
        sphere->falls.insert(sphere->falls.end(), ro.falls.begin(), ro.falls.end());
        sphere->course_dirs_flat.insert(sphere->course_dirs_flat.end(), ro.course_dirs.begin(), ro.course_dirs.end());
        sphere->course_starts.push_back(static_cast<int32_t>(sphere->course_dirs_flat.size()));
        sphere->seg_a.insert(sphere->seg_a.end(), ro.seg_a.begin(), ro.seg_a.end());
        sphere->seg_b.insert(sphere->seg_b.end(), ro.seg_b.begin(), ro.seg_b.end());
        sphere->seg_half.insert(sphere->seg_half.end(), ro.seg_half.begin(), ro.seg_half.end());
        sphere->seg_style.insert(sphere->seg_style.end(), ro.seg_style.begin(), ro.seg_style.end());
        sphere->seg_reach.insert(sphere->seg_reach.end(), ro.seg_a.size(), static_cast<int32_t>(i));
        sphere->fall_km.push_back(ro.fall_km);
    }

    auto next_mask = std::make_shared<RiverMaskMirror>();
    next_mask->rebuild_global_vecs(serial, sphere->planet_km, sphere->seg_a, sphere->seg_b, sphere->seg_half,
                                   sphere->seg_reach);
    // The water that spreads past a mouth digs no wider a bed.
    for (const CachedRiverSphere::Meeting &m : sphere->meetings) {
        RiverMaskMirror::Segment &seg = next_mask->segments[static_cast<size_t>(m.segment)];
        seg.half_km /= m.spread;
        seg.past = m.beyond;
    }
    {
        for (const ReachOut &ro : per_reach)
            for (const RiverMaskMirror::Plume &plume : ro.plumes) next_mask->add_plume(plume);
        size_t at = 0;
        for (const ReachOut &ro : per_reach)
            for (size_t k = 0; k < ro.seg_bed.size(); ++k, ++at) {
                auto &seg = next_mask->segments[at];
                seg.start_m = static_cast<float>(sea + ro.seg_bed[k].x);
                seg.end_m = static_cast<float>(sea + ro.seg_bed[k].y);
                const RiverMaskMirror::Water &water = ro.seg_water[k];
                if (water.silt_km.x <= 0.0f && water.silt_km.y <= 0.0f && water.fall_m <= 0.0f) continue;
                seg.water = static_cast<int32_t>(next_mask->waters.size());
                next_mask->waters.push_back(water);
            }
    }
    std::vector<uint64_t> prints = river_prints_of(*next_mask);
    {
        std::shared_ptr<const CachedRiverSphere> old_sphere;
        std::shared_ptr<const RiverMaskMirror> old_mask;
        {
            std::lock_guard<std::mutex> lock(spatial_mu_);
            old_sphere = std::move(river_sphere_);
            river_sphere_ = sphere;
            if (rivers_of_.load(std::memory_order_acquire) == s.planet_serial) {  // not where another planet has come meanwhile
                note_river_change(std::move(prints));
                old_mask = std::move(river_mask_);
                river_mask_ = std::move(next_mask);
            }
        }
    }

    out["gpu"] = prepare_river_gpu_window_from(*sphere, cam_target, sphere->planet_km, window_km);
    out["reach_count"] = rcount;
    out["has_segments"] = !sphere->seg_a.empty();
    return out;
}

// The bed a moved river left behind, down the districts it ran through ("points"), and how wide its water was
// ("width_km"). It bends as the river did: from the same seeds as build_river_geometry's reaches.
Dictionary SimCore::dry_bed(const PackedVector3Array &districts, double flow_km3) const {
    namespace courses = core::courses;
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    PackedVector3Array points;
    const float width = river_width_km(static_cast<float>(flow_km3));
    const double pkm = std::max(s.params.radius_km, 1.0), sea = s.params.ocean_level_m;
    for (int64_t i = 0; s.grid && i + 1 < districts.size(); ++i) {
        const Vector3 source = districts[i], outlet = districts[i + 1];
        const Vector3 up = (source + outlet).normalized();
        Vector3 north = Vector3(0, 1, 0) - up * up.y;
        if (north.length() < 1e-5f) north = Vector3(0, 0, -1);
        north.normalize();
        const Vector3 east = north.cross(up);
        auto flat = [&](const Vector3 &d) { return local_of_frame(d, up, north, east, pkm); };
        const Vector2 a = flat(source), b = flat(outlet), forward = (b - a).normalized();
        const Vector2 enter = i > 0 ? ((a - flat(districts[i - 1])).normalized() + forward).normalized() : forward;
        const Vector2 leave = i + 2 < districts.size() ? (forward + (flat(districts[i + 2]) - b).normalized()).normalized() : forward;
        const int32_t cell = s.grid->cell_at(to_core(source)), to = s.grid->cell_at(to_core(outlet));
        const double here = std::max<double>(s.elevation[static_cast<size_t>(cell)], sea);
        double rise = 0.0;
        for (int e = s.grid->neighbor_begin(cell); e < s.grid->neighbor_end(cell); ++e)
            rise = std::max(rise, std::abs(here - std::max<double>(s.elevation[static_cast<size_t>(s.grid->neighbor(e))], sea)));
        const double slope = std::max(0.0, here - std::max<double>(s.elevation[static_cast<size_t>(to)], sea)) / std::max(1.0f, a.distance_to(b));
        const double turn = courses::turning(slope, width * 0.5, std::clamp((rise - 90.0) / 700.0, 0.0, 1.0));
        const uint32_t seed = static_cast<uint32_t>(cell) * 2654435761u ^ static_cast<uint32_t>(s.config.seed);
        for (const courses::Point &p : courses::course({a.x, a.y}, {b.x, b.y}, {enter.x, enter.y}, {leave.x, leave.y}, width * 0.5, turn, seed))
            points.push_back(dir_of_frame(Vector2(static_cast<float>(p.x), static_cast<float>(p.y)), up, north, east, pkm));
    }
    out["points"] = points;
    out["width_km"] = width;
    return out;
}

// The waterfalls within `within_km` of a place, nearest first, as the drawn land has them, for the view that
// draws their water and its mist (game/scripts/falls_view.gd). The lip and the foot are read off the land itself.
Array SimCore::waterfalls_near(const Vector3 &dir, double within_km) const {
    Array out;
    std::shared_ptr<const CachedRiverSphere> sphere;
    std::shared_ptr<const RiverMaskMirror> mask;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        sphere = river_sphere_;
        mask = river_mask_;
    }
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!sphere || !mask || !snap->grid || !snap->has_planet) return out;
    const double R = snap->params.radius_km, sea = snap->params.ocean_level_m;
    const Vector3 here = dir.normalized();
    std::vector<std::pair<float, const CachedRiverSphere::Fall *>> near;
    for (const CachedRiverSphere::Fall &fall : sphere->falls) {
        const float km = fall.at.distance_to(here) * static_cast<float>(R);
        if (km <= within_km) near.emplace_back(km, &fall);
    }
    if (near.empty()) return out;
    std::sort(near.begin(), near.end());
    const core::DrawnLand land = drawn_land(*snap, mask.get());
    for (const auto &[km, fall] : near) {
        constexpr double kStep = 0.004;
        constexpr int kBack = 45, kSteps = 110;
        auto place = [&](int k) { return (fall->at + fall->way * static_cast<float>((k - kBack) * kStep / R)).normalized(); };
        std::array<double, kSteps> high{};
        for (int k = 0; k < kSteps; ++k) high[static_cast<size_t>(k)] = std::max(0.0, land.standing_m(to_core(place(k))));
        // The steepest part of the way, and from there out to where it stops falling.
        int steep = 1;
        for (int k = 1; k < kSteps; ++k)
            if (high[k - 1] - high[k] > high[steep - 1] - high[steep]) steep = k;
        const double least = 0.12 * (high[steep - 1] - high[steep]);
        int lip = steep - 1, foot = steep;
        // (it may go down in ledges)
        constexpr int kLedge = 5;
        for (int k = lip - 1; k >= std::max(0, lip - kLedge); --k)
            if (high[k] - high[k + 1] > least) lip = k;
        for (int k = foot + 1; k < std::min(kSteps, foot + kLedge + 1); ++k)
            if (high[k - 1] - high[k] > least) foot = k;
        if (high[lip] - high[foot] < 4.0) continue;
        Dictionary f;
        f["lip"] = place(lip);
        f["foot"] = place(foot);
        f["way"] = fall->way;
        f["lip_m"] = sea + high[lip];
        f["foot_m"] = sea + high[foot];
        f["half_km"] = fall->half_km;
        f["to_sea"] = fall->to_sea;
        f["km"] = km;
        out.push_back(f);
    }
    return out;
}

// How the drawn rivers stand on the drawn land, for tools (game/scripts/water_survey.gd): each river's mouth
// with the greatest step in its bed there, the reaches that climb, and where the falls, deltas and sea
// cliffs are.
Dictionary SimCore::survey_rivers() const {
    Dictionary out;
    std::shared_ptr<const CachedRiverSphere> sphere;
    std::shared_ptr<const RiverMaskMirror> mask;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        sphere = river_sphere_;
        mask = river_mask_;
    }
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!sphere || !mask || !s.grid || sphere->course_starts.size() < 2) return out;
    const core::DrawnLand land = drawn_land(s, mask.get());
    const double sea = s.params.ocean_level_m, R = s.params.radius_km;
    const size_t reaches = sphere->course_starts.size() - 1;
    std::vector<uint8_t> mouth;
    for (const auto &r : s.rivers) {
        if (r.cell < 0 || r.cell >= s.grid->cell_count() || r.to < 0 || r.to >= s.grid->cell_count()) continue;
        mouth.push_back(s.elevation[static_cast<size_t>(r.to)] <= sea);
    }
    struct Found {
        double step_m = 0.0, climb_m = 0.0, half_km = 0.0;
        int arms = 0;
        Vector3 fall;
        double fall_m = 0.0;
    };
    std::vector<Found> found(reaches);
    for (size_t k = 0; k < mask->segments.size(); ++k) {
        const auto &seg = mask->segments[k];
        Found &f = found[static_cast<size_t>(seg.reach)];
        f.climb_m = std::max(f.climb_m, static_cast<double>(seg.end_m - seg.start_m));
        f.half_km = f.half_km > 0.0 ? std::min<double>(f.half_km, seg.half_km.x) : seg.half_km.x;
        if (seg.water < 0) continue;
        const auto &w = mask->waters[static_cast<size_t>(seg.water)];
        if (w.silt_km.x > 0.0f && k > 0 && mask->segments[k - 1].b != seg.a) ++f.arms;
        if (w.fall_m > 0.0f && w.fall_km.x <= 0.0f && w.fall_km.y >= 0.0f) {
            f.fall = seg.a;
            f.fall_m = w.fall_m;
        }
    }
    core::parallel_for(
        static_cast<int>(reaches), core::parallel_threads(),
        [&](int begin, int end) {
            for (int i = begin; i < end; ++i) {
                if (!mouth[static_cast<size_t>(i)]) continue;
                const auto from = sphere->course_dirs_flat.begin() + sphere->course_starts[static_cast<size_t>(i)];
                const auto to = sphere->course_dirs_flat.begin() + sphere->course_starts[static_cast<size_t>(i) + 1];
                double last_h = 1e9;
                for (auto p = to - std::min<ptrdiff_t>(to - from, 6); p + 1 < to; ++p) {
                    const int n = std::max(1, static_cast<int>((p + 1)->angle_to(*p) * R / 0.015));
                    for (int k = 0; k <= n; ++k) {
                        const double h = std::max(0.0, land.standing_m(to_core(p->lerp(*(p + 1), static_cast<float>(k) / n))));
                        if (last_h < 1e8) found[static_cast<size_t>(i)].step_m = std::max(found[static_cast<size_t>(i)].step_m, std::abs(h - last_h));
                        last_h = h;
                    }
                }
            }
        },
        32);
    PackedVector3Array mouths, falls, deltas, cliffs;
    PackedVector3Array mouths_from, falls_from, deltas_from, cliffs_from;  // a place inland of each
    PackedFloat32Array steps, widths, climbs, fall_m, cliff_m;
    PackedInt32Array arms;
    for (size_t i = 0; i < reaches; ++i) {
        const Found &f = found[i];
        const Vector3 end = sphere->course_dirs_flat[static_cast<size_t>(sphere->course_starts[i + 1] - 1)];
        climbs.push_back(static_cast<float>(f.climb_m));
        if (mouth[i]) {
            mouths.push_back(end);
            mouths_from.push_back(sphere->from_dirs[i]);
            steps.push_back(static_cast<float>(f.step_m));
            widths.push_back(static_cast<float>(2000.0 * f.half_km));  // metres, at its narrowest
        }
        if (f.arms > 0) {
            deltas.push_back(end);
            deltas_from.push_back(sphere->from_dirs[i]);
            arms.push_back(f.arms);
        }
        if (f.fall_m > 0.0) {
            falls.push_back(f.fall);
            falls_from.push_back(sphere->from_dirs[i]);
            fall_m.push_back(static_cast<float>(f.fall_m));
        }
    }
    const core::GradientNoise noise = core::terrain_noise(s.config.seed);
    const double cell_km = core::cell_spacing_km(*s.grid, R);
    for (int c = 0; c < s.grid->cell_count(); ++c) {
        if (s.elevation[static_cast<size_t>(c)] - sea < 60.0) continue;
        for (int e = s.grid->neighbor_begin(c); e < s.grid->neighbor_end(c); ++e) {
            const int n = s.grid->neighbor(e);
            if (s.elevation[static_cast<size_t>(n)] > sea) continue;
            double dry = 0.0, wet = 1.0;
            core::Vec3 at{};
            core::CoastShore shore;
            for (int k = 0; k < 10; ++k) {
                const double mid = 0.5 * (dry + wet);
                at = core::normalize(s.grid->center(c) * (1.0 - mid) + s.grid->center(n) * mid);
                shore = core::coast_shore(s.elevation, sea, noise, R, cell_km, at, core::shore_cells(*s.grid, noise, R, cell_km, at));
                (shore.shore_km > 0.0 ? wet : dry) = mid;
            }
            const double high = core::cliff_height_m(shore, noise, R, at);
            if (high < 14.0) continue;
            cliffs.push_back(to_godot(at));
            cliffs_from.push_back(to_godot(s.grid->center(c)));
            cliff_m.push_back(static_cast<float>(high));
        }
    }
    out["mouths"] = mouths;
    out["mouths_from"] = mouths_from;
    out["falls_from"] = falls_from;
    out["deltas_from"] = deltas_from;
    out["cliffs_from"] = cliffs_from;
    out["steps_m"] = steps;
    out["widths_m"] = widths;
    out["climbs_m"] = climbs;
    out["falls"] = falls;
    out["falls_m"] = fall_m;
    out["deltas"] = deltas;
    out["arms"] = arms;
    out["cliffs"] = cliffs;
    out["cliffs_m"] = cliff_m;
    out["segments"] = static_cast<int64_t>(sphere->seg_a.size());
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

constexpr int kTradeLineChunks = 384;
constexpr float kLongAgo = -1000.0f;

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
    const int iu = std::clamp(static_cast<int>((u + 1.0f) * 4.0f), 0, 7);
    const int iv = std::clamp(static_cast<int>((v + 1.0f) * 4.0f), 0, 7);
    return face * 64 + iv * 8 + iu;
}

// `since`: when each stretch of a way was first drawn (seconds of the engine's clock), by its two cells and
// whether it is at sea; the line fades in over its first seconds (trade_line.gdshader).
using WaySince = std::unordered_map<uint64_t, float>;
inline uint64_t way_key(int a, int b, bool sea) {
    return (uint64_t(sea) << 63) | (uint64_t(std::min(a, b)) << 32) | uint32_t(std::max(a, b));
}

static Dictionary trade_line_chunks_from_data(const TradeViewData &data, const LaidRoads *laid, const WaySince &since, int band, double planet_km,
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
    // Each line is laid as its middle, with the way across it (NORMAL), how far along and how wide it is
    // (UV, km) and its style (UV2.x): trade_line.gdshader gives it its breadth, its dashes and its place
    // before the ground.
    struct ChunkBuf {
        std::vector<Vector3> verts;
        std::vector<Vector3> sides;
        std::vector<Vector2> uvs;
        std::vector<Vector2> styles;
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
    std::unordered_set<uint64_t> painted_closed;
    std::unordered_set<uint64_t> painted_closed_sea;
    // Where two ways share a road, the one with goods on it is the one drawn.
    std::vector<const TradePairEntry *> order;
    order.reserve(data.pairs.size());
    for (const TradePairEntry &p : data.pairs) order.push_back(&p);
    std::stable_partition(order.begin(), order.end(), [](const TradePairEntry *p) { return p->open && p->traffic >= 1.0; });
    for (const TradePairEntry *pp : order) {
        const TradePairEntry &p = *pp;
        const size_t n = p.points.size();
        if (n < 2) continue;
        if (band == 1 && p.open && p.traffic < 10.0) continue;
        const float style = !p.open ? 2.0f : p.traffic >= 1.0 ? 0.0f : 1.0f;  // closed, active, quiet (TradeView.STATUS)
        const float raw_w =
            (band == 0 ? 0.105f : 0.55f) *
            (1.0f + 0.3f * std::clamp(static_cast<float>(std::log1p(p.traffic) / log10 - 1.0), 0.0f, 3.0f));
        // Quantize width to 0.025 km steps so minor seasonal volume ticks keep chunk hashes stable.
        const float width_km = std::round(raw_w * 40.0f) * 0.025f;
        const float half_w = 0.5f * width_km;
        const Color col = p.open ? kGoodColours[std::clamp(p.main_good, 0, 14)] : kClosedColour;
        float along = 0.0f;  // km from the first end, so dashes run on over every stretch
        float born = kLongAgo;

        auto emit_seg = [&](const Vector3 &a, const Vector3 &b, const Color &c, float km0, float km1) {
            ChunkBuf &cb = chunks[static_cast<size_t>(trade_chunk_of_dir(a))];
            const Vector3 cross = a.normalized().cross(b - a);
            const float len = cross.length();
            const Vector3 side = len > 1e-12f ? cross / len : Vector3();
            const int32_t base = static_cast<int32_t>(cb.verts.size());
            for (int k = 0; k < 4; ++k) {
                cb.verts.push_back(k < 2 ? a : b);
                cb.sides.push_back(side);
                cb.uvs.push_back(Vector2(k < 2 ? km0 : km1, k % 2 == 0 ? -half_w : half_w));
                cb.styles.push_back(Vector2(style, born));
                cb.cols.push_back(c);
            }
            cb.idx.push_back(base + 0);
            cb.idx.push_back(base + 1);
            cb.idx.push_back(base + 2);
            cb.idx.push_back(base + 1);
            cb.idx.push_back(base + 3);
            cb.idx.push_back(base + 2);
            for (const Vector3 &v : {a, b}) {
                cb.bmin.x = std::min(cb.bmin.x, v.x);
                cb.bmin.y = std::min(cb.bmin.y, v.y);
                cb.bmin.z = std::min(cb.bmin.z, v.z);
                cb.bmax.x = std::max(cb.bmax.x, v.x);
                cb.bmax.y = std::max(cb.bmax.y, v.y);
                cb.bmax.z = std::max(cb.bmax.z, v.z);
            }
        };

        for (size_t i = 0; i + 1 < n; ++i) {
            const float from_km = along;
            along += p.points[i].distance_to(p.points[i + 1]) * static_cast<float>(planet_km);
            const uint8_t mode = i / kWaySteps < p.modes.size() ? p.modes[i / kWaySteps] : 0;
            if (mode == 1) continue;  // RIVER
            const bool at_sea = mode == 2;
            if (i % kWaySteps == 0) {
                const auto seen = since.find(way_key(p.cells[i / kWaySteps], p.cells[i / kWaySteps + 1], at_sea));
                born = seen != since.end() ? seen->second : kLongAgo;
                const size_t j = i / kWaySteps;
                const int a = p.cells[j], b = p.cells[j + 1];
                const uint64_t key = (uint64_t(std::min(a, b)) << 32) | uint32_t(std::max(a, b));
                auto &set_ref = p.open ? (at_sea ? painted_sea : painted)
                                       : (at_sea ? painted_closed_sea : painted_closed);
                if (!set_ref.insert(key).second) {
                    for (size_t k = i + 1; k < i + kWaySteps && k + 1 < n; ++k)
                        along += p.points[k].distance_to(p.points[k + 1]) * static_cast<float>(planet_km);
                    i += kWaySteps - 1;
                    continue;
                }
            }
            if (mode == 0 && laid && i % kWaySteps == 0) {
                // The way goes with the road, where that turns to keep to a river's bank.
                const int a = p.cells[i / kWaySteps], b = p.cells[i / kWaySteps + 1];
                const auto turned = laid->by_edge.find((uint64_t(std::min(a, b)) << 32) | uint32_t(std::max(a, b)));
                if (turned != laid->by_edge.end()) {
                    const std::vector<Vector3> &line = laid->roads[turned->second].points;
                    along = from_km;
                    for (size_t k = 0; k + 1 < line.size(); ++k) {
                        const float next = along + line[k].distance_to(line[k + 1]) * static_cast<float>(planet_km);
                        emit_seg(line[k] * (1.0f + 0.035f * inv_km), line[k + 1] * (1.0f + 0.035f * inv_km), col, along, next);
                        along = next;
                    }
                    i += kWaySteps - 1;
                    continue;
                }
            }
            const Vector3 pa = p.points[i] * (1.0f + 0.035f * inv_km);
            const Vector3 pb = p.points[i + 1] * (1.0f + 0.035f * inv_km);
            emit_seg(pa, pb, at_sea && p.open ? kSeaColour : col, from_km, along);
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
            core::fnv1a(h, cb.uvs.data(), cb.uvs.size() * sizeof(Vector2));
            core::fnv1a(h, cb.styles.data(), cb.styles.size() * sizeof(Vector2));
            chash = static_cast<int64_t>(h | 1ull);
        }
        hp[c] = chash;
        const int64_t prev = c < prev_hashes.size() ? prev_hashes[c] : -1;
        if (chash == prev) continue;
        Array arr;
        AABB box;
        if (!cb.verts.empty()) {
            PackedVector3Array verts;
            PackedVector3Array sides;
            PackedVector2Array uvs, styles;
            PackedColorArray cols;
            PackedInt32Array indices;
            verts.resize(static_cast<int64_t>(cb.verts.size()));
            sides.resize(static_cast<int64_t>(cb.sides.size()));
            uvs.resize(static_cast<int64_t>(cb.uvs.size()));
            styles.resize(static_cast<int64_t>(cb.styles.size()));
            cols.resize(static_cast<int64_t>(cb.cols.size()));
            indices.resize(static_cast<int64_t>(cb.idx.size()));
            std::memcpy(verts.ptrw(), cb.verts.data(), cb.verts.size() * sizeof(Vector3));
            std::memcpy(sides.ptrw(), cb.sides.data(), cb.sides.size() * sizeof(Vector3));
            std::memcpy(uvs.ptrw(), cb.uvs.data(), cb.uvs.size() * sizeof(Vector2));
            std::memcpy(styles.ptrw(), cb.styles.data(), cb.styles.size() * sizeof(Vector2));
            std::memcpy(cols.ptrw(), cb.cols.data(), cb.cols.size() * sizeof(Color));
            std::memcpy(indices.ptrw(), cb.idx.data(), cb.idx.size() * sizeof(int32_t));
            arr.resize(Mesh::ARRAY_MAX);
            arr[Mesh::ARRAY_VERTEX] = verts;
            arr[Mesh::ARRAY_NORMAL] = sides;
            arr[Mesh::ARRAY_TEX_UV] = uvs;
            arr[Mesh::ARRAY_TEX_UV2] = styles;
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

    // Two places that trade by another way now are not cut off: an old way of theirs is not shown as closed.
    std::unordered_set<uint64_t> trading;
    const auto ends_key = [](const core::Route &r) {
        return (uint64_t(uint32_t(std::min(r.from, r.to))) << 32) | uint32_t(std::max(r.from, r.to));
    };
    for (const core::Route &r : so.routes)
        if (r.open) trading.insert(ends_key(r));
    for (const core::Route &r : so.routes) {
        if (!r.open && (now_years - r.closed_years > shown_closed_years || trading.count(ends_key(r)))) continue;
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
            const int32_t lo = std::min(r.from, r.to), hi = std::max(r.from, r.to);
            for (const core::industry::Rail &line : so.industry.rails)
                rs.rail = rs.rail || (line.running && line.a == lo && line.b == hi);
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
    const core::DrawnLand drawn = drawn_land(s, nullptr);  // which side of the drawn shore a place is on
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
                ? so.sea_level_m - 5.0 : core::globe_height_m(*s.grid, s.elevation, to_core(d), s.fine.get());
            const double cost = (sea ? 0.05 * h : std::abs(h - level)) + std::abs(u - bias) * 45
                              + (drawn.wet(to_core(d)) != sea ? 10000 : 0);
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
                if (drawn.wet(to_core(q))) d = q;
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

    // Build coarse spatial buckets for open pairs (traffic) and all pairs + 8-segment
    // sub-blocks (hover_trade_route) so ~13K+ planetwide pairs cull in microseconds.
    {
        constexpr size_t kHoverBlockSegs = 8;
        data->hover_blocks.reserve(data->pairs.size() * 4);
        std::unordered_map<uint64_t, size_t> bucket_map;
        std::vector<Vector3> bucket_sums;
        std::unordered_map<uint64_t, size_t> hbucket_map;
        std::vector<Vector3> hbucket_sums;
        constexpr float kCellScale = 6.0f;
        for (size_t i = 0; i < data->pairs.size(); ++i) {
            TradePairEntry &p = data->pairs[i];
            const size_t npts = p.points.size();
            if (npts < 2) continue;

            // Build tight sub-block bounding spheres along the polyline for hover culling.
            p.hover_block_begin = static_cast<uint32_t>(data->hover_blocks.size());
            for (size_t b0 = 0; b0 + 1 < npts; b0 += kHoverBlockSegs) {
                const size_t b1 = std::min(b0 + kHoverBlockSegs, npts - 1);
                const Vector3 c = (p.points[b0] + p.points[b1]) * 0.5f;
                float r2 = 0.0f;
                for (size_t k = b0; k <= b1; ++k) {
                    const float d2 = p.points[k].distance_squared_to(c);
                    if (d2 > r2) r2 = d2;
                }
                data->hover_blocks.push_back(TradeHoverBlock{
                    c, std::sqrt(r2), static_cast<uint32_t>(b0), static_cast<uint32_t>(b1)});
            }
            p.hover_block_end = static_cast<uint32_t>(data->hover_blocks.size());

            // Hover buckets include both open and closed pairs.
            if (p.reach > 0.18f) {
                data->hover_large_pairs.push_back(static_cast<uint32_t>(i));
            } else {
                const int32_t bx = static_cast<int32_t>(std::floor(p.mid.x * kCellScale));
                const int32_t by = static_cast<int32_t>(std::floor(p.mid.y * kCellScale));
                const int32_t bz = static_cast<int32_t>(std::floor(p.mid.z * kCellScale));
                const uint64_t bk = ClearanceMirror::pack_cell(bx, by, bz);
                auto it = hbucket_map.find(bk);
                if (it == hbucket_map.end()) {
                    const size_t bi = data->hover_buckets.size();
                    hbucket_map[bk] = bi;
                    data->hover_buckets.push_back(TradeSpatialBucket{});
                    hbucket_sums.push_back(p.mid);
                    data->hover_buckets[bi].pair_indices.push_back(static_cast<uint32_t>(i));
                } else {
                    hbucket_sums[it->second] += p.mid;
                    data->hover_buckets[it->second].pair_indices.push_back(static_cast<uint32_t>(i));
                }
            }

            if (!p.open) continue;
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
        auto finalize_buckets = [&](std::vector<TradeSpatialBucket> &buckets, const std::vector<Vector3> &sums) {
            for (size_t bi = 0; bi < buckets.size(); ++bi) {
                TradeSpatialBucket &b = buckets[bi];
                b.center = sums[bi].length_squared() > 1e-8f
                               ? sums[bi].normalized()
                               : data->pairs[b.pair_indices[0]].mid;
                float r = 0.0f;
                for (const uint32_t pi : b.pair_indices) {
                    const TradePairEntry &p = data->pairs[pi];
                    r = std::max(r, b.center.distance_to(p.mid) + p.reach);
                }
                b.radius = r;
            }
        };
        finalize_buckets(data->pair_buckets, bucket_sums);
        finalize_buckets(data->hover_buckets, hbucket_sums);
    }

    // Release any previous retired TradeViewData on this worker thread (never on the main thread).
    {
        std::vector<std::shared_ptr<TradeViewData>> garbage;
        {
            std::lock_guard<std::mutex> lock(trade_mu_);
            garbage.swap(retired_trades_);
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

    auto hash_xfs = [](const std::vector<Transform3D> &xfs) -> uint64_t {
        uint64_t h = 0xcbf29ce484222325ull;
        const size_t n = xfs.size();
        core::fnv1a(h, &n, sizeof(n));
        if (n > 0) core::fnv1a(h, xfs.data(), n * sizeof(Transform3D));
        return h | 1ull;
    };
    data->dock_hash = hash_xfs(data->dock_transforms);
    data->cargo_hash = hash_xfs(data->cargo_transforms);

    WaySince since;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        const float now = static_cast<float>(Time::get_singleton()->get_ticks_msec()) * 0.001f;
        bool known = false;  // none of these was drawn before: another world, or the first of this one
        for (const TradePairEntry &p : data->pairs) {  // (closed ways too, or one that opens and closes would keep forming)
            for (size_t i = 0; i + 1 < p.cells.size() && i < p.modes.size(); ++i) {
                const uint64_t key = way_key(p.cells[i], p.cells[i + 1], p.modes[i] == 2);
                const auto it = way_since_.find(key);
                known = known || it != way_since_.end();
                since.emplace(key, it != way_since_.end() ? it->second : now);
            }
        }
        if (!known) for (auto &kv : since) kv.second = kLongAgo;
        way_since_ = since;
    }
    Dictionary line_chunks = trade_line_chunks_from_data(*data, lay_roads(*data).get(), since, band, planet_km, prev_chunk_hashes);
    summary["pair_count"] = static_cast<int>(data->pairs.size());
    summary["route_count"] = static_cast<int>(data->routes.size());
    summary["line_chunks"] = line_chunks;
    summary["band"] = band;
    std::vector<std::shared_ptr<TradeViewData>> discard_retired;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        pending_trade_ = std::move(data);
        discard_retired.swap(retired_trades_);
    }
    // Destroy previous TradeViewData instances off the main thread when this worker call returns.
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
            if (active_trade_) retired_trades_.push_back(std::move(active_trade_));
            active_trade_ = std::move(pending_trade_);
        }
        active = active_trade_;
    }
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
    const uint64_t dh = active->dock_hash;
    const uint64_t ch = active->cargo_hash;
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

void SimCore::clear_trade_view() {
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        pending_trade_.reset();
        active_trade_.reset();
        retired_trades_.clear();
        dock_mm_hash_ = 0;
        cargo_mm_hash_ = 0;
        pack_mm0_.unref();
        pack_mm1_.unref();
        walkers_mm_.unref();
    }
    std::lock_guard<std::mutex> lock(trade_cache_mu_);
    trade_placed_geo_key_ = String();
    trade_placed_cache_.clear();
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
    std::shared_ptr<const LaidRoads> laid;  // as they are ready: this may be the main thread
    WaySince since;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        since = way_since_;
        if (laid_roads_ && laid_roads_->roads_key == data->roads_key) laid = laid_roads_;
    }
    return trade_line_chunks_from_data(*data, laid.get(), since, band, planet_km, prev_chunk_hashes);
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

namespace {

// Someone's place and bearing at a moment of their round: out along the route, a while at its end, back, a while at home.
struct FolkPose {
    Vector3 at;           // metres, as the route
    float east = 1, north = 0;
    int pose = 0, load = 0;
    float gait = 0;       // 0 to 1 through the pose's own cycle
    float grow = 0;       // 0 before they come and after they leave
};

Vector3 along_route(const std::vector<Vector3> &pts, const std::vector<float> &at, float d) {
    d = std::clamp(d, 0.0f, at.back());
    const size_t j = std::min<size_t>(std::upper_bound(at.begin(), at.end(), d) - at.begin(), at.size() - 1);
    if (j == 0) return pts[0];
    const float len = at[j] - at[j - 1];
    return pts[j - 1].lerp(pts[j], len > 1e-4f ? (d - at[j - 1]) / len : 0.0f);
}

// Metres a full cycle of two steps covers, by pose (street_life.gd Pose); 0 for one that stays put.
float folk_stride(int pose) {
    switch (pose) {
        case 1: return 1.7f;   // walk
        case 2: return 3.0f;   // run
        case 3: return 1.6f;   // carry
        case 4: return 1.1f;   // trudge
        case 5: return 1.3f;   // wade
        case 13: return 1.6f;  // hold
        default: return 0.0f;
    }
}

// Cycles a second of the work that stays in one place.
float folk_rate(int pose) {
    switch (pose) {
        case 6: return 0.55f;  // hoe
        case 7: return 0.45f;  // shovel
        case 8: return 1.1f;   // hammer
        case 10: return 0.45f; // talk
        case 11: return 0.9f;  // beckon
        default: return 0.18f; // a breath
    }
}

FolkPose folk_pose(const StreetCrew &crew, const StreetWalker &w, double now) {
    FolkPose p;
    const double t = now - crew.from;
    const auto ease = [](double x) { x = std::clamp(x, 0.0, 1.0); return static_cast<float>(x * x * (3.0 - 2.0 * x)); };
    p.grow = std::min(ease((t - w.comes) / 0.5), ease((w.leaves - t) / 0.5));
    if (p.grow <= 0.0f) return p;
    const std::vector<Vector3> &pts = crew.routes[static_cast<size_t>(w.route)];
    const std::vector<float> &at = crew.along[static_cast<size_t>(w.route)];
    const float len = at.back();
    const double walk = len / std::max(w.speed, 0.05f);
    const double round = 2.0 * walk + w.secs_end + w.secs_home;
    double u = std::fmod(std::max(0.0, t - w.comes) + w.offset, std::max(round, 1e-3));
    float d = 0, side = w.lane;
    bool back = false, stays = false;
    float face = -100;
    if (u < walk) {
        d = static_cast<float>(u * w.speed);
        p.pose = w.pose_out;
        p.load = w.load_out;
    } else if (u < walk + w.secs_end) {
        d = len;
        stays = true;
        p.pose = w.pose_end;
        p.load = w.load_end;
        face = w.face_end;
    } else if (u < 2.0 * walk + w.secs_end) {
        d = len - static_cast<float>((u - walk - w.secs_end) * w.speed);
        back = true;
        p.pose = w.pose_back;
        p.load = w.load_back;
    } else {
        stays = true;
        p.pose = w.pose_home;
        p.load = w.load_home;
        face = w.face_home;
        back = true;
    }
    p.at = along_route(pts, at, d);
    // Looking a step ahead and behind rounds the corners.
    Vector3 way = along_route(pts, at, d + 0.9f) - along_route(pts, at, d - 0.9f);
    float run = std::hypot(way.x, way.y);
    if (run > 1e-3f) {
        p.east = way.x / run;
        p.north = way.y / run;
    }
    if (back) {
        p.east = -p.east;
        p.north = -p.north;
    }
    // Everyone keeps to the right of the way they go, and comes in to its line at either end.
    side *= std::clamp(std::min(d, len - d) / 3.0f, 0.0f, 1.0f);
    p.at.x += p.north * side;
    p.at.y -= p.east * side;
    if (stays && face > -50.0f) {
        p.east = std::cos(face);
        p.north = std::sin(face);
    }
    const float stride = folk_stride(p.pose);
    const double cycle = stride > 0.0f && !stays ? (back ? len - d : d) / (stride * w.scale) + w.seed : t * folk_rate(p.pose) * (0.9 + 0.2 * w.seed) + w.seed * 7.0;
    p.gait = static_cast<float>(cycle - std::floor(cycle));
    return p;
}

}  // namespace

void SimCore::set_street_folk(const Vector3 &site, double ground_r, const Array &routes, const PackedFloat32Array &actors,
                              double now, bool at_once) {
    if (at_once) street_crews_.clear();
    // Those who are out finish what they are at within a few seconds of each other.
    for (StreetCrew &c : street_crews_)
        for (StreetWalker &w : c.people) {
            const float t = static_cast<float>(now - c.from);
            w.leaves = std::min(w.leaves, w.comes > t ? t : t + 0.6f + 3.4f * w.seed);
        }
    street_crews_.erase(std::remove_if(street_crews_.begin(), street_crews_.end(),
                                       [&](const StreetCrew &c) { return !(c.site == site); }), street_crews_.end());
    while (street_crews_.size() > 2) street_crews_.erase(street_crews_.begin());
    StreetCrew crew;
    crew.site = site;
    crew.ground_r = ground_r;
    crew.from = now;
    for (int64_t i = 0; i < routes.size(); ++i) {
        const PackedVector3Array from = routes[i];
        std::vector<Vector3> pts;
        std::vector<float> along;
        for (int64_t k = 0; k < from.size(); ++k) {
            const Vector3 p = from[k];
            if (!p.is_finite()) continue;
            along.push_back(pts.empty() ? 0.0f : along.back() + std::hypot(p.x - pts.back().x, p.y - pts.back().y));
            pts.push_back(p);
        }
        crew.routes.push_back(std::move(pts));
        crew.along.push_back(std::move(along));
    }
    const float *a = actors.ptr();
    for (int64_t i = 0; i + kFolkStride <= actors.size(); i += kFolkStride) {
        const float *v = a + i;
        StreetWalker w;
        w.route = static_cast<int>(v[0]);
        if (w.route < 0 || w.route >= static_cast<int>(crew.routes.size()) || crew.routes[static_cast<size_t>(w.route)].empty()) continue;
        w.offset = v[1];
        w.speed = v[2];
        w.lane = v[3];
        w.pose_out = static_cast<int>(v[4]);
        w.load_out = static_cast<int>(v[5]);
        w.pose_back = static_cast<int>(v[6]);
        w.load_back = static_cast<int>(v[7]);
        w.pose_end = static_cast<int>(v[8]);
        w.load_end = static_cast<int>(v[9]);
        w.secs_end = v[10];
        w.pose_home = static_cast<int>(v[11]);
        w.load_home = static_cast<int>(v[12]);
        w.secs_home = v[13];
        w.face_end = v[14];
        w.face_home = v[15];
        w.seed = v[16];
        w.scale = v[17];
        // At once: they are already about. Otherwise each sets out from home, one after another.
        if (at_once) {
            w.comes = -1.0f;
        } else {
            const double walk = crew.along[static_cast<size_t>(w.route)].back() / std::max(w.speed, 0.05f);
            w.offset = static_cast<float>(2.0 * walk + w.secs_end + w.secs_home - std::min(w.secs_home, 0.8f));
            w.comes = 0.4f + 4.5f * std::fmod(w.seed * 5.37f, 1.0f);
        }
        crew.people.push_back(w);
    }
    street_crews_.push_back(std::move(crew));
}

int SimCore::step_street_folk(const Ref<MultiMesh> &mm, double now, double planet_km, int biome, const Vector3 &eye,
                              const Array &planes, double turn_margin, const Vector3 &anchor) {
    if (planet_km <= 0) return 0;
    std::shared_ptr<const RiverMaskMirror> rivers;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rivers = river_mask_;
    }
    std::vector<Plane> frustum;
    for (int i = 0; i < planes.size(); ++i) frustum.push_back(planes[i]);
    std::vector<MMInstance> out;
    const double unit = 0.001 / planet_km;  // a metre
    for (const StreetCrew &crew : street_crews_) {
        const core::Vec3 up = core::normalize(to_core(crew.site));
        const core::Vec3 pole{0, 0, 1};  // the core's axis stands on z (RegionView.frame_at's on y)
        const core::Vec3 north = core::normalize(pole - up * core::dot(up, pole));
        const core::Vec3 east = core::cross(north, up);
        for (const StreetWalker &w : crew.people) {
            const FolkPose f = folk_pose(crew, w, now);
            if (f.grow <= 0.0f) continue;
            // In double from the site, so that nobody is stepped along by float32's 0.4 m.
            const core::Vec3 dir = core::normalize(up + east * (f.at.x * unit) + north * (f.at.y * unit));
            const core::Vec3 at = dir * (crew.ground_r + f.at.z * unit);
            const Vector3 p = to_godot(at);
            if (!includes_frustum(frustum, eye, p, 3.0 * unit, turn_margin)) continue;
            if (rivers && !rivers->is_empty() && rivers->clearance_dir(p) < 0.0f) continue;
            const Vector3 u = to_godot(dir);
            Vector3 forward = to_godot(east * static_cast<double>(f.east) + north * static_cast<double>(f.north));
            forward = (forward - u * forward.dot(u)).normalized();
            const Vector3 right = forward.cross(u);
            const float s = static_cast<float>(unit) * w.scale * f.grow;
            const Vector3 local = to_godot(at - to_core(anchor));
            // Pose and load are told as a number below -1 where other models carry their district (scenery_body, kind 8).
            out.push_back({Transform3D(Basis(right * s, u * s, -forward * s), local),
                           Color(-static_cast<float>(2 + f.pose + 32 * f.load), static_cast<float>(biome), w.seed,
                                 std::min(f.gait, 0.999f))});
        }
    }
    upload_mm(mm, out, true, mm_scratch_[10]);
    return static_cast<int>(out.size());
}

PackedVector3Array SimCore::street_folk_at(double now) const {
    PackedVector3Array out;
    for (const StreetCrew &crew : street_crews_)
        for (const StreetWalker &w : crew.people) {
            const FolkPose f = folk_pose(crew, w, now);
            if (f.grow > 0.0f) out.push_back(f.at);
        }
    return out;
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
    counts.resize(12);
    for (int i = 0; i < 12; ++i) counts.set(i, 0);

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
    std::vector<MMInstance> boats0, boats1, wakes, dots, wagons0, wagons1, packs0, packs1, walkers;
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
        {
            std::lock_guard<std::mutex> plock(patch_mutex_);
            active_tiles = active_tiles_;
        }
        const double R = s.params.radius_km;
        const double sea_m = s.params.ocean_level_m;
        const double h_scale = exaggeration / (R * 1000.0);
        const bool has_tiles = active_tiles && !active_tiles->entries.empty();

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
                        const double top = entry->sample(tu, tv, sea_m, h_scale, active_tiles->stitches[eidx], &raw, true);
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
                            hv = entry->sample(tu, tv, sea_m, h_scale, active_tiles->stitches[eidx], &elevation, true);
                            if (elevation > sea_m) {
                                below = false;
                                break;
                            }
                        } else {
                            hv = std::max(core::globe_height_m(*s.grid, s.elevation, fd, s.fine.get()), sea_m);
                        }
                        if (1.0 + h_scale * hv > water_r + 0.0000002) {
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

    std::shared_ptr<const LaidRoads> laid;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        if (laid_roads_ && laid_roads_->roads_key == data->roads_key && laid_roads_->roads.size() == data->road_edges.size()) laid = laid_roads_;
    }
    // Where something on a land way is: on the road as it is laid past the rivers, once it is.
    auto on_road = [&](const TradePairEntry &p, float at) -> std::pair<const std::vector<Vector3> *, float> {
        const size_t i = std::min(static_cast<size_t>(at) / kWaySteps, p.cells.size() - 2);
        if (!laid || laid->by_edge.empty()) return {&p.points, at};
        const uint64_t ek = (static_cast<uint64_t>(std::min(p.cells[i], p.cells[i + 1])) << 32) | static_cast<uint64_t>(std::max(p.cells[i], p.cells[i + 1]));
        const auto found = laid->by_edge.find(ek);
        if (found == laid->by_edge.end()) return {&p.points, at};
        const LaidRoad &road = laid->roads[found->second];
        float t = std::clamp(at / kWaySteps - static_cast<float>(i), 0.0f, 1.0f);
        if (data->road_edges[found->second].cell_a != p.cells[i]) t = 1.0f - t;
        const float s = t * road.until.back();
        const size_t k = std::clamp<size_t>(std::upper_bound(road.until.begin(), road.until.end(), s) - road.until.begin(), 1, road.until.size() - 1);
        const float step = std::max(road.until[k] - road.until[k - 1], 1e-6f);
        return {&road.points, static_cast<float>(k - 1) + std::clamp((s - road.until[k - 1]) / step, 0.0f, 0.999f)};
    };
    auto against = [&](const TradePairEntry &p, float at, const std::vector<Vector3> *line) {  // the laid road runs the other way
        if (line == &p.points) return false;
        const size_t i = std::min(static_cast<size_t>(at) / kWaySteps, p.cells.size() - 2);
        return line->front().distance_squared_to(p.points[i * kWaySteps]) > line->back().distance_squared_to(p.points[i * kWaySteps]);
    };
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
        const bool want_wagons_here = has_wagons && !wagons_full && near_km <= wagon_far_max;
        if (!want_wagons_here && dots_full) continue;

        for (uint32_t ri = p.route_begin; ri < p.route_end; ++ri) {
            const TradeRouteSummary &r = data->routes[ri];
            if (!r.open) continue;
            const bool want_wagons = want_wagons_here && !r.rail;  // (its loads go by train: industry_view.gd)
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
                const auto [line, along] = on_road(p, at);
                const int lk = static_cast<int>(along);
                const Vector3 point = lk + 1 < static_cast<int>(line->size()) ? (*line)[lk].lerp((*line)[lk + 1], along - lk) : line->back();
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
                const Transform3D wt = on_path(*line, along, wagon_s, !forward != against(p, at, line), 0.001f / static_cast<float>(planet_km), 0.22f,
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
                    // The people with it, near enough to be made out: one leads, one walks beside the load.
                    if (d <= kWalkersKm && walkers_mm_.is_valid()) {
                        const AABB &load = pack ? pack_bounds_ : wagon_bounds;
                        for (int who = 0; who < 2; ++who) {
                            const Vector3 step(who == 0 ? 0.35f : load.position.x + load.size.x + 0.7f, load.position.y,
                                               who == 0 ? load.position.z - 1.3f : 0.6f);
                            walkers.push_back(MMInstance{Transform3D(wt.basis, local + wt.basis.xform(step)),
                                                         Color(-1.0f, 8.0f, g_hash(r.from * 57 + r.to + who, j * 5 + r.good), 0.0f)});
                        }
                    }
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
    if (walkers_mm_.is_valid()) upload_mm(walkers_mm_, walkers, true, mm_scratch_[15]);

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
    counts.set(11, static_cast<int32_t>(walkers.size()));
    return counts;
}

void SimCore::set_trade_pack_meshes(const Ref<MultiMesh> &mm0, const Ref<MultiMesh> &mm1, const AABB &bounds,
                                    const Ref<MultiMesh> &walkers) {
    pack_mm0_ = mm0;
    pack_mm1_ = mm1;
    pack_bounds_ = bounds;
    walkers_mm_ = walkers;
}

// The way one route's goods go, as the map draws it, from where they set out: unit directions, with the mode of
// each stretch between two of them (TravelMode) and whether it lies on water: a way by sea runs from the middle
// of one district to another's, and its first and last of it is over the shore. River stretches run along the
// river's own course. Empty when the route is not on the map now.
Dictionary SimCore::trade_way(int route) const {
    Dictionary out;
    std::shared_ptr<TradeViewData> data;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        data = active_trade_;
    }
    if (!data) return out;
    const TradePairEntry *way = nullptr;
    const TradeRouteSummary *load = nullptr;
    for (const TradePairEntry &p : data->pairs)
        for (uint32_t ri = p.route_begin; ri < p.route_end; ++ri)
            if (data->routes[ri].id == route) {
                way = &p;
                load = &data->routes[ri];
            }
    if (!way || way->points.size() != (way->cells.size() - 1) * kWaySteps + 1) return out;
    std::shared_ptr<const RiverCoursesCache> courses;
    std::shared_ptr<const std::vector<uint8_t>> passages;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        courses = river_courses_;
        passages = river_passages_;
    }
    std::vector<Vector3> dirs;
    std::vector<uint8_t> modes, afloat;
    std::vector<Vector3> reach;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap || !snap->has_planet || !snap->grid) return out;
    const core::DrawnLand drawn = drawn_land(*snap, nullptr);
    dirs.push_back(way->points.front().normalized());
    auto on = [&](const Vector3 &p, uint8_t mode, bool on_water) {
        const Vector3 d = p.normalized();
        if (d.distance_squared_to(dirs.back()) < 1e-14f) return;
        dirs.push_back(d);
        modes.push_back(mode);
        afloat.push_back(on_water ? 1 : 0);
    };
    for (size_t e = 0; e + 1 < way->cells.size(); ++e) {
        const uint8_t mode = e < way->modes.size() ? way->modes[e] : 0;
        bool rev = false;
        if (mode == 1 && courses && !courses->edges.empty() &&
            courses->find_path(way->path_dirs[e], way->path_dirs[e + 1], passages.get(), reach, rev) && reach.size() >= 2) {
            for (const Vector3 &p : reach) on(p, mode, true);
            continue;
        }
        for (size_t k = 1; k <= kWaySteps; ++k) {
            const Vector3 a = way->points[e * kWaySteps + k - 1], b = way->points[e * kWaySteps + k];
            if (mode != 2) {
                on(b, mode, false);
                continue;
            }
            for (int j = 1; j <= 16; ++j) {  // fine enough to find the shore
                const Vector3 d = a.lerp(b, j / 16.0f).normalized();
                on(d, mode, drawn.wet(to_core(d)));
            }
        }
    }
    if (load->from != way->a) {
        std::reverse(dirs.begin(), dirs.end());
        std::reverse(modes.begin(), modes.end());
        std::reverse(afloat.begin(), afloat.end());
    }
    PackedVector3Array points;
    PackedByteArray kinds, water;
    water.resize(static_cast<int64_t>(afloat.size()));
    if (!afloat.empty()) std::memcpy(water.ptrw(), afloat.data(), afloat.size());
    out["afloat"] = water;
    points.resize(static_cast<int64_t>(dirs.size()));
    kinds.resize(static_cast<int64_t>(modes.size()));
    std::memcpy(points.ptrw(), dirs.data(), dirs.size() * sizeof(Vector3));
    if (!modes.empty()) std::memcpy(kinds.ptrw(), modes.data(), modes.size());
    out["points"] = points;
    out["modes"] = kinds;
    out["carts"] = load->carts;
    return out;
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
    const bool use_ray = ray_angle > 0.0 && ray_angle < 1.4;
    const float tan_ray = use_ray ? static_cast<float>(std::tan(ray_angle)) : 0.0f;
    const float inv_cos_ray = use_ray ? static_cast<float>(1.0 / std::cos(ray_angle)) : 1.0f;
    // Exact ray-cone vs bounding-sphere test: zero trig, zero sqrt, zero false negatives.
    auto ray_hits_sphere = [&](const Vector3 &c, float r) -> bool {
        if (!use_ray) return true;
        const Vector3 v = c - ray_origin;
        const float t = v.dot(rd);
        if (t < -r) return false;
        const float ct = t > 0.0f ? t : 0.0f;
        const Vector3 perp = v - rd * ct;
        const float allow = r * inv_cos_ray + ct * tan_ray;
        return perp.length_squared() <= allow * allow;
    };

    // Quick planet-shell miss check (routes lie on radius ~1.0 +/- 0.06).
    if (use_ray && !ray_hits_sphere(Vector3(0.0f, 0.0f, 0.0f), 1.08f)) return out;

    const Vector3 eye = camera.origin;
    const Vector3 forward = -camera.basis.get_column(2).normalized();
    const Transform3D to_camera = camera.affine_inverse();
    const float px2 = static_cast<float>(px * px);
    auto on_screen = [&](const Vector3 &at, Vector2 &sp) {
        if (forward.dot(at - eye) < near_plane) return false;
        if (at.normalized().dot((eye - at).normalized()) < -0.05f) return false;
        const Vector3 cpos = to_camera.xform(at);
        const Vector4 v = projection.xform(Vector4(cpos.x, cpos.y, cpos.z, 1.0f));
        if (v.w == 0.0f) return false;
        sp = Vector2((v.x / v.w * 0.5f + 0.5f) * viewport_size.x, (-v.y / v.w * 0.5f + 0.5f) * viewport_size.y);
        return true;
    };

    // Collect only pairs whose spatial bucket AND pair bounding sphere intersect the cursor cone.
    std::vector<uint32_t> candidates;
    candidates.reserve(64);
    for (const uint32_t pi : data->hover_large_pairs) {
        const TradePairEntry &p = data->pairs[pi];
        if (ray_hits_sphere(p.mid, p.reach)) candidates.push_back(pi);
    }
    for (const TradeSpatialBucket &b : data->hover_buckets) {
        if (!ray_hits_sphere(b.center, b.radius)) continue;
        for (const uint32_t pi : b.pair_indices) {
            const TradePairEntry &p = data->pairs[pi];
            if (ray_hits_sphere(p.mid, p.reach)) candidates.push_back(pi);
        }
    }
    if (candidates.empty()) return out;
    if (candidates.size() > 1) std::sort(candidates.begin(), candidates.end());

    int hit = -1;
    for (const uint32_t pi : candidates) {
        const TradePairEntry &p = data->pairs[pi];
        for (uint32_t bi = p.hover_block_begin; bi < p.hover_block_end; ++bi) {
            const TradeHoverBlock &blk = data->hover_blocks[bi];
            if (!ray_hits_sphere(blk.center, blk.radius)) continue;
            bool have_prev = false;
            Vector2 prev;
            for (uint32_t k = blk.pt_begin; k <= blk.pt_end; ++k) {
                Vector2 at;
                const bool shown = on_screen(p.points[k], at);
                if (shown && have_prev) {
                    const Vector2 seg = at - prev;
                    const real_t len2 = seg.length_squared();
                    const real_t t =
                        len2 > 0.0f ? std::clamp((screen - prev).dot(seg) / len2, real_t(0), real_t(1)) : real_t(0);
                    if ((prev + seg * t).distance_squared_to(screen) < px2) {
                        hit = static_cast<int>(pi);
                        break;
                    }
                }
                have_prev = shown;
                if (shown) prev = at;
            }
            if (hit >= 0) break;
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
        rd_entry["arrived"] = r.arrived;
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

// Where the crossings near `focus` stand on the drawn land: a route's crossing is known by its river cell, some
// 28 km across, and the road drawn along that route meets the drawn river at one point of it. Each entry is
// get_river_crossings' own with `dir` moved to that point, and:
//   on_road  whether a drawn road crosses there (false for a bridge whose routes have since gone another way)
//   a, b     on the road, where it comes to the water and where it leaves it (with on_road)
//   half_km  half the river's width there (with on_road)
std::shared_ptr<const LaidRoads> SimCore::lay_roads(const TradeViewData &trade) const {
    std::lock_guard<std::mutex> laying(laying_mu_);
    std::shared_ptr<const LaidRoads> ready;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        ready = laid_roads_;
    }
    std::shared_ptr<const RiverMaskMirror> rivers;
    std::shared_ptr<const CachedRiverSphere> sphere;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rivers = river_mask_;
        sphere = river_sphere_;
    }
    uint64_t tiles = 0;
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        if (active_tiles_) tiles = active_tiles_->revision;
    }
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap || !snap->grid) return nullptr;
    const bool watered = rivers && !rivers->is_empty();
    uint64_t key = trade.roads_key;
    const int64_t serial = rivers ? rivers->serial : 0;
    core::fnv1a(key, &serial, sizeof(serial));
    core::fnv1a(key, &tiles, sizeof(tiles));
    core::fnv1a(key, &trade.exaggeration, sizeof(trade.exaggeration));
    if (ready && ready->key == key) return ready;

    auto out = std::make_shared<LaidRoads>();
    out->key = key;
    out->roads_key = trade.roads_key;
    out->rivers = serial;
    const double km = watered ? rivers->planet_km : trade.planet_km;
    const core::DrawnLand drawn = drawn_land(*snap, nullptr);
    const core::DrawnLand ground = drawn_land(*snap, rivers.get());
    const core::RoadWater water{[&](const core::Vec3 &d) { return static_cast<double>(rivers->clearance_dir(to_godot(d))); },
                                [&](const core::Vec3 &d) { return drawn.wet(d); },
                                [&](const core::Vec3 &d) { return core::buildable::kCloseRelief * std::max(0.0, ground.standing_m(d)); }};
    // Each road's way, and the ways not laid yet: those are laid side by side, a few milliseconds each.
    struct Way {
        std::vector<core::Vec3> points;
        uint64_t sig = 0xcbf29ce484222325ull;
    };
    std::vector<Way> ways(trade.road_edges.size());
    std::unordered_map<uint64_t, RoadLine> lines;  // the ones still in use, kept for the next change
    std::vector<std::pair<const Way *, RoadLine *>> fresh;
    for (size_t r = 0; watered && r < ways.size(); ++r) {
        if (trade.road_edges[r].points.size() < 2) continue;
        Way &way = ways[r];
        core::fnv1a(way.sig, &serial, sizeof(serial));
        for (const Vector3 &p : trade.road_edges[r].points) {
            way.points.push_back(core::normalize(to_core(p)));
            const core::Vec3 &d = way.points.back();
            const int32_t about[3] = {int32_t(std::lround(d.x * 1e5)), int32_t(std::lround(d.y * 1e5)), int32_t(std::lround(d.z * 1e5))};
            core::fnv1a(way.sig, about, sizeof(about));
        }
        const auto [line, first] = lines.try_emplace(way.sig);
        if (!first) continue;
        if (const auto known = road_lines_.find(way.sig); known != road_lines_.end()) line->second = known->second;
        else fresh.emplace_back(&way, &line->second);  // (a map's entries stay where they are)
    }
    core::parallel_for(
        static_cast<int>(fresh.size()), core::parallel_threads(),
        [&](int begin, int end) {
            for (int i = begin; i < end; ++i) {
                RoadLine &line = *fresh[static_cast<size_t>(i)].second;
                line.points = core::road_line(fresh[static_cast<size_t>(i)].first->points, km, water);
                line.over = core::road_over_water(line.points, km, water);
            }
        },
        1);
    for (size_t r = 0; r < ways.size(); ++r) {
        const RoadEdgeEntry &e = trade.road_edges[r];
        LaidRoad road;
        road.points = e.points;
        if (!ways[r].points.empty()) {
            const RoadLine &line = lines.at(ways[r].sig);
            if (line.points.size() != e.points.size()) {
                std::vector<Vector3> placed;
                for (const core::Vec3 &p : place_on_land_snap(*snap, trade.known_center, trade.known_angle, line.points,
                                                              trade.exaggeration, true))
                    placed.push_back(to_godot(p));
                if (placed.size() == line.points.size()) {
                    road.points = std::move(placed);
                    out->by_edge[e.edge_key] = static_cast<uint32_t>(out->roads.size());
                }
            }
            for (const core::RoadOverWater &o : line.over) {
                const auto hit = rivers->nearest_dir(to_godot(o.mid));
                LaidCrossing c;
                c.from = to_godot(o.from);
                c.to = to_godot(o.to);
                c.mid = to_godot(o.mid);
                c.half_km = hit.half_km;
                c.paved = e.paved;
                if (sphere && hit.reach >= 0 && static_cast<size_t>(hit.reach) < sphere->from_dirs.size()) {
                    c.cells[0] = static_cast<int32_t>(snap->grid->cell_at(to_core(sphere->from_dirs[hit.reach])));
                    c.cells[1] = static_cast<int32_t>(snap->grid->cell_at(to_core(sphere->to_dirs[hit.reach])));
                }
                out->crossings.push_back(c);
            }
        }
        road.until.push_back(0.0f);
        for (size_t i = 1; i < road.points.size(); ++i)
            road.until.push_back(road.until.back() + static_cast<float>(road.points[i].distance_to(road.points[i - 1]) * km));
        out->roads.push_back(std::move(road));
    }
    road_lines_ = std::move(lines);
    std::lock_guard<std::mutex> lock(trade_mu_);
    laid_roads_ = out;
    return out;
}

bool SimCore::roads_laid() const {
    int64_t rivers = 0;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        if (river_mask_) rivers = river_mask_->serial;
    }
    std::lock_guard<std::mutex> lock(trade_mu_);
    return laid_roads_ && laid_roads_->rivers == rivers;
}

int64_t SimCore::get_crossing_places_key() const {
    uint64_t key = 0xcbf29ce484222325ull;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        if (active_trade_) key = active_trade_->roads_key;
    }
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        const int64_t serial = river_mask_ ? river_mask_->serial : 0;
        core::fnv1a(key, &serial, sizeof(serial));
    }
    const Array all = get_river_crossings();
    for (int64_t i = 0; i < all.size(); ++i) {
        const Dictionary c = all[i];
        const int32_t now[3] = {int32_t(c["cell"]), int32_t(c["kind"]), bool(c["busy"]) ? 1 : 0};
        core::fnv1a(key, now, sizeof(now));
    }
    return static_cast<int64_t>(key);
}

Array SimCore::get_crossing_places(const Vector3 &focus, double reach_km) const {
    Array out;
    std::shared_ptr<TradeViewData> trade;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        trade = active_trade_;
    }
    const std::shared_ptr<const LaidRoads> laid = trade ? lay_roads(*trade) : nullptr;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const Array all = get_river_crossings();
    if (!laid || !snap || !snap->grid) return all;
    const double km = snap->params.radius_km;
    const Vector3 at = focus.normalized();
    auto near = [&](const Vector3 &dir, double beyond_km) { return static_cast<double>(dir.angle_to(at)) * km <= reach_km + beyond_km; };
    std::unordered_map<int32_t, int64_t> by_cell;
    for (int64_t i = 0; i < all.size(); ++i) by_cell.emplace(int32_t(Dictionary(all[i])["cell"]), i);
    std::unordered_set<int64_t> placed;
    for (const LaidCrossing &c : laid->crossings) {
        for (const int32_t cell : c.cells) {
            const auto found = by_cell.find(cell);
            if (found == by_cell.end()) continue;
            placed.insert(found->second);
            if (!near(c.mid, 0.0)) break;
            Dictionary d = Dictionary(all[found->second]).duplicate();
            d["dir"] = c.mid;
            d["a"] = c.from;
            d["b"] = c.to;
            d["half_km"] = c.half_km;
            d["paved"] = c.paved;
            d["on_road"] = true;
            out.push_back(d);
            break;
        }
    }
    for (int64_t i = 0; i < all.size(); ++i) {
        const Dictionary c = all[i];
        if (placed.count(i) || !near(Vector3(c["dir"]), 0.0)) continue;
        Dictionary d = c.duplicate();
        d["on_road"] = false;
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

Array SimCore::get_trade_road_edges() const {
    Array out;
    std::shared_ptr<TradeViewData> data;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        data = active_trade_;
    }
    if (!data) return out;
    const std::shared_ptr<const LaidRoads> laid = lay_roads(*data);
    const size_t n = data->road_edges.size();
    out.resize(static_cast<int64_t>(n));
    for (size_t i = 0; i < n; ++i) {
        const RoadEdgeEntry &e = data->road_edges[i];
        Array item;
        item.resize(5);
        const std::vector<Vector3> &line = laid && laid->roads.size() == n ? laid->roads[i].points : e.points;
        PackedVector3Array points;
        points.resize(line.size());
        std::memcpy(points.ptrw(), line.data(), line.size() * sizeof(Vector3));
        item[4] = points;
        item[0] = static_cast<int64_t>(e.edge_key);
        item[1] = e.dir_a;
        item[2] = e.dir_b;
        item[3] = e.paved;
        out[static_cast<int64_t>(i)] = item;
    }
    return out;
}
