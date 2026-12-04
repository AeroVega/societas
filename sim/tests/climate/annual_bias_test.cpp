// Where the annual mode departs from the seasons it averages. A diagnostic,
// skipped by default. Run with:
//   build/sim_tests -tc="annual bias diagnostic*" --no-skip
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;
using namespace societas::constants;

namespace {

struct ModeStats {
    // Per coarse cell, over a year (seasonal) or at the end (annual).
    std::vector<double> t_o, t_l, var_o, var_l, abs_o, abs_l, olr_o, olr_l, ice, snow, ins, snow_sun, rain;
};

double emissivity(const ClimateTuning &tu, double forcing, double t_c) {
    constexpr double kRefOlr = kStefanBoltzmann * 288.15 * 288.15 * 288.15 * 288.15;
    double e = tu.emissivity_ref - forcing / kRefOlr - tu.water_vapor_per_k * (t_c - 15.0);
    return std::clamp(e, 0.25, 1.0);
}

double olr(const ClimateTuning &tu, double forcing, double t_c) {
    const double tk = t_c + kZeroCelsius;
    return emissivity(tu, forcing, t_c) * kStefanBoltzmann * tk * tk * tk * tk;
}

void report(double tilt, bool ice_feedback, int level, int climate_level, int warm_years) {
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.grid_level = level;
    cfg.climate_level = climate_level;
    cfg.params.axial_tilt_deg = tilt;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    const Orbit orbit(sim.params());
    ClimateDrivers drv;
    drv.orbit = &orbit;
    drv.greenhouse = sim.greenhouse();
    drv.rotation_hours = orbit.sidereal_day_years() * kHoursPerYear;
    ClimateTuning tu;
    tu.ice_albedo_feedback = ice_feedback;
    const double forcing = drv.greenhouse.forcing_wm2;
    const double year = orbit.year_years();

    auto build = [&]() {
        Climate c(sim.grid_ptr(), climate_level, tu);
        c.update_terrain(sim.elevation(), sim.params(), orbit);
        c.spin_up(0.0, std::max(4.0, 2.0 * year), drv);
        return c;
    };

    Climate seasonal = build();
    Climate annual = seasonal;
    const HexGrid &g = seasonal.coarse();
    const int n = g.cell_count();
    ModeStats s;
    for (auto *v : {&s.t_o, &s.t_l, &s.var_o, &s.var_l, &s.abs_o, &s.abs_l, &s.olr_o, &s.olr_l, &s.ice, &s.snow, &s.ins, &s.snow_sun, &s.rain})
        v->assign(n, 0.0);
    // warm_years of seasons, printing each year's global mean; statistics over the last.
    const int steps = 360;
    const double dt = year / steps;
    const auto &lf0 = seasonal.land_share();
    double year_sum = 0.0, area_sum = 0.0, gm_min = 1e9, gm_max = -1e9;
    for (int c = 0; c < n; ++c) area_sum += g.area(c);
    std::printf("\n-- tilt %.1f ice %d: seasonal yearly global means:", tilt, ice_feedback ? 1 : 0);
    for (int i = 0; i < warm_years * steps; ++i) {
        seasonal.step(i * dt, dt, drv, false);
        double gm = 0.0;
        for (int c = 0; c < n; ++c)
            gm += g.area(c) * (lf0[c] * seasonal.land_temperature()[c] + (1.0 - lf0[c]) * seasonal.ocean_temperature()[c]);
        year_sum += gm / area_sum / steps;
        if (i >= (warm_years - 1) * steps) {
            gm_min = std::min(gm_min, gm / area_sum);
            gm_max = std::max(gm_max, gm / area_sum);
        }
        if ((i + 1) % steps == 0) {
            std::printf(" %.2f", year_sum);
            year_sum = 0.0;
        }
        if (i < (warm_years - 1) * steps) continue;
        for (int c = 0; c < n; ++c) {
            const double to = seasonal.ocean_temperature()[c], tl = seasonal.land_temperature()[c];
            const double ins = seasonal.insolation()[c];
            s.t_o[c] += to / steps;
            s.t_l[c] += tl / steps;
            s.var_o[c] += to * to / steps;
            s.var_l[c] += tl * tl / steps;
            s.abs_o[c] += ins * (1.0 - seasonal.albedo_ocean()[c]) / steps;
            s.abs_l[c] += ins * (1.0 - seasonal.albedo_land()[c]) / steps;
            s.olr_o[c] += olr(tu, forcing, to) / steps;
            s.olr_l[c] += olr(tu, forcing, tl) / steps;
            s.ice[c] += seasonal.sea_ice()[c] / steps;
            s.snow[c] += seasonal.snow()[c] / steps;
            s.ins[c] += ins / steps;
            s.rain[c] += seasonal.precipitation()[c] / steps;
            s.snow_sun[c] += ins * seasonal.snow()[c] / steps;
        }
    }
    for (int c = 0; c < n; ++c) {
        s.var_o[c] = std::max(0.0, s.var_o[c] - s.t_o[c] * s.t_o[c]);
        s.var_l[c] = std::max(0.0, s.var_l[c] - s.t_l[c] * s.t_l[c]);
    }
    std::printf("\n-- seasonal global mean over the last year: %.2f to %.2f", gm_min, gm_max);
    std::printf("\n-- annual step global means:");
    for (int i = 0; i < 12; ++i) {
        annual.step(2.0 * year + i * 3.0 * year, 3.0 * year, drv, true);
        std::printf(" %.2f", annual.global_mean_temperature());
    }
    std::printf("\n");

    // Global means, area- and land-share weighted.
    const auto &lf = seasonal.land_share();
    auto global = [&](auto f_o, auto f_l) {
        double sum = 0.0, w = 0.0;
        for (int c = 0; c < n; ++c) {
            sum += g.area(c) * ((1.0 - lf[c]) * f_o(c) + lf[c] * f_l(c));
            w += g.area(c);
        }
        return sum / w;
    };
    const auto &ins_a = annual.insolation();
    std::printf("\n== tilt %.1f, ice-albedo %s, level %d/%d ==\n", tilt, ice_feedback ? "on" : "off", level,
                climate_level);
    std::printf("global mean T: seasonal %.2f, annual %.2f (diff %+.2f)\n",
                global([&](int c) { return s.t_o[c]; }, [&](int c) { return s.t_l[c]; }),
                global([&](int c) { return (double)annual.ocean_temperature()[c]; },
                       [&](int c) { return (double)annual.land_temperature()[c]; }),
                global([&](int c) { return annual.ocean_temperature()[c] - s.t_o[c]; },
                       [&](int c) { return annual.land_temperature()[c] - s.t_l[c]; }));
    std::printf("global absorbed SW: seasonal %.2f, annual %.2f\n",
                global([&](int c) { return s.abs_o[c]; }, [&](int c) { return s.abs_l[c]; }),
                global([&](int c) { return ins_a[c] * (1.0 - annual.albedo_ocean()[c]); },
                       [&](int c) { return ins_a[c] * (1.0 - annual.albedo_land()[c]); }));
    std::printf("global OLR: seasonal %.2f, annual(model, with swing) n/a\n",
                global([&](int c) { return s.olr_o[c]; }, [&](int c) { return s.olr_l[c]; }));

    // Latitude bands of 15 degrees.
    std::printf("%6s | %6s %6s %6s %5s %5s | %6s %6s %6s %5s %5s | %6s %6s %6s %6s | %5s %5s %5s %5s\n", "lat",
                "To_s", "To_a", "dTo", "sdO", "swO", "Tl_s", "Tl_a", "dTl", "sdL", "swL", "absOs", "absOa", "absLs",
                "absLa", "ice_s", "ice_a", "snw_s", "snw_a");
    for (int b = 0; b < 12; ++b) {
        const double lo = -90.0 + 15.0 * b, hi = lo + 15.0;
        double w = 0, wo = 0, wl = 0;
        double to_s = 0, to_a = 0, sd_o = 0, sw_o = 0, tl_s = 0, tl_a = 0, sd_l = 0, sw_l = 0;
        double ao_s = 0, ao_a = 0, al_s = 0, al_a = 0, i_s = 0, i_a = 0, sn_s = 0, sn_a = 0;
        double sun_s = 0, sun_w = 0, sun_a = 0, sun_wa = 0, r_s = 0, r_a = 0;
        for (int c = 0; c < n; ++c) {
            const double lat = g.latitude(c) * 180.0 / 3.14159265358979;
            if (lat < lo || lat >= hi) continue;
            const double a = g.area(c), o = a * (1.0 - lf[c]), l = a * lf[c];
            w += a;
            wo += o;
            wl += l;
            to_s += o * s.t_o[c];
            to_a += o * annual.ocean_temperature()[c];
            sd_o += o * std::sqrt(s.var_o[c]);
            sw_o += o * annual.ocean_swing()[c] / std::sqrt(2.0);
            tl_s += l * s.t_l[c];
            tl_a += l * annual.land_temperature()[c];
            sd_l += l * std::sqrt(s.var_l[c]);
            sw_l += l * annual.land_swing()[c] / std::sqrt(2.0);
            ao_s += o * s.abs_o[c];
            ao_a += o * ins_a[c] * (1.0 - annual.albedo_ocean()[c]);
            al_s += l * s.abs_l[c];
            al_a += l * ins_a[c] * (1.0 - annual.albedo_land()[c]);
            i_s += o * s.ice[c];
            i_a += o * annual.sea_ice()[c];
            sn_s += l * s.snow[c];
            sn_a += l * annual.snow()[c];
            sun_s += l * s.snow_sun[c];
            sun_w += l * s.ins[c];
            sun_a += l * ins_a[c] * (annual.albedo_land()[c] - tu.albedo_land) / (tu.albedo_snow - tu.albedo_land);
            sun_wa += l * ins_a[c];
            r_s += l * s.rain[c];
            r_a += l * annual.precipitation()[c];
        }
        wo = std::max(wo, 1e-12);
        wl = std::max(wl, 1e-12);
        std::printf("%6.0f | %6.1f %6.1f %+6.2f %5.1f %5.1f | %6.1f %6.1f %+6.2f %5.1f %5.1f | %6.1f %6.1f %6.1f %6.1f | "
                    "%5.2f %5.2f %5.2f %5.2f | sunlit snow %5.2f %5.2f | rain %5.2f %5.2f (land %.2f)\n",
                    lo + 7.5, to_s / wo, to_a / wo, (to_a - to_s) / wo, sd_o / wo, sw_o / wo, tl_s / wl, tl_a / wl,
                    (tl_a - tl_s) / wl, sd_l / wl, sw_l / wl, ao_s / wo, ao_a / wo, al_s / wl, al_a / wl, i_s / wo,
                    i_a / wo, sn_s / wl, sn_a / wl, sun_s / std::max(sun_w, 1e-12), sun_a / std::max(sun_wa, 1e-12), r_s / wl, r_a / wl,
                    wl / w);
    }
}

}  // namespace

TEST_CASE("annual bias diagnostic" * doctest::skip(true)) {
    for (double tilt : {23.4, 60.0})
        for (bool ice : {true, false}) report(tilt, ice, 5, 4, 40);
}
