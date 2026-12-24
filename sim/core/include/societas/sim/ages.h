#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "societas/sim/commands.h"
#include "societas/sim/craft.h"
#include "societas/sim/eon.h"
#include "societas/sim/fate.h"
#include "societas/sim/life.h"
#include "societas/util/binary_io.h"

namespace societas {

class Simulation;

// The age of life, one chapter at a time. Between the commit and the first
// tool users the world is in Era::Ages: its settings are locked, its clock
// stands still at the last completed chapter, and it moves only when the player
// asks for the next one (CommandType::AdvanceAge). While it stands, the player
// may shape the planet with the tools the chapter allows (ages::tool_rule).
//
// One source of truth: every chapter's world is worked out from the `base`, the
// planet as it was at the commit, or at the end of the last chapter the player
// shaped. A journey nobody edits therefore ends in exactly the world that
// passing straight through gives (tests/sim/ages_test.cpp), however long it was
// watched, paused, saved or loaded on the way.
//
// Facts first, then distort:
// - Land plants and their roots break rock into soil, which speeds weathering
//   two- to fivefold and draws carbon dioxide out of the air. The ice age of
//   360 to 260 million years ago followed the first great forests.
//   Cold air also carries less water: ice ages were dry far from the ice.
// - Without a large moon a planet's tilt wanders, and its climate belts with it.
// Which of these a world meets, and whether it meets any, comes from running its
// own climate under each (plan_chapters). A world none of them would hurt has no
// chapter of hardship.

enum class PressureKind : int32_t { None = 0, Ice = 1, Drought = 2, Tilt = 3 };

namespace ages {
constexpr double kStepYears = 1.0e4;       // a settling step of the climate, as at the commit
constexpr int kSettleSteps = 6;            // steps a chapter's climate settles for, as at the commit
constexpr int kEditSteps = 12;             // after the player has shaped the land
constexpr int kPressureSteps = 12;         // under a pressure's changed air
constexpr double kPlantWeathering = 1.5;   // a fully green land weathers its rock this many times faster still
constexpr double kMinCo2Bar = 8.0e-5;      // plants starve below about this
constexpr double kPressureLoss = 0.10;     // a chapter of hardship takes at least this share of the land's plant growth
constexpr double kPressureIce = 0.07;      // an ice age lays ice over at least this much more of the land (and takes half that growth)
constexpr double kPressureDrought = 0.08;  // a dry age takes at least this much of the land's rain
constexpr double kPressureTilt = 0.05;     // a wandering tilt moves the climate belts, so what one land loses another gains
constexpr double kMinTiltSwing = 4.0;      // degrees the tilt must wander for its own chapter
constexpr double kGreenYears = 2.5e7;      // land is green this long after life reaches it
constexpr double kMinAshoreGap = 1.5e8;    // years left before the tool users, at least, once life is ashore,
constexpr double kMinRootsGap = 1.1e8;     // once the land is green,
constexpr double kMinPressureGap = 5.0e7;  // and after a hardship
// Once the player has shaped a chapter, what lay ahead still comes unless the land
// now says otherwise. Many worlds hold two places that are almost equally good, and
// a tie between them must not turn on a hill raised half a world away.
constexpr double kKeepsPlace = 0.9;        // a place stays the one while it is worth this share of the best
constexpr double kKeepsHardship = 1.25;    // a hardship foreseen goes, or a new one comes, only past its bounds by this factor
constexpr double kKeepsYears = 1.5e7;      // the tool users come when they would have, but for more than this
}  // namespace ages

// The planet that later chapters are worked out from (saved while in the ages).
struct AgesBase {
    double years = 0.0;
    double atmosphere_last = 0.0;
    double ocean_level_m = 0.0;
    std::vector<double> partial_bar;
    std::vector<uint8_t> climate;       // Climate::save, then Climate::save_circulation
    uint64_t circulation_due = 0;
    FateState fate;
    LifeState life;
    std::vector<Influence> influences;
    double dust_wm2 = 0.0;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, size_t cells);
};

// Where the journey stands (saved while in the ages).
struct AgesState {
    int32_t stage = 0;             // the completed chapter the world stands at (an index into EonHistory::chapters)
    int32_t edits = 0;             // the player's changes to this chapter that still stand
    bool shaped = false;           // an earlier chapter was shaped: what lies ahead is planned from history so far
    int32_t settling = 0;          // climate steps still to show after a change
    // What is planned from the base for the chapters still to come (EonPlan).
    double oxygen_bar = 0.0, end_years = 0.0, first_life_years = 0.0;
    int32_t first_life_cell = -1;
    Species species;
    std::string note;              // EonPlan::note
    double water_before_m = 0.0;   // FateState::water_added_m when the chapter began
    AgesBase base;
    std::vector<uint8_t> ground;   // per climate cell, 1 where the last plan found land
    // The chapter as it began, kept from its first change on, so that it can be
    // had back after a load too (empty while nothing has changed).
    std::vector<uint8_t> checkpoint;
    std::string refusal;           // why the last request to go on did nothing ("" when it did; not saved)
    PlacesKept drift;              // EonPlan::kept of the untouched chapter (while it is planned again; not saved)
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, size_t cells, size_t coarse_cells);
};

// What lies ahead if the world is left as it is now: worked out on a copy, by the
// same steps the journey itself takes, so what it says is what would happen.
struct AgesOutlook {
    bool ready = false;     // worked out
    bool valid = false;     // the journey can go on
    std::string reason;     // why not
    std::string note;       // something the player should know (the first people's place had to move)
    std::vector<Chapter> chapters;  // as they would be, completed ones included
    double green_before = 0.0, green_share = 0.0;  // land that can grow green, of all land: as the chapter began, and now
    std::vector<std::string> changes;  // what the player's changes do to what lies ahead, in words, the greatest first
};
AgesOutlook look_ahead(const std::vector<uint8_t> &world, double green_before_hint = -1.0);
// The share of the land (by area) where plants grow well enough to green it.
double green_share(const Simulation &sim);

// The tools of worldbuilding, as the ages see them.
enum class AgeTool : int32_t {
    Ground = 0, Path = 1, Area = 2, Influence = 3, Volcano = 4, Impact = 5, Endow = 6, GroundColour = 7,
    VolcanicAge = 8, Water = 9, Air = 10, Plates = 11, Moon = 12, Settings = 13, Passing = 14,
};
constexpr int32_t kAgeToolCount = 15;
const char *age_tool_id(AgeTool tool);

// Whether a tool may be used at a chapter, and in words why not, or what to know first.
struct ToolRule {
    bool allowed = false;
    int32_t limit = 0;     // Impact: the greatest severity allowed (ImpactPlan::severity)
    std::string text;
};
namespace ages {
ToolRule tool_rule(ChapterKind at, AgeTool tool);
// The tool a command belongs to; false for one that is no tool of worldbuilding.
bool tool_of(const Command &c, AgeTool &tool);
}  // namespace ages

// The chapters of a world whose eons are planned: which it has, where each
// belongs, and what the planet's own climate does to it. Pure, like plan_eons.
// `done` chapters (completed) are kept as they were. With them, what was foreseen
// (`was_ahead`, or else the simulation's own chapters) holds while the land allows it.
void plan_chapters(const Simulation &sim, EonPlan &plan, const std::vector<Chapter> *done = nullptr,
                   const std::vector<uint8_t> *done_survival = nullptr, const std::vector<Chapter> *was_ahead = nullptr);

const char *chapter_id(ChapterKind kind);

}  // namespace societas
