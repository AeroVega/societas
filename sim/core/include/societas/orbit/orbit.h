#pragma once
#include "societas/planet/planet.h"
#include "societas/util/vec3.h"

namespace societas {

// Where the star is at a moment, seen from the planet (technical design 3.6,
// 3.8). All seasonal and day-night geometry comes from here.
struct SunState {
    double time_years = 0.0;
    double mean_anomaly = 0.0;   // radians
    double true_anomaly = 0.0;   // radians, 0 at perihelion
    double distance_au = 1.0;
    double flux_wm2 = 0.0;       // sunlight at the planet's current distance
    // Unit vector from the planet's center toward the star in the planet's
    // body frame (z = north pole, x = longitude 0). The core's frame.
    Vec3 sun_dir_body;
    double declination = 0.0;          // radians, latitude of the subsolar point
    double subsolar_longitude = 0.0;   // radians
    double solar_longitude = 0.0;      // radians, 0 = northern spring equinox
};

// Solves Kepler's equation E - e sin E = M for the eccentric anomaly.
double solve_kepler(double mean_anomaly, double eccentricity);

class Orbit {
public:
    explicit Orbit(const PlanetParams &params);

    double semi_major_axis_au() const { return a_; }
    double eccentricity() const { return e_; }
    double tilt_rad() const { return tilt_; }
    double year_years() const { return year_; }
    double year_days() const { return year_ * constants::kDaysPerYear; }
    bool tidally_locked() const { return locked_; }
    // Sidereal rotation period in Earth years (equals the year when locked).
    double sidereal_day_years() const { return sidereal_; }
    // Mean solar day in Earth years; infinity when tidally locked.
    double solar_day_years() const;

    // Sunlight at 1 AU-equivalent: star luminosity times the solar constant.
    double flux_at(double distance_au) const;
    // Sunlight averaged over a whole orbit: S / (a^2 sqrt(1 - e^2)).
    double orbit_mean_flux() const;
    double perihelion_au() const { return a_ * (1.0 - e_); }
    double aphelion_au() const { return a_ * (1.0 + e_); }

    SunState at(double time_years) const;
    // The same at base + offset, with the offset's share of the year and the
    // day kept exactly: Part 2's clock counts from the emergence (sprint 12),
    // where the planet's age alone resolves only about 30 seconds.
    SunState at(double base_years, double offset_years) const;

private:
    double luminosity_;
    double a_, e_, tilt_;
    double year_, sidereal_;
    bool locked_;
    int spin_sign_;
};

// Instantaneous sunlight on a horizontal surface (W/m^2).
inline double instant_insolation(double flux, const Vec3 &cell_dir, const Vec3 &sun_dir) {
    const double c = dot(cell_dir, sun_dir);
    return c > 0.0 ? flux * c : 0.0;
}

// Sunlight averaged over one rotation at a latitude, for a given declination.
double daily_mean_insolation(double flux, double latitude, double declination);

}  // namespace societas
