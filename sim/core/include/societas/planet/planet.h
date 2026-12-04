#pragma once
#include <cstdint>

namespace societas {

// Physical constants and player-facing planet parameters (technical design
// 2.5, 3.6 and 3.8). Gravity, mass and escape velocity are derived here and
// nowhere else.
namespace constants {
constexpr double kGravitationalConstant = 6.674e-11;  // m^3 kg^-1 s^-2
constexpr double kDensity = 5513.0;                   // kg/m^3, Earth's, fixed at every size
constexpr double kEarthRadiusKm = 6371.0;
constexpr double kMinRadiusKm = 3389.5;               // Mars
constexpr double kMaxRadiusKm = 15927.5;              // 2.5 x Earth
constexpr double kSolarConstant = 1361.0;             // W/m^2 at 1 AU from one Sun
constexpr double kDaysPerYear = 365.25;               // Earth days per Earth year
constexpr double kHoursPerYear = kDaysPerYear * 24.0;
constexpr double kSecondsPerYear = kHoursPerYear * 3600.0;
constexpr double kStefanBoltzmann = 5.670374e-8;
constexpr double kZeroCelsius = 273.15;

// Habitable-zone edges as multiples of Earth's sunlight (3.8).
constexpr double kZoneInnerSunlight = 1.107;
constexpr double kZoneOuterSunlight = 0.356;
constexpr double kMinZoneDistanceAu = 0.387;  // Mercury equivalent
constexpr double kMaxZoneDistanceAu = 9.537;  // Saturn equivalent
constexpr double kMaxEccentricity = 1.0 / 3.0;
constexpr double kMinDayHours = 6.0;
constexpr double kMaxDayHours = 24.0 * 365.25 * 100.0;  // slow spin cap when not locked
constexpr double kMaxOceanLevelM = 12000.0;
}  // namespace constants

// Player-set parameters. Everything is clamped to its decided range by
// clamped(). The orbit is stored relative to the zone (orbit_ratio = a / D),
// so moving the zone keeps the planet's sunlight and changes the year.
struct PlanetParams {
    double radius_km = constants::kEarthRadiusKm;
    double zone_distance_au = 1.0;  // D
    double orbit_ratio = 1.0;       // a / D, within the zone
    double eccentricity = 0.0;
    double axial_tilt_deg = 23.4;
    double day_length_hours = 24.0;  // sidereal rotation period, ignored when locked
    bool tidally_locked = false;
    double ocean_level_m = 0.0;

    PlanetParams clamped() const;
    double semi_major_axis_au() const { return zone_distance_au * orbit_ratio; }
    bool operator==(const PlanetParams &o) const;
    bool operator!=(const PlanetParams &o) const { return !(*this == o); }
};

// Which PlanetParams fields a SetParams command changes. Merging happens when
// the command is applied, so two quick partial updates never undo each other.
enum ParamField : uint32_t {
    kParamRadius = 1u << 0,
    kParamZoneDistance = 1u << 1,
    kParamOrbitRatio = 1u << 2,
    kParamEccentricity = 1u << 3,
    kParamTilt = 1u << 4,
    kParamDayLength = 1u << 5,
    kParamTidallyLocked = 1u << 6,
    kParamOceanLevel = 1u << 7,
    kParamAll = 0xFFu,
};

// Copies the masked fields of `src` onto `dst`.
PlanetParams merge_params(const PlanetParams &dst, const PlanetParams &src, uint32_t mask);
// The fields (as a kParam mask) in which two parameter sets differ.
uint32_t param_difference(const PlanetParams &a, const PlanetParams &b);

// Limits of the orbit ratio a / D (zone edges by sunlight).
double min_orbit_ratio();
double max_orbit_ratio();

struct PlanetPhysics {
    double radius_m;
    double gravity_ms2;
    double mass_kg;
    double mass_earths;
    double escape_velocity_kms;
    double surface_area_km2;
};

PlanetPhysics derive_physics(double radius_km);

// Gravity caps relief (3.5, Decided). Facts first: Earth's highest peak
// stands about 8.8 km above sea level and its deepest trench about 11 km
// below it, and the height rock can hold up scales inversely with surface
// gravity. Terrain can't rise above max_height_m or sink below
// -max_depth_m (metres from the datum, elevation 0).
constexpr double kEarthMaxHeightM = 9000.0;
constexpr double kEarthMaxDepthM = 11000.0;
struct ReliefLimits {
    double max_height_m = kEarthMaxHeightM;
    double max_depth_m = kEarthMaxDepthM;
    double clamp(double elevation_m) const {
        return elevation_m > max_height_m ? max_height_m : (elevation_m < -max_depth_m ? -max_depth_m : elevation_m);
    }
};
ReliefLimits relief_limits(double radius_km);

// Star brightness in solar units for zone distance D: L = D^2.
double star_luminosity(double zone_distance_au);
// Sunlight relative to Earth's at semi-major axis a: (D / a)^2.
double relative_sunlight(double zone_distance_au, double semi_major_axis_au);
// Year length in Earth years (Kepler's third law, one solar mass).
double year_length_years(double semi_major_axis_au);

// Grid level for a planet: the smallest level whose average cell width is at
// most kTargetCellWidthKm, capped at kMaxPlanetLevel (2.2).
constexpr double kTargetCellWidthKm = 35.0;
constexpr int kMaxPlanetLevel = 8;
int ideal_grid_level(double radius_km);  // uncapped
int grid_level_for_radius(double radius_km);

}  // namespace societas
