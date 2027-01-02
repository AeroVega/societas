#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/sim/coast.h"
#include "societas/sim/lake_water.h"
#include "societas/util/vec3.h"

namespace societas {

class FineRelief;  // sim/fine_relief.h: the shaped ground below a cell's size (null: none)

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
                       const Vec3 &dir, double edge = 0.0, const FineRelief *fine = nullptr);

// Smooth globe surface height at `dir` (barycentric cell interpolation without detail noise).
double globe_height_m(const HexGrid &grid, const std::vector<float> &elevation, const Vec3 &dir,
                      const FineRelief *fine = nullptr);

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

// A read-only query into the view's river segments. No channel data is
// persisted, and simulation callers never opt into the presentation profile.
struct ChannelSample {
    double bank_km = 1e9;     // from the nearest bank, below 0 in the channel
    double half_km = 0;
    double bed_m = 0;         // the bed's height; above a waterfall near by, as if it were not there yet
    double silt_km = 0;       // where the river has built land into the water: how wide beside its bank,
    double built_km = -1e9;   // and how far inside the edge of that land this is, below 0 outside it (-1e9: none near)
    double plume = 0;         // how much of a river's silt hangs in the water here, 0 to 1
    double fall_m = 0;        // a waterfall near by: its drop, and how far below its lip this is (km)
    double fall_km = 0;
};
using ChannelQuery = std::function<ChannelSample(const Vec3 &)>;
// How deep a river whose bed is laid at `bed_m` above the sea has cut below that height, metres. The higher the
// bed, the higher what is left of it: water running down its bed runs down the ground.
double channel_cut_m(double bed_m);
// The bed that leaves the floor of its channel at `floor_m` above the sea.
double bed_of_floor_m(double floor_m);

// The land as it is drawn close up, and the only place that says so: the terrain tiles, the sites of
// towns and the plots in them all ask here, so what is built stands on the ground that is seen.
class DrawnLand {
public:
    DrawnLand(const HexGrid &grid, const std::vector<float> &elevation, uint64_t seed, double radius_km,
              double sea_m, const ChannelQuery &channel = {}, const LakeWater *water = nullptr,
              const FineRelief *fine = nullptr);

    struct Ground {
        double height_m = 0.0;   // sea floor and lake beds included; below the sea's level only in the sea
        double surface_m = 0.0;  // what is seen: the water where it stands
        float edge = 0.0f;       // lake_edge_value; in the sea off a river's mouth, the share of its silt
        double shore_km = -coasts::kFarKm;  // from the sea's waterline, above 0 in the sea
    };
    Ground at(const Vec3 &dir) const;
    // The ground without its relief, for the picture of the whole planet (SimCore::relief_chart).
    struct Broad {
        double land_m = 0.0;    // the land's height above the sea, running on a little under it
        double depth_m = 0.0;   // the sea's depth
        double shore_km = coasts::kFarKm;  // above 0 in the sea
        double rough = 1.0;     // the relief's strength
        double lake_km = lakes::kNoShoreKm;
        double pan = 0.0;
    };
    struct CellLand;
    struct SteppedCell;
    // Per-worker cursor for SimCore::relief_chart: carries the previous cell hint and
    // resolves the thread-local cell caches once per worker instead of per texel.
    struct BroadCursor {
        int cell = -1;
        CellLand *known = nullptr;
        SteppedCell *stepped = nullptr;
    };
    static BroadCursor broad_cursor();
    Broad broad(const Vec3 &dir, BroadCursor &cursor) const;
    // Metres above the sea where something could stand; below 0 in the sea and in a lake.
    double standing_m(const Vec3 &dir) const;
    // The country a river crosses, without its relief or the river: how high the land stands here as drawn, which
    // can be hundreds of metres from what its cells say. A bed laid above it would be lifted off the ground.
    double country_m(const Vec3 &dir) const;
    // Whether the sea or a lake lies here, without working out the land's relief.
    bool wet(const Vec3 &dir) const;

private:
    // The shores in reach, with the land a river has built out into the water. `marsh` is its share.
    struct Shores {
        CoastShore coast;
        LakeShore lake;
        double marsh = 0.0;
        double silt_km = 0.0;  // how wide the built land is here
        bool sea_near = false, land_near = false, lake_near = false;
        double rise_m = 0.0;  // how much the land's height changes from cell to cell
        double dry_share = 0.0, dry_m = 0.0, wet_m = 0.0;  // the dry cells' share and mean height, the sea cells' mean
        Vec3 slope{};          // of that height, m per km
        double lake_share = 0.0, fill_m = 0.0;  // the lake cells' share, and how far their water stands over their beds
    };
    Shores shores(const Vec3 &dir, const ChannelSample &water, BroadCursor *chart = nullptr) const;
    double stepped(int cell, SteppedCell *known) const;
    static constexpr int kKnownCells = 1024;
    static CellLand *known_cells();
    static SteppedCell *known_stepped();
    const CellLand &of_cell(int cell, CellLand *known, SteppedCell *stepped_known) const;
    Vec3 strayed(const Vec3 &dir) const;
    bool shaped_at(const Vec3 &aside, double &shaped, double &rough) const;
    double shore_ease(const Vec3 &aside, double own) const;
    Ground unshaped(const Vec3 &dir, const ChannelSample &water, const Shores &shores, double rough,
                    double &smooth) const;
    double relief(const Vec3 &p, double base, const Shores &shores, const Vec3 &slope, double rough, const ChannelSample &water) const;

    const HexGrid &grid_;
    const std::vector<float> &elevation_;
    const GradientNoise noise_;
    const double radius_km_, sea_m_, cell_km_;
    const ChannelQuery channel_;
    const LakeWater *water_;
    const FineRelief *fine_;
    const uint64_t serial_;
};

TerrainTile build_terrain_tile(const HexGrid &grid, const std::vector<float> &elevation,
                               const std::vector<uint8_t> &known_mask, uint64_t seed,
                               double planet_radius_km, double sea_m, double exaggeration,
                               const TerrainTileKey &key, int side, const ChannelQuery &channel = {},
                               const LakeWater *water = nullptr, const FineRelief *fine = nullptr);

// One number a vertex carries for the shaders: km from the lake's waterline (within
// +-kDryShoreKm), or below -kDryShoreKm the share of dry salt pan. In the sea it is
// a river's silt instead.
constexpr double kDryShoreKm = 14.0;
constexpr double kMostSilt = 0.3;  // in the sea, a river's silt takes the number this far below -kDryShoreKm
float lake_edge_value(const LakeShore &shore);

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
