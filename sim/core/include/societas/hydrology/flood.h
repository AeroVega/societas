#pragma once
#include <cstdint>
#include <vector>

#include "societas/grid/hex_grid.h"

namespace societas {

// Priority flood from the sea inward: every land cell is given the level water stands at on it (its own
// height, or the rim of the hollow it lies in) and the cell it drains to. A hollow drains over its lowest
// rim, on a slight slope. Used by the drainage and by the erosion that shapes generated land.
struct FloodRoute {
    std::vector<float> filled;     // the water surface
    std::vector<int32_t> receiver; // the neighbour it was reached from; -1 for the sea, and land no sea reaches
    std::vector<int32_t> order;    // land cells reached, every cell after the one it drains to
};
void flood_route(const HexGrid &grid, const std::vector<float> &elevation, const std::vector<uint8_t> &land,
                 double sea_m, FloodRoute &out);

// Which of its lower neighbours takes each cell's water, in place of the one the flood came from. The ground
// below a cell's size is not even: each cell draws its neighbours' water a little more or a little less,
// as the drop to it looks up to e^pull times as high or as low. Water standing in a hollow keeps the way out
// the flood found. Always downhill on the filled surface, so `route.order` still holds.
void wander(const HexGrid &grid, const std::vector<float> &elevation, FloodRoute &route, uint64_t seed, double pull);

}  // namespace societas
