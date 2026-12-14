#pragma once
#include <cstdint>
#include <string>

#include "societas/sim/people.h"

namespace societas {

// Towns and Cities: a place that grows past one cell. A settlement is a
// group (sim/people.h) with a name, a rank and a footprint: its own cell and
// the neighbouring cells it has grown into. The food, trade and culture rules
// still work on the group; the footprint's cells are its land (culture_land),
// so a town that spreads feeds more people, and the land it holds is no one
// else's (group_cells). Once a year, at the harvest:
//
// - Roles. A place can be a market (goods in and out), a port (a sea link),
//   the seat of a chief, a crossing (where rivers meet, or roads meet a
//   great river) and a shrine (a place its people's stories bless).
// - Ranks. Town, city and great city follow the people a place holds and
//   the roles it has; a rank holds until the people fall below three
//   quarters of what earned it, or the roles go, for ten years on end.
// - Growth. A crowded town takes one neighbouring cell a year, along its
//   rivers, roads and coast, if its people are enough for one more cell, its
//   rank lets it reach that ring and no larger town stands within that
//   ring's reach. A village of its own people on that cell becomes a quarter.
//   Each cell asks more people than the last (see kFootprintPeople), and each
//   ring more roles and a wider lead over its neighbours, so few places
//   become great cities.
// - Decline. A place whose people fall below what its footprint asks, or
//   whose rank no longer reaches its outer ring, gives up one cell a year;
//   the quarter left becomes a ruin (sim/ruins.h).
//
// Facts first (the design notes record each number and its bend):
// - Urban thresholds: Bairoch (Cities and Economic Development, 1988) counts
//   a place of 5,000 as urban; de Vries (European Urbanization 1500-1800,
//   1984) and Chandler (Four Thousand Years of Urban Growth, 1987) list
//   cities from 10,000 to 40,000; Modelski (World Cities: -3000 to 2000,
//   2003) takes 100,000 for the great cities of the medieval world. Bend: a
//   group is a whole district (about 28 km across), its farmers counted, so
//   these thresholds count the district's people, not only the built-up place.
// - Area and people: settled area grows as people to the power 2/3 in
//   pre-industrial settlements as in modern cities (Ortman, Cabaniss, Sturm
//   and Bettencourt, "The Pre-History of Urban Scaling", PLoS ONE 2014), so
//   a settlement of n cells needs about n^1.5 times the people of one.
// - Spacing: central places of each higher order serve three times the area
//   and stand about sqrt(3) times farther apart (Christaller, Central Places
//   in Southern Germany, 1933: 21, 36, 62, 108 and 187 km). A place of n
//   cells needs no larger town within 36 km times sqrt(n): 51 km for two
//   cells, 95 km for seven, 157 for nineteen, 219 for thirty-seven.
// - Footprint: up to three rings of cells (37 cells, about 170 km across),
//   Connie's decision of Dec 13, 2026; few should reach it.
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
// No larger town within this many km of a place's core, times the square root of the
// cells it would hold (a market region's spacing grows as the square root of its area).
constexpr double kCentralKm = 36.0;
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
// No larger town may stand this near a place that would hold `cells` cells.
double central_km(int cells);
// The people and roles a rank asks (rank a SettlementLevel from Town up).
double rank_people(int rank);
int rank_roles(int rank);
// The farthest ring a place of this rank may hold (0 below a town).
int rank_ring(int rank);
int role_count(uint32_t roles);
// "town", "city", "great city" ("village" below a town).
const char *rank_name(int rank);
// "a market and a port", "" for none.
std::string roles_words(uint32_t roles);

struct Society;
// Gives every group without a name its own (place_name, in its people's speech).
void name_places(Society &s, uint64_t seed);

}  // namespace societas
