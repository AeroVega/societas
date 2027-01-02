#include "sim_core.h"

#include "build_info.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include "societas/sim/digest.h"
#include "societas/sim/street_life.h"
#include "societas/sim/carved.h"
#include "societas/sim/globe_mesh.h"
#include "societas/sim/knowledge.h"
#include "societas/sim/ledger.h"
#include "societas/sim/region.h"
#include "societas/sim/ruins.h"
#include "societas/util/binary_io.h"
#include "societas/util/half.h"
#include "societas/util/parallel.h"

using namespace godot;
using namespace societas_bindings;
namespace core = societas;

namespace societas_bindings {

uint64_t compute_land_use_key(const core::LandUse &lu) {
    uint64_t key = lu.cell.size();
    for (size_t i = 0; i < lu.cell.size(); ++i) {
        const int c = lu.cell[i];
        key = key * 1000003u + static_cast<uint64_t>(c) * 131u + static_cast<uint64_t>(lu.people[i]) * 7u +
              static_cast<uint64_t>(static_cast<int64_t>(lu.other[i]));
    }
    return key;
}

bool knows_place_snap(const core::Snapshot &s, const core::Vec3 &core_dir) {
    if (!s.has_planet || !s.grid) return false;
    const int c = s.grid->cell_at(core_dir);
    if (c < 0 || c >= s.grid->cell_count()) return false;
    if (s.texture_known.size() >= static_cast<size_t>(s.grid->cell_count()))
        return s.texture_known[static_cast<size_t>(c)] > 0;
    if (static_cast<size_t>(c) < s.society.known.size() && (s.society.known[static_cast<size_t>(c)] & core::Society::kKnown))
        return true;
    return false;
}

Dictionary group_to_dict(const core::Snapshot &s, size_t idx, const core::Group &g,
                         const std::unordered_map<int, int> &missions) {
    const StateKeys &K = state_keys();
    const core::Society &so = s.society;
    const int cells = s.grid ? s.grid->cell_count() : 0;
    Dictionary e;
    e[K.id] = g.id;
    e[K.cell] = g.cell;
    e[K.direction] = g.cell >= 0 && g.cell < cells ? to_godot(s.grid->center(g.cell)) : Vector3();
    e[K.population] = g.population;
    e[K.fishing_water] = idx < s.fishing_water.size() && s.fishing_water[idx];
    e[K.on_river] = idx < s.river_homes.size() && s.river_homes[idx];
    if (g.cell >= 0 && g.cell < cells && !g.survival.mobile()) {
        Vector3 toward;
        double lowest = s.params.ocean_level_m;
        for (int j = s.grid->neighbor_begin(g.cell); j < s.grid->neighbor_end(g.cell); ++j) {
            const int neighbour = s.grid->neighbor(j);
            if (s.elevation[neighbour] > lowest) continue;
            lowest = s.elevation[neighbour];
            toward = to_godot(s.grid->center(neighbour));
        }
        if (!toward.is_zero_approx()) e["coast_direction"] = toward;
    }
    e[K.farming] = g.way == core::Way::Farming;
    e[K.way] = static_cast<int>(g.way);
    e[K.people] = g.people;
    e[K.raided_years] = g.raided_years;
    e[K.first_crop] = g.first_crop;
    // Living Resources: the crop and herd it lives by (-1: none), and every kind it holds (bits).
    e[K.crop] = static_cast<int>(g.crop);
    e[K.herd] = static_cast<int>(g.herd);
    e[K.tamed] = static_cast<int>(g.tamed);
    e[K.ills] = static_cast<int>(g.ills);  // the herd sicknesses it has come through (bits by kind)
    if (g.ills) {  // years since each last went round there (by herd kind from the first animal; 0: it goes round now)
        PackedInt32Array ago;
        for (const uint8_t a : g.ill_ago) ago.push_back(a);
        e[K.ill_ago] = ago;
    }
    // The herds it has long lived among without keeping them (bits by kind): their sicknesses would strike it lightly.
    int exposed = 0;
    for (int k = core::living::kFirstAnimal; k <= core::living::kColdHerd; ++k)
        if (!((g.tamed >> k) & 1u) && core::living::exposed(g, k)) exposed |= 1 << k;
    e[K.exposed] = exposed;
    e[K.fibre_crop] = static_cast<int>(g.fibre);  // the fibre plant it sows (-1: none)
    // How far each kind it holds is bred from its wild climate (C, below 0 for colder land), when any is.
    bool bred = false;
    for (const int16_t a : g.adapt) bred = bred || core::living::strain_shift(a) != 0.0;
    if (bred) {
        PackedFloat32Array shifts;
        for (int k = 0; k < core::living::kKinds; ++k) shifts.push_back(static_cast<float>(core::living::shift_of(g, k)));
        e[K.bred] = shifts;
    }
    e[K.stores_years] = g.population > 0.0 ? g.stores / g.population : 0.0;
    e[K.food_year] = g.food_year;
    e[K.ration_ahead] = g.ration_ahead;
    e[K.harvest_outlook] = g.harvest_outlook;
    e[K.last_harvest_ratio] = g.last_harvest_ratio;
    e[K.hunger] = g.hunger;
    e[K.hungry_seasons] = g.hungry_seasons;
    e[K.season_rain] = g.season_rain;
    e[K.season_river] = g.season_river;
    e[K.season_warm_c] = g.season_warm_c;
    e[K.food] = g.last_food.total;
    e[K.place] = String::utf8(g.place.c_str());
    e[K.problem] = g.problem;
    e[K.trouble_stage] = static_cast<int>(core::group_trouble_stage(g));
    e[K.parent] = g.parent;
    e[K.founded_years] = g.founded_years;
    e[K.above_flood] = g.above_flood();
    e[K.above_flood_years] = g.above_flood_years;
    e[K.uphill_direction] = g.uphill >= 0 && g.uphill < cells ? to_godot(s.grid->center(g.uphill)) : Vector3();
    e[K.apart_since] = g.apart_since;
    e[K.diverged_since] = g.diverged_since;
    e[K.divergence] = g.divergence;
    e[K.level] = idx < s.settlement_levels.size() ? s.settlement_levels[idx] : 2;
    // Towns and Cities: the place's own name, its roles (towns::Role bits) and, for a place grown past
    // its cell, the centres of the cells it has grown into.
    e[K.name] = String::utf8(g.name.c_str());
    e[K.roles] = static_cast<int64_t>(g.roles);
    if (g.town >= 0) {
        if (const core::Group *town = s.society.group(g.town)) {
            e["town"] = town->id;
            e["town_name"] = String::utf8(town->name.c_str());
        }
    }
    if (!g.extent.empty()) {
        PackedVector3Array cells_at;
        for (const int32_t c : g.extent)
            if (c >= 0 && c < cells) cells_at.push_back(to_godot(s.grid->center(c)));
        e[K.footprint] = cells_at;
    }
    e[K.home] = static_cast<int>(g.survival.home);
    e[K.hearth] = g.survival.fire;
    e[K.insulated] = g.survival.insulated;
    e[K.provision] = static_cast<int>(g.survival.provision);
    e[K.cache_cell] = g.survival.cache_cell;
    if (g.survival.cache_cell >= 0 && g.survival.cache_cell < cells)
        e[K.cache_direction] = to_godot(s.grid->center(g.survival.cache_cell));
    {
        // The view's mask of practices that have a look of their own: a GDScript int holds the first 63,
        // and every one a view reads is among them (the loop's bound).
        int64_t shown = 0;
        int32_t held = 0;
        for (int k = 0; k < std::min(core::culture::kPractices, 63); ++k)
            if (g.culture.use[k] >= core::culture::kShown) shown |= int64_t{1} << k;
        const core::People *gp = so.people_of(g.people);
        if (gp)
            for (int b = 0; b < core::culture::kBeliefs; ++b)
                if (gp->culture.belief[b] >= core::culture::kBeliefHeld) held |= 1 << b;
        const auto found = missions.find(g.people);
        e[K.inspire] = so.inspiration_options(g, gp, found == missions.end() ? 0 : found->second);
        e[K.council] = gp && gp->culture.coordination >= core::culture::kEldersFrom;
        e["sailing"] = gp && gp->sail_since >= 0.0;
        e[K.practices] = shown;
        e[K.stone] = g.culture.stone.any() ? 1 : 0;
        e["civics"] = static_cast<int64_t>(core::civic::seen(g, s.era_years) | core::industry::seen(g));
        e[K.beliefs] = held;
        e[K.polity] = !gp ? 0 : gp->culture.polity == core::culture::Polity::League ? 1 : static_cast<int>(gp->culture.polity);
        e[K.seat] = gp && gp->culture.polity == core::culture::Polity::Chiefs && gp->culture.seat == g.id;
    }
    return e;
}

Dictionary town_activity_to_dict(const core::Group &g) {
    const StateKeys &K = state_keys();
    Dictionary d;
    d[K.stock] = pack_goods(g.econ.stock);
    d[K.craft] = g.econ.craft;
    d[K.specialty] = g.econ.specialty;
    d[K.salt_met] = g.econ.salt_met;
    d[K.timber_met] = g.econ.timber_met;
    d[K.fiber_met] = g.econ.fiber_met;
    d[K.wool_met] = g.econ.wool_met;
    put_flow_fields(d, g.econ);
    return d;
}

}  // namespace societas_bindings

namespace {

Dictionary hardships_to_dict(const core::HardshipScores &scores, const core::HexGrid &grid) {
    Dictionary out;
    out["ease"] = scores.ease;
    out["steadiness"] = scores.steadiness;
    out["difficulty"] = scores.difficulty;
    out["years"] = scores.years;
    Array readings;
    for (int i = 0; i < core::kHardshipCount; ++i) {
        const core::HardshipReading &r = scores.readings[i];
        Dictionary entry;
        entry["id"] = core::hardship_id(i);
        entry["name"] = core::hardship_name(i);
        entry["short_name"] = core::hardship_short_name(i);
        entry["score"] = r.score;
        entry["place"] = String::utf8(r.place.c_str());
        entry["cause"] = String::utf8(r.cause.c_str());
        entry["direction"] = r.cell >= 0 ? to_godot(grid.center(r.cell)) : Vector3{};
        readings.push_back(entry);
    }
    out["readings"] = readings;
    return out;
}

constexpr int kHardshipMapWidth = 224, kHardshipMapHeight = 112;

const std::vector<int> &hardship_map_lookup(const core::HexGrid &grid) {
    static std::mutex mutex;
    static std::array<std::vector<int>, core::kHardshipSurveyLevel + 1> lookups;
    std::lock_guard<std::mutex> lock(mutex);
    auto &cells = lookups[grid.level()];
    if (!cells.empty()) return cells;
    cells.reserve(kHardshipMapWidth * kHardshipMapHeight);
    for (int y = 0; y < kHardshipMapHeight; ++y) {
        const double lat = core::kPi * (0.5 - (y + 0.5) / kHardshipMapHeight);
        for (int x = 0; x < kHardshipMapWidth; ++x) {
            const double lon = core::kTwoPi * ((x + 0.5) / kHardshipMapWidth - 0.5);
            cells.push_back(grid.cell_at({std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)}));
        }
    }
    return cells;
}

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
    ClassDB::bind_method(D_METHOD("set_earth_units", "earth"), &SimCore::set_earth_units);
    ClassDB::bind_method(D_METHOD("set_playtest", "aid", "on", "era_years"), &SimCore::set_playtest, DEFVAL(0.0));
    ClassDB::bind_method(D_METHOD("weather_frame", "delta"), &SimCore::weather_frame);
    ClassDB::bind_method(D_METHOD("weather_at", "direction"), &SimCore::weather_at);
    ClassDB::bind_method(D_METHOD("storm_track", "id"), &SimCore::storm_track);
    ClassDB::bind_method(D_METHOD("forecast_key"), &SimCore::forecast_key);
    ClassDB::bind_method(D_METHOD("forecast_layer", "request"), &SimCore::forecast_layer);
    ClassDB::bind_method(D_METHOD("forecast_words", "direction", "view", "period", "difference"), &SimCore::forecast_words);
    ClassDB::bind_method(D_METHOD("forecast_storms"), &SimCore::forecast_storms);
    ClassDB::bind_method(D_METHOD("forecast_hold", "hold"), &SimCore::forecast_hold);
    ClassDB::bind_method(D_METHOD("forecast_forget"), &SimCore::forecast_forget);
    ClassDB::bind_method(D_METHOD("beasts_near", "direction", "within_km"), &SimCore::beasts_near);
    ClassDB::bind_method(D_METHOD("beast_traces_near", "direction", "within_km"), &SimCore::beast_traces_near);
    ClassDB::bind_method(D_METHOD("beasts_everywhere"), &SimCore::beasts_everywhere);
    ClassDB::bind_method(D_METHOD("keep_clear", "centres", "radii_km"), &SimCore::keep_clear);
    ClassDB::bind_method(D_METHOD("place_beast", "kind", "direction"), &SimCore::place_beast);
    ClassDB::bind_method(D_METHOD("wonder_key"), &SimCore::wonder_key);
    ClassDB::bind_method(D_METHOD("wonder_maps", "size"), &SimCore::wonder_maps);
    ClassDB::bind_method(D_METHOD("wonder_flood", "direction"), &SimCore::wonder_flood);
    ClassDB::bind_method(D_METHOD("wonder_ties"), &SimCore::wonder_ties);
    ClassDB::bind_static_method("SimCore", D_METHOD("beast_kinds"), &SimCore::beast_kinds);
    ClassDB::bind_method(D_METHOD("set_paused", "paused"), &SimCore::set_paused);
    ClassDB::bind_method(D_METHOD("release_hold"), &SimCore::release_hold);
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
    ClassDB::bind_method(D_METHOD("run_ticks_now", "ticks"), &SimCore::run_ticks_now);
    ClassDB::bind_method(D_METHOD("latest_version"), &SimCore::latest_version);
    ClassDB::bind_method(D_METHOD("latest_preview_version"), &SimCore::latest_preview_version);
    ClassDB::bind_method(D_METHOD("fetch_preview"), &SimCore::fetch_preview);
    ClassDB::bind_method(D_METHOD("planet_requested"), &SimCore::planet_requested);
    ClassDB::bind_method(D_METHOD("fetch_snapshot"), &SimCore::fetch_snapshot);
    ClassDB::bind_method(D_METHOD("get_state"), &SimCore::get_state);
    ClassDB::bind_method(D_METHOD("get_frame_state"), &SimCore::get_frame_state);
    ClassDB::bind_method(D_METHOD("get_groups"), &SimCore::get_groups);
    ClassDB::bind_method(D_METHOD("get_group", "id"), &SimCore::get_group);
    ClassDB::bind_method(D_METHOD("get_group_exposure", "id"), &SimCore::get_group_exposure);
    ClassDB::bind_method(D_METHOD("get_street_readings", "ids"), &SimCore::get_street_readings);
    ClassDB::bind_method(D_METHOD("set_street_folk", "site", "ground_r", "routes", "actors", "now", "at_once"),
                         &SimCore::set_street_folk);
    ClassDB::bind_method(D_METHOD("step_street_folk", "mesh", "now", "planet_km", "biome", "eye", "planes", "turn_margin",
                                  "anchor"),
                         &SimCore::step_street_folk);
    ClassDB::bind_method(D_METHOD("street_folk_at", "now"), &SimCore::street_folk_at);
    ClassDB::bind_method(D_METHOD("get_trouble_groups"), &SimCore::get_trouble_groups);
    ClassDB::bind_method(D_METHOD("get_drifting_groups"), &SimCore::get_drifting_groups);
    ClassDB::bind_method(D_METHOD("get_land_use"), &SimCore::get_land_use);
    ClassDB::bind_method(D_METHOD("step_town_activity", "towns", "bounds", "meshes", "phase", "moving", "planet_km",
                                  "sea", "eye", "planes", "turn_margin", "anchor"), &SimCore::step_town_activity,
                         DEFVAL(Vector3()));
    ClassDB::bind_method(D_METHOD("get_smooth_tiles"), &SimCore::get_smooth_tiles);
    ClassDB::bind_method(D_METHOD("get_cloud_tiles"), &SimCore::get_cloud_tiles);
    ClassDB::bind_static_method("SimCore", D_METHOD("tile_reach", "verts", "middle", "want_cover"), &SimCore::tile_reach);
    ClassDB::bind_method(D_METHOD("get_groups_for_layout", "ids"), &SimCore::get_groups_for_layout);
    ClassDB::bind_method(D_METHOD("river_clearance", "dir"), &SimCore::river_clearance);
    ClassDB::bind_method(D_METHOD("river_nearest", "dir"), &SimCore::river_nearest);
    ClassDB::bind_method(D_METHOD("river_banks", "dir", "margin_km"), &SimCore::river_banks);
    ClassDB::bind_method(D_METHOD("river_covers_footprint", "corners", "margin_km"), &SimCore::river_covers_footprint);
    ClassDB::bind_method(D_METHOD("build_river_geometry", "serial", "planet_km", "cam_target", "window_km"),
                         &SimCore::build_river_geometry);
    ClassDB::bind_method(D_METHOD("survey_rivers"), &SimCore::survey_rivers);
    ClassDB::bind_method(D_METHOD("survey_ground"), &SimCore::survey_ground);
    ClassDB::bind_method(D_METHOD("find_shore", "from", "sea"), &SimCore::find_shore);
    ClassDB::bind_static_method("SimCore", D_METHOD("close_relief"), &SimCore::close_relief);
    ClassDB::bind_method(D_METHOD("waterfalls_near", "dir", "within_km"), &SimCore::waterfalls_near);
    ClassDB::bind_method(D_METHOD("dry_bed", "districts", "flow_km3"), &SimCore::dry_bed);
    ClassDB::bind_method(D_METHOD("prepare_river_gpu_window", "cam_target", "planet_km", "window_km"),
                         &SimCore::prepare_river_gpu_window);
    ClassDB::bind_method(D_METHOD("project_river_courses", "geo_serial", "passage_serial", "known_center",
                                  "known_radius_km", "exaggeration", "lift"),
                         &SimCore::project_river_courses);
    ClassDB::bind_method(D_METHOD("sync_river_passages_from_snapshot"), &SimCore::sync_river_passages_from_snapshot);
    ClassDB::bind_method(D_METHOD("get_river_ratio", "index"), &SimCore::get_river_ratio);
    ClassDB::bind_method(D_METHOD("soundscape_hearth_presence", "focus", "radius_km", "fire_active", "bearer_id"),
                         &SimCore::soundscape_hearth_presence);
    ClassDB::bind_method(D_METHOD("sync_solid_clearance", "serial", "cell_step", "mins", "sizes"),
                         &SimCore::sync_solid_clearance);
    ClassDB::bind_method(D_METHOD("sync_road_clearance", "serial", "cell_step", "mins", "sizes"),
                         &SimCore::sync_road_clearance);
    ClassDB::bind_method(D_METHOD("sync_village_people_texture", "tex"), &SimCore::sync_village_people_texture);
    ClassDB::bind_method(D_METHOD("sync_village_food_texture", "tex"), &SimCore::sync_village_food_texture);
    ClassDB::bind_method(D_METHOD("sync_river_state_texture", "tex"), &SimCore::sync_river_state_texture);
    ClassDB::bind_method(D_METHOD("prepare_trade_view", "now_years", "shown_closed_years", "known_center",
                                  "known_radius_km", "exaggeration", "lift", "close", "band", "land_serial",
                                  "grid_generation", "prev_chunk_hashes"),
                         &SimCore::prepare_trade_view, DEFVAL(PackedInt64Array()));
    ClassDB::bind_method(D_METHOD("commit_trade_view_step", "mm_landings", "mm_landings1", "mm_transfers",
                                  "mm_transfers1", "step_mask"),
                         &SimCore::commit_trade_view_step);
    ClassDB::bind_method(D_METHOD("clear_trade_view"), &SimCore::clear_trade_view);
    ClassDB::bind_method(D_METHOD("build_trade_line_chunks", "band", "planet_km", "prev_chunk_hashes"),
                         &SimCore::build_trade_line_chunks, DEFVAL(PackedInt64Array()));
    ClassDB::bind_method(D_METHOD("step_trade_traffic", "phase", "planet_km", "range_scale", "sea_r", "exaggeration",
                                  "known_center", "known_radius_km", "close", "show_dots", "has_hull0",
                                  "sea_hull_bounds", "wagon_bounds", "skiff_bounds", "cam_pos", "frustum_planes",
                                  "turn_margin", "mm_boats0", "mm_boats1", "mm_wakes", "mm_dots", "mm_wagons0",
                                  "mm_wagons1", "mm_skiffs0", "mm_skiffs1", "mm_skiff_wakes", "anchor"),
                         &SimCore::step_trade_traffic, DEFVAL(Vector3()));
    ClassDB::bind_method(D_METHOD("set_trade_pack_meshes", "mm0", "mm1", "bounds", "walkers"), &SimCore::set_trade_pack_meshes);
    ClassDB::bind_method(D_METHOD("trade_way", "route"), &SimCore::trade_way);
    ClassDB::bind_method(D_METHOD("hover_trade_route", "screen", "camera", "projection", "viewport_size",
                                  "near_plane", "px", "ray_origin", "ray_dir", "ray_angle"),
                         &SimCore::hover_trade_route);
    ClassDB::bind_method(D_METHOD("get_sea_landings"), &SimCore::get_sea_landings);
    ClassDB::bind_method(D_METHOD("get_river_crossings"), &SimCore::get_river_crossings);
    ClassDB::bind_method(D_METHOD("get_crossing_places_key"), &SimCore::get_crossing_places_key);
    ClassDB::bind_method(D_METHOD("roads_laid"), &SimCore::roads_laid);
    ClassDB::bind_method(D_METHOD("get_crossing_places", "focus", "reach_km"), &SimCore::get_crossing_places);
    ClassDB::bind_method(D_METHOD("get_trade_road_edges"), &SimCore::get_trade_road_edges);
    ClassDB::bind_method(D_METHOD("get_industry_lines"), &SimCore::get_industry_lines);
    ClassDB::bind_method(D_METHOD("build_territory_meshes", "center", "radius_km", "exaggeration", "detail", "lift",
                                  "cache_key", "palette", "outline_width_km"),
                         &SimCore::build_territory_meshes);
    ClassDB::bind_method(D_METHOD("sync_settlements_full", "mm", "cluster_tex", "known_center", "known_radius_km",
                                  "exaggeration", "close", "place_key", "look_serial", "look_people_ids",
                                  "wall_colours", "roof_colours"),
                         &SimCore::sync_settlements_full);
    ClassDB::bind_method(D_METHOD("sync_farm_layout"), &SimCore::sync_farm_layout);
    ClassDB::bind_method(D_METHOD("prepare_farm_layout", "ease"), &SimCore::prepare_farm_layout, DEFVAL(false));
    ClassDB::bind_method(D_METHOD("commit_farm_layout"), &SimCore::commit_farm_layout);
    ClassDB::bind_method(D_METHOD("fields_shown"), &SimCore::fields_shown);
    ClassDB::bind_method(D_METHOD("clouds_shown"), &SimCore::clouds_shown);
    ClassDB::bind_method(D_METHOD("snow_shown"), &SimCore::snow_shown);
    ClassDB::bind_method(D_METHOD("sync_land_sites", "land_serial", "river_moves"), &SimCore::sync_land_sites);
    ClassDB::bind_method(D_METHOD("prefetch_land_sites"), &SimCore::prefetch_land_sites);
    ClassDB::bind_method(D_METHOD("prepare_land_sites", "land_serial", "river_moves"), &SimCore::prepare_land_sites);
    ClassDB::bind_method(D_METHOD("commit_land_sites"), &SimCore::commit_land_sites);
    ClassDB::bind_method(D_METHOD("get_label_candidates", "cached_key", "known_center", "known_radius_km",
                                  "exaggeration", "close"),
                         &SimCore::get_label_candidates);
    ClassDB::bind_method(D_METHOD("land_people_at", "dir"), &SimCore::land_people_at);
    ClassDB::bind_method(D_METHOD("clear_village_sites"), &SimCore::clear_village_sites);
    ClassDB::bind_method(D_METHOD("outlying_places", "group_id"), &SimCore::outlying_places);
    ClassDB::bind_method(D_METHOD("town_plan", "group_id", "k"), &SimCore::town_plan);
    ClassDB::bind_method(D_METHOD("set_place_layout_cancelled", "stop"), &SimCore::set_place_layout_cancelled);
    ClassDB::bind_method(D_METHOD("place_layout_cancelled"), &SimCore::place_layout_cancelled);
    ClassDB::bind_method(D_METHOD("lay_out_places", "group_ids"), &SimCore::lay_out_places);
    ClassDB::bind_method(D_METHOD("near_places", "focus", "range_km"), &SimCore::near_places);
    ClassDB::bind_method(D_METHOD("place_on_ground", "dir"), &SimCore::place_on_ground);
    ClassDB::bind_method(D_METHOD("town_ground_serial"), &SimCore::town_ground_serial);
    ClassDB::bind_method(D_METHOD("nearest_settlement_on_screen", "screen", "camera", "projection", "viewport_size",
                                  "near_plane", "max_px"),
                         &SimCore::nearest_settlement_on_screen);
    ClassDB::bind_static_method("SimCore", D_METHOD("nearest_point_on_screen", "points", "screen", "camera",
                                                     "projection", "viewport_size", "near_plane", "max_px"),
                                &SimCore::nearest_point_on_screen);
    ClassDB::bind_method(D_METHOD("continent_map_image_with_villages", "center", "half_span_km", "px",
                                  "people_colours", "tint"),
                         &SimCore::continent_map_image_with_villages);
    ClassDB::bind_method(D_METHOD("places_reset_diff"), &SimCore::places_reset_diff);
    ClassDB::bind_method(D_METHOD("places_diff", "geo_key", "focus", "range_km"), &SimCore::places_diff);
    ClassDB::bind_method(D_METHOD("upload_place_multimesh", "mm", "buffers", "offsets"), &SimCore::upload_place_multimesh,
                         DEFVAL(PackedVector3Array()));
    ClassDB::bind_static_method("SimCore", D_METHOD("offset_instances", "buffer", "offset"), &SimCore::offset_instances);
    ClassDB::bind_static_method("SimCore", D_METHOD("merge_road_meshes", "geos", "offsets"), &SimCore::merge_road_meshes);
    ClassDB::bind_method(D_METHOD("sync_place_chunk_index", "key_tier_bits", "chunk_ids", "centres", "radii",
                                  "tier_masks", "flags", "chunk_key_starts", "chunk_keys"),
                         &SimCore::sync_place_chunk_index);
    ClassDB::bind_method(D_METHOD("reset_place_band_sigs", "clear_all"), &SimCore::reset_place_band_sigs,
                         DEFVAL(false));
    ClassDB::bind_method(D_METHOD("assign_place_bands", "planes", "eye", "turn_margin", "planet_km", "limits_km",
                                  "lod0_in_km", "lod0_out_km", "lod1_min_km", "near_road_km", "force", "initial"),
                         &SimCore::assign_place_bands);
    ClassDB::bind_method(D_METHOD("build_far_road_mesh", "planet_km"), &SimCore::build_far_road_mesh);
    ClassDB::bind_method(D_METHOD("build_far_road_buckets", "planet_km", "bucket_count"),
                         &SimCore::build_far_road_buckets);
    ClassDB::bind_method(D_METHOD("ruin_placement", "mark_dir", "mark_cell", "rank", "extent", "rot", "toward_dir",
                                  "planet_km", "place_scale", "compute_way", "near_limit", "road_limit",
                                  "known_center", "known_radius_km", "exaggeration"),
                         &SimCore::ruin_placement);
    ClassDB::bind_method(D_METHOD("scenery_fit_tile", "known_center", "known_radius_km", "exaggeration", "sea_m",
                                  "dry_min_m", "planet_km", "ordered_keys", "bound_pos", "bound_size", "broad_flags",
                                  "reeds_flags", "items_in", "anchor"),
                         &SimCore::scenery_fit_tile);
    ClassDB::bind_method(D_METHOD("scenery_filter_clearances", "tile_bounds", "keys", "bound_pos", "bound_size",
                                  "items_in", "anchor"),
                         &SimCore::scenery_filter_clearances);
    ClassDB::bind_method(D_METHOD("build_map_glyphs", "level", "center", "rho", "planet_km"),
                         &SimCore::build_map_glyphs);
    ClassDB::bind_method(D_METHOD("get_history"), &SimCore::get_history);
    ClassDB::bind_method(D_METHOD("shape", "tool", "order"), &SimCore::shape);
    ClassDB::bind_method(D_METHOD("shape_path", "tool", "points", "half_km", "amount_m"), &SimCore::shape_path);
    ClassDB::bind_method(D_METHOD("drainage_preview", "request"), &SimCore::drainage_preview);
    ClassDB::bind_method(D_METHOD("get_craft"), &SimCore::get_craft);
    ClassDB::bind_method(D_METHOD("plan_impact", "order"), &SimCore::plan_impact);
    ClassDB::bind_method(D_METHOD("volcanic_setting", "direction"), &SimCore::volcanic_setting);
    ClassDB::bind_method(D_METHOD("ground_height_m", "direction"), &SimCore::ground_height_m);
    ClassDB::bind_method(D_METHOD("set_wildlife_models", "models"), &SimCore::set_wildlife_models);
    ClassDB::bind_method(D_METHOD("step_wildlife", "dt", "eye", "target", "planes", "pixels", "reach", "most", "anchor", "exaggeration", "sun",
                                  "of_year", "sites", "site_groups", "site_km"), &SimCore::step_wildlife);
    ClassDB::bind_method(D_METHOD("clear_wildlife"), &SimCore::clear_wildlife);
    ClassDB::bind_method(D_METHOD("wildlife_shown"), &SimCore::wildlife_shown);
    ClassDB::bind_method(D_METHOD("wildlife_index", "species"), &SimCore::wildlife_index);
    ClassDB::bind_method(D_METHOD("wildlife_spot", "species", "direction", "exaggeration"), &SimCore::wildlife_spot);
    ClassDB::bind_method(D_METHOD("wildlife_range", "species", "most"), &SimCore::wildlife_range);
    ClassDB::bind_method(D_METHOD("wildlife_near", "species", "direction", "most"), &SimCore::wildlife_near);
    ClassDB::bind_method(D_METHOD("wildlife_kinds"), &SimCore::wildlife_kinds);
    ClassDB::bind_method(D_METHOD("wildlife_at", "direction"), &SimCore::wildlife_at);
    ClassDB::bind_method(D_METHOD("wildlife_kept", "group"), &SimCore::wildlife_kept);
    ClassDB::bind_method(D_METHOD("wildlife_lore", "people"), &SimCore::wildlife_lore);
    ClassDB::bind_method(D_METHOD("wildlife_info", "species"), &SimCore::wildlife_info);
    ClassDB::bind_method(D_METHOD("water_at", "direction"), &SimCore::water_at);
    ClassDB::bind_static_method("SimCore", D_METHOD("shaping_rules"), &SimCore::shaping_rules);
    ClassDB::bind_method(D_METHOD("marks_image"), &SimCore::marks_image);
    ClassDB::bind_method(D_METHOD("relief_chart"), &SimCore::relief_chart);
    ClassDB::bind_method(D_METHOD("forget_relief_chart"), &SimCore::forget_relief_chart);
    ClassDB::bind_method(D_METHOD("worn_land_image"), &SimCore::worn_land_image);
    ClassDB::bind_static_method("SimCore", D_METHOD("paint_noise_slices"), &SimCore::paint_noise_slices);
    ClassDB::bind_method(D_METHOD("tile_revisions", "keys"), &SimCore::tile_revisions);
    ClassDB::bind_method(D_METHOD("flow_lines", "kind", "spacing_km", "height"), &SimCore::flow_lines);
    ClassDB::bind_method(D_METHOD("get_texture_a"), &SimCore::get_texture_a);
    ClassDB::bind_method(D_METHOD("get_texture_b"), &SimCore::get_texture_b);
    ClassDB::bind_method(D_METHOD("get_texture_c"), &SimCore::get_texture_c);
    ClassDB::bind_method(D_METHOD("get_texture_d"), &SimCore::get_texture_d);
    ClassDB::bind_method(D_METHOD("get_texture_e"), &SimCore::get_texture_e);
    ClassDB::bind_method(D_METHOD("get_texture_e_key"), &SimCore::get_texture_e_key);
    ClassDB::bind_method(D_METHOD("get_texture_ad_key"), &SimCore::get_texture_ad_key);
    ClassDB::bind_method(D_METHOD("get_texture_c_key"), &SimCore::get_texture_c_key);
    ClassDB::bind_method(D_METHOD("get_smooth_mesh_arrays"), &SimCore::get_smooth_mesh_arrays);
    ClassDB::bind_method(D_METHOD("get_map_lookup", "width", "height"), &SimCore::get_map_lookup);
    ClassDB::bind_method(D_METHOD("get_texture_width"), &SimCore::get_texture_width);
    ClassDB::bind_method(D_METHOD("get_texture_height"), &SimCore::get_texture_height);
    ClassDB::bind_method(D_METHOD("get_mesh_arrays"), &SimCore::get_mesh_arrays);
    ClassDB::bind_method(D_METHOD("cell_at", "direction"), &SimCore::cell_at);
    ClassDB::bind_method(D_METHOD("cell_info", "cell"), &SimCore::cell_info);
    ClassDB::bind_method(D_METHOD("map_samples", "directions", "with_height"), &SimCore::map_samples, DEFVAL(true));
    ClassDB::bind_method(D_METHOD("cell_center", "cell"), &SimCore::cell_center);
    ClassDB::bind_method(D_METHOD("explain", "cell"), &SimCore::explain);
    ClassDB::bind_method(D_METHOD("set_watched_cell", "cell"), &SimCore::set_watched_cell);
    ClassDB::bind_method(D_METHOD("get_watched_explanation"), &SimCore::get_watched_explanation);
    ClassDB::bind_method(D_METHOD("save_bytes"), &SimCore::save_bytes);
    ClassDB::bind_method(D_METHOD("keep_safe_point", "path", "name"), &SimCore::keep_safe_point);
    ClassDB::bind_method(D_METHOD("save_to_file", "path", "name", "saved_at", "previous_path"), &SimCore::save_to_file);
    ClassDB::bind_static_method("SimCore", D_METHOD("read_save_info", "head"), &SimCore::read_save_info);
    ClassDB::bind_static_method("SimCore", D_METHOD("speed_names"), &SimCore::speed_names);
    ClassDB::bind_static_method("SimCore", D_METHOD("biome_names"), &SimCore::biome_names);
    ClassDB::bind_static_method("SimCore", D_METHOD("speed_values"), &SimCore::speed_values);
    ClassDB::bind_static_method("SimCore", D_METHOD("preset_table"), &SimCore::preset_table);
    ClassDB::bind_static_method("SimCore", D_METHOD("summarize_presets", "choice"), &SimCore::summarize_presets);
    ClassDB::bind_method(D_METHOD("commit"), &SimCore::commit);
    ClassDB::bind_method(D_METHOD("begin_ages"), &SimCore::begin_ages);
    ClassDB::bind_method(D_METHOD("advance_age", "stage", "to_the_end"), &SimCore::advance_age, DEFVAL(false));
    ClassDB::bind_method(D_METHOD("restore_age"), &SimCore::restore_age);
    ClassDB::bind_method(D_METHOD("get_texture_survival"), &SimCore::get_texture_survival);
    ClassDB::bind_method(D_METHOD("get_texture_survival_key"), &SimCore::get_texture_survival_key);
    ClassDB::bind_method(D_METHOD("herd_passage", "change"), &SimCore::herd_passage);
    ClassDB::bind_method(D_METHOD("glaciation", "cross"), &SimCore::glaciation);
    ClassDB::bind_method(D_METHOD("choose_refuge", "kind"), &SimCore::choose_refuge);
    ClassDB::bind_method(D_METHOD("name_species", "name"), &SimCore::name_species);
    ClassDB::bind_method(D_METHOD("rain", "direction", "turn"), &SimCore::rain, DEFVAL(0));
    ClassDB::bind_method(D_METHOD("preview_commit"), &SimCore::preview_commit);
    ClassDB::bind_method(D_METHOD("choose_start", "direction"), &SimCore::choose_start);
    ClassDB::bind_method(D_METHOD("start_reading", "direction"), &SimCore::start_reading);
    ClassDB::bind_method(D_METHOD("start_suggestion"), &SimCore::start_suggestion);
    ClassDB::bind_method(D_METHOD("start_floor_map", "width", "height"), &SimCore::start_floor_map);
    ClassDB::bind_method(D_METHOD("hardship_area", "direction"), &SimCore::hardship_area);
    ClassDB::bind_method(D_METHOD("hardship_maps"), &SimCore::hardship_maps);
    ClassDB::bind_method(D_METHOD("hardship_change_map", "layer"), &SimCore::hardship_change_map);
    ClassDB::bind_static_method("SimCore", D_METHOD("hardship_presets"), &SimCore::hardship_presets);
    ClassDB::bind_static_method("SimCore", D_METHOD("hardship_time_range"), &SimCore::hardship_time_range);
    ClassDB::bind_method(D_METHOD("get_texture_f"), &SimCore::get_texture_f);
    ClassDB::bind_method(D_METHOD("get_texture_f_key"), &SimCore::get_texture_f_key);
    ClassDB::bind_static_method("SimCore", D_METHOD("society_rules"), &SimCore::society_rules);
    ClassDB::bind_static_method("SimCore", D_METHOD("ledger_rules"), &SimCore::ledger_rules);
    ClassDB::bind_method(D_METHOD("clear_skies", "direction", "turn"), &SimCore::clear_skies, DEFVAL(0));
    ClassDB::bind_method(D_METHOD("set_attention", "level"), &SimCore::set_attention);
    ClassDB::bind_method(D_METHOD("set_news_override", "kind", "mode"), &SimCore::set_news_override);
    ClassDB::bind_method(D_METHOD("run_to_event"), &SimCore::run_to_event);
    ClassDB::bind_method(D_METHOD("run_until", "goal"), &SimCore::run_until);
    ClassDB::bind_method(D_METHOD("set_tool_preview", "tool", "direction", "turn"), &SimCore::set_tool_preview, DEFVAL(0));
    ClassDB::bind_method(D_METHOD("move_river", "direction"), &SimCore::move_river);
    ClassDB::bind_method(D_METHOD("shape_land", "direction", "raise", "step_m", "rings"), &SimCore::shape_land, DEFVAL(0));
    ClassDB::bind_method(D_METHOD("choose_mode", "mode"), &SimCore::choose_mode);
    ClassDB::bind_method(D_METHOD("edit_resource", "kind", "good", "add", "direction", "rings", "amount", "group", "quoted_cost",
                                  "quoted_edits"),
                         &SimCore::edit_resource, DEFVAL(-1.0), DEFVAL(-1));
    ClassDB::bind_method(D_METHOD("food_advice", "group"), &SimCore::food_advice);
    ClassDB::bind_method(D_METHOD("generation_jump", "start", "years"), &SimCore::generation_jump, DEFVAL(0.0));
    ClassDB::bind_method(D_METHOD("jump_progress"), &SimCore::jump_progress);
    ClassDB::bind_method(D_METHOD("resource_site", "direction", "rings"), &SimCore::resource_site);
    ClassDB::bind_method(D_METHOD("get_salt_reading", "group"), &SimCore::get_salt_reading);
    ClassDB::bind_method(D_METHOD("route_story", "a", "b"), &SimCore::route_story);
    ClassDB::bind_method(D_METHOD("plan_resource", "kind", "good", "add", "direction", "rings", "amount", "group"),
                         &SimCore::plan_resource);
    ClassDB::bind_method(D_METHOD("light_flame", "group", "pass"), &SimCore::light_flame);
    ClassDB::bind_method(D_METHOD("third_path", "forecast", "site", "place"), &SimCore::third_path);
    ClassDB::bind_method(D_METHOD("flame_year"), &SimCore::flame_year);
    ClassDB::bind_static_method("SimCore", D_METHOD("flame_futures", "bytes", "group"), &SimCore::flame_futures);
    ClassDB::bind_method(D_METHOD("first_gift"), &SimCore::first_gift);
    ClassDB::bind_method(D_METHOD("get_branches"), &SimCore::get_branches);
    ClassDB::bind_method(D_METHOD("next_season"), &SimCore::next_season);
    ClassDB::bind_method(D_METHOD("climate", "tool", "direction", "turn"), &SimCore::climate);
    ClassDB::bind_method(D_METHOD("inspire", "group", "choice"), &SimCore::inspire);
    ClassDB::bind_method(D_METHOD("hold_peace_council", "war_record"), &SimCore::hold_peace_council);
    ClassDB::bind_method(D_METHOD("inspire_goal", "group", "choice"), &SimCore::inspire_goal);
    ClassDB::bind_method(D_METHOD("peace_council_goal", "war_record"), &SimCore::peace_council_goal);
    ClassDB::bind_method(D_METHOD("accept_challenge", "id"), &SimCore::accept_challenge);
    ClassDB::bind_method(D_METHOD("observe_challenge", "cell"), &SimCore::observe_challenge);
    ClassDB::bind_method(D_METHOD("make_promise", "choice"), &SimCore::make_promise);
    ClassDB::bind_method(D_METHOD("reveal_salt", "direction"), &SimCore::reveal_salt);
    ClassDB::bind_method(D_METHOD("edit_plates", "edit", "from", "to", "rate_mm"), &SimCore::edit_plates);
    ClassDB::bind_method(D_METHOD("ease_ground", "direction"), &SimCore::ease_ground);
    ClassDB::bind_method(D_METHOD("use_power", "tool", "direction", "open"), &SimCore::use_power, DEFVAL(true));
    ClassDB::bind_method(D_METHOD("plate_map", "width", "height"), &SimCore::plate_map);
    ClassDB::bind_method(D_METHOD("knowledge_map", "knowledge", "width", "height"), &SimCore::knowledge_map);
    ClassDB::bind_method(D_METHOD("knowledge_info"), &SimCore::knowledge_info);
    ClassDB::bind_method(D_METHOD("society_map", "view", "width", "height"), &SimCore::society_map);
    ClassDB::bind_method(D_METHOD("ledger_book"), &SimCore::ledger_book);
    ClassDB::bind_method(D_METHOD("follow", "kind", "id", "on"), &SimCore::follow);
    ClassDB::bind_method(D_METHOD("plate_info"), &SimCore::plate_info);
    ClassDB::bind_method(D_METHOD("ground_at", "direction"), &SimCore::ground_at);
    ClassDB::bind_static_method("SimCore", D_METHOD("plate_rules"), &SimCore::plate_rules);
    ClassDB::bind_method(D_METHOD("set_shape_preview", "raise", "step_m", "rings"), &SimCore::set_shape_preview, DEFVAL(0));
    ClassDB::bind_method(D_METHOD("rename_people", "people", "name"), &SimCore::rename_people);
    ClassDB::bind_method(D_METHOD("rename", "kind", "id", "where", "name"), &SimCore::rename);
    ClassDB::bind_method(D_METHOD("region_at", "direction"), &SimCore::region_at);
    ClassDB::bind_method(D_METHOD("get_voices"), &SimCore::get_voices);
    ClassDB::bind_method(D_METHOD("get_recurring_voices", "with_history", "cell", "role"), &SimCore::get_recurring_voices, DEFVAL(false), DEFVAL(-1), DEFVAL(-1));
    ClassDB::bind_method(D_METHOD("get_recurring_markers", "center", "radius", "focus", "limit"), &SimCore::get_recurring_markers);
    ClassDB::bind_method(D_METHOD("get_texture_g"), &SimCore::get_texture_g);
    ClassDB::bind_method(D_METHOD("get_texture_g_key"), &SimCore::get_texture_g_key);
    ClassDB::bind_method(D_METHOD("get_texture_h"), &SimCore::get_texture_h);
    ClassDB::bind_method(D_METHOD("get_texture_h_key"), &SimCore::get_texture_h_key);
    ClassDB::bind_method(D_METHOD("sync_gpu_textures", "tex_a", "tex_b", "tex_c", "tex_d", "tex_e", "tex_f", "mask"),
                         &SimCore::sync_gpu_textures);
    ClassDB::bind_method(D_METHOD("sync_gpu_texture_g", "tex_g"), &SimCore::sync_gpu_texture_g);
    ClassDB::bind_method(D_METHOD("sync_gpu_texture_h", "tex_h"), &SimCore::sync_gpu_texture_h);
    ClassDB::bind_method(D_METHOD("get_texture_known"), &SimCore::get_texture_known);
    ClassDB::bind_method(D_METHOD("get_texture_known_key"), &SimCore::get_texture_known_key);
    ClassDB::bind_method(D_METHOD("sync_gpu_texture_known", "tex_known"), &SimCore::sync_gpu_texture_known);
    ClassDB::bind_method(D_METHOD("get_texture_lake"), &SimCore::get_texture_lake);
    ClassDB::bind_method(D_METHOD("get_texture_lake_key"), &SimCore::get_texture_lake_key);
    ClassDB::bind_method(D_METHOD("sync_gpu_texture_lake", "tex_lake"), &SimCore::sync_gpu_texture_lake);
    ClassDB::bind_method(D_METHOD("get_rivers"), &SimCore::get_rivers);
    ClassDB::bind_method(D_METHOD("get_weather_traces"), &SimCore::get_weather_traces);
    ClassDB::bind_method(D_METHOD("get_record"), &SimCore::get_record);
    ClassDB::bind_method(D_METHOD("get_chronicle", "query"), &SimCore::get_chronicle);
    ClassDB::bind_method(D_METHOD("get_record_story", "id"), &SimCore::get_record_story);
    ClassDB::bind_method(D_METHOD("get_news_feed"), &SimCore::get_news_feed);
    ClassDB::bind_method(D_METHOD("get_scores"), &SimCore::get_scores);
    ClassDB::bind_method(D_METHOD("get_dawn_view", "near", "since", "most"), &SimCore::get_dawn_view, DEFVAL(-1.0), DEFVAL(8));
    ClassDB::bind_method(D_METHOD("get_trade_routes", "min_carried", "with_closed"), &SimCore::get_trade_routes, DEFVAL(0.0), DEFVAL(true));
    ClassDB::bind_method(D_METHOD("get_trade_manifest", "id"), &SimCore::get_trade_manifest);
    ClassDB::bind_method(D_METHOD("get_reserve_charter", "id"), &SimCore::get_reserve_charter);
    ClassDB::bind_method(D_METHOD("get_acumen_project", "group", "kind"), &SimCore::get_acumen_project);
    ClassDB::bind_method(D_METHOD("get_census"), &SimCore::get_census);
    ClassDB::bind_method(D_METHOD("get_atlas"), &SimCore::get_atlas);
    ClassDB::bind_method(D_METHOD("get_historical_atlas_index"), &SimCore::get_historical_atlas_index);
    ClassDB::bind_method(D_METHOD("get_historical_atlas_subject", "kind", "id"), &SimCore::get_historical_atlas_subject);
    ClassDB::bind_method(D_METHOD("get_economy", "group"), &SimCore::get_economy);
    ClassDB::bind_method(D_METHOD("get_town_activity"), &SimCore::get_town_activity);
    ClassDB::bind_method(D_METHOD("get_culture", "people"), &SimCore::get_culture);
    ClassDB::bind_method(D_METHOD("get_place_ways", "group"), &SimCore::get_place_ways);
    ClassDB::bind_method(D_METHOD("get_way_story", "group", "practice", "annal_id"), &SimCore::get_way_story, DEFVAL(-1));
    ClassDB::bind_method(D_METHOD("get_trade_view", "now_years", "shown_closed_years"), &SimCore::get_trade_view);
    ClassDB::bind_method(D_METHOD("land_samples", "center", "radius_km", "directions", "exaggeration"),
                         &SimCore::land_samples);
    ClassDB::bind_method(D_METHOD("ground_gaps", "xforms", "offsets", "anchors", "locals", "exaggeration"), &SimCore::ground_gaps);
    ClassDB::bind_method(D_METHOD("set_placement_audit", "on"), &SimCore::set_placement_audit);
    ClassDB::bind_method(D_METHOD("placement_rounding", "center", "radius_km", "directions", "lifts", "origins", "anchors",
                                  "exaggeration"),
                         &SimCore::placement_rounding);
    ClassDB::bind_method(D_METHOD("surface_points", "center", "radius_km", "directions", "exaggeration", "detail", "lift", "clamp_sea"),
                         &SimCore::surface_points, DEFVAL(0.0), DEFVAL(true));
    ClassDB::bind_method(D_METHOD("drawn_heights", "directions"), &SimCore::drawn_heights);
    ClassDB::bind_method(D_METHOD("knows_place", "dir"), &SimCore::knows_place);
    ClassDB::bind_method(D_METHOD("known_detail_at", "dir"), &SimCore::known_detail_at);
    ClassDB::bind_method(D_METHOD("nearest_known_place", "dir"), &SimCore::nearest_known_place);
    ClassDB::bind_method(D_METHOD("tile_terrain_state", "face", "level", "tx", "ty"), &SimCore::tile_terrain_state);
    ClassDB::bind_method(D_METHOD("select_terrain_tiles", "cam_pos", "cam_dist", "frustum_planes", "use_frustum",
                                  "split_factor", "disp_margin"),
                         &SimCore::select_terrain_tiles);
    ClassDB::bind_method(D_METHOD("basin_map"), &SimCore::basin_map);
    ClassDB::bind_method(D_METHOD("surface_cut", "roots", "resident", "target", "distance"), &SimCore::surface_cut);
    ClassDB::bind_method(D_METHOD("discard_terrain_tile", "key"), &SimCore::discard_terrain_tile);
    ClassDB::bind_method(D_METHOD("surface_hit", "origin", "offset", "ray", "exaggeration", "limit"), &SimCore::surface_hit);
    ClassDB::bind_method(D_METHOD("build_terrain_tile_arrays", "face", "level", "tx", "ty", "side", "exaggeration"),
                         &SimCore::build_terrain_tile_arrays);
    ClassDB::bind_method(D_METHOD("get_terrain_tile_indices", "side", "stitch_mask"),
                         &SimCore::get_terrain_tile_indices);
    ClassDB::bind_method(D_METHOD("commit_terrain_tiles", "faces", "levels", "txs", "tys", "revisions"),
                         &SimCore::commit_terrain_tiles, DEFVAL(PackedInt64Array()));
    ClassDB::bind_method(D_METHOD("clear_terrain_tiles"), &SimCore::clear_terrain_tiles);
    ClassDB::bind_static_method("SimCore", D_METHOD("spheres_in_view", "planes", "eye", "turn_margin", "centres", "radii"),
                                &SimCore::spheres_in_view);
    ClassDB::bind_static_method("SimCore", D_METHOD("build_info"), &SimCore::build_info);
}

SimCore::SimCore() : runner_(std::make_unique<core::SimRunner>()) {
    static const bool worn = [] {
        const PackedByteArray b = FileAccess::get_file_as_bytes("res://assets/terrain/worn_land.bin");
        return core::WornLand::use(b.ptr(), static_cast<size_t>(b.size()));
    }();
    if (!worn) UtilityFunctions::push_error("assets/terrain/worn_land.bin is missing or damaged: the land is drawn without its valleys");
    held_ = runner_->latest();
    held_preview_ = runner_->latest_preview();
}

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
    if (config.has("hold")) cfg.hold = config["hold"];
    runner_->new_planet(cfg);
}

void SimCore::release_hold() { runner_->release(); }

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
void SimCore::set_earth_units(bool earth) { runner_->push(core::Command::set_earth_units(earth)); }
void SimCore::set_playtest(int aid, bool on, double era_years) {
    runner_->push(core::Command::playtest(static_cast<core::PlaytestAid>(aid), on, era_years));
}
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
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::MoonImpact m = core::design_moon(mass, distance, snap->escape_velocity_kms);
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
    if (kind < 1 || kind == 3 || kind > core::kLastActKind) return;  // the moon goes through moon_impact
    runner_->push(core::Command::make_act(kind, core::normalize(to_core(direction))));
}

void SimCore::undo() { runner_->push(core::Command::of(core::CommandType::Undo)); }
void SimCore::redo() { runner_->push(core::Command::of(core::CommandType::Redo)); }

void SimCore::herd_passage(int change) {
    auto command = core::Command::of(core::CommandType::HerdPassage);
    command.act = change;
    runner_->push(command);
}

void SimCore::glaciation(bool cross) {
    auto command = core::Command::of(core::CommandType::Glaciation);
    command.act = cross ? 1 : 0;
    runner_->push(command);
}
void SimCore::choose_refuge(int kind) {
    auto command = core::Command::of(core::CommandType::Refuge);
    command.act = kind;
    runner_->push(command);
}
void SimCore::commit() { runner_->push(core::Command::of(core::CommandType::Commit)); }
void SimCore::name_species(const String &name) {
    runner_->push(core::Command::name_species(name.utf8().get_data()));
}
void SimCore::rain(const Vector3 &direction, int turn) { runner_->push(core::Command::rain(core::normalize(to_core(direction)), turn)); }
void SimCore::clear_skies(const Vector3 &direction, int turn) {
    runner_->push(core::Command::clear_skies(core::normalize(to_core(direction)), turn));
}
void SimCore::set_attention(int level) { runner_->push(core::Command::set_attention(level)); }
void SimCore::set_news_override(int kind, int mode) { runner_->push(core::Command::news_override(kind, mode)); }
void SimCore::run_to_event() { runner_->push(core::Command::of(core::CommandType::RunToEvent)); }
void SimCore::run_until(int goal) { runner_->push(core::Command::run_until(goal)); }
void SimCore::set_tool_preview(int tool, const Vector3 &direction, int turn) {
    runner_->set_preview(tool, direction.length() > 1e-9 ? core::normalize(to_core(direction)) : core::Vec3{0.0, 0.0, 1.0}, turn);
}

void SimCore::move_river(const Vector3 &direction) {
    runner_->push(core::Command::move_river(core::normalize(to_core(direction))));
}

void SimCore::shape_land(const Vector3 &direction, bool raise, double step_m, int rings) {
    runner_->push(core::Command::shape_land(core::normalize(to_core(direction)), raise, step_m, rings));
}

void SimCore::choose_mode(int mode) { runner_->push(core::Command::choose_mode(mode)); }

void SimCore::edit_resource(int kind, int good, bool add, const Vector3 &direction, int rings, double amount, int group,
                            double quoted_cost, int quoted_edits) {
    if (!direction.is_finite() || direction.length_squared() == 0.0) return;
    runner_->push(core::Command::edit_resource(kind, good, add, core::normalize(to_core(direction)), rings, amount, group,
                                               quoted_cost, quoted_edits));
}

void SimCore::generation_jump(bool start, double years) { runner_->push(core::Command::generation_jump(start, years)); }

Dictionary SimCore::jump_progress() const {
    const core::SimRunner::JumpProgress p = runner_->jump_progress();
    Dictionary d;
    d["serial"] = static_cast<int64_t>(p.serial);
    d["planet_serial"] = static_cast<int64_t>(p.planet_serial);
    d["running"] = p.running;
    d["era_years"] = p.era_years;
    d["from"] = p.from_years;
    d["to"] = p.to_years;
    d["years"] = p.running ? (p.to_years - p.from_years) : core::modes::kJumpYears;
    d["population"] = p.population;
    d["group_count"] = p.group_count;
    d["years_per_second"] = p.years_per_second;
    d["elapsed_seconds"] = p.elapsed_seconds;
    return d;
}

namespace {

Dictionary resource_plan_to_dict(const core::ResourcePlan &p, const core::HexGrid *grid) {
    Dictionary d;
    d["valid"] = p.valid;
    d["reason"] = String::utf8(p.reason.c_str());
    d["kind"] = static_cast<int>(p.kind);
    d["good"] = p.good;
    d["add"] = p.add;
    d["cell"] = p.cell;
    d["direction"] = to_godot(p.center);
    d["rings"] = p.rings;
    d["amount"] = p.amount;
    d["group"] = p.group;
    d["cost"] = p.cost;
    d["affordable"] = p.affordable;
    d["name"] = String::utf8(p.name.c_str());
    d["before"] = String::utf8(p.before.c_str());
    d["after"] = String::utf8(p.after.c_str());
    d["summary"] = String::utf8(p.summary.c_str());
    d["goal"] = String::utf8(p.goal.c_str());
    d["caveat"] = String::utf8(p.caveat.c_str());
    d["has_food"] = p.has_food;
    if (p.has_food) {
        d["food_group"] = p.food_group;
        d["food_before"] = p.food_before;
        d["food_after"] = p.food_after;
        d["feeds_before"] = p.feeds_before;
        d["feeds_after"] = p.feeds_after;
        d["hands"] = p.hands;
        d["when"] = String::utf8(p.when.c_str());
        d["forecast"] = String::utf8(p.forecast.c_str());
    }
    PackedVector3Array cells;
    if (grid)
        for (int32_t c : p.cells)
            if (c >= 0 && c < grid->cell_count()) cells.push_back(to_godot(grid->center(c)));
    d["cells"] = cells;
    Array affected;
    for (const auto &a : p.affected) {
        Dictionary e;
        e["group"] = a.group;
        e["place"] = String::utf8(a.place.c_str());
        e["people"] = a.people;
        e["how"] = String::utf8(a.how.c_str());
        e["loses"] = a.loses;
        e["maybe"] = a.maybe;
        affected.push_back(e);
    }
    d["affected"] = affected;
    if (p.kind == core::ResourceKind::Salt) {
        Array access;
        for (const auto &a : p.salt_access) {
            Dictionary row;
            row["group"] = a.group;
            row["place"] = String::utf8(a.place.c_str());
            row["before"] = a.before;
            row["after"] = a.after;
            access.push_back(row);
        }
        d["salt_access"] = access;
    }
    return d;
}

Dictionary goal_to_dict(const core::Watch &w) {
    Dictionary d;
    d["goal"] = String::utf8(w.goal.c_str());
    d["caveat"] = String::utf8(w.caveat.c_str());
    return d;
}

}  // namespace

Dictionary SimCore::plan_resource(int kind, int good, bool add, const Vector3 &direction, int rings, double amount, int group) {
    if (!direction.is_finite() || direction.length_squared() == 0.0) return {};
    const core::ResourcePlan p = runner_->plan_resource(kind, good, add, to_core(direction), rings, amount, group);
    const auto snap = held_;
    return resource_plan_to_dict(p, snap && snap->grid ? snap->grid.get() : nullptr);
}

Dictionary SimCore::food_advice(int group) {
    const core::FoodAdvice a = runner_->food_advice(group);
    Dictionary d;
    d["valid"] = a.valid;
    if (!a.valid) return d;
    d["group"] = a.group;
    d["place"] = String::utf8(a.place.c_str());
    d["people"] = a.people;
    d["stored"] = a.stored;
    d["ahead"] = a.ahead;
    d["rain_gain"] = a.rain_gain;
    d["rain_cost"] = a.rain_cost;
    d["rain_affordable"] = a.rain_affordable;
    d["rain_helps"] = a.rain_helps;
    d["say"] = String::utf8(a.say.c_str());
    if (a.has_other) d["other"] = resource_plan_to_dict(a.other, nullptr);
    return d;
}

Dictionary SimCore::get_salt_reading(int group) {
    Dictionary d;
    const core::SaltReading salt = runner_->read_salt(group);
    if (!salt.valid) return d;
    d["here"] = salt.here;
    d["source"] = salt.source;
    d["basin"] = salt.basin;
    d["buys"] = salt.buys;
    d["regional"] = salt.regional;
    d["stock"] = salt.stock;
    d["made"] = salt.made;
    d["received"] = salt.received;
    d["sent"] = salt.sent;
    d["used"] = salt.used;
    d["need_met"] = salt.need_met;
    d["closed_why"] = String::utf8(salt.closed_why.c_str());
    return d;
}

Dictionary SimCore::inspire_goal(int group, int choice) const {
    return goal_to_dict(runner_->act_goal(core::Command::inspire(group, choice)));
}

Dictionary SimCore::peace_council_goal(int war_record) const {
    return goal_to_dict(runner_->act_goal(core::Command::peace_council(war_record)));
}

Dictionary SimCore::route_story(int a, int b) {
    const core::RouteStory st = runner_->route_story(a, b);
    Dictionary d;
    d["valid"] = st.valid;
    if (!st.valid) return d;
    d["title"] = String::utf8(st.title.c_str());
    auto end = [](const core::RouteEnd &e) {
        Dictionary o;
        o["group"] = e.group;
        o["place"] = String::utf8(e.place.c_str());
        o["people"] = e.people;
        o["level"] = e.level;
        o["direction"] = to_godot(e.where);
        PackedStringArray lines;
        for (const std::string &l : e.lines) lines.push_back(String::utf8(l.c_str()));
        o["lines"] = lines;
        Array said;
        for (const auto &v : e.said) {
            Dictionary x;
            x["text"] = String::utf8(v.text.c_str());
            x["speaker"] = String::utf8(v.speaker.c_str());
            x["years"] = v.years;
            x["own"] = v.own;
            x["where"] = String::utf8(v.where.c_str());
            said.push_back(x);
        }
        o["said"] = said;
        if (!e.trader.text.empty()) {
            Dictionary t;
            t["text"] = String::utf8(e.trader.text.c_str());
            t["speaker"] = String::utf8(e.trader.speaker.c_str());
            o["trader"] = t;
        }
        return o;
    };
    d["a"] = end(st.a);
    d["b"] = end(st.b);
    PackedVector3Array path;
    for (const core::Vec3 &p : st.path) path.push_back(to_godot(p));
    d["path"] = path;
    d["land_days"] = st.land_days;
    d["river_days"] = st.river_days;
    d["sea_days"] = st.sea_days;
    d["route"] = st.route;
    d["from"] = st.from;
    d["to"] = st.to;
    d["good"] = st.good;
    d["amount"] = st.amount;
    d["delivered"] = st.delivered;
    d["cargo_years"] = st.cargo_years;
    d["cargo"] = String::utf8(st.cargo.c_str());
    d["status"] = static_cast<int>(st.status);
    d["closed_years"] = st.closed_years;
    d["closed_why"] = String::utf8(st.closed_why.c_str());
    if (st.load.route >= 0) {
        Dictionary l;
        l["route"] = st.load.route;
        l["from"] = st.load.from;
        l["to"] = st.load.to;
        l["good"] = st.load.good;
        l["years"] = st.load.years;
        l["sent"] = st.load.sent;
        l["arrived"] = st.load.arrived;
        l["land_days"] = st.load.land_days;
        l["river_days"] = st.load.river_days;
        l["sea_days"] = st.load.sea_days;
        PackedInt32Array hops;
        for (const int32_t h : st.load.hops) hops.push_back(h);
        l["hops"] = hops;
        d["load"] = l;
    }
    return d;
}

Dictionary SimCore::resource_site(const Vector3 &direction, int rings) {
    if (!direction.is_finite() || direction.length_squared() == 0.0) return {};
    const core::ResourceSite site = runner_->resource_site(to_core(direction), rings);
    const auto snap = held_;
    const core::HexGrid *grid = snap && snap->grid ? snap->grid.get() : nullptr;
    Dictionary d;
    d["valid"] = site.valid;
    d["reason"] = String::utf8(site.reason.c_str());
    d["cell"] = site.cell;
    d["direction"] = to_godot(site.center);
    d["place"] = String::utf8(site.place.c_str());
    d["group"] = site.group;
    d["group_name"] = String::utf8(site.group_name.c_str());
    Array rows;
    for (const core::ResourceRow &r : site.rows) {
        Dictionary e;
        e["kind"] = static_cast<int>(r.kind);
        e["good"] = r.good;
        e["label"] = String::utf8(r.label.c_str());
        e["state"] = String::utf8(r.state.c_str());
        e["present"] = r.present;
        e["natural"] = core::natural_source(r.kind);
        e["add"] = resource_plan_to_dict(r.add, grid);
        e["remove"] = resource_plan_to_dict(r.remove, grid);
        rows.push_back(e);
    }
    d["rows"] = rows;
    return d;
}

void SimCore::edit_plates(int edit, const Vector3 &from, const Vector3 &to, double rate_mm) {
    if (edit < 0 || edit > core::kLastPlateEdit) return;
    runner_->push(core::Command::plates(static_cast<core::PlateEdit>(edit), core::normalize(to_core(from)),
                                        core::normalize(to_core(to)), rate_mm));
}

void SimCore::ease_ground(const Vector3 &direction) {
    runner_->push(core::Command::ease_ground(core::normalize(to_core(direction))));
}

void SimCore::use_power(int tool, const Vector3 &direction, bool open) {
    runner_->push(core::Command::power(tool, core::normalize(to_core(direction)), open));
}

PackedByteArray SimCore::plate_map(int width, int height) const {
    PackedByteArray bytes;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.plates || !s.plate_field || !s.plate_field->ready() || !s.plates->valid()) return bytes;
    width = std::clamp(width, 16, 2048);
    height = std::clamp(height, 8, 1024);
    const std::vector<uint8_t> px = core::plate_map(*s.plates, *s.plate_field, width, height);
    bytes.resize(static_cast<int64_t>(px.size()));
    std::memcpy(bytes.ptrw(), px.data(), px.size());
    return bytes;
}

// Capabilities You Can See: the knowledge view's picture for knowledge `k`
// (culture's practices, then sailing and bridges; sim/knowledge.h).
PackedByteArray SimCore::knowledge_map(int k, int width, int height) const {
    PackedByteArray bytes;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid || k < 0 || k >= core::knowledge::kCount) return bytes;
    width = std::clamp(width, 16, 2048);
    height = std::clamp(height, 8, 1024);
    const std::vector<float> reach = core::knowledge::reach(s.society, *s.grid, k);
    const std::vector<uint8_t> px =
        core::knowledge::map(reach, core::knowledge::origins(s.society, k), *s.grid, width, height);
    bytes.resize(static_cast<int64_t>(px.size()));
    std::memcpy(bytes.ptrw(), px.data(), px.size());
    return bytes;
}

// What the knowledge view says about each piece of knowledge: its name, how many
// places had it, the first (when, where, which people) and the latest year; the
// serial changes when any of that does.
Array SimCore::knowledge_info() const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return out;
    const core::Society &so = s.society;
    const int cells = s.grid->cell_count();
    for (int k = 0; k < core::knowledge::kCount; ++k) {
        const std::vector<core::knowledge::Origin> at = core::knowledge::origins(so, k);
        int64_t using_now = 0;
        if (k < core::culture::kPractices)
            for (const auto &g : so.groups) using_now += g.culture.uses(k) ? 1 : 0;
        Dictionary e;
        e["id"] = k;
        e["name"] = String::utf8(core::knowledge::name(k));
        e["places"] = std::max(static_cast<int64_t>(at.size()), using_now);
        e["origin_cells"] = static_cast<int64_t>(at.size());
        const auto first = std::min_element(at.begin(), at.end(), [](const auto &a, const auto &b) { return a.years < b.years; });
        if (first != at.end()) {
            e["first_years"] = first->years;
            e["first_direction"] = first->cell >= 0 && first->cell < cells ? to_godot(s.grid->center(first->cell)) : Vector3();
            e["first_people"] = String::utf8(core::people_label(so, s.species, first->people).c_str());
            if (first->cell >= 0 && first->cell < cells)
                e["first_place"] = String::utf8(core::region_name(s.config.seed, s.grid->center(first->cell), &so.names).c_str());
            float last = first->years;
            for (const auto &o : at) last = std::max(last, o.years);
            e["latest_years"] = last;
        }
        e["using_now"] = using_now;
        e["seen"] = so.mode != core::PlayMode::Chronicles || !at.empty() || using_now > 0;
        out.push_back(e);
    }
    return out;
}

// A Ledger for a Growing World: one society view's picture (sim/ledger.h's cells, drawn
// equirectangular, four bytes a pixel). Reads the held snapshot only, so the view runs it on a
// worker thread.
PackedByteArray SimCore::society_map(int view, int width, int height) const {
    PackedByteArray bytes;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid || view < 0 || view >= core::ledger::kViews) return bytes;
    width = std::clamp(width, 16, 4096);
    height = std::clamp(height, 8, 2048);
    const std::vector<uint8_t> cells =
        core::ledger::cells(s.society, *s.grid, s.settlement_levels, static_cast<core::ledger::View>(view));
    const std::vector<uint8_t> px = core::ledger::map(cells, *s.grid, width, height);
    bytes.resize(static_cast<int64_t>(px.size()));
    std::memcpy(bytes.ptrw(), px.data(), px.size());
    return bytes;
}

// The ledger's rows as columns (one packed array a field), so the view sorts and draws
// thousands of rows without a dictionary per row. Directions are unit vectors (Vector3.ZERO
// for none); names are the snapshot's labels.
Dictionary SimCore::ledger_book() const {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid || s.era != core::Era::Intelligence) return out;
    const core::Society &so = s.society;
    const int cells = s.grid->cell_count();
    auto dir = [&](int32_t c) { return c >= 0 && c < cells ? to_godot(s.grid->center(c)) : Vector3(); };
    auto label = [&](int32_t people) { return String::utf8(core::people_label(so, s.species, people).c_str()); };
    std::unordered_map<int32_t, const core::Group *> by_id;
    for (const core::Group &g : so.groups) by_id[g.id] = &g;
    auto place_name = [&](int32_t id) {
        const auto it = by_id.find(id);
        return it == by_id.end() ? String() : String::utf8(it->second->name.c_str());
    };
    const core::ledger::Book b = core::ledger::book(so, s.species, s.settlement_levels, s.era_years);
    out["year"] = s.era_years;
    out["season"] = static_cast<int64_t>(so.season);
    {
        const int64_t n = static_cast<int64_t>(b.peoples.size());
        PackedInt32Array id, camps, villages, towns, cities, way, polity, belief, trading, raiding, war, newest, caps,
            largest, family;
        PackedFloat64Array population, growth, growth_years, hungry, newest_years;
        PackedStringArray name, largest_name;
        PackedVector3Array heart;
        for (const auto &r : b.peoples) {
            id.push_back(r.id);
            name.push_back(String::utf8(r.name.c_str()));
            population.push_back(r.population);
            growth.push_back(r.growth.share);
            growth_years.push_back(r.growth.years);
            camps.push_back(r.camps);
            villages.push_back(r.villages);
            towns.push_back(r.towns);
            cities.push_back(r.cities);
            way.push_back(r.way);
            polity.push_back(r.polity);
            belief.push_back(r.belief);
            trading.push_back(r.trading);
            raiding.push_back(r.raiding);
            war.push_back(r.at_war);
            hungry.push_back(r.hungry);
            newest.push_back(r.newest);
            newest_years.push_back(r.newest_years);
            caps.push_back(r.capabilities);
            largest.push_back(r.largest);
            largest_name.push_back(place_name(r.largest));
            heart.push_back(dir(r.heart));
            family.push_back(r.family);
        }
        Dictionary t;
        t["count"] = n;
        t["id"] = id;
        t["name"] = name;
        t["population"] = population;
        t["growth"] = growth;
        t["growth_years"] = growth_years;
        t["camps"] = camps;
        t["villages"] = villages;
        t["towns"] = towns;
        t["cities"] = cities;
        t["way"] = way;
        t["polity"] = polity;
        t["belief"] = belief;
        t["trading"] = trading;
        t["raiding"] = raiding;
        t["at_war"] = war;
        t["hungry"] = hungry;
        t["newest"] = newest;
        t["newest_years"] = newest_years;
        t["capabilities"] = caps;
        t["largest"] = largest;
        t["largest_name"] = largest_name;
        t["direction"] = heart;
        t["family"] = family;
        out["peoples"] = t;
    }
    {
        const int64_t n = static_cast<int64_t>(b.places.size());
        PackedInt32Array id, people, way, rank, trouble, caps;
        PackedByteArray mobile;
        PackedFloat64Array population, growth, growth_years, food, hunger, trade;
        PackedStringArray name, people_name;
        PackedVector3Array direction;
        std::unordered_map<int32_t, String> labels;
        for (const auto &r : b.places) {
            id.push_back(r.id);
            name.push_back(String::utf8(r.name.c_str()));
            people.push_back(r.people);
            auto [it, fresh] = labels.emplace(r.people, String());
            if (fresh) it->second = label(r.people);
            people_name.push_back(it->second);
            way.push_back(r.way);
            mobile.push_back(r.mobile ? 1 : 0);
            rank.push_back(r.rank);
            direction.push_back(dir(r.cell));
            population.push_back(r.population);
            growth.push_back(r.growth.share);
            growth_years.push_back(r.growth.years);
            food.push_back(r.food_year);
            hunger.push_back(r.hunger);
            trouble.push_back(r.trouble);
            caps.push_back(r.capabilities);
            trade.push_back(r.trade);
        }
        Dictionary t;
        t["count"] = n;
        t["id"] = id;
        t["name"] = name;
        t["people"] = people;
        t["people_name"] = people_name;
        t["way"] = way;
        t["mobile"] = mobile;
        t["rank"] = rank;
        t["direction"] = direction;
        t["population"] = population;
        t["growth"] = growth;
        t["growth_years"] = growth_years;
        t["food_year"] = food;
        t["hunger"] = hunger;
        t["trouble"] = trouble;
        t["capabilities"] = caps;
        t["trade"] = trade;
        out["places"] = t;
    }
    {
        PackedInt32Array from, to, goods, main_good, routes;
        PackedFloat64Array carried, days;
        PackedByteArray sea;
        PackedStringArray from_name, to_name;
        PackedVector3Array from_dir, to_dir;
        for (const auto &r : b.routes) {
            from.push_back(r.from);
            to.push_back(r.to);
            from_name.push_back(place_name(r.from));
            to_name.push_back(place_name(r.to));
            goods.push_back(static_cast<int32_t>(r.goods));
            main_good.push_back(r.main_good);
            carried.push_back(r.carried);
            days.push_back(r.days);
            sea.push_back(r.sea ? 1 : 0);
            routes.push_back(r.routes);
            from_dir.push_back(dir(r.from_cell));
            to_dir.push_back(dir(r.to_cell));
        }
        Dictionary t;
        t["count"] = static_cast<int64_t>(b.routes.size());
        t["from"] = from;
        t["to"] = to;
        t["from_name"] = from_name;
        t["to_name"] = to_name;
        t["goods"] = goods;
        t["main_good"] = main_good;
        t["carried"] = carried;
        t["days"] = days;
        t["sea"] = sea;
        t["routes"] = routes;
        t["from_direction"] = from_dir;
        t["to_direction"] = to_dir;
        out["routes"] = t;
    }
    {
        std::unordered_map<int32_t, String> cell_place;
        for (const core::Group &g : so.groups) {
            if (g.cell >= 0 && !g.name.empty())
                cell_place[g.cell] = String::utf8(g.name.c_str());
            else if (g.cell >= 0 && !g.place.empty() && !cell_place.count(g.cell))
                cell_place[g.cell] = String::utf8(g.place.c_str());
        }
        auto place_at_cell = [&](int32_t c) -> String {
            if (c < 0 || c >= cells) return String();
            if (auto it = cell_place.find(c); it != cell_place.end()) return it->second;
            return String::utf8(core::region_name(s.config.seed, s.grid->center(c), &so.names).c_str());
        };
        PackedInt32Array practice, places, using_now, peoples;
        PackedFloat64Array first_years, latest_years, latest_people_years;
        PackedStringArray name, first_people, first_place, latest_people, latest_place, latest_people_new;
        PackedVector3Array first_dir, latest_dir;
        // In Chronicles the book names a thing only once some place has used it: its scope grows with
        // the peoples (docs/technology-web.md). Sandbox shows it all.
        bool unseen = false;
        for (const auto &r : b.knowledge) {
            if (so.mode == core::PlayMode::Chronicles && r.places == 0 && r.peoples == 0) {
                unseen = true;
                continue;
            }
            practice.push_back(r.practice);
            name.push_back(String::utf8(core::culture::practice_name(r.practice)));
            places.push_back(r.places);
            using_now.push_back(r.using_now);
            peoples.push_back(r.peoples);
            first_years.push_back(r.first_years);
            first_people.push_back(r.first_people >= 0 ? label(r.first_people) : String());
            first_place.push_back(place_at_cell(r.first_cell));
            first_dir.push_back(dir(r.first_cell));
            latest_years.push_back(r.latest_years);
            latest_people.push_back(r.latest_people >= 0 ? label(r.latest_people) : String());
            latest_place.push_back(place_at_cell(r.latest_cell));
            latest_dir.push_back(dir(r.latest_cell));
            latest_people_new.push_back(r.latest_people_new >= 0 ? label(r.latest_people_new) : String());
            latest_people_years.push_back(r.latest_people_years);
        }
        Dictionary t;
        t["count"] = static_cast<int64_t>(practice.size());
        t["unseen"] = unseen;
        t["practice"] = practice;
        t["name"] = name;
        t["places"] = places;
        t["using_now"] = using_now;
        t["peoples"] = peoples;
        t["first_years"] = first_years;
        t["first_people"] = first_people;
        t["first_place"] = first_place;
        t["first_direction"] = first_dir;
        t["latest_years"] = latest_years;
        t["latest_people"] = latest_people;
        t["latest_place"] = latest_place;
        t["latest_direction"] = latest_dir;
        t["latest_people_new"] = latest_people_new;
        t["latest_people_years"] = latest_people_years;
        out["knowledge"] = t;
    }
    return out;
}

void SimCore::follow(int kind, int id, bool on) { runner_->push(core::Command::follow(kind, id, on)); }

// The plates as the view lists them: each plate's middle and its motion
// there, the plumes, the volcanoes; the serial says when to fetch the map again.
Dictionary SimCore::plate_info() const {
    Dictionary d;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    d["serial"] = static_cast<int64_t>(s.tectonic_serial);
    d["refusal"] = String::utf8(s.plate_refusal.c_str());
    if (!s.plates || !s.plate_field || !s.plate_field->ready() || !s.plates->valid()) return d;
    const core::TectonicState &st = *s.plates;
    const core::TectonicField &f = *s.plate_field;
    const size_t count = st.plates.size();
    std::vector<core::Vec3> sum(count, core::Vec3{0.0, 0.0, 0.0});
    std::vector<int> cells(count, 0), continental(count, 0);
    for (int c = 0; c < f.grid->cell_count(); ++c) {
        const int p = st.plate[c];
        if (p < 0 || static_cast<size_t>(p) >= count) continue;
        sum[p] = sum[p] + f.grid->center(c);
        ++cells[p];
        continental[p] += st.continental[c];
    }
    Array plates;
    for (size_t p = 0; p < count; ++p) {
        if (cells[p] == 0) continue;
        // The middle: the plate's own cell nearest its mean direction.
        core::Vec3 mid = core::normalize(sum[p]);
        if (st.plate[f.grid->cell_at(mid)] != static_cast<int>(p)) {
            double best = -2.0;
            core::Vec3 nearest = mid;
            for (int c = 0; c < f.grid->cell_count(); ++c)
                if (st.plate[c] == static_cast<int>(p) && core::dot(f.grid->center(c), mid) > best) {
                    best = core::dot(f.grid->center(c), mid);
                    nearest = f.grid->center(c);
                }
            mid = nearest;
        }
        const core::Vec3 v = core::plate_velocity(st.plates[p], mid, f.radius_km);
        Dictionary e;
        e["id"] = static_cast<int>(p);
        e["direction"] = to_godot(mid);
        e["velocity_mm"] = to_godot(v);
        e["spin"] = to_godot(st.plates[p].spin);  // radians a million years, about the planet's centre
        e["speed_mm"] = core::length(v);
        e["share"] = static_cast<double>(cells[p]) / f.grid->cell_count();
        e["continental"] = static_cast<double>(continental[p]) / cells[p];
        plates.push_back(e);
    }
    d["plates"] = plates;
    Array hotspots;
    for (const core::Hotspot &h : st.hotspots) hotspots.push_back(to_godot(h.at));
    d["hotspots"] = hotspots;
    Array volcanoes;
    for (const core::Volcano &v : f.volcanoes) {
        Dictionary e;
        e["id"] = v.id;
        e["direction"] = to_godot(v.at);
        e["kind"] = static_cast<int>(v.kind);
        volcanoes.push_back(e);
    }
    d["volcanoes"] = volcanoes;
    d["faults"] = static_cast<int>(f.faults.size());
    return d;
}

Dictionary SimCore::ground_at(const Vector3 &direction) const {
    Dictionary d;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.plates || !s.plate_field || !s.plate_field->ready() || !s.plates->valid()) return d;
    const core::GroundReading g = core::read_ground(*s.plates, *s.plate_field, core::normalize(to_core(direction)));
    d["plate"] = g.plate;
    d["boundary"] = static_cast<int>(g.boundary);
    d["boundary_km"] = g.boundary_km;
    d["closing_mm"] = g.closing_mm;
    d["sliding_mm"] = g.sliding_mm;
    d["speed_mm"] = g.speed_mm;
    d["quake"] = g.quake;
    d["volcanic"] = g.volcanic;
    d["soil"] = g.soil;
    d["volcano_km"] = g.volcano_km;
    d["hotspot"] = g.hotspot;
    d["text"] = String::utf8(g.text.c_str());
    return d;
}

Dictionary SimCore::plate_rules() {
    Dictionary d;
    d["min_plates"] = core::tectonics::kMinPlates;
    d["max_plates"] = core::tectonics::kMaxPlates;
    d["max_hotspots"] = core::tectonics::kMaxHotspots;
    d["min_rate_mm"] = core::tectonics::kMinRateMm;
    d["max_rate_mm"] = core::tectonics::kMaxRateMm;
    d["default_rate_mm"] = core::tectonics::kRefRateMm;
    PackedStringArray names;
    for (int b = 0; b < core::kBoundaryKinds; ++b) names.push_back(core::boundary_name(static_cast<core::Boundary>(b)));
    d["boundary_names"] = names;
    d["ease_tool"] = core::upheaval::kEaseToolIndex;
    d["ease_volcano_cost"] = core::upheaval::kEaseVolcanoCost;
    d["ease_fault_cost"] = core::upheaval::kEaseFaultCost;
    d["ease_reach_km"] = core::upheaval::kEaseReachKm;
    return d;
}

void SimCore::next_season() { runner_->push(core::Command::of(core::CommandType::NextSeason)); }

void SimCore::light_flame(int32_t group, bool pass) {
    auto c = core::Command::of(pass ? core::CommandType::PassFlame : core::CommandType::LightFlame);
    c.act = group;
    runner_->push(c);
}

void SimCore::third_path(int32_t forecast, const Vector3 &site, const String &place) {
    auto c = core::Command::of(core::CommandType::ThirdPath);
    c.act = forecast;
    c.brush.center = to_core(site);
    c.text = place.utf8().get_data();
    runner_->push(c);
}

void SimCore::flame_year() { runner_->push(core::Command::of(core::CommandType::FlameYear)); }

// Worker only. The same immutable snapshot feeds both paths. No live
// runner, render snapshots, disk saves or separate prediction model.
Array SimCore::flame_futures(const PackedByteArray &bytes, int32_t group) {
    Array out;
    if (bytes.is_empty()) return out;
    for (bool pass : {false, true}) {
        auto path = std::make_unique<core::Simulation>();
        std::string error;
        if (!path->load(bytes.ptr(), bytes.size(), error)) return {};
        path->apply(core::Command::playtest(core::PlaytestAid::Uncapped, true));
        const auto &s = path->society();
        if (!path->locked() || !s.can_light(group, true)) return {};
        const int start = s.flame.elapsed, fed = s.flame.fed;
        if (pass) {
            auto c = core::Command::of(core::CommandType::PassFlame);
            c.act = group;
            path->apply(c);
        }
        double lowest = 1.0;
        std::string place, name;
        Array timeline;
        const int horizon = s.project(core::Society::LongerForecast) ? 2 * core::Flame::horizon : core::Flame::horizon;
        int trial_fed = 0;
        for (int i = 0; i < horizon && s.flame.active(); ++i) {
            const int before = s.flame.fed;
            const auto homes = s.flame.branches.size();
            path->apply(core::Command::of(core::CommandType::NextSeason));
            Dictionary season;
            season["fed"] = s.flame.fed > before;
            if (i < core::Flame::horizon && s.flame.fed > before) ++trial_fed;
            season["camp"] = s.flame.branches.size() > homes;
            // A new camp starts eating next season. The overall verdict remains
            // authoritative even if a hungry branch disappeared during this step.
            const core::Group *leanest = nullptr;
            for (const auto &g : s.groups) {
                const int index = s.flame.index(g.id);
                if (index < 0 || static_cast<size_t>(index) >= homes) continue;
                if (!leanest || g.hunger > leanest->hunger) leanest = &g;
            }
            if (leanest && (s.flame.fed > before || leanest->hunger > core::society::kCrisisHunger)) {
                const double ration = 1.0 - leanest->hunger;
                season["group"] = leanest->id;
                season["ration"] = ration;
                season["place"] = String::utf8(leanest->place.c_str());
                season["name"] = String::utf8(leanest->name.c_str());
                season["site"] = to_godot(path->grid().center(leanest->cell));
                if (ration < lowest) {
                    lowest = ration;
                    place = leanest->place;
                    name = leanest->name;
                }
            }
            timeline.push_back(season);
        }
        Dictionary result;
        result["timeline"] = timeline;
        result["seasons"] = s.flame.elapsed - start;
        result["fed"] = s.flame.fed - fed;
        result["trial_fed"] = trial_fed;
        result["lowest"] = lowest;
        result["place"] = String::utf8(place.c_str());
        result["name"] = String::utf8(name.c_str());
        result["branches"] = static_cast<int>(s.flame.branches.size());
        for (const auto &b : s.flame.branches) {
            if (b.born <= start) continue;
            result["new_place"] = String::utf8(b.place.c_str());
            result["new_season"] = b.born - start;
            result["from_group"] = b.parent;
            result["new_site"] = to_godot(path->grid().center(b.cell));
            break;
        }
        out.push_back(result);
    }
    return out;
}

Dictionary SimCore::first_gift() const {
    Dictionary out;
    const auto &m = held_->society.shared_fire;
    if (!held_->grid || !m.gifts) return out;
    for (const auto &entry : held_->society.record) {
        if (entry.id != m.record) continue;
        out["years"] = entry.years;
        out["account"] = String::utf8(entry.next.c_str());
        out["sender"] = String::utf8(m.sender.c_str());
        out["receiver"] = String::utf8(m.receiver.c_str());
        out["sent"] = m.first_sent * 12;
        out["arrived"] = m.first_arrived * 12;
        PackedVector3Array path;
        for (int cell : m.path) path.push_back(to_godot(held_->grid->center(cell)));
        out["path"] = path;
        break;
    }
    return out;
}

Array SimCore::get_branches() const {
    Array out;
    if (!held_->grid) return out;
    for (const auto &b : held_->society.flame.branches) {
        Dictionary d;
        d["id"] = b.id;
        d["parent"] = b.parent;
        d["born"] = b.born;
        d["population"] = b.population;
        d["place"] = String::utf8(b.place.c_str());
        // The settlement's own name while it stands; a branch that is gone is remembered by its region.
        const auto *home = held_->society.group(b.id);
        d["name"] = home ? String::utf8(home->name.c_str()) : String();
        d["direction"] = to_godot(held_->grid->center(b.cell));
        d["hungry"] = b.hungry;
        d["carried"] = b.carried;
        out.push_back(d);
    }
    return out;
}

void SimCore::climate(int32_t tool, const Vector3 &direction, int turn) {
    auto c = core::Command::of(core::CommandType::Climate);
    c.speed_index = tool;
    c.brush.center = core::normalize(to_core(direction));
    c.act = turn;
    runner_->push(c);
}

void SimCore::inspire(int32_t group, int32_t choice) {
    runner_->push(core::Command::inspire(group, choice));
}

void SimCore::hold_peace_council(int32_t war_record) {
    runner_->push(core::Command::peace_council(war_record));
}

void SimCore::make_promise(int32_t choice) {
    core::Command c = core::Command::of(core::CommandType::Promise);
    c.act = choice;
    runner_->push(c);
}

void SimCore::accept_challenge(int32_t id) {
    auto c = core::Command::of(core::CommandType::AcceptChallenge);
    c.act = id;
    runner_->push(c);
}

void SimCore::observe_challenge(int32_t cell) {
    auto c = core::Command::of(core::CommandType::ObserveChallenge);
    c.act = cell;
    runner_->push(c);
}

void SimCore::reveal_salt(const Vector3 &direction) {
    runner_->push(core::Command::reveal_salt(core::normalize(to_core(direction))));
}

void SimCore::set_shape_preview(bool raise, double step_m, int rings) { runner_->set_shape_preview(raise, step_m, rings); }

void SimCore::rename_people(int people, const String &name) {
    runner_->push(core::Command::rename_people(people, std::string(name.utf8().get_data())));
}

void SimCore::rename(int kind, int id, const Vector3 &where, const String &name) {
    if (kind < 0 || kind > core::kLastNameKind) return;
    runner_->push(core::Command::rename(static_cast<core::NameKind>(kind), id, std::string(name.utf8().get_data()), to_core(where)));
}

Dictionary SimCore::region_at(const Vector3 &direction) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    const core::Vec3 d = to_core(direction);
    if (!s.has_planet || core::length(d) < 1e-9) return {};
    Dictionary out;
    out["id"] = core::region_at(d);
    out["name"] = String::utf8(core::region_name(s.config.seed, d, &s.society.names).c_str());
    return out;
}

Array SimCore::get_voices() const {
    Array out;
    const core::Snapshot &s = *held_;
    for (const auto &v : s.society.voices) {
        Dictionary e;
        e["id"] = v.id;
        e["years"] = v.years;
        e["people"] = v.people;
        e["people_name"] = String::utf8(core::people_label(s.society, s.species, v.people).c_str());
        e["group"] = v.group;
        e["direction"] = to_godot(v.place);
        e["where"] = String::utf8(v.where.c_str());
        e["role"] = String(core::voice_role_name(v.role));
        e["topic"] = static_cast<int>(v.topic);
        e["topic_name"] = String(core::voice_topic_name(v.topic));
        e["speaker"] = String::utf8(v.speaker.c_str());
        e["text"] = String::utf8(v.text.c_str());
        e["truth"] = String::utf8(v.truth.c_str());
        e["misleading"] = v.misleading;
        e["resolved"] = v.resolved;
        out.push_back(e);
    }
    return out;
}

Array SimCore::get_recurring_voices(bool with_history, int cell, int role) const {
    Array out;
    if (!held_->grid) return out;
    for (const auto &voice : held_->society.recurring_voices) {
        if (cell >= 0 && (voice.key.cell != cell || static_cast<int>(voice.key.role) != role)) continue;
        Dictionary entry;
        entry["cell"] = voice.key.cell;
        entry["role"] = static_cast<int>(voice.key.role);
        entry["label"] = String::utf8(voice.label.c_str());
        entry["active"] = voice.active;
        entry["direction"] = to_godot(held_->grid->center(voice.key.cell));
        Array history;
        if (with_history) for (const auto &v : voice.history) {
            Dictionary item;
            item["years"] = v.years;
            item["text"] = String::utf8(v.text.c_str());
            item["misleading"] = v.misleading;
            item["resolved"] = v.resolved;
            item["truth"] = String::utf8(v.truth.c_str());
            history.push_back(item);
        }
        entry["history"] = history;
        Array changes;
        if (with_history) for (const auto &change : voice.changes) {
            Dictionary item;
            item["years"] = change.years;
            item["text"] = String::utf8(change.text.c_str());
            changes.push_back(item);
        }
        entry["changes"] = changes;
        out.push_back(entry);
    }
    return out;
}

Array SimCore::get_recurring_markers(Vector3 center, double radius, Vector3 focus, int limit) const {
    (void)center;
    (void)radius;
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.grid || limit <= 0) return out;
    focus = focus.normalized();
    struct Marker { const core::RecurringVoice *voice; Vector3 direction; double score; };
    std::vector<Marker> markers;
    for (const auto &voice : s.society.recurring_voices) {
        if (!voice.active) continue;
        const core::Vec3 core_dir = s.grid->center(voice.key.cell);
        if (!knows_place_snap(s, core_dir)) continue;
        const Vector3 direction = to_godot(core_dir);
        markers.push_back({&voice, direction, direction.dot(focus)});
    }
    const size_t count = std::min(markers.size(), static_cast<size_t>(std::min(limit, 64)));
    std::partial_sort(markers.begin(), markers.begin() + count, markers.end(), [](const Marker &a, const Marker &b) {
        return a.score != b.score ? a.score > b.score : a.voice->key < b.voice->key;
    });
    for (size_t i = 0; i < count; ++i) {
        const Marker &marker = markers[i];
        Dictionary entry;
        entry["cell"] = marker.voice->key.cell;
        entry["role"] = static_cast<int>(marker.voice->key.role);
        entry["label"] = String::utf8(marker.voice->label.c_str());
        entry["direction"] = marker.direction;
        out.push_back(entry);
    }
    return out;
}

PackedByteArray SimCore::get_texture_g() const { return to_bytes(held_->texture_g); }
int64_t SimCore::get_texture_g_key() const { return static_cast<int64_t>(held_->texture_g_key); }
PackedByteArray SimCore::get_texture_h() const { return to_bytes(held_->texture_h); }
int64_t SimCore::get_texture_h_key() const { return static_cast<int64_t>(held_->texture_h_key); }

void SimCore::upload_gpu_channel(GpuTexChannel &ch, const Ref<ImageTexture> &tex, const void *src, size_t byte_count,
                                 int w, int h, Image::Format fmt, const std::function<void(uint8_t *)> &edit) {
    if (tex.is_null() || src == nullptr || byte_count == 0 || w <= 0 || h <= 0) return;
    // One persistent Image per channel, written in place: the snapshot's bytes
    // go straight into the image's own buffer, which nothing else holds once
    // update() has copied it to the GPU, so no copy-on-write reallocation and
    // no second copy (the review's F6.1: a PackedByteArray staging buffer
    // shared with the Image was reallocated and copied before every write).
    if (ch.image.is_null() || ch.width != w || ch.height != h || ch.format != fmt) {
        ch.image = Image::create_empty(w, h, false, fmt);
        ch.width = w;
        ch.height = h;
        ch.format = fmt;
    }
    if (static_cast<size_t>(ch.image->get_data_size()) < byte_count) return;
    uint8_t *to = ch.image->ptrw();
    std::memcpy(to, src, byte_count);
    if (edit) edit(to);
    tex->update(ch.image);
}

namespace {
constexpr double kCloudsS = 10.0;   // two thirds of the way to a new season's cover in this time
constexpr double kSnowS = 5.0;      // and to its snow: a week a second still shows each winter
constexpr float kCloudSteps = 44.0f;  // two covers share one half float, exact to 2048 (clouds.gdshader)

double eased(uint64_t since_ms, double two_thirds_s) {
    if (since_ms == 0) return 1.0;
    const double shown = 1.0 - std::exp(-0.001 * static_cast<double>(Time::get_singleton()->get_ticks_msec() - since_ms) / two_thirds_s);
    return shown > 0.99 ? 1.0 : shown;
}
}  // namespace

double SimCore::clouds_shown() const { return eased(seasons_since_ms_, kCloudsS); }
double SimCore::snow_shown() const { return eased(seasons_since_ms_, kSnowS); }

// Texture D: its cloud cover (the first number) packed with the cover it comes from; and with `ease`, in place of
// the ice's range over the illustrative year (the last number, unused while the real seasons show), how much more
// ice there was than texture A gives now (season_ice). So A and D must go up together.
void SimCore::ease_seasons(uint16_t *texels, const core::Snapshot &s, bool ease) {
    const size_t cells = s.texture_d.size() / 4;
    if (s.texture_a.size() != s.texture_d.size()) return;
    ease = ease && cloud_to_.size() == cells && seasons_grid_ == s.grid_generation;
    seasons_grid_ = s.grid_generation;
    const float shown = static_cast<float>(clouds_shown()), settled = static_cast<float>(snow_shown());
    for (std::vector<float> *v : {&cloud_from_, &cloud_to_, &ice_from_, &ice_to_}) v->resize(cells);
    core::parallel_for(static_cast<int>(cells), 8, [&](int begin, int end) {
        for (int c = begin; c < end; ++c) {
            uint16_t &cover = texels[4 * static_cast<size_t>(c)];
            const float to = std::clamp(core::half_to_float(cover), 0.0f, 1.0f);
            float &from = cloud_from_[static_cast<size_t>(c)], &last = cloud_to_[static_cast<size_t>(c)];
            from = ease ? from + (last - from) * shown : to;
            last = to;
            cover = core::float_to_half(std::round(from * kCloudSteps) * (kCloudSteps + 1.0f) + std::round(to * kCloudSteps));
            const float ice = std::clamp(core::half_to_float(s.texture_a[4 * static_cast<size_t>(c) + 3]), 0.0f, 1.0f);
            float &ice_from = ice_from_[static_cast<size_t>(c)], &ice_last = ice_to_[static_cast<size_t>(c)];
            ice_from = ease ? ice_from + (ice_last - ice_from) * settled : ice;
            ice_last = ice;
            if (ease) texels[4 * static_cast<size_t>(c) + 3] = core::float_to_half(ice_from - ice);
        }
    });
    seasons_since_ms_ = ease ? Time::get_singleton()->get_ticks_msec() : 0;
}

void SimCore::sync_gpu_textures(const Ref<ImageTexture> &tex_a, const Ref<ImageTexture> &tex_b,
                                const Ref<ImageTexture> &tex_c, const Ref<ImageTexture> &tex_d,
                                const Ref<ImageTexture> &tex_e, const Ref<ImageTexture> &tex_f, int mask) {
    const core::Snapshot &s = *held_;
    const int w = core::Snapshot::kTextureWidth;
    const int h = s.texture_height;
    if (!s.has_planet || h <= 0) return;
    if ((mask & 1) && !s.texture_a.empty())
        upload_gpu_channel(gpu_a_, tex_a, s.texture_a.data(), s.texture_a.size() * sizeof(uint16_t), w, h,
                           Image::FORMAT_RGBAH);
    if ((mask & 2) && !s.texture_b.empty())
        upload_gpu_channel(gpu_b_, tex_b, s.texture_b.data(), s.texture_b.size() * sizeof(uint16_t), w, h,
                           Image::FORMAT_RGBAH);
    if ((mask & 4) && !s.texture_c.empty())
        upload_gpu_channel(gpu_c_, tex_c, s.texture_c.data(), s.texture_c.size() * sizeof(uint16_t), w, h,
                           Image::FORMAT_RGBAH);
    if ((mask & 8) && !s.texture_d.empty())
        upload_gpu_channel(gpu_d_, tex_d, s.texture_d.data(), s.texture_d.size() * sizeof(uint16_t), w, h,
                           Image::FORMAT_RGBAH, [&](uint8_t *to) {
                               ease_seasons(reinterpret_cast<uint16_t *>(to), s, (mask & 64) != 0);
                           });
    if ((mask & 16) && !s.texture_e.empty())
        upload_gpu_channel(gpu_e_, tex_e, s.texture_e.data(), s.texture_e.size(), w, h, Image::FORMAT_RGBA8);
    if ((mask & 32) && !s.texture_f.empty())
        upload_gpu_channel(gpu_f_, tex_f, s.texture_f.data(), s.texture_f.size(), w, h, Image::FORMAT_RGBA8);
}

void SimCore::sync_gpu_texture_g(const Ref<ImageTexture> &tex_g) {
    const core::Snapshot &s = *held_;
    if (!s.has_planet || s.texture_height <= 0 || s.texture_g.empty()) return;
    upload_gpu_channel(gpu_g_, tex_g, s.texture_g.data(), s.texture_g.size(), core::Snapshot::kTextureWidth,
                       s.texture_height, Image::FORMAT_RGBA8);
}

void SimCore::sync_gpu_texture_h(const Ref<ImageTexture> &tex_h) {
    const core::Snapshot &s = *held_;
    if (!s.has_planet || s.texture_height <= 0 || s.texture_h.empty()) return;
    upload_gpu_channel(gpu_h_, tex_h, s.texture_h.data(), s.texture_h.size(), core::Snapshot::kTextureWidth,
                       s.texture_height, Image::FORMAT_RGBA8);
}

PackedByteArray SimCore::get_texture_known() const { return to_bytes(held_->texture_known); }
int64_t SimCore::get_texture_known_key() const { return static_cast<int64_t>(held_->texture_known_key); }

void SimCore::sync_gpu_texture_known(const Ref<ImageTexture> &tex_known) {
    const core::Snapshot &s = *held_;
    if (!s.has_planet || s.texture_height <= 0 || s.texture_known.empty()) return;
    upload_gpu_channel(gpu_known_, tex_known, s.texture_known.data(), s.texture_known.size(),
                       core::Snapshot::kTextureWidth, s.texture_height, Image::FORMAT_R8);
}

PackedByteArray SimCore::get_texture_lake() const { return to_bytes(held_->texture_lake); }
int64_t SimCore::get_texture_lake_key() const { return static_cast<int64_t>(held_->texture_lake_key); }

void SimCore::sync_gpu_texture_lake(const Ref<ImageTexture> &tex_lake) {
    const core::Snapshot &s = *held_;
    if (!s.has_planet || s.texture_height <= 0 || s.texture_lake.empty()) return;
    upload_gpu_channel(gpu_lake_, tex_lake, s.texture_lake.data(), s.texture_lake.size() * sizeof(uint16_t),
                       core::Snapshot::kTextureWidth, s.texture_height, Image::FORMAT_RGBAH);
}

void SimCore::fill_settlement_buffer(const core::Snapshot &s, const std::vector<Vector3> &pts,
                                     double /*exaggeration*/, bool close, const Ref<MultiMesh> &mm) {
    if (mm.is_null()) return;
    const auto &groups = s.society.groups;
    const int64_t count = static_cast<int64_t>(groups.size());
    if (mm->get_instance_count() != count) mm->set_instance_count(count);
    if (count == 0 || !s.has_planet || !s.grid) return;

    // 12 floats (3x4 transform) + 4 floats (RGBA colour) + 4 floats (INSTANCE_CUSTOM) = 20 floats/instance.
    constexpr int64_t kStride = 20;
    if (settlement_buffer_.size() != count * kStride) settlement_buffer_.resize(count * kStride);
    float *dst = settlement_buffer_.ptrw();

    const double planet_km = std::max(s.params.radius_km, 1.0);
    const int cells = s.grid->cell_count();
    const int64_t pts_n = static_cast<int64_t>(pts.size());
    constexpr double kLog10 = 2.302585092994046;

    for (int64_t i = 0; i < count; ++i) {
        const core::Group &g = groups[static_cast<size_t>(i)];
        const Vector3 base_pt =
            i < pts_n ? pts[static_cast<size_t>(i)]
                      : (g.cell >= 0 && g.cell < cells ? to_godot(s.grid->center(g.cell)) : Vector3(0, 1, 0));
        const Vector3 up = base_pt.normalized();
        const double pop = std::max(g.population, 10.0);
        const double log_pop = std::log(pop / 10.0) / kLog10;
        // Refined sizing: organic miniature hamlet cluster close up, crisp constellation beacon from orbit.
        // Sprint 11 (playtest): farmsteads draw small, towns large (the shader shows 1, 3 or 7 huts by level).
        const core::SettlementLevel level = static_cast<size_t>(i) < s.settlement_levels.size()
                                                ? static_cast<core::SettlementLevel>(s.settlement_levels[static_cast<size_t>(i)])
                                                : core::SettlementLevel::Village;
        const double level_scale = level == core::SettlementLevel::Farmsteads ? 0.6
                                   : level == core::SettlementLevel::Hamlet   ? 0.8
                                   : level == core::SettlementLevel::Town     ? 1.45
                                   : level == core::SettlementLevel::City     ? 1.85
                                   : level == core::SettlementLevel::GreatCity ? 2.3
                                                                              : 1.0;
        const double km = (0.95 + 1.05 * log_pop) * (close ? 1.55 : 1.90) * level_scale;
        const real_t r = static_cast<real_t>(km / planet_km);
        const real_t ry = r * static_cast<real_t>(close ? 1.15 : 0.35);

        // Build tangent basis rotated deterministically per cell so neighbouring clusters look organic.
        Vector3 ref_axis = std::fabs(up.y) > 0.9f ? Vector3(1.0f, 0.0f, 0.0f) : Vector3(0.0f, 1.0f, 0.0f);
        Vector3 tx = up.cross(ref_axis).normalized();
        Vector3 tz = tx.cross(up).normalized();
        const double angle = std::fmod(static_cast<double>(g.cell * 2654435761u & 0xFFFFu) / 65535.0 * 6.283185307, 6.283185307);
        const real_t ca = static_cast<real_t>(std::cos(angle));
        const real_t sa = static_cast<real_t>(std::sin(angle));
        const Vector3 col_x = (tx * ca + tz * sa) * r;
        const Vector3 col_y = up * ry;
        const Vector3 col_z = (-tx * sa + tz * ca) * r;
        const Vector3 origin = close ? base_pt : base_pt + up * (r * 0.22f);

        // Status colour (matches SocietyView.settlement_colour).
        float cr = g.way == core::Way::Farming ? 0.98f : 0.82f;
        float cg = g.way == core::Way::Farming ? 0.76f : 0.74f;
        float cb = g.way == core::Way::Farming ? 0.38f : 0.58f;
        float alert = 0.0f;
        if (g.hunger > 0.1) {
            cr = 0.94f;
            cg = 0.24f;
            cb = 0.18f;
            alert = 1.0f;
        } else if (g.food_year < 0.95) {
            cr = 1.0f;
            cg = 0.50f;
            cb = 0.14f;
            alert = 0.55f;
        }

        const float pop_norm = static_cast<float>(std::clamp(log_pop / 4.0, 0.0, 1.0));
        const float seed_hash = static_cast<float>((g.cell * 1103515245u + 12345u) & 0xFFFFu) / 65535.0f;

        float *out = dst + i * kStride;
        out[0] = static_cast<float>(col_x.x);
        out[1] = static_cast<float>(col_y.x);
        out[2] = static_cast<float>(col_z.x);
        out[3] = static_cast<float>(origin.x);
        out[4] = static_cast<float>(col_x.y);
        out[5] = static_cast<float>(col_y.y);
        out[6] = static_cast<float>(col_z.y);
        out[7] = static_cast<float>(origin.y);
        out[8] = static_cast<float>(col_x.z);
        out[9] = static_cast<float>(col_y.z);
        out[10] = static_cast<float>(col_z.z);
        out[11] = static_cast<float>(origin.z);
        out[12] = cr;
        out[13] = cg;
        out[14] = cb;
        out[15] = 1.0f;
        out[16] = pop_norm;
        out[17] = static_cast<float>(static_cast<int>(g.way));
        out[18] = alert;
        out[19] = g.survival.mobile() ? (g.survival.home == core::Home::Band ? -1.0f : -2.0f) :
                                      static_cast<float>(static_cast<int>(level));
        (void)seed_hash;
    }
    mm->set_buffer(settlement_buffer_);
}

Dictionary SimCore::get_rivers() const {
    Dictionary d;
    PackedVector3Array from, to;
    PackedFloat32Array flow, ratio;
    PackedByteArray passage, mouth, populated;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (s.has_planet && s.grid) {
        const int n = s.grid->cell_count();
        for (const auto &r : s.rivers) {
            if (r.cell < 0 || r.cell >= n || r.to < 0 || r.to >= n) continue;
            from.push_back(to_godot(s.grid->center(r.cell)));
            to.push_back(to_godot(s.grid->center(r.to)));
            flow.push_back(r.flow_km3);
            ratio.push_back(r.ratio);
            populated.push_back(r.populated ? 1 : 0);
            passage.push_back(static_cast<uint8_t>(r.passage));
            mouth.push_back(s.elevation[r.to] <= s.society.sea_level_m ? 1 : 0);
        }
    }
    d["from"] = from;
    d["to"] = to;
    d["flow_km3"] = flow;
    d["ratio"] = ratio;
    d["passage"] = passage;
    d["mouth"] = mouth;
    d["populated"] = populated;
    return d;
}

// Only the open weather panel asks for these. Avoid rebuilding six sets of
// place names, change lists and vectors on every frame of ordinary play.
Array SimCore::get_weather_traces() const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap->grid) return out;
    const auto &so = snap->society;
    for (const auto &t : so.weather_traces) {
        const auto e = std::find_if(so.record.begin(), so.record.end(), [&](const auto &r) { return r.id == t.record; });
        if (e == so.record.end()) continue;
        Dictionary trace;
        trace["record"] = t.record;
        trace["title"] = String::utf8(e->title.c_str());
        trace["years"] = e->years;
        trace["open"] = e->open;
        trace["first_count_years"] = core::first_food_count(so, *snap->grid, snap->params.radius_km, t.record);
        trace["direction"] = to_godot(e->place);
        trace["downwind"] = to_godot(t.downwind);
        trace["turn"] = t.turn;
        trace["tool"] = static_cast<int>(t.tool);
        trace["rain"] = core::tool_rules(t.tool).rain_mm > 0.0;
        Array changes;
        for (const auto &c : t.changes) {
            Dictionary change;
            change["group"] = c.group;
            change["cell"] = c.cell;
            change["direction"] = to_godot(snap->grid->center(c.cell));
            change["place"] = String::utf8(c.place.c_str());
            change["population"] = c.population;
            change["local"] = c.local;
            change["downwind"] = c.downwind;
            changes.push_back(change);
        }
        trace["changes"] = changes;
        out.push_back(trace);
    }
    return out;
}

// One entry of the record or its archive, for the interface.
Dictionary SimCore::record_entry(const core::RecordEntry &e) const {
    Dictionary r;
    r["id"] = e.id;
    r["years"] = e.years;
    r["updated_years"] = e.updated_years;
    r["kind"] = static_cast<int>(e.kind);
    r["title"] = String::utf8(e.title.c_str());
    r["text"] = String::utf8(e.text.c_str());
    r["cause"] = String::utf8(e.cause.c_str());
    r["effect"] = String::utf8(e.effect.c_str());
    r["next"] = String::utf8(e.next.c_str());
    r["has_place"] = e.has_place;
    r["direction"] = to_godot(e.place);
    r["has_before"] = e.has_before;
    r["before_people"] = e.before_people;
    r["before_food_year"] = e.before_food_year;
    r["before_harvest"] = e.before_harvest;
    r["has_after"] = e.has_after;
    r["after_people"] = e.after_people;
    r["after_food_year"] = e.after_food_year;
    r["after_harvest"] = e.after_harvest;
    r["problem"] = e.problem;
    r["open"] = e.open;
    r["people"] = e.people;
    r["cause_record"] = e.cause_record;
    // A bridge's entry: the river cell it spans, so the way there is to the bridge itself.
    if (held_->grid)
        for (const core::Bridge &b : held_->society.bridges)
            if (b.record == e.id && b.cell >= 0 && b.cell < held_->grid->cell_count())
                r["bridge"] = to_godot(held_->grid->center(b.cell));
    return r;
}

Array SimCore::get_record() const {
    Array out;
    for (const auto &e : held_->society.record) out.push_back(record_entry(e));
    return out;
}

// The chronicle (sim/digest.h): the record and its archive gathered, ranked and paged.
Dictionary SimCore::get_chronicle(const Dictionary &query) const {
    Dictionary out;
    if (!held_->grid) return out;
    namespace digest = core::digest;
    digest::Query q;
    q.from_years = static_cast<double>(query.get("from_years", q.from_years));
    q.to_years = static_cast<double>(query.get("to_years", q.to_years));
    q.min_weight = static_cast<double>(query.get("min_weight", q.min_weight));
    q.followed_only = static_cast<bool>(query.get("followed_only", false));
    q.by_weight = static_cast<bool>(query.get("by_weight", false));
    q.offset = static_cast<int>(query.get("offset", 0));
    q.limit = static_cast<int>(query.get("limit", q.limit));
    const digest::Chronicle c = digest::chronicle(held_->society, *held_->grid, q);
    Array moments;
    for (const digest::Moment &m : c.moments) {
        Dictionary d = record_entry(*m.lead);
        d["count"] = m.count;
        d["first_years"] = m.first_years;
        d["last_years"] = m.last_years;
        d["weight"] = m.weight;
        d["followed"] = m.followed;
        moments.push_back(d);
    }
    out["moments"] = moments;
    out["total_moments"] = c.total_moments;
    out["total_entries"] = c.total_entries;
    out["held"] = c.held;
    out["dropped"] = static_cast<int64_t>(c.dropped);
    out["dropped_lasting"] = static_cast<int64_t>(c.dropped_lasting);
    out["unrecorded"] = static_cast<int64_t>(c.unrecorded);
    out["span_entries"] = c.span_entries;
    out["earliest_years"] = c.earliest_years;
    PackedInt32Array by_kind;
    for (int n : c.by_kind) by_kind.push_back(n);
    out["by_kind"] = by_kind;
    return out;
}

// An entry wherever it is kept, what it grew from and what grew from it. Empty when it is gone.
Dictionary SimCore::get_record_story(int id) const {
    Dictionary out;
    const core::RecordEntry *at = core::digest::find(held_->society, id);
    if (!at) return out;
    out["entry"] = record_entry(*at);
    Array before, after;
    bool cause_missing = false;
    for (const core::RecordEntry *e : core::digest::grew_from(held_->society, id, 6, &cause_missing)) before.push_back(record_entry(*e));
    for (const core::RecordEntry *e : core::digest::led_to(held_->society, id, 6)) after.push_back(record_entry(*e));
    out["grew_from"] = before;
    out["led_to"] = after;
    out["cause_missing"] = cause_missing;
    out["dropped"] = static_cast<int64_t>(held_->society.archive.dropped());
    return out;
}

Array SimCore::get_news_feed() const {
    Array out;
    const auto &feed = held_->society.news.feed;
    for (auto it = feed.rbegin(); it != feed.rend(); ++it) {
        Dictionary r;
        r["id"] = it->id;
        r["years"] = it->years;
        r["first_years"] = it->first_years;
        r["kind"] = it->kind;
        r["tier"] = static_cast<int>(it->tier);
        r["weight"] = it->weight;
        r["threshold"] = it->threshold;
        r["followed"] = it->followed;
        r["acted"] = it->acted;
        r["paused"] = it->paused;
        r["slowed"] = it->slowed;
        r["summary"] = it->summary;
        r["count"] = it->count;
        r["people"] = it->people;
        r["place_name"] = String::utf8(it->place_name.c_str());
        r["title"] = String::utf8(it->title.c_str());
        r["has_place"] = it->has_place;
        r["direction"] = to_godot(it->place);
        r["problem"] = it->problem;
        r["group_id"] = it->group_id;
        r["people_id"] = it->people_id;
        if (it->has_place && held_->grid)   // news of a bridge: the bridge itself, as in get_record
            for (const core::Bridge &b : held_->society.bridges)
                if (b.cell >= 0 && b.cell < held_->grid->cell_count() && std::abs(b.years - it->years) < 0.01 &&
                    core::length(held_->grid->center(b.cell) - it->place) < 1e-9)
                    r["bridge"] = r["direction"];
        out.push_back(r);
    }
    return out;
}

// The route and pair dictionaries' keys, made once: a key made from a C string for each
// entry was half of a fetch's time on a world of 14,000 routes. Never destroyed, as the pool.
struct TradeKeys {
    const Variant id{String("id")};
    const Variant from{String("from")};
    const Variant to{String("to")};
    const Variant good{String("good")};
    const Variant open{String("open")};
    const Variant since{String("since")};
    const Variant closed_years{String("closed_years")};
    const Variant closed_why{String("closed_why")};
    const Variant land_days{String("land_days")};
    const Variant river_days{String("river_days")};
    const Variant sea_days{String("sea_days")};
    const Variant delivered{String("delivered")};
    const Variant sent_last{String("sent_last")};
    const Variant arrived_last{String("arrived_last")};
    const Variant sent{String("sent")};
    const Variant arrived{String("arrived")};
    const Variant total{String("total")};
    const Variant carried_bits{String("carried_bits")};
    const Variant record{String("record")};
    const Variant storm_record{String("storm_record")};
    const Variant carried_last_season{String("carried_last_season")};
    const Variant from_port{String("from_port")};
    const Variant to_port{String("to_port")};
    const Variant path{String("path")};
    const Variant wet{String("wet")};
    const Variant modes{String("modes")};
    const Variant a{String("a")};
    const Variant b{String("b")};
    const Variant sea{String("sea")};
    const Variant routes{String("routes")};
    const Variant traffic{String("traffic")};
    const Variant main_good{String("main_good")};
    const Variant main_amount{String("main_amount")};
    const Variant sig{String("sig")};
    const Variant wet_first{String("wet_first")};
    const Variant wet_last{String("wet_last")};
    const Variant pairs{String("pairs")};
};
static const TradeKeys &trade_keys() {
    static const TradeKeys *keys = new TradeKeys;
    return *keys;
}

// Sprint 11: one route as the view reads it: its cells, which of them are sea, and its ports.
static Dictionary trade_route_dict(const core::Snapshot &s, const core::Route &r, const core::GroupsByCell &by_cell) {
    const TradeKeys &K = trade_keys();
    const core::Society &so = s.society;
    const int cells = s.grid->cell_count();
    Dictionary x;
    x[K.id] = r.id;
    x[K.from] = r.from;
    x[K.to] = r.to;
    x[K.good] = r.good;
    x[K.open] = r.open;
    x[K.since] = r.since;
    x[K.closed_years] = r.closed_years;
    x[K.closed_why] = String::utf8(r.closed_why.c_str());
    x[K.land_days] = r.land;
    x[K.river_days] = r.river;
    x[K.sea_days] = r.sea;
    x[K.delivered] = r.delivered;
    x[K.sent_last] = r.sent_last;
    x[K.arrived_last] = r.arrived_last;
    x[K.sent] = r.sent;
    x[K.arrived] = r.arrived;
    x[K.total] = r.total;
    x[K.carried_bits] = static_cast<int64_t>(r.carried_bits);
    x[K.record] = r.record;
    x[K.storm_record] = r.storm_record;
    x[K.carried_last_season] = (r.carried_bits & 1u) != 0;
    int32_t from_port = r.from;
    int32_t to_port = r.to;
    if (r.sea > 0.0 && !r.path.empty()) {
        int32_t embark_cell = -1, land_cell = -1;
        core::route_port_cells(r, s.elevation, so.sea_level_m, embark_cell, land_cell);
        from_port = core::resolve_port_group(so, *s.grid, embark_cell, r.from, &by_cell);
        to_port = core::resolve_port_group(so, *s.grid, land_cell, r.to, &by_cell);
    }
    x[K.from_port] = from_port;
    x[K.to_port] = to_port;
    PackedVector3Array path;
    PackedByteArray wet, modes;
    for (const int32_t c : r.path) {
        if (c < 0 || c >= cells) continue;
        path.push_back(to_godot(s.grid->center(c)));
        wet.push_back(s.elevation[c] <= so.sea_level_m ? 1 : 0);
    }
    x[K.path] = path;
    x[K.wet] = wet;
    for (core::TravelMode mode : r.modes) modes.push_back(static_cast<uint8_t>(mode));
    x[K.modes] = modes;
    return x;
}

// Sprint 11: the routes goods take (open, and closed ones for a while), each with its cells and
// which of them are sea.
Dictionary SimCore::get_trade_manifest(int id) const {
    const auto snap = current_snapshot();
    const auto &so = snap->society;
    if (!so.trade_lens) return {};
    const auto route = std::find_if(so.routes.begin(), so.routes.end(), [id](const auto &r) { return id == r.id; });
    if (route == so.routes.end() || route->cargo_years < 0.0) return {};
    PackedStringArray stops;
    for (int gid : route->hops) {
        const auto *g = so.group(gid);
        stops.push_back(g ? String::utf8((g->name.empty() ? g->place : g->name).c_str()) : String("a former settlement"));
    }
    Dictionary result;
    result["years"] = route->cargo_years;
    result["sent"] = route->cargo_sent;
    result["arrived"] = route->cargo_arrived;
    result["stops"] = stops;
    return result;
}

Dictionary SimCore::get_acumen_project(int group, int kind) const {
    const auto snap = current_snapshot();
    const auto &so = snap->society;
    const auto plan = so.plan_project(group, kind);
    Dictionary d;
    d["available"] = plan.ready && so.can_pay_acumen(core::Society::cost(kind));
    d["text"] = String::utf8(plan.text.c_str());
    if (kind == core::Society::StoneCircle && plan.ready && snap->grid) {
        const auto *host = so.group(group);
        const auto at = snap->grid->center(plan.a);
        const bool sacred = host && std::any_of(so.myths.begin(), so.myths.end(), [&](const auto &m) {
            return m.people == host->people && m.blessed &&
                   std::acos(std::clamp(core::dot(at, m.place), -1.0, 1.0)) * snap->params.radius_km <= std::max(1.0, m.radius_km);
        });
        if (!sacred) {
            d["available"] = false;
            d["text"] = "Choose the settlement at the sacred site.";
        }
    }
    if (kind == core::Society::Seismograph && snap->grid) {
        if (const auto *p = so.project(kind)) {
            d["station"] = to_godot(snap->grid->center(p->a));
            PackedStringArray signals;
            const auto at = snap->grid->center(p->a);
            for (const auto &g : snap->ground_sights) {
                if (std::acos(std::clamp(core::dot(at, g.at), -1.0, 1.0)) * snap->params.radius_km > 400.0) continue;
                if (g.stirring || g.since_years >= 0.0)
                    signals.push_back(String::utf8(g.name.c_str()) + (g.stirring ? " (stirring)" : " (previous event)"));
            }
            d["signals"] = signals;
        }
    }
    return d;
}

// Where trains and steamers run, for industry_view.gd: the cells of each line, and of each crossing steamers serve.
Array SimCore::get_industry_lines() const {
    Array out;
    const auto snap = current_snapshot();
    if (!snap->has_planet || !snap->grid) return out;
    const core::Society &so = snap->society;
    const int cells = snap->grid->cell_count();
    const auto add = [&](const core::TradeLink &l, bool sea, bool running, double load) {
        PackedVector3Array path;
        for (size_t i = 0; i < l.path.size(); ++i) {
            const int32_t c = l.path[i];
            if (c < 0 || c >= cells) continue;
            if (sea && !(i < l.modes.size() ? l.modes[i] == core::TravelMode::Sea : i > 0 && l.modes[i - 1] == core::TravelMode::Sea))
                continue;
            path.push_back(to_godot(snap->grid->center(c)));
        }
        if (path.size() < 2) return;
        Dictionary e;
        e["path"] = path;
        e["sea"] = sea;
        e["running"] = running;
        e["load"] = load;
        e["a"] = l.a;
        e["b"] = l.b;
        out.push_back(e);
    };
    for (const core::industry::Rail &line : so.industry.rails) {
        for (const core::TradeLink &l : so.links)
            if (l.a == line.a && l.b == line.b && l.sea <= 0.0 && l.land > 0.0) {
                add(l, false, line.running != 0, line.carried_last);
                break;
            }
    }
    // Steamers cross only where one end's ships were mended and fuelled this year (not merely built), read from
    // the villages themselves: the links' own flags are not saved, so a loaded game has none until a season runs.
    for (const core::TradeLink &l : so.links) {
        if (l.sea <= 0.0) continue;
        const core::Group *a = so.group(l.a), *b = so.group(l.b);
        const core::People *sailor = so.people_of(l.sailor);
        if (a && b && sailor && sailor->sail_since >= 0.0 && (a->works.sailing() || b->works.sailing()))
            add(l, true, true, 0.0);
    }
    return out;
}

Dictionary SimCore::get_census() const {
    const auto snap = current_snapshot();
    const auto &so = snap->society;
    Dictionary d;
    d["season"] = so.census_season;
    d["count"] = static_cast<int64_t>(so.census.size());
    if (so.census_season < 0 || !snap->grid) return d;
    PackedStringArray names;
    PackedFloat64Array population, reserves;
    PackedVector3Array directions;
    for (const auto &row : so.census) {
        names.push_back(String::utf8(row.name.c_str()));
        population.push_back(row.population);
        reserves.push_back(row.reserves);
        directions.push_back(to_godot(snap->grid->center(row.cell)));
    }
    d["name"] = names;
    d["population"] = population;
    d["reserves"] = reserves;
    d["direction"] = directions;
    return d;
}

Dictionary SimCore::get_atlas() const {
    const auto snap = current_snapshot();
    const auto &so = snap->society;
    Dictionary result;
    result["season"] = so.atlas_season;
    if (so.atlas_season < 0 || !snap->grid) return result;
    const auto survey = so.survey_atlas(*snap->grid, snap->elevation);
    Array changed;
    size_t i = 0, j = 0;
    while (i < so.atlas.size() || j < survey.size()) {
        const auto *past = i < so.atlas.size() ? &so.atlas[i] : nullptr;
        const auto *now = j < survey.size() ? &survey[j] : nullptr;
        if (past && now && past->cell < now->cell) now = nullptr;
        if (past && now && now->cell < past->cell) past = nullptr;
        if (past) ++i;
        if (now) ++j;
        if (past && now && past->features == now->features && past->name == now->name) continue;
        Dictionary row;
        const auto cell = past ? past->cell : now->cell;
        row["before"] = past ? past->features : 0;
        row["after"] = now ? now->features : 0;
        row["before_name"] = past ? String::utf8(past->name.c_str()) : String();
        row["after_name"] = now ? String::utf8(now->name.c_str()) : String();
        row["direction"] = to_godot(snap->grid->center(cell));
        row["cell"] = cell;
        changed.push_back(row);
    }
    result["changes"] = changed;
    result["surveyed"] = static_cast<int64_t>(so.atlas.size());
    return result;
}

Dictionary SimCore::get_reserve_charter(int id) const {
    const auto snap = current_snapshot();
    const auto &so = snap->society;
    Dictionary result;
    auto members = so.charter_members(id);
    result["available"] = so.can_inspire(id, core::Society::reserve_charter);
    for (const auto &charter : so.reserve_charters) {
        if (std::find(charter.members.begin(), charter.members.end(), id) == charter.members.end()) continue;
        result["remaining"] = charter.until - so.season;
        members = charter.members;
        break;
    }
    PackedStringArray names;
    for (int gid : members) {
        const auto *g = so.group(gid);
        if (g) names.push_back(String::utf8((g->name.empty() ? g->place : g->name).c_str()));
    }
    result["members"] = names;
    return result;
}

Array SimCore::get_trade_routes(double min_carried, bool with_closed) const {
    Array routes;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return routes;
    const core::GroupsByCell by_cell(s.society);  // planetwide: each port found by its cell, not by a pass over every group
    for (const core::Route &r : s.society.routes) {
        if (r.open && r.arrived_last + r.arrived < min_carried) continue;
        if (!r.open && !with_closed && r.sea <= 0.0) continue;
        routes.push_back(trade_route_dict(s, r, by_cell));
    }
    return routes;
}

// Planetwide sprint: the pairs used to be gathered in the view's script, about 90 ms a fetch on a
// world of 14,000 routes; here a few. Pairs come in the order their first route comes.
Dictionary SimCore::get_trade_view(double now_years, double shown_closed_years) const {
    const TradeKeys &K = trade_keys();
    Dictionary out;
    Array routes;
    Dictionary pairs;
    out[K.routes] = routes;
    out[K.pairs] = pairs;
    const std::shared_ptr<const core::Snapshot> held = current_snapshot();
    const core::Snapshot &s = *held;
    if (!s.has_planet || !s.grid) return out;
    const core::Society &so = s.society;
    const int cells = s.grid->cell_count();
    const core::GroupsByCell by_cell(so);
    struct Way {
        int32_t a = 0, b = 0;
        std::vector<int32_t> cells;
        std::vector<uint8_t> modes;
        Dictionary pair;
    };
    std::vector<Way> ways;
    std::unordered_map<uint64_t, std::vector<int32_t>> by_hash;
    std::vector<int32_t> way_cells;
    std::vector<uint8_t> way_modes;
    for (const core::Route &r : so.routes) {
        const Dictionary x = trade_route_dict(s, r, by_cell);
        routes.push_back(x);
        if (!r.open && now_years - r.closed_years > shown_closed_years) continue;
        const int32_t a = std::min(r.from, r.to), b = std::max(r.from, r.to);
        const bool flip = r.from != a;
        way_cells.clear();
        for (const int32_t c : r.path)
            if (c >= 0 && c < cells) way_cells.push_back(c);
        way_modes.clear();
        for (core::TravelMode mode : r.modes) way_modes.push_back(static_cast<uint8_t>(mode));
        if (flip) {
            std::reverse(way_cells.begin(), way_cells.end());
            std::reverse(way_modes.begin(), way_modes.end());
        }
        uint64_t h = core::kFnvOffset;
        core::fnv1a(h, &a, sizeof a);
        core::fnv1a(h, &b, sizeof b);
        core::fnv1a(h, way_cells.data(), way_cells.size() * sizeof(int32_t));
        const uint64_t cells_hash = h;
        core::fnv1a(h, way_modes.data(), way_modes.size());
        std::vector<int32_t> &same = by_hash[h];
        Way *way = nullptr;
        for (const int32_t i : same)
            if (ways[static_cast<size_t>(i)].a == a && ways[static_cast<size_t>(i)].b == b &&
                ways[static_cast<size_t>(i)].cells == way_cells && ways[static_cast<size_t>(i)].modes == way_modes)
                way = &ways[static_cast<size_t>(i)];
        if (!way) {
            same.push_back(static_cast<int32_t>(ways.size()));
            ways.push_back(Way{a, b, way_cells, way_modes, Dictionary()});
            way = &ways.back();
            Dictionary p;
            PackedVector3Array path = x[K.path];
            PackedByteArray wet = x[K.wet];
            PackedByteArray modes = x[K.modes];
            if (flip) {
                path.reverse();
                wet.reverse();
                modes.reverse();
            }
            int64_t wet_first = -1, wet_last = -1;
            for (int64_t i = 0; i < wet.size(); ++i)
                if (wet[i] == 1) {
                    if (wet_first < 0) wet_first = i;
                    wet_last = i;
                }
            p[K.a] = a;
            p[K.b] = b;
            p[K.sea] = r.sea > 0.0;
            p[K.routes] = Array();
            p[K.path] = path;
            p[K.wet] = wet;
            p[K.modes] = modes;
            p[K.open] = false;
            p[K.traffic] = 0.0;
            p[K.main_good] = -1;
            p[K.main_amount] = -1.0;
            p[K.sig] = static_cast<int64_t>(cells_hash);  // the way's cells: the same path, the same placing
            p[K.wet_first] = wet_first;
            p[K.wet_last] = wet_last;
            way->pair = p;
            String key = vformat("%d-%d-%x", a, b, static_cast<int64_t>(h));
            if (same.size() > 1) key += vformat("-%d", static_cast<int64_t>(same.size()));
            pairs[key] = p;
        }
        Dictionary &p = way->pair;
        Array(p[K.routes]).push_back(x);
        const double amount = r.arrived_last + r.arrived;
        if (r.open) {
            p[K.open] = true;
            p[K.traffic] = double(p[K.traffic]) + amount;
            if (amount > double(p[K.main_amount])) {
                p[K.main_amount] = amount;
                p[K.main_good] = r.good;
            }
        }
    }
    return out;
}

// Knowledge travels: one people's culture: how they decide and why, the practices its villages know
// and use (their word for each, whose word, who taught them), its beliefs, and its speech with
// every other people. On demand (the people card), not in every state.
Dictionary SimCore::get_culture(int people) const {
    Dictionary cu;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    const core::Society &so = s.society;
    const core::Species &sp = s.species;
    const core::People *found = so.people_of(people);
    if (!found) return cu;
    const core::People &p = *found;
    const core::PeopleCulture &pc = p.culture;
    cu["polity"] = static_cast<int>(pc.polity);
    cu["polity_name"] = String(core::culture::polity_name(pc.polity));
    cu["polity_why"] = String::utf8(pc.polity_why.c_str());
    cu["polity_since"] = pc.polity_since;
    cu["coordination"] = pc.coordination;
    cu["hierarchy"] = pc.hierarchy;
    cu["tension"] = pc.tension;
    cu["war_lost"] = pc.war_lost;
    cu["legitimacy"] = pc.legitimacy;
    int written = 0, custom = 0;
    for (const auto &g : so.groups)
        if (g.people == p.id) {
            written += g.culture.uses(core::culture::kWrittenLaw) ? 1 : 0;
            custom += g.culture.uses(core::culture::kMemoryKeeping) ? 1 : 0;
        }
    cu["law"] = written > 0 ? "written" : custom > 0 ? "custom" : "";
    String seat_place;
    for (const auto &g : so.groups)
        if (g.id == pc.seat) seat_place = String::utf8((g.name.empty() ? g.place : g.name).c_str());
    cu["seat_place"] = seat_place;
    Array practices;
    for (int k = 0; k < core::culture::kPractices; ++k) {
        int using_n = 0, knowing = 0;
        std::array<int, core::culture::kLastAgainst + 1> against{};  // villages that know it and don't use it, by the reason
        for (const auto &g : so.groups)
            if (g.people == p.id) {
                using_n += g.culture.uses(k) ? 1 : 0;
                knowing += g.culture.knows(k) ? 1 : 0;
                if (g.culture.knows(k) && !g.culture.uses(k)) ++against[std::min<size_t>(g.culture.against[k], against.size() - 1)];
            }
        if (knowing == 0) continue;
        Dictionary pr;
        pr["practice"] = k;
        pr["name"] = String(core::culture::practice_name(k));
        pr["short"] = String(core::culture::practice_short(k));
        pr["does"] = String(core::culture::practice_does(k));
        pr["villages"] = using_n;
        pr["knowing"] = knowing;
        // Why most of those who know it don't use it ("" when they all do, or are only now taking it up).
        size_t most = static_cast<size_t>(core::culture::Against::Unknown);
        for (size_t w = 0; w < against.size(); ++w)
            if (against[w] > against[most]) most = w;
        pr["why_not"] = String::utf8(core::culture::why_not(k, static_cast<uint8_t>(most)).c_str());
        pr["word"] = String::utf8(pc.word[k].c_str());
        pr["word_from"] = pc.word_from[k] >= 0 && pc.word_from[k] != p.id
                              ? String::utf8(core::people_label(so, sp, pc.word_from[k]).c_str()) : String();
        pr["learned_from"] = pc.learned_from[k] >= 0 && pc.learned_from[k] != p.id
                                 ? String::utf8(core::people_label(so, sp, pc.learned_from[k]).c_str()) : String();
        pr["own"] = pc.learned_from[k] == p.id;   // they worked it out themselves
        pr["since"] = pc.practice_since[k];
        pr["record"] = pc.practice_record[k];
        int32_t sample_group = -1;
        float best_use = -1.0f;
        for (const auto &g : so.groups)
            if (g.people == p.id && g.culture.knows(k) && g.culture.use[k] > best_use) {
                best_use = g.culture.use[k];
                sample_group = g.id;
            }
        int32_t people_annal = -1;
        for (int32_t ai = 0; ai < static_cast<int32_t>(so.annals.size()); ++ai) {
            const auto &a = so.annals[static_cast<size_t>(ai)];
            if (a.practice == k && a.people == p.id &&
                (a.kind == core::culture::AnnalKind::WorkedOut || a.kind == core::culture::AnnalKind::Learned ||
                 a.kind == core::culture::AnnalKind::Carried)) {
                people_annal = ai;
                break;
            }
        }
        pr["sample_group"] = sample_group;
        pr["annal"] = people_annal;
        practices.push_back(pr);
    }
    cu["practices"] = practices;
    Array beliefs;
    for (int b = 0; b < core::culture::kBeliefs; ++b) {
        if (pc.belief[b] < 0.15f) continue;
        Dictionary be;
        be["belief"] = b;
        be["name"] = String(core::culture::belief_name(b));
        be["does"] = String(core::culture::belief_does(b));
        be["strength"] = pc.belief[b];
        be["held"] = pc.belief[b] >= core::culture::kBeliefHeld;
        be["record"] = pc.belief_record[b];
        beliefs.push_back(be);
    }
    cu["beliefs"] = beliefs;
    Array speech;
    for (const auto &q : so.peoples) {
        if (q.id == p.id || q.groups <= 0) continue;
        Dictionary sd;
        sd["people"] = q.id;
        sd["name"] = String::utf8(core::people_label(so, sp, q.id).c_str());
        sd["apart"] = core::speech_apart(so, p.id, q.id, s.era_years);
        sd["understanding"] = core::understanding(so, p.id, q.id, s.era_years);
        speech.push_back(sd);
    }
    cu["speech"] = speech;
    return cu;
}

// What one place does with what it knows (the technology web): the practices it uses, those it knows and
// doesn't use, with its own reason, and what its trouble is driving it to try. The Chronicles don't name
// a thing no one there has worked out yet.
namespace {

bool practice_world_known(const core::Society &so, int p) {
    if (p < 0 || p >= core::culture::kPractices) return false;
    for (const auto &g : so.groups)
        if (g.culture.knows(p)) return true;
    for (const auto &f : so.first_uses)
        if (f.practice == p) return true;
    for (const auto &a : so.annals)
        if (a.practice == p) return true;
    return false;
}

String annal_place_name(const core::Snapshot &s, int32_t group_id, int32_t cell) {
    if (group_id >= 0) {
        if (const core::Group *g = s.society.group(group_id)) {
            const std::string &n = g->name.empty() ? g->place : g->name;
            if (!n.empty()) return String::utf8(n.c_str());
        }
    }
    if (cell >= 0 && s.grid && cell < s.grid->cell_count()) {
        for (const auto &g : s.society.groups)
            if (g.cell == cell) {
                const std::string &n = g.name.empty() ? g.place : g.name;
                if (!n.empty()) return String::utf8(n.c_str());
            }
        return String::utf8(core::region_name(s.config.seed, s.grid->center(cell), &s.society.names).c_str());
    }
    return String("an older place");
}

String annal_kind_str(core::culture::AnnalKind k) {
    using core::culture::AnnalKind;
    switch (k) {
        case AnnalKind::WorkedOut: return "worked_out";
        case AnnalKind::Learned: return "learned";
        case AnnalKind::Carried: return "carried";
        case AnnalKind::Lapsed: return "lapsed";
        case AnnalKind::Refused: return "refused";
        case AnnalKind::Lost: return "lost";
    }
    return "unknown";
}

String annal_how_label(const core::Snapshot &s, const core::culture::Annal &a) {
    using core::culture::AnnalKind;
    using core::culture::LearnWay;
    switch (a.kind) {
        case AnnalKind::WorkedOut:
            if (a.from_annal >= 0 && static_cast<size_t>(a.from_annal) < s.society.annals.size()) {
                const auto &src = s.society.annals[static_cast<size_t>(a.from_annal)];
                return String("Worked out after hearing of it from ") + annal_place_name(s, src.group, src.cell);
            }
            return "Worked out here";
        case AnnalKind::Learned: {
            const String from_p = a.from_cell >= 0 ? annal_place_name(s, -1, a.from_cell)
                                                   : (a.from_annal >= 0 && static_cast<size_t>(a.from_annal) < s.society.annals.size()
                                                          ? annal_place_name(s, s.society.annals[static_cast<size_t>(a.from_annal)].group,
                                                                             s.society.annals[static_cast<size_t>(a.from_annal)].cell)
                                                          : String());
            if (a.how == static_cast<uint8_t>(LearnWay::War))
                return from_p.is_empty() ? String("Seen across a war front") : String("Seen in war against ") + from_p;
            if (a.how == static_cast<uint8_t>(LearnWay::GreatPerson))
                return from_p.is_empty() ? String("Taught by a Great Person") : String("Taught by a Great Person from ") + from_p;
            return from_p.is_empty() ? String("Learned along a trade link") : String("Learned by trade from ") + from_p;
        }
        case AnnalKind::Carried: {
            const String from_p = a.from_cell >= 0 ? annal_place_name(s, -1, a.from_cell) : String();
            return from_p.is_empty() ? String("Carried by migrants") : String("Carried by migrants from ") + from_p;
        }
        case AnnalKind::Lapsed: return "Fell out of use";
        case AnnalKind::Refused: return "Known a century without use";
        case AnnalKind::Lost: return "Forgotten";
    }
    return "";
}

// A village's workshops, engines, line and ships for its page: what they work and are short of, who sends
// it and who buys, and what has happened to them.
Dictionary industry_to_dict(const core::Snapshot &s, const core::Group &g) {
    namespace ind = core::industry;
    namespace eco = core::economy;
    const ind::Works &w = g.works;
    Dictionary d;
    d["open"] = w.open();
    d["makes"] = String(w.recipe == ind::Recipe::Cloth ? "cloth" : "ironware");
    d["hands"] = static_cast<int>(std::lround(w.hands));
    d["made"] = w.made_last;
    d["drive"] = String(w.drive == ind::Drive::Steam ? "engines" : w.drive == ind::Drive::Water ? "the stream"
                        : w.drive == ind::Drive::Wind ? "the wind" : "hand");
    d["why"] = w.idle == ind::Idle::Working ? String() : String(ind::idle_words(w.idle));
    d["skill"] = w.skill;
    d["engines"] = static_cast<int>(std::lround(w.engines));
    d["steam"] = w.steam;
    d["line"] = static_cast<int>(w.line);
    d["fleet"] = w.fleet;
    d["sailing"] = w.sailing();
    d["fleet_why"] = w.sailing() ? String() : String(ind::idle_words(w.ships == ind::Idle::Working ? ind::Idle::Upkeep : w.ships));
    Array lines;
    for (const ind::Rail &l : s.society.industry.rails) {
        if (l.a != g.id && l.b != g.id) continue;
        Dictionary e;
        e["to"] = annal_place_name(s, l.a == g.id ? l.b : l.a, -1);
        e["running"] = l.running != 0;
        e["why"] = l.running ? String() : String(ind::idle_words(static_cast<ind::Idle>(l.why)));
        e["carried"] = l.carried_last;
        lines.push_back(e);
    }
    d["lines"] = lines;
    // What the works use, what came by road or water last year, and from whom; and what was once sent and stopped.
    Array needs;
    if (w.open() || w.engines >= 1.0f) {
        const int goods[3] = {eco::kIron, eco::kTimber, w.recipe == ind::Recipe::Cloth ? eco::kFiber : eco::kCoal};
        for (const int k : goods) {
            const double want = ind::input_wanted(g, k);
            double came = 0.0;
            PackedStringArray from, cut;
            for (const core::Route &r : s.society.routes) {
                if (r.to != g.id || r.good != k) continue;
                if (r.open && r.arrived_last > 0.0) {
                    came += r.arrived_last;
                    if (from.size() < 3) from.push_back(annal_place_name(s, r.from, -1));
                } else if (!r.open && !r.closed_why.empty() && cut.size() < 2) {
                    cut.push_back(annal_place_name(s, r.from, -1) + String(" (") + String::utf8(r.closed_why.c_str()) + ")");
                }
            }
            if (want < 1.0 && came < 1.0) continue;
            // Not what they would like but never had: coal no one can reach is no part of the chain.
            if (came < 1.0 && g.econ.last.used[static_cast<size_t>(k)] < 1.0 && cut.is_empty()) continue;
            Dictionary e;
            e["good"] = String(eco::good_name(k));
            e["want"] = want;
            e["used"] = g.econ.last.used[static_cast<size_t>(k)];
            e["came"] = came;
            e["from"] = from;
            e["cut"] = cut;
            needs.push_back(e);
        }
    }
    d["needs"] = needs;
    PackedStringArray buyers;
    for (const core::Route &r : s.society.routes)
        if (r.from == g.id && r.good == eco::kWares && r.open && r.arrived_last > 0.0 && buyers.size() < 4)
            buyers.push_back(annal_place_name(s, r.to, -1));
    d["buyers"] = buyers;
    Array history;
    for (const ind::Event &ev : w.history) {
        String what;
        const String why = ev.why <= ind::kLastIdle ? String(ind::idle_words(static_cast<ind::Idle>(ev.why))) : String();
        switch (static_cast<ind::Kind>(ev.kind)) {
            case ind::Kind::Opened: what = String("Workshops opened, making ") + (ev.why == static_cast<uint8_t>(ind::Recipe::Cloth) ? "cloth" : "ironware"); break;
            case ind::Kind::Stood: what = String("The benches stood empty: ") + why; break;
            case ind::Kind::Resumed: what = "Work began again"; break;
            case ind::Kind::Closed: what = "The workshops fell to ruin"; break;
            case ind::Kind::Engines: what = "The first engine was raised"; break;
            case ind::Kind::Line: what = String("A line was laid to ") + annal_place_name(s, ev.other, -1); break;
            case ind::Kind::LineLost: what = String("The line to ") + annal_place_name(s, ev.other, -1) + " was given up: " + why; break;
            case ind::Kind::Fleet: what = "The first steamer put out"; break;
            case ind::Kind::FleetLost: what = String("The steamers were laid up: ") + why; break;
        }
        Dictionary e;
        e["years_ago"] = s.era_years - static_cast<double>(ev.years);
        e["text"] = what;
        history.push_back(e);
    }
    d["history"] = history;
    return d;
}

void append_arc(PackedVector3Array &path, const Vector3 &a, const Vector3 &b) {
    if (a.length_squared() < 1e-6f || b.length_squared() < 1e-6f) return;
    const Vector3 na = a.normalized(), nb = b.normalized();
    const float angle = na.angle_to(nb);
    if (angle < 1e-4f) {
        if (path.is_empty()) path.push_back(na);
        return;
    }
    const int steps = std::clamp(static_cast<int>(std::ceil(angle / 0.04f)), 2, 24);
    for (int i = path.is_empty() ? 0 : 1; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        path.push_back(na.slerp(nb, t).normalized());
    }
}

}  // namespace

Dictionary SimCore::get_place_ways(int group) const {
    Dictionary d;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    const core::Society &so = s.society;
    const bool fog = so.mode == core::PlayMode::Chronicles;
    for (const core::Group &g : so.groups) {
        if (g.id != group || (g.survival.mobile() && g.culture.known.none())) continue;
        PackedStringArray uses;
        Array used;
        Array idle;
        Array hearing;
        for (int p = 0; p < core::culture::kPractices; ++p) {
            const size_t q = static_cast<size_t>(p);
            if (!g.culture.knows(p)) {
                if (g.culture.heard[q] >= static_cast<float>(core::culture::kHeardOf) && (!fog || practice_world_known(so, p))) {
                    Dictionary h;
                    h["practice"] = p;
                    h["name"] = String(core::culture::practice_name(p));
                    h["share"] = g.culture.heard[q];
                    const int32_t aid = g.culture.annal[q];
                    if (aid >= 0 && static_cast<size_t>(aid) < so.annals.size()) {
                        const auto &a = so.annals[static_cast<size_t>(aid)];
                        h["from_place"] = annal_place_name(s, a.group, a.cell);
                    }
                    hearing.push_back(h);
                }
                continue;
            }
            const int32_t aid = g.culture.annal[q];
            Dictionary orig;
            if (aid >= 0 && static_cast<size_t>(aid) < so.annals.size()) {
                const auto &a = so.annals[static_cast<size_t>(aid)];
                orig["annal"] = aid;
                orig["kind"] = annal_kind_str(a.kind);
                orig["how"] = annal_how_label(s, a);
                orig["years"] = a.years;
                orig["place"] = annal_place_name(s, a.group, a.cell);
                orig["here"] = a.group == g.id || a.cell == g.cell;
            } else {
                orig["annal"] = -1;
                const bool own = g.culture.from[q] < 0 || g.culture.from[q] == g.people;
                orig["kind"] = own ? "worked_out" : "learned";
                orig["how"] = own ? String("Worked out by their people")
                                  : String("Learned from ") + String::utf8(core::people_label(so, s.species, g.culture.from[q]).c_str());
                orig["years"] = -1.0;
                orig["here"] = false;
            }
            if (g.culture.uses(p)) {
                uses.push_back(core::culture::practice_name(p));
                Dictionary u;
                u["practice"] = p;
                u["name"] = String(core::culture::practice_name(p));
                u["short"] = String(core::culture::practice_short(p));
                u["use"] = g.culture.use[q];
                u["annal"] = orig["annal"];
                u["kind"] = orig["kind"];
                u["how"] = orig["how"];
                u["years"] = orig["years"];
                u["here"] = orig["here"];
                u["place"] = orig["place"];
                used.push_back(u);
                continue;
            }
            Dictionary e;
            e["practice"] = p;
            e["name"] = String(core::culture::practice_name(p));
            e["short"] = String(core::culture::practice_short(p));
            const std::string why = core::culture::why_not(p, g.culture);
            e["why"] = String::utf8(why.empty() ? "They are only now taking it up." : why.c_str());
            e["idle_since"] = g.culture.idle_since[q];
            e["idle_years"] = g.culture.idle_since[q] >= 0.0f ? std::max(0.0, s.era_years - static_cast<double>(g.culture.idle_since[q])) : 0.0;
            e["annal"] = orig["annal"];
            e["kind"] = orig["kind"];
            e["how"] = orig["how"];
            e["years"] = orig["years"];
            e["here"] = orig["here"];
            e["place"] = orig["place"];
            idle.push_back(e);
        }
        // Water, sickness and power (Phase 7): what the village lives with, whatever it knows.
        if (!g.survival.mobile()) {
            const core::civic::Place &c = g.civics;
            Dictionary t;
            t["supply"] = c.supply;
            t["clean"] = c.clean;
            if (c.wells_for >= 1.0f) {
                t["wells_for"] = static_cast<int>(std::lround(c.wells_for));
                t["wells"] = c.wells;
            }
            if (c.drains_for >= 1.0f) {
                t["drains_for"] = static_cast<int>(std::lround(c.drains_for));
                t["drains"] = c.drains;
            }
            Array sickness;
            for (int k = 0; k < core::civic::kSicknesses; ++k) {
                const size_t q = static_cast<size_t>(k);
                const double ago = s.era_years - static_cast<double>(c.struck[q]);
                if (ago < 0.0 || ago > core::civic::kRemembered) continue;
                Dictionary e;
                e["name"] = String(k == core::civic::kFlux ? "the flux" : "spotted fever");
                e["years_ago"] = ago;
                const int32_t o = c.outbreak[q];
                if (o >= 0 && static_cast<size_t>(o) < so.civics.outbreaks.size()) {
                    const core::civic::Epidemic &ep = so.civics.outbreaks[static_cast<size_t>(o)];
                    e["rose_here"] = ep.group == g.id;
                    e["from_place"] = annal_place_name(s, ep.group, ep.cell);
                }
                sickness.push_back(e);
            }
            t["sickness"] = sickness;
            t["shut"] = core::civic::gates_shut(g, s.era_years);
            t["drive"] = String(c.drive == core::civic::Power::Water ? "water" : c.drive == core::civic::Power::Wind ? "wind" : "");
            t["power"] = c.power;
            auto idle_why = [](core::civic::Idle i) {
                switch (i) {
                    case core::civic::Idle::Stream: return String("the stream is too low to turn it");
                    case core::civic::Idle::Wind: return String("there is too little wind for it");
                    case core::civic::Idle::Upkeep: return String("it is out of repair, for want of timber or hands");
                    case core::civic::Idle::Fuel: return String("there is no wood or coal to burn");
                    default: return String();
                }
            };
            t["mill_idle"] = idle_why(c.mill_idle);
            if (g.culture.uses(core::culture::kFurnaces)) {
                t["furnace"] = c.heat >= 0.15f;
                t["furnace_idle"] = idle_why(c.furnace_idle);
            }
            t["lift"] = c.lift;
            t["pump"] = c.pump;
            d["town"] = t;
        }
        // Workshops, engines, lines and ships (Phase 8): only for a village that has had any.
        if (!g.survival.mobile() && (g.works.open() || g.works.engines >= 1.0f || g.works.line > 0 || g.works.fleet > 0.0f ||
                                     !g.works.history.empty()))
            d["industry"] = industry_to_dict(s, g);
        d["uses"] = uses;
        d["used"] = used;
        d["idle"] = idle;
        d["hearing"] = hearing;
        // What they keep and owe (Phase 6). Only what there is: a village with none of it says nothing.
        if (g.culture.keepers >= 1.0f) d["keepers"] = static_cast<int>(std::lround(g.culture.keepers));
        PackedStringArray forgotten;
        for (int p = 0; p < core::culture::kPractices; ++p)
            if (g.culture.lost[static_cast<size_t>(p)] && !g.culture.knows(p)) forgotten.push_back(core::culture::practice_name(p));
        if (!forgotten.is_empty()) d["forgotten"] = forgotten;
        Array loans;  // still owing, either way
        for (const core::counting::Debt &debt : so.accounts.debts) {
            if (debt.state != core::counting::DebtState::Owing || (debt.creditor != g.id && debt.debtor != g.id)) continue;
            Dictionary l;
            l["owes"] = debt.debtor == g.id;
            l["other"] = debt.debtor == g.id ? debt.creditor : debt.debtor;
            l["people_fed"] = static_cast<int>(std::lround((debt.owed - debt.repaid) * 4.0));  // for a season
            loans.push_back(l);
        }
        if (!loans.is_empty()) d["loans"] = loans;
        const int t = g.culture.trying;
        if (t >= 0) {
            d["trying_for"] = String::utf8(core::culture::pushed_by(t, g.culture.route[static_cast<size_t>(t)]).c_str());
            if (!fog || practice_world_known(so, t)) d["trying"] = String(core::culture::practice_name(t));
        }
        break;
    }
    return d;
}

Dictionary SimCore::get_way_story(int group, int practice, int annal_id) const {
    Dictionary d;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    const core::Society &so = s.society;
    if (!s.grid) return d;
    const int cells = s.grid->cell_count();
    auto dir_of = [&](int32_t cell) -> Vector3 {
        return cell >= 0 && cell < cells ? to_godot(s.grid->center(cell)) : Vector3();
    };
    const core::Group *g = group >= 0 ? so.group(group) : nullptr;
    int p = practice;
    int32_t focus_annal = annal_id;
    if (focus_annal >= 0 && static_cast<size_t>(focus_annal) < so.annals.size()) {
        if (p < 0) p = so.annals[static_cast<size_t>(focus_annal)].practice;
    } else {
        focus_annal = -1;
    }
    if (p < 0 || p >= core::culture::kPractices) return d;
    if (so.mode == core::PlayMode::Chronicles && !practice_world_known(so, p)) return d;

    if (g && focus_annal < 0) focus_annal = g->culture.annal[static_cast<size_t>(p)];
    if (focus_annal < 0 && g) {
        // Fallback for older saves or regions without a direct link: find earliest arrival annal for their people.
        for (int32_t i = 0; i < static_cast<int32_t>(so.annals.size()); ++i) {
            const auto &a = so.annals[static_cast<size_t>(i)];
            if (a.practice == p && a.people == g->people &&
                (a.kind == core::culture::AnnalKind::WorkedOut || a.kind == core::culture::AnnalKind::Learned ||
                 a.kind == core::culture::AnnalKind::Carried)) {
                focus_annal = i;
                break;
            }
        }
    }
    const core::culture::Annal *fa =
        focus_annal >= 0 && static_cast<size_t>(focus_annal) < so.annals.size() ? &so.annals[static_cast<size_t>(focus_annal)] : nullptr;
    if (!g && !fa) return d;

    const int32_t focus_people = g ? g->people : fa->people;
    const int32_t focus_cell = g ? g->cell : fa->cell;
    const core::People *pp = so.people_of(focus_people);

    d["valid"] = true;
    d["practice"] = p;
    d["annal"] = focus_annal;
    d["name"] = String(core::culture::practice_name(p));
    d["short"] = String(core::culture::practice_short(p));
    d["does"] = String(core::culture::practice_does(p));
    d["fits"] = String(core::culture::practice_fits(p));
    d["group"] = g ? g->id : (fa && so.group(fa->group) ? fa->group : -1);
    d["place"] = annal_place_name(s, g ? g->id : (fa ? fa->group : -1), focus_cell);
    d["direction"] = dir_of(focus_cell);
    d["people"] = focus_people;
    d["people_name"] = focus_people >= 0 ? String::utf8(core::people_label(so, s.species, focus_people).c_str()) : String();
    if (pp) {
        const auto &pc = pp->culture;
        d["word"] = String::utf8(pc.word[static_cast<size_t>(p)].c_str());
        d["word_from"] = pc.word_from[static_cast<size_t>(p)] >= 0 && pc.word_from[static_cast<size_t>(p)] != pp->id
                             ? String::utf8(core::people_label(so, s.species, pc.word_from[static_cast<size_t>(p)]).c_str())
                             : String();
    } else {
        d["word"] = String();
        d["word_from"] = String();
    }

    // Status and "why not here" (for a live place).
    if (g) {
        const size_t q = static_cast<size_t>(p);
        d["use"] = g->culture.use[q];
        const std::string why = core::culture::why_not(p, g->culture);
        const bool knows = g->culture.knows(p);
        const bool uses = g->culture.uses(p);
        const bool taking = knows && !uses && why.empty();
        d["status"] = uses ? "using" : (taking ? "taking_up" : (knows ? "refused" : "historical"));
        d["why_not"] = String::utf8(taking ? "They are only now taking it up." : why.c_str());
        d["idle_since"] = g->culture.idle_since[q];
        d["idle_years"] = g->culture.idle_since[q] >= 0.0f ? std::max(0.0, s.era_years - static_cast<double>(g->culture.idle_since[q])) : 0.0;
        bool refused_recorded = false;
        const int32_t reg = fa ? fa->region : -1;
        for (const auto &a : so.annals)
            if (a.kind == core::culture::AnnalKind::Refused && a.practice == p &&
                (a.group == g->id || a.cell == g->cell || (reg >= 0 && a.region == reg))) {
                refused_recorded = true;
                break;
            }
        d["refusal_recorded"] = refused_recorded;
    } else {
        d["use"] = 0.0;
        d["status"] = fa->kind == core::culture::AnnalKind::Refused
                          ? "refused"
                          : (fa->kind == core::culture::AnnalKind::Lapsed ? "lapsed"
                             : fa->kind == core::culture::AnnalKind::Lost ? "lost" : "historical");
        d["why_not"] = fa->kind == core::culture::AnnalKind::Refused
                           ? String::utf8(core::culture::why_not(p, fa->route).c_str())
                           : (fa->kind == core::culture::AnnalKind::Lapsed
                                  ? String::utf8(core::culture::lapse_words(p, fa->route).c_str())
                                  : String(fa->kind == core::culture::AnnalKind::Lost ? "The last who knew how are gone." : ""));
        d["idle_since"] = -1.0;
        d["idle_years"] = 0.0;
        d["refusal_recorded"] = fa->kind == core::culture::AnnalKind::Refused;
    }

    // Latest lapse for this people (if any).
    double lapsed_years = -1.0;
    String lapsed_why;
    for (int32_t i = static_cast<int32_t>(so.annals.size()) - 1; i >= 0; --i) {
        const auto &a = so.annals[static_cast<size_t>(i)];
        if (a.kind == core::culture::AnnalKind::Lapsed && a.practice == p && a.people == focus_people) {
            lapsed_years = a.years;
            lapsed_why = String::utf8(core::culture::lapse_words(p, a.route).c_str());
            break;
        }
    }
    d["lapsed_years"] = lapsed_years;
    d["lapsed_why"] = lapsed_why;

    // Walk origin chain backwards from focus_annal (or fa->from_annal if fa is Refused/Lapsed).
    std::vector<int32_t> chain_ids;
    int32_t cur = focus_annal;
    if (fa && (fa->kind == core::culture::AnnalKind::Refused || fa->kind == core::culture::AnnalKind::Lapsed ||
               fa->kind == core::culture::AnnalKind::Lost) && fa->from_annal >= 0)
        cur = fa->from_annal;
    std::set<int32_t> visited;
    while (cur >= 0 && static_cast<size_t>(cur) < so.annals.size() && chain_ids.size() < 64 && visited.insert(cur).second) {
        chain_ids.push_back(cur);
        cur = so.annals[static_cast<size_t>(cur)].from_annal;
    }
    std::reverse(chain_ids.begin(), chain_ids.end());

    Array chain;
    PackedVector3Array path;
    Vector3 prev_dir;
    for (const int32_t id : chain_ids) {
        const auto &a = so.annals[static_cast<size_t>(id)];
        Dictionary hop;
        hop["annal"] = id;
        hop["kind"] = annal_kind_str(a.kind);
        hop["label"] = annal_how_label(s, a);
        hop["place"] = annal_place_name(s, a.group, a.cell);
        hop["people"] = a.people >= 0 ? String::utf8(core::people_label(so, s.species, a.people).c_str()) : String();
        hop["years"] = a.years;
        hop["group"] = so.group(a.group) ? a.group : -1;
        const Vector3 hd = dir_of(a.cell);
        hop["direction"] = hd;
        chain.push_back(hop);
        if (prev_dir.length_squared() > 1e-6f && hd.length_squared() > 1e-6f) append_arc(path, prev_dir, hd);
        if (hd.length_squared() > 1e-6f) prev_dir = hd;
    }
    // If inspecting a live place in the same region whose cell differs from the region's annal cell, end the trail right here.
    if (g && !chain_ids.empty()) {
        const auto &last = so.annals[static_cast<size_t>(chain_ids.back())];
        if (last.cell != g->cell && last.group != g->id) {
            const Vector3 gd = dir_of(g->cell);
            Dictionary hop;
            hop["annal"] = chain_ids.back();
            hop["kind"] = "local";
            hop["label"] = String("Reached here from nearby ") + annal_place_name(s, last.group, last.cell);
            hop["place"] = annal_place_name(s, g->id, g->cell);
            hop["people"] = focus_people >= 0 ? String::utf8(core::people_label(so, s.species, focus_people).c_str()) : String();
            hop["years"] = -1.0;
            hop["group"] = g->id;
            hop["direction"] = gd;
            chain.push_back(hop);
            if (prev_dir.length_squared() > 1e-6f && gd.length_squared() > 1e-6f) append_arc(path, prev_dir, gd);
        }
    }
    d["chain"] = chain;
    d["path"] = path;

    // "Why here" and birthplace details (from the focus annal and the chain's root WorkedOut annal).
    const core::culture::Annal *root = !chain_ids.empty() ? &so.annals[static_cast<size_t>(chain_ids.front())] : nullptr;
    if (fa) {
        const bool stimulus = fa->kind == core::culture::AnnalKind::WorkedOut && fa->from_annal >= 0;
        d["here_kind"] = stimulus ? "stimulus" : annal_kind_str(fa->kind);
        d["here_years"] = fa->years;
        d["here_how"] = annal_how_label(s, *fa);
        d["here_at_place"] = g ? (fa->group == g->id || fa->cell == g->cell) : true;
    } else if (g) {
        const bool own = g->culture.from[static_cast<size_t>(p)] < 0 || g->culture.from[static_cast<size_t>(p)] == g->people;
        d["here_kind"] = own ? "worked_out" : "learned";
        d["here_years"] = pp ? pp->culture.practice_since[static_cast<size_t>(p)] : -1.0;
        d["here_how"] = own ? String("Worked out by their people")
                            : String("Learned from ") +
                                  String::utf8(core::people_label(so, s.species, g->culture.from[static_cast<size_t>(p)]).c_str());
        d["here_at_place"] = false;
    }

    const core::culture::Annal *why_src =
        (fa && fa->kind == core::culture::AnnalKind::WorkedOut)
            ? fa
            : (root && root->kind == core::culture::AnnalKind::WorkedOut ? root : nullptr);
    PackedStringArray causes;
    Array rests;
    if (why_src) {
        d["route_by"] = String::utf8(core::culture::route_by(p, why_src->route));
        for (int j = 0; j < std::min<int>(2, why_src->how); ++j) {
            const char *cw = core::culture::signal_words(why_src->causes[static_cast<size_t>(j)]);
            if (cw && *cw) causes.push_back(String::utf8(cw));
        }
        for (int j = 0; j < 2; ++j) {
            const int32_t rid = why_src->rests[static_cast<size_t>(j)];
            if (rid < 0 || static_cast<size_t>(rid) >= so.annals.size()) continue;
            const auto &ra = so.annals[static_cast<size_t>(rid)];
            if (ra.practice >= core::culture::kPractices) continue;
            Dictionary r;
            r["annal"] = rid;
            r["practice"] = static_cast<int>(ra.practice);
            r["name"] = String(core::culture::practice_name(ra.practice));
            r["place"] = annal_place_name(s, ra.group, ra.cell);
            r["years"] = ra.years;
            r["years_before"] = std::max(0.0f, why_src->years - ra.years);
            r["group"] = so.group(ra.group) ? ra.group : -1;
            rests.push_back(r);
        }
        d["origin_place"] = annal_place_name(s, why_src->group, why_src->cell);
        d["origin_people"] = why_src->people >= 0 ? String::utf8(core::people_label(so, s.species, why_src->people).c_str()) : String();
        d["origin_years"] = why_src->years;
        d["origin_group"] = so.group(why_src->group) ? why_src->group : -1;
        d["origin_direction"] = dir_of(why_src->cell);
    } else if (g && g->culture.route[static_cast<size_t>(p)] != core::culture::kTaught) {
        d["route_by"] = String::utf8(core::culture::route_by(p, g->culture.route[static_cast<size_t>(p)]));
    } else {
        d["route_by"] = String();
    }
    d["causes"] = causes;
    d["rests"] = rests;

    // "What followed": regions/peoples that trace back to this annal, later discoveries that rested on it, and lapses/refusals.
    const int32_t anchor = !chain_ids.empty() ? chain_ids.back() : focus_annal;
    std::set<int32_t> desc_regions, desc_peoples;
    float latest_desc = anchor >= 0 && static_cast<size_t>(anchor) < so.annals.size() ? so.annals[static_cast<size_t>(anchor)].years : 0.0f;
    Array children, enabled, lapses;
    if (anchor >= 0 && static_cast<size_t>(anchor) < so.annals.size()) {
        const auto &anc = so.annals[static_cast<size_t>(anchor)];
        // Mark every annal that descends from `anchor` via `from_annal` (indices always point to earlier entries).
        std::vector<uint8_t> reaches(so.annals.size(), 0);
        reaches[static_cast<size_t>(anchor)] = 1;
        for (size_t i = static_cast<size_t>(anchor) + 1; i < so.annals.size(); ++i) {
            const auto &a = so.annals[i];
            const bool direct = a.from_annal == anchor;
            const bool via_chain = a.from_annal >= 0 && static_cast<size_t>(a.from_annal) < i && reaches[static_cast<size_t>(a.from_annal)];
            if (a.kind == core::culture::AnnalKind::Learned || a.kind == core::culture::AnnalKind::Carried ||
                a.kind == core::culture::AnnalKind::WorkedOut) {
                if (via_chain) {
                    reaches[i] = 1;
                    if (a.region >= 0 && a.region != anc.region) desc_regions.insert(a.region);
                    if (a.people >= 0 && a.people != anc.people) desc_peoples.insert(a.people);
                    latest_desc = std::max(latest_desc, a.years);
                    if (direct && children.size() < 6) {
                        Dictionary ch;
                        ch["annal"] = static_cast<int32_t>(i);
                        ch["kind"] = annal_kind_str(a.kind);
                        ch["label"] = annal_how_label(s, a);
                        ch["place"] = annal_place_name(s, a.group, a.cell);
                        ch["people"] = a.people >= 0 ? String::utf8(core::people_label(so, s.species, a.people).c_str()) : String();
                        ch["years"] = a.years;
                        ch["group"] = so.group(a.group) ? a.group : -1;
                        ch["direction"] = dir_of(a.cell);
                        children.push_back(ch);
                    }
                }
                if (a.kind == core::culture::AnnalKind::WorkedOut && (a.rests[0] == anchor || a.rests[1] == anchor) &&
                    a.practice < core::culture::kPractices && enabled.size() < 6) {
                    Dictionary en;
                    en["annal"] = static_cast<int32_t>(i);
                    en["practice"] = static_cast<int>(a.practice);
                    en["name"] = String(core::culture::practice_name(a.practice));
                    en["place"] = annal_place_name(s, a.group, a.cell);
                    en["people"] = a.people >= 0 ? String::utf8(core::people_label(so, s.species, a.people).c_str()) : String();
                    en["years"] = a.years;
                    en["group"] = so.group(a.group) ? a.group : -1;
                    en["direction"] = dir_of(a.cell);
                    enabled.push_back(en);
                }
            } else if ((a.kind == core::culture::AnnalKind::Lapsed || a.kind == core::culture::AnnalKind::Refused ||
                        a.kind == core::culture::AnnalKind::Lost) &&
                       (a.from_annal == anchor || (a.practice == p && a.people == anc.people && a.years >= anc.years)) &&
                       lapses.size() < 4) {
                Dictionary lp;
                lp["annal"] = static_cast<int32_t>(i);
                lp["kind"] = annal_kind_str(a.kind);
                lp["place"] = annal_place_name(s, a.group, a.cell);
                lp["people"] = a.people >= 0 ? String::utf8(core::people_label(so, s.species, a.people).c_str()) : String();
                lp["years"] = a.years;
                lp["why"] = a.kind == core::culture::AnnalKind::Lapsed
                                ? String::utf8(core::culture::lapse_words(p, a.route).c_str())
                                : a.kind == core::culture::AnnalKind::Lost ? String("The last who knew how are gone.")
                                : String::utf8(core::culture::why_not(p, a.route).c_str());
                lp["group"] = so.group(a.group) ? a.group : -1;
                lp["direction"] = dir_of(a.cell);
                lapses.push_back(lp);
            }
        }
        d["spread_regions"] = static_cast<int64_t>(desc_regions.size());
        d["spread_peoples"] = static_cast<int64_t>(desc_peoples.size());
        d["spread_span"] = std::max(0.0f, latest_desc - anc.years);
    } else {
        d["spread_regions"] = 0;
        d["spread_peoples"] = 0;
        d["spread_span"] = 0.0;
    }
    d["children"] = children;
    d["enabled"] = enabled;
    d["lapses"] = lapses;
    return d;
}

// Sprint 11: one village's goods, last full year: made, used, received, sent; stocks; work given to trade.
Dictionary SimCore::get_economy(int group) const {
    Dictionary ec;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    for (const core::Group &g : s.society.groups) {
        if (g.id != group) continue;
        ec["made"] = pack_goods(g.econ.last.made);
        ec["used"] = pack_goods(g.econ.last.used);
        ec["in"] = pack_goods(g.econ.last.in);
        ec["out"] = pack_goods(g.econ.last.out);
        ec["stock"] = pack_goods(g.econ.stock);
        ec["craft"] = g.econ.craft;
        ec["crafts"] = core::craft_people(g) + g.econ.craft;  // everyone off the fields for a trade
        ec["specialty"] = g.econ.specialty;
        ec["food_in"] = g.econ.food_in;
        ec["salt_met"] = g.econ.salt_met;
        ec["timber_met"] = g.econ.timber_met;
        ec["fiber_met"] = g.econ.fiber_met;
        ec["wool_met"] = g.econ.wool_met;
        // Living Resources: the kinds of grain and livestock that come to them by open routes (bits by kind).
        int grain_in = 0, livestock_in = 0;
        for (const core::Route &r : s.society.routes) {
            if (!r.open || r.to != g.id) continue;
            const int k = core::living::goods_kind(s.society, r.good, r.from);
            if (k < 0) continue;
            (r.good == core::economy::kGrain ? grain_in : livestock_in) |= 1 << k;
        }
        ec["grain_in"] = grain_in;
        ec["livestock_in"] = livestock_in;
        put_flow_fields(ec, g.econ);
    }
    return ec;
}

Dictionary SimCore::get_town_activity() const {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet) return out;
    for (const core::Group &g : s.society.groups) {
        if (g.survival.mobile()) continue;  // bands and camps: no town yard, carts or porters
        out[g.id] = town_activity_to_dict(g);
    }
    return out;
}

Dictionary SimCore::get_scores() const {
    Dictionary d;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Society &so = snap->society;
    PackedFloat64Array years, population, poorest, happiness;
    PackedFloat64Array births, deaths, food_made, food_eaten, reserves_avg, trade, practices_avg, farmed_cells, forest_left;
    PackedInt32Array detailed, poorest_group, bands, villages, towns, cities, practices_world;
    PackedStringArray poorest_name;
    auto push_sample = [&](const core::ScoreSample &sc) {
        years.push_back(sc.years);
        population.push_back(sc.population);
        poorest.push_back(sc.poorest);
        happiness.push_back(sc.happiness);
        detailed.push_back(sc.detailed ? 1 : 0);
        poorest_group.push_back(sc.poorest_group);
        poorest_name.push_back(String::utf8(sc.poorest_name.c_str()));
        births.push_back(sc.births);
        deaths.push_back(sc.deaths);
        food_made.push_back(sc.food_made);
        food_eaten.push_back(sc.food_eaten);
        reserves_avg.push_back(sc.reserves_avg);
        bands.push_back(sc.bands);
        villages.push_back(sc.villages);
        towns.push_back(sc.towns);
        cities.push_back(sc.cities);
        trade.push_back(sc.trade);
        practices_world.push_back(sc.practices_world);
        practices_avg.push_back(sc.practices_avg);
        farmed_cells.push_back(sc.farmed_cells);
        forest_left.push_back(sc.forest_left);
    };
    for (const auto &sc : so.scores) push_sample(sc);
    // Always include the live current point if newer or if the last stored sample was pre-v55.
    if (snap->has_planet && snap->era == core::Era::Intelligence) {
        const core::ScoreSample &live = snap->score;
        if (so.scores.empty() || live.years > so.scores.back().years + 0.05 || !so.scores.back().detailed) {
            push_sample(live);
        }
    }
    d["years"] = years;
    d["population"] = population;
    d["poorest"] = poorest;
    d["happiness"] = happiness;
    d["detailed"] = detailed;
    d["poorest_group"] = poorest_group;
    d["poorest_name"] = poorest_name;
    d["births"] = births;
    d["deaths"] = deaths;
    d["food_made"] = food_made;
    d["food_eaten"] = food_eaten;
    d["reserves_avg"] = reserves_avg;
    d["bands"] = bands;
    d["villages"] = villages;
    d["towns"] = towns;
    d["cities"] = cities;
    d["trade"] = trade;
    d["practices_world"] = practices_world;
    d["practices_avg"] = practices_avg;
    d["farmed_cells"] = farmed_cells;
    d["forest_left"] = forest_left;
    // Live group positions so clicking a lowest-reserve place visits it.
    Dictionary group_dirs;
    const int cells = snap->grid ? snap->grid->cell_count() : 0;
    for (const core::Group &g : so.groups) {
        if (g.cell >= 0 && g.cell < cells) group_dirs[g.id] = to_godot(snap->grid->center(g.cell));
    }
    d["group_directions"] = group_dirs;
    // Player acts on the timeline (from the record and watched interventions).
    Array acts;
    std::unordered_map<int32_t, bool> seen_rec;
    for (const core::RecordEntry &e : so.record) {
        if (e.kind == core::RecordKind::Intervention || e.kind == core::RecordKind::River ||
            e.kind == core::RecordKind::Ground) {
            seen_rec[e.id] = true;
            Dictionary a;
            a["years"] = e.years;
            a["title"] = String::utf8(e.title.c_str());
            a["text"] = String::utf8(e.text.c_str());
            a["kind"] = static_cast<int32_t>(e.kind);
            a["has_place"] = e.has_place;
            a["direction"] = to_godot(e.place);
            acts.push_back(a);
        }
    }
    for (const auto &w : so.play.watches) {
        if (w.record >= 0 && seen_rec.count(w.record)) continue;
        Dictionary a;
        a["years"] = static_cast<double>(w.season) * so.season_years;
        a["title"] = String::utf8(w.what.c_str());
        a["text"] = String::utf8(w.outcome.c_str());
        a["kind"] = static_cast<int32_t>(core::RecordKind::Intervention);
        a["has_place"] = w.cell >= 0 && w.cell < cells;
        a["direction"] = w.cell >= 0 && w.cell < cells ? to_godot(snap->grid->center(w.cell)) : Vector3();
        acts.push_back(a);
    }
    d["acts"] = acts;
    // Per-people and per-place comparison series (saved slices + live point).
    std::vector<core::ChartSlice> slices = so.chart_slices;
    if (snap->has_planet && snap->era == core::Era::Intelligence &&
        (slices.empty() || snap->era_years > slices.back().years + 0.05)) {
        slices.push_back(core::chart_slice_now(so, snap->era_years));
    }
    struct SeriesBuf {
        PackedFloat64Array years, population, food_year, food_made, food_eaten, trade, practices;
    };
    std::unordered_map<int32_t, SeriesBuf> p_series, g_series;
    for (const core::ChartSlice &sl : slices) {
        for (const core::ChartEntity &e : sl.peoples) {
            auto &b = p_series[e.id];
            b.years.push_back(sl.years);
            b.population.push_back(e.population);
            b.food_year.push_back(e.food_year);
            b.food_made.push_back(e.food_made);
            b.food_eaten.push_back(e.food_eaten);
            b.trade.push_back(e.trade);
            b.practices.push_back(e.practices);
        }
        for (const core::ChartEntity &e : sl.places) {
            auto &b = g_series[e.id];
            b.years.push_back(sl.years);
            b.population.push_back(e.population);
            b.food_year.push_back(e.food_year);
            b.food_made.push_back(e.food_made);
            b.food_eaten.push_back(e.food_eaten);
            b.trade.push_back(e.trade);
            b.practices.push_back(e.practices);
        }
    }
    auto pack_map = [](const std::unordered_map<int32_t, SeriesBuf> &m) {
        Dictionary out;
        for (const auto &[id, b] : m) {
            Dictionary s;
            s["years"] = b.years;
            s["population"] = b.population;
            s["food_year"] = b.food_year;
            s["food_made"] = b.food_made;
            s["food_eaten"] = b.food_eaten;
            s["trade"] = b.trade;
            s["practices"] = b.practices;
            out[id] = s;
        }
        return out;
    };
    d["compare_peoples"] = pack_map(p_series);
    d["compare_places"] = pack_map(g_series);
    Array people_list, place_list;
    std::unordered_map<int32_t, double> people_pop;
    for (const core::Group &g : so.groups) people_pop[g.people] += g.population;
    std::vector<const core::People *> sorted_peoples;
    for (const core::People &p : so.peoples)
        if (people_pop[p.id] > 0.0) sorted_peoples.push_back(&p);
    std::sort(sorted_peoples.begin(), sorted_peoples.end(),
              [&](const core::People *a, const core::People *b) { return people_pop[a->id] > people_pop[b->id]; });
    for (const core::People *p : sorted_peoples) {
        Dictionary row;
        row["id"] = p->id;
        row["name"] = String::utf8(core::people_label(so, snap->species, p->id).c_str());
        row["population"] = people_pop[p->id];
        people_list.push_back(row);
    }
    std::vector<const core::Group *> sorted_places;
    sorted_places.reserve(so.groups.size());
    for (const core::Group &g : so.groups) sorted_places.push_back(&g);
    std::sort(sorted_places.begin(), sorted_places.end(),
              [](const core::Group *a, const core::Group *b) { return a->population > b->population; });
    if (sorted_places.size() > 80) sorted_places.resize(80);
    for (const core::Group *g : sorted_places) {
        Dictionary row;
        row["id"] = g->id;
        const std::string &nm = !g->name.empty() ? g->name : g->place;
        row["name"] = String::utf8(nm.c_str());
        row["population"] = g->population;
        row["direction"] = g->cell >= 0 && g->cell < cells ? to_godot(snap->grid->center(g->cell)) : Vector3();
        place_list.push_back(row);
    }
    d["people_list"] = people_list;
    d["place_list"] = place_list;
    return d;
}

double SimCore::CachedTileHeights::sample(double u, double v, double sea_m, double scale, uint8_t stitch, double *raw,
                                          bool float32_vertices) const {
    if (shore_km.empty())
        return core::sample_terrain_tile_m(key, side, height_m, u, v, sea_m, scale, stitch, raw, float32_vertices);
    if (raw) {
        core::sample_terrain_tile_m(key, side, height_m, u, v, sea_m, scale, stitch, raw);
        double km = -core::kDryShoreKm;
        core::sample_terrain_tile_m(key, side, shore_km, u, v, sea_m, scale, stitch, &km);
        if (km > 0.0) *raw = sea_m - 2.0 - 10.0 * km;
    }
    return core::sample_terrain_tile_m(key, side, surface_m, u, v, sea_m, scale, stitch, nullptr, float32_vertices);
}

std::vector<core::Vec3> SimCore::place_on_land_snap(const core::Snapshot &s, const Vector3 &center, double radius_km,
                                                    std::vector<core::Vec3> ds, double exaggeration, bool detail, bool clamp_sea,
                                                    std::vector<double> *elevations) const {
    (void)center;
    (void)radius_km;
    if (!s.has_planet || !s.grid) return {};
    std::shared_ptr<const ActiveTerrainTiles> active_tiles;
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        active_tiles = active_tiles_;
    }
    const double R = s.params.radius_km;
    const double sea = clamp_sea ? s.params.ocean_level_m : std::numeric_limits<double>::lowest();
    const double scale = exaggeration / (R * 1000.0);
    std::vector<double> hs;
    // As the globe's own mesh shows it: the cells' heights, the lakes at their level.
    auto globe_sample = [&](int i) {
        int ids[3];
        double w[3], ground = 0.0, top = 0.0, wet = 0.0;
        core::cell_weights(*s.grid, ds[static_cast<size_t>(i)], ids, w);
        for (int k = 0; k < 3; ++k) {
            const double z = s.elevation[ids[k]];
            const bool lake = core::lake_cell(s.lake_water.get(), ids[k]);
            ground += w[k] * z;
            top += w[k] * (lake ? std::max(z, static_cast<double>(s.lake_water->level_m[ids[k]])) : z);
            if (lake) wet += w[k];
        }
        const double raw = wet > 0.5 ? s.params.ocean_level_m - 5.0 : ground;
        hs[i] = std::max(clamp_sea ? top : raw, sea);
        if (elevations) (*elevations)[i] = raw;
    };
    hs.resize(ds.size());
    if (elevations) elevations->resize(ds.size());
    if (detail && active_tiles && !active_tiles->entries.empty()) {
        auto eval_tiles = [&](int begin, int end) {
            for (int i = begin; i < end; ++i) {
                int f = 0;
                double u = 0.0, v = 0.0;
                core::dir_to_cube_face(ds[static_cast<size_t>(i)], f, u, v);
                const int32_t eidx = active_tiles->find(f, u, v);
                if (eidx >= 0) {
                    const auto &entry = active_tiles->entries[static_cast<size_t>(eidx)];
                    double raw = s.params.ocean_level_m;
                    const double surface = entry->sample(u, v, s.params.ocean_level_m, scale, active_tiles->stitches[eidx],
                                                         &raw, entry->exaggeration == exaggeration);
                    hs[i] = clamp_sea ? surface : raw;
                    if (elevations) (*elevations)[i] = raw;
                } else {
                    globe_sample(i);
                }
            }
        };
        if (ds.size() >= 1024)
            core::parallel_for(static_cast<int>(ds.size()), core::parallel_threads(), eval_tiles, 512);
        else
            eval_tiles(0, static_cast<int>(ds.size()));
    } else {
        auto eval_globe = [&](int begin, int end) {
            for (int i = begin; i < end; ++i) globe_sample(i);
        };
        if (ds.size() >= 1024)
            core::parallel_for(static_cast<int>(ds.size()), core::parallel_threads(), eval_globe, 512);
        else
            eval_globe(0, static_cast<int>(ds.size()));
    }
    for (size_t i = 0; i < ds.size(); ++i) ds[i] = ds[i] * (1.0 + scale * hs[i]);
    return ds;
}

PackedVector3Array SimCore::surface_points(const Vector3 &center, double radius_km, const PackedVector3Array &dirs,
                                           double exaggeration, bool detail, double lift, bool clamp_sea) const {
    PackedVector3Array out;
    std::vector<core::Vec3> ds(static_cast<size_t>(dirs.size()));
    for (int64_t i = 0; i < dirs.size(); ++i) ds[static_cast<size_t>(i)] = core::normalize(to_core(dirs[i]));
    const auto snap = current_snapshot();
    const std::vector<core::Vec3> placed =
        place_on_land_snap(*snap, center, radius_km, std::move(ds), exaggeration, detail, clamp_sea);
    if (placed.size() != static_cast<size_t>(dirs.size())) return out;
    out.resize(dirs.size());
    Vector3 *w = out.ptrw();
    for (size_t i = 0; i < placed.size(); ++i) {
        const Vector3 v = to_godot(placed[i]);
        w[i] = lift != 0.0 ? v + v.normalized() * static_cast<real_t>(lift) : v;
    }
    return out;
}

Array SimCore::land_samples(const Vector3 &center, double radius_km, const PackedVector3Array &dirs,
                            double exaggeration) const {
    std::vector<core::Vec3> ds(static_cast<size_t>(dirs.size()));
    for (int64_t i = 0; i < dirs.size(); ++i) ds[i] = core::normalize(to_core(dirs[i]));
    std::vector<double> elevations;
    const auto snap = current_snapshot();
    const auto placed = place_on_land_snap(*snap, center, radius_km, std::move(ds), exaggeration, true, true, &elevations);
    PackedVector3Array points;
    PackedFloat32Array heights;
    PackedFloat64Array radii;
    points.resize(placed.size());
    heights.resize(placed.size());
    radii.resize(placed.size());
    Vector3 *p = points.ptrw();
    float *h = heights.ptrw();
    double *r = radii.ptrw();
    for (size_t i = 0; i < placed.size(); ++i) {
        p[i] = to_godot(placed[i]);
        h[i] = static_cast<float>(elevations[i]);
        r[i] = core::length(placed[i]);
    }
    return Array::make(points, heights, radii);
}

PackedFloat64Array SimCore::ground_gaps(const PackedFloat32Array &xforms, const PackedInt32Array &offsets,
                                       const PackedVector3Array &anchors, const PackedVector3Array &locals,
                                       double exaggeration) const {
    PackedFloat64Array out;
    if (!anchors.is_empty() && anchors.size() != offsets.size()) return out;
    const auto snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid || locals.is_empty()) return out;
    std::shared_ptr<const ActiveTerrainTiles> active_tiles;
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        active_tiles = active_tiles_;
    }
    const double R = s.params.radius_km;
    const double sea = s.params.ocean_level_m;
    const double scale = exaggeration / (R * 1000.0);
    const double m_per_unit = R * 1000.0;
    const float *x = xforms.ptr();
    const int64_t n_locals = locals.size();
    out.resize(offsets.size() * n_locals * 2);
    double *w = out.ptrw();
    for (int64_t i = 0; i < offsets.size(); ++i) {
        const int64_t o = offsets[i];
        if (o < 0 || o + 12 > xforms.size()) return PackedFloat64Array();
        const Vector3 a = anchors.is_empty() ? Vector3() : anchors[i];
        for (int64_t k = 0; k < n_locals; ++k) {
            const double lx = locals[k].x, ly = locals[k].y, lz = locals[k].z;
            const double gx = double(x[o]) * lx + double(x[o + 1]) * ly + double(x[o + 2]) * lz + double(x[o + 3]) + double(a.x);
            const double gy = double(x[o + 4]) * lx + double(x[o + 5]) * ly + double(x[o + 6]) * lz + double(x[o + 7]) + double(a.y);
            const double gz = double(x[o + 8]) * lx + double(x[o + 9]) * ly + double(x[o + 10]) * lz + double(x[o + 11]) + double(a.z);
            const core::Vec3 p{gx, -gz, gy};  // to_core, without rounding to float32 on the way
            const double r = core::length(p);
            const core::Vec3 d = p / r;
            double model = std::max(core::globe_height_m(*s.grid, s.elevation, d, s.fine.get()), sea);
            double drawn = std::numeric_limits<double>::quiet_NaN();
            if (active_tiles && !active_tiles->entries.empty() && scale != 0.0) {
                int f = 0;
                double u = 0.0, v = 0.0;
                core::dir_to_cube_face(d, f, u, v);
                const int32_t eidx = active_tiles->find(f, u, v);
                if (eidx >= 0) {
                    const auto &e = active_tiles->entries[static_cast<size_t>(eidx)];
                    const uint8_t stitch = active_tiles->stitches[static_cast<size_t>(eidx)];
                    model = e->sample(u, v, sea, scale, stitch);
                    drawn = e->sample(u, v, sea, scale, stitch, nullptr, true);
                }
            }
            const int64_t at = (i * n_locals + k) * 2;
            w[at] = (1.0 + scale * model - r) * m_per_unit;
            w[at + 1] = std::isnan(drawn) ? drawn : (1.0 + scale * drawn - r) * m_per_unit;
        }
    }
    return out;
}

PackedFloat64Array SimCore::placement_rounding(const Vector3 &center, double radius_km, const PackedVector3Array &dirs,
                                              const PackedFloat64Array &lifts, const PackedVector3Array &origins,
                                              const PackedVector3Array &anchors, double exaggeration) const {
    PackedFloat64Array out;
    const int64_t n = dirs.size();
    if (lifts.size() != n || origins.size() != n || (!anchors.is_empty() && anchors.size() != n)) return out;
    std::vector<core::Vec3> ds(static_cast<size_t>(n));
    for (int64_t i = 0; i < n; ++i) ds[static_cast<size_t>(i)] = core::normalize(to_core(dirs[i]));
    const auto snap = current_snapshot();
    const std::vector<core::Vec3> ground = place_on_land_snap(*snap, center, radius_km, ds, exaggeration, true, true);
    if (ground.size() != static_cast<size_t>(n)) return out;
    const double m_per_unit = snap->params.radius_km * 1000.0;
    out.resize(n * 2);
    double *w = out.ptrw();
    for (int64_t i = 0; i < n; ++i) {
        const core::Vec3 &d = ds[static_cast<size_t>(i)];
        const core::Vec3 meant = ground[static_cast<size_t>(i)] + d * lifts[i];
        const core::Vec3 stored = to_core(origins[i]) + (anchors.is_empty() ? core::Vec3{} : to_core(anchors[i]));
        const core::Vec3 e = stored - meant;
        w[2 * i] = core::dot(e, d) * m_per_unit;
        w[2 * i + 1] = core::length(e) * m_per_unit;
    }
    return out;
}

Array SimCore::spheres_in_view(const Array &planes, const Vector3 &eye, double turn_margin,
                               const PackedVector3Array &centres, const PackedFloat32Array &radii) {
    std::vector<Plane> ps;
    for (int64_t k = 0; k < planes.size(); ++k)
        if (planes[k].get_type() == Variant::PLANE) ps.push_back(planes[k]);
    PackedInt32Array indices;
    PackedFloat32Array nearest;
    const int64_t n = std::min(centres.size(), radii.size());
    for (int64_t i = 0; i < n; ++i) {
        const Vector3 c = centres[i];
        const double dist = eye.distance_to(c);
        const double margin = radii[i] + dist * turn_margin;
        bool inside = true;
        for (const Plane &pl : ps)
            if (pl.distance_to(c) > margin) {
                inside = false;
                break;
            }
        if (!inside) continue;
        indices.push_back(static_cast<int32_t>(i));
        nearest.push_back(static_cast<float>(std::max(0.0, dist - radii[i])));
    }
    Array out;
    out.push_back(indices);
    out.push_back(nearest);
    return out;
}

Dictionary SimCore::build_info() { return societas_build_info(); }

Dictionary SimCore::preview_commit() {
    const core::CommitPreview p = runner_->preview_commit();
    Dictionary d;
    d["ready"] = p.ready;
    d["reason"] = String::utf8(p.reason.c_str());
    Array locks, seeds;
    for (const core::LockItem &l : p.locks) {
        Dictionary e;
        e["id"] = String::utf8(l.id.c_str());
        e["name"] = String::utf8(l.name.c_str());
        e["value"] = String::utf8(l.value.c_str());
        locks.push_back(e);
    }
    for (const core::StorySeed &s : p.seeds) {
        Dictionary e;
        e["id"] = String::utf8(s.id.c_str());
        e["title"] = String::utf8(s.title.c_str());
        e["text"] = String::utf8(s.text.c_str());
        e["advantage"] = s.advantage;
        seeds.push_back(e);
    }
    d["locks"] = locks;
    d["seeds"] = seeds;
    d["start_chosen"] = p.start_chosen;
    if (p.start_chosen) d["start_direction"] = to_godot(p.start);
    return d;
}

void SimCore::choose_start(const Vector3 &direction) {
    if (!direction.is_finite() || direction.length_squared() == 0.0) return;
    runner_->push(core::Command::choose_start(core::normalize(to_core(direction))));
}

namespace {
Dictionary start_reading_to_dict(const core::StartReading &r, const core::HexGrid *grid) {
    Dictionary d;
    d["land"] = r.land;
    d["passes"] = r.passes;
    d["water_ok"] = r.water_ok;
    d["food_ok"] = r.food_ok;
    d["water_km"] = std::isfinite(r.water_km) ? r.water_km : -1.0;
    d["food_share"] = r.food_share;
    d["water_text"] = String::utf8(r.water_text.c_str());
    d["food_text"] = String::utf8(r.food_text.c_str());
    d["failure"] = String::utf8(r.failure.c_str());
    d["kind"] = String::utf8(r.kind.c_str());
    d["region"] = String::utf8(r.region.c_str());
    d["direction"] = to_godot(r.place);
    d["has_nearest"] = r.has_nearest;
    d["nearest_direction"] = to_godot(r.nearest);
    d["nearest_km"] = r.nearest_km;
    d["nearest_text"] = String::utf8(r.nearest_text.c_str());
    d["difficulty"] = r.area.difficulty;
    d["mana_scale"] = r.mana_scale;
    d["opening_mana"] = r.opening_mana;
    if (grid && r.cell >= 0) d["hardships"] = hardships_to_dict(r.area, *grid);
    Array begins;
    for (const auto &b : r.begins) {
        Dictionary e;
        e["label"] = String::utf8(b.first.c_str());
        e["text"] = String::utf8(b.second.c_str());
        begins.push_back(e);
    }
    d["begins"] = begins;
    return d;
}
}  // namespace

Dictionary SimCore::start_reading(const Vector3 &where) {
    if (!where.is_finite() || where.length_squared() == 0.0) return {};
    const core::StartReading r = runner_->start_reading(to_core(where));
    if (r.cell < 0) return {};
    return start_reading_to_dict(r, r.area_grid.get());
}

PackedByteArray SimCore::start_floor_map(int width, int height) {
    const std::vector<uint8_t> map = runner_->start_floor_map(width, height);
    PackedByteArray out;
    out.resize(static_cast<int64_t>(map.size()));
    if (!map.empty()) std::memcpy(out.ptrw(), map.data(), map.size());
    return out;
}

Dictionary SimCore::start_suggestion() {
    const core::StartReading r = runner_->start_suggestion();
    if (r.cell < 0) return {};
    return start_reading_to_dict(r, r.area_grid.get());
}

Dictionary SimCore::hardship_area(const Vector3 &where) const {
    if (!held_->hardships || !where.is_finite() || where.length_squared() == 0.0) return {};
    const core::HardshipSurvey &survey = *held_->hardships;
    return hardships_to_dict(survey.area(to_core(where)), *survey.grid);
}

Array SimCore::hardship_maps() const {
    Array out;
    if (!held_->hardships) return out;
    const core::HardshipSurvey &survey = *held_->hardships;
    const auto &lookup = hardship_map_lookup(*survey.grid);
    for (int h = 0; h < core::kHardshipCount; ++h) {
        PackedByteArray bytes;
        bytes.resize(static_cast<int64_t>(lookup.size() * 2));
        uint8_t *pixels = bytes.ptrw();
        for (size_t i = 0; i < lookup.size(); ++i) {
            const float score = survey.cells[lookup[i]].score[h];
            pixels[2 * i] = score < 0.0f ? 0 : static_cast<uint8_t>(std::lround(255.0f * score));
            pixels[2 * i + 1] = score < 0.0f ? 0 : 255;
        }
        out.push_back(bytes);
    }
    return out;
}

PackedByteArray SimCore::hardship_change_map(int layer) const {
    if (layer < 0 || layer >= core::kHardshipCount || !held_->before_hardship_edit || !held_->hardships) return {};
    const core::HardshipSurvey &before = *held_->before_hardship_edit, &after = *held_->hardships;
    if (before.grid != after.grid) return {};
    const auto &lookup = hardship_map_lookup(*after.grid);
    PackedByteArray bytes;
    bytes.resize(static_cast<int64_t>(lookup.size() * 2));
    uint8_t *pixels = bytes.ptrw();
    for (size_t i = 0; i < lookup.size(); ++i) {
        const float was = before.cells[lookup[i]].score[layer], now = after.cells[lookup[i]].score[layer];
        const float change = now >= 0.0f && was >= 0.0f ? now - was : 0.0f;
        pixels[2 * i] = static_cast<uint8_t>(std::lround(255.0f * std::clamp(change * 4.0f, 0.0f, 1.0f)));
        pixels[2 * i + 1] = static_cast<uint8_t>(std::lround(255.0f * std::clamp(-change * 4.0f, 0.0f, 1.0f)));
    }
    return bytes;
}

Array SimCore::hardship_presets() {
    // Reproduce with the native hardship preset calibration report. The
    // samples use seed 1 and change one axis from Earth-like at a time.
    struct Reference { double ease, steadiness, difficulty; };
    static constexpr Reference earth{0.735, 0.717, 0.274};
    static constexpr Reference references[core::kAxisCount][4] = {
        {{0.723, 0.724, 0.277}, earth, {0.738, 0.700, 0.282}, {0.736, 0.681, 0.294}},
        {{0.734, 0.716, 0.275}, earth, {0.727, 0.721, 0.276}, {0.696, 0.511, 0.417}},
        {{0.727, 0.821, 0.235}, earth, {0.760, 0.561, 0.366}, {0.752, 0.487, 0.422}},
        {earth, {0.746, 0.630, 0.322}, {0.727, 0.734, 0.270}, {0.734, 0.637, 0.322}},
        {{0.735, 0.715, 0.275}, earth, {0.735, 0.702, 0.282}, {0.735, 0.688, 0.290}},
        {{0.497, 0.722, 0.421}, earth, {0.579, 0.635, 0.395}},
    };
    Array out;
    auto add = [&](const String &label, Reference r) {
        Dictionary d;
        d["label"] = label;
        d["ease"] = r.ease;
        d["steadiness"] = r.steadiness;
        d["difficulty"] = r.difficulty;
        d["years"] = core::intelligence_years(r.difficulty);
        out.push_back(d);
    };
    add("Earth-like", earth);
    for (int axis = 0; axis < core::kAxisCount; ++axis) {
        const auto &options = core::preset_options(axis);
        for (int i = 0; i < static_cast<int>(options.size()); ++i) {
            if (i != core::earth_like_index(axis))
                add(String(core::axis_name(axis)) + " Â· " + String::utf8(options[i].name.c_str()), references[axis][i]);
        }
    }
    add("Stacked hard", {0.632, 0.357, 0.541});
    return out;
}

Vector2 SimCore::hardship_time_range() { return {core::kKindWorldYears, core::kHardWorldYears}; }

Dictionary SimCore::ledger_rules() {
    Dictionary d;
    PackedStringArray views, practices, practice_short, beliefs, polities, ways, goods;
    for (int v = 0; v < core::ledger::kViews; ++v) views.push_back(core::ledger::view_name(static_cast<core::ledger::View>(v)));
    for (int p = 0; p < core::culture::kPractices; ++p) {
        practices.push_back(core::culture::practice_name(p));
        practice_short.push_back(core::culture::practice_short(p));
    }
    for (int b = 0; b < core::culture::kBeliefs; ++b) beliefs.push_back(core::culture::belief_name(b));
    for (int p = 0; p <= core::culture::kLastPolity; ++p) polities.push_back(core::culture::polity_name(static_cast<core::culture::Polity>(p)));
    for (int w = 0; w <= core::kLastLifeWay; ++w) ways.push_back(core::life_way_name(static_cast<core::LifeWay>(w)));
    for (int k = 0; k < core::economy::kKinds; ++k) goods.push_back(core::economy::good_name(k));
    d["views"] = views;
    d["practices"] = practices;
    d["practice_short"] = practice_short;
    d["beliefs"] = beliefs;
    d["polities"] = polities;
    d["ways"] = ways;
    d["goods"] = goods;
    d["trade_full"] = core::ledger::kTradeFull;
    d["raid_years"] = core::ledger::kRaidYears;
    d["max_follows"] = static_cast<int64_t>(core::ledger::kMaxFollows);
    d["past_years"] = static_cast<int64_t>(core::ledger::kPastYears - 1);
    return d;
}

Dictionary SimCore::society_rules() {
    Dictionary d;
    d["turn_cost"] = core::kTurnCost;
    d["turn_degrees"] = core::kTurnDegrees;
    d["start_mana"] = core::society::kStartMana;
    d["first_harvest_mana"] = core::society::kFirstHarvestMana;
    const core::ToolRules &rain = core::tool_rules(core::WeatherTool::Rain);
    d["rain_cost"] = rain.cost;
    d["rain_radius_km"] = rain.radius_km;
    d["rain_years"] = rain.years;
    d["rain_peak_mm"] = rain.rain_mm;
    Array tools;
    for (int t = 0; t <= core::kLastWeatherTool; ++t) {
        const core::ToolRules &r = core::tool_rules(static_cast<core::WeatherTool>(t));
        Dictionary e;
        e["name"] = String::utf8(r.name);
        e["cost"] = r.cost;
        e["radius_km"] = r.radius_km;
        e["years"] = r.years;
        e["rain_mm"] = r.rain_mm;
        e["hold_share"] = r.hold_share;
        e["warm_c"] = r.warm_c;
        e["downwind_share"] = r.downwind_share;
        tools.push_back(e);
    }
    d["tools"] = tools;
    Array triggers;
    for (const auto &t : core::mana_triggers()) {
        Dictionary e;
        e["title"] = String::utf8(t.title);
        e["mana"] = t.mana;
        triggers.push_back(e);
    }
    d["triggers"] = triggers;
    // Powers That Grow: the new powers' dock indices and base prices, and how prices and income scale.
    Dictionary pw;
    pw["spring_tool"] = core::powers::kSpringTool;
    pw["pass_tool"] = core::powers::kPassTool;
    pw["plague_tool"] = core::powers::kPlagueTool;
    pw["blight_tool"] = core::powers::kBlightTool;
    pw["spring_cost"] = core::powers::kSpringCost;
    pw["pass_cost"] = core::powers::kPassCost;
    pw["plague_cost"] = core::powers::kPlagueCost;
    pw["blight_cost"] = core::powers::kBlightCost;
    pw["scale_people"] = core::powers::kScalePeople;
    pw["scale_exponent"] = core::powers::kScaleExponent;
    pw["spring_draw_km"] = core::powers::kSpringDrawKm;
    pw["new_land_mana"] = core::powers::kNewLandMana;
    pw["spread_tool"] = core::powers::kSpreadTool;
    pw["spread_cost"] = core::living::kSpreadCost;
    pw["spread_radius_km"] = core::living::kSpreadRadiusKm;
    d["powers"] = pw;
    // Living Resources: the wild ancestors, in living::kind order.
    Array kinds;
    for (int k = 0; k < core::living::kKinds; ++k) {
        const core::living::Kind &kd = core::living::kind(k);
        Dictionary e;
        e["name"] = String::utf8(kd.name);
        e["wild"] = String::utf8(kd.wild);
        e["role"] = String::utf8(kd.role);
        e["animal"] = kd.animal;
        e["draught"] = kd.draught;
        e["fibre"] = core::living::is_fibre(k);
        kinds.push_back(e);
    }
    d["living_kinds"] = kinds;
    // Sprint 7: moving a river.
    Dictionary river;
    river["cost"] = core::rivers::kCost;
    river["reach_cells"] = core::rivers::kReachCells;
    river["max_climb_m"] = core::rivers::kMaxClimbM;
    river["min_flow_km3"] = core::rivers::kMinFlowKm3;
    river["tool_index"] = core::kRiverToolIndex;
    d["river"] = river;
    // Sprint 10: shaping the land and laying bare salt.
    Dictionary ground;
    ground["shape_tool"] = core::ground::kShapeToolIndex;
    ground["reveal_tool"] = core::ground::kRevealToolIndex;
    ground["min_step_m"] = core::ground::kMinStepM;
    ground["max_step_m"] = core::ground::kMaxStepM;
    ground["default_step_m"] = core::ground::kDefaultStepM;
    ground["ring_share"] = core::ground::kRingShare;
    ground["max_change_m"] = core::ground::kMaxChangeM;
    ground["max_cells"] = core::ground::kMaxCells;
    ground["km2m_per_mana"] = core::ground::kKm2MPerMana;
    ground["broad_rings"] = core::ground::kBroadRings;
    ground["broad_max_step_m"] = core::ground::kBroadMaxStepM;
    ground["broad_max_change_m"] = core::ground::kBroadMaxChangeM;
    ground["reveal_cost"] = core::ground::kRevealCost;
    d["ground"] = ground;
    // Sandbox and Chronicles.
    Dictionary modes;
    modes["sandbox"] = static_cast<int>(core::PlayMode::Sandbox);
    modes["chronicles"] = static_cast<int>(core::PlayMode::Chronicles);
    modes["chronicles_top_speed"] = core::modes::kChroniclesTopSpeed;
    modes["sandbox_top_speed"] = core::modes::kSandboxTopSpeed;
    modes["jump_years"] = core::modes::kJumpYears;
    modes["min_jump_years"] = core::modes::kMinJumpYears;
    modes["max_jump_years"] = core::modes::kMaxJumpYears;
    modes["hold_seasons"] = core::modes::kHoldSeasons;
    modes["held_acumen"] = core::modes::kHeldAcumen;
    modes["max_rings"] = core::resources::kMaxRings;
    Dictionary costs;
    costs[static_cast<int>(core::ResourceKind::Forest)] = core::resources::kForestCost;
    costs[static_cast<int>(core::ResourceKind::Deposit)] = core::resources::kDepositCost;
    costs[static_cast<int>(core::ResourceKind::Salt)] = core::resources::kSaltCost;
    costs[static_cast<int>(core::ResourceKind::Fish)] = core::resources::kFishCost;
    costs[static_cast<int>(core::ResourceKind::Wild)] = core::resources::kWildCost;
    costs[static_cast<int>(core::ResourceKind::Soil)] = core::resources::kSoilCost;
    costs[static_cast<int>(core::ResourceKind::Game)] = core::resources::kGameCost;
    modes["resource_costs"] = costs;
    Array resource_kinds;
    for (int k = 0; k <= core::kLastResourceKind; ++k)
        resource_kinds.push_back(String(core::resource_kind_name(static_cast<core::ResourceKind>(k))));
    modes["resource_kinds"] = resource_kinds;
    d["modes"] = modes;
    d["again_mana"] = core::kHardTimesAgainMana;
    d["plenty_mana"] = core::kPlentyMana;
    d["plenty_years"] = core::society::kPlentyYears;
    d["last_speed_index"] = core::society::kLastSpeedIndex;
    d["default_speed"] = core::society::kDefaultSpeed;
    PackedFloat64Array speeds;
    for (double v : core::society::kSpeeds) speeds.push_back(v);
    d["speeds"] = speeds;
    d["homeland_radius_km"] = core::eon::kHomelandRadiusKm;
    d["arrival_per_myr"] = core::Snapshot::kFArrivalPerMyr;
    return d;
}

PackedByteArray SimCore::get_texture_f() const { return to_bytes(held_->texture_f); }
int64_t SimCore::get_texture_f_key() const { return static_cast<int64_t>(held_->texture_f_key); }

void SimCore::load_bytes(const PackedByteArray &bytes) {
    runner_->load(std::vector<uint8_t>(bytes.ptr(), bytes.ptr() + bytes.size()));
}

void SimCore::run_ticks_now(int ticks) { runner_->run_ticks_now(ticks); }

int64_t SimCore::latest_version() const { return static_cast<int64_t>(runner_->latest()->version); }
int64_t SimCore::latest_preview_version() const { return static_cast<int64_t>(runner_->latest_preview()->version); }
int64_t SimCore::planet_requested() const { return static_cast<int64_t>(runner_->planet_requested()); }

int64_t SimCore::fetch_snapshot() {
    auto next = runner_->latest();
    auto next_pv = runner_->latest_preview();
    if (next && next->has_planet) drop_rivers_of_another_planet(next->planet_serial);
    std::shared_ptr<const core::Snapshot> old_held;
    std::shared_ptr<const core::PreviewSnapshot> old_pv;
    int64_t ver = 0;
    {
        std::lock_guard<std::mutex> lock(held_mu_);
        old_held = std::move(held_);
        old_pv = std::move(held_preview_);
        held_ = std::move(next);
        held_preview_ = std::move(next_pv);
        ver = static_cast<int64_t>(held_->version);
    }
    if (old_held) runner_->retire(std::move(old_held));
    if (old_pv) runner_->retire(std::move(old_pv));
    return ver;
}

void SimCore::fill_preview_dicts(Dictionary &d, const core::PreviewSnapshot &pv, const core::Snapshot &s) const {
    const int cells = s.grid ? s.grid->cell_count() : 0;
    // A weather tool's preview at the pointer, when one is armed.
    Dictionary preview;
    preview["turn"] = pv.preview.turn;
    preview["tool"] = pv.preview_tool;
    preview["valid"] = pv.preview.valid;
    preview["reason"] = String::utf8(pv.preview.reason.c_str());
    if (pv.preview.valid) {
        preview["direction"] = to_godot(pv.preview.center);
        preview["downwind"] = to_godot(pv.preview.downwind);
        preview["river_group"] = pv.preview.river_group;
        preview["river_change"] = pv.preview.river_change;
        preview["cost"] = pv.preview.cost;
        preview["base_cost"] = pv.preview.base_cost;
        preview["people"] = pv.preview.people;
        preview["radius_km"] = pv.preview.radius_km;
        preview["years"] = pv.preview.years;
        preview["affordable"] = pv.preview.affordable;
        preview["summary"] = String::utf8(pv.preview.summary.c_str());
        Array effects;
        for (const auto &fx : pv.preview.effects) {
            Dictionary e;
            e["group"] = fx.group;
            e["place"] = String::utf8(fx.place.c_str());
            e["people"] = fx.people;
            e["before"] = fx.before;
            e["after"] = fx.after;
            e["food_before"] = fx.food_before;
            e["food_after"] = fx.food_after;
            e["downwind"] = fx.downwind;
            e["floods"] = fx.floods;
            effects.push_back(e);
        }
        preview["effects"] = effects;
    }
    d["preview"] = preview;
    d["act_goal"] = String::utf8(pv.goal.goal.c_str());
    d["act_caveat"] = String::utf8(pv.goal.caveat.c_str());
    // Sprint 7: what moving a river would do, while that tool is armed.
    Dictionary rp;
    const core::RiverPlan &plan = pv.river_plan;
    rp["armed"] = pv.preview_tool == core::kRiverToolIndex;
    rp["valid"] = plan.valid;
    rp["reason"] = String::utf8(plan.reason.c_str());
    rp["cost"] = plan.cost;
    rp["affordable"] = plan.affordable;
    if (plan.valid && s.grid) {
        auto dirs = [&](const std::vector<int32_t> &cs) {
            PackedVector3Array a;
            for (const int32_t c : cs)
                if (c >= 0 && c < cells) a.push_back(to_godot(s.grid->center(c)));
            return a;
        };
        rp["from"] = to_godot(s.grid->center(plan.from));
        rp["target"] = to_godot(s.grid->center(plan.target));
        std::vector<int32_t> course{plan.from};
        course.insert(course.end(), plan.new_course.begin(), plan.new_course.end());
        rp["new_course"] = dirs(course);
        std::vector<int32_t> old{plan.from};
        old.insert(old.end(), plan.old_course.begin(), plan.old_course.end());
        rp["old_course"] = dirs(old);
        rp["flow_km3"] = plan.flow_km3;
        rp["watered"] = plan.watered;
        rp["dried"] = plan.dried;
        rp["summary"] = String::utf8(plan.summary.c_str());
        Array effects;
        for (const auto &fx : plan.effects) {
            Dictionary e;
            e["group"] = fx.group;
            e["place"] = String::utf8(fx.place.c_str());
            e["people"] = fx.people;
            e["before"] = fx.before;
            e["after"] = fx.after;
            effects.push_back(e);
        }
        rp["effects"] = effects;
    }
    d["river_preview"] = rp;
    // Sprint 10: the land brush's and the salt reveal's previews.
    {
        Dictionary sp;
        const core::ShapePlan &splan = pv.shape_plan;
        sp["armed"] = pv.preview_tool == core::ground::kShapeToolIndex;
        sp["valid"] = splan.valid;
        sp["reason"] = String::utf8(splan.reason.c_str());
        sp["raise"] = splan.raise;
        sp["step_m"] = splan.step_m;
        sp["cost"] = splan.cost;
        sp["affordable"] = splan.affordable;
        sp["limited"] = splan.limited;
        sp["cells_used"] = splan.cells_used;
        sp["cells_after"] = splan.cells_after;
        sp["days_before"] = splan.days_before;
        sp["days_after"] = splan.days_after;
        sp["river"] = splan.river;
        sp["summary"] = String::utf8(splan.summary.c_str());
        if (splan.center >= 0 && splan.center < cells) sp["direction"] = to_godot(s.grid->center(splan.center));
        PackedVector3Array dirs;
        PackedFloat32Array before, after;
        Array corners;
        for (size_t i = 0; i < splan.cells.size(); ++i) {
            const int c = splan.cells[i];
            dirs.push_back(to_godot(s.grid->center(c)));
            before.push_back(splan.before_m[i]);
            after.push_back(splan.after_m[i]);
            PackedVector3Array corner;
            const int b = s.grid->neighbor_begin(c), n = s.grid->neighbor_count(c);
            for (int k = 0; k < n; ++k) corner.push_back(to_godot(s.grid->corner(s.grid->cell_corner(b + k))));
            corners.push_back(corner);
        }
        sp["cells"] = dirs;
        sp["before_m"] = before;
        sp["after_m"] = after;
        sp["corners"] = corners;
        d["shape_preview"] = sp;
        Dictionary vp;
        const core::RevealPlan &rv = pv.reveal_plan;
        vp["armed"] = pv.preview_tool == core::ground::kRevealToolIndex;
        vp["valid"] = rv.valid;
        vp["already"] = rv.already;
        vp["reason"] = String::utf8(rv.reason.c_str());
        vp["summary"] = String::utf8(rv.summary.c_str());
        vp["cost"] = rv.cost;
        vp["affordable"] = rv.affordable;
        vp["hollow_m"] = rv.hollow_m;
        vp["rain_mm"] = rv.rain_mm;
        vp["pet_mm"] = rv.pet_mm;
        vp["nearest_km"] = rv.nearest_km;
        if (rv.cell >= 0 && rv.cell < cells) {
            vp["direction"] = to_godot(s.grid->center(rv.cell));
            PackedVector3Array corner;
            const int b = s.grid->neighbor_begin(rv.cell), n = s.grid->neighbor_count(rv.cell);
            for (int k = 0; k < n; ++k) corner.push_back(to_godot(s.grid->corner(s.grid->cell_corner(b + k))));
            vp["corners"] = corner;
        }
        // Sprint 11 (playtest): where salt can be laid bare, by the same rule.
        PackedVector3Array eligible;
        Array eligible_corners;
        for (const int32_t c : pv.reveal_cells) {
            if (c < 0 || c >= cells) continue;
            eligible.push_back(to_godot(s.grid->center(c)));
            PackedVector3Array corner;
            const int b = s.grid->neighbor_begin(c), n = s.grid->neighbor_count(c);
            for (int k = 0; k < n; ++k) corner.push_back(to_godot(s.grid->corner(s.grid->cell_corner(b + k))));
            eligible_corners.push_back(corner);
        }
        vp["eligible"] = eligible;
        vp["eligible_corners"] = eligible_corners;
        d["reveal_preview"] = vp;
        // Restless Ground: easing the ground, and what the peoples see of it.
        Dictionary ep;
        const core::EasePlan &ea = pv.ease_plan;
        ep["armed"] = pv.preview_tool == core::upheaval::kEaseToolIndex;
        ep["valid"] = ea.valid;
        ep["reason"] = String::utf8(ea.reason.c_str());
        ep["summary"] = String::utf8(ea.summary.c_str());
        ep["name"] = String::utf8(ea.name.c_str());
        ep["eruption"] = ea.kind == core::UpheavalKind::Eruption;
        ep["feature"] = ea.feature;
        ep["direction"] = to_godot(ea.at);
        ep["km"] = ea.km;
        ep["next_years"] = ea.next_years;
        ep["size"] = ea.size;
        ep["cost"] = ea.cost;
        ep["affordable"] = ea.affordable;
        ep["groups_near"] = ea.groups_near;
        ep["people_near"] = ea.people_near;
        d["ease_preview"] = ep;
        // Powers That Grow: a spring, a pass, plague or blight at the pointer.
        Dictionary pp;
        const core::PowerPlan &pw = pv.power_plan;
        pp["armed"] = pv.preview_tool >= core::powers::kSpringTool && pw.tool == pv.preview_tool;
        pp["tool"] = pw.tool;
        pp["valid"] = pw.valid;
        pp["open"] = pw.open;
        pp["reason"] = String::utf8(pw.reason.c_str());
        pp["name"] = String::utf8(pw.name.c_str());
        pp["summary"] = String::utf8(pw.summary.c_str());
        pp["direction"] = to_godot(pw.center);
        pp["radius_km"] = pw.radius_km;
        pp["cost"] = pw.cost;
        pp["base_cost"] = pw.base_cost;
        pp["people"] = pw.people;
        pp["affordable"] = pw.affordable;
        pp["kind"] = pw.kind;  // Living Resources: the kind let spread (-1: another power)
        if (s.grid) {
            PackedVector3Array pcells;
            for (const int32_t c : pw.cells)
                if (c >= 0 && c < s.grid->cell_count()) pcells.push_back(to_godot(s.grid->center(c)));
            pp["cells"] = pcells;
        }
        Array pfx;
        for (const auto &fx : pw.effects) {
            Dictionary e;
            e["group"] = fx.group;
            e["place"] = String::utf8(fx.place.c_str());
            e["people"] = fx.people;
            e["before"] = fx.before;
            e["after"] = fx.after;
            e["chance"] = fx.chance;
            e["loses"] = fx.loses;
            e["note"] = String::utf8(fx.note.c_str());
            if (const core::Group *g = s.society.group(fx.group); g && s.grid && g->cell >= 0 && g->cell < s.grid->cell_count())
                e["direction"] = to_godot(s.grid->center(g->cell));
            pfx.push_back(e);
        }
        pp["effects"] = pfx;
        // Where a pass would bring two places nearer.
        Array sites;
        for (const core::PassSite &site : pv.pass_sites) {
            const core::Group *a = s.society.group(site.a), *b = s.society.group(site.b);
            if (!a || !b || !s.grid || site.cell >= s.grid->cell_count()) continue;
            Dictionary e;
            e["direction"] = to_godot(s.grid->center(site.cell));
            e["a"] = String::utf8((a->name.empty() ? a->place : a->name).c_str());
            e["b"] = String::utf8((b->name.empty() ? b->place : b->name).c_str());
            e["a_direction"] = to_godot(s.grid->center(a->cell));
            e["b_direction"] = to_godot(s.grid->center(b->cell));
            e["before"] = site.before;
            e["after"] = site.after;
            sites.push_back(e);
        }
        pp["sites"] = sites;
        d["power_preview"] = pp;
    }
}

Dictionary SimCore::fetch_preview() {
    auto next_pv = runner_->latest_preview();
    std::shared_ptr<const core::Snapshot> snap;
    std::shared_ptr<const core::PreviewSnapshot> old_pv;
    {
        std::lock_guard<std::mutex> lock(held_mu_);
        old_pv = std::move(held_preview_);
        held_preview_ = next_pv;
        snap = held_;
    }
    if (old_pv) runner_->retire(std::move(old_pv));
    Dictionary d;
    d["version"] = static_cast<int64_t>(next_pv->version);
    if (snap && snap->has_planet && next_pv->planet_serial == snap->planet_serial) {
        fill_preview_dicts(d, *next_pv, *snap);
    }
    return d;
}

Dictionary SimCore::get_state() const { return build_state_impl(true); }
Dictionary SimCore::get_frame_state() const { return build_state_impl(false); }

Array SimCore::get_groups() const {
    Array groups;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet) return groups;
    const core::Society &so = s.society;
    std::unordered_map<int, int> missions;
    if (so.can_pay_acumen(core::Society::cost(8))) {
        for (const auto &link : so.contacts) {
            const int mask = core::Society::envoy_options(link);
            missions[link.a] |= mask;
            missions[link.b] |= mask;
        }
    }
    const size_t n = so.groups.size();
    groups.resize(static_cast<int64_t>(n));
    for (size_t i = 0; i < n; ++i)
        groups[static_cast<int64_t>(i)] = group_to_dict(s, i, so.groups[i], missions);
    return groups;
}

Dictionary SimCore::get_group(int id) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet) return {};
    const core::Society &so = s.society;
    for (size_t i = 0; i < so.groups.size(); ++i) {
        if (so.groups[i].id != id) continue;
        std::unordered_map<int, int> missions;
        if (so.can_pay_acumen(core::Society::cost(8))) {
            for (const auto &link : so.contacts) {
                const int mask = core::Society::envoy_options(link);
                missions[link.a] |= mask;
                missions[link.b] |= mask;
            }
        }
        return group_to_dict(s, i, so.groups[i], missions);
    }
    return {};
}

Dictionary SimCore::get_street_readings(const PackedInt32Array &ids) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    Dictionary out;
    if (!s.has_planet) return out;
    for (size_t i = 0; i < s.society.groups.size(); ++i) {
        const core::Group &g = s.society.groups[i];
        if (!ids.has(g.id)) continue;
        const bool river = i < s.river_homes.size() && s.river_homes[i];
        const core::street::Reading r = core::street::read(s.society, g, river, s.era_years);
        Dictionary d;
        d["condition"] = static_cast<int>(r.condition);
        d["cause"] = static_cast<int>(r.cause);
        d["strength"] = r.strength;
        d["since_years"] = r.since_years;
        d["short_of_food"] = r.short_of_food;
        d["hungry"] = r.hungry;
        d["dry"] = r.dry;
        d["high_water"] = r.high_water;
        d["harvest"] = r.harvest;
        d["crop"] = r.crop;
        out[g.id] = d;
    }
    return out;
}

Dictionary SimCore::get_group_exposure(int id) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet) return {};
    const core::Society &so = s.society;
    for (size_t i = 0; i < so.groups.size(); ++i) {
        if (so.groups[i].id != id) continue;
        const core::Group &g = so.groups[i];
        const double ord = i < s.ordinary_foods.size() ? static_cast<double>(s.ordinary_foods[i])
                                                       : g.population * std::max(0.0, 1.0 - g.outlook_crowd);
        const core::FoodExposure exp = core::food_exposure(so, g, ord, s.era_years);
        Dictionary rx;
        rx["ordinary_food"] = exp.ordinary_food;
        rx["trade_food"] = exp.trade_food;
        rx["ordinary_total"] = exp.ordinary_total;
        rx["weather_local_months"] = exp.weather_local_months;
        rx["weather_downwind_months"] = exp.weather_downwind_months;
        rx["ordinary_gap"] = exp.ordinary_gap;
        rx["cushion_years"] = exp.cushion_years;
        rx["rain_ends_years"] = exp.rain_ends_years;
        rx["rain_supported"] = exp.rain_supported;
        rx["exposed"] = exp.exposed;
        rx["downwind_harmed"] = exp.downwind_harmed;
        rx["downwind_loss_months"] = exp.downwind_loss_months;
        if (const core::Group *dw = exp.downwind_harmed >= 0 ? so.group(exp.downwind_harmed) : nullptr) {
            const std::string &dn = dw->name.empty() ? dw->place : dw->name;
            rx["downwind_harmed_name"] = String::utf8(dn.c_str());
        } else {
            rx["downwind_harmed_name"] = String();
        }
        return rx;
    }
    return {};
}

Array SimCore::get_trouble_groups() const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet) return out;
    const core::Society &so = s.society;
    std::unordered_map<int, int> missions;
    bool built_missions = false;
    for (size_t i = 0; i < so.groups.size(); ++i) {
        const core::Group &g = so.groups[i];
        if (g.problem < 0) continue;
        const int stage = static_cast<int>(core::group_trouble_stage(g));
        if (stage != 1 && stage != 2) continue;
        if (!built_missions && so.can_pay_acumen(core::Society::cost(8))) {
            for (const auto &link : so.contacts) {
                const int mask = core::Society::envoy_options(link);
                missions[link.a] |= mask;
                missions[link.b] |= mask;
            }
            built_missions = true;
        }
        out.push_back(group_to_dict(s, i, g, missions));
    }
    return out;
}

Array SimCore::get_drifting_groups() const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet) return out;
    const core::Society &so = s.society;
    std::unordered_map<int, int> missions;
    bool built_missions = false;
    for (size_t i = 0; i < so.groups.size(); ++i) {
        const core::Group &g = so.groups[i];
        if (g.apart_since < 0.0 || g.diverged_since < 0.0) continue;
        if (!built_missions && so.can_pay_acumen(core::Society::cost(8))) {
            for (const auto &link : so.contacts) {
                const int mask = core::Society::envoy_options(link);
                missions[link.a] |= mask;
                missions[link.b] |= mask;
            }
            built_missions = true;
        }
        out.push_back(group_to_dict(s, i, g, missions));
    }
    return out;
}

Dictionary SimCore::get_land_use() const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    Dictionary land;
    if (!s.has_planet || !s.grid) return land;
    const core::LandUse &lu = s.society.land;
    const int64_t nc = static_cast<int64_t>(lu.cell.size());
    const int64_t ne = static_cast<int64_t>(lu.edge_a.size());
    PackedInt32Array cell_ids, people_ids, other_ids, edge_people;
    PackedVector3Array edge_a, edge_b, edge_in;
    cell_ids.resize(nc);
    people_ids.resize(nc);
    other_ids.resize(nc);
    int32_t *cw = cell_ids.ptrw();
    int32_t *pw = people_ids.ptrw();
    int32_t *ow = other_ids.ptrw();
    for (int64_t i = 0; i < nc; ++i) {
        cw[i] = lu.cell[static_cast<size_t>(i)];
        pw[i] = lu.people[static_cast<size_t>(i)];
        ow[i] = lu.other[static_cast<size_t>(i)];
    }
    edge_a.resize(ne);
    edge_b.resize(ne);
    edge_people.resize(ne);
    edge_in.resize(ne);
    Vector3 *aw = edge_a.ptrw();
    Vector3 *bw = edge_b.ptrw();
    Vector3 *iw = edge_in.ptrw();
    int32_t *epw = edge_people.ptrw();
    for (int64_t i = 0; i < ne; ++i) {
        const size_t si = static_cast<size_t>(i);
        aw[i] = to_godot(lu.edge_a[si]);
        bw[i] = to_godot(lu.edge_b[si]);
        epw[i] = lu.edge_people[si];
        iw[i] = to_godot(s.grid->center(lu.edge_inside[si]));
    }
    land["cells"] = cell_ids;
    land["people"] = people_ids;
    land["other"] = other_ids;
    land["edge_a"] = edge_a;
    land["edge_b"] = edge_b;
    land["edge_people"] = edge_people;
    land["edge_inside"] = edge_in;
    land["key"] = static_cast<int64_t>(compute_land_use_key(lu));
    return land;
}

Array SimCore::get_groups_for_layout(const PackedInt32Array &ids) const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = places_diff_.snapshot ? places_diff_.snapshot : current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || ids.is_empty()) return out;
    const core::Society &so = s.society;
    std::unordered_map<int32_t, size_t> by_id;
    by_id.reserve(so.groups.size());
    for (size_t i = 0; i < so.groups.size(); ++i) by_id[so.groups[i].id] = i;
    std::unordered_map<int, int> missions;
    const StateKeys &K = state_keys();
    for (int64_t k = 0; k < ids.size(); ++k) {
        const auto it = by_id.find(ids[k]);
        if (it == by_id.end()) continue;
        const size_t idx = it->second;
        const core::Group &g = so.groups[idx];
        Dictionary entry;
        Dictionary told = group_to_dict(s, idx, g, missions);
        const core::street::StormHomes torn = core::street::storm_homes(so, g, s.era_years);
        if (torn.share > 0.0) told["storm_homes"] = Vector3(torn.share, torn.season, torn.storm % 100000u);
        entry[K.group] = told;
        entry[K.activity] = g.survival.mobile() ? Dictionary() : town_activity_to_dict(g);
        out.push_back(entry);
    }
    return out;
}

Dictionary SimCore::build_state_impl(bool include_bulk) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    Dictionary d;
    d["version"] = static_cast<int64_t>(s.version);
    d["planet_serial"] = static_cast<int64_t>(s.planet_serial);
    d["has_planet"] = s.has_planet;
    d["busy"] = s.busy;
    d["message"] = String::utf8(s.message.c_str());
    d["saves_done"] = static_cast<int64_t>(s.saves_done);
    d["safe_point"] = s.safe_point;
    d["last_save_ok"] = s.last_save_ok;
    d["last_save_path"] = String::utf8(s.last_save_path.c_str());
    d["last_save_message"] = String::utf8(s.last_save_message.c_str());
    if (!s.has_planet) return d;
    d["tick"] = static_cast<int64_t>(s.tick);
    d["time_years"] = s.time_years;
    d["era_years"] = s.era_years;
    d["year_earth_years"] = s.year_earth_years;
    d["speed_index"] = s.speed_index;
    d["paused"] = s.paused;
    d["held"] = s.held;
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
    d["shaping"] = shaping_state(s);
    if (s.journey.stage >= 0) d["journey"] = journey_state(s);
    d["terrain_serial"] = static_cast<int64_t>(s.terrain_serial);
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

    if (s.hardships) {
        Dictionary survey = hardships_to_dict(s.hardships->stage, *s.hardships->grid);
        survey["key"] = static_cast<int64_t>(s.hardship_key);
        survey["edit"] = static_cast<int64_t>(s.hardship_edit);
        const auto &change = s.hardship_change;
        survey["change_layer"] = change.layer;
        if (change.cell >= 0) {
            survey["change_direction"] = to_godot(s.hardships->grid->center(change.cell));
            survey["change_amount"] = change.amount;
        }
        if (s.before_hardship_edit) {
            const auto &stage = s.before_hardship_edit->stage;
            Dictionary before;
            before["ease"] = stage.ease;
            before["steadiness"] = stage.steadiness;
            before["years"] = stage.years;
            Array readings;
            for (const auto &r : stage.readings) {
                Dictionary reading;
                reading["score"] = r.score;
                readings.push_back(reading);
            }
            before["readings"] = readings;
            survey["before"] = before;
        }
        survey["map_size"] = Vector2i(kHardshipMapWidth, kHardshipMapHeight);
        d["hardships"] = survey;
    }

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
        e["severity"] = k.severity;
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

    // Part 2 (sprint 5): the era, the eons' history, the species and its society.
    d["era"] = static_cast<int>(s.era);
    d["locked"] = s.era == core::Era::Intelligence;
    d["max_speed_index"] = s.max_speed_index;
    Dictionary playtest;
    playtest["uncapped"] = s.playtest.uncapped;
    playtest["no_stops"] = s.society.news_never_stops;
    playtest["observing"] = s.society.observing;
    playtest["experimenting"] = s.society.experimenting;
    playtest["run_to_years"] = s.playtest.run_to_years;
    d["playtest"] = playtest;
    Dictionary stop;
    stop["serial"] = static_cast<int64_t>(s.last_stop.serial);
    stop["cause"] = static_cast<int>(s.last_stop.cause);
    stop["years"] = s.last_stop.years;
    stop["why"] = String::utf8(s.last_stop.why.c_str());
    stop["record"] = s.last_stop.record;
    d["last_stop"] = stop;
    Dictionary reply;
    reply["serial"] = static_cast<int64_t>(s.edit_reply.serial);
    reply["made"] = s.edit_reply.made;
    reply["why"] = String::utf8(s.edit_reply.why.c_str());
    d["edit_reply"] = reply;
    d["earth_units"] = s.earth_units;
    d["speed_years_per_second"] = s.speed_years_per_second;  // sprint 11: scripts compare speeds by what they are
    std::lock_guard<std::mutex> state_cache_lock(state_cache_mu_);
    {
        uint64_t ek = core::kFnvOffset;
        core::fnv1a(ek, &s.planet_serial, sizeof(s.planet_serial));
        core::fnv1a(ek, &s.commit_years, sizeof(s.commit_years));
        core::fnv1a(ek, &s.oxygen_years, sizeof(s.oxygen_years));
        core::fnv1a(ek, &s.pressure_before_bar, sizeof(s.pressure_before_bar));
        core::fnv1a(ek, &s.pressure_after_bar, sizeof(s.pressure_after_bar));
        for (const auto &c : s.chapters) {
            core::fnv1a(ek, &c.years, sizeof(c.years));
            core::fnv1a(ek, &c.place, sizeof(c.place));
            core::fnv1a(ek, c.cause.data(), c.cause.size());
        }
        const size_t eon_sz[4] = {s.milestones.size(), s.seeds.size(), s.film.beats.size(), s.film.dials.size()};
        core::fnv1a(ek, eon_sz, sizeof(eon_sz));
        core::fnv1a(ek, &s.herd_range, sizeof(s.herd_range));
        core::fnv1a(ek, &s.glacial_kind, sizeof(s.glacial_kind));
        core::fnv1a(ek, &s.refuge.kinds, sizeof(s.refuge.kinds));
        core::fnv1a(ek, &s.film.time_years, sizeof(s.film.time_years));
        ek |= 1u;
        if (ek != cache_eon_key_) {
            Dictionary eon;
            eon["committed"] = s.commit_years >= 0.0;
            eon["commit_years"] = s.commit_years;
            eon["oxygen_years"] = s.oxygen_years;
            eon["pressure_before_bar"] = s.pressure_before_bar;
            eon["pressure_after_bar"] = s.pressure_after_bar;
            Array milestones, seeds;
            for (const auto &m : s.milestones) {
                Dictionary e;
                e["kind"] = static_cast<int>(m.kind);
                e["years"] = m.years;
                e["direction"] = to_godot(m.place);
                e["planet_scale"] = m.planet_scale;
                e["title"] = String::utf8(m.title.c_str());
                e["where"] = String::utf8(m.where.c_str());
                e["cause"] = String::utf8(m.cause.c_str());
                milestones.push_back(e);
            }
            for (const auto &sd : s.seeds) {
                Dictionary e;
                e["id"] = String::utf8(sd.id.c_str());
                e["title"] = String::utf8(sd.title.c_str());
                e["text"] = String::utf8(sd.text.c_str());
                e["advantage"] = sd.advantage;
                seeds.push_back(e);
            }
            eon["milestones"] = milestones;
            eon["chapters"] = chapters_array(s.chapters);
            if (s.glacial_kind >= 0 && s.grid) {
                Dictionary crossing;
                crossing["name"] = core::living::kind(s.glacial_kind).name;
                crossing["from"] = to_godot(s.grid->center(s.glacial_from));
                crossing["to"] = to_godot(s.grid->center(s.glacial_to));
                crossing["shelf"] = to_godot(s.grid->center(s.glacial_shelf));
                eon["glaciation"] = crossing;
            }
            if (s.herd_range >= 0 && s.grid) {
                const auto &range = s.society.living.ranges[s.herd_range];
                Dictionary herd;
                herd["name"] = core::living::kind(range.kind).name;
                herd["direction"] = to_godot(s.grid->center(range.cell));
                herd["radius_km"] = range.radius_km;
                eon["herd"] = herd;
            }
            if (s.refuge.kinds && s.grid) {
                Dictionary refuge;
                refuge["direction"] = to_godot(s.grid->center(s.refuge.cell));
                refuge["radius_km"] = core::living::kRangeMinKm;
                Array options;
                for (int k = 0; k < core::living::kWildKinds; ++k) {
                    if (!(s.refuge.kinds & core::living::bit(k))) continue;
                    Dictionary option;
                    const auto &kind = core::living::kind(k);
                    option["kind"] = k;
                    option["name"] = kind.name;
                    option["wild"] = kind.wild;
                    option["role"] = kind.role;
                    options.push_back(option);
                }
                refuge["options"] = options;
                eon["refuge"] = refuge;
            }
            eon["seeds"] = seeds;
            // What the world asks of its first people, its dials and one of the player's choices (the naming page).
            Dictionary film;
            Array film_beats, film_dials;
            for (const auto &b : s.film.beats) {
                Dictionary e;
                e["hardship"] = b.hardship;
                e["feature"] = b.feature;
                e["score"] = b.score;
                e["direction"] = to_godot(b.place);
                e["title"] = String::utf8(b.title.c_str());
                e["where"] = String::utf8(b.where.c_str());
                e["cause"] = String::utf8(b.cause.c_str());
                film_beats.push_back(e);
            }
            for (const auto &dl : s.film.dials) {
                Dictionary e;
                e["name"] = String::utf8(dl.name.c_str());
                e["value"] = dl.value;
                e["story"] = String::utf8(dl.story.c_str());
                film_dials.push_back(e);
            }
            film["beats"] = film_beats;
            film["dials"] = film_dials;
            film["time_years"] = s.film.time_years;
            film["choice_title"] = String::utf8(s.film.choice_title.c_str());
            film["choice_text"] = String::utf8(s.film.choice_text.c_str());
            eon["film"] = film;
            cached_eon_ = eon;
            cache_eon_key_ = ek;
        }
        d["eon"] = cached_eon_;
    }
    const core::Species &sp = s.species;
    Dictionary species;
    species["present"] = sp.present();
    species["name"] = String::utf8(sp.name.c_str());
    species["emerged_years"] = sp.emerged_years;
    species["origin_cell"] = sp.origin_cell;
    species["direction"] = to_godot(sp.origin);
    species["region_km"] = sp.region_km;
    {
        uint64_t ck = core::kFnvOffset;
        core::fnv1a(ck, &s.planet_serial, sizeof(s.planet_serial));
        const size_t cn = sp.circumstances.size();
        core::fnv1a(ck, &cn, sizeof(cn));
        for (const auto &c : sp.circumstances) {
            core::fnv1a(ck, c.id.data(), c.id.size());
            const uint8_t fl[2] = {c.advantage ? 1u : 0u, c.your_choice ? 1u : 0u};
            core::fnv1a(ck, fl, sizeof(fl));
        }
        ck |= 1u;
        if (ck != cache_circ_key_) {
            Array circumstances;
            for (const auto &c : sp.circumstances) {
                Dictionary e;
                e["id"] = String::utf8(c.id.c_str());
                e["title"] = String::utf8(c.title.c_str());
                e["text"] = String::utf8(c.text.c_str());
                e["advantage"] = c.advantage;
                e["your_choice"] = c.your_choice;
                circumstances.push_back(e);
            }
            cached_circumstances_ = circumstances;
            cache_circ_key_ = ck;
        }
        species["circumstances"] = cached_circumstances_;
    }
    species["plain_cell"] = sp.plain_cell;
    species["plain_direction"] = to_godot(sp.plain);
    species["plain_rain_mm"] = sp.plain_rain_mm;
    species["grain_need_mm"] = sp.grain_need_mm;
    species["plain_where"] = String::utf8(sp.plain_where.c_str());
    species["start_chosen"] = sp.start_chosen;
    species["start_difficulty"] = sp.start_difficulty;
    species["start_kind"] = String::utf8(sp.start_kind.c_str());
    if (sp.present() && s.grid && sp.origin_cell < s.grid->cell_count()) {
        species["latitude_deg"] = s.grid->latitude(sp.origin_cell) * core::kRadToDeg;
        species["longitude_deg"] = s.grid->longitude(sp.origin_cell) * core::kRadToDeg;
    }
    d["species"] = species;
    const core::Society &so = s.society;
    Dictionary society;
    society["teaching_angle"] = core::GreatPerson::reach_km / s.params.radius_km;
    society["acumen"] = so.acumen;
    society["acumen_reward"] = core::Society::reward;
    Array costs, lives, effects;
    for (int i = 0; i < core::Society::options; ++i) {
        costs.push_back(core::Society::cost(i));
        const int p = core::Society::calling_practice(i);
        effects.push_back(p >= 0 ? core::culture::practice_does(p) : "");
    }
    society["costs"] = costs;
    society["calling_effects"] = effects;
    society["trade_lens"] = so.trade_lens;
    society["census_season"] = so.census_season;
    society["atlas_season"] = so.atlas_season;
    const auto *watcher = so.project(core::Society::RiverWatcher);
    society["river_watcher"] = watcher ? watcher->reading : 0;
    society["longer_forecast"] = so.project(core::Society::LongerForecast) != nullptr;
    Array landmarks;
    for (const auto &p : so.projects) {
        if (!core::Society::landmark_kind(p.kind) || p.reading == 0 || !s.grid) continue;
        Dictionary mark;
        mark["record"] = p.record;
        mark["name"] = core::Society::project_name(p.kind);
        mark["kind"] = p.kind - core::Society::FloodStair;
        mark["ruin"] = p.reading == 2;
        mark["direction"] = to_godot(s.grid->center(p.a));
        landmarks.push_back(mark);
    }
    society["landmarks"] = landmarks;
    society["peace_council_cost"] = core::Society::peace_council_cost;
    for (const auto &v : so.lives) {
        Dictionary life;
        life["name"] = String::utf8(v.name.c_str());
        life["place"] = String::utf8(v.place.c_str());
        life["direction"] = to_godot(s.grid->center(v.cell));
        life["group"] = v.group;
        life["calling"] = v.calling;
        life["age"] = v.age(so.season);
        life["taught"] = v.taught;
        life["index"] = static_cast<int>(lives.size());  // what rename() calls it
        lives.push_back(life);
    }
    society["lives"] = lives;
    const auto &p = so.promises;
    Dictionary vows;
    vows["current"] = p.current;
    vows["elapsed"] = p.elapsed;
    vows["duration"] = p.duration;
    vows["gift"] = p.gift;
    vows["target"] = p.target;
    const auto *rescue = so.bread_rescue();
    vows["bread_rescue"] = rescue ? String::utf8(rescue->effect.c_str()) : String();
    Array choices;
    for (int i = 0; i < 3; ++i) {
        Dictionary v;
        v["name"] = p.names[i];
        v["goal"] = p.goals[i];
        v["hits"] = p.hits(i);
        v["bits"] = p.seasons[i];
        v["food"] = p.food[i];
        v["bonus"] = p.earned_bonus(i);
        v["kept"] = bool(p.kept & (1 << i));
        v["tried"] = bool(p.tried & (1 << i));
        choices.push_back(v);
    }
    vows["choices"] = choices;
    society["promises"] = vows;
    const auto &board = so.challenges;
    auto challenge = [&](const core::challenges::Offer &o) {
        Dictionary item;
        if (o.id < 0) return item;
        item["id"] = o.id;
        item["title"] = o.terms().title;
        item["condition"] = o.terms().condition;
        item["witness"] = o.witness();
        item["target"] = String::utf8(o.target.c_str());
        item["standing"] = String::utf8(core::challenges::standing(so, o).c_str());
        item["seasons"] = o.terms().seasons;
        item["goal"] = o.terms().goal;
        item["expires"] = std::max<int64_t>(0, o.expires - so.season);
        item["mana"] = o.mana;
        item["acumen"] = o.acumen;
        const auto *g = so.group(o.a);
        item["direction"] = to_godot(s.grid->center(g && !o.fixed_observation() ? g->cell : o.cell));
        return item;
    };
    Dictionary challenges;
    Array offers;
    for (const auto &o : board.offers) offers.push_back(challenge(o));
    challenges["offers"] = offers;
    challenges["active"] = challenge(board.active);
    challenges["last"] = challenge(board.last);
    challenges["hits"] = board.hits;
    challenges["elapsed"] = board.elapsed;
    challenges["kept"] = board.kept;
    society["challenges"] = challenges;
    const auto &fire = so.flame;
    Dictionary flame;
    flame["origin"] = fire.origin;
    flame["horizon"] = core::Flame::horizon;
    flame["forecast"] = fire.trial.forecast;
    if (fire.trial.forecast >= 0) {
        flame["progress"] = std::min(core::Flame::horizon, fire.elapsed - fire.trial.start);
        flame["meals"] = fire.trial.meals;
        flame["score"] = fire.trial.score();
        flame["outcome"] = fire.trial.record;
        flame["expected_camp"] = !fire.trial.place.empty();
        if (!fire.trial.place.empty()) {
            flame["site"] = to_godot(fire.trial.site);
            flame["place"] = String::utf8(fire.trial.place.c_str());
        }
        flame["camp"] = fire.new_camp();
    }
    flame["verdict"] = fire.verdict;
    flame["bearer"] = fire.bearer;
    flame["elapsed"] = fire.elapsed;
    flame["fed"] = fire.fed;
    flame["goal"] = fire.goal;
    flame["share_goal"] = fire.share_goal;
    flame["shared"] = fire.shared();
    flame["reward"] = fire.reward;
    flame["year"] = core::people::kSeasons;
    flame["duration"] = fire.duration;
    flame["need"] = fire.need;
    flame["active"] = fire.active();
    flame["wait"] = fire.active() && so.group(fire.bearer) ? std::max(0, fire.ready - fire.elapsed) : 0;
    flame["branches"] = static_cast<int>(fire.branches.size());
    society["flame"] = flame;
    const auto &gift = so.shared_fire;
    Dictionary bowl;
    if (!gift.homes.empty()) {
        bowl["left"] = std::max<int64_t>(0, gift.ends - so.season);
        bowl["source"] = gift.source;
        bowl["record"] = gift.record;
        bowl["route"] = gift.route;
        bowl["from"] = gift.from;
        bowl["to"] = gift.to;
        bowl["gifts"] = gift.gifts;
        bowl["sent"] = gift.sent * 12;
        bowl["arrived"] = gift.arrived * 12;
        PackedInt32Array ids;
        for (int id : gift.homes) ids.push_back(id);
        bowl["homes"] = ids;
    }
    society["bowl"] = bowl;
    society["last_weather"] = so.weather_traces.empty() ? -1 : so.weather_traces.back().record;
    society["mana"] = so.mana;
    society["mana_scale"] = so.mana_scale;
    society["start_difficulty"] = so.start_difficulty;
    society["season"] = static_cast<int64_t>(so.season);
    society["season_of_year"] = so.season_of_year();
    society["year_index"] = so.year_index();
    society["season_years"] = so.season_years;
    society["season_start_years"] = so.season_start_years;
    society["cultivation"] = so.cultivation;
    society["first_harvest_years"] = so.first_harvest_years;
    society["known_km"] = so.known_km;
    society["attention"] = static_cast<int>(so.attention);
    society["run_until"] = static_cast<int>(so.run_until);
    society["population"] = so.population();
    society["earned"] = static_cast<int64_t>(so.earned);
    // Sandbox and Chronicles: the mode, its rules, the interventions followed and the generation's jump.
    {
        const core::ModeRules rules = so.rules();
        society["mode"] = static_cast<int>(so.mode);
        society["mode_name"] = String(core::play_mode_name(so.mode));
        Dictionary r;
        r["pays"] = rules.pays;
        r["top_speed"] = rules.top_speed;
        r["broad_land"] = rules.broad_land;
        r["earned_jump"] = rules.earned_jump;
        r["edit_stocks"] = rules.edit_stocks;
        r["chosen"] = rules.chosen;
        society["rules"] = r;
        Array watches;
        for (const core::Watch &w : so.play.watches) {
            Dictionary e;
            e["record"] = w.record;
            e["group"] = w.group;
            e["what"] = String::utf8(w.what.c_str());
            e["place"] = String::utf8(w.place.c_str());
            e["direction"] = s.grid && w.cell >= 0 && w.cell < s.grid->cell_count() ? to_godot(s.grid->center(w.cell)) : Vector3();
            e["state"] = static_cast<int>(w.state);
            e["outcome"] = String::utf8(w.outcome.c_str());
            e["seasons_left"] = static_cast<int64_t>(std::max<int64_t>(0, w.season + w.span - so.season));
            e["goal"] = String::utf8(w.goal.c_str());
            e["caveat"] = String::utf8(w.caveat.c_str());
            e["lasting"] = String::utf8(w.lasting.c_str());
            e["verdict"] = String::utf8(core::verdict_words(w));
            e["began"] = w.years;
            e["aim"] = static_cast<int>(w.aim);
            e["judged"] = w.judged_years;
            // A change to the land: what was paid for it and what it changed, as kept with the world.
            for (const core::ResourceEdit &edit : so.play.edits)
                if (edit.record == w.record) {
                    e["paid"] = edit.cost;
                    e["change"] = String::utf8(core::edit_change(so, edit).c_str());
                }
            watches.push_back(e);
        }
        society["watches"] = watches;
        const core::Jump &j = so.play.jump;
        Dictionary jump;
        std::string why;
        jump["can"] = core::can_jump(so, &why) && !so.flame.active();
        jump["why"] = String::utf8(why.c_str());
        jump["qualification"] = String::utf8(core::jump_qualification(so).c_str());
        jump["ready"] = so.play.jump_ready();
        jump["earned"] = rules.earned_jump;
        // The act that earned the years: those passing, else those held, else those last taken.
        const int32_t by = j.running() || !so.play.jump_ready() ? j.watch_record : so.play.ready_record;
        jump["by"] = by;
        jump["by_what"] = String();
        for (const core::RecordEntry &e : so.record)
            if (e.id == by) jump["by_what"] = String::utf8(e.title.c_str());
        jump["running"] = j.running();
        jump["from"] = j.from_years;
        jump["to"] = j.to_years;
        jump["years"] = j.running() ? (j.to_years - j.from_years) : core::modes::kJumpYears;
        jump["jumps"] = so.play.jumps;
        jump["report_from"] = j.report_from;
        jump["report_years"] = j.report_years;
        jump["people_before"] = j.report_people_before;
        jump["people_after"] = j.report_people_after;
        Array report;
        for (const core::JumpChange &c : j.report) {
            Dictionary e;
            e["kind"] = c.kind;
            e["title"] = String::utf8(c.title.c_str());
            e["text"] = String::utf8(c.text.c_str());
            e["voice"] = String::utf8(c.voice.c_str());
            e["speaker"] = String::utf8(c.speaker.c_str());
            e["has_place"] = c.has_place;
            e["direction"] = to_godot(c.place);
            e["group"] = c.group;
            e["record"] = c.record;
            e["hopeful"] = c.hopeful;
            report.push_back(e);
        }
        jump["report"] = report;
        society["jump"] = jump;
        society["resource_edits"] = static_cast<int64_t>(so.play.edits.size());
    }
    // Powers That Grow: the income, and the springs, passes and running outbreaks the view draws.
    {
        const core::Income in = core::world_income(so);
        Dictionary income;
        income["mana"] = in.mana * so.mana_scale;
        income["poorest"] = in.poorest;
        income["secure"] = in.secure;
        income["wellbeing"] = in.wellbeing;
        income["last_year"] = so.income_year;
        income["total"] = so.income_total;
        society["income"] = income;
        if (s.grid) {
            Array springs;
            for (const auto &sp : so.springs)
                if (sp.cell >= 0 && sp.cell < s.grid->cell_count()) springs.push_back(to_godot(s.grid->center(sp.cell)));
            society["springs"] = springs;
            Array passes;
            for (const auto &p : so.passes) {
                if (p.cell < 0 || p.cell >= s.grid->cell_count()) continue;
                Dictionary e;
                e["direction"] = to_godot(s.grid->center(p.cell));
                e["open"] = p.open;
                passes.push_back(e);
            }
            society["passes"] = passes;
            Array outbreaks;
            for (const auto &o : so.outbreaks) {
                if (!o.active()) continue;
                Dictionary e;
                e["plague"] = o.kind == core::OutbreakKind::Plague;
                e["place"] = String::utf8(o.place.c_str());
                e["toll"] = o.toll;
                e["record"] = o.record;
                Array struck;
                const int seasons = o.kind == core::OutbreakKind::Plague ? core::powers::kSickSeasons : core::powers::kBlightSeasons;
                for (const auto &c : o.cases) {
                    const core::Group *g = so.group(c.group);
                    if (!g || g->cell < 0 || g->cell >= s.grid->cell_count()) continue;
                    Dictionary k;
                    k["direction"] = to_godot(s.grid->center(g->cell));
                    k["sick"] = so.season >= c.season && so.season < c.season + seasons;
                    struck.push_back(k);
                }
                e["struck"] = struck;
                outbreaks.push_back(e);
            }
            society["outbreaks"] = outbreaks;
        }
    }
    if (s.grid && so.gauge_cell >= 0 && so.gauge_cell < s.grid->cell_count()) {
        Dictionary gauge;
        gauge["direction"] = to_godot(s.grid->center(so.gauge_cell));
        gauge["improved"] = so.gauge_improved;
        gauge["active"] = so.gauge_active;
        gauge["has_reading"] = so.gauge_active && so.season > so.gauge_first_season;
        gauge["last_flow"] = so.gauge_last_flow;
        gauge["expected_flow"] = so.gauge_expected_flow;
        gauge["high_water"] = so.gauge_high_water();
        society["river_gauge"] = gauge;
    }
    const StateKeys &K = state_keys();
    struct PeopleAggregate {
        const core::Group *biggest = nullptr;
        bool has_hunger = false;
        bool any = false;
        int32_t groups = 0;
        double poorest = 9.0, happy = 0.0, pop_sum = 0.0;
        double farm_total = 0.0, farm_plough = 0.0, farm_canals = 0.0;
    };
    std::unordered_map<int32_t, PeopleAggregate> p_agg;
    bool any_hungry = false;
    int64_t trouble_group_count = 0, drifting_group_count = 0;
    for (const auto &g : so.groups) {
        PeopleAggregate &agg = p_agg[g.people];
        agg.any = true;
        ++agg.groups;
        agg.poorest = std::min(agg.poorest, g.food_year);
        agg.happy += g.population * std::min(g.well_seasons, 20) / 20.0;
        agg.pop_sum += g.population;
        if (!agg.biggest || g.population > agg.biggest->population) agg.biggest = &g;
        if (g.hunger > 0.1) {
            agg.has_hunger = true;
            any_hungry = true;
        }
        if (g.way == core::Way::Farming && g.people >= 0) {
            agg.farm_total += g.population;
            if (g.culture.use[1] >= core::culture::kShown) agg.farm_canals += g.population;
            if (g.culture.use[2] >= core::culture::kShown) agg.farm_plough += g.population;
        }
        if (g.problem >= 0) {
            const int stage = static_cast<int>(core::group_trouble_stage(g));
            if (stage == 1 || stage == 2) ++trouble_group_count;
        }
        if (g.apart_since >= 0.0 && g.diverged_since >= 0.0) ++drifting_group_count;
    }

    Array groups, weather;
    const int cells = s.grid ? s.grid->cell_count() : 0;
    if (include_bulk) {
        std::unordered_map<int, int> missions;
        if (so.can_pay_acumen(core::Society::cost(8))) {
            for (const auto &link : so.contacts) {
                const int mask = core::Society::envoy_options(link);
                missions[link.a] |= mask;
                missions[link.b] |= mask;
            }
        }
        groups.resize(static_cast<int64_t>(so.groups.size()));
        for (size_t i = 0; i < so.groups.size(); ++i)
            groups[static_cast<int64_t>(i)] = group_to_dict(s, i, so.groups[i], missions);
    }
    {
        uint64_t pk = s.problems_key ^ (s.planet_serial * 0x9E3779B97F4A7C15ull);
        pk |= 1u;
        if (pk != cache_problems_key_) {
            Array problems;
            for (const auto &p : so.problems) {
                Dictionary e;
                e["id"] = p.id;
                e["kind"] = static_cast<int>(p.kind);
                e["kind_name"] = String(core::problem_kind_name(p.kind));
                e["stage"] = static_cast<int>(p.stage);
                e["direction"] = to_godot(p.center);
                e["target"] = to_godot(p.target);
                e["radius_km"] = p.radius_km;
                e["place"] = String::utf8(p.place.c_str());
                e["people"] = p.people;
                e["food_year"] = p.food_year;
                e["harvest_outlook"] = p.harvest_outlook;
                e["cause"] = String::utf8(p.cause.c_str());
                e["advice"] = String::utf8(p.advice.c_str());
                e["began_years"] = p.began_years;
                e["warned_years"] = p.warned_years;
                e["crisis_years"] = p.crisis_years;
                e["ended_years"] = p.ended_years;
                e["deaths"] = p.deaths;
                e["left"] = p.left;
                e["averted"] = p.averted;
                e["record"] = p.record;
                e["returns"] = p.returns;
                e["quiet"] = p.quiet;  // seasons in a row without trouble: easing
                e["groups"] = static_cast<int64_t>(p.groups.size());
                problems.push_back(e);
            }
            cached_problems_ = problems;
            cache_problems_key_ = pk;
        }
    }
    for (const auto &v : s.events) {
        Dictionary e;
        e["id"] = v.id;
        e["tool"] = v.tool;
        e["player"] = v.player;
        e["direction"] = to_godot(v.center);
        e["radius_km"] = v.radius_km;
        e["start_years"] = v.start_years;
        e["end_years"] = v.end_years;
        e["rain_mm"] = v.rain_mm;
        e["hold_share"] = v.hold_share;
        e["shown"] = v.shown;
        e["ground"] = v.ground;
        // Sprint 5's names for a rain's clouds and wet ground.
        e["clouds"] = v.rain_mm > 0.0 ? v.shown : 0.0;
        e["wet"] = v.rain_mm > 0.0 ? v.ground : 0.0;
        weather.push_back(e);
    }
    if (include_bulk) society[K.groups] = groups;
    society["group_count"] = static_cast<int64_t>(so.groups.size());
    society["any_hungry"] = any_hungry;
    society["trouble_group_count"] = trouble_group_count;
    society["drifting_group_count"] = drifting_group_count;
    society["problems"] = cached_problems_;
    society["events"] = weather;
    // Sprint 7: the peoples and their dials, contacts and routes, marks on
    // the land, stories, moved rivers, and the chronicles' change key.
    Array peoples, moves;
    std::unordered_map<int32_t, const core::PeopleLook *> looks;  // worked out once for the snapshot (sim/look.h)
    for (const auto &k : s.people_looks) looks[k.people] = &k;
    for (const auto &p : so.peoples) {
        Dictionary e;
        e[K.id] = p.id;
        // Its look, a fixed layout (integers as floats): 0 roof, 1 roof_from, 2 wall, 3 roofing, 4 wash,
        // 5 hue, 6 trim_light, 7 accent_hue, 8 accent_from, 9 drift, 10..14 practice_from, 15 faith,
        // 16.. practice_from of the capabilities after the first five (Capabilities You Can See).
        if (const auto lk = looks.find(p.id); lk != looks.end()) {
            const core::PeopleLook &k = *lk->second;
            PackedFloat32Array look;
            look.resize(16 + core::culture::kPractices - core::culture::kFirstPractices);
            float *w = look.ptrw();
            w[0] = static_cast<float>(k.roof);
            w[1] = static_cast<float>(k.roof_from);
            w[2] = static_cast<float>(k.wall);
            w[3] = static_cast<float>(k.roofing);
            w[4] = k.wash;
            w[5] = k.hue;
            w[6] = k.trim_light;
            w[7] = k.accent_hue;
            w[8] = static_cast<float>(k.accent_from);
            w[9] = k.drift;
            for (int q = 0; q < core::culture::kPractices; ++q)
                w[q < core::culture::kFirstPractices ? 10 + q : 16 + q - core::culture::kFirstPractices] =
                    static_cast<float>(k.practice_from[static_cast<size_t>(q)]);
            w[15] = static_cast<float>(k.faith);
            e[K.look] = look;
        }
        e[K.name] = String::utf8(core::people_label(so, sp, p.id).c_str());
        e[K.own_name] = String::utf8(p.name.c_str());
        e[K.renamed] = p.renamed;
        e[K.parent] = p.parent;
        e[K.founded_years] = p.founded_years;
        e[K.direction] = to_godot(p.home);
        e[K.barrier] = String::utf8(p.barrier.c_str());
        e[K.origin] = String::utf8(p.origin.c_str());
        e[K.way] = static_cast<int>(p.way);
        e[K.way_name] = String(core::life_way_name(p.way));
        e[K.food] = String(core::life_way_food(p.way));
        e[K.salt] = p.salt;
        e[K.salt_traded] = p.salt_traded;
        const auto ag = p_agg.find(p.id);
        const bool has_ag = ag != p_agg.end() && ag->second.any;
        e[K.groups] = has_ag ? ag->second.groups : 0;  // as they stand now: the season's own count comes later
        e[K.population] = has_ag ? ag->second.pop_sum : 0.0;
        e[K.poorest] = has_ag ? std::clamp(ag->second.poorest, 0.0, 1.5) : 1.0;
        e[K.happiness] = has_ag && ag->second.pop_sum > 0.0 ? ag->second.happy / ag->second.pop_sum : 1.0;
        const core::Group *big = ag != p_agg.end() ? ag->second.biggest : nullptr;
        e[K.heart] = big && big->cell >= 0 && big->cell < cells ? to_godot(s.grid->center(big->cell)) : to_godot(p.home);
        e[K.sail_since] = p.sail_since;  // sprint 11
        e[K.has_hunger] = ag != p_agg.end() && ag->second.has_hunger;
        int field_pattern = -1;
        if (ag != p_agg.end() && ag->second.farm_total > 0.0) {
            const double all = std::max(ag->second.farm_total, 1e-6);
            if (ag->second.farm_canals >= 0.5 * all && ag->second.farm_canals >= ag->second.farm_plough)
                field_pattern = 2;
            else if (ag->second.farm_plough >= 0.5 * all)
                field_pattern = 1;
            else
                field_pattern = 0;
        }
        e[K.field_pattern] = field_pattern;
        peoples.push_back(e);
    }
    {
        uint64_t ck = s.contacts_key ^ (s.planet_serial * 0x9E3779B97F4A7C15ull) ^
                      (static_cast<uint64_t>(s.grid_generation) << 32) ^ (s.land_use_key * 0xBF58476D1CE4E5B9ull);
        ck |= 1u;
        if (ck != cache_contacts_key_) {
            Array contacts;
            for (const auto &c : so.contacts) {
                Dictionary e;
                e["a"] = c.a;
                e["b"] = c.b;
                e["cost"] = c.cost;
                e["state"] = static_cast<int>(c.state);
                e["current"] = c.current;
                e["sea"] = c.sea;
                e["reunions"] = c.reunions;
                e["missions"] = core::Society::envoy_options(c);
                e["met_years"] = c.met_years;
                e["food_ab"] = c.food_ab;
                e["food_ba"] = c.food_ba;
                e["food_total"] = c.food_total;
                // Sprint 9: the route's traffic, food carried a year (the last full year, or this one when busier).
                e["traffic"] = std::max(c.carried_last, c.food_ab + c.food_ba);
                // Sprint 9: war, and the shared land it is fought over (its outline).
                e["war"] = c.war;
                e["council_ready"] = core::Society::ready_for_peace_council(c);
                e["war_since"] = c.war_since;
                e["war_ended_years"] = c.war_ended_years;
                e["war_seasons"] = c.war_seasons;
                e["war_by"] = c.war_by;
                e["war_place"] = to_godot(c.war_place);
                e["war_cells"] = c.war_cells;
                e["war_cells_start"] = c.war_cells_start;
                e["war_stake"] = c.war_stake;
                e["war_deaths_a"] = c.war_deaths_a;
                e["war_deaths_b"] = c.war_deaths_b;
                e["war_strength_a"] = c.war_strength_a;
                e["war_strength_b"] = c.war_strength_b;
                e["war_left_a"] = c.war_left_a;
                e["war_left_b"] = c.war_left_b;
                e["war_record"] = c.war_record;
                if (c.war) {
                    PackedVector3Array wa, wb, win;
                    const core::SharedOutline o = core::shared_outline(so.land, *s.grid, c.a, c.b);
                    for (size_t i = 0; i < o.a.size(); ++i) {
                        wa.push_back(to_godot(o.a[i]));
                        wb.push_back(to_godot(o.b[i]));
                        win.push_back(to_godot(s.grid->center(o.inside[i])));
                    }
                    e["war_edge_a"] = wa;
                    e["war_edge_b"] = wb;
                    e["war_edge_inside"] = win;
                }
                e["salt_ab"] = c.salt_ab;
                e["salt_ba"] = c.salt_ba;
                e["threat"] = std::max(c.threat_ab, c.threat_ba);
                e["raids"] = c.raids;
                e["last_raid_years"] = c.last_raid_years;
                e["last_trade_years"] = c.last_trade_years;
                PackedVector3Array path;
                for (const int32_t cell : c.path)
                    if (cell >= 0 && cell < cells) path.push_back(to_godot(s.grid->center(cell)));
                e["path"] = path;
                contacts.push_back(e);
            }
            cached_contacts_ = contacts;
            cache_contacts_key_ = ck;
        }
    }
    {
        const int64_t era_bucket = s.paused ? static_cast<int64_t>(std::llround(s.era_years * 1000.0))
                                            : static_cast<int64_t>(std::floor(s.era_years));
        uint64_t mk = s.marks_key ^ (s.planet_serial * 0x9E3779B97F4A7C15ull) ^
                      (static_cast<uint64_t>(s.grid_generation) << 32) ^
                      (static_cast<uint64_t>(era_bucket) * 0x94D049BB133111EBull);
        mk |= 1u;
        if (mk != cache_marks_key_) {
            Array marks;
            for (const auto &m : so.marks) {
                Dictionary e;
                e["kind"] = static_cast<int>(m.kind);
                e["years"] = m.years;
                e["people"] = m.people;
                e["direction"] = m.cell >= 0 && m.cell < cells ? to_godot(s.grid->center(m.cell)) : Vector3();
                // Sprint 8: an old village site, the side its people moved toward, and its clue.
                e["cell"] = m.cell;
                e["toward_direction"] = m.toward >= 0 && m.toward < cells ? to_godot(s.grid->center(m.toward)) : Vector3();
                e["group"] = m.group;
                e["myth"] = m.myth;
                e["record"] = m.record;
                e["atlas_key"] = String(atlas_ruin_key(m).c_str());
                e["clue"] = String::utf8(m.clue.c_str());
                e["people_name"] = String::utf8(core::people_label(so, sp, m.people).c_str());
                // Ruins That Remain: how it ended, what it was, how worn it is now (worked out here from the
                // years since: the rule is core::ruins::ruin_stage), what outlasts houses and what came after.
                // cause: 0 raid, 1 war, 2 flood. material: look::Wall, 0 daub, 1 timber, 2 mudbrick, 3 stone.
                // stage/works_stage: 0 fresh, 1 weathered, 2 overgrown, 3 mound, 4 trace; *_t its progress, 0 to 1.
                // works: bits 1 road, 2 fields, 4 terraces, 8 canal, 16 landing, 32 palisade or stone wall.
                const double age = std::max(0.0, s.era_years - m.years);
                const core::ruins::StageAt house = core::ruins::ruin_stage(age, m.material, m.reclaim);
                const core::ruins::StageAt works = core::ruins::works_stage(age, m.reclaim);
                e["cause"] = static_cast<int>(m.cause);
                e["burned"] = m.burned;
                e["material"] = m.material;
                e["stage"] = static_cast<int>(house.stage);
                e["stage_t"] = static_cast<double>(house.t);
                e["works_stage"] = static_cast<int>(works.stage);
                e["works_stage_t"] = static_cast<double>(works.t);
                e["age_years"] = age;
                e["reclaim"] = static_cast<double>(m.reclaim);
                e["works"] = static_cast<int64_t>(m.works);
                e["homes"] = m.homes;
                e["level"] = m.level;
                e["later_years"] = m.later_years;
                e["later_people"] = m.later_people;
                e["later_people_name"] =
                    m.later_people >= 0 ? String::utf8(core::people_label(so, sp, m.later_people).c_str()) : String();
                e["left"] = String::utf8(core::ruins::ruin_left(m, s.era_years).c_str());
                marks.push_back(e);
            }
            cached_marks_ = marks;
            cache_marks_key_ = mk;
        }
    }
    {
        uint64_t myk = s.myths_key ^ (s.planet_serial * 0x9E3779B97F4A7C15ull);
        myk |= 1u;
        if (myk != cache_myths_key_) {
            Array myths;
            for (const auto &m : so.myths) {
                Dictionary e;
                e["id"] = m.id;
                e["people"] = m.people;
                e["years"] = m.years;
                e["kind"] = static_cast<int>(m.kind);
                e["blessed"] = m.blessed;
                e["direction"] = to_godot(m.place);
                e["radius_km"] = m.radius_km;
                e["title"] = String::utf8(m.title.c_str());
                e["story"] = String::utf8(m.story.c_str());
                e["effect"] = String::utf8(m.effect.c_str());
                e["followers"] = m.followers;
                myths.push_back(e);
            }
            cached_myths_ = myths;
            cache_myths_key_ = myk;
        }
    }
    for (const auto &m : so.river_moves) {
        Dictionary e;
        e["id"] = m.id;
        e["years"] = m.years;
        e["from"] = m.from >= 0 && m.from < cells ? to_godot(s.grid->center(m.from)) : Vector3();
        e["target"] = m.target >= 0 && m.target < cells ? to_godot(s.grid->center(m.target)) : Vector3();
        e["flow_km3"] = m.flow_km3;
        PackedVector3Array dried;  // the old bed, from the break down
        if (m.from >= 0 && m.from < cells) dried.push_back(to_godot(s.grid->center(m.from)));
        for (const int32_t c : m.dried)
            if (c >= 0 && c < cells) dried.push_back(to_godot(s.grid->center(c)));
        e["dried"] = dried;
        PackedVector3Array watered;  // the new course, from the break through the redirected channel
        if (m.from >= 0 && m.from < cells) watered.push_back(to_godot(s.grid->center(m.from)));
        for (const int32_t c : m.watered)
            if (c >= 0 && c < cells) watered.push_back(to_godot(s.grid->center(c)));
        e["watered"] = watered;
        moves.push_back(e);
    }
    {
        society["land_use_key"] = static_cast<int64_t>(s.land_use_key);
        if (include_bulk) society["land_use"] = get_land_use();
    }
    int64_t war_count = 0;
    uint64_t routes_vis_key = core::kFnvOffset;
    for (const auto &c : so.contacts) {
        if (c.war && c.current) ++war_count;
        int tstep = 0;
        if (static_cast<int>(c.state) == 1 && c.current && !c.war) {
            const double food = std::max(c.carried_last, c.food_ab + c.food_ba);
            const int salt = (c.salt_ab > 0.0 || c.salt_ba > 0.0) ? 1 : 0;
            tstep = std::min(8, salt + std::clamp(static_cast<int>(std::llround(2.0 * std::log1p(food) / std::log(10.0))), 0, 7));
        }
        const int64_t rv[7] = {c.a, c.b, static_cast<int64_t>(c.state), static_cast<int64_t>(c.path.size()),
                               c.current ? 1 : 0, tstep, c.war ? 1 : 0};
        core::fnv1a(routes_vis_key, rv, sizeof(rv));
    }
    society["peoples"] = peoples;
    society["contacts"] = cached_contacts_;
    society["contacts_key"] = static_cast<int64_t>(s.contacts_key);
    society["routes_visual_key"] = static_cast<int64_t>(routes_vis_key | 1u);
    society["war_count"] = war_count;
    society["marks"] = cached_marks_;
    society["marks_key"] = static_cast<int64_t>(s.marks_key);
    society["myths"] = cached_myths_;
    society["river_moves"] = moves;
    // Great storms (sim/storm_lore.h): the latest strikes, newest last, each with the record entry that tells it.
    Array storm_strikes;
    for (const auto &k : so.stormlore.recent) {
        Dictionary x;
        x["storm"] = static_cast<int64_t>(k.storm);
        x["group"] = k.group;
        x["people"] = k.people;
        x["direction"] = to_godot(s.grid->center(k.cell));
        x["years"] = k.years;
        x["wind_ms"] = k.wind_ms;
        x["dead"] = k.dead;
        x["stores_lost"] = k.lost;
        x["crop_share"] = k.crop;
        x["record"] = k.record;
        storm_strikes.push_back(x);
    }
    society["storm_strikes"] = storm_strikes;
    // Sprint 10: the ground reshaped (each stroke, and each district's
    // change with its outline) and salt laid bare.
    {
        uint64_t lek = core::kFnvOffset;
        core::fnv1a(lek, &s.planet_serial, sizeof(s.planet_serial));
        core::fnv1a(lek, &so.next_land_edit, sizeof(so.next_land_edit));
        const size_t nle = so.land_edits.size();
        core::fnv1a(lek, &nle, sizeof(nle));
        core::fnv1a(lek, &s.grid_generation, sizeof(s.grid_generation));
        core::fnv1a(lek, &so.sea_level_m, sizeof(so.sea_level_m));
        lek |= 1u;
        if (lek != cache_land_edits_key_) {
            Array edits;
            for (const auto &e : so.land_edits) {
                Dictionary x;
                x["id"] = e.id;
                x["years"] = e.years;
                x["record"] = e.record;
                x["direction"] = to_godot(s.grid->center(e.center));
                x["raise"] = e.raise;
                x["step_m"] = e.step_m;
                x["cost"] = e.cost;
                x["days_before"] = e.days_before;
                x["days_after"] = e.days_after;
                x["route_record"] = e.route_record;
                x["settle_record"] = e.settle_record;
                x["route_before"] = e.route_before;
                PackedVector3Array edit_cells, water_lost, water_gained;
                for (const int32_t c : e.cells)
                    if (c >= 0 && c < cells) edit_cells.push_back(to_godot(s.grid->center(c)));
                for (const int32_t c : e.water_lost)
                    if (c >= 0 && c < cells) water_lost.push_back(to_godot(s.grid->center(c)));
                for (const int32_t c : e.water_gained)
                    if (c >= 0 && c < cells) water_gained.push_back(to_godot(s.grid->center(c)));
                x["cells"] = edit_cells;
                x["water_lost"] = water_lost;
                x["water_gained"] = water_gained;
                edits.push_back(x);
            }
            Array changed;
            for (const auto &[c, delta] : core::land_changes(so)) {
                Dictionary x;
                x["cell"] = c;
                x["direction"] = to_godot(s.grid->center(c));
                x["delta_m"] = delta;
                x["elevation_m"] = s.elevation[c] - so.sea_level_m;
                PackedVector3Array corner;
                const int b = s.grid->neighbor_begin(c), n = s.grid->neighbor_count(c);
                for (int k = 0; k < n; ++k) corner.push_back(to_godot(s.grid->corner(s.grid->cell_corner(b + k))));
                x["corners"] = corner;
                changed.push_back(x);
            }
            cached_land_edits_ = edits;
            cached_land_changed_ = changed;
            cache_land_edits_key_ = lek;
        }
        society["land_edits"] = cached_land_edits_;
        society["land_changed"] = cached_land_changed_;
        society["land_serial"] = so.land_serial();
        uint64_t dpk = s.deposits_key ^ (s.planet_serial * 0x9E3779B97F4A7C15ull) ^
                       (static_cast<uint64_t>(s.grid_generation) << 32);
        dpk |= 1u;
        if (dpk != cache_deposits_key_) {
            Array deposits;
            for (const auto &dp : so.deposits) {
                Dictionary x;
                x["id"] = dp.id;
                x["cell"] = dp.cell;
                x["direction"] = to_godot(s.grid->center(dp.cell));
                x["years"] = dp.years;
                x["record"] = dp.record;
                x["use_record"] = dp.use_record;
                x["hollow_m"] = dp.hollow_m;
                x["rain_mm"] = dp.rain_mm;
                x["pet_mm"] = dp.pet_mm;
                deposits.push_back(x);
            }
            cached_deposits_ = deposits;
            cache_deposits_key_ = dpk;
        }
        society["deposits"] = cached_deposits_;
    }
    // Sprint 11: a summary of trade for every state; the routes themselves (with their cells) come
    // from get_trade_routes(), fetched by the view when this key changes: converting them for every
    // state cost the frame rate dearly (sprint 11's benchmark).
    {
        static const PackedStringArray *cached_goods = [] {
            auto *a = new PackedStringArray();
            for (int k = 0; k < core::economy::kKinds; ++k) a->push_back(String(core::economy::good_name(k)));
            return a;
        }();
        society["goods"] = *cached_goods;
        const uint64_t key = s.routes_key;
        society["routes_key"] = static_cast<int64_t>(key);
        society["routes_open"] = s.routes_open;
        society["routes_by_sea"] = s.routes_by_sea;
        society["storm_until"] = so.storm_until;
        if (include_bulk) {
            uint64_t town_key = static_cast<uint64_t>(so.season) * 1000003u ^ key;
            for (const core::Group &g : so.groups) {
                town_key = town_key * 131u + static_cast<uint64_t>(g.id) * 17u +
                           static_cast<uint64_t>(g.econ.specialty + 2) * 3u +
                           static_cast<uint64_t>(g.econ.flow.storm_blocked_goods) * 7u +
                           static_cast<uint64_t>(g.econ.flow.storm_draw_goods) * 11u +
                           static_cast<uint64_t>(g.econ.flow.local_shift_goods) * 19u +
                           (g.econ.flow.sea_closed_by_storm ? 29u : 0u) + (g.econ.flow.local_work_shift ? 43u : 0u);
                for (int k = 0; k < core::economy::kKinds; ++k) {
                    town_key = town_key * 31u +
                               static_cast<uint64_t>(std::round(g.econ.stock[k] * 0.25)) +
                               static_cast<uint64_t>(std::round(g.econ.flow.imported_stock[k] * 0.25)) * 3u +
                               static_cast<uint64_t>(std::round((g.econ.flow.port_sea_in[k] + g.econ.flow.port_sea_out[k]) * 2.0)) * 5u +
                               static_cast<uint64_t>(std::round(g.econ.flow.season_made[k] * 0.5)) * 13u +
                               static_cast<uint64_t>(std::round(g.econ.flow.reserve_draw[k] * 2.0)) * 23u;
                }
            }
            society["town_activity_key"] = static_cast<int64_t>(town_key);
        }
    }
    society["river_moves_made"] = so.next_river_move;  // never falls (old moves are dropped after 300 years)
    society["river_season"] = so.season;
    {
        const int64_t rcount = static_cast<int64_t>(s.river_populated.size());
        const uint64_t rpk = (s.river_populated_key ^ (s.river_geometry_key * 0x9E3779B97F4A7C15ull) ^
                              (s.planet_serial * 0xBF58476D1CE4E5B9ull)) |
                             1u;
        if (rpk != cache_rpop_key_) {
            PackedByteArray populated;
            populated.resize(rcount);
            if (rcount > 0) std::memcpy(populated.ptrw(), s.river_populated.data(), static_cast<size_t>(rcount));
            cached_rpop_ = populated;
            cache_rpop_key_ = rpk;
        }
        society["river_populated"] = cached_rpop_;
        society["river_geometry_key"] = static_cast<int64_t>(s.river_geometry_key);
        society["river_count"] = rcount;
        society["river_passage_key"] = static_cast<int64_t>(s.river_passage_key);
        society["river_colour_key"] = static_cast<int64_t>(s.river_colour_key);
    }
    {
        // A Ledger for a Growing World: what the player follows, as (kind, id) pairs.
        PackedInt32Array follows;
        for (const auto &f : so.follows) {
            follows.push_back(static_cast<int32_t>(f.kind));
            follows.push_back(f.id);
        }
        society["follows"] = follows;
    }
    society["voice_key"] = static_cast<int64_t>(s.voice_key);
    society["voice_count"] = static_cast<int64_t>(so.voices.size());
    society["recurring_key"] = static_cast<int64_t>(s.recurring_key);
    society["trouble_key"] = static_cast<int64_t>(s.trouble_key);
    society["drifting_key"] = static_cast<int64_t>(s.drifting_key);
    const uint64_t record_key = s.record_key;
    society["record_key"] = static_cast<int64_t>(record_key);
    society["record_count"] = static_cast<int64_t>(so.record.size());
    society["news_key"] = static_cast<int64_t>(so.news.feed_key);
    society["news_always"] = static_cast<int64_t>(so.news.always_mask);
    society["news_never"] = static_cast<int64_t>(so.news.never_mask);
    society["news_threshold"] = core::news::threshold(so.population(), so.groups.size());
    Dictionary score;
    score["population"] = s.score.population;
    score["poorest"] = s.score.poorest;
    score["happiness"] = s.score.happiness;
    society["score"] = score;
    Dictionary interrupt;
    interrupt["years"] = so.interrupt.years;
    interrupt["kind"] = so.interrupt.kind;
    interrupt["paused"] = so.interrupt.paused;
    interrupt["text"] = String::utf8(so.interrupt.text.c_str());
    interrupt["has_place"] = so.interrupt.has_place;
    interrupt["direction"] = to_godot(so.interrupt.place);
    interrupt["problem"] = so.interrupt.problem;
    interrupt["weight"] = so.interrupt.weight;
    interrupt["followed"] = so.interrupt.followed;
    interrupt["acted"] = so.interrupt.acted;
    // The voice from the place it is about (sprint 7).
    for (const auto &v : so.voices)
        if (v.id == so.interrupt.voice) {
            interrupt["voice"] = String::utf8(v.text.c_str());
            interrupt["voice_by"] = String::utf8((v.speaker + ", " + core::voice_role_name(v.role) + " of " +
                                                  core::people_label(so, sp, v.people))
                                                     .c_str());
        }
    society["interrupt"] = interrupt;
    d["society"] = society;
    {
        std::shared_ptr<const core::PreviewSnapshot> pv;
        {
            std::lock_guard<std::mutex> lock(held_mu_);
            pv = held_preview_;
        }
        if (pv && pv->version > 0 && pv->planet_serial == s.planet_serial) {
            fill_preview_dicts(d, *pv, s);
        } else {
            core::PreviewSnapshot fallback;
            fallback.planet_serial = s.planet_serial;
            fallback.preview_tool = s.preview_tool;
            fallback.preview = s.preview;
            fallback.river_plan = s.river_plan;
            fallback.shape_plan = s.shape_plan;
            fallback.reveal_plan = s.reveal_plan;
            fallback.reveal_cells = s.reveal_cells;
            fallback.pass_sites = s.pass_sites;
            fallback.ease_plan = s.ease_plan;
            fallback.power_plan = s.power_plan;
            fallback.goal = s.goal;
            fill_preview_dicts(d, fallback, s);
        }
        Array sights;
        for (const core::GroundSight &g : s.ground_sights) {
            Dictionary e;
            e["eruption"] = g.kind == core::UpheavalKind::Eruption;
            e["feature"] = g.feature;
            e["direction"] = to_godot(g.at);
            e["volcano_kind"] = g.volcano_kind;
            e["stirring"] = g.stirring;
            e["since_years"] = g.since_years;
            e["last_size"] = g.last_size;
            e["name"] = String::utf8(g.name.c_str());
            sights.push_back(e);
        }
        d["ground_sights"] = sights;
        d["tectonic_serial"] = static_cast<int64_t>(s.tectonic_serial);
        d["plate_refusal"] = String::utf8(s.plate_refusal.c_str());
    }
    // The speeds of this part of the game.
    PackedStringArray speed_names;
    if (s.era == core::Era::Intelligence)
        for (const char *n : core::society::kSpeedNames) speed_names.push_back(n);
    else
        for (const char *n : core::kSpeedNames) speed_names.push_back(n);
    d["speed_names"] = speed_names;
    PackedFloat64Array speed_values;  // years a second, by the same index
    if (s.era == core::Era::Intelligence)
        for (double v : core::society::kSpeeds) speed_values.push_back(v);
    else
        for (double v : core::kSpeeds) speed_values.push_back(v);
    d["speed_values"] = speed_values;
    d["speed_years_per_second"] = s.speed_years_per_second;
    d["achieved_years_per_second"] = s.achieved_years_per_second;  // the pace time really keeps (-1: not known)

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
int64_t SimCore::get_texture_ad_key() const { return static_cast<int64_t>(held_->texture_ad_key); }
int64_t SimCore::get_texture_c_key() const { return static_cast<int64_t>(held_->texture_c_key); }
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

namespace {
Array slice_smooth_tiles(const core::GlobeMesh &globe, int target_tiles) {
    Array tiles;
    if (globe.indices.empty()) return tiles;
    const size_t strip = 3 * std::max<size_t>(1024, globe.indices.size() / (3 * static_cast<size_t>(target_tiles)));
    std::vector<int> local(globe.center_count, -1);
    for (size_t begin = 0; begin < globe.indices.size(); begin += strip) {
        const size_t end = std::min(begin + strip, globe.indices.size());
        core::GlobeMesh tile{};
        tile.indices.reserve(end - begin);
        for (size_t i = begin; i < end; ++i) {
            const int c = globe.indices[i];
            if (local[c] < 0) {
                local[c] = tile.center_count++;
                const auto pos = globe.positions.begin() + 3 * c;
                const auto attr = globe.custom.begin() + 4 * c;
                tile.positions.insert(tile.positions.end(), pos, pos + 3);
                tile.custom.insert(tile.custom.end(), attr, attr + 4);
            }
            tile.indices.push_back(local[c]);
        }
        tiles.push_back(mesh_to_arrays(tile));
        for (size_t i = begin; i < end; ++i) local[globe.indices[i]] = -1;
    }
    return tiles;
}
}  // namespace

Array SimCore::get_smooth_tiles() const {
    Array tiles;
    if (!held_->has_planet || !held_->grid) return tiles;
    return slice_smooth_tiles(core::build_smooth_globe_mesh(*held_->grid), 40);
}

Dictionary SimCore::tile_reach(const PackedVector3Array &verts, const Vector3 &middle, bool want_cover) {
    // The cube face and its two coordinates of a direction (Globe._cube_face_uv).
    const auto face_uv = [](const Vector3 &up, float &u, float &v) {
        float a = 0.0f, b = 0.0f;
        int face = 0;
        const float x = up.x, y = -up.z, z = up.y;
        const float ax = std::fabs(x), ay = std::fabs(y), az = std::fabs(z);
        if (ax >= ay && ax >= az) {
            a = (x >= 0.0f ? y : -y) / ax, b = z / ax;
            face = x >= 0.0f ? 0 : 1;
        } else if (ay >= ax && ay >= az) {
            a = (y >= 0.0f ? -x : x) / ay, b = z / ay;
            face = y >= 0.0f ? 2 : 3;
        } else {
            a = x / az, b = (z >= 0.0f ? y : -y) / az;
            face = z >= 0.0f ? 4 : 5;
        }
        u = std::clamp(std::atan(a) * 1.273239545f, -1.0f, 1.0f);
        v = std::clamp(std::atan(b) * 1.273239545f, -1.0f, 1.0f);
        return face;
    };
    const Vector3 dir = middle.length_squared() > 1e-12f ? middle.normalized() : Vector3(0, 1, 0);
    constexpr float kPad = 0.015f;
    const auto cell = [](float v) { return std::clamp(static_cast<int>(std::floor((v + 1.0f) * 32.0f)), 0, 63); };
    std::vector<uint8_t> seen(want_cover ? 384 * 64 : 0, 0);
    float min_dot = 1.0f;
    const Vector3 *v = verts.ptr();
    for (int64_t i = 0; i < verts.size(); ++i) {
        min_dot = std::min(min_dot, static_cast<float>(dir.dot(v[i])));
        if (!want_cover) continue;
        const auto mark = [&](const Vector3 &p) {
            float a = 0.0f, b = 0.0f;
            const int f = face_uv(p, a, b);
            for (int y = cell(b - kPad); y <= cell(b + kPad); ++y)
                for (int x = cell(a - kPad); x <= cell(a + kPad); ++x) seen[y * 384 + f * 64 + x] = 1;
        };
        mark(v[i]);
        float a = 0.0f, b = 0.0f;
        face_uv(v[i], a, b);
        if (std::fabs(a) > 0.98f || std::fabs(b) > 0.98f) {  // near a face's edge: its neighbour too
            const Vector3 n = v[i].normalized();
            const Vector3 t1 = (std::fabs(n.x) < 0.9f ? Vector3(1, 0, 0) : Vector3(0, 1, 0)).cross(n).normalized() * 0.012f;
            const Vector3 t2 = n.cross(t1).normalized() * 0.012f;
            mark(n + t1), mark(n - t1), mark(n + t2), mark(n - t2);
        }
    }
    PackedInt32Array cover;
    for (size_t i = 0; i < seen.size(); ++i)
        if (seen[i]) cover.push_back(static_cast<int32_t>(i));
    Dictionary d;
    d["dir"] = dir;
    d["ang"] = std::acos(std::clamp(min_dot, -1.0f, 1.0f)) + 0.002f;
    d["cover"] = cover;
    return d;
}

Array SimCore::get_cloud_tiles() const {
    Array tiles;
    if (!held_->has_planet || !held_->grid) return tiles;
    const int cloud_level = std::min(held_->grid->level(), 7);
    if (cloud_level == held_->grid->level()) {
        return slice_smooth_tiles(core::build_smooth_globe_mesh(*held_->grid), 20);
    }
    const auto cloud_grid = core::HexGrid::get(cloud_level);
    core::GlobeMesh globe = core::build_smooth_globe_mesh(*cloud_grid);
    const auto &fine_grid = *held_->grid;
    const int n_coarse = cloud_grid->cell_count();
    core::parallel_for(
        n_coarse, core::parallel_threads(),
        [&](int begin, int end) {
            for (int c = begin; c < end; ++c) {
                const float fine_id = static_cast<float>(fine_grid.cell_at(cloud_grid->center(c)));
                globe.custom[static_cast<size_t>(c) * 4 + 0] = fine_id;
                globe.custom[static_cast<size_t>(c) * 4 + 1] = fine_id;
                globe.custom[static_cast<size_t>(c) * 4 + 2] = fine_id;
            }
        },
        1024);
    return slice_smooth_tiles(globe, 20);
}

Array SimCore::get_smooth_mesh_arrays() const {
    if (!held_->has_planet) {
        Array arrays;
        arrays.resize(Mesh::ARRAY_MAX);
        return arrays;
    }
    return mesh_to_arrays(core::build_smooth_globe_mesh(*held_->grid));
}

// The mini maps' and flat cartography lookup: "cells" and "weights", each a
// PackedFloat32Array of three floats per pixel (an RGBF image's data), for the
// current grid. Reads current_snapshot() so it is safe to call from Godot's
// WorkerThreadPool without blocking the main thread.
Dictionary SimCore::get_map_lookup(int width, int height) const {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap || !snap->has_planet || !snap->grid || width <= 0 || height <= 0 || width > 4096 || height > 4096)
        return out;
    const core::MapLookup m = core::build_map_lookup(*snap->grid, width, height);
    PackedFloat32Array cells, weights;
    cells.resize(static_cast<int64_t>(m.cells.size()));
    weights.resize(static_cast<int64_t>(m.weights.size()));
    float *cw = cells.ptrw();
    float *ww = weights.ptrw();
    for (size_t i = 0; i < m.cells.size(); ++i) {
        cw[i] = static_cast<float>(m.cells[i]);
        ww[i] = m.weights[i];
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

int SimCore::cell_at(const Vector3 &direction) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap->has_planet || !snap->grid) return -1;
    return snap->grid->cell_at(to_core(direction));
}

Vector3 SimCore::cell_center(int cell) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap->has_planet || !snap->grid || cell < 0 || cell >= snap->grid->cell_count()) return Vector3();
    return to_godot(snap->grid->center(cell));
}

Dictionary SimCore::map_samples(const PackedVector3Array &dirs, bool with_height) const {
    Dictionary d;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    PackedInt32Array cells;
    PackedFloat32Array height;
    if (!s.has_planet || !s.grid) return d;
    const double R = s.params.radius_km, sea = s.params.ocean_level_m;
    const int64_t n_dirs = dirs.size();
    cells.resize(n_dirs);
    if (with_height) height.resize(n_dirs);
    const Vector3 *dp = dirs.ptr();
    int32_t *cp = cells.ptrw();
    float *hp = with_height ? height.ptrw() : nullptr;
    auto sample = [&](int begin, int end) {
        for (int i = begin; i < end; ++i) {
            const core::Vec3 v = core::normalize(to_core(dp[i]));
            cp[i] = s.grid->cell_at(v);
            if (with_height)
                hp[i] = static_cast<float>(core::region_height_m(*s.grid, s.elevation, s.config.seed, R, v, 1.0, s.fine.get()) - sea);
        }
    };
    if (n_dirs >= 512)
        core::parallel_for(static_cast<int>(n_dirs), core::parallel_threads(), sample, 128);
    else
        sample(0, static_cast<int>(n_dirs));
    d["cells"] = cells;
    d["height_m"] = height;
    return d;
}

Ref<Image> SimCore::continent_map_image_with_villages(const Vector3 &center, double half_span_km, int px,
                                                      const PackedColorArray &people_colours, double tint) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    px = std::clamp(px, 8, 512);
    PackedByteArray data;
    data.resize(static_cast<int64_t>(px) * px * 4);
    if (!s.has_planet || !s.grid) return Image::create_from_data(px, px, false, Image::FORMAT_RGBA8, data);
    const double R = s.params.radius_km, sea = s.params.ocean_level_m;
    const core::Vec3 c = core::normalize(to_core(center));
    // The frame the view uses (RegionView.frame_at): north toward the spin axis.
    const core::Vec3 up_axis = to_core(Vector3(0, 1, 0));
    core::Vec3 north = up_axis - c * core::dot(c, up_axis);
    if (core::length(north) < 1e-6) north = to_core(Vector3(0, 0, -1));
    north = core::normalize(north);
    const core::Vec3 east = core::normalize(core::cross(north, c));
    const int n_cells = s.grid->cell_count();
    std::vector<int32_t> owner(static_cast<size_t>(n_cells), -1);
    const core::LandUse &lu = s.society.land;
    for (size_t i = 0; i < lu.cell.size() && i < lu.people.size(); ++i)
        if (lu.cell[i] >= 0 && lu.cell[i] < n_cells) owner[static_cast<size_t>(lu.cell[i])] = lu.people[i];
    const double ang = half_span_km / R;
    uint8_t *out = data.ptrw();
    auto mix = [](double a, double b, double t) { return a + (b - a) * std::clamp(t, 0.0, 1.0); };
    for (int j = 0; j < px; ++j)
        for (int i = 0; i < px; ++i) {
            const double x = ((i + 0.5) / px * 2.0 - 1.0) * ang, y = (1.0 - (j + 0.5) / px * 2.0) * ang;
            const double r = std::sqrt(x * x + y * y);
            core::Vec3 d = c;
            if (r > 1e-12) d = core::normalize(c * std::cos(r) + (east * x + north * y) * (std::sin(r) / r));
            int ids[3];
            double w[3];
            core::cell_weights(*s.grid, d, ids, w);
            double h = 0.0;
            for (int k = 0; k < 3; ++k) h += w[k] * s.elevation[ids[k]];
            h -= sea;
            double cr, cg, cb;
            if (h <= 0.0) {
                const double t = -h / 3000.0;
                cr = mix(0.16, 0.10, t);
                cg = mix(0.36, 0.24, t);
                cb = mix(0.52, 0.40, t);
            } else {
                const double t = h / 1500.0, snow = (h - 2500.0) / 2000.0;
                cr = mix(mix(0.42, 0.62, t), 0.92, snow);
                cg = mix(mix(0.56, 0.55, t), 0.92, snow);
                cb = mix(mix(0.32, 0.40, t), 0.90, snow);
                const int cell = ids[0];
                const int32_t own = cell >= 0 && cell < n_cells ? owner[static_cast<size_t>(cell)] : -1;
                if (own >= 0 && !people_colours.is_empty()) {
                    const Color pc = people_colours[own % people_colours.size()];
                    cr = mix(cr, pc.r, tint);
                    cg = mix(cg, pc.g, tint);
                    cb = mix(cb, pc.b, tint);
                }
            }
            uint8_t *p = out + (static_cast<size_t>(j) * px + i) * 4;
            p[0] = static_cast<uint8_t>(std::clamp(cr, 0.0, 1.0) * 255.0);
            p[1] = static_cast<uint8_t>(std::clamp(cg, 0.0, 1.0) * 255.0);
            p[2] = static_cast<uint8_t>(std::clamp(cb, 0.0, 1.0) * 255.0);
            p[3] = 255;
        }
    // Plot village markers matching ContinentMap.to_map() using the Godot-frame east/north convention.
    const Vector3 g_up = center.normalized();
    Vector3 g_north = Vector3(0, 1, 0) - g_up * g_up.dot(Vector3(0, 1, 0));
    if (g_north.length() < 1e-5f) g_north = Vector3(0, 0, -1);
    g_north.normalize();
    const Vector3 g_east = g_north.cross(g_up);
    const int64_t ncols = people_colours.size();
    for (const core::Group &g : s.society.groups) {
        if (g.cell < 0 || g.cell >= n_cells) continue;
        const Vector3 dn = to_godot(s.grid->center(g.cell)).normalized();
        const double r_ang = g_up.angle_to(dn);
        Vector3 t = dn - g_up * g_up.dot(dn);
        double vx = 0.0, vy = 0.0;
        if (t.length() >= 1e-9f) {
            t.normalize();
            vx = r_ang * t.dot(g_east);
            vy = r_ang * t.dot(g_north);
        }
        const int ix = static_cast<int>((vx / ang + 1.0) * 0.5 * px);
        const int iy = static_cast<int>((1.0 - vy / ang) * 0.5 * px);
        if (ix < 1 || iy < 1 || ix >= px - 1 || iy >= px - 1) continue;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                uint8_t *q = out + (static_cast<size_t>(iy + dy) * px + (ix + dx)) * 4;
                q[0] = 20;
                q[1] = 15;
                q[2] = 13;
                q[3] = 255;
            }
        }
        if (ncols > 0) {
            const int64_t pi = ((static_cast<int64_t>(g.people) % ncols) + ncols) % ncols;
            const Color lc = lightened_color(people_colours[pi], 0.35f);
            uint8_t *q = out + (static_cast<size_t>(iy) * px + ix) * 4;
            q[0] = static_cast<uint8_t>(std::clamp(lc.r, 0.0f, 1.0f) * 255.0f);
            q[1] = static_cast<uint8_t>(std::clamp(lc.g, 0.0f, 1.0f) * 255.0f);
            q[2] = static_cast<uint8_t>(std::clamp(lc.b, 0.0f, 1.0f) * 255.0f);
            q[3] = 255;
        }
    }
    return Image::create_from_data(px, px, false, Image::FORMAT_RGBA8, data);
}

Dictionary SimCore::cell_info(int cell) const {
    Dictionary d;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || cell < 0 || cell >= s.grid->cell_count()) return d;
    d["cell"] = cell;
    d["direction"] = to_godot(s.grid->center(cell));  // sprint 10: tool runs aim at a district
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

void SimCore::keep_safe_point(const String &path, const String &name) {
    runner_->keep_safe_point(path.utf8().get_data(), name.utf8().get_data());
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

void SimCore::sync_village_people_texture(const Ref<ImageTexture> &tex) {
    if (tex.is_null()) return;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet) return;
    constexpr int W = 256;
    constexpr int N = W * W;
    uint64_t h = core::kFnvOffset;
    const uint64_t tid = static_cast<uint64_t>(tex->get_instance_id());
    core::fnv1a(h, &tid, sizeof(tid));
    const auto &groups = s.society.groups;
    const size_t cnt = groups.size();
    core::fnv1a(h, &cnt, sizeof(cnt));
    for (const core::Group &g : groups) {
        const int32_t pair[2] = {g.id, g.people};
        core::fnv1a(h, pair, sizeof(pair));
    }
    if (h == village_people_hash_ && village_people_tex_.image.is_valid()) return;
    village_people_hash_ = h;
    if (village_people_tex_.image.is_null() || village_people_tex_.width != W || village_people_tex_.height != W ||
        village_people_tex_.format != Image::FORMAT_RG8) {
        village_people_tex_.image = Image::create_empty(W, W, false, Image::FORMAT_RG8);
        village_people_tex_.width = W;
        village_people_tex_.height = W;
        village_people_tex_.format = Image::FORMAT_RG8;
    }
    uint8_t *dst = village_people_tex_.image->ptrw();
    std::memset(dst, 0, static_cast<size_t>(N) * 2);
    for (const core::Group &g : groups) {
        if (g.id < 0) continue;
        const int gid = g.id % N;
        const int v = std::clamp(g.people + 1, 0, 65535);
        dst[gid * 2] = static_cast<uint8_t>(v & 255);
        dst[gid * 2 + 1] = static_cast<uint8_t>((v >> 8) & 255);
    }
    tex->update(village_people_tex_.image);
}

void SimCore::sync_village_food_texture(const Ref<ImageTexture> &tex) {
    if (tex.is_null()) return;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet) return;
    constexpr int W = 256;
    constexpr int N = W * W;
    uint64_t h = core::kFnvOffset;
    const uint64_t tid = static_cast<uint64_t>(tex->get_instance_id());
    core::fnv1a(h, &tid, sizeof(tid));
    const auto &groups = s.society.groups;
    const size_t cnt = groups.size();
    core::fnv1a(h, &cnt, sizeof(cnt));
    for (const core::Group &g : groups) {
        const int32_t fl = g.hunger > 0.1 ? 2 : (g.food_year < 0.95 ? 1 : 0);
        const int32_t pair[2] = {g.id, fl};
        core::fnv1a(h, pair, sizeof(pair));
    }
    if (h == village_food_hash_ && village_food_tex_.image.is_valid()) return;
    village_food_hash_ = h;
    if (village_food_tex_.image.is_null() || village_food_tex_.width != W || village_food_tex_.height != W ||
        village_food_tex_.format != Image::FORMAT_R8) {
        village_food_tex_.image = Image::create_empty(W, W, false, Image::FORMAT_R8);
        village_food_tex_.width = W;
        village_food_tex_.height = W;
        village_food_tex_.format = Image::FORMAT_R8;
    }
    uint8_t *dst = village_food_tex_.image->ptrw();
    std::memset(dst, 0, static_cast<size_t>(N));
    static constexpr uint8_t kFoodBytes[4] = {0, 85, 170, 255};
    for (const core::Group &g : groups) {
        if (g.id < 0) continue;
        const int gid = g.id % N;
        const int fl = g.hunger > 0.1 ? 2 : (g.food_year < 0.95 ? 1 : 0);
        dst[gid] = kFoodBytes[fl];
    }
    tex->update(village_food_tex_.image);
}

Ref<ImageTexture> SimCore::sync_river_state_texture(const Ref<ImageTexture> &tex) {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return tex;
    const int n = s.grid->cell_count();
    constexpr int W = 512;  // RiverMask.DATA_WIDTH
    std::vector<float> ratios;
    std::vector<uint8_t> passages;
    ratios.reserve(s.rivers.size());
    passages.reserve(s.rivers.size());
    for (const auto &r : s.rivers) {
        if (r.cell < 0 || r.cell >= n || r.to < 0 || r.to >= n) continue;
        ratios.push_back(r.ratio);
        passages.push_back(static_cast<uint8_t>(r.passage));
    }
    if (ratios.empty()) return tex;
    const int count = static_cast<int>(ratios.size());
    const int H = (count + W - 1) / W;
    const bool recreate = tex.is_null() || river_state_tex_.image.is_null() || river_state_tex_.height != H ||
                          tex->get_height() != H || tex->get_width() != W;
    if (river_state_tex_.image.is_null() || river_state_tex_.width != W || river_state_tex_.height != H ||
        river_state_tex_.format != Image::FORMAT_RGF) {
        river_state_tex_.image = Image::create_empty(W, H, false, Image::FORMAT_RGF);
        river_state_tex_.width = W;
        river_state_tex_.height = H;
        river_state_tex_.format = Image::FORMAT_RGF;
    }
    float *dst = reinterpret_cast<float *>(river_state_tex_.image->ptrw());
    std::memset(dst, 0, static_cast<size_t>(W) * H * 2 * sizeof(float));
    for (int i = 0; i < count; ++i) {
        dst[i * 2] = ratios[static_cast<size_t>(i)];
        dst[i * 2 + 1] = static_cast<float>(passages[static_cast<size_t>(i)]);
    }
    if (recreate) {
        return ImageTexture::create_from_image(river_state_tex_.image);
    }
    tex->update(river_state_tex_.image);
    return tex;
}

double SimCore::get_river_ratio(int index) const {
    if (index < 0) return -1.0;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return -1.0;
    const int n = s.grid->cell_count();
    int idx = 0;
    for (const auto &r : s.rivers) {
        if (r.cell < 0 || r.cell >= n || r.to < 0 || r.to >= n) continue;
        if (idx == index) return static_cast<double>(r.ratio);
        ++idx;
    }
    return -1.0;
}

double SimCore::soundscape_hearth_presence(const Vector3 &focus, double radius_km, bool fire_active,
                                           int bearer_id) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return 0.0;
    const Vector3 f = focus.normalized();
    const int n = s.grid->cell_count();
    double best = 0.0;
    for (const core::Group &g : s.society.groups) {
        if (g.cell < 0 || g.cell >= n) continue;
        const bool keeper = fire_active && g.id == bearer_id;
        if (!keeper && !g.survival.fire) continue;
        const double km = static_cast<double>(f.angle_to(to_godot(s.grid->center(g.cell)))) * radius_km;
        const double presence = std::exp(-km / (keeper ? 65.0 : 20.0)) * (keeper ? 0.72 : 0.32);
        if (presence > best) best = presence;
    }
    return best;
}

bool SimCore::knows_place(const Vector3 &dir) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    return knows_place_snap(*snap, core::normalize(to_core(dir)));
}

double SimCore::known_detail_at(const Vector3 &dir) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return 0.0;
    const int c = s.grid->cell_at(core::normalize(to_core(dir)));
    if (c < 0 || static_cast<size_t>(c) >= s.texture_known.size()) return 0.0;
    return static_cast<double>(s.texture_known[static_cast<size_t>(c)]) / 255.0;
}

Vector3 SimCore::nearest_known_place(const Vector3 &dir) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return dir.normalized();
    const core::Vec3 target = core::normalize(to_core(dir));
    const int n = s.grid->cell_count();
    const bool has_tk = s.texture_known.size() >= static_cast<size_t>(n);
    int best = -1;
    double best_dot = -2.0;
    for (int i = 0; i < n; ++i) {
        const bool kn = has_tk ? (s.texture_known[static_cast<size_t>(i)] > 0)
                               : (static_cast<size_t>(i) < s.society.known.size() &&
                                  (s.society.known[static_cast<size_t>(i)] & core::Society::kKnown));
        if (!kn) continue;
        const double d = core::dot(target, s.grid->center(i));
        if (d > best_dot) {
            best_dot = d;
            best = i;
        }
    }
    return best >= 0 ? to_godot(s.grid->center(best)) : dir.normalized();
}

int SimCore::tile_terrain_state(int face, int level, int tx, int ty) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.terrain_tiles) return 0;
    return static_cast<int>(s.terrain_tiles->tile_state(face, level, tx, ty));
}

Dictionary SimCore::select_terrain_tiles(const Vector3 &cam_pos, double cam_dist, const Array &frustum_planes,
                                         bool use_frustum, double split_factor, double disp_margin) const {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.terrain_tiles) return out;
    std::array<std::array<double, 4>, 6> planes{};
    const bool frust = use_frustum && frustum_planes.size() == 6;
    if (frust) {
        for (int k = 0; k < 6; ++k) {
            const Plane pl = frustum_planes[k];
            const core::Vec3 n = to_core(pl.normal);
            planes[static_cast<size_t>(k)] = {n.x, n.y, n.z, static_cast<double>(pl.d)};
        }
    }
    const std::vector<core::SelectedTile> selected =
        core::select_terrain_tiles(*s.terrain_tiles, to_core(cam_pos), cam_dist, planes, frust, split_factor,
                                   disp_margin);
    const int64_t count = static_cast<int64_t>(selected.size());
    PackedInt32Array faces, levels, txs, tys;
    PackedByteArray states, stitches;
    faces.resize(count);
    levels.resize(count);
    txs.resize(count);
    tys.resize(count);
    states.resize(count);
    stitches.resize(count);
    for (int64_t i = 0; i < count; ++i) {
        const core::SelectedTile &st = selected[static_cast<size_t>(i)];
        faces.set(i, st.key.face);
        levels.set(i, st.key.level);
        txs.set(i, st.key.tx);
        tys.set(i, st.key.ty);
        states.set(i, st.known_state);
        stitches.set(i, st.stitch_mask);
    }
    out["faces"] = faces;
    out["levels"] = levels;
    out["txs"] = txs;
    out["tys"] = tys;
    out["known_states"] = states;
    out["stitch_masks"] = stitches;
    return out;
}

static uint16_t float_to_half(float f) {
    uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    const uint16_t sign = static_cast<uint16_t>((bits >> 16) & 0x8000u);
    const int exp = static_cast<int>((bits >> 23) & 0xFFu) - 127;
    uint32_t mant = bits & 0x7FFFFFu;
    if (exp > 15) return static_cast<uint16_t>(sign | 0x7BFFu);
    if (exp < -14) {
        if (exp < -24) return sign;
        mant |= 0x800000u;
        const int shift = -14 - exp;
        const uint32_t half_m = (mant + (1u << (shift + 12))) >> (shift + 13);
        return static_cast<uint16_t>(sign | half_m);
    }
    const uint32_t h = (static_cast<uint32_t>(exp + 15) << 10) + ((mant + 0x1000u) >> 13);
    return static_cast<uint16_t>(sign | std::min<uint32_t>(h, 0x7BFFu));
}

Dictionary SimCore::build_terrain_tile_arrays(int face, int level, int tx, int ty, int side, double exaggeration) {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid || !s.terrain_mask || side < 3 || side > 256 ||
        face < 0 || face >= 6 || level < 3 || level > 16 || tx < 0 || ty < 0 ||
        tx >= (1 << level) || ty >= (1 << level)) return out;
    const core::TerrainTileKey key{face, level, tx, ty};
    const double R = s.params.radius_km;
    const double sea = s.params.ocean_level_m;
    int64_t ground_rev = 0;
    core::ChannelQuery channel;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        ground_rev = tile_revision_of(s, river_counts_, key);
        out["revision"] = ground_rev;
        channel = channel_query(river_mask_);
    }
    const core::TerrainTile tile = core::build_terrain_tile(*s.grid, s.elevation, *s.terrain_mask, s.config.seed, R,
                                                            sea, exaggeration, key, side, channel, s.lake_water.get(), s.fine.get());
    auto cached = std::make_shared<CachedTileHeights>();
    cached->seed = s.config.seed;
    cached->grid_generation = s.grid_generation;
    cached->planet_radius_km = R;
    cached->key = key;
    cached->ground_revision = ground_rev;
    cached->side = tile.side;
    cached->has_known = tile.has_known;
    cached->all_interior = tile.all_interior;
    cached->height_m = tile.height_m;
    cached->surface_m = tile.surface_m;
    cached->shore_km = tile.shore_km;
    Array arrays;
    arrays.resize(Mesh::ARRAY_MAX);
    if (tile.has_known) {
        const int64_t n = static_cast<int64_t>(tile.dirs.size());
        const double scale = exaggeration / (R * 1000.0);
        PackedVector3Array vertices, normals;
        PackedFloat32Array custom0, custom1;
        PackedByteArray custom2;
        PackedColorArray colors;
        vertices.resize(n);
        normals.resize(n);
        custom0.resize(n * 4);
        custom1.resize(n * 4);
        custom2.resize(n * 4);
        colors.resize(n);
        Vector3 *wv = vertices.ptrw();
        Vector3 *wn = normals.ptrw();
        float *wc0 = custom0.ptrw();
        float *wc1 = custom1.ptrw();
        uint8_t *wc2 = custom2.ptrw();
        Color *wcol = colors.ptrw();
        // Relative to the anchor, subtracted in doubles: float32 planet space would round the ground to 0.4 m.
        const core::Vec3 anchor = core::terrain_tile_anchor(key);
        float min_h = 1e30f;
        float max_h = -1e30f;
        for (int64_t v = 0; v < n; ++v) {
            const size_t uv = static_cast<size_t>(v);
            const float hm = tile.height_m[uv];
            if (hm < min_h) min_h = hm;
            if (hm > max_h) max_h = hm;
            // Clamp to double sea level so a float32 sea_m stored in surface_m that rounded
            // downward never shifts an anchor-relative vertex by 1 float32 ULP vs sample_triangle.
            const double surf_h = std::max(static_cast<double>(tile.surface_m.empty() ? hm : tile.surface_m[uv]), sea);
            wv[v] = to_godot(tile.dirs[uv] * (1.0 + scale * surf_h) - anchor);
            wn[v] = to_godot(tile.normals[uv]);
            wc0[4 * v + 0] = static_cast<float>(tile.cells[3 * uv + 0]);
            wc0[4 * v + 1] = static_cast<float>(tile.cells[3 * uv + 1]);
            wc0[4 * v + 2] = static_cast<float>(tile.cells[3 * uv + 2]);
            wc0[4 * v + 3] = hm;
            wc1[4 * v + 0] = tile.weights[3 * uv + 0];
            wc1[4 * v + 1] = tile.weights[3 * uv + 1];
            wc1[4 * v + 2] = tile.weights[3 * uv + 2];
            wc1[4 * v + 3] = tile.shore_km.empty() ? static_cast<float>(-core::kDryShoreKm) : tile.shore_km[uv];
        }
        // CDLOD geomorphing deltas: each odd vertex stores the exact offset to its coarse parent
        // triangle (matching build_tile_indices' (c,r)->(c+1,r+1) quad diagonal), its coarse height
        // delta in CUSTOM2.w, its coarse unit normal in COLOR.rgb, and its 4-bit edge mask in COLOR.a.
        float max_err = 0.0f;
        const int tside = tile.side;
        const int last = tside - 1;
        const bool odd_side = (tside & 1) == 1;
        for (int r = 0; r < tside; ++r) {
            const int64_t row = static_cast<int64_t>(r) * tside;
            const int r_edge = (r == 0 ? 4 : 0) | (r == last ? 8 : 0);
            for (int c = 0; c < tside; ++c) {
                const int64_t v = row + c;
                const int edge_bits = (c == 0 ? 1 : 0) | (c == last ? 2 : 0) | r_edge;
                Vector3 p_c = wv[v];
                Vector3 n_c = wn[v];
                float h_c = tile.height_m[static_cast<size_t>(v)];
                if (odd_side && ((c & 1) != 0 || (r & 1) != 0)) {
                    int64_t va = v;
                    int64_t vb = v;
                    if ((c & 1) != 0 && (r & 1) == 0) {
                        va = row + (c - 1);
                        vb = row + (c + 1);
                    } else if ((c & 1) == 0 && (r & 1) != 0) {
                        va = static_cast<int64_t>(r - 1) * tside + c;
                        vb = static_cast<int64_t>(r + 1) * tside + c;
                    } else {
                        va = static_cast<int64_t>(r - 1) * tside + (c - 1);
                        vb = static_cast<int64_t>(r + 1) * tside + (c + 1);
                    }
                    p_c = (wv[va] + wv[vb]) * 0.5f;
                    h_c = 0.5f * (tile.height_m[static_cast<size_t>(va)] + tile.height_m[static_cast<size_t>(vb)]);
                    const Vector3 n_sum = wn[va] + wn[vb];
                    const real_t n_len = n_sum.length();
                    n_c = n_len > 1e-6f ? (n_sum / n_len) : wn[v];
                    const float err = std::fabs(h_c - tile.height_m[static_cast<size_t>(v)]);
                    if (err > max_err) max_err = err;
                }
                const Vector3 dp = p_c - wv[v];
                const core::Vec3 dir_f = tile.dirs[static_cast<size_t>(v)];
                const double dr = static_cast<double>(dp.x) * dir_f.x + static_cast<double>(dp.y) * dir_f.z -
                                  static_cast<double>(dp.z) * dir_f.y;
                const uint16_t hx = float_to_half(static_cast<float>(dr * (R * 250.0)));  // radial delta in 4 m units
                const uint16_t hy = float_to_half(h_c - tile.height_m[static_cast<size_t>(v)]);
                wc2[4 * v + 0] = static_cast<uint8_t>(hx & 0xFFu);
                wc2[4 * v + 1] = static_cast<uint8_t>(hx >> 8);
                wc2[4 * v + 2] = static_cast<uint8_t>(hy & 0xFFu);
                wc2[4 * v + 3] = static_cast<uint8_t>(hy >> 8);
                wcol[v] = Color(std::clamp(n_c.x * 0.5f + 0.5f, 0.0f, 1.0f),
                                std::clamp(n_c.y * 0.5f + 0.5f, 0.0f, 1.0f),
                                std::clamp(n_c.z * 0.5f + 0.5f, 0.0f, 1.0f),
                                static_cast<float>(edge_bits) / 15.0f);
            }
        }
        cached->max_morph_err_m = max_err;
        cached->all_deep_sea = tile.shore_km.empty() && max_h < static_cast<float>(sea - 80.0) && max_err < 1.5f;
        const bool river_free = !channel ||
            channel(core::tile_center_dir(key)).bank_km > core::tile_angular_radius(key) * R + 0.5;
        cached->flat_inland = tile.shore_km.empty() && river_free && min_h > static_cast<float>(sea + 5.0) &&
                              max_err < 0.05f;
        // Ground texture coordinates: metres on the tile's cube face, as the shaders' cube_local_km
        // measures them, worked out in doubles. Float32 planet space rounds the ground to 0.4 m, too
        // coarse for detail a few millimetres across. Each tile subtracts whole multiples of
        // kGroundWrapM near its anchor. Every texture period divides it, so the tiles still match.
        // Because cube_face_dir() is equiangular (tan(u * pi/4), tan(v * pi/4)), atan(a/d) == u * pi/4
        // and atan(b/d) == v * pi/4 identically for every face and vertex.
        {
            constexpr double kGroundWrapM = 4096.0;
            double u0 = 0.0, u1 = 0.0, v0 = 0.0, v1 = 0.0;
            core::tile_uv_bounds(key, u0, u1, v0, v1);
            const double rad_m = (core::kPi * 0.25) * R * 1000.0;
            const double ax = 0.5 * (u0 + u1) * rad_m;
            const double ay = 0.5 * (v0 + v1) * rad_m;
            const double ox = std::floor(ax / kGroundWrapM) * kGroundWrapM;
            const double oy = std::floor(ay / kGroundWrapM) * kGroundWrapM;
            const double x0 = u0 * rad_m - ox;
            const double y0 = v0 * rad_m - oy;
            const double dx = ((u1 - u0) * rad_m) / static_cast<double>(tile.side - 1);
            const double dy = ((v1 - v0) * rad_m) / static_cast<double>(tile.side - 1);
            PackedVector2Array uvs;
            uvs.resize(n);
            Vector2 *wu = uvs.ptrw();
            for (int r = 0; r < tile.side; ++r) {
                const real_t ry = static_cast<real_t>(y0 + static_cast<double>(r) * dy);
                const int64_t row = static_cast<int64_t>(r) * tile.side;
                for (int c = 0; c < tile.side; ++c) {
                    wu[row + c] = Vector2(static_cast<real_t>(x0 + static_cast<double>(c) * dx), ry);
                }
            }
            arrays[Mesh::ARRAY_TEX_UV] = uvs;
        }
        cached->vertices = vertices;
        cached->exaggeration = exaggeration;
        cached->bounds = AABB(vertices[0], Vector3());
        for (const auto &p : vertices) cached->bounds.expand_to(p);
        arrays[Mesh::ARRAY_VERTEX] = vertices;
        arrays[Mesh::ARRAY_NORMAL] = normals;
        arrays[Mesh::ARRAY_CUSTOM0] = custom0;
        arrays[Mesh::ARRAY_CUSTOM1] = custom1;
        arrays[Mesh::ARRAY_CUSTOM2] = custom2;
        arrays[Mesh::ARRAY_COLOR] = colors;
    }
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        if (tile_cache_seed_ != s.config.seed || tile_cache_grid_gen_ != s.grid_generation ||
            // A tile stands until its own ground changes (tile_revisions): what is on screen stays there meanwhile.
            std::fabs(tile_cache_planet_km_ - R) > 1e-6) {
            tile_heights_cache_.clear();
            tile_heights_prev_.clear();
            tile_cache_seed_ = s.config.seed;
            tile_cache_grid_gen_ = s.grid_generation;
            tile_cache_planet_km_ = R;
        }
        const uint64_t packed = key.pack();
        auto prev_it = tile_heights_cache_.find(packed);
        if (prev_it != tile_heights_cache_.end() && prev_it->second && prev_it->second->ground_revision != ground_rev)
            tile_heights_prev_[packed] = prev_it->second;
        tile_heights_cache_[packed] = std::move(cached);
    }
    out["arrays"] = arrays;
    out["anchor"] = to_godot(core::terrain_tile_anchor(key));
    out["has_known"] = tile.has_known;
    out["all_interior"] = tile.all_interior;
    out["key"] = static_cast<int64_t>(key.pack());
    return out;
}

PackedInt32Array SimCore::get_terrain_tile_indices(int side, int stitch_mask) const {
    const std::vector<int32_t> raw = core::build_tile_indices(side, static_cast<uint8_t>(stitch_mask));
    PackedInt32Array out;
    out.resize(static_cast<int64_t>(raw.size()));
    int32_t *w = out.ptrw();
    for (size_t t = 0; t + 2 < raw.size(); t += 3) {
        w[t + 0] = raw[t + 0];
        w[t + 1] = raw[t + 2];
        w[t + 2] = raw[t + 1];
    }
    return out;
}

Dictionary SimCore::commit_terrain_tiles(const PackedInt32Array &faces, const PackedInt32Array &levels,
                                         const PackedInt32Array &txs, const PackedInt32Array &tys,
                                         const PackedInt64Array &revisions) {
    Dictionary out;
    const int64_t n = std::min<int64_t>({faces.size(), levels.size(), txs.size(), tys.size()});
    const bool match_revs = revisions.size() == n;
    auto next = std::make_shared<ActiveTerrainTiles>();
    next->slot_l6.fill(-1);
    PackedByteArray cover;
    cover.resize(6 * 64 * 64);
    uint8_t *cp = cover.ptrw();
    std::memset(cp, 0, static_cast<size_t>(cover.size()));

    std::vector<size_t> source_indices;
    std::vector<core::TerrainTileKey> committed_keys;
    committed_keys.reserve(static_cast<size_t>(n));
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        next->revision = ++tile_revision_;
        next->entries.reserve(static_cast<size_t>(n));
        for (int64_t i = 0; i < n; ++i) {
            const core::TerrainTileKey key{faces[i], levels[i], txs[i], tys[i]};
            if (key.face < 0 || key.face >= 6 || key.level < 3 || key.level > 16 ||
                key.tx < 0 || key.ty < 0 || key.tx >= (1 << key.level) || key.ty >= (1 << key.level)) return {};
            committed_keys.push_back(key);
            const uint64_t packed = key.pack();
            const auto it = tile_heights_cache_.find(packed);
            if (it == tile_heights_cache_.end() || !it->second) continue;
            std::shared_ptr<const CachedTileHeights> cached = it->second;
            if (match_revs) {
                const int64_t want_rev = revisions[i];
                if (cached->ground_revision != want_rev) {
                    const auto pit = tile_heights_prev_.find(packed);
                    if (pit != tile_heights_prev_.end() && pit->second && pit->second->ground_revision == want_rev)
                        cached = pit->second;
                } else {
                    tile_heights_prev_.erase(packed);
                }
            }
            const int32_t eidx = static_cast<int32_t>(next->entries.size());
            source_indices.push_back(i);
            next->entries.push_back(cached);
            next->leaves.emplace(key.pack(), eidx);
            const int depth = key.level - core::region::kTileMaxLevel;
            if (depth > 0) {
                const int x = key.tx >> depth, y = key.ty >> depth;
                next->slot_l6[(key.face * 64 + y) * 64 + x] = -2;
                cp[y * 384 + key.face * 64 + x] = 255;
                continue;
            }
            const int shift = -depth;
            const int span = 1 << shift;
            const int x0 = key.tx << shift;
            const int y0 = key.ty << shift;
            const uint8_t cval = cached->all_interior ? 255 : 160;
            for (int y = y0; y < y0 + span && y < 64; ++y) {
                for (int x = x0; x < x0 + span && x < 64; ++x) {
                    const int slot_idx = (key.face * 64 + y) * 64 + x;
                    next->slot_l6[static_cast<size_t>(slot_idx)] = eidx;
                    cp[y * 384 + key.face * 64 + x] = cval;
                }
            }
        }
    }

    PackedByteArray stitches, finer;
    stitches.resize(n);
    finer.resize(n);
    uint8_t *sp = stitches.ptrw();
    uint8_t *fp = finer.ptrw();
    std::memset(sp, 0, static_cast<size_t>(n));
    std::memset(fp, 0, static_cast<size_t>(n));
    for (int64_t i = 0; i < n; ++i) {
        const core::TerrainTileKey &k = committed_keys[static_cast<size_t>(i)];
        if (k.level <= core::region::kTileMinLevel) continue;
        uint8_t mask = 0;
        for (int edge = 0; edge < 4; ++edge) {
            auto nb = core::tile_neighbor(k, edge);
            while (nb.level > core::region::kTileMinLevel) {
                nb = {nb.face, nb.level - 1, nb.tx >> 1, nb.ty >> 1};
                const auto it = next->leaves.find(nb.pack());
                if (it != next->leaves.end()) {
                    mask |= static_cast<uint8_t>(1u << edge);
                    const int64_t a_idx = static_cast<int64_t>(source_indices[static_cast<size_t>(it->second)]);
                    const int d = k.level - nb.level;
                    for (int ae = 0; ae < 4; ++ae) {
                        const auto anb = core::tile_neighbor(nb, ae);
                        if (anb.face == k.face && (k.tx >> d) == anb.tx && (k.ty >> d) == anb.ty) {
                            fp[a_idx] |= static_cast<uint8_t>(1u << ae);
                            break;
                        }
                    }
                    break;
                }
            }
        }
        sp[i] = mask;
    }
    for (size_t i : source_indices) next->stitches.push_back(sp[i]);
    {
        std::lock_guard<std::mutex> lock(patch_mutex_);
        if (next->revision == tile_revision_) active_tiles_ = next;
    }

    out["stitch_masks"] = stitches;
    out["finer_masks"] = finer;
    out["tile_cover"] = cover;
    out["revision"] = static_cast<int64_t>(next->revision);
    return out;
}

void SimCore::clear_terrain_tiles() {
    std::lock_guard<std::mutex> lock(patch_mutex_);
    active_tiles_.reset();
    tile_heights_cache_.clear();
    tile_heights_prev_.clear();
    ++tile_revision_;
}
