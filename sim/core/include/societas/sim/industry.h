#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "societas/util/binary_io.h"

// Technology web Phase 8 (docs/sprints/phase-8-industry-networks.md): workshops that turn ore, fibre and fuel
// into wares, engines that burn fuel to do work, and the lines and ships that carry heavy loads.
//
// Nothing here is unlocked. A village works wares only where it uses the practice, has built the rooms for it
// out of timber, can spare hands from its fields and is sent what it works. Without any of those its
// machines stand still and make nothing.
//
// Facts first:
// - Specialised workshops and putting-out long came before engines (Song China, Flanders, Mughal Bengal), and
//   water drove hammers, bellows and cloth mills for centuries before steam (and after it, where fuel was dear).
// - The blast furnace made iron in quantity and ate woodland until coal was coked.
// - The first engines drained mines, where fuel lay at hand; they drove mills only once machine tools could
//   bore a true cylinder.
// - Railways and steamers cut the cost of carrying heavy goods several times over, and cost iron, fuel and
//   constant mending.
// Bends: one good, "wares", stands for tools, hardware and cloth; a year's work is reckoned by season.
namespace societas {
struct Group;
namespace industry {

constexpr double kNeedWares = 0.5;        // a person a year, in a settled place
constexpr double kWaresSave = 0.10;       // a farmer with all the tools they want feeds this much more
constexpr double kFromPeople = 1000.0;    // workshops are a town's affair
constexpr double kFirstHands = 20.0;      // and are not set up for fewer hands than this
constexpr double kPerHand = 8.0;          // wares a hand a year, by hand
constexpr double kPowered = 2.0;          // power adds this many times that again, where it reaches every hand
constexpr double kTools = 0.6;            // machine tools: this much more
constexpr double kStandard = 0.25;        // standard gauges and parts: this much more, and less upkeep
constexpr double kMostShare = 0.30;       // of a village's people, at most, at its works
constexpr double kFedShare = 0.25;        // of that, what food bought from others can stand behind
constexpr double kIronPer = 0.25;         // iron a ware
constexpr double kBlastIron = 0.65;       // a blast furnace gets the same from this share of the ore
constexpr double kBlastMore = 0.3;        // and turns out this much more,
constexpr double kBlastFuel = 1.3;        // burning this much more fuel
constexpr double kTimberPer = 0.25;       // timber a ware of ironwork (coal: half as much)
constexpr double kWaterForge = 0.6;       // a water-driven forge burns this share of it
constexpr double kFibrePer = 0.3;         // fibre or wool a ware of cloth
constexpr double kBuildTimber = 0.3;      // timber a hand's room costs to raise
constexpr double kBuildIron = 0.02;       // and iron, for its tools
constexpr double kKeepTimber = 0.02;      // and timber a year to keep
constexpr double kStreamHands = 800.0;    // hands a good stream can drive
constexpr double kWindHands = 250.0;      // and a steady wind
constexpr double kEngineIron = 0.10;      // iron a hand's worth of engine costs to build
constexpr double kEngineTimber = 0.2;
constexpr double kEngineKeep = 0.02;      // iron a year to mend it
constexpr double kEngineWood = 1.0;       // timber a year it burns (coal: two fifths as much)
constexpr double kSteamDeep = 0.3;        // steam pumps win back this much more of a deep vein than wheels do
constexpr double kSmokeFoul = 0.25;       // smoke and waste, at their worst, foul water this much

// Lines and ships.
constexpr double kRailFrom = 150.0;       // units a year along a way before a line is worth laying
constexpr double kRailIron = 8.0;         // a cell of line (about 28 km)
constexpr double kRailTimber = 12.0;
constexpr double kRailKeepIron = 0.3;     // a cell a year
constexpr double kRailKeepTimber = 0.6;
constexpr double kRailFuel = 1.0;         // timber a cell a year for the trains (coal: two fifths as much)
constexpr double kRailLoss = 0.25;        // of the loss on the road
constexpr double kRailCarry = 600.0;      // units a season one line can haul; the rest goes by road
constexpr double kFleetIron = 60.0;
constexpr double kFleetTimber = 120.0;
constexpr double kFleetKeepIron = 8.0;
constexpr double kFleetFuel = 40.0;       // timber a year (coal: two fifths as much)
constexpr double kShipLoss = 0.35;        // of the loss at sea under sail
constexpr double kShipCarry = 800.0;      // units a season a port's steamers can take on one crossing

enum class Recipe : uint8_t { None = 0, Cloth = 1, Iron = 2 };
enum class Drive : uint8_t { Hand = 0, Water = 1, Wind = 2, Steam = 3 };
// Why a place's works stand idle, or work short.
enum class Idle : uint8_t { Working = 0, Material = 1, Fuel = 2, Hands = 3, Demand = 4, Upkeep = 5, Water = 6 };
constexpr uint8_t kLastIdle = 6;
const char *idle_words(Idle why);  // "no iron or fibre reaches them"

// A village's own memory of its works, kept for good: why industry rose here and what became of it.
enum class Kind : uint8_t { Opened = 0, Stood = 1, Resumed = 2, Closed = 3, Engines = 4, Line = 5, LineLost = 6, Fleet = 7, FleetLost = 8 };
constexpr uint8_t kLastKind = 8;
struct Event {
    float years = 0.0f;
    uint8_t kind = 0;
    uint8_t why = 0;       // Idle, or for Opened the Recipe
    int32_t other = -1;    // the village at a line's far end
};
constexpr size_t kMostEvents = 12;

struct Works {
    float rooms = 0.0f;       // hands its workshops were built for
    float rooms_kept = 0.0f;  // and their condition, 0 to 1
    float engines = 0.0f;     // hands' worth of engine built
    float engines_kept = 0.0f;
    float hands = 0.0f;       // people at its works now
    float skill = 0.0f;       // 0 to 1: learned by working, lost by standing
    float fleet = 0.0f;       // the condition of its steamers' hulls, 0 to 1
    float steam = 0.0f;       // how much of its engines ran last season, 0 to 1
    float powered = 0.0f;     // how much of the work power reached, 0 to 1
    float smoke = 0.0f;       // 0 to 1
    float made = 0.0f;        // wares so far this year
    float made_last = 0.0f;   // and in the last full year
    float could = 0.0f;       // what the hands could have made this year, with all they needed
    float burned = 0.0f;      // fuel burned this year, in timber
    float rail_iron = 0.0f;   // iron it is gathering for a line or a fleet
    float rail_timber = 0.0f;
    Recipe recipe = Recipe::None;
    Drive drive = Drive::Hand;
    Idle idle = Idle::Working;
    uint8_t stood = 0;        // told as standing idle, until it works again
    uint8_t line = 0;         // a line ends here (1), and trains run on it (2)
    Idle ships = Idle::Working;  // why its steamers lie idle, as last reckoned (Upkeep or Fuel)
    std::vector<Event> history;
    bool open() const { return rooms >= kFirstHands && rooms_kept > 0.0f; }
    // A hull is not a service: the year's mending and fuel must have been paid too.
    bool sailing() const { return fleet >= 0.5f && ships == Idle::Working; }
    void note(double years, Kind kind, uint8_t why = 0, int32_t other = -1);
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, uint32_t version);
};

// A line laid between two villages along the way their goods already went.
struct Rail {
    int32_t a = -1, b = -1;   // village ids, a < b
    float cells = 0.0f;
    float built = 0.0f;       // years
    float kept = 1.0f;        // condition, 0 to 1
    uint8_t running = 0;      // mended and fuelled this year
    uint8_t why = 0;          // why it stands (Idle)
    float carried = 0.0f;     // units this year
    float carried_last = 0.0f;
    float room = 0.0f;        // what is left of this season's capacity (not saved)
};

struct State {
    std::vector<Rail> rails;
    uint8_t told = 0;         // the Record has told of the first workshop (1), engine (2), line (4), steamer (8)
    double wares_made = 0.0;  // all told
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// What a village's works ask for in a year of a good (ore, fibre, fuel), over its households' own needs.
double input_wanted(const Group &g, int good);
// The share of its people at its works.
double hands_share(const Group &g);
// What the tools it was sent add to what a farmer's work feeds.
double wares_saving(const Group &g);

// What shows in the streets, packed above civic::seen's bits (places_view.gd reads the same).
constexpr uint32_t kSeenShopsShift = 15;          // two bits: 0 none, 1 standing, 2 at work
constexpr uint32_t kSeenForge = 1u << 17;         // a water-driven forge at work
constexpr uint32_t kSeenBlast = 1u << 18;
constexpr uint32_t kSeenBlastLit = 1u << 19;
constexpr uint32_t kSeenEngine = 1u << 20;
constexpr uint32_t kSeenEngineRuns = 1u << 21;
constexpr uint32_t kSeenHalt = 1u << 22;          // a line ends here
constexpr uint32_t kSeenTrains = 1u << 23;        // and trains run on it
uint32_t seen(const Group &g);

}  // namespace industry
}  // namespace societas
