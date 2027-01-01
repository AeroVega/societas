#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

class SocietyWorld;
struct EonHistory;

// Legendary biomes: a few extraordinary countries that a planet's own history makes, each where an unusual
// conjunction of rock, water, climate and life holds (docs/legendary-biomes.md has the nine and their reasons).
//
// Three things are kept apart, and tested apart:
// - Habitat (Lands::fit): how well a cell suits a kind, from the world as it stands. It never looks at the
//   seed's luck, and nothing ever puts a kind where it is 0.
// - Emergence (arise): which of the suited kinds this planet's history made, once, before its first people.
//   Two or three on a planet that can hold them; fewer, and never by force, on one that cannot.
// - Persistence (step): every year each region gains or loses ground by its habitat and by what people do to
//   it. One that is lost stays lost.
// None of it is told to the player: there is no list, no marker, no count and no notice.
namespace wonders {

// The order is saved: append only.
enum Kind : int32_t {
    kGlasswood = 0,
    kLanternMarsh = 1,
    kCrimsonExpanse = 2,
    kPrismReefs = 3,
    kSkyrootForest = 4,
    kSingingHollows = 5,
    kFrozenBloom = 6,
    kEmeraldCaldera = 7,
    kMirrorBasin = 8,
};
constexpr int kKinds = 9;

struct KindRules {
    const char *id;       // "glasswood": the tools' and the assets' name
    const char *name;     // the developers' working name; never shown to a player
    bool sea;
    bool built;           // it has its look, its animals and its uses. The game makes only these.
    double least_km2;     // connected habitat (each cell counted by its fit) it needs to arise and last
    double most_km2;      // the most ground one region covers
    double weight;        // how readily it is drawn, against the others a planet could have
    double grow_years;    // for a cell of good habitat beside it to be taken
    double wither_years;  // for a cell that no longer suits it to be lost
};
const KindRules &rules(int kind);
int kind_of(const std::string &id);  // -1: none

constexpr double kFit = 0.25;            // ground this good or better can hold it
constexpr double kEdge = 0.12;           // a cell with less of it than this is not part of the region
constexpr double kPanBed = 0.25;         // of a mirror basin's hold: above it the ground is salt, and floods
constexpr int kFewest = 2, kMost = 3;    // regions on a planet that can hold them
constexpr double kApartKm = 900.0;       // hearts of two regions stand at least this far apart
// On foot from the first people's home: one of them lies within the first of these if any suits there, or else
// within the second. People spread about 4,000 km in fifteen centuries, and only country they know is drawn whole.
// None is sought on their doorstep: a wonder everyone is born beside is only the landscape.
constexpr double kDoorstepKm = 600.0;
constexpr double kNearKm = 2500.0;
constexpr double kReachKm = 6000.0;
constexpr int kStepYears = 10;           // the ground is reckoned this often
constexpr double kRelict = 0.35;         // the share of least_km2 a small, relict region can do with

enum class End : int32_t { Living = 0, Climate = 1, Ground = 2, People = 3 };

struct Region {
    int32_t id = 0;
    int32_t kind = 0;
    int32_t heart = -1;
    float age_myr = 0.0f;          // how long it had stood when the people appeared
    bool relict = false;           // it arose in less country than its kind likes
    double ended_years = -1.0;     // the era year the last of it went (-1: living)
    End end = End::Living;
    double first_km2 = 0.0, now_km2 = 0.0;
    std::vector<int32_t> cells;    // sorted
    std::vector<uint8_t> hold;     // per cell, how fully it has the ground, 0 to 255
    // A mirror basin's bed, laid level by ages of water: sorted, set when it arose and never changed, since
    // the ground stays as it is whatever becomes of what lived on it. The drawn land is flattened there.
    std::vector<int32_t> floor;
    bool living() const { return ended_years < 0.0; }
    // 0 to 1: how much of it stands on a cell.
    double at(int32_t cell) const;
};

// What a people makes of a region it lives beside. Each people comes to its own, by its own ways and its luck.
enum class Stance : uint8_t { None = 0, Passed = 1, Worked = 2, Kept = 3, Shunned = 4 };
struct Tie {
    int32_t people = -1, region = -1;
    Stance stance = Stance::None;  // None: some have seen it, and they have no word for it yet
    float met = 0.0f;              // years they have lived beside it
    float since = 0.0f;            // when they took their stance
    int32_t record = -1;
    std::string name;              // their word for the place
    bool over = false;             // it is gone, and they tell of it
};

struct State {
    bool arose = false;            // the planet's history has been worked out
    int32_t next_region = 0;
    int32_t year = -2147483647;    // the last year stepped
    std::vector<Region> regions;
    std::vector<Tie> ties;         // by people, then region
    uint64_t serial = 0;           // changes with the ground they hold, and no two differing states share one (not saved)

    const Region *region_at(int32_t cell) const;  // the living region that holds most of a cell
    const Region *region(int32_t id) const;
    const Tie *tie(int32_t people, int32_t region) const;
    // Whether a people takes what grows in the region on or beside a cell: 1, or 0.
    double harvests(int32_t people, int32_t cell, const SocietyWorld &world) const;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells, int32_t next_people);
};

// What each cell offers each kind, by nature and as the ground now stands.
class Lands {
public:
    explicit Lands(SocietyWorld &world);
    double fit(SocietyWorld &world, int kind, int cell) const;
    struct Patch {
        int32_t heart = -1;
        double km2 = 0.0;
        std::vector<int32_t> cells;  // nearest the heart first
    };
    std::vector<Patch> patches(SocietyWorld &world, int kind, double least_km2) const;
    uint64_t generation() const { return generation_; }

private:
    uint64_t generation_ = 0;
    std::vector<float> iron_, sand_;     // belts of iron-rich and of soft, well-cemented rock, 0 to 1
    std::vector<float> inland_km_;       // on land, how far the sea is (to 1,200)
    std::vector<uint8_t> basin_;         // 1 on or beside a lake that no river leaves
    std::vector<float> vent_km_;         // to the nearest volcano (to 400)
};

// The odds, for surveys: which kinds may be drawn, and another roll of the dice.
struct Draw {
    bool all_kinds = false;   // the nine, whether or not they are built
    uint64_t luck = 0;
};
// The planet's history, once. Pure: the same world and seed give the same regions.
void arise(State &st, SocietyWorld &world, const EonHistory &eon, double emerged_years, const Draw &draw = {});

// How deep the season's water stands on a mirror basin, 0 to 1, at a fraction of the homeland's year from its
// spring: the rains fill it (summer's near the equator, winter's beyond) and the sun dries it to salt.
double flood(const SocietyWorld &world, int32_t cell, double year_fraction);
double flood(const Vec3 &at, const Vec3 &home, double year_fraction);

// kStepYears of it, in the years that divide by them; nothing in the others. `taken`: per cell, the share people have cleared or worn away, or empty where no one lives.
void step(State &st, SocietyWorld &world, int32_t year_index, double now_years, const std::vector<std::pair<int32_t, float>> &taken);

}  // namespace wonders

}  // namespace societas
