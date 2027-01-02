#pragma once

#include <functional>
#include <vector>

#include "societas/util/vec3.h"

namespace societas {

// The line a drawn road takes past the rivers and over the land. The simulation knows only that a way goes from one
// cell (28 km) to the next; laid as one easy curve it can run along a winding river and cut it at every bend, or go
// straight up a mountain. A road keeps to one bank, goes over only where its ends lie on different sides or the way
// round would be long, and goes over squarely. Where the ground is steep it goes round, or up across the slope.
struct RoadWater {
    std::function<double(const Vec3 &)> clearance_km;  // to the nearest river's edge; zero and below on the water
    std::function<bool(const Vec3 &)> open_water;      // sea or lake
    std::function<double(const Vec3 &)> height_m;      // the ground, in metres as drawn; empty: level country
};

// Where a way is over a river: the last dry places on both sides of it.
struct RoadOverWater {
    Vec3 from, to, mid;
};

// `way` is a polyline of directions, some kilometres between them.
std::vector<RoadOverWater> road_over_water(const std::vector<Vec3> &way, double planet_km, const RoadWater &water);

// `way` again, turned to keep to its bank where it met the water more than once or at a slant, and off ground steeper
// than a road is meant to be (buildable::kRoadGrade). It keeps both ends, and every point more than a few kilometres
// from the water and the steep ground.
std::vector<Vec3> road_line(const std::vector<Vec3> &way, double planet_km, const RoadWater &water);

}  // namespace societas
