#pragma once

namespace societas {

class Simulation;

// Whether a planet holds liquid water: the test every preset combination
// must pass (sprint 2). A tidally locked planet counts if its twilight band
// holds liquid water, even when its day side boils and its night side freezes.
struct Habitability {
    double mean_temperature_c = 0.0;     // global annual mean
    double liquid_ocean_share = 0.0;     // share of the ocean surface liquid year-round
    double twilight_liquid_share = -1.0; // locked planets: the same, in the band 60 to 120 degrees from the star
    bool locked = false;
    bool habitable = false;
};

// Most of the ocean (or, when locked, of the twilight ocean) is liquid, and
// an unlocked planet's mean temperature is between 0 and 30 C.
constexpr double kHabitableLiquidShare = 0.5;
constexpr double kHabitableMinC = 0.0;
constexpr double kHabitableMaxC = 30.0;

Habitability assess_habitability(const Simulation &sim);

}  // namespace societas
