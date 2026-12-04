#include "societas/planet/planet.h"

#include <algorithm>
#include <cmath>

#include "societas/util/vec3.h"

namespace societas {

using namespace constants;

double min_orbit_ratio() { return 1.0 / std::sqrt(kZoneInnerSunlight); }
double max_orbit_ratio() { return 1.0 / std::sqrt(kZoneOuterSunlight); }

PlanetParams PlanetParams::clamped() const {
    PlanetParams p = *this;
    p.radius_km = std::clamp(radius_km, kMinRadiusKm, kMaxRadiusKm);
    p.zone_distance_au = std::clamp(zone_distance_au, kMinZoneDistanceAu, kMaxZoneDistanceAu);
    p.orbit_ratio = std::clamp(orbit_ratio, min_orbit_ratio(), max_orbit_ratio());
    p.eccentricity = std::clamp(eccentricity, 0.0, kMaxEccentricity);
    p.axial_tilt_deg = std::clamp(axial_tilt_deg, 0.0, 180.0);
    p.day_length_hours = std::clamp(day_length_hours, kMinDayHours, kMaxDayHours);
    p.ocean_level_m = std::clamp(ocean_level_m, -kMaxOceanLevelM, kMaxOceanLevelM);
    return p;
}

PlanetParams merge_params(const PlanetParams &dst, const PlanetParams &src, uint32_t mask) {
    PlanetParams p = dst;
    if (mask & kParamRadius) p.radius_km = src.radius_km;
    if (mask & kParamZoneDistance) p.zone_distance_au = src.zone_distance_au;
    if (mask & kParamOrbitRatio) p.orbit_ratio = src.orbit_ratio;
    if (mask & kParamEccentricity) p.eccentricity = src.eccentricity;
    if (mask & kParamTilt) p.axial_tilt_deg = src.axial_tilt_deg;
    if (mask & kParamDayLength) p.day_length_hours = src.day_length_hours;
    if (mask & kParamTidallyLocked) p.tidally_locked = src.tidally_locked;
    if (mask & kParamOceanLevel) p.ocean_level_m = src.ocean_level_m;
    return p;
}

uint32_t param_difference(const PlanetParams &a, const PlanetParams &b) {
    uint32_t m = 0;
    if (a.radius_km != b.radius_km) m |= kParamRadius;
    if (a.zone_distance_au != b.zone_distance_au) m |= kParamZoneDistance;
    if (a.orbit_ratio != b.orbit_ratio) m |= kParamOrbitRatio;
    if (a.eccentricity != b.eccentricity) m |= kParamEccentricity;
    if (a.axial_tilt_deg != b.axial_tilt_deg) m |= kParamTilt;
    if (a.day_length_hours != b.day_length_hours) m |= kParamDayLength;
    if (a.tidally_locked != b.tidally_locked) m |= kParamTidallyLocked;
    if (a.ocean_level_m != b.ocean_level_m) m |= kParamOceanLevel;
    return m;
}

bool PlanetParams::operator==(const PlanetParams &o) const {
    return radius_km == o.radius_km && zone_distance_au == o.zone_distance_au && orbit_ratio == o.orbit_ratio &&
           eccentricity == o.eccentricity && axial_tilt_deg == o.axial_tilt_deg &&
           day_length_hours == o.day_length_hours && tidally_locked == o.tidally_locked &&
           ocean_level_m == o.ocean_level_m;
}

PlanetPhysics derive_physics(double radius_km) {
    PlanetPhysics p;
    p.radius_m = radius_km * 1000.0;
    p.gravity_ms2 = 4.0 / 3.0 * kPi * kGravitationalConstant * kDensity * p.radius_m;
    p.mass_kg = 4.0 / 3.0 * kPi * p.radius_m * p.radius_m * p.radius_m * kDensity;
    const double earth_r = kEarthRadiusKm * 1000.0;
    p.mass_earths = p.mass_kg / (4.0 / 3.0 * kPi * earth_r * earth_r * earth_r * kDensity);
    p.escape_velocity_kms = std::sqrt(2.0 * p.gravity_ms2 * p.radius_m) / 1000.0;
    p.surface_area_km2 = 4.0 * kPi * radius_km * radius_km;
    return p;
}

ReliefLimits relief_limits(double radius_km) {
    const double g = derive_physics(radius_km).gravity_ms2;
    const double g_earth = derive_physics(kEarthRadiusKm).gravity_ms2;
    ReliefLimits l;
    l.max_height_m = kEarthMaxHeightM * g_earth / g;
    l.max_depth_m = kEarthMaxDepthM * g_earth / g;
    return l;
}

double star_luminosity(double zone_distance_au) { return zone_distance_au * zone_distance_au; }

double relative_sunlight(double zone_distance_au, double semi_major_axis_au) {
    const double r = zone_distance_au / semi_major_axis_au;
    return r * r;
}

double year_length_years(double semi_major_axis_au) { return std::pow(semi_major_axis_au, 1.5); }

int ideal_grid_level(double radius_km) {
    const double area = 4.0 * kPi * radius_km * radius_km;
    for (int level = 0; level <= 12; ++level) {
        const double n = static_cast<double>(1 << level);
        const double width = std::sqrt(area / (10.0 * n * n + 2.0));
        if (width <= kTargetCellWidthKm) return level;
    }
    return 12;
}

int grid_level_for_radius(double radius_km) { return std::min(ideal_grid_level(radius_km), kMaxPlanetLevel); }

}  // namespace societas
