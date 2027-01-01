#pragma once
// The Dawn of Peoples (docs/sprints/dawn-of-peoples.md): another way for the first centuries of Chronicles to go.
// Experimental. The game never turns it on: a research run or the development demonstration does, before the first
// season, and the world then keeps it for good, in saves of its own kind. With every switch off nothing here is
// read, saved or hashed.
//
//   ground   Food comes from the ground a camp can walk to, shared with everyone else who works it, and drawn down.
//   branch   A community parts for reasons that add up, towards places it has heard of; scouts; rejoins kin; can end.
//   gradual  Building follows the choice to stay; gardens grow while they pay. Permanence is not farming.
//   ecology  (over all three) A river's fish go by its size and fall with its water; herds are weighed against gathering
//            by the same account of the ground, by people on the move and in villages, and are no larger than they can mind
//            (people::kHerdLabour); a year lived off the stores is remembered. Added after the Phase 7 campaign.
//
// Units: food in years of food for one person; land as LandYield has it, the people it feeds in a year.
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "societas/util/binary_io.h"

namespace societas {

struct Group;
struct LandYield;

namespace dawn {

// --- Ground ---------------------------------------------------------------------------------------
// A forager's day reaches about 10 km out and back, and what can be brought home falls to nothing at the edge: a camp
// takes a third of the disc's wild food. Herds walk home themselves. Fish come to the camp, and paths and rafts carry.
constexpr double kDayKm = 10.0;
constexpr double kHerdKm2 = 3.14159265358979 * kDayKm * kDayKm;
constexpr double kWildKm2 = kHerdKm2 / 3.0;
constexpr double kWaterKm2 = 900.0;
constexpr int kCells = 7;                   // their own cell and the six round it
constexpr int kMostMoves = 5;               // camps a season beyond the first: a move about every two weeks
constexpr double kDaysInSeason = 365.0 / 4.0;
constexpr double kMoveDays = 2.0;           // to strike a camp, walk and pitch it again: lost to gathering
constexpr double kFarDays = 2.0;            // more, to work a neighbouring cell
constexpr double kHamlet = 150.0;           // people round one home ground
constexpr int kMostParties = 6;             // parties a settled community keeps out
constexpr double kPartyPeople = 20.0;       // people it takes to keep one of them out
constexpr double kPartyHands = 1.5;         // of whom so many are walking or carrying, and gather nothing
constexpr double kPartyCarry = 0.7;         // of a party's food reaches home
constexpr double kWorthwhile = 1.01;        // another camp must bring this much more than it costs
// A year's growth stands on ground nobody has used. Taking more than the season gives draws it down for everyone.
constexpr double kStanding = 1.0;           // a season's gathering on rested ground gives up to this much more
constexpr double kDrawn = 0.7;              // what of a cell's standing food one such season takes, were all of it covered
constexpr double kGrowBack = 0.15;          // of what is missing, in each of the three growing seasons
constexpr double kFarmersGather = 0.3;      // people::kGatherAlongside: how hard farmers work the wild ground

// --- Ecology --------------------------------------------------------------------------------------
// The catch along a river goes as the square of its length (C = 0.0032 L^1.98 tonnes: Welcomme 1985, FAO Fisheries
// Technical Paper 262), and its length as the 0.6th power of the land it drains (Hack 1957). So 28 km of a river of
// 8 km3 a year feed what the engine gives any river, coast or lake, and others in this proportion.
constexpr double kRiverFishKm3 = 8.0;
constexpr double kRiverFishPower = 0.6;
constexpr double kRiverFishMost = 2.0;      // a great river's reach has more than the people of one camp's nets can work
constexpr double kHerdsPay = 1.05;          // a year with herds must feed them this much better before they change to it
constexpr double kHerdsKeep = 0.95;         // and this much worse before they leave it
constexpr double kBadYear = 0.35;           // what a hungry year adds to the bad years they remember
constexpr double kShortBy = 0.3;            // and a year that brought in this share less than they ate, though their stores fed them
constexpr double kFirstHerd = 0.02;         // years of food a head, to pen and mind the first of them

// --- Branch ---------------------------------------------------------------------------------------
constexpr double kLeast = 22.0;             // people in each half: three or four households
constexpr double kDaughterShare = 0.4;
constexpr double kDaughterMost = 160.0;     // unless hunger or crowding sends more
constexpr double kCrowdShare = 0.3;         // people::kSplitShare: what a crowded farming district sends
constexpr double kSettleYears = 10.0;       // between partings
constexpr double kBar = 0.55;               // what the reasons must come to, over the costs
constexpr double kMobileHolds = 55.0;       // people who can live together on the move without anyone in charge
constexpr double kVillageHolds = 100.0;     // in a lasting village
constexpr double kFarmersHold = 300.0;      // in a district of farming hamlets
constexpr double kEases = 0.6;              // under this share of what holds together there is no tension; at 1.4 times it, all there is
constexpr double kTensionYears = 8.0;       // to come to feel it, or to forget
constexpr double kPrudent = 1.25;           // food a head under which people begin to look round
constexpr double kDayCost = 0.015;           // of a day's journey, in the same measure as the reasons
constexpr double kUnsure = 0.35;            // of a place known only by one party's word
constexpr double kAttached = 0.15;          // of leaving a full village's houses
constexpr double kViable = 1.15;            // food a head a founding needs in an ordinary year
constexpr double kFare = 1.5;               // walking with everything they own takes half as much food again
constexpr double kFirstSeason = 0.08;       // food in hand on arrival, a month
constexpr double kKeepBack = 0.08;          // and what those who stay must have left
constexpr int kKnown = 10;                  // far places a community keeps in mind
constexpr double kForget = 60.0;            // years until a place nobody has seen since is forgotten
constexpr int kOwnRings = 2;                // cells round them they know from their own year
constexpr double kScouts = 4.0;
constexpr double kScoutDays = 26.0;         // travel out; as much home
constexpr double kScoutEvery = 4.0;         // years between parties
constexpr double kKnowEnough = 0.05;        // less reason to look, for each place they already have in mind
constexpr double kNearMiss = 0.12;          // of a bad year: a lean season that emptied their stores and starved nobody
constexpr double kDanger = 0.0010;          // chance a day out that a party does not come home
constexpr double kStraitKm = 30.0;          // water anyone can cross on a raft in sight of the far shore
constexpr double kWaterPeopleKm = 90.0;     // people who have long lived by the water
constexpr double kStraitDays = 2.0;         // to build and cross, for each cell of water
constexpr double kCampCost = 0.05;          // years of food a head to pitch a camp that will be used again
constexpr double kEnds = 6.0;               // fewer cannot go on as a community
constexpr double kFew = 22.0;               // fewer look for kin to live with
constexpr double kJoinDays = 20.0;
constexpr double kHelpDays = 8.0;           // kin who can carry food to the hungry
constexpr size_t kMostEvents = 40000;

// --- Gradual -------------------------------------------------------------------------------------
constexpr double kBuild = 0.006;            // of a village's foundations, a season, by people who mean to stay
constexpr double kFallsDown = 0.97;         // a season, where they do not
constexpr double kUnmade = 0.28;            // under this a village is a camp again
constexpr double kComfort = 0.05;           // houses, stores, the old and the very young, where staying feeds them well: worth this much to
constexpr double kNoPull = 0.65;            // those least ready to go, and nothing to those this ready
constexpr double kBentRests = 0.55;         // what a community's readiness to go comes back to,
constexpr double kBentFades = 0.02;         // by this much of the difference a year
constexpr double kBentGains = 0.015;        // and grows by, when scouts come home with news or some have gone to live elsewhere
constexpr double kStayStep = 0.20;          // the most a year changes their minds
constexpr double kTending = 0.05;           // a year of living beside a wild crop, of learning to grow it (20 years)
constexpr double kShown = 0.15;             // a year beside people who grow one
constexpr double kFirstPlots = 0.02;        // of their work
constexpr double kPlotStep = 0.02;          // a year, by beginners; ten times that by people who have always farmed
constexpr double kClearing = 0.35;          // years of food for each worker's ground cleared
constexpr double kAllFields = 0.9;          // from here on they are the engine's own farmers
constexpr double kPlenty = 0.01;            // more births a year where the land has room for all
constexpr double kHoused = 0.004;           // more, in lasting houses
constexpr double kCrowdedHomes = 0.009;     // fewer children live among fields and close houses, until people learn to keep
                                            // grain dry and clean, and to nurse the sick (granaries, pots, tending)

struct Rules {
    bool ground = false, branch = false, gradual = false, ecology = false;
    bool any() const { return ground || branch || gradual || ecology; }
    bool valid() const { return (ground || !(branch || gradual)) && (!ecology || (ground && branch && gradual)); }  // each stands on the ones before
};

enum class Reason : uint8_t { Pressure = 0, Autonomy, Opportunity, Resilience, Exploration };
constexpr int kReasons = 5;
enum class Cost : uint8_t { Journey = 0, Doubt, Attachment };
constexpr int kCosts = 3;

enum class What : uint8_t {
    Founded = 0,   // some of them live somewhere new
    Moved,         // all of them do
    GaveUp,        // a village left whole
    ScoutsOut, ScoutsHome, ScoutsLost,
    Rejoined,      // too few to go on, they live with kin
    Ended,         // nobody is left
    Helped,        // food carried to hungry kin
    Village,       // their building came to a lasting village
    Unsettled,     // and came apart again
    Gardens,       // the first plots
    Farming,       // half their work is in the fields
    GardensLeft,
};
constexpr int kWhats = 14;

// Why a community that could have parted this year did not.
enum class Stay : uint8_t {
    Few = 0,     // too few for two
    Lately,      // parted, or was founded, in the last ten years
    Hungry,      // no food for the way
    Nowhere,     // no free place they know would feed a daughter
    Content,     // such a place, and not reason enough to leave
};
constexpr int kStays = 5;

struct Event {
    float years = 0.0f;
    What what = What::Founded;
    uint8_t reason = 0;      // the strongest (Reason), for Founded, Moved and GaveUp
    bool sea = false;
    int32_t group = -1, other = -1;  // who it is about, and the daughter, or the kin joined or helped
    int32_t from = -1, to = -1;      // cells
    float people = 0.0f;             // founders, movers, scouts lost, or joined
    float food = 0.0f;               // eaten on the way, or carried to kin
    std::array<float, kReasons> reasons{};
    std::array<float, kCosts> costs{};
    float here = 0.0f, there = 0.0f;  // food a head they had, and expected
};

// A place a community has in mind: what somebody saw there, and how sure they are of it.
struct Place {
    int32_t cell = -1;
    float years = 0.0f;   // when it was seen
    float sure = 0.0f;    // 0 to 1
    float says = 1.0f;    // what they make of it, against what it is
    float days = 0.0f;    // the way there
    bool sea = false;
};

struct Party {
    int32_t to = -1;      // -1: nobody is out
    float people = 0.0f, food = 0.0f, days = 0.0f;
    double back = 0.0;    // the year they are due
    bool out() const { return to >= 0; }
};

// What a community reaches this season, and who does the work. Cells of nothing are -1.
struct Work {
    std::array<int32_t, kCells> cell{{-1, -1, -1, -1, -1, -1, -1}};
    std::array<float, kCells> camps{};
    std::array<float, kCells> home{};  // of their food there, what reaches home
    float lost = 0.0f;    // share of hands spent moving and carrying
};

// A year's food in reach, as LandYield counts it, before the hands that gather it.
struct Reach {
    double wild = 0.0, water = 0.0, herd = 0.0;
};

struct Life {
    bool on = false;
    Rules rules;
    Work work;
    Reach year, season;       // an ordinary year's growth; and with what stands on the ground, this season's
    double stay = 0.0;        // how far they mean to live here all year, 0 to 1
    double tension = 0.0;     // 0 to 1
    double bent = 0.0;        // for going to see, 0 to 1
    double lean = 0.0;        // bad years remembered (each fades over about ten)
    double learnt = 0.0;      // of growing a crop, 0 to 1: at 1 they can start
    double skill = 0.0;       // and how practised they are, 0 to 1
    double fed = 1.0;         // food a head an ordinary year gives them here
    double scouted = -1e9, parted = -1e9;
    int32_t hungry = 0;       // hungry seasons of the last eight or so
    Party party;
    std::vector<Place> known;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

struct Counts {
    std::array<double, kWhats> events{};
    std::array<double, kWhats> people{};
    std::array<double, kReasons> founded{};             // foundings, by their strongest reason
    std::array<double, kReasons> weight{};              // and what each reason added, over all of them
    std::array<double, kStays> stayed{};
    std::array<double, 4> lived{};                      // person-years: on the move, in camps, settled, in villages
    std::array<double, 4> hands{};                      // person-years of work: gathering, plots, moving and carrying, scouts
    double built = 0.0, cleared = 0.0;                  // food that fed people while they built, and cleared ground
    double born = 0.0, died = 0.0;                      // of hunger
    double dead = 0.0;                                  // of anything: hunger, sickness, weather, beasts, war (the scouts lost and the
                                                        // last of a place that ended are in `people`)
    double fare = 0.0, left = 0.0, helped = 0.0;        // food eaten on the way, left behind, and given to kin
    double by_sea = 0.0;
};

// One community's yearly weighing, as a research run can ask to have it written down. Never saved, and changes nothing.
struct Option {
    Place place;
    float score = -1e9f, there = 0.0f;
    std::array<float, kReasons> reasons{};
    std::array<float, kCosts> costs{};
};
struct Look {
    float years = 0.0f, here = 0.0f, people = 0.0f, leaving = 0.0f;
    int32_t group = -1, cell = -1;
    int32_t outcome = 0;                     // a Stay, or -1: they went
    int32_t places = 0, poor = 0, shores = 0, poor_shores = 0;  // free places in mind, and those that would not feed them; over water
    Option best, over_water;
};
// And one season of a community: what it brought in by kind (as economy.h orders food), ate and kept, in what weather.
struct Season {
    int32_t season = 0, group = -1, cell = -1;
    uint8_t home = 0, way = 0;
    float people = 0.0f, fields = 0.0f, grain = 0.0f, herd = 0.0f, fish = 0.0f, wild = 0.0f, used = 0.0f, stores = 0.0f, hunger = 0.0f, rain = 1.0f, river = 1.0f;
};

// The society's part.
struct State {
    Rules rules;
    std::vector<Event> events;
    double unkept = 0.0;                // events past kMostEvents (the counts have them)
    Counts counts;
    std::vector<float> drawn;           // per cell, how much of the standing food is gone, 0 to 1
    std::vector<int32_t> used;          // cells where some is, in the order they were first used
    std::vector<float> camps;           // per cell, everyone's camps this season (worked out each season)
    std::vector<int32_t> worked;
    std::vector<std::pair<int32_t, float>> takings;  // what each took this season, until all have
    bool trace = false;                 // research only: keep `looks`
    std::vector<Look> looks;
    std::vector<Season> seasons;
    bool on() const { return rules.any(); }
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

const char *what_name(What w);      // "founded", "moved", ...
const char *reason_name(Reason r);
const char *rules_name(const Rules &r);  // "none", "ground", "ground+branch", "ground+gradual", "all" (Phase 7's), "refined"
const char *stay_name(Stay s);

// The land as a community on this account reaches it (unchanged for any other).
void narrow(LandYield &y, const Group &g, const Reach &r);

}  // namespace dawn
}  // namespace societas
