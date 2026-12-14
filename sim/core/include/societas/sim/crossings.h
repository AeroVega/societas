#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "societas/hydrology/drainage.h"
#include "societas/util/binary_io.h"

namespace societas {

// River crossings: a land way across a river goes where the river can be
// crossed. The cell grid puts a river's course through the middle of its
// cells; a path crosses it where it comes into a river cell from one bank and
// leaves to the other (the grid's neighbours run counter-clockwise, so the
// banks are the neighbours between the cell's upstream and downstream
// neighbours on either hand).
//
// Facts first: a river of about 0.8 m depth at a riffle can be waded (cattle
// and carts crossed fords of that depth), wider and deeper water was crossed
// by boat, by a ferry where a village kept boats, and in time by a bridge: timber
// bridges over rivers of a hundred metres were built by peoples who
// could gather the labour (a chief's or council's works), and the great
// rivers kept ferries for far longer than bridges.
namespace crossings {
constexpr double kFordDepthM = 0.8;       // the depth a loaded animal wades (river_reach's shallow passage)
constexpr double kFordMaxKm3 = 12.0;      // and no ford over a river wider than about 120 m
constexpr double kFordDays = 0.1;         // a day's delay to find the ford and wade it
constexpr double kBridgeDays = 0.05;
constexpr double kFerryDays = 0.6;        // waiting for the boat, loading, crossing
constexpr double kRaftDays = 3.0;         // goods ferried over on a makeshift raft or swum across, at a river of kRaftRefKm3
constexpr double kRaftPerDecade = 2.0;    // and this many days more for each tenfold of flow
constexpr double kRaftRefKm3 = 5.5;
constexpr double kRaftRapidsDays = 2.0;   // more where the water runs fast
// A bridge: the goods a year across a crossing without one (ferried or on a raft) that warrant it,
// the people who gather for the work, and the coordination their villages need (more for a great river).
constexpr double kBridgeTrafficRaft = 400.0;
constexpr double kBridgeTrafficFerry = 1200.0;
constexpr double kBridgeWorkers = 300.0;
constexpr double kBridgeCoordination = 0.2;
constexpr double kGreatBridgeCoordination = 0.55;
constexpr double kGreatBridgeKm3 = 40.0;
constexpr double kBridgeReachCells = 3.0;  // the builders live this many cells (about 85 km) from the crossing
constexpr int kBridgesAYear = 2;
// A river's width in metres from its normal flow (km3 a year): a rule of thumb
// from hydraulic geometry (width = 6 sqrt(discharge)): 40 m at 1.5 km3, 210 m at 40 km3.
double river_width_m(double flow_km3);
}  // namespace crossings

enum class CrossingKind : uint8_t { Ford = 0, Ferry = 1, Bridge = 2, Raft = 3 };
const char *crossing_name(CrossingKind k);  // "ford", "ferry", "bridge", "raft crossing"

// A bridge a people built (saved with the society).
struct Bridge {
    int32_t cell = -1;       // the river cell it spans
    int32_t group = -1;      // the village that built it
    int32_t people = -1;
    double years = 0.0;      // when
    int32_t record = -1;     // the record's entry that told of it
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

// The crossings that are more than a ford or a raft, by river cell: the ferries
// villages keep and the bridges peoples built (worked out for a search of the network).
using CrossingServices = std::unordered_map<int32_t, CrossingKind>;

class SocietyWorld;
struct Society;

// A place where a path crosses a river.
struct RiverCrossing {
    int32_t at = 0;          // index into the path of the cell where it crosses
    int32_t cell = -1;
    CrossingKind kind = CrossingKind::Raft;
    double days = 0.0;
};

// A crossing the view draws: where a route of the network crosses a river, or a people's bridge stands.
struct RouteCrossing {
    int32_t cell = -1;       // the river cell
    int32_t far = -1;        // a neighbouring cell on the far bank (the crossing runs towards it)
    CrossingKind kind = CrossingKind::Raft;
    bool busy = false;       // an open route carried goods over it last season
    double traffic = 0.0;    // goods a year over it (this year and last)
    double days = 0.0;
    int32_t group = -1;      // the village that built the bridge (-1: none)
    float flow_km3 = 0.0f;
};

// Which bank a neighbour of a river cell lies on: 0 on the course (or no course here: a spring), 1 the
// near bank (the side the cell itself is counted on, so a village on a river stands on its near bank)
// and 2 the far bank.
int river_bank(const Drainage &d, const HexGrid &grid, int cell, int neighbour);
// The river cell whose river a step between two neighbouring cells crosses (a step between the far bank
// and a cell on the course), or -1 where the step crosses no river. The same either way.
int river_crossing_cell(const Drainage &d, const HexGrid &grid, int u, int v);

// The ferries the villages keep (a village whose people keep boats, on or beside a river cell) and the
// bridges the peoples built, as the network stands now.
CrossingServices crossing_services(const Society &s, SocietyWorld &world);

// Every crossing along the open routes' land edges, and every bridge, as the world stands now.
std::vector<RouteCrossing> route_crossings(const Society &s, SocietyWorld &world);

}  // namespace societas
