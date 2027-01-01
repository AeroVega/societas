#pragma once
#include <cstdint>

#include "societas/sim/storm_lore.h"

namespace societas {

struct Group;
struct Society;

// What a village's people are living through, for the view that shows it in their streets
// (game/scripts/town_activity_view.gd, docs/street-life.md). Derived from the saved state every time and
// never saved: the same world always reads the same, before a save and after it. It changes nothing.
namespace street {

enum class Condition : int32_t {
    Ordinary = 0,  // nothing out of the common: the day's work
    Thriving = 1,  // long well fed, a good year ahead, and trade in their hands
    Lean = 2,      // hunger now, or a warning of it
    Struck = 3,    // a flood, a storm or raiders, in the last season
    Mending = 4,   // the blow or the hunger is past, and what it cost isn't made good
};
constexpr int kConditions = 5;

enum class Cause : int32_t { None = 0, Drought = 1, Flood = 2, Cold = 3, Crowding = 4, Storm = 5, Raid = 6, Hunger = 7 };

// A season, in the shares of a year the simulation steps by.
constexpr double kFreshYears = 0.25;
constexpr double kMendYears = storm_lore::kRepairYears;  // a blow's repairs go on this long
constexpr double kHighRiver = 1.5;      // above this the river soaks stores (society.cpp, simulate_season)
constexpr double kFloodRiver = 2.0;     // a flood: it soaks an eighth of the stores and more
constexpr double kTopRiver = 3.0;       // and here it takes the most
constexpr double kFloodLoss = 0.05;     // the share of a year's crop lost to water that still shows after it falls
constexpr double kAteShort = 0.95;      // a last year eaten below this isn't recovered from
constexpr int kThriveSeasons = 8;       // two years without a hungry season
// Being fed is the common lot (three villages in four, in grown worlds), so plenty alone isn't thriving: goods
// pass through their hands as well, as they do in about one village in four.
constexpr double kThriveFood = 1.6;     // the year ahead this well provided (1: a year's need)
constexpr double kThriveTrade = 0.4;    // and this much traded a head a year (Group::trade_avg)

struct Reading {
    Condition condition = Condition::Ordinary;
    Cause cause = Cause::None;
    double strength = 0.0;        // 0 to 1, how hard the condition presses
    double since_years = -1.0;    // years since the blow (Struck and Mending by a storm or raid), or -1
    // What else holds, told beside the condition and never in place of it.
    bool short_of_food = false;   // hunger, or a warning of it
    bool hungry = false;          // rations are cut now (society::kCrisisHunger)
    bool dry = false;             // the last season's rain or river fell well short
    double high_water = 0.0;      // 0 to 1: how far the river stands over the flood ground they live on
    bool harvest = false;         // farmers, in the season that brings the crop in, with a crop standing
    double crop = 0.0;            // that crop against a normal one
};

// `on_river`: a river runs by their home (Snapshot::river_homes). `now_years`: the era's.
Reading read(const Society &s, const Group &g, bool on_river, double now_years);

// Which of a village's homes the wind opened, for the view that draws them so (town_dresser.gd). It holds whatever
// else the village is going through: the hungry have holes in their roofs too. The simulation knows how hard the
// wind blew and what they build of, not which homes: the view picks them by `storm`, the same ones every time.
struct StormHomes {
    double share = 0.0;   // of the homes, 0 when none show it
    int32_t season = 0;   // seasons since, 0 to 3: how far the repairs have come
    uint32_t storm = 0;
};
StormHomes storm_homes(const Society &s, const Group &g, double now_years);

}  // namespace street
}  // namespace societas
