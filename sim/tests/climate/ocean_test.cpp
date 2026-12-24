// The wind-driven ocean and the winds the ground shapes (climate/ocean.h):
// what a strait, a land bridge, a range and the spin do to them.
#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "climate_test_util.h"
#include "doctest/doctest.h"
#include "societas/climate/ocean.h"
#include "societas/util/parallel.h"

using namespace societas;
using societas::test::ClimateWorld;

namespace {

// All land, with a sea between these longitudes and latitudes.
void basin(ClimateWorld &w, double west, double east, double south, double north) {
    for (int c = 0; c < w.fine->cell_count(); ++c) {
        const double la = w.lat_deg(c), lo = w.lon_deg(c);
        const bool sea = lo > west && lo < east && la > south && la < north;
        w.elevation[c] = sea ? -4000.0f : 300.0f;
    }
}

void flow(ClimateWorld &w) {
    const Orbit o(w.params);
    w.climate->update_terrain(w.elevation, w.params, o);
}

int coarse_at(const ClimateWorld &w, double lat, double lon) {
    const double a = lat * kDegToRad, b = lon * kDegToRad;
    return w.climate->coarse().cell_at({std::cos(a) * std::cos(b), std::cos(a) * std::sin(b), std::sin(a)});
}

// Mean northward flow over a patch of the coarse sea.
double northward(const ClimateWorld &w, double lat0, double lat1, double lon0, double lon1) {
    const HexGrid &g = w.climate->coarse();
    double s = 0.0, a = 0.0;
    for (int c = 0; c < g.cell_count(); ++c) {
        const double la = g.latitude(c) * kRadToDeg, lo = g.longitude(c) * kRadToDeg;
        if (la < lat0 || la > lat1 || lo < lon0 || lo > lon1 || !w.climate->ocean_flow().wet[c]) continue;
        s += g.area(c) * w.climate->current_north()[c];
        a += g.area(c);
    }
    return a > 0.0 ? s / a : 0.0;
}

}  // namespace

TEST_CASE("ocean: each hemisphere's gyre runs poleward along its basin's western side, narrow and strong") {
    ClimateWorld w(6, 5);
    basin(w, -40.0, 40.0, -48.0, 48.0);
    flow(w);
    REQUIRE(w.climate->ocean_flow().residual < 1e-3);
    const double nw = northward(w, 20.0, 34.0, -39.0, -33.0), ne = northward(w, 20.0, 34.0, 10.0, 34.0);
    const double sw = northward(w, -34.0, -20.0, -39.0, -33.0), se = northward(w, -34.0, -20.0, 10.0, 34.0);
    CHECK(nw > 0.15);
    CHECK(ne < 0.0);
    CHECK(sw < -0.15);
    CHECK(se > 0.0);
    CHECK(nw > 4.0 * -ne);
    // It carries warmth: the poleward side is warmed, and the eastern side cooled.
    const auto &heat = w.climate->current_heat();
    CHECK(heat[coarse_at(w, 34.0, -36.0)] > heat[coarse_at(w, 28.0, 34.0)] + 8.0f);
    double sum = 0.0;
    const HexGrid &g = w.climate->coarse();
    for (int c = 0; c < g.cell_count(); ++c) sum += g.area(c) * heat[c];
    CHECK(std::fabs(sum) < 0.02);  // moving heat makes none
}

TEST_CASE("ocean: opening and closing a strait starts and stops the flow through it") {
    // A wall from pole to pole, but for a sea road round the far south.
    ClimateWorld w(6, 5);
    auto wall = [&](bool open) {
        for (int c = 0; c < w.fine->cell_count(); ++c) {
            const double la = w.lat_deg(c), lo = w.lon_deg(c);
            const bool land = std::fabs(lo) < 14.0 && !(open && la > -62.0 && la < -50.0);
            const bool cap = la < -70.0;
            w.elevation[c] = land || cap ? 400.0f : -4000.0f;
        }
        flow(w);
    };
    wall(true);
    const int wall_cell = coarse_at(w, 0.0, 0.0), cap_cell = coarse_at(w, -88.0, 0.0);
    CHECK(w.climate->ocean_flow().landmasses == 2);
    const double open = std::fabs(w.climate->ocean_flow().between(wall_cell, cap_cell));
    wall(false);
    CHECK(w.climate->ocean_flow().landmasses == 1);
    const double closed = std::fabs(w.climate->ocean_flow().between(wall_cell, cap_cell));
    CHECK(open > 1.0e4);
    CHECK(closed == doctest::Approx(0.0).epsilon(1e-9));
}

TEST_CASE("ocean: no water crosses a coast on the fine grid, whatever the coast's shape") {
    ClimateWorld w(6, 4);
    // A ragged world: a continent, islands and a bay.
    for (int c = 0; c < w.fine->cell_count(); ++c) {
        const Vec3 &p = w.fine->center(c);
        const double h = 0.4 * std::sin(5.0 * p.x + 2.0) * std::cos(4.0 * p.y) + 0.3 * std::sin(9.0 * p.z + 3.0 * p.x);
        w.elevation[c] = h > 0.12 ? 400.0f : -3500.0f;
    }
    flow(w);
    const auto &f = w.climate->ocean_flow();
    double across = 0.0, along = 0.0;
    for (int c = 0; c < w.fine->cell_count(); ++c) {
        if (w.elevation[c] > 0.0f) {
            CHECK(f.fine_east[c] == 0.0f);
            continue;
        }
        double nx = 0.0, ny = 0.0;
        for (int e = w.fine->neighbor_begin(c); e < w.fine->neighbor_end(c); ++e)
            if (w.elevation[w.fine->neighbor(e)] > 0.0f) {
                nx += w.fine->neighbor_dir_east(e);
                ny += w.fine->neighbor_dir_north(e);
            }
        const double l = std::hypot(nx, ny);
        if (l < 0.5) continue;
        across += std::fabs(f.fine_east[c] * nx + f.fine_north[c] * ny) / l;
        along += std::fabs(f.fine_east[c] * ny - f.fine_north[c] * nx) / l;
    }
    CHECK(across < 0.45 * along);  // a cell's flow is read over the ring round it, half of it water
}

TEST_CASE("ocean: a slowly turning planet's gyres lose their strong western side") {
    auto asymmetry = [](double day) {
        ClimateWorld w(6, 5);
        w.params.day_length_hours = day;
        basin(w, -40.0, 40.0, 2.0, 60.0);
        flow(w);
        const HexGrid &g = w.climate->coarse();
        double west = 0.0, east = 0.0;
        for (int c = 0; c < g.cell_count(); ++c) {
            if (!w.climate->ocean_flow().wet[c]) continue;
            const double lo = g.longitude(c) * kRadToDeg;
            double &side = lo < 0.0 ? west : east;
            side = std::max(side, static_cast<double>(std::hypot(w.climate->current_east()[c], w.climate->current_north()[c])));
        }
        return west / east;
    };
    CHECK(asymmetry(24.0) > 1.2);
    CHECK(asymmetry(480.0) < 1.05);
}

TEST_CASE("ocean: the solution does not depend on the number of threads") {
    const int before = parallel_threads();
    ClimateWorld a(6, 4), b(6, 4);
    basin(a, -60.0, 70.0, -55.0, 65.0);
    b.elevation = a.elevation;
    set_parallel_threads(1);
    flow(a);
    set_parallel_threads(7);
    flow(b);
    set_parallel_threads(before);
    CHECK(a.climate->ocean_flow().stream == b.climate->ocean_flow().stream);
    CHECK(a.climate->ocean_flow().fine_east == b.climate->ocean_flow().fine_east);
    CHECK(a.climate->current_heat() == b.climate->current_heat());
}

TEST_CASE("winds: a high range turns the wind round its ends, and low ground leaves it alone") {
    ClimateWorld w(6, 5);
    for (int c = 0; c < w.fine->cell_count(); ++c) w.elevation[c] = -3000.0f;
    flow(w);
    const std::vector<float> &v0 = w.climate->annual_wind_north();
    double zonal = 0.0;
    double ue, un;
    for (int c = 0; c < w.fine->cell_count(); ++c) {
        w.climate->year_wind_at(c, ue, un);
        zonal = std::max(zonal, std::fabs(un - w.climate->mapping().interpolate_at(v0.data(), c)));
    }
    CHECK(zonal < 1e-4);  // an ocean world's winds stay in their bands
    // A north-south range in the westerlies.
    for (int c = 0; c < w.fine->cell_count(); ++c)
        if (std::fabs(w.lat_deg(c) - 45.0) < 12.0 && std::fabs(w.lon_deg(c)) < 5.0) w.elevation[c] = 4500.0f;
    flow(w);
    auto turn = [&](double lat, double lon) {
        const double a = lat * kDegToRad, b = lon * kDegToRad;
        const int c = w.fine->cell_at({std::cos(a) * std::cos(b), std::cos(a) * std::sin(b), std::sin(a)});
        w.climate->year_wind_at(c, ue, un);
        return un - w.climate->mapping().interpolate_at(v0.data(), c);
    };
    CHECK(turn(54.0, -10.0) > 0.25);   // upwind of its northern half, the wind bears north round the end
    CHECK(turn(36.0, -10.0) < -0.25);  // and south round the southern one
}

TEST_CASE("ocean: solve_and_show_ocean matches separate solve_ocean and show_ocean") {
    ClimateWorld w(6, 4);
    basin(w, -50.0, 55.0, -45.0, 50.0);
    flow(w);
    const HexGrid &coarse = w.climate->coarse();
    const GridMapping &mapping = w.climate->mapping();
    std::vector<float> land_frac(static_cast<size_t>(coarse.cell_count()), 0.0f);
    for (int c = 0; c < coarse.cell_count(); ++c) {
        const int b = mapping.child_begin(c), e = mapping.child_end(c);
        int land = 0;
        for (int i = b; i < e; ++i)
            if (w.elevation[mapping.child(i)] > w.params.ocean_level_m) ++land;
        if (e > b) land_frac[c] = static_cast<float>(land) / static_cast<float>(e - b);
    }
    const auto &wu = w.climate->climatological_wind_east();
    const auto &wv = w.climate->climatological_wind_north();
    std::vector<float> sun(static_cast<size_t>(coarse.cell_count()), 300.0f);
    for (int c = 0; c < coarse.cell_count(); ++c) sun[c] = static_cast<float>(340.0 * std::cos(coarse.latitude(c)));
    OceanInput in;
    in.elevation = &w.elevation;
    in.sea_level_m = w.params.ocean_level_m;
    in.radius_km = w.params.radius_km;
    in.rotation_hours = w.params.day_length_hours;
    in.wind_east = &wu;
    in.wind_north = &wv;
    in.annual_sun = &sun;
    OceanFlow combined;
    solve_and_show_ocean(mapping, in, land_frac, combined, false);
    OceanFlow split;
    solve_ocean(mapping, in, split);
    show_ocean(mapping, in, land_frac, split);
    CHECK(combined.landmasses == split.landmasses);
    CHECK(combined.stream == split.stream);
    CHECK(combined.fine_east == split.fine_east);
    CHECK(combined.fine_north == split.fine_north);
    CHECK(combined.heat == split.heat);
}

// Writes the coarse and fine fields for a picture: SOCIETAS_DUMP=<file>, a real world by its seed.
#include "societas/sim/simulation.h"
TEST_CASE("ocean: dump a world's circulation for a picture" * doctest::skip()) {
    const char *path = std::getenv("SOCIETAS_DUMP");
    REQUIRE(path);
    WorldConfig cfg;
    if (const char *v = std::getenv("SOCIETAS_SEED")) cfg.seed = std::strtoull(v, nullptr, 10);
    if (const char *v = std::getenv("SOCIETAS_SEA")) cfg.params.ocean_level_m = std::atof(v);
    if (const char *v = std::getenv("SOCIETAS_DAY")) cfg.params.day_length_hours = std::atof(v);
    Simulation sim;
    std::string err;
    REQUIRE(sim.create(cfg, err));
    sim.settle();
    const Climate &cl = sim.climate();
    std::FILE *f = std::fopen(path, "wb");
    REQUIRE(f);
    const HexGrid &g = cl.coarse(), &fg = cl.fine();
    const int32_t n = g.cell_count(), nf = fg.cell_count();
    std::fwrite(&n, 4, 1, f);
    std::fwrite(&nf, 4, 1, f);
    auto put = [&](const std::vector<float> &v) { std::fwrite(v.data(), 4, v.size(), f); };
    std::vector<float> xyz(3 * static_cast<size_t>(nf));
    for (int c = 0; c < nf; ++c) {
        xyz[3 * c] = static_cast<float>(fg.center(c).x);
        xyz[3 * c + 1] = static_cast<float>(fg.center(c).y);
        xyz[3 * c + 2] = static_cast<float>(fg.center(c).z);
    }
    put(xyz);
    FineClimate fine;
    cl.downscale(sim.elevation(), sim.params().ocean_level_m, fine, 4);
    for (const std::vector<float> *v : {&sim.elevation(), static_cast<const std::vector<float> *>(&fine.current_east), static_cast<const std::vector<float> *>(&fine.current_north), static_cast<const std::vector<float> *>(&fine.current_heat), static_cast<const std::vector<float> *>(&fine.wind_east),
                          static_cast<const std::vector<float> *>(&fine.wind_north), static_cast<const std::vector<float> *>(&fine.annual_temperature_c), static_cast<const std::vector<float> *>(&fine.annual_precipitation_mm), static_cast<const std::vector<float> *>(&fine.ice)})
        put(*v);
    std::fclose(f);
    double old_ms = 0.0, new_ms = 0.0;
    Climate &c2 = const_cast<Climate &>(cl);
    const Orbit o(sim.params());
    for (int i = 0; i < 5; ++i)
        for (int m = 0; m < 2; ++m) {
            c2.set_circulation(m);
            const auto t = std::chrono::steady_clock::now();
            c2.update_terrain(sim.elevation(), sim.params(), o);
            (m ? new_ms : old_ms) += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count() / 5;
        }
    MESSAGE("mean T ", cl.global_annual_mean_temperature(), " update ms: bands ", old_ms, " flowing ", new_ms, " iterations ",
            cl.ocean_flow().iterations, " residual ", cl.ocean_flow().residual, " landmasses ", cl.ocean_flow().landmasses);
    double hmin = 0, hmax = 0;
    for (float h : cl.ocean_flow().heat) { hmin = std::min<double>(hmin, h); hmax = std::max<double>(hmax, h); }
    double vmax = 0;
    for (int c = 0; c < nf; ++c) vmax = std::max<double>(vmax, std::hypot(fine.current_east[c], fine.current_north[c]));
    MESSAGE("heat ", hmin, " to ", hmax, " W/m2, fastest ", vmax, " m/s");
}
