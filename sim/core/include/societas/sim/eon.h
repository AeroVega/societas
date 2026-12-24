#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/sim/commands.h"
#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

class Simulation;

// From worldbuilding to intelligent life (sprint 5). The game has two parts:
// in Part 1 the player builds a world; when they commit to it, the
// planet-scale settings lock, billions of years pass as a film of a few
// milestones, and Part 2 begins with the first tool-using species.
//
// Facts first, then distort (design notes). On Earth:
// - Life appeared within a few hundred million years of the first oceans
//   (by 3.7 to 4.1 billion years ago).
// - Oxygen built up in the air about 2.4 billion years ago (the Great
//   Oxidation Event), some 1.3 to 1.5 billion years after first life. The
//   oxygen came from cyanobacteria in sunlit shallow seas.
// - Plants came ashore about 470 million years ago, some 1.9 billion years
//   after oxygenation (an ozone layer needs oxygen), and greened the land
//   over the next 80 million years.
// - Stone tools appear about 3.3 million years ago, some 470 million years
//   after life came ashore, in East Africa's mosaic of forest and grassland
//   under strong climate swings.
// The game keeps those intervals as its baseline and bends them with the
// world the player built (decision log). The film's timing, camera and
// wording are presentation; the times, places and causes come from here.

// Between the two parts lie the ages of life (sim/ages.h), one chapter at a time.
enum class Era : int32_t { Worldbuilding = 0, Intelligence = 1, Ages = 2 };
constexpr int32_t kLastEra = 2;

namespace eon {
constexpr double kEarthOxygenAfterLifeYears = 1.4e9;
constexpr double kEarthAshoreAfterOxygenYears = 1.9e9;
constexpr double kEarthToolsAfterAshoreYears = 4.7e8;
constexpr double kEarthShelfShare = 0.075;    // sea under 200 m deep, of the whole sea (Earth: 7 to 8%)
constexpr double kShelfDepthM = 200.0;
constexpr double kOxygenPerNitrogen = 0.27;   // Earth: 0.21 bar against 0.78
constexpr double kMinGapYears = 1.0e8;        // a milestone after the commit comes at least this long after it
constexpr double kSeaWaveYears = 2.0e8;       // sea life spreads from the cradle over this long before oxygen builds up
// How fast life spreads, km per million years. Land plants greened Earth's
// continents in about 80 million years; deserts and ice slowed them, and
// spores and seeds crossed the sea slowly.
constexpr double kLandSpeedBase = 15.0;
constexpr double kLandSpeedFood = 100.0;  // more where plants grow well
constexpr double kIceSpeed = 8.0;
constexpr double kSeaCrossSpeed = 30.0;
constexpr double kSeaLifeSpeed = 100.0;
constexpr double kNeverMyr = 1.0e5;       // a region life never reached
// The species' homeland: the land it knows when it appears.
constexpr double kHomelandRadiusKm = 350.0;
// The dry plain beside it: the opportunity Part 2 starts with.
constexpr double kPlainMinKm = 120.0, kPlainMaxKm = 450.0;
constexpr double kGrainNeedMm = 550.0;  // a year's rain wild grain needs for a full harvest
constexpr double kPlainShare = 0.72;    // a dry plain gets at most this share of it in a normal year
// The need on the plain sits between its best normal year and its least wet
// year (sim/society.h: weather_factor), so watching alone brings a harvest in
// every wet year and never in a normal one (a logged distortion).
constexpr double kNeedOverNormalMin = 1.2, kNeedOverNormalMax = 1.45;
}  // namespace eon

// Whether land with this annual climate is forest for the eons' choice of the
// first tool users' homeland: the one biome rule (climate.h), like the rest of
// the game. Owner decision, Dec 7, 2026: the old closed-canopy test (1,000 mm
// at 5 C) is gone.
bool homeland_forest(double annual_temp_c, double annual_rain_mm);

// Potential plant growth (g of dry matter per m2 a year) from the annual mean
// temperature (C) and rainfall (mm): Lieth's Miami model (1975), the smaller
// of a temperature limit and a rain limit. Zero under an ice sheet.
double plant_growth(double annual_c, double annual_mm);
// The same as a 0 to 1 food index (2,000 g/m2 a year and more is 1).
double food_index(double annual_c, double annual_mm);

// One line of the lock list: what freezes when the player commits.
struct LockItem {
    std::string id;     // "terrain", "size", "star", "orbit", "day", "tilt", "moon", "water", "air"
    std::string name;   // "Continents and seas"
    std::string value;  // the setting now, in words
};
// The lock that covers a planet parameter (a kParam bit): every parameter
// has one, so nothing the player set stays editable unnoticed.
const char *lock_for_param(uint32_t param_bit);

// A condition the built world hands the later story, with its physical cause.
struct StorySeed {
    std::string id;     // "steady", "fertile", "barriers", "shelf", "cradle"
    std::string title;  // "A steady climate"
    std::string text;   // the cause and what it will shape
    bool advantage = true;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// What committing would lock and seed, and whether the world is ready.
struct CommitPreview {
    bool ready = false;
    std::string reason;  // why not, when not ready
    std::vector<LockItem> locks;
    std::vector<StorySeed> seeds;
    // Where the story begins: the player's chosen start, once made, and the
    // place the eons would pick if none is made (the picker begins there).
    bool start_chosen = false;
    Vec3 start{0.0, 0.0, 1.0};
    Vec3 suggested{0.0, 0.0, 1.0};
    bool has_suggested = false;
};
CommitPreview preview_commit(const Simulation &sim);

enum class MilestoneKind : int32_t { World = 0, FirstLife = 1, Oxygen = 2, LifeAshore = 3, ToolUsers = 4 };
constexpr int32_t kLastMilestoneKind = 4;

struct Milestone {
    MilestoneKind kind = MilestoneKind::World;
    double years = 0.0;         // the planet's age (the simulation clock)
    Vec3 place{0.0, 0.0, 1.0};  // where it happened (unit vector, core frame)
    bool planet_scale = false;  // the whole planet changed, not one place
    std::string title;          // "Life comes ashore"
    std::string where;          // "a warm coast at 12°N, 40°E"
    std::string cause;          // why then and why there
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// A chapter of the age of life (sim/ages.h): one point the planet reaches between
// the commit and the first tool users, where the journey can stop. The five
// milestones above are among them; a chapter also has the ground to fly over.
enum class ChapterKind : int32_t {
    World = 0, FirstLife = 1, Oxygen = 2, LifeAshore = 3, TakesRoot = 4, Pressure = 5, ToolUsers = 6
};
constexpr int32_t kLastChapterKind = 6;

struct Chapter {
    ChapterKind kind = ChapterKind::World;
    double years = 0.0;         // the planet's age when it is complete
    Vec3 place{0.0, 0.0, 1.0};  // where it is seen best
    Vec3 from{0.0, 0.0, 1.0};   // the way to it over the ground: the approach begins here
    Vec3 to{0.0, 0.0, 1.0};     // and goes on to here
    bool planet_scale = false;
    int32_t habitat = 0;        // the Biome at `place`
    int32_t detail = 0;         // FirstLife: 1 a shore, 0 deep vents; Pressure: a PressureKind
    double amount = 0.0;        // Pressure: the carbon dioxide at its height, bar
    double share = 0.0;         // TakesRoot: the green share of the land; Pressure: the growth lost
    double ice_share = 0.0;     // Pressure: the land under ice at its height
    std::string title, where, cause;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// What a hard world asks of its first people (told where they are named). A world's
// hardships (sim/hardships.h) are read at the commit; each one that reads at
// least film::kDominantScore across the land the people will know is told on its
// own, with the place the survey found it and the survey's own cause.
namespace film {
constexpr double kDominantScore = 0.45;  // the same line the start's "it asks of them" uses
// Volcanic risk reads as the share of the land the people could choose from that
// lies inside a recorded lava province's reach, or near the plates' volcanoes and
// active edges, so it sits on a far smaller scale. Restless Ground: an Earth-like
// world's ordinary plate edges read about 0.018 to 0.028 (eight seeds) and the same
// worlds with six lava provinces 0.046 to 0.072, so the line sits between.
constexpr double kVolcanicLine = 0.036;
constexpr int kMaxBeats = 3;             // however hard the world, at most three are told
}  // namespace film

struct FilmBeat {
    int32_t hardship = 0;       // a Hardship (sim/hardships.h)
    int32_t feature = 0;        // which cause the survey found there
    double score = 0.0;         // the stage reading, 0 to 1
    Vec3 place{0.0, 0.0, 1.0};  // where the survey found it at its strongest
    std::string title;          // "A desert between peoples"
    std::string where;          // the survey's region and coordinates
    std::string cause;          // the survey's cause, then what it asks of the people
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// The film's closing summary: the Part 1 dials, each with the story behind it.
struct FilmDial {
    std::string name;   // "Ease", "Steadiness", "Time", "The start"
    double value = 0.0; // 0 to 1; for Time, the years
    std::string story;  // what in the world made it so
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

struct FilmPlan {
    std::vector<FilmBeat> beats;  // the dominant hardships, hardest first
    std::vector<FilmDial> dials;  // Ease, Steadiness, Time, The start
    double time_years = 0.0;      // from the commit to the first tool users (the hardship curve)
    std::string choice_title;     // one result of a Part 1 choice at the start (empty: none the simulation supports)
    std::string choice_text;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// The history from the commit to the first tool users (saved).
struct EonHistory {
    double commit_years = -1.0;     // when the player committed (-1: not yet)
    std::vector<Milestone> milestones;  // in time order, World first, ToolUsers last
    FilmPlan film;                      // what the film dwells on (the hard world's film)
    std::vector<StorySeed> seeds;       // as they stood at the commit
    // When life reached each climate (coarse) cell, million years of the
    // planet's age; kNeverMyr where it never did. Sea cells: sea life,
    // which shows once oxygen builds; land cells: life ashore.
    std::vector<float> arrival_myr;
    double oxygen_years = 0.0;          // when oxygen built up
    double shelf_share = 0.0;           // the sunlit shelf's share of the sea, which set its pace
    double pressure_before_bar = 0.0;   // the air's pressure before oxygen
    double pressure_after_bar = 0.0;
    // The ages of life (version 54; empty in worlds that passed through before it).
    std::vector<Chapter> chapters;      // in time order, World first, ToolUsers last
    // At the height of the hardship, per climate cell: the share of its plant
    // growth that survives (0 to 127), plus 128 under ice. Empty without one.
    std::vector<uint8_t> survival;
    bool committed() const { return commit_years >= 0.0; }
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, size_t coarse_cells, uint32_t version);
};

// A circumstance the species inherits, with its physical cause.
struct Circumstance {
    std::string id;     // "food", "mosaic", "coast", "seasons", "plain", "barrier", "steady", "hand"
    std::string title;
    std::string text;
    bool advantage = true;
    bool your_choice = false;  // the line names a choice the player made
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// The first tool-using species (saved).
struct Species {
    double emerged_years = -1.0;
    int32_t origin_cell = -1;  // a fine cell
    Vec3 origin{0.0, 0.0, 1.0};
    std::string name;          // empty until the player names it
    double region_km = eon::kHomelandRadiusKm;
    std::vector<Circumstance> circumstances;
    // The opportunity: a dry plain where wild grain grows thin.
    int32_t plain_cell = -1;
    Vec3 plain{0.0, 0.0, 1.0};
    double plain_rain_mm = 0.0;  // a normal year's rain there
    double grain_need_mm = eon::kGrainNeedMm;
    std::string plain_where;     // "a dry plain 230 km to the east"
    // Where the story begins (sim/start.h): the origin is the player's choice,
    // or, when none was made, the eons' own pick.
    bool start_chosen = false;       // the player chose the origin
    double start_difficulty = 0.0;   // the hardship survey's reading of its 1,500 km reach (0 to 1)
    std::string start_kind;          // "high desert", "river valley", "polar coast"
    bool present() const { return emerged_years >= 0.0; }
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, size_t fine_cells);
};

// The plan for the eons, worked out from the world as it is now: pure, so
// the same world and seed always give the same history.
// How good each place foreseen is beside the best there is now, when the eons are
// planned again on land the player has shaped (1 = none better).
struct PlacesKept {
    double landing = 1.0, home = 1.0, roots = 1.0, hardship = 1.0;
};
struct EonPlan {
    bool valid = false;
    std::string reason;
    EonHistory history;
    Species species;
    double first_life_years = 0.0;
    int32_t first_life_cell = -1;
    double end_years = 0.0;
    double oxygen_bar = 0.0;
    std::string note;  // the first people's place had to move, and why ("" otherwise)
    PlacesKept kept;
};
// The brush strokes of a command log that still stand after its undos and redos.
std::vector<const Command *> standing_brushes(const std::vector<RecordedCommand> &log);
// With `suggest`, a start the player chose is ignored: the plan's origin is the
// eons' own pick (moved to the nearest place that passes the start floor), which
// is where the picker begins.
// In the ages (Era::Ages), once the player has shaped a chapter, the plan keeps
// everything that has already happened and works out only what is still to come.
EonPlan plan_eons(const Simulation &sim, bool suggest = false);

// Words for places, times and amounts.
std::string place_text(const Vec3 &dir);            // "12°N, 40°E"
std::string bearing_text(const Vec3 &from, const Vec3 &to);  // "east", "north-west"
std::string years_text(double years);               // "3.9 billion years", "620 million years"
std::string thousands(double v);                    // "1,240"
// A count and its noun, agreeing: "1 community", "1,240 communities". `many` is needed only where "s" won't do.
std::string counted(double n, const std::string &one, const std::string &many = "");

}  // namespace societas
