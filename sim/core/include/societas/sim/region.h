#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/sim/lake_water.h"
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

constexpr int kTileMinLevel = 3;              // 8x8 tiles per cube face (~1,250 km on Earth)
constexpr int kTileMaxLevel = 6;              // 64x64 tiles per cube face (~156 km on Earth)
constexpr int kKnownFadeRings = 4;            // inward hex rings over which known terrain meets globe relief
constexpr int kTerrainMarginRings = 3;        // hex rings of sea round the land that are streamed as terrain too
}  // namespace region

// The noise all the drawn land's detail comes from, one for each planet.
GradientNoise terrain_noise(uint64_t seed);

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

// Smooth globe surface height at `dir` (barycentric cell interpolation without detail noise).
double globe_height_m(const HexGrid &grid, const std::vector<float> &elevation, const Vec3 &dir);

// Canonical cube-sphere quadtree tiles (The Whole World Up Close): deterministic per place,
// streamed across the whole globe wherever there is land (and a margin of sea), known or not.
struct TerrainTileKey {
    int face = 0;   // 0..5 (+X, -X, +Y, -Y, +Z, -Z in core frame)
    int level = 0;  // kTileMinLevel..kTileMaxLevel
    int tx = 0;
    int ty = 0;

    bool operator==(const TerrainTileKey &o) const {
        return face == o.face && level == o.level && tx == o.tx && ty == o.ty;
    }
    uint64_t pack() const {
        return (static_cast<uint64_t>(face & 0x7) << 40) | (static_cast<uint64_t>(level & 0x1F) << 32) |
               (static_cast<uint64_t>(ty & 0xFFFF) << 16) | static_cast<uint64_t>(tx & 0xFFFF);
    }
    static TerrainTileKey unpack(uint64_t v) {
        return {static_cast<int>((v >> 40) & 0x7), static_cast<int>((v >> 32) & 0x1F),
                static_cast<int>(v & 0xFFFF), static_cast<int>((v >> 16) & 0xFFFF)};
    }
};

// Equiangular cube-sphere mapping in core frame (right-handed, +Z = north).
Vec3 cube_face_dir(int face, double u, double v);
void dir_to_cube_face(const Vec3 &dir, int &face, double &u, double &v);
void tile_uv_bounds(const TerrainTileKey &key, double &u0, double &u1, double &v0, double &v1);
Vec3 tile_center_dir(const TerrainTileKey &key);
// The point a drawn tile's vertices are stored relative to: its centre direction, each component
// rounded to float32 so the engine holds it exactly. Vertices are stored as float32(p - anchor),
// to well under a millimetre on a level-6 tile, where float32 planet space is good to 0.4 m.
Vec3 terrain_tile_anchor(const TerrainTileKey &key);
double tile_angular_radius(const TerrainTileKey &key);
// Same-level neighbor across edge (0=-u, 1=+u, 2=-v, 3=+v), handling cube-face boundaries.
TerrainTileKey tile_neighbor(const TerrainTileKey &key, int edge);

// Per-cell known-land mask (0 = strictly unknown, 64..255 = known inward ramp up to kKnownFadeRings).
std::vector<uint8_t> build_known_mask(const HexGrid &grid, const std::vector<uint8_t> &known_flags,
                                      const Vec3 &home, double known_km, double planet_radius_km);
double known_detail_fade(double known01);

// Per-cell terrain coverage (0 = left to the globe's own mesh, 255 = streamed as terrain tiles): every
// land cell and kTerrainMarginRings rings of sea round it. Knowledge never changes it: the whole planet
// can be explored up close, and only what stands on the land follows what the people know.
std::vector<uint8_t> build_terrain_mask(const HexGrid &grid, const std::vector<float> &elevation, double sea_m);

// Hierarchical tile state lookup over a coverage mask (0 = no cell covered, 1 = covered and uncovered
// cells share the tile, 2 = every cell covered).
struct KnownTileGrid {
    std::vector<uint8_t> l6;  // 6 * 64 * 64
    std::vector<uint8_t> l5;  // 6 * 32 * 32
    std::vector<uint8_t> l4;  // 6 * 16 * 16
    std::vector<uint8_t> l3;  // 6 * 8 * 8

    uint8_t tile_state(int face, int level, int tx, int ty) const;
};
KnownTileGrid build_known_tile_grid(const HexGrid &grid, const std::vector<uint8_t> &known_mask);

struct TerrainTile {
    TerrainTileKey key;
    int side = 0;
    std::vector<Vec3> dirs;       // side * side unit directions (core frame)
    std::vector<float> height_m;  // terrain height with detail (sea floor and lake beds included)
    // Where a lake or a salt pan is in reach (else empty): the height as drawn, water standing in the
    // lakes, and the distance from the waterline in km (above 0 in the water; a pan's share is packed
    // below kDryShoreKm, see lake_edge_value).
    std::vector<float> surface_m;
    std::vector<float> shore_km;
    std::vector<Vec3> normals;    // displaced surface normals at `exaggeration` (core frame)
    std::vector<int32_t> cells;   // three fine cells per vertex
    std::vector<float> weights;   // their barycentric weights
    std::vector<float> known;     // per-vertex interpolated coverage fraction [0..1]
    bool has_known = false;       // some vertex lies on covered terrain
    bool all_interior = false;
    uint64_t fingerprint() const;
};

// A read-only query into the view's meander segments. No channel data is
// persisted, and simulation callers never opt into the presentation profile.
struct ChannelSample {
    double bank_km = 1e9;
    double half_km = 0;
    double bed_m = 0;
};
using ChannelQuery = std::function<ChannelSample(const Vec3 &)>;

TerrainTile build_terrain_tile(const HexGrid &grid, const std::vector<float> &elevation,
                               const std::vector<uint8_t> &known_mask, uint64_t seed,
                               double planet_radius_km, double sea_m, double exaggeration,
                               const TerrainTileKey &key, int side, const ChannelQuery &channel = {},
                               const LakeWater *water = nullptr);

// One number a vertex carries for the shaders: km from the lake's waterline (within
// +-kDryShoreKm), or below -kDryShoreKm the share of dry salt pan.
constexpr double kDryShoreKm = 14.0;
float lake_edge_value(const LakeShore &shore);

// Raw elevation on the finest unstitched mesh without requiring a resident tile (odd side >= 3).
// In a lake it is under `sea_m`, as in the sea: nothing can stand there.
double terrain_elevation_m(const HexGrid &grid, const std::vector<float> &elevation,
                           const std::vector<uint8_t> &mask, uint64_t seed, double radius_km,
                           double sea_m, double exaggeration, const Vec3 &dir, int side,
                           const LakeWater *water = nullptr);

// Exact two-triangle height lookup matching the rendered tile mesh at cube-face coordinates (u, v).
// With float32_vertices (and a nonzero scale), the triangle's corners are first rounded as
// build_terrain_tile_arrays stores them (float32, about terrain_tile_anchor): the ground as drawn.
double sample_terrain_tile_m(const TerrainTileKey &key, int side, const std::vector<float> &height_m,
                             double u, double v, double sea_m, double scale = 0.0,
                             uint8_t stitch_mask = 0, double *elevation_m = nullptr,
                             bool float32_vertices = false);

struct SelectedTile {
    TerrainTileKey key;
    uint8_t known_state = 0;  // 1 = boundary, 2 = interior
    uint8_t stitch_mask = 0;  // bit 0=-u, 1=+u, 2=-v, 3=+v when neighbor is coarser (level - 1)
};

// Selects a 2:1-balanced quadtree cut over the covered terrain visible from the camera (`cam_pos` and `frustum_planes`
// are unit-sphere-scaled vectors in core frame, matching `build_terrain_tile` directions).
std::vector<SelectedTile> select_terrain_tiles(const KnownTileGrid &known_tiles, const Vec3 &cam_pos, double cam_dist,
                                               const std::array<std::array<double, 4>, 6> &frustum_planes,
                                               bool use_frustum, double split_factor, double disp_margin);

// Builds CCW core-frame triangle indices for a `(side x side)` grid with 2:1 edge stitching.
std::vector<int32_t> build_tile_indices(int side, uint8_t stitch_mask);

}  // namespace societas
