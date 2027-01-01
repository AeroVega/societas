#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "societas/climate/storms.h"
#include "societas/climate/weather.h"
#include "societas/grid/hex_grid.h"
#include "societas/util/binary_io.h"
#include "societas/util/cow.h"
#include "societas/util/vec3.h"

namespace societas {

class SocietyWorld;
struct Society;
struct Group;
struct LandYield;

// Living ecology: the ordinary animals of the planet, as populations.
//
// Every species has a number of animals in every district of a coarse grid
// (about 110 km across on an Earth-sized planet) where the land or the water
// suits it. Once a year they breed, starve, are eaten, hunted and crowded out,
// and some walk, fly or swim to the next district. Nothing in it needs people,
// or a player watching: the view draws animals from these numbers and never
// the other way round.
//
// Which species a planet has is its own natural history (assemble): each arose
// on one land or in one sea that suited it, spread as far as walking, flying
// or swimming took it, and lived or died through the hard age the planet had.
// Two continents a sea apart hold different animals.
//
// Facts first, then distort:
// - Numbers follow food. Plant-eaters weigh from under 100 kg to over 10 t per
//   km2, by the land's plant growth (Coe et al. 1976; Hatton et al. 2015).
//   Populations grow by about r = 0.05 a year (elephants) to over 1 (hares),
//   falling with body mass (Fenchel 1974).
// - About 90 kg of large carnivore lives on 10,000 kg of prey (Carbone and
//   Gittleman 2002), eating some ten times its weight a year.
// - Slow breeders cannot bear steady hunting that fast breeders shrug off:
//   the large, slow animals of several continents vanished soon after people
//   came (Martin 1984; critics: climate did part of it, Wroe et al. 2013).
// - Of 148 large plant-eaters 14 were domesticated. An animal that panics,
//   fights, will not breed penned, grows slowly or follows no leader never was,
//   however often single ones were tamed (Diamond 2002).
// Bends: one guild competes evenly; prey is shared by size alone; ranges move
// between neighbouring districts only, with rare crossings of the sea; a wild
// range the older game placed (living::Range) is where those herds begin.
namespace wildlife {

constexpr int kSpecies = 42;             // (64 at most: the masks of what a district holds have a bit each)
constexpr int kGridLevel = 6;            // the districts' grid (or the planet's own, where that is coarser)
constexpr double kMaxStepYears = 4.0;

// Where it lives and moves. A bird is of the land, the fresh water or the sea it feeds on.
enum class Medium : uint8_t { Land, Fresh, Sea };
enum class Diet : uint8_t { Graze, Browse, Mixed, Meat, Carrion, Water, Plankton };
// Groups by weight, which prey is shared by.
enum Size : uint8_t { kSmall = 1, kMedium = 2, kLarge = 4, kHuge = 8, kFowl = 16, kFry = 32, kGameFish = 64 };
enum class Bond : uint8_t { Alone, Pair, Family, Herd, Pack, Flock, School, Colony };

// What a domestic population can do for its keepers, where they know how to
// use it. The integration point for the technology web: it can ask
// `services(g)` whether a place has an animal that pulls, carries or gives wool.
enum Service : uint16_t {
    kMeat = 1, kMilk = 2, kWool = 4, kHide = 8, kEggs = 16, kPull = 32, kCarry = 64, kRide = 128, kGuard = 256, kHunt = 512, kCompany = 1024
};

struct Species {
    const char *id;            // stable: saves, models and tests know it by its place in the table and this
    const char *name;          // plain words, as the world's own account has it: "lyre-horned runner"
    const char *plural;
    const char *about;         // one line of natural history
    Medium medium;
    Diet diet;
    Size size;
    Bond bond;
    double kg;
    double density;            // animals per km2 on the best land or water for it
    double growth;             // a year, at best
    double vagility;           // how fast its people of animals spreads (km2 a year)
    double crossing_km;        // open water (or land, for the sea's) it can cross now and then
    // Climate: 0 outside the outer pair, 1 inside the inner (annual means, C and mm).
    double t0, t1, t2, t3;
    double p0, p1, p2, p3;
    // How it takes to each kind of country, 0 to 1.
    double grass, wood, forest, desert, tundra, hills, wet, coast;
    bool migrant;              // moves with the seasons across several districts
    float hunted;              // how readily people take it (0: not at all)
    float danger;              // to people: attacks, 0 to 1
    float pest;                // to crops, 0 to 1
    float raider;              // to livestock, 0 to 1
    // Domestication: 0 for one that never can be. Above 0, how readily a
    // population kept over generations comes to breed under people's care.
    float docile;
    bool tameable;             // single animals can be tamed, whether or not they would ever breed
    uint16_t services;         // Service bits, of the domestic form
    int8_t living_kind;        // living::kHillFlock and so on, for the wild ancestors of those herds (-1: none)
    int16_t band_lo, band_hi;  // animals seen together
    // The legendary biome it is at home in, and lives nowhere outside of (wonders::Kind; -1: an ordinary animal,
    // which strays into the edges of one but does not live in its heart).
    int8_t native = -1;
};
const Species &species(int s);
int species_by_id(const char *id);  // -1 if none
int species_of_kind(int living_kind);  // the wild ancestor of a herd kind (-1: a plant)

// What one of the planet's own cells is like for animals (derived from the world).
struct Ground {
    float temp_c = 0.0f, rain_mm = 0.0f;
    uint8_t grass = 0, wood = 0, forest = 0, desert = 0, tundra = 0, hills = 0, wet = 0;  // shares, 255 = all
    enum Kind : uint8_t { kBarren = 0, kLand = 1, kRiver = 2, kLake = 4, kCoast = 8, kShelf = 16, kDeep = 32, kIce = 64 };
    uint8_t kind = 0;
    int8_t bounty = 0;  // the resource editor's game, percent more or less
    int8_t wonder = -1;  // the legendary biome that holds it (wonders::Kind), and how fully, 255 = all
    uint8_t hold = 0;
};
// How well a species does on one cell, 0 to 1.
double suits(int s, const Ground &g);

// The districts and what each could carry, worked out from the world (never saved).
struct Table {
    uint64_t generation = 0;                    // the SocietyWorld it was made from
    uint64_t wonders = 0;                       // and the ground its legendary biomes held (SocietyWorld::wonder_serial)
    std::shared_ptr<const HexGrid> grid;        // the districts
    std::shared_ptr<const HexGrid> cells;       // the planet's own cells
    std::vector<int32_t> parent;                // per planet cell, its district
    std::vector<Ground> ground;                 // per planet cell
    std::vector<int32_t> first;                 // per district, its first entry (districts + 1)
    std::vector<uint8_t> who;                   // per entry, the species
    std::vector<float> cap;                     // per entry, animals it could carry alone, in a normal year
    std::vector<int32_t> next;                  // six a entry: the same species' entries next door (-1)
    std::vector<int32_t> home;                  // per entry, its district
    struct District {
        float land_km2 = 0.0f, fresh_km2 = 0.0f, sea_km2 = 0.0f;
        float plants = 0.0f;                    // plant growth, 0 to 1 (Miami model)
        float temp_c = 0.0f, rain_mm = 0.0f, swing_c = 0.0f;  // swing: how much warmer midsummer is than the year
        float game_ref = 0.0f, fish_ref = 0.0f; // kg of game and of fish land and water like this usually carry
        WeatherPoint weather;
        storms::Spot storm{};                   // where it sits in the storms' grid
        int32_t pool = 0;                       // migrants move about within a pool of districts
    };
    std::vector<District> district;
    int pools = 0;
    struct Mover { int32_t entry; uint8_t who; std::array<float, 4> likes; };
    std::vector<Mover> movers;                  // the entries of migrants, by species, and how they like each season there
    double district_km = 110.0;
    int entry(int district_cell, int s) const;  // -1 where the species has none
};

// What people do to a district in a year (all zero where there are none).
struct Pressure {
    float hunters = 0.0f;     // people living by game, per km2 of land
    float fishers = 0.0f;     // and by the water, per km2 of water
    float farmed = 0.0f;      // the share of the land under fields and houses
    float grazed = 0.0f;      // the share of its grass their herds take
    float rain = 1.0f;        // the player's weather over it, relative
    float blow = 0.0f;        // the share a disaster kills
    std::array<uint8_t, 2> spare{};  // species (+1) people there hold sacred, and do not hunt
};

// A species lost: from the whole planet, or from the land a people knew.
struct Loss {
    int32_t species = 0;
    float years = 0.0f;       // the society's calendar, below 0 for before it began
    int32_t district = -1;    // where the last of them were
    int32_t cause = 0;        // LossCause
    int32_t record = -1;
};
enum LossCause : int32_t { kLostHardAge = 0, kLostClimate = 1, kLostHunting = 2, kLostFields = 3, kLostHunters = 4 };

// --- People and animals ----------------------------------------------------

// What the animals round a place make of its food, relative to a world without the count
// (Group::animals; worked out at each harvest, read by the seasons and the land's yields).
struct Around {
    float game = 1.0f;        // gathering and hunting on the land
    float fishery = 1.0f;     // the catch
    float pasture = 1.0f;     // herds: the state of the grass, and what hunts them
    float fields = 1.0f;      // crops: what raids them, and what the yard's animals add
};

// What a people knows and thinks of a species. Knowledge starts where they
// live among it, and otherwise only comes from peoples they meet.
enum class Heed : uint8_t { None = 0, Seen = 1, Tracked = 2, Named = 3 };
enum class Regard : uint8_t { Plain = 0, Game = 1, Feared = 2, Pest = 3, Sacred = 4, Kept = 5, Companion = 6 };
struct Lore {
    int32_t people = -1;
    uint8_t species = 0;
    Heed heed = Heed::None;
    Regard regard = Regard::Plain;
    float years = 0.0f;       // years of living with it, up to naming it; afterwards, years since any were seen in their land
    float since = 0.0f;       // when it was named
    int32_t from = -1;        // the people whose word and tales it came with (-1: their own)
    std::string name;         // their word for it
    bool gone = false;        // they tell of it, and none are left in their land
};

// A domestic line: animals bred by people, apart from the wild ones.
struct Lineage {
    int32_t species = 0;
    int32_t parent = -1;      // the line it came of (-1: straight from the wild)
    int32_t people = -1, group = -1, cell = -1;  // where it was first bred
    float years = 0.0f;
    int32_t places = 0;       // places that keep it now
    float ended = -1.0f;      // when the last of them were gone (-1: living)
    std::string name;
};

// A place's dealings with one kind of animal.
struct Keep {
    uint8_t species = 0;
    int16_t line = -1;        // the domestic line it keeps (-1: only the wild ones it works with)
    float bond = 0.0f;        // how far sustained dealings have come: kTamed for tame ones, 1 for a line of their own
    float stock = 0.0f;       // how full their herd, flock or pack is, 0 to 1 of what the place can keep
    float lean = 0.0f;        // years running without the country or the hands for it
};
constexpr float kTamed = 0.35f;

struct Folk {
    int32_t group = -1;
    std::vector<Keep> keeps;
    const Keep *keep(int s) const;
};

// --- The state ---------------------------------------------------------------

struct State {
    bool born = false;            // the planet has animals
    bool natural = false;         // from its own deep history (false: first counted when an older world was opened)
    int32_t year = -2147483647;   // the last year stepped
    CowVector<float> n;         // animals, per entry of the table
    CowVector<float> cover;     // per district: the state of its grazing and browse, 1 as in the wild
    std::vector<Loss> losses;
    std::vector<uint8_t> arose;   // per species: it has lived on this planet
    std::vector<Lore> lore;       // by people, then species
    std::vector<Lineage> lines;
    std::vector<Folk> folk;       // by group id
    float told = -1e6f;           // when the last of the lesser stories was written
    std::vector<int32_t> brought; // species the player or people carried to a land it did not come from (species, district pairs)

    // Derived.
    std::shared_ptr<const Table> table;
    CowVector<float> shift;     // per entry: where migrants stand this season (1 for those that stay)
    int shift_season = -1;
    uint64_t serial = 0;          // changes with every step, for the view
    struct Raw { std::vector<int32_t> district; std::vector<uint8_t> who; std::vector<float> n; } raw;  // as loaded, until the world is ready

    double total(int s) const;    // animals on the planet
    const Folk *of(int32_t group) const;
    Folk *of(int32_t group);
    const Lore *know(int32_t people, int s) const;
    Lore *know(int32_t people, int s);
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells, int32_t next_people, int32_t next_group);
};

// How the world came to have the animals it has.
struct History {
    // The share of life that lived through the hard age, over a coarse grid (EonHistory::survival: the low seven
    // bits; empty: the planet had none), and what it was.
    const std::vector<uint8_t> *survival = nullptr;
    int hardship = 0;             // PressureKind
    bool to_the_hardship = false; // stand at its height (the age of life's chapter), not after it
    double gravity = 1.0;         // relative to Earth: a heavy planet has no huge animals
};
void assemble(State &st, SocietyWorld &world, const History &history, const std::vector<int32_t> *living_ranges = nullptr);

// Brings the table up to the world as it is, the animals with it. Cheap when nothing changed.
void sync(State &st, SocietyWorld &world);
// One step of the planet's animals. `pressure`: per district, or empty where no one lives.
void step(State &st, SocietyWorld &world, int32_t year_index, double years, const std::vector<Pressure> &pressure);
// Where the migrants stand in a season (0 the homeland's spring, 1 summer, 2 autumn, 3 winter).
void season(State &st, const SocietyWorld &world, int season_of_year);
// Animals put down where they may never have been (a power, a test). Returns how many took.
double introduce(State &st, SocietyWorld &world, int s, int cell, double animals);

// Reads. Animals per km2 on one cell of the planet, as they stand this season, or over the whole year.
double density_at(const State &st, int s, int cell, bool of_year = false);
// How full of a species its own water (or land) is in that cell, against the best there is for it, 0 to 1.
double fullness_at(const State &st, int s, int cell, bool of_year = false);
// Kilograms a km2 of what people hunt, and of what they fish, there; the
// legendary beasts may ask the same of the land and water they need.
double game_kg_km2(const State &st, int cell);
double fish_kg_km2(const State &st, int cell);
// How rich a cell's wild food is against land and water like it (1: the usual).
double game_worth(const State &st, int cell);
double fish_worth(const State &st, int cell);
// How a place's animals draw or repel founders, about 0.85 to 1.2.
double draw(const State &st, int cell);
// What the animals a place keeps can do for it (Service bits).
uint16_t services(const State &st, const Group &g);
// Whether this land and climate can feed a species under people's care, 0 to 1.
double keeps_well(int s, const LandYield &y);
// Whether herds run wild for the taking the old way: any world without the count.
// In the others a herd is kept once a place has a line of its own (Keep::bond).
bool tamed_at_once(const State &st, int living_kind);
// The wild ancestor of a herd kind runs there now.
bool wild_herd(const State &st, int living_kind, int cell);

// A place's wild food in a year: the land's, as rich in game and fish as it is now.
double wild_food(const Group &g, const LandYield &y);

// The wild ancestor's line names and stories, for the pages: a species in a people's own word, or in plain words.
std::string called(const State &st, int32_t people, int s, bool plural = true);
const char *regard_words(Regard r);  // "hunted for food", "held sacred"
const char *cause_words(int32_t cause);

}  // namespace wildlife

}  // namespace societas
