#include "societas/terrain/road_line.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <queue>
#include <utility>

namespace societas {
namespace {

constexpr double kStepKm = 0.1;    // between the places a line may go through
constexpr int kAside = 25;         // so many of them on each side of the way
constexpr double kApproachKm = 2.5;  // the road starts to turn this far before the water
// Nearer to the water than this a place counts as on it. More than half the diagonal of a step, so that no line
// slips over a river, however narrow, between two dry places.
constexpr double kBankKm = 0.075;
constexpr double kClearKm = 0.35;  // and farther than this it is all the same
constexpr double kOverKm = 4.0;    // going over the water is worth this long a way round
constexpr double kSlant = 2.5;     // over the water for more river widths than this, a way is at a slant

// A way by its length.
struct Way {
    const std::vector<Vec3> &at;
    std::vector<double> until{0.0};

    Way(const std::vector<Vec3> &way, double planet_km) : at(way) {
        for (size_t i = 1; i < way.size(); ++i) until.push_back(until.back() + length(way[i] - way[i - 1]) * planet_km);
    }
    double km() const { return until.back(); }
    size_t piece(double s) const {
        const size_t i = static_cast<size_t>(std::upper_bound(until.begin(), until.end(), s) - until.begin());
        return std::clamp<size_t>(i, 1, until.size() - 1);
    }
    Vec3 on(double s) const {
        const size_t i = piece(s);
        const double t = std::clamp((s - until[i - 1]) / std::max(until[i] - until[i - 1], 1e-9), 0.0, 1.0);
        return normalize(at[i - 1] * (1.0 - t) + at[i] * t);
    }
};

struct Over {
    double from, to;  // km along the way
};

std::vector<Over> over_water(const Way &way, const RoadWater &water) {
    std::vector<Over> out;
    auto edge = [&](double wet, double dry) {
        for (int k = 0; k < 14; ++k) {
            const double mid = 0.5 * (wet + dry);
            (water.clearance_km(way.on(mid)) <= 0.0 ? wet : dry) = mid;
        }
        return dry;
    };
    double from = -1.0, dry = 0.0;
    for (double s = 0.0; s <= way.km();) {
        const double gap = water.clearance_km(way.on(s));
        if (gap <= 0.0) {
            if (from < 0.0) from = edge(s, dry);
            s += 0.01;
            continue;
        }
        if (from >= 0.0) out.push_back({from, edge(s - 0.01, s)});
        from = -1.0;
        dry = s;
        s += std::clamp(gap, 0.01, 3.0);
    }
    return out;
}

}  // namespace

std::vector<RoadOverWater> road_over_water(const std::vector<Vec3> &points, double planet_km, const RoadWater &water) {
    std::vector<RoadOverWater> out;
    if (points.size() < 2) return out;
    const Way way(points, planet_km);
    for (const Over &o : over_water(way, water)) out.push_back({way.on(o.from), way.on(o.to), way.on(0.5 * (o.from + o.to))});
    return out;
}

std::vector<Vec3> road_line(const std::vector<Vec3> &points, double planet_km, const RoadWater &water) {
    if (points.size() < 2) return points;
    const Way way(points, planet_km);
    const std::vector<Over> met = over_water(way, water);
    if (met.empty()) return points;
    if (met.size() == 1) {
        const double width = -2.0 * water.clearance_km(way.on(0.5 * (met[0].from + met[0].to)));
        if (met[0].to - met[0].from <= kSlant * std::max(width, 0.02)) return points;
    }

    // The places beside the way that the line may go through, and the shortest line through them.
    const double begin = std::max(met.front().from - kApproachKm, 0.0), end = std::min(met.back().to + kApproachKm, way.km());
    const int along = std::max(static_cast<int>(std::lround((end - begin) / kStepKm)), 2);
    const int across = 2 * kAside + 1;
    const double step = (end - begin) / along;
    std::vector<Vec3> place(static_cast<size_t>(along + 1) * across);
    std::vector<float> clear(place.size());
    for (int i = 0; i <= along; ++i) {
        const double s = begin + step * i;
        const Vec3 here = way.on(s);
        const Vec3 ahead = way.on(std::min(s + 1.0, way.km())) - way.on(std::max(s - 1.0, 0.0));
        const Vec3 side = normalize(cross(here, ahead)) * (kStepKm / planet_km);
        double room = 0.0;  // the water is at least this far
        for (int j = 0; j < across; ++j, room -= kStepKm) {
            const size_t n = static_cast<size_t>(i) * across + j;
            place[n] = normalize(here + side * static_cast<double>(j - kAside));
            if (room < kClearKm) room = water.clearance_km(place[n]);
            clear[n] = static_cast<float>(room);
        }
    }
    const size_t first = kAside, last = static_cast<size_t>(along) * across + kAside;
    std::vector<double> cost(place.size(), std::numeric_limits<double>::max());
    std::vector<int32_t> back(place.size(), -1);
    using Next = std::pair<double, size_t>;
    std::priority_queue<Next, std::vector<Next>, std::greater<Next>> open;
    cost[first] = 0.0;
    open.push({0.0, first});
    while (!open.empty()) {
        const auto [so_far, n] = open.top();
        open.pop();
        if (so_far > cost[n]) continue;
        if (n == last) break;
        const int i = static_cast<int>(n / across), j = static_cast<int>(n % across);
        for (int di = -1; di <= 1; ++di) {
            for (int dj = -1; dj <= 1; ++dj) {
                const int ni = i + di, nj = j + dj;
                if ((di == 0 && dj == 0) || ni < 0 || ni > along || nj < 0 || nj >= across) continue;
                const size_t m = static_cast<size_t>(ni) * across + nj;
                const bool wet = clear[m] < kBankKm;
                double km = std::hypot(di * step, dj * kStepKm);
                // Rather not far from the way, nor right along the bank.
                km *= 1.0 + 0.03 * std::abs(nj - kAside) * kStepKm + 0.8 * std::clamp((kClearKm - clear[m]) / kClearKm, 0.0, 1.0);
                if (wet) km = km * 4.0 + (clear[n] < kBankKm ? 0.0 : kOverKm);
                if (so_far + km < cost[m]) {
                    cost[m] = so_far + km;
                    back[m] = static_cast<int32_t>(n);
                    open.push({cost[m], m});
                }
            }
        }
    }
    std::vector<Vec3> line;
    std::vector<uint8_t> wet;
    for (int64_t n = static_cast<int64_t>(last); n >= 0; n = back[static_cast<size_t>(n)]) {
        line.push_back(place[static_cast<size_t>(n)]);
        wet.push_back(clear[static_cast<size_t>(n)] < kBankKm);
    }
    if (line.size() < 2) return points;
    std::reverse(line.begin(), line.end());
    std::reverse(wet.begin(), wet.end());

    // Straight over the water, and the corners of the steps eased, without going back to the water's edge.
    for (size_t i = 1; i + 1 < line.size();) {
        if (!wet[i]) {
            ++i;
            continue;
        }
        size_t to = i;
        while (to + 1 < line.size() && wet[to]) ++to;
        for (size_t k = i; k < to; ++k) {
            const double t = static_cast<double>(k - i + 1) / static_cast<double>(to - i + 1);
            line[k] = normalize(line[i - 1] * (1.0 - t) + line[to] * t);
        }
        i = to + 1;
    }
    std::vector<double> room(line.size(), 0.0);
    for (int pass = 0; pass < 40; ++pass) {
        for (size_t i = 1; i + 1 < line.size(); ++i) {
            if (wet[i] || wet[i - 1] || wet[i + 1]) continue;
            const Vec3 eased = normalize(line[i] * 0.5 + (line[i - 1] + line[i + 1]) * 0.25);
            double left = room[i] - length(eased - line[i]) * planet_km;
            if (left < kBankKm) left = water.clearance_km(eased);
            if (left < kBankKm) continue;
            line[i] = eased;
            room[i] = left;
        }
    }
    for (const Vec3 &p : line)
        if (water.open_water(p)) return points;  // no way round on this shore

    std::vector<Vec3> out;
    for (size_t i = 0; i < points.size() && way.until[i] < begin; ++i) out.push_back(points[i]);
    if (out.empty()) out.push_back(points.front());
    for (size_t i = 1; i + 1 < line.size(); ++i)
        if (i % 3 == 0 || water.clearance_km(line[i]) < kClearKm) out.push_back(line[i]);
    for (size_t i = 0; i < points.size(); ++i)
        if (way.until[i] > end) out.push_back(points[i]);
    if (way.until.back() <= end) out.push_back(points.back());
    return out;
}

}  // namespace societas
