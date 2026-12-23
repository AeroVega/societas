#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/planet/planet.h"
#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

// The shape of the land below the size of a cell (Reimagine Part One).
//
// The simulation's cells are about 28 km wide, so a cell's elevation can hold
// a mountain range but not a crater's rim, a carved valley or a cone. Every
// edit is one function of position. The cells take its mean over their ground,
// so climate, drainage and the sea see it. What the cells cannot hold (the
// function less the cells' own interpolation) is kept here, on a lattice of
// about 2.4 km on Earth, stored only where the player or nature shaped it.
// Everything that asks for a height (the drawn mesh, picking, sampling, the
// places on the ground) reads the two together, so they agree at every zoom,
// and nothing here follows the hexagons.
//
// The lattice is the equiangular cube-sphere the terrain tiles use. Tiles are
// immutable and shared: copying a FineRelief is cheap, so undo steps and view
// snapshots keep whole copies.
struct FineTile {
    static constexpr int kSide = 32;
    static constexpr double kUnitM = 0.5;
    int16_t height[kSide * kSide];  // half metres
    int8_t rough[kSide * kSide];    // the seeded detail's strength: -100 none, 0 as nature has it, 100 doubled
};

class FineRelief {
public:
    static constexpr int kLattice = 4096;                       // steps along a cube face
    static constexpr int kTiles = kLattice / FineTile::kSide + 1;  // tiles along a face (the last holds the far edge)
    static constexpr size_t kMaxTiles = 16000;                  // about 50 MB, 100 million km2 on Earth

    bool empty() const { return tiles_.empty(); }
    size_t tile_count() const { return tiles_.size(); }
    // Metres above the cells' surface, and the detail's strength (1: natural).
    double height_m(const Vec3 &dir) const;
    double rough(const Vec3 &dir) const;
    // Both at once; false (and 0, 1) where the ground was never shaped.
    bool at(const Vec3 &dir, double &height_m, double &rough) const;
    // About the most the ground within some 10 km was moved, metres, falling away smoothly beyond
    // (at least |height_m| here): how far the land as drawn follows the shaped surface.
    double reach_m(const Vec3 &dir) const;
    // Changes whenever the content does (a content hash: equal content, equal serial).
    uint64_t serial() const { return serial_; }
    // Tiles whose content differs between two states, as the centre directions and angular reach.
    static std::vector<Vec3> changed(const FineRelief &a, const FineRelief &b);

    // The same tiles by address, for a picture of the relief kept up to date.
    struct Patch { int face, tx, ty; };
    static std::vector<Patch> changed_patches(const FineRelief &a, const FineRelief &b);

    // Puts back the tiles that differ between `from` and `to` as `to` has them; the rest stay.
    void replace_changed(const FineRelief &from, const FineRelief &to);

    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
    void hash(uint64_t &h) const { fnv1a(h, &serial_, sizeof(serial_)); }

private:
    friend class FineEdit;
    const FineTile *tile(int face, int tx, int ty) const;
    void set_tile(uint32_t key, std::shared_ptr<const FineTile> t);  // null removes
    void refresh_serial();
    static uint32_t key_of(int face, int tx, int ty) { return static_cast<uint32_t>((face * kTiles + ty) * kTiles + tx); }

    static constexpr int kBlocks = 8;  // along a tile: about 10 km each
    struct Entry {
        uint32_t key;
        std::shared_ptr<const FineTile> tile;
        uint64_t print;
        std::array<uint8_t, kBlocks * kBlocks> most;  // the greatest height in each of its blocks, in 4 m, never saved
    };
    static std::array<uint8_t, kBlocks * kBlocks> most_of(const FineTile &t);
    std::vector<Entry> tiles_;    // sorted by key
    std::vector<int32_t> index_;  // key -> tiles_ index, -1 without one (empty while there are none)
    uint64_t serial_ = 0;
};

// What an edit asks for at a point: metres added, and where the seeded detail's
// strength goes (its new value, and how much of the way there, 0 to 1).
struct ReliefChange {
    double add_m = 0.0;
    double rough = 0.0;
    double rough_share = 0.0;
};
// `dir` is the point, `ground_m` the height there now (cells and fine relief, without the seeded detail).
using ReliefFunction = std::function<ReliefChange(const Vec3 &dir, double ground_m)>;

struct ReliefEdit {
    std::vector<int32_t> cells;  // whose mean height changed
    std::vector<float> before;
    bool limited = false;        // gravity's relief limit stopped it somewhere
    bool full = false;           // no room for more fine relief: the cells alone took the rest
    int changed() const { return static_cast<int>(cells.size()); }
};

// Applies `f` within reach_km of `center`: the cells take the means, the fine
// relief the rest. With `cells_only` (broad strokes with nothing finer in them)
// each cell is sampled at seven points and the fine relief stays as it is.
ReliefEdit apply_relief(const HexGrid &grid, double planet_radius_km, std::vector<float> &elevation, FineRelief &fine,
                        const Vec3 &center, double reach_km, const ReliefFunction &f, const ReliefLimits &limits,
                        bool cells_only = false);

// Moves cells' own heights by `delta_m` while the ground as drawn stays where
// it is: the fine relief takes the difference. A carved valley narrower than a
// cell drains along its floor this way, though the cell's mean stands higher.
ReliefEdit shift_cells(const HexGrid &grid, double planet_radius_km, std::vector<float> &elevation, FineRelief &fine,
                       const std::vector<std::pair<int32_t, float>> &delta_m, const ReliefLimits &limits);


// Weathering: the fine relief loses `share` of its height (at least half a
// metre), everywhere or only where `where` says so (0 to 1 at a direction).
void wear_relief(FineRelief &fine, double share, const std::function<double(const Vec3 &)> &where = {});

}  // namespace societas
