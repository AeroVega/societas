#pragma once
#include <atomic>
#include <cstdint>
#include <vector>

namespace societas {

// The streets and plots of a place, grown from the ground it stands on.
//
// A plan is laid out once, from what never changes: the site, its land and its water. Streets run out
// from the first square, along the river or the shore where there is one and along the slope elsewhere;
// lanes leave them; plots line both sides. Every street and plot has its age, how far the place must
// have grown before anyone builds there, so a place of N plots is always the oldest N of the same plan:
// growth only adds, a place that shrinks empties from its youngest plots, and the first village stays
// readable in the middle of the city it became. Nothing here knows the date, the routes of the day or
// the camera.
//
// Units are metres east (x) and north (y) of the site. The plan holds no buildings: the view chooses
// them for each plot from the people who live there.
namespace town_plan {
constexpr double kSquare = 25.0;         // the open ground kept round the first well, for good
constexpr double kStep = 15.0;           // a street is laid (and lined with plots) in steps this long
constexpr double kPlotWidth = 11.0;      // a home plot along its street
constexpr double kPlotDepth = 13.0;
constexpr double kYardWidth = 25.0;      // a yard: a barn, a pen, a workshop and its ground
constexpr double kYardDepth = 24.0;
constexpr double kCompoundWidth = 48.0;  // a compound: the ground of one large work (a hall, a mill, a mine)
constexpr double kCompoundDepth = 42.0;
constexpr double kStreetHalf = 3.2;      // from the middle of a street to the plots on it
constexpr double kMaxStreetGrade = 0.30; // steeper ground (as drawn) carries no street
constexpr double kMaxPlotGrade = 0.26;   // and no plot (PlacesView.PLINTH_MAX_GRADE keeps a little under it)
constexpr double kStreetDry = 11.0;      // a street keeps this far from the water's edge
constexpr double kPlotDry = 14.0;        // and a plot's middle this far
constexpr double kInfill = 130.0;        // a gap along a street is built on once the place has spread this much farther
constexpr double kCloseUp = 300.0;       // the older a place, the slower its streets reach out: it closes up behind them
constexpr double kLaterLane = 170.0;     // a lane is cut through between two older ones after this
constexpr double kBackland = 260.0;      // and the ground behind the houses is built on after this
constexpr double kFill = 330.0;          // what room is left along an old street is found and built on after this
constexpr int kMostPlots = 2600;
}  // namespace town_plan

enum class Waterfront : int32_t { None = 0, River = 1, Shore = 2 };

// The ground round a site, as drawn close up.
struct TownGround {
    virtual ~TownGround() = default;
    virtual double height_m(double x, double y) const = 0;  // above the sea
    virtual double water_m(double x, double y) const = 0;   // to the nearest water's edge; below 0 in the water
};

struct TownSite {
    uint64_t seed = 0;  // the planet's
    int32_t id = 0;     // the place's own
    Waterfront front = Waterfront::None;
    double to_water_x = 0.0, to_water_y = 1.0;  // a unit vector toward its water
};

enum class PlotKind : uint8_t { Home = 0, Infill = 1, Backland = 2, Yard = 3, Compound = 4 };

struct TownPlot {
    float x = 0, y = 0;    // its middle
    float face = 0;        // the bearing its door faces, radians from east toward north
    float age = 0;
    PlotKind kind = PlotKind::Home;
    bool on_square = false;   // it looks onto the square
    bool on_main = false;     // on one of the first streets
    bool by_water = false;    // a street's width or two from the water
    float water_m = 0;        // from its middle to the water
    int32_t serial = 0;       // its own number in the plan, for choices that stay with it
    float since = 0;          // infill and backland: the age its ground was taken in, as a close, until it is built on
};

struct StreetNode {
    float x = 0, y = 0, age = 0;
};

struct TownStreet {
    std::vector<StreetNode> nodes;  // ages rise along it
    int32_t rank = 0;               // 0 a first street, 1 a street, 2 a lane
};

struct TownPlan {
    std::vector<TownPlot> homes;    // homes, infill and backland together, oldest first
    std::vector<TownPlot> yards;    // oldest first
    std::vector<TownPlot> compounds;  // oldest first; the first few stand at a village's edge, inside the town it becomes
    // The ground kept for infill and backland, by serial: a garden or a paddock from `since` until its age,
    // when it is built on or a lane is cut through it.
    std::vector<TownPlot> closes;
    std::vector<TownStreet> streets;
    bool has_landing = false;
    float landing_x = 0, landing_y = 0;  // where the first street down to the water ends
    float landing_age = 0;
    float landing_water_m = 0;  // from there to the water's edge
    // The age of a place with this many homes: its streets, yards and compounds up to it exist.
    float age_of(int homes_built) const;
};

// Lays out at least `homes` home plots, if the ground has room for them (never more than kMostPlots).
// A larger `homes` gives the same plan with more of it.
// A cancelled presentation request returns an empty plan. Keep the flag set
// until the caller has discarded the result and joined all its workers.
TownPlan plan_town(const TownSite &site, const TownGround &ground, int homes, const std::atomic<bool> *cancel = nullptr);

// The home plots the people of one place live on: a household each in a hamlet or a village, and more
// to a roof as a town grows dense.
int home_plots(double people);

}  // namespace societas
