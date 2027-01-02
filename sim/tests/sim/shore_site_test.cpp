#include <cmath>

#include <doctest/doctest.h>
#include "societas/sim/buildable.h"
#include "societas/sim/shore_site.h"

using namespace societas;

namespace {

constexpr double kPlanetKm = 6371.0;

Vec3 at_km(double x, double y) { return normalize(Vec3{x / kPlanetKm, y / kPlanetKm, 1.0}); }
double x_of(const Vec3 &p) { return p.x / p.z * kPlanetKm; }
double y_of(const Vec3 &p) { return p.y / p.z * kPlanetKm; }

// A coast along y = `line(x)`, the sea to the north, the land rising behind it at `grade(x)`.
template <class Line, class Grade>
ShoreGround coast(Line line, Grade grade) {
    return {[=](const Vec3 &p) { return 1000.0 * (line(x_of(p)) - y_of(p)) * (y_of(p) > line(x_of(p)) ? 0.05 : grade(x_of(p))); }, {}};
}

}  // namespace

TEST_CASE("Harbour shore: straight on where the beach is fair, along the coast where it lies under cliffs") {
    const auto level = [](double) { return 0.0; };
    const Vec3 town = at_km(0, -3), sea = at_km(0, 20);

    SUBCASE("a fair beach: straight to the water, and nothing else is looked at") {
        const ShoreSite s = find_shore(town, sea, kPlanetKm, coast(level, [](double) { return 0.1; }));
        REQUIRE(s.found);
        CHECK(s.gentle);
        CHECK_FALSE(s.walked);
        CHECK(std::fabs(x_of(s.at)) < 0.01);
        CHECK(std::fabs(y_of(s.at)) < 0.01);
        CHECK(s.climb_m == doctest::Approx(9.0).epsilon(0.05));
    }
    SUBCASE("cliffs with a beach 7 km along: the harbour is there") {
        const auto g = [](double x) { return x > 7.0 && x < 8.5 ? 0.1 : 1.2; };
        const ShoreSite s = find_shore(town, sea, kPlanetKm, coast(level, g));
        REQUIRE(s.found);
        CHECK(s.gentle);
        CHECK(s.walked);
        CHECK(x_of(s.at) > 6.95);
        CHECK(x_of(s.at) < 7.3);
    }
    SUBCASE("of two beaches the nearer") {
        const auto g = [](double x) { return (x > 9.0 && x < 10.0) || (x < -5.0 && x > -6.0) ? 0.1 : 1.2; };
        const ShoreSite s = find_shore(town, sea, kPlanetKm, coast(level, g));
        REQUIRE(s.gentle);
        CHECK(x_of(s.at) < -4.95);
        CHECK(x_of(s.at) > -5.3);
    }
    SUBCASE("round the coves and headlands of a winding coast") {
        const auto line = [](double x) { return 0.8 * std::sin(x * 1.3); };
        const auto g = [](double x) { return x > 8.0 && x < 9.5 ? 0.1 : 1.2; };
        const ShoreSite s = find_shore(town, sea, kPlanetKm, coast(line, g));
        REQUIRE(s.found);
        CHECK(s.gentle);
        CHECK(std::fabs(y_of(s.at) - line(x_of(s.at))) < 0.01);
    }
    SUBCASE("cliffs all the way: the lowest of them, and it says so") {
        const auto g = [](double x) { return 0.8 + 0.02 * std::fabs(x - 4.0); };
        const ShoreSite s = find_shore(town, sea, kPlanetKm, coast(level, g));
        REQUIRE(s.found);
        CHECK_FALSE(s.gentle);
        CHECK(std::fabs(x_of(s.at) - 4.0) < 0.3);
    }
    SUBCASE("a low wall at the water's edge is a cliff too, however level the land above it") {
        ShoreGround ground;
        ground.height_m = [](const Vec3 &p) {
            const double back_m = -1000.0 * y_of(p);
            if (back_m <= 0.0) return 0.05 * back_m;
            return x_of(p) > 3.0 && x_of(p) < 4.0 ? 0.1 * back_m : std::min(back_m * 1.5, 18.0);
        };
        const ShoreSite s = find_shore(town, sea, kPlanetKm, ground);
        REQUIRE(s.found);
        CHECK(s.gentle);
        CHECK(x_of(s.at) > 2.95);
        CHECK(x_of(s.at) < 3.3);
    }
    SUBCASE("clear of a river's mouth") {
        ShoreGround ground = coast(level, [](double) { return 0.1; });
        ground.river_clear_km = [](const Vec3 &p) { return std::fabs(x_of(p)) - 0.1; };
        const ShoreSite s = find_shore(town, sea, kPlanetKm, ground);
        REQUIRE(s.found);
        CHECK(s.gentle);
        CHECK(std::fabs(x_of(s.at)) >= 0.12);
        CHECK(std::fabs(x_of(s.at)) < 0.3);
    }
    SUBCASE("no sea that way: nothing found") {
        const ShoreSite s = find_shore(town, at_km(0, -20), kPlanetKm, coast(level, [](double) { return 0.1; }));
        CHECK_FALSE(s.found);
    }
}
