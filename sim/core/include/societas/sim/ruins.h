#pragma once
#include <cstdint>
#include <string>

#include "societas/sim/society.h"

namespace societas {

// Ruins That Remain: how a place the simulation ended is kept, and how it
// wears. A ruin is a Mark (sim/peoples.h): evidence only, never a reward.
//
// Ways a place ends, and which become ruins (docs/sprints/ruins-that-remain-plan.md):
// a raid that burns a village (Burned; Abandoned too when the survivors,
// left with nothing stored, flee), a war front that leaves a village
// (burned, then left), and a flood the people remember (the village moves
// above the flood line: the old riverbank site). Band camps, hunger
// emigration (the place stays) and a moved river (the land changes, no
// village is emptied) leave no ruin.
//
// The rule is pure: years since the ending, what the walls were made of and
// how fast the land reclaims them give a stage and the progress within it.
// Timber rots fastest, then daub; mud brick slumps fast in the wet and keeps
// for centuries in the dry; stone lasts longest. What outlasts houses (roads,
// banks, terraces, canal beds, landings, a palisade's line) follows the same
// rule on longer spans.
namespace ruins {

constexpr int kMaxRuins = 384;  // marks kept (ruins_test.cpp measures what each costs)

enum Stage : int32_t { kFresh = 0, kWeathered = 1, kOvergrown = 2, kMound = 3, kTrace = 4 };

// What a place had that outlasts its houses (Mark::works bits).
enum Works : uint32_t {
    kRoad = 1,        // a road or route bed: a trade link ran from the place
    kFields = 2,      // fields and field banks (farmers)
    kTerraces = 4,    // terraces: farmers on high land
    kCanal = 8,       // canal and flood-bank beds
    kLanding = 16,    // a landing or harbour: a river or sea link ended here
    kPalisade = 32,   // a palisade line, or a stone wall (stone-built villages)
};
constexpr uint32_t kAllWorks = 63;
constexpr double kTerraceHeightM = 600.0;  // farming above this height is terraced

struct StageAt {
    Stage stage = kFresh;
    float t = 0.0f;     // progress within the stage, 0 to 1 (a Trace at 1 is gone)
    bool gone = false;  // past the end of its Trace: nothing of it is left to see
};

// Wall materials as look::Wall: 0 daub, 1 timber, 2 mudbrick, 3 stone.
StageAt ruin_stage(double years_since, int material, double reclaim);
StageAt works_stage(double years_since, double reclaim);
// 0 (dry basin, cold and low) to 1 (warm wet forest), from the cell's normals.
double reclaim_of(double rain_mm, double temp_c);
// The years until it reaches `stage` (the stage's start); for views and tests.
double stage_starts(int material, double reclaim, Stage stage);
double works_stage_starts(double reclaim, Stage stage);

// Nothing of the houses or the works is left to see.
bool ruin_gone(const Mark &m, double now);
// What is left, in words.
std::string ruin_left(const Mark &m, double now);
const char *material_name(int material);
// Houses a place of this level and size had (mirrors the map's residential count).
int homes_for(int level, double population, bool foragers);

// Eviction order when over the cap: lower goes first. Raid and war ruins before
// flood sites; a site tied to a story last.
int importance(const Mark &m);
// Adds a mark; over kMaxRuins, the least important and oldest go.
void add_mark(Society &s, Mark m);
// Once a year: marks that have worn away go, the cap holds, and a later
// village on a ruin's cell or beside it is noted on it.
void age_marks(Society &s, const HexGrid &grid, double now);

}  // namespace ruins
}  // namespace societas
