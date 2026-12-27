#include "societas/sim/town_plan.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <unordered_map>

namespace societas {

using namespace town_plan;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kGrid = 32.0;  // metres: the buckets plots and street nodes are looked up in

// A plot's ground, and a street's nodes, for keeping new ones off them.
struct Box {
    double x, y, ax, ay, half_w, half_d;  // (ax, ay) runs along its street
    double age = 0.0;
    int serial = -1;                      // the plot it is
};

double reach_of(const Box &b) { return std::hypot(b.half_w, b.half_d); }

bool apart_on(const Box &a, const Box &b, double ux, double uy) {
    const double gap = std::fabs((b.x - a.x) * ux + (b.y - a.y) * uy);
    const auto half = [&](const Box &o) {
        return o.half_w * std::fabs(o.ax * ux + o.ay * uy) + o.half_d * std::fabs(-o.ay * ux + o.ax * uy);
    };
    return gap >= half(a) + half(b) - 0.05;
}

bool overlap(const Box &a, const Box &b) {
    return !(apart_on(a, b, a.ax, a.ay) || apart_on(a, b, -a.ay, a.ax) || apart_on(a, b, b.ax, b.ay) ||
             apart_on(a, b, -b.ay, b.ax));
}

double box_distance(const Box &b, double x, double y) {
    const double dx = x - b.x, dy = y - b.y;
    const double u = std::max(0.0, std::fabs(dx * b.ax + dy * b.ay) - b.half_w);
    const double v = std::max(0.0, std::fabs(-dx * b.ay + dy * b.ax) - b.half_d);
    return std::hypot(u, v);
}

struct Tip {
    double age;
    double lead;  // it is laid out this long before it is walked, so nothing is built across it
    int order;  // ties go to the earlier tip
    double x, y, dx, dy;
    double way_x, way_y;  // the way it set out
    int street;
    int rank;
    int steps;     // laid so far
    int to_branch; // steps until the next lane leaves it
    int lanes;     // that have left it
    double keep_m; // a street along the water holds this distance from it (0: none)
    bool to_landing;

    bool fill = false;  // not a street's end: a piece of one, come back to for the room left along it

    double turn() const { return age - lead; }
};

struct Later {
    bool operator()(const Tip &a, const Tip &b) const { return a.turn() != b.turn() ? a.turn() > b.turn() : a.order > b.order; }
};

class Planner {
public:
    Planner(const TownSite &site, const TownGround &ground, int homes)
        : site_(site), ground_(ground), want_(std::clamp(homes, 0, kMostPlots)) {}

    TownPlan run(const std::atomic<bool> *cancel) {
        begin();
        while (!tips_.empty() && homes_older_than(tips_.top().turn()) < want_) {
            if (cancel && cancel->load(std::memory_order_relaxed)) return {};
            Tip t = tips_.top();
            tips_.pop();
            if (t.fill) fill(t);
            else if (extend(t)) tips_.push(t);
        }
        for (const TownPlot &p : plan_.homes)
            if (p.kind != PlotKind::Home) plan_.closes.push_back(p);
        std::sort(plan_.closes.begin(), plan_.closes.end(), [](const TownPlot &a, const TownPlot &b) { return a.serial < b.serial; });
        const auto older = [](const TownPlot &a, const TownPlot &b) { return a.age < b.age; };
        std::stable_sort(plan_.homes.begin(), plan_.homes.end(), older);
        std::stable_sort(plan_.yards.begin(), plan_.yards.end(), older);
        std::stable_sort(plan_.compounds.begin(), plan_.compounds.end(), older);
        // Only what nothing still to be laid could come before.
        if (!tips_.empty()) {
            const float known = static_cast<float>(tips_.top().turn());
            const auto cut = [&](std::vector<TownPlot> &plots) {
                plots.erase(std::lower_bound(plots.begin(), plots.end(), known,
                                             [](const TownPlot &p, float age) { return p.age < age; }), plots.end());
            };
            cut(plan_.homes);
            cut(plan_.yards);
            cut(plan_.compounds);
        }
        if (static_cast<int>(plan_.homes.size()) > want_) plan_.homes.resize(static_cast<size_t>(want_));
        return std::move(plan_);
    }

private:
    // One number per question, whatever order they are asked in.
    double whim(int a, int b) const {
        uint64_t h = site_.seed * 0x9E3779B97F4A7C15ull + static_cast<uint64_t>(static_cast<uint32_t>(site_.id));
        h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ull + static_cast<uint64_t>(static_cast<uint32_t>(a));
        h = (h ^ (h >> 27)) * 0x94D049BB133111EBull + static_cast<uint64_t>(static_cast<uint32_t>(b));
        h = (h ^ (h >> 31)) * 0xBF58476D1CE4E5B9ull;
        h = (h ^ (h >> 27)) * 0x94D049BB133111EBull;
        return static_cast<double>((h ^ (h >> 31)) >> 40) / 16777216.0;
    }

    int homes_older_than(double age) const {
        return static_cast<int>(std::lower_bound(ages_.begin(), ages_.end(), age) - ages_.begin());
    }

    static int64_t bucket(double x, double y) {
        const int64_t i = static_cast<int64_t>(std::floor(x / kGrid)), j = static_cast<int64_t>(std::floor(y / kGrid));
        return (i << 32) ^ (j & 0xffffffffll);
    }
    template <class F>
    void near(double x, double y, double reach, F &&f) const {
        const int n = static_cast<int>(std::ceil(reach / kGrid));
        for (int i = -n; i <= n; ++i)
            for (int j = -n; j <= n; ++j) {
                const auto it = cells_.find(bucket(x + i * kGrid, y + j * kGrid));
                if (it != cells_.end() && !f(it->second)) return;
            }
    }

    struct NodeRef {
        double x, y;
        int street, index;
    };
    struct Cell {
        std::vector<Box> boxes;
        std::vector<NodeRef> nodes;
    };

    void begin() {
        double dx = site_.to_water_x, dy = site_.to_water_y;
        const double len = std::hypot(dx, dy);
        const double here = ground_.water_m(0.0, 0.0);
        const bool front = site_.front != Waterfront::None && len > 1e-6;
        double ax, ay;  // the first street's way
        if (front) {
            dx /= len;
            dy /= len;
            ax = -dy;
            ay = dx;
        } else {
            // Along the slope; on level ground, any way its founders liked.
            const double gx = (ground_.height_m(40.0, 0.0) - ground_.height_m(-40.0, 0.0)) / 80.0;
            const double gy = (ground_.height_m(0.0, 40.0) - ground_.height_m(0.0, -40.0)) / 80.0;
            const double grade = std::hypot(gx, gy);
            if (grade > 0.02) {
                ax = -gy / grade;
                ay = gx / grade;
            } else {
                const double a = 2.0 * kPi * whim(1, 0);
                ax = std::cos(a);
                ay = std::sin(a);
            }
            dx = ay;
            dy = -ax;
        }
        const double keep = front && here < 220.0 ? std::max(here, kStreetDry + 6.0) : 0.0;
        // Along the water both ways, down to it, and inland; inland places start with a crooked cross.
        const double skew = front ? 0.0 : 0.5 * (whim(2, 0) - 0.5);
        const double cs = std::cos(skew), sn = std::sin(skew);
        start(ax, ay, 0, 0.0, keep, false);
        start(-ax, -ay, 0, 2.0, keep, false);
        start(dx * cs - dy * sn, dx * sn + dy * cs, front ? 0 : 1, front ? 1.0 : 24.0, 0.0, front);
        start(-dx * cs + dy * sn, -dx * sn - dy * cs, 1, 14.0, 0.0, false);
        round_the_square();
    }

    // The plots that face the square, between the mouths of its streets. Half are built on while the place
    // is a village; the others close the square up after.
    void round_the_square() {
        const double r = kSquare + 0.36 * kPlotDepth;
        const double mouth = std::asin((kStreetHalf + 0.5 * kPlotWidth + 2.0) / r);
        const double each = 2.0 * std::asin((0.5 * kPlotWidth + 0.3) / (r - 0.5 * kPlotDepth));
        std::vector<double> ways;
        for (const TownStreet &s : plan_.streets) ways.push_back(std::atan2(s.nodes[0].y, s.nodes[0].x));
        std::sort(ways.begin(), ways.end());
        int k = 0;
        for (size_t i = 0; i < ways.size(); ++i) {
            const double from = ways[i] + mouth;
            const double room = (i + 1 < ways.size() ? ways[i + 1] : ways[0] + 2.0 * kPi) - mouth - from;
            if (room < 0.0) continue;
            const int n = 1 + static_cast<int>(room / each);
            const double lead = 0.5 * (room - (n - 1) * each);
            for (int j = 0; j < n; ++j, ++k) {
                const double a = from + lead + j * each, ox = std::cos(a), oy = std::sin(a);
                Tip t{};
                t.dx = -oy;
                t.dy = ox;
                const bool later = whim(41, k) < 0.5;
                plot(t, 0.0, 0.0, ox, oy, r, kPlotWidth, kPlotDepth, later ? PlotKind::Infill : PlotKind::Home,
                     8.0 + 60.0 * whim(42, k) + (later ? kInfill * (0.5 + 0.6 * whim(43, k)) : 0.0), 8.0);
            }
        }
    }

    void start(double dx, double dy, int rank, double age, double keep, bool to_landing) {
        Tip t{age, rank == 0 ? 240.0 : 90.0, next_order_++, dx * (kSquare - 5.0), dy * (kSquare - 5.0), dx, dy, dx, dy, -1, rank, 0,
              2 + static_cast<int>(2.0 * whim(3, next_order_)), whim(4, next_order_) < 0.5 ? 1 : 0, keep, to_landing};
        if (ground_.water_m(t.x, t.y) < kStreetDry) return;
        t.street = static_cast<int>(plan_.streets.size());
        plan_.streets.push_back(TownStreet{{{static_cast<float>(t.x), static_cast<float>(t.y), static_cast<float>(age)}}, rank});
        cells_[bucket(t.x, t.y)].nodes.push_back({t.x, t.y, t.street, 0});
        tips_.push(t);
    }

    // Whether someone already lives or works here when the street arrives.
    bool built_on(double x, double y, double age) const {
        bool on = false;
        near(x, y, kGrid, [&](const Cell &c) {
            for (const Box &b : c.boxes) on = on || (b.age < age && box_distance(b, x, y) < kStreetHalf - 0.6);
            return !on;
        });
        return on;
    }

    // Where the street goes next: ahead, bent toward easier ground and (along a bank) the line of the water.
    bool step_from(const Tip &t, double arrives, double &nx, double &ny, double &dx, double &dy) const {
        const double h0 = ground_.height_m(t.x, t.y);
        double best = 1e18;
        static constexpr double kTurns[7] = {0.0, 0.16, -0.16, 0.34, -0.34, 0.55, -0.55};
        for (int i = 0; i < 7; ++i) {
            const double cs = std::cos(kTurns[i]), sn = std::sin(kTurns[i]);
            const double ux = t.dx * cs - t.dy * sn, uy = t.dx * sn + t.dy * cs;
            const double x = t.x + ux * kStep, y = t.y + uy * kStep;
            const double wet = ground_.water_m(x, y);
            if (wet < (t.to_landing ? 4.0 : kStreetDry)) continue;
            const double grade = std::fabs(ground_.height_m(x, y) - h0) / kStep;
            if (grade > kMaxStreetGrade) continue;
            if (built_on(x, y, arrives) || built_on(0.5 * (x + t.x), 0.5 * (y + t.y), arrives)) continue;
            double cost = 34.0 * grade + 5.0 * std::fabs(kTurns[i]) + 1.7 * whim(t.street * 64 + 11, t.steps * 8 + i);
            if (t.keep_m > 0.0) cost += 0.16 * std::fabs(wet - t.keep_m);
            else cost += 3.4 * (1.0 - (ux * t.way_x + uy * t.way_y));  // it means to get somewhere
            if (t.to_landing) cost += 0.05 * wet;
            if (cost < best) {
                best = cost;
                nx = x;
                ny = y;
                dx = ux;
                dy = uy;
            }
        }
        return best < 1e17;
    }

    // Lays the street one step on. False where it ends.
    bool extend(Tip &t) {
        static constexpr double kPace[3] = {1.0, 1.4, 1.75};  // a lane is built up later than a street as far out
        const double pace = kPace[t.rank] * (t.keep_m > 0.0 ? 0.8 : 1.0);
        const double age = t.age + kStep * pace * (1.0 + t.age / kCloseUp);
        double nx = 0, ny = 0, dx = 0, dy = 0;
        if (!step_from(t, age, nx, ny, dx, dy)) {
            if (t.to_landing) land(t);
            return false;
        }
        // It stops at another street (a crossing). A plot someone already lives on turns it back; ground
        // no one has built on yet gives way to it.
        bool blocked = false, joined = false;
        std::vector<Box> yields;
        double jx = 0, jy = 0, jd = 1e9;
        near(nx, ny, kGrid, [&](const Cell &c) {
            for (const NodeRef &n : c.nodes) {
                if (n.street == t.street) continue;
                const double d = std::hypot(n.x - nx, n.y - ny);
                // The first street goes on across a lane that got there before it.
                if (t.rank == 0 && plan_.streets[static_cast<size_t>(n.street)].rank > 0) continue;
                if (d < kStep * 0.95 && d < jd && !(t.steps == 0 && std::hypot(n.x - t.x, n.y - t.y) < 8.0)) {
                    jd = d;
                    jx = n.x;
                    jy = n.y;
                    joined = true;
                }
            }
            for (const Box &b : c.boxes) {
                if (box_distance(b, nx, ny) >= kStreetHalf - 0.6 &&
                    box_distance(b, 0.5 * (nx + t.x), 0.5 * (ny + t.y)) >= kStreetHalf - 0.6) continue;
                blocked = blocked || b.age < age;
                yields.push_back(b);
            }
            return !blocked;
        });
        // Into the square: nothing but its own first streets.
        if (std::hypot(nx, ny) < kSquare - 6.0) blocked = true;
        if (blocked) return false;
        for (const Box &b : yields) give_up(b, age);
        TownStreet &street = plan_.streets[static_cast<size_t>(t.street)];
        if (joined) {
            street.nodes.push_back({static_cast<float>(jx), static_cast<float>(jy), static_cast<float>(age)});
            return false;
        }
        const int index = static_cast<int>(street.nodes.size());
        street.nodes.push_back({static_cast<float>(nx), static_cast<float>(ny), static_cast<float>(age)});
        cells_[bucket(nx, ny)].nodes.push_back({nx, ny, t.street, index});
        const double from_x = t.x, from_y = t.y;
        t.x = nx;
        t.y = ny;
        t.dx = dx;
        t.dy = dy;
        t.age = age;
        ++t.steps;
        const double mx = 0.5 * (from_x + nx), my = 0.5 * (from_y + ny);
        Tip later = t;
        later.fill = true;
        later.order = next_order_++;
        later.x = mx;
        later.y = my;
        later.age = age + kFill;
        later.lead = 0.0;
        tips_.push(later);
        const bool branch = --t.to_branch <= 0 && t.rank < 2;
        // Lanes leave by either side in turn. Of every four, two are walked from the start; the ground kept
        // for the others is a way out to the fields until the place has grown enough to build along it.
        const int turn = t.lanes % 4, side = turn & 1 ? 1 : -1;
        frontage(t, mx, my, branch ? side : 0);
        if (branch) {
            const double a = side * (0.5 * kPi + 0.5 * (whim(t.street, 700 + t.steps) - 0.5));
            Tip lane = t;
            lane.order = next_order_++;
            lane.dx = dx * std::cos(a) - dy * std::sin(a);
            lane.dy = dx * std::sin(a) + dy * std::cos(a);
            lane.x = mx;
            lane.y = my;
            lane.way_x = lane.dx;
            lane.way_y = lane.dy;
            lane.rank = t.rank + 1;
            lane.age = age + 12.0 + (turn < 2 ? 0.0 : kLaterLane * (0.7 + 0.6 * whim(t.street, 500 + t.steps)));
            lane.lead = 0.0;
            lane.steps = 0;
            lane.keep_m = 0.0;
            lane.to_landing = false;
            lane.to_branch = 2 + static_cast<int>(2.0 * whim(t.street, 900 + t.steps));
            lane.lanes = whim(t.street, 800 + t.steps) < 0.5 ? 1 : 0;
            lane.street = static_cast<int>(plan_.streets.size());
            plan_.streets.push_back(TownStreet{{{static_cast<float>(mx), static_cast<float>(my), static_cast<float>(lane.age)}}, lane.rank});
            tips_.push(lane);
            ++t.lanes;
            t.to_branch = 2 + static_cast<int>(2.0 * whim(t.street, 600 + t.steps));
        }
        const int most = t.rank == 0 ? 220 : t.rank == 1 ? 60 : 16;
        if (t.to_landing && ground_.water_m(nx, ny) < kStreetDry + 4.0) {
            land(t);
            return false;
        }
        return t.steps < most;
    }

    // An old quarter closes up: houses go wherever one fits, along a street and in the ground behind it.
    void fill(const Tip &t) {
        static constexpr double kAlong[5] = {0.0, 4.0, -4.0, 7.5, -7.5};
        for (int side : {1, -1}) {
            const double ox = -t.dy * side, oy = t.dx * side;
            for (int row = 0; row < 3; ++row) {
                const int k = t.steps * 8 + row * 2 + (side > 0);
                const double set = kStreetHalf + 0.5 * kPlotDepth + row * (kPlotDepth + 0.8) + 1.6 * whim(t.street, 1200 + k);
                for (double along : kAlong)
                    if (plot(t, t.x + t.dx * along, t.y + t.dy * along, ox, oy, set, kPlotWidth, kPlotDepth,
                             row == 0 ? PlotKind::Infill : PlotKind::Backland, t.age + 160.0 * whim(t.street, 1600 + k), t.age)) break;
            }
        }
    }

    void land(const Tip &t) {
        if (plan_.has_landing || ground_.water_m(t.x, t.y) > 70.0) return;
        plan_.has_landing = true;
        plan_.landing_x = static_cast<float>(t.x);
        plan_.landing_y = static_cast<float>(t.y);
        plan_.landing_age = static_cast<float>(t.age);
        plan_.landing_water_m = static_cast<float>(std::max(0.0, ground_.water_m(t.x, t.y)));
    }

    // The plots either side of the piece of street just laid, about its middle; none where a lane leaves it.
    void frontage(const Tip &t, double mx, double my, int lane_side) {
        // Ground for a large work, reaching on ahead of the street's end; on the other side where the water or
        // a slope takes the first choice. A village has one near its square. The others stand farther out, so
        // the middle of the place is houses.
        const int every = t.rank == 0 ? 16 : 20;
        const bool first_work = t.rank == 0 && t.steps == 3 && plan_.compounds.empty();
        if (t.rank < 2 && (first_work || t.steps % every == (t.rank == 0 ? 9 : 6))) {
            const int first = whim(t.street, 37 + t.steps / every) < 0.5 ? 1 : -1;
            const double ahead = 0.5 * kCompoundWidth - 9.0;
            for (int side : {first, -first})
                if (side != lane_side && plot(t, mx + t.dx * ahead, my + t.dy * ahead, -t.dy * side, t.dx * side,
                                              kStreetHalf + 0.5 * kCompoundDepth + 1.0, kCompoundWidth, kCompoundDepth,
                                              PlotKind::Compound, t.age)) break;
        }
        for (int side : {1, -1}) {
            if (side == lane_side) continue;
            const double ox = -t.dy * side, oy = t.dx * side;
            const int k = t.steps * 2 + (side > 0);
            const double r = whim(t.street * 64 + 23, k);
            // Barns, pens and workshops want ground, off the first streets' fronts.
            // One early on each of the first streets: a village of ten homes has its granary and its pen.
            const bool first_yard = t.rank == 0 && t.steps == 2 && side == (whim(t.street, 31) < 0.5 ? 1 : -1);
            const bool yard = first_yard || (t.rank > 0 ? r < 0.10 : t.steps > 2 && r < 0.08);
            const double on = 0.5 * kYardWidth - 9.0;  // clear of the last plot on this side
            if (yard && plot(t, mx + t.dx * on, my + t.dy * on, ox, oy, kStreetHalf + 0.5 * kYardDepth + 1.0, kYardWidth, kYardDepth, PlotKind::Yard, t.age + 6.0 * whim(t.street, 40 + k)))
                continue;
            const double set = kStreetHalf + 0.5 * kPlotDepth + 2.4 * whim(t.street, 80 + k);
            // Three in ten of the first plots stay a garden until the place fills in.
            const bool gap = whim(t.street * 64 + 29, k) < (t.rank == 0 ? 0.24 : 0.36);
            const double age = t.age + 9.0 * whim(t.street, 120 + k) + (gap ? kInfill * (0.7 + 0.6 * whim(t.street, 160 + k)) : 0.0);
            if (!plot(t, mx, my, ox, oy, set, kPlotWidth, kPlotDepth, gap ? PlotKind::Infill : PlotKind::Home, age, t.age)) continue;
            const double wait = whim(t.street * 64 + 31, k) < 0.6 ? kBackland : 2.0 * kBackland;
            plot(t, mx, my, ox, oy, set + kPlotDepth + 1.0, kPlotWidth, kPlotDepth, PlotKind::Backland,
                 age + wait * (0.7 + 0.6 * whim(t.street, 200 + k)), gap ? t.age : age);
        }
    }

    bool plot(const Tip &t, double mx, double my, double ox, double oy, double set, double width, double depth,
              PlotKind kind, double age, double since = 0.0) {
        const Box b{mx + ox * set, my + oy * set, t.dx, t.dy, 0.5 * width, 0.5 * depth, age, next_plot_++};
        const double reach = reach_of(b);
        if (std::hypot(b.x, b.y) < kSquare + 0.35 * depth) return false;
        const double wet = ground_.water_m(b.x, b.y);
        if (wet < kPlotDry + 0.5 * (depth - kPlotDepth)) return false;
        bool free = true;
        near(b.x, b.y, reach + 0.7 * kCompoundWidth, [&](const Cell &c) {
            for (const Box &o : c.boxes) free = free && !overlap(b, o);
            for (const NodeRef &n : c.nodes) free = free && box_distance(b, n.x, n.y) >= kStreetHalf - 0.6;
            return free;
        });
        if (!free) return false;
        // The house's own ground: its corners and middle.
        const double most = kind == PlotKind::Compound ? 14.0 : 4.5;
        const double hw = std::min(0.5 * width, most), hd = std::min(0.5 * depth, most);
        double lo = 1e18, hi = -1e18;
        for (int i = 0; i < 5; ++i) {
            const double u = i == 4 ? 0.0 : (i & 1 ? hw : -hw), v = i == 4 ? 0.0 : (i & 2 ? hd : -hd);
            const double h = ground_.height_m(b.x + b.ax * u - b.ay * v, b.y + b.ay * u + b.ax * v);
            lo = std::min(lo, h);
            hi = std::max(hi, h);
        }
        if (hi - lo > kMaxPlotGrade * 2.0 * std::hypot(hw, hd)) return false;
        cells_[bucket(b.x, b.y)].boxes.push_back(b);
        TownPlot p;
        p.serial = b.serial;
        p.x = static_cast<float>(b.x);
        p.y = static_cast<float>(b.y);
        p.face = static_cast<float>(std::atan2(-oy, -ox));
        p.age = static_cast<float>(age);
        p.since = static_cast<float>(since);
        p.kind = kind;
        p.on_square = kind < PlotKind::Yard && std::hypot(b.x, b.y) < kSquare + 16.0;
        p.on_main = t.rank == 0;
        p.by_water = wet < 48.0;
        p.water_m = static_cast<float>(wet);
        if (kind == PlotKind::Yard) {
            plan_.yards.push_back(p);
        } else if (kind == PlotKind::Compound) {
            plan_.compounds.push_back(p);
        } else {
            plan_.homes.push_back(p);
            ages_.insert(std::upper_bound(ages_.begin(), ages_.end(), age), age);
        }
        return true;
    }

    // A plot no one has built on gives way to a street that arrives at `age`.
    void give_up(const Box &b, double age) {
        std::vector<Box> &boxes = cells_[bucket(b.x, b.y)].boxes;
        boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [&](const Box &o) { return o.serial == b.serial; }), boxes.end());
        const auto is = [&](const TownPlot &p) { return p.serial == b.serial; };
        const auto home = std::find_if(plan_.homes.begin(), plan_.homes.end(), is);
        if (home != plan_.homes.end()) {
            ages_.erase(std::lower_bound(ages_.begin(), ages_.end(), b.age));
            if (home->kind != PlotKind::Home) {
                plan_.closes.push_back(*home);
                plan_.closes.back().age = static_cast<float>(age);
            }
            plan_.homes.erase(home);
            return;
        }
        for (std::vector<TownPlot> *plots : {&plan_.yards, &plan_.compounds}) {
            const auto at = std::find_if(plots->begin(), plots->end(), is);
            if (at != plots->end()) plots->erase(at);
        }
    }

    const TownSite site_;
    const TownGround &ground_;
    const int want_;
    TownPlan plan_;
    std::priority_queue<Tip, std::vector<Tip>, Later> tips_;
    std::unordered_map<int64_t, Cell> cells_;
    int next_order_ = 0;
    int next_plot_ = 0;
    std::vector<double> ages_;  // of the homes, sorted
};

}  // namespace

float TownPlan::age_of(int homes_built) const {
    if (homes_built <= 0 || homes.empty()) return 0.0f;
    return homes[std::min(homes.size(), static_cast<size_t>(homes_built)) - 1].age;
}

TownPlan plan_town(const TownSite &site, const TownGround &ground, int homes, const std::atomic<bool> *cancel) {
    return Planner(site, ground, homes).run(cancel);
}

int home_plots(double people) {
    if (people <= 0.0) return 0;
    const double n = people <= 600.0 ? people / 6.0 : 100.0 * std::pow(people / 600.0, 0.68);
    return std::clamp(static_cast<int>(std::lround(n)), 1, kMostPlots);
}

}  // namespace societas
