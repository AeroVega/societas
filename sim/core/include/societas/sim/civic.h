#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "societas/util/binary_io.h"

// Technology web Phase 7 (docs/sprints/phase-7-towns-health-power.md): water, filth, the sicknesses people
// give each other, and the machines that turn water, wind and fuel into work.
//
// Facts first:
// - Towns drew on wells, springs and rivers, and outgrew them; having water and having clean water were
//   separate troubles (cholera came with plentiful water).
// - Crowd diseases need many people joined together to keep going round, travel with traders, and leave
//   survivors protected until a new generation is born (measles needs some hundreds of thousands).
// - Ragusa held travellers apart from 1377; keeping the sick apart slowed plagues and cost trade.
// - Water mills spread where streams ran the year round (the Roman world, China); windmills where water
//   was lacking and wind was steady (Sistan, the Low Countries). Both wanted constant mending.
// - Iron furnaces stripped woodland; many went cold for want of charcoal. Pumps came to drain mines.
// Bends: two sicknesses stand for many; one season's work of a whole year is reckoned at once.
namespace societas {
struct Group;
class SocietyWorld;
namespace civic {

enum Sickness : uint8_t { kFlux = 0, kFever = 1 };  // from fouled water; from person to person
constexpr int kSicknesses = 2;
const char *sickness_name(int k);  // "the flux", "the spotted fever"

enum class Power : uint8_t { None = 0, Water = 1, Wind = 2 };
// Why a place's machines stand idle.
enum class Idle : uint8_t { Working = 0, Stream = 1, Wind = 2, Upkeep = 3, Fuel = 4 };
constexpr uint8_t kLastIdle = 4;

constexpr float kNever = -1.0e9f;
constexpr int32_t kNoOutbreak = -1;

// --- Water ------------------------------------------------------------------------------------------
constexpr double kRiverServes = 15000.0;   // people a small river can water, and more for a great one (log of its flow)
constexpr double kLakeServes = 60000.0;
constexpr double kSpringServes = 800;   // with no river or lake: springs and pools, at least this many
constexpr double kCarriedIn = 0.2;        // of the water on each cell a town has spread into
constexpr double kRainServes = 30000.0;    // and this many more in wet country
constexpr double kWellsServe = 25000.0;    // people dug wells can water at most, in wet ground
constexpr double kWorksAhead = 1.25;      // works are dug for this many times the people of the day
constexpr double kDigYear = 0.12;         // a year, this share of the way to the works wanted (hands are few)
constexpr double kDecayYear = 0.12;       // works nobody can mend lose this much of their condition a year
constexpr double kMendYear = 0.25;        // and mended ones regain this much
constexpr double kWorksTimber = 0.02;     // timber a person served, a year, to line, mend and clear
constexpr double kThirstBirths = 0.3;     // with no water at all, births fall by this share
constexpr double kCarryHands = 0.06;      // and carrying it takes this share of the hands
// --- Filth ------------------------------------------------------------------------------------------
constexpr double kFoulFrom = 1500.0;       // people before a place fouls what it drinks
constexpr double kFoulFull = 20000.0;      // and as foul as a place gets
constexpr double kFlowing = 0.7;          // a river carries some of it away
constexpr double kSpringGuard = 0.3;     // guarded springs keep this share of the filth out
constexpr double kDrainsClear = 0.45;     // drains and pits this share of what is left
constexpr double kFoulDeaths = 0.001;     // a year, of the people, where the water is wholly foul
// --- Sickness ---------------------------------------------------------------------------------------
constexpr double kFluxFrom = 400.0;       // people before the flux rises of itself
constexpr double kFluxRise = 0.03;        // a year, where water is wholly foul
constexpr double kFeverFrom = 2500.0;     // a town this large can breed a fever
constexpr double kFeverRise = 0.002;      // a year, in such a town with many ties
constexpr double kFluxPass = 0.20;        // along a tie, a year, into wholly foul water
constexpr double kFeverPass = 0.30;       // along a tie, a year
constexpr int kHops = 3;                  // villages a sickness can pass through in a year
constexpr double kFluxDeaths = 0.03;      // of those it sickens
constexpr double kFeverDeaths = 0.06;
constexpr double kImmuneLost = 0.03;     // a year: the born have never had it
constexpr double kSpared = 0.35;           // past this share immune, it finds too few to take hold
constexpr float kAgain = 10.0f;            // years before the same sickness can strike a place again
constexpr double kRemembered = 60.0;      // years a sickness stays in living memory
constexpr double kCareSaves = 0.45;       // tending the sick saves this share of those who would die
constexpr double kCareHands = 0.01;       // and takes this share of the hands
constexpr double kShutStops = 0.85;       // shut gates turn this share of the sickness away
// --- Power ------------------------------------------------------------------------------------------
constexpr double kMillSaves = 0.14;       // a mill at full turn: what a farmer's work feeds, this much more
constexpr double kFurnaceSaves = 0.08;    // a furnace at full blast: tools
constexpr double kLiftLand = 0.12;        // lifting wheels: more watered fields on a river
constexpr double kLiftShield = 0.3;       // and this share of a low river's loss kept
constexpr double kMillTimber = 0.012;     // timber a person a year to keep wheels and sails mended
constexpr double kFurnaceWood = 0.05;     // timber a person a year a furnace burns at full blast (coal serves too)
constexpr double kPumpDeep = 0.6;         // working pumps win back this share of what depth takes from a vein

// What each village holds of all this (saved in the society's appendix, save version 69).
struct Place {
    float supply = 1.0f;       // the share of the water its people need that it can draw, at most 1
    float clean = 1.0f;        // how clean that water is, 0 to 1
    float wells_for = 0.0f;    // people its wells were dug for
    float drains_for = 0.0f;   // people its guarded springs and drains were made for
    float wells = 0.0f;        // the condition of the wells, 0 to 1
    float drains = 0.0f;       // and of the springs and drains
    float mill = 0.0f;         // the condition of its wheels, mills and pumps
    float power = 0.0f;        // how hard a mill turned last year, 0 to 1
    float heat = 0.0f;         // how hard a furnace blew
    float lift = 0.0f;         // how well water was lifted to the fields
    float pump = 0.0f;         // and out of the mines
    Power drive = Power::None;  // what turns the mill
    Idle mill_idle = Idle::Working;     // why the mill stands, if it is used and does not turn
    Idle furnace_idle = Idle::Working;  // and why the furnace is cold
    float sick = 0.0f;         // the share of its people sickened last year
    float shut_until = kNever;  // its gates are shut against sickness until then
    std::array<float, kSicknesses> immune{{0.0f, 0.0f}};
    std::array<float, kSicknesses> struck{{kNever, kNever}};  // the year it last struck
    std::array<int32_t, kSicknesses> outbreak{{kNoOutbreak, kNoOutbreak}};  // and which outbreak that was
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, size_t outbreaks);
};

// A sickness's course from where it rose: kept for good.
struct Epidemic {
    uint8_t kind = kFlux;
    uint8_t told = 0;            // the Record told of it (1), and of its end (2)
    int32_t cell = -1;           // where it rose
    int32_t group = -1;          // and among whom
    int32_t people = -1;
    int32_t places = 0;          // villages it struck
    float dead = 0.0f;
    float began = 0.0f, last = 0.0f;  // years
};

struct State {
    std::vector<Epidemic> outbreaks;
    std::array<double, kSicknesses> dead{{0.0, 0.0}};  // all told
    double fouled = 0.0;                               // and to everyday filth
    int32_t shut = 0;                                  // times a village shut its gates
    bool told_shut = false, told_mill = false;         // the Record has told of the first of each
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};
constexpr size_t kMostOutbreaks = 6000;  // past this, only the great ones are kept

// What a village's ground gives, read by the rules and by its page.
double natural_water(SocietyWorld &world, const Group &g);  // people its river, lake or springs can water in a fair year
double dig_ground(SocietyWorld &world, const Group &g);     // how far the ground holds water to dig to, 0 to 1
double fouling(SocietyWorld &world, const Group &g);        // how foul its water would be with nothing done, 0 to 1
double stream_power(SocietyWorld &world, const Group &g);   // what a wheel in its stream could do, 0 to 1
double wind_power(SocietyWorld &world, const Group &g);     // what sails there could do, 0 to 1
double memory_of(const Group &g, int k, double now);        // how fresh a sickness is in living memory, 0 to 1
bool gates_shut(const Group &g, double now);

// What of a village's water, power and health shows in its streets, packed for the view (and for the
// signature that lays it out again when this changes).
constexpr uint32_t kSeenWaterTurns = 1u;        // a water mill at work
constexpr uint32_t kSeenWindTurns = 2u;         // a windmill at work
constexpr int kSeenWells = 2;                   // three bits from here: how many dug wells, 0 to 6
constexpr uint32_t kSeenDrains = 1u << 5;
constexpr uint32_t kSeenSprings = 1u << 6;
constexpr uint32_t kSeenFurnace = 1u << 7;
constexpr uint32_t kSeenFurnaceLit = 1u << 8;
constexpr int kSeenSick = 9;                    // two bits from here: sickness this year, 0 (none) to 3
constexpr uint32_t kSeenShut = 1u << 11;
constexpr uint32_t kSeenTending = 1u << 12;
constexpr uint32_t kSeenLiftTurns = 1u << 13;   // lifting wheels and sweeps at work
constexpr uint32_t kSeenPumpTurns = 1u << 14;   // mine pumps at work
uint32_t seen(const Group &g, double now);

}  // namespace civic

double mill_saving(const Group &g);    // what mills and furnaces add to what a farmer's work feeds
double civic_hands(const Group &g);    // hands taken by carrying water, nursing and lying sick
double thirst_factor(const Group &g);  // births where there is too little water
}  // namespace societas
