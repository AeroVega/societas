#include "societas/sim/landforms.h"

#include <algorithm>
#include <cmath>

#include "societas/sim/region.h"
#include "societas/terrain/brush.h"
#include "societas/util/noise.h"
#include "societas/util/rng.h"

namespace societas {

namespace {

double smooth(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}
double smooth(double a, double b, double x) { return smooth((x - a) / (b - a)); }

// East and north distances (km) of a direction from a place, along the great circle.
struct Local {
    Vec3 at, east, north;
    double radius_km;
    Local(const Vec3 &where, double radius) : at(normalize(where)), east(east_at(at)), north(cross(at, east)), radius_km(radius) {}
    double km(const Vec3 &d) const { return angle_between(at, d) * radius_km; }
    void xy(const Vec3 &d, double &x, double &y) const {
        const double r = km(d), e = dot(d, east), n = dot(d, north), l = std::hypot(e, n);
        x = l > 1e-15 ? r * e / l : 0.0;
        y = l > 1e-15 ? r * n / l : 0.0;
    }
};

double ground_at(const HexGrid &grid, const std::vector<float> &elevation, const FineRelief &fine, const Vec3 &d) {
    int ids[3];
    double w[3];
    cell_weights(grid, d, ids, w);
    return w[0] * elevation[ids[0]] + w[1] * elevation[ids[1]] + w[2] * elevation[ids[2]] + fine.height_m(d);
}

Vec3 offset(const Local &l, double x, double y) {
    const double r = std::hypot(x, y);
    if (r < 1e-9) return l.at;
    const Vec3 t = (l.east * x + l.north * y) / r;
    const double a = r / l.radius_km;
    return normalize(l.at * std::cos(a) + t * std::sin(a));
}

// The mean ground over a disc (its centre and three rings).
double mean_ground(const HexGrid &grid, const std::vector<float> &elevation, const FineRelief &fine, const Local &l, double r_km) {
    double sum = ground_at(grid, elevation, fine, l.at), n = 1.0;
    for (int ring = 1; ring <= 3; ++ring)
        for (int k = 0; k < 8; ++k) {
            const double t = kTwoPi * (k + 0.5 * (ring & 1)) / 8.0, r = r_km * ring / 3.0;
            sum += ring * ground_at(grid, elevation, fine, offset(l, r * std::cos(t), r * std::sin(t)));
            n += ring;
        }
    return sum / n;
}

// The two edits' changes together; a cell keeps the height from before the first.
void join(ReliefEdit &a, const ReliefEdit &b) {
    std::vector<int32_t> known(a.cells);
    std::sort(known.begin(), known.end());
    for (size_t i = 0; i < b.cells.size(); ++i)
        if (!std::binary_search(known.begin(), known.end(), b.cells[i])) {
            a.cells.push_back(b.cells[i]);
            a.before.push_back(b.before[i]);
        }
    a.limited = a.limited || b.limited;
    a.full = a.full || b.full;
}

// A drawn line without its corners (Chaikin's cuts, the ends kept), in steps of at most a degree.
std::vector<Vec3> smooth_path(const std::vector<Vec3> &points) {
    std::vector<Vec3> p;
    for (const Vec3 &v : points)
        if (length(v) > 1e-9 && (p.empty() || angle_between(p.back(), normalize(v)) > 1e-5)) p.push_back(normalize(v));
    if (p.size() < 2) return p;
    for (int pass = 0; pass < 3 && p.size() > 2; ++pass) {
        std::vector<Vec3> q{p.front()};
        for (size_t i = 0; i + 1 < p.size(); ++i) {
            if (i > 0) q.push_back(normalize(p[i] * 0.75 + p[i + 1] * 0.25));
            if (i + 2 < p.size()) q.push_back(normalize(p[i] * 0.25 + p[i + 1] * 0.75));
        }
        q.push_back(p.back());
        p.swap(q);
    }
    std::vector<Vec3> out{p.front()};
    for (size_t i = 0; i + 1 < p.size(); ++i) {
        const int n = std::max(1, static_cast<int>(std::ceil(angle_between(p[i], p[i + 1]) / kDegToRad)));
        for (int k = 1; k <= n; ++k) out.push_back(normalize(p[i] + (p[i + 1] - p[i]) * (static_cast<double>(k) / n)));
    }
    return out;
}

// How far a direction is from a path (km), and how far along it lies (0 to 1).
struct PathFrame {
    std::vector<Vec3> p;
    std::vector<double> along;  // km from the start at each point
    double radius_km, total = 0.0;
    PathFrame(const std::vector<Vec3> &points, double radius) : radius_km(radius) {
        for (const Vec3 &v : smooth_path(points)) {
            const Vec3 d = normalize(v);
            if (!p.empty() && angle_between(p.back(), d) * radius_km < 0.5) continue;
            total += p.empty() ? 0.0 : angle_between(p.back(), d) * radius_km;
            p.push_back(d);
            along.push_back(total);
        }
    }
    void near(const Vec3 &d, double &km, double &at_km) const {
        double best = 1e18;
        at_km = 0.0;
        for (size_t i = 0; i + 1 < p.size(); ++i) {
            // Chords: paths are drawn on the sphere in short steps.
            const Vec3 ab = p[i + 1] - p[i], ad = d - p[i];
            const double t = std::clamp(dot(ad, ab) / std::max(1e-18, dot(ab, ab)), 0.0, 1.0);
            const Vec3 q = p[i] + ab * t;
            const double dist = length(d - q);
            if (dist < best) {
                best = dist;
                at_km = along[i] + t * (along[i + 1] - along[i]);
            }
        }
        km = best * radius_km;
    }
    Vec3 at(double s_km) const {
        size_t i = 1;
        while (i + 1 < p.size() && along[i] < s_km) ++i;
        const double t = std::clamp((s_km - along[i - 1]) / std::max(1e-9, along[i] - along[i - 1]), 0.0, 1.0);
        return normalize(p[i - 1] + (p[i] - p[i - 1]) * t);
    }
};

}  // namespace

// --- Sculpting ------------------------------------------------------------------

double brush_weight(double t, double hardness) {
    if (t >= 1.0) return 0.0;
    const double flat = 0.85 * std::clamp(hardness, 0.0, 1.0);
    if (t <= flat) return 1.0;
    return 0.5 * (1.0 + std::cos(kPi * (t - flat) / (1.0 - flat)));
}

ReliefEdit sculpt(const HexGrid &grid, double radius, std::vector<float> &elevation, FineRelief &fine,
                  const SculptDab &dab, const ReliefLimits &limits) {
    const Local l(dab.center, radius);
    const double r = dab.radius_km;
    const bool broad = r > shaping::kFineSculptKm;
    auto weight = [&](const Vec3 &d) { return brush_weight(l.km(d) / r, dab.hardness); };
    if (dab.mode == SculptMode::Smooth && broad) {
        // The old brush smooths the cells; what lies below them fades with it.
        BrushStroke s;
        s.kind = BrushKind::Smooth;
        s.center = l.at;
        s.radius_km = r;
        s.strength = dab.strength;
        const BrushResult b = apply_brush(grid, radius, elevation, s, limits);
        ReliefEdit out;
        out.cells = b.cells;
        out.before = b.before;
        out.limited = b.limited;
        const double reach = std::cos(std::min(kPi, r / radius));
        wear_relief(fine, std::clamp(dab.strength, 0.0, 1.0),
                    [&](const Vec3 &d) { return dot(d, l.at) < reach ? 0.0 : weight(d); });
        return out;
    }
    ReliefFunction f;
    std::vector<float> before;
    FineRelief fine_before;
    switch (dab.mode) {
        case SculptMode::Raise:
        case SculptMode::Lower: {
            // The land answers unevenly, in a pattern fixed in space: strokes build uplands and lowlands
            // rather than a slab, and the edge of a large one is a coast rather than the brush's outline.
            // Toward gravity's limit each stroke moves less, and how near it a place can come varies, so
            // however long the hand works there are peaks and passes, never a table.
            static const GradientNoise noise(0x5EA1A4Dull);
            const bool up = dab.mode == SculptMode::Raise;
            const double freq = radius / std::max(0.75 * r, 6.0);
            const int octaves = std::clamp(static_cast<int>(std::floor(std::log2(std::max(0.75 * r, 6.0) / 5.0))) + 1, 1, 6);
            f = [&, up, freq, octaves](const Vec3 &d, double ground) {
                const double t = l.km(d) / r;
                if (t >= 1.0) return ReliefChange{};
                const double shore = noise.fbm(d * freq, octaves) + 1.9 * noise.fbm(d * (0.38 * freq) + Vec3{2.1, 6.4, 0.9}, 2), lie = noise.fbm(d * freq + Vec3{5.3, 2.9, 8.1}, octaves);
                // Pushed in and out by up to a third of the way, and always done at the brush's reach.
                const double w = brush_weight(std::max(t * (1.0 + 0.70 * shore), 1.0 - 5.0 * (1.0 - t)), dab.hardness);
                const double lay = std::clamp(1.5 * lie, -1.0, 1.0);
                const double most = up ? limits.max_height_m : limits.max_depth_m;
                const double room = smooth((most * (0.82 + 0.18 * lay) - (up ? ground : -ground)) / (0.5 * most));
                const double by = dab.strength * w * (1.0 + 0.45 * lay) * room;
                return ReliefChange{up ? by : -by, 0.0, 0.0};
            };
            break;
        }
        case SculptMode::Flatten:
            f = [&](const Vec3 &d, double ground) {
                const double w = weight(d) * std::clamp(dab.strength, 0.0, 1.0);
                return ReliefChange{w * (dab.level_m - ground), -92.0, 0.6 * w};
            };
            break;
        case SculptMode::Roughen: {
            // Ridges on the brush's own scale, down to the lattice's: fixed in space, so strokes build them up.
            static const GradientNoise noise(0x52306857ull);
            const double wave = std::max(r / 1.5, 12.0), freq = radius / wave;
            const int octaves = std::clamp(static_cast<int>(std::floor(std::log2(wave / 6.0))) + 1, 1, 6);
            f = [&, freq, octaves](const Vec3 &d, double) {
                const double w = weight(d), n = noise.fbm(d * freq, octaves);
                return ReliefChange{dab.strength * w * std::clamp(n * 1.6, -1.0, 1.0), 60.0,
                                    std::min(0.25, dab.strength / 1200.0) * w};
            };
            break;
        }
        case SculptMode::Smooth: {
            before = elevation;
            fine_before = fine;
            const double kernel = std::max(3.0, r / 3.0);
            f = [&, kernel](const Vec3 &d, double ground) {
                const double w = weight(d);
                if (w <= 0.0) return ReliefChange{};
                const Local at(d, radius);
                double sum = 2.0 * ground;
                for (int k = 0; k < 6; ++k) {
                    const double t = kTwoPi * k / 6.0;
                    sum += ground_at(grid, before, fine_before, offset(at, kernel * std::cos(t), kernel * std::sin(t)));
                }
                const double s = w * std::clamp(dab.strength, 0.0, 1.0);
                return ReliefChange{s * (sum / 8.0 - ground), -70.0, 0.5 * s};
            };
            break;
        }
    }
    return apply_relief(grid, radius, elevation, fine, l.at, r, f, limits, broad);
}

std::vector<int32_t> path_cells(const HexGrid &grid, const std::vector<Vec3> &drawn) {
    std::vector<int32_t> out;
    const std::vector<Vec3> points = smooth_path(drawn);
    const double step = 0.3 * std::sqrt(4.0 * kPi / grid.cell_count());
    for (size_t i = 0; i + 1 < points.size(); ++i) {
        const Vec3 a = normalize(points[i]), b = normalize(points[i + 1]);
        const int n = std::max(1, static_cast<int>(std::ceil(angle_between(a, b) / step)));
        for (int k = 0; k <= n; ++k) {
            const int c = grid.cell_at(normalize(a + (b - a) * (static_cast<double>(k) / n)));
            if (!out.empty() && out.back() == c) continue;
            // A path that doubles back over a cell keeps the first pass only up to there.
            const auto seen = std::find(out.begin(), out.end(), c);
            if (seen != out.end()) out.erase(seen, out.end());
            out.push_back(c);
            // No detours: a cell beside the one before the last follows it directly.
            while (out.size() >= 3) {
                const int a0 = out[out.size() - 3];
                bool beside = false;
                for (int e = grid.neighbor_begin(a0); e < grid.neighbor_end(a0); ++e) beside = beside || grid.neighbor(e) == c;
                if (!beside) break;
                out.erase(out.end() - 2);
            }
        }
    }
    return out;
}

uint64_t shape_seed(uint64_t world_seed, uint64_t next_id) { return hash64(world_seed ^ (next_id << 20) ^ 0x5CA1Eull); }

bool canonical_path(PathOrder &order, double planet_radius_km) {
    double km = 0.0;
    for (Vec3 &p : order.points) {
        if (!(length(p) >= 1e-9)) return false;
        p = normalize(p);
    }
    for (size_t i = 0; i + 1 < order.points.size(); ++i) km += angle_between(order.points[i], order.points[i + 1]) * planet_radius_km;
    order.half_km = std::clamp(order.half_km, shaping::kMinPathHalfKm, shaping::kMaxPathHalfKm);
    order.amount_m = std::clamp(order.amount_m, 10.0, shaping::kMaxStepM);
    return order.points.size() >= 2 && order.points.size() <= shaping::kMaxPathPoints && km >= 20.0;
}

void canonical_area(AreaOrder &order) {
    order.radius_km = std::clamp(order.radius_km, 20.0, 2500.0);
    order.amount_m = std::clamp(order.amount_m, 10.0, shaping::kMaxStepM);
}

// A stroke that crosses a continent never runs ruler-straight: from about 1,000 km on it swings to either side
// between its ends, by some hundredths of its length. A shorter one goes through the places it was drawn.
static std::vector<Vec3> wandering(const std::vector<Vec3> &points, double radius, uint64_t seed, double sway_km, bool sways) {
    const PathFrame path(points, radius);
    if (path.p.size() < 2 || (path.total < 900.0 && !(sways && path.total > 14.0 * sway_km))) return points;
    const double bold = smooth(900.0, 1600.0, path.total);
    const GradientNoise noise(hash64(seed ^ 0x3E4Dull));
    const int n = std::clamp(static_cast<int>(path.total / 18.0), 8, 240);
    const double wide = std::min(0.14 * path.total, 170.0), wave = std::clamp(0.30 * path.total, 90.0, 520.0);
    const double less = std::min(0.05 * path.total, 26.0);
    std::vector<Vec3> out{points.front()};
    for (int i = 1; i < n; ++i) {
        const double s = path.total * i / n;
        const Vec3 at = path.at(s), ahead = path.at(std::min(path.total, s + 9.0)), behind = path.at(std::max(0.0, s - 9.0));
        const Vec3 side = normalize(cross(at, ahead - behind));
        const double held = smooth(0.0, 0.22 * path.total, std::min(s, path.total - s)) * (sways ? 1.0 : bold);
        const double off = held * ((sways ? bold : 1.0) * wide * noise.fbm(at * (radius / wave) + Vec3{1.3, 4.4, 9.2}, 2) + (sways ? bold : 1.0) * less * noise.fbm(at * (radius / 110.0) + Vec3{6.6, 0.8, 3.1}, 3) +
                                   sway_km * noise.fbm(at * (radius / (4.5 * sway_km + 40.0)) + Vec3{9.4, 2.7, 5.5}, 2));
        out.push_back(normalize(at + side * (off / radius)));
    }
    out.push_back(points.back());
    return out;
}

ReliefEdit shape_path(const HexGrid &grid, double radius, std::vector<float> &elevation, FineRelief &fine,
                      const PathOrder &order, double sea_m, const ReliefLimits &limits,
                      std::vector<std::pair<int32_t, int32_t>> *course) {
    const bool runs = order.tool == PathTool::River || order.tool == PathTool::Valley;
    const std::vector<Vec3> points = wandering(order.points, radius, order.seed, order.tool == PathTool::Strait ? 2.2 * order.half_km : runs ? 1.9 * order.half_km + 12.0 : 2.2 * order.half_km, order.tool != PathTool::Strait);
    const PathFrame path(points, radius);
    if (path.p.size() < 2) return {};
    const double half = order.half_km, amount = order.amount_m;
    const GradientNoise noise(hash64(order.seed ^ 0x9A77ull));
    const bool cuts = order.tool == PathTool::Valley || order.tool == PathTool::River || order.tool == PathTool::Strait;
    const double flank = cuts ? 2.6 * half : 1.0 * half;
    const double reach_side = (cuts ? 3.4 : 1.9) * half;

    // The floor (or crest) along the path.
    const int n = std::clamp(static_cast<int>(path.total / 8.0) + 2, 4, 400);
    std::vector<double> ground(n), line(n);
    for (int i = 0; i < n; ++i) ground[i] = ground_at(grid, elevation, fine, path.at(path.total * i / (n - 1)));
    // A river runs from its higher end; a drawn valley the same way.
    const bool reversed = ground.front() < ground.back() && ground.back() > sea_m;
    if (order.tool == PathTool::Valley || order.tool == PathTool::River) {
        double floor = 1e18;
        for (int k = 0; k < n; ++k) {
            const int i = reversed ? n - 1 - k : k;
            const double s = static_cast<double>(k) / (n - 1);
            // It deepens from its head, and never climbs.
            // A river's bed keeps above the sea until its mouth: cut below it, the sea would run far up the
            // course and fill it instead of the river. A valley may be cut low enough to flood.
            const bool river = order.tool == PathTool::River;
            // Its last reach then floods as one inlet, not all of it as a string of ponds.
            const double lowest = river ? sea_m + 6.0 + 12.0 * (1.0 - s) : s < 0.85 ? sea_m + 40.0 - 24.0 * s : sea_m + 19.6 - 300.0 * (s - 0.85);
            const double want = ground[i] > sea_m ? std::max(ground[i] - amount * smooth(0.0, 0.25, s + 0.06), lowest)
                                                  : std::min(ground[i], sea_m - 12.0);
            floor = std::min(want, floor - 0.02 * path.total / n);
            if (river && ground[i] > sea_m) floor = std::max(floor, sea_m + 3.0);
            line[i] = floor;
        }
    } else if (order.tool == PathTool::Strait) {
        for (int i = 0; i < n; ++i) line[i] = std::min(ground[i], sea_m - amount);
    } else if (order.tool == PathTool::LandBridge) {
        for (int i = 0; i < n; ++i) line[i] = sea_m + amount;
    }
    auto line_at = [&](double s_km) {
        const double x = std::clamp(s_km / path.total, 0.0, 1.0) * (n - 1);
        const int i = std::min(n - 2, static_cast<int>(x));
        return line[i] + (line[i + 1] - line[i]) * (x - i);
    };

    // The path wanders: distances are read from a point pushed aside by slow noise.
    constexpr double kWander = 2.5;  // of the half width, at most
    const double wave = std::max(5.0 * half, 62.0);
    auto bend = [&](const Vec3 &d) {
        const Vec3 q = d * (radius / wave);
        const Vec3 push{noise.fbm(q, 3), noise.fbm(q + Vec3{7.1, 0.0, 3.3}, 3), noise.fbm(q + Vec3{0.0, 5.7, 9.1}, 3)};
        return normalize(d + push * (kWander * std::min(half, 30.0) / radius));
    };
    const ReliefFunction f = [&](const Vec3 &d, double g) {
        double km, s_km;
        path.near(bend(d), km, s_km);
        // Broad here and narrow there, as no stroke of one brush is.
        km *= 1.0 + 0.62 * noise.fbm(d * (radius / (2.4 * half + 22.0)) + Vec3{2.9, 8.3, 0.7}, 3);
        // (a strait opens into basins and closes to narrows)
        if (order.tool == PathTool::Strait) km /= std::clamp(1.0 + 1.5 * noise.fbm(d * (radius / (4.5 * half + 30.0)) + Vec3{5.2, 0.6, 3.7}, 2), 0.62, 1.75);
        const double end = std::min(s_km, path.total - s_km);  // from the nearer end
        switch (order.tool) {
            case PathTool::Valley:
            case PathTool::River:
            case PathTool::Strait: {
                // A flat floor, then concave walls, cut only where the ground stands higher.
                const double edge = (order.tool == PathTool::River ? 0.35 : 0.55) * half *
                                    (1.0 + 0.5 * noise.fbm(d * (radius / (5.0 * half + 25.0)) + Vec3{1.7, 6.1, 4.4}, 2));
                const double spur = 1.0 + 0.35 * noise.fbm(d * (radius / (2.2 * half + 6.0)), 3);
                const double t = std::max(0.0, km - edge) / ((flank - edge) * std::max(0.4, spur));
                if (t >= 1.0) return ReliefChange{};
                const double wall = order.tool == PathTool::Strait ? smooth(t) : std::pow(t, 0.8) * (0.6 + 0.4 * t);
                const double want = line_at(s_km) + (std::max(g, line_at(s_km)) - line_at(s_km)) * wall;
                const double cut = std::min(0.0, want - g);
                return ReliefChange{cut, t < 0.1 ? -85.0 : 0.0, t < 0.1 ? 0.8 : 0.0};
            }
            case PathTool::Ridge: {
                const double t = km / (1.8 * half * std::clamp(1.0 + 1.1 * noise.fbm(d * (radius / (4.0 * half + 25.0)) + Vec3{8.1, 3.6, 0.4}, 2), 0.55, 1.5));
                if (t >= 1.0) return ReliefChange{};
                const double spurs = noise.ridged(d * (radius / (1.1 * half + 5.0)), 4);
                const double crest = std::pow(1.0 - t, 1.25) * (0.72 + 0.45 * spurs * (0.4 + t));
                const double along = 0.82 + 0.3 * noise.fbm(d * (radius / (5.0 * half + 20.0)) + Vec3{4.0, 1.0, 2.0}, 2);
                const double taper = smooth(0.0, std::min(4.0 * half, 0.35 * path.total), end + 0.4 * half);
                return ReliefChange{amount * crest * along * taper, -30.0, 0.5 * (1.0 - t) * taper};
            }
            case PathTool::LandBridge: {
                // Capes, bays and narrows; low necks and hill country between.
                const double shore = 1.0 + 1.0 * noise.fbm(d * (radius / (1.6 * half + 8.0)), 5) + 3.6 * noise.fbm(d * (radius / (4.6 * half + 25.0)) + Vec3{0.9, 7.2, 5.1}, 2);
                const double t = km / (1.9 * half * std::clamp(shore, 0.45, 1.9));
                if (t >= 1.0) return ReliefChange{};
                const double top = sea_m + amount * (0.45 + 0.6 * noise.fbm(d * (radius / 45.0), 4) + 0.3 * (1.0 - t) + 3.2 * smooth(0.05, 0.75, 1.0 - t) * std::max(0.0, noise.ridged(d * (radius / (1.5 * half + 20.0)) + Vec3{3.3, 0.2, 8.6}, 4) - 0.45));
                const double want = g + (std::max(top, sea_m + 15.0) - g) * (1.0 - smooth(0.55, 1.0, t));
                return ReliefChange{std::max(0.0, want - g), -40.0, 0.4 * (1.0 - t)};
            }
        }
        return ReliefChange{};
    };
    // The path as one place and a reach round it.
    Vec3 mid{0.0, 0.0, 0.0};
    for (int i = 0; i < n; ++i) mid = mid + path.at(path.total * i / (n - 1));
    mid = normalize(mid);
    double far = 0.0;
    for (const Vec3 &p : path.p) far = std::max(far, angle_between(mid, p) * radius);
    ReliefEdit out = apply_relief(grid, radius, elevation, fine, mid, far + (cuts && order.tool != PathTool::Strait ? 1.6 : 2.4) * reach_side + kWander * std::min(half, 30.0), f, limits);

    // The cells along the path must drain along it (or join two seas, or stand clear of them) though
    // the path is narrower than they are: their own heights follow the floor, the drawn ground stays.
    std::vector<int32_t> cells = path_cells(grid, points);
    std::vector<std::pair<int32_t, float>> shift;
    if (order.tool == PathTool::Valley || order.tool == PathTool::River) {
        if (reversed) std::reverse(cells.begin(), cells.end());
        double last = 1e18;
        for (size_t i = 0; i < cells.size(); ++i) {
            const int c = cells[i];
            double km, s_km;
            path.near(grid.center(c), km, s_km);
            double want = std::min<double>(elevation[c], line_at(s_km) + 6.0);
            if (i > 0) {
                // Lower than the last, and than every other way out of it.
                const int up = cells[i - 1];
                for (int e = grid.neighbor_begin(up); e < grid.neighbor_end(up); ++e) {
                    const int nb = grid.neighbor(e);
                    if (nb != c && (i < 2 || nb != cells[i - 2])) want = std::min<double>(want, elevation[nb] - 1.0);
                }
                want = std::min(want, last - 0.5);
            }
            // At the shore the sea takes the water: nothing below it needs digging.
            if (elevation[c] <= sea_m) break;
            // (and it stands clear of the sea by some metres: the sea itself rises a little when land is cut away)
            // Ground already lower than that is filled to it, or the river would stand in it as a pond.
            if (i + 1 < cells.size()) want = std::max(want, sea_m + 9.0 + 0.6 * (cells.size() - i));
            last = want;
            if (std::fabs(want - elevation[c]) > 0.01) shift.emplace_back(c, static_cast<float>(want - elevation[c]));
        }
    } else if (order.tool == PathTool::Strait) {
        for (int c : cells)
            if (elevation[c] > sea_m - 0.8 * amount) shift.emplace_back(c, static_cast<float>(sea_m - 0.8 * amount - elevation[c]));
    } else if (order.tool == PathTool::LandBridge) {
        for (int c : cells)
            if (elevation[c] < sea_m + 0.5 * amount) shift.emplace_back(c, static_cast<float>(sea_m + 0.5 * amount - elevation[c]));
    }
    if (!shift.empty()) join(out, shift_cells(grid, radius, elevation, fine, shift, limits));
    if (course && order.tool == PathTool::River) {
        course->clear();
        for (size_t i = 0; i + 1 < cells.size() && elevation[cells[i]] > sea_m; ++i) course->emplace_back(cells[i], cells[i + 1]);
    }
    return out;
}

ReliefEdit shape_area(const HexGrid &grid, double radius, std::vector<float> &elevation, FineRelief &fine,
                      const AreaOrder &order, double sea_m, const ReliefLimits &limits) {
    const Local l(order.center, radius);
    const double r = order.radius_km;
    const GradientNoise noise(hash64(order.seed ^ 0xA2EAull));
    // An outline with bays and headlands, never a circle.
    auto outline = [&](const Vec3 &d) {
        const double n = noise.fbm(d * (radius / (1.1 * r)), 5), broad = noise.fbm(d * (radius / (2.3 * r)) + Vec3{3.7, 8.8, 1.9}, 2);
        return l.km(d) / (r * std::clamp(1.0 + 1.35 * n + 1.1 * broad, 0.45, 1.6));
    };
    const double around = mean_ground(grid, elevation, fine, l, r);
    ReliefFunction f;
    double reach = 2.2 * r;
    switch (order.tool) {
        case AreaTool::Basin: {
            // Sunk below its surroundings, with its rim brought up where the land would let the water out.
            const double floor = around - order.amount_m, rim = around + 0.12 * order.amount_m;
            f = [&, floor, rim](const Vec3 &d, double g) {
                const double t = outline(d);
                if (t >= 1.35) return ReliefChange{};
                const double flat = 0.75 * order.hardness;
                const double want = floor + (rim - floor) * smooth(flat, 1.0, t);
                if (t <= 1.0) return ReliefChange{std::min(want, std::max(g, want)) - g, -60.0, 0.6 * (1.0 - t)};
                return ReliefChange{std::max(0.0, rim - g) * (1.0 - smooth(1.0, 1.35, t)), 0.0, 0.0};
            };
            break;
        }
        case AreaTool::Plateau: {
            const double top = around + order.amount_m;
            f = [&, top](const Vec3 &d, double g) {
                const double t = outline(d);
                const double edge = 0.35 + 0.6 * order.hardness;
                const double w = 1.0 - smooth(edge, 1.02, t);
                if (w <= 0.0) return ReliefChange{};
                const double cap = top + 0.06 * order.amount_m * noise.fbm(d * (radius / 60.0) + Vec3{2.0, 8.0, 5.0}, 3);
                return ReliefChange{w * std::max(0.0, cap - g), -55.0, 0.5 * w};
            };
            break;
        }
        case AreaTool::Delta: {
            // A fan of silt from the shore outward: the seaward way is down the ground's own slope.
            double sx = 0.0, sy = 0.0;
            for (int k = 0; k < 12; ++k) {
                const double t = kTwoPi * k / 12.0;
                const double g = ground_at(grid, elevation, fine, offset(l, r * std::cos(t), r * std::sin(t)));
                sx -= std::clamp(g - sea_m, -600.0, 600.0) * std::cos(t);
                sy -= std::clamp(g - sea_m, -600.0, 600.0) * std::sin(t);
            }
            const double slope = std::max(1e-9, std::hypot(sx, sy));
            sx /= slope;
            sy /= slope;
            f = [&, sx, sy](const Vec3 &d, double g) {
                double x, y;
                l.xy(d, x, y);
                const double out = x * sx + y * sy, side = -x * sy + y * sx;
                const double km = std::hypot(x, y);
                if (g > sea_m + 25.0) return ReliefChange{};
                const double turn = std::atan2(side, out + 0.25 * r);
                // Lobes where the distributaries have built out, and the channels between them.
                const double lobe = 0.72 + 0.28 * std::cos(5.0 * turn + 2.5 * noise.fbm(d * (radius / r), 2));
                const double edge = r * lobe * (0.45 + 0.55 * std::cos(std::min(1.45, std::fabs(turn)))) * (1.0 + 0.3 * noise.fbm(d * (radius / (0.3 * r)), 3));
                const double t = km / std::max(1.0, edge);
                if (t >= 1.25 || std::fabs(turn) > 1.45) return ReliefChange{};
                const double water = std::fabs(noise.fbm(d * (radius / (0.22 * r)) + Vec3{turn * 2.0, 3.0, 1.0}, 3));
                const double silt = sea_m + 6.0 + 10.0 * (1.0 - t) - (water < 0.05 ? 12.0 * (1.0 - water / 0.05) : 0.0);
                const double want = g + (silt - g) * (1.0 - smooth(0.85, 1.25, t));
                return ReliefChange{std::max(0.0, want - g), -90.0, t < 1.0 ? 0.9 : 0.0};
            };
            reach = 1.6 * r;
            break;
        }
        case AreaTool::Weather: {
            // Rounds the land down toward its valleys and opens gullies in its flanks.
            const double keep = std::clamp(order.amount_m / 1000.0, 0.05, 1.0);
            const double low = std::max(sea_m, around);
            f = [&, keep, low](const Vec3 &d, double g) {
                const double w = 1.0 - smooth(0.3, 1.0, l.km(d) / r);
                if (w <= 0.0 || g <= sea_m) return ReliefChange{};
                const double above = std::max(0.0, g - low);
                const double gully = 1.0 - std::min(1.0, std::fabs(noise.fbm(d * (radius / 26.0), 4)) / 0.16);
                const double cut = 0.35 * above + gully * std::min(0.35 * (g - sea_m), 40.0 + 0.25 * above);
                return ReliefChange{-keep * w * cut, -30.0, 0.3 * w * keep};
            };
            reach = r;
            break;
        }
    }
    return apply_relief(grid, radius, elevation, fine, l.at, reach, f, limits, r > 900.0);
}

// --- Impacts --------------------------------------------------------------------

const char *severity_name(int s) {
    static const char *const names[] = {"A local blow", "A regional disaster", "A continental disaster", "A global catastrophe",
                                        "A world remade"};
    return names[std::clamp(s, 0, 4)];
}

ImpactPlan plan_impact(const Impactor &body, double planet_radius_km, double gravity, bool in_sea) {
    ImpactPlan p;
    const double density = body.kind == ImpactorKind::Iron ? 7800.0 : body.kind == ImpactorKind::Ice ? 1000.0 : 3000.0;
    const double size = body.diameter_km * 1000.0, speed = body.speed_kms * 1000.0;
    const double angle = std::clamp(body.angle_deg, impact::kMinAngleDeg, impact::kMaxAngleDeg) * kDegToRad;
    const double mass = density * kPi / 6.0 * size * size * size;
    const double joules = 0.5 * mass * speed * speed;
    p.energy_mt = joules / 4.184e15;
    const double target = in_sea ? 2700.0 : 2500.0;
    const double transient = 1.161 * std::cbrt(density / target) * std::pow(size, 0.78) * std::pow(speed, 0.44) *
                             std::pow(gravity, -0.22) * std::cbrt(std::sin(angle));
    p.transient_km = transient * 1e-3;
    const double turn_km = 3.2 * 9.81 / gravity;  // where simple bowls give way to complex craters
    p.complex = p.transient_km > turn_km / 1.25;
    p.crater_km = p.complex ? 1.17 * std::pow(p.transient_km, 1.13) / std::pow(turn_km, 0.13) : 1.25 * p.transient_km;
    // A crater wider than the planet's radius is not a hole any more: a basin that size is as far as this goes.
    p.crater_km = std::min(p.crater_km, 0.62 * planet_radius_km);
    const double g_share = 9.81 / gravity;
    p.depth_m = p.complex ? 400.0 * std::pow(p.crater_km, 0.3) * std::pow(g_share, 0.6) : 200.0 * p.crater_km;
    // Drawn deeper than Earth's worn examples: a fresh crater, before its walls have slumped and filled.
    p.depth_m *= 1.45;
    p.rim_m = 0.26 * p.depth_m;
    p.peak_ring = p.crater_km > 170.0 * g_share;
    p.uplift_m = !p.complex ? 0.0 : p.peak_ring ? 0.32 * p.depth_m : 0.5 * p.depth_m;
    p.ejecta_km = 1.25 * p.crater_km;
    p.stretch = body.angle_deg < 20.0 ? 1.0 + 0.9 * (20.0 - body.angle_deg) / 12.0 : 1.0;
    // Sky: dust, soot and sulfur cut the sunlight. About 1e8 Mt (Chicxulub) darkened the world.
    const double big = std::log10(std::max(1.0, p.energy_mt));
    p.dust_wm2 = -65.0 * smooth(5.6, 8.8, big);
    p.heat_wm2 = 22.0 * smooth(7.4, 10.5, big) * (in_sea ? 1.25 : 1.0);
    if (body.kind == ImpactorKind::Ice)
        p.water_m = 0.6 * mass / 1000.0 / (4.0 * kPi * std::pow(planet_radius_km * 1000.0, 2.0));
    p.co2_bar = 0.00012 * smooth(7.0, 10.0, big);
    p.severity = p.energy_mt < 3e5 ? 0 : p.energy_mt < 6e6 ? 1 : p.energy_mt < 6e7 ? 2 : p.energy_mt < 3e9 ? 3 : 4;
    return p;
}

double ejecta_share(const Vec3 &dir, const Vec3 &at, double radius, const ImpactPlan &plan, double heading, uint64_t seed) {
    const Local l(at, radius);
    double x, y;
    l.xy(dir, x, y);
    const double r = std::hypot(x, y) / (0.5 * plan.crater_km);
    if (r > 9.0) return 0.0;
    const GradientNoise noise(hash64(seed ^ 0xE1EC7Aull));
    const double turn = std::atan2(y, x);
    const Vec3 round{std::cos(turn), std::sin(turn), 0.0};
    // Rays: narrow in turn, long in reach, thinning outward, longest down range.
    const double ray = std::pow(std::clamp(0.5 + 0.9 * noise.fbm(round * 5.5, 3), 0.0, 1.0), 3.0);
    const double downrange = plan.stretch > 1.0 ? 0.55 + 0.45 * std::cos(turn - heading) : 1.0;
    const double blanket = r < 1.0 ? 0.75 : std::exp(-(r - 1.0) / 0.55);
    const double rays = ray * std::exp(-std::max(0.0, r - 1.0) / 2.6) * (0.75 + 0.25 * noise.fbm(dir * (radius / 40.0), 3));
    return std::clamp(downrange * (blanket + 1.1 * rays), 0.0, 1.0);
}

ReliefEdit make_crater(const HexGrid &grid, double radius, std::vector<float> &elevation, FineRelief &fine, const Vec3 &at,
                       const ImpactPlan &plan, double heading, uint64_t seed, const ReliefLimits &limits) {
    const Local l(at, radius);
    const double big = 0.5 * plan.crater_km;
    const GradientNoise noise(hash64(seed ^ 0xC7A7E7ull));
    Rng rng(hash64(seed ^ 0x51DEull));
    const double lean = 0.05 + 0.08 * rng.next_double(), lean_turn = kTwoPi * rng.next_double();
    const double level = mean_ground(grid, elevation, fine, l, 0.9 * big);
    const double floor_r = plan.complex ? 0.46 + 0.1 * rng.next_double() : 0.0;
    const double ch = std::cos(heading), sh = std::sin(heading);
    const double fine_share = std::clamp(big / 25.0, 0.3, 1.0);  // a small crater is rounder than the lattice can scallop
    const double terraces = plan.complex ? 2.0 + std::floor(2.99 * rng.next_double()) : 0.0;

    const ReliefFunction f = [&](const Vec3 &d, double g) {
        double x, y;
        l.xy(d, x, y);
        // A grazing impact is longer along its path.
        const double along = (x * ch + y * sh) / plan.stretch, side = -x * sh + y * ch;
        const double turn = std::atan2(side, along);
        const Vec3 round{std::cos(turn), std::sin(turn), 0.0};
        // The rim scallops where its walls slumped, and is never quite round.
        const double scallop = fine_share * (0.20 * noise.fbm(round * 1.6, 2) + 0.09 * noise.fbm(round * 4.0 + Vec3{3.0, 1.0, 7.0}, 3) +
                               0.13 * noise.fbm(d * (radius / (0.35 * big + 3.0)), 4));
        const double r = std::hypot(along, side) / (big * (1.0 + scallop + lean * 0.5 * std::cos(turn - lean_turn)));
        if (r > 2.9) return ReliefChange{};
        const double rim = plan.rim_m * (1.0 + 0.45 * fine_share * noise.fbm(round * 3.0 + Vec3{9.0, 2.0, 4.0}, 3) + lean * std::cos(turn - lean_turn));
        const double top = plan.rim_m;  // the crest over the land around
        if (r <= 1.0) {
            const double bottom = level + top - plan.depth_m;
            double h;
            if (!plan.complex) {
                h = bottom + (plan.depth_m) * std::pow(r, 2.2);
            } else {
                const double t = std::max(0.0, (r - floor_r) / (1.0 - floor_r));
                // Slumped walls step down in terraces.
                const double step = t + 0.055 * (0.5 + 1.6 * noise.fbm(round * 1.3 + Vec3{5.0, 2.0, 8.0}, 2)) * std::sin(kTwoPi * (terraces * t + 1.6 * noise.fbm(d * (radius / (0.5 * big + 4.0)), 3))) * (1.0 - t) * smooth(0.0, 0.2, t);
                h = bottom + plan.depth_m * std::pow(std::clamp(step, 0.0, 1.0), 1.35);
                const double lumps = 0.6 + 0.8 * noise.ridged(d * (radius / (0.11 * big + 4.0)), 4);
                if (plan.peak_ring) h += plan.uplift_m * lumps * std::exp(-std::pow((r - 0.42) / 0.075, 2.0)) * (0.7 + 0.5 * noise.fbm(round * 4.0, 2));
                else h += plan.uplift_m * lumps * std::exp(-std::pow(r / 0.15, 2.0));
                h += 0.02 * plan.depth_m * noise.fbm(d * (radius / (0.2 * big + 4.0)), 4) * (1.0 - t);
            }
            h += (rim - top) * smooth(0.75, 1.0, r);
            // The old ground shows only in the topmost wall.
            const double old = 0.5 * smooth(0.82, 1.0, r);
            const double want = h + old * (g - level);
            return ReliefChange{want - g, -70.0 + 50.0 * smooth(floor_r, 1.0, r), 0.95};
        }
        // Outside: the rim falls away as the cube of the distance, with the ejecta's hummocks and radial grooves.
        const double fall = 1.0 / (r * r * r) - 1.0 / (2.9 * 2.9 * 2.9);
        const double grooves = 1.0 + 0.55 * noise.fbm(round * 9.0 + d * (radius / (2.5 * big)), 3) * smooth(1.0, 1.35, r);
        const double hummocks = 0.14 * plan.rim_m * noise.fbm(d * (radius / (0.16 * big + 4.0)), 4) * (1.0 - smooth(1.2, 2.6, r));
        // Just outside the crest the old ground takes over within a tenth of the radius.
        const double old = 0.5 + 0.5 * smooth(1.0, 1.25, r);
        const double want = level + old * (g - level) + rim * fall * grooves + hummocks;
        return ReliefChange{want - g, 45.0, 0.5 * (1.0 - smooth(1.1, 2.4, r))};
    };
    return apply_relief(grid, radius, elevation, fine, l.at, 3.05 * big * plan.stretch, f, limits, plan.crater_km > 900.0);
}

// --- Volcanoes ------------------------------------------------------------------

double volcano_reach_km(const VolcanoShape &v) { return 1.35 * v.radius_km; }

double volcano_height_m(const VolcanoShape &v, double radius, const Vec3 &dir, double built) {
    if (built <= 0.0) return 0.0;
    const Local l(v.at, radius);
    // Lava comes out at a steady rate, so the mountain's size grows as the cube root of its share.
    const double size = std::cbrt(std::min(1.0, built));
    const double big = v.radius_km * size, high = v.height_m * size;
    double x, y;
    l.xy(dir, x, y);
    const double km = std::hypot(x, y);
    if (km > 1.35 * big) return 0.0;
    const GradientNoise noise(hash64(v.seed ^ 0x701CA40ull));
    const double turn = std::atan2(y, x);
    const Vec3 round{std::cos(turn), std::sin(turn), 0.0};
    const double lobes = 1.0 + 0.2 * noise.fbm(round * 2.0, 3) + 0.12 * noise.fbm(dir * (radius / (0.4 * big + 6.0)), 3);
    const double r = km / (big * std::clamp(lobes, 0.7, 1.3));
    if (r >= 1.0) return 0.0;
    const double edge = 1.0 - r;
    switch (v.form) {
        case VolcanoForm::Shield: {
            // Long, gentle flanks, ridged along two or three rift zones, with a shallow summit caldera.
            const double zones = 2.0 + (hash64(v.seed) & 1), phase = kTwoPi * (static_cast<double>(hash64(v.seed ^ 77) >> 11) * 0x1.0p-53);
            const double rift = std::pow(std::max(0.0, std::cos(0.5 * zones * (turn - phase))), 12.0) * edge * smooth(0.05, 0.35, r);
            const double flows = 0.05 * noise.fbm(round * 14.0 + Vec3{0.0, 0.0, r * 2.0}, 3) * std::sin(kPi * r);
            const double pit = 0.09 * (1.0 - smooth(0.045, 0.075, r));
            return high * std::max(0.0, std::pow(edge, 1.25) * (1.0 + flows) + 0.13 * rift - pit * smooth(0.3, 0.6, built));
        }
        case VolcanoForm::Cone: {
            // Steepening to the summit, cut by gullies that widen downhill, with a crater at the top.
            const double body = 0.7 * std::pow(edge, 2.6) + 0.3 * std::pow(edge, 1.3);
            const double gully = noise.ridged(round * 6.5 + Vec3{0.0, 0.0, r * 0.8}, 3);
            const double cut = 0.16 * (gully - 0.5) * std::sin(kPi * std::pow(r, 0.7)) * edge;
            const double pit = 0.11 * (1.0 - smooth(0.03, 0.055, r));
            return high * std::max(0.0, body + cut - pit);
        }
        case VolcanoForm::Caldera: {
            // The mountain that fell in: a broad cone until most of the lava is out, then a ring round a floor.
            const double fallen = smooth(0.8, 0.97, built);
            const double wide = 0.34 * (1.0 + 0.16 * noise.fbm(round * 3.0, 3));
            const double body = 0.45 * std::pow(edge, 1.7) + 0.55 * std::pow(edge, 1.1);
            const double inside = 1.0 - smooth(0.82 * wide, wide, r);
            const double dome = 0.12 * std::exp(-std::pow(r / (0.35 * wide), 2.0)) * (0.7 + 0.6 * noise.ridged(dir * (radius / 9.0), 3));
            const double floor = 0.1 + dome;
            const double gully = 0.1 * (noise.ridged(round * 7.0, 3) - 0.5) * std::sin(kPi * r) * edge;
            return high * std::max(0.0, body + gully + fallen * inside * (floor - body - gully));
        }
        case VolcanoForm::LavaField: {
            // Sheet on sheet, each running out in long tongues of its own: stepped, nearly flat.
            double h = 0.0;
            for (int k = 0; k < 5; ++k) {
                const Vec3 own{3.1 * k, 1.7 * k, 0.6 * r};
                const double tongues = noise.ridged(round * 2.6 + own, 3);
                const double front = (1.0 - 0.13 * k) * (0.30 + 1.05 * tongues + 0.55 * noise.fbm(dir * (radius / (0.32 * big + 8.0)) + own, 4));
                h += 0.2 * (1.0 - smooth(front - 0.10, front, r));
            }
            return high * h * smooth(0.0, 0.12, edge);
        }
    }
    return 0.0;
}

ReliefEdit grow_volcano(const HexGrid &grid, double radius, std::vector<float> &elevation, FineRelief &fine,
                        const VolcanoShape &v, double from, double to, const ReliefLimits &limits) {
    const ReliefFunction f = [&](const Vec3 &d, double) {
        const double a = volcano_height_m(v, radius, d, from), b = volcano_height_m(v, radius, d, to);
        if (a == 0.0 && b == 0.0) return ReliefChange{};
        return ReliefChange{b - a, v.form == VolcanoForm::Cone ? -45.0 : -65.0, b > 0.0 ? 0.6 : 0.0};
    };
    // A flood of lava as wide as a country is the cells' to hold; its fissures have the detail.
    return apply_relief(grid, radius, elevation, fine, v.at, volcano_reach_km(v), f, limits, v.radius_km > volcano::kSheetRadiusKm);
}

}  // namespace societas
