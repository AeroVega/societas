#pragma once
#include <cstdint>
#include <string>

#include "societas/sim/people.h"

namespace societas {

// Settled groups keep a persistent named home and can work additional cells.
// Nearby villages linked by a short route can join a town while remaining
// distinct groups. Rank describes the population and roles of the centre.
// Worked land can expand or contract independently of rank and membership.
namespace towns {
constexpr double kTownPeople = 5000.0;
constexpr double kCityPeople = 20000.0;
constexpr double kGreatCityPeople = 100000.0;
constexpr double kKeepShare = 0.75;        // a rank holds down to this share of its people
constexpr double kFootprintPeople = 2000.0;  // the people n cells ask: this times n^1.5
constexpr double kReleaseShare = 0.8;      // a footprint holds down to this share of what it asks
constexpr double kRegrowYears = 25.0;      // a place that gave up a cell grows again only after this long
constexpr int kMaxRing = 3;
constexpr int kMaxFootprint = 37;          // 1 + 6 + 12 + 18
// Roles.
enum Role : uint32_t { kMarket = 1, kPort = 2, kSeat = 4, kCrossing = 8, kShrine = 16 };
constexpr int kRoleCount = 5;
// Goods in and out a year that make a market, and keep it: a market is a place
// where goods change hands, whatever its size (a growing town keeps its market).
// Trade here follows need (food goes from plenty to hunger), so a market's year can
// be quiet for a decade while the region is well fed. A place becomes a market when its
// average over about kMarketYears reaches kMarketGoods (merchants come to a market they
// know, not to one busy year), and keeps it while its last year or that average
// reaches kMarketKeep.
constexpr double kMarketGoods = 3000.0;
constexpr double kMarketKeep = 2000.0;
constexpr double kMarketYears = 15.0;
constexpr double kRankMemoryYears = 10.0;  // a place falls in rank only after falling short this long
constexpr int kRoadsAtRiver = 3;           // land links that make a crossing of a place on a great river
constexpr double kCrossingKm3 = 50.0;      // a great river: too wide to wade
constexpr int32_t kSiteRule = 1;           // how new places choose their ground (Group::site_rule)
constexpr double kPeakFade = 0.006;        // a year: how fast a shrunken place forgets its greatest size
constexpr double kShrineKm = 40.0;         // a blessed story's place this near
}  // namespace towns

// Where a new place may stand beside the ones already there: for settlers who found one, and for a band
// that looks for a camp once its people sow (its camp becomes its village). A community needs more
// country than its fields: wood, fallow, grazing and wild food. Good, watered land gives that within a
// district or two, so its river valleys and coasts fill with neighbouring places; ordinary land leaves
// free country between them; thin pasture, cold and dry ground take a wide hinterland each. A market
// feeds some who live beside it, so places gather round a town where the way is easy; hard ground keeps
// them apart. Gatherers (before anyone sows) range over all the land next to their camp, and the first
// generations in a country still have the pick of it: until then settlers keep a free district on every
// side, look only at what the land feeds, and camp where they must. The gaps fill in after.
namespace founding {
constexpr int kPioneerYears = 40;        // from the first season they are counted
// People a km2 the land feeds in a normal year, by the way of life that suits it best.
constexpr double kThin = 1.0;            // below: two districts free on every side
constexpr double kGood = 4.0;            // from here a river, a lake or the coast gives room for two neighbours (below, one)
constexpr double kRich = 7.0;            // from here there is room for one more, on the water or off it
constexpr double kEasyDays = 1.4;        // a district crossed in this many days is easy ground
constexpr double kHardDays = 2.4;        // from here the ground is hard: a neighbour fewer
constexpr int kMostNeighbours = 4;       // of the six districts round a new place, however good the land
// What founders like at their door, on top of the yield.
constexpr double kWaterDraw = 1.15;      // a river, a lake or the sea
constexpr double kRoadDraw = 1.15;       // a road through the district
constexpr double kMarketDraw = 1.3;      // a town next door, on easy ground
constexpr double kMarketNearDraw = 1.12; // a town two districts away
}  // namespace founding

// How many of the six districts round a cell may already be lived on or worked when settlers found a
// place there; -1 where even the ring beyond must be free. `days`: to cross the cell; `by_market`: a
// town stands in one of the six.
int elbow_room(const LandYield &land, double days, bool established, bool by_market);

// How the people of a settled district live over it. The simulation counts them together (a Group is
// the people of a district, some 780 km2); no one walks half a day to their fields, so beside the main
// place, which carries the name, some live in hamlets and farmsteads on the rest of its good land.
// This only says where the counted people sleep: the main place and the outlying ones add up to the
// district's population, and everything they grow, trade and suffer stays the district's.
namespace outlying {
constexpr double kAlone = 180.0;       // a village this small keeps together
constexpr double kNearShare = 0.42;    // of the people past those, the share in the main place at a few hundred people
constexpr double kTownShare = 0.82;    // and in a great city, whose trades keep people within its streets
constexpr double kHamletPeople = 140.0;
constexpr double kGrowth = 0.75;       // more people make more hamlets, and larger ones
constexpr int kMost = 18;              // outlying places round one main place
}  // namespace outlying
double main_place_people(double population);
// The outlying places a district of this many people has, if its land has room for them.
int outlying_places(double population);
// The people of the k-th of n (the largest first); the n add up to population - main_place_people.
double outlying_people(double population, int n, int k);

// The people a footprint of `cells` cells asks.
double footprint_people(int cells);
// The people and roles a rank asks (rank a SettlementLevel from Town up).
double rank_people(int rank);
int rank_roles(int rank);
int role_count(uint32_t roles);
// "town", "city", "great city" ("village" below a town).
const char *rank_name(int rank);
// "a market and a port", "" for none.
std::string roles_words(uint32_t roles);

struct Society;
class SocietyWorld;
// Gives every group without a name its own (names.cpp, in its people's speech).
void name_places(Society &s, SocietyWorld &world);

}  // namespace societas
