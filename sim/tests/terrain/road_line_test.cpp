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

TEST_CASE("Road line: over a steep ridge a road goes round, or up across the slope") {
    const auto none = [](const Vec3 &) { return false; };
    const auto dry = [](const Vec3 &) { return 1e9; };
    const auto steepest = [&](const std::vector<Vec3> &line, const RoadWater &land) {
        double worst = 0.0;
        for (size_t i = 1; i < line.size(); ++i) {
            const int n = std::max(1, static_cast<int>(length(line[i] - line[i - 1]) * kPlanetKm / 0.05));
            for (int k = 0; k < n; ++k) {
                const Vec3 a = normalize(line[i - 1] * (1.0 - double(k) / n) + line[i] * (double(k) / n));
                const Vec3 b = normalize(line[i - 1] * (1.0 - double(k + 1) / n) + line[i] * (double(k + 1) / n));
                worst = std::max(worst, std::fabs(land.height_m(a) - land.height_m(b)) / (length(b - a) * kPlanetKm * 1000.0));
            }
        }
        return worst;
    };
    const std::vector<Vec3> way = straight(-10.0, 0.0, 10.0, 0.0);

    SUBCASE("gentle ground: the way is left exactly as it was") {
        const RoadWater land{dry, none, [](const Vec3 &p) { return 100.0 + 120.0 * std::sin(x_of(p)); }};
        const std::vector<Vec3> line = road_line(way, kPlanetKm, land);
        REQUIRE(line.size() == way.size());
        for (size_t i = 0; i < way.size(); ++i) CHECK(length(line[i] - way[i]) == 0.0);
    }
    SUBCASE("a hill: round it") {
        const RoadWater land{dry, none, [](const Vec3 &p) { return 900.0 * std::exp(-(x_of(p) * x_of(p) + y_of(p) * y_of(p)) / 1.5); }};
        REQUIRE(steepest(way, land) > 0.6);
        const std::vector<Vec3> line = road_line(way, kPlanetKm, land);
        CHECK(length(line.front() - way.front()) == 0.0);
        CHECK(length(line.back() - way.back()) == 0.0);
        CHECK(steepest(line, land) < 0.31);
        CHECK(km_of(line) < 1.25 * km_of(way));
    }
    SUBCASE("a long ridge no road can go round: up across the slope") {
        const RoadWater land{dry, none, [](const Vec3 &p) {
                                const double up = std::max(0.0, 1.0 - std::fabs(x_of(p)) / 1.2);
                                return 600.0 * up * up * (3.0 - 2.0 * up);
                            }};
        REQUIRE(steepest(way, land) > 0.7);
        const std::vector<Vec3> line = road_line(way, kPlanetKm, land);
        CHECK(steepest(line, land) < 0.40);
        CHECK(km_of(line) < 1.8 * km_of(way));
    }
    SUBCASE("a gap in the ridge: through it") {
        const RoadWater land{dry, none, [](const Vec3 &p) { return std::min(1.0, std::fabs(y_of(p) - 2.0)) * 1500.0 * std::max(0.0, 1.0 - std::fabs(x_of(p)) / 1.2); }};
        const std::vector<Vec3> line = road_line(way, kPlanetKm, land);
        CHECK(steepest(line, land) < 0.31);
        double at_gap = 1e9;
        for (const Vec3 &p : line)
            if (std::fabs(x_of(p)) < 0.2) at_gap = std::min(at_gap, std::fabs(y_of(p) - 2.0));
        CHECK(at_gap < 0.35);
    }
}
