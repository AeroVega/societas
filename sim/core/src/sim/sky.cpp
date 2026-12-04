#include "societas/sim/sky.h"

#include <algorithm>
#include <cmath>

namespace societas {

SkyReading read_sky(double total_bar, double gravity, double mean_c, double mean_ash, double mean_haze,
                    double ice_share) {
    using namespace sky_optics;
    SkyReading s;
    const double g = gravity > 0.1 ? gravity : kEarthGravity;
    s.air_column = std::clamp((total_bar / kEarthPressureBar) * (kEarthGravity / g), 0.0, 100.0);
    const double t = std::isfinite(mean_c) ? std::clamp(mean_c, -80.0, 120.0) : 15.0;
    s.vapour_column = std::clamp(std::exp(0.064 * (t - 15.0)), 0.0, 60.0);
    s.mean_ash = std::max(0.0, mean_ash);
    s.mean_haze = std::max(0.0, mean_haze);
    s.ice_share = std::clamp(ice_share, 0.0, 1.0);
    // Humid haze swells with the vapour, more slowly than the vapour itself.
    const double humid = std::min(6.0, std::sqrt(s.vapour_column));
    const double airmass = 1.0 / std::sin(50.0 * 3.14159265358979323846 / 180.0);
    for (int k = 0; k < 3; ++k) {
        s.tau_air[k] = kRayleighEarth[k] * s.air_column + kBackgroundEarth[k] * humid;
        const double tau = s.tau_air[k] + s.mean_haze * kHazeSpectrum[k] + s.mean_ash;
        const double earth = kRayleighEarth[k] + kBackgroundEarth[k];
        s.light[k] = std::exp(-(tau - earth) * airmass);
    }
    return s;
}

}  // namespace societas
