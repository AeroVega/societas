// The passes of sim/powers.h on the land: where one would bring two places nearer (shown while the
// tool is held), and the cut or the rockfall the player sees where one was opened or closed.
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>
#include <unordered_set>

#include "societas/sim/fine_relief.h"
#include "societas/sim/powers.h"
#include "societas/sim/region.h"
#include "societas/sim/society.h"
#include "societas/util/parallel.h"
#include "society_internal.h"

namespace societas {

bool pass_ground(SocietyWorld &world, int c) {
    return world.land(c).land && (world.height_m(c) > 600.0 || world.slope_m_per_km(c) > 12.0);
}

std::vector<int32_t> pass_cells(SocietyWorld &world, int c) {
    std::vector<int32_t> out{c};
    for (int e = world.grid().neighbor_begin(c); e < world.grid().neighbor_end(c); ++e) {
        const int k = world.grid().neighbor(e);
        if (world.land(k).land && pass_ground(world, k)) out.push_back(k);
    }
    return out;
}

namespace detail {

bool runs_through(const std::vector<int32_t> &path, const std::vector<int32_t> &cells) {
    return std::any_of(path.begin(), path.end(),
                       [&](int32_t c) { return std::find(cells.begin(), cells.end(), c) != cells.end(); });
}

}  // namespace detail

namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

// The days by land from each of some places to every district around it.
struct Ways {
    std::vector<std::unordered_map<int32_t, float>> days;

    Ways(SocietyWorld &world, const std::vector<const Group *> &from) : days(from.size()) {
        parallel_for(static_cast<int>(from.size()), parallel_threads(), [&](int b, int e) {
            SocietyWorld::ThreadSearch mine(world);
            for (int i = b; i < e; ++i)
                for (const int32_t c : world.trade_search({from[static_cast<size_t>(i)]->cell}, {0}, powers::kPassWayDays))
                    days[static_cast<size_t>(i)].emplace(c, static_cast<float>(world.searched_cost(c)));
        }, 1);
    }
    double to(size_t i, int32_t c) const {
        const auto it = days[i].find(c);
        return it == days[i].end() ? kInf : static_cast<double>(it->second);
    }
};

// What a shorter way between two places is worth: the days saved, more between larger places and on shorter ways.
double worth_of(double saved, const Group &a, const Group &b, double after) {
    return saved * std::sqrt(std::min(a.population, b.population)) / (2.0 + after);
}

}  // namespace

std::vector<PassWay> pass_ways(const Society &s, SocietyWorld &world, int cell, const std::vector<int32_t> &cells, bool open) {
    // The largest places near it, and the nearest.
    std::vector<const Group *> near;
    for (const Group &g : s.groups)
        if (world.distance_km(cell, g.cell) < powers::kPassReachKm) near.push_back(&g);
    std::sort(near.begin(), near.end(), [](const Group *a, const Group *b) {
        return a->population != b->population ? a->population > b->population : a->id < b->id;
    });
    if (near.size() > 12) {
        std::stable_sort(near.begin() + 12, near.end(),
                         [&](const Group *a, const Group *b) { return world.distance_km(cell, a->cell) < world.distance_km(cell, b->cell); });
        near.resize(std::min<size_t>(near.size(), 60));
    }
    const std::vector<std::pair<int32_t, float>> before = world.passes();
    std::vector<std::pair<int32_t, float>> after = before;
    for (const int32_t k : cells) after.emplace_back(k, static_cast<float>(open ? powers::kPassOpen : powers::kPassClosed));
    const Ways ways(world, near);
    std::vector<double> through(near.size());
    if (open) world.set_passes(after);
    world.trade_search({cell}, {0}, powers::kPassWayDays);
    for (size_t i = 0; i < near.size(); ++i) through[i] = world.searched_cost(near[i]->cell);
    if (open) world.set_passes(before);
    struct Pair {
        size_t a, b;
        double worth;
    };
    std::vector<Pair> pairs;
    for (size_t i = 0; i < near.size(); ++i)
        for (size_t j = i + 1; j < near.size(); ++j) {
            const double by = through[i] + through[j], now = std::min(ways.to(i, near[j]->cell), powers::kPassWayDays);
            if (!std::isfinite(by)) continue;
            if (near[i]->people == near[j]->people && world.distance_km(near[i]->cell, near[j]->cell) < 45.0) continue;
            // Opened, how much nearer they come by it; closed, whether their way runs through it now.
            if (open ? now - by > 0.5 : by < now + 0.05)
                pairs.push_back({i, j, worth_of(open ? now - by : 1.0, *near[i], *near[j], by)});
        }
    std::sort(pairs.begin(), pairs.end(), [](const Pair &a, const Pair &b) {
        return a.worth != b.worth ? a.worth > b.worth : (a.a != b.a ? a.a < b.a : a.b < b.b);
    });
    // Their real ways, now and after: the first three that change.
    if (pairs.size() > 24) pairs.resize(24);
    std::vector<PassWay> tried;
    for (const Pair &p : pairs) tried.push_back({near[p.a]->id, near[p.b]->id, world.land_way(near[p.a]->cell, near[p.b]->cell).days, -1.0});
    world.set_passes(after);
    std::vector<PassWay> out;
    for (size_t i = 0; i < pairs.size() && out.size() < 3; ++i) {
        PassWay w = tried[i];
        w.after = world.land_way(near[pairs[i].a]->cell, near[pairs[i].b]->cell).days;
        if (std::fabs((w.after < 0.0 ? 999.0 : w.after) - (w.before < 0.0 ? 999.0 : w.before)) >= 0.5) out.push_back(w);
    }
    world.set_passes(before);
    return out;
}

// --- Where a pass would matter -------------------------------------------------------------------

std::vector<PassSite> pass_sites(const Society &s, SocietyWorld &world, const Vec3 &center, size_t most) {
    const HexGrid &grid = world.grid();
    const double cell_km = std::sqrt(4.0 * kPi / grid.cell_count()) * world.radius_km();
    // The larger places near the view, no two of them close together: a pass is for the country, not a street.
    std::vector<const Group *> near;
    for (const Group &g : s.groups)
        if (world.distance_km(center, grid.center(g.cell)) < powers::kPassViewKm) near.push_back(&g);
    std::sort(near.begin(), near.end(), [](const Group *a, const Group *b) {
        return a->population != b->population ? a->population > b->population : a->id < b->id;
    });
    std::vector<const Group *> from;
    for (const Group *g : near) {
        if (from.size() >= powers::kPassPlaces) break;
        if (std::none_of(from.begin(), from.end(), [&](const Group *o) { return world.distance_km(o->cell, g->cell) < 1.6 * cell_km; }))
            from.push_back(g);
    }
    const int n = static_cast<int>(from.size());
    if (n < 2) return {};
    const Ways ways(world, from);
    std::vector<int32_t> tried;
    {
        std::unordered_set<int32_t> seen;
        for (const auto &d : ways.days)
            for (const auto &[c, t] : d)
                if (seen.insert(c).second) tried.push_back(c);
        std::sort(tried.begin(), tried.end());
    }
    std::unordered_set<int32_t> open;
    for (const auto &[c, f] : world.passes())
        if (f < 1.0f) open.insert(c);
    // The way from each place to the middle of a pass there: as now, with the last steps over opened ground.
    std::vector<PassSite> found;
    std::vector<double> in(static_cast<size_t>(n));
    const auto opened = [&](int32_t k) { return std::max(0.25, world.travel(k) * powers::kPassOpen); };
    for (const int32_t c : tried) {
        if (open.count(c) || !pass_ground(world, c) || world.travel(c) < powers::kPassMinDays) continue;
        const std::vector<int32_t> cells = pass_cells(world, c);
        const double middle = opened(c);
        std::fill(in.begin(), in.end(), kInf);
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int32_t k = grid.neighbor(e);
            const bool eased = std::find(cells.begin(), cells.end(), k) != cells.end();
            const double own = world.travel(k), now = eased ? opened(k) : own;
            const double step = 0.5 * (now + middle) * grid.neighbor_distance(e) * world.radius_km() / cell_km;
            for (int i = 0; i < n; ++i)
                in[static_cast<size_t>(i)] = std::min(in[static_cast<size_t>(i)], std::max(0.0, ways.to(static_cast<size_t>(i), k) - 0.5 * (own - now)) + step);
        }
        PassSite best;
        double most_worth = 0.0;
        for (int i = 0; i < n; ++i) {
            if (!std::isfinite(in[static_cast<size_t>(i)])) continue;
            for (int j = i + 1; j < n; ++j) {
                const double after = in[static_cast<size_t>(i)] + in[static_cast<size_t>(j)];
                if (!(after < powers::kPassWayDays)) continue;
                const Group &a = *from[static_cast<size_t>(i)], &b = *from[static_cast<size_t>(j)];
                const double before = std::min(ways.to(static_cast<size_t>(i), b.cell), ways.to(static_cast<size_t>(j), a.cell));
                const double saved = std::min(before, powers::kPassWayDays) - after;
                if (saved < 1.0) continue;
                const double worth = worth_of(saved, a, b, after);
                if (worth <= most_worth) continue;
                most_worth = worth;
                best = {c, a.id, b.id, std::isfinite(before) ? before : -1.0, after, worth, cells};
            }
        }
        if (best.cell >= 0) found.push_back(std::move(best));
    }
    std::sort(found.begin(), found.end(), [](const PassSite &a, const PassSite &b) { return a.worth != b.worth ? a.worth > b.worth : a.cell < b.cell; });
    // One for each two places, and none beside a better one.
    std::vector<PassSite> out;
    for (PassSite &p : found) {
        if (out.size() >= 2 * most) break;   // (their real ways, below, save some of them too little)
        if (std::none_of(out.begin(), out.end(), [&](const PassSite &o) {
                return (o.a == p.a && o.b == p.b) || world.distance_km(o.cell, p.cell) < 3.2 * cell_km;
            }) && out_of_reach(s, world, PlayerTool::Pass, world.grid().center(p.cell)).empty())
            out.push_back(std::move(p));
    }
    // What the preview there will say: its first way, or no place for a pass after all.
    std::vector<PassSite> sure;
    for (PassSite &p : out) {
        if (sure.size() >= most) break;
        const std::vector<PassWay> ways_there = pass_ways(s, world, p.cell, p.cells, true);
        if (ways_there.empty()) continue;
        const PassWay &w = ways_there.front();
        if (w.after < 0.0 || (w.before >= 0.0 && w.before - w.after < 1.0)) continue;
        if (std::any_of(sure.begin(), sure.end(), [&](const PassSite &o) { return o.a == w.a && o.b == w.b; })) continue;
        p.a = w.a;
        p.b = w.b;
        p.before = w.before;
        p.after = w.after;
        sure.push_back(std::move(p));
    }
    return sure;
}

// --- The cut and the rockfall --------------------------------------------------------------------

namespace {

constexpr double kFloorKm = 2.4;         // half the breadth of a pass's floor
constexpr double kWallMPerKm = 190.0;    // how steeply its sides go up
constexpr double kReachKm = 13.0;        // and no ground further from its middle line is touched
constexpr double kLeastCutM = 420.0;     // how deep it is cut at least, at its middle
constexpr double kFallM = 620.0;         // how high a rockfall stands in it
constexpr double kFallAlongKm = 6.5, kFallAcrossKm = 11.0;

// The middle line of a pass: from one low neighbour through the district to the one across from it, as
// its travellers go, with the height of its floor along it.
struct Line {
    std::vector<Vec3> at;
    std::vector<double> floor_m;
    double length_km = 0.0;
};

Line pass_line(const HexGrid &grid, double radius_km, const std::vector<float> &elevation, double sea_m, int c) {
    Line line;
    const int b = grid.neighbor_begin(c), n = grid.neighbor_count(c);
    const auto height = [&](int k) { return static_cast<double>(elevation[static_cast<size_t>(k)]); };
    int best_i = -1, best_j = -1;
    double lowest = kInf;
    const Vec3 mid = grid.center(c);
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) {
            const int k = grid.neighbor(b + i), l = grid.neighbor(b + j);
            if (height(k) <= sea_m || height(l) <= sea_m) continue;
            const Vec3 u = normalize(grid.center(k) - mid), v = normalize(grid.center(l) - mid);
            const double bend = 1.0 + dot(u, v);   // 0 straight across
            if (bend > 0.6) continue;
            const double cost = height(k) + height(l) + 300.0 * bend;
            if (cost < lowest) {
                lowest = cost;
                best_i = k;
                best_j = l;
            }
        }
    if (best_i < 0) return line;
    const Vec3 a = grid.center(best_i), z = grid.center(best_j);
    const double ends = 0.5 * (height(best_i) + height(best_j));
    double saddle = std::min(ends + 0.2 * std::max(0.0, height(c) - ends), height(c) - kLeastCutM);
    saddle = std::max(saddle, sea_m + 25.0);
    constexpr int kSteps = 24;
    for (int k = -kSteps; k <= kSteps; ++k) {
        const double t = std::fabs(k) / static_cast<double>(kSteps);   // 0 in the middle, 1 at either end
        const Vec3 &end = k < 0 ? a : z, &other = k < 0 ? z : a;
        // Through the middle without a corner: the way in turns into the way out.
        const Vec3 along = (end - other) * 0.5;
        const double t2 = t * t, t3 = t2 * t;
        line.at.push_back(normalize(mid * (2 * t3 - 3 * t2 + 1) + along * (t3 - 2 * t2 + t) + end * (3 * t2 - 2 * t3)));
        const double end_m = height(k < 0 ? best_i : best_j);
        line.floor_m.push_back(saddle + (end_m - saddle) * smooth01(t));
    }
    for (size_t k = 1; k < line.at.size(); ++k) line.length_km += angle_between(line.at[k - 1], line.at[k]) * radius_km;
    return line;
}

}  // namespace

void shape_pass(const HexGrid &grid, double radius_km, const std::vector<float> &elevation, FineRelief &fine, double sea_m,
                uint64_t seed, const ReliefLimits &limits, const Pass &pass, const std::function<double(const Vec3 &)> &room) {
    const Line line = pass_line(grid, radius_km, elevation, sea_m, pass.cell);
    if (line.at.empty()) return;
    const GradientNoise noise = terrain_noise(seed);
    const size_t last = line.at.size() - 1;
    const auto shape = [&](const Vec3 &d, double ground_m) -> ReliefChange {
        // The nearest point of the middle line.
        double off = 1e9, at = 0.0;
        for (size_t k = 0; k < last; ++k) {
            const Vec3 step = line.at[k + 1] - line.at[k];
            const double t = std::clamp(dot(d - line.at[k], step) / std::max(dot(step, step), 1e-18), 0.0, 1.0);
            const double km = length(d - (line.at[k] + step * t)) * radius_km;
            if (km < off) {
                off = km;
                at = static_cast<double>(k) + t;
            }
        }
        if (off >= kReachKm + 4.0) return {};
        const Vec3 p = d * (radius_km / 9.0);
        const double wander = noise.fbm(p + Vec3{3.0, 1.0, 7.0}, 3), lumps = noise.fbm(p * 3.1 + Vec3{8.0, 5.0, 2.0}, 3);
        const double free = room ? std::clamp(room(d), 0.0, 1.0) : 1.0;
        if (free <= 0.0) return {};
        if (!pass.open) {
            // A slope came down into it: a high, broken heap from side to side, steep at its foot.
            const double along = (at / static_cast<double>(last) - 0.5) * line.length_km;
            const double heap = smooth01(1.25 * (1.0 - std::fabs(along + 1.6 * wander) / kFallAlongKm)) *
                                smooth01(1.25 * (1.0 - off / kFallAcrossKm));
            if (heap <= 0.0) return {};
            return {kFallM * heap * (0.85 + 0.55 * lumps) * free, 2.2, 0.85 * heap * free};
        }
        const size_t k = std::min(static_cast<size_t>(at), last - 1);
        const double floor_m = line.floor_m[k] + (line.floor_m[k + 1] - line.floor_m[k]) * (at - static_cast<double>(k));
        const double side = std::max(0.0, off * (1.0 + 0.45 * wander) - kFloorKm);
        const double to = floor_m + kWallMPerKm * side * (1.0 + 0.10 * side);
        const double cut = std::max(0.0, ground_m - to) * (1.0 - smooth01((off - 0.7 * kReachKm) / (0.3 * kReachKm)));
        if (cut <= 0.0) return {};
        return {-cut * free, 0.12, 0.9 * smooth01(1.0 - side / 1.5) * smooth01(cut / 60.0) * free};
    };
    // Only what is drawn is reshaped. The cells keep their heights, which the climate, the rivers and the
    // days to cross are worked out from (a pass has its own factor on those: set_passes).
    std::vector<float> cells = elevation;
    const ReliefEdit edit = apply_relief(grid, radius_km, cells, fine, grid.center(pass.cell), 0.6 * line.length_km + kReachKm, shape, limits);
    std::vector<std::pair<int32_t, float>> back;
    for (size_t i = 0; i < edit.cells.size(); ++i)
        back.emplace_back(edit.cells[i], edit.before[i] - cells[static_cast<size_t>(edit.cells[i])]);
    shift_cells(grid, radius_km, cells, fine, back, limits);
}

}  // namespace societas
