#pragma once
#include <array>

namespace societas {

// The sky's optics (sprint 4, "a sky that sets the mood"): what the air does
// to sunlight, from the simulation's state, for the view to colour the rim,
// the light on the surface and the sun. Derived; never saved.
//
// Facts first:
// - **Clear air** scatters blue light most (Rayleigh, about the inverse
//   fourth power of the wavelength). Straight up through Earth's air the
//   optical depth is about 0.05 in red light, 0.10 in green and 0.22 in
//   blue, and it grows with the mass of air overhead: pressure over gravity.
//   More air, or a lower sun, leaves the light redder and the sky paler.
// - **Water vapour** grows about 6 to 7% per kelvin at constant relative
//   humidity (Clausius-Clapeyron), and humid air carries swollen haze
//   particles: Earth's background haze has an optical depth of about 0.1.
// - **Sulfate haze** scatters nearly evenly across colours (a little more in
//   blue), whitening the sky and dimming the sun; **ash** absorbs as well as
//   scatters, so it darkens and browns.
// - **A bright surface** makes a brighter, whiter sky: light bounces between
//   snow or ice and the air.
struct SkyReading {
    double air_column = 1.0;     // mass of air overhead, relative to Earth's (pressure over gravity)
    double vapour_column = 1.0;  // water vapour overhead, relative to Earth's
    double mean_ash = 0.0;       // global mean optical depths of ash and haze
    double mean_haze = 0.0;
    double ice_share = 0.0;      // share of the surface under ice and snow
    // Straight-up optical depth of the clear air (Rayleigh plus the humid
    // background haze), red, green and blue. Local ash and haze add to it.
    std::array<double, 3> tau_air{};
    // Sunlight reaching the ground under a sun 50 degrees high through the
    // global mean air, ash and haze, relative to Earth's today (red, green, blue).
    std::array<double, 3> light{};
};

namespace sky_optics {
constexpr std::array<double, 3> kRayleighEarth = {0.051, 0.099, 0.224};
constexpr std::array<double, 3> kBackgroundEarth = {0.080, 0.100, 0.130};
constexpr std::array<double, 3> kHazeSpectrum = {0.86, 1.0, 1.17};
constexpr double kEarthPressureBar = 1.01325;
constexpr double kEarthGravity = 9.80665;
}  // namespace sky_optics

SkyReading read_sky(double total_bar, double gravity, double mean_c, double mean_ash, double mean_haze,
                    double ice_share);

}  // namespace societas
