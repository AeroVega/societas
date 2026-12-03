#include <cmath>
#include <initializer_list>

#include "climate_test_util.h"
#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;
using namespace societas::test;

namespace {

// Annual-mean temperature of the ocean surface in a latitude band (coarse cells).
double band_ocean_t(const Climate &c, double lat_lo, double lat_hi) {
    double s = 0, w = 0;
    for (int i = 0; i < c.coarse().cell_count(); ++i) {
        const double lat = c.coarse().latitude(i) * kRadToDeg;
        if (lat >= lat_lo && lat < lat_hi) { s += c.ocean_temperature()[i] * c.coarse().area(i); w += c.coarse().area(i); }
    }
    return s / w;
}

double global_land_t(const Climate &c, double lat_lo, double lat_hi) {
    double s = 0, w = 0;
    for (int i = 0; i < c.coarse().cell_count(); ++i) {
        const double lat = c.coarse().latitude(i) * kRadToDeg;
        if (lat >= lat_lo && lat < lat_hi) { s += c.land_temperature()[i] * c.coarse().area(i); w += c.coarse().area(i); }
    }
    return s / w;
}

// Seasonal swing (max - min over a year, sampled 24 times) of a band's land temperature.
double seasonal_swing(ClimateWorld &w, double lat_lo, double lat_hi) {
    double lo = 1e9, hi = -1e9, t = 0.0;
    for (int i = 0; i < 24; ++i) {
        t = w.run(t, 1.0 / 24.0);
        const double v = global_land_t(*w.climate, lat_lo, lat_hi);
        lo = std::min(lo, v);
        hi = std::max(hi, v);
    }
    return hi - lo;
}

}  // namespace

TEST_CASE("the equator is warmer than the poles at zero tilt") {
    ClimateWorld w;
    w.params.axial_tilt_deg = 0.0;
    w.settle();
    const double eq = band_ocean_t(*w.climate, -10, 10);
    const double north = band_ocean_t(*w.climate, 70, 90);
    const double south = band_ocean_t(*w.climate, -90, -70);
    CHECK(eq > north + 25.0);
    CHECK(eq > south + 25.0);
    CHECK(north == doctest::Approx(south).epsilon(0.05));  // symmetric without tilt
}

TEST_CASE("no seasons at zero tilt and zero eccentricity") {
    ClimateWorld w;
    w.params.axial_tilt_deg = 0.0;
    w.params.eccentricity = 0.0;
    w.elevation.assign(w.fine->cell_count(), 300.0f);  // all land: the most seasonal surface
    w.settle();
    CHECK(seasonal_swing(w, 40, 60) < 0.2);
}

TEST_CASE("high tilt gives strong seasons") {
    double swing[2];
    int i = 0;
    for (double tilt : {23.4, 60.0}) {
        ClimateWorld w;
        w.params.axial_tilt_deg = tilt;
        w.elevation.assign(w.fine->cell_count(), 300.0f);
        w.settle();
        swing[i++] = seasonal_swing(w, 40, 60);
    }
    CHECK(swing[0] > 10.0);
    CHECK(swing[1] > swing[0] + 10.0);
}

TEST_CASE("eccentricity alone makes seasons") {
    ClimateWorld w;
    w.params.axial_tilt_deg = 0.0;
    w.params.eccentricity = 0.3;
    w.elevation.assign(w.fine->cell_count(), 300.0f);
    w.settle();
    // Both hemispheres warm together near perihelion (time 0) and cool near aphelion.
    const double peri = global_land_t(*w.climate, -90, 90);
    w.run(0.0, 0.5);
    const double aph = global_land_t(*w.climate, -90, 90);
    CHECK(peri > aph + 5.0);
    CHECK(seasonal_swing(w, -20, 20) > 5.0);
}

TEST_CASE("polar ice raises albedo and cools the poles") {
    ClimateTuning off;
    off.ice_albedo_feedback = false;
    ClimateWorld with_ice, without_ice(5, 4, off);
    // An Earth-like atmosphere, cool enough for polar sea ice.
    with_ice.atmosphere.partial_bar = {0.78, 280e-6, 0.21};
    without_ice.atmosphere.partial_bar = {0.78, 280e-6, 0.21};
    with_ice.settle();
    without_ice.settle();
    // Where there is sea ice, the surface reflects more.
    int iced = 0;
    for (int c = 0; c < with_ice.climate->coarse().cell_count(); ++c) {
        if (with_ice.climate->sea_ice()[c] > 0.5f) {
            ++iced;
            CHECK(with_ice.climate->albedo_ocean()[c] > with_ice.climate->tuning().albedo_ocean + 0.1);
        }
    }
    CHECK(iced > 0);
    CHECK(band_ocean_t(*with_ice.climate, 70, 90) < band_ocean_t(*without_ice.climate, 70, 90) - 3.0);
}

TEST_CASE("a mountain ridge casts a rain shadow") {
    // A continent in the westerlies (lat 35..60) with a north-south ridge
    // near its western coast. Wind blows from the west.
    auto build = [](ClimateWorld &w, bool ridge) {
        for (int c = 0; c < w.fine->cell_count(); ++c) {
            const double lat = w.lat_deg(c), lon = w.lon_deg(c);
            if (lat > 30 && lat < 65 && lon > -30 && lon < 50) {
                w.elevation[c] = 300.0f;
                if (ridge && lon > -20 && lon < -8) w.elevation[c] = 4000.0f;
            }
        }
        w.settle();
    };
    ClimateWorld flat, ridged;
    build(flat, false);
    build(ridged, true);
    const FineClimate ff = flat.downscaled(), fr = ridged.downscaled();
    auto zone = [&](const ClimateWorld &w, double lo, double hi) {
        return [&w, lo, hi](int c) { return w.lat_deg(c) > 40 && w.lat_deg(c) < 55 && w.lon_deg(c) > lo && w.lon_deg(c) < hi; };
    };
    const double windward = ridged.mean(fr.annual_precipitation_mm, zone(ridged, -30, -21));
    const double lee = ridged.mean(fr.annual_precipitation_mm, zone(ridged, -5, 15));
    const double lee_flat = flat.mean(ff.annual_precipitation_mm, zone(flat, -5, 15));
    MESSAGE("windward " << windward << " mm, lee " << lee << " mm, same place without ridge " << lee_flat << " mm");
    CHECK(windward > 1.5 * lee);
    CHECK(lee < 0.75 * lee_flat);
}

TEST_CASE("a tidally locked planet is warmer on the day side") {
    ClimateWorld w;
    w.params.tidally_locked = true;
    w.params.axial_tilt_deg = 0.0;
    w.settle();
    const Climate &c = *w.climate;
    double day = 0, night = 0, wd = 0, wn = 0;
    const Vec3 sub = Orbit(w.params).at(0.0).sun_dir_body;
    for (int i = 0; i < c.coarse().cell_count(); ++i) {
        const double d = dot(c.coarse().center(i), sub);
        const double a = c.coarse().area(i);
        if (d > 0.5) { day += a * c.ocean_temperature()[i]; wd += a; }
        if (d < -0.5) { night += a * c.ocean_temperature()[i]; wn += a; }
    }
    CHECK(day / wd > night / wn + 30.0);
    // Surface wind blows toward the substellar point.
    int toward = 0, total = 0;
    for (int i = 0; i < c.coarse().cell_count(); ++i) {
        const Vec3 p = c.coarse().center(i);
        const double d = dot(p, sub);
        if (d > 0.95 || d < -0.95) continue;
        const Vec3 e = c.coarse().east(i), n = c.coarse().north(i);
        const Vec3 wind = e * c.wind_east()[i] + n * c.wind_north()[i];
        toward += dot(wind, sub) > 0.0;
        ++total;
    }
    CHECK(toward == total);
}

TEST_CASE("day length sets the number of wind bands") {
    auto sign_changes = [](double day_hours) {
        PlanetParams p;
        p.day_length_hours = day_hours;
        p.axial_tilt_deg = 0.0;
        const Orbit o(p);
        const WindModel wm = WindModel::from(o, o.at(0.0));
        int changes = 0;
        double prev = 0.0;
        for (int i = 1; i < 900; ++i) {
            const double lat = i * 0.1 * kDegToRad;
            double u, v, r;
            wm.at(lat, Vec3{std::cos(lat), 0, std::sin(lat)}, u, v, r);
            if (prev != 0.0 && (u > 0) != (prev > 0)) ++changes;
            prev = u;
        }
        return changes;
    };
    CHECK(sign_changes(24.0) == 2);  // trades, westerlies, polar easterlies
    CHECK(sign_changes(6.0) > sign_changes(24.0));
    CHECK(sign_changes(24.0 * 30) < sign_changes(24.0));
    // Earth-like: easterly trades at 15 degrees, westerlies at 45.
    PlanetParams p;
    p.axial_tilt_deg = 0.0;
    const Orbit o(p);
    const WindModel wm = WindModel::from(o, o.at(0.0));
    double u, v, r;
    wm.at(15 * kDegToRad, Vec3{1, 0, 0}, u, v, r);
    CHECK(u < 0.0);
    CHECK(r < 0.5);
    wm.at(45 * kDegToRad, Vec3{1, 0, 0}, u, v, r);
    CHECK(u > 0.0);
    wm.at(0.0, Vec3{1, 0, 0}, u, v, r);
    CHECK(r > 0.9);  // rising air at the equator
    wm.at(30 * kDegToRad, Vec3{1, 0, 0}, u, v, r);
    CHECK(r < -0.9);  // sinking air in the subtropics
}

TEST_CASE("wet and dry latitude bands appear on a water world") {
    ClimateWorld w;
    w.params.axial_tilt_deg = 0.0;
    w.settle();
    const FineClimate f = w.downscaled();
    auto band = [&](double lo, double hi) { return w.mean(f.annual_precipitation_mm, [&](int c) { return w.lat_deg(c) > lo && w.lat_deg(c) < hi; }); };
    const double itcz = band(-5, 5), subtropics = band(22, 35), midlat = band(45, 65);
    MESSAGE("equator " << itcz << ", subtropics " << subtropics << ", mid-latitudes " << midlat << " mm/yr");
    CHECK(itcz > 2.0 * subtropics);
    CHECK(midlat > 1.3 * subtropics);
}

TEST_CASE("ocean currents warm east coasts and cool west coasts in the subtropics") {
    // One continent band: its east coast (ocean to the east, land to the west
    // of the water) gets the warm current.
    ClimateWorld w(6, 5);
    for (int c = 0; c < w.fine->cell_count(); ++c) {
        const double lat = w.lat_deg(c), lon = w.lon_deg(c);
        if (lat > -50 && lat < 50 && lon > -40 && lon < 40) w.elevation[c] = 300.0f;
    }
    w.settle();
    const Climate &c = *w.climate;
    double east_coast = 0, west_coast = 0;
    int ne = 0, nw = 0;
    for (int i = 0; i < c.coarse().cell_count(); ++i) {
        const double lat = c.coarse().latitude(i) * kRadToDeg, lon = c.coarse().longitude(i) * kRadToDeg;
        if (lat < 20 || lat > 35 || c.land_share()[i] > 0.1f) continue;
        if (lon > 42 && lon < 50) { east_coast += c.ocean_temperature()[i]; ++ne; }
        if (lon > -50 && lon < -42) { west_coast += c.ocean_temperature()[i]; ++nw; }
    }
    REQUIRE(ne > 0);
    REQUIRE(nw > 0);
    MESSAGE("sea off the east coast " << east_coast / ne << " C, off the west coast " << west_coast / nw << " C");
    CHECK(east_coast / ne > west_coast / nw + 2.0);
}

TEST_CASE("explain contributions sum to the reported values") {
    ClimateWorld w;
    generate_seeded(*w.fine, 3, w.elevation);
    w.settle();
    w.run(0.0, 0.3);
    const FineClimate f = w.downscaled();
    for (int cell = 0; cell < w.fine->cell_count(); cell += 97) {
        const Explanation x = w.climate->explain(cell, w.elevation, w.params.ocean_level_m);
        double t = 0, p = 0;
        for (const auto &part : x.temperature) t += part.value;
        for (const auto &part : x.precipitation) p += part.value;
        CHECK(t == doctest::Approx(x.temperature_c).epsilon(1e-9));
        CHECK(p == doctest::Approx(x.precipitation_mm_yr).epsilon(1e-6));
        // And the explanation agrees with the downscaled fields the view shows.
        CHECK(x.temperature_c == doctest::Approx(f.temperature_c[cell]).epsilon(1e-3));
        CHECK(x.precipitation_mm_yr == doctest::Approx(f.precipitation_mm_yr[cell]).epsilon(1e-3));
        CHECK(x.biome == f.biome[cell]);
        CHECK(x.temperature.size() >= 8);
    }
}

TEST_CASE("climate steps are deterministic") {
    ClimateWorld a, b;
    generate_seeded(*a.fine, 9, a.elevation);
    b.elevation = a.elevation;
    a.settle();
    b.settle();
    a.run(0.0, 0.5);
    b.run(0.0, 0.5);
    uint64_t ha = kFnvOffset, hb = kFnvOffset;
    a.climate->hash(ha);
    b.climate->hash(hb);
    CHECK(ha == hb);
    // Threaded downscaling matches single-threaded.
    FineClimate one, many;
    a.climate->downscale(a.elevation, 0.0, one, 1);
    a.climate->downscale(a.elevation, 0.0, many, 8);
    CHECK(one.temperature_c == many.temperature_c);
    CHECK(one.precipitation_mm_yr == many.precipitation_mm_yr);
}

TEST_CASE("the default planet ends up with liquid water over most of its surface") {
    WorldConfig cfg;  // default parameters and atmosphere, seeded terrain
    cfg.seed = 1;
    cfg.grid_level = 6;
    cfg.climate_level = 5;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_speed(4));
    for (int i = 0; i < 60; ++i) sim.step();  // two more years
    const Climate &c = sim.climate();
    MESSAGE("global mean " << c.global_mean_temperature() << " C, ocean " << c.ocean_area_share()
                           << ", liquid share of the ocean " << c.liquid_ocean_share());
    CHECK(c.ocean_area_share() > 0.6);
    CHECK(c.liquid_ocean_share() > 0.8);
    CHECK(c.ocean_area_share() * c.liquid_ocean_share() > 0.5);
    CHECK(c.global_mean_temperature() > 5.0);  // temperate, like Earth
    CHECK(c.global_mean_temperature() < 20.0);
}

TEST_CASE("a farther orbit is colder, a thicker atmosphere warmer") {
    auto mean_t = [](double orbit_ratio, double radius_km) {
        ClimateWorld w;
        w.params.orbit_ratio = orbit_ratio;
        w.params.radius_km = radius_km;
        w.atmosphere = starting_atmosphere(radius_km);
        w.settle();
        return w.climate->global_mean_temperature();
    };
    const double base = mean_t(1.0, 6371.0);
    CHECK(mean_t(1.5, 6371.0) < base - 15.0);
    CHECK(mean_t(1.0, 15000.0) > base + 1.0);
}
