#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/util/binary_io.h"

namespace societas {

class SocietyWorld;
struct Society;
struct Group;
struct PowerPlan;

// Living Resources: the wild ancestors of crops and herds, where they live,
// who tames them, and how they spread.
//
// Seven wild ancestors, each with a climate it thrives in: four plants (a
// cool-country grain, a hot-country grain, a marsh grain, a root crop) and
// three animals (a hill flock, a great grazer that can pull a plough, a
// cold-country herd). At the commit each gets a few native areas, decided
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
// Garden plants: the lesser local plants any settled people may come to tend
// where no better crop grows (as in eastern North America, New Guinea and
// Amazonia). They have no wild range of their own: they are everywhere, and
// poor. The first seven kinds are the wild ancestors with native areas.
constexpr int kGardenPlants = 7;
constexpr int kWildKinds = 7;
constexpr int kKinds = 8;
constexpr int kFirstAnimal = 4;
constexpr uint8_t kPlants = 0x8F;
constexpr uint8_t kAnimals = 0x70;
constexpr uint8_t kAll = kPlants | kAnimals;

struct Kind {
    const char *name;       // "cool-country grain"
    const char *wild;       // "a wild grass with heavy seed heads"
    const char *role;       // "a cereal for cool and dry-summer lands"
    bool animal;
    double field_yield;     // a crop's fields, relative to the old single grain (1)
    double flood_yield;     // on a floodplain
    double herd_yield;      // a herd's food from the land's grass
    bool draught;           // can pull a plough
    // The climate it thrives in: 0 outside the outer pair, 1 inside the inner (annual means).
    double temp_lo0, temp_lo1, temp_hi1, temp_hi0;
    double rain_lo0, rain_lo1, rain_hi1, rain_hi0;
};
const Kind &kind(int k);
inline bool is_animal(int k) { return k >= kFirstAnimal && k < kWildKinds; }

// How well a kind grows or grazes in a climate, 0 to 1. A floodplain waters
// a crop whatever the rain (the marsh grain above all).
double fit(int k, double temp_c, double rain_mm, bool floodplain);
double fit_at(SocietyWorld &world, int k, int cell);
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

struct State {
    std::vector<Range> ranges;
    std::vector<FirstTame> firsts;
    bool placed = false;        // the native areas are decided
    // Derived, not saved: per cell, the kinds growing wild there (bits); rebuilt by sync.
    std::vector<uint8_t> wild;
    uint64_t wild_generation = 0;
    size_t wild_ranges = static_cast<size_t>(-1);
    void save(ByteWriter &w, const std::vector<Group> &groups) const;
    bool load(ByteReader &r, int cells, std::vector<Group> &groups);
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
uint8_t wild_at(const Society &s, int cell);

// The best a group's crops do on a cell's fields and floodplain, and its
// herds on its grass, 0 to about 1.2 (0: nothing it holds grows there).
double field_factor(SocietyWorld &world, const Group &g, int cell);
double flood_factor(SocietyWorld &world, const Group &g, int cell);
double herd_factor(SocietyWorld &world, const Group &g, int cell);
// The best of the kinds in `bits` on a cell: its fit times its yield on
// fields (which 0), floodplain (1) or grass (2); and the kind itself, plant
// or animal (-1: none grows there).
double best_factor(SocietyWorld &world, uint8_t bits, int cell, int which);
int best_kind(SocietyWorld &world, uint8_t bits, int cell, bool animal);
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
std::string kinds_words(uint8_t bits);

// The power's plan (open: true for a plant, false for a herd).
PowerPlan plan_spread(const Society &s, SocietyWorld &world, PowerPlan pv, bool plant);

}  // namespace living

}  // namespace societas
