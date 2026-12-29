// Part 1's worldbuilding toolbox (Reimagine Part One): the orders the shaping
// tools give, what the view reads back about them, and the pictures of the
// ground's marks and small relief that show from orbit.
#include "sim_core.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>

#include "societas/sim/carved.h"
#include "societas/sim/economy.h"
#include "societas/sim/flow_lines.h"
#include "societas/sim/living.h"
#include "societas/sim/process_preview.h"
#include "societas/sim/region.h"
#include "societas/util/half.h"
#include "societas/util/parallel.h"

using namespace godot;
using namespace societas_bindings;
namespace core = societas;

namespace {

String text(const std::string &s) { return String::utf8(s.c_str()); }
double real(const Dictionary &d, const char *key, double other) { return d.has(key) ? static_cast<double>(d[key]) : other; }
int whole(const Dictionary &d, const char *key, int other) { return d.has(key) ? static_cast<int>(d[key]) : other; }
core::Impactor impactor_from(const Dictionary &d) {
    core::Impactor body;
    body.kind = static_cast<core::ImpactorKind>(std::clamp(whole(d, "kind", 0), 0, static_cast<int>(core::kLastImpactorKind)));
    body.diameter_km = std::clamp(real(d, "diameter_km", 10.0), core::impact::kMinDiameterKm, core::impact::kMaxDiameterKm);
    body.speed_kms = std::clamp(real(d, "speed_kms", 20.0), core::impact::kMinSpeedKms, core::impact::kMaxSpeedKms);
    body.angle_deg = std::clamp(real(d, "angle_deg", 45.0), core::impact::kMinAngleDeg, core::impact::kMaxAngleDeg);
    body.heading_rad = real(d, "heading", 0.0);
    return body;
}

Dictionary undo_dict(const core::Simulation::UndoLabel &label) {
    Dictionary d;
    d["text"] = text(label.text);
    d["rewinds"] = label.rewinds;  // takes the whole world back, clock and all
    d["years"] = label.years;
    return d;
}

const char *kShapes[] = {"sculpt", "", "area", "impact", "volcano", "endow", "influence", "water", "air", "ground", "renew"};

}  // namespace

// An order of the worldbuilder's hand: `tool` one of "sculpt", "area",
// "impact", "volcano", "endow", "influence", "water", "air", "ground" or
// "renew". The simulation checks and clamps it; one it cannot carry out says
// why in the state's `shaping.refusal`.
bool SimCore::shape(const String &tool, const Dictionary &order) {
    int which = -1;
    for (int i = 0; i < static_cast<int>(std::size(kShapes)); ++i)
        if (kShapes[i][0] && tool == String(kShapes[i])) which = i;
    if (which < 0) return false;
    const auto type = static_cast<core::CommandType>(core::kFirstShapingCommand + which);
    const Vector3 at = order.get("at", Vector3(0, 1, 0));
    if (!pointing(at)) return false;
    core::Command c = core::Command::shaping(type, whole(order, "act", 0), core::normalize(to_core(at)), real(order, "radius_km", 100.0),
                                             real(order, "strength", 0.0), real(order, "level", 0.0), real(order, "hardness", 0.0),
                                             real(order, "heading", 0.0));
    if (type == core::CommandType::Impact) {
        const core::Impactor body = impactor_from(order);
        c.act = static_cast<int32_t>(body.kind);
        c.brush.radius_km = body.diameter_km;
        c.brush.strength = body.speed_kms;
        c.level = body.angle_deg;
        c.heading = body.heading_rad;
    }
    c.speed_index = whole(order, "good", -1);
    c.flag = order.get("add", true);
    runner_->push(c);
    return true;
}

bool SimCore::shape_path(int tool, const PackedVector3Array &points, double half_km, double amount_m) {
    std::vector<core::Vec3> path;
    for (int64_t i = 0; i < points.size(); ++i)
        if (pointing(points[i])) path.push_back(core::normalize(to_core(points[i])));
    if (path.size() < 2 || path.size() > core::shaping::kMaxPathPoints) return false;
    runner_->push(core::Command::shape_path(tool, std::move(path), half_km, amount_m));
    return true;
}

// The drainage in view, and what a proposed order would make of it. `request`: "centre", "reach_km", and for
// a forecast either "path" (points, with "tool", "half_km", "amount_m") or "area" (an order as shape("area")
// takes it). Gives "lines" [{kind, width, points}], "spots" [{kind, at, value}], "notes", "forecast" and
// "ms"; empty with no planet or no such order.
Dictionary SimCore::drainage_preview(const Dictionary &request) const {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const Vector3 centre = request.get("centre", Vector3());
    if (!snap || !snap->has_planet || !snap->grid || !pointing(centre)) return out;
    const core::Snapshot &s = *snap;
    const uint64_t t0 = Time::get_singleton()->get_ticks_usec();
    core::ProcessWorld now;
    now.grid = s.grid;
    now.elevation = s.elevation;
    now.temp_c = s.climate.annual_temperature_c;
    now.rain_mm = s.climate.annual_precipitation_mm;
    now.fine = s.fine;
    now.radius_km = s.params.radius_km;
    now.sea_m = s.params.ocean_level_m;
    now.seed = s.config.seed;
    if (s.craft) {
        now.guides = s.craft->guides;
        now.next_id = static_cast<uint64_t>(s.craft->next_id);
    }
    core::ProcessWorld then;
    bool forecast = false;
    std::vector<std::pair<int32_t, int32_t>> course;
    if (request.has("path")) {
        const PackedVector3Array points = request["path"];
        core::PathOrder order;
        order.tool = static_cast<core::PathTool>(std::clamp(whole(request, "tool", 0), 0, static_cast<int>(core::kLastPathTool)));
        for (int64_t i = 0; i < points.size(); ++i)
            if (pointing(points[i])) order.points.push_back(core::normalize(to_core(points[i])));
        order.half_km = real(request, "half_km", 8.0);
        order.amount_m = real(request, "amount_m", 250.0);
        forecast = core::propose(now, &order, nullptr, then, &course);
        if (!forecast) return out;
    } else if (request.has("area")) {
        const Dictionary wanted = request["area"];
        const Vector3 at = wanted.get("at", Vector3());
        if (!pointing(at)) return out;
        core::AreaOrder order;
        order.tool = static_cast<core::AreaTool>(std::clamp(whole(wanted, "act", 0), 0, static_cast<int>(core::kLastAreaTool)));
        order.center = core::normalize(to_core(at));
        order.radius_km = real(wanted, "radius_km", 160.0);
        order.amount_m = real(wanted, "strength", 600.0);
        order.hardness = std::clamp(real(wanted, "hardness", 0.5), 0.0, 1.0);
        forecast = core::propose(now, nullptr, &order, then);
        if (!forecast) return out;
    }
    const core::DrainageProcess drainage;
    const core::ProcessLayer layer = drainage.show(now, forecast ? &then : nullptr, course, core::normalize(to_core(centre)),
                                                   std::max(50.0, real(request, "reach_km", 1500.0)));
    Array lines, spots;
    for (const core::PreviewLine &line : layer.lines) {
        PackedVector3Array points;
        points.resize(static_cast<int64_t>(line.points.size()));
        for (size_t i = 0; i < line.points.size(); ++i) points.set(static_cast<int64_t>(i), to_godot(line.points[i]));
        Dictionary d;
        d["kind"] = static_cast<int>(line.kind);
        d["width"] = line.width;
        d["points"] = points;
        lines.push_back(d);
    }
    for (const core::PreviewSpot &spot : layer.spots) {
        Dictionary d;
        d["kind"] = static_cast<int>(spot.kind);
        d["at"] = to_godot(spot.at);
        d["value"] = spot.value;
        spots.push_back(d);
    }
    PackedStringArray notes;
    for (const std::string &note : layer.notes) notes.push_back(text(note));
    out["forecast"] = layer.forecast;
    out["lines"] = lines;
    out["spots"] = spots;
    out["notes"] = notes;
    out["ms"] = static_cast<double>(Time::get_singleton()->get_ticks_usec() - t0) / 1000.0;
    return out;
}

// The state's `shaping`: what the toolbox shows about the world it is shaping.
Dictionary SimCore::shaping_state(const core::Snapshot &s) const {
    Dictionary d;
    d["refusal"] = text(s.shaping_refusal);
    d["nature_outdated"] = s.nature_outdated;
    d["undo"] = undo_dict(s.undo_label);
    d["redo"] = undo_dict(s.redo_label);
    d["craft_serial"] = static_cast<int64_t>(s.craft_serial);
    d["water_behind"] = s.water_behind;
    d["water_ready"] = s.water != nullptr;
    if (s.water) {
        d["lakes"] = static_cast<int64_t>(s.water->drainage.water_bodies.size());
        d["rivers"] = static_cast<int64_t>(s.water->rivers.size());
    }
    // As the society's own keys: the river view reads either.
    d["river_geometry_key"] = static_cast<int64_t>(s.river_geometry_key);
    d["river_passage_key"] = static_cast<int64_t>(s.river_passage_key);
    d["river_colour_key"] = static_cast<int64_t>(s.river_colour_key);
    d["river_count"] = static_cast<int64_t>(s.rivers.size());
    if (s.craft) {
        const core::Craft &c = *s.craft;
        int active = 0;
        for (const auto &v : c.volcanoes) active += v.active();
        d["volcanoes"] = static_cast<int64_t>(c.volcanoes.size());
        d["volcanoes_active"] = active;
        d["scars"] = static_cast<int64_t>(c.scars.size());
        d["endowments"] = static_cast<int64_t>(c.endowments.size());
        d["dust_wm2"] = c.dust_wm2;
        Array influences;
        for (const auto &i : c.influences) {
            Dictionary e;
            e["id"] = i.id;
            e["kind"] = static_cast<int>(i.kind);
            e["direction"] = to_godot(i.at);
            e["radius_km"] = i.radius_km;
            e["strength"] = i.strength;
            e["share"] = i.share(s.time_years);  // how much of it is left
            e["fade_years"] = i.fade_years;
            influences.push_back(e);
        }
        d["influences"] = influences;
    }
    return d;
}

// The volcanoes, craters and riches of the world, and its story. Fetch it
// again when `shaping.craft_serial` changes.
Dictionary SimCore::get_craft() const {
    Dictionary d;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap->has_planet || !snap->craft) return d;
    const core::Craft &c = *snap->craft;
    Array volcanoes, scars, endowments, story;
    for (const core::VolcanoSite &v : c.volcanoes) {
        Dictionary e;
        e["id"] = v.id;
        e["direction"] = to_godot(v.shape.at);
        e["form"] = static_cast<int>(v.shape.form);
        e["radius_km"] = v.shape.radius_km;
        e["height_m"] = v.shape.height_m;
        e["source"] = v.source;
        e["built"] = v.built;
        e["active"] = v.active();
        e["start_years"] = v.start_years;
        e["quiet_years"] = v.quiet_years;
        volcanoes.push_back(e);
    }
    for (const core::ImpactScar &s : c.scars) {
        Dictionary e;
        e["id"] = s.id;
        e["direction"] = to_godot(s.at);
        e["kind"] = static_cast<int>(s.body.kind);
        e["diameter_km"] = s.body.diameter_km;
        e["years"] = s.years;
        e["crater_km"] = s.crater_km;
        e["depth_m"] = s.depth_m;
        e["severity"] = s.severity;
        e["moon"] = s.moon;
        scars.push_back(e);
    }
    for (const core::Endowment &n : c.endowments) {
        Dictionary e;
        e["id"] = n.id;
        e["kind"] = static_cast<int>(n.kind);
        e["good"] = n.good;
        e["add"] = n.add;
        e["direction"] = to_godot(n.at);
        e["radius_km"] = n.radius_km;
        e["amount"] = n.amount;
        endowments.push_back(e);
    }
    for (const core::StoryEntry &t : c.story) {
        Dictionary e;
        e["id"] = t.id;
        e["years"] = t.years;
        e["kind"] = static_cast<int>(t.kind);
        e["placed"] = t.placed;
        e["direction"] = to_godot(t.at);
        e["title"] = text(t.title);
        e["text"] = text(t.text);
        story.push_back(e);
    }
    d["volcanoes"] = volcanoes;
    d["scars"] = scars;
    d["endowments"] = endowments;
    d["story"] = story;
    return d;
}

// What a body would do to this planet, before it is thrown.
Dictionary SimCore::plan_impact(const Dictionary &order) const {
    Dictionary d;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet) return d;
    const core::Impactor body = impactor_from(order);
    bool sea = false;
    const Vector3 at = order.get("at", Vector3());
    if (pointing(at) && s.grid) sea = s.elevation[static_cast<size_t>(s.grid->cell_at(core::normalize(to_core(at))))] <= s.params.ocean_level_m;
    const core::ImpactPlan p = core::plan_impact(body, s.params.radius_km, s.physics.gravity_ms2, sea);
    d["energy_mt"] = p.energy_mt;
    d["crater_km"] = p.crater_km;
    d["depth_m"] = p.depth_m;
    d["rim_m"] = p.rim_m;
    d["ejecta_km"] = p.ejecta_km;
    d["stretch"] = p.stretch;
    d["complex"] = p.complex;
    d["peak_ring"] = p.peak_ring;
    d["dust_wm2"] = p.dust_wm2;
    d["heat_wm2"] = p.heat_wm2;
    d["water_m"] = p.water_m;
    d["co2_bar"] = p.co2_bar;
    d["severity"] = p.severity;
    d["severity_name"] = String(core::severity_name(p.severity));
    d["in_sea"] = sea;
    return d;
}

Dictionary SimCore::volcanic_setting(const Vector3 &direction) const {
    Dictionary d;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!pointing(direction) || !s.plates || !s.plate_field || !s.plate_field->ready()) return d;
    bool fed = false;
    d["text"] = text(core::volcanic_setting(*s.plates, *s.plate_field, s.params.radius_km, to_core(direction), &fed));
    d["fed"] = fed;
    return d;
}

// The ground's height at a direction as drawn, with the small shapes of the land (m).
double SimCore::ground_height_m(const Vector3 &direction) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid || !pointing(direction)) return 0.0;
    const core::Vec3 p = core::normalize(to_core(direction));
    int ids[3];
    double w[3], z = 0.0;
    core::cell_weights(*s.grid, p, ids, w);
    for (int k = 0; k < 3; ++k) z += w[k] * s.elevation[static_cast<size_t>(ids[k])];
    return z + (s.fine ? s.fine->height_m(p) : 0.0);
}

PackedFloat32Array SimCore::drawn_heights(const PackedVector3Array &directions) const {
    PackedFloat32Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid || s.elevation.empty()) return out;
    std::shared_ptr<const RiverMaskMirror> rivers;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rivers = river_mask_;
    }
    const core::DrawnLand land = drawn_land(s, rivers.get());
    out.resize(directions.size());
    float *w = out.ptrw();
    const Vector3 *from = directions.ptr();
    core::parallel_for(static_cast<int>(directions.size()), core::parallel_threads(), [&](int b, int e) {
        for (int i = b; i < e; ++i) {
            w[i] = 0.0f;
            if (!pointing(from[i])) continue;
            const core::Vec3 p = core::normalize(to_core(from[i]));
            const core::DrawnLand::Ground g = land.at(p);
            const double above = std::max(g.height_m, g.surface_m) - s.params.ocean_level_m;
            w[i] = static_cast<float>(g.shore_km > 0.0 ? std::min(g.height_m - s.params.ocean_level_m, 0.0) : std::max(above, 0.0));
        }
    }, 64);
    return out;
}

// The rivers and standing water at a place in Part 1, and where its rain goes.
Dictionary SimCore::water_at(const Vector3 &direction) const {
    Dictionary d;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid || !s.water || !pointing(direction)) return d;
    const core::Drainage &w = s.water->drainage;
    const int c = s.grid->cell_at(core::normalize(to_core(direction)));
    if (c < 0 || c >= w.cells) return d;
    d["behind"] = s.water_behind;
    d["land"] = w.land[static_cast<size_t>(c)] != 0;
    if (!w.land[static_cast<size_t>(c)]) return d;
    d["flow_km3"] = w.flow_km3[static_cast<size_t>(c)];
    d["river"] = w.river(c);
    d["basin_km2"] = w.basin_km2[static_cast<size_t>(c)];
    d["runoff_mm"] = w.runoff_mm[static_cast<size_t>(c)];
    if (const core::WaterBody *lake = w.water_body_at(c)) {
        d["lake_km2"] = lake->area_km2;
        d["lake_m"] = lake->surface_m;
        d["lake_deep_m"] = lake->surface_m - lake->floor_m;
        d["lake_closed"] = lake->closed;
        d["lake_salty"] = lake->salty();
        d["lake_large"] = lake->large();
    }
    // Down to the water its rain ends in.
    int at = c, last = c;
    PackedVector3Array way;
    way.push_back(to_godot(s.grid->center(c)));
    for (int steps = 0; at >= 0 && steps < w.cells; ++steps) {
        last = at;
        at = w.receiver[static_cast<size_t>(at)];
        if (at >= 0 && way.size() < 4000) way.push_back(to_godot(s.grid->center(at)));
    }
    d["way"] = way;
    const core::WaterBody *end = w.water_body_at(last);
    d["ends_in_lake"] = end && end->closed;
    return d;
}

// The limits and names the toolbox needs.
Dictionary SimCore::shaping_rules() {
    Dictionary d;
    d["min_radius_km"] = core::shaping::kMinRadiusKm;
    d["max_radius_km"] = core::shaping::kMaxRadiusKm;
    d["min_path_half_km"] = core::shaping::kMinPathHalfKm;
    d["max_path_half_km"] = core::shaping::kMaxPathHalfKm;
    d["max_path_points"] = static_cast<int64_t>(core::shaping::kMaxPathPoints);
    d["max_step_m"] = core::shaping::kMaxStepM;
    d["min_impactor_km"] = core::impact::kMinDiameterKm;
    d["max_impactor_km"] = core::impact::kMaxDiameterKm;
    d["min_impact_kms"] = core::impact::kMinSpeedKms;
    d["max_impact_kms"] = core::impact::kMaxSpeedKms;
    d["min_impact_deg"] = core::impact::kMinAngleDeg;
    d["min_volcano_km"] = core::volcano::kMinRadiusKm;
    d["max_volcano_km"] = core::volcano::kMaxRadiusKm;
    d["min_volcano_m"] = core::volcano::kMinHeightM;
    d["max_volcano_m"] = core::volcano::kMaxHeightM;
    d["min_soil"] = core::resources::kMinSoil;
    d["max_soil"] = core::resources::kMaxSoil;
    d["influence_wm2"] = core::craft::kInfluenceWm2;
    Array minerals, wild;
    for (int g = 0; g < 64; ++g) {
        if (!core::economy::is_mineral(g)) continue;
        Dictionary e;
        e["good"] = g;
        e["name"] = String::utf8(core::economy::good_name(g));
        minerals.push_back(e);
    }
    for (int k = 0; k < core::living::kWildKinds; ++k) {
        const auto &kind = core::living::kind(k);
        Dictionary e;
        e["good"] = k;
        e["name"] = String::utf8(kind.name);
        e["wild"] = String::utf8(kind.wild);
        e["role"] = String::utf8(kind.role);
        e["animal"] = kind.animal;
        wild.push_back(e);
    }
    d["minerals"] = minerals;
    d["wild"] = wild;
    Array gases;
    for (const auto &g : core::gas_table()) gases.push_back(text(g.name));
    d["gases"] = gases;
    return d;
}

// --- Pictures of the shaped ground -------------------------------------------

// Per display cell, laid out as the other data textures: lava, how fresh it
// is, bright ejecta, and the ground's own colour (128: as nature has it).
// Nothing (null) while no ground is marked.
Ref<Image> SimCore::marks_image() const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid || !s.craft || s.texture_height <= 0) return {};
    const core::Craft &c = *s.craft;
    if (c.lava.empty() && c.ejecta.empty() && c.pale.empty()) return {};
    const size_t cells = static_cast<size_t>(s.grid->cell_count());
    Ref<Image> image = Image::create_empty(core::Snapshot::kTextureWidth, s.texture_height, false, Image::FORMAT_RGBA8);
    uint8_t *p = image->ptrw();
    if (static_cast<size_t>(image->get_data_size()) < cells * 4) return {};
    std::memset(p, 0, static_cast<size_t>(image->get_data_size()));
    for (size_t i = 0; i < cells; ++i) {
        if (!c.lava.empty()) {
            p[4 * i] = c.lava[i];
            p[4 * i + 1] = c.fresh[i];
        }
        if (!c.ejecta.empty()) p[4 * i + 2] = c.ejecta[i];
        p[4 * i + 3] = static_cast<uint8_t>(c.pale.empty() ? 128 : std::clamp(static_cast<int>(c.pale[i]) + 128, 0, 255));
    }
    return image;
}

// The whole planet's ground without its relief as six pairs of pictures, one for each face of the
// cube-sphere, kChart texels along with kChartRim of them past each edge (DrawnLand::broad). "ground", in
// half floats: the land's height and the sea's depth in metres, how far off the sea's shore is in km (above 0
// in the sea) and the relief's strength. "water", in bytes: the same distance for lakes, and the share of
// salt pan. From high up the shaders draw every coast, lake and slope from them, pixel by pixel. Returns
// the faces that changed since the last call (all six the first time), or nothing.
Array SimCore::relief_chart() {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    Array out;
    if (!s.has_planet || !s.grid || s.elevation.empty()) return out;
    const std::shared_ptr<const core::FineRelief> now = s.fine;
    const core::FineRelief none;
    const core::FineRelief &next = now ? *now : none;
    const double sea = s.params.ocean_level_m, radius = s.params.radius_km;
    const bool first = chart_faces_[0].is_null();
    const uint64_t water_key = s.lake_water ? s.lake_water->key : 0;
    if (first) {
        for (auto &face : chart_faces_) face = Image::create_empty(kChart, kChart, false, Image::FORMAT_RGBAH);
        for (auto &face : chart_waters_) face = Image::create_empty(kChart, kChart, false, Image::FORMAT_RG8);
    }
    bool all = first || sea != chart_sea_ || radius != chart_radius_ || chart_ground_.size() != s.elevation.size() ||
               (water_key != 0) != (chart_water_key_ != 0);
    constexpr int kInner = kChart - 2 * kChartRim;
    constexpr int kBlock = 8, kBlocks = kChart / kBlock;
    std::array<std::vector<uint8_t>, 6> dirty;
    for (auto &f : dirty) f.assign(static_cast<size_t>(kBlocks) * kBlocks, 0);
    // Marks the blocks within `reach` texels of a place, on every face whose picture or rim shows it.
    auto touch = [&](const core::Vec3 &dir, int reach) {
        for (int f = 0; f < 6; ++f) {
            const core::Vec3 axis = core::cube_face_dir(f, 0.0, 0.0);
            const double d = core::dot(axis, dir);
            if (d < 0.5) continue;
            const core::Vec3 ax = core::cube_face_dir(f, 0.5, 0.0), ay = core::cube_face_dir(f, 0.0, 0.5);
            const core::Vec3 ex = core::normalize(ax - axis * core::dot(ax, axis)), ey = core::normalize(ay - axis * core::dot(ay, axis));
            const double u = std::atan(core::dot(ex, dir) / d) * 4.0 / core::kPi, v = std::atan(core::dot(ey, dir) / d) * 4.0 / core::kPi;
            const int x = static_cast<int>(std::floor((u + 1.0) * 0.5 * kInner)) + kChartRim, y = static_cast<int>(std::floor((v + 1.0) * 0.5 * kInner)) + kChartRim;
            if (x + reach < 0 || y + reach < 0 || x - reach >= kChart || y - reach >= kChart) continue;
            for (int j = std::max(0, y - reach) / kBlock; j <= std::min(kChart - 1, y + reach) / kBlock; ++j)
                for (int i = std::max(0, x - reach) / kBlock; i <= std::min(kChart - 1, x + reach) / kBlock; ++i)
                    dirty[static_cast<size_t>(f)][static_cast<size_t>(j) * kBlocks + i] = 1;
        }
    };
    if (!all) {
        // Cells that moved enough to see, or changed between land, sea and lake.
        std::vector<int> moved;
        const auto *lakes = s.lake_water.get();
        for (size_t c = 0; c < s.elevation.size(); ++c) {
            const float a = chart_ground_[c], b = s.elevation[c];
            const uint8_t kind = lakes && c < lakes->kind.size() ? lakes->kind[c] : 0;
            if (std::fabs(a - b) > 6.0f + 0.004f * std::fabs(b) || (a > sea) != (b > sea) || kind != chart_kinds_[c]) moved.push_back(static_cast<int>(c));
        }
        if (moved.size() > s.elevation.size() / 6) {
            all = true;
        } else {
            const int reach = static_cast<int>(std::ceil(2.6 * core::cell_spacing_km(*s.grid, radius) / (radius * 0.5 * core::kPi / kInner)));
            for (int c : moved) {
                touch(s.grid->center(c), reach);
                chart_ground_[static_cast<size_t>(c)] = s.elevation[static_cast<size_t>(c)];
                chart_kinds_[static_cast<size_t>(c)] = lakes && static_cast<size_t>(c) < lakes->kind.size() ? lakes->kind[static_cast<size_t>(c)] : 0;
            }
            if ((chart_of_ ? chart_of_->serial() : 0) != next.serial()) {
                constexpr double kSpan = 2.0 * core::FineTile::kSide / core::FineRelief::kLattice;
                for (const auto &p : core::FineRelief::changed_patches(chart_of_ ? *chart_of_ : none, next))
                    touch(core::cube_face_dir(p.face, std::clamp(-1.0 + kSpan * (p.tx + 0.5), -1.0, 1.0), std::clamp(-1.0 + kSpan * (p.ty + 0.5), -1.0, 1.0)), 9);
            }
        }
    }
    if (all) {
        for (auto &f : dirty) std::fill(f.begin(), f.end(), uint8_t{1});
        chart_ground_ = s.elevation;
        chart_kinds_.assign(s.elevation.size(), 0);
        if (s.lake_water) std::copy_n(s.lake_water->kind.begin(), std::min(s.lake_water->kind.size(), chart_kinds_.size()), chart_kinds_.begin());
    }
    chart_of_ = now;
    chart_sea_ = sea;
    chart_radius_ = radius;
    chart_water_key_ = water_key;
    const core::DrawnLand land = drawn_land(s, nullptr);
    std::array<double, kChart> tan_uv;
    for (int i = 0; i < kChart; ++i)
        tan_uv[static_cast<size_t>(i)] = std::tan((-1.0 + 2.0 * (i - kChartRim + 0.5) / kInner) * (core::kPi * 0.25));
    for (int f = 0; f < 6; ++f) {
        std::vector<int> blocks;
        for (int b = 0; b < kBlocks * kBlocks; ++b)
            if (dirty[static_cast<size_t>(f)][static_cast<size_t>(b)]) blocks.push_back(b);
        if (blocks.empty()) continue;
        auto *p = reinterpret_cast<uint16_t *>(chart_faces_[static_cast<size_t>(f)]->ptrw());
        uint8_t *q = chart_waters_[static_cast<size_t>(f)]->ptrw();
        core::parallel_for(static_cast<int>(blocks.size()), 4 * core::parallel_threads(), [&](int begin, int end) {
            core::DrawnLand::BroadCursor cursor = core::DrawnLand::broad_cursor();
            for (int n = begin; n < end; ++n) {
                const int bx = blocks[static_cast<size_t>(n)] % kBlocks, by = blocks[static_cast<size_t>(n)] / kBlocks;
                for (int y = by * kBlock; y < (by + 1) * kBlock; ++y) {
                    const double b = tan_uv[static_cast<size_t>(y)];
                    for (int x = bx * kBlock; x < (bx + 1) * kBlock; ++x) {
                        const double a = tan_uv[static_cast<size_t>(x)];
                        core::Vec3 dir;
                        switch (f) {
                            case 0: dir = {1.0, a, b}; break;
                            case 1: dir = {-1.0, -a, b}; break;
                            case 2: dir = {-a, 1.0, b}; break;
                            case 3: dir = {a, -1.0, b}; break;
                            case 4: dir = {a, b, 1.0}; break;
                            default: dir = {a, -b, -1.0}; break;
                        }
                        const core::DrawnLand::Broad g = land.broad(core::normalize(dir), cursor);
                        uint16_t *t = p + 4 * (y * kChart + x);
                        t[0] = core::float_to_half(static_cast<float>(g.land_m));
                        t[1] = core::float_to_half(static_cast<float>(std::clamp(g.shore_km, -60.0, 60.0)));
                        t[2] = core::float_to_half(static_cast<float>(g.depth_m));
                        t[3] = core::float_to_half(static_cast<float>(g.rough));
                        uint8_t *k = q + 2 * (y * kChart + x);
                        k[0] = static_cast<uint8_t>(127.5 + 127.5 * std::clamp(g.lake_km / 14.0, -1.0, 1.0) + 0.5);
                        k[1] = static_cast<uint8_t>(255.0 * std::clamp(g.pan, 0.0, 1.0) + 0.5);
                    }
                }
            }
        }, 4);
        Dictionary e;
        e["face"] = f;
        e["image"] = chart_faces_[static_cast<size_t>(f)];
        e["water"] = chart_waters_[static_cast<size_t>(f)];
        out.push_back(e);
    }
    return out;
}

// The sheet of worn country as the shaders read it, in half floats: its height, how that changes along x and
// along y for each time the sheet's width, and how near a crest it is (WornLand).
Ref<Image> SimCore::worn_land_image() {
    const core::WornLand *w = core::WornLand::in_use();
    if (!w) return Ref<Image>();
    const int n = w->side, mask = n - 1;
    Ref<Image> image = Image::create_empty(n, n, false, Image::FORMAT_RGBAH);
    auto *p = reinterpret_cast<uint16_t *>(image->ptrw());
    core::parallel_for(n, core::parallel_threads(), [&](int begin, int end) {
        for (int y = begin; y < end; ++y)
            for (int x = 0; x < n; ++x) {
                const auto h = [&](int i, int j) { return w->height[static_cast<size_t>((y + j) & mask) * n + ((x + i) & mask)]; };
                uint16_t *t = p + 4 * (static_cast<size_t>(y) * n + x);
                t[0] = core::float_to_half(h(0, 0));
                t[1] = core::float_to_half((h(1, 0) - h(-1, 0)) * 0.5f * n);
                t[2] = core::float_to_half((h(0, 1) - h(0, -1)) * 0.5f * n);
                t[3] = core::float_to_half(w->ridge[static_cast<size_t>(y) * n + x]);
            }
    }, 4);
    image->generate_mipmaps();
    return image;
}

// A block of the land painter's smooth noise and its slope, which joins itself on every side.
TypedArray<Image> SimCore::paint_noise_slices() {
    constexpr int kSide = 128, kCells = 24;
    TypedArray<Image> out;
    out.resize(kSide);
    std::vector<uint16_t *> slices(kSide);
    for (int z = 0; z < kSide; ++z) {
        Ref<Image> image = Image::create_empty(kSide, kSide, false, Image::FORMAT_RGBAH);
        slices[z] = reinterpret_cast<uint16_t *>(image->ptrw());
        out[z] = image;
    }
    core::parallel_for(kSide, core::parallel_threads(), [&](int begin, int end) {
        for (int z = begin; z < end; ++z)
            for (int y = 0; y < kSide; ++y)
                for (int x = 0; x < kSide; ++x) {
                    constexpr double k = static_cast<double>(kCells) / kSide;
                    const std::array<double, 4> n = core::joined_noise({(x + 0.5) * k, (y + 0.5) * k, (z + 0.5) * k}, kCells);
                    uint16_t *t = slices[z] + 4 * (static_cast<size_t>(y) * kSide + x);
                    for (int i = 0; i < 4; ++i) t[i] = core::float_to_half(static_cast<float>(n[i]));
                }
    }, 2);
    return out;
}

// Forgets the pictures, so the next call to relief_chart gives all six.
void SimCore::forget_relief_chart() {
    chart_of_.reset();
    chart_ground_.clear();
    for (auto &face : chart_faces_) face.unref();
    for (auto &face : chart_waters_) face.unref();
}

// --- Streamed terrain over changing ground -------------------------------------

// How often the ground or the rivers under each tile (RegionView.tile_key)
// have changed. A tile built at a smaller count shows older ground.
PackedInt32Array SimCore::tile_revisions(const PackedInt64Array &keys) const {
    PackedInt32Array out;
    out.resize(keys.size());
    int32_t *w = out.ptrw();
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    std::shared_ptr<const std::vector<uint32_t>> rivers;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        rivers = river_counts_;
    }
    for (int64_t i = 0; i < keys.size(); ++i)
        w[i] = tile_revision_of(*snap, rivers, core::TerrainTileKey::unpack(static_cast<uint64_t>(keys[i])));
    return out;
}

int32_t SimCore::tile_revision_of(const core::Snapshot &s, const std::shared_ptr<const std::vector<uint32_t>> &rivers,
                                  const core::TerrainTileKey &k) {
    uint32_t n = 0;
    if (s.ground_counts) n += core::GroundWatch::newest(*s.ground_counts, k.face, k.level, k.tx, k.ty);
    if (rivers) n += core::GroundWatch::newest(*rivers, k.face, k.level, k.tx, k.ty);
    return static_cast<int32_t>(n);
}

// The land is drawn with its rivers' beds and its lakes in it. Until those of a new or loaded planet are worked
// out it is drawn without: the last planet's would stand in it as spikes and pits.
void SimCore::drop_rivers_of_another_planet(uint64_t planet) {
    if (rivers_of_.load(std::memory_order_acquire) == planet) return;
    std::shared_ptr<const RiverMaskMirror> old_mask;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        if (rivers_of_.load(std::memory_order_relaxed) == planet) return;
        rivers_of_.store(planet, std::memory_order_release);
        if (!river_mask_ || river_mask_->is_empty()) return;
        old_mask = std::move(river_mask_);
        river_mask_ = std::make_shared<RiverMaskMirror>();
        note_river_change(river_prints_of(*river_mask_));
    }
}

// What the channels are, block by block: read before spatial_mu_ is taken, for a whole planet's take a while.
std::vector<uint64_t> SimCore::river_prints_of(const RiverMaskMirror &next) {
    std::vector<uint64_t> prints(static_cast<size_t>(core::GroundWatch::kBlocks), 0);
    const double margin = 6.0 / std::max(1.0, next.planet_km) * 4.0 / core::kPi;
    for (const auto &s : next.segments) {
        uint64_t h = core::kFnvOffset;
        core::fnv1a(h, &s.a, sizeof(s.a));
        core::fnv1a(h, &s.b, sizeof(s.b));
        core::fnv1a(h, &s.half_km, sizeof(s.half_km));
        // The bed follows the land; the ground's own count covers small moves.
        const int32_t bed[2] = {static_cast<int32_t>(std::lround(s.start_m / 4.0)), static_cast<int32_t>(std::lround(s.end_m / 4.0))};
        core::fnv1a(h, bed, sizeof(bed));
        int face;
        double u, v;
        core::dir_to_cube_face(core::normalize(to_core((s.a + s.b) * 0.5f)), face, u, v);
        const int x0 = std::clamp(static_cast<int>((u - margin + 1.0) * 32.0), 0, 63), x1 = std::clamp(static_cast<int>((u + margin + 1.0) * 32.0), 0, 63);
        const int y0 = std::clamp(static_cast<int>((v - margin + 1.0) * 32.0), 0, 63), y1 = std::clamp(static_cast<int>((v + margin + 1.0) * 32.0), 0, 63);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) prints[static_cast<size_t>((face * 64 + y) * 64 + x)] += h;  // order does not matter
    }
    return prints;
}

// Counts the blocks whose channels are not as they were (spatial_mu_ held).
void SimCore::note_river_change(std::vector<uint64_t> prints) {
    auto counts = std::make_shared<std::vector<uint32_t>>(river_counts_ ? *river_counts_ : std::vector<uint32_t>(prints.size(), 0));
    ++river_count_;
    bool any = false;
    for (size_t i = 0; i < prints.size(); ++i)
        if (river_prints_.size() != prints.size() ? prints[i] != 0 : river_prints_[i] != prints[i]) {
            (*counts)[i] = river_count_;
            any = true;
        }
    river_prints_ = std::move(prints);
    if (any || !river_counts_) river_counts_ = std::move(counts);
}

// --- Currents and winds as lines -------------------------------------------------

// Ribbons along the wind (kind 0) or the surface currents (kind 1), traced
// through the simulated field. Safe on a worker thread. UV: distance along the
// line in units of its spacing, and -1 to 1 across; COLOR: speed (0 to 1),
// warmth (0 to 1, 0.5 neutral), how far from the line's ends, and the line's phase.
Dictionary SimCore::flow_lines(int kind, double spacing_km, double height) const {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return out;
    const bool sea = kind == 1;
    const std::vector<float> &east = sea ? s.climate.current_east : s.climate.wind_east;
    const std::vector<float> &north = sea ? s.climate.current_north : s.climate.wind_north;
    const size_t cells = static_cast<size_t>(s.grid->cell_count());
    if (east.size() != cells || north.size() != cells) return out;
    core::FlowField f;
    f.grid = s.grid.get();
    f.east = &east;
    f.north = &north;
    if (sea && s.climate.current_heat.size() == cells) f.tint = &s.climate.current_heat;
    if (sea) {
        f.elevation = &s.elevation;
        f.sea_m = s.params.ocean_level_m;
    }
    const double spacing = std::clamp(spacing_km, 60.0, 2000.0) / s.params.radius_km;
    const core::FlowLines lines = core::trace_flow(f, spacing, spacing * (sea ? 16.0 : 13.0), sea ? 0.012 : 0.4);
    const int64_t points = static_cast<int64_t>(lines.points.size());
    const double fast = sea ? 0.55 : 13.0;
    PackedVector3Array vertices, normals;
    PackedVector2Array uvs;
    PackedColorArray colours;
    PackedInt32Array indices;
    vertices.resize(points * 2);
    normals.resize(points * 2);
    uvs.resize(points * 2);
    colours.resize(points * 2);
    indices.resize(std::max<int64_t>(0, points - lines.count()) * 6);
    Vector3 *pv = vertices.ptrw(), *pn = normals.ptrw();
    Vector2 *pu = uvs.ptrw();
    Color *pc = colours.ptrw();
    int32_t *pi = indices.ptrw();
    int64_t quads = 0;
    for (int l = 0; l < lines.count(); ++l) {
        const int a = lines.starts[static_cast<size_t>(l)], b = lines.starts[static_cast<size_t>(l) + 1];
        double along = 0.0;
        const float phase = static_cast<float>(std::fmod(l * 0.6180339887, 1.0));
        for (int i = a; i < b; ++i) {
            const core::Vec3 &p = lines.points[static_cast<size_t>(i)];
            const core::Vec3 &before = lines.points[static_cast<size_t>(std::max(a, i - 1))], &after = lines.points[static_cast<size_t>(std::min(b - 1, i + 1))];
            if (i > a) along += core::length(p - before) / spacing;
            const core::Vec3 side = core::normalize(core::cross(p, after - before));
            const double speed = std::clamp(lines.speed[static_cast<size_t>(i)] / fast, 0.0, 1.0);
            const double end = std::min(i - a, b - 1 - i) / std::max(1.0, std::min(7.0, (b - a) * 0.35));
            const double wide = spacing * (0.030 + 0.075 * std::sqrt(speed)) * std::sqrt(std::clamp(end, 0.0, 1.0));
            const double warmth = std::clamp(0.5 + lines.tint[static_cast<size_t>(i)] / 60.0, 0.0, 1.0);
            const Color colour(static_cast<float>(speed), static_cast<float>(warmth), static_cast<float>(std::clamp(end, 0.0, 1.0)), phase);
            for (int k = 0; k < 2; ++k) {
                const int64_t v = 2 * static_cast<int64_t>(i) + k;
                pv[v] = to_godot(core::normalize(p + side * (k ? wide : -wide)) * (1.0 + height));
                pn[v] = to_godot(p);
                pu[v] = Vector2(static_cast<real_t>(along), k ? 1.0f : -1.0f);
                pc[v] = colour;
            }
            if (i + 1 < b) {
                const int32_t q = 2 * i;
                const int32_t tri[6] = {q, q + 1, q + 2, q + 1, q + 3, q + 2};
                std::memcpy(pi + quads * 6, tri, sizeof(tri));
                ++quads;
            }
        }
    }
    if (points > 0) {
        Array arrays;
        arrays.resize(Mesh::ARRAY_MAX);
        arrays[Mesh::ARRAY_VERTEX] = vertices;
        arrays[Mesh::ARRAY_NORMAL] = normals;
        arrays[Mesh::ARRAY_TEX_UV] = uvs;
        arrays[Mesh::ARRAY_COLOR] = colours;
        arrays[Mesh::ARRAY_INDEX] = indices;
        out["arrays"] = arrays;
    }
    out["lines"] = lines.count();
    out["key"] = static_cast<int64_t>(s.texture_ad_key);
    return out;
}
