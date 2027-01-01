#pragma once
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/util/vec3.h"

namespace societas {

// Ash and sulfate haze in the air (sprint 4, "the simulation you can see"):
// what an erupting province or a fresh impact puts into the sky, carried on
// the climate's winds. Optical depths at visible light, per coarse climate
// cell.
//
// Facts first:
// - **Ash** falls out within hours to days. A few percent of an eruption's
//   ash travels beyond 600 to 700 km, and the distal cloud is carried over
//   thousands of kilometres by the wind (Eyjafjallajokull 2010). The model
//   gives ash a lifetime of kAshLifetimeDays, so at the trade winds' 7 m/s
//   a plume fades by e every 1,500 km downwind, a visible tongue.
// - **Sulfate haze** from the sulfur dioxide spreads around its latitude
//   band within weeks and decays with an e-folding time of about a year
//   (Pinatubo; some estimates are nearer two). A tropical source veils both
//   hemispheres; a high-latitude one mostly its own (Laki, 1783: a "dry
//   fog" over the Northern Hemisphere for months).
//
// These fields are pictures of the air, like the clouds: they are derived
// from the saved state each tick (the sources come from the planet's fate)
// and are not saved, and they do not change the climate. Averaged over the
// thousands of years a geological tick covers, a province that erupts in
// pulses cools the planet by under a watt per square metre, small beside
// its carbon dioxide (see the technical design's decision log).
namespace aerosol {
constexpr double kAshLifetimeDays = 2.5;
constexpr double kAshMixPerDay = 0.12;        // eddies widen the plume
constexpr double kHazeLifetimeYears = 1.0;
constexpr double kHazeBandWidthDeg = 22.0;    // e-folding half-width of a source's band
constexpr double kHazeBandShare = 0.6;        // the rest spreads over the hemispheres
constexpr double kHazeCrossShare = 0.35;      // what reaches the far hemisphere from a high-latitude source
constexpr double kHazeFromAsh = 0.25;         // young sulfate, still downwind of the vent
}  // namespace aerosol

// One source: an erupting province or a fresh impact, at full strength
// (scaled by how strongly it shows now).
struct AerosolSource {
    Vec3 center{0.0, 0.0, 1.0};  // unit vector, core frame
    double radius_km = 250.0;    // the ash rises from within about this distance (Gaussian)
    double ash_depth = 0.0;      // optical depth the ash reaches over the source in calm air
    double haze_depth = 0.0;     // optical depth of the haze at its band's centre
};

class Aerosols {
public:
    // Advances the fields over dt years toward the plume the sources and
    // winds give. Ticks shorter than the real lifetimes relax toward it
    // (ash over days, haze over a year); longer ones reach it.
    void step(const HexGrid &grid, double radius_km, const std::vector<float> &wind_east,
              const std::vector<float> &wind_north, const std::vector<AerosolSource> &sources, double dt_years,
              int sweeps = 6);
    void clear();

    const std::vector<float> &ash() const { return ash_; }
    const std::vector<float> &haze() const { return haze_; }
    // Area-weighted means over the planet.
    double mean_ash() const { return mean_ash_; }
    double mean_haze() const { return mean_haze_; }
    // True when the air holds none (the step then costs nothing).
    bool clear_sky() const { return !active_; }

private:
    void prepare(const HexGrid &grid);

    const HexGrid *grid_ = nullptr;
    std::vector<int> rev_;
    std::vector<int> nb6_;
    std::vector<uint8_t> deg_;
    std::vector<float> ash_, haze_, ash_steady_, ash_next_;
    std::vector<float> source_, out_rate_, out_total_, inv_denom_;
    std::vector<float> in_coeff6_;
    std::vector<double> lat_src_;
    double mean_ash_ = 0.0, mean_haze_ = 0.0;
    bool active_ = false;
};

}  // namespace societas
