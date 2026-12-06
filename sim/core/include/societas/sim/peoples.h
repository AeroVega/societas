#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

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
constexpr double kApartYears = 100.0;   // a century out of touch makes a people of their own
constexpr double kMinPopulation = 100.0;  // and they must be at least this many
constexpr int kMaxPeoples = 12;
// Pioneers: when the land near a crowded group is full, some go farther,
// along routes, to the best free land they can reach.
constexpr double kPioneerCost = 18.0;
constexpr double kPioneerShare = 0.2;
constexpr double kPioneerCooldownYears = 30.0;
constexpr int kPioneersPerYear = 2;
// Trade.
constexpr double kMarketKm = 150.0;     // the groups near a route's end trade along it
constexpr double kFoodRange = 30.0;     // a route this long eats all the food carried on it
constexpr double kTradeShare = 0.25;    // of the givers' surplus, a season
constexpr double kKeepYears = 0.6;      // stores they keep back before they give any
constexpr double kNeedFood = 0.95;      // food for the year ahead below which a people asks for help
constexpr double kSaltSpoilPerYear = 0.05;  // stores spoil this fast with salt (people::kSpoilPerYear without)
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
constexpr double kMarkYears = 40.0;     // burned and abandoned places show this long
}  // namespace peoples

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
    ContactState state = ContactState::Met;
    double last_trade_years = -1e9, last_raid_years = -1e9;
    double food_ab = 0.0, food_ba = 0.0;  // food carried this year (person-years), a to b and b to a
    double food_total = 0.0;        // all the food ever carried
    double carried_last = 0.0;      // sprint 9: food carried both ways in the last full year (the route's traffic)
    int32_t lean_years_carried = 0; // seasons when the food carried kept hunger away
    bool salt_ab = false, salt_ba = false;  // salt goes a to b, b to a
    int32_t threat_ab = 0, threat_ba = 0;   // seasons a has gone hungry beside b's full stores (and the reverse)
    int32_t threat_record = -1;     // the open warning of a raid
    int32_t record = -1;            // the meeting's entry
    int32_t trade_record = -1, salt_record = -1, raid_record = -1;
    int32_t raids = 0;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

enum class MarkKind : int32_t { Burned = 0, Abandoned = 1, OldVillage = 2 };
constexpr int32_t kLastMarkKind = 2;

// A place on the land marked by what happened there. Burned and abandoned
// places fade after peoples::kMarkYears; an old village site (sprint 8: a
// village that moved above the flood line after a flood its people
// remember) stays for good, with a short clue that reads even when the
// record has let the entries it came from go.
struct Mark {
    int32_t cell = -1;
    double years = 0.0;
    MarkKind kind = MarkKind::Burned;
    int32_t people = -1;            // the people who lived there
    // Sprint 8, an old village site.
    int32_t toward = -1;            // the neighbouring cell its people built toward
    int32_t group = -1;             // the village that moved
    int32_t myth = -1;              // the story they tell of the flood
    int32_t record = -1;            // the entry that tells of the move above the flood line
    std::string clue;               // what the place says about itself, in words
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
    // The outline: an edge of a cell a people uses, where the land beyond
    // isn't theirs (another people's, no one's, or sea). Mixed cells bound
    // both their peoples. `edge_inside` is the cell the edge belongs to.
    std::vector<Vec3> edge_a, edge_b;
    std::vector<int32_t> edge_people, edge_inside;
};
struct Group;
class HexGrid;
LandUse land_use(const std::vector<Group> &groups, const HexGrid &grid, const std::vector<float> &elevation, double sea_m);

// A people's name, from the world's seed: every world has its own sound.
std::string people_name(uint64_t seed, int32_t id);
// A person's name in the same sound.
std::string person_name(uint64_t seed, uint64_t key);

// What makes a cell slow to cross, in days on easy ground (1 is an easy
// cell, about 28 km): its parts, so the record can name a barrier.
struct TravelCost {
    double base = 1.0, height = 0.0, desert = 0.0, cold = 0.0, sea = 0.0, river = 0.0;  // river is a saving (<= 0)
    double total() const { return base + height + desert + cold + sea + river; }
};

}  // namespace societas
