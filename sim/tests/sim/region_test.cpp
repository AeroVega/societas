// Close-up terrain for the discovered region (sprint 5): deterministic on
// every visit, bounded detail over the cells, and only where it was asked for.
#include <cmath>
#include <string>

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
