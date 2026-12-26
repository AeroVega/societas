#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "societas/hydrology/drainage.h"
#include "societas/sim/fine_relief.h"
#include "societas/sim/lake_water.h"
#include "societas/sim/region.h"
#include "societas/sim/society.h"

namespace societas {

// Where Part 1's water runs and stands: the drainage the Age of Life will
// use, worked out from the land and climate as they are now. A picture for
// the player who shapes the land, not simulation state: the runner works it
// out on a thread of its own from a published snapshot, so an edit never
// waits for it, and the view is told while it is still catching up.
struct PlanetWater {
    uint64_t key = 0;            // the land it was worked out from (SimRunner::water_key)
    uint64_t planet = 0;         // the planet (Snapshot::planet_serial)
    int grid_generation = -1;
    Drainage drainage;
    std::shared_ptr<const LakeWater> lakes;
    std::vector<uint16_t> lake_texture;  // Snapshot::texture_lake
    std::vector<SocietyView::River> rivers;
    uint64_t river_geometry_key = 0;     // changes with the rivers' courses
    uint64_t river_flow_key = 0;         // and with their size
    std::shared_ptr<const std::vector<uint8_t>> mask;  // where close-up terrain is drawn: everywhere
    std::shared_ptr<const KnownTileGrid> tiles;
    double ms = 0.0;
};

// `temp_c` and `rain_mm` are annual, per cell of `grid`; `guides` the courses cut into the land.
PlanetWater survey_water(const HexGrid &grid, const std::vector<float> &elevation, double sea_m,
                         const std::vector<float> &temp_c, const std::vector<float> &rain_mm, double radius_km, size_t texels,
                         const std::vector<Diversion> &guides = {});

// Where a river is drawn through `cell`, between `up` (the cell its main stream comes from) and `down`
// (where it goes), either -1: eased toward the way the water comes and goes, so the grid's sharp turns
// round off, and moved a little aside, within the cell, so that a long straight run wanders. In a cell the
// player cut a course through (`cut`, with the land's heights), it takes the floor of the channel instead,
// which is narrower than the cell and need not run through its middle.
Vec3 river_node(const HexGrid &grid, uint64_t world_seed, int cell, int up, int down,
                const std::vector<float> *elevation = nullptr, const FineRelief *cut = nullptr);
// 1 for each cell on a cut course that water can still follow (`guides`: Craft::guides).
std::vector<uint8_t> cut_cells(const std::vector<Diversion> &guides, const std::vector<float> &elevation);

// Every river of the land at a normal year's flow, by cell.
std::vector<SocietyView::River> natural_rivers(const HexGrid &grid, const std::vector<float> &elevation, const Drainage &d,
                                               double radius_km);

// The lakes as the shaders read them (Snapshot::texture_lake).
std::vector<uint16_t> pack_lake_texture(const HexGrid &grid, const std::vector<float> &elevation, const Drainage &drain,
                                        const LakeWater &water, size_t texels);

// Which ground changed, for the view's streamed terrain in Part 1: a count
// per level-6 block of the cube-sphere (6 x 64 x 64). A tile drawn from older
// ground than its blocks' counts is rebuilt; every other tile stands.
class GroundWatch {
public:
    static constexpr int kBlocks = 6 * 64 * 64;
    // Compares the ground with what each block was last counted for. Changes
    // smaller than `tolerance_m` wait until they add up.
    void look(const std::shared_ptr<const HexGrid> &grid, const std::vector<float> &elevation, double sea_m,
              const std::shared_ptr<const FineRelief> &fine, const std::shared_ptr<const LakeWater> &lakes, double tolerance_m,
              uint64_t terrain_serial = 0);
    void reset();
    const std::shared_ptr<const std::vector<uint32_t>> &counts() const { return counts_; }

    // The blocks a cell's height reaches.
    static void cell_blocks(const HexGrid &grid, std::vector<int32_t> &offsets, std::vector<int32_t> &blocks);
    // The newest count under a tile.
    static uint32_t newest(const std::vector<uint32_t> &counts, int face, int level, int tx, int ty);

private:
    std::shared_ptr<const HexGrid> grid_;
    std::vector<int32_t> offsets_, blocks_;
    std::vector<float> seen_;
    double seen_sea_ = 0.0;
    std::shared_ptr<const FineRelief> seen_fine_;
    std::shared_ptr<const LakeWater> seen_lakes_;
    std::shared_ptr<const std::vector<uint32_t>> counts_;
    uint32_t next_ = 0;
    uint64_t seen_terrain_serial_ = 0;
    double seen_tolerance_m_ = 0.0;
};

}  // namespace societas
