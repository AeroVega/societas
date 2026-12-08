#pragma once
#include <array>
#include <cstdint>
#include <string>

#include "societas/util/binary_io.h"

namespace societas {

// Knowledge travels (the culture sprint): what a people knows how to do,
// how it speaks, what it believes and how it coordinates, as four related
// parts of one identity. None of it is a score or a tree: each part is held
// by villages and peoples, changes for reasons the record can name, and
// shows on the land. Nothing here knows the player; nobody learns of a god.
//
// The four dimensions and how they touch (the causal chains the rules keep):
// - Practices (know-how) come from a village's own trouble (floods teach
//   banks and ditches, raids teach palisades, spoiled stores teach better
//   granaries), or travel along open trade links from villages that use
//   them. Hearing of one is not taking it up: a village uses a practice only
//   as far as its own land, materials and needs make sense of it (a herding
//   camp that hears of canals has no fields to water). Built works stay with
//   the place; habits travel with migrants. A practice fades when the reason
//   for it goes (a palisade nobody mends once the raiders are gone), never
//   because a route closed.
// - Language follows the peoples' lineage: peoples that parted long ago no
//   longer understand each other, which slows what passes between them;
//   sustained trade breeds go-betweens and shared trade talk without merging
//   the two. A practice taken up from a people whose speech is understood
//   keeps their word for it; otherwise the takers coin their own.
// - Beliefs grow from what a people lives through (floods survived, famine,
//   food that came from strangers in a lean year, the dead of a war), fade
//   when nothing renews them, and steer what they do: what they work at
//   together, what they store, whom they raid, how quickly they fight.
// - Political organization grows from settled villages, food shared between
//   them, collective works and war: bands, then councils of elders, then a
//   chief at a seat who takes a share of every village's harvest and gives
//   it back to the hungry. A chief can dig works no council can, and musters
//   more hands for a war, which takes them from the fields. Far or hungry
//   villages resent the chief's share, and a lost war can unseat him.
//
// Facts first (the decision log has each number and its bend):
// - Canals and flood banks along floodplains (Mesopotamia, the Nile, the
//   Indus, the Yellow River) came with villages working together, and in
//   many places with chiefs and temples that organized the labour.
// - The plough and draught animals spread from where farmers lived beside
//   herders (the secondary-products revolution, about 4000 BCE); it let one
//   farmer work more land and opened heavier soils.
// - Raised and sealed granaries cut losses to damp and pests by half or more.
// - Palisades and ditches appear around villages within a generation or two
//   of raiding, and are let go when the threat passes.
// - Drying and smoking keep fish for months without salt.
// - Dialects grow into languages over 500 to 1,000 years apart; loanwords
//   follow trade (the words for new things travel with the things).
// - Chiefdoms collect tribute and redistribute stores; their reach rarely
//   went beyond a day or two's walk from the seat before roads.
// - Early war took a large share of a village's adult men for a season's
//   campaign: fields went untended and harvests fell.
namespace culture {

enum Practice : int32_t { kGranaries = 0, kCanals = 1, kPlough = 2, kPalisades = 3, kDrying = 4 };
constexpr int kPractices = 5;
const char *practice_name(int p);    // "raised granaries", "canals and flood banks", ...
const char *practice_short(int p);   // "granaries", "canals", "the plough", "palisades", "drying racks"
const char *practice_does(int p);    // what it does, in words

enum Belief : int32_t { kRiverGives = 0, kLeanYears = 1, kGuestRight = 2, kWarDead = 3 };
constexpr int kBeliefs = 4;
const char *belief_name(int b);      // "The river gives and takes", ...
const char *belief_does(int b);      // what it changes, in words

enum class Polity : int32_t { Bands = 0, Elders = 1, Chiefs = 2 };
constexpr int32_t kLastPolity = 2;
const char *polity_name(Polity p);   // "bands", "councils of elders", "a chief"

// Practices.
constexpr double kUsed = 0.25;            // a village uses a practice at this level or more (the record and the map)
constexpr double kShown = 0.3;            // the map shows it from here
constexpr double kAdoptPerYear = 0.07;    // use grows this fast toward what fits (about 15 years to full)
constexpr double kNeedSpeedsUp = 0.08;    // and this much faster with pressing need
constexpr double kFadePerYear = 0.025;    // and falls this fast when the reason goes (a generation or two)
constexpr double kNeedDecay = 0.8;        // experience fades: what is left of it a year later
constexpr double kInvent = 1.0;           // experience this deep, and a village works it out itself
constexpr double kHearBase = 0.06;        // a year of a neighbour's practice across an open link
constexpr double kHearTrade = 0.22;       // more where goods pass along the link
constexpr double kHearWar = 0.25;         // a season on the front: the enemy's works are hard to miss
constexpr double kCarryHabit = 0.7;       // migrants carry this share of a habit (granaries, plough, drying)
// The canals' collective work.
constexpr double kWorksFrom = 0.2;        // coordination below this digs no canals
constexpr double kWorksFull = 0.55;       // and at this, all the canals the land can take
// Practice effects.
constexpr double kGranarySpoil = 0.45;    // raised granaries cut grain spoiling by this share
constexpr double kGranaryRoom = 0.3;      // and hold this much more
constexpr double kCanalLand = 0.18;       // canals: more land watered on a river (share of its farm food)
constexpr double kCanalShield = 0.55;     // and this share of a flood's or a low river's loss kept
constexpr double kPloughLabour = 0.25;    // the plough: a farmer works this much more land
constexpr double kPloughLand = 0.08;      // and heavier soils open: more fields
constexpr double kPalisadeRaid = 0.5;     // palisades keep this share of a raid's take
constexpr double kPalisadeKill = 0.6;     // and of its dead
constexpr double kPalisadeWar = 0.35;     // and of a war season's losses on the front
constexpr double kPalisadeTimber = 0.15;  // timber a year a person to keep them (of the timber need)
constexpr double kDryingFish = 0.7;       // drying racks cut fresh fish's spoiling by this share
constexpr double kThreatYears = 60.0;     // a palisade is mended while a raid or war is this recent
constexpr double kRetellYears = 150.0;    // a practice taken up again this soon after it went is not told again
// Language.
constexpr double kTongueYears = 800.0;    // apart this long, two peoples' speech is two languages
constexpr double kParted = 0.5;           // past this, they no longer understand each other
constexpr double kFamiliarPerYear = 0.025; // a year of trade between them breeds go-betweens (half-way in a generation)
constexpr double kFamiliarFade = 0.015;   // and they fade when it stops
constexpr double kBorrowWord = 0.4;       // understanding enough to keep the givers' word for a thing
// Beliefs.
constexpr double kBeliefHeld = 0.35;      // a belief this strong is theirs (the record and the map)
constexpr double kBeliefKeep = 0.992;     // a year: what is left of a belief (half of it in about 85 years)
constexpr double kBeliefFades = 0.002;    // and a little less, so an unrenewed belief ends
constexpr double kBeliefCarry = 0.8;      // a new people keeps this much of its parent's beliefs
constexpr double kGuestSpread = 0.02;     // a custom of hospitality spreads with trade, a year
// Political organization.
constexpr double kEldersFrom = 0.25;      // coordination for councils of elders
constexpr double kChiefsFrom = 0.45;      // hierarchy for a chief
constexpr double kChiefsCoordination = 0.35;
constexpr double kCoordStep = 0.04;       // a year, toward what their life asks
constexpr double kHierUp = 0.03, kHierDown = 0.008;  // a chief's hold outlasts what made it, for a generation or so
constexpr double kPolityHold = 0.1;       // and the form they have holds this far below the line that made it
constexpr double kWarMemoryYears = 80.0;  // war leaders keep their say this long after a war
constexpr double kTribute = 0.06;         // a chief's share of each village's harvest
constexpr double kSeatReach = 12.0;       // days from the seat: villages farther pay nothing and owe nothing
constexpr double kGiveBack = 0.5;         // a season, the share of a hungry village's shortfall the seat sends
constexpr double kSeatKeeps = 0.5;        // years of food a person the seat keeps for itself
constexpr double kTensionBreaks = 1.0;    // resentment this deep, and the chief's share is refused
// War.
constexpr double kWarHands = 0.08;        // a front village's hands at war, a season (more with coordination)
constexpr double kWarHandsCoord = 0.14;
constexpr double kMuster = 0.3;           // coordination musters this much more strength on the front
}  // namespace culture

// A village's culture (saved with the village).
struct GroupCulture {
    std::array<float, culture::kPractices> use{};    // how fully they practise each, 0 to 1
    std::array<float, culture::kPractices> heard{};  // how much they have seen of it, 0 to 1 (known at 1)
    std::array<float, culture::kPractices> need{};   // what their own trouble has taught (invented at 1)
    std::array<int32_t, culture::kPractices> from{}; // the people they learned it from (their own: invented)
    uint32_t known = 0;                              // practices they know (bit per practice)
    uint32_t stone = 0;                              // made of stone, short of timber (bit per practice): an adaptation
    double war_hands = 0.0;                          // the share of their hands at war this season
    double war_lost = 0.0;                           // food not grown because of it this year (person-years)
    double tribute = 0.0;                            // food paid to the chief's seat at the last harvest
    double given = 0.0;                              // food the seat sent them this year
    double seat_days = -1.0;                         // days from the chief's seat, within its reach (-1: beyond it, or no chief)
    GroupCulture() { from.fill(-1); }
    bool knows(int p) const { return (known >> p) & 1u; }
    bool uses(int p) const { return use[p] >= culture::kUsed; }
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// A people's culture (saved with the people).
struct PeopleCulture {
    std::array<float, culture::kBeliefs> belief{};
    std::array<int32_t, culture::kBeliefs> belief_record{};
    std::array<double, culture::kBeliefs> belief_since{};
    std::array<std::string, culture::kPractices> word{};    // their word for each practice ("" none yet)
    std::array<int32_t, culture::kPractices> word_from{};   // the people whose word it is (their own: coined)
    std::array<int32_t, culture::kPractices> practice_record{};  // their first use of each, told
    std::array<double, culture::kPractices> practice_since{};    // since when (-1: they don't use it)
    std::array<int32_t, culture::kPractices> learned_from{};     // the people they took it from (their own: worked out)
    std::array<double, culture::kPractices> practice_faded{};    // when it last fell out of use (-1e9: never)
    double coordination = 0.0;   // how far their villages pool effort, 0 to 1
    double hierarchy = 0.0;      // how far one seat decides for the rest, 0 to 1
    culture::Polity polity = culture::Polity::Bands;
    int32_t seat = -1;           // the chief's village (group id), or -1
    double tension = 0.0;        // resentment of the chief's share
    int32_t polity_record = -1;
    double polity_since = 0.0;
    std::string polity_why;      // what made it so, in words
    double war_lost = 0.0;       // food not grown for war, all told (person-years)
    double war_lost_year = 0.0;  // and this year
    double dead_year = 0.0;      // their dead in raids and war this year
    bool fed_told = false;       // the record has told of the chief's stores feeding a village
    PeopleCulture() {
        belief_record.fill(-1);
        belief_since.fill(-1.0);
        word_from.fill(-1);
        practice_record.fill(-1);
        practice_since.fill(-1.0);
        learned_from.fill(-1);
        practice_faded.fill(-1e9);
    }
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// Two peoples' speech and memory of each other (saved with their contact).
struct ContactCulture {
    double familiar = 0.0;       // go-betweens and shared trade talk, 0 to 1
    double grudge_a = 0.0;       // a's grievance against b (from raids and war), 0 to 1
    double grudge_b = 0.0;
    int32_t parted_record = -1;  // the record's entry for their speech parting
    int32_t familiar_record = -1;
    double lost_a = 0.0, lost_b = 0.0;  // food not grown on each side for the war under way (person-years)
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// How far two peoples' speech has drifted apart, 0 (one speech) to 1 (two
// languages), from their lineage: the time since their lines parted.
struct Society;
double speech_apart(const Society &s, int32_t a, int32_t b, double now_years);
// How well they understand each other, 0 to 1: their speech, and the
// go-betweens years of trade between them have bred.
double understanding(const Society &s, int32_t a, int32_t b, double now_years);

}  // namespace societas
