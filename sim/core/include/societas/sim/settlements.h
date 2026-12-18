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
constexpr double kShrineKm = 40.0;         // a blessed story's place this near
}  // namespace towns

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
// Gives every group without a name its own (place_name, in its people's speech).
void name_places(Society &s, uint64_t seed);

}  // namespace societas
