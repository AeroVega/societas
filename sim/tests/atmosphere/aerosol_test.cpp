// Ash and haze in the air (sprint 4): carried on the winds from their
// sources, spread around their latitude band, gone once the sources are.
#include <cmath>
#include <vector>

#include "doctest/doctest.h"
#include "societas/atmosphere/aerosol.h"

using namespace societas;

namespace {

constexpr double kRadiusKm = 6371.0;
constexpr double kOneDay = 1.0 / 365.25;

Vec3 at_lat_lon(double lat_deg, double lon_deg) {
    const double la = lat_deg * kDegToRad, lo = lon_deg * kDegToRad;
    return {std::cos(la) * std::cos(lo), std::cos(la) * std::sin(lo), std::sin(la)};
}

// A westerly everywhere: wind blowing toward the east at `speed` m/s.
struct World {
    const HexGrid &grid = *HexGrid::get(5);
    std::vector<float> u, v;
    explicit World(double speed) : u(grid.cell_count(), static_cast<float>(speed)), v(grid.cell_count(), 0.0f) {}
    double ash_at(const Aerosols &a, double lat, double lon) const { return a.ash()[grid.cell_at(at_lat_lon(lat, lon))]; }
    double haze_at(const Aerosols &a, double lat, double lon) const {
        return a.haze()[grid.cell_at(at_lat_lon(lat, lon))];
    }
};

AerosolSource eruption(double lat, double lon) {
    AerosolSource s;
    s.center = at_lat_lon(lat, lon);
    s.radius_km = 260.0;
    s.ash_depth = 10.0;
    s.haze_depth = 0.45;
    return s;
}

// Runs geological ticks (much longer than the lifetimes) until the plume settles.
void settle(Aerosols &a, const World &w, const std::vector<AerosolSource> &sources, int ticks = 40) {
    for (int i = 0; i < ticks; ++i) a.step(w.grid, kRadiusKm, w.u, w.v, sources, 33000.0);
}

}  // namespace

TEST_CASE("ash drifts downwind from an eruption and stays near its source") {
    World w(8.0);
    Aerosols a;
    settle(a, w, {eruption(45.0, 0.0)});
    const double over = w.ash_at(a, 45.0, 0.0);
    // 1,000 km is about 12.7 degrees of longitude at 45 degrees north.
    const double downwind = w.ash_at(a, 45.0, 12.7), upwind = w.ash_at(a, 45.0, -12.7);
    CHECK(over > 1.0);
    CHECK(over < 10.0);
    CHECK(downwind > 0.25);
    CHECK(downwind > 5.0 * upwind);
    // Thousands of kilometres away it has fallen out.
    CHECK(w.ash_at(a, 45.0, 100.0) < 0.05);
    CHECK(w.ash_at(a, -45.0, 0.0) == 0.0);
}

TEST_CASE("haze fills the source's latitude band and reaches the far hemisphere less") {
    World w(8.0);
    Aerosols a;
    settle(a, w, {eruption(50.0, 0.0)});
    const double band_far = w.haze_at(a, 50.0, 180.0);  // the other side of the planet, same latitude
    CHECK(band_far > 0.3);
    CHECK(w.haze_at(a, 50.0, 10.0) > band_far);       // thicker just downwind of the vent
    CHECK(w.haze_at(a, -50.0, 180.0) < 0.5 * band_far);  // the far hemisphere gets less
    CHECK(w.haze_at(a, -50.0, 180.0) > 0.0);
    CHECK(a.mean_haze() > 0.1);
    // A tropical eruption veils both hemispheres about evenly.
    Aerosols t;
    settle(t, w, {eruption(0.0, 0.0)});
    CHECK(w.haze_at(t, 40.0, 180.0) == doctest::Approx(w.haze_at(t, -40.0, 180.0)).epsilon(0.05));
}

TEST_CASE("overlapping eruptions put more in the air than one") {
    World w(8.0);
    Aerosols one, two;
    settle(one, w, {eruption(30.0, 0.0)});
    settle(two, w, {eruption(30.0, 0.0), eruption(-20.0, 120.0)});
    CHECK(two.mean_haze() > 1.5 * one.mean_haze());
    CHECK(two.mean_ash() > 1.5 * one.mean_ash());
}

TEST_CASE("the air clears once the sources stop, at the real lifetimes when ticks are short") {
    World w(8.0);
    Aerosols a;
    settle(a, w, {eruption(20.0, 0.0)});
    const double ash0 = w.ash_at(a, 20.0, 0.0), haze0 = a.mean_haze();
    REQUIRE(ash0 > 1.0);
    // A day later the ash has thinned by about e^(-1/2.5); the haze, with a
    // year's lifetime, has hardly changed.
    a.step(w.grid, kRadiusKm, w.u, w.v, {}, kOneDay);
    const double ash1 = w.ash_at(a, 20.0, 0.0);
    CHECK(ash1 < ash0 * 0.75);
    CHECK(ash1 > ash0 * 0.3);
    CHECK(a.mean_haze() > 0.99 * haze0);
    // A geological tick later both are gone, and stepping costs nothing.
    for (int i = 0; i < 30 && !a.clear_sky(); ++i) a.step(w.grid, kRadiusKm, w.u, w.v, {}, 33000.0);
    CHECK(a.clear_sky());
    CHECK(a.mean_ash() == 0.0);
    CHECK(a.mean_haze() == 0.0);
}

TEST_CASE("calm air keeps the ash over its source") {
    World w(0.0);
    Aerosols a;
    settle(a, w, {eruption(10.0, 40.0)});
    const double over = w.ash_at(a, 10.0, 40.0);
    CHECK(over > 1.5);
    CHECK(w.ash_at(a, 10.0, 52.0) == doctest::Approx(w.ash_at(a, 10.0, 28.0)).epsilon(0.1));
}
