#include "societas/terrain/road_line.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <queue>
#include <utility>

#include "societas/sim/buildable.h"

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
constexpr int kFarAside = 40;      // and on steep ground so many: the way round a hill can be a long one
constexpr double kTurnKm = 0.5;     // and turning right round, twice this much of it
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

// How much longer a step at this grade seems to those who choose the way: a climb is worth going round for at any
// grade, and one steeper than a road is meant to have for many times its length. Least for the height gained at a
// little under kRoadGrade, so that a road that has to climb does it across the slope.
double toil(double grade) {
    const double steep = grade / buildable::kRoadGrade;
    return steep <= 1.0 ? 1.0 + 2.0 * steep * steep : 3.0 + 18.0 * (steep - 1.0);
}

// Where along a way the ground is steeper than a road is meant to be, first and last (km; to < from: nowhere).
Over steep_ground(const Way &way, const RoadWater &water) {
    Over out{1e9, -1e9};
    if (!water.height_m) return out;
    const int n = std::max(1, static_cast<int>(way.km() / kStepKm));
    const double step = way.km() / n;
    double last = water.height_m(way.on(0.0));
    for (int i = 1; i <= n; ++i) {
        const Vec3 at = way.on(step * i);
        const double here = water.height_m(at);
        // (over the water there is a bridge)
        if (std::fabs(here - last) > buildable::kRoadGrade * step * 1000.0 && water.clearance_km(at) > kBankKm) {
            out.from = std::min(out.from, step * (i - 1));
            out.to = std::max(out.to, step * i);
        }
        last = here;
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
    const Over steep = steep_ground(way, water);
    const bool climbs = steep.to >= steep.from;
    bool turned = !met.empty();
    if (met.size() == 1) {
        const double width = -2.0 * water.clearance_km(way.on(0.5 * (met[0].from + met[0].to)));
        turned = met[0].to - met[0].from > kSlant * std::max(width, 0.02);
    }
    if (!turned && !climbs) return points;

    // The places beside the way that the line may go through, and the shortest line through them.
    const double first_km = std::min(turned ? met.front().from : 1e9, steep.from), last_km = std::max(turned ? met.back().to : -1e9, steep.to);
    const double begin = std::max(first_km - kApproachKm, 0.0), end = std::min(last_km + kApproachKm, way.km());
    const int along = std::max(static_cast<int>(std::lround((end - begin) / kStepKm)), 2);
    const int aside = climbs ? kFarAside : kAside;
    const int across = 2 * aside + 1;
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
            place[n] = normalize(here + side * static_cast<double>(j - aside));
            if (room < kClearKm) room = water.clearance_km(place[n]);
            clear[n] = static_cast<float>(room);
        }
    }
    const size_t first = static_cast<size_t>(aside), last = static_cast<size_t>(along) * across + static_cast<size_t>(aside);
    // Heights are asked for only where the search comes. Below the sea or in a lake there is no way.
    constexpr float kUnread = -1e9f, kDrowned = -1e8f;
    std::vector<float> high(climbs ? place.size() : 0, kUnread);
    const auto height = [&](size_t n) {
        float &h = high[n];
        if (h == kUnread) h = n != first && n != last && water.open_water(place[n]) ? kDrowned : static_cast<float>(water.height_m(place[n]));
        return h;
    };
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
        const int far = climbs ? 2 : 1;  // on a slope a finer choice of bearings matters
        for (int di = -far; di <= far; ++di) {
            for (int dj = -far; dj <= far; ++dj) {
                const int ni = i + di, nj = j + dj;
                if ((di == 0 && dj == 0) || ni < 0 || ni > along || nj < 0 || nj >= across) continue;
                if (std::abs(di) + std::abs(dj) > 2 && std::abs(di) == std::abs(dj)) continue;
                if (std::abs(di) + std::abs(dj) == 2 && di * dj == 0) continue;
                const size_t m = static_cast<size_t>(ni) * across + nj;
                // (the longer steps never pass over a river between two places)
                if (std::abs(di) + std::abs(dj) == 3) {
                    const size_t beside = static_cast<size_t>(i + di / 2) * across + static_cast<size_t>(j + dj / 2);
                    const size_t across_it = static_cast<size_t>(i + di - di / 2) * across + static_cast<size_t>(j + dj - dj / 2);
                    if (clear[beside] < kBankKm || clear[across_it] < kBankKm) continue;
                }
                const bool wet = clear[m] < kBankKm;
                double km = std::hypot(di * step, dj * kStepKm);
                // Rather not far from the way, nor right along the bank.
                km *= 1.0 + 0.03 * std::abs(nj - aside) * kStepKm + 0.8 * std::clamp((kClearKm - clear[m]) / kClearKm, 0.0, 1.0);
                if (climbs) {
                    const double a = height(n), b = height(m);
                    if (b <= kDrowned || a <= kDrowned) continue;
                    const double run_m = 1000.0 * std::hypot(di * step, dj * kStepKm);
                    if (wet || clear[n] < kBankKm) {
                        // (over the water there is a bridge)
                    } else if (std::abs(di) + std::abs(dj) == 3) {
                        // A longer step is judged by its halves: from the foot of a slope, or over a crest, its ends say little.
                        const double c = height(static_cast<size_t>(i + di / 2) * across + static_cast<size_t>(j + dj / 2));
                        const double d = height(static_cast<size_t>(i + di - di / 2) * across + static_cast<size_t>(j + dj - dj / 2));
                        if (c <= kDrowned || d <= kDrowned) continue;
                        const double mid = 0.5 * (c + d);
                        km *= 0.5 * (toil(std::fabs(mid - a) / (0.5 * run_m)) + toil(std::fabs(b - mid) / (0.5 * run_m)));
                    } else {
                        km *= toil(std::fabs(b - a) / run_m);
                    }
                }
                if (climbs && back[n] >= 0) {
                    // Long legs across a slope and few turns, as a road is built, and not a turn at every step.
                    const double ui = i - back[n] / across, uj = j - back[n] % across;
                    const double way_on = (ui * di + uj * dj) / (std::hypot(ui, uj) * std::hypot(di, dj));
                    km += kTurnKm * (1.0 - way_on);
                }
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
    // (on a slope a corner is eased only as far as that makes the way no steeper than a road may be)
    std::vector<double> stands;
    if (climbs)
        for (const Vec3 &p : line) stands.push_back(water.height_m(p));
    const auto no_steeper = [&](size_t i, const Vec3 &eased) {
        const double here = water.height_m(eased);
        const auto grade = [&](const Vec3 &p, double a, size_t to) { return std::fabs(a - stands[to]) / (1000.0 * planet_km * std::max(length(p - line[to]), 1e-9)); };
        const double was = std::max(grade(line[i], stands[i], i - 1), grade(line[i], stands[i], i + 1));
        if (std::max(grade(eased, here, i - 1), grade(eased, here, i + 1)) > std::max(was, 0.9 * buildable::kRoadGrade)) return false;
        stands[i] = here;
        return true;
    };
    for (int pass = 0; pass < (climbs ? 8 : 40); ++pass) {
        for (size_t i = 1; i + 1 < line.size(); ++i) {
            if (wet[i] || wet[i - 1] || wet[i + 1]) continue;
            const Vec3 eased = normalize(line[i] * 0.5 + (line[i - 1] + line[i + 1]) * 0.25);
            double left = room[i] - length(eased - line[i]) * planet_km;
            if (left < kBankKm) left = water.clearance_km(eased);
            if (left < kBankKm || (climbs && !no_steeper(i, eased))) continue;
            line[i] = eased;
            room[i] = left;
        }
    }
    for (size_t i = climbs ? 1 : 0; i + (climbs ? 1 : 0) < line.size(); ++i)
        if (water.open_water(line[i])) return points;  // no way round on this shore

    std::vector<Vec3> out;
    for (size_t i = 0; i < points.size() && way.until[i] < begin; ++i) out.push_back(points[i]);
    if (out.empty()) out.push_back(points.front());
    for (size_t i = 1; i + 1 < line.size(); ++i)
        if (climbs || i % 3 == 0 || water.clearance_km(line[i]) < kClearKm) out.push_back(line[i]);
    for (size_t i = 0; i < points.size(); ++i)
        if (way.until[i] > end) out.push_back(points[i]);
    if (way.until.back() <= end) out.push_back(points.back());
    return out;
}

}  // namespace societas
