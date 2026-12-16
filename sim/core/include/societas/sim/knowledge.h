#pragma once
#include <cstdint>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/sim/culture.h"

namespace societas {

struct Society;

// Capabilities You Can See: the knowledge view. For one piece of knowledge,
// when it reached each part of the world: the year each village first used a
// capability (the society's first-use log), the year each bridge was built,
// and the year each people first sailed out of sight of land. Each place's
// year reaches a few cells around it, so the spread reads as fronts, not dots.
namespace knowledge {

constexpr int kSailing = culture::kPractices;      // seafaring (a people's, by its villages)
constexpr int kBridges = culture::kPractices + 1;  // bridges over rivers
constexpr int kCount = culture::kPractices + 2;
constexpr int kReachSteps = 3;                     // cells around a place its year colours

const char *name(int k);  // "pottery", ..., "sailing out of sight of land", "bridges"

// The places that had it first: (cell, year), one per village, bridge or sailing village.
struct Origin {
    int32_t cell = -1;
    float years = 0.0f;
    int32_t people = -1;
};
std::vector<Origin> origins(const Society &s, int k);

// Per cell, the earliest year (society years) the knowledge reached it within
// kReachSteps cells of a place that had it; -1 where it has not.
std::vector<float> reach(const Society &s, const HexGrid &grid, int k);

// An equirectangular picture of `reach` for the view (the hardship maps' frame:
// longitude -180 to 180 across, latitude 90 to -90 down), four bytes a pixel:
// R and G the year as 16 bits (year + 1, 0 where not reached), B 255 where a
// place that had it stands, A 255.
std::vector<uint8_t> map(const std::vector<float> &reach, const std::vector<Origin> &at, const HexGrid &grid,
                         int width, int height);

}  // namespace knowledge
}  // namespace societas
