#include "societas/sim/river_course.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "societas/util/vec3.h"

namespace societas::courses {

namespace {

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

// Which points of a line to keep, so that it stays within `error` of the whole line: those already kept, its
// ends, and as many more as that takes.
void keep(const std::vector<Point> &line, double error, std::vector<uint8_t> &kept) {
    kept.front() = kept.back() = 1;
    std::vector<std::pair<size_t, size_t>> open;
    for (size_t i = 1, last = 0; i < line.size(); ++i)
        if (kept[i]) {
            open.push_back({last, i});
            last = i;
        }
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
}

// Leaves out the points of a line that lie within `error` of the line without them.
std::vector<Point> thinned(const std::vector<Point> &line, double error) {
    std::vector<uint8_t> kept(line.size(), 0);
    keep(line, error, kept);
    std::vector<Point> out;
    for (size_t i = 0; i < line.size(); ++i)
        if (kept[i]) out.push_back(line[i]);
    return out;
}

// Breaks the line through every neck: where it crosses itself, or comes back to within `near` of itself, the
// loop between is left behind, as a river does when it cuts through.
std::vector<Point> cut_necks(std::vector<Point> line, double near) {
    auto cross = [](const Point &u, const Point &v) { return u.x * v.y - u.y * v.x; };
    for (bool cut = true; cut;) {
        cut = false;
        std::vector<double> gone{0.0};  // the length of line up to each point
        for (size_t i = 1; i < line.size(); ++i) gone.push_back(gone.back() + length(line[i] - line[i - 1]));
        for (size_t i = 0; i + 2 < line.size() && !cut; ++i)
            for (size_t j = line.size() - 1; j > i + 1 && !cut; --j) {
                const Point between = line[j] - line[i];
                // (two stretches can only touch where they start closer than they are long: most pairs end here)
                const double touch = std::max(near, gone[i + 1] - gone[i] + (j + 1 < line.size() ? gone[j + 1] - gone[j] : 0.0));
                const double far2 = between.x * between.x + between.y * between.y;
                if (far2 >= touch * touch) continue;
                const auto from = line.begin() + static_cast<ptrdiff_t>(i) + 1, to = line.begin() + static_cast<ptrdiff_t>(j);
                if (j + 1 < line.size()) {
                    const Point d = line[i + 1] - line[i], e = line[j + 1] - line[j];
                    const double det = cross(d, e), t = cross(between, e) / det, u = cross(between, d) / det;
                    if (std::abs(det) > 1e-12 && t > 0.0 && t < 1.0 && u > 0.0 && u < 1.0) {
                        const Point meet = line[i] + d * t;
                        line.insert(line.erase(from, to + 1), meet);
                        cut = true;
                        continue;
                    }
                }
                if (far2 < near * near && gone[j] - gone[i] > 2.5 * near) {
                    line.erase(from, to);
                    cut = true;
                }
            }
    }
    return line;
}

}  // namespace

double turning(double slope_m_per_km, double half_km, double rock) {
    const double slow = 1.0 / (1.0 + std::pow(std::max(0.0, slope_m_per_km) / 2.6, 1.15));
    const double size = 0.80 + 0.20 * smooth01((half_km - 0.015) / 0.05);
    return (0.26 + 1.52 * slow * (1.0 - 0.62 * std::clamp(rock, 0.0, 1.0))) * size;
}

std::vector<Point> course(const Point &a, const Point &b, const Point &start, const Point &finish, double half_km,
                          double turn, uint32_t seed, std::vector<std::vector<Point>> *oxbows,
                          double straight_in) {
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
    // No two stretches alike: each has bends of its own size and vigour, and comes and goes between
    // nearly straight runs and full loops, as rivers do where their banks change.
    const double bend_km = std::clamp(11.0 * width, 3.3, 9.0) * (0.75 + 0.7 * hashed(seed, 905));
    const double vigour = 0.55 + 0.75 * hashed(seed, 906);
    const int steps = 28;  // (thinned at the end, so that only the tight turns keep them all)
    // The drift along the valley for each kilometre of channel (the Bessel function J0 of the turn).
    auto onward = [](double w) { return 1.0 - w * w / 4.0 + w * w * w * w / 64.0 - w * w * w * w * w * w / 2304.0; };
    std::vector<double> along{0.0}, aside{0.0}, turns{0.0};
    double phase = kTwoPi * hashed(seed, 904), x = 0.0, y = 0.0;
    // Each half bend has a size and a length of its own, held where the loop is widest and eased into the
    // next where the river crosses over, so no two loops repeat.
    auto own = [&](uint32_t salt, double half_bends) {
        const double at = std::floor(half_bends - 0.5), f = smooth01(half_bends - 0.5 - at);
        return hashed(seed + salt, static_cast<int>(at)) * (1.0 - f) + hashed(seed + salt, static_cast<int>(at) + 1) * f;
    };
    for (int i = 0; x < span && i < 4000; ++i) {
        const double here = x / bend_km;
        const double long_bend = bend_km * (0.55 + 0.9 * own(41, phase / kPi)) * (0.75 + 0.5 * wave(seed + 17, here * 0.8));
        const double lively = 0.25 + 1.2 * wave(seed + 31, x / (3.6 * bend_km));
        double w = turn * vigour * lively * (0.4 + 1.1 * own(42, phase / kPi)) * (0.8 + 0.4 * wave(seed + 5, here * 0.9 + 0.5));
        // Loops round off well short of closing on themselves, which drawn one after another look like a coil.
        w = 2.05 * std::tanh(w / 2.05);
        // It runs straighter into and out of a meeting of waters, so that two channels do not tangle there.
        w *= smooth01(std::min(x / 0.85, (span - x) / straight_in) / bend_km);
        const double ds = long_bend / std::max(0.22, onward(w)) / steps;
        phase += kTwoPi / steps;
        // Its banks are not the same all along: a shorter, irregular wander rides on the bends and makes each
        // lopsided in its own way.
        const double wander = 1.5 * std::min(w, 1.0) * (wave(seed + 51, x / (0.37 * bend_km)) - 0.5);
        const double angle = w * std::sin(phase) + w * w * w * (std::cos(3.0 * phase) / 60.0 - std::sin(3.0 * phase) / 192.0) + wander;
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
    // Where the bends die away, as into a meeting of waters, a small unevenness of the banks goes on, so that
    // no reach is ruled straight. Less of it where the river has little room to move.
    const double ripple_km = std::max(1.2, 9.0 * width), rough_km = 3.0 * half_km * std::clamp(turn / 0.5, 0.7, 1.0);
    for (size_t i = 1; i + 1 < n; ++i) {
        Point way;
        const double t = std::clamp(along[i] * stretch / span, 0.0, 1.0);
        // The river swings about its valley, but the valley swings with it too.
        const double ends = smooth01(std::min(t, 1.0 - t) * span / (0.75 * bend_km));
        const Point mid = valley(t, way);
        const double gone_km = t * span;
        const double rough = rough_km * (wave(seed + 61, gone_km / ripple_km) - 0.5) *
                             smooth01(std::min(gone_km, span - gone_km) / ripple_km);
        out.push_back(mid + left_of(way) * ((aside[i] - drift[i]) * ends + rough));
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
    return cut_necks(thinned(out, std::max(0.016, 0.07 * half_km)), 2.4 * half_km);
}

std::vector<Point> around_water(std::vector<Point> course, double from_km, double to_km, double margin_km,
                                const std::function<double(const Point &)> &shore_km) {
    constexpr double kStepKm = 0.4;
    const auto wet = [&](const Point &p) { return shore_km(p) > -margin_km; };
    for (int pass = 0; pass < 4; ++pass) {
        // The course in short steps, and how far along it each is.
        std::vector<Point> fine{course.front()};
        std::vector<double> at{0.0};
        for (size_t i = 1; i < course.size(); ++i) {
            const double len = length(course[i] - course[i - 1]);
            const int n = std::max(1, static_cast<int>(std::ceil(len / kStepKm)));
            for (int k = 1; k <= n; ++k) {
                fine.push_back(k == n ? course[i] : course[i - 1] + (course[i] - course[i - 1]) * (static_cast<double>(k) / n));
                at.push_back(at.back() + len / n);
            }
        }
        const double total = at.back();
        const double end_km = std::min(to_km, total);
        size_t first = 0;
        while (first < fine.size() && (at[first] < from_km || at[first] > end_km || !wet(fine[first]))) ++first;
        if (first == fine.size()) return course;
        size_t last = first;
        // (a second arm of the same water close behind the first is gone round with it)
        for (size_t k = first; k < fine.size() && at[k] <= end_km && at[k] < at[last] + 3.0; ++k)
            if (wet(fine[k])) last = k;
        bool bent = false;
        for (const double push : {0.7, 1.4, 2.4, 3.6, 5.0, 7.0, 9.5, 12.5}) {
            for (const double side : {1.0, -1.0}) {
                // It leaves its old way far enough back to turn aside gently, where there is room for that.
                const double lead = std::max(1.5, 1.6 * push);
                const double from = std::max(at[first] - lead, 0.0), to = std::min(at[last] + lead, total);
                const Point way = fine[last] - fine[first];
                const size_t before = first > 0 ? first - 1 : first, after = std::min(last + 1, fine.size() - 1);
                const Point along = length(way) > 0.5 ? way : fine[after] - fine[before];
                const Point aside = left_of(along * (1.0 / std::max(length(along), 1e-9))) * (side * push);
                std::vector<Point> tried = fine;
                bool dry = true;
                for (size_t k = 0; k < fine.size() && dry; ++k) {
                    if (at[k] <= from || at[k] >= to) continue;
                    const double in = at[first] > from ? smooth01((at[k] - from) / (at[first] - from)) : 1.0;
                    const double out = to > at[last] ? smooth01((to - at[k]) / (to - at[last])) : 1.0;
                    tried[k] = fine[k] + aside * std::min(in, out);
                    dry = at[k] < from_km || at[k] > end_km || !wet(tried[k]);
                }
                if (!dry) continue;
                course = std::move(tried);
                bent = true;
                break;
            }
            if (bent) break;
        }
        if (!bent) from_km = at[last] + 1e-6;  // (no way round this one: what lies beyond may still have one)
    }
    return course;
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
    // A place an arm passes through, and how far it swings and how long its bends are on the way there.
    struct Stop {
        Point at;
        double r, swing, bend;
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
        std::vector<Stop> stops{{bud.at, bud.r, 0.0, 1.0}};
        std::vector<std::pair<size_t, size_t>> forks;  // (the stop, and the bud that leaves there)
        auto run = [&](double r, double angle) {
            const double swing = 0.09 + 0.07 * chance(), bend = 0.8 + 0.45 * chance();
            stops.push_back({apex + way(angle) * r, r, swing, bend});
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
            other.going = {1.0, low_is_main ? 0.45 : -0.45};  // (from the way this arm runs there: to its own side)
            forks.push_back({stops.size() - 1, buds.size()});
            buds.push_back(other);
            (low_is_main ? bud.high : bud.low) = cut;
            bud.tips = low_is_main ? low_tips : bud.tips - low_tips;
        }
        const double middle = 0.5 * (bud.low + bud.high);
        const double mouth = reach_km * (1.0 - 0.20 * std::abs(middle) / fan) * (0.84 + 0.22 * chance());
        run(std::max(mouth, bud.r + 0.4 * (reach_km - bud.r)), middle);  // (always on out from its last fork)
        // One easy line through them all, that swings from side to side as a river does: its bends are about
        // twelve times as long as it is wide. It leaves its parent without a swing, and swings less near its mouth.
        const double bend_km = std::clamp(24.0 * bud.half, 0.75, 4.5);
        double all = 0.0, gone = 0.0, phase = kTwoPi * hashed(seed, 500 + static_cast<int>(k));
        for (size_t i = 1; i < stops.size(); ++i) all += length(stops[i].at - stops[i - 1].at);
        std::vector<Point> line{bud.at};
        std::vector<double> radii{stops.front().r};
        std::vector<uint8_t> kept{1};
        std::vector<size_t> stop_at{0};
        Point going = bud.going;
        for (size_t i = 1; i < stops.size(); ++i) {
            const Stop &from = stops[i - 1], &to = stops[i];
            const double span = length(to.at - from.at);
            Point next = i + 1 < stops.size() ? stops[i + 1].at - from.at : way(middle);
            next = next * (1.0 / std::max(length(next), 1e-9));
            const Curve middle_line{from.at, to.at, going * (0.8 * span), next * (0.8 * span)};
            const int n = std::max(8, static_cast<int>(std::ceil(span / (bend_km / 40.0))));
            const int most = std::max(1, std::min(n / 4, static_cast<int>(0.42 * n / span)));  // (its banks change along it)
            for (int j = 1; j <= n; ++j) {
                const double t = static_cast<double>(j) / n, along = gone + span * t;
                phase += kTwoPi * span / n / (bend_km * to.bend);
                const double swing = bend_km * (from.swing + (to.swing - from.swing) * smooth01(t)) *
                                     smooth01(along / (0.6 * bend_km)) * (0.45 + 0.55 * smooth01((all - along) / (0.45 * bend_km)));
                line.push_back(middle_line.at(t) + left_of(middle_line.way(t)) * (swing * std::sin(phase)));
                radii.push_back(from.r + (to.r - from.r) * t);
                kept.push_back(j == n || j % most == 0);
            }
            stop_at.push_back(line.size() - 1);
            gone += span;
            going = next;
        }
        // No bend is tighter than a channel this wide can take: where one is, it is eased out.
        const double tightest = 1.0 / (5.0 * bud.half);
        line.push_back(line.back() + way(middle) * (bend_km / 40.0));  // (the way it goes on at its mouth)
        bool tight = true;
        for (int pass = 0; pass < 120 && tight; ++pass) {
            tight = false;
            for (size_t i = 1; i + 2 < line.size(); ++i) {
                const Point in = line[i] - line[i - 1], on = line[i + 1] - line[i];
                const double turned = std::abs(std::atan2(in.x * on.y - in.y * on.x, in.x * on.x + in.y * on.y));
                if (turned < 0.5 * tightest * (length(in) + length(on))) continue;
                line[i] = line[i] * 0.5 + (line[i - 1] + line[i + 1]) * 0.25;
                tight = true;
            }
        }
        line.pop_back();
        const Point last = line.back() - line[line.size() - 2];
        for (const auto &[stop, other] : forks) {
            const size_t at = stop_at[stop];
            const Point here = line[at + 1] - line[at - 1], turn = buds[other].going;
            const Point leaves = here * turn.x + left_of(here) * turn.y;
            buds[other].at = line[at];
            buds[other].going = leaves * (1.0 / std::max(length(leaves), 1e-9));
        }
        keep(line, std::max(0.0015, 0.05 * bud.half), kept);
        std::vector<double> out;
        for (size_t i = 0; i < line.size(); ++i)
            if (kept[i]) {
                arm.points.push_back(line[i]);
                out.push_back(radii[i]);
            }
        // The land each arm has laid down beside it: it meets its neighbour's as far as the front of the
        // delta, and runs out past that as a pair of low banks.
        for (const double r : out) {
            arm.out.push_back(std::min(r / reach_km, 1.0));
            const double gap = std::min(2.1 * r * fan / std::max(tips, 2) + 0.20, 2.3);
            arm.silt_km.push_back(gap + (0.10 + bud.half * 0.5 - gap) * smooth01((r / bud.r - 0.70) / 0.30));
        }
        // Its mouth is open: the channel goes on a little way into the water without its banks.
        arm.points.push_back(arm.points.back() + last * (std::min(0.7, 0.3 * reach_km) / std::max(length(last), 1e-9)));
        arm.silt_km.push_back(0.0);
        arm.out.push_back(1.0);
        arms.push_back(std::move(arm));
    }
    return arms;
}

}  // namespace societas::courses
