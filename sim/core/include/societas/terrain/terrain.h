#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/util/noise.h"
#include "societas/util/vec3.h"

namespace societas {

// Starting terrain (technical design 2.6). All three sources produce the same
// thing: an elevation in metres for every cell. Ocean level is separate.
enum class StartMode : int32_t { Blank = 0, Seeded = 1, Template = 2 };

// Uniform elevation of a blank slate: a bare rock world at the default ocean
// level, or a water world once the ocean level is raised above it.
constexpr float kBlankElevationM = 200.0f;

void generate_blank(const HexGrid &grid, std::vector<float> &elevation);

// Seeded generation: a deterministic, continuous function of position on the
// unit sphere, so the same seed looks the same at every grid level.
//
// The land has a past. Plates that met before the game begins left ranges along their edges (young ones, high
// and in parallel folds, with a plateau between where two continents met, and old worn ones), rifts, island
// arcs, trenches and mid-ocean ridges; plumes left chains of islands. Between them lie shields, basins, plains
// and tablelands. The plates the player gets (tectonics::seed_plates) are fitted to these ranges.
class TerrainGenerator {
public:
    explicit TerrainGenerator(uint64_t seed);
    double elevation_at(const Vec3 &dir) const;

private:
    // Where two plates meet: the plane between them, and how they moved.
    struct Seam {
        int a = 0, b = 0;
        Vec3 across;           // from b to a, across the seam
        double closing = 0.0;  // above 0 they closed, below 0 they parted (-1 to 1)
        double lean = 0.0;     // above 0 plate a is the higher crust, below 0 b
        double high = 0.0;     // how high both stand: -1 ocean under ocean, 1 continent against continent
    };
    struct Era {
        std::vector<Vec3> plates;
        std::vector<Seam> seams;
        double sharp = 0.0;  // how quickly one plate gives way to the next
    };
    struct Chain {
        std::vector<Vec3> at;  // the youngest first
    };
    // What the seams near a place have done to it.
    struct Built {
        double lift = 0.0;     // to the crust, in the units of the continents' signal
        double range = 0.0;    // a mountain belt's strength
        double plateau = 0.0;  // the high plain within it
        double peaks = 0.0;    // its ridges, 0 to 1, weighted by the belt
        double rift = 0.0, shoulder = 0.0, ridge = 0.0, trench = 0.0, arc = 0.0;
    };
    static Era make_era(uint64_t seed, int count, double sharp, const std::vector<double> &crust);
    Vec3 bent(const Vec3 &dir) const;
    Built built(const Era &era, const Vec3 &at, const Vec3 &dir) const;
    double continent_signal(const Vec3 &dir, const Built &young) const;

    GradientNoise warp_, base_, mountains_, country_;
    std::vector<double> crust_;  // how high each young plate's crust stands
    Era young_, old_;
    std::vector<Chain> chains_;
    double threshold_ = 0.0;  // land/ocean split of the continent signal
    double spread_ = 1.0;     // its standard deviation
};

// The generator's land with its rivers' valleys cut into it (terrain/fluvial.h). `sea_m` is the level the sea
// will stand at: the valleys are cut down to it.
void generate_seeded(const HexGrid &grid, uint64_t seed, std::vector<float> &elevation, double sea_m = 0.0);

// Templates: equirectangular 16-bit grayscale heightmaps. Sample value 0 maps
// to kTemplateMinM and 65535 to kTemplateMaxM, linearly.
constexpr double kTemplateMinM = -11000.0;
constexpr double kTemplateMaxM = 9000.0;

struct Heightmap {
    int width = 0;
    int height = 0;
    std::vector<uint16_t> samples;  // row-major, row 0 at latitude +90

    // Bilinear sample in metres; longitude wraps, latitude clamps.
    double sample_m(double latitude, double longitude) const;
};

// Decodes a PNG (any bit depth; 16-bit grayscale recommended). Returns false
// with a message on malformed input.
bool decode_heightmap_png(const uint8_t *data, size_t size, Heightmap &out, std::string &error);
// A real or drawn place: its own shapes stand, and its valleys are cut more gently than an invented world's.
void sample_template(const HexGrid &grid, const Heightmap &map, std::vector<float> &elevation, uint64_t seed = 1,
                     double sea_m = 0.0);

// Fraction of the planet's surface above the ocean level.
double land_fraction(const HexGrid &grid, const std::vector<float> &elevation, double ocean_level_m);

// The ocean level that puts `share` of the surface under water (cells at or
// below the level are sea). The oceans preset uses it, so any seed or
// template gets the intended share of sea. A uniform surface (the blank
// slate) floods entirely: a water world to sculpt from.
double ocean_level_for_share(const HexGrid &grid, const std::vector<float> &elevation, double share);

}  // namespace societas
