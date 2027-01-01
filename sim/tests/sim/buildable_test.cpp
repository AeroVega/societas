#include <doctest/doctest.h>

#include <cmath>
#include <functional>

#include "societas/sim/buildable.h"

using namespace societas;
using namespace societas::buildable;

namespace {

struct Ground : TownGround {
    std::function<double(double, double)> height, water;
    Ground(std::function<double(double, double)> h, std::function<double(double, double)> w = [](double, double) { return 1e6; })
        : height(std::move(h)), water(std::move(w)) {}
    double height_m(double x, double y) const override { return height(x, y); }
    double water_m(double x, double y) const override { return water(x, y); }
};

constexpr double kDisc = 3.14159265 * 500.0 * 500.0;

}  // namespace

TEST_CASE("Buildable: open and gently rising ground is all a place's own") {
    CHECK(footprint(Ground([](double, double) { return 40.0; }), 500.0, 1e12).open_m2 > 0.85 * kDisc);
    CHECK(footprint(Ground([](double x, double) { return 400.0 + 0.20 * x; }), 500.0, 1e12).open_m2 > 0.85 * kDisc);
}

TEST_CASE("Buildable: a slope no house can stand on is no room, however far it runs") {
    CHECK(footprint(Ground([](double x, double) { return 400.0 + 0.6 * x; }), 500.0, 1e12).open_m2 == 0.0);
}

TEST_CASE("Buildable: a ledge between a wall and the sea counts its own ground only") {
    // 100 m of level ground, a wall to the north with a plateau on top of it, and water to the south.
    const Ground ledge([](double, double y) { return y < 50.0 ? 30.0 : y < 110.0 ? 30.0 + 5.0 * (y - 50.0) : 330.0; },
                       [](double, double y) { return y + 50.0; });
    const Footprint room = footprint(ledge, 500.0, 1e12);
    CHECK(room.open_m2 > 0.0);
    CHECK(room.open_m2 < 1000.0 * 110.0);  // none of the plateau, which is wide and level but out of reach
}

TEST_CASE("Buildable: ground over the water belongs to the other bank") {
    const Ground banks([](double, double) { return 20.0; }, [](double x, double) { return std::fabs(x - 100.0) - 30.0; });
    const Footprint room = footprint(banks, 500.0, 1e12);
    CHECK(room.open_m2 > 0.3 * kDisc);
    CHECK(room.open_m2 < 0.65 * kDisc);
}

TEST_CASE("Buildable: the search stops at enough") {
    const Ground plain([](double, double) { return 40.0; });
    const Footprint room = footprint(plain, 500.0, 60000.0);
    CHECK(room.open_m2 == 60000.0);
    CHECK(room.looked_m2 < 62000.0);
}

TEST_CASE("Buildable: the grade of a way, and how far water on it would climb") {
    const WayGrade even = grade_of({0.0, 4.0, 8.0, 12.0}, 40.0);
    CHECK(even.steepest == doctest::Approx(0.1));
    CHECK(even.steep_m == 0.0);
    const WayGrade wall = grade_of({0.0, 4.0, 60.0, 44.0}, 40.0);
    CHECK(wall.steepest == doctest::Approx(1.4));
    CHECK(wall.steep_m == 80.0);
    CHECK(wall.too_steep_m == 40.0);

    int where = -1;
    CHECK(uphill({90.0, 70.0, 70.0, 20.0, 0.0}, &where) == 0.0);
    CHECK(where == -1);
    CHECK(uphill({90.0, 60.0, 75.0, 61.0, 74.0, 0.0}, &where) == 15.0);
    CHECK(where == 2);
}
