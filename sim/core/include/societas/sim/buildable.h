#pragma once
#include <vector>

#include "societas/sim/town_plan.h"

namespace societas {

// What ground can carry, and the one place that says so: where a place has room to stand, how steep a street,
// a road or a path to the water may be, and how a river must run. The sites of places, the roads between them,
// the harbours and the survey that checks the finished world (SimCore::survey_ground) all ask here.
//
// Every slope here is rise over run on the ground AS DRAWN close up: its heights times kCloseRelief, which is 1, the
// land's true shape. Until 2027 it was 12, while houses, streets and boats were drawn at their own size, so a real
// slope of 3% was a climb of 36% for anything that stood on it. The number stays, and every rule reads it, so that
// land drawn at another scale would again be judged as the eye sees it.
namespace buildable {
constexpr double kCloseRelief = 1.0;  // RegionView.EXAGGERATION

constexpr double kHomeGrade = town_plan::kMaxPlotGrade;      // a house, levelled on its plinth
constexpr double kStreetGrade = town_plan::kMaxStreetGrade;  // a street of a place
constexpr double kRoadGrade = 0.30;      // a road between places is meant to stay under this
constexpr double kRoadMostGrade = 0.50;  // and steeper than this it is a path no cart can use
constexpr double kShoreGrade = 0.30;     // behind a quay, over its first kShoreBackM
constexpr double kShoreBackM = 90.0;

constexpr double kGridM = 24.0;  // the ground is read on a grid this fine, as the town plans read it

// The ground a place can grow over from its square: dry, gentle enough for houses, and reached over ground a
// street can climb. Ground across a ravine or up a wall is not its ground, however level it is.
struct Footprint {
    double open_m2 = 0.0;    // what can be built on, counted no further than `enough_m2`
    double looked_m2 = 0.0;  // all the ground that was looked at
    double reach_m = 0.0;    // the farthest of it from the square
};
Footprint footprint(const TownGround &ground, double reach_m, double enough_m2);

// The ground the main place of a district should have to grow over, and an outlying place. They do not depend on how
// many live there: a site is chosen once, for a village and for the town it may become.
constexpr double kTownRoomM2 = 120000.0, kTownReachM = 420.0;
constexpr double kHamletRoomM2 = 10000.0, kHamletReachM = 200.0;

// A way over the ground, as its heights (metres, as drawn) at even steps along it.
struct WayGrade {
    double steepest = 0.0;
    double steep_m = 0.0;     // of its length, over kRoadGrade
    double too_steep_m = 0.0; // and over kRoadMostGrade
};
WayGrade grade_of(const std::vector<double> &heights_m, double step_m);

// How far water running along `heights_m` would have to climb: the greatest rise above the lowest it has been.
// 0 for a river. `at` is where the climb ends.
double uphill(const std::vector<double> &heights_m, int *at = nullptr);

}  // namespace buildable
}  // namespace societas
