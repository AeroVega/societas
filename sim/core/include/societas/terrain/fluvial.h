#pragma once
#include <cstdint>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/util/vec3.h"

namespace societas {

// Land as running water leaves it: trunk valleys with tributaries branching off them, spurs between, and
// divides where one basin gives way to the next. Without this, generated land is a smooth ramp, and on a
// smooth ramp every stream runs beside its neighbour and never meets it.
//
// A stream-power landscape: each pass routes the water over the land as it is, then cuts every cell toward
// the cell it drains to, the more the more land drains through it, and lets the slopes creep. Passes run
// from a coarse grid to the given one, so big basins are settled first and their branches after. What a
// region loses on the average is then given back to it, so mountains stay as high and lowlands as low as
// they were: only the shape within a region changes. The sea and the coastline are not touched.
//
// Deterministic; `land_at` is sampled at cell centres of each grid and must be a function of position.
struct FluvialStyle {
    double strength = 1.0;  // 0 leaves the land alone; templates of real places take less than invented ones
    double sea_m = 0.0;     // land stands above this, and stays above it
};

// Land sampled from a function of position, carved by its rivers at every scale.
template <class LandAt>
void generate_carved(const HexGrid &grid, uint64_t seed, std::vector<float> &elevation, const LandAt &land_at,
                     const FluvialStyle &style = {});

namespace fluvial {
constexpr int kFirstLevel = 5;  // the coarsest grid rivers are cut on (about 220 km cells on an Earth)
// One grid's passes: the land's own heights in, carved heights out.
void erode(const HexGrid &grid, std::vector<float> &elevation, uint64_t seed, int passes, const FluvialStyle &style);
// The carving of a coarser grid, laid on a finer one's land.
void carry(const HexGrid &coarse, const std::vector<float> &carved_minus_base, const HexGrid &fine,
           std::vector<float> &elevation, double sea_m);
int passes_for(int level);
}  // namespace fluvial

template <class LandAt>
void generate_carved(const HexGrid &grid, uint64_t seed, std::vector<float> &elevation, const LandAt &land_at,
                     const FluvialStyle &style) {
    const int top = grid.level();
    const int first = top < fluvial::kFirstLevel ? top : fluvial::kFirstLevel;
    std::vector<float> carving;  // carved less plain, on the grid before this one
    std::shared_ptr<const HexGrid> before;
    for (int level = first; level <= top; ++level) {
        const std::shared_ptr<const HexGrid> g = level == top ? nullptr : HexGrid::get(level);
        const HexGrid &at = level == top ? grid : *g;
        std::vector<float> plain;
        land_at(at, plain);
        std::vector<float> land = plain;
        if (before) fluvial::carry(*before, carving, at, land, style.sea_m);
        if (style.strength > 0.0) fluvial::erode(at, land, seed, fluvial::passes_for(level), style);
        if (level == top) {
            elevation = std::move(land);
            return;
        }
        carving.resize(plain.size());
        for (size_t c = 0; c < plain.size(); ++c) carving[c] = land[c] - plain[c];
        before = g;
    }
}

}  // namespace societas
