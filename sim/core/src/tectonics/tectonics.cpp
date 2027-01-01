#include "societas/tectonics/tectonics.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <map>
#include <mutex>
#include <queue>

#include "societas/grid/grid_mapping.h"
#include "societas/util/noise.h"
#include "societas/planet/planet.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"

namespace societas {

namespace {

constexpr float kNoUp = -12000.0f;   // no pull up: below any ground
constexpr float kNoDown = 12000.0f;  // no pull down: above any ground
constexpr double kSpanM = 4000.0;    // a target falls this far below (or above) its height at its edges
constexpr double kMinWeight = 0.1;

double gauss(double d, double at, double width) {
    const double x = (d - at) / width;
    return std::exp(-0.5 * x * x);
}

Vec3 tangent_toward(const Vec3 &from, const Vec3 &to) {
    const Vec3 t = to - from * dot(from, to);
    const double l = length(t);
    return l > 1e-12 ? t / l : Vec3{0.0, 0.0, 0.0};
}

// Turns `dir` by `angle` radians about `axis` (unit vectors).
Vec3 rotate(const Vec3 &dir, const Vec3 &axis, double angle) {
    const double c = std::cos(angle), s = std::sin(angle);
    return dir * c + cross(axis, dir) * s + axis * (dot(axis, dir) * (1.0 - c));
}

double unit_hash(uint64_t k) {
    uint64_t s = hash64(k);
    return static_cast<double>(splitmix64(s) >> 11) * (1.0 / 9007199254740992.0);
}

// The mapping between a display grid and a plate grid, built once per pair of levels.
const GridMapping &mapping_for(int fine_level, int coarse_level) {
    static std::mutex mutex;
    static std::map<std::pair<int, int>, std::unique_ptr<GridMapping>> cache;
    std::lock_guard<std::mutex> lock(mutex);
    auto &slot = cache[{fine_level, coarse_level}];
    if (!slot) slot = std::make_unique<GridMapping>(HexGrid::get(fine_level), HexGrid::get(coarse_level));
    return *slot;
}

// Each plate cell's height: the display cell at its centre.
std::vector<float> plate_heights(const HexGrid &plates, const HexGrid &display, const std::vector<float> &elevation) {
    std::vector<float> h(plates.cell_count());
    if (display.level() == plates.level()) {
        for (int c = 0; c < plates.cell_count(); ++c) h[c] = elevation[c];
        return h;
    }
    const GridMapping &m = mapping_for(display.level(), plates.level());
    m.restrict_mean(elevation.data(), h.data());
    return h;
}

// Multi-source shortest paths over a grid (km), out to `max_km`. With
// `same_plate`, paths never cross from one plate to another.
void spread(const HexGrid &g, double radius_km, const std::vector<int32_t> &sources, double max_km,
            const std::vector<uint8_t> *same_plate, std::vector<float> &dist, std::vector<int32_t> &from) {
    const int n = g.cell_count();
    dist.assign(n, std::numeric_limits<float>::infinity());
    from.assign(n, -1);
    using Item = std::pair<double, int32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    for (const int32_t s : sources) {
        dist[s] = 0.0f;
        from[s] = s;
        open.push({0.0, s});
    }
    while (!open.empty()) {
        const auto [d, c] = open.top();
        open.pop();
        if (d > dist[c]) continue;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const int k = g.neighbor(e);
            if (same_plate && (*same_plate)[k] != (*same_plate)[c]) continue;
            const double nd = d + g.neighbor_distance(e) * radius_km;
            if (nd > max_km || nd >= dist[k]) continue;
            dist[k] = static_cast<float>(nd);
            from[k] = from[c];
            // Queue exactly the stored distance. A double rounded down on
            // storage otherwise looks stale on pop and stops a whole path.
            open.push({dist[k], k});
        }
    }
}

double rate_factor(double mm) { return std::clamp(std::fabs(mm) / tectonics::kRefRateMm, 0.3, 2.0); }

}  // namespace

// --- Names ----------------------------------------------------------------------------------

const char *boundary_name(Boundary b) {
    switch (b) {
        case Boundary::Ridge: return "a mid-ocean ridge";
        case Boundary::Rift: return "a rift";
        case Boundary::IslandArc: return "an island arc";
        case Boundary::Margin: return "an ocean diving under the land";
        case Boundary::Collision: return "a collision of continents";
        case Boundary::Transform: return "a transform fault";
        default: return "a quiet plate edge";
    }
}

bool converging(Boundary b) { return b == Boundary::IslandArc || b == Boundary::Margin || b == Boundary::Collision; }

const char *volcano_kind_name(VolcanoKind k) {
    switch (k) {
        case VolcanoKind::Rift: return "a rift volcano";
        case VolcanoKind::Hotspot: return "a hotspot volcano";
        default: return "an arc volcano";
    }
}

// --- State ----------------------------------------------------------------------------------

bool TectonicState::valid() const {
    if (level < 0 || plates.empty()) return false;
    const size_t n = static_cast<size_t>(HexGrid::cell_count_for_level(level));
    if (plate.size() != n || continental.size() != n) return false;
    const uint8_t top = *std::max_element(plate.begin(), plate.end());
    return top < plates.size();
}

bool TectonicState::operator==(const TectonicState &o) const {
    if (level != o.level || plate != o.plate || continental != o.continental || plates.size() != o.plates.size() ||
        hotspots.size() != o.hotspots.size() || crust_years != o.crust_years || uplift_years != o.uplift_years)
        return false;
    for (size_t i = 0; i < plates.size(); ++i)
        if (plates[i].spin.x != o.plates[i].spin.x || plates[i].spin.y != o.plates[i].spin.y ||
            plates[i].spin.z != o.plates[i].spin.z)
            return false;
    for (size_t i = 0; i < hotspots.size(); ++i)
        if (hotspots[i].at.x != o.hotspots[i].at.x || hotspots[i].at.y != o.hotspots[i].at.y ||
            hotspots[i].at.z != o.hotspots[i].at.z)
            return false;
    return true;
}

void TectonicState::save(ByteWriter &w) const {
    w.put(level);
    w.put_array(plate);
    w.put_array(continental);
    w.put(static_cast<uint32_t>(plates.size()));
    for (const Plate &p : plates) {
        w.put(p.spin.x);
        w.put(p.spin.y);
        w.put(p.spin.z);
    }
    w.put(static_cast<uint32_t>(hotspots.size()));
    for (const Hotspot &h : hotspots) {
        w.put(h.at.x);
        w.put(h.at.y);
        w.put(h.at.z);
    }
    w.put(crust_years);
    w.put(uplift_years);
}

bool TectonicState::load(ByteReader &r) {
    TectonicState s;
    if (!r.get(s.level) || s.level < -1 || s.level > tectonics::kPlateLevel) return false;
    const size_t n = s.level >= 0 ? static_cast<size_t>(HexGrid::cell_count_for_level(s.level)) : 0;
    if (!r.get_array(s.plate, n) || !r.get_array(s.continental, n)) return false;
    uint32_t count = 0;
    if (!r.get(count) || count > static_cast<uint32_t>(tectonics::kMaxPlates)) return false;
    s.plates.resize(count);
    for (Plate &p : s.plates) {
        if (!r.get(p.spin.x) || !r.get(p.spin.y) || !r.get(p.spin.z)) return false;
        if (!std::isfinite(p.spin.x) || !std::isfinite(p.spin.y) || !std::isfinite(p.spin.z) || length(p.spin) > 1.0)
            return false;
    }
    if (!r.get(count) || count > static_cast<uint32_t>(tectonics::kMaxHotspots)) return false;
    s.hotspots.resize(count);
    for (Hotspot &h : s.hotspots) {
        if (!r.get(h.at.x) || !r.get(h.at.y) || !r.get(h.at.z)) return false;
        const double l = length(h.at);
        if (!std::isfinite(l) || l < 0.5 || l > 1.5) return false;
        h.at = normalize(h.at);
    }
    if (!r.get(s.crust_years) || !r.get(s.uplift_years) || !std::isfinite(s.crust_years) ||
        !std::isfinite(s.uplift_years))
        return false;
    if (s.level >= 0) {
        if (s.plate.size() != n || s.continental.size() != n || s.plates.empty()) return false;
        for (const uint8_t p : s.plate)
            if (p >= s.plates.size()) return false;
        for (const uint8_t c : s.continental)
            if (c > 1) return false;
    } else if (!s.plate.empty() || !s.plates.empty()) {
        return false;
    }
    *this = std::move(s);
    return true;
}

Vec3 plate_velocity(const Plate &p, const Vec3 &dir, double radius_km) { return cross(p.spin, dir) * radius_km; }

Vec3 spin_toward(const Vec3 &dir, const Vec3 &toward, double rate_mm, double radius_km) {
    const Vec3 t = tangent_toward(dir, toward);
    return cross(dir, t) * (rate_mm / radius_km);
}

int plate_level_for(int display_level) { return std::min(tectonics::kPlateLevel, display_level); }

// --- New plates -----------------------------------------------------------------------------

void read_crust(TectonicState &s, const HexGrid &display, const std::vector<float> &elevation, double sea_m) {
    if (s.level < 0) return;
    const auto pg = HexGrid::get(s.level);
    const std::vector<float> h = plate_heights(*pg, display, elevation);
    s.continental.assign(pg->cell_count(), 0);
    for (int c = 0; c < pg->cell_count(); ++c) s.continental[c] = h[c] > sea_m + tectonics::kContinentalM ? 1 : 0;
}

TectonicState seed_plates(const HexGrid &display, const std::vector<float> &elevation, double sea_m, uint64_t seed,
                          double radius_km) {
    TectonicState s;
    s.level = plate_level_for(display.level());
    const auto pg = HexGrid::get(s.level);
    const HexGrid &g = *pg;
    const int n = g.cell_count();
    const std::vector<float> h = plate_heights(g, display, elevation);
    Rng rng(hash64(seed ^ 0x7EC7031C5ull));
    const double scale = radius_km / 6371.0;
    const int count = std::clamp(static_cast<int>(std::lround(11.0 * scale * scale)), 5, 16);
    // Seeds spread over the sphere.
    std::vector<int32_t> seeds;
    const double spacing = 0.8 * std::sqrt(4.0 * kPi / count);
    for (int tries = 0; static_cast<int>(seeds.size()) < count && tries < 4000; ++tries) {
        const int c = static_cast<int>(rng.below(static_cast<uint32_t>(n)));
        bool ok = true;
        for (const int32_t o : seeds) ok = ok && angle_between(g.center(c), g.center(o)) >= spacing;
        if (ok) seeds.push_back(c);
    }
    while (static_cast<int>(seeds.size()) < tectonics::kMinPlates) seeds.push_back(static_cast<int32_t>(seeds.size()) * (n / 3));
    // Plates grow from their seeds; fronts are slow through mountains, so the
    // edges settle in the ranges already standing.
    GradientNoise noise(hash64(seed ^ 0x9A7E5ull));
    std::vector<double> cost(n);
    for (int c = 0; c < n; ++c) {
        const double rel = h[c] - sea_m;
        const double mount = std::clamp((rel - 700.0) / 2500.0, 0.0, 1.0);
        const double wobble = 0.5 + 0.5 * noise.fbm(g.center(c) * 3.0, 3);
        cost[c] = (1.0 + 4.0 * mount) * (0.7 + 0.6 * wobble);
    }
    std::vector<double> dist(n, std::numeric_limits<double>::infinity());
    s.plate.assign(n, 0);
    using Item = std::pair<double, int32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    for (size_t i = 0; i < seeds.size(); ++i) {
        dist[seeds[i]] = 0.0;
        s.plate[seeds[i]] = static_cast<uint8_t>(i);
        open.push({0.0, seeds[i]});
    }
    while (!open.empty()) {
        const auto [d, c] = open.top();
        open.pop();
        if (d > dist[c]) continue;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const int k = g.neighbor(e);
            const double nd = d + g.neighbor_distance(e) * 0.5 * (cost[c] + cost[k]);
            if (nd >= dist[k]) continue;
            dist[k] = nd;
            s.plate[k] = s.plate[c];
            open.push({nd, k});
        }
    }
    s.plates.resize(seeds.size());
    read_crust(s, display, elevation, sea_m);
    // Motions fitted to the land: ranges on converging edges, deep ocean on
    // ridges, quiet edges inside continents. Each plate tries candidate
    // motions in turn, keeping the best given the others.
    struct Edge {
        int32_t a, b;
        Vec3 mid, normal;  // from a toward b
        double want;       // + wants closing, - wants opening
        double quiet;      // wants little motion across
    };
    std::vector<Edge> edges;
    std::vector<std::vector<int32_t>> touching(seeds.size());
    for (int c = 0; c < n; ++c) {
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const int k = g.neighbor(e);
            if (k <= c || s.plate[k] == s.plate[c]) continue;
            Edge ed;
            ed.a = c;
            ed.b = k;
            ed.mid = normalize(g.center(c) + g.center(k));
            ed.normal = tangent_toward(ed.mid, g.center(k));
            const double relief = std::max(h[c], h[k]) - sea_m;
            const bool deep = h[c] < sea_m - 3000.0 && h[k] < sea_m - 3000.0;
            ed.want = relief > 1000.0 ? std::clamp((relief - 1000.0) / 2000.0, 0.3, 1.0) : deep ? -0.6 : 0.0;
            ed.quiet = (!deep && relief <= 1000.0 && s.continental[c] && s.continental[k]) ? 0.4 : 0.0;
            touching[s.plate[c]].push_back(static_cast<int32_t>(edges.size()));
            touching[s.plate[k]].push_back(static_cast<int32_t>(edges.size()));
            edges.push_back(ed);
        }
    }
    constexpr int kCandidates = 32;
    std::vector<std::array<Vec3, kCandidates>> candidates(seeds.size());
    for (auto &list : candidates) {
        for (Vec3 &spin : list) {
            Vec3 axis{rng.uniform(-1.0, 1.0), rng.uniform(-1.0, 1.0), rng.uniform(-1.0, 1.0)};
            if (length(axis) < 1e-6) axis = {0.0, 0.0, 1.0};
            spin = normalize(axis) * (rng.uniform(20.0, 70.0) / radius_km);
        }
    }
    for (size_t p = 0; p < seeds.size(); ++p) s.plates[p].spin = candidates[p][0];
    auto edge_score = [&](const Edge &ed) {
        const Vec3 rel = cross(s.plates[s.plate[ed.b]].spin - s.plates[s.plate[ed.a]].spin, ed.mid) * radius_km;
        const double closing = -dot(rel, ed.normal);
        return ed.want * closing - ed.quiet * std::fabs(closing);
    };
    for (int sweep = 0; sweep < 4; ++sweep) {
        for (size_t p = 0; p < seeds.size(); ++p) {
            Vec3 best = s.plates[p].spin;
            double best_score = -std::numeric_limits<double>::infinity();
            for (int i = -1; i < kCandidates; ++i) {
                s.plates[p].spin = i < 0 ? best : candidates[p][i];
                double total = 0.0;
                for (const int32_t e : touching[p]) total += edge_score(edges[e]);
                if (total > best_score + 1e-9) {
                    best_score = total;
                    best = s.plates[p].spin;
                }
            }
            s.plates[p].spin = best;
        }
    }
    return s;
}

void resample_plates(TectonicState &s, int level) {
    if (s.level < 0 || s.level == level) return;
    const auto from = HexGrid::get(s.level);
    const auto to = HexGrid::get(level);
    std::vector<uint8_t> plate(to->cell_count()), cont(to->cell_count());
    for (int c = 0; c < to->cell_count(); ++c) {
        const int f = from->cell_at(to->center(c));
        plate[c] = s.plate[f];
        cont[c] = s.continental[f];
    }
    s.plate = std::move(plate);
    s.continental = std::move(cont);
    s.level = level;
}

// --- The field ------------------------------------------------------------------------------

TectonicField derive_field(const TectonicState &s, double radius_km, uint64_t seed) {
    TectonicField f;
    if (!s.valid()) return f;
    f.grid = HexGrid::get(s.level);
    f.radius_km = radius_km;
    const HexGrid &g = *f.grid;
    const int n = g.cell_count();
    f.boundary.assign(n, 0);
    f.closing_mm.assign(n, 0.0f);
    f.sliding_mm.assign(n, 0.0f);
    f.upper.assign(n, 0);
    f.across.assign(n, -1);
    // The boundaries: each cell beside another plate, by how the two move.
    std::vector<int32_t> sources;
    for (int c = 0; c < n; ++c) {
        const int p = s.plate[c];
        double best = -1.0;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const int k = g.neighbor(e);
            const int q = s.plate[k];
            if (q == p) continue;
            const Vec3 at = g.center(c);
            const Vec3 rel = cross(s.plates[q].spin - s.plates[p].spin, at) * radius_km;
            const Vec3 nrm = tangent_toward(at, g.center(k));
            const double closing = -dot(rel, nrm);
            const double sliding = length(rel - nrm * dot(rel, nrm));
            const double speed = length(rel);
            if (speed <= best) continue;
            best = speed;
            f.across[c] = q;
            f.closing_mm[c] = static_cast<float>(closing);
            f.sliding_mm[c] = static_cast<float>(sliding);
            Boundary kind = Boundary::None;
            const bool cc = s.continental[c] != 0, ck = s.continental[k] != 0;
            if (speed < tectonics::kQuietRateMm) {
                kind = Boundary::None;
            } else if (sliding > tectonics::kTransformRatio * std::fabs(closing)) {
                kind = Boundary::Transform;
            } else if (closing > 0.0) {
                if (cc && ck) {
                    kind = Boundary::Collision;
                } else if (cc || ck) {
                    kind = Boundary::Margin;
                    f.upper[c] = cc ? 1 : 0;
                } else {
                    kind = Boundary::IslandArc;
                    // One ocean plate dives under the other, the same one all along the edge.
                    const uint64_t pair = static_cast<uint64_t>(std::min(p, q)) * 64u + static_cast<uint64_t>(std::max(p, q));
                    const int under = (hash64(seed ^ pair) & 1u) ? std::min(p, q) : std::max(p, q);
                    f.upper[c] = p == under ? 0 : 1;
                }
            } else {
                kind = (cc || ck) ? Boundary::Rift : Boundary::Ridge;
            }
            f.boundary[c] = static_cast<uint8_t>(kind);
        }
        if (f.boundary[c] != 0) sources.push_back(c);
    }
    spread(g, radius_km, sources, 900.0, &s.plate, f.near_km, f.near_cell);
    // The land's targets and the earthquakes, from the nearest boundary on the cell's own plate.
    f.up_w.assign(n, 0.0f);
    f.up_h.assign(n, kNoUp);
    f.down_w.assign(n, 0.0f);
    f.down_h.assign(n, kNoDown);
    f.speed.assign(n, 0.0f);
    f.quake.assign(n, 0.0f);
    auto pull_up = [&](int c, double w, double h, double speed) {
        if (w < kMinWeight) return;
        const double target = h - (1.0 - w) * kSpanM;
        if (target > f.up_h[c]) {
            f.up_h[c] = static_cast<float>(target);
            f.up_w[c] = static_cast<float>(w);
        }
        f.speed[c] = std::max(f.speed[c], static_cast<float>(speed));
    };
    auto pull_down = [&](int c, double w, double h, double speed) {
        if (w < kMinWeight) return;
        const double target = h + (1.0 - w) * kSpanM;
        if (target < f.down_h[c]) {
            f.down_h[c] = static_cast<float>(target);
            f.down_w[c] = static_cast<float>(w);
        }
        f.speed[c] = std::max(f.speed[c], static_cast<float>(speed));
    };
    using namespace tectonics;
    for (int c = 0; c < n; ++c) {
        const int b = f.near_cell[c];
        if (b < 0) continue;
        const double d = f.near_km[c];
        const Boundary kind = static_cast<Boundary>(f.boundary[b]);
        const double closing = f.closing_mm[b];
        const double fr = rate_factor(closing);
        const double speed = kUpliftMPerMyr * fr;
        switch (kind) {
            case Boundary::Margin:
                if (f.upper[b]) pull_up(c, gauss(d, kMarginRangeAtKm, kMarginRangeWidthKm), kMarginRangeM, speed);
                else pull_down(c, gauss(d, kTrenchAtKm, kTrenchWidthKm), kTrenchM, speed);
                break;
            case Boundary::IslandArc:
                if (f.upper[b]) pull_up(c, gauss(d, kArcAtKm, kArcWidthKm), kArcM, speed);
                else pull_down(c, gauss(d, kTrenchAtKm, kTrenchWidthKm), kTrenchM, speed);
                break;
            case Boundary::Ridge:
                pull_up(c, gauss(d, 0.0, kRidgeWidthKm), kRidgeM, speed);
                break;
            case Boundary::Rift:
                pull_down(c, gauss(d, 0.0, kRiftWidthKm), kRiftM, speed);
                break;
            default:
                break;
        }
        double kf = 0.0;
        switch (kind) {
            case Boundary::Margin: kf = 1.0; break;
            case Boundary::Transform: kf = 1.0; break;
            case Boundary::Collision: kf = 0.9; break;
            case Boundary::IslandArc: kf = 0.9; break;
            case Boundary::Rift: kf = 0.55; break;
            case Boundary::Ridge: kf = 0.3; break;
            default: kf = 0.0; break;
        }
        const double moving = std::hypot(static_cast<double>(f.closing_mm[b]), static_cast<double>(f.sliding_mm[b]));
        f.quake[c] = static_cast<float>(std::min(1.0, kf * std::exp(-d / kQuakeFalloffKm) *
                                                          std::clamp(moving / kRefRateMm, 0.4, 1.3)));
    }
    // Compression extends inland even where a short sliding segment is
    // closer than the collision. Keep the local fault and its hazard intact.
    std::vector<int32_t> collisions, source;
    for (int c : sources)
        if (static_cast<Boundary>(f.boundary[c]) == Boundary::Collision) collisions.push_back(c);
    if (!collisions.empty()) {
        std::vector<float> distance;
        spread(g, radius_km, collisions, 3.0 * kCollisionWidthKm, &s.plate, distance, source);
        // Diffuse compression across the belt before sampling it on the
        // fine grid. This removes the repeating steps of the hex seam.
        std::vector<double> pressure(n), next(n);
        for (int i = 0; i < n; ++i)
            if (source[i] >= 0 && s.continental[i])
                pressure[i] = gauss(distance[i], 0.0, kCollisionWidthKm) * rate_factor(f.closing_mm[source[i]]);
        for (int pass = 0; pass < 4; ++pass) {
            for (int i = 0; i < n; ++i) {
                if (source[i] < 0 || !s.continental[i]) continue;
                double sum = 2.0 * pressure[i];
                for (int e = g.neighbor_begin(i); e < g.neighbor_end(i); ++e)
                    sum += pressure[g.neighbor(e)];
                next[i] = sum / (2 + g.neighbor_count(i));
            }
            pressure.swap(next);
        }
        const GradientNoise folds(hash64(seed ^ 0x37AB5ull));
        for (int i = 0; i < n; ++i) {
            if (pressure[i] <= 0.0) continue;
            const double variation = folds.fbm(g.center(i) * 7.0, 3);
            const double rate = pressure[i] * std::clamp(1.0 + variation, 0.5, 1.5);
            const double w = std::min(1.0, rate / 1.25);
            pull_up(i, w, kCollisionM * w, kUpliftMPerMyr * rate);
        }
    }
    // Plumes: a shield where the plume is, and older, lower ones downstream of the plate's motion.
    std::vector<uint32_t> bfs_stamp(static_cast<size_t>(n), 0);
    uint32_t bfs_gen = 0;
    std::vector<int32_t> bfs_queue;
    bfs_queue.reserve(128);
    auto for_each_within = [&](const Vec3 &pos, double cos_reach, auto &&fn) {
        const int start = g.cell_at(pos);
        ++bfs_gen;
        if (bfs_gen == 0) {
            std::fill(bfs_stamp.begin(), bfs_stamp.end(), 0);
            bfs_gen = 1;
        }
        bfs_queue.assign(1, start);
        bfs_stamp[static_cast<size_t>(start)] = bfs_gen;
        for (size_t qi = 0; qi < bfs_queue.size(); ++qi) {
            const int c = bfs_queue[qi];
            const double dd = dot(g.center(c), pos);
            if (dd < cos_reach && qi > 0) continue;
            if (dd >= cos_reach) fn(c, dd);
            for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
                const int nb = g.neighbor(e);
                if (bfs_stamp[static_cast<size_t>(nb)] != bfs_gen && dot(g.center(nb), pos) >= cos_reach) {
                    bfs_stamp[static_cast<size_t>(nb)] = bfs_gen;
                    bfs_queue.push_back(nb);
                }
            }
        }
    };
    for (const Hotspot &hs : s.hotspots) {
        const int at_cell = g.cell_at(hs.at);
        const Plate &p = s.plates[s.plate[at_cell]];
        const Vec3 v = plate_velocity(p, hs.at, radius_km);
        const double v_len = length(v);
        for (int k = 0; k <= kHotspotChain; ++k) {
            Vec3 pos = hs.at;
            if (k > 0 && v_len > 1e-6) {
                const Vec3 axis = normalize(cross(hs.at, v));
                pos = normalize(rotate(hs.at, axis, -v_len * k * kHotspotChainMyr / radius_km));
            }
            const double height = kHotspotM * std::pow(kHotspotFade, k);
            const double reach = std::cos(std::min(kPi, 3.0 * kHotspotWidthKm / radius_km));
            for_each_within(pos, reach, [&](int c, double dd) {
                const double d = std::acos(std::clamp(dd, -1.0, 1.0)) * radius_km;
                pull_up(c, gauss(d, 0.0, kHotspotWidthKm), height, kUpliftMPerMyr * (k == 0 ? 1.0 : 0.6));
            });
        }
    }
    // Volcanoes: along the overriding side of a subduction edge, in rifts, and over each plume.
    {
        struct Candidate {
            double order;
            int32_t cell;
            VolcanoKind kind;
            double spacing;
        };
        std::vector<Candidate> cands;
        for (int c = 0; c < n; ++c) {
            const int b = f.near_cell[c];
            if (b < 0) continue;
            const Boundary kind = static_cast<Boundary>(f.boundary[b]);
            const double d = f.near_km[c];
            const double order = unit_hash(seed ^ (0xF17Eull << 32) ^ static_cast<uint64_t>(c));
            if ((kind == Boundary::Margin || kind == Boundary::IslandArc) && f.upper[b] && d >= kArcVolcanoFromKm &&
                d <= kArcVolcanoToKm)
                cands.push_back({order, c, VolcanoKind::Arc, kArcSpacingKm});
            else if (kind == Boundary::Rift && d <= kRiftVolcanoKm)
                cands.push_back({order + 1.0, c, VolcanoKind::Rift, kRiftSpacingKm});
        }
        std::sort(cands.begin(), cands.end(), [](const Candidate &a, const Candidate &b) {
            return a.order != b.order ? a.order < b.order : a.cell < b.cell;
        });
        std::vector<Candidate> chosen;
        for (const Hotspot &hs : s.hotspots) chosen.push_back({-1.0, g.cell_at(hs.at), VolcanoKind::Hotspot, 200.0});
        for (const Candidate &cd : cands) {
            bool ok = true;
            for (const Candidate &o : chosen) {
                const double km = angle_between(g.center(cd.cell), g.center(o.cell)) * radius_km;
                if (km < std::min(cd.spacing, o.spacing)) {
                    ok = false;
                    break;
                }
            }
            if (ok) chosen.push_back(cd);
        }
        for (const Candidate &cd : chosen) {
            Volcano v;
            v.id = static_cast<int32_t>(f.volcanoes.size());
            v.cell = cd.cell;
            v.at = g.center(cd.cell);
            v.kind = cd.kind;
            const int b = f.near_cell[cd.cell];
            const double fr = b >= 0 ? rate_factor(f.closing_mm[b]) : 1.0;
            switch (cd.kind) {
                case VolcanoKind::Arc:
                    v.interval_years = 2200.0 / std::clamp(fr, 0.5, 1.5);
                    v.great_share = 0.3;
                    v.reach_km = 35.0;
                    v.ash_km = 120.0;
                    break;
                case VolcanoKind::Rift:
                    v.interval_years = 3000.0;
                    v.great_share = 0.1;
                    v.reach_km = 25.0;
                    v.ash_km = 80.0;
                    break;
                case VolcanoKind::Hotspot:
                    v.interval_years = 1500.0;
                    v.great_share = 0.05;
                    v.reach_km = 20.0;
                    v.ash_km = 60.0;
                    break;
            }
            f.volcanoes.push_back(v);
        }
    }
    // Volcanic hazard and volcanic soil, falling off from each volcano.
    f.volcanic.assign(n, 0.0f);
    f.soil.assign(n, 0.0f);
    for (const Volcano &v : f.volcanoes) {
        const double reach = std::cos(std::min(kPi, std::max(kVolcanoReachKm, kSoilReachKm) / radius_km));
        const double vk = v.kind == VolcanoKind::Arc ? 1.0 : v.kind == VolcanoKind::Rift ? 0.75 : 0.6;
        const double sk = v.kind == VolcanoKind::Rift ? 0.8 : 1.0;
        for_each_within(v.at, reach, [&](int c, double dd) {
            const double d = std::acos(std::clamp(dd, -1.0, 1.0)) * radius_km;
            f.volcanic[c] = std::max(f.volcanic[c], static_cast<float>(vk * std::max(0.0, 1.0 - d / kVolcanoReachKm)));
            f.soil[c] = std::max(f.soil[c], static_cast<float>(sk * std::max(0.0, 1.0 - d / kSoilReachKm)));
        });
    }
    // Faults: each boundary cut into segments, counted once (from the lower plate's side).
    {
        std::vector<std::pair<double, int32_t>> order;
        for (int c = 0; c < n; ++c) {
            const Boundary kind = static_cast<Boundary>(f.boundary[c]);
            if (kind == Boundary::None || f.across[c] < s.plate[c]) continue;
            order.push_back({unit_hash(seed ^ (0xFA17ull << 32) ^ static_cast<uint64_t>(c)), c});
        }
        std::sort(order.begin(), order.end());
        // Group boundary cells by (plate, across) preserving exact `order` sequence inside each bucket.
        std::vector<uint64_t> bucket_keys;
        std::vector<std::vector<int32_t>> buckets;
        auto bucket_of = [&](int32_t p, int32_t q) -> std::vector<int32_t> & {
            const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(p)) << 32) | static_cast<uint32_t>(q);
            for (size_t bi = 0; bi < bucket_keys.size(); ++bi)
                if (bucket_keys[bi] == key) return buckets[bi];
            bucket_keys.push_back(key);
            buckets.emplace_back();
            return buckets.back();
        };
        for (const auto &[o, c] : order) {
            (void)o;
            bucket_of(s.plate[c], f.across[c]).push_back(c);
        }
        std::vector<uint8_t> taken(n, 0);
        const double half = std::cos(std::min(kPi, 0.5 * kSegmentKm / radius_km));
        for (const auto &[o, start] : order) {
            (void)o;
            if (taken[start]) continue;
            Fault fl;
            std::array<int, kBoundaryKinds> votes{};
            Vec3 sum{0.0, 0.0, 0.0};
            double rate = 0.0;
            const auto &bcells = bucket_of(s.plate[start], f.across[start]);
            for (const int32_t c : bcells) {
                if (taken[c]) continue;
                if (dot(g.center(c), g.center(start)) < half) continue;
                taken[c] = 1;
                fl.cells.push_back(c);
                fl.points.push_back(g.center(c));
                ++votes[f.boundary[c]];
                sum = sum + g.center(c);
                rate += std::hypot(static_cast<double>(f.closing_mm[c]), static_cast<double>(f.sliding_mm[c]));
            }
            fl.id = static_cast<int32_t>(f.faults.size());
            fl.at = normalize(sum);
            fl.kind = static_cast<Boundary>(std::max_element(votes.begin(), votes.end()) - votes.begin());
            fl.rate_mm = rate / static_cast<double>(fl.cells.size());
            fl.length_km = static_cast<double>(fl.cells.size()) * 1.07 * std::sqrt(4.0 * kPi / n) * radius_km;
            double base = 600.0;
            switch (fl.kind) {
                case Boundary::Transform: base = 500.0; fl.reach_km = 110.0; break;
                case Boundary::Margin: base = 380.0; fl.reach_km = 160.0; break;
                case Boundary::IslandArc: base = 420.0; fl.reach_km = 130.0; break;
                case Boundary::Collision: base = 700.0; fl.reach_km = 150.0; break;
                case Boundary::Rift: base = 1500.0; fl.reach_km = 70.0; break;
                default: base = 800.0; fl.reach_km = 50.0; break;
            }
            fl.interval_years = base * std::clamp(kRefRateMm / std::max(fl.rate_mm, 5.0), 0.5, 2.0);
            f.faults.push_back(std::move(fl));
        }
    }
    return f;
}

// --- Edits ------------------------------------------------------------------------------------

bool push_plate(TectonicState &s, const Vec3 &at, const Vec3 &toward, double rate_mm, double radius_km,
                std::string &why) {
    if (!s.valid()) {
        why = "No plates yet.";
        return false;
    }
    const Vec3 a = normalize(at);
    const Vec3 t = tangent_toward(a, normalize(toward));
    if (length(t) < 0.5 || angle_between(a, normalize(toward)) < 1e-4) {
        why = "Drag the plate the way it should move.";
        return false;
    }
    const int c = HexGrid::get(s.level)->cell_at(a);
    const double rate = std::clamp(rate_mm, tectonics::kMinRateMm, tectonics::kMaxRateMm);
    s.plates[s.plate[c]].spin = spin_toward(a, a + t, rate, radius_km);
    return true;
}

bool split_plate(TectonicState &s, const Vec3 &a_in, const Vec3 &b_in, double radius_km, std::string &why) {
    if (!s.valid()) {
        why = "No plates yet.";
        return false;
    }
    if (static_cast<int>(s.plates.size()) >= tectonics::kMaxPlates) {
        why = "The crust holds " + std::to_string(tectonics::kMaxPlates) + " plates at most: weld two first.";
        return false;
    }
    const Vec3 a = normalize(a_in), b = normalize(b_in);
    const Vec3 axis = cross(a, b);
    if (length(axis) < 0.01) {
        why = "Drag a longer line across the plate.";
        return false;
    }
    const Vec3 nrm = normalize(axis);
    const auto g = HexGrid::get(s.level);
    const int p = s.plate[g->cell_at(a)];
    std::vector<int32_t> left;
    int total = 0;
    for (int c = 0; c < g->cell_count(); ++c) {
        if (s.plate[c] != p) continue;
        ++total;
        if (dot(g->center(c), nrm) > 0.0) left.push_back(c);
    }
    const int min_part = std::max(8, total / 20);
    if (static_cast<int>(left.size()) < min_part || total - static_cast<int>(left.size()) < min_part) {
        why = "The line must cut the plate into two sizeable parts.";
        return false;
    }
    const uint8_t q = static_cast<uint8_t>(s.plates.size());
    for (const int32_t c : left) s.plate[c] = q;
    // The new plate pulls away from the cut: a rift on land, a ridge at sea.
    Plate np = s.plates[p];
    const Vec3 mid = normalize(a + b);
    np.spin = np.spin + spin_toward(mid, mid + nrm, 30.0, radius_km);
    s.plates.push_back(np);
    return true;
}

bool weld_plates(TectonicState &s, const Vec3 &at, std::string &why) {
    if (!s.valid()) {
        why = "No plates yet.";
        return false;
    }
    if (static_cast<int>(s.plates.size()) <= tectonics::kMinPlates) {
        why = "The crust needs at least " + std::to_string(tectonics::kMinPlates) + " plates.";
        return false;
    }
    const auto g = HexGrid::get(s.level);
    const int start = g->cell_at(normalize(at));
    const int p = s.plate[start];
    // The nearest other plate, by a walk out from the place.
    std::vector<uint8_t> seen(g->cell_count(), 0);
    std::vector<int32_t> frontier{start};
    seen[start] = 1;
    int q = -1;
    for (size_t i = 0; i < frontier.size() && q < 0; ++i) {
        const int c = frontier[i];
        for (int e = g->neighbor_begin(c); e < g->neighbor_end(c) && q < 0; ++e) {
            const int k = g->neighbor(e);
            if (seen[k]) continue;
            seen[k] = 1;
            if (s.plate[k] != p) q = s.plate[k];
            else frontier.push_back(k);
        }
    }
    if (q < 0) {
        why = "No other plate borders this one.";
        return false;
    }
    // The plate under the pointer keeps its motion; the other joins it.
    for (uint8_t &v : s.plate) {
        if (v == q) v = static_cast<uint8_t>(p);
        if (v > q) --v;
    }
    s.plates.erase(s.plates.begin() + q);
    return true;
}

bool toggle_hotspot(TectonicState &s, const Vec3 &at, double radius_km, std::string &why) {
    const Vec3 a = normalize(at);
    for (size_t i = 0; i < s.hotspots.size(); ++i) {
        if (angle_between(s.hotspots[i].at, a) * radius_km < 400.0) {
            s.hotspots.erase(s.hotspots.begin() + static_cast<long>(i));
            return true;
        }
    }
    if (static_cast<int>(s.hotspots.size()) >= tectonics::kMaxHotspots) {
        why = "At most " + std::to_string(tectonics::kMaxHotspots) + " mantle plumes: click one to remove it.";
        return false;
    }
    s.hotspots.push_back({a});
    return true;
}

// --- The land, while time runs ---------------------------------------------------------------

void drift_plates(TectonicState &s, const HexGrid &display, std::vector<float> &height, double radius_km,
                  double sea_m, double myr) {
    const auto coarse = HexGrid::get(s.level);
    const auto &mapping = mapping_for(display.level(), s.level);
    const auto old = s.plate;
    std::vector<uint32_t> claims(old.size(), 0);
    // Trace each destination back along each plate's Euler rotation.
    // Prefer continental crust. Resolve ties by stable plate order.
    auto origin = [&](const Vec3 &at, int p) {
        const double speed = length(s.plates[p].spin);
        if (speed < 1e-12) return at;
        return rotate(at, normalize(s.plates[p].spin), -myr * speed);
    };
    parallel_for(coarse->cell_count(), 16, [&](int begin, int end) {
        for (int i = begin; i < end; ++i) {
            int winner = -1;
            for (int p = 0; p < static_cast<int>(s.plates.size()); ++p) {
                const int j = coarse->cell_at(origin(coarse->center(i), p));
                if (old[j] != p) continue;
                claims[i] |= 1u << p;
                if (winner < 0 || s.continental[j]) winner = p;
            }
            if (winner >= 0) s.plate[i] = static_cast<uint8_t>(winner);
        }
    });
    const auto previous = height;
    const auto limits = relief_limits(radius_km);
    std::vector<uint8_t> collision(display.cell_count());
    parallel_for(display.cell_count(), 16, [&](int begin, int end) {
        for (int i = begin; i < end; ++i) {
            const int p = mapping.parent(i);
            uint32_t candidates = claims[p];
            for (int e = coarse->neighbor_begin(p); e < coarse->neighbor_end(p); ++e)
                candidates |= claims[coarse->neighbor(e)];
            collision[i] = (candidates & (candidates - 1)) != 0;
            // The higher surface overrides at a collision. Test each
            // fine sample against its source plate to avoid a stepped rim.
            float top = static_cast<float>(limits.clamp(sea_m - 2400.0));
            bool covered = false;
            for (int k = 0; candidates; ++k, candidates >>= 1) {
                if (!(candidates & 1u)) continue;
                const int j = display.cell_at(origin(display.center(i), k));
                if (old[mapping.parent(j)] != k) continue;
                if (!covered || previous[j] > top) top = previous[j];
                covered = true;
            }
            height[i] = top;
        }
    });
    // Spread the relief step where overriding sheets meet across the
    // width of one plate cell. Leave coasts and plate interiors alone.
    std::vector<float> smooth = height;
    for (int pass = 0; pass < 6; ++pass) {
        parallel_for(display.cell_count(), 16, [&](int begin, int end) {
            for (int i = begin; i < end; ++i) {
                if (!collision[i] || height[i] <= sea_m) continue;
                double sum = height[i] * 2.0;
                int count = 2;
                for (int e = display.neighbor_begin(i); e < display.neighbor_end(i); ++e) {
                    const int j = display.neighbor(e);
                    if (height[j] <= sea_m) continue;
                    sum += height[j];
                    ++count;
                }
                smooth[i] = static_cast<float>(sum / count);
            }
        });
        height.swap(smooth);
    }
    // A completely subducted plate must not occupy an editing slot.
    for (int p = static_cast<int>(s.plates.size()) - 1; p >= 0 && s.plates.size() > tectonics::kMinPlates; --p) {
        if (std::find(s.plate.begin(), s.plate.end(), p) != s.plate.end()) continue;
        s.plates.erase(s.plates.begin() + p);
        for (auto &id : s.plate)
            if (id > p) --id;
    }
}

UpliftMap build_uplift(const TectonicField &f, const HexGrid &display, uint64_t seed) {
    UpliftMap u;
    if (!f.ready()) return u;
    const int n = display.cell_count();
    u.up_h.resize(n);
    u.down_h.resize(n);
    u.speed.resize(n);
    if (display.level() == f.grid->level()) {
        for (int c = 0; c < n; ++c) {
            u.up_h[c] = f.up_h[c];
            u.down_h[c] = f.down_h[c];
            u.speed[c] = f.speed[c];
        }
    } else {
        const GridMapping &m = mapping_for(display.level(), f.grid->level());
        m.interpolate(f.up_h.data(), u.up_h.data());
        m.interpolate(f.down_h.data(), u.down_h.data());
        m.interpolate(f.speed.data(), u.speed.data());
    }
    // Ranges and arcs are not smooth swells: fractal relief breaks them into
    // peaks and passes, and an arc into islands.
    const GradientNoise noise(hash64(seed ^ 0x0F06EA5ull));
    parallel_for(n, 16, [&](int begin, int end) {
        for (int c = begin; c < end; ++c) {
            float &t = u.up_h[c];
            if (t <= -2500.0f) continue;
            const double r = noise.fbm(display.center(c) * 18.0, 4);
            // The same rock texture that sets peaks and passes also
            // varies how fast they rise, before the target is reached.
            if (t > 0.0f && u.down_h[c] == kNoDown)
                u.speed[c] *= static_cast<float>(std::clamp(1.0 + 1.6 * r, 0.35, 1.65));
            t = static_cast<float>(t + r * (500.0 + 0.3 * std::max(0.0, static_cast<double>(t))));
        }
    });
    return u;
}

int apply_uplift(const UpliftMap &u, std::vector<float> &elevation, double sea_m, double years, double min_m,
                 double max_m) {
    if (!u.ready() || years <= 0.0) return 0;
    const double myr = years * 1e-6;
    int changed = 0;
    const int n = static_cast<int>(std::min(elevation.size(), u.speed.size()));
    for (int c = 0; c < n; ++c) {
        const double step = u.speed[c] * myr;
        if (step <= 0.0) continue;
        const double h = elevation[c];
        const double up = sea_m + u.up_h[c], down = sea_m + u.down_h[c];
        double next = h;
        // Where a rising and a sinking margin overlap, the rise wins: without that the ground there
        // would climb and drop by turns for as long as time ran.
        if (h < up) next = std::min(up, h + step);
        else if (h > std::max(up, down)) next = std::max(std::max(up, down), h - step);
        next = std::clamp(next, min_m, max_m);
        if (next != h) {
            elevation[c] = static_cast<float>(next);
            ++changed;
        }
    }
    return changed;
}

// --- Reading the ground -------------------------------------------------------------------------

namespace {
std::string compass_word(const Vec3 &at, const Vec3 &v) {
    const Vec3 up{0.0, 0.0, 1.0};
    Vec3 north = up - at * dot(at, up);
    if (length(north) < 1e-9) north = {1.0, 0.0, 0.0};
    north = normalize(north);
    const Vec3 east = normalize(cross(north, at));
    const double ang = std::atan2(dot(v, east), dot(v, north)) * kRadToDeg;
    static const char *names[] = {"north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"};
    int i = static_cast<int>(std::lround((ang < 0.0 ? ang + 360.0 : ang) / 45.0)) % 8;
    return names[i];
}
}  // namespace

GroundReading read_ground(const TectonicState &s, const TectonicField &f, const Vec3 &at_in) {
    GroundReading r;
    if (!s.valid() || !f.ready()) return r;
    const Vec3 at = normalize(at_in);
    const int c = f.cell_at(at);
    r.plate = s.plate[c];
    const Vec3 v = plate_velocity(s.plates[r.plate], at, f.radius_km);
    r.speed_mm = length(v);
    r.quake = f.quake[c];
    r.volcanic = f.volcanic[c];
    r.soil = f.soil[c];
    const int b = f.near_cell[c];
    if (b >= 0) {
        r.boundary = static_cast<Boundary>(f.boundary[b]);
        r.boundary_km = f.near_km[c];
        r.closing_mm = f.closing_mm[b];
        r.sliding_mm = f.sliding_mm[b];
    }
    for (const Volcano &vo : f.volcanoes) {
        const double km = angle_between(vo.at, at) * f.radius_km;
        if (km <= tectonics::kVolcanoReachKm && (r.volcano < 0 || km < r.volcano_km)) {
            r.volcano = vo.id;
            r.volcano_km = km;
        }
    }
    for (const Hotspot &h : s.hotspots) r.hotspot = r.hotspot || angle_between(h.at, at) * f.radius_km < 200.0;
    char buf[160];
    std::snprintf(buf, sizeof buf, "Plate %d moves %.0f mm a year to the %s.", r.plate + 1, r.speed_mm,
                  compass_word(at, v).c_str());
    r.text = buf;
    if (r.boundary != Boundary::None && r.boundary_km >= 0.0 && r.boundary_km < 600.0) {
        std::snprintf(buf, sizeof buf, " %.0f km from %s", r.boundary_km, boundary_name(r.boundary));
        r.text += buf;
        if (converging(r.boundary)) std::snprintf(buf, sizeof buf, ", closing at %.0f mm a year.", r.closing_mm);
        else if (r.boundary == Boundary::Transform) std::snprintf(buf, sizeof buf, ", sliding at %.0f mm a year.", r.sliding_mm);
        else std::snprintf(buf, sizeof buf, ", opening at %.0f mm a year.", -r.closing_mm);
        r.text += buf;
    }
    if (r.volcano >= 0) {
        std::snprintf(buf, sizeof buf, " %s %.0f km away.", volcano_kind_name(f.volcanoes[r.volcano].kind), r.volcano_km);
        std::string t = buf;
        t[1] = static_cast<char>(std::toupper(static_cast<unsigned char>(t[1])));
        r.text += t;
    }
    if (r.hotspot) r.text += " A mantle plume rises beneath.";
    return r;
}

std::vector<uint8_t> plate_map(const TectonicState &s, const TectonicField &f, int width, int height) {
    std::vector<uint8_t> out(static_cast<size_t>(width) * height * 4, 0);
    if (!s.valid() || !f.ready() || width <= 0 || height <= 0) return out;
    // Each pixel's cell, cached per grid and size.
    static std::mutex mutex;
    static std::map<std::array<int, 3>, std::shared_ptr<std::vector<int32_t>>> cache;
    std::shared_ptr<std::vector<int32_t>> lookup;
    {
        std::lock_guard<std::mutex> lock(mutex);
        auto &slot = cache[{f.grid->level(), width, height}];
        if (!slot) {
            auto cells = std::make_shared<std::vector<int32_t>>(static_cast<size_t>(width) * height);
            const HexGrid &g = *f.grid;
            parallel_for(height, 16, [&](int y0, int y1) {
                for (int y = y0; y < y1; ++y) {
                    const double lat = kPi * (0.5 - (y + 0.5) / height);
                    for (int x = 0; x < width; ++x) {
                        // The same frame as the hardship maps (globe_common's hardship_uv).
                        const double lon = kTwoPi * ((x + 0.5) / width - 0.5);
                        (*cells)[static_cast<size_t>(y) * width + x] =
                            g.cell_at({std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)});
                    }
                }
            }, 8);
            slot = cells;
        }
        lookup = slot;
    }
    const auto &cells = *lookup;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t i = static_cast<size_t>(y) * width + x;
            const int c = cells[i];
            uint8_t *px = &out[i * 4];
            px[0] = s.plate[c];
            const int right = cells[static_cast<size_t>(y) * width + (x + 1) % width];
            const int below = y + 1 < height ? cells[i + width] : c;
            if (s.plate[right] != s.plate[c] || s.plate[below] != s.plate[c])
                px[1] = static_cast<uint8_t>(f.boundary[c] != 0 ? f.boundary[c] : 7);
            px[3] = static_cast<uint8_t>(std::lround(std::clamp(f.quake[c], 0.0f, 1.0f) * 255.0f));
        }
    }
    // Volcanoes and plumes as small dots.
    auto dot_at = [&](const Vec3 &dir, uint8_t mark, int radius_px) {
        const double lat = std::asin(std::clamp(dir.z, -1.0, 1.0));
        const double lon = std::atan2(dir.y, dir.x);
        const int cx = static_cast<int>(std::floor((lon / kTwoPi + 0.5) * width));
        const int cy = static_cast<int>(std::floor((0.5 - lat / kPi) * height));
        const double stretch = 1.0 / std::max(0.2, std::cos(lat));
        const int rx = static_cast<int>(std::ceil(radius_px * stretch));
        for (int dy = -radius_px; dy <= radius_px; ++dy) {
            const int y = cy + dy;
            if (y < 0 || y >= height) continue;
            for (int dx = -rx; dx <= rx; ++dx) {
                const double ex = dx / stretch;
                if (ex * ex + dy * dy > radius_px * radius_px + 0.5) continue;
                const int x = ((cx + dx) % width + width) % width;
                out[(static_cast<size_t>(y) * width + x) * 4 + 2] = mark;
            }
        }
    };
    const int r = std::max(1, width / 1024);  // about 40 km a pixel at Earth's size
    for (const Volcano &v : f.volcanoes) dot_at(v.at, 1, r);
    for (const Hotspot &h : s.hotspots) dot_at(h.at, 2, r + 1);
    return out;
}

}  // namespace societas
