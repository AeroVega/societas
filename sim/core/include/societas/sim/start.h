#pragma once
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "societas/sim/hardships.h"
#include "societas/sim/people.h"
#include "societas/sim/society.h"
#include "societas/util/vec3.h"

namespace societas {

class Simulation;

// Where the story begins (the start sprint). Owner decision, Dec 7, 2026: the
// player chooses where the first peoples begin, once, at the commit; any land
// can be inspected, and only a place that meets the floor below can be
// confirmed. The same land, food and weather models Part 2 uses read the
// place, so the picker and the opening agree.
namespace start {
// The floor. A band has to live through its first year, so:
// - Fresh water (a river, a lake that is not salt, or snow and ice a hearth
//   can melt) within a short walk: a day's easy walk of a band with children
//   and its camp is about 30 km, and the opening band does not yet carry
//   water or dig wells.
// - Wild food that, in a bad year of the place's own climate (about one in
//   twenty, the hardship survey's tail), still feeds an opening band through
//   the year: 85% of its need, the ration (people::kRationMargin) at which
//   nobody dies. It is the survey's own bad-year food model, which runs
//   Part 2's own gathering and shelter costs.
constexpr double kWaterWalkKm = 30.0;
constexpr double kFoodFloor = 1.0 - people::kRationMargin;
// How far above the floor the offered and suggested places are kept (the eons warm the air a little).
constexpr double kFoodMargin = 0.04;
// The nearest passing place is searched this many cells out (about 1,700 km).
constexpr int kSearchCells = 60;
// A start's difficulty is the hardship survey's reading of its 1,500 km
// reach (0 easiest, 1 hardest). The mana scale runs from 1 at the easiest
// start in play to 2 at the hardest; the range is the one the preset worlds'
// areas actually reach (see the sprint report), so an ordinary hard place
// does not sit near the top of a scale few places reach.
constexpr double kEasyDifficulty = 0.20;
constexpr double kHardDifficulty = 0.75;
constexpr double kManaScaleMax = 2.0;
// A start is "hard" from here: it is named on the record and tells a founding
// story if the first generation comes through.
constexpr double kHardStart = 0.45;
// A larger opening store of mana for hard starts: this many extra at the hardest.
constexpr double kOpeningManaMax = 15.0;
// The first generation, years.
constexpr double kGenerationYears = 25.0;
}  // namespace start

// The scale of mana from milestones for a start of this difficulty: 1 at the
// easiest start up to start::kManaScaleMax at the hardest.
double start_mana_scale(double difficulty);
// The opening store of mana: the base store and a larger one for hard starts.
double start_opening_mana(double difficulty);

// The opening bands on their land: where each lives, how many, what they
// carry and the survival state they begin in. Part 2's begin_society and the
// picker's "what they will start with" both read this.
struct OpeningBand {
    int cell = -1;
    double population = 0.0;
    double stores = 0.0;  // person-years of food
    Survival survival;
    double winter = 0.0;  // how hard the lean season's cold is here (0 mild, 1 and more severe)
};
std::vector<OpeningBand> opening_bands(SocietyWorld &world, int origin, bool chosen);

// One place, read for the picker.
struct StartReading {
    bool land = false;       // the sea cannot be a start
    int cell = -1;
    Vec3 place{0.0, 0.0, 1.0};
    std::string region;      // "Marrow Plain · 12°N, 40°E"
    std::string kind;        // "high desert", "river valley", "polar coast"
    bool passes = false;
    bool water_ok = false, food_ok = false;
    double water_km = 0.0;   // to the nearest fresh water found (a large number when none)
    std::string water_source;
    double food_share = 0.0; // a bad year's food over the opening band's need (1: a year's need)
    std::string water_text, food_text, failure;
    // The nearest place that passes, when this one does not.
    bool has_nearest = false;
    int nearest_cell = -1;
    Vec3 nearest{0.0, 0.0, 1.0};
    double nearest_km = 0.0;
    std::string nearest_text;
    // How hard the place is and why (the hardship survey's area reading).
    HardshipScores area;
    std::shared_ptr<const HexGrid> area_grid;  // the grid the area's reading cells index
    double mana_scale = 1.0;
    double opening_mana = 0.0;
    // What the people will start with: label and words.
    std::vector<std::pair<std::string, std::string>> begins;
};

// The land as the opening would meet it, at the planet's own resolution. It
// is built from the planet as it stands (or the committed society's world),
// so the picker is only asked once a planet is in front of the player.
class StartAssessor {
public:
    // A planet before its commit.
    StartAssessor(const Simulation &sim, std::shared_ptr<const HardshipSurvey> survey);
    // The committed world, which the opening will run on.
    StartAssessor(SocietyWorld &world, std::shared_ptr<const HardshipSurvey> survey);
    SocietyWorld &world() { return *world_; }
    const HardshipSurvey &survey() const { return *survey_; }
    std::shared_ptr<const HardshipSurvey> survey_ptr() const { return survey_; }
    StartReading read(const Vec3 &direction);
    // The floor at one cell: land, fresh water, food. Also its words.
    bool passes(int cell);
    // The nearest cell that passes, searching out from `cell` (-1: none).
    int nearest_valid(int cell, double *km = nullptr);
    // An equirectangular map for the globe (two bytes a pixel, row 0 at the
    // north pole, longitude -180 at the left): green is 255 where a start
    // would pass the floor, red how well it would feed the band there.
    std::vector<uint8_t> floor_map(int width, int height);

    // The floor's parts at one cell.
    struct Floor {
        bool land = false;
        bool settle = false;
        bool water_ok = false, food_ok = false;
        double water_km = 0.0;
        std::string water_source;
        double food = 0.0;
    };
    Floor floor_of(int cell);

private:
    double fresh_within(int cell, double reach_km, std::string *source);
    std::vector<int8_t> memo_;       // per cell: -1 unknown, 0 fails, 1 passes
    std::vector<uint8_t> fresh_;     // per cell: 0 unknown, 1 not a source, 2 a source
    std::unique_ptr<SocietyWorld> owned_;
    SocietyWorld *world_ = nullptr;
    std::shared_ptr<const HardshipSurvey> survey_;
};

}  // namespace societas
