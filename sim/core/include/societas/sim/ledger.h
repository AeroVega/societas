#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "societas/grid/hex_grid.h"

namespace societas {

struct Society;
struct Species;

// A Ledger for a Growing World: what the player reads about a society that
// covers a continent. Part 2's own map views (one value per cell, drawn as an
// equirectangular picture), the ledger's rows (peoples, places, trade routes,
// knowledge), the yearly samples its growth columns compare against, and the
// places and peoples the player follows. Everything here reads the society;
// nothing changes its rules. The view asks for it off Godot's main thread.
namespace ledger {

// The society views, in the order of the view bar.
enum class View : int32_t {
    Population = 0,    // people per cell, on a log scale
    Peoples = 1,       // whose land it is, mixed land and borders
    Settlements = 2,   // each place's rank, out to a ring that grows with it
    Trade = 3,         // the goods carried through each cell a year, and the good most carried
    Food = 4,          // months of food ahead, and hunger
    Capabilities = 5,  // how many capabilities a place uses, and its latest
    Beliefs = 6,       // a people's strongest belief
    Speech = 7,        // speech families: peoples who still understand each other
    Conflict = 8,      // war fronts, raids and the threat of them
    Crops = 9,         // Living Resources: where each wild ancestor grows, and the crop and herd each place lives by
};
constexpr int kViews = 10;
const char *view_name(View v);  // "Population", "Peoples", ...

// Four bytes a cell, in the grid's cell order. A is 255 where the view has
// something to say. R, G and B by view:
//   Population    R log people per cell (log1p(people) / log1p(50,000)); G 255 on a place's own cells
//   Peoples       R 255 on a border cell; G people code; B second people's code (mixed land)
//   Settlements   R rank + 1 (1 farmsteads to 6 great city); G people code; B nearness to the place (255 on it)
//   Trade         R log goods a year (log1p / log1p(kTradeFull)); G the good most carried + 1; B 255 where by sea
//   Food          R months of food ahead / 24 (255 at two years or more); B hunger; G 255 on a place's own cells
//   Capabilities  R sqrt(capabilities in use / kPractices); G the latest taken up + 1 (0 none)
//   Beliefs       R strength of the strongest belief; G the belief + 1 (0 none held)
//   Speech        R 255 on a border between families; G family code
//   Conflict      R war (255 on land fought over); G raids (fading over kRaidYears); B the threat of a raid
//   Crops         R the wild kinds growing there (bit per living::kind, anywhere on the planet); G the crop
//                 lived by + 1 (0 none); B the herd kept + 1 (0 none); over a place's land out to two cells
// A people code is id % 254 + 1, as texture H's.
std::vector<uint8_t> cells(const Society &s, const HexGrid &grid, const std::vector<int32_t> &levels, View v);
constexpr double kTradeFull = 2000.0;   // goods a year at full strength on the trade view
constexpr double kRaidYears = 60.0;     // a raid fades from the conflict view over this long
constexpr int kSpreadSteps = 4;         // cells a place's value reaches over its people's land
uint8_t people_code(int32_t people);

// Each pixel's cell for an equirectangular picture (longitude -180 to 180
// across, latitude 90 to -90 down: the hardship maps' frame), cached per grid
// level and size. Shared with the knowledge view.
std::shared_ptr<const std::vector<int32_t>> map_cells(const HexGrid &grid, int width, int height);
// The picture of `cells` (four bytes a pixel).
std::vector<uint8_t> map(const std::vector<uint8_t> &cell_bytes, const HexGrid &grid, int width, int height);

// Speech families: peoples whose speech has not parted (culture::kParted),
// joined through each other. Returns each people's family as the smallest
// people id in it, in the order of Society::peoples.
std::vector<int32_t> speech_families(const Society &s, double now_years);

// --- The yearly samples (derived, not saved) -----------------------------------------------

// Each group's and people's population at the end of a year, for growth
// columns. Kept for kPastYears years; a loaded game starts with none.
struct PastYear {
    double years = 0.0;
    std::vector<int32_t> group_ids;   // increasing, as Society::groups
    std::vector<float> group_people;
    std::vector<int32_t> people_ids;
    std::vector<float> people_people;
};
constexpr size_t kPastYears = 11;      // growth over ten years
void remember_year(Society &s, double years);
// Growth of a group or a people since the oldest sample within kPastYears
// (a share: 0.1 is 10% more), and the years it covers; years 0 when unknown.
struct Growth {
    double share = 0.0;
    double years = 0.0;
};
Growth group_growth(const Society &s, int32_t id, double people_now);
Growth people_growth(const Society &s, int32_t id, double people_now);

// --- Followed places and peoples (saved) ---------------------------------------------------

enum class FollowKind : int32_t { People = 0, Place = 1 };
constexpr int32_t kLastFollowKind = 1;
struct Follow {
    FollowKind kind = FollowKind::People;
    int32_t id = -1;
};
constexpr size_t kMaxFollows = 24;
// Adds (on) or removes a follow; false when nothing changed (already there,
// not there, the list full, or no such place or people).
bool follow(Society &s, FollowKind kind, int32_t id, bool on);
bool follows(const Society &s, FollowKind kind, int32_t id);

// --- The ledger's rows ---------------------------------------------------------------------

struct PeopleRow {
    int32_t id = -1;
    std::string name;
    double population = 0.0;
    Growth growth;
    int32_t camps = 0, villages = 0, towns = 0, cities = 0;  // bands and herders' camps; villages and below
    int32_t way = 0;              // LifeWay
    int32_t polity = 0;           // culture::Polity
    int32_t belief = -1;          // the strongest held belief, or -1
    int32_t trading = 0, raiding = 0, at_war = 0;  // peoples in contact of each kind (current contacts)
    double hungry = 0.0;          // the share of their people in hungry places
    int32_t newest = -1;          // the capability they took up last, or -1
    double newest_years = -1.0;
    int32_t capabilities = 0;     // capabilities they use (PeopleCulture::practice_since)
    int32_t largest = -1;         // their largest place (a group id)
    int32_t heart = -1;           // its cell
    int32_t family = -1;          // speech family (smallest people id in it)
};

struct PlaceRow {
    int32_t id = -1;
    std::string name;
    int32_t people = -1;
    int32_t way = 0;              // Way
    bool mobile = false;          // a band or a herders' camp
    int32_t rank = 0;             // SettlementLevel
    int32_t cell = -1;
    double population = 0.0;
    Growth growth;
    double food_year = 1.0;       // food for the year ahead, as a share of the need
    double hunger = 0.0;
    int32_t trouble = 0;          // 0 none, 1 warned, 2 in crisis, 3 at war, 4 raided lately
    int32_t capabilities = 0;     // capabilities in use
    double trade = 0.0;           // goods in and out a year along its open routes
};

struct RouteRow {
    int32_t from = -1, to = -1;   // group ids
    uint32_t goods = 0;           // bit per economy good carried
    int32_t main_good = -1;       // the good most carried
    double carried = 0.0;         // arrived in the last full year, all goods
    double days = 0.0;
    bool sea = false;
    int32_t routes = 0;           // open routes between the two
    int32_t from_cell = -1, to_cell = -1;
};

struct KnowledgeRow {
    int32_t practice = 0;
    int32_t places = 0;           // places that have ever had it
    int32_t using_now = 0;        // places using it now
    int32_t peoples = 0;          // peoples using it now
    float first_years = -1.0f;
    int32_t first_people = -1, first_cell = -1;
    float latest_years = -1.0f;   // the last place to take it up
    int32_t latest_people = -1, latest_cell = -1;
    int32_t latest_people_new = -1;  // the last people to take it up as a people
    double latest_people_years = -1.0;
};

struct Book {
    std::vector<PeopleRow> peoples;
    std::vector<PlaceRow> places;
    std::vector<RouteRow> routes;   // the busiest kMaxRoutes pairs, busiest first
    std::vector<KnowledgeRow> knowledge;
};
constexpr size_t kMaxRoutes = 300;
Book book(const Society &s, const Species &species, const std::vector<int32_t> &levels, double now_years);

}  // namespace ledger
}  // namespace societas
