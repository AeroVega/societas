#pragma once
#include <cstdint>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/util/vec3.h"

namespace societas {

// Terrain brushes (technical design 3.5). Size is in kilometres, so a brush
// behaves the same at every grid level and planet size.
enum class BrushKind : int32_t { Raise = 0, Lower = 1, Smooth = 2 };

struct BrushStroke {
    BrushKind kind = BrushKind::Raise;
    Vec3 center{0.0, 0.0, 1.0};  // direction on the sphere (core frame)
    double radius_km = 300.0;
    // Raise and Lower: metres added or removed at the brush center.
    // Smooth: blend toward the smoothed surface at the center, 0 to 1.
    double strength = 250.0;
};

// Cells within radius_km of the center, with their distance in km, found by a
// breadth-first walk from the center cell.
struct BrushFootprint {
    std::vector<int> cells;
    std::vector<double> distance_km;
};
BrushFootprint brush_footprint(const HexGrid &grid, double planet_radius_km, const Vec3 &center, double radius_km);

// Applies one stroke. Returns the number of cells changed.
int apply_brush(const HexGrid &grid, double planet_radius_km, std::vector<float> &elevation, const BrushStroke &stroke);

}  // namespace societas
