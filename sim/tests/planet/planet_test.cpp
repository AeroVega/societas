#include "doctest/doctest.h"
#include "societas/planet/planet.h"

using namespace societas;
using namespace societas::constants;

TEST_CASE("derived physics matches the planet size table (2.5)") {
    struct Row { double r, g, area_m, mass, vesc; };
    const Row rows[] = {
        {3389.5, 5.2, 144, 0.15, 6.0},
        {6371.0, 9.8, 510, 1.0, 11.2},
        {15927.5, 24.5, 3188, 15.6, 28.0},
    };
    for (const Row &row : rows) {
        const PlanetPhysics p = derive_physics(row.r);
        CHECK(p.gravity_ms2 == doctest::Approx(row.g).epsilon(0.01));
        CHECK(p.surface_area_km2 / 1e6 == doctest::Approx(row.area_m).epsilon(0.01));
        CHECK(p.mass_earths == doctest::Approx(row.mass).epsilon(0.01));
        CHECK(p.escape_velocity_kms == doctest::Approx(row.vesc).epsilon(0.01));
    }
    // Gravity grows in direct proportion to radius.
    CHECK(derive_physics(2 * 5000.0).gravity_ms2 == doctest::Approx(2 * derive_physics(5000.0).gravity_ms2));
}

TEST_CASE("parameters clamp to their decided ranges") {
    PlanetParams p;
    p.radius_km = 100.0;
    p.zone_distance_au = 50.0;
    p.orbit_ratio = 0.1;
    p.eccentricity = 0.9;
    p.axial_tilt_deg = 270.0;
    p.day_length_hours = 1.0;
    const PlanetParams c = p.clamped();
    CHECK(c.radius_km == kMinRadiusKm);
    CHECK(c.zone_distance_au == kMaxZoneDistanceAu);
    CHECK(c.orbit_ratio == doctest::Approx(min_orbit_ratio()));
    CHECK(c.eccentricity == doctest::Approx(1.0 / 3.0));
    CHECK(c.axial_tilt_deg == 180.0);
    CHECK(c.day_length_hours == 6.0);
    p.radius_km = 1e6;
    CHECK(p.clamped().radius_km == kMaxRadiusKm);
}

TEST_CASE("defaults are an Earth-sized planet on an Earth orbit") {
    const PlanetParams p;
    CHECK(p.radius_km == 6371.0);
    CHECK(p.zone_distance_au == 1.0);
    CHECK(p.semi_major_axis_au() == 1.0);
    CHECK(p.eccentricity == 0.0);
    CHECK(p.axial_tilt_deg == doctest::Approx(23.4));
    CHECK(p.day_length_hours == 24.0);
    CHECK_FALSE(p.tidally_locked);
    CHECK(p == p.clamped());
}

TEST_CASE("habitable zone edges by sunlight (3.8)") {
    CHECK(min_orbit_ratio() == doctest::Approx(0.95).epsilon(0.002));
    CHECK(max_orbit_ratio() == doctest::Approx(1.68).epsilon(0.003));
    CHECK(relative_sunlight(1.0, min_orbit_ratio()) == doctest::Approx(1.107));
    CHECK(relative_sunlight(1.0, max_orbit_ratio()) == doctest::Approx(0.356));
    // Sunlight depends only on a / D, so moving the zone keeps it.
    CHECK(relative_sunlight(5.0, 5.0 * 1.2) == doctest::Approx(relative_sunlight(1.0, 1.2)));
    CHECK(star_luminosity(9.537) == doctest::Approx(91).epsilon(0.01));
    CHECK(star_luminosity(0.387) == doctest::Approx(0.15).epsilon(0.01));
}

TEST_CASE("year length table (3.8)") {
    struct Row { double d, a_lo, a_hi, year_lo_days, year_hi_days; };
    const Row rows[] = {
        {0.387, 0.37, 0.65, 81, 191},
        {1.0, 0.95, 1.68, 338, 2.2 * 365.25},
        {9.537, 9.1, 16.0, 27 * 365.25, 64 * 365.25},
    };
    for (const Row &r : rows) {
        const double a_lo = r.d * min_orbit_ratio(), a_hi = r.d * max_orbit_ratio();
        CHECK(a_lo == doctest::Approx(r.a_lo).epsilon(0.01));
        CHECK(a_hi == doctest::Approx(r.a_hi).epsilon(0.01));
        CHECK(year_length_years(a_lo) * kDaysPerYear == doctest::Approx(r.year_lo_days).epsilon(0.015));
        CHECK(year_length_years(a_hi) * kDaysPerYear == doctest::Approx(r.year_hi_days).epsilon(0.015));
    }
    CHECK(year_length_years(1.0) == 1.0);
}

TEST_CASE("grid level follows planet size (2.2)") {
    CHECK(grid_level_for_radius(kMinRadiusKm) == 7);
    CHECK(grid_level_for_radius(kEarthRadiusKm) == 8);
    CHECK(ideal_grid_level(kMaxRadiusKm) == 9);
    CHECK(grid_level_for_radius(kMaxRadiusKm) == 8);  // capped until level 9 is measured
}
