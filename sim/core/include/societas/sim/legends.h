#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

class SocietyWorld;
class HexGrid;
struct Society;
struct EonHistory;
struct Species;

// Legendary beasts: nine lineages of giants that a planet's evolution may, very rarely, make.
//
// Two things are kept apart here and never mixed:
// - What is so: `State::populations` (the animals themselves, each with a place), `State::lineages`
//   (those that lived and died in the eons before anyone was there) and `State::remains`. None of it is
//   ever told to the player. It goes on whether or not anyone looks, near the camera or not.
// - What people hold: `State::lore`, one entry for each people and population, from the first odd track to
//   a beast they have a name for. Only this reaches the record, the voices and the stories, and it can be
//   wrong, late, or outlive the animal.
//
// Facts first, then distort (docs/legendary-beasts.md has each kind's sources and bends):
// - Giants need much food over a large, lasting home, and grow where little hunts them. The blue whale
//   (30 m) feeds on krill; the largest flyer, Quetzalcoatlus, spanned 10 to 11 m; the largest amphibian,
//   Prionosuchus, was about 9 m long; cave animals are small, because caves are poor.
// - Large animals live long and breed slowly, so a small population can last for ages and then be lost to
//   a few bad centuries. Lineages of large animals last a few million years; some ("living fossils") far
//   longer. Bend: the lineages here last some tens of millions of years.
// - Most species that ever lived are gone, and most left nothing to find.
namespace legends {

enum Kind : int32_t {
    kGonda = 0,    // desert: swims through loose sand
    kIngalomber = 1,  // the deep sea: a ribbon-armed cephalopod
    kLacereon = 2,    // warm shallow seas: a long, cold-blooded swimmer
    kScrimador = 3,      // the oldest rain forest: a four-limbed glider
    kMirewallow = 4,    // deep wetlands: a giant amphibian
    kOrnadon = 5,   // cold boreal forest: a gentle armoured browser
    kArchnid = 6,  // caves: a ten-legged night hunter that follows the people it finds
    kBeyunga = 7,       // cold currents: the largest, an eyeless filter feeder
    kRimbore = 8,       // the edge of the winter ice: a blubber-thick grazer that rams the ice open from below
};
constexpr int kKinds = 9;

// What a meeting with it can be for the people who meet it.
enum class Temper : int32_t { Peaceful = 0, Defensive = 1, Dangerous = 2 };

struct KindRules {
    const char *id;          // "gonda": the model's and the tools' name
    const char *name;        // the naturalist's working name; never shown to a player
    const char *words;       // what a people first calls it: "the thing under the sand"
    bool sea;
    Temper temper;
    // The body, on a planet with Earth's gravity and air.
    double length_m;
    double mass_t;
    double gravity_power;    // how its length falls as gravity grows (1: bone and muscle carry it; 0: water does)
    double air_power;        // and grows with the air's density (flyers)
    // Its life.
    double lifespan_years;
    double mature_years;
    double births;           // a grown animal's young in a good year that live to their second
    // Its home.
    double home_km2;         // the good habitat one animal needs
    double least_km2;        // and that a lineage needs, connected, to arise and last
    double range_km2;        // the most one population spreads over
    int32_t most;            // the most animals in one population
    double roam_km;          // how far it may go in a season
    // Its history: arisings per million years in a full-sized home, and how long the lineage then lasts.
    double arise_per_myr;
    double last_myr;
    double head_start_myr;   // years its forebears need after life has reached the place
    // How people come to know of it, each a chance a season for one settlement within `notice_km` of one animal.
    double notice_km;
    double sign_chance;      // tracks, sounds, water behaving oddly
    double sight_chance;     // the animal itself
    double harm_chance;      // a meeting that kills (Dangerous), or hurts those who crowd it (Defensive);
                             // in a Peaceful kind, an accident: it is too large to notice what it runs down;
                             // in the archnid, that it takes up their trail and hunts them
    double harm_most;        // the most people one such meeting kills
    double hunted;           // how readily people who know it hunt it, 0 to 1
};
const KindRules &rules(int kind);
int kind_of(const std::string &id);  // -1: none

constexpr double kFit = 0.25;          // ground this good or better is habitat
constexpr double kEpochMyr = 2.0;      // the eons' step
constexpr double kAnimalsMyr = 600.0;  // large animals came late, however old life itself is (Earth: the last 600 Myr of 3,800)
constexpr int kMaxPatches = 6;         // the largest homes of each kind that can each make a lineage
constexpr double kPatchGrowth = 3.0;   // a home this many times the least counts as full-sized
constexpr double kMaxPatchRate = 2.0;  // and a larger one makes at most this many times more
constexpr double kMinBodyScale = 0.55; // a world that would shrink it further has none
constexpr int kFewestKinds = 2, kMostKinds = 3;  // kinds alive when the first people come, on a planet with homes for them
constexpr double kRelictRoom = 8.0;    // the animals a home too small for a lineage to like must still feed
constexpr int kLeastBreeders = 3;      // fewer animals than this find no mates
constexpr double kFossilChance = 0.3;  // a lost lineage leaves bones where people could one day find them
constexpr double kFossilFind = 0.004;  // a year, for a settlement on or beside them
constexpr double kStoryTravels = 0.05; // a year, to a people in touch with those who tell it
constexpr double kForgetYears = 60.0;  // people keep away from a place this long after the last trouble there
constexpr double kShunLand = 1.6;      // days to cross land they fear, relative
constexpr double kShunSea = 1.7;       // and sea
constexpr double kShunKm = 90.0;       // how far round a bad meeting on land they keep away
constexpr double kShunSeaKm = 260.0;   // and at sea
constexpr int kCarefulAfter = 3;       // bad meetings before a people learns how to live with it
constexpr double kCareful = 0.3;       // and what is left of the danger once it has
constexpr double kHuntChance = 0.004;  // a year, for a town that knows of a huntable one near it
constexpr double kHolyStillHunted = 0.25;  // and how much of that is left for a rimbore they think a blessing
constexpr double kRimboreWins = 0.85;      // of the hunts for one: it sinks their boats and lives
// The archnid's hunts. It takes the trail of one band or village in its country, follows it wherever it
// goes over land, and comes for it after dark, season after season. The people fight back: each season's fight
// wounds it, and wounded far enough it dies. It eats them to the last one, unless they are the only people left
// on the planet: then it leaves people::kMinGroup of them. It takes on no more than kMostPrey at once, and no
// town. It gives up when it has not been able to reach them for long (it cannot cross the sea).
constexpr double kHuntKm = 250.0;     // how far it follows in a season
constexpr double kTrailKm = 1500.0;   // the farthest it looks for a way round to them
constexpr int kLostSeasons = 8;       // seasons it cannot reach them before it gives them up
constexpr double kBlow = 0.09;        // a season's wounds from 200 people with no fire, walls, metal or watch (1 kills it)
constexpr double kMostPrey = 500.0;   // the most people it will take on at once
constexpr double kMend = 0.1;         // wounds that heal in a season when it is not hunting
constexpr size_t kMaxLineages = 32;
constexpr size_t kMaxSightings = 160;
constexpr size_t kKeptEntries = 36;     // the newest entries about beasts outlast the record's other news

// One animal.
struct Beast {
    int32_t id = 0;
    int32_t cell = -1;       // where it is this season
    int32_t from = -1;       // and was last season (the view moves it between the two)
    float born_years = 0.0f; // the era clock: below 0 for those older than history
    // An archnid's hunt (every other kind leaves these as they are).
    int32_t prey = -1;       // the group it is hunting (-1: none)
    float wounds = 0.0f;     // what people have done to it, 0 to 1; at 1 it dies
    int32_t nights = 0;      // the seasons it has come for its prey after dark
    int32_t taken = 0;       // and the people it has taken from them
    int32_t lost = 0;        // seasons in a row it could not reach them
};

enum class End : int32_t {
    Living = 0,
    Habitat = 1,   // its home shrank or was cut up
    Hunted = 2,
    Dwindled = 3,  // too few, too long
    HardAge = 4,   // the ages: a hardship of the planet
    Time = 5,      // the ages: outcompeted, or changed into something else
};
const char *end_name(End e);

// A living (or, once `ended_years` is set, lost) population of one kind in one connected home.
struct Population {
    int32_t id = 0;
    int32_t kind = 0;
    double age_myr = 0.0;          // how long the lineage had lived when the people appeared
    double ended_years = -1.0;     // the era year its last animal died (-1: living)
    End end = End::Living;
    int32_t heart = -1;            // the best ground of its home when it arose
    double home_km2 = 0.0;         // its habitat when the people appeared, and now
    double now_km2 = 0.0;
    float scale = 1.0f;            // this planet's effect on its size
    float strain = 0.0f;           // bad years lately, 0 to 1
    int32_t next_beast = 0;
    int32_t peak = 0;              // the most animals it has had since the people appeared
    int32_t born = 0, died = 0, hunted = 0, lost = 0;
    bool placed = false;           // set down by a developer, not by the world
    std::vector<Beast> beasts;
    std::vector<int32_t> range;    // the cells within its reach now, sorted
    bool living() const { return ended_years < 0.0; }
};

// One that came and went before anyone was there.
struct Lineage {
    int32_t kind = 0;
    int32_t cell = -1;
    float began_myr = 0.0f, ended_myr = 0.0f;  // the planet's age
    End end = End::Time;
};

// Bones that people could find.
struct Remains {
    int32_t kind = 0;
    int32_t cell = -1;       // on land
    float ago_myr = 0.0f;    // how old when the people appeared (0: died since)
    float years = 0.0f;      // the era year it died there, for a recent one
    int32_t found_by = -1;   // the people who found it
};

// What a people holds about one population (or, with `population` -1, about old bones).
enum class Knowing : int32_t { Nothing = 0, Signs = 1, Story = 2, Seen = 3, Known = 4 };
struct Lore {
    int32_t people = -1;
    int32_t population = -1;
    int32_t kind = 0;
    Knowing stage = Knowing::Nothing;
    float first_years = 0.0f, last_years = 0.0f;
    float harm_years = -1e9f;   // the last bad meeting
    int32_t signs = 0, sightings = 0, harms = 0;
    float dead = 0.0f;
    int32_t cell = -1;          // where they place it: the last thing that happened there
    int32_t harm_cell = -1;     // where it last killed
    int32_t heard_from = -1;    // the people whose story it was first
    bool careful = false;       // they have learned how to live with it
    std::string name;           // their name for it ("" until they have one)
    int32_t record = -1;        // the entry that told of it last
    int32_t myth = -1;          // the story they tell
};

// Something that happened between people and a beast (or its traces).
// (Night: an archnid came for them after dark.)
enum class Happening : int32_t { Sign = 0, Story = 1, Sighting = 2, Harm = 3, Stranding = 4, Hunt = 5, Bones = 6, Night = 7 };
struct Sighting {
    double years = 0.0;
    Happening what = Happening::Sign;
    int32_t kind = 0, population = -1, beast = -1;
    int32_t people = -1, group = -1, cell = -1;
};

// Words waiting for a voice this season (chronicles.cpp picks among them). Not saved: spent the season they are made.
struct Telling {
    int32_t group = -1;
    int32_t role = 0;      // VoiceRole
    double weight = 1.0;
    std::string text, truth;
};

struct State {
    bool lived = false;             // the eons have been worked out (false in worlds from before version 62)
    double gravity_g = 1.0;         // the planet's gravity and air, for the bodies
    double air = 1.0;
    std::vector<Population> populations;
    std::vector<Lineage> lineages;
    std::vector<Remains> remains;
    std::vector<Lore> lore;
    std::vector<Sighting> sightings;
    int32_t next_population = 0;
    // Where people keep away, as (cell, days relative), sorted: given to the world's searches (SocietyWorld::set_shunned).
    std::vector<std::pair<int32_t, float>> shunned;
    // Not saved.
    std::vector<Telling> tellings;

    bool quiet() const { return populations.empty() && remains.empty(); }
    const Population *population(int32_t id) const;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells, bool hunts = true);  // hunts: written by version 63 or later
};

// How good each cell is for each kind, from the world as it stands: its climate, relief, water and depth.
// Worked out once for a world (SocietyWorld::habitats) and shared by its copies.
class Habitats {
public:
    explicit Habitats(SocietyWorld &world);
    // 0 to 1, by nature alone.
    double fit(SocietyWorld &world, int kind, int cell) const;
    static double cell_km2(const SocietyWorld &world, int cell);
    // A connected home of a kind.
    struct Patch {
        int32_t heart = -1;     // its best cell
        double km2 = 0.0;       // habitat, each cell counted by its fit
        std::vector<int32_t> cells;
    };
    using Homes = std::array<std::vector<Patch>, kKinds>;
    Homes homes(SocietyWorld &world) const;  // for each kind, those large enough for a lineage
    // Every one of at least `least_km2`, the largest first.
    std::vector<Patch> patches(SocietyWorld &world, int kind, double least_km2) const;
    // The connected habitat round some cells, nearest first, up to `most_km2`.
    // `spoiled`: cells people have taken (sorted).
    std::vector<int32_t> reach(SocietyWorld &world, int kind, const std::vector<int32_t> &from, double most_km2,
                               const std::vector<int32_t> &spoiled) const;
    double cell_km() const { return cell_km_; }
    uint64_t generation() const { return generation_; }

private:
    uint64_t generation_ = 0;
    double cell_km_ = 28.0;
    std::vector<float> cave_;       // how likely its rock holds large caves, 0 to 1
    std::vector<float> cold_;       // how much colder the sea is than its latitude's (C)
    std::vector<uint8_t> shelf_;    // sea within reach of a coast
};

// How large a kind grows on this planet, relative to Earth.
double body_scale(int kind, double gravity_g, double air);

// The eons before the people: which kinds arose, where and when, and which still live. Two or three kinds do on a
// planet with homes for them; fewer, or none, where it has not. Nothing keeps them alive after that. Pure: the same world
// and seed give the same past. `coarse` is the grid `eon.arrival_myr` is on. Fills an empty State.
// `luck`: another roll of the same planet's dice, for measuring the odds (the game's is always 0).
void live_through_the_ages(State &st, SocietyWorld &world, const Habitats::Homes &homes, const EonHistory &eon, const HexGrid &coarse,
                           double emerged_years, double gravity_g, double air, uint64_t luck = 0);

// Puts a living population of a kind in the nearest good habitat to a place, whatever the odds (developers and
// tests only). False, and why, where none lies within reach.
bool place(Society &s, SocietyWorld &world, int kind, const Vec3 &where, double now_years, std::string &why);

// What the world must know of the legends after it is built or loaded.
void sync(Society &s, SocietyWorld &world);

// Where in its cell an animal stays (stable, the same for every reader).
Vec3 site(const HexGrid &grid, const Beast &b, int32_t cell);

// Where to look for one now: its site, or for the season after a village met it (or found its traces) the
// near side of its range from there, so that "seen near" a place is true of the picture as well.
struct Whereabouts {
    Vec3 at{0.0, 0.0, 1.0};
    bool met = false;
    int32_t group = -1;      // who met it
};
Whereabouts whereabouts(const Society &s, const HexGrid &grid, double radius_km, const Population &p, const Beast &b, double now_years);
// And where something told of happened: between the village and the animal, on the animal's ground.
Vec3 met_at(const Society &s, const HexGrid &grid, double radius_km, const Sighting &e);

}  // namespace legends

}  // namespace societas
