// Readability targets (sprint 2, author's decision: climate slightly
// exaggerated for readability). Each effect must be easy to see, but not so
// strong that it looks wrong. These pin the tuning in both directions.
#include <cmath>

#include "climate_test_util.h"
#include "doctest/doctest.h"

using namespace societas;
using namespace societas::test;

TEST_CASE("readability: a ridge's lee is clearly drier than its windward side") {
    // A continent in the westerlies with a north-south ridge near its west coast.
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
    auto zone = [](const ClimateWorld &w, double lo, double hi) {
        return [&w, lo, hi](int c) { return w.lat_deg(c) > 40 && w.lat_deg(c) < 55 && w.lon_deg(c) > lo && w.lon_deg(c) < hi; };
    };
    const double windward = ridged.mean(fr.annual_precipitation_mm, zone(ridged, -30, -21));
    const double lee = ridged.mean(fr.annual_precipitation_mm, zone(ridged, -5, 15));
    const double lee_flat = flat.mean(ff.annual_precipitation_mm, zone(flat, -5, 15));
    MESSAGE("windward " << windward << " mm, lee " << lee << " mm (ratio " << windward / lee << "), without the ridge "
                        << lee_flat << " mm");
    CHECK(windward / lee >= 3.0);   // readable at a glance
    CHECK(windward / lee <= 12.0);  // not a cartoon
    CHECK(lee <= 0.65 * lee_flat);
}

TEST_CASE("readability: the subtropical dry bands sit where Earth's deserts do") {
    ClimateWorld w;
    w.params.axial_tilt_deg = 0.0;
    w.settle();
    const FineClimate f = w.downscaled();
    auto band = [&](double lo, double hi) {
        return w.mean(f.annual_precipitation_mm, [&](int c) { return std::fabs(w.lat_deg(c)) >= lo && std::fabs(w.lat_deg(c)) < hi; });
    };
    // The driest 5-degree band between the equator and 60 degrees, both hemispheres together.
    double driest = 1e30, driest_lat = -1.0;
    for (double lat = 0.0; lat < 60.0; lat += 5.0) {
        const double p = band(lat, lat + 5.0);
        if (p < driest) {
            driest = p;
            driest_lat = lat + 2.5;
        }
    }
    const double equator = band(0.0, 5.0);
    MESSAGE("driest band centred at " << driest_lat << " degrees: " << driest << " mm/yr against " << equator
                                      << " at the equator");
    CHECK(driest_lat >= 17.5);
    CHECK(driest_lat <= 32.5);
    CHECK(driest <= 0.25 * equator);
}

TEST_CASE("readability: currents make east coasts clearly warmer than west coasts") {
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
        const double lat = std::fabs(c.coarse().latitude(i) * kRadToDeg), lon = c.coarse().longitude(i) * kRadToDeg;
        if (lat < 20 || lat > 35 || c.land_share()[i] > 0.1f) continue;
        if (lon > 42 && lon < 50) { east_coast += c.annual_ocean_temperature()[i]; ++ne; }
        if (lon > -50 && lon < -42) { west_coast += c.annual_ocean_temperature()[i]; ++nw; }
    }
    REQUIRE(ne > 0);
    REQUIRE(nw > 0);
    const double diff = east_coast / ne - west_coast / nw;
    MESSAGE("subtropical sea off the east coast is " << diff << " C warmer than off the west coast");
    CHECK(diff >= 3.0);
    CHECK(diff <= 7.0);
}
