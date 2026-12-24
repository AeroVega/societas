#pragma once
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/util/noise.h"
#include "societas/util/vec3.h"

namespace societas {

// The sea's edge as it is drawn. The simulation says which cells are sea; they are 28 km across, so
// joined up they make a coast of straight lines. This bends that line into bays, headlands and islets,
// and says what kind of shore lies at each place: a beach in the bays and on low land, cliffs where high
// ground comes down to the sea. It is presentation: every cell keeps its kind at its own middle.
namespace coasts {
constexpr double kFarKm = 1000.0;     // no shore in reach
constexpr double kInland = 0.43;       // of the way between two cells: from here on the land has its own height
constexpr double kWarp = 0.27;         // the most the line between two cells is pushed aside, of the way between them
}  // namespace coasts

struct CoastShore {
    double shore_km = -coasts::kFarKm;  // from the waterline: above 0 in the sea
    double land_m = 0.0;                // the height the dry cells here have (metres above the sea)
    double depth_m = 0.0;               // the depth the sea cells here have
    double headland = 0.0;              // -1 deep in a bay to 1 at the tip of a headland
    double inland_km = 12.0;            // from the waterline to where the land has its own height
    bool mixed = false;                 // both land and sea are in reach
};

// The distance between two cells' centres, km.
double cell_spacing_km(const HexGrid &grid, double radius_km);

// A place in the space the shores' broad noise is read in: about 45 km a step on a planet of the usual 28 km
// cells, and larger with them, so that bays keep their shape and their slopes on a coarser one.
Vec3 shore_noise_at(const Vec3 &dir, double radius_km, double cell_km);

// The cells a shore is read from at `dir`: cell_weights at a place pushed aside by broad noise, so that a
// shoreline does not follow the cells' own straight edges.
void shore_weights(const HexGrid &grid, const GradientNoise &noise, double radius_km, const Vec3 &dir,
                   int cells[3], double weights[3]);
void shore_weights(const HexGrid &grid, const GradientNoise &noise, double radius_km, double cell_km, const Vec3 &dir,
                   int cells[3], double weights[3]);

// `cells` and `weights` from shore_weights.
CoastShore coast_shore(const std::vector<float> &elevation, double sea_m, const GradientNoise &noise,
                       double radius_km, double cell_km, const Vec3 &dir, const int cells[3], const double weights[3]);

// How high a cliff stands at this shore, metres; 0 on a beach.
double cliff_height_m(const CoastShore &shore, const GradientNoise &noise, double radius_km, const Vec3 &dir);

// The ground's height above the sea near a shore, below 0 under it. `inland_m` is the land's own height
// there, `bank_km` the distance to the nearest river's bank (below 0 in the channel).
double coast_profile_m(const CoastShore &shore, double cliff_m, double inland_m, double bank_km,
                       const GradientNoise &noise, double radius_km, const Vec3 &dir);

}  // namespace societas
