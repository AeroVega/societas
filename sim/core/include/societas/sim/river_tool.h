#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/hydrology/drainage.h"
#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

class SocietyWorld;
struct Society;
struct Species;

// The first power over the land of the early-intelligence era (sprint 7;
// design notes, "Powers scale with the timescale"): nudge a river into a
// new channel. The player points at land beside a river; the river breaks
// out of its bed at its nearest point, cuts a channel through the pointed
// land, and from there follows the land's own slope. The old course below
// the break dries until the new one rejoins it; the new course gets a
// floodplain that can be farmed, and that floods in wet years.
//
// Facts first: rivers change course by avulsion, breaking out in a flood
// toward lower ground (the Yellow River moved its mouth by hundreds of
// kilometres more than once; the Mississippi would take the Atchafalaya's
// course if it were let). A new channel follows the land's slope; it cannot
// climb a ridge. People who farmed the old bed lose their water.
// The tool index the view arms the river tool with (0 and 1 are rain and clear skies).
constexpr int kRiverToolIndex = 2;

namespace rivers {
constexpr double kCost = 40.0;           // mana (rain costs 10)
constexpr int kReachCells = 3;           // the new channel is at most this long: three cells, about 85 km
constexpr double kMaxClimbM = 150.0;     // it can cut through a rise this high above the river's water, not a range
constexpr double kMinFlowKm3 = 4.0;      // only rivers this big can be moved (the ones drawn on the land)
constexpr double kTraceYears = 300.0;    // trouble on the old or new course this long after is traced back to the move
}  // namespace rivers

// What moving a river would do, worked out before it is paid for.
struct RiverPlan {
    bool valid = false;
    std::string reason;                  // why it can't be done here
    int32_t from = -1;                   // the river cell where it breaks out
    int32_t target = -1;                 // the land pointed at
    std::vector<int32_t> channel;        // the channel cut, after the break, to the target
    std::vector<int32_t> new_course;     // the river's new way, from the break down to the sea or where it rejoins
    std::vector<int32_t> old_course;     // the old bed below the break that would dry
    std::vector<Diversion> diversions;
    double flow_km3 = 0.0;
    double cost = rivers::kCost;
    bool affordable = false;
    double watered = 0.0;                // people the new floodplain could feed (land no one farms yet included)
    double dried = 0.0;                  // people the old floodplain fed
    struct Effect {
        int32_t group = -1;
        std::string place;
        double people = 0.0;
        double before = 0.0, after = 0.0;  // what their land feeds in a normal year (people)
    };
    std::vector<Effect> effects;
    std::string summary;
};

// A river moved: where, when, and the land it dried and watered, so later
// trouble there can be traced back to it.
struct RiverMove {
    int32_t id = 0;
    double years = 0.0;
    int32_t record = -1;
    int32_t from = -1, target = -1;
    double flow_km3 = 0.0;
    std::vector<int32_t> dried, watered;  // cells of the old bed and of the new course
    std::vector<int32_t> losers, gainers; // groups whose land lost (or gained) food for many people
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

RiverPlan plan_river(const Society &s, SocietyWorld &world, const Vec3 &target);
// Pays and records the move and sets its diversions. The world's drainage
// must then be rebuilt from `s.diversions` and `river_moved` called.
bool move_river(Society &s, SocietyWorld &world, const Species &species, const RiverPlan &plan, double now_years);
// After the rebuild: the people's outlooks under the new rivers.
void river_moved(Society &s, SocietyWorld &world, const Species &species, double now_years);

}  // namespace societas
