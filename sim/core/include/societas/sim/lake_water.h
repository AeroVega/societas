#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/hydrology/drainage.h"
#include "societas/sim/coast.h"
#include "societas/util/noise.h"
#include "societas/util/vec3.h"

namespace societas {

// Lakes and inland seas as they stand on the drawn land.
//
// The simulation says which cells hold water (Drainage::lake) and which are
// dry land people can live on. It gives each hollow's spill level, the highest
// it could fill to, and many shore cells that the simulation keeps dry lie
// below that. Water drawn at the spill level floods them, and the towns on
// them. This layer gives each lake one level that its own shores can hold, and
// a shoreline between the wet cells and the dry ones that never crosses the
// middle of either. The terrain builder shapes the drawn ground to it, so the
// water lies flat and every dry cell has dry ground. It is presentation: it
// reads the drainage and changes none of it.
struct LakeWater {
    enum Kind : uint8_t { kDry = 0, kWater = 1, kPan = 2 };

    std::vector<uint8_t> kind;    // per cell
    std::vector<float> level_m;   // per water cell: its lake's drawn level; else 0
    std::vector<float> pan_km2;   // per pan cell: the area of the connected pan
    // Per pan cell, how much of it is salt: whole on the floor of its hollow, where the last water
    // dries, and scattered patches on the ground above.
    std::vector<float> salt;
    std::vector<uint8_t> bed;     // per cell: 1 on a mirror basin's floor (empty where there is none)
    double cell_km = 28.0;        // between two cells' centres
    double radius_km = 6371.0;
    uint64_t key = 0;             // the drainage's fingerprint; 0 when there is none

    bool empty() const { return kind.empty(); }
};

namespace lakes {
constexpr double kNoShoreKm = -1000.0;   // no lake in reach
constexpr double kDryShoreM = 0.6;       // the ground at the waterline stands this far above it
constexpr double kBankKm = 11.0;         // over which the shore flat meets the land's own relief
constexpr double kIslandShare = 0.80;    // islands stand only this far into a lake
}  // namespace lakes

struct LakeShore {
    double shore_km = lakes::kNoShoreKm;  // distance from the waterline: above 0 in the water
    double level_m = 0.0;
    double pan = 0.0;                     // share of dry salt pan (the pan's edge is at 0.5)
    double island = 0.0;                  // 1 where the ground here belongs to the lake's own bed
};

// `beds`: dry cells that are a pan whether or not the drainage of today makes one there (a mirror basin's floor).
LakeWater build_lake_water(const HexGrid &grid, const std::vector<float> &elevation, const Drainage &drainage,
                           double radius_km, const std::vector<int32_t> &beds = {});

// The level that fits a lake best: as much of its bed as possible under it and
// of its dry banks above it. Never above the level it spills at.
double drawn_lake_level(const HexGrid &grid, const std::vector<float> &elevation, const Drainage &drainage,
                        const WaterBody &body);

// The water at a direction, given its cells (shore_cells) and the planet's detail noise. Cheap where there is no lake.
LakeShore lake_shore(const LakeWater &water, const GradientNoise &noise, const Vec3 &dir, const CellBlend &at);

// How high the land stands `off_km` from a lake at `level_m` that would itself lie lower, at `ground`: at the
// water's height by its shore, and down to its own by degrees.
double lake_rim_m(double level_m, double off_km, double ground);

// The ground shaped to the water: a bed under it, a low shore beside it, and
// the land's own height `ground` beyond. `smooth` is the ground without its
// detail, which a salt pan is as flat as. A river `bank_km` away (below 0 in its
// channel) keeps its way down to the water through the shore.
double lake_ground(const LakeShore &shore, double ground, double smooth, double bank_km = 1e9);

// Whether a direction's own cell is a lake's (`water` may be null).
bool in_lake(const LakeWater *water, const HexGrid &grid, const Vec3 &dir);
inline bool lake_cell(const LakeWater *water, int cell) {
    return water && !water->empty() && water->kind[static_cast<size_t>(cell)] == LakeWater::kWater;
}

}  // namespace societas
