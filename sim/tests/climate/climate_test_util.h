#pragma once
#include <cmath>
#include <memory>
#include <vector>

#include "societas/climate/climate.h"
#include "societas/terrain/terrain.h"

namespace societas::test {

// A small climate world for tests: fine level 5 (about 220 km cells on Earth),
// climate level 4.
struct ClimateWorld {
    std::shared_ptr<const HexGrid> fine;
    std::unique_ptr<Climate> climate;
    std::vector<float> elevation;
    PlanetParams params;
    AtmosphereState atmosphere;

    ClimateWorld(int fine_level = 5, int climate_level = 4, ClimateTuning tuning = {}) {
        fine = HexGrid::get(fine_level);
        climate = std::make_unique<Climate>(fine, climate_level, tuning);
        elevation.assign(fine->cell_count(), -3000.0f);
        atmosphere = starting_atmosphere(params.radius_km);
    }

    ClimateDrivers drivers(const Orbit &o) const {
        ClimateDrivers d;
        d.orbit = &o;
        d.greenhouse = compute_greenhouse(atmosphere);
        d.rotation_hours = o.sidereal_day_years() * constants::kHoursPerYear;
        return d;
    }

    // Terrain update plus spin-up, ending at time t.
    void settle(double t = 0.0, double years = 4.0) {
        const Orbit o(params);
        climate->update_terrain(elevation, params, o);
        climate->spin_up(t, years, drivers(o));
    }

    // Runs from t to t + years in steps of dt.
    double run(double t, double years, double dt = 1.0 / 48.0) {
        const Orbit o(params);
        const int steps = static_cast<int>(std::lround(years / dt));
        for (int i = 0; i < steps; ++i) {
            climate->step(t, dt, drivers(o));
            t += dt;
        }
        return t;
    }

    // Area-weighted mean of a fine field over cells matching a predicate.
    template <typename F, typename P>
    double mean(const std::vector<float> &field, F &&weight_ok, P &&) const {
        double s = 0, w = 0;
        for (int c = 0; c < fine->cell_count(); ++c)
            if (weight_ok(c)) { s += field[c] * fine->area(c); w += fine->area(c); }
        return w > 0 ? s / w : 0.0;
    }
    template <typename F>
    double mean(const std::vector<float> &field, F &&ok) const {
        double s = 0, w = 0;
        for (int c = 0; c < fine->cell_count(); ++c)
            if (ok(c)) { s += field[c] * fine->area(c); w += fine->area(c); }
        return w > 0 ? s / w : 0.0;
    }
    double lat_deg(int c) const { return fine->latitude(c) * kRadToDeg; }
    double lon_deg(int c) const { return fine->longitude(c) * kRadToDeg; }

    FineClimate downscaled() const {
        FineClimate out;
        climate->downscale(elevation, params.ocean_level_m, out, 1);
        return out;
    }
};

}  // namespace societas::test
