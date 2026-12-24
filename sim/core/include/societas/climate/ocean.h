#pragma once
#include <cstdint>
#include <vector>

#include "societas/grid/grid_mapping.h"

namespace societas {

// The wind-driven ocean (circulation model 1). A steady, depth-averaged
// circulation: the wind's push, the turn the planet's spin gives moving water
// and a drag balance everywhere, so
//
//     f k x u = -grad(pressure) + wind - drag u,     div u = 0.
//
// The flow is written as a stream function (water runs along its contours), one
// value per sea cell and one per landmass. That is what makes coasts, islands,
// straits and land bridges matter: water can't cross a coast because a
// landmass holds one value all the way round, and the difference between two
// landmasses' values is exactly the water passing between them. Close the gap
// and they become one landmass, with one value, and nothing passes.
//
// What emerges without being painted: gyres that fill each basin, strong
// currents along its western side (the change of spin with latitude), currents
// right round the planet where no land stops them, and warm or cold water
// where the flow carries it. What is left out: depth (one layer), eddies,
// tides, the deep overturning circulation, salinity, and the ocean's push back
// on the wind.
struct OceanTuning {
    double drag_per_s = 4.0e-6;       // drag on the flow; with the spin it sets how wide a western current is (~200 km)
    double wind_push = 2.2e-6;        // m/s2 at a 6 m/s wind, over the moving layer
    double shelf_depth_m = 150.0;     // shallower than about this, the sea floor's drag tells
    double carry_days = 150.0;        // how long water keeps the warmth it left with
    double kelvin_per_wm2 = 0.13;     // how the sea's resting warmth follows the year's sunlight
    double heat_wm2_per_k = 6.5;      // what a kelvin of carried warmth gives the air
    double heat_limit_wm2 = 55.0;     // soft limit of the heat a current brings
    double upwelling_k = 2.2;         // chill where the wind draws the sea off a coast
    double drift_share = 0.018;       // of the wind's speed: the surface water it drags along
    double max_speed_ms = 2.2;        // soft limit of the shown speed
};

struct OceanInput {
    const std::vector<float> *elevation = nullptr;  // fine grid, metres
    double sea_level_m = 0.0;
    double radius_km = 6371.0;
    double rotation_hours = 24.0;  // sidereal
    const std::vector<float> *wind_east = nullptr;   // coarse grid, the year's mean, m/s
    const std::vector<float> *wind_north = nullptr;
    const std::vector<float> *annual_sun = nullptr;  // coarse grid, W/m2
};

struct OceanFlow {
    // Coarse grid.
    std::vector<float> stream;        // m2/s, relative to the largest landmass
    std::vector<uint8_t> wet;         // 1: a sea cell of the solution
    std::vector<int32_t> landmass;    // of a dry coarse cell (-1 for sea)
    std::vector<float> east, north;   // m/s
    std::vector<float> heat;          // W/m2 brought by the flow
    // Fine grid, following the fine coast; zero on land.
    std::vector<float> fine_east, fine_north;
    int landmasses = 0;
    int iterations = 0;               // of the solver
    double residual = 0.0;            // relative, at the end

    // Water passing between two places' landmasses (m2/s in the moving
    // layer): the stream function's difference. For tests and explanations.
    double between(int coarse_a, int coarse_b) const { return stream[coarse_a] - stream[coarse_b]; }
};

// Solves for `stream`, `landmass`, `wet` and `heat`: a pure function of its input.
void solve_ocean(const GridMapping &mapping, const OceanInput &in, OceanFlow &out, const OceanTuning &tuning = {});
// The flow itself (east, north and the fine fields) from the solved stream
// function and the land as it stands: what the view shows and tests read.
// `land_share`: each coarse cell's, 0 to 1.
void show_ocean(const GridMapping &mapping, const OceanInput &in, const std::vector<float> &land_share, OceanFlow &out,
                const OceanTuning &tuning = {});
// Combined solve + show sharing one landmass/strait read (bit-identical to solve_ocean followed by show_ocean,
// with optional half-float heat quantization in between to match saved circulation).
void solve_and_show_ocean(const GridMapping &mapping, const OceanInput &in, const std::vector<float> &land_share,
                          OceanFlow &out, bool quantize_heat = false, const OceanTuning &tuning = {});

// A sparse system on a coarse grid's cells, solved with an aggregation
// multigrid inside BiCGStab. Shared by the ocean and by the winds' way round
// high ground.
struct SparseMatrix {
    int rows = 0;
    std::vector<int32_t> offsets;  // rows + 1
    std::vector<int32_t> cols;
    std::vector<double> vals;
};
// `level`: the grid level the rows' `cells` belong to (a row with cell -1 is
// kept whole at every level: a landmass). Returns the iterations used.
int solve_sparse(const SparseMatrix &a, const std::vector<double> &b, std::vector<double> &x, int level,
                 const std::vector<int32_t> &cells, double tolerance, int max_iterations, double *residual = nullptr);

}  // namespace societas
