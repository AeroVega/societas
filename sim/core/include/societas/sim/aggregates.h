#pragma once
// Simulation Pace, path 3: regions far from the player's view are simulated as
// aggregates (docs/sprints/simulation-pace.md).
//
// The world is divided into regions (SocietyWorld::regions(), about 220 km
// across on an Earth-sized planet). A region whose centre lies beyond what the
// screen shows (or, close in, kNearMinKm from the point the camera looks at;
// zoomed far out, kMaxReachKm and a margin),
// where nothing has happened lately, is simulated as one population with one
// economy: its villages stay where they are, keep their people, stores,
// practices, peoples and contacts, and live each season on what their land
// gives in a normal season. At the harvest, food moves between the villages of
// a region and from regions with food to spare to hungry neighbouring regions.
// Crowded or hungry villages found new ones by the same rules as in full; a
// village founded in an aggregate region starts as its parent lives. They trade
// by no new routes and speak no voices; famine there still enters the record,
// and the challenges still count them. When the view comes near, or an event
// lands there, the region is simulated in full again, its villages as they were.
//
// With no view set (tests, scripted runs) every region is simulated in full.
#include <algorithm>
#include <cstdint>
#include <vector>

#include "societas/util/vec3.h"

namespace societas {

class SocietyWorld;
struct Society;
struct Group;

namespace aggregates {

// How near the view a region stays in full follows the zoom: as far as the
// screen reaches over the ground (to kMaxReachKm at most), and a margin, never
// less than kNearMinKm.
constexpr double kNearMinKm = 400.0;   // a region whose centre is this near the view is in full, however close the camera
constexpr double kMarginKm = 150.0;    // beyond the screen's reach (a region's centre past the edge can hold villages on it)
constexpr double kEdgeKm = 200.0;      // and one this much farther becomes an aggregate (between: as it was)
constexpr double kMaxReachKm = 1000.0; // the screen's reach counts to this far (zoomed out further, the land
                                       // beyond lives as aggregates, still drawn where it is)

// How near the view a region is in full, for the screen's reach (km).
inline double near_km_for(double reach_km) {
    return kNearMinKm > std::min(reach_km, kMaxReachKm) + kMarginKm ? kNearMinKm : std::min(reach_km, kMaxReachKm) + kMarginKm;
}
constexpr double kWakeYears = 20.0;    // an event in a region keeps it in full this long
constexpr double kPoolShare = 0.5;     // at the harvest, the share of each village's gap to its region's
                                       // stores a person that trade within the region closes
constexpr double kSpareYears = 1.0;    // a region's stores beyond this many years a person are spare
constexpr double kLeanYears = 0.3;     // a region below this many years a person looks to its neighbours
constexpr double kNeighbourShare = 0.25;  // of its spare stores, the share a region sends hungry neighbours a year
constexpr double kNeighbourLoss = 0.25;   // and the share lost on the way
constexpr double kFamineDeaths = 0.02;    // a region that loses this share of its people to hunger in a year is told of
constexpr double kFamineGapYears = 10.0;  // and at most once in this many years

}  // namespace aggregates

// The regions' state: not saved (a loaded game sets its view again, and an
// aggregate's villages are whole villages, saved as any other).
struct Aggregates {
    bool view_set = false;
    Vec3 view{};                       // the point the camera looks at (unit vector)
    double near_km = aggregates::kNearMinKm;       // regions whose centres are this near the view are in full
    std::vector<uint8_t> merged;       // per region: simulated as an aggregate now
    std::vector<double> awake_until;   // per region: an event keeps it in full until then (years)
    std::vector<double> famine_told;   // per region: when famine there was last told (years)
    std::vector<double> year_dead;     // per region: died of hunger this year (people)
    std::vector<Vec3> events;          // where events landed since the last season (woken by update)
    bool any = false;                  // any region is an aggregate now
};

namespace aggregates {

// The player's view (on: false clears it, and every region is in full again):
// the point the camera looks at, and how far over the ground the screen
// reaches from it (km; 0 for a close view). Regions near the view are in full at once.
void set_view(Society &s, const SocietyWorld &world, bool on, const Vec3 &view, double reach_km = 0.0);
// Whether a record of this kind is an event that wakes its region: the ground
// moving, war, and the player's own works.
bool wakes(int32_t record_kind);
// An event at a place: the region there is in full for kWakeYears.
void wake(Society &s, const SocietyWorld &world, const Vec3 &where, double now);
// Which regions are aggregates this season; marks each group (Group::merged).
// Returns true when a village became part of an aggregate or came back in full (the
// trade network is then worked out again).
bool update(Society &s, const SocietyWorld &world, double now);
// Whether the region of a place is an aggregate now.
bool merged_at(const Society &s, const SocietyWorld &world, const Vec3 &where);

}  // namespace aggregates
}  // namespace societas
