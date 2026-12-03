// Prints zonal climate summaries used to tune ClimateTuning. Always passes;
// run with: build/sim_tests -tc="climate calibration*" -s
#include <cstdio>

#include "climate_test_util.h"
#include "doctest/doctest.h"

using namespace societas;
using namespace societas::test;

namespace {
void report(const char *label, ClimateWorld &w) {
    const FineClimate f = w.downscaled();
    std::printf("== %s: global mean %.1f C, ocean %.0f%%, liquid ocean %.0f%%\n", label,
                w.climate->global_mean_temperature(), 100 * w.climate->ocean_area_share(),
                100 * w.climate->liquid_ocean_share());
    double land_h = 0, land_a = 0;
    for (int c = 0; c < w.fine->cell_count(); ++c)
        if (w.elevation[c] > 0) { land_h += w.elevation[c] * w.fine->area(c); land_a += w.fine->area(c); }
    std::printf("   mean land elevation %.0f m\n", land_h / land_a);
    std::printf("   lat   Tann(all) Tann(sea) Tann(land) P(mm/yr) ice\n");
    for (int band = -85; band <= 85; band += 10) {
        auto in_band = [&](int c) { return std::fabs(w.lat_deg(c) - band) < 5.0; };
        auto sea = [&](int c) { return in_band(c) && w.elevation[c] <= w.params.ocean_level_m; };
        auto land = [&](int c) { return in_band(c) && w.elevation[c] > w.params.ocean_level_m; };
        std::printf("  %4d  %8.1f %9.1f %9.1f %9.0f %5.2f\n", band, w.mean(f.annual_temperature_c, in_band),
                    w.mean(f.annual_temperature_c, sea), w.mean(f.annual_temperature_c, land),
                    w.mean(f.annual_precipitation_mm, in_band), w.mean(f.ice, in_band));
    }
}
}  // namespace

TEST_CASE("climate calibration report" * doctest::skip(true)) {
    {
        ClimateWorld w(6, 5);
        generate_seeded(*w.fine, 1, w.elevation);
        w.atmosphere.partial_bar = {0.78, 280e-6, 0.21};  // pre-industrial Earth
        w.settle(0.0, 6.0);
        report("reference Earth atmosphere, seed 1", w);
    }
    {
        ClimateWorld w(6, 5);
        generate_seeded(*w.fine, 1, w.elevation);
        w.settle(0.0, 6.0);
        report("default starting atmosphere, seed 1", w);
    }
}
