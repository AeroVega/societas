#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/climate/storms.h"
#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

class SocietyWorld;
struct Society;
struct Group;

// What great storms (climate/storms.h) do to people, and what people make of it (docs/weather.md).
//
// The storms themselves are never saved. What they did is: each strike is applied once, at the hour the
// storm's strongest wind passed the village, in time order between the season's steps, whatever the length
// of a tick. A strike is a pure function of the storm and the place; what it costs also depends on what the
// village has built and what its people have learned, which are saved.
//
// Facts first: a gale mostly costs roofs, crops and boats; a great cyclone on a low coast kills by its surge,
// and inland by the flood. People who live with such storms learn their season and signs (the swell, the sky,
// the birds), move stores and draw up boats, and build on higher ground and with heavier walls; the memory
// lasts a few generations without a storm to renew it.
namespace storm_lore {
constexpr double kHarmMs = storms::kGaleMs;  // winds below this do no harm
constexpr double kTraceRainMm = 0.01;        // less cyclone rain than this in a season is none
constexpr double kGreatMs = 60.0;            // the worst: losses grow no further
// Material loss starts well above a gale and rises steeply: most storms take little, and a young village in storm
// country can still grow (the growth table, "storms: grow the worlds"). Fewer die, and only in the greatest.
constexpr double kLossMs = 30.0;
constexpr double kDeadlyMs = 38.0;
constexpr double kKnowHalfYears = 90.0;      // knowledge halves in this long without storms
constexpr double kFearHalfYears = 60.0;      // and the fear of an exposed shore in this long
constexpr double kLearnedKnow = 0.35;        // they know its season and signs
constexpr double kBuiltKnow = 0.65;          // and build for it, if their ways let them
constexpr int kLearnedStorms = 6;            // not before they have seen this many
constexpr double kBuildYears = 40.0;         // and building follows learning by a generation and more
constexpr double kShunKm = 200.0;            // new villages keep off low coasts this near a remembered strike
constexpr double kShunPull = 0.65;           // and by this much, at the most fear
constexpr double kStoryYears = 18.0;         // a people's storm entries come at least this far apart, save the worst
constexpr double kReadyStoryYears = 45.0;    // and this far where the storm found them ready, which is less to tell
constexpr double kGoodRainYears = 25.0;      // a region's good rains are told at most once a generation
constexpr size_t kMaxRecent = 48;            // strikes kept for the view (State::keep)
constexpr double kRepairYears = 1.0;         // what a strike did to a village's homes shows this long
constexpr size_t kMaxScars = 12;             // exposed shores a people remembers
constexpr size_t kMaxClosures = 64;

enum class Stage : int32_t { Unknown = 0, Feared = 1, Learned = 2, Built = 3 };

// One storm at one place: its strongest wind there, and when.
struct Passing {
    double years = 0.0;
    float wind_ms = 0.0f;     // 0: it never reached the harm threshold here
    Vec3 from{};              // a unit tangent: the direction it came from
    bool from_sea = false;
};
// Pure: the storm's strongest wind at `at`. `radius_km`: the planet's.
Passing passing(const storms::Storm &s, const Vec3 &at, double year_days, double radius_km);
// The wind a storm of `wind_ms` and `radius_km` (its cloud's edge) brings at `km` from its middle.
double wind_at(storms::Kind kind, double wind_ms, double storm_radius_km, double km);

// What a place has that a storm can reach, and what guards it.
struct Exposure {
    double surge = 0.0;       // 0 (inland or high) to 1 (a low coast)
    bool flood = false;       // homes on a floodplain
    bool boats = false;       // on a coast or a river: boats and fishing
    bool granaries = false, pottery = false, canals = false, terraces = false, masonry = false;
    bool watch = false;       // a beacon or a stone circle: they see it coming
    bool harbour = false;     // boats have somewhere to be drawn up
    bool built = false;       // their people build against storms (Stage::Built)
    int polity = 0;           // culture::Polity
};
struct Damage {
    double crop = 0.0;        // share of the standing crop, and of the season's
    double stores = 0.0;      // share of the stores soaked
    double homes = 0.0;       // food spent rebuilding, person-years per person
    double catch_ = 0.0;      // share of the season's fishing lost
    double deaths = 0.0;      // share of the people
    double severity = 0.0;    // 0 to 1, by the wind alone
};
Damage damage(double wind_ms, const Exposure &e, double know);

struct Lore {
    int32_t people = -1;
    int32_t struck = 0;               // storms that have reached them
    int32_t season[4] = {0, 0, 0, 0}; // by the season of their year
    float worst_wind = 0.0f;
    double worst_years = 0.0;
    std::string worst_name;           // their name for the worst
    int32_t worst_record = -1;
    float know = 0.0f;                // as of `know_years`
    double know_years = 0.0;
    int32_t stage = 0;                // Stage
    int32_t learned_record = -1, built_record = -1;
    double learned_years = -1e9;
    double story_years = -1e9;        // the last storm entry
    double good_years = -1e9;         // the last good rains told of them
    double shore_years = -1e9;        // the last time a village kept back from the shore was told
    int32_t heard_from = -1;
    // The storm now passing: what it has done to them so far.
    uint64_t storm = 0;
    float tally_know = 0.0f;          // what they knew when it came
    float tally_severity = 0.0f, tally_wind = 0.0f, tally_dead = 0.0f, tally_lost = 0.0f, tally_people = 0.0f;
    int32_t tally_villages = 0, tally_record = -1;
    bool tally_told = false;          // it has stopped time
    double known_at(double years) const;
};

// A shore a people knows to be exposed.
struct Scar {
    int32_t people = -1, cell = -1;
    float fear = 0.0f;
    double years = 0.0;
};
// What a strike takes from the season under way.
struct Hit {
    int32_t group = -1;
    float crop = 0.0f, catch_ = 0.0f;
};
// Sea ways closed for a while near a strike.
struct Closure {
    Vec3 at{0.0, 0.0, 1.0};
    float radius_km = 0.0f;
    double until_years = 0.0;
};
// For the view and the ledger: a strike, and what it cost.
struct Strike {
    uint64_t storm = 0;
    int32_t group = -1, people = -1, cell = -1;
    double years = 0.0;
    float wind_ms = 0.0f, dead = 0.0f, lost = 0.0f, crop = 0.0f;  // lost: stored food, person-years
    int32_t record = -1;
};
// A farming region's rains, as told.
struct Region {
    int32_t region = -1;
    double dry_years = -1e9, good_years = -1e9;
};

// A strike waiting for its hour (derived: worked out again when the season or the villages change).
struct Due {
    double years = 0.0;
    uint64_t storm = 0;
    int32_t group = -1;
    float wind_ms = 0.0f;
    Vec3 from{};
    bool from_sea = false;
};

struct State {
    std::vector<Lore> lore;           // by people id
    std::vector<Scar> scars;
    std::vector<Hit> hits;            // this season's
    std::vector<Closure> closures;
    std::vector<Strike> recent;       // newest last
    // Adds a strike; past kMaxRecent one goes: the oldest already repaired, else the one of the weakest wind. A
    // great storm reaches more villages than there is room for, and most of them it hardly touches.
    void keep(const Strike &k);
    std::vector<Region> regions;      // by region id
    double done_years = -1e30;        // the hour of the last strike applied

    std::vector<Due> due;             // not saved
    double due_from = -1e30;          // not saved: the season `due` was worked out for
    uint64_t due_world = 0;
    size_t due_groups = 0;
    int32_t due_next_group = 0;

    const Lore *lore_of(int32_t people) const;
    const Hit *hit_of(int32_t group) const;
    bool closed(const SocietyWorld &world, int cell, double years) const;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

// The strikes of the season [from, to) on the villages as they stand, in time order. Pure.
std::vector<Due> strikes_between(const Society &s, const SocietyWorld &world, double from_years, double to_years);
// What guards a village (from what it knows and has built).
Exposure exposure_of(const Society &s, SocietyWorld &world, const Group &g);
// The share by which a people's memory of exposed shores thins the draw of a cell (1: none).
double shun(const Society &s, SocietyWorld &world, int32_t people, int cell);

}  // namespace storm_lore
}  // namespace societas
