#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "societas/climate/climate.h"
#include "societas/grid/grid_mapping.h"
#include "societas/sim/history.h"

namespace societas {

// First life (design notes, "Timeline and chapters" and "Steering"; roadmap
// milestone 3): the odds of life forming, shown live while the player tunes
// the planet, and the moment it happens. Facts first, then distort (the
// decision log has the sources and the real values):
//
// - Liquid water is the one thing every origin-of-life hypothesis needs.
// - Two settings lead the field: warm, shallow pools on land and coast,
//   where wet-dry cycles concentrate and join the building blocks (Darwin's
//   "warm little pond"; Deamer and Damer; Pearce et al. 2017), and
//   hydrothermal vents on the sea floor, fed by the planet's inner heat
//   (Martin, Russell and Lane). The game keeps both, as two routes that add:
//   shores the player can sculpt, and vents set by the planet's size.
// - The chemistry slows in cold water and its long molecules fall apart in
//   hot water, so mild seas suit it best.
// - On Earth life appeared within a few hundred million years of the first
//   oceans (oceans by 4.4 billion years ago; life by 4.1 to 3.7).
//
// The game turns the odds into a deterministic measure of progress, the
// prebiotic chemistry built up so far, so the player's tuning reads clearly
// (real abiogenesis is a chance event). When it reaches 1, first life
// appears at the best cradle on the planet.

enum LifeFactor : int {
    kLifeWater = 0,  // share of the sea that stays liquid
    kLifeWarmth,     // how well the sea's temperature suits the chemistry
    kLifeShores,     // warm, wet, low coast: the tide pools and ponds
    kLifeVents,      // deep-sea vents: the planet's inner heat
    kLifeSteady,     // the climate has held steady lately
    kLifeFactorCount
};
const char *life_factor_id(int factor);  // "water", "warmth", ...

// A low coast: fine cells within this height of the sea level, above or
// below it, with a neighbour across the coastline.
constexpr double kShoreBandM = 200.0;

// Where tide pools and coastal ponds can form, from the terrain alone.
struct ShoreMap {
    std::vector<uint8_t> fine;          // 1 where a fine cell is low coast
    std::vector<float> coarse_share;    // share of each coarse cell's area that is low coast
    std::vector<int> fine_cells;        // the low-coast fine cells, in order
    double cell_km = 0.0;               // a fine cell's width, for coast lengths
};
ShoreMap find_shores(const GridMapping &mapping, const std::vector<float> &elevation, double ocean_level_m,
                     double radius_km);

// The odds now, from the climate, the shores, the planet's size and the
// recent climate.
struct LifeOdds {
    std::array<double, kLifeFactorCount> factor{};  // each 0 to 1
    double sea_temperature_c = 0.0;  // annual mean of the liquid sea surface
    double shore_km = 0.0;           // low coast, weighted by how open, wet and mild its water is
    double best_cradle = 0.0;        // the best single cradle region's score, 0 to 1
    double tide = 0.0;               // the moon's tide, relative to Earth's Moon (0: no moon)
    double climate_swing_c = 0.0;    // range of the global mean over the steadiness window
    double pace = 0.0;               // relative to an Earth-like planet (1)
    double progress_per_myr = 0.0;   // prebiotic chemistry gained per million years
    int weakest = -1;                // the factor whose improvement would raise the pace most
};

// Tuning of the odds. Earth-like means: the whole sea liquid and mild,
// Earth's size, a steady climate and earth_shore_score for the shores.
struct LifeTuning {
    double pond_weight = 1.0;           // the shore route's share of the pace
    double vent_weight = 0.35;          // the vent route's
    // The shore factor is the length of low coast beside open, wet, mild
    // water (each stretch weighted by how open, wet and mild), over this
    // length. Earth-sized seeded planets have 170,000 to 230,000 km on the
    // play grid (cells about 28 km wide), so about half: sculpting more coast
    // where it is warm and wet raises it.
    double full_coast_km = 400000.0;
    // A region (climate cell) scores as a cradle by how much of it is low
    // coast, up to this share (an archipelago's tangle of shores), times how
    // open, wet and mild its water is: the overlay, and where life starts.
    double full_shore_share = 0.8;
    // Local wins count (sprint 3): life needs only one good cradle, so the
    // best single region is a chance of its own, worth this weight times its
    // score squared, alongside the total coast's chance.
    double best_bay_weight = 0.3;
    // A moon's tides leave tidal pools: the shores factor grows by this much
    // per Earth's-Moon tide, up to two of them.
    double tide_gain = 0.2;
    double earth_shore_score = 0.60;    // Earth-like seeds 1 to 5 on the play grid average this: the pace's reference (0.43 before the best bay counted)
    double earth_myr = 100.0;           // million years to first life at an Earth-like pace (a distortion)
    double steady_window_years = 5e6;   // how far back the steadiness looks
};

// `tide` is the moon's tide relative to Earth's Moon (0: no moon): big
// tides leave tidal pools along the coast, a strong candidate cradle.
LifeOdds assess_life(const Climate &climate, const ShoreMap &shores, double radius_km, const History &history,
                     double time_years, double tide = 0.0, const LifeTuning &tuning = {});

// Each climate cell's score as a cradle (0 to 1).
std::vector<float> cradle_scores(const Climate &climate, const ShoreMap &shores, const LifeTuning &tuning = {});
// The score of a low-coast fine cell's region; 0 for a cell that is not low
// coast.
float cradle_value(const Climate &climate, const ShoreMap &shores, int fine_cell, const LifeTuning &tuning = {});
// The same for every fine cell, -1 where a cell is not low coast (for the
// cradles overlay).
std::vector<float> cradle_values(const Climate &climate, const ShoreMap &shores, const LifeTuning &tuning = {});

// Where first life appears: the best cradle on the coast when the shore
// route leads, else the deepest liquid sea (the vents). A fine cell.
int first_life_cell(const Climate &climate, const ShoreMap &shores, const std::vector<float> &elevation,
                    double ocean_level_m, const LifeOdds &odds, const LifeTuning &tuning = {});

// Life's state in the simulation (saved from version 3).
struct LifeState {
    double progress = 0.0;            // prebiotic chemistry, 0 to 1
    double first_life_years = -1.0;   // when life appeared; negative until then
    int32_t first_life_cell = -1;     // where (a fine cell)
    bool present() const { return first_life_years >= 0.0; }
};

}  // namespace societas
