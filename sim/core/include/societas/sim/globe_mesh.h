#pragma once
#include <cstdint>
#include <vector>

#include "societas/grid/hex_grid.h"

namespace societas {

// Render geometry for the hex-sphere (technical design 5.1): one triangle fan
// per cell. Vertices are the cell centers followed by the shared cell corners.
// Each vertex carries four floats: a center carries (cell, cell, cell, 0); a
// corner carries the three cells that meet there and 1. The shader averages
// those cells' elevations, so the surface has no cracks, and reads the cell
// id of the fan's first (center) vertex as a flat value for colours.
// Triangles start at the center and wind clockwise seen from outside (Godot's
// front-face convention). Positions are on the unit sphere in the core frame.
struct GlobeMesh {
    std::vector<float> positions;  // xyz per vertex
    std::vector<float> custom;     // 4 per vertex
    std::vector<int32_t> indices;  // 3 per triangle
    int center_count = 0;
    int corner_count = 0;
};

GlobeMesh build_globe_mesh(const HexGrid &grid);

// The smooth globe (no visible hexes): one vertex per cell center, carrying
// (cell, cell, cell, 0), and one triangle per cell corner joining the three
// cells that meet there. Colours and slopes interpolate between cell
// centers, so no cell edge shows. Same winding and frame as above; about a
// third of the triangles of the fan mesh.
GlobeMesh build_smooth_globe_mesh(const HexGrid &grid);

}  // namespace societas
