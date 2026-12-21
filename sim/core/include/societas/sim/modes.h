#pragma once
// Sandbox and Chronicles: two ways to play Part 2 on the same world.
//
// Part 1 is the same in both: unrestricted planet shaping. When the first
// tool users are named the player chooses how to go on, on the planet they
// just made:
//
// - Sandbox continues that freedom. Every intervention Chronicles has, the
//   broad land brush and direct edits of what villages hold, with no Mana,
//   no Acumen and no earned gates, at every speed. The people still answer
//   through the simulation: a free tool doesn't decide what they do with it.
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
//
// Saves from before the modes (version 49 and older) play by the rules they
// were made under ("Classic": every speed, Mana and Acumen spent) until the
// player chooses a mode for them; their Mana, Acumen and history are kept.
#include <cstdint>
#include <string>
#include <vector>

#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

enum class PlayMode : uint8_t {
    Unchosen = 0,    // Part 1, and Part 2 until the species is named and a mode chosen
    Sandbox = 1,
    Chronicles = 2,
    Classic = 3,     // a save from before the modes: the old rules, until the player chooses
};
constexpr int32_t kLastPlayMode = 3;
const char *play_mode_name(PlayMode m);  // "Sandbox", "Chronicles", ...

namespace modes {
// Chronicles' fastest ordinary speed: a year a second (society::kSpeeds index).
constexpr int kChroniclesTopSpeed = 6;
// The generation's jump: how far, and how long an intervention must hold to earn it.
constexpr double kJumpYears = 30.0;
constexpr int kHoldSeasons = 8;           // two years
constexpr double kHoldShare = 0.5;        // the community keeps at least this share of its people
constexpr int kHeldAcumen = 1;            // what an intervention that held earns in Chronicles
constexpr size_t kMaxWatches = 12;        // interventions followed at once (the oldest settled ones go first)
constexpr size_t kMaxReport = 7;          // concrete changes shown after a jump
constexpr size_t kMaxEdits = 2000;        // resource edits kept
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
ModeRules mode_rules(PlayMode m);

// --- Resources ---------------------------------------------------------------------------

// The resource editor works on two different things. A natural source is the
// land itself: a forest, a bed of ore, a salt pan, a fishing ground, the wild
// ancestors of crops and herds. People still have to find it, reach it, have
// the skill to work it and want what it gives. Goods are what a village
// already holds: grain in its stores, timber in its yards. A forest is not a
// timber stockpile and a deposit is not a shipment.
enum class ResourceKind : int32_t {
    Forest = 0,    // timber's source: the land's forest cover
    Deposit = 1,   // a bed of a mineral (economy::kCopper..kSulfur) under the ground
    Salt = 2,      // a salt source: a pan, a spring, a lake shore
    Fish = 3,      // a fishing ground on a river, lake or coast
    Wild = 4,      // the wild ancestor of a crop, fibre plant or herd (living::kind)
    Stock = 5,     // goods a village holds (economy::Good), Sandbox only
};
constexpr int32_t kLastResourceKind = 5;
constexpr bool natural_source(ResourceKind k) { return k != ResourceKind::Stock; }
const char *resource_kind_name(ResourceKind k);

namespace resources {
// Chronicles' Mana prices, for one district (more rings cost more, in Sandbox they are free).
constexpr double kForestCost = 6.0;
constexpr double kDepositCost = 10.0;
constexpr double kSaltCost = 12.0;
constexpr double kFishCost = 8.0;
constexpr double kWildCost = 10.0;
// How much one edit changes the land.
constexpr double kForestStep = 0.5;   // of the forest index (0 bare to 1 deep forest)
constexpr double kFishStep = 1.0;     // fishing grounds: +1 doubles the catch, -1 empties it
constexpr double kMaxFish = 3.0;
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
};

// --- Interventions followed, and the generation's jump -----------------------------------

// An intervention the player made at a place, followed until it shows whether it held.
struct Watch {
    int32_t record = -1;        // the record's entry for it
    int32_t group = -1;         // the community it landed on (-1: none near)
    int32_t cell = -1;
    int64_t season = 0;         // when it was made
    double people = 0.0;        // the community's people then
    std::string place, what;
    uint8_t state = 0;          // 0 followed, 1 held, 2 did not hold
    std::string outcome;        // in words, once judged
    double judged_years = -1.0;
    bool held() const { return state == 1; }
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
        uint32_t practices = 0;   // bit per practice in use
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
    bool load(ByteReader &r, int cells, int32_t next_record);
};

}  // namespace societas
