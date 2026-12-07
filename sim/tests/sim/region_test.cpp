// Close-up terrain for the discovered region (sprint 5): deterministic on
// every visit, bounded detail over the cells, and only where it was asked for.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/region.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

void planet(Simulation &sim, uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
}

}  // namespace

TEST_CASE("cell weights give a cell its own value at its centre and sum to one") {
    const auto grid = HexGrid::get(5);
    for (int c = 0; c < grid->cell_count(); c += 97) {
        int ids[3];
        double w[3];
        cell_weights(*grid, grid->center(c), ids, w);
        double own = 0.0;
        for (int k = 0; k < 3; ++k)
            if (ids[k] == c) own += w[k];
        CHECK(own == doctest::Approx(1.0).epsilon(1e-6));
        const Vec3 off = normalize(grid->center(c) + Vec3{0.003, -0.002, 0.001});
        cell_weights(*grid, off, ids, w);
        CHECK(w[0] + w[1] + w[2] == doctest::Approx(1.0));
        for (double v : w) CHECK(v >= 0.0);
    }
}

TEST_CASE("a region patch is the same on every visit, and after a load") {
    Simulation sim;
    planet(sim);
    const Vec3 centre = normalize(Vec3{0.6, 0.5, 0.3});
    const double R = sim.params().radius_km;
    const RegionPatch a = build_region_patch(sim.grid(), sim.elevation(), sim.config().seed, R, centre, 350.0, 64);
    const RegionPatch b = build_region_patch(sim.grid(), sim.elevation(), sim.config().seed, R, centre, 350.0, 64);
    CHECK(a.fingerprint() == b.fingerprint());
    const auto bytes = sim.save();
    Simulation loaded;
    std::string error;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    const RegionPatch c =
        build_region_patch(loaded.grid(), loaded.elevation(), loaded.config().seed, R, centre, 350.0, 64);
    CHECK(c.fingerprint() == a.fingerprint());
    // The detail is a function of place: the same point gets the same height
    // whichever patch asks for it.
    const Vec3 p = a.dirs[a.side * 20 + 30];
    CHECK(region_height_m(sim.grid(), sim.elevation(), sim.config().seed, R, p, 0.0) ==
          doctest::Approx(region_height_m(loaded.grid(), loaded.elevation(), loaded.config().seed, R, p, 0.0)));
}

TEST_CASE("a region patch covers the disc it was asked for, with bounded detail") {
    Simulation sim;
    planet(sim);
    const Vec3 centre = normalize(Vec3{-0.2, 0.8, 0.4});
    const double R = sim.params().radius_km, radius = 350.0;
    const RegionPatch patch = build_region_patch(sim.grid(), sim.elevation(), sim.config().seed, R, centre, radius, 48);
    REQUIRE(patch.dirs.size() == 48u * 48u);
    CHECK(patch.indices.size() == 47u * 47u * 6u);
    double max_detail = 0.0;
    for (size_t v = 0; v < patch.dirs.size(); ++v) {
        const double km = angle_between(patch.dirs[v], centre) * R;
        CHECK(km <= radius * std::sqrt(2.0) + 1.0);
        CHECK(patch.reach[v] == doctest::Approx(km / radius).epsilon(1e-3));
        double smooth = 0.0;
        for (int k = 0; k < 3; ++k) smooth += patch.weights[3 * v + k] * sim.elevation()[patch.cells[3 * v + k]];
        const double detail = patch.height_m[v] - smooth;
        max_detail = std::max(max_detail, std::fabs(detail));
        CHECK(std::fabs(detail) <= region::kDetailMaxM * 1.6 + 1.0);
        // At and beyond the edge the patch meets the globe's own surface.
        if (patch.reach[v] >= 1.0) CHECK(std::fabs(detail) < 1e-3);
    }
    CHECK(max_detail > 10.0);  // there is detail inside
}

TEST_CASE("the detail differs between planets") {
    Simulation a, b;
    planet(a, 1);
    planet(b, 2);
    const Vec3 p = normalize(Vec3{0.3, 0.3, 0.9});
    const double R = a.params().radius_km;
    const double da = region_height_m(a.grid(), a.elevation(), 1, R, p) - region_height_m(a.grid(), a.elevation(), 2, R, p);
    CHECK(std::fabs(da) > 0.01);
}

// Sprint 11 (the playtest's floating villages and rivers): what stands on the
// close-up land stands on the mesh as drawn. The detail goes finer than the
// mesh's vertices, so the detailed height at a point between them can sit far
// above (or below) the flat triangle the view draws there.
TEST_CASE("things placed on the close-up land stand on its mesh, not on detail the mesh doesn't show") {
    Simulation sim;
    planet(sim);
    const double R = sim.params().radius_km, radius = 700.0, sea = sim.params().ocean_level_m;
    const int side = 60;  // vertices about 24 km apart: as coarse, for this grid, as the game's patch is for its own
    const uint64_t seed = sim.config().seed;
    // A centre over land.
    Vec3 centre = normalize(Vec3{0.6, 0.5, 0.3});
    for (int c = 0; c < sim.grid().cell_count(); c += 37)
        if (sim.elevation()[c] > sea + 400.0) {
            centre = sim.grid().center(c);
            break;
        }
    const RegionPatch patch = build_region_patch(sim.grid(), sim.elevation(), seed, R, centre, radius, side);
    double worst_vertex = 0.0, worst_mid = 0.0, off_before = 0.0;
    int land_mids = 0;
    for (int j = 1; j + 2 < side; j += 3)
        for (int i = 1; i + 2 < side; i += 3) {
            const int a = j * side + i, b = a + 1;
            // At a vertex: the vertex's height, the sea flat.
            const double at_vertex = region_surface_m(sim.grid(), sim.elevation(), seed, R, centre, radius, side, patch.dirs[a], sea);
            worst_vertex = std::max(worst_vertex, std::fabs(at_vertex - std::max<double>(patch.height_m[a], sea)));
            // Halfway along an edge: halfway between its two vertices.
            const Vec3 mid = normalize(patch.dirs[a] + patch.dirs[b]);
            const double on_mesh = region_surface_m(sim.grid(), sim.elevation(), seed, R, centre, radius, side, mid, sea);
            const double expected = 0.5 * (std::max<double>(patch.height_m[a], sea) + std::max<double>(patch.height_m[b], sea));
            worst_mid = std::max(worst_mid, std::fabs(on_mesh - expected));
            // The old placement: the detailed height at the point itself.
            if (patch.height_m[a] > sea && patch.height_m[b] > sea) {
                const double edge = angle_between(centre, mid) * R / radius;
                off_before = std::max(off_before, std::fabs(std::max(region_height_m(sim.grid(), sim.elevation(), seed, R, mid, std::min(edge, 1.0)), sea) - on_mesh));
                ++land_mids;
            }
        }
    MESSAGE("on the mesh: vertices within " << worst_vertex << " m, edge midpoints within " << worst_mid
                                            << " m; the detailed height stood up to " << off_before << " m off it (" << land_mids << " points on land)");
    CHECK(worst_vertex < 0.01);
    CHECK(worst_mid < 2.0);
    CHECK(off_before > 20.0);  // the bug this replaces: detail finer than the mesh
    // Beyond the patch: the globe's own surface.
    const Vec3 far = normalize(centre * std::cos(radius * 2.0 / R) + normalize(cross(centre, Vec3{0, 0, 1})) * std::sin(radius * 2.0 / R));
    CHECK(region_surface_m(sim.grid(), sim.elevation(), seed, R, centre, radius, side, far, sea) ==
          doctest::Approx(std::max(region_height_m(sim.grid(), sim.elevation(), seed, R, far, 1.0), sea)));
}

TEST_CASE("many points at once: the same heights as one at a time, the detail noise built once") {
    Simulation sim;
    planet(sim);
    const double R = sim.params().radius_km, radius = 700.0, sea = sim.params().ocean_level_m;
    const uint64_t seed = sim.config().seed;
    const Vec3 centre = normalize(Vec3{0.6, 0.5, 0.3});
    std::vector<Vec3> dirs;
    std::vector<double> edges;
    for (int k = 0; k < 400; ++k) {
        const double a = 0.0005 * k, b = 0.0007 * ((k * 37) % 400);
        dirs.push_back(normalize(centre + Vec3{a - 0.1, b - 0.14, 0.05 * std::sin(0.1 * k)}));
        edges.push_back((k % 5) * 0.25);  // 0 to 1: the last no detail at all
    }
    std::vector<double> hs, ss;
    region_heights_m(sim.grid(), sim.elevation(), seed, R, dirs, edges, hs);
    region_surfaces_m(sim.grid(), sim.elevation(), seed, R, centre, radius, 60, dirs, sea, ss);
    REQUIRE(hs.size() == dirs.size());
    REQUIRE(ss.size() == dirs.size());
    using Clock = std::chrono::steady_clock;
    const auto t0 = Clock::now();
    std::vector<double> one(dirs.size()), one_s(dirs.size());
    for (size_t i = 0; i < dirs.size(); ++i) {
        one[i] = region_height_m(sim.grid(), sim.elevation(), seed, R, dirs[i], edges[i]);
        one_s[i] = region_surface_m(sim.grid(), sim.elevation(), seed, R, centre, radius, 60, dirs[i], sea);
    }
    const auto t1 = Clock::now();
    region_heights_m(sim.grid(), sim.elevation(), seed, R, dirs, edges, hs);
    region_surfaces_m(sim.grid(), sim.elevation(), seed, R, centre, radius, 60, dirs, sea, ss);
    const auto t2 = Clock::now();
    MESSAGE("400 points, heights and surfaces: one at a time "
            << std::chrono::duration<double, std::milli>(t1 - t0).count() << " ms, at once "
            << std::chrono::duration<double, std::milli>(t2 - t1).count() << " ms");
    for (size_t i = 0; i < dirs.size(); ++i) {
        CHECK(hs[i] == one[i]);
        CHECK(ss[i] == one_s[i]);
    }
}

// The same on the default world, with the patch the game builds for its known
// land: how far the villages stood off the drawn ground before.
TEST_CASE("sprint 11: villages off the drawn ground on the default world (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    while (sim.time_years() - t0 < 500.0) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
    }
    const double R = sim.params().radius_km, sea = sim.params().ocean_level_m;
    // RegionView.build: the patch reaches the known land in steps of 100 km, with more vertices as it grows.
    const double want = std::max(350.0, std::ceil(sim.species().region_km / 100.0) * 100.0);
    const int side = std::clamp(static_cast<int>(220.0 * std::sqrt(want / 350.0)), 220, 400);
    const Vec3 centre = sim.species().origin;
    double worst = 0.0, sum = 0.0;
    int n = 0, over_100 = 0;
    for (const Group &g : sim.society().groups) {
        const Vec3 d = sim.grid().center(g.cell);
        const double edge = std::min(1.0, angle_between(centre, d) * R / want);
        const double before = std::max(region_height_m(sim.grid(), sim.elevation(), sim.config().seed, R, d, edge), sea);
        const double drawn = region_surface_m(sim.grid(), sim.elevation(), sim.config().seed, R, centre, want, side, d, sea);
        worst = std::max(worst, std::fabs(before - drawn));
        sum += std::fabs(before - drawn);
        over_100 += std::fabs(before - drawn) > 100.0 ? 1 : 0;
        ++n;
    }
    std::printf("patch %.0f km, %d vertices across (%.1f km apart): %d villages; before the fix they stood on average %.0f m and at most %.0f m "
                "off the drawn ground (%d over 100 m); at 12x relief that is up to %.1f km on screen\n",
                want, side, 2.0 * want / (side - 1), n, sum / std::max(1, n), worst, over_100, worst * 12.0 / 1000.0);
}
