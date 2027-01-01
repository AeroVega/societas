#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <unordered_set>
#include <vector>

#include "societas/sim/culture.h"
#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

struct Society;
struct Group;
class SocietyWorld;

// Peoples that geography sets apart (sprint 7). The first tool users begin
// as one people; groups that settle land the others rarely reach (behind
// mountains, desert or sea, or simply far away) drift apart, and after a
// century out of touch they are a people of their own: their own name, their
// own way of life from their own land. When peoples' ranges meet, what each
// has and lacks, and the route between them, decide whether they trade, raid
// or keep apart. Nothing here knows the player.
//
// Facts first (the decision log has each number and its bend):
// - On foot, people cover 20 to 30 km a day on easy ground and a third of
//   that in mountains; deserts and cold ground slow them more. Canoes along a
//   shore make 30 to 50 km a day; crossings out of sight of land were rare
//   and deadly before seafaring. Rivers were roads.
// - Dialects drift into separate languages over 500 to 1,000 years apart;
//   pottery, dress and custom change within a few generations. Even along
//   an unbroken chain of villages, speech changes from one end to the other
//   (a dialect continuum): people a month's walk apart rarely meet.
// - Hauled overland, grain feeds its carriers: past 100 to 200 km a load of
//   grain is eaten on the way. By water it travels far. Salt, light and
//   precious, was traded across hundreds of kilometres: it cures meat and
//   fish, so stores keep.
// - Raids came from hunger and short land, along open routes, at the nearest
//   full granaries; settlements burned and were abandoned, and peoples were
//   pushed back.
namespace peoples {
constexpr double kTouchCost = 10.0;     // groups linked by routes this short (about 10 days on easy ground) stay one people
constexpr double kHomeReach = 20.0;     // and they drift apart beyond this many days' travel from their people's homeland
constexpr double kContactCost = 24.0;   // peoples whose routes come this close have met
constexpr double kRaidCost = 12.0;      // raids need an open route
constexpr double kApartYears = 100.0;   // a century out of touch (sprint 9: and ways of their own) makes a people of their own
// Sprint 9: distance alone doesn't part a people. A cluster out of touch
// (no chain of short routes to its people's heart) becomes a people of its
// own only when it also lives differently from them, and has for two
// generations: a different way of life, salt that the others lack (or the
// reverse), or a remembered habit the others don't keep (building above a
// flood line). Back in touch, the count starts over.
constexpr double kDivergeYears = 50.0;
constexpr double kDriftNoticeYears = 25.0;  // the record tells of a drift this old (and apart this long)
enum Practice : int32_t { kPracticeWay = 1, kPracticeSalt = 2, kPracticeFlood = 4 };
constexpr double kMinPopulation = 100.0;  // and they must be at least this many
// Planetwide: room for the peoples of a settled planet (12 before). The
// count still has a ceiling: contacts grow with the pairs of peoples, and
// the view gives each its own look.
constexpr int kMaxPeoples = 48;
// Pioneers: when the land near a crowded group is full, some go farther,
// along routes, to the best free land they can reach.
constexpr double kPioneerCost = 18.0;
constexpr double kPioneerShare = 0.2;
constexpr double kPioneerCooldownYears = 30.0;
constexpr int kPioneersPerYear = 2;
// Trade.
constexpr double kMarketKm = 150.0;     // the groups near a route's end trade along it
constexpr double kKeepYears = 0.6;      // stores they keep back before they give any
constexpr double kNeedFood = 0.95;      // food for the year ahead below which a people asks for help
// Raids.
constexpr double kRaidHungry = 0.4;     // the raiders' food for the year ahead below this (or hunger already)
constexpr int kThreatSeasons = 2;       // seasons of it before the warning; a season more, and they raid
constexpr double kRaidRich = 0.5;       // the target's stores, years of food per person, above this
constexpr double kRaidGap = 0.25;       // and this much better fed than the raiders (food for the year ahead)
constexpr double kRaidTake = 0.35;      // the share of the target's stores taken
constexpr double kRaidCarry = 0.7;      // the share of it carried home
constexpr double kRaidKill = 0.03;      // the share of the target's people killed
constexpr double kRaidCooldownYears = 12.0;  // after a raid, both sides keep away this long
constexpr double kAbandonFood = 0.3;    // a raided place with less food per person than this is abandoned
// Memory.
constexpr double kTradeYears = 10.0;    // trading while trade happened this recently
constexpr double kRaidYears = 20.0;     // hostile (no trade) while a raid happened this recently
}  // namespace peoples

// Planetwide: voyages. A people that has learned to sail out of sight of land
// (economy.h's seafaring) can, when the land near a crowded port is full,
// send a boatload of its people across the open sea to land no one lives on:
// an island, or another shore. How far they dare grows with the generations
// they have sailed. Across the water the voyagers rarely see the rest of
// their people again: out of touch, and living from new land, they may in
// time become a people of their own (sprint 7's peoples apart).
// Facts first:
// - The first open-sea crossings were short: Wallacea's gaps of 30 to
//   90 km, Taiwan to Luzon (about 350 km of sea with islands between).
// - With experience reach grew: Lapita voyagers crossed about 850 km of open
//   sea to Fiji and Tonga within a few centuries; Polynesians reached
//   Hawaii, Rapa Nui and Aotearoa (2,000 to 4,000 km) a thousand to two
//   thousand years after the first long crossings. Norse ships crossed about
//   1,000 km a leg to Iceland and Greenland.
// - Voyaging canoes and early sailing ships made 100 to 200 km a day; a
//   crossing of weeks needed stores of food and water and a crew of
//   tens; settler fleets carried a few dozen to a few hundred people.
// - Most voyages were deliberate: settlers sought land when good land at
//   home was taken, often following birds, clouds and drifting wood.
namespace voyages {
constexpr double kSailKmPerDay = 80.0;   // across open sea, stops and contrary winds included (trade's kSailDays at 28 km a cell)
constexpr double kFirstDays = 4.0;       // days under sail out of sight of land, when a people first sails (about 320 km)
constexpr double kFarDays = 40.0;        // and after many generations of sailing (about 3,200 km)
constexpr double kLearnYears = 1200.0;   // the years of seafaring between the two
constexpr double kShare = 0.15;          // of the port's people who go
constexpr double kMinVoyagers = 40.0;    // a boatload at least
constexpr double kPortCooldownYears = 25.0;  // a port sends a fleet at most once a generation
constexpr int kPerYear = 2;              // fleets that sail in a year, across all peoples
constexpr double kSailChance = 0.35;     // a crowded port with boats sails in a given year with this chance (seeded)
// Voyages of contact: now and then a sailing people's port puts out to see who lives on the other shores within
// its reach. A meeting over the sea lasts while ships keep coming.
constexpr double kEnvoyChance = 0.1;     // a sailing people sends such a voyage in a given year with this chance (seeded)
constexpr int kEnvoysPerYear = 3;        // such voyages in a year, across all peoples
constexpr double kSeaHoldYears = 40.0;   // and a meeting over the sea lapses when none has sailed for this long
constexpr double kReunionYears = 200.0;  // near kin out of touch this long are meeting again (once for a people)
}  // namespace voyages

// Sprint 9: war. A raid is a season's grab at a neighbour's stores; a war is
// a struggle over land both peoples work. It begins when the land they share
// is worth fighting for and one side is pressed (short of food or of land)
// near it for seasons in a row. While it lasts there is no trade between
// them, and every season both sides lose people and stores on the shared
// ground; where one side is much weaker there, its villages leave. It ends
// when one side no longer works the shared ground, or when both are worn out.
// The player can only change the land and the weather: rain on the pressed
// side before it begins takes away its reason; a fed side fights harder.
// Facts first: early wars were mostly about land and water; most were
// seasonal campaigns rather than pitched battles, and a hard year turned
// raids into wars of conquest. Deaths in early warfare ran to a few percent
// of a people a year.
namespace war {
constexpr double kStake = 3000.0;        // shared ground that feeds this many people (a year) is worth fighting over
constexpr int kMinCells = 2;              // and is more than a single district
constexpr int kPressSeasons = 4;          // pressed a whole year, they go to war
constexpr double kPressed = 0.6;          // food for the year ahead below this near the shared ground
constexpr double kHungry = 0.05;          // or this share of a season's need unmet
constexpr double kCrowded = 0.25;         // or this much of the harvest lost to crowding
constexpr double kLoss = 0.012;           // a season of war kills this share of the front's people (more on the weaker side)
constexpr double kBurned = 0.08;          // and burns this share of their stores
// The front moves by the balance of strength, season after season: when
// the stronger side's edge adds up to a whole (an edge of a quarter, four
// seasons), the weaker side's weakest village on the shared land leaves.
constexpr double kPushVillage = 1.0;
constexpr int kEasedSeasons = 8;          // the side that went to war at ease for two years: it ends
constexpr double kAtEase = 0.75;          // at ease: food for nine months or more, no one hungry, room to farm
constexpr int kMaxSeasons = 48;           // twelve years of war wear both sides out
constexpr double kPeaceYears = 60.0;      // no new war between them this long after one
}  // namespace war

// How a people lives, from the land most of them live on.
enum class LifeWay : int32_t { Foragers = 0, Fishers = 1, Herders = 2, Farmers = 3, RiverFarmers = 4 };
constexpr int32_t kLastLifeWay = 4;
const char *life_way_name(LifeWay w);   // "hunters and gatherers", "fishers", "herders", "farmers", "river farmers"
const char *life_way_food(LifeWay w);   // what they live on, in words

struct People {
    int32_t id = 0;
    int32_t parent = -1;            // the people they split from (-1: the first)
    std::string name;               // empty: the species' own name (the first people, until renamed)
    bool renamed = false;           // the player named them
    double founded_years = 0.0;
    Vec3 home{0.0, 0.0, 1.0};       // where most of them lived when they became a people
    std::string barrier;            // what set them apart, in words ("the mountains to the west")
    std::string origin;             // the people they split from, in words, as it was called then
    // Worked out once a year (saved, so the view and the record agree).
    LifeWay way = LifeWay::Foragers;
    bool salt = false;              // salt on their own land
    bool salt_traded = false;       // salt reaches them by trade
    double population = 0.0;
    int32_t groups = 0;
    // Sprint 11: seafaring.
    double sail_since = -1.0;       // when they learned to sail out of sight of land (-1: not yet)
    double boat_years = 0.0;        // years a coastal village of theirs has had timber and fiber for boats
    int32_t sail_record = -1;
    // Planetwide (saved in the appendix): their voyages to new land.
    int32_t voyages = 0;            // fleets that found land and stayed
    double last_voyage_years = -1e9;
    // Knowledge travels: their beliefs, words and political organization (sim/culture.h).
    PeopleCulture culture;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

enum class ContactState : int32_t { Met = 0, Trading = 1, Raiding = 2 };

// Two peoples whose ranges have met, and the route between them.
struct Contact {
    int32_t a = -1, b = -1;         // people ids, a < b
    double cost = 0.0;              // the route, in days on easy ground
    int32_t group_a = -1, group_b = -1;  // the groups at the route's ends
    std::vector<int32_t> path;      // its cells, from group_a's to group_b's
    double met_years = 0.0;
    bool current = true;            // within reach at the last count
    bool sea = false;               // they reach each other by ships, not overland (saved in the appendix)
    double seen_years = -1e9;       // when they last reached each other
    int32_t reunions = 0;           // 1 once they have found each other again after a long time apart
    ContactState state = ContactState::Met;
    double last_trade_years = -1e9, last_raid_years = -1e9;
    double food_ab = 0.0, food_ba = 0.0;  // food carried this year (person-years), a to b and b to a
    double food_total = 0.0;        // all the food ever carried
    double carried_last = 0.0;      // sprint 9: food carried both ways in the last full year (the route's traffic)
    // Sprint 9: war.
    bool war = false;
    double war_since = -1.0, war_ended_years = -1e9;
    int32_t war_seasons = 0;
    int32_t pressed_a = 0, pressed_b = 0;  // seasons in a row each side has been pressed near the shared ground
    int32_t war_record = -1;
    int32_t war_cells = 0, war_cells_start = 0;  // shared ground now, and when it began
    double war_stake = 0.0;         // what the shared ground feeds, people a year
    double war_deaths_a = 0.0, war_deaths_b = 0.0;
    double war_strength_a = 0.0, war_strength_b = 0.0;  // on the front, last season
    int32_t war_left_a = 0, war_left_b = 0;              // villages each side has left
    double war_push = 0.0;          // the front's balance: up to kPushVillage toward a's losing a village, down toward b's
    int32_t war_by = -1;            // the people that went to war (pressed)
    int32_t war_eased = 0;          // seasons in a row they have not been pressed
    Vec3 war_place{0.0, 0.0, 1.0};  // the shared ground's middle
    int32_t lean_years_carried = 0; // seasons when the food carried kept hunger away
    bool salt_ab = false, salt_ba = false;  // salt goes a to b, b to a
    int32_t threat_ab = 0, threat_ba = 0;   // seasons a has gone hungry beside b's full stores (and the reverse)
    int32_t threat_record = -1;     // the open warning of a raid
    int32_t record = -1;            // the meeting's entry
    int32_t trade_record = -1, salt_record = -1, raid_record = -1;
    int32_t raids = 0;
    // Sprint 11: food that arrived each way this season (worked out each season, not saved).
    double season_ab = 0.0, season_ba = 0.0;
    // Knowledge travels: go-betweens and grudges (sim/culture.h).
    ContactCulture culture;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

// Burned: a raided or fought-over place its people still live in. Abandoned:
// one they left (a raid's flight, a war's front). OldVillage: the riverbank
// site a village left for the valley side after a flood its people remember.
enum class MarkKind : int32_t { Burned = 0, Abandoned = 1, OldVillage = 2 };
constexpr int32_t kLastMarkKind = 2;

// What ended or scarred the place; only causes the simulation records.
enum class RuinCause : int32_t { Raid = 0, War = 1, Flood = 2, Decline = 3 };  // Decline: a town's quarter left as it shrank
constexpr int32_t kLastRuinCause = 3;

// Sprint "Ruins That Remain": a place marked by what happened there, kept as
// evidence only (it gives nothing and changes nothing). It is also the ruin's
// record: what it was made of, how big it was and what outlasts houses are
// kept as they were when it ended, because a people's look is derived and
// moves on. How worn it is comes from the years since (sim/ruins.h), never
// saved. Every mark carries the record entry that tells its ending and a
// clue that reads when the record has let the entry go. A raid's or war's
// burning and leaving are one mark (kind Abandoned, `burned`).
struct Mark {
    int32_t cell = -1;
    double years = 0.0;             // when it ended
    MarkKind kind = MarkKind::Burned;
    int32_t people = -1;            // the people who lived there
    // Sprint 8, an old village site.
    int32_t toward = -1;            // the neighbouring cell its people built toward
    int32_t group = -1;             // the village that moved
    int32_t myth = -1;              // the story they tell of the flood
    int32_t record = -1;            // the entry that tells of the ending (the raid, the war, or the move above the flood line)
    std::string clue;               // what the place says about itself, in words
    // Ruins That Remain (save version 20).
    RuinCause cause = RuinCause::Raid;
    bool burned = false;            // fire took it
    int32_t material = 0;           // look::Wall of its people then (0 daub, 1 timber, 2 mudbrick, 3 stone)
    float reclaim = 0.5f;           // how fast the land takes it back, 0 dry or cold .. 1 warm and wet (ruins::reclaim_of)
    uint32_t works = 0;             // what outlasts houses, ruins::Works bits
    int32_t homes = 1;              // houses it had
    int32_t level = 0;              // SettlementLevel it had
    double later_years = -1.0;      // when a later village first stood on this cell or beside it (-1: none yet)
    int32_t later_people = -1;      // and whose
    // Where in its district it stood, as Group::site_rule and Group::toward tell it for a living place
    // (save version 52), and the side it had built uphill toward after a flood, or -1.
    int32_t site_rule = 0;
    int32_t market = -1;
    int32_t uphill = -1;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

// Sprint 9: the land each people uses, for the map's outlines. Nothing here
// is a claim: a cell is a people's because their villages live on it or work
// it, and only then.
// - A group's own district (its cell) is its people's.
// - Its fields, pasture and gathering grounds reach into the neighbouring
//   districts (the free land between villages: sprint 7 keeps one free cell
//   between them); herders' animals range a ring farther.
// - A people uses a cell when its groups' reach there adds up to kUses. Where
//   two peoples both do, the cell is mixed; where nobody does, it is no
//   one's. Sea is no one's.
namespace landuse {
constexpr double kOwn = 1.0;
constexpr double kReach = 0.5;       // each neighbouring district
constexpr double kHerdReach = 0.5;   // herders: the ring beyond
constexpr double kUses = 0.5;
}  // namespace landuse

struct LandUse {
    // Per cell used: the people that uses it most, and a second people that
    // uses it too (mixed land), or -1.
    std::vector<int32_t> cell, people, other;
    // Sprint 12 (review F4.2): any further peoples that use a cell, by their
    // reach there (most first): cell i's are more[more_begin[i] .. more_begin[i + 1]).
    // The view draws the first two; the rules count them all.
    std::vector<int32_t> more_begin, more;
    // Whether people p uses the cell at index i, and whether a and b both do.
    bool uses_at(size_t i, int32_t p) const;
    bool shares_at(size_t i, int32_t a, int32_t b) const { return a != b && uses_at(i, a) && uses_at(i, b); }
    // The outline: an edge of a cell a people uses, where the land beyond
    // isn't theirs (another people's, no one's, or sea). Mixed cells bound
    // both their peoples. `edge_inside` is the cell the edge belongs to.
    std::vector<Vec3> edge_a, edge_b;
    std::vector<int32_t> edge_people, edge_inside;
};
class HexGrid;
LandUse land_use(const std::vector<Group> &groups, const HexGrid &grid, const std::vector<float> &elevation, double sea_m);
// Sprint 9: the outline of the land two peoples share (what a war between
// them is fought over): each edge of a shared cell whose neighbour isn't shared by both.
struct SharedOutline {
    std::vector<Vec3> a, b;
    std::vector<int32_t> inside;
};
SharedOutline shared_outline(const LandUse &land, const HexGrid &grid, int32_t a, int32_t b);

// Names from the world's seed: every world has its own sound.
// A person's name in the same sound.
std::string person_name(uint64_t seed, uint64_t key);
// Towns and Cities: a place's name, given by the people who found it.
// A name for a place `g` as its people would say it (names.cpp): no place living or remembered in this
// world has it (NameBook::used). Related peoples' places sound related. About one in four is named after
// what is there: "New Paika" (`parent`, where its founders came from), a ford, a harbour, who led them.
// The caller keeps it (NameBook::keep).
std::string choose_place_name(const Society &s, SocietyWorld &world, const Group &g, const Group *parent);
// And one for a people that has become its own.
std::string choose_people_name(const Society &s, uint64_t seed, int32_t id);
// Sprint 11 (playtest): the land is named in regions, in the world's sound:
// each region is one cell of a coarse grid (level 5, about 220 km across on
// an Earth-sized planet), so its name depends only on the seed and the place.
constexpr int kRegionLevel = 5;
// Towns and Cities: the names the player gave things the world named (a people's and a
// place's own name live with them): a region, and a volcano or a fault. Saved with the society.
struct NameBook {
    std::map<int32_t, std::string> regions;   // a cell of the kRegionLevel grid
    std::map<int64_t, std::string> features;  // feature_key(kind, feature)
    std::map<int32_t, std::string> lives;     // a Great Person (their place in Society::lives); their given names are not saved
    // Every name a place of this world has had, as print() reads it: a place that is gone keeps its own.
    std::unordered_set<uint64_t> used;
    static uint64_t print(const std::string &name);
    void keep(const std::string &name) { used.insert(print(name)); }
    static int64_t feature_key(int32_t kind, int32_t feature) {
        return (static_cast<int64_t>(kind) << 32) | static_cast<uint32_t>(feature);
    }
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, uint32_t version);
};
// The region a direction lies in (a cell of the kRegionLevel grid).
int32_t region_at(const Vec3 &dir);
// Its name: the player's, or the world's own.
std::string region_name(uint64_t seed, const Vec3 &dir, const NameBook *book = nullptr);

// What makes a cell slow to cross, in days on easy ground (1 is an easy
// cell, about 28 km): its parts, so the record can name a barrier.
struct TravelCost {
    double base = 1.0, height = 0.0, desert = 0.0, cold = 0.0, sea = 0.0, river = 0.0;  // river is a saving (<= 0)
    double total() const { return base + height + desert + cold + sea + river; }
};

}  // namespace societas
