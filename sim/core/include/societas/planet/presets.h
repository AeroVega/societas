#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "societas/planet/planet.h"

namespace societas {

// Planet presets (design notes, "Steering"; technical design 3.8). A new
// planet picks one preset on each of six axes, and the presets set the
// difficulty. The tables are data: tuning a value never touches logic.

enum class Difficulty : int32_t { Gentle = 0, Moderate = 1, Hard = 2 };
const char *difficulty_name(Difficulty d);  // "gentle", "moderate", "hard"

enum PresetAxis : int32_t {
    kAxisSize = 0,
    kAxisDayLength,
    kAxisTilt,
    kAxisOrbit,
    kAxisYearLength,
    kAxisOceans,
    kAxisCount
};
const char *axis_id(int axis);    // stable, for saves and the bindings: "size", "day_length", ...
const char *axis_name(int axis);  // for people: "Size", "Day length", ...

struct PresetOption {
    std::string id;       // stable within its axis, stored in saves
    std::string name;     // "Small"
    std::string summary;  // "0.8 × Earth's radius"
    Difficulty difficulty = Difficulty::Gentle;
    PlanetParams values;  // only the fields in `mask` are used
    uint32_t mask = 0;    // ParamField bits
    double ocean_fraction = -1.0;  // oceans axis: target share of the surface under water
};

const std::vector<PresetOption> &preset_options(int axis);
int preset_index(int axis, const std::string &id);  // -1 if unknown
int earth_like_index(int axis);                     // the gentle option

struct PresetChoice {
    std::array<int32_t, kAxisCount> index{};
    static PresetChoice earth_like();
    bool valid() const;
    const PresetOption &option(int axis) const { return preset_options(axis)[index[axis]]; }
    bool operator==(const PresetChoice &o) const { return index == o.index; }
    bool operator!=(const PresetChoice &o) const { return !(*this == o); }
};

// The planet parameters a choice sets. The ocean level is left at 0: it is
// solved from the terrain for the choice's ocean fraction at creation.
PlanetParams params_for(const PresetChoice &choice);
double ocean_fraction_for(const PresetChoice &choice);

// "Gentle", or "Moderate: 2 harder choices", or "Hard: 3 harder choices".
struct DifficultySummary {
    int harder_choices = 0;
    Difficulty harshest = Difficulty::Gentle;
    std::string text;
};
DifficultySummary summarize(const PresetChoice &choice);

// --- Limits on the parameters during play --------------------------------------

struct Range {
    double lo = 0.0, hi = 0.0;
    double clamp(double v) const { return v < lo ? lo : (v > hi ? hi : v); }
};

// What the player may set. In play this is a tight band around the chosen
// presets; developer mode opens the engine's full ranges.
struct ParamLimits {
    Range radius_km, zone_distance_au, orbit_ratio, eccentricity, axial_tilt_deg, day_length_hours, ocean_level_m;
    bool tidal_lock_free = true;  // false: the lock stays as the preset set it
    // Clamps p into the limits. `center` supplies the fixed tidal lock.
    PlanetParams apply(const PlanetParams &p, const PlanetParams &center) const;
};

ParamLimits engine_limits();
// The tuning band around preset parameters (center): tilt +-3 degrees, day
// length +-15%, a/D +-0.02, eccentricity +-0.02, ocean level +-150 m, zone
// distance +-5%; the radius and the tidal lock are fixed.
ParamLimits band_limits(const PlanetParams &center);

}  // namespace societas
