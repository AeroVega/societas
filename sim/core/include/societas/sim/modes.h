#pragma once
// Sandbox and Chronicles: two ways to play Part 2 on the same world.
//
// Part 1 is the same in both: unrestricted planet shaping. When the first
// tool users are named the player chooses how to go on, on the planet they
// just made:
//
// - Sandbox continues that freedom. Every intervention Chronicles has, the
//   broad land brush and direct edits of what villages hold, with no Mana,
//   no Acumen and no earned gates. Live time runs at up to a year a second;
//   Time Jump moves decades forward explicitly whenever the player chooses.
//   The people still answer through the simulation: a free tool doesn't
//   decide what they do with it.
// - Chronicles is about the people. Mana pays for precise changes to the
//   physical world (a forest planted, a deposit added or taken away), Acumen
//   for what people can do together (a bridgewright, a shared granary,
//   interpreters). Time runs paused or at ordinary speeds; a generation's
//   jump is earned by an intervention that holds, and taken when the player
//   chooses.
//
// The same commands and consequences serve both: the mode decides access,
// cost and scale where a command executes (Society::can_pay, pay,
// can_pay_acumen, pay_acumen and Simulation::max_speed_index), not only in
// the interface.
#include <cstdint>
#include <string>
#include <vector>

#include "societas/sim/culture.h"
#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

enum class PlayMode : uint8_t {
    Unchosen = 0,    // Part 1, and Part 2 until the species is named and a mode chosen
    Sandbox = 1,
    Chronicles = 2,
};
constexpr int32_t kLastPlayMode = 2;
const char *play_mode_name(PlayMode m);  // "Sandbox", "Chronicles", ...

namespace modes {
// Chronicles' fastest ordinary speed: a week a second (society::kSpeeds index), so that the
// thirty years an act earns are worth having (owner's decision, December 24, 2026).
constexpr int kChroniclesTopSpeed = 4;
// Sandbox's fastest live continuous speed: a year a second (society::kDefaultSpeed).
// Faster forward progress uses the explicit Time Jump mechanic.
constexpr int kSandboxTopSpeed = 6;
// The generation's jump: default length (Chronicles' earned jump), Sandbox's allowed range,
// and how long an intervention must hold to earn it in Chronicles.
constexpr double kJumpYears = 30.0;
constexpr double kMinJumpYears = 1.0;
constexpr double kMaxJumpYears = 100.0;
constexpr int kHoldSeasons = 8;           // two years
constexpr int kFindSeasons = 60;          // a deposit or a wild kind: fifteen years for someone to find or take it up
constexpr int kPassSeasons = 40;          // a pass: ten years for travellers to take it up
constexpr int kMaxSeasons = 128;          // the longest any goal waits (a teacher, to the age of 32)
constexpr int kFairCargoes = 2;           // a trade fair: the cargoes that make one
constexpr double kHoldShare = 0.5;        // the community keeps at least this share of its people
// What counts as a difference (see Aim).
constexpr double kNeedFed = 0.97;         // eating less than this share of their need is want
constexpr double kCameThrough = 0.95;     // and eating this much two years on is coming through it
constexpr double kSteadyShare = 0.9;      // keeping this share of their people is coming through it
constexpr double kHarvestGain = 1.15;     // a harvest this much larger than when you acted
constexpr double kGrowth = 1.06;          // or this many more people
constexpr double kGoodsGain = 1.1;        // a good made this much more (or made at all, where it wasn't)
constexpr double kGoodsLoss = 0.75;       // or this much less, after a removal
constexpr double kTradeChange = 0.1;      // trade through a pass this much higher (opened) or lower (closed)
constexpr double kHarmLoss = 0.95;        // a plague or blight took hold: people (or harvest) at most this share
constexpr double kWeatherGain = 0.02;     // weather gave them at least this share of a year's food, beyond the weather they'd have had
constexpr int kHeldAcumen = 1;            // what an intervention that held earns in Chronicles
constexpr size_t kMaxWatches = 12;        // interventions followed at once (the oldest settled ones go first)
constexpr size_t kMaxReport = 7;          // concrete changes shown after a jump
constexpr size_t kMaxEdits = 2000;        // resource edits kept
// The verdict on a good that was to grow by kGoodsGain and didn't: what it really did, against the goal.
std::string short_of_goal(const std::string &good, double made, double before);
}  // namespace modes

// What a mode allows. One table: every check reads it.
struct ModeRules {
    bool pays = true;          // Mana and Acumen are spent (and checked)
    int top_speed = 9;         // the fastest speed index time may run at (society::kSpeeds)
    bool broad_land = false;   // the land brush reaches several rings and moves kilometres
    bool earned_jump = false;  // the generation's jump must be earned
    bool edit_stocks = false;  // goods people already hold can be added or taken directly
    bool chosen = false;       // Sandbox or Chronicles
};
// `observing`: a Chronicles world watched rather than managed (Society::observing). Its years run at any
// speed from a second to thirty years a second and may be let pass freely; what things cost and what may be changed stay Chronicles' own.
// `experimenting`: such a watcher has the environmental tools open, free and anywhere (Society::experimenting).
ModeRules mode_rules(PlayMode m, bool observing = false, bool experimenting = false);

// --- Resources ---------------------------------------------------------------------------

// The resource editor works on two different things. A natural source is the
// land itself: a forest, a bed of ore, a salt pan, a fishing ground, the
// soil's richness, the game and wild plants, the wild ancestors of crops and
// herds. People still have to find it, reach it, have the skill to work it and
// want what it gives. What people own is theirs already: grain in its stores,
// timber in its yards, the crops it sows and the herds it keeps. A forest is
// not a timber stockpile and a deposit is not a shipment. Every good the
// economy knows has a source here (grain: soil and wild crops; livestock and
// wool: wild herds; fibre: wild fibre plants; wild food: game; the rest by
// name), and every good can also be held.
enum class ResourceKind : int32_t {
    Forest = 0,    // timber's source: the land's forest cover
    Deposit = 1,   // a bed of a mineral (economy::kCopper..kSulfur) under the ground
    Salt = 2,      // a salt source: a pan, a spring, a lake shore
    Fish = 3,      // a fishing ground on a river, lake or coast
    Wild = 4,      // the wild ancestor of a crop, fibre plant or herd (living::kind)
    Stock = 5,     // goods a village holds (economy::Good), Sandbox only
    Soil = 6,      // the soil's richness: what fields, floodplains and pasture give
    Game = 7,      // game and wild plants: what gathering gives on the land (not the water's catch)
    Kept = 8,      // a crop or herd a village keeps (living::kind), Sandbox only
};
constexpr int32_t kLastResourceKind = 8;
// What people own (stores, crops sown and herds kept) changes only in Sandbox; the land, in both.
constexpr bool owned(ResourceKind k) { return k == ResourceKind::Stock || k == ResourceKind::Kept; }
constexpr bool natural_source(ResourceKind k) { return !owned(k); }
const char *resource_kind_name(ResourceKind k);

namespace resources {
// Chronicles' Mana prices, for one district (more rings cost more, in Sandbox they are free).
constexpr double kForestCost = 6.0;
constexpr double kDepositCost = 10.0;
constexpr double kSaltCost = 12.0;
constexpr double kFishCost = 8.0;
constexpr double kWildCost = 10.0;
constexpr double kSoilCost = 10.0;
constexpr double kGameCost = 6.0;
// How much one edit changes the land.
constexpr double kForestStep = 0.5;   // of the forest index (0 bare to 1 deep forest)
constexpr double kFishStep = 1.0;     // fishing grounds: +1 doubles the catch, -1 empties it
constexpr double kMaxFish = 3.0;
constexpr double kSoilStep = 0.5;     // richer: half again as much from fields and pasture; poorer: half as much
constexpr double kMinSoil = -0.9, kMaxSoil = 1.0;
constexpr double kGameStep = 0.5;     // game and wild plants, the same way
constexpr double kMinGame = -1.0, kMaxGame = 1.0;
constexpr int kMaxRings = 3;          // Sandbox: a district and up to three rings of them
constexpr double kWildRadiusKm = 120.0;
constexpr double kStockMax = 1e7;     // a single edit of goods, at most
}  // namespace resources

// One edit, as made. Natural sources are read from these by the world
// (SocietyWorld::set_sources); stocks and wild ranges were changed in place.
struct ResourceEdit {
    int32_t id = 0;
    int32_t cell = -1;
    ResourceKind kind = ResourceKind::Forest;
    int32_t good = -1;          // Deposit: the mineral; Wild: the living kind; Stock: the good
    bool add = true;
    double amount = 0.0;        // Forest: index change; Fish: factor change; Stock: units
    int32_t rings = 0;          // districts round the centre it reached
    int32_t group = -1;         // Stock: the village; others: the place nearest it then (-1: none)
    double years = 0.0;
    double cost = 0.0;          // Mana paid (0 in Sandbox)
    int32_t record = -1;
    std::string place;
    // What came of it, told once each (the record's later entries).
    bool found_told = false, trade_told = false, short_told = false;
    std::vector<int32_t> cells;  // the districts it changed
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

// What the world reads of the edits for one district.
struct SourceEdit {
    float forest = 0.0f;        // added to the forest index
    float fish = 0.0f;          // added to the fishing ground's factor (1 + fish)
    int8_t mineral = -1;        // -1: as the rock is; -2: none (taken); else the mineral added
    int8_t salt = 0;            // 1 added, -1 taken
    float soil = 0.0f;          // fields, floodplain and pasture times (1 + soil)
    float game = 0.0f;          // gathering on the land times (1 + game)
};

// --- Interventions followed, and the generation's jump -----------------------------------

// What an intervention was for, and so how the game judges whether it held.
// Every goal is worked out before the act is paid for (goal_of in sim/play.h,
// goals.cpp), with the numbers as they stand and the numbers it asks, and
// judged afterwards by the same ones. It is met when the act made the
// difference it was made for; a difference that shows and falls short of the
// goal is told as such, and so is none at all. What the act changed for good
// (Watch::lasting) is told apart from all three:
// - Weather (rain, clear skies, the climate tools): judged against the same
//   seasons without it. The game already reckons each village's food with
//   and without the player's weather (WeatherTrace, credit_events). At
//   settlement the target must gain at least 2% of a year's food and the
//   balance over all communities, including downwind, must be positive.
// - Relief (the land, ground eased, a spring) and River: a community in
//   want comes through it fed, with nine in ten of its people; one that was
//   not in want harvests a sixth more or grows by 6%. A river's result tells
//   the water, the harvest and the people each.
// - Goods (a forest, salt, fish, ore or stores, added or taken away): the
//   places there make a tenth more of the good (or a new route carries it);
//   after a removal, they make a quarter less of it and live on.
// - Find and Taken (a deposit laid, a wild kind let in): someone finds the
//   ore, or a place there comes to keep the kind, within fifteen years.
// - Pass: goods are carried through it (a tenth more, where some were already)
//   within ten years; closed, a quarter fewer pass. (Trade is how a pass was
//   judged before save version 56.)
// - Fair: two cargoes or more reach it the season it gathers.
// - Harm (plague, blight): it took hold. It never earns Acumen.
// - People (Acumen's rites, envoys and works): the community stays fed, at
//   peace and nine in ten strong, and gains in trade, people, food or a practice.
// - Teach (a Great Person born), by what they teach: a practice reaches a
//   community without it by the time they are 32; a bridgewright's country
//   builds a bridge, and a pilot's people sail the open sea, within ten years
//   of their first lessons at 16.
// - Peace (a peace council): the two peoples stay at peace for two years.
enum class Aim : uint8_t { Survive = 0, Relief, Goods, Find, Taken, Trade, Harm, People, Teach, Peace, Weather, Pass, River, Fair };
constexpr int32_t kLastAim = 13;

// How a followed act came out (Watch::state).
enum Verdict : uint8_t {
    kFollowed = 0,   // not judged yet
    kMet = 1,        // met its goal
    kNoChange = 2,   // nothing it was made for changed enough to measure
    kFellShort = 3,  // it changed the right way, by less than the goal
    kMissed = 4,     // it went the other way, or what it was for was lost
};

// An intervention the player made at a place, followed until it shows whether it held.
struct Watch {
    int32_t record = -1;        // the record's entry for it
    int32_t group = -1;         // the community it landed on (-1: none near)
    int32_t cell = -1;
    int64_t season = 0;         // when it was made
    double people = 0.0;        // the community's people then
    std::string place, what;
    uint8_t state = kFollowed;  // Verdict
    std::string outcome;        // in words, once judged
    double judged_years = -1.0;
    // What it was for (Aim), and the community as it was then.
    Aim aim = Aim::Survive;
    int32_t target = -1;        // Goods, Find: the good; Taken: the living kind; Teach: the life; Peace: one people
    int32_t other = -1;         // Goods, Trade, Pass: 1 added or opened, 0 taken or closed; Teach: the calling; Peace: the other people
    int32_t span = modes::kHoldSeasons;  // seasons it has to show
    bool need = false;          // Relief: in want. Weather: food warning or crisis before the cast.
    double years = 0.0;         // when it was made
    double fed = 1.0, harvest = 0.0, made = 0.0, trade = 0.0, reach_km = 0.0;
    double credit = 0.0;        // Weather: person-months of food it gave the community (with less the seasons without it)
    int32_t practices = 0, keepers = 0;
    std::vector<int32_t> cells; // Goods, Find, Pass: the districts changed
    std::string goal;           // what the game is waiting to see, with its numbers
    // Save version 56.
    double base = 0.0;          // Pass: goods a year through it then; River: the people its land could feed; Teach: bridges near
    double amount = 0.0;        // Pass: days it saves the way it changes most; Fair: goods brought; Teach: communities without the practice
    std::string detail;         // Pass: that way, in words; Teach: what they teach
    std::string caveat;         // what stands in the way of the goal, and whether it answers the trouble there ("" for nothing)
    std::string lasting;        // what the act changed for good, whatever came of the goal
    bool met() const { return state == kMet; }
};

// What an act would be judged by, in words, for its preview (Watch::goal and caveat; empty: nothing to judge).
struct ActGoal {
    std::string goal, caveat;
};

// One concrete change a jump found, with a place to visit.
struct JumpChange {
    int32_t kind = 0;           // JumpChangeKind
    std::string title, text;
    std::string voice, speaker; // a voice from there, when one spoke during the jump
    bool has_place = false;
    Vec3 place{0.0, 0.0, 1.0};
    int32_t group = -1;
    int32_t record = -1;
    bool hopeful = true;        // false: a loss or a disappointment
};
enum JumpChangeKind : int32_t { kChangeSite = 0, kChangeGrew = 1, kChangeLeft = 2, kChangeFounded = 3,
                                kChangePractice = 4, kChangeTrade = 5, kChangeMemory = 6, kChangeShrank = 7 };

// The world as it stood when a jump began (what the report compares with).
struct JumpBefore {
    struct Place {
        int32_t id = -1, cell = -1, rank = 0, level = 0, people = 0;
        float population = 0.0f;
        culture::Known practices;   // those in use
        std::string name;
    };
    std::vector<Place> places;
    std::vector<int32_t> practice_use;  // places using each practice
    int32_t next_route = 0, next_record = 0, next_myth = 0, next_voice = 0, next_group = 0;
    double population = 0.0;
};

struct Jump {
    double from_years = -1.0, to_years = -1.0;  // running while to_years >= 0
    int32_t record = -1;          // the record's entry for it
    int32_t watch_record = -1;    // the intervention that earned it (-1: free)
    JumpBefore before;
    bool running() const { return to_years >= 0.0; }
    // The last jump's report: what changed, and when it ended.
    std::vector<JumpChange> report;
    double report_from = -1.0, report_years = -1.0;
    double report_people_before = 0.0, report_people_after = 0.0;
};

struct ModesState {
    std::vector<Watch> watches;
    int32_t ready_record = -1;   // Chronicles: the held intervention that earns the next jump (-1: none yet)
    int32_t jumps = 0;
    Jump jump;
    std::vector<ResourceEdit> edits;
    int32_t next_edit = 0;
    bool jump_ready() const { return ready_record >= 0; }
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells, int32_t next_record, uint32_t version);
};

}  // namespace societas
