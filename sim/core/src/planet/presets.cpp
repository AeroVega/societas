#include "societas/planet/presets.h"

#include <algorithm>
#include <cmath>

namespace societas {

using namespace constants;

const char *difficulty_name(Difficulty d) {
    switch (d) {
        case Difficulty::Gentle: return "gentle";
        case Difficulty::Moderate: return "moderate";
        default: return "hard";
    }
}

const char *axis_id(int axis) {
    static const char *ids[kAxisCount] = {"size", "day_length", "tilt", "orbit", "year_length", "oceans"};
    return axis >= 0 && axis < kAxisCount ? ids[axis] : "";
}

const char *axis_name(int axis) {
    static const char *names[kAxisCount] = {"Size", "Day length", "Tilt", "Orbit", "Year length", "Oceans"};
    return axis >= 0 && axis < kAxisCount ? names[axis] : "";
}

namespace {

PresetOption option(const char *id, const char *name, const char *summary, Difficulty d, uint32_t mask,
                    void (*set)(PlanetParams &)) {
    PresetOption o;
    o.id = id;
    o.name = name;
    o.summary = summary;
    o.difficulty = d;
    o.mask = mask;
    set(o.values);
    return o;
}

PresetOption oceans(const char *id, const char *name, const char *summary, Difficulty d, double fraction) {
    PresetOption o;
    o.id = id;
    o.name = name;
    o.summary = summary;
    o.difficulty = d;
    o.ocean_fraction = fraction;
    return o;
}

using D = Difficulty;

// The preset tables. Values are first proposals for the author's review; the
// habitability test checks that every combination is a living planet.
std::array<std::vector<PresetOption>, kAxisCount> build_tables() {
    std::array<std::vector<PresetOption>, kAxisCount> t;
    t[kAxisSize] = {
        option("small", "Small", "0.8 × Earth's radius", D::Moderate, kParamRadius,
               [](PlanetParams &p) { p.radius_km = 0.8 * kEarthRadiusKm; }),
        option("earth", "Earth", "Earth's radius, 6,371 km", D::Gentle, kParamRadius,
               [](PlanetParams &p) { p.radius_km = kEarthRadiusKm; }),
        option("large", "Large", "1.3 × Earth's radius", D::Moderate, kParamRadius,
               [](PlanetParams &p) { p.radius_km = 1.3 * kEarthRadiusKm; }),
        option("super_earth", "Super-Earth", "1.6 × Earth's radius", D::Hard, kParamRadius,
               [](PlanetParams &p) { p.radius_km = 1.6 * kEarthRadiusKm; }),
    };
    t[kAxisDayLength] = {
        option("short", "Short", "12-hour day", D::Moderate, kParamDayLength | kParamTidallyLocked,
               [](PlanetParams &p) { p.day_length_hours = 12.0; p.tidally_locked = false; }),
        option("earth", "Earth", "24-hour day", D::Gentle, kParamDayLength | kParamTidallyLocked,
               [](PlanetParams &p) { p.day_length_hours = 24.0; p.tidally_locked = false; }),
        option("long", "Long", "3-day day", D::Moderate, kParamDayLength | kParamTidallyLocked,
               [](PlanetParams &p) { p.day_length_hours = 72.0; p.tidally_locked = false; }),
        option("locked", "Tidally locked", "one face always to the star", D::Hard,
               kParamDayLength | kParamTidallyLocked,
               [](PlanetParams &p) { p.day_length_hours = 24.0; p.tidally_locked = true; }),
    };
    t[kAxisTilt] = {
        option("upright", "Upright", "5° tilt, faint seasons", D::Moderate, kParamTilt,
               [](PlanetParams &p) { p.axial_tilt_deg = 5.0; }),
        option("earth", "Earth", "23.4° tilt", D::Gentle, kParamTilt,
               [](PlanetParams &p) { p.axial_tilt_deg = 23.4; }),
        option("steep", "Steep", "40° tilt, strong seasons", D::Moderate, kParamTilt,
               [](PlanetParams &p) { p.axial_tilt_deg = 40.0; }),
        option("extreme", "Extreme", "60° tilt, poles take turns in the sun", D::Hard, kParamTilt,
               [](PlanetParams &p) { p.axial_tilt_deg = 60.0; }),
    };
    t[kAxisOrbit] = {
        option("earth", "Earth", "Earth's sunlight, nearly circular", D::Gentle, kParamOrbitRatio | kParamEccentricity,
               [](PlanetParams &p) { p.orbit_ratio = 1.0; p.eccentricity = 0.017; }),
        option("warm", "Warm", "6% more sunlight", D::Moderate, kParamOrbitRatio | kParamEccentricity,
               [](PlanetParams &p) { p.orbit_ratio = 0.97; p.eccentricity = 0.017; }),
        option("cool", "Cool", "2% less sunlight", D::Moderate, kParamOrbitRatio | kParamEccentricity,
               [](PlanetParams &p) { p.orbit_ratio = 1.01; p.eccentricity = 0.017; }),
        option("eccentric", "Eccentric", "sunlight 76% to 138% of Earth's over the year", D::Hard,
               kParamOrbitRatio | kParamEccentricity,
               [](PlanetParams &p) { p.orbit_ratio = 1.0; p.eccentricity = 0.15; }),
    };
    t[kAxisYearLength] = {
        option("short", "Short", "zone at 0.6 AU: a 170-day year", D::Moderate, kParamZoneDistance,
               [](PlanetParams &p) { p.zone_distance_au = 0.6; }),
        option("earth", "Earth", "zone at 1 AU: a 365-day year", D::Gentle, kParamZoneDistance,
               [](PlanetParams &p) { p.zone_distance_au = 1.0; }),
        option("long", "Long", "zone at 1.5 AU: a 1.8-year year", D::Moderate, kParamZoneDistance,
               [](PlanetParams &p) { p.zone_distance_au = 1.5; }),
        option("very_long", "Very long", "zone at 2 AU: a 2.8-year year", D::Hard, kParamZoneDistance,
               [](PlanetParams &p) { p.zone_distance_au = 2.0; }),
    };
    t[kAxisOceans] = {
        oceans("dry", "Dry", "45% ocean", D::Moderate, 0.45),
        oceans("earth", "Earth", "70% ocean", D::Gentle, 0.70),
        oceans("water_world", "Water world", "90% ocean", D::Moderate, 0.90),
    };
    return t;
}

const std::array<std::vector<PresetOption>, kAxisCount> &tables() {
    static const auto t = build_tables();
    return t;
}

}  // namespace

const std::vector<PresetOption> &preset_options(int axis) {
    static const std::vector<PresetOption> none;
    return axis >= 0 && axis < kAxisCount ? tables()[axis] : none;
}

int preset_index(int axis, const std::string &id) {
    const auto &opts = preset_options(axis);
    for (size_t i = 0; i < opts.size(); ++i)
        if (opts[i].id == id) return static_cast<int>(i);
    return -1;
}

int earth_like_index(int axis) {
    const auto &opts = preset_options(axis);
    for (size_t i = 0; i < opts.size(); ++i)
        if (opts[i].difficulty == Difficulty::Gentle) return static_cast<int>(i);
    return 0;
}

PresetChoice PresetChoice::earth_like() {
    PresetChoice c;
    for (int a = 0; a < kAxisCount; ++a) c.index[a] = earth_like_index(a);
    return c;
}

bool PresetChoice::valid() const {
    for (int a = 0; a < kAxisCount; ++a)
        if (index[a] < 0 || index[a] >= static_cast<int>(preset_options(a).size())) return false;
    return true;
}

PlanetParams params_for(const PresetChoice &choice) {
    PlanetParams p;
    for (int a = 0; a < kAxisCount; ++a) {
        const PresetOption &o = choice.option(a);
        p = merge_params(p, o.values, o.mask);
    }
    p.ocean_level_m = 0.0;
    return p.clamped();
}

double ocean_fraction_for(const PresetChoice &choice) { return choice.option(kAxisOceans).ocean_fraction; }

DifficultySummary summarize(const PresetChoice &choice) {
    DifficultySummary s;
    for (int a = 0; a < kAxisCount; ++a) {
        const Difficulty d = choice.option(a).difficulty;
        if (d != Difficulty::Gentle) ++s.harder_choices;
        if (static_cast<int>(d) > static_cast<int>(s.harshest)) s.harshest = d;
    }
    if (s.harder_choices == 0) {
        s.text = "Gentle: Earth-like on every axis";
    } else {
        std::string level = difficulty_name(s.harshest);
        level[0] = static_cast<char>(level[0] - 'a' + 'A');
        s.text = level + ": " + std::to_string(s.harder_choices) + " harder choice" + (s.harder_choices == 1 ? "" : "s");
    }
    return s;
}

PlanetParams ParamLimits::apply(const PlanetParams &p, const PlanetParams &center) const {
    PlanetParams out = p;
    out.radius_km = radius_km.clamp(p.radius_km);
    out.zone_distance_au = zone_distance_au.clamp(p.zone_distance_au);
    out.orbit_ratio = orbit_ratio.clamp(p.orbit_ratio);
    out.eccentricity = eccentricity.clamp(p.eccentricity);
    out.axial_tilt_deg = axial_tilt_deg.clamp(p.axial_tilt_deg);
    out.day_length_hours = day_length_hours.clamp(p.day_length_hours);
    out.ocean_level_m = ocean_level_m.clamp(p.ocean_level_m);
    if (!tidal_lock_free) out.tidally_locked = center.tidally_locked;
    return out;
}

ParamLimits engine_limits() {
    ParamLimits l;
    l.radius_km = {kMinRadiusKm, kMaxRadiusKm};
    l.zone_distance_au = {kMinZoneDistanceAu, kMaxZoneDistanceAu};
    l.orbit_ratio = {min_orbit_ratio(), max_orbit_ratio()};
    l.eccentricity = {0.0, kMaxEccentricity};
    l.axial_tilt_deg = {0.0, 180.0};
    l.day_length_hours = {kMinDayHours, kMaxDayHours};
    l.ocean_level_m = {-kMaxOceanLevelM, kMaxOceanLevelM};
    l.tidal_lock_free = true;
    return l;
}

ParamLimits band_limits(const PlanetParams &raw_center) {
    const PlanetParams c = raw_center.clamped();
    const ParamLimits e = engine_limits();
    auto within = [](Range band, Range engine) {
        return Range{std::max(band.lo, engine.lo), std::min(band.hi, engine.hi)};
    };
    ParamLimits l;
    l.radius_km = {c.radius_km, c.radius_km};
    l.zone_distance_au = within({c.zone_distance_au * 0.95, c.zone_distance_au * 1.05}, e.zone_distance_au);
    l.orbit_ratio = within({c.orbit_ratio - 0.02, c.orbit_ratio + 0.02}, e.orbit_ratio);
    l.eccentricity = within({c.eccentricity - 0.02, c.eccentricity + 0.02}, e.eccentricity);
    l.axial_tilt_deg = within({c.axial_tilt_deg - 3.0, c.axial_tilt_deg + 3.0}, e.axial_tilt_deg);
    l.day_length_hours = within({c.day_length_hours * 0.85, c.day_length_hours * 1.15}, e.day_length_hours);
    l.ocean_level_m = within({c.ocean_level_m - 150.0, c.ocean_level_m + 150.0}, e.ocean_level_m);
    l.tidal_lock_free = false;
    return l;
}

}  // namespace societas
