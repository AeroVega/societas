#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/util/binary_io.h"

namespace societas {

class SocietyWorld;
struct Society;
enum class Way : int32_t;
struct Group;
struct PowerPlan;

// Living Resources: the wild ancestors of crops and herds, where they live,
// who tames them, and how they spread.
//
// Seven wild ancestors, each with a climate it thrives in: four plants (a
// cool-country grain, a hot-country grain, a marsh grain, a root crop) and
// three animals (a hill flock, a great grazer that can pull a plough, a
// cold-country herd) and two fibre plants (a cool-country fibre, a hot-country
// one), sown not to eat but for cloth, rope and sails. At the commit each gets a few native areas, decided
// from the planet's climate and its seed: some lands get several, some none.
//
// A group can sow only a crop it holds, or one that grows wild where it lives
// (it tames it then); the same for herds. The crop sets the yield of its
// fields: the best fitting crop it holds on that land. Crops and herds travel
// with migrants (a new group takes its parent's) and along trade links each
// year, taken up only where they grow: so they spread easily within one
// climate (east and west on Earth) and stall where the climate changes. A
// plough needs a draught animal.
//
// The player can let one wild plant or herd cross into new land (a power,
// priced as Powers That Grow prices): seed carried on the wind or a current, a
// herd over a land bridge or winter ice. It adds a wild range there; what
// people do with it is theirs.
//
// Facts first (the design notes have each with its bend):
// - Plants and animals were domesticated independently in perhaps nine to
//   fifteen centres, unevenly spread; most of the world's large mammals were
//   never domesticated. Of 148 large herbivores, 14 were (Diamond 1997).
// - Founder crops spread along the same latitudes at about 1 km a year
//   (Neolithic Europe); crops moved far more slowly north and south across
//   climate belts (maize took millennia to reach North America's east).
//   Critics: day length and climate matter more than the axis itself
//   (Laitin, Moore and Robinson 2012 find the axis effect holds for culture
//   and crops); domestication also needed people ready to settle.
// - Cattle were the main draught animal of the Old World plough; the Americas
//   had no draught animal and no plough.
namespace living {
constexpr int kCoolGrain = 0;    // barley and wheat's role: a cereal of cool and dry-summer lands
constexpr int kWarmGrain = 1;    // millet and sorghum's: a cereal of hot lands, drought-hardy
constexpr int kMarshGrain = 2;   // rice's: wet, warm land and floodplains
constexpr int kRootCrop = 3;     // yam, taro and manioc's: the wet tropics
constexpr int kHillFlock = 4;    // sheep and goats': milk and wool on dry hills
constexpr int kGreatGrazer = 5;  // cattle's: milk, meat and a plough's draught
constexpr int kColdHerd = 6;     // reindeer and the camelids': cold or high grassland
constexpr int kCoolFibre = 7;    // flax and hemp's: a fibre of cool, moist lands
constexpr int kHotFibre = 8;     // cotton's: a fibre of hot lands with a dry season
// Garden plants: the lesser local plants any settled people may come to tend
// where no better crop grows (as in eastern North America, New Guinea and
// Amazonia). They have no wild range of their own: they are everywhere, and
// poor. The first nine kinds are the wild ancestors with native areas.
constexpr int kGardenPlants = 9;
constexpr int kWildKinds = 9;
constexpr int kKinds = 10;
constexpr int kFirstAnimal = 4;
using Bits = uint16_t;  // a set of kinds, a bit per kind
constexpr Bits kFood = 0x20F;    // the plants people eat: the four wild ones and garden plants
constexpr Bits kFibres = 0x180;
constexpr Bits kPlants = kFood | kFibres;
constexpr Bits kAnimals = 0x70;
constexpr Bits kFoodAndHerds = kFood | kAnimals;  // what the land's yields assumed before Living Resources
constexpr Bits kAll = kPlants | kAnimals;
constexpr Bits bit(int k) { return static_cast<Bits>(1u << k); }

struct Kind {
    const char *name;       // "cool-country grain"
    const char *wild;       // "a wild grass with heavy seed heads"
    const char *role;       // "a cereal for cool and dry-summer lands"
    bool animal;
    double field_yield;     // a crop's fields, relative to the old single grain (1)
    double flood_yield;     // on a floodplain
    double herd_yield;      // a herd's food from the land's grass
    bool draught;           // can pull a plough
    double fibre_yield;     // fibre for cloth, rope and sails (the fibre plants)
    // The climate it thrives in: 0 outside the outer pair, 1 inside the inner (annual means).
    double temp_lo0, temp_lo1, temp_hi1, temp_hi0;
    double rain_lo0, rain_lo1, rain_hi1, rain_hi0;
};
const Kind &kind(int k);
inline bool is_animal(int k) { return k >= kFirstAnimal && k <= kColdHerd; }
inline bool is_fibre(int k) { return k == kCoolFibre || k == kHotFibre; }

// How well a kind grows or grazes in a climate, 0 to 1. A floodplain waters
// a crop whatever the rain (the marsh grain above all).
double fit(int k, double temp_c, double rain_mm, bool floodplain);
double fit_at(SocietyWorld &world, int k, int cell);

// Kinds adapt as they spread. A kind people grow near the edge of where it
// lives is bred, over generations, for their land: its climate band moves
// toward theirs, kAdaptRate a year, in steps of kAdaptStep, at most kAdaptMax
// from its wild climate. The bred kind (its strain) travels with migrants,
// neighbours and trade, so a kind can creep across climate belts its wild
// ancestor never could. Facts: maize was bred over thousands of years from a
// tropical grass to a crop of the long northern summers; wheat and barley
// spread from the Fertile Crescent to Scandinavia and Tibet (Diamond 1997;
// critics: day length mattered as much as temperature). Bends: only
// temperature adapts (it stands for day length and season length too), and a
// strain shifts the whole band, losing the climate it left behind.
constexpr double kAdaptRate = 0.02;  // C a year
constexpr double kAdaptStep = 0.5;   // C
constexpr double kAdaptMax = 5.0;    // C
constexpr int kAdaptUnits = 100;     // Group::adapt is in hundredths of a degree
// How far a group's kind `k` has been bred (C, by steps; 0 for one it doesn't hold);
// and a strain's (Group::adapt units).
double shift_of(const Group &g, int k);
double strain_shift(int16_t adapt);
// A kind's fit on a cell, its band moved by `shift` C.
double fit_shifted(SocietyWorld &world, int k, int cell, double shift);
// A kind's fit on a cell as a group holds it (its strain), or as it grows wild.
double fit_for(SocietyWorld &world, const Group *g, int k, int cell);
// The best fit any strain within kAdaptMax could have on a cell.
double fit_reach(SocietyWorld &world, int k, int cell);
constexpr double kUseFit = 0.3;   // below this it fails: no one sows or herds it there
// The land's own yield already follows its climate; a kind's fit only trims
// it, from kFitFloor of its yield at the edge of where it grows to all of it.
constexpr double kFitFloor = 0.6;
inline double fit_share(double fit) { return kFitFloor + (1.0 - kFitFloor) * fit; }
constexpr double kWildFit = 0.4;  // and grows wild only from this

// Native areas: per kind, 0 to kMaxHearths hearths, each a circle of
// kRangeMinKm to kRangeMaxKm on land where the kind fits from kHearthFit; the
// hearths of one kind at least kHearthApartKm apart.
constexpr int kMaxHearths = 3;
constexpr double kRangeMinKm = 380.0;
constexpr double kRangeMaxKm = 820.0;
constexpr double kHearthFit = 0.85;
constexpr double kHearthApartKm = 2500.0;
constexpr double kAnimalRange = 2.0;  // the wild herds range wider than the wild plants (the aurochs, Spain to China)
constexpr double kHomeLandKm = 200.0;    // the homeland whose fields choose its own wild plant
constexpr double kHomeHearthKm = 190.0;  // that plant's hearth, near enough that its range covers the start

// Spread, each year (deterministic draws).
constexpr double kTradeSpread = 0.12;   // along an open trade link, times its fit where it arrives
constexpr double kGardenChance = 0.01;  // a year, a wintered village with no crop that fits comes to tend garden plants
constexpr double kTameChance = 0.05;    // a group living in a wild range tames a kind that fits, a year
constexpr double kNeighbourKm = 200.0;  // a kind passes to people this near those who hold it
constexpr double kNeighbourSpread = 0.06;  // a year, times its fit where it arrives
constexpr double kPloughFit = 0.5;      // a draught animal must fit this well to pull a plough there

// The power: let a wild plant or herd cross into new land.
constexpr double kSpreadCost = 40.0;     // base, scaled by the people who could take it up
constexpr double kSpreadRadiusKm = 320.0;  // the new wild range
constexpr double kSeedReachKm = 1600.0;  // a plant's seed comes this far at most (wind, a current, birds)
constexpr double kHerdReachKm = 900.0;   // a herd wanders this far at most
constexpr double kBarrierKm = 120.0;     // the land must lie at least this far beyond the source's range
constexpr size_t kMaxSpreads = 12;
constexpr double kFollowYears = 30.0;
constexpr double kFollowReach = 4.0;     // the record counts places within this many of its radii

// Fibre. What a farming village makes a year per hand it gives to fibre
// (economy::make_rate: wild fibre gives 1.5 to 11.5) rises by kFibreCrop times
// its best fibre kind's yield and fit: flax and cotton fields gave far more
// than nettle and bark. Wool is its own good (economy::kWool), not fibre:
// see wool_factor.
// Facts: flax was sown in the Near East by 9000 years ago; cotton was
// domesticated four times (the Indus, Africa, Mesoamerica and Peru). Bend: two
// kinds stand for all fibre plants.
constexpr double kFibreCrop = 6.0;

// Wool: what a flock gives for each hand that shears and spins it, relative
// to the hill flock's (sheep): the cold-country herd half (llama, alpaca, yak
// and camel hair), the great grazer none.
constexpr double wool_yield(int k) { return k == kHillFlock ? 1.0 : k == kColdHerd ? 0.5 : 0.0; }
// The wool a herding or farming group's herd gives on its land, 0 to 1: the
// herd it lives by (herd_of), its wool yield times its fit (0 for foragers,
// or when its herd is the great grazer).
double wool_factor(SocietyWorld &world, const Group &g);

// Settling: those who move or settle weigh land by what the crops and herds
// they hold, or find wild there, would feed it (settle_value), not by what the
// land could feed with any crop at all.

// Herd sickness. Crowd diseases jumped to people from the animals they kept
// close (measles from cattle's rinderpest, influenza from pigs and fowl). They
// need many people living close to last, killed in waves where they first came
// and left survivors seasoned. Peoples who never kept such herds met them as
// strangers and lost far more: the Americas lost most of their people after
// 1492 (McNeill 1976; Crosby 1972; Diamond 1997). Critics: the American
// collapse owed much to the war, slavery and famine that came with conquest
// (Jones 2003), and some crowd diseases came from wild animals, not herds.
// Bends: one sickness per herd animal; it rises only where a place of
// kSickCrowd keeps that herd, and passes along trade and to neighbours.
constexpr double kSickCrowd = 2000.0;   // people in a place that keeps the herd before its sickness can rise there
constexpr double kSickRise = 0.002;     // a year, in such a place
constexpr double kSickTrade = 0.2;      // a year, along an open trade link from a seasoned end
constexpr double kSickNeighbour = 0.08; // a year, from a seasoned place within kNeighbourKm
constexpr double kSickKeeper = 0.05;    // the share it kills in a place exposed to that herd (they lived with its lesser ills)
constexpr double kSickStranger = 0.25;  // and in a place that never was: strangers to it lose five times as many
constexpr double kSickMaxShare = 0.5;   // never more than this share of a place

// Sickness by contact (fourth part). Exposure: a place has lived with a herd's
// lesser ills, and loses only kSickKeeper to its sickness, if it keeps that
// herd itself or has traded or neighboured with keepers of it (an open trade
// link, or a place within kNeighbourKm) for kExposedYears, about two
// generations. Away from keepers, exposure fades as fast as it came.
// Persistence: a crowd sickness keeps going round only among kEndemicPeople
// or more people joined by trade and neighbourhood (measles needs roughly
// 250,000 to 500,000: Bartlett 1957; Black 1966). There each generation meets
// it as children, and the place stays seasoned. In a smaller or cut-off place
// it dies out after the outbreak; children born after it have no defence, so
// the place can be struck again once kSickReturn years have passed, losing
// the share of its people born since (all of them after kSickMemory years).
// The Faroe Islands went 65 years without measles; in 1846 it struck about
// 6,100 of their 7,800 people, sparing only the old who had had it in 1781
// (Panum 1847). Bends: a place's people are one age cohort's worth of
// immunity, fading evenly; contact and persistence are reckoned every
// kSickStep years, and a sickness goes round a place it strikes until the
// next reckoning.
constexpr double kExposedYears = 50.0;
constexpr double kEndemicPeople = 300000.0;
constexpr double kSickReturn = 20.0;
constexpr double kSickMemory = 60.0;
constexpr int kSickStep = 5;
constexpr int kAgoNever = 255;  // Group::ill_ago's cap: long ago, or never
inline size_t herd_slot(int k) { return static_cast<size_t>(k - kFirstAnimal); }
// Whether a group is exposed to the herd `k` (keeps it, or long among keepers).
bool exposed(const Group &g, int k);
// Whether its sickness goes round there now, and whether it could strike there
// (never met, or long enough ago that many are born since).
bool going(const Group &g, int k);
bool open_to(const Group &g, int k);
// The share of a place with no defence against the herd `k`'s sickness, 0 to 1.
double unguarded(const Group &g, int k);

// A wild range: a native area, or one the player let a kind into.
struct Range {
    int32_t kind = 0;
    int32_t cell = -1;          // its heart
    float radius_km = 0.0f;
    float years = 0.0f;         // when it arrived (the commit, for native ones)
    int32_t from = -1;          // the player's: the range it came from (-1: native)
    int32_t record = -1;        // the player's: the record's entry
    int32_t living_before = 0;  // the player's: places living by the kind near it when it came (living_by)
    bool told = false;          // what came of it is in the record
    bool native() const { return from < 0; }
};

// The first time each kind was tamed, and where.
struct FirstTame {
    int32_t kind = 0, cell = -1, group = -1, people = -1;
    float years = 0.0f;
};

// The first time each herd's sickness rose, where, and all it has killed since.
struct FirstSick {
    int32_t kind = 0, cell = -1, group = -1, people = -1;
    float years = 0.0f;
    double dead = 0.0;
};

// The first time each kind grew where its wild ancestor could not, bred for
// colder land or for hotter.
struct FirstBred {
    int32_t kind = 0, cell = -1, group = -1, people = -1;
    float years = 0.0f;
    bool colder = false;
};

// Goods tell kinds apart. Grain and livestock carry their kind: a grain or
// livestock route carries the sender's crop or herd, and with it seed and
// breeding stock (kGoodsSpread a year, times its fit where it arrives) and
// the herd's sickness (kSickLivestock). Root crops keep badly: a village
// living by one loses kRootSpoil times as much of its stored grain. Facts:
// cereals store for years; yams keep months, manioc days unless processed
// (Scott 2017 argues grain, easy to store, count and tax, made early states).
// Bends: carrying losses on the road are the same for every kind; a village's
// grain is its own crop's, whatever it buys.
constexpr double kGoodsSpread = 0.3;
constexpr double kSickLivestock = 0.4;
constexpr double kRootSpoil = 2.0;
// The kind a route carries: the crop of a grain route's sender, the herd of a
// livestock route's (-1: neither, or none).
int goods_kind(const Society &s, int good, int32_t from_group);

struct State {
    std::vector<Range> ranges;
    std::vector<FirstTame> firsts;
    std::vector<FirstSick> sicknesses;  // save version 37
    std::vector<FirstBred> breds;       // save version 38
    bool placed = false;          // the native areas are decided
    bool fibres_missing = false;  // a version 36 save: the fibre kinds get their native areas at the next sync
    // Derived, not saved: per cell, the kinds growing wild there (bits); rebuilt by sync.
    std::vector<Bits> wild;
    uint64_t wild_generation = 0;
    size_t wild_ranges = static_cast<size_t>(-1);
    size_t wild_edits = static_cast<size_t>(-1);  // the resource editor's edits the mask was built with (sim/play.h)
    void save(ByteWriter &w, const std::vector<Group> &groups) const;
    bool load(ByteReader &r, int cells, std::vector<Group> &groups, uint32_t version);
};

// Decides the native areas from the world's climate and seed (once, at the
// commit). The homeland's start (`home_cell`) has one where any plant fits it:
// the wild plant that would feed most on the land within kHomeLandKm, its range
// centred within kHomeHearthKm so the first people live in it. One that grows
// wild at every cell of `bands` (the opening's) is chosen first.
void place_ranges(State &st, SocietyWorld &world, double now_years, int home_cell, const std::vector<int32_t> &bands = {});
// The wild bits for this world; a game from before Living Resources gets its
// native areas, and each farming or herding group the kinds its land takes.
void sync_living(Society &s, SocietyWorld &world, double now_years);
Bits wild_at(const Society &s, int cell);

// A single refuge in the opening region, with at most one candidate per
// ecological use. Only offered during a fresh commit, never on loading a save.
struct Refuge {
    int cell = -1;
    Bits kinds = 0;
};
Refuge find_refuge(const Society &s, SocietyWorld &world);

// The best a group's crops do on a cell's fields and floodplain, and its
// herds on its grass, 0 to about 1.2 (0: nothing it holds grows there).
double field_factor(SocietyWorld &world, const Group &g, int cell);
double flood_factor(SocietyWorld &world, const Group &g, int cell);
double herd_factor(SocietyWorld &world, const Group &g, int cell);
// The best of the kinds in `bits` on a cell: its fit times its yield on
// fields (which 0), floodplain (1) or grass (2); and the kind itself, plant
// or animal (-1: none grows there).
// `g` (optional): the kinds it holds fit as its strains do.
double best_factor(SocietyWorld &world, Bits bits, int cell, int which, const Group *g = nullptr);
int best_kind(SocietyWorld &world, Bits bits, int cell, bool animal, const Group *g = nullptr);
// The best fibre a farming group's fibre plants give on its own land, 0 to 1;
// `k` (optional): that fibre kind (-1: none).
double fibre_factor(SocietyWorld &world, const Group &g, int *k = nullptr);
// What a cell would feed a group that settled there, by the way of life it
// would take up (way_for): fields and herds as the crops and herds it holds,
// or finds wild there, would yield; gathering as the land gives.
// `way` (optional): that way of life.
double settle_value(const Society &s, SocietyWorld &world, const Group &g, int cell, Way *way = nullptr);
// The crop and the herd a group lives by on its own cell (-1: none).
int crop_of(SocietyWorld &world, const Group &g);
int herd_of(SocietyWorld &world, const Group &g);
// A draught animal it holds that can work its land.
bool draught(SocietyWorld &world, const Group &g);
// A farmer's crop, a herder's or farmer's herd.
bool lives_by(const Group &g, int k);
// The places living by a range's kind (as their crop or herd) within kFollowReach of its radius.
int living_by(const Society &s, SocietyWorld &world, const Range &r);
// Kinds as words: "the cool-country grain and the hill flock".
std::string kinds_words(Bits bits);

// The power's plan (open: true for a plant, false for a herd).
PowerPlan plan_spread(const Society &s, SocietyWorld &world, PowerPlan pv, bool plant);

}  // namespace living

}  // namespace societas
