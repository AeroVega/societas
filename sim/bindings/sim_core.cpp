#include "sim_core.h"

#include <cmath>
#include <cstring>

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

#include "societas/sim/globe_mesh.h"

using namespace godot;
namespace core = societas;

namespace {

Vector3 to_godot(const core::Vec3 &v) {
    return Vector3(static_cast<real_t>(v.x), static_cast<real_t>(v.z), static_cast<real_t>(-v.y));
}
core::Vec3 to_core(const Vector3 &v) { return core::Vec3{v.x, -v.z, v.y}; }

Dictionary params_to_dict(const core::PlanetParams &p) {
    Dictionary d;
    d["radius_km"] = p.radius_km;
    d["zone_distance_au"] = p.zone_distance_au;
    d["orbit_ratio"] = p.orbit_ratio;
    d["eccentricity"] = p.eccentricity;
    d["axial_tilt_deg"] = p.axial_tilt_deg;
    d["day_length_hours"] = p.day_length_hours;
    d["tidally_locked"] = p.tidally_locked;
    d["ocean_level_m"] = p.ocean_level_m;
    return d;
}

core::StartMode mode_from(const String &s) {
    if (s == "blank") return core::StartMode::Blank;
    if (s == "template") return core::StartMode::Template;
    return core::StartMode::Seeded;
}

// {axis_id: option_id} to a choice; missing or unknown axes stay Earth-like.
core::PresetChoice presets_from(const Dictionary &d) {
    core::PresetChoice c = core::PresetChoice::earth_like();
    for (int a = 0; a < core::kAxisCount; ++a) {
        const String key = core::axis_id(a);
        if (!d.has(key)) continue;
        const int i = core::preset_index(a, String(d[key]).utf8().get_data());
        if (i >= 0) c.index[a] = i;
    }
    return c;
}

Dictionary presets_to_dict(const core::PresetChoice &c) {
    Dictionary d;
    for (int a = 0; a < core::kAxisCount; ++a) d[String(core::axis_id(a))] = String::utf8(c.option(a).id.c_str());
    return d;
}

Dictionary limits_to_dict(const core::ParamLimits &l) {
    Dictionary d;
    auto put = [&](const char *key, const core::Range &r) { d[key] = Vector2(static_cast<real_t>(r.lo), static_cast<real_t>(r.hi)); };
    put("radius_km", l.radius_km);
    put("zone_distance_au", l.zone_distance_au);
    put("orbit_ratio", l.orbit_ratio);
    put("eccentricity", l.eccentricity);
    put("axial_tilt_deg", l.axial_tilt_deg);
    put("day_length_hours", l.day_length_hours);
    put("ocean_level_m", l.ocean_level_m);
    d["tidal_lock_free"] = l.tidal_lock_free;
    return d;
}

String mode_name(core::StartMode m) {
    switch (m) {
        case core::StartMode::Blank: return "blank";
        case core::StartMode::Template: return "template";
        default: return "seeded";
    }
}

PackedByteArray to_bytes(const std::vector<uint16_t> &v) {
    PackedByteArray out;
    out.resize(static_cast<int64_t>(v.size() * sizeof(uint16_t)));
    if (!v.empty()) std::memcpy(out.ptrw(), v.data(), v.size() * sizeof(uint16_t));
    return out;
}

PackedByteArray to_bytes(const std::vector<uint8_t> &v) {
    PackedByteArray out;
    out.resize(static_cast<int64_t>(v.size()));
    if (!v.empty()) std::memcpy(out.ptrw(), v.data(), v.size());
    return out;
}

double finite_or(double v, double fallback) { return std::isfinite(v) ? v : fallback; }

}  // namespace

void SimCore::_bind_methods() {
    ClassDB::bind_method(D_METHOD("start"), &SimCore::start);
    ClassDB::bind_method(D_METHOD("stop"), &SimCore::stop);
    ClassDB::bind_method(D_METHOD("new_planet", "config"), &SimCore::new_planet);
    ClassDB::bind_method(D_METHOD("set_params", "params"), &SimCore::set_params);
    ClassDB::bind_method(D_METHOD("brush", "kind", "direction", "radius_km", "strength"), &SimCore::brush);
    ClassDB::bind_method(D_METHOD("set_speed", "index"), &SimCore::set_speed);
    ClassDB::bind_method(D_METHOD("set_paused", "paused"), &SimCore::set_paused);
    ClassDB::bind_method(D_METHOD("set_developer_mode", "on"), &SimCore::set_developer_mode);
    ClassDB::bind_method(D_METHOD("begin_stroke"), &SimCore::begin_stroke);
    ClassDB::bind_method(D_METHOD("end_stroke"), &SimCore::end_stroke);
    ClassDB::bind_method(D_METHOD("undo"), &SimCore::undo);
    ClassDB::bind_method(D_METHOD("act", "kind", "direction"), &SimCore::act);
    ClassDB::bind_method(D_METHOD("brush_drag", "from", "to", "radius_km"), &SimCore::brush_drag);
    ClassDB::bind_method(D_METHOD("moon_impact", "direction", "mass", "distance"), &SimCore::moon_impact);
    ClassDB::bind_method(D_METHOD("design_moon", "mass", "distance"), &SimCore::design_moon);
    ClassDB::bind_method(D_METHOD("redo"), &SimCore::redo);
    ClassDB::bind_method(D_METHOD("load_bytes", "bytes"), &SimCore::load_bytes);
    ClassDB::bind_method(D_METHOD("set_publish_interval", "ticks"), &SimCore::set_publish_interval);
    ClassDB::bind_method(D_METHOD("set_worker_threads", "threads"), &SimCore::set_worker_threads);
    ClassDB::bind_method(D_METHOD("run_ticks_now", "ticks"), &SimCore::run_ticks_now);
    ClassDB::bind_method(D_METHOD("latest_version"), &SimCore::latest_version);
    ClassDB::bind_method(D_METHOD("fetch_snapshot"), &SimCore::fetch_snapshot);
    ClassDB::bind_method(D_METHOD("get_state"), &SimCore::get_state);
    ClassDB::bind_method(D_METHOD("get_history"), &SimCore::get_history);
    ClassDB::bind_method(D_METHOD("get_texture_a"), &SimCore::get_texture_a);
    ClassDB::bind_method(D_METHOD("get_texture_b"), &SimCore::get_texture_b);
    ClassDB::bind_method(D_METHOD("get_texture_c"), &SimCore::get_texture_c);
    ClassDB::bind_method(D_METHOD("get_texture_d"), &SimCore::get_texture_d);
    ClassDB::bind_method(D_METHOD("get_texture_e"), &SimCore::get_texture_e);
    ClassDB::bind_method(D_METHOD("get_texture_e_key"), &SimCore::get_texture_e_key);
    ClassDB::bind_method(D_METHOD("get_smooth_mesh_arrays"), &SimCore::get_smooth_mesh_arrays);
    ClassDB::bind_method(D_METHOD("get_map_lookup", "width", "height"), &SimCore::get_map_lookup);
    ClassDB::bind_method(D_METHOD("get_texture_width"), &SimCore::get_texture_width);
    ClassDB::bind_method(D_METHOD("get_texture_height"), &SimCore::get_texture_height);
    ClassDB::bind_method(D_METHOD("get_mesh_arrays"), &SimCore::get_mesh_arrays);
    ClassDB::bind_method(D_METHOD("get_arrow_cells", "level"), &SimCore::get_arrow_cells);
    ClassDB::bind_method(D_METHOD("cell_at", "direction"), &SimCore::cell_at);
    ClassDB::bind_method(D_METHOD("cell_info", "cell"), &SimCore::cell_info);
    ClassDB::bind_method(D_METHOD("cell_center", "cell"), &SimCore::cell_center);
    ClassDB::bind_method(D_METHOD("explain", "cell"), &SimCore::explain);
    ClassDB::bind_method(D_METHOD("set_watched_cell", "cell"), &SimCore::set_watched_cell);
    ClassDB::bind_method(D_METHOD("get_watched_explanation"), &SimCore::get_watched_explanation);
    ClassDB::bind_method(D_METHOD("save_bytes"), &SimCore::save_bytes);
    ClassDB::bind_method(D_METHOD("save_to_file", "path", "name", "saved_at", "previous_path"), &SimCore::save_to_file);
    ClassDB::bind_static_method("SimCore", D_METHOD("read_save_info", "head"), &SimCore::read_save_info);
    ClassDB::bind_static_method("SimCore", D_METHOD("speed_names"), &SimCore::speed_names);
    ClassDB::bind_static_method("SimCore", D_METHOD("biome_names"), &SimCore::biome_names);
    ClassDB::bind_static_method("SimCore", D_METHOD("speed_values"), &SimCore::speed_values);
    ClassDB::bind_static_method("SimCore", D_METHOD("preset_table"), &SimCore::preset_table);
    ClassDB::bind_static_method("SimCore", D_METHOD("summarize_presets", "choice"), &SimCore::summarize_presets);
}

SimCore::SimCore() : runner_(std::make_unique<core::SimRunner>()) { held_ = runner_->latest(); }

SimCore::~SimCore() {
    if (runner_) runner_->stop();
}

void SimCore::start() { runner_->start(); }
void SimCore::stop() { runner_->stop(); }

core::PlanetParams SimCore::params_from(const Dictionary &d, const core::PlanetParams &base) const {
    core::PlanetParams p = base;
    if (d.has("radius_km")) p.radius_km = d["radius_km"];
    if (d.has("zone_distance_au")) p.zone_distance_au = d["zone_distance_au"];
    if (d.has("orbit_ratio")) p.orbit_ratio = d["orbit_ratio"];
    if (d.has("eccentricity")) p.eccentricity = d["eccentricity"];
    if (d.has("axial_tilt_deg")) p.axial_tilt_deg = d["axial_tilt_deg"];
    if (d.has("day_length_hours")) p.day_length_hours = d["day_length_hours"];
    if (d.has("tidally_locked")) p.tidally_locked = d["tidally_locked"];
    if (d.has("ocean_level_m")) p.ocean_level_m = d["ocean_level_m"];
    return p;
}

void SimCore::new_planet(const Dictionary &config) {
    core::WorldConfig cfg;
    if (config.has("seed")) cfg.seed = static_cast<uint64_t>(static_cast<int64_t>(config["seed"]));
    if (config.has("start_mode")) cfg.start_mode = mode_from(config["start_mode"]);
    if (config.has("template_name")) cfg.template_name = String(config["template_name"]).utf8().get_data();
    if (config.has("template_bytes")) {
        const PackedByteArray bytes = config["template_bytes"];
        cfg.template_png.assign(bytes.ptr(), bytes.ptr() + bytes.size());
    }
    if (config.has("params")) cfg.params = params_from(config["params"], core::PlanetParams{});
    if (config.has("presets")) {
        cfg.use_presets = true;
        cfg.presets = presets_from(config["presets"]);
    }
    if (config.has("developer_mode")) cfg.developer_mode = config["developer_mode"];
    if (config.has("grid_level")) cfg.grid_level = config["grid_level"];
    if (config.has("climate_level")) cfg.climate_level = config["climate_level"];
    runner_->new_planet(cfg);
}

void SimCore::set_params(const Dictionary &params) {
    // Only the given fields change; the core merges them when it applies the command.
    uint32_t mask = 0;
    const struct { const char *key; uint32_t bit; } fields[] = {
        {"radius_km", core::kParamRadius},           {"zone_distance_au", core::kParamZoneDistance},
        {"orbit_ratio", core::kParamOrbitRatio},     {"eccentricity", core::kParamEccentricity},
        {"axial_tilt_deg", core::kParamTilt},        {"day_length_hours", core::kParamDayLength},
        {"tidally_locked", core::kParamTidallyLocked}, {"ocean_level_m", core::kParamOceanLevel},
    };
    for (const auto &f : fields)
        if (params.has(f.key)) mask |= f.bit;
    if (mask == 0) return;
    runner_->push(core::Command::set_params(params_from(params, core::PlanetParams{}), mask));
}

void SimCore::brush(int kind, const Vector3 &direction, double radius_km, double strength) {
    core::BrushStroke b;
    // Raise, Lower, Smooth or Roughen; Drag goes through brush_drag.
    const int k = kind == static_cast<int>(core::BrushKind::Roughen) ? kind : (kind < 0 ? 0 : (kind > 2 ? 2 : kind));
    b.kind = static_cast<core::BrushKind>(k);
    b.center = core::normalize(to_core(direction));
    b.radius_km = radius_km;
    b.strength = strength;
    runner_->push(core::Command::stroke(b));
}

void SimCore::set_speed(int index) { runner_->push(core::Command::set_speed(index)); }
void SimCore::set_paused(bool paused) { runner_->push(core::Command::set_paused(paused)); }
void SimCore::set_developer_mode(bool on) { runner_->push(core::Command::set_developer_mode(on)); }
void SimCore::begin_stroke() { runner_->push(core::Command::of(core::CommandType::BeginStroke)); }
void SimCore::end_stroke() { runner_->push(core::Command::of(core::CommandType::EndStroke)); }
void SimCore::brush_drag(const Vector3 &from, const Vector3 &to, double radius_km) {
    core::BrushStroke b;
    b.kind = core::BrushKind::Drag;
    b.from = core::normalize(to_core(from));
    b.center = core::normalize(to_core(to));
    b.radius_km = radius_km;
    b.strength = 0.0;
    runner_->push(core::Command::stroke(b));
}

void SimCore::moon_impact(const Vector3 &direction, double mass, double distance) {
    runner_->push(core::Command::moon_impact(core::normalize(to_core(direction)), mass, distance));
}

// The impact that would make this moon on the current planet, and what it leaves.
Dictionary SimCore::design_moon(double mass, double distance) const {
    const core::MoonImpact m = core::design_moon(mass, distance, held_->escape_velocity_kms);
    Dictionary d;
    d["impactor_mass"] = m.impactor_mass;
    d["speed_kms"] = m.speed_kms;
    d["angle_deg"] = m.angle_deg;
    d["day_hours"] = m.day_hours;
    d["tilt_deg"] = m.tilt_deg;
    d["tide"] = m.tide;
    d["steadiness"] = core::moon_steadiness(mass);
    return d;
}

void SimCore::act(int kind, const Vector3 &direction) {
    if (kind < 1 || kind > 2) return;  // the moon goes through moon_impact
    runner_->push(core::Command::make_act(kind, core::normalize(to_core(direction))));
}

void SimCore::undo() { runner_->push(core::Command::of(core::CommandType::Undo)); }
void SimCore::redo() { runner_->push(core::Command::of(core::CommandType::Redo)); }

void SimCore::load_bytes(const PackedByteArray &bytes) {
    runner_->load(std::vector<uint8_t>(bytes.ptr(), bytes.ptr() + bytes.size()));
}

void SimCore::set_publish_interval(int ticks) { runner_->set_publish_interval(ticks); }
void SimCore::set_worker_threads(int threads) { runner_->set_worker_threads(threads); }
void SimCore::run_ticks_now(int ticks) { runner_->run_ticks_now(ticks); }

int64_t SimCore::latest_version() const { return static_cast<int64_t>(runner_->latest()->version); }

int64_t SimCore::fetch_snapshot() {
    held_ = runner_->latest();
    return static_cast<int64_t>(held_->version);
}

Dictionary SimCore::get_state() const {
    const core::Snapshot &s = *held_;
    Dictionary d;
    d["version"] = static_cast<int64_t>(s.version);
    d["has_planet"] = s.has_planet;
    d["busy"] = s.busy;
    d["message"] = String::utf8(s.message.c_str());
    d["saves_done"] = static_cast<int64_t>(s.saves_done);
    d["last_save_ok"] = s.last_save_ok;
    d["last_save_path"] = String::utf8(s.last_save_path.c_str());
    d["last_save_message"] = String::utf8(s.last_save_message.c_str());
    if (!s.has_planet) return d;
    d["tick"] = static_cast<int64_t>(s.tick);
    d["time_years"] = s.time_years;
    d["speed_index"] = s.speed_index;
    d["paused"] = s.paused;
    d["annual_climate"] = s.annual_climate;
    d["grid_generation"] = s.grid_generation;
    d["grid_level"] = s.grid->level();
    d["climate_level"] = s.climate_level;
    d["cell_count"] = s.grid->cell_count();
    d["seed"] = static_cast<int64_t>(s.config.seed);
    d["start_mode"] = mode_name(s.config.start_mode);
    d["template_name"] = String::utf8(s.config.template_name.c_str());
    d["params"] = params_to_dict(s.params);
    d["presets"] = presets_to_dict(s.presets);
    d["difficulty"] = String::utf8(core::summarize(s.presets).text.c_str());
    d["summary"] = String::utf8(s.summary.c_str());
    d["band_center"] = params_to_dict(s.band_center);
    d["developer_mode"] = s.developer_mode;
    d["limits"] = limits_to_dict(s.limits);
    Dictionary relief;
    relief["max_height_m"] = s.relief.max_height_m;
    relief["max_depth_m"] = s.relief.max_depth_m;
    d["relief"] = relief;
    d["stroke_limited"] = s.stroke_limited;
    d["undo_count"] = static_cast<int64_t>(s.undo_count);
    d["redo_count"] = static_cast<int64_t>(s.redo_count);

    Dictionary phys;
    phys["gravity_ms2"] = s.physics.gravity_ms2;
    phys["mass_earths"] = s.physics.mass_earths;
    phys["escape_velocity_kms"] = s.physics.escape_velocity_kms;
    phys["surface_area_km2"] = s.physics.surface_area_km2;
    d["physics"] = phys;

    Dictionary orbit;
    orbit["year_days"] = s.year_days;
    orbit["solar_day_hours"] = finite_or(s.solar_day_hours, -1.0);  // -1: tidally locked
    orbit["sunlight_relative"] = s.sunlight_relative;
    orbit["flux_now_wm2"] = s.flux_now_wm2;
    orbit["distance_au"] = s.distance_au;
    orbit["semi_major_axis_au"] = s.semi_major_axis_au;
    orbit["perihelion_au"] = s.perihelion_au;
    orbit["aphelion_au"] = s.aphelion_au;
    orbit["zone_inner_au"] = s.zone_inner_au;
    orbit["zone_outer_au"] = s.zone_outer_au;
    orbit["declination_deg"] = s.sun.declination * core::kRadToDeg;
    orbit["solar_longitude_deg"] = s.sun.solar_longitude * core::kRadToDeg;
    orbit["subsolar_longitude_deg"] = s.sun.subsolar_longitude * core::kRadToDeg;
    orbit["sun_direction"] = to_godot(s.sun.sun_dir_body);
    d["orbit"] = orbit;

    Dictionary atmo;
    const auto &gases = core::gas_table();
    Dictionary partial;
    for (size_t i = 0; i < gases.size() && i < s.partial_bar.size(); ++i)
        partial[String(gases[i].name.c_str())] = s.partial_bar[i];
    atmo["partial_bar"] = partial;
    atmo["total_bar"] = s.total_bar;
    atmo["greenhouse_wm2"] = s.greenhouse_wm2;
    d["atmosphere"] = atmo;

    Dictionary climate;
    climate["global_mean_temperature_c"] = s.global_mean_temperature_c;
    climate["annual_mean_temperature_c"] = s.annual_mean_temperature_c;
    climate["ocean_share"] = s.ocean_share;
    climate["liquid_ocean_share"] = s.liquid_ocean_share;
    d["climate"] = climate;

    // First life: the odds (each factor 0 to 1, the pace against an
    // Earth-like planet's), the chemistry so far, and the moment.
    Dictionary life;
    const core::LifeOdds &lo = s.life_odds;
    Dictionary factors;
    for (int i = 0; i < core::kLifeFactorCount; ++i) factors[String(core::life_factor_id(i))] = lo.factor[i];
    life["factors"] = factors;
    life["weakest"] = String(core::life_factor_id(lo.weakest));
    life["pace"] = lo.pace;
    life["progress_per_myr"] = lo.progress_per_myr;
    life["sea_temperature_c"] = lo.sea_temperature_c;
    life["shore_km"] = lo.shore_km;
    life["climate_swing_c"] = lo.climate_swing_c;
    life["progress"] = s.life.progress;
    life["present"] = s.life.present();
    life["first_life_years"] = s.life.first_life_years;
    life["first_life_cell"] = s.life.first_life_cell;
    life["route"] = s.life_route == core::Snapshot::kRouteShore   ? "shore"
                    : s.life_route == core::Snapshot::kRouteVents ? "vents"
                                                                  : "";
    if (s.life.present() && s.grid && s.life.first_life_cell < s.grid->cell_count()) {
        life["latitude_deg"] = s.grid->latitude(s.life.first_life_cell) * core::kRadToDeg;
        life["longitude_deg"] = s.grid->longitude(s.life.first_life_cell) * core::kRadToDeg;
    }
    d["life"] = life;

    // The planet's fate (sim/fate.h): dials, the stage and its warning sign,
    // and the water budget.
    Dictionary fate;
    const core::FateReading &fr = s.fate_reading;
    fate["hot"] = fr.hot;
    fate["cold"] = fr.cold;
    fate["stage"] = static_cast<int>(fr.stage);
    fate["side"] = static_cast<int>(fr.side);
    fate["sign"] = String::utf8(fr.sign.c_str());
    fate["vapour_forcing_wm2"] = fr.vapour_forcing_wm2;
    fate["escape_m_per_myr"] = fr.escape_m_per_myr;
    fate["co2_cap_bar"] = fr.co2_cap_bar;
    fate["co2_capped"] = fr.co2_capped;
    fate["ice_locked_m"] = fr.ice_locked_m;
    fate["water_added_m"] = s.fate.water_added_m;
    fate["water_lost_m"] = s.fate.water_lost_m;
    fate["ice_reference_m"] = s.fate.ice_reference_m;
    fate["sea_shift_m"] = s.fate.sea_shift_m;
    fate["volcanic_years_left"] = s.fate.volcanic_years_left();
    fate["erupting"] = s.fate.erupting_count();
    fate["impact_heat_wm2"] = s.fate.impact_heat_wm2;
    fate["lost"] = s.fate.lost;
    fate["lost_years"] = s.fate.lost_years;
    fate["comets"] = s.fate.comets;
    fate["volcanic_ages"] = s.fate.volcanic_ages;
    fate["has_moon"] = s.fate.has_moon();
    fate["moon_mass"] = s.fate.moon_mass;
    fate["moon_distance"] = s.fate.moon_distance;
    fate["moon_years"] = s.fate.moon_years;
    fate["moon_tide"] = core::moon_tide(s.fate.moon_mass, s.fate.moon_distance);
    fate["tilt_wander_deg"] = s.tilt_wander_deg;
    fate["tilt_steadiness"] = core::moon_steadiness(s.fate.moon_mass);
    d["fate"] = fate;

    // Events in the air and the sky's optics (sprint 4).
    Dictionary events;
    Array ages, strikes;
    for (const auto &a : s.ages) {
        Dictionary e;
        e["direction"] = to_godot(a.center);
        e["start_years"] = a.start_years;
        e["years_left"] = a.years_left;
        e["shown"] = a.shown;
        e["erupting"] = a.erupting;
        ages.push_back(e);
    }
    for (const auto &k : s.strikes) {
        Dictionary e;
        e["direction"] = to_godot(k.center);
        e["years"] = k.years;
        e["shown"] = k.shown;
        strikes.push_back(e);
    }
    events["ages"] = ages;
    events["strikes"] = strikes;
    events["slowed"] = s.events_slowed;
    d["events"] = events;
    Dictionary sky;
    sky["air_column"] = s.sky.air_column;
    sky["vapour_column"] = s.sky.vapour_column;
    sky["mean_ash"] = s.sky.mean_ash;
    sky["mean_haze"] = s.sky.mean_haze;
    sky["ice_share"] = s.sky.ice_share;
    sky["tau_air"] = Vector3(static_cast<real_t>(s.sky.tau_air[0]), static_cast<real_t>(s.sky.tau_air[1]),
                             static_cast<real_t>(s.sky.tau_air[2]));
    sky["light"] = Vector3(static_cast<real_t>(s.sky.light[0]), static_cast<real_t>(s.sky.light[1]),
                           static_cast<real_t>(s.sky.light[2]));
    d["sky"] = sky;

    Dictionary times;
    times["tick_ms"] = s.tick_ms;
    times["publish_ms"] = s.publish_ms;
    times["climate_ms"] = s.layer_times.climate_ms;
    times["atmosphere_ms"] = s.layer_times.atmosphere_ms;
    times["terrain_ms"] = s.layer_times.terrain_ms;
    times["orbit_ms"] = s.layer_times.orbit_ms;
    d["timings"] = times;
    return d;
}

Dictionary SimCore::get_history() const {
    const auto &h = held_->history;
    PackedFloat64Array time, co2, total, temp;
    const int64_t n = static_cast<int64_t>(h.size());
    time.resize(n);
    co2.resize(n);
    total.resize(n);
    temp.resize(n);
    for (int64_t i = 0; i < n; ++i) {
        time.set(i, h[i].time_years);
        co2.set(i, h[i].co2_bar);
        total.set(i, h[i].total_bar);
        temp.set(i, h[i].mean_temperature_c);
    }
    Dictionary d;
    d["time_years"] = time;
    d["co2_bar"] = co2;
    d["total_bar"] = total;
    d["temperature_c"] = temp;
    return d;
}

PackedByteArray SimCore::get_texture_a() const { return to_bytes(held_->texture_a); }
PackedByteArray SimCore::get_texture_b() const { return to_bytes(held_->texture_b); }
PackedByteArray SimCore::get_texture_c() const { return to_bytes(held_->texture_c); }
PackedByteArray SimCore::get_texture_d() const { return to_bytes(held_->texture_d); }
PackedByteArray SimCore::get_texture_e() const { return to_bytes(held_->texture_e); }
int64_t SimCore::get_texture_e_key() const { return static_cast<int64_t>(held_->texture_e_key); }
int SimCore::get_texture_width() const { return core::Snapshot::kTextureWidth; }
int SimCore::get_texture_height() const { return held_->texture_height; }

namespace {
Array mesh_to_arrays(const core::GlobeMesh &m);
}

Array SimCore::get_mesh_arrays() const {
    if (!held_->has_planet) {
        Array arrays;
        arrays.resize(Mesh::ARRAY_MAX);
        return arrays;
    }
    return mesh_to_arrays(core::build_globe_mesh(*held_->grid));
}

Array SimCore::get_smooth_mesh_arrays() const {
    if (!held_->has_planet) {
        Array arrays;
        arrays.resize(Mesh::ARRAY_MAX);
        return arrays;
    }
    return mesh_to_arrays(core::build_smooth_globe_mesh(*held_->grid));
}

// The mini maps' lookup: "cells" and "weights", each a PackedFloat32Array of
// three floats per pixel (an RGBF image's data), for the current grid.
Dictionary SimCore::get_map_lookup(int width, int height) const {
    Dictionary out;
    if (!held_->has_planet || width <= 0 || height <= 0 || width > 4096 || height > 4096) return out;
    const core::MapLookup m = core::build_map_lookup(*held_->grid, width, height);
    PackedFloat32Array cells, weights;
    cells.resize(static_cast<int64_t>(m.cells.size()));
    weights.resize(static_cast<int64_t>(m.weights.size()));
    for (size_t i = 0; i < m.cells.size(); ++i) {
        cells.set(static_cast<int64_t>(i), static_cast<float>(m.cells[i]));
        weights.set(static_cast<int64_t>(i), m.weights[i]);
    }
    out["width"] = m.width;
    out["height"] = m.height;
    out["cells"] = cells;
    out["weights"] = weights;
    return out;
}

namespace {
Array mesh_to_arrays(const core::GlobeMesh &m) {
    Array arrays;
    arrays.resize(Mesh::ARRAY_MAX);
    const int64_t verts = m.center_count + m.corner_count;
    PackedVector3Array pos;
    pos.resize(verts);
    PackedVector3Array normals;
    normals.resize(verts);
    Vector3 *pw = pos.ptrw();
    Vector3 *nw = normals.ptrw();
    for (int64_t v = 0; v < verts; ++v) {
        const core::Vec3 p{m.positions[3 * v], m.positions[3 * v + 1], m.positions[3 * v + 2]};
        pw[v] = to_godot(p);
        nw[v] = pw[v];
    }
    PackedFloat32Array custom;
    custom.resize(static_cast<int64_t>(m.custom.size()));
    std::memcpy(custom.ptrw(), m.custom.data(), m.custom.size() * sizeof(float));
    PackedInt32Array idx;
    idx.resize(static_cast<int64_t>(m.indices.size()));
    std::memcpy(idx.ptrw(), m.indices.data(), m.indices.size() * sizeof(int32_t));
    arrays[Mesh::ARRAY_VERTEX] = pos;
    arrays[Mesh::ARRAY_NORMAL] = normals;
    arrays[Mesh::ARRAY_CUSTOM0] = custom;
    arrays[Mesh::ARRAY_INDEX] = idx;
    return arrays;
}
}  // namespace

Dictionary SimCore::get_arrow_cells(int level) const {
    Dictionary d;
    if (!held_->has_planet) return d;
    const auto coarse = core::HexGrid::get(level < 0 ? 0 : (level > held_->grid->level() ? held_->grid->level() : level));
    PackedVector3Array positions;
    PackedInt32Array cells;
    positions.resize(coarse->cell_count());
    cells.resize(coarse->cell_count());
    for (int c = 0; c < coarse->cell_count(); ++c) {
        positions.set(c, to_godot(coarse->center(c)));
        cells.set(c, held_->grid->cell_at(coarse->center(c)));
    }
    d["positions"] = positions;
    d["cells"] = cells;
    return d;
}

int SimCore::cell_at(const Vector3 &direction) const {
    if (!held_->has_planet) return -1;
    return held_->grid->cell_at(to_core(direction));
}

Vector3 SimCore::cell_center(int cell) const {
    if (!held_->has_planet || cell < 0 || cell >= held_->grid->cell_count()) return Vector3();
    return to_godot(held_->grid->center(cell));
}

Dictionary SimCore::cell_info(int cell) const {
    Dictionary d;
    const core::Snapshot &s = *held_;
    if (!s.has_planet || cell < 0 || cell >= s.grid->cell_count()) return d;
    d["cell"] = cell;
    d["latitude_deg"] = s.grid->latitude(cell) * core::kRadToDeg;
    d["longitude_deg"] = s.grid->longitude(cell) * core::kRadToDeg;
    d["elevation_m"] = s.elevation[cell];
    d["land"] = s.elevation[cell] > s.params.ocean_level_m;
    d["temperature_c"] = s.climate.temperature_c[cell];
    d["annual_temperature_c"] = s.climate.annual_temperature_c[cell];
    d["precipitation_mm_yr"] = s.climate.precipitation_mm_yr[cell];
    d["annual_precipitation_mm"] = s.climate.annual_precipitation_mm[cell];
    d["ice"] = s.climate.ice[cell];
    d["biome"] = static_cast<int>(s.climate.biome[cell]);
    d["biome_name"] = core::biome_name(s.climate.biome[cell]);
    d["wind_east_ms"] = s.climate.wind_east[cell];
    d["wind_north_ms"] = s.climate.wind_north[cell];
    d["area_km2"] = s.grid->area(cell) * s.params.radius_km * s.params.radius_km;
    return d;
}

namespace {
Dictionary explanation_to_dict(const core::Explanation &x);
}

Dictionary SimCore::explain(int cell) { return explanation_to_dict(runner_->explain(cell)); }

void SimCore::set_watched_cell(int cell) { runner_->set_watched_cell(cell); }

Dictionary SimCore::get_watched_explanation() const { return explanation_to_dict(held_->watched); }

namespace {
Dictionary explanation_to_dict(const core::Explanation &x) {
    Dictionary d;
    if (x.cell < 0) return d;
    auto parts = [](const std::vector<core::Contribution> &v) {
        Array a;
        for (const auto &c : v) {
            Dictionary item;
            item["name"] = String::utf8(c.name.c_str());
            item["value"] = c.value;
            a.push_back(item);
        }
        return a;
    };
    d["cell"] = x.cell;
    d["land"] = x.land;
    d["elevation_m"] = x.elevation_m;
    d["temperature_c"] = x.temperature_c;
    d["temperature_parts"] = parts(x.temperature);
    d["precipitation_mm_yr"] = x.precipitation_mm_yr;
    d["precipitation_parts"] = parts(x.precipitation);
    d["moisture_mm"] = x.moisture_mm;
    d["moisture_vs_saturation"] = x.moisture_vs_ocean;
    d["annual_temperature_c"] = x.annual_temperature_c;
    d["annual_precipitation_mm"] = x.annual_precipitation_mm;
    d["ice"] = x.ice_fraction;
    d["wind_east_ms"] = x.wind_east_ms;
    d["wind_north_ms"] = x.wind_north_ms;
    d["biome"] = x.biome;
    d["biome_name"] = core::biome_name(x.biome);
    return d;
}
}  // namespace

PackedByteArray SimCore::save_bytes() {
    const std::vector<uint8_t> bytes = runner_->save();
    PackedByteArray out;
    out.resize(static_cast<int64_t>(bytes.size()));
    if (!bytes.empty()) std::memcpy(out.ptrw(), bytes.data(), bytes.size());
    return out;
}

void SimCore::save_to_file(const String &path, const String &name, const String &saved_at, const String &previous_path) {
    core::SaveInfo info;
    info.name = name.utf8().get_data();
    info.saved_at = saved_at.utf8().get_data();
    runner_->save_to_file(path.utf8().get_data(), info, previous_path.utf8().get_data());
}

Dictionary SimCore::read_save_info(const PackedByteArray &head) {
    core::SaveInfo info;
    std::string error;
    Dictionary d;
    const bool ok = core::Simulation::read_info(head.ptr(), static_cast<size_t>(head.size()), info, error);
    d["ok"] = ok;
    d["error"] = String::utf8(error.c_str());
    if (!ok) return d;
    d["version"] = static_cast<int64_t>(info.version);
    d["name"] = String::utf8(info.name.c_str());
    d["saved_at"] = String::utf8(info.saved_at.c_str());
    d["time_years"] = info.time_years;
    d["summary"] = String::utf8(info.summary.c_str());
    return d;
}

PackedStringArray SimCore::speed_names() {
    PackedStringArray a;
    for (const char *n : core::kSpeedNames) a.push_back(n);
    return a;
}

PackedFloat64Array SimCore::speed_values() {
    PackedFloat64Array a;
    for (double v : core::kSpeeds) a.push_back(v);
    return a;
}

Array SimCore::preset_table() {
    Array axes;
    for (int a = 0; a < core::kAxisCount; ++a) {
        Dictionary axis;
        axis["id"] = String(core::axis_id(a));
        axis["name"] = String(core::axis_name(a));
        Array options;
        for (const auto &o : core::preset_options(a)) {
            Dictionary od;
            od["id"] = String::utf8(o.id.c_str());
            od["name"] = String::utf8(o.name.c_str());
            od["summary"] = String::utf8(o.summary.c_str());
            od["difficulty"] = String(core::difficulty_name(o.difficulty));
            options.push_back(od);
        }
        axis["options"] = options;
        axis["earth_like"] = core::earth_like_index(a);
        axes.push_back(axis);
    }
    return axes;
}

Dictionary SimCore::summarize_presets(const Dictionary &choice) {
    const core::DifficultySummary s = core::summarize(presets_from(choice));
    Dictionary d;
    d["text"] = String::utf8(s.text.c_str());
    d["harder_choices"] = s.harder_choices;
    d["harshest"] = String(core::difficulty_name(s.harshest));
    return d;
}

PackedStringArray SimCore::biome_names() {
    PackedStringArray a;
    for (int i = 0; i < core::kBiomeCount; ++i) a.push_back(core::biome_name(i));
    return a;
}
