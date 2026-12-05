#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/sim/eon.h"
#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

// Part 2's first slice (sprint 5): the species lives in its homeland and the
// player may only watch, or pay mana for rain over one region. The society
// answers the weather, not the player: in a year with enough rain on the dry
// plain, the people gather a harvest of wild grain, and the first one is the
// society's first piece of history, which earns mana once.
//
// Facts first: wild cereals (the wild wheats and barley of the Fertile
// Crescent) grow where 300 to 600 mm of rain falls in the growing season,
// and their yield follows that season's rain; in dry years the stands are
// thin. Rainfall in semi-arid lands swings by a quarter or more from year to
// year, with a wet year every decade or so. The tuning below is for a
// readable prototype, not for balance (decision log).
namespace society {
constexpr double kStartMana = 10.0;          // enough for one rain
constexpr double kRainCost = 10.0;
constexpr double kFirstHarvestMana = 20.0;   // awarded once
constexpr double kRainRadiusKm = 250.0;
constexpr double kRainYears = 1.0;           // one growing year
constexpr double kRainPeakMm = 500.0;        // extra rain over the year at the centre
constexpr double kWetLingerYears = 0.5;      // wet ground and a green flush fade over this long after
constexpr double kRampYears = 0.04;          // the clouds gather over about two weeks
constexpr double kWetYearChance = 1.0 / 12.0;
constexpr int kLastSpeedIndex = 5;           // 10 years per second: powers scale with time
constexpr size_t kMaxChronicle = 64;
constexpr size_t kMaxHarvests = 16;
}  // namespace society

// A rain the player paid for.
struct RainEvent {
    Vec3 center{0.0, 0.0, 1.0};
    double start_years = 0.0;
    double end_years = 0.0;
};

// Extra rain (mm, over the whole rain) at `at` from a rain centred on
// `center`: kRainPeakMm at the centre, falling smoothly to nothing at
// kRainRadiusKm.
double rain_total_mm(const Vec3 &center, const Vec3 &at, double planet_radius_km);
// How strongly a rain shows now, 0 to 1: its clouds and falling rain (while
// it lasts) and its wet ground (fading after it ends).
double rain_clouds_shown(const RainEvent &rain, double now_years);
double rain_wet_shown(const RainEvent &rain, double now_years);
// The share of a rain that fell between two times (0 to 1).
double rain_share_between(const RainEvent &rain, double from_years, double to_years);

// The weather's swing on the plain, a seeded factor for each year since the
// species appeared: 0.80 to 1.15 in most years, 1.45 to 1.70 in a wet year.
double weather_factor(uint64_t seed, int32_t year_index);

struct Harvest {
    double years = 0.0;      // when it was gathered
    int32_t year_index = 0;  // years since the species appeared
    double natural_mm = 0.0; // the year's own rain on the plain
    double player_mm = 0.0;  // rain the player paid for
    double need_mm = 0.0;
    bool bountiful() const { return natural_mm + player_mm >= need_mm; }
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// The year's harvest on the plain, from the weather and the player's rains.
Harvest evaluate_harvest(const Species &species, const std::vector<RainEvent> &rains, uint64_t seed,
                         int32_t year_index, double year_start, double year_end, double planet_radius_km);

enum class ChronicleKind : int32_t { Arrival = 0, Named = 1, Rain = 2, Harvest = 3, Mana = 4 };
constexpr int32_t kLastChronicleKind = 4;

// A line of the society's history.
struct ChronicleEntry {
    double years = 0.0;
    ChronicleKind kind = ChronicleKind::Arrival;
    std::string title;
    std::string text;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// Part 2's state (saved).
struct Society {
    double mana = 0.0;
    int32_t year_index = 0;         // harvests gathered so far (one a year)
    double next_harvest_years = 0.0;
    double first_harvest_years = -1.0;
    int32_t bountiful = 0;
    std::vector<RainEvent> rains;   // running, and ended ones still wet
    std::vector<Harvest> harvests;  // the last few
    std::vector<ChronicleEntry> chronicle;
    void add(const ChronicleEntry &entry);
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

}  // namespace societas
