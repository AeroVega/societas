#include "societas/orbit/orbit.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace societas {

using namespace constants;

namespace {
// Fraction of a period elapsed at time t, in [0, 1).
double wrap_fraction(double t, double period) {
    double r = std::fmod(t, period);
    if (r < 0.0) r += period;
    const double f = r / period;
    return f < 1.0 ? f : 0.0;
}
}  // namespace

double solve_kepler(double mean_anomaly, double eccentricity) {
    const double M = std::remainder(mean_anomaly, kTwoPi);
    // Danby's starting value converges for every eccentricity below 1.
    double E = M + 0.85 * eccentricity * (std::sin(M) >= 0.0 ? 1.0 : -1.0);
    for (int i = 0; i < 50; ++i) {
        const double f = E - eccentricity * std::sin(E) - M;
        const double fp = 1.0 - eccentricity * std::cos(E);
        const double dE = f / fp;
        E -= dE;
        if (std::fabs(dE) < 1e-14) break;
    }
    return E;
}

Orbit::Orbit(const PlanetParams &raw) {
    const PlanetParams p = raw.clamped();
    luminosity_ = star_luminosity(p.zone_distance_au);
    a_ = p.semi_major_axis_au();
    e_ = p.eccentricity;
    tilt_ = p.axial_tilt_deg * kDegToRad;
    year_ = year_length_years(a_);
    locked_ = p.tidally_locked;
    // A tidal lock (1:1) spins with the orbit. Above 90 degrees of tilt the
    // spin axis points below the orbital plane, so the same physical spin is
    // a negative rotation about it.
    spin_sign_ = (locked_ && std::cos(tilt_) < 0.0) ? -1 : 1;
    sidereal_ = locked_ ? year_ : p.day_length_hours / kHoursPerYear;
}

double Orbit::solar_day_years() const {
    if (locked_) return std::numeric_limits<double>::infinity();
    // Rotation about an axis tilted by the obliquity: the orbital motion
    // adds (retrograde) or removes (prograde) one turn per year.
    const double rate = 1.0 / sidereal_ - std::cos(tilt_) / year_;
    return 1.0 / std::fabs(rate);
}

double Orbit::flux_at(double distance_au) const {
    return kSolarConstant * luminosity_ / (distance_au * distance_au);
}

double Orbit::orbit_mean_flux() const {
    return kSolarConstant * luminosity_ / (a_ * a_ * std::sqrt(1.0 - e_ * e_));
}

SunState Orbit::at(double time_years) const { return at(time_years, 0.0); }

SunState Orbit::at(double base_years, double offset_years) const {
    SunState s;
    const double time_years = base_years + offset_years;
    s.time_years = time_years;
    auto phase = [&](double period) {
        const double f = wrap_fraction(base_years, period) + offset_years / period;
        return f - std::floor(f);
    };
    // Time 0 is perihelion, which coincides with the northern winter solstice.
    // fmod is exact, so the phase stays as precise as the clock itself even
    // billions of years in (geological speeds).
    s.mean_anomaly = kTwoPi * phase(year_);
    const double E = solve_kepler(s.mean_anomaly, e_);
    s.true_anomaly = 2.0 * std::atan2(std::sqrt(1.0 + e_) * std::sin(E / 2.0), std::sqrt(1.0 - e_) * std::cos(E / 2.0));
    s.distance_au = a_ * (1.0 - e_ * std::cos(E));
    s.flux_wm2 = flux_at(s.distance_au);

    // Inertial frame: orbit in the xy plane, orbit normal +z. The spin axis
    // leans toward +x, so at perihelion (planet on +x) the north pole points
    // away from the star.
    const Vec3 sun_inertial{-std::cos(s.true_anomaly), -std::sin(s.true_anomaly), 0.0};
    const Vec3 spin{std::sin(tilt_), 0.0, std::cos(tilt_)};
    const Vec3 x0{std::cos(tilt_), 0.0, -std::sin(tilt_)};
    const Vec3 y0{0.0, 1.0, 0.0};
    // Rotation angle; the offset puts the star over longitude 0 at time 0.
    const double theta0 = std::cos(tilt_) >= 0.0 ? kPi : 0.0;
    const double theta = theta0 + spin_sign_ * kTwoPi * phase(sidereal_);
    const Vec3 xb = x0 * std::cos(theta) + y0 * std::sin(theta);
    const Vec3 yb = x0 * -std::sin(theta) + y0 * std::cos(theta);
    s.sun_dir_body = normalize(Vec3{dot(sun_inertial, xb), dot(sun_inertial, yb), dot(sun_inertial, spin)});
    s.declination = std::asin(std::clamp(s.sun_dir_body.z, -1.0, 1.0));
    s.subsolar_longitude = std::atan2(s.sun_dir_body.y, s.sun_dir_body.x);
    double ls = s.true_anomaly - kPi / 2.0;
    ls = std::fmod(ls, kTwoPi);
    if (ls < 0.0) ls += kTwoPi;
    s.solar_longitude = ls;
    return s;
}

double daily_mean_insolation(double flux, double latitude, double declination) {
    const double sp = std::sin(latitude), cp = std::cos(latitude);
    const double sd = std::sin(declination), cd = std::cos(declination);
    const double a = sp * sd, b = cp * cd;
    double h0;  // half-day length (hour angle of sunset)
    if (b < 1e-12) {
        h0 = a > 0.0 ? kPi : 0.0;
    } else {
        const double x = -a / b;
        h0 = x >= 1.0 ? 0.0 : (x <= -1.0 ? kPi : std::acos(x));
    }
    return flux / kPi * (h0 * a + b * std::sin(h0));
}

}  // namespace societas
