#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>

#include "societas/sim/flow_lines.h"
#include "societas/sim/region.h"
#include "societas/sim/simulation.h"

using namespace societas;

TEST_CASE("flow lines: the drawn currents curve with the water and stay off the land") {
    WorldConfig config;
    config.seed = 5;
    config.grid_level = 6;
    config.climate_level = 5;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(config, error));
    const HexGrid &grid = sim.grid();
    FineClimate climate;
    sim.climate().downscale(sim.elevation(), sim.params().ocean_level_m, climate);
    FlowField f;
    f.grid = &grid;
    f.east = &climate.current_east;
    f.north = &climate.current_north;
    f.tint = &climate.current_heat;
    f.elevation = &sim.elevation();
    f.sea_m = sim.params().ocean_level_m;
    const FlowLines lines = trace_flow(f, 0.05, 1.2, 0.01);
    CHECK(lines.count() > 100);
    REQUIRE(static_cast<size_t>(lines.starts.back()) == lines.points.size());
    double sharpest = 0.0, sum = 0.0;
    int bends = 0, ashore = 0;
    for (int l = 0; l < lines.count(); ++l) {
        for (int i = lines.starts[l]; i < lines.starts[l + 1]; ++i) {
            int ids[3];
            double w[3], ground = 0.0;
            cell_weights(grid, lines.points[i], ids, w);
            for (int k = 0; k < 3; ++k) ground += w[k] * sim.elevation()[ids[k]];
            ashore += ground >= f.sea_m;
            if (i > lines.starts[l] && i + 1 < lines.starts[l + 1]) {
                const Vec3 a = normalize(lines.points[i] - lines.points[i - 1]), b = normalize(lines.points[i + 1] - lines.points[i]);
                const double turn = std::acos(std::clamp(dot(a, b), -1.0, 1.0)) * kRadToDeg;
                sharpest = std::max(sharpest, turn);
                sum += turn;
                ++bends;
            }
        }
    }
    CHECK(ashore == 0);
    CHECK(sum / std::max(1, bends) < 9.0);  // a smooth curve, not a chain of hexagon corners
    MESSAGE("lines " << lines.count() << ", points " << lines.points.size() << ", mean bend " << sum / std::max(1, bends)
                     << " deg, sharpest " << sharpest);
    // The same flow draws the same lines.
    const FlowLines again = trace_flow(f, 0.05, 1.2, 0.01);
    CHECK(again.starts == lines.starts);
}
