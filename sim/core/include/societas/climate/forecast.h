#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/climate/storms.h"
#include "societas/util/vec3.h"

// The climate and weather preview (game/scripts/ui/weather_preview.gd): what the planet's weather is
// normally like, how it changed after a change the player made, and the words for both. It reads a
// storms::Regime and its Normals and changes nothing.
namespace societas::forecast {

enum class View : int32_t {
    Winds = 0,
    Temperature = 1,
    Rain = 2,
    Sea = 3,
    Cyclones = 4,  // the chance a year that a tropical cyclone's gales reach a place
    Fronts = 5,    // days under a front's cloud
    Thunder = 6,   // days with organized thunderstorms
};
constexpr int kViews = 7;

// A quarter of the clock year (as storms::Normals counts them), or the whole year.
constexpr int kYear = storms::kSeasons;
constexpr int kPeriods = storms::kSeasons + 1;

// What a regime adds up to. Cell fields are kPeriods x storms::kCells, on the storms' 2-degree grid.
struct Summary {
    uint64_t key = 0, seed = 0;
    double radius_km = 6371.0, phase0 = 0.0, year_days = 365.25, day_hours = 24.0;
    bool locked = false;
    double cyclone_sea_c = 25.5;  // the sea must be warmer than this to make a cyclone on this planet
    std::vector<float> wind_east, wind_north;  // m/s
    std::vector<float> air_c, sea_c;
    std::vector<float> rain_mm;                // the total of the period
    std::vector<float> passes, severe;         // chance that gales, or 33 m/s winds, reach a place in the period
    std::vector<float> births;                 // tropical cyclones born a year per million km2 at the period's rate
    std::vector<float> fronts, thunder;        // days in the period
    std::vector<float> land, height_m;         // kCells
    bool has_passes = false, has_births = false, has_fronts = false, has_thunder = false;
    // Planet-wide, over the whole year.
    double cyclones_year = 0.0;
    double tropical_sea_c = 0.0;  // the sea between 30 S and 30 N
    double land_air_c = 0.0;
    double land_rain_mm = 0.0;
    double sea_share = 0.0;
};

// Calls regime.normals(), which takes a fraction of a second the first time: not for the main thread.
Summary summarize(const storms::Regime &regime);

// How far two summaries of one planet are apart, in units of "a difference worth telling": 1 or less is the
// climate standing still.
double change(const Summary &a, const Summary &b);

// Why no tropical cyclone forms here, in one sentence; empty when some do.
std::string why_no_cyclones(const Summary &s);

// The names of the four seasons of a clock year on this planet, and the period's name.
std::string period_name(const Summary &s, int period);

// Where the air at a place came from: back along the wind of the period.
struct Upwind {
    bool sea = false;      // it reaches open sea within the trace
    double km = 0.0;       // how far back the sea is
    std::string from;      // a compass word: where the air comes from
    double barrier_m = 0.0;  // the highest ground on the way, above the place's own
    Vec3 barrier_at{0.0, 0.0, 1.0};
};
Upwind upwind(const Summary &s, int period, int cell);

// Up to `most` plain sentences on what changed from `before` to `after`, the most telling first.
std::vector<std::string> notes(const Summary &before, const Summary &after, int most = 4);

// The values at a place in words. With `before`, the change from it.
std::string words_at(const Summary &s, View view, int period, const Vec3 &dir, const Summary *before);

// The picture of a view, storms::kLon x storms::kLat (row 0 at the south pole): two floats a cell, the
// value from 0 to 1 and a mark (0 none, -1 a place cyclones are born, 1 an exposed coast; for Rain 1 is a
// rain shadow). With `before`, the value is the change from it, 0.5 none.
struct Legend {
    float low = 0.0f, high = 1.0f;  // what 0 and 1 stand for
    bool root = false;              // the value is the square root of the share of the way from low to high
};
std::vector<float> picture(const Summary &s, View view, int period, const Summary *before, Legend &legend);

// Where storms like this one may go from here: the steering winds of the climate, never the storm's own
// future. `half_km` is how far to either side, and it grows with time.
struct Cone {
    std::vector<Vec3> mid;
    std::vector<float> half_km;
    std::vector<float> hours;
};
Cone cone(const storms::Regime &regime, const Vec3 &at, const Vec3 &heading, storms::Kind kind, double years);

// Short lines along the wind of a period, for drawing: each a row of places, and the speed there.
struct Stream {
    std::vector<Vec3> points;
    std::vector<float> speed;
};
std::vector<Stream> streams(const Summary &s, int period);

}  // namespace societas::forecast
