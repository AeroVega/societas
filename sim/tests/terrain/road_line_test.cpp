#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>

#include "societas/terrain/road_line.h"

using namespace societas;

namespace {

constexpr double kPlanetKm = 6371.0;

// Flat land near (0, 0, 1): x to the east and y to the north, in kilometres.
Vec3 at(double x, double y) { return normalize(Vec3{x / kPlanetKm, y / kPlanetKm, 1.0}); }
double x_of(const Vec3 &p) { return p.x / p.z * kPlanetKm; }
double y_of(const Vec3 &p) { return p.y / p.z * kPlanetKm; }

// A river 80 m wide that winds about y = 0, a bend every 4 km.
double winding(const Vec3 &p) {
    const double x = x_of(p), y = y_of(p);
    double best = 1e9;
    for (double u = x - 1.5; u <= x + 1.5; u += 0.02) best = std::min(best, std::hypot(x - u, y - 0.8 * std::sin(u * 1.5708)));
    return best - 0.04;
}

std::vector<Vec3> straight(double x0, double y0, double x1, double y1) {
    std::vector<Vec3> out;
    for (int i = 0; i <= 12; ++i) out.push_back(at(x0 + (x1 - x0) * i / 12.0, y0 + (y1 - y0) * i / 12.0));
    return out;
}

double km_of(const std::vector<Vec3> &line) {
    double km = 0.0;
    for (size_t i = 1; i < line.size(); ++i) km += length(line[i] - line[i - 1]) * kPlanetKm;
    return km;
}

}  // namespace

TEST_CASE("Road line: a road along a winding river keeps to its bank and goes over only when it must") {
    const RoadWater water{winding, [](const Vec3 &) { return false; }};

    SUBCASE("both ends on one side: never over") {
        std::vector<Vec3> way;
        for (int i = 0; i <= 12; ++i) way.push_back(at(-13.0 + 26.0 * i / 12.0, i == 0 || i == 12 ? 2.0 : 0.1));
        REQUIRE(road_over_water(way, kPlanetKm, water).size() >= 6);
        const std::vector<Vec3> line = road_line(way, kPlanetKm, water);
        CHECK(length(line.front() - way.front()) == 0.0);
        CHECK(length(line.back() - way.back()) == 0.0);
        CHECK(road_over_water(line, kPlanetKm, water).empty());
        CHECK(km_of(line) < 1.25 * km_of(way));
    }
    SUBCASE("ends on different sides: over once, squarely") {
        const std::vector<Vec3> way = straight(-13.0, 2.0, 13.0, -2.0);
        REQUIRE(road_over_water(way, kPlanetKm, water).size() >= 3);
        const std::vector<Vec3> line = road_line(way, kPlanetKm, water);
        const std::vector<RoadOverWater> over = road_over_water(line, kPlanetKm, water);
        REQUIRE(over.size() == 1);
        CHECK(length(over[0].to - over[0].from) * kPlanetKm < 0.08 * 1.5);
    }
    SUBCASE("a road that goes over once and squarely is left as it is") {
        const std::vector<Vec3> way = straight(1.0, -9.0, 1.0, 9.0);
        REQUIRE(road_over_water(way, kPlanetKm, water).size() == 1);
        CHECK(road_line(way, kPlanetKm, water).size() == way.size());
    }
    SUBCASE("no way round through the sea") {
        const RoadWater shore{winding, [](const Vec3 &p) { return std::abs(y_of(p)) > 0.95; }};
        const std::vector<Vec3> way = straight(-13.0, 0.1, 13.0, 0.1);
        CHECK(road_line(way, kPlanetKm, shore).size() == way.size());
    }
}
