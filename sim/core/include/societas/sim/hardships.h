#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "societas/util/vec3.h"

namespace societas {

class HexGrid;
class Simulation;
class SocietyWorld;

enum Hardship : int {
    kFertileLand, kClimateSwing, kIsolation, kPoorSoil, kSaltAccess,
    kFloods, kDroughts, kVolcanicRisk, kFirstHomes, kHardshipCount
};

constexpr double kKindWorldYears = 4.35e9;
constexpr double kHardWorldYears = 5.5e9;
constexpr int kHardshipSurveyLevel = 5;

const char *hardship_id(int kind);
const char *hardship_name(int kind);
const char *hardship_short_name(int kind);
double intelligence_years(double difficulty);

struct HardshipCell {
    // Negative at sea. Entries on land are the same values used by the maps.
    std::array<float, kHardshipCount> score{};
    std::array<uint8_t, kHardshipCount> feature{};
    float home = 0.0f;
};

struct HardshipReading {
    double score = 0.0;
    int cell = -1;
    std::string place;
    std::string cause;
};

struct HardshipScores {
    std::array<HardshipReading, kHardshipCount> readings;
    double ease = 0.0;
    double steadiness = 0.0;
    double difficulty = 1.0;
    double years = kHardWorldYears;
};

void combine_hardships(HardshipScores &scores);

// How well wild food feeds an opening band (Part 2's start: one band of a
// third of kStartPopulation, no shelter, no fire) through a bad year of the
// place's own weather (about one year in twenty): the share of its year's
// need, 0 to 1. The one food model the hardship survey and the start floor
// (sim/start.h) both read.
double opening_band_food(SocietyWorld &world, int cell);

struct HardshipSurvey {
    std::shared_ptr<const HexGrid> grid;
    double radius_km = 0.0;
    uint64_t seed = 0;
    std::vector<HardshipCell> cells;
    HardshipScores stage;
    // A place's own surroundings, using the same district scores and Part 2's
    // opening reach. The chosen place itself does not change the stage scores.
    HardshipScores area(const Vec3 &center) const;
};

// Shared land/food/weather models, evaluated at survey resolution. `volcanic`
// is the exposure to recorded lava provinces and `seasonal` is solar swing
// on the same grid. The resulting survey contains no mutable sim state.
HardshipSurvey assess_hardships(SocietyWorld &world, std::shared_ptr<const HexGrid> grid,
                                const std::vector<float> &seasonal, const std::vector<float> &volcanic,
                                double long_years, double tilt_wander,
                                const std::vector<uint8_t> *volcanic_feature = nullptr);
std::shared_ptr<const HardshipSurvey> survey_hardships(const Simulation &sim);

}  // namespace societas
