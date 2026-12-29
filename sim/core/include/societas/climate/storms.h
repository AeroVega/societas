#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "societas/util/vec3.h"

namespace societas {

class Climate;
class Orbit;
struct PlanetParams;
struct WeatherYear;

// Storms: the weather systems a planet's climate makes, one by one.
//
// Three layers, never mixed:
// - The climate (climate.h) is the long-term pattern. The player shapes it.
// - A `Regime` is what that climate offers to storms through one year: warm water, moisture, the winds
//   that steer them, the winds aloft that tear them, the temperature contrasts that feed fronts.
// - The storms themselves: each has a birth, a track, a strength at every hour, and an end.
//
// A season's storms are a pure function of (regime, seed, season). Nothing about them is stepped or
// saved, so the camera, the graphics, the speed of time and a save and load cannot change them, and a
// season can be asked for in any order. What they DID to people is history, and that is saved (sim/).
//
// The rain is one budget (docs/weather.md). A season's rain at a place is its climate's normal swung by the
// year's anomaly (weather.h). Ordinary systems (fronts, thunderstorms, monsoon rains) are how that rain
// arrives: there are more of them where the season is wet, and they add none. Only a tropical cyclone
// moves the total, and by its departure from the storm rain the place gets on average
// (`Normals::storm_rain_mm`), so the climate's normal stays the mean.
//
// Clock: `years` here are the planet's own years. In Part 2 that is the era clock; in Part 1 the planet's
// age in its own years. `phase0` is the orbit's phase (0 to 1 from perihelion) at clock 0.
namespace storms {

enum class Kind : int32_t {
    Cyclone = 0,  // a warm-core storm over warm sea: an eye, a wall of cloud round it and spiral bands
    Front = 1,    // a low of the middle latitudes, with its cold and its warm front
    Thunder = 2,  // an organized cluster of thunderstorms
    Monsoon = 3,  // a broad, slow rain low drawn over warm land
    Dust = 4,     // a wall of dust over dry ground
};
constexpr int kKinds = 5;
// Beside the planet's own, the picture holds the weather a player called for (Snapshot::events): rain drawn
// together over a place, and a sky held clear. No regime makes them; the view adds them to the storms it draws.
constexpr int kCalled = 5, kCleared = 6;
const char *kind_name(Kind k);  // "cyclone", "front", "thunder", "monsoon", "dust"

constexpr double kStepHours = 6.0;     // a track's step, in Earth hours
constexpr double kGaleMs = 17.0;       // a tropical cyclone has a name and does harm from here up
constexpr double kSevereMs = 33.0;     // and from here it is a great storm

// One storm at one moment of its track.
struct Node {
    Vec3 at{0.0, 0.0, 1.0};
    float strength = 0.0f;    // how far its cloud and rain have gathered, 0 to 1
    float radius_km = 0.0f;   // to the edge of its cloud
    float wind_ms = 0.0f;     // the strongest wind at the surface
    float rain_mm_h = 0.0f;   // the heaviest rain
    float top = 0.0f;         // how high its cloud stands, 0 to 1 (1: the top of the weather)
    float lightning = 0.0f;   // strokes, 0 to 1 of the most a storm can have
    float land = 0.0f;        // the share of land under its middle
};

struct Storm {
    uint64_t id = 0;          // the same storm everywhere and always: storm_id() below
    Kind kind = Kind::Cyclone;
    int32_t spin = 1;         // seen from above: 1 anticlockwise, -1 clockwise, 0 it does not turn
    double start_years = 0.0, end_years = 0.0;
    float shape = 0.0f;       // 0 to 1: what makes this one look unlike the next
    float peak_ms = 0.0f;
    int32_t landfall = -1;    // the first node of its middle over land after the sea (-1: never)
    std::vector<Node> track;  // every kStepHours from its start
};

// A storm as it is at one instant, between two nodes.
struct Now {
    uint64_t id = 0;
    Kind kind = Kind::Cyclone;
    int32_t spin = 1;
    Vec3 at{0.0, 0.0, 1.0};
    Vec3 heading{1.0, 0.0, 0.0};  // the way it moves (a tangent at `at`)
    float speed_ms = 0.0f;
    float shape = 0.0f;
    float age = 0.0f;         // 0 at its birth, 1 at its end
    float turned = 0.0f;      // how far its bands have come round since its birth (radians, always positive)
    float strength = 0.0f, radius_km = 0.0f, wind_ms = 0.0f, rain_mm_h = 0.0f, top = 0.0f, lightning = 0.0f, land = 0.0f;
};

// A tropical cyclone lives at most this long, Earth days, and so does any other system (the lookback of now()).
constexpr double kCycloneDays = 14.0;

// The great storms of a season: every tropical cyclone, and the fronts strong enough to do harm. These, and
// only these, change what happens to people and to the season's rain. `index`: years * 4, rounded down.
struct Season {
    int64_t index = 0;
    std::vector<Storm> storms;
};
// A season or a batch lent by the regime's cache. The cache may let go of it at any moment, on any thread, so it
// must be held by name while it is read: `for (s : regime.season(k)->storms)` reads freed memory, and does not compile.
class SeasonRef {
public:
    SeasonRef(std::shared_ptr<const Season> held) : held_(std::move(held)) {}
    const Season *operator->() const & { return held_.get(); }
    const Season &operator*() const & { return *held_; }
    const Season *operator->() const && = delete;
    const Season &operator*() const && = delete;
    const std::shared_ptr<const Season> &shared() const & { return held_; }
    const std::shared_ptr<const Season> &shared() const && = delete;

private:
    std::shared_ptr<const Season> held_;
};
// The ordinary weather born in a stretch of kBatchDays: fronts, thunderstorms, monsoon lows, dust. It is how the
// season's own rain arrives and changes nothing by itself, so only who looks at the sky asks for it.
constexpr double kBatchDays = 5.0;
constexpr uint64_t kOrdinaryBit = 1ull << 62;
inline uint64_t storm_id(int64_t season, int n) { return static_cast<uint64_t>(season) * 1024 + static_cast<uint64_t>(n); }
inline uint64_t ordinary_id(int64_t batch, int n) { return kOrdinaryBit | (static_cast<uint64_t>(batch) * 512 + static_cast<uint64_t>(n)); }
inline bool ordinary(uint64_t id) { return (id & kOrdinaryBit) != 0; }

// The air at one place, from every storm over it. What it reads close to is what is drawn from orbit:
// both come from the one picture of a storm's inside, storm_shape.gdshaderinc.
struct Local {
    float cloud = 0.0f;       // 0 to 1, over the land's ordinary sky
    float clear = 0.0f;       // 0 to 1, how far a storm keeps the ordinary sky's cloud away (an eye, a dry slot)
    float rain_mm_h = 0.0f;
    float wind_east = 0.0f, wind_north = 0.0f;  // m/s, the storms' own (without the prevailing wind)
    float top = 0.0f;
    float lightning = 0.0f;
    float dust = 0.0f;
    uint64_t id = 0;          // the storm that does most here (0: none)
    int32_t kind = -1;
    float inside = 0.0f;      // how deep in it, 0 at its edge to 1 at its middle
};

// The regime's grid, and the grid of everything derived from it: 2 degrees a cell, row 0 at the south
// pole, column 0 at longitude -180.
constexpr int kLon = 180, kLat = 90, kMonths = 12, kSeasons = 4;
constexpr int kCells = kLon * kLat;
// The four cells round a direction, and their weights.
struct Spot {
    int32_t cell[4];
    float weight[4];
    float of(const std::vector<float> &f, size_t base = 0) const {
        return f[base + cell[0]] * weight[0] + f[base + cell[1]] * weight[1] + f[base + cell[2]] * weight[2] +
               f[base + cell[3]] * weight[3];
    }
};
Spot spot(const Vec3 &dir);
Vec3 cell_dir(int cell);

// What the storms of many years add up to: the climate's normals of weather, not a forecast of any one
// storm. Each field is kSeasons x kCells. Season 0 runs from clock phase 0 to 1/4.
struct Normals {
    int years = 0;                        // how many were counted
    std::vector<float> storm_rain_mm;     // what tropical cyclones bring a place in this season, on average
    std::vector<float> storm_rain_var;    // and its variance (mm squared)
    std::vector<float> births;            // tropical cyclones born, a year per million km2 at this season's rate
    std::vector<float> passes;            // chance a year that a tropical cyclone's gales reach the place in this season
    std::vector<float> severe;            // and of kSevereMs winds
    std::vector<float> fronts;            // days in the season under a front's cloud
    std::vector<float> thunder;           // days with organized thunderstorms
    std::array<double, kKinds> a_year{};  // storms of each kind a year, planetwide
};

// What the year offers to storms. Immutable once made; safe to read from any thread.
class Regime {
public:
    // `year`: a climate that holds its recorded year (Climate::frozen).
    static std::shared_ptr<const Regime> make(const Climate &year, const Orbit &orbit, const PlanetParams &params,
                                              uint64_t seed, double phase0);

    uint64_t seed() const { return seed_; }
    double radius_km() const { return radius_km_; }
    double phase0() const { return phase0_; }
    double year_days() const { return year_days_; }  // Earth days
    double day_hours() const { return day_hours_; }  // the sidereal day (Earth hours)
    bool locked() const { return locked_; }
    // The Coriolis parameter at a place (1/s): twice the spin times the sine of the latitude.
    double coriolis(const Vec3 &dir) const;
    uint64_t key() const { return key_; }            // the same for the same climate year, seed and phase

    // Each kMonths x kCells; month 0 begins at the orbit's phase 0 (not the clock's).
    std::vector<float> sea_c;       // the sea's temperature
    std::vector<float> air_c;       // the surface's, land and sea as they lie
    std::vector<float> humid;       // moisture carried in the air (mm)
    std::vector<float> wind_east, wind_north;  // the surface wind (m/s)
    std::vector<float> rising;      // 1 rising air, -1 sinking
    std::vector<float> rain_mm_day;
    std::vector<float> ice;         // the sea's ice, 0 to 1
    std::vector<float> contrast;    // the large-scale air's temperature contrast, K per 1,000 km (what fronts feed on)
    std::vector<float> shear_ms;    // how much the wind changes with height (what tears a cyclone)
    std::vector<float> jet_east;    // the wind aloft that this contrast drives, eastward (m/s)
    std::vector<float> warmth;      // 0 to 1: how good a place it is for a tropical cyclone to form
    // Each kCells.
    std::vector<float> land;        // share of land
    std::vector<float> height_m;
    // The thermal equator (radians) the tropical storms form beside: the rising belt, lagged as the seas lag,
    // or the summer's warmest sea where a steep tilt carries that far from the equator.
    std::array<double, kMonths> thermal_equator{};
    double cyclone_sea_c() const { return cyclone_sea_c_; }  // the sea must be warmer than this to make a cyclone

    // Two months blended: a field at a place and a clock time.
    float at(const std::vector<float> &field, const Spot &s, double years) const;

    // The season's great storms. Pure; kept while recently used.
    SeasonRef season(int64_t index) const;
    // The ordinary weather born in batch `index` (clock days / kBatchDays, rounded down).
    SeasonRef batch(int64_t index) const;
    // Every storm of both sorts alive at a clock time (they may outlive the season they were born in).
    void now(double years, std::vector<Now> &out) const;
    // The storm of an id, or null (its season or batch is worked out again if need be).
    std::shared_ptr<const Storm> find(uint64_t id) const;
    // The rain (mm) this season's cyclones, and the last's still alive, bring each cell over the season.
    // kCells values; empty when there are none.
    std::shared_ptr<const std::vector<float>> storm_rain(int64_t index) const;
    // Worked out once, when first asked for (a fraction of a second; the ordinary caller warms it up).
    const Normals &normals() const;

private:
    // What a track reads at each step, side by side so one step touches little memory.
    struct Env {
        float sea_c, shear_ms, wind_east, wind_north, jet_east, humid;
    };
    // The sorts of birth a place can give.
    enum Birth { kCycloneBirth, kGreatFrontBirth, kFrontBirth, kThunderBirth, kMonsoonBirth, kDustBirth, kBirths };
    Env env(const Spot &s, double years) const;
    void lay_births();
    int draw_cell(int birth, int month, double u) const;
    Season make_season(int64_t index) const;
    // `kinds`: a bit for each Kind to make (the normals want only some).
    Season make_batch(int64_t index, unsigned kinds) const;
    Normals make_normals() const;
    // The year's rain anomalies, as the society reads them.
    std::shared_ptr<const WeatherYear> anomalies(int64_t year) const;
    // Adds what one cyclone brings each cell between two clock times (mm).
    void add_rain(const Storm &s, double from, double to, float *rain) const;
    // Runs a storm from its birth to its end. False when it never came to anything.
    bool grow(Storm &s, const Vec3 &birth, uint64_t key, bool great) const;

    uint64_t seed_ = 0, key_ = 0;
    double radius_km_ = 6371.0, phase0_ = 0.0, year_days_ = 365.25, day_hours_ = 24.0;
    bool locked_ = false;
    double spin_rad_s_ = 7.292e-5;
    double cyclone_sea_c_ = 25.5;
    std::vector<Env> env_;                // kMonths x kCells
    std::vector<float> land_east_, land_north_;  // the way to more land, kCells
    std::vector<float> births_;           // kBirths x kMonths x kCells, each month's weights laid end to end
    std::array<std::array<double, kMonths>, kBirths> births_a_day_{};

    mutable std::mutex mu_;
    mutable std::unordered_map<int64_t, std::shared_ptr<const Season>> seasons_, batches_;
    mutable std::unordered_map<int64_t, std::shared_ptr<const std::vector<float>>> rains_;
    mutable std::mutex years_mu_;
    mutable std::unordered_map<int64_t, std::shared_ptr<const WeatherYear>> years_;
    mutable std::once_flag normals_once_;
    mutable Normals normals_;
};

// The storm at a clock time; false before its birth or after its end.
bool at(const Storm &s, double years, double year_days, double radius_km, Now &out);
Local local(const std::vector<Now> &storms, const Vec3 &dir, double radius_km);

// The clock the sky is drawn by. Up to kWatchDays of storm time a second it is the world's own clock. Faster
// than that a storm would be over in a blink, so the sky shows a sample: real storms of the season now
// passing, played slowly, and changed for the present season's by a slow cross-fade. When time slows or
// stops it goes back to the world's own clock the same way. Pure of the simulation: it only reads.
class ViewClock {
public:
    static constexpr double kWatchDays = 1.5;   // last live rate, Earth days a second
    // At 300 km a fast front can cross the whole view in a few frames at the live limit.
    static constexpr double kSampleDays = 0.02;  // illustrative storms only
    static constexpr double kFadeS = 2.5;
    static constexpr double kSampleS = 14.0;    // how long one sample plays before the next
    // `world_years`: the world's clock; `rate`: its years a real second (0: paused).
    void advance(double delta_s, double world_years, double rate, double year_days);
    void jump(double world_years);              // no fade: another world, or a picture
    double years() const { return years_; }     // what is shown
    double leaving() const { return leaving_; } // what it is fading from
    double shown() const { return fade_; }      // how far the fade has come, 1 when it is over
    bool live() const { return live_; }         // the world's own clock, not a sample
    // Starts a cross-fade to the present season's storms now (another climate has come). False while one runs.
    bool resample(double world_years);
    // The storms to draw: those of both clocks while they change over, each at its share. `before`: the
    // regime being left, when that is what changed.
    void storms(const Regime &regime, const Regime *before, std::vector<Now> &out) const;

private:
    double years_ = 0.0, leaving_ = 0.0, fade_ = 1.0, sample_s_ = 0.0;
    bool live_ = true, set_ = false;
};

}  // namespace storms
}  // namespace societas
