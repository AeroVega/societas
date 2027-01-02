#pragma once
#include <cstdint>
#include <functional>
#include <vector>

namespace societas {

// How a river runs across its country, as it is drawn: the bends it makes between two places the
// simulation's water passes through, and the arms it splits into where it builds a delta. All in
// kilometres on a plane. Presentation only.
namespace courses {

struct Point {
    double x = 0.0, y = 0.0;
};

// How sharply a river turns: the widest angle its course makes with its valley, radians. Slow water on
// soft flat ground swings from side to side; a steep river, or one in rock, runs nearly straight.
// `rock` is 0 on soft ground to 1 in hard hills.
double turning(double slope_m_per_km, double half_km, double rock);

// The course from `a` to `b`, leaving and arriving along `start` and `finish` (unit vectors). `seed` is
// the reach's own. Where `oxbows` is given, the bends a slow river has cut off are added to it.
// It runs straight into its end over `straight_in` bend lengths: more where it meets other water, so that
// two channels do not weave across one another before they join.
std::vector<Point> course(const Point &a, const Point &b, const Point &start, const Point &finish,
                          double half_km, double turn, uint32_t seed,
                          std::vector<std::vector<Point>> *oxbows = nullptr,
                          double straight_in = 0.85);

// The course led round standing water that is not its own: a river that waded through a bay or a lake would come out
// of it lower than it went in, or have to climb. `shore_km` tells how far inside water a point is (below 0: how far
// outside), and only what lies between `from_km` and `to_km` along the course is looked at. Each stretch in water is
// bent aside, to the nearer side that is dry, by an even curve; one with no dry way within reach stays as it was.
std::vector<Point> around_water(std::vector<Point> course, double from_km, double to_km, double margin_km,
                                const std::function<double(const Point &)> &shore_km);

// The length of a course along its bends over the straight distance between its ends.
double sinuosity(const std::vector<Point> &course);

struct Arm {
    std::vector<Point> points;
    std::vector<double> silt_km;  // at each point: how much land it has built beyond its bank
    std::vector<double> out;      // and how far out across the delta it is: 0 where it parts, 1 at the front
    double half_in = 0.0, half_out = 0.0;
};
// The arms of a delta: from `apex`, the way `forward` (a unit vector), to `reach_km` beyond it. The
// first is the main one.
std::vector<Arm> delta(const Point &apex, const Point &forward, double reach_km, double half_km, uint32_t seed);

}  // namespace courses
}  // namespace societas
