#include <cmath>
#include <initializer_list>

#include "doctest/doctest.h"
#include "societas/orbit/orbit.h"

using namespace societas;
using namespace societas::constants;

TEST_CASE("Kepler's equation is solved to machine precision") {
    for (double e : {0.0, 0.1, 1.0 / 3.0, 0.9}) {
        for (int i = 0; i < 100; ++i) {
            const double M = -kPi + kTwoPi * i / 100.0;
            const double E = solve_kepler(M, e);
            CHECK(std::fabs(std::remainder(E - e * std::sin(E) - M, kTwoPi)) < 1e-12);
        }
    }
}

TEST_CASE("an eccentricity of 1/3 doubles the distance and quarters the sunlight") {
    PlanetParams p;
    p.eccentricity = 1.0 / 3.0;
    const Orbit o(p);
    CHECK(o.aphelion_au() / o.perihelion_au() == doctest::Approx(2.0));
    const SunState peri = o.at(0.0), aph = o.at(0.5 * o.year_years());
    CHECK(peri.distance_au == doctest::Approx(o.perihelion_au()));
    CHECK(aph.distance_au == doctest::Approx(o.aphelion_au()));
    CHECK(peri.flux_wm2 / aph.flux_wm2 == doctest::Approx(4.0));
}

TEST_CASE("orbit-averaged sunlight is 1/(a^2 sqrt(1-e^2)), 6% more at e = 1/3") {
    for (double e : {0.0, 0.2, 1.0 / 3.0}) {
        PlanetParams p;
        p.eccentricity = e;
        const Orbit o(p);
        const int steps = 200000;
        double sum = 0.0;
        for (int i = 0; i < steps; ++i) sum += o.at((i + 0.5) / steps * o.year_years()).flux_wm2;
        const double mean = sum / steps;
        CHECK(mean == doctest::Approx(o.orbit_mean_flux()).epsilon(1e-6));
        CHECK(o.orbit_mean_flux() == doctest::Approx(kSolarConstant / std::sqrt(1 - e * e)));
    }
    PlanetParams p;
    p.eccentricity = 1.0 / 3.0;
    CHECK(Orbit(p).orbit_mean_flux() / kSolarConstant == doctest::Approx(1.0607).epsilon(1e-4));
}

TEST_CASE("year length follows Kepler's third law") {
    PlanetParams p;
    p.zone_distance_au = 0.387;
    CHECK(Orbit(p).year_days() == doctest::Approx(88.0).epsilon(0.005));  // Mercury
    p.zone_distance_au = 9.537;
    CHECK(Orbit(p).year_years() == doctest::Approx(29.45).epsilon(0.005));  // Saturn
}

TEST_CASE("declination swings by the tilt over a year") {
    PlanetParams p;
    p.axial_tilt_deg = 23.4;
    const Orbit o(p);
    const double tilt = 23.4 * kDegToRad;
    // Perihelion is the northern winter solstice.
    CHECK(o.at(0.0).declination == doctest::Approx(-tilt).epsilon(1e-9));
    CHECK(o.at(0.5).declination == doctest::Approx(tilt).epsilon(1e-9));
    CHECK(o.at(0.25).declination == doctest::Approx(0.0).epsilon(1e-9));
    CHECK(o.at(0.25).solar_longitude == doctest::Approx(0.0).epsilon(1e-9));  // spring equinox
    p.axial_tilt_deg = 0.0;
    for (double t : {0.0, 0.3, 0.7}) CHECK(std::fabs(Orbit(p).at(t).declination) < 1e-12);
    p.axial_tilt_deg = 90.0;
    CHECK(Orbit(p).at(0.5).declination == doctest::Approx(kPi / 2).epsilon(1e-9));
}

TEST_CASE("solar day: prograde, retrograde and tidally locked") {
    PlanetParams p;
    p.day_length_hours = 24.0;
    p.axial_tilt_deg = 0.0;
    // Earth: a 24 h sidereal day gives a slightly longer solar day.
    const Orbit pro(p);
    CHECK(pro.solar_day_years() * kHoursPerYear == doctest::Approx(24.0 / (1.0 - 24.0 / kHoursPerYear)));
    p.axial_tilt_deg = 180.0;
    const Orbit retro(p);
    CHECK(retro.solar_day_years() * kHoursPerYear == doctest::Approx(24.0 / (1.0 + 24.0 / kHoursPerYear)));

    // Measure the solar day from the motion of the subsolar point.
    for (const Orbit *o : {&pro, &retro}) {
        const double dt = o->solar_day_years() / 4.0;
        const double l0 = o->at(10.0).subsolar_longitude;
        const double l1 = o->at(10.0 + dt).subsolar_longitude;
        double moved = std::remainder(l1 - l0, kTwoPi);
        CHECK(std::fabs(std::fabs(moved) - kPi / 2) < 1e-6);
    }

    p.tidally_locked = true;
    for (double tilt : {0.0, 180.0}) {
        p.axial_tilt_deg = tilt;
        const Orbit locked(p);
        CHECK(std::isinf(locked.solar_day_years()));
        for (double t : {0.0, 0.13, 0.5, 0.77, 3.2}) {
            const SunState s = locked.at(t);
            CHECK(std::fabs(std::remainder(s.subsolar_longitude, kTwoPi)) < 1e-9);
            CHECK(std::fabs(s.declination) < 1e-9);
        }
    }
}

TEST_CASE("daily mean insolation") {
    const double F = 1361.0;
    // Equator at equinox: F / pi.
    CHECK(daily_mean_insolation(F, 0.0, 0.0) == doctest::Approx(F / kPi));
    // Pole in polar day: constant sun at the declination's height.
    const double d = 23.4 * kDegToRad;
    CHECK(daily_mean_insolation(F, kPi / 2, d) == doctest::Approx(F * std::sin(d)));
    CHECK(daily_mean_insolation(F, -kPi / 2, d) == doctest::Approx(0.0));
    // Averaged over the sphere it is F / 4 for any declination.
    for (double decl : {0.0, 0.3, -0.9}) {
        const int n = 20000;
        double sum = 0.0, wsum = 0.0;
        for (int i = 0; i < n; ++i) {
            const double lat = -kPi / 2 + kPi * (i + 0.5) / n;
            sum += daily_mean_insolation(F, lat, decl) * std::cos(lat);
            wsum += std::cos(lat);
        }
        CHECK(sum / wsum == doctest::Approx(F / 4).epsilon(1e-4));
    }
}

TEST_CASE("instantaneous insolation follows the sun") {
    PlanetParams p;
    p.axial_tilt_deg = 0.0;
    const Orbit o(p);
    const SunState s = o.at(0.0);
    // Time 0 puts the star over longitude 0 on the equator.
    CHECK(s.sun_dir_body.x == doctest::Approx(1.0));
    CHECK(instant_insolation(s.flux_wm2, Vec3{1, 0, 0}, s.sun_dir_body) == doctest::Approx(s.flux_wm2));
    CHECK(instant_insolation(s.flux_wm2, Vec3{-1, 0, 0}, s.sun_dir_body) == 0.0);
}
