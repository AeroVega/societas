#pragma once
#include <cstdint>
#include <vector>

#include "societas/util/vec3.h"

namespace societas {

// Weather that varies (sprint 6). The climate layer gives each place its
// normal year; real years swing around it: dry years, wet years, cold
// summers. Here each year gets a smooth seeded anomaly field, so droughts and
// wet spells cover regions hundreds of kilometres across, with some memory
// from one year to the next, and every place turns the field into its own
// rain and warmth by its own climate's spread.
//
// Facts first:
// - Year-to-year rain varies more where it is drier. The coefficient of
//   variation of annual rain is about 0.4 at 200 mm, 0.25 at 600 mm and 0.15
//   at 1,500 mm (and about 0.1 in the wettest climates). In semi-arid lands a
//   year below 75% of normal comes about one year in five.
// - Annual rain is skewed: a few very wet years, many slightly dry ones
//   (close to lognormal).
// - Droughts span regions of 500 to 2,000 km and often last two or three
//   years: dry years cluster.
// - A summer's mean temperature varies by about 0.4 C a year near the
//   equator, 0.8 C in mid-latitudes and 1.2 C toward the poles. Once or
//   twice a century a great eruption cools the summers of half a hemisphere
//   by 1 to 3 C for a year or two ("volcanic winters", such as 536 and 1816).
// The game keeps these shapes; its times are the society's (decision log).
namespace weather {
constexpr int kGridLevel = 3;             // the anomaly field: 642 points about 900 km apart on Earth
constexpr double kPersistence = 0.35;     // a year keeps this much of the year before's anomaly
constexpr int kMemoryYears = 4;           // years of memory summed (the rest is negligible)
constexpr double kSeasonSpread = 0.6;     // a season varies around its year by this share of the year's spread
constexpr double kColdYearChance = 1.0 / 60.0;
constexpr double kColdYearMinC = 1.5, kColdYearMaxC = 3.0;
constexpr double kCvMin = 0.08, kCvMax = 0.5;
}  // namespace weather

// The year-to-year spread of a place's rain (coefficient of variation) from
// its normal annual rain: 5.3 x rain^-0.49, about 0.4 at 200 mm, 0.24 at
// 600 mm and 0.15 at 1,500 mm.
double rain_variability(double normal_mm);
// The spread of a summer's warmth (C, one standard deviation) at a latitude.
double warmth_spread_c(double latitude_rad);
// A rain factor from a unit anomaly: lognormal, mean 1, with the given spread.
double rain_factor(double z, double cv);

// One year's weather: unit-variance anomalies on the weather grid for rain
// and warmth, and the chill of a cold year (0 in most years).
struct WeatherYear {
    int32_t year = -2147483647;
    std::vector<float> rain_z, warm_z;
    double cold_c = 0.0;
    // Restless Ground: a great eruption's cold summer, by hemisphere (Part 2's
    // world sets these from its volcanoes, sim/upheaval.h), and the volcano.
    double cold_north_c = 0.0, cold_south_c = 0.0;
    int32_t cold_volcano = -1;
    double cold_years = 0.0;
    bool valid() const { return !rain_z.empty(); }
};
WeatherYear weather_year(uint64_t seed, int32_t year);

// Where a place sits in the weather grid: three grid points and weights,
// scaled so the anomaly at a point has unit variance.
struct WeatherPoint {
    int32_t cells[3] = {0, 0, 0};
    float weights[3] = {1.0f, 0.0f, 0.0f};
};
WeatherPoint weather_point(const Vec3 &dir);
double anomaly_at(const std::vector<float> &z, const WeatherPoint &p);

// A season's own swing at a place (unit variance), seeded by the place and the season.
double season_z(uint64_t seed, int32_t cell, int64_t season_index);

}  // namespace societas
