#pragma once
#include "societas/util/vec3.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace societas {

// A square of country worn down by rain and rivers, worked out once by tools/worn_land.cpp and kept in
// game/assets/terrain/worn_land.bin. It joins itself at its edges, so it can be laid over a whole planet.
struct WornLand {
    int side = 0;               // texels along; a power of two
    std::vector<float> height;  // its mean is 0 and its spread 1
    std::vector<float> ridge;   // -1 in a stream's bed to 1 on a crest

    // Reads the file's bytes for carve_land to use from then on. Call it before any land is drawn; later
    // calls change nothing. False if the bytes are no such sheet.
    static bool use(const uint8_t *bytes, size_t size);
    static const WornLand *in_use();
};

// The land's shape as running water leaves it: worn country laid over the smooth ground, higher and rougher
// where that is high and steep, and finer country of the same kind on its slopes. It depends on the place
// alone. terrain_relief.gdshaderinc works out the same for every pixel seen from higher up: change the two
// together, or the land changes its shape as the camera comes down.
struct Carved {
    double add_m = 0.0;  // to the smooth height
    double ridge = 0.0;  // -1 on a valley's floor to 1 on a crest
};

// `q` is the place in km from the planet's centre, `slope` the smooth ground's in m per km up the slope,
// `height_m` its height above the sea, `inland_km` how far off the sea is and `strength` how rough the
// ground was made (1: as nature has it).
Carved carve_land(const Vec3 &q, Vec3 slope, double height_m, double inland_km, double strength);

// Mountains at their real size: ridges and valleys a few km apart, hundreds of metres high, with sides of 20 to 60%.
// `carve_land` shapes the broad country, which at its true height is gentle everywhere; this stands on it where the
// ground is high and its cells differ (`rise_m`: by how much from one to the next, which is where the land was pushed
// up), and there is none of it in the lowlands. In metres, hardly ever below 0: the valley floors stay at the height
// of the country, where the rivers, the lakes and the towns are.
double mountains_m(const Vec3 &q, double height_m, double rise_m, double strength);
double mountain_strength(double height_m, double rise_m);  // 0 in the lowlands to 1
// How well the rock here stands: by the rock provinces the land is painted in (paint_far_land), about 0.8 to 1.15.
double rock_hardness(const Vec3 &q);

// The land painter's smooth noise and its slope at `p` (0 to `cells` on each side), joining itself every `cells`.
std::array<double, 4> joined_noise(const Vec3 &p, int cells);

}  // namespace societas
