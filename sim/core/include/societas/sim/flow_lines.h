#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/util/vec3.h"

namespace societas {

// The lines a wind or a current follows, for the map layers (Reimagine Part
// One): each one is traced through the simulated field, interpolated between
// cells, so it curves as the flow does and ends where the flow or the water
// does. They keep an even distance from each other, whatever the grid.
struct FlowField {
    const HexGrid *grid = nullptr;
    const std::vector<float> *east = nullptr, *north = nullptr;  // m/s per cell
    const std::vector<float> *tint = nullptr;                    // a value to colour by (may be null)
    // Where set, lines stay on ground lower than `sea_m` (currents).
    const std::vector<float> *elevation = nullptr;
    double sea_m = 0.0;
};

struct FlowLines {
    std::vector<Vec3> points;
    std::vector<float> speed, tint;
    std::vector<int32_t> starts;  // the first point of each line, and one past the last
    int count() const { return static_cast<int>(starts.empty() ? 0 : starts.size() - 1); }
};

// `spacing` and `longest` in radians; slower than `min_speed` is still.
FlowLines trace_flow(const FlowField &field, double spacing, double longest, double min_speed);

}  // namespace societas
