#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

// The planet's fate (sprint 3): tipping points beyond the carbonate-silicate
// thermostat, the warning signs before them, and the water the planet gains
// and loses through acts and processes rather than a slider.
//
// Facts first, then distort (design notes). Two real runaways:
// - **Venus, a runaway greenhouse.** Water vapour traps heat, warmer seas put
//   more vapour in the air, and past a limit (about 280 W/m2 of absorbed
//   sunlight, the Simpson-Nakajima limit) the planet cannot radiate the heat
//   away: the oceans boil, and in the hot upper air sunlight splits the water
//   and its hydrogen leaks to space. The thermostat cannot help: it removes
//   carbon dioxide, not water vapour.
// - **Mars, a runaway freeze.** Ice reflects sunlight, so a colder planet
//   grows more ice; on a frozen planet carbon dioxide frosts out on the cold
//   poles, so the greenhouse that could thaw it cannot build, and the air thins.
//
// The rules (each a logged distortion in technical design's decision log):
// - Above about 26 C of global mean, water vapour adds a forcing that grows
//   exponentially with temperature. Where its slope outruns the climate's
//   restoring pull (near 37 C) the warming feeds itself: the point of no
//   return emerges from the model rather than being declared.
// - Above about 33 C the hot upper air leaks water to space.
// - Carbon dioxide can hold in the air only up to its frost pressure at a
//   cold trap COLD_TRAP_K below the mean (real polar nights on a snowball are
//   about 60 K below; the game uses more, so a frozen Earth-sized planet can
//   collapse as Mars did). On a deep freeze the thermostat stalls.

enum class FateStage : int32_t { Calm = 0, FirstSign = 1, Warning = 2, Alarm = 3, Lost = 4 };
enum class Runaway : int32_t { None = 0, Hot = 1, Cold = 2 };

namespace fate {
constexpr double kHotForcingStartC = 26.0;
constexpr double kColdTrapK = 110.0;
constexpr double kIceSheetThicknessM = 1800.0;  // water locked per unit area of ice sheet (Antarctica: about 1.9 km of ice)
// Warning thresholds on the global annual mean temperature (C) and the
// share of the ocean surface that stays liquid.
constexpr double kHotSignC = 28.0, kHotWarningC = 32.0, kHotAlarmC = 35.0, kHotLostC = 40.0;
constexpr double kColdSignC = 3.0, kColdWarningC = -6.0, kColdAlarmC = -15.0, kColdLostC = -30.0;
constexpr double kColdSignLiquid = 0.5, kColdWarningLiquid = 0.25, kColdAlarmLiquid = 0.08;

// Extra greenhouse forcing from water vapour on a hot planet (W/m2).
double runaway_forcing_wm2(double mean_c);
// Water lost to space (metres of global ocean layer per million years).
double water_escape_m_per_myr(double mean_c);
// The most carbon dioxide (bar) the air can hold before it frosts out.
double co2_frost_cap_bar(double mean_c);
}  // namespace fate

// The acts that change the world at planetary scale (design notes, sprint 3:
// "acts instead of sliders").
enum class ActKind : int32_t {
    None = 0,
    Comet = 1,        // an icy comet: water in, a crater, a short warm pulse
    VolcanicAge = 2,  // a volcanic age: carbon dioxide and water vapour for millions of years, a lava province
    MoonImpact = 3,   // a giant impact that makes a moon (once, in Part 1)
    Erode = 4, Drift = 5, Weathering = 6, Outgas = 7,
};
constexpr int32_t kLastActKind = 7;

// The moon-forming impact (design notes, sprint 3). Facts first: the Moon is
// 1.23% of Earth's mass, now 60 Earth radii away; the impact that made it
// was a Mars-sized body, about 0.1 Earth masses, arriving near escape speed
// at about 45 degrees. Its tide is about 2.2 times the Sun's, and it holds
// Earth's tilt steady (without one, Mars's tilt wanders from 0 to 60 degrees).
namespace moon {
constexpr double kEarthMoonMass = 0.0123;      // of the planet's mass
constexpr double kEarthMoonDistance = 60.0;    // planet radii
constexpr double kMinMass = 0.002, kMaxMass = 0.03;
constexpr double kMinDistance = 20.0, kMaxDistance = 90.0;
constexpr double kWanderDeg = 8.0;             // a moonless planet's tilt wanders this far (Mars: about 30)
constexpr double kSteadyMass = 0.006;          // a moon this heavy holds the tilt fully steady
constexpr double kBasinRadiusKm = 1200.0;
constexpr double kBasinDepthM = 2500.0;
// The real impact melted the crust into a magma ocean; the game leaves its
// heat out (a distortion), since it comes before life and would only make
// the barren planet briefly lost.
constexpr double kImpactHeatWm2 = 0.0;
}  // namespace moon

// The impact that would make a moon of this mass (planet masses) and
// distance (planet radii), and what it leaves behind.
struct MoonImpact {
    double impactor_mass = 0.0;   // planet masses
    double speed_kms = 0.0;
    double angle_deg = 0.0;       // from straight down
    double day_hours = 0.0;       // the spin it leaves (after the early tides have braked it)
    double tilt_deg = 0.0;
    double tide = 0.0;            // the moon's tide, relative to Earth's Moon
};
MoonImpact design_moon(double moon_mass, double distance_radii, double escape_velocity_kms);
// Relative tide of a moon (1 for Earth's Moon), and how steady it holds the tilt (0 to 1).
double moon_tide(double moon_mass, double distance_radii);
double moon_steadiness(double moon_mass);

namespace acts {
constexpr double kCometWaterM = 25.0;             // global layer of water per comet
constexpr double kCometHeatWm2 = 20.0;            // the impact's warm pulse
constexpr double kCometHeatYears = 20000.0;       // its e-folding time
constexpr double kCraterRadiusKm = 140.0;
constexpr double kCraterDepthM = 1500.0;
constexpr double kVolcanicAgeYears = 3.0e6;
constexpr double kVolcanicAgeOutgassing = 15.0;   // times Earth's volcanism while it lasts (the Siberian Traps: briefly far more)
constexpr double kVolcanicWaterMPerMyr = 5.0;     // water vapour outgassed, as a global layer
constexpr double kProvinceRadiusKm = 700.0;
constexpr double kProvinceHeightM = 900.0;
}  // namespace acts

// What an event puts into the air, and how long it shows (sprint 4: "the
// simulation you can see"; the ash and haze themselves are in
// atmosphere/aerosol.h). Facts first: a flood-basalt province erupts in
// pulses of years to centuries over about a million years; one pulse
// (Laki, 1783: about 122 Mt of sulfur dioxide in eight months) veils a
// hemisphere in haze for months, and a decade-long Deccan-scale pulse could
// cool the planet by about 4.5 K for decades. The game runs a volcanic age as
// one continuous eruption so it shows at every speed (a logged distortion),
// with the haze of a large pulse.
namespace sky {
constexpr double kEruptionAshDepth = 10.0;   // optical depth of the ash over an erupting province in calm air (about 2 in the trades)
constexpr double kEruptionAshRadiusKm = 260.0;
constexpr double kEruptionHazeDepth = 0.6;   // sulfate haze at its band's centre, per erupting province
constexpr double kStrikeAshDepth = 8.0;      // dust and steam thrown up by a comet strike
constexpr double kStrikeAshRadiusKm = 180.0;
constexpr double kStrikeHazeDepth = 0.2;
// The real fade once an event ends: the haze's lifetime, about a year.
constexpr double kRealFadeYears = 1.0;
// The illustrative pace (a logged distortion, like sprint 3's illustrative
// day): at geological speeds an event fades over at least this many seconds
// of real time, so a 3-million-year volcanic age, 3 s at the top speed,
// stays readable. Its carbon dioxide and warming follow the real age.
constexpr double kLingerSeconds = 8.0;
}  // namespace sky

// How strongly an event still shows (1 to 0), `since` years after it ended,
// at a time speed of `speed` years per real second: over the real fade, or
// over kLingerSeconds of real time, whichever is longer.
double event_shown(double since_years, double speed_years_per_s);
// True when the illustrative pace stretches an event at this speed.
bool event_slowed(double speed_years_per_s);

// A volcanic age: a large igneous province erupting where the player put it.
struct VolcanicAge {
    Vec3 center{0.0, 0.0, 1.0};  // unit vector, core frame
    double start_years = 0.0;
    double years_left = 0.0;     // 0 once it has ended
    double end_years = -1.0;     // when it ended (-1 while it runs)
    bool erupting() const { return years_left > 0.0; }
};

// Where and when an icy comet struck.
struct Strike {
    Vec3 center{0.0, 0.0, 1.0};
    double years = 0.0;
};

// Saved state.
struct FateState {
    double water_added_m = 0.0;     // comets and volcanic water since the start (global layer, m)
    double water_lost_m = 0.0;      // to space
    double ice_reference_m = -1.0;  // water locked in ice sheets at the start (-1 until measured)
    double sea_shift_m = 0.0;       // the change of ocean level these processes have made so far
    // Volcanic ages running, and ended ones still showing in the air. Ages
    // that overlap add up: each outgasses for its own 3 million years.
    std::vector<VolcanicAge> ages;
    // Recent comet strikes, still showing (at most kMaxStrikes).
    std::vector<Strike> strikes;
    static constexpr size_t kMaxStrikes = 8;
    int erupting_count() const;
    double volcanic_years_left() const;  // the longest-running age's
    double impact_heat_wm2 = 0.0;
    int32_t lost = 0;               // the Runaway that took the planet, once past the point of no return
    double lost_years = -1.0;
    int32_t comets = 0, volcanic_ages = 0;
    // The moon, once an impact has made one.
    double moon_mass = 0.0;         // planet masses; 0: no moon
    double moon_distance = 0.0;     // planet radii
    double moon_years = -1.0;       // when it formed
    double wander_origin_years = 0.0;  // the tilt's wander is measured from here (an older save: when it loaded)
    bool has_moon() const { return moon_mass > 0.0; }

    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// What the HUD reads (derived each tick; not saved).
struct FateReading {
    double hot = 0.0, cold = 0.0;  // danger dials, 0 to 1 (1: past the point of no return)
    FateStage stage = FateStage::Calm;
    Runaway side = Runaway::None;
    std::string sign;              // the most advanced warning sign, in words ("" when calm)
    double mean_c = 15.0, liquid_share = 1.0;
    double vapour_forcing_wm2 = 0.0;
    double escape_m_per_myr = 0.0;
    double co2_cap_bar = 0.0;
    bool co2_capped = false;       // carbon dioxide is frosting out
    double ice_locked_m = 0.0;     // water in ice sheets now (global layer, m)
};

// Reads the danger from the planet's state.
FateReading assess_fate(double mean_c, double liquid_share, double co2_bar, double ice_locked_m);
// Marks a reading as past the point of no return on one side.
void apply_lost(FateReading &f, Runaway side);

}  // namespace societas
