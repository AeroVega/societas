// The animals near the camera. The planet's own count (sim/wildlife.h) says how many of each kind live on
// a stretch of land or water; this puts that many herds, flocks and schools on it, each in a place that
// follows from where it is and who it is, so that coming back finds them where they were, and walks them
// about. Nothing here is read back: what the player watches never changes what is counted.
//
// Lengths are metres on the ground of a plane laid at each herd's home. Heights are the drawn land's
// own (active_tiles_), so hooves stand on what is seen.
#include "sim_core.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>

#include "sim_internal.h"
#include "societas/sim/region.h"
#include "societas/sim/wildlife.h"

using namespace godot;
namespace core = societas;
namespace wild = societas::wildlife;

namespace societas_bindings {

namespace {

enum Clip { kIdle, kFeed, kWalk, kRun, kRest, kFly, kGlide, kClips };
constexpr const char *kClipNames[kClips] = {"idle", "feed", "walk", "run", "rest", "fly", "glide"};
constexpr int kLods = 3, kFramesAClip = 24;
constexpr double kLod0Px = 62.0, kLod1Px = 17.0, kLodBand = 0.14;  // an animal's height on the screen where it changes over
constexpr double kSeenPx = 1.3;
constexpr double kTau = 6.283185307179586;

double smooth(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}

uint64_t mix(uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

struct Rng {
    uint64_t s = 1;
    double u() {
        s = mix(s);
        return static_cast<double>(s >> 11) * (1.0 / 9007199254740992.0);
    }
    double in(double a, double b) { return a + (b - a) * u(); }
};

double turn_to(double a, double b) { return std::remainder(b - a, kTau); }

enum class Body : uint8_t { Quad, Bird, Fish, Low };
// How a kind spends its days, beyond what its table row says.
enum class Air : uint8_t { None, Lifts, Soars, Swirls };

struct Model {
    int species = 0;
    bool kept = false, sideways = false, warm = false;
    Body body = Body::Quad;
    float tall = 1.0f, back = 1.0f, length = 1.0f, belly = 0.0f, span = 0.0f;
    struct { float row = -1.0f, seconds = 1.0f, stride = 0.0f; } clip[kClips];
    std::array<Ref<MultiMesh>, kLods> mm;
    std::array<std::vector<float>, kLods> out;   // the buffers being filled
    std::array<PackedFloat32Array, kLods> sent;
};

struct Agent {
    float x = 0, y = 0;            // from the herd's home, m
    float sx = 0, sy = 0;          // its place in the herd, from the herd's middle
    float h = 0, speed = 0;        // the way it faces (0 north, clockwise), m/s
    float size = 1.0f;
    float phase = 0, was_phase = 0, blend = 0, blend_s = 0.5f;
    uint8_t clip = kIdle, was = kIdle, seed = 0;
    float wait = 0;                // until it next does something else
    bool walking = false, soars = false;
    float alt = 0, pitch = 0, bank = 0;
    float slope_f = 0, slope_r = 0;   // rise a metre ahead and to the right
    float look = 0;                // until its footing is looked at again
    float own = 0;                 // 0..1
    float leap = 0;                // a swimmer's next breath
    float deep = 0, sinks = 0;     // how far it is in water it walks through, and is going to be, 0 to 1
    bool on = false;               // stands on drawn ground
};

enum class Doing : uint8_t { Feeding, Moving, Resting, Fleeing, Flying, Stalking, Chasing };

struct Herd {
    uint64_t key = 0;
    int model = 0, species = 0;
    int32_t group = -1;            // the place that keeps it (-1: wild)
    core::Vec3 home, east, north;
    bool set = false, leaving = false;
    double retry = 0.0;            // when to look for a place again
    float shown = 0.0f;
    double x = 0, y = 0, h = 0, speed = 0;
    double spread = 10.0;          // half the ground it takes up
    Doing doing = Doing::Feeding;
    double left = 0.0, look = 0.0;
    double fly_t = 0, fly_for = 0, loop = 150, high = 40, fly_h = 0;
    uint64_t hunt_key = 0;         // while it hunts: the herd it is after
    bool hunts = false;
    bool afloat = false;           // in the water
    float chance = 0;              // its throw of the dice, against the count
    Rng rng;
    std::vector<Agent> agents;
    double gap_m = 0;              // to the camera
};

}  // namespace

struct WildlifeStage {
    std::vector<Model> models;
    std::array<int, wild::kSpecies> wild_model, kept_model;
    std::unordered_map<uint64_t, Herd> herds;
    double clock = 0.0, gathered = -1e9;
    // Added to the clock for looking about (who is near, what to try placing again), so that both go on
    // while time is stopped. It grows only then.
    double waited = 0.0;
    Vector3 gathered_at;
    int grid_generation = -1;
    uint64_t planet = 0;

    // What a step reads.
    const core::Snapshot *s = nullptr;
    const void *tiles = nullptr;
    double R_m = 6.371e6, exag = 1.0;
};

namespace {

struct Spot {
    bool ready = false;            // the drawn land is there to stand on
    double top_m = 0, raw_m = 0;   // the surface, and the ground under it
    bool wet = false;              // sea or lake
    float river_km = 1e9f;         // to the nearest channel's edge (below 0 in it)
};

core::Vec3 to_vec(const Vector3 &v) { return to_core(v); }

struct Tiling {
    double size_m;
    int range_m;
};

// The ground each kind of animal is shared out over: a square holds at most one herd of a species.
Tiling tiling_of(const wild::Species &sp) {
    switch (sp.size) {
        case wild::kHuge: return {1500.0, 2600};
        case wild::kLarge: return {1150.0, 2300};
        case wild::kMedium: return {800.0, 1600};
        case wild::kFowl: return {900.0, 1700};
        case wild::kGameFish: return {260.0, 420};
        case wild::kFry: return {220.0, 330};
        default: return {sp.kg < 0.05 ? 700.0 : sp.kg < 0.5 ? 60.0 : 260.0, sp.kg < 0.05 ? 900 : sp.kg < 0.5 ? 320 : 520};
    }
}

Air air_of(const wild::Species &sp) {
    const std::string id = sp.id;
    if (id == "greygoose" || id == "stiltwader" || id == "mirrorstilt") return Air::Lifts;
    if (id == "cliffwing" || id == "bonecrest") return Air::Soars;
    if (id == "seedflock") return Air::Swirls;
    return Air::None;
}

// How often a stretch of water (or its shore) as full of them as can be has some to show. Land animals go by their count.
double haunts(const wild::Species &sp) {
    const std::string id = sp.id;
    if (id == "arcback") return 0.22;
    if (id == "cliffwing" || id == "stiltwader" || id == "wallower" || id == "logjaw") return 0.40;
    if (sp.size == wild::kFowl) return 0.60;
    return 0.75;
}

double shy_m(const wild::Species &sp) { return sp.pest > 0.6f ? 130.0 : sp.size == wild::kSmall ? 160.0 : 520.0; }

bool swims(const wild::Species &sp) { return (sp.size & (wild::kFry | wild::kGameFish)) != 0 || std::string(sp.id) == "arcback"; }

}  // namespace

// The step itself is a friend of nothing: it is handed the ground as a function.
struct WildlifeStep {
    WildlifeStage &g;
    std::function<Spot(const core::Vec3 &, bool)> spot;                          // (direction, with rivers)
    std::function<RiverMaskMirror::NearestDirHit(const core::Vec3 &)> river;
    const ClearanceMirror *solids = nullptr;
    core::Vec3 eye, sun;
    const PackedVector3Array &sites;
    const PackedInt32Array &site_groups;
    const PackedFloat32Array &site_km;

    core::Vec3 dir(const Herd &h, double x, double y) const { return core::normalize(h.home + h.east * (x / g.R_m) + h.north * (y / g.R_m)); }

    static void frame(Herd &h, const core::Vec3 &at) {
        h.home = core::normalize(at);
        const core::Vec3 pole = std::abs(h.home.z) > 0.999 ? core::Vec3{1, 0, 0} : core::Vec3{0, 0, 1};
        h.east = core::normalize(core::cross(pole, h.home));
        h.north = core::cross(h.home, h.east);
    }

    double gap(const core::Vec3 &a, const core::Vec3 &b) const { return core::length(a - b) * g.R_m; }

    double from_sites(const core::Vec3 &d, int32_t but = -1) const {
        double best = 1e9;
        for (int i = 0; i < sites.size(); ++i)
            if (site_groups[i] != but) best = std::min(best, gap(d, to_vec(sites[i])) - 1000.0 * site_km[i]);
        return best;
    }

    double slope(const core::Vec3 &at, const core::Vec3 &e, const core::Vec3 &n, double reach) const {
        double most = 0.0;
        const Spot c = spot(at, false);
        for (int k = 0; k < 4; ++k) {
            const Spot p = spot(core::normalize(at + (k & 1 ? n : e) * ((k & 2 ? -reach : reach) / g.R_m)), false);
            if (!p.ready) return 1e9;
            most = std::max(most, std::abs(p.top_m - c.top_m) * g.exag / reach);
        }
        return most;
    }

    // Whether an animal of this kind can stand (or swim) there.
    bool fits(const Herd &h, const core::Vec3 &at, double margin_m = 0.0) const {
        const wild::Species &sp = wild::species(h.species);
        const Spot p = spot(at, true);
        if (!p.ready) return false;
        const bool in_river = p.river_km * 1000.0 < margin_m;
        if (h.afloat) return (p.wet || p.river_km * 1000.0 < -std::max(margin_m, 0.5 * g.models[h.model].length)) && (sp.medium != wild::Medium::Sea || p.wet);
        if (std::string(sp.id) == "stiltwader") return p.wet ? p.top_m - p.raw_m < 60.0 : p.river_km < 0.0015f;   // it wades (lake beds are drawn deep at once)
        return !p.wet && !in_river;
    }

    double steepest(const wild::Species &sp) const { return sp.hills >= 1.0 ? 1.5 : sp.hills > 0.5 ? 1.0 : 0.62; }

    // Finds the herd's place in its square, or says there is none.
    bool place(Herd &h, const core::Vec3 *corner, double size_m) const {
        const wild::Species &sp = wild::species(h.species);
        const bool sea = sp.medium == wild::Medium::Sea, fresh = sp.medium == wild::Medium::Fresh, fish = swims(sp);
        const std::string id = sp.id;
        const bool shore = id == "shorecrab" || id == "cliffwing";
        const double want_gap = shy_m(sp);
        double best = -1e9;
        core::Vec3 found, dry, wet;
        bool any = false, any_dry = false, any_wet = false;
        Rng r = h.rng;
        for (int k = 0; k < 12; ++k) {
            const double u = r.u(), v = r.u();
            core::Vec3 at = core::normalize(corner[0] * ((1 - u) * (1 - v)) + corner[1] * (u * (1 - v)) + corner[2] * (u * v) + corner[3] * ((1 - u) * v));
            Spot p = spot(at, true);
            if (!p.ready) continue;
            (p.wet ? any_wet : any_dry) = true;
            (p.wet ? wet : dry) = at;
            double score = r.u() * 0.5;
            if (sea) {
                if (shore) continue;       // (below: between a wet point and a dry one)
                const double deep = p.top_m - p.raw_m;
                if (!p.wet || (id == "reefpainter" ? deep > 30.0 : deep < 4.0)) continue;
            } else if (fresh) {
                if (!p.wet) {
                    const auto hit = river(at);
                    if (hit.dist * 1000.0 > size_m * 1.2 || hit.half_km <= 0.0f) continue;
                    const core::Vec3 mid = to_vec(hit.middle);
                    const double half = hit.half_km * 1000.0;
                    if (fish || (id == "wallower" && half > 9.0)) {
                        if (half < 2.5) continue;
                        at = mid;
                    } else {
                        const double out = id == "stiltwader" ? std::max(half - 3.0, 0.5 * half) : id == "bellfrog" ? half + 0.4 + 1.6 * r.u() : half + 2.0 + 5.0 * r.u();
                        at = core::normalize(mid + core::normalize(to_vec(hit.away)) * (out / g.R_m));
                    }
                    p = spot(at, true);
                    if (!p.ready) continue;
                } else if (!fish && id != "wallower" && id != "greygoose") {
                    continue;              // (below: the lake's shore)
                }
                score += 1.0;
            } else {
                if (p.wet || p.river_km * 1000.0 < h.spread * 0.4 + 6.0) continue;
                Herd probe;
                frame(probe, at);
                const double steep = slope(at, probe.east, probe.north, 30.0);
                if (steep > steepest(sp)) continue;
                score += sp.hills >= 1.0 ? steep : -steep;
                if (p.river_km < 0.4f) score += 0.35;       // near water
            }
            const double away = from_sites(at);
            if (away < want_gap) continue;
            score += std::min(away / 3000.0, 0.3);
            if (score > best) {
                best = score;
                found = at;
                any = true;
            }
        }
        if (!any && any_dry && any_wet && (shore || (fresh && !fish))) {
            for (int k = 0; k < 12; ++k) {
                const core::Vec3 mid = core::normalize(dry + wet);
                (spot(mid, false).wet ? wet : dry) = mid;
            }
            found = core::normalize(dry + core::normalize(dry - wet) * 0.0 + (dry - wet) * 0.5);
            any = from_sites(found) >= want_gap * 0.5;
        }
        if (!any) return false;
        frame(h, found);
        const Spot p = spot(found, true);
        h.afloat = fish || ((id == "wallower" || id == "greygoose") && (p.wet || p.river_km < -0.004f));
        return true;
    }

    // A place's own animals: about its houses, or on the pasture beside it.
    bool place_kept(Herd &h, const core::Vec3 &site, double town_m) const {
        const wild::Species &sp = wild::species(h.species);
        const bool yard = sp.size == wild::kFowl || sp.bond == wild::Bond::Pack;
        Rng r = h.rng;
        Herd at_site;
        frame(at_site, site);
        double best = 1e9;
        core::Vec3 found;
        for (int k = 0; k < 18; ++k) {
            const double a = r.u() * kTau;
            const double d = yard ? town_m * r.in(0.35, 1.05) : town_m + h.spread + r.in(12.0, 60.0 + 20.0 * k);
            const core::Vec3 at = dir(at_site, d * std::sin(a), d * std::cos(a));
            const Spot p = spot(at, true);
            if (!p.ready || p.wet || p.river_km * 1000.0 < h.spread * 0.5 + 4.0) continue;
            Herd probe;
            frame(probe, at);
            const double steep = slope(at, probe.east, probe.north, 18.0);
            if (steep > 0.55 || blocked(at, 2.0) || from_sites(at, h.group) < h.spread) continue;
            double crowd = 0.0;
            for (const auto &[key, o] : g.herds)
                if (o.set && o.group == h.group && &o != &h) crowd = std::max(crowd, (o.spread + h.spread + 8.0) - gap(o.home, at));
            const double score = steep * 40.0 + std::max(crowd, 0.0) * 2.0 + d * 0.05;
            if (score < best) {
                best = score;
                found = at;
            }
        }
        if (best > 1e8) return false;
        frame(h, found);
        return true;
    }

    // Something built stands there.
    bool blocked(const core::Vec3 &at, double half_m) const {
        if (!solids || solids->entries.empty()) return false;
        const Spot p = spot(at, false);
        const double r = (1.0 + p.top_m * g.exag / g.R_m);
        const float half = static_cast<float>(half_m / g.R_m);
        const Vector3 c = to_godot(at * r);
        return solids->overlaps(AABB(c - Vector3(half, half, half), Vector3(half, half, half) * 2.0f));
    }

    void people_herd(Herd &h, int count) const {
        const Model &m = g.models[h.model];
        const wild::Species &sp = wild::species(h.species);
        const Air air = air_of(sp);
        // Room enough that two never stand in one another: a body length and more between them.
        const double room = std::max(m.length * 1.5, 0.3) * (sp.size == wild::kFry ? 0.75 : sp.bond == wild::Bond::School ? 0.65 : sp.bond == wild::Bond::Alone ? 6.0 : 1.25);
        h.spread = std::max<double>(room * std::sqrt(static_cast<double>(count)) * 0.80, m.length);
        h.agents.resize(count);
        for (int i = 0; i < count; ++i) {
            Agent &a = h.agents[i];
            double x = 0, y = 0;
            for (int k = 0; k < 14; ++k) {
                const double w = h.rng.u() * kTau, d = h.spread * std::sqrt(h.rng.u());
                x = d * std::cos(w) * 1.25;
                y = d * std::sin(w) * 0.8;
                bool clear = true;
                for (int j = 0; j < i && clear; ++j) clear = std::hypot(h.agents[j].sx - x, h.agents[j].sy - y) > room;
                if (clear) break;
            }
            if (h.set) {
                // Not on the water where they came to stand beside it, nor in a wall.
                const auto stands = [&] {
                    const core::Vec3 at = dir(h, x, y);
                    return fits(h, at, h.afloat ? 0.0 : 0.6) && !(h.group >= 0 && blocked(at, m.length * 0.6));
                };
                for (int k = 0; k < 10 && !stands(); ++k) {
                    const double w = h.rng.u() * kTau, d = h.spread * (1.0 + 0.1 * k) * std::sqrt(h.rng.u());
                    x = d * std::cos(w) * 1.25;
                    y = d * std::sin(w) * 0.8;
                }
                if (!stands()) {
                    h.agents.resize(static_cast<size_t>(--count));
                    --i;
                    continue;
                }
                for (int j = 0; j < i; ++j) {
                    const double gx = x - h.agents[j].sx, gy = y - h.agents[j].sy, g1 = std::hypot(gx, gy);
                    if (g1 < m.length * 0.9) {
                        x += gx / std::max(g1, 0.01) * (m.length - g1);
                        y += gy / std::max(g1, 0.01) * (m.length - g1);
                    }
                }
            }
            a.sx = a.x = static_cast<float>(x);
            a.sy = a.y = static_cast<float>(y);
            a.h = static_cast<float>(h.rng.u() * kTau);
            // Young among the grown, and no two of a size.
            a.size = static_cast<float>(h.rng.u() < 0.18 && sp.size != wild::kFry ? h.rng.in(0.55, 0.75) : h.rng.in(0.92, 1.08));
            a.seed = static_cast<uint8_t>(h.rng.u() * 254.0);
            a.own = static_cast<float>(h.rng.u());
            a.phase = static_cast<float>(h.rng.u());
            a.wait = static_cast<float>(h.rng.in(0.5, 9.0));
            a.look = static_cast<float>(h.rng.u() * 0.4);
            a.leap = static_cast<float>(h.rng.in(1.0, 14.0));
            a.soars = air == Air::Soars && a.own < 0.72f;
            a.clip = a.was = static_cast<uint8_t>(h.afloat && m.body == Body::Bird ? kRest : a.own < 0.5 ? kFeed : kIdle);
        }
    }

    void clip_to(Agent &a, const Model &m, int c, double over) const {
        if (m.clip[c].row < 0.0f) c = c == kGlide ? kFly : kIdle;
        if (a.clip == c || m.clip[c].row < 0.0f) return;
        if (a.blend < 0.35f) {         // (halfway through another change it goes on from the new pose)
            a.was = a.clip;
            a.was_phase = a.phase;
            a.blend = 1.0f;
        }
        a.blend_s = static_cast<float>(over);
        if (!(a.clip == kWalk && c == kRun) && !(a.clip == kRun && c == kWalk)) a.phase = a.own;
        a.clip = static_cast<uint8_t>(c);
    }

    double walk_speed(const Model &m) const { return m.clip[kWalk].stride > 0.0f ? m.clip[kWalk].stride / m.clip[kWalk].seconds : 0.6; }
    double run_speed(const Model &m) const { return m.clip[kRun].stride > 0.0f ? m.clip[kRun].stride / m.clip[kRun].seconds : 2.0; }

    void decide(Herd &h) {
        const Model &m = g.models[h.model];
        const wild::Species &sp = wild::species(h.species);
        const Air air = air_of(sp);
        const double up = core::dot(h.home, sun);
        const bool night = up < -0.06, wild_one = h.group < 0;
        const double r = h.rng.u();
        const double away = std::hypot(h.x, h.y);
        h.hunts = false;
        const auto go = [&](Doing d, double lo, double hi) {
            h.doing = d;
            h.left = h.rng.in(lo, hi);
        };
        if ((air == Air::Lifts || air == Air::Swirls) && wild_one && !night && r < (air == Air::Swirls ? 0.55 : 0.30)) {
            // Up, round, and down again where they were.
            const double v = fly_speed(m, sp);
            h.loop = air == Air::Swirls ? h.rng.in(45.0, 110.0) : h.rng.in(150.0, 330.0);
            const int rounds = 1 + static_cast<int>(h.rng.u() * (air == Air::Swirls ? 3.0 : 2.0));
            h.fly_for = rounds * kTau * h.loop / v;
            h.high = air == Air::Swirls ? h.rng.in(14.0, 34.0) : h.rng.in(26.0, 75.0);
            h.fly_h = h.rng.u() * kTau;
            h.fly_t = 0.0;
            h.doing = Doing::Flying;
            h.left = h.fly_for + 4.0;
            for (Agent &a : h.agents) {
                a.sx = static_cast<float>(a.x - h.x);
                a.sy = static_cast<float>(a.y - h.y);
            }
            return;
        }
        if (wild_one && sp.bond == wild::Bond::Pack && sp.diet == wild::Diet::Meat && !h.agents.empty() && r > 0.45) {
            double nearest = 900.0;
            for (auto &[key, o] : g.herds) {
                if (!o.set || o.leaving || o.group >= 0 || o.agents.size() < 4 || o.afloat) continue;
                const wild::Species &op = wild::species(o.species);
                if (op.medium != wild::Medium::Land || !(op.size & (wild::kMedium | wild::kLarge)) || op.diet == wild::Diet::Meat || op.danger > 0.3f) continue;
                const double d = gap(dir(o, o.x, o.y), dir(h, h.x, h.y));
                if (d < nearest) {
                    nearest = d;
                    h.hunt_key = key;
                    h.hunts = true;
                }
            }
            if (h.hunts) return go(Doing::Stalking, 60.0, 110.0);
        }
        const double rests = night ? 0.72 : wild::Diet::Meat == sp.diet ? 0.50 : 0.17;
        if (r < rests) return go(Doing::Resting, 40.0, 110.0);
        const double moves = h.afloat ? 0.75 : sp.migrant ? 0.52 : 0.34;
        if (h.rng.u() < moves) {
            const double range = h.group >= 0 ? h.spread * 0.8 + 6.0 : 700.0;
            // Back toward home when it has gone far; otherwise much the way it was going.
            h.h = away > range ? std::atan2(-h.x, -h.y) + h.rng.in(-0.5, 0.5) : h.h + h.rng.in(-0.9, 0.9);
            go(Doing::Moving, h.group >= 0 ? 6.0 : 25.0, h.group >= 0 ? 16.0 : sp.migrant ? 150.0 : 70.0);
            return;
        }
        go(Doing::Feeding, 25.0, 80.0);
    }

    double fly_speed(const Model &m, const wild::Species &sp) const {
        (void)m;
        return sp.kg < 0.1 ? 11.0 : 13.5;
    }

    void flee(Herd &h, double from_x, double from_y, double seconds) {
        const double way = std::atan2(h.x - from_x, h.y - from_y);
        if (h.doing != Doing::Fleeing) h.left = seconds;
        h.doing = Doing::Fleeing;
        h.h = way;
    }

    void herd_step(Herd &h, double dt) {
        const Model &m = g.models[h.model];
        h.left -= dt;
        if (h.left <= 0.0) decide(h);
        double want = 0.0;
        switch (h.doing) {
            case Doing::Moving: want = walk_speed(m) * 0.92; break;
            case Doing::Fleeing: want = run_speed(m) * 0.86; break;
            case Doing::Stalking:
            case Doing::Chasing: {
                const auto it = g.herds.find(h.hunt_key);
                if (it == g.herds.end() || !it->second.set || it->second.leaving) {
                    h.left = 0.0;
                    break;
                }
                Herd &o = it->second;
                const core::Vec3 at = dir(o, o.x, o.y) - h.home;
                const double ox = core::dot(at, h.east) * g.R_m, oy = core::dot(at, h.north) * g.R_m;
                const double d = std::hypot(ox - h.x, oy - h.y) - o.spread;
                h.h = std::atan2(ox - h.x, oy - h.y);
                if (h.doing == Doing::Stalking) {
                    want = walk_speed(m) * (d > 90.0 ? 1.0 : 0.6);
                    if (d < 45.0) {
                        h.doing = Doing::Chasing;
                        h.left = h.rng.in(9.0, 16.0);
                        const core::Vec3 me = dir(h, h.x, h.y) - o.home;
                        flee(o, core::dot(me, o.east) * g.R_m, core::dot(me, o.north) * g.R_m, h.left + 5.0);
                    }
                } else {
                    want = run_speed(m) * (d > 4.0 ? 0.95 : 0.5);
                }
                break;
            }
            default: break;
        }
        if (want > 0.0) {
            h.look -= dt;
            if (h.look <= 0.0) {
                // The way ahead: no water, no wall of rock, nobody's houses.
                h.look = h.doing == Doing::Fleeing || h.doing == Doing::Chasing ? 0.35 : 0.8;
                const double reach = h.spread + std::max(want * 2.5, 4.0);
                bool clear = false;
                for (int k = 0; k < 7 && !clear; ++k) {
                    const double way = h.h + (k & 1 ? 1 : -1) * ((k + 1) / 2) * 0.55;
                    const core::Vec3 at = dir(h, h.x + reach * std::sin(way), h.y + reach * std::cos(way));
                    clear = fits(h, at, h.afloat ? 0.0 : 3.0) && (h.group >= 0 || from_sites(at) > shy_m(wild::species(h.species)) * 0.6);
                    if (clear && !h.afloat) {
                        const Spot a = spot(at, false), b = spot(dir(h, h.x, h.y), false);
                        clear = std::abs(a.top_m - b.top_m) * g.exag / reach < steepest(wild::species(h.species)) * 1.15;
                    }
                    if (clear) h.h = way;
                }
                if (!clear) {
                    h.h += kTau * 0.5 + h.rng.in(-0.6, 0.6);
                    want = 0.0;
                    h.speed = 0.0;
                    if (h.doing == Doing::Moving) h.left = 0.0;
                }
            }
        }
        h.speed += std::clamp(want - h.speed, -2.5 * dt, 1.6 * dt);
        h.x += std::sin(h.h) * h.speed * dt;
        h.y += std::cos(h.h) * h.speed * dt;
        if (h.doing == Doing::Flying) h.fly_t += dt;
    }

    // How far up a flying herd is, 0 on the ground to 1, for one who left `late` after the first.
    static double risen(const Herd &h, double t) {
        const double climb = std::min(9.0, h.fly_for * 0.3);
        return smooth(t / climb) * smooth((h.fly_for - t) / climb);
    }

    void walk(Herd &h, Agent &a, const Model &m, double dt) {
        const wild::Species &sp = wild::species(h.species);
        const bool hurry = h.doing == Doing::Fleeing || h.doing == Doing::Chasing;
        const double tx = h.x + a.sx, ty = h.y + a.sy;
        const double dx = tx - a.x, dy = ty - a.y, d = std::hypot(dx, dy);
        const double unit = std::max<double>(m.length, 0.2);
        const double vw = walk_speed(m) * a.size, vr = run_speed(m) * a.size;
        const double lag = std::hypot(dx, dy) > 1e-6 ? std::cos(std::atan2(dx, dy) - h.h) * d : 0.0;
        a.wait -= static_cast<float>(dt);
        double want = 0.0, way = a.h;
        if (h.speed > 0.05) {
            // With the herd: up to its place, and in step once there.
            const double pull = std::clamp(d / (4.0 * unit), 0.0, 1.0);
            const double vx = std::sin(h.h) * h.speed + dx / std::max(d, 1e-6) * pull * h.speed * 0.8;
            const double vy = std::cos(h.h) * h.speed + dy / std::max(d, 1e-6) * pull * h.speed * 0.8;
            way = std::atan2(vx, vy) + 0.10 * std::sin(g.clock * 0.35 + a.own * 40.0);
            want = std::max(0.0, h.speed + std::clamp(lag * 0.25, -0.5 * h.speed, 0.5 * h.speed));
            if (!hurry) want = want < 0.35 * vw ? 0.0 : std::max(want, 0.55 * vw);
            a.walking = want > 0.0;
        } else {
            if (a.walking ? d < 0.35 * unit : d > 1.6 * unit) a.walking = !a.walking;
            if (a.walking) {
                way = std::atan2(dx, dy);
                want = std::min(vw, 0.25 * vw + d * 0.8);
            }
        }
        if (h.afloat) {
            // Swimmers are never quite still.
            const bool fish = m.body == Body::Fish;
            if (want <= 0.0 && fish) {
                way = a.h + 0.8 * std::sin(g.clock * 0.6 + a.own * 50.0) * dt * 2.0;
                want = 0.18 * vw;
                if (d > 2.0 * unit) way = std::atan2(dx, dy);
            }
        }
        const double turn = turn_to(a.h, way);
        const double quick = (hurry ? 3.2 : m.body == Body::Fish ? 3.6 : 1.5) / std::max(std::sqrt(unit), 0.45);
        const double by = std::clamp(turn, -quick * dt, quick * dt);
        a.h = static_cast<float>(std::remainder(a.h + by, kTau));
        if (std::abs(turn) > 1.1 && !hurry) want *= 0.35;   // it turns before it goes
        a.speed += static_cast<float>(std::clamp(want - a.speed, -4.0 * dt * std::max(1.0, vr * 0.4), 2.4 * dt * std::max(1.0, vr * 0.4)));
        if (a.speed < 0.02f * static_cast<float>(vw) && want <= 0.0) a.speed = 0.0f;
        const double face = m.sideways ? a.h - kTau * 0.25 : a.h;
        const double nx = a.x + std::sin(a.h) * a.speed * dt, ny = a.y + std::cos(a.h) * a.speed * dt;
        (void)face;
        a.x = static_cast<float>(nx);
        a.y = static_cast<float>(ny);

        const bool floats = h.afloat && m.body == Body::Bird;
        if (a.speed > 0.0f && !floats) {
            const bool runs = a.speed > (a.clip == kRun ? 0.42 : 0.52) * (vw + vr);
            clip_to(a, m, runs ? kRun : kWalk, 0.35);
            return;
        }
        if (floats) {
            clip_to(a, m, kRest, 0.5);
            return;
        }
        if (a.wait > 0.0f && a.clip != kWalk && a.clip != kRun && a.clip != kFly && a.clip != kGlide) return;
        a.wait = static_cast<float>(h.rng.in(4.0, 15.0));
        const double r = h.rng.u();
        if (h.doing == Doing::Resting) {
            clip_to(a, m, r < 0.72 ? kRest : kIdle, 1.3);
            a.wait *= 3.0f;
            return;
        }
        clip_to(a, m, r < (sp.diet == wild::Diet::Meat ? 0.12 : 0.72) ? kFeed : kIdle, a.clip == kRest ? 1.3 : 0.6);
        if (r > 0.45 && h.doing == Doing::Feeding) {      // a few steps to the next mouthful
            const double w = h.rng.u() * kTau, by_m = unit * h.rng.in(0.8, 2.6);
            const double x = a.sx + by_m * std::cos(w), y = a.sy + by_m * std::sin(w);
            if (std::hypot(x / 1.25, y / 0.8) < h.spread * 1.1) {
                bool clear = true;
                for (const Agent &o : h.agents)
                    if (&o != &a && std::hypot(o.sx - x, o.sy - y) < unit * 1.2) {
                        clear = false;
                        break;
                    }
                const core::Vec3 at = clear ? dir(h, h.x + x, h.y + y) : h.home;
                if (clear && fits(h, at, 1.0) && !(h.group >= 0 && blocked(at, unit * 0.7))) {
                    a.sx = static_cast<float>(x);
                    a.sy = static_cast<float>(y);
                }
            }
        }
    }

    // On the wing. Returns false when it is down again.
    bool fly(Herd &h, Agent &a, int i, const Model &m, double dt) {
        const wild::Species &sp = wild::species(h.species);
        double x, y, z, bank = 0.0;
        bool glides = false;
        if (a.soars) {
            const double r = (sp.kg > 3.0 ? 95.0 : 38.0) * (0.55 + a.own), v = sp.kg > 3.0 ? 9.5 : 8.0;
            const double w = (a.seed & 1 ? 1 : -1) * v / r, t = g.clock * w + a.own * 40.0;
            const double cx = 40.0 * std::sin(g.clock * 0.021 + a.seed), cy = 40.0 * std::cos(g.clock * 0.017 + a.seed * 1.7);
            x = h.x + cx + r * std::sin(t);
            y = h.y + cy + r * std::cos(t);
            z = (sp.kg > 3.0 ? 55.0 + 90.0 * a.own : 9.0 + 26.0 * a.own) + 5.0 * std::sin(g.clock * 0.13 + a.own * 30.0);
            bank = -(w > 0 ? 1 : -1) * 0.42;
            glides = std::sin(g.clock * 0.55 + a.own * 60.0) > (sp.kg > 3.0 ? -0.75 : -0.1);
        } else {
            if (h.doing != Doing::Flying) return false;
            const double late = (air_of(sp) == Air::Swirls ? 1.2 : 3.0) * a.own;
            const double t = std::clamp(h.fly_t - late, 0.0, h.fly_for);
            const double up = risen(h, t);
            if (up <= 0.0 && h.fly_t > late) return false;
            if (up <= 0.0) return false;
            const double v = kTau * h.loop / (h.fly_for / std::max(1.0, std::round(h.fly_for * fly_speed(m, sp) / (kTau * h.loop))));
            const double turn = t * v / h.loop, way = h.fly_h + turn;
            // Round a circle that starts and ends where they stood.
            const double px = h.loop * (std::cos(h.fly_h) - std::cos(way)), py = h.loop * (std::sin(way) - std::sin(h.fly_h));
            double fx, fy, fz;
            if (air_of(sp) == Air::Swirls) {
                // A cloud that stretches and folds as it turns.
                const double k = g.clock * 1.3, q = std::cbrt(a.own) * (5.0 + 1.1 * std::sqrt(h.agents.size()));
                const double az = a.seed * 0.3927, el = std::asin(std::clamp(2.0 * std::fmod(a.own * 7.13, 1.0) - 1.0, -1.0, 1.0));
                fx = q * std::cos(el) * std::cos(az) * (1.0 + 0.5 * std::sin(k * 0.7)) + 2.5 * std::sin(k + q);
                fy = q * std::cos(el) * std::sin(az) * (1.6 - 0.5 * std::sin(k * 0.7));
                fz = q * std::sin(el) * 0.6 + 3.0 * std::sin(k * 0.9 + fx * 0.12);
            } else {
                const int rank = (i + 1) / 2, wing = i % 2 ? 1 : -1;
                fx = wing * rank * m.span * 0.95 + 0.25 * std::sin(g.clock * 0.7 + a.own * 30.0);
                fy = -rank * m.span * 1.05 + 0.4 * std::sin(g.clock * 0.5 + a.own * 20.0);
                fz = 0.5 * std::sin(g.clock * 0.6 + a.own * 25.0);
                if (rank > 14) {
                    fx = wing * ((rank - 1) % 14 + 1) * m.span * 0.95;
                    fy -= 6.0 * m.span;
                }
            }
            const double c = std::cos(way), s = std::sin(way);
            x = h.x + px * 1.0 + (a.sx * (1.0 - up) + (fx * c + fy * s) * up);
            y = h.y + py * 1.0 + (a.sy * (1.0 - up) + (-fx * s + fy * c) * up);
            z = up * std::max(h.high + fz, 1.0);
            bank = 0.35 * up;
            glides = t > h.fly_for - 6.0 || (sp.kg > 1.0 && std::sin(g.clock * 0.4 + a.own * 50.0) > 0.86);
        }
        const double vx = (x - a.x) / std::max(dt, 1e-3), vy = (y - a.y) / std::max(dt, 1e-3), vz = (z - a.alt) / std::max(dt, 1e-3);
        const double v = std::hypot(vx, vy);
        if (dt > 0.0 && v > 0.5 && v < 60.0) {
            a.h = static_cast<float>(std::remainder(a.h + std::clamp(turn_to(a.h, std::atan2(vx, vy)), -4.0 * dt, 4.0 * dt), kTau));
            a.pitch += static_cast<float>((std::clamp(std::atan2(vz, v), -0.5, 0.6) - a.pitch) * std::min(dt * 3.0, 1.0));
        }
        a.bank += static_cast<float>((bank - a.bank) * std::min(dt * 2.0, 1.0));
        a.x = static_cast<float>(x);
        a.y = static_cast<float>(y);
        a.alt = static_cast<float>(z);
        a.speed = static_cast<float>(v);
        clip_to(a, m, glides ? kGlide : kFly, 0.4);
        return true;
    }
};

namespace {

uint64_t herd_key(int species, int face, int size, int i, int j) {
    return (static_cast<uint64_t>(species) << 56) | (static_cast<uint64_t>(face) << 52) | (static_cast<uint64_t>(size & 0xF) << 48) |
           (static_cast<uint64_t>(i & 0xFFFFFF) << 24) | static_cast<uint64_t>(j & 0xFFFFFF);
}
constexpr uint64_t kKeptKey = 1ull << 63;

// One square of the ground a species is shared out over, on a face of the cube cut into n by n.
struct Square {
    int f, i, j, n;
    core::Vec3 at(double a, double b) const { return core::cube_face_dir(f, ((i + a) / n) * 2.0 - 1.0, ((j + b) / n) * 2.0 - 1.0); }
    std::array<core::Vec3, 4> corners() const { return {at(0, 0), at(1, 0), at(1, 1), at(0, 1)}; }
};

int squares_across(const Tiling &t, double R_m) { return std::max(1, static_cast<int>(std::ceil(R_m * core::kPi * 0.5 / t.size_m))); }

// The herd a square may hold. Its throw of the dice comes from the planet and the square alone, so whoever asks
// finds the same one: the view as it draws them, and the flight that goes to see them.
struct Cast {
    uint64_t key = 0;
    Rng r;                 // after the throw
    double thrown = 1.0;
};

Cast cast_of(const core::Snapshot &s, int species, const Square &q) {
    Cast c;
    c.key = herd_key(species, q.f, static_cast<int>(wild::species(species).size) % 11, q.i, q.j);
    c.r = Rng{mix(c.key ^ (static_cast<uint64_t>(s.config.seed) * 0x9E3779B97F4A7C15ull))};
    c.thrown = c.r.u();
    return c;
}

// How likely the square is to hold one, by how many live in its cell. 0 where none do.
double chance_of(const core::Snapshot &s, int species, const Square &q, int cell, bool of_year) {
    const wild::Species &sp = wild::species(species);
    const wild::State &count = s.society.wildlife;
    const bool on_land = sp.medium == wild::Medium::Land;
    const auto many = [&](int c) { return on_land ? wild::density_at(count, species, c, of_year) : wild::fullness_at(count, species, c, of_year); };
    double per_km2 = many(cell);
    if (per_km2 <= 0.0 && sp.medium == wild::Medium::Sea)   // the beach of a cell of land beside the sea
        for (int e = s.grid->neighbor_begin(cell); e < s.grid->neighbor_end(cell); ++e) per_km2 = std::max(per_km2, many(s.grid->neighbor(e)));
    if (per_km2 <= 0.0) return 0.0;
    if (!on_land) return haunts(sp) * std::sqrt(per_km2);
    const double R_km = s.params.radius_km;
    const double side = core::length(q.at(1.0, 0.5) - q.at(0.0, 0.5)) * R_km, deep = core::length(q.at(0.5, 1.0) - q.at(0.5, 0.0)) * R_km;
    // The greater beasts live so thinly that a true square kilometre is mostly empty: what the
    // eye is given is two and a half times the count, alike for all of them.
    const double gain = sp.size & (wild::kMedium | wild::kLarge | wild::kHuge | wild::kFowl) ? 2.5 : 1.0;
    return std::min(0.92, per_km2 * gain * side * deep / (0.5 * (sp.band_lo + sp.band_hi)));
}

// Ice over the water, as it is drawn: from cell to cell it thins out, so a frozen neighbour counts too.
bool iced_over(const core::Snapshot &s, const std::vector<float> &ice_of, int cell) {
    if (ice_of.size() < static_cast<size_t>(s.grid->cell_count())) return false;
    float ice = ice_of[static_cast<size_t>(cell)];
    for (int e = s.grid->neighbor_begin(cell); e < s.grid->neighbor_end(cell); ++e) ice = std::max(ice, 0.4f * ice_of[static_cast<size_t>(s.grid->neighbor(e))]);
    return ice > 0.06f;
}

int number_of(const wild::Species &sp, double chance, Rng &r) {
    const int number = static_cast<int>(sp.band_lo + (sp.band_hi - sp.band_lo) * r.u() * std::min(1.0, 0.5 + chance));
    return std::clamp(number, 1, sp.size == wild::kFry ? 110 : sp.bond == wild::Bond::School ? 36 : sp.kg < 0.05 ? 130 : sp.size == wild::kFowl ? 42 : 60);
}

// A herd of the square, stood where it fits (h.set) or not at all.
void stand(const WildlifeStep &step, Herd &h, const Cast &c, int model, int species, const Square &q, double chance, int &number, Rng &r) {
    r = c.r;
    h.key = c.key;
    h.model = model;
    h.species = species;
    h.rng = c.r;
    h.chance = static_cast<float>(c.thrown);
    number = number_of(wild::species(species), chance, r);
    step.people_herd(h, number);       // (its breadth decides where it fits)
    h.set = step.place(h, q.corners().data(), tiling_of(wild::species(species)).size_m);
}

}  // namespace

}  // namespace societas_bindings

using namespace societas_bindings;

void SimCore::set_wildlife_models(const Array &models) {
    auto stage = std::make_shared<WildlifeStage>();
    stage->wild_model.fill(-1);
    stage->kept_model.fill(-1);
    for (int i = 0; i < models.size(); ++i) {
        const Dictionary d = models[i];
        Model m;
        m.species = wild::species_by_id(String(d["species"]).utf8().get_data());
        m.kept = d["kept"];
        m.tall = d["tall"];
        m.back = d["back"];
        m.length = d["long"];
        m.belly = d["belly"];
        m.span = d["span"];
        m.sideways = d["sideways"];
        m.warm = d["warm"];
        const String body = d["body"];
        m.body = body == "bird" ? Body::Bird : body == "fish" ? Body::Fish : body == "low" ? Body::Low : Body::Quad;
        const Dictionary clips = d["clips"];
        for (int c = 0; c < kClips; ++c) {
            if (!clips.has(kClipNames[c])) continue;
            const Array row = clips[kClipNames[c]];
            m.clip[c] = {static_cast<float>(row[0]), static_cast<float>(row[1]), static_cast<float>(row[2])};
        }
        const Array meshes = d["meshes"];
        for (int l = 0; l < kLods && l < meshes.size(); ++l) m.mm[l] = meshes[l];
        if (m.species >= 0) (m.kept ? stage->kept_model : stage->wild_model)[m.species] = static_cast<int>(stage->models.size());
        stage->models.push_back(std::move(m));
    }
    wildlife_stage_ = std::move(stage);
}

void SimCore::clear_wildlife() {
    if (!wildlife_stage_) return;
    wildlife_stage_->herds.clear();
    wildlife_stage_->gathered = -1e9;
    for (Model &m : wildlife_stage_->models)
        for (auto &mm : m.mm)
            if (mm.is_valid() && mm->get_instance_count() != 0) mm->set_instance_count(0);
}

PackedInt32Array SimCore::step_wildlife(double dt, const Vector3 &eye_v, const Vector3 &target, const Array &planes, double pixels, double reach,
                                        int most, const Vector3 &anchor, double exaggeration, const Vector3 &sun, bool of_year,
                                        const PackedVector3Array &sites, const PackedInt32Array &site_groups, const PackedFloat32Array &site_km) {
    PackedInt32Array counts;
    if (!wildlife_stage_) return counts;
    WildlifeStage &g = *wildlife_stage_;
    counts.resize(static_cast<int>(g.models.size()) * kLods);
    counts.fill(0);
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    std::shared_ptr<const ActiveTerrainTiles> tiles;
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        tiles = active_tiles_;
    }
    std::shared_ptr<const RiverMaskMirror> rivers;
    std::shared_ptr<const ClearanceMirror> solids;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rivers = river_mask_;
        solids = solid_clearance_;
    }
    const wild::State &count = s.society.wildlife;
    if (!s.has_planet || !s.grid || !tiles || !count.born || !count.table || s.grid_generation != g.grid_generation) {
        if (g.grid_generation != s.grid_generation) clear_wildlife();
        g.grid_generation = s.grid_generation;
        if (!count.born) return counts;
    }
    if (!tiles || !count.table || count.n.size() != count.table->who.size()) return counts;
    g.R_m = s.params.radius_km * 1000.0;
    g.exag = exaggeration;
    dt = std::clamp(dt, 0.0, 0.1);
    g.clock += dt;
    if (dt <= 0.0) g.waited += 1.0 / 60.0;
    const double looked = g.clock + g.waited;
    const double sea = s.params.ocean_level_m, scale = exaggeration / g.R_m;

    // The nearest river that has water to see: past its mouth a river is on the map, and nothing of it is drawn.
    const auto river = [&](const core::Vec3 &d) {
        if (!rivers || rivers->is_empty()) return RiverMaskMirror::NearestDirHit{};
        const RiverMaskMirror::NearestDirHit hit = rivers->nearest_dir(to_godot(d));
        return hit.past > 0.5f ? RiverMaskMirror::NearestDirHit{} : hit;
    };
    const auto spot = [&](const core::Vec3 &d, bool with_rivers) {
        Spot p;
        int f = 0;
        double u = 0.0, v = 0.0;
        core::dir_to_cube_face(d, f, u, v);
        const int32_t e = tiles->find(f, u, v);
        if (e < 0) return p;
        const auto &tile = tiles->entries[static_cast<size_t>(e)];
        p.top_m = tile->sample(u, v, sea, scale, tiles->stitches[e], &p.raw_m, tile->exaggeration == exaggeration);
        p.ready = true;
        p.wet = p.raw_m < sea;
        if (with_rivers) p.river_km = river(d).dist;
        return p;
    };
    WildlifeStep step{g, spot, river, solids.get(), to_vec(eye_v), core::normalize(to_vec(sun)), sites, site_groups, site_km};

    const core::Vec3 eye = step.eye, below = core::normalize(eye);
    // --- Who is about -------------------------------------------------------------------------------------
    if (looked - g.gathered > 0.4 || (eye_v - g.gathered_at).length() * g.R_m > 60.0) {
        g.gathered = looked;
        g.gathered_at = eye_v;
        std::unordered_set<uint64_t> here;
        const Spot ground = spot(below, false);
        const double eye_high = core::length(eye) * g.R_m - g.R_m - (ground.ready ? ground.top_m * exaggeration : 0.0);
        const core::Vec3 ahead = core::normalize(to_vec(target));
        // The land stands this high here, drawn: far above the round planet in the mountains.
        const double lifted = 1.0 + (ground.ready ? ground.top_m * scale : 0.0);
        for (int sp_i = 0; sp_i < wild::kSpecies; ++sp_i) {
            const int model = g.wild_model[sp_i];
            if (model < 0) continue;
            const wild::Species &sp = wild::species(sp_i);
            const Model &m = g.models[model];
            const Tiling t = tiling_of(sp);
            const double tall = std::max<double>({m.tall, m.span * 0.7, m.length * 0.35});
            const double see = std::min(tall * pixels / kSeenPx * reach, t.range_m * std::max(reach, 1.0));
            if (eye_high > see) continue;
            const double flat = std::sqrt(see * see - eye_high * eye_high);
            // Squares of the cube's faces. Near a seam a square belongs to the face its middle is on.
            const int n = squares_across(t, g.R_m);
            const core::Vec3 mid = core::normalize(below + (ahead - below) * std::min(1.0, 0.45 * flat / std::max(step.gap(below, ahead), 1.0)));
            int f = 0;
            double u = 0.0, v = 0.0;
            core::dir_to_cube_face(mid, f, u, v);
            const int ci = static_cast<int>((u * 0.5 + 0.5) * n), cj = static_cast<int>((v * 0.5 + 0.5) * n);
            const int far = static_cast<int>(std::ceil(flat / t.size_m)) + 1;
            for (int i = std::max(0, ci - far); i <= std::min(n - 1, ci + far); ++i)
                for (int j = std::max(0, cj - far); j <= std::min(n - 1, cj + far); ++j) {
                    const Square q{f, i, j, n};
                    const core::Vec3 centre = q.at(0.5, 0.5);
                    const double gap = core::length(centre * lifted - eye) * g.R_m;
                    if (gap > see + t.size_m * 0.7) continue;
                    const int cell = s.grid->cell_at(centre);
                    const double chance = chance_of(s, sp_i, q, cell, of_year);
                    if (chance <= 0.0) continue;
                    if (sp.medium != wild::Medium::Land && iced_over(s, ice_to_, cell)) continue;
                    const Cast c = cast_of(s, sp_i, q);
                    const auto was = g.herds.find(c.key);
                    const bool stays = was != g.herds.end() && !was->second.leaving;
                    if (c.thrown > chance * (stays ? 1.3 : 1.0)) continue;
                    here.insert(c.key);
                    if (was != g.herds.end()) {
                        was->second.leaving = false;
                        if (was->second.set || looked < was->second.retry) continue;
                    }
                    Herd &h = g.herds[c.key];
                    int number = 0;
                    Rng r;
                    stand(step, h, c, model, sp_i, q, chance, number, r);
                    if (!h.set) {
                        h.retry = looked + 3.0 + 4.0 * r.u();
                        h.agents.clear();
                        continue;
                    }
                    h.h = r.u() * kTau;
                    h.x = h.y = 0.0;
                    step.people_herd(h, number);
                    h.left = r.u() * 20.0;
                    h.doing = core::dot(h.home, step.sun) < -0.06 && r.u() < 0.7 ? Doing::Resting : Doing::Feeding;
                }
        }
        // The animals people keep.
        for (int i = 0; i < sites.size() && i < site_groups.size() && i < site_km.size(); ++i) {
            const core::Vec3 site = core::normalize(to_vec(sites[i]));
            if (core::length(site * lifted - eye) * g.R_m > 2300.0 * std::max(reach, 1.0)) continue;
            const wild::Folk *folk = count.of(site_groups[i]);
            if (!folk) continue;
            for (const wild::Keep &k : folk->keeps) {
                if (k.stock <= 0.05f || k.bond < wild::kTamed) continue;
                const int model = k.bond >= 1.0f && g.kept_model[k.species] >= 0 ? g.kept_model[k.species] : g.wild_model[k.species];
                if (model < 0) continue;
                const uint64_t key = kKeptKey | (static_cast<uint64_t>(k.species) << 40) | static_cast<uint32_t>(site_groups[i]);
                here.insert(key);
                const auto was = g.herds.find(key);
                if (was != g.herds.end()) {
                    was->second.leaving = was->second.model != model && was->second.set;
                    if (was->second.set || looked < was->second.retry) continue;
                }
                const wild::Species &sp = wild::species(k.species);
                Herd &h = g.herds[key];
                h.key = key;
                h.model = model;
                h.species = k.species;
                h.group = site_groups[i];
                h.rng = Rng{mix(key ^ static_cast<uint64_t>(s.config.seed))};
                const double full = sp.size == wild::kFowl ? 16.0 : sp.bond == wild::Bond::Pack ? 6.0 : sp.size == wild::kMedium ? 22.0 : 12.0;
                const int number = std::clamp(static_cast<int>(std::lround(full * (0.25 + 0.75 * k.stock) * (k.bond >= 1.0f ? 1.0 : 0.3))), 1, 30);
                step.people_herd(h, number);
                h.set = step.place_kept(h, site, 1000.0 * site_km[i]);
                if (!h.set) {
                    h.retry = looked + 4.0;
                    h.agents.clear();
                    continue;
                }
                h.left = h.rng.u() * 20.0;
            }
        }
        for (auto it = g.herds.begin(); it != g.herds.end();) {
            Herd &h = it->second;
            if (!here.count(it->first)) h.leaving = true;
            if (h.leaving && (h.shown <= 0.0f || !h.set)) it = g.herds.erase(it);
            else ++it;
        }
    }

    // --- What they do, and how it looks ----------------------------------------------------------------------
    for (Model &m : g.models)
        for (auto &o : m.out) o.clear();
    std::vector<Plane> frustum;
    for (int i = 0; i < planes.size(); ++i) frustum.push_back(planes[i]);
    std::vector<Herd *> order;
    for (auto &[key, h] : g.herds) {
        if (!h.set) continue;
        h.gap_m = core::length(step.dir(h, h.x, h.y) * core::length(eye) - eye) * g.R_m;
        order.push_back(&h);
    }
    std::sort(order.begin(), order.end(), [](const Herd *a, const Herd *b) { return a->gap_m != b->gap_m ? a->gap_m < b->gap_m : a->key < b->key; });
    const core::Vec3 from = to_vec(anchor);
    int drawn = 0;
    for (Herd *hp : order) {
        Herd &h = *hp;
        Model &m = g.models[h.model];
        const wild::Species &sp = wild::species(h.species);
        // With time stopped (dt 0) nothing fades: what comes into view is there.
        h.shown = dt > 0.0 ? std::clamp(h.shown + static_cast<float>(h.leaving ? -dt / 1.5 : dt / 1.2), 0.0f, 1.0f)
                           : (h.leaving ? 0.0f : 1.0f);
        if (h.leaving && h.shown <= 0.0f) continue;
        step.herd_step(h, dt);
        const Vector3 middle = to_godot(step.dir(h, h.x, h.y) * (1.0 + (spot(step.dir(h, h.x, h.y), false).top_m) * scale));
        const double wide = (h.spread * 1.4 + (h.doing == Doing::Flying || air_of(sp) == Air::Soars ? 2.0 * h.loop + 160.0 : 12.0)) / g.R_m;
        bool seen = drawn < most;
        for (const Plane &p : frustum)
            if (p.distance_to(middle) > wide) seen = false;
        for (int i = 0; i < static_cast<int>(h.agents.size()); ++i) {
            Agent &a = h.agents[i];
            const bool flying = m.span > 0.0f && m.clip[kFly].row >= 0.0f && step.fly(h, a, i, m, dt);
            if (!flying) {
                if (a.alt > 0.0f) {               // down again: it takes up its place from here
                    a.alt = 0.0f;
                    a.speed = 0.0f;
                }
                a.pitch *= static_cast<float>(1.0 - std::min(dt * 4.0, 1.0));
                a.bank *= static_cast<float>(1.0 - std::min(dt * 4.0, 1.0));
                step.walk(h, a, m, dt);
            }
            const auto &c = m.clip[a.clip];
            const double beat = c.stride > 0.0f && a.speed > 0.0f ? a.speed / (c.stride * a.size) : (c.stride > 0.0f ? 0.4 : 1.0) / std::max(c.seconds, 0.05f);
            a.phase = static_cast<float>(std::fmod(a.phase + dt * beat * (a.clip == kFly ? 0.94 + 0.12 * a.own : 1.0), 1.0));
            if (a.blend > 0.0f) a.blend = std::max(0.0f, a.blend - static_cast<float>(dt / a.blend_s));
            if (!seen || drawn >= most) continue;

            const core::Vec3 d = step.dir(h, a.x, a.y);
            const Spot p = spot(d, false);
            if (!p.ready) continue;
            const double top = p.top_m * exaggeration;          // m, as drawn
            const double away = core::length(d * (1.0 + (top + a.alt) / g.R_m) - eye) * g.R_m;
            const double tall = std::max<double>(m.tall, flying ? m.span * 0.35 : m.length * 0.35) * a.size;
            const double px = tall * pixels / std::max(away, 1.0);
            const double faint = smooth((px * (flying ? 2.0 : 1.0) - kSeenPx) / kSeenPx);   // a flock is seen by its wings
            if (faint <= 0.0) continue;
            // The land's lean under it.
            const core::Vec3 east = h.east, north = h.north;
            const double sh = std::sin(a.h), ch = std::cos(a.h);
            const core::Vec3 up = d;
            core::Vec3 fwd = core::normalize(east * sh + north * ch - up * core::dot(east * sh + north * ch, up));
            const core::Vec3 right = core::cross(fwd, up);
            double pitch = a.pitch, roll = a.bank, lift = a.alt;
            if (!flying && !h.afloat) {
                a.look -= static_cast<float>(dt);
                const double half = std::max(m.length * 0.36 * a.size, 0.15);
                if (a.look <= 0.0f || !a.on) {
                    a.look = 0.16f;
                    const Spot under = spot(d, true);
                    const bool wades = std::string(sp.id) == "stiltwader";
                    const double in_it = under.wet ? 1.0 : std::clamp(-under.river_km * 1000.0 / 2.5, 0.0, 1.0);
                    a.sinks = static_cast<float>(wades ? 0.35 * in_it : m.body == Body::Bird ? 0.3 * in_it : in_it);
                    const Spot pf = spot(core::normalize(d + fwd * (half / g.R_m)), false), pb = spot(core::normalize(d - fwd * (half / g.R_m)), false);
                    const Spot pr = spot(core::normalize(d + right * (half * 0.5 / g.R_m)), false), pl = spot(core::normalize(d - right * (half * 0.5 / g.R_m)), false);
                    if (pf.ready && pb.ready && pr.ready && pl.ready) {
                        const float f1 = static_cast<float>(std::clamp((pf.top_m - pb.top_m) * exaggeration / (2.0 * half), -1.2, 1.2));
                        const float r1 = static_cast<float>(std::clamp((pr.top_m - pl.top_m) * exaggeration / half, -0.8, 0.8));
                        a.slope_f = a.on ? a.slope_f + (f1 - a.slope_f) * 0.6f : f1;
                        a.slope_r = a.on ? a.slope_r + (r1 - a.slope_r) * 0.6f : r1;
                        a.on = true;
                    }
                }
                pitch += std::atan(a.slope_f) * (m.body == Body::Bird ? 0.25 : 1.0);
                roll += std::atan(a.slope_r) * (m.body == Body::Low ? 1.0 : m.body == Body::Bird ? 0.0 : 0.45);
                if (m.body == Body::Quad) lift -= std::abs(a.slope_r) * 0.55 * 0.12 * m.back * a.size;   // the lower feet reach the ground
            }
            a.deep += static_cast<float>(std::clamp<double>(a.sinks - a.deep, -0.8 * dt, 0.8 * dt));
            if (a.deep > 0.0f && !flying && !h.afloat) lift -= 0.56 * m.back * a.size * a.deep;   // crossing water, it is in it
            Vector3 stretch(a.size, a.size, a.size);
            if (h.afloat) {
                if (m.body == Body::Fish && m.warm) {
                    // Breathers roll through the surface, and now and then clear it.
                    a.leap -= static_cast<float>(dt);
                    if (a.leap < -1.25f) a.leap = static_cast<float>(4.0 + 11.0 * std::fmod(a.own * 7.7 + g.clock * 0.13, 1.0));
                    if (a.leap < 0.0f) {
                        const double t = -a.leap / 1.25;
                        lift = -0.3 + 4.0 * t * (1.0 - t) * 1.7;
                        pitch = std::atan((1.0 - 2.0 * t) * 1.5);
                    } else {
                        const double w = g.clock * 1.1 + a.own * kTau;
                        lift = -0.33 + 0.24 * std::sin(w);
                        pitch = 0.20 * std::cos(w);
                    }
                } else if (m.body == Body::Fish) {
                    stretch.y *= 0.10f;                         // seen from above, just under the skin of the water
                    lift = 0.05 + 0.02 * a.own;
                } else if (m.body == Body::Bird) {
                    lift = -0.22 * m.back * a.size + 0.012 * std::sin(g.clock * 1.4 + a.own * 30.0);
                } else {
                    lift = -0.56 * m.back * a.size;             // to the shoulder
                }
            }
            const double cp = std::cos(pitch), spn = std::sin(pitch), cr = std::cos(roll), sr = std::sin(roll);
            const core::Vec3 f2 = fwd * cp + up * spn, u2 = up * cp - fwd * spn;
            const core::Vec3 r3 = right * cr + u2 * sr, u3 = u2 * cr - right * sr;
            const core::Vec3 at = d * (1.0 + top / g.R_m) + up * (lift / g.R_m) - from;
            const double unit = 1.0 / g.R_m;
            // A crab's own front is to its side as it goes.
            const core::Vec3 bx = m.sideways ? f2 : r3, bz = m.sideways ? r3 * 1.0 : f2 * -1.0;
            const auto emit = [&](int lod, double shown) {
                std::vector<float> &o = m.out[lod];
                const double sx = unit * stretch.x, sy = unit * stretch.y, sz = unit * stretch.z;
                const auto at_row = [&](const Vector3 &x, const Vector3 &y, const Vector3 &z, const Vector3 &w, int r) {
                    o.push_back(x[r]);
                    o.push_back(y[r]);
                    o.push_back(z[r]);
                    o.push_back(w[r]);
                };
                const Vector3 x = to_godot(bx * sx), y = to_godot(u3 * sy), z = to_godot(bz * sz), w = to_godot(at);
                for (int r = 0; r < 3; ++r) at_row(x, y, z, w, r);
                o.push_back(c.row + std::min(a.phase, 0.99999f) * kFramesAClip);
                o.push_back(m.clip[a.was].row + std::min(a.was_phase, 0.99999f) * kFramesAClip);
                o.push_back(static_cast<float>(smooth(a.blend)));
                o.push_back(static_cast<float>((shown < 0 ? -1.0 : 1.0) * (a.seed + std::min(std::abs(shown), 0.995))));
            };
            const double much = h.shown * faint;
            const auto between = [&](double edge) { return smooth((px / edge - (1.0 - kLodBand)) / (2.0 * kLodBand)); };
            const double near0 = between(kLod0Px), near1 = between(kLod1Px);
            if (near0 > 0.0) emit(0, near0 * much);
            if (near0 < 1.0 && near1 > 0.0) emit(1, near0 > 0.0 ? -(1.0 - near0) * much : near1 * much);
            if (near1 < 1.0) emit(2, near1 > 0.0 ? -(1.0 - near1) * much : much);
            ++drawn;
        }
    }
    int32_t *w = counts.ptrw();
    for (size_t i = 0; i < g.models.size(); ++i)
        for (int l = 0; l < kLods; ++l) {
            Model &m = g.models[i];
            const int n = static_cast<int>(m.out[l].size() / 16);
            w[i * kLods + l] = n;
            const Ref<MultiMesh> &mm = m.mm[l];
            if (mm.is_null() || mm->get_mesh().is_null()) continue;
            // Room is kept in steps, so a herd walking in and out of view does not make the buffer again.
            const int room = n == 0 ? 0 : std::max(16, (n + 31) / 32 * 32);
            if (n == 0) {
                if (mm->get_visible_instance_count() != 0) mm->set_visible_instance_count(0);
                continue;
            }
            if (mm->get_instance_count() < room || mm->get_instance_count() > 4 * room) mm->set_instance_count(room);
            const int64_t size = static_cast<int64_t>(mm->get_instance_count()) * 16;
            if (m.sent[l].size() != size) m.sent[l].resize(size);
            std::copy(m.out[l].begin(), m.out[l].end(), m.sent[l].ptrw());
            mm->set_buffer(m.sent[l]);
            mm->set_visible_instance_count(n);
        }
    return counts;
}

// The herds that stand about the camera now: for tests, films and the pointer.
Array SimCore::wildlife_shown() const {
    Array out;
    if (!wildlife_stage_) return out;
    static const char *doing[] = {"feeding", "moving", "resting", "fleeing", "flying", "stalking", "chasing"};
    for (const auto &[key, h] : wildlife_stage_->herds) {
        if (!h.set || h.shown <= 0.0f || h.agents.empty()) continue;
        const double R = wildlife_stage_->R_m;
        Dictionary d;
        d["species"] = String(wild::species(h.species).id);
        d["index"] = h.species;
        d["kept"] = wildlife_stage_->models[h.model].kept;
        d["group"] = h.group;
        d["count"] = static_cast<int>(h.agents.size());
        // Its middle, or in the air the middle of the flock.
        double x = h.x, y = h.y, high = 0.0;
        if (h.doing == Doing::Flying) {
            x = y = 0.0;
            for (const Agent &a : h.agents) {
                x += a.x / static_cast<double>(h.agents.size());
                y += a.y / static_cast<double>(h.agents.size());
                high += a.alt / static_cast<double>(h.agents.size());
            }
        }
        d["high_m"] = high;
        d["direction"] = to_godot(core::normalize(h.home + h.east * (x / R) + h.north * (y / R)));
        d["doing"] = doing[static_cast<int>(h.doing)];
        d["afloat"] = h.afloat;
        d["spread_m"] = h.spread;
        d["gap_m"] = h.gap_m;
        out.push_back(d);
    }
    return out;
}

int SimCore::wildlife_index(const String &species) const { return wild::species_by_id(species.utf8().get_data()); }

// Where the most of a species live, no two places within 400 km of one another.
PackedVector3Array SimCore::wildlife_range(const String &species, int most) const {
    PackedVector3Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const wild::State &st = snap->society.wildlife;
    const int i = wild::species_by_id(species.utf8().get_data());
    if (i < 0 || !snap->has_planet || !snap->grid || !st.born || !st.table) return out;
    std::vector<std::pair<double, int>> by;
    for (int c = 0; c < snap->grid->cell_count(); ++c)
        if (const double d = wild::density_at(st, i, c); d > 0.0) by.push_back({d, -c});
    std::sort(by.rbegin(), by.rend());
    std::vector<core::Vec3> taken;
    for (const auto &[d, c] : by) {
        if (static_cast<int>(taken.size()) >= most) break;
        const core::Vec3 at = snap->grid->center(-c);
        if (std::all_of(taken.begin(), taken.end(), [&](const core::Vec3 &o) { return core::length(o - at) * snap->params.radius_km > 400.0; })) taken.push_back(at);
    }
    for (const core::Vec3 &at : taken) out.push_back(to_godot(at));
    return out;
}

int SimCore::wildlife_kinds() const { return wild::kSpecies; }

// The places nearest to one where a species lives in some number, the nearest first, 60 km or more apart.
PackedVector3Array SimCore::wildlife_near(int species, const Vector3 &direction, int most) const {
    PackedVector3Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const wild::State &st = snap->society.wildlife;
    if (species < 0 || species >= wild::kSpecies || !snap->has_planet || !snap->grid || !st.born || !st.table) return out;
    const core::Vec3 from = core::normalize(to_vec(direction));
    std::vector<std::pair<double, int>> by;
    for (int c = 0; c < snap->grid->cell_count(); ++c)
        if (wild::fullness_at(st, species, c) > 0.08) by.push_back({core::length(snap->grid->center(c) - from), c});
    std::sort(by.begin(), by.end());
    std::vector<core::Vec3> taken;
    for (const auto &[off, c] : by) {
        if (static_cast<int>(taken.size()) >= most) break;
        const core::Vec3 at = snap->grid->center(c);
        if (std::any_of(taken.begin(), taken.end(), [&](const core::Vec3 &o) { return core::length(o - at) * snap->params.radius_km < 60.0; })) continue;
        taken.push_back(at);
        out.push_back(to_godot(at));
    }
    return out;
}

// Where to look for a species about a place: dry land for one of the land, else the nearest water (or shore) it
// lives by, with the rivers as far as they are drawn. ZERO where there is none within 120 km.
Vector3 SimCore::wildlife_ground(int species, const Vector3 &direction) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (species < 0 || species >= wild::kSpecies || !snap->has_planet || !snap->grid) return Vector3();
    const wild::Species &sp = wild::species(species);
    std::shared_ptr<const RiverMaskMirror> rivers;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rivers = river_mask_;
    }
    const core::DrawnLand land = drawn_land(*snap, nullptr);
    const double R = snap->params.radius_km;
    Herd f;
    WildlifeStep::frame(f, to_vec(direction));
    const auto at = [&](double way, double km) { return core::normalize(f.home + (f.east * std::sin(way) + f.north * std::cos(way)) * (km / R)); };
    const bool by_land = sp.medium == wild::Medium::Land;
    double best = 1e9;
    core::Vec3 found;
    if (sp.medium == wild::Medium::Fresh && rivers) {
        const double need = std::string(sp.id) == "wallower" ? 0.010 : swims(sp) ? 0.005 : 0.003;
        const Vector3 from = to_godot(f.home);
        for (const RiverMaskMirror::Segment &seg : rivers->segments) {
            const Vector3 mid = (seg.a + seg.b).normalized();
            const double km = mid.distance_to(from) * R;
            // A broad reach is worth going farther for.
            const double half = 0.5 * (seg.half_km.x + seg.half_km.y);
            double far = km - 200.0 * std::min(half, 0.1);
            if (half < need || km > 120.0 || far >= best || seg.past.x + seg.past.y > 0.0f) continue;
            const core::Vec3 d = to_vec(mid);
            if (wild::density_at(snap->society.wildlife, species, snap->grid->cell_at(d)) <= 0.0) far += 300.0;
            if (far >= best || (!swims(sp) && land.wet(d))) continue;   // (a river goes on through a lake, where it has no banks)
            best = far;
            found = d;
        }
        if (best < 1e8) return to_godot(found);
    }
    const bool wet_here = land.wet(f.home);
    if (by_land ? !wet_here : swims(sp) && wet_here) return to_godot(f.home);
    for (int k = 0; k < 24; ++k) {
        const double way = k * kTau / 24.0;
        for (double km = 0.5; km < std::min(best, 120.0); km += 0.5 + km * 0.05) {
            const core::Vec3 d = at(way, km);
            if (land.wet(d) == wet_here) continue;
            core::Vec3 a = at(way, km - 0.5 - km * 0.05), b = d;
            for (int i = 0; i < 12; ++i) {
                const core::Vec3 mid = core::normalize(a + b);
                (land.wet(mid) == wet_here ? a : b) = mid;
            }
            best = km;
            // A little way in for those that swim or walk, the water's edge for the rest.
            found = by_land || swims(sp) ? core::normalize(b + core::normalize(b - f.home) * (0.35 / R)) : b;
            break;
        }
    }
    return best < 1e8 ? to_godot(found) : Vector3();
}

// The nearest herd to that ground, looked for by the rule that draws them: ZERO if none stands about there.
// `exaggeration` is the relief's as drawn close up.
Vector3 SimCore::wildlife_spot(int species, const Vector3 &direction, double exaggeration) const {
    const Vector3 ground = wildlife_ground(species, direction);
    if (ground == Vector3() || !wildlife_stage_ || wildlife_stage_->wild_model[species] < 0) return ground;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.society.wildlife.born || !s.society.wildlife.table) return Vector3();
    std::shared_ptr<const RiverMaskMirror> rivers;
    PackedVector3Array sites;
    PackedInt32Array site_groups;
    PackedFloat32Array site_km;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rivers = river_mask_;
    }
    {
        std::lock_guard<std::mutex> lock(settle_mu_);
        for (const auto &[id, site] : village_site_overrides_)
            if (site.distance_to(ground) * s.params.radius_km < 60.0) {
                sites.push_back(site);
                site_groups.push_back(id);
                site_km.push_back(0.3f);
            }
    }
    WildlifeStage &g = *wildlife_stage_;
    const double was_R = g.R_m, was_exag = g.exag;
    g.R_m = s.params.radius_km * 1000.0;
    g.exag = exaggeration;
    const core::DrawnLand land = drawn_land(s, rivers.get());
    const auto river = [&](const core::Vec3 &d) {
        if (!rivers || rivers->is_empty()) return RiverMaskMirror::NearestDirHit{};
        const RiverMaskMirror::NearestDirHit hit = rivers->nearest_dir(to_godot(d));
        return hit.past > 0.5f ? RiverMaskMirror::NearestDirHit{} : hit;
    };
    const auto spot = [&](const core::Vec3 &d, bool with_rivers) {
        Spot p;
        const core::DrawnLand::Ground at = land.at(d);
        p.top_m = at.surface_m;
        p.raw_m = at.height_m;
        p.ready = true;
        p.wet = land.wet(d);
        if (with_rivers) p.river_km = river(d).dist;
        return p;
    };
    const WildlifeStep step{g, spot, river, nullptr, to_vec(ground), to_vec(ground), sites, site_groups, site_km};
    const Tiling t = tiling_of(wild::species(species));
    const int n = squares_across(t, g.R_m), far = static_cast<int>(std::min(60000.0 / t.size_m, 80.0));
    int f = 0;
    double u = 0.0, v = 0.0;
    core::dir_to_cube_face(to_vec(ground), f, u, v);
    const int ci = static_cast<int>((u * 0.5 + 0.5) * n), cj = static_cast<int>((v * 0.5 + 0.5) * n);
    Vector3 found;
    int tried = 0;
    for (int ring = 0; ring <= far && found == Vector3() && tried < 60; ++ring)
        for (int i = ci - ring; i <= ci + ring && found == Vector3(); ++i)
            for (int j = cj - ring; j <= cj + ring; j += (i == ci - ring || i == ci + ring || ring == 0) ? 1 : 2 * ring) {
                if (i < 0 || j < 0 || i >= n || j >= n) continue;
                const Square q{f, i, j, n};
                const Cast c = cast_of(s, species, q);
                if (c.thrown > 0.92) continue;
                const int cell = s.grid->cell_at(q.at(0.5, 0.5));
                const double chance = chance_of(s, species, q, cell, false);
                if (c.thrown > chance || (wild::species(species).medium != wild::Medium::Land && iced_over(s, ice_to_, cell))) continue;
                Herd h;
                int number = 0;
                Rng r;
                stand(step, h, c, g.wild_model[species], species, q, chance, number, r);
                ++tried;
                if (!h.set) continue;
                found = to_godot(h.home);
                break;
            }
    g.R_m = was_R;
    g.exag = was_exag;
    return found;
}

// What lives at a place, most of it first: [species id, name, animals a km2, share of what the place could hold].
Array SimCore::wildlife_at(const Vector3 &direction) const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const wild::State &st = snap->society.wildlife;
    if (!snap->has_planet || !snap->grid || !st.born || !st.table) return out;
    const int cell = snap->grid->cell_at(core::normalize(to_vec(direction)));
    std::vector<std::pair<double, int>> by;
    for (int i = 0; i < wild::kSpecies; ++i)
        if (const double d = wild::density_at(st, i, cell); d > 0.0) by.push_back({d * std::pow(wild::species(i).kg, 0.75), i});
    std::sort(by.rbegin(), by.rend());
    for (const auto &[w, i] : by) {
        Dictionary d;
        d["species"] = String(wild::species(i).id);
        d["index"] = i;
        d["name"] = String::utf8(wild::species(i).plural);
        d["per_km2"] = wild::density_at(st, i, cell);
        d["full"] = wild::fullness_at(st, i, cell);
        out.push_back(d);
    }
    return out;
}

namespace {

// What a domestic animal is kept for.
PackedStringArray kept_for(const wild::Species &sp) {
    static const std::pair<uint16_t, const char *> kFor[] = {{wild::kMeat, "meat"}, {wild::kMilk, "milk"}, {wild::kWool, "wool"}, {wild::kHide, "hides"},
        {wild::kEggs, "eggs"}, {wild::kPull, "pulling"}, {wild::kCarry, "carrying"}, {wild::kRide, "riding"}, {wild::kGuard, "guarding"}, {wild::kHunt, "hunting"},
        {wild::kCompany, "company"}};
    PackedStringArray out;
    for (const auto &[bit, word] : kFor)
        if (sp.services & bit) out.push_back(word);
    return out;
}

// How it lives, for the pages.
String way_of_life(const wild::Species &sp) {
    static const char *together[] = {"They live alone", "They live in pairs", "They live in families", "They live in herds", "They hunt in packs", "They live in flocks",
                                     "They swim in schools", "They live in colonies"};
    String out = together[static_cast<int>(sp.bond)];
    if (sp.bond == wild::Bond::Pack && sp.medium == wild::Medium::Sea) out = "They live in pods";
    if (sp.band_hi > 2) out += String(" of up to ") + String::num_int64(sp.band_hi);
    if (sp.migrant) out += ", and move with the seasons";
    return out + String(".");
}

}  // namespace

Dictionary SimCore::wildlife_info(int i) const {
    Dictionary d;
    if (i < 0 || i >= wild::kSpecies) return d;
    const wild::Species &sp = wild::species(i);
    d["id"] = String(sp.id);
    d["name"] = String::utf8(sp.name);
    d["plural"] = String::utf8(sp.plural);
    d["about"] = String::utf8(sp.about);
    d["kg"] = sp.kg;
    d["can_be_kept"] = sp.docile > 0.0f;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const wild::State &st = snap->society.wildlife;
    d["index"] = i;
    d["medium"] = static_cast<int>(sp.medium);
    d["tameable"] = sp.tameable;
    d["gives"] = kept_for(sp);
    d["life"] = way_of_life(sp);
    if (st.born && st.table) d["total"] = st.total(i);
    for (const wild::Loss &l : st.losses)
        if (l.species == i) {
            d["lost"] = l.years;
            d["lost_why"] = String::utf8(wild::cause_words(l.cause));
        }
    Array lines;  // the domestic lines, in the order they were bred
    for (const wild::Lineage &l : st.lines) {
        if (l.species != i) continue;
        Dictionary o;
        o["name"] = String::utf8(l.name.c_str());
        o["parent"] = l.parent >= 0 ? String::utf8(st.lines[static_cast<size_t>(l.parent)].name.c_str()) : String();
        o["people"] = l.people;
        o["group"] = l.group;
        o["since"] = l.years;
        o["ended"] = l.ended;
        o["places"] = l.places;
        lines.push_back(o);
    }
    d["lines"] = lines;
    return d;
}

Array SimCore::wildlife_kept(int group) const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const wild::State &st = snap->society.wildlife;
    const wild::Folk *f = st.of(group);
    if (!f) return out;
    const core::Group *g = nullptr;
    for (const core::Group &o : snap->society.groups)
        if (o.id == group) g = &o;
    for (const wild::Keep &k : f->keeps) {
        const wild::Species &sp = wild::species(k.species);
        Dictionary d;
        d["index"] = k.species;
        d["species"] = String(sp.id);
        d["name"] = String::utf8(wild::called(st, g ? g->people : -1, k.species).c_str());
        d["plain"] = String::utf8(sp.plural);
        d["bond"] = k.bond;
        d["stock"] = k.stock;
        d["lean"] = k.lean;
        d["tame"] = k.bond >= wild::kTamed;
        d["bred"] = k.bond >= 1.0f;
        d["line"] = k.line >= 0 && static_cast<size_t>(k.line) < st.lines.size() ? String::utf8(st.lines[static_cast<size_t>(k.line)].name.c_str()) : String();
        d["gives"] = k.bond >= 1.0f ? kept_for(sp) : PackedStringArray();
        out.push_back(d);
    }
    return out;
}

Array SimCore::wildlife_lore(int people) const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const wild::State &st = snap->society.wildlife;
    for (const wild::Lore &l : st.lore) {
        if (l.people != people || l.heed < wild::Heed::Tracked) continue;
        const wild::Species &sp = wild::species(l.species);
        Dictionary d;
        d["index"] = static_cast<int>(l.species);
        d["species"] = String(sp.id);
        d["plain"] = String::utf8(sp.plural);
        d["word"] = String::utf8(l.name.c_str());
        d["named"] = l.heed == wild::Heed::Named;
        d["regard"] = static_cast<int>(l.regard);
        d["regard_words"] = String::utf8(wild::regard_words(l.regard));
        d["from"] = l.from;
        d["gone"] = l.gone;
        d["since"] = l.since;
        d["about"] = String::utf8(sp.about);
        out.push_back(d);
    }
    return out;
}
