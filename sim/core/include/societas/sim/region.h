#pragma once
#include <cstdint>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/util/vec3.h"

namespace societas {

// Close-up terrain for a region the species has discovered (sprint 5). The
// globe's cells are about 28 km wide on an Earth-sized planet: from a camera
// close to the ground they read as flat facets. A region patch is a finer
// mesh over one disc of land: its height is the cells' smooth interpolation
// plus seeded detail noise that depends only on the position and the planet's
// seed, so the same place looks the same on every visit and after a load.
// Only discovered regions get a patch; the rest of the planet stays at globe
// detail. The detail is presentation: the simulation still runs on the cells.

namespace region {
constexpr double kDetailWavelengthKm = 45.0;  // the largest bumps; six octaves go down to about 1.4 km
constexpr double kDetailBaseM = 60.0;         // relief on flat land
constexpr double kDetailReliefShare = 0.4;    // plus this share of the cells' local relief
constexpr double kDetailMaxM = 1200.0;
constexpr double kEdgeFadeStart = 0.8;        // the detail fades out toward the patch's edge, meeting the globe
}  // namespace region

// The three fine cells around a direction and their barycentric weights over
// the smooth globe's triangle (cell centres joined), the same interpolation
// the globe shows. Falls back to the nearest cell alone on an edge.
void cell_weights(const HexGrid &grid, const Vec3 &dir, int cells[3], double weights[3]);

// The close-up terrain height at a direction: the cells' interpolated
// elevation plus the seeded detail, faded to none at `edge` = 1.
double region_height_m(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed, double planet_radius_km,
                       const Vec3 &dir, double edge = 0.0);

struct RegionPatch {
    int side = 0;                 // vertices per side of the square grid
    std::vector<Vec3> dirs;       // unit directions (core frame)
    std::vector<float> height_m;  // terrain height with detail (sea floor too)
    std::vector<int32_t> cells;   // three fine cells per vertex
    std::vector<float> weights;   // and their weights
    std::vector<float> reach;     // distance from the centre over the patch radius
    std::vector<int32_t> indices; // triangles
    uint64_t fingerprint() const;
};

// A square grid `side` vertices across, centred on `center` and reaching
// `radius_km` (azimuthal equidistant), covering the disc of that radius.
RegionPatch build_region_patch(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed,
                               double planet_radius_km, const Vec3 &center, double radius_km, int side);

// Sprint 11 (the playtest's floating villages and rivers): the height the
// patch built with this centre, reach and side shows at a direction: its
// vertices' heights (the sea flat at `sea_m`), interpolated over the mesh's
// own triangles. Things standing on the drawn ground must use this, not
// region_height_m: the detail goes down to about 1.4 km, finer than the mesh's
// vertices (3 to 8 km apart), so a point between them would stand on a bump
// the mesh doesn't show. Outside the patch: the globe's height (no detail).
double region_surface_m(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed, double planet_radius_km,
                        const Vec3 &center, double radius_km, int side, const Vec3 &dir, double sea_m);

// The same for many directions at once, the detail noise built once (it is
// a seeded shuffle: building it per point cost more than the heights).
// `edges` holds each point's edge (as region_height_m's); missing ones are 0.
void region_heights_m(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed, double planet_radius_km,
                      const std::vector<Vec3> &dirs, const std::vector<double> &edges, std::vector<double> &out);
void region_surfaces_m(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed, double planet_radius_km,
                       const Vec3 &center, double radius_km, int side, const std::vector<Vec3> &dirs, double sea_m,
                       std::vector<double> &out);

// O(1)-per-point surface lookup using the already-built `side x side`
// `RegionPatch::height_m` grid (bit-for-bit identical to region_surfaces_m).
// Points outside the patch fall back to the smooth globe height (edge = 1).
void region_surfaces_from_heights(const HexGrid &grid, const std::vector<float> &elevation, double planet_radius_km,
                                  const Vec3 &center, double radius_km, int side,
                                  const std::vector<float> &patch_heights_m, const std::vector<Vec3> &dirs,
                                  double sea_m, std::vector<double> &out);

}  // namespace societas
