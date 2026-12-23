#include "societas/sim/river_course.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "societas/util/vec3.h"

namespace societas::courses {

namespace {

double smooth01(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}
Point operator+(const Point &a, const Point &b) { return {a.x + b.x, a.y + b.y}; }
Point operator-(const Point &a, const Point &b) { return {a.x - b.x, a.y - b.y}; }
Point operator*(const Point &a, double k) { return {a.x * k, a.y * k}; }
double length(const Point &a) { return std::hypot(a.x, a.y); }
Point left_of(const Point &a) { return {-a.y, a.x}; }

double hashed(uint32_t seed, int k) {
    uint32_t h = seed * 2654435761u ^ (static_cast<uint32_t>(k) * 0x9E3779B9u + 0x7F4A7C15u);
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h / 4294967296.0;
}
// A slow wave from 0 to 1 along `x`, a new height at each whole number.
double wave(uint32_t seed, double x) {
    const int i = static_cast<int>(std::floor(x));
    return hashed(seed, i) + (hashed(seed, i + 1) - hashed(seed, i)) * smooth01(x - i);
}

struct Curve {
    Point a, b, m0, m1;
    Point at(double t) const {
        const double t2 = t * t, t3 = t2 * t;
        return a * (2 * t3 - 3 * t2 + 1) + m0 * (t3 - 2 * t2 + t) + b * (3 * t2 - 2 * t3) + m1 * (t3 - t2);
    }
    Point way(double t) const {
        const double t2 = t * t;
        const Point d = a * (6 * t2 - 6 * t) + m0 * (3 * t2 - 4 * t + 1) + b * (6 * t - 6 * t2) + m1 * (3 * t2 - 2 * t);
        return d * (1.0 / std::max(length(d), 1e-9));
    }
};

// Leaves out the points of a line that lie within `error` of the line without them.
std::vector<Point> thinned(const std::vector<Point> &line, double error) {
    std::vector<uint8_t> kept(line.size(), 0);
    kept.front() = kept.back() = 1;
    std::vector<std::pair<size_t, size_t>> open{{0, line.size() - 1}};
    while (!open.empty()) {
        const auto [from, to] = open.back();
        open.pop_back();
        const Point span = line[to] - line[from];
        const double span2 = std::max(span.x * span.x + span.y * span.y, 1e-12);
        double worst = error;
        size_t at = 0;
        for (size_t i = from + 1; i < to; ++i) {
            const Point d = line[i] - line[from];
            const double t = std::clamp((d.x * span.x + d.y * span.y) / span2, 0.0, 1.0);
            const double away = length(d - span * t);
            if (away > worst) {
                worst = away;
                at = i;
            }
        }
        if (at == 0) continue;
        kept[at] = 1;
        open.push_back({from, at});
        open.push_back({at, to});
    }
    std::vector<Point> out;
    for (size_t i = 0; i < line.size(); ++i)
        if (kept[i]) out.push_back(line[i]);
    return out;
}

}  // namespace

double turning(double slope_m_per_km, double half_km, double rock) {
    const double slow = 1.0 / (1.0 + std::pow(std::max(0.0, slope_m_per_km) / 2.6, 1.15));
    const double size = 0.80 + 0.20 * smooth01((half_km - 0.015) / 0.05);
    return (0.26 + 1.52 * slow * (1.0 - 0.62 * std::clamp(rock, 0.0, 1.0))) * size;
}

std::vector<Point> course(const Point &a, const Point &b, const Point &start, const Point &finish, double half_km,
                          double turn, uint32_t seed, std::vector<std::vector<Point>> *oxbows) {
    std::vector<Point> out{a};
    const double span = length(b - a);
    if (span < 1e-3) {
        out.push_back(b);
        return out;
    }
    // The valley: an easy curve between the two places that also wanders a little to each side.
    const Curve axis{a, b, start * (0.95 * span), finish * (0.95 * span)};
    const double sway = span * (0.035 + 0.05 * hashed(seed, 901)) * (hashed(seed, 902) < 0.5 ? -1.0 : 1.0);
    const double sway_phase = 1.2 * (hashed(seed, 903) - 0.5);
    auto valley = [&](double t, Point &way) {
        way = axis.way(t);
        const double s = std::sin(kPi * t);
        return axis.at(t) + left_of(way) * (sway * s * s * std::sin(kTwoPi * t + sway_phase));
    };
    // The channel swings across it. Its direction, not its place, follows a sine (Langbein and Leopold),
    // which is what gives a river's loops their full round shape; the third harmonic leans them
    // downstream. A bend is about eleven times as long as the river is wide.
    const double width = 2.0 * half_km;
    const double bend_km = std::clamp(11.0 * width, 3.3, 9.0);
    const int steps = 28;  // (thinned at the end, so that only the tight turns keep them all)
    // The drift along the valley for each kilometre of channel (the Bessel function J0 of the turn).
    auto onward = [](double w) { return 1.0 - w * w / 4.0 + w * w * w * w / 64.0 - w * w * w * w * w * w / 2304.0; };
    std::vector<double> along{0.0}, aside{0.0}, turns{0.0};
    double phase = kTwoPi * hashed(seed, 904), x = 0.0, y = 0.0;
    for (int i = 0; x < span && i < 4000; ++i) {
        const double here = x / bend_km;
        const double long_bend = bend_km * (0.72 + 0.62 * wave(seed + 17, here * 0.8));
        double w = turn * (0.62 + 0.55 * wave(seed + 5, here * 0.9 + 0.5));
        w = std::min(w, 1.95) * smooth01(std::min(x, span - x) / (0.75 * bend_km));
        const double ds = long_bend / std::max(0.22, onward(w)) / steps;
        phase += kTwoPi / steps;
        const double angle = w * std::sin(phase) + w * w * w * (std::cos(3.0 * phase) / 60.0 - std::sin(3.0 * phase) / 192.0);
        x += std::cos(angle) * ds;
        y += std::sin(angle) * ds;
        along.push_back(x);
        aside.push_back(y);
        turns.push_back(w);
    }
    const double stretch = span / std::max(x, 1e-6);
    const size_t n = along.size();
    std::vector<double> drift(n);
    for (size_t i = 0; i < n; ++i) {
        // Loops sit about the valley's middle: take off the slow drift to one side.
        double sum = 0.0;
        int count = 0;
        const int reach = std::min<int>({steps, static_cast<int>(i), static_cast<int>(n - 1 - i)});
        for (int k = -reach; k <= reach; ++k, ++count) sum += aside[i + k];
        drift[i] = sum / count;
    }
    for (size_t i = 1; i + 1 < n; ++i) {
        Point way;
        const double t = std::clamp(along[i] * stretch / span, 0.0, 1.0);
        // The river swings about its valley, but the valley swings with it too.
        const double ends = smooth01(std::min(t, 1.0 - t) * span / (0.75 * bend_km));
        const Point mid = valley(t, way);
        out.push_back(mid + left_of(way) * ((aside[i] - drift[i]) * ends));
    }
    out.push_back(b);

    if (oxbows && turn > 1.25 && half_km > 0.045) {
        // Old loops, cut off when the river broke through their necks, lie beside the straighter stretches.
        for (size_t i = steps; i + steps < n; i += steps / 2) {
            if (hashed(seed + 31, static_cast<int>(i)) > 0.16 || turns[i] < 0.9) continue;
            const double r = bend_km * (0.13 + 0.09 * hashed(seed + 32, static_cast<int>(i)));
            const Point way = out[i + 1] - out[i - 1];
            const Point toward = left_of(way * (1.0 / std::max(length(way), 1e-9)));
            const double side = aside[i] > drift[i] ? 1.0 : -1.0;
            const Point centre = out[i] + toward * (side * (r + 2.6 * width));
            bool clear = true;
            for (const Point &p : out) clear = clear && length(p - centre) > r + 1.5 * width;
            if (!clear) continue;
            std::vector<Point> loop;
            const double open = std::atan2(-toward.y * side, -toward.x * side);
            const double gap = 0.55 + 0.5 * hashed(seed + 33, static_cast<int>(i));
            for (int k = 0; k <= 12; ++k) {
                const double angle = open + gap + (kTwoPi - 2.0 * gap) * k / 12.0;
                loop.push_back(centre + Point{std::cos(angle), std::sin(angle)} * (r * (0.9 + 0.2 * hashed(seed + 34, k))));
            }
            oxbows->push_back(std::move(loop));
            i += 2 * steps;
        }
    }
    return thinned(out, std::max(0.016, 0.07 * half_km));
}

double sinuosity(const std::vector<Point> &course) {
    double along = 0.0;
    for (size_t i = 1; i < course.size(); ++i) along += length(course[i] - course[i - 1]);
    return course.size() < 2 ? 1.0 : along / std::max(length(course.back() - course.front()), 1e-9);
}

std::vector<Arm> delta(const Point &apex, const Point &forward, double reach_km, double half_km, uint32_t seed) {
    // A river that builds its bed up over the land beside it breaks through its bank and goes on in two,
    // again and again. Each arm keeps to its own part of the fan and splits half way through what is left.
    // (a small one mostly keeps to a single channel between the banks it pushes out)
    const int tips = std::clamp(static_cast<int>(1.2 + half_km * 32.0 + 1.5 * hashed(seed, 1)), 1, 7);
    const double fan = 0.66 + 0.24 * hashed(seed, 2);  // to each side
    const Point side = left_of(forward);
    auto way = [&](double angle) { return forward * std::cos(angle) + side * std::sin(angle); };
    struct Bud {
        Point at, going;
        double r, low, high, half;
        int tips;
    };
    std::vector<Arm> arms;
    std::vector<Bud> buds{{apex, forward, 0.0, -fan, fan, half_km * 0.66, tips}};
    int draw = 10;
    auto chance = [&] { return hashed(seed, ++draw); };
    for (size_t k = 0; k < buds.size(); ++k) {
        Bud bud = buds[k];
        Arm arm;
        arm.half_in = bud.half;
        arm.half_out = bud.half * 0.8;
        arm.points.push_back(bud.at);
        std::vector<double> out{bud.r};
        auto run = [&](double r, double angle) {
            const Point to = apex + way(angle) * r;
            const double span = length(to - bud.at);
            const Curve line{bud.at, to, bud.going * (0.8 * span), way(angle) * (0.8 * span)};
            const int n = std::max(4, static_cast<int>(std::ceil(span / 0.42)));
            const double swing = 0.055 * span * (chance() < 0.5 ? -1.0 : 1.0), bend = 0.8 + 0.7 * chance();
            for (int i = 1; i <= n; ++i) {
                const double t = static_cast<double>(i) / n;
                arm.points.push_back(line.at(t) + left_of(line.way(t)) * (swing * std::sin(kPi * t) * std::sin(kTwoPi * bend * t)));
                out.push_back(bud.r + (r - bud.r) * t);
            }
            bud.at = to;
            bud.going = way(angle);
            bud.r = r;
        };
        while (bud.tips > 1) {
            const double left = reach_km - bud.r;
            run(bud.r + left * (bud.r <= 0.0 ? 0.16 + 0.10 * chance() : 0.28 + 0.18 * chance()),
                (0.5 + 0.24 * (chance() - 0.5)) * (bud.high - bud.low) + bud.low);
            const int low_tips = std::clamp(static_cast<int>(std::lround(bud.tips * (0.32 + 0.36 * chance()))), 1, bud.tips - 1);
            const double cut = bud.low + (bud.high - bud.low) * low_tips / bud.tips;
            const bool low_is_main = 2 * low_tips > bud.tips || (2 * low_tips == bud.tips && chance() < 0.5);
            Bud other = bud;
            other.half = bud.half * (0.46 + 0.22 * chance());
            other.tips = low_is_main ? bud.tips - low_tips : low_tips;
            (low_is_main ? other.low : other.high) = cut;
            buds.push_back(other);
            (low_is_main ? bud.high : bud.low) = cut;
            bud.tips = low_is_main ? low_tips : bud.tips - low_tips;
        }
        const double middle = 0.5 * (bud.low + bud.high);
        run(reach_km * (1.0 - 0.20 * std::abs(middle) / fan) * (0.84 + 0.22 * chance()), middle);
        // The land each arm has laid down beside it: it meets its neighbour's as far as the front of the
        // delta, and runs out past that as a pair of low banks.
        for (const double r : out) {
            arm.out.push_back(std::min(r / reach_km, 1.0));
            const double gap = std::min(2.1 * r * fan / std::max(tips, 2) + 0.20, 2.3);
            arm.silt_km.push_back(gap + (0.10 + bud.half * 0.5 - gap) * smooth01((r / bud.r - 0.70) / 0.30));
        }
        // Its mouth is open: the channel goes on a little way into the water without its banks.
        arm.points.push_back(arm.points.back() + bud.going * std::min(0.7, 0.3 * reach_km));
        arm.silt_km.push_back(0.0);
        arm.out.push_back(1.0);
        arms.push_back(std::move(arm));
    }
    return arms;
}

}  // namespace societas::courses
