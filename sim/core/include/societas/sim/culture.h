#pragma once
#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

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

// Capabilities You Can See widened the five practices into one list of
// capabilities, each with a use the rules consume. None is gated by an era:
// each needs only what the land, its materials and the know-how it rests on
// give (copper working comes from a kiln's heat, bronze from copper and a
// second ore, iron from iron and fuel; iron does not need bronze). The first
// five keep their place in the saved village body; the next nine are saved in
// an appendix (save version 32), so older saves load without them. Everything
// after those is saved under its own name with the web (save version 58).
enum Practice : int32_t {
    kGranaries = 0, kCanals = 1, kPlough = 2, kPalisades = 3, kDrying = 4,
    kPottery = 5,     // kilns: pots that keep grain and food dry
    kWeaving = 6,     // looms: more cloth and rope from the same fibre
    kCopperWork = 7,  // smiths who smelt and shape copper
    kBronze = 8,      // copper alloyed with a second ore
    kIronWork = 9,    // bloomeries and smiths who forge iron
    kWheel = 10,      // the wheel and carts
    kRoads = 11,      // built roads along the busy ways
    kMasonry = 12,    // dressed stone and mortar
    kTerraces = 13,   // terraced fields on high and steep ground
    kWeirs = 14,      // fences and traps set across the water
    kTendedWild = 15, // wild land burned, planted and rested on purpose
    kOutrigger = 16,  // canoes with a float alongside, for open water
    kStarPaths = 17,  // steering by the stars that rise over each shore
    kSmokeHouses = 18,  // houses that smoke and keep meat, fish and game for the lean season
    kGardens = 19,      // plots beside a living from water or wild land
    kMilkFelt = 20,     // milking the herd and felting its wool
    kPlankShips = 21,   // hulls of sewn planks that carry households and goods
    // Phase 6: keeping count (sim/counting.h).
    kTallies = 22,      // notched sticks and counted stones
    kCalendar = 23,     // the days of the year counted
    kKnots = 24,        // accounts knotted into cords
    kWriting = 25,      // written accounts
    kWeights = 26,      // a common stone and jar
    kShellMoneyUse = 27, // shells and beads that pass for goods
    kCoin = 28,          // struck metal
    kLending = 29,       // food lent against the harvest
    kMemoryKeeping = 30, // those fed to remember and to teach
    kSchools = 31,       // reading and writing taught to many
    kWrittenLaw = 32,    // what is owed, set down
    // Phase 7: water, sickness and power (sim/civic.h).
    kWells = 33,
    kGuardedSprings = 34,
    kDrains = 35,
    kTending = 36,       // some set to nurse the sick
    kIsolation = 37,     // gates shut and the sick kept apart
    kWaterLift = 38,     // sweeps and wheels that raise water to fields
    kWatermill = 39,
    kWindmill = 40,
    kFurnaces = 41,
    kPumps = 42,
    // Phase 8: industry and networks (sim/industry.h).
    kWorkshops = 43,     // many hands making one thing for others
    kWaterForges = 44,
    kBlastFurnaces = 45,
    kMachineTools = 46,
    kStandardParts = 47,
    kSteamEngines = 48,
    kRailways = 49,
    kSteamships = 50,
};
constexpr int kPractices = 51;
constexpr int kFirstPractices = 5;   // the practices saved in the village body since save version 14
constexpr int kOldPractices = 14;    // and up to here, in the appendix since save version 32
// A set of practices. It grows with the web, so no mask sets a limit on it. (Annal::practice is a byte with
// 255 for none, so the web holds at most 255 entries; tools/webgen.py checks it.)
using Known = std::bitset<kPractices>;
void put_known(ByteWriter &w, const Known &k);
bool get_known(ByteReader &r, Known &k);
const char *practice_name(int p);    // "raised granaries", "canals and flood banks", ...
const char *practice_short(int p);   // "granaries", "canals", "the plough", "palisades", "drying racks"
const char *practice_does(int p);    // what it does, in words
const char *practice_fits(int p);    // why it suits a place, in words
const char *route_by(int p, uint8_t route);  // what brought a place to it along this route
const char *signal_words(uint8_t signal);    // one signal's words from technology.toml
std::string lapse_words(int p, uint8_t against);  // why it fell out of use, in words
int practice_named(const std::string &id);  // by its name in the web's data ("granaries"), or -1
// Why a village that knows a thing doesn't use it, in words ("" when it does, or doesn't know it).
std::string why_not(int p, uint8_t against);
// What a village in trouble tries, in words ("floods over their fields"): what pushes it along a route.
std::string pushed_by(int p, uint8_t route);
// How much working out a region takes to come to a practice: 1 on average, different for
// each region and each practice, and fixed by the seed.
double hidden_amount(uint64_t seed, int32_t region, int p);

enum Belief : int32_t { kRiverGives = 0, kLeanYears = 1, kGuestRight = 2, kWarDead = 3 };
constexpr int kBeliefs = 4;
const char *belief_name(int b);      // "The river gives and takes", ...
const char *belief_does(int b);      // what it changes, in words

// A league is councils bound together by what they exchange and can settle between them, with no one over them.
enum class Polity : int32_t { Bands = 0, Elders = 1, Chiefs = 2, League = 3 };
constexpr int32_t kLastPolity = 3;
const char *polity_name(Polity p);   // "bands", "councils of elders", "a chief"

// Practices.
constexpr double kFaded = 0.20;           // a people's practice has fallen out of use once no village reaches this
constexpr double kUsed = 0.25;            // a village uses a practice at this level or more (the record and the map)
constexpr double kShown = 0.3;            // the map shows it from here
constexpr double kAdoptPerYear = 0.07;    // use grows this fast toward what fits (about 15 years to full)
constexpr double kNeedSpeedsUp = 0.08;    // and this much faster with pressing need
constexpr double kFadePerYear = 0.025;    // and falls this fast when the reason goes (a generation or two)
constexpr double kNeedDecay = 0.8;        // trouble fades: what is left of it a year later
// How a village comes to know a thing (docs/technology-web.md). The web itself,
// what each thing needs and what drives people to it, is data: sim/core/data/technology.toml.
// Trouble pushes a village along every route open to it, and the years add up.
// It works the thing out when they reach a hidden amount, fixed from the start
// for each region and each thing: chance sets the date, conditions decide
// whether it ever comes. More villages in a region don't draw again.
constexpr int kGammaShape = 3;            // how the hidden amounts spread: 1 on average, seldom near 0
constexpr double kHeardOf = 0.5;          // heard of this well, people know it can be done
constexpr double kHeardHelps = 1.8;       // and work it out this much faster
constexpr double kHeardMost = 0.9;        // as much as hearing teaches those who lack what it rests on
constexpr double kHearIdle = 0.25;        // a link no goods pass along teaches this share of a trading one
constexpr double kWorthDoing = 0.2;       // nobody works out what would be worth less than this to them
// A village has only so many hands. Past that, what suits it least lapses, and
// is bought in or done without. Towns and trade make room for more.
constexpr double kRoomSmall = 1.7;        // crafts a village of kRoomPeople keeps up
constexpr double kRoomPeople = 150.0;
constexpr double kRoomTenfold = 0.9;      // and this many more for every ten times the people
constexpr double kRoomTrade = 0.8;        // and this many more for a place that lives by trade
constexpr double kHabit = 0.5;            // what they already do counts this much more
constexpr float kMostNeed = 5.0f;         // trouble piles up no further than this
constexpr double kPressing = 0.5;         // and so does the trouble they are in now, at its worst
constexpr double kTrying = 0.4;           // working a thing out shows from this share of the way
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
// Capabilities You Can See: what each new capability does. Each is small, and
// scales with how fully the village uses it (and, for the metals, with the
// share of its need of the metal it had last year).
// - Fired pots seal grain and food from damp and vermin: storage losses fell
//   with pottery wherever it came (the Jomon, the Fertile Crescent, Africa).
// - The loom makes more cloth and rope from the same fibre than twisting and
//   plaiting by hand.
// - Smelting needs a kiln's heat (pottery kilns came first nearly everywhere);
//   copper edges cut wood and soil better than stone, bronze better still, and
//   bronze arms carried the day (arsenical bronze from mixed ores came before
//   tin bronze in several places; the geology has no tin, so lead or a
//   volcanic sulfide ore stands in for the second ore).
// - Iron needs ore and a great deal of charcoal or coal; iron axes and hoes
//   opened forest soils that stone and copper could not (the Bantu
//   expansion, northern Europe), and a people can come to iron without bronze
//   (much of sub-Saharan Africa).
// - Wheeled carts drawn by oxen carry far more than porters or pack animals
//   for the food they eat (the steppe and Mesopotamia, about 3500 BCE).
// - Roads (Persia's royal road, the Inca's) were built by peoples with
//   councils or rulers that could call the labour, along ways already busy.
// - Dressed stone lasts, and saves timber where timber is short.
// - Terraces hold the thin soil of slopes and uplands (the Andes, Yemen,
//   south China, the Mediterranean).
constexpr double kPotterySpoil = 0.2;     // grain and wild food spoil this share less
constexpr double kWeavingFiber = 0.25;    // fibre need this share lower
constexpr double kCopperTimber = 0.10;    // copper working: home timber this share more
constexpr double kCopperLabour = 0.05;    // and a farmer works this much more land
constexpr double kBronzeLabour = 0.05;    // bronze: a farmer works this much more land
constexpr double kBronzeMuster = 0.15;    // and musters this much more strength
constexpr double kIronTimber = 0.10;      // iron working: home timber this share more
constexpr double kIronForest = 0.2;       // more farm land where forest stood (by the forest index)
constexpr double kIronMuster = 0.15;      // and this much more strength
constexpr double kCartLand = 0.33;        // the wheel: overland losses this share lower on a link both ends cart
constexpr double kRoadTravel = 0.6;       // roads: a road cell takes this share of the days to cross
constexpr int kRoadCellsPerYear = 24;     // at most this many new road cells a people builds in a year
constexpr double kMasonryTimber = 0.25;   // masonry: timber need this share lower
constexpr double kMasonryWall = 0.15;     // and walls keep this much more of a raid's take and dead
constexpr double kMetalFrom = 0.15;       // metalworking fits from this share of a village's want of the metal
constexpr double kMetalFull = 0.5;        // and fits fully here (a steady supply, dug or traded)
constexpr double kTerraceFields = 0.3;    // terraces: upland fields this share larger
constexpr double kUplandFrom = 600.0;     // metres above the sea where terraces start to pay
constexpr double kSteepFrom = 8.0;        // or a slope of this many metres a kilometre
// Living from the wild, and the open sea (docs/technology-web.md has the sources):
// - Fences of stakes and stone set across tide flats and rivers are older than
//   farming in many places (Denmark, the Pacific Northwest, Australia, Boston's
//   Back Bay), and fed villages that never sowed.
// - People burned, planted and rested wild land on purpose (Australia,
//   California, the Amazon), and it fed more of them than land left alone.
// - The outrigger let canoes cross open water; Pacific pilots steered by the
//   stars over each island, and settled an ocean without charts.
constexpr double kWeirFish = 0.35;        // weirs: food from the water this share more
constexpr double kTendedFood = 0.25;      // tended wild land: food gathered on it this share more
constexpr double kOutriggerSea = 0.3;     // outriggers: losses at sea this share lower where both ends sail them
constexpr double kOutriggerReach = 0.5;   // and a voyage dares this share farther
constexpr double kStarYears = 500.0;      // star paths: as good as this many more years at sea, for how far they dare
// Keeping count (Phase 6). Accounts long came before writing and need none: tokens in the Fertile Crescent,
// tallies everywhere, knotted cords that ran the Inca state. Records cut what goes astray in a store; a count
// of the days (the Nile's year, the Pleiades from Australia to the Andes) gets sowing and runs on time.
constexpr double kTallyRecord = 0.3;      // how much of what records can do each way does
constexpr double kKnotRecord = 0.6;       // (writing: all of it)
constexpr double kRecordKeeps = 0.12;     // full records: stored food spoils or strays this share less
constexpr double kCalendarGain = 0.02;    // a calendar: this share more from a season
constexpr double kCalendarShield = 0.08;  // and this share of a bad season's loss kept
// Money moves goods; it makes none. Where people trust a medium, more of what is spare finds a taker.
constexpr double kShellMoney = 0.6;       // shells and beads do this share of what coin does
constexpr double kMoneyTrade = 0.3;       // full money: a village offers this share more of its surplus to trade
// Keepers and schools. Those who remember, write or teach don't grow food: societies that kept bards,
// priests and scribes fed them from others' work. What only a few know can be lost with them (Tasmania's
// forgotten fishing, the Polar Inuit's lost kayaks after an epidemic) and found again.
constexpr double kMemoryKeepers = 0.006;  // of a village's people, kept to remember, at full use
constexpr double kScribes = 0.006;        // to write
constexpr double kTeachers = 0.01;        // to run a school
constexpr double kApprenticeYear = 0.12;  // a year, this share of the way to the keepers wanted (years to train one)
constexpr double kKeepersLostHungry = 0.15;  // and this share gone back to the fields in a hungry year
constexpr double kOralTeaching = 0.5;     // taught by word of mouth: half a school's reach
constexpr double kTeach = 1.0;            // a full school: a taught craft passes this much faster
constexpr double kReadAcross = 0.7;       // writing is followed this well even where the speech is not
constexpr int kForgetGrade = 3;           // only the hard crafts are ever forgotten
constexpr double kForgetYears = 150.0;    // after this long unused
constexpr double kForgetPeople = 400.0;   // in a place smaller than this
// Rule rests on what people get from it and will bear. Leagues of councils and towns (the Hansa, the Swahili
// coast, the Haudenosaunee) held by exchange and agreement; chiefs and kings by gathering and giving back.
// Neither is a step past the other.
constexpr int kLeagueVillages = 4;        // fewer are only neighbours
constexpr double kLeagueFrom = 0.3;       // food shared and goods traded between peoples (each 0 to 1, summed)
constexpr double kLeagueReckoners = 0.33; // of its villages, with a way to weigh, record or remember between them
constexpr double kLeagueDues = 0.01;      // of a harvest, a year: what the meetings and go-betweens eat
constexpr double kLeagueMuster = 0.1;     // villages that agree turn out together
constexpr double kLegitimacyStart = 0.6;  // how far a rule is held to be rightful, 0 to 1
constexpr double kLegitimacyDrift = 0.02; // a year, back toward it
constexpr double kBearsBase = 0.4;        // resentment borne before the share is refused: this and the legitimacy
constexpr double kOldRule = 500.0;        // years after which a rule is as settled as it gets
constexpr double kSettledHold = 0.1;      // and holds this much longer through a weak spell, if rightful
constexpr double kWrittenEase = 0.3;      // written law: a chief's share breeds this much less resentment
constexpr double kCustomEase = 0.15;      // and remembered custom
// Food kept, grown beside, and taken from the living herd (Phase 5).
// Crafts employ people. What tools and ways add to a plain farm (web `saves`, the plough, metals) lets that
// many hands leave the fields, up to what the village's crafts take.
constexpr double kCraftHands = 0.08;      // of a village's people, for each hand of its crafts (web `hands` x use)
constexpr double kFarmKept = 1.3;         // rations a head the fields still grow: a plain farm's, and births need it all
constexpr double kMostCrafts = 0.6;       // and never more than this share of the people live by crafts
constexpr double kMakerGoods = 0.3;       // timber, fibre, salt and wool a maker adds, against a person's year of work
constexpr double kSmokeSpoil = 0.5;       // smoke-houses: meat, fish and game spoil this share less
constexpr double kSmokeRoom = 0.5;        // and a place that doesn't farm stores this much more
constexpr double kGardenShare = 0.12;     // gardens: this share of what the arable land could feed, beside their living,
constexpr double kGardenFed = 0.25;       // and at most this share of the village's own people
constexpr double kMilk = 0.2;             // milking: the herd gives this share more
constexpr double kFeltWarmth = 0.08;      // felt: this much more of the cold kept out
constexpr double kSeaTales = 0.5;         // ways are heard this fast over a sea meeting, against a traded road's
constexpr double kPlankReach = 0.3;       // plank ships: voyages dare this share farther
constexpr double kPlankVoyagers = 0.3;    // and carry this share more people
constexpr double kNearShoreKm = 320.0;    // land this near shows in birds, clouds and drifting wood (voyages::kFirstDays under sail)
constexpr double kMasonryVillage = 600.0; // masonry pays in a village this large (full at twice)
// A capability a Great Person could teach. The calling table in acumen.cpp
// names the callings; a calling for capability p teaches through
// GroupCulture::teach (below), which brings what p rests on with it, and puts
// it to use where culture's own fit and hands allow.
constexpr bool teachable(int p) { return p >= 0 && p < kPractices; }
// Why a village doesn't use a thing (the strongest reason).
enum class Against : uint8_t {
    Land = 0,      // the place or its life has no use for it
    Material = 1,  // something it takes doesn't come to them
    Accord = 2,    // too few work together
    Hands = 3,     // they have better things to do
    None = 4,      // they use it, or are taking it up
    Unknown = 5,   // they don't know how
    Rests = 6,     // it rests on something they don't have
};
constexpr uint8_t kLastAgainst = 6;
constexpr uint8_t kTaught = 255;          // GroupCulture::route: they were taught it, or carried it here
constexpr double kRefusalYears = 100.0;   // known without use this long -> permanent Refused annal

// The Chronicle's permanent memory of how know-how arose, travelled, was
// refused and faded (docs/technology-web.md, phase 2). Typed data, never
// prose: words are composed when read, so thousands of entries stay small
// and never roll off like the 240-entry daily record.
enum class AnnalKind : uint8_t {
    WorkedOut = 0,  // worked it out themselves (first in a region or people)
    Learned = 1,    // learned from another place (trade, war front, or Great Person)
    Carried = 2,    // carried by migrants into a new region or people
    Lapsed = 3,     // fell out of use in a people after having been used
    Refused = 4,    // known in a region for kRefusalYears without being taken up
    Lost = 5,      // the last who knew it here are gone: it must be learned or worked out again
};
constexpr uint8_t kLastAnnalKind = 5;

// How a place learned a practice (Annal::how when kind == AnnalKind::Learned).
enum class LearnWay : uint8_t {
    Trade = 0,        // along an open trade link from a neighbour using it
    War = 1,          // seen on a war front (enemy palisades)
    GreatPerson = 2,  // taught by a Great Person
};
constexpr uint8_t kLastLearnWay = 2;

struct Annal {
    AnnalKind kind = AnnalKind::WorkedOut;
    uint8_t practice = 0;         // culture::Practice index (saved by string id table)
    uint8_t route = kTaught;      // WorkedOut: route index; Lapsed/Refused: Against; Learned/Carried: kTaught
    uint8_t how = 0;              // Learned: LearnWay; WorkedOut: count of valid cause signals (0..2)
    int32_t cell = -1;            // where it happened (planet grid cell)
    int32_t region = -1;          // SocietyWorld::region_of(cell)
    int32_t group = -1;           // village/band id at the time (-1 if unknown)
    int32_t people = -1;          // people id at the time
    float years = 0.0f;           // era year when it happened
    int32_t from_annal = -1;      // index into Society::annals: where it came from (-1 if independent)
    int32_t from_cell = -1;       // immediate giver's cell (-1 if none)
    std::array<int32_t, 2> rests{{-1, -1}};    // earlier annal indices this discovery rested on
    std::array<uint8_t, 2> causes{{255, 255}}; // WorkedOut: top 1-2 web::Signal indices that drove it
};
}  // namespace culture

// A village's culture (saved with the village).
struct GroupCulture {
    std::array<float, culture::kPractices> use{};    // how fully they practise each, 0 to 1
    std::array<float, culture::kPractices> heard{};  // how much they have seen of it, 0 to 1 (known at 1)
    std::array<float, culture::kPractices> need{};   // the trouble that pushes them to it (it fades: culture::kNeedDecay)
    std::array<float, culture::kPractices> work{};   // how far they have worked it out, against their region's hidden amount
    std::array<uint8_t, culture::kPractices> route{};    // the route they came to it by (culture::kTaught: from others)
    std::array<uint8_t, culture::kPractices> against{};  // why they don't use it (culture::Against)
    std::array<int32_t, culture::kPractices> from{}; // the people they learned it from (their own: invented)
    std::array<int32_t, culture::kPractices> annal{};    // Society::annals index for how they got it (-1: none yet)
    std::array<float, culture::kPractices> idle_since{}; // era year since which a known practice went unused (-1: in use or unknown)
    int16_t trying = -1;                             // what they are nearest to working out (culture::trying; derived each year, not saved)
    culture::Known known;                            // practices they know
    culture::Known stone;                            // made of stone, short of timber: an adaptation
    float standing = 0.5f;                           // their name for giving back what they borrow, 0 to 1 (sim/counting.h)
    float keepers = 0.0f;                            // people fed to remember, write and teach (of the population)
    culture::Known lost;                             // things once known here and forgotten
    double war_hands = 0.0;                          // the share of their hands at war this season
    double war_lost = 0.0;                           // food not grown because of it this year (person-years)
    double tribute = 0.0;                            // food paid to the chief's seat at the last harvest
    double given = 0.0;                              // food the seat sent them this year
    double seat_days = -1.0;                         // days from the chief's seat, within its reach (-1: beyond it, or no chief)
    GroupCulture() {
        from.fill(-1);
        annal.fill(-1);
        idle_since.fill(-1.0f);
        route.fill(culture::kTaught);
        against.fill(static_cast<uint8_t>(culture::Against::Unknown));
    }
    bool knows(int p) const { return known[static_cast<size_t>(p)]; }
    // A teacher's lesson: p and all it rests on (the web's needs, followed down)
    // become known, learned from `people`. Returns whether p was new to them.
    bool teach(int p, int32_t people);
    bool uses(int p) const { return use[p] >= culture::kUsed; }
    // Every trouble is added here: a save refuses a need that has piled up without bound.
    void trouble(int p, double more) { need[p] = std::min(culture::kMostNeed, need[p] + static_cast<float>(more)); }
    // The village body holds the first kFirstPractices; those up to kOldPractices
    // are saved in the society's appendix (save version 32), the rest with the web.
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
    void save_more(ByteWriter &w) const;
    bool load_more(ByteReader &r);
};

namespace culture {
// Why this village doesn't use a thing it knows, naming the work that fills its hands.
std::string why_not(int p, const GroupCulture &g);
// The thing it is nearest to working out for itself, once that shows (kTrying) and while the
// trouble that drives it lasts: -1 if none.
int trying(uint64_t seed, int32_t region, const GroupCulture &g);
}  // namespace culture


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
    double legitimacy = culture::kLegitimacyStart;  // earned by what rule gives back, lost by what it takes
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
    void save_more(ByteWriter &w) const;   // the capabilities up to kOldPractices (save version 32)
    bool load_more(ByteReader &r);
    bool load_practices(ByteReader &r, int from, int to);
};

// The web's part of every village's culture, and all there is of the things after kOldPractices for
// villages and peoples (save version 58). Everything goes under its own name, so that the web can
// grow without breaking a world.
void save_web(ByteWriter &w, const std::vector<const GroupCulture *> &villages, const std::vector<const PeopleCulture *> &peoples);
// `ids`, if given, gets this build's practice for each of the save's numbers (-1: one it no longer has).
bool load_web(ByteReader &r, const std::vector<GroupCulture *> &villages, const std::vector<PeopleCulture *> &peoples,
              std::vector<int> *ids = nullptr);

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
// When two peoples' lines first parted: the earliest a line left their common forebears (`now_years` for one
// people), or nothing where they share none.
std::optional<double> parted_years(const Society &s, int32_t a, int32_t b, double now_years);
// How well they understand each other, 0 to 1: their speech, and the
// go-betweens years of trade between them have bred.
double understanding(const Society &s, int32_t a, int32_t b, double now_years);

struct Group;
// How much more a farmer's work feeds for the tools and ways in use (1 with none).
double farm_saving(const Group &g);
// The share of a farming village's people who live by its crafts instead of its fields.
double craft_people(const Group &g);

}  // namespace societas
