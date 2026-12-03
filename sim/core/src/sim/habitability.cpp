#include "societas/sim/habitability.h"

#include <cmath>

#include "societas/sim/simulation.h"

namespace societas {

Habitability assess_habitability(const Simulation &sim) {
    Habitability h;
    const Climate &c = sim.climate();
    h.mean_temperature_c = sim.mean_temperature_c();
    h.liquid_ocean_share = c.liquid_ocean_share();
    h.locked = sim.params().tidally_locked;
    if (h.locked) {
        // The star's mean direction over a year (it rocks with eccentricity
        // and tilt), and the ocean in the band around the terminator.
        const Orbit o = sim.orbit();
        Vec3 sum{0.0, 0.0, 0.0};
        const int k = 24;
        for (int i = 0; i < k; ++i) sum = sum + o.at((i + 0.5) / k * o.year_years()).sun_dir_body;
        const Vec3 star = length(sum) > 1e-9 ? normalize(sum) : Vec3{1.0, 0.0, 0.0};
        const HexGrid &g = c.coarse();
        double sea = 0.0, liquid = 0.0;
        for (int i = 0; i < g.cell_count(); ++i) {
            if (std::fabs(dot(g.center(i), star)) >= 0.5) continue;
            const double a = g.area(i) * (1.0 - c.land_share()[i]);
            sea += a;
            if (c.annual_ocean_temperature()[i] > -1.8f) liquid += a;
        }
        h.twilight_liquid_share = sea > 0.0 ? liquid / sea : 0.0;
        h.habitable = h.twilight_liquid_share > kHabitableLiquidShare;
    } else {
        h.habitable = h.liquid_ocean_share > kHabitableLiquidShare && h.mean_temperature_c > kHabitableMinC &&
                      h.mean_temperature_c < kHabitableMaxC;
    }
    return h;
}

}  // namespace societas
