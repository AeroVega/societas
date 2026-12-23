// The fields the view draws the living planet from: cloud cover, surface
// ocean currents and the seasonal range of ice and snow.
#include <algorithm>
#include <cmath>
#include <vector>

#include "climate_test_util.h"
#include "doctest/doctest.h"

using namespace societas;
using namespace societas::test;

namespace {

// One continent from pole to pole between 30 W and 30 E; ocean elsewhere.
ClimateWorld basin_world(bool locked = false, int circulation = Climate::kLatestCirculation) {
    ClimateWorld w;
    w.climate->set_circulation(circulation);
    w.params.tidally_locked = locked;
    for (int c = 0; c < w.fine->cell_count(); ++c)
        if (std::fabs(w.lon_deg(c)) < 30.0 && std::fabs(w.lat_deg(c)) < 65.0) w.elevation[c] = 400.0f;
    w.settle();
    return w;
}

bool is_land(const ClimateWorld &w, int c) { return w.elevation[c] > w.params.ocean_level_m; }

}  // namespace

void check_currents(const ClimateWorld &w) {
    const FineClimate f = w.downscaled();
    double east_v = 0, west_v = 0;
    int east_n = 0, west_n = 0;
    for (int c = 0; c < w.fine->cell_count(); ++c) {
        if (is_land(w, c)) {
            CHECK(f.current_east[c] == 0.0f);
            CHECK(f.current_north[c] == 0.0f);
            continue;
        }
        const double lat = w.lat_deg(c), lon = w.lon_deg(c);
        if (lat < 20.0 || lat > 35.0) continue;
        if (lon > 32.0 && lon < 45.0) { east_v += f.current_north[c]; ++east_n; }    // land to the west
        if (lon < -32.0 && lon > -45.0) { west_v += f.current_north[c]; ++west_n; }  // land to the east
    }
    REQUIRE(east_n > 0);
    REQUIRE(west_n > 0);
    // A Gulf Stream off the continent's east coast, a Canary Current off its west.
    CHECK(east_v / east_n > 0.15);
    CHECK(west_v / west_n < -0.05);
    // The flowing sea carries its warmth with it: over the basin, water that
    // runs poleward warms the sea it reaches and water that runs back cools it.
    if (w.climate->circulation() == Climate::kFlowing) {
        const Climate &cl = *w.climate;
        double warm = 0.0, cold = 0.0, warm_n = 0.0, cold_n = 0.0, west = 0.0, east = 0.0;
        int west_n2 = 0, east_n2 = 0;
        for (int c = 0; c < cl.coarse().cell_count(); ++c) {
            if (cl.land_share()[c] > 0.5) continue;
            const double heat = cl.current_heat()[c], lat = cl.coarse().latitude(c) * kRadToDeg, lon = cl.coarse().longitude(c) * kRadToDeg;
            const double poleward = cl.current_north()[c] * (lat >= 0.0 ? 1.0 : -1.0);
            if (std::fabs(lat) > 15.0 && std::fabs(lat) < 40.0) {
                if (poleward > 0.1) { warm += heat; ++warm_n; }
                if (poleward < -0.02) { cold += heat; ++cold_n; }
                if (lon > 30.0 && lon < 50.0) { west += heat; ++west_n2; }
                if (lon < -30.0 && lon > -50.0) { east += heat; ++east_n2; }
            }
        }
        REQUIRE(warm_n > 0);
        REQUIRE(cold_n > 0);
        MESSAGE("heat where it runs poleward " << warm / warm_n << ", equatorward " << cold / cold_n << " W/m2; the basin's west " << west / west_n2 << ", east " << east / east_n2);
        CHECK(warm / warm_n > 5.0);
        CHECK(cold / cold_n < -2.0);
        CHECK(west / west_n2 > east / east_n2 + 10.0);
        return;
    }
    // The coarse current agrees with the climate's heat: warm water runs poleward.
    const Climate &cl = *w.climate;
    int agree = 0, strong = 0;
    for (int c = 0; c < cl.coarse().cell_count(); ++c) {
        const double heat = cl.current_heat()[c];
        if (std::fabs(heat) < 10.0) continue;
        ++strong;
        const double poleward = cl.current_north()[c] * (cl.coarse().latitude(c) >= 0.0 ? 1.0 : -1.0);
        if ((poleward > 0.0) == (heat > 0.0)) ++agree;
    }
    REQUIRE(strong > 10);
    CHECK(agree >= strong * 9 / 10);
}

TEST_CASE("ocean currents run only at sea, poleward where warm and equatorward where cold") {
    for (int circulation : {Climate::kLatitudeBands, Climate::kFlowing}) check_currents(basin_world(false, circulation));
}

TEST_CASE("ocean currents never run into a coast") {
    ClimateWorld w = basin_world();
    const Climate &cl = *w.climate;
    const HexGrid &g = cl.coarse();
    for (int c = 0; c < g.cell_count(); ++c) {
        double nx = 0, ny = 0;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const double dl = cl.land_share()[g.neighbor(e)] - cl.land_share()[c];
            nx += dl * g.neighbor_dir_east(e);
            ny += dl * g.neighbor_dir_north(e);
        }
        if (std::hypot(nx, ny) < 1e-3) continue;
        const double into = (cl.current_east()[c] * nx + cl.current_north()[c] * ny) / std::hypot(nx, ny);
        CHECK(into <= 1e-5);
    }
}

TEST_CASE("a tidally locked planet has no ocean currents") {
    ClimateWorld w = basin_world(true);
    const FineClimate f = w.downscaled();
    CHECK(*std::max_element(f.current_east.begin(), f.current_east.end()) == 0.0f);
    CHECK(*std::max_element(f.current_north.begin(), f.current_north.end()) == 0.0f);
}

TEST_CASE("cloud cover stays in 0 to 1 and follows the rain") {
    ClimateWorld w = basin_world();
    w.run(0.0, 1.0);
    const FineClimate f = w.downscaled();
    const int n = w.fine->cell_count();
    std::vector<int> order(n);
    for (int i = 0; i < n; ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](int a, int b) { return f.precipitation_mm_yr[a] < f.precipitation_mm_yr[b]; });
    double dry = 0, wet = 0;
    const int tenth = n / 10;
    for (int i = 0; i < tenth; ++i) {
        dry += f.cloud[order[i]];
        wet += f.cloud[order[n - 1 - i]];
    }
    for (float v : f.cloud) {
        CHECK(v >= 0.0f);
        CHECK(v <= 1.0f);
    }
    CHECK(wet / tenth > dry / tenth + 0.25);
}

// Clouds where real clouds sit (sprint 4): the equatorial rain belt, the
// mid-latitude storm tracks and the low decks over cold eastern seas are
// cloudy; the subtropical deserts are clear (MODIS: 67% cloudy overall).
TEST_CASE("clouds fill the storm tracks and cold eastern seas as well as the rain belt; deserts stay clear") {
    ClimateWorld w = basin_world();
    const FineClimate f = w.downscaled();
    auto band = [&](double lo, double hi, bool sea) {
        return w.mean(f.cloud, [&](int c) {
            const double a = std::fabs(w.lat_deg(c));
            return a >= lo && a <= hi && is_land(w, c) != sea;
        });
    };
    const double equator = band(0.0, 10.0, true), subtropics = band(18.0, 30.0, true), storms = band(40.0, 60.0, true);
    MESSAGE("ocean cloud: equator " << equator << ", subtropics " << subtropics << ", storm tracks " << storms);
    CHECK(storms > 0.85 * equator);  // not only an equatorial band
    CHECK(storms > subtropics + 0.1);
    CHECK(equator > subtropics);
    const double desert = w.mean(f.cloud, [&](int c) {
        const double a = std::fabs(w.lat_deg(c));
        return is_land(w, c) && a >= 15.0 && a <= 35.0 && f.annual_precipitation_mm[c] < 400.0f;
    });
    MESSAGE("subtropical dry land " << desert);
    CHECK(desert < 0.3);
    CHECK(desert < 0.6 * storms);
    // West of the continent the sea is the cold eastern edge of the basin.
    auto sea_strip = [&](double lon_lo, double lon_hi) {
        return w.mean(f.cloud, [&](int c) {
            const double a = std::fabs(w.lat_deg(c)), lon = w.lon_deg(c);
            return !is_land(w, c) && a >= 15.0 && a <= 32.0 && lon >= lon_lo && lon <= lon_hi;
        });
    };
    const double cold_east_edge = sea_strip(-48.0, -32.0), warm_west_edge = sea_strip(32.0, 48.0);
    MESSAGE("subtropical sea off the west coast " << cold_east_edge << ", off the east coast " << warm_west_edge);
    CHECK(cold_east_edge > warm_west_edge + 0.08);
    const double all = w.mean(f.cloud, [](int) { return true; });
    MESSAGE("global cloud cover " << all);
    CHECK(all > 0.45);
    CHECK(all < 0.8);
}

TEST_CASE("the seasonal ice range is zero in the seasonal mode and sweeps the cover in the annual mode") {
    ClimateWorld w = basin_world();
    w.run(0.0, 0.5);
    {
        const FineClimate f = w.downscaled();
        CHECK(*std::max_element(f.ice_season.begin(), f.ice_season.end()) == 0.0f);
    }
    const Orbit o(w.params);
    for (int i = 0; i < 4; ++i) w.climate->step(1.0 + 3.0 * i, 3.0, w.drivers(o), true);
    const FineClimate f = w.downscaled();
    int high_lat_range = 0;
    for (int c = 0; c < w.fine->cell_count(); ++c) {
        const float r = f.ice_season[c];
        CHECK(r >= 0.0f);
        // Mean plus or minus the range stays a cover.
        CHECK(f.ice[c] - r >= -0.5f);
        CHECK(f.ice[c] + r <= 1.5f);
        if (std::fabs(w.lat_deg(c)) > 45.0 && r > 0.05f) ++high_lat_range;
    }
    CHECK(high_lat_range > 10);
}
