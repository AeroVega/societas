// The worldbuilder's hand and the planet's own geology in Part 1 (Reimagine
// Part One): the Simulation's side of sim/landforms.h and sim/craft.h.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "societas/sim/craft.h"
#include "societas/sim/economy.h"
#include "societas/sim/eon.h"
#include "societas/sim/living.h"
#include "societas/sim/region.h"
#include "societas/sim/simulation.h"
#include "societas/util/check.h"
#include "societas/util/rng.h"

namespace societas {

namespace {

std::string number(double v, int digits = 0) {
    char out[48];
    std::snprintf(out, sizeof out, "%.*f", digits, v);
    return out;
}

const char *form_name(VolcanoForm f) {
    switch (f) {
        case VolcanoForm::Shield: return "shield volcano";
        case VolcanoForm::Cone: return "steep volcano";
        case VolcanoForm::Caldera: return "great caldera";
        case VolcanoForm::LavaField: return "lava field";
    }
    return "volcano";
}

bool points_somewhere(const Vec3 &v) { return length(v) >= 1e-9; }

uint8_t faded(uint8_t v, double keep) { return static_cast<uint8_t>(std::floor(v * keep)); }

}  // namespace

std::shared_ptr<const Craft> Simulation::craft_view() const {
    if (!craft_view_ || craft_view_serial_ != craft_serial_) {
        craft_view_ = std::make_shared<Craft>(craft_);
        craft_view_serial_ = craft_serial_;
    }
    return craft_view_;
}

// --- Orders, checked ------------------------------------------------------------

bool Simulation::canonical_shaping(Command &c) const {
    if (!std::isfinite(c.level) || !std::isfinite(c.hardness) || !std::isfinite(c.heading) || c.path.size() > shaping::kMaxPathPoints)
        return false;
    c.hardness = std::clamp(c.hardness, 0.0, 1.0);
    const bool placed = c.type != CommandType::PlanetWater && c.type != CommandType::Air && c.type != CommandType::RenewNature &&
                        c.type != CommandType::ShapePath;
    if (placed) {
        if (!points_somewhere(c.brush.center)) return false;
        c.brush.center = normalize(c.brush.center);
    }
    double &radius = c.brush.radius_km, &strength = c.brush.strength;
    switch (c.type) {
        case CommandType::Sculpt:
            if (c.act < 0 || c.act > kLastSculptMode) return false;
            radius = std::clamp(radius, shaping::kMinRadiusKm, shaping::kMaxRadiusKm);
            strength = std::clamp(strength, 0.0, c.act == 2 || c.act == 4 ? 1.0 : shaping::kMaxStepM);
            break;
        case CommandType::ShapePath: {
            if (c.act < 0 || c.act > kLastPathTool) return false;
            PathOrder order;
            order.points = std::move(c.path);
            order.half_km = radius;
            order.amount_m = strength;
            const bool ok = canonical_path(order, params_.radius_km);
            c.path = std::move(order.points);
            radius = order.half_km;
            strength = order.amount_m;
            return ok;
        }
        case CommandType::ShapeArea: {
            if (c.act < 0 || c.act > kLastAreaTool) return false;
            AreaOrder order;
            order.radius_km = radius;
            order.amount_m = strength;
            canonical_area(order);
            radius = order.radius_km;
            strength = order.amount_m;
            break;
        }
        case CommandType::Impact:
            if (c.act < 0 || c.act > kLastImpactorKind) return false;
            radius = std::clamp(radius, impact::kMinDiameterKm, impact::kMaxDiameterKm);
            strength = std::clamp(strength, impact::kMinSpeedKms, impact::kMaxSpeedKms);
            c.level = std::clamp(c.level, impact::kMinAngleDeg, impact::kMaxAngleDeg);
            break;
        case CommandType::RaiseVolcano:
            if (c.act < 0 || c.act > kLastVolcanoForm || craft_.volcanoes.size() >= Craft::kMaxVolcanoes) return false;
            radius = std::clamp(radius, volcano::kMinRadiusKm, volcano::kMaxRadiusKm);
            strength = std::clamp(strength, volcano::kMinHeightM, volcano::kMaxHeightM);
            c.level = std::clamp(c.level, 1.0e3, 5.0e7);
            break;
        case CommandType::Endow: {
            if (c.act < 0 || c.act > kLastResourceKind) return false;
            radius = std::clamp(radius, 10.0, 1500.0);
            if (c.speed_index == -2) return true;  // clears what is here, whatever its kind
            const auto kind = static_cast<ResourceKind>(c.act);
            if (!endowment_kind(kind) || craft_.endowments.size() >= Craft::kMaxEndowments) return false;
            if (kind == ResourceKind::Deposit && !economy::is_mineral(c.speed_index)) return false;
            if (kind == ResourceKind::Wild && (c.speed_index < 0 || c.speed_index >= living::kWildKinds)) return false;
            if (kind == ResourceKind::Soil) strength = std::clamp(strength, resources::kMinSoil, resources::kMaxSoil);
            else strength = 0.0;
            break;
        }
        case CommandType::Influence:
            if (c.act < -1 || c.act > kLastInfluenceKind) return false;
            radius = std::clamp(radius, 100.0, 5000.0);
            strength = std::clamp(strength, 0.05, 1.0);
            c.level = std::clamp(c.level, craft::kMinInfluenceYears, craft::kMaxInfluenceYears);
            break;
        case CommandType::PlanetWater:
            strength = std::clamp(strength, -3000.0, 3000.0);
            if (std::fabs(strength) < 0.5) return false;
            break;
        case CommandType::Air: {
            if (c.act < 0 || c.act >= static_cast<int32_t>(gas_table().size())) return false;
            const std::string &gas = gas_table()[static_cast<size_t>(c.act)].name;
            // Within what the climate is calibrated for; oxygen is life's to make.
            if (gas == "nitrogen") strength = std::clamp(strength, 0.3, developer_mode_ ? 10.0 : 3.0);
            else if (gas == "carbon_dioxide") strength = std::clamp(strength, 0.0001, developer_mode_ ? 1.0 : 0.05);
            else return false;
            break;
        }
        case CommandType::GroundColour:
            if (c.act < 0 || c.act > 2) return false;
            radius = std::clamp(radius, 30.0, 3000.0);
            strength = std::clamp(strength, 0.0, 1.0);
            break;
        case CommandType::RenewNature:
            return nature_outdated();
        default:
            break;
    }
    return true;
}

double Simulation::ground_m(const Vec3 &where) const {
    if (!points_somewhere(where)) return 0.0;
    return globe_height_m(*grid_, elevation_, normalize(where), craft_.fine.get());
}

ImpactPlan Simulation::plan_impact(const Impactor &body, const Vec3 &where) const {
    return societas::plan_impact(body, params_.radius_km, physics().gravity_ms2, ground_m(where) < params_.ocean_level_m);
}

Simulation::UndoLabel Simulation::undo_label(bool redo) const {
    UndoLabel out;
    if (!redo && stroke_open_ && (!group_cells_.empty() || group_fine_ != craft_.fine)) {
        out.text = "the last stroke";
        return out;
    }
    const auto &steps = redo ? redo_ : undo_;
    if (steps.empty()) return out;
    const UndoStep &s = steps.back();
    out.text = !s.label.empty() ? s.label : s.plates ? "the plate change" : s.terrain ? "the last stroke" : "the planet setting";
    out.rewinds = s.world_before != nullptr;
    out.years = s.years;
    return out;
}

// --- True undo ------------------------------------------------------------------

void Simulation::begin_world_step(const std::string &label) {
    UndoStep step;
    // The order that follows is in the log already: the kept world must not hold it.
    const RecordedCommand order = log_.back();
    log_.pop_back();
    if (stroke_open_) {
        close_stroke();
        log_.push_back({tick_, Command::of(CommandType::EndStroke)});
    }
    step.world_before = std::make_shared<const std::vector<uint8_t>>(save());
    log_.push_back(order);
    step.years = time_years_;
    step.label = label;
    push_undo(std::move(step));
}

bool Simulation::rewind(const std::vector<uint8_t> &world) {
    // Loading clears the undo history, which is kept here, and starts a new
    // grid generation, which the same grid doesn't need.
    auto undo = std::move(undo_);
    auto redo = std::move(redo_);
    const int generation = grid_generation_, level = grid_->level();
    const uint64_t edit = hardship_edit_;
    std::string error;
    const bool ok = load(world.data(), world.size(), error);
    SOCIETAS_CHECK(ok, "a kept world loads again");
    if (grid_->level() == level) grid_generation_ = generation;
    hardship_edit_ = edit + 1;
    undo_ = std::move(undo);
    redo_ = std::move(redo);
    if (!paused_) {
        // The moment comes back at rest, so it can be looked at; the log says so too.
        paused_ = true;
        log_.push_back({tick_, Command::set_paused(true)});
    }
    return ok;
}

// --- Orders, carried out --------------------------------------------------------

void Simulation::remember(const ReliefEdit &edit) {
    if (group_touched_.size() != elevation_.size()) group_touched_.assign(elevation_.size(), 0);
    // Remember each cell's height before its first change in this drag.
    for (size_t i = 0; i < edit.cells.size(); ++i) {
        const int c = edit.cells[i];
        if (group_touched_[c]) continue;
        group_touched_[c] = 1;
        group_cells_.push_back(c);
        group_before_.push_back(edit.before[i]);
    }
}

void Simulation::sculpt_dab(const Command &c) {
    SculptDab dab;
    dab.mode = static_cast<SculptMode>(c.act);
    dab.center = c.brush.center;
    dab.radius_km = c.brush.radius_km;
    dab.strength = c.brush.strength;
    dab.hardness = c.hardness;
    dab.level_m = c.level;
    const bool lone = !stroke_open_;
    if (lone) {
        stroke_limited_ = false;
        group_fine_ = craft_.fine;
        group_guides_ = craft_.guides;
        stroke_open_ = true;
    }
    const bool broad = dab.radius_km > shaping::kFineSculptKm;
    const auto fine_was = craft_.fine;
    ReliefEdit edit;
    if (broad && dab.mode != SculptMode::Smooth) {
        // Broad Raise/Lower/Flatten/Roughen only modify cell elevation (cells_only = true in sculpt()).
        FineRelief unused_fine;
        edit = sculpt(*grid_, params_.radius_km, elevation_, unused_fine, dab, relief());
    } else {
        auto fine = std::make_shared<FineRelief>(*craft_.fine);
        edit = sculpt(*grid_, params_.radius_km, elevation_, *fine, dab, relief());
        if (fine->serial() != craft_.fine->serial()) craft_.fine = std::move(fine);
    }
    stroke_limited_ = stroke_limited_ || edit.limited;
    // A dab that moved nothing leaves the world as it was: no new weather or water, no undo step.
    if (edit.cells.empty() && craft_.fine == fine_was) {
        if (lone) close_stroke();
        return;
    }
    land_changed(kGradual);
    remember(edit);
    static const char *const names[] = {"raising the land", "lowering the land", "smoothing the land", "roughening the land", "levelling the land"};
    group_label_ = names[c.act];
    if (lone) close_stroke();
}

void Simulation::shape(const Command &c) {
    shaping_refusal_.clear();
    if (c.type == CommandType::Sculpt) {
        sculpt_dab(c);
        return;
    }
    close_stroke();
    const uint64_t seed = shape_seed(config_.seed, static_cast<uint64_t>(craft_.next_id));
    auto fine = std::make_shared<FineRelief>(*craft_.fine);
    auto lists = [&](const std::string &label) {
        UndoStep step;
        step.lists = true;
        step.endow_before = craft_.endowments;
        step.influence_before = craft_.influences;
        step.pale_before = craft_.pale;
        step.label = label;
        return step;
    };
    auto keep_lists = [&](UndoStep step) {
        step.endow_after = craft_.endowments;
        step.influence_after = craft_.influences;
        step.pale_after = craft_.pale;
        ground_marked_ = true;
        ++hardship_edit_;
        push_undo(std::move(step));
    };
    switch (c.type) {
        case CommandType::ShapePath:
        case CommandType::ShapeArea: {
            stroke_open_ = true;
            stroke_limited_ = false;
            group_fine_ = craft_.fine;
            group_guides_ = craft_.guides;
            ReliefEdit edit;
            StoryKind kind = StoryKind::Basin;
            std::string title;
            if (c.type == CommandType::ShapePath) {
                PathOrder order;
                order.tool = static_cast<PathTool>(c.act);
                order.points = c.path;
                order.half_km = c.brush.radius_km;
                order.amount_m = c.brush.strength;
                order.seed = seed;
                std::vector<std::pair<int32_t, int32_t>> course;
                edit = shape_path(*grid_, params_.radius_km, elevation_, *fine, order, params_.ocean_level_m, relief(), &course);
                craft_.follow(course);
                static const char *const names[] = {"the valley", "the ridge", "the river's course", "the strait", "the land bridge"};
                group_label_ = names[c.act];
                if (order.tool == PathTool::Strait) { kind = StoryKind::Strait; title = "A strait opened"; }
                if (order.tool == PathTool::LandBridge) { kind = StoryKind::LandBridge; title = "A land bridge rose"; }
                if (order.tool == PathTool::River) { kind = StoryKind::River; title = "A river found its course"; }
            } else {
                AreaOrder order;
                order.tool = static_cast<AreaTool>(c.act);
                order.center = c.brush.center;
                order.radius_km = c.brush.radius_km;
                order.amount_m = c.brush.strength;
                order.hardness = c.hardness;
                order.seed = seed;
                edit = shape_area(*grid_, params_.radius_km, elevation_, *fine, order, params_.ocean_level_m, relief());
                static const char *const names[] = {"the basin", "the plateau", "the delta", "the weathering"};
                group_label_ = names[c.act];
                if (order.tool == AreaTool::Basin) title = "A basin sank";
            }
            if (fine->serial() != craft_.fine->serial()) craft_.fine = std::move(fine);
            ++craft_.next_id;
            stroke_limited_ = edit.limited;
            remember(edit);
            if (edit.cells.empty() && group_fine_ == craft_.fine && group_guides_ == craft_.guides)
                shaping_refusal_ = "The ground there already has that shape.";
            else if (!title.empty()) {
                const Vec3 at = c.type == CommandType::ShapePath ? c.path[c.path.size() / 2] : c.brush.center;
                craft_.tell(kind, time_years_, &at, title, "You shaped it at " + place_text(at) + ".");
            }
            close_stroke();
            break;
        }
        case CommandType::Impact: {
            Impactor body;
            body.kind = static_cast<ImpactorKind>(c.act);
            body.diameter_km = c.brush.radius_km;
            body.speed_kms = c.brush.strength;
            body.angle_deg = c.level;
            body.heading_rad = c.heading;
            begin_world_step("the impact");
            static const char *const names[] = {"A stony asteroid", "An iron asteroid", "A comet"};
            strike(body, c.brush.center, plan_impact(body, c.brush.center), names[c.act]);
            update_fate(0.0, true);
            crust_follows();
            ++hardship_edit_;
            break;
        }
        case CommandType::RaiseVolcano: {
            VolcanoSite site;
            site.shape.form = static_cast<VolcanoForm>(c.act);
            site.shape.at = c.brush.center;
            site.shape.radius_km = c.brush.radius_km;
            site.shape.height_m = c.brush.strength;
            begin_world_step(std::string("the ") + form_name(site.shape.form));
            site.id = craft_.next_id++;
            site.shape.seed = seed;
            site.span_years = c.level;
            site.start_years = time_years_;
            site.due = 0.12;  // the first lava is out at once; time does the rest
            lay_lava(site);
            craft_.volcanoes.push_back(site);
            craft_.tell(StoryKind::Volcano, time_years_, &site.shape.at, std::string("A ") + form_name(site.shape.form) + " broke through",
                        "At " + place_text(site.shape.at) + ". " + volcanic_setting(site.shape.at));
            crust_follows();
            ++hardship_edit_;
            break;
        }
        case CommandType::Endow: {
            const double r = c.brush.radius_km;
            auto here = [&](const Endowment &e) { return angle_between(e.at, c.brush.center) * params_.radius_km < std::max(r, e.radius_km); };
            UndoStep step = lists(c.speed_index == -2 ? "clearing the endowment" : "the endowment");
            if (c.speed_index == -2) {
                const size_t before = craft_.endowments.size();
                craft_.endowments.erase(std::remove_if(craft_.endowments.begin(), craft_.endowments.end(), here), craft_.endowments.end());
                if (craft_.endowments.size() == before) {
                    shaping_refusal_ = "Nothing you placed lies here.";
                    return;
                }
            } else {
                if (ground_m(c.brush.center) <= params_.ocean_level_m) {
                    shaping_refusal_ = "Natural riches are placed on land.";
                    return;
                }
                Endowment e;
                e.id = craft_.next_id++;
                e.kind = static_cast<ResourceKind>(c.act);
                e.good = c.speed_index;
                e.add = c.flag;
                e.at = c.brush.center;
                e.radius_km = r;
                e.amount = c.brush.strength;
                craft_.endowments.push_back(e);
            }
            keep_lists(std::move(step));
            break;
        }
        case CommandType::Influence: {
            UndoStep step = lists(c.act < 0 ? "lifting the influence" : "the influence");
            if (c.act < 0) {
                const size_t before = craft_.influences.size();
                craft_.influences.erase(std::remove_if(craft_.influences.begin(), craft_.influences.end(), [&](const Influence &i) {
                    return angle_between(i.at, c.brush.center) * params_.radius_km < std::max(i.radius_km, c.brush.radius_km);
                }), craft_.influences.end());
                if (craft_.influences.size() == before) {
                    shaping_refusal_ = "No influence reaches here.";
                    return;
                }
            } else {
                if (craft_.influences.size() >= Craft::kMaxInfluences) craft_.influences.erase(craft_.influences.begin());
                Influence i;
                i.id = craft_.next_id++;
                i.kind = static_cast<InfluenceKind>(c.act);
                i.at = c.brush.center;
                i.radius_km = c.brush.radius_km;
                i.strength = c.brush.strength;
                i.start_years = time_years_;
                i.fade_years = c.level;
                craft_.influences.push_back(i);
            }
            keep_lists(std::move(step));
            break;
        }
        case CommandType::GroundColour: {
            UndoStep step = lists("the new ground");
            const std::vector<int8_t> was = craft_.pale;
            if (craft_.pale.empty()) craft_.pale.assign(elevation_.size(), 0);
            const BrushFootprint fp = brush_footprint(*grid_, params_.radius_km, c.brush.center, c.brush.radius_km);
            const double to = c.act == 0 ? 100.0 : c.act == 1 ? -60.0 : 0.0;
            for (size_t i = 0; i < fp.cells.size(); ++i) {
                int8_t &p = craft_.pale[static_cast<size_t>(fp.cells[i])];
                const double w = c.brush.strength * brush_weight(fp.distance_km[i] / c.brush.radius_km, 0.2);
                p = static_cast<int8_t>(std::lround(p + (to - p) * w));
            }
            if (std::all_of(craft_.pale.begin(), craft_.pale.end(), [](int8_t v) { return v == 0; })) craft_.pale.clear();
            if (craft_.pale == was) {
                shaping_refusal_ = "The ground there already has that colour.";
                return;
            }
            keep_lists(std::move(step));
            break;
        }
        case CommandType::PlanetWater: {
            // The sea must stay a sea with shores: neither a dry planet nor a drowned one.
            const double level = std::clamp(params_.ocean_level_m + c.brush.strength, -constants::kMaxOceanLevelM, constants::kMaxOceanLevelM);
            double wet = 0.0, all = 0.0;
            for (int i = 0; i < grid_->cell_count(); ++i) {
                all += grid_->area(i);
                if (elevation_[i] <= level) wet += grid_->area(i);
            }
            if (!developer_mode_ && (wet / all < 0.04 || wet / all > 0.985) ) {
                shaping_refusal_ = c.brush.strength < 0.0 ? "That would dry up the last of the sea." : "That would drown the last of the land.";
                return;
            }
            begin_world_step(c.brush.strength > 0.0 ? "the added water" : "the water taken away");
            const double by = level - params_.ocean_level_m;
            fate_.water_added_m += by * std::max(climate_->ocean_area_share(), 0.05);
            update_fate(0.0, true);
            craft_.tell(StoryKind::Water, time_years_, nullptr, by > 0.0 ? "The planet gained water" : "The planet lost water",
                        "The sea " + std::string(by > 0.0 ? "rose " : "fell ") + number(std::fabs(by)) + " m.");
            crust_follows();
            ++hardship_edit_;
            break;
        }
        case CommandType::Air:
            begin_world_step("the change of air");
            atmosphere_.partial_bar[static_cast<size_t>(c.act)] = c.brush.strength;
            read_fate();
            ++hardship_edit_;
            break;
        case CommandType::RenewNature:
            begin_world_step("the renewed winds and seas");
            climate_->set_circulation(Climate::kLatestCirculation);
            config_.circulation = Climate::kLatestCirculation;
            craft_.rules = Craft::kLatestRules;
            craft_.worn_years = time_years_;
            synced_plates_ = 0;
            land_changed(0);
            settle();  // the first solution, so the world is whole before anything reads or saves it
            ++hardship_edit_;
            break;
        default:
            break;
    }
}

// --- Impacts --------------------------------------------------------------------

void Simulation::strike(const Impactor &body, const Vec3 &where, const ImpactPlan &plan, const char *what) {
    const Vec3 at = normalize(where);
    const uint64_t seed = hash64(config_.seed ^ (static_cast<uint64_t>(craft_.next_id) << 20) ^ 0x1A9AC7ull);
    const bool sea = ground_m(at) < params_.ocean_level_m;
    auto fine = std::make_shared<FineRelief>(*craft_.fine);
    make_crater(*grid_, params_.radius_km, elevation_, *fine, at, plan, body.heading_rad, seed, relief());
    craft_.fine = std::move(fine);
    land_changed(0);
    mark_ejecta(at, plan, body.heading_rad, seed);
    ImpactScar scar;
    scar.id = craft_.next_id++;
    scar.at = at;
    scar.body = body;
    scar.years = time_years_;
    scar.crater_km = plan.crater_km;
    scar.depth_m = plan.depth_m;
    scar.stretch = plan.stretch;
    scar.severity = plan.severity;
    if (craft_.scars.size() >= Craft::kMaxScars) craft_.scars.erase(craft_.scars.begin());
    craft_.scars.push_back(scar);
    // The sky and the sea take their share.
    craft_.dust_wm2 = std::max(-90.0, craft_.dust_wm2 + plan.dust_wm2);
    fate_.impact_heat_wm2 += plan.heat_wm2;
    fate_.water_added_m += plan.water_m;
    atmosphere_.partial_bar[static_cast<size_t>(gas_index("carbon_dioxide"))] += plan.co2_bar;
    if (fate_.strikes.size() >= FateState::kMaxStrikes) fate_.strikes.erase(fate_.strikes.begin());
    fate_.strikes.push_back({at, time_years_});
    std::string text = std::string(what) + " " + number(body.diameter_km, body.diameter_km < 10.0 ? 1 : 0) + " km across struck " +
                       (sea ? "the sea" : "the land") + " at " + place_text(at) + " and left a crater " + number(plan.crater_km) + " km wide.";
    if (plan.dust_wm2 < -20.0) text += " Its dust darkened the sky for years.";
    craft_.tell(StoryKind::Impact, time_years_, &at, severity_name(plan.severity), text);
}

void Simulation::mark_ejecta(const Vec3 &where, const ImpactPlan &plan, double heading, uint64_t seed) {
    if (craft_.ejecta.empty()) craft_.ejecta.assign(elevation_.size(), 0);
    const BrushFootprint fp = brush_footprint(*grid_, params_.radius_km, where, std::min(4.4 * plan.crater_km, 0.9 * kPi * params_.radius_km));
    for (int32_t c : fp.cells) {
        const double e = 255.0 * ejecta_share(grid_->center(c), where, params_.radius_km, plan, heading, seed);
        craft_.ejecta[static_cast<size_t>(c)] = std::max(craft_.ejecta[static_cast<size_t>(c)], static_cast<uint8_t>(std::lround(e)));
        // Fresh rock buries old lava.
        if (!craft_.lava.empty() && e > 128.0) craft_.lava[static_cast<size_t>(c)] = faded(craft_.lava[static_cast<size_t>(c)], 0.4);
    }
}

// The giant impact: a basin with rings, the pits its falling debris dug, and
// a floor that filled with lava. The basin is far wider than the fine relief
// is meant for, so the cells hold it; its debris has crisp craters.
void Simulation::moon_scars(const Vec3 &where, const MoonImpact &m) {
    const uint64_t seed = hash64(config_.seed ^ 0x3007ull ^ (static_cast<uint64_t>(craft_.next_id) << 20));
    ImpactPlan basin;
    basin.complex = basin.peak_ring = true;
    basin.crater_km = 2.0 * moon::kBasinRadiusKm;
    basin.depth_m = 1.35 * moon::kBasinDepthM;
    basin.rim_m = 700.0;
    basin.uplift_m = 900.0;
    basin.severity = 4;
    auto fine = std::make_shared<FineRelief>(*craft_.fine);
    make_crater(*grid_, params_.radius_km, elevation_, *fine, where, basin, 0.0, seed, relief());
    mark_ejecta(where, basin, 0.0, seed);
    Rng rng(seed);
    const Vec3 east = east_at(where), north = cross(where, east);
    for (int i = 0; i < 14; ++i) {
        const double turn = kTwoPi * rng.next_double(), far = (1500.0 + 5200.0 * rng.next_double()) / params_.radius_km;
        const Vec3 at = normalize(where * std::cos(far) + (east * std::cos(turn) + north * std::sin(turn)) * std::sin(far));
        Impactor chunk;
        chunk.diameter_km = 4.0 + 20.0 * std::pow(rng.next_double(), 2.5);
        chunk.speed_kms = 9.0;  // debris falling back from orbit
        chunk.angle_deg = 30.0 + 40.0 * rng.next_double();
        const ImpactPlan p = societas::plan_impact(chunk, params_.radius_km, physics().gravity_ms2, false);
        make_crater(*grid_, params_.radius_km, elevation_, *fine, at, p, turn, seed + 1 + static_cast<uint64_t>(i), relief());
        mark_ejecta(at, p, turn, seed + 1 + static_cast<uint64_t>(i));
    }
    craft_.fine = std::move(fine);
    VolcanoShape sheet;
    sheet.form = VolcanoForm::LavaField;
    sheet.at = where;
    sheet.radius_km = 0.75 * moon::kBasinRadiusKm;
    sheet.height_m = 300.0;
    sheet.seed = seed;
    mark_lava(sheet, 1.0);
    land_changed(0);
    ImpactScar scar;
    scar.id = craft_.next_id++;
    scar.at = where;
    scar.moon = true;
    scar.years = time_years_;
    scar.body.diameter_km = 2.0 * params_.radius_km * std::cbrt(m.impactor_mass);
    scar.body.speed_kms = m.speed_kms;
    scar.body.angle_deg = std::clamp(90.0 - m.angle_deg, 0.0, 90.0);
    scar.crater_km = basin.crater_km;
    scar.depth_m = basin.depth_m;
    scar.severity = 4;
    if (craft_.scars.size() >= Craft::kMaxScars) craft_.scars.erase(craft_.scars.begin());
    craft_.scars.push_back(scar);
    craft_.tell(StoryKind::Moon, time_years_, &where, "A moon was made",
                "A world " + number(scar.body.diameter_km) + " km across struck at " + place_text(where) +
                    ". The debris it threw out gathered into a moon; the day is now " + number(m.day_hours, 1) + " hours long and the planet leans " +
                    number(m.tilt_deg) + " degrees.");
}

// --- Volcanoes ------------------------------------------------------------------

std::string Simulation::volcanic_setting(const Vec3 &where, bool *fed) const {
    return societas::volcanic_setting(tectonics_, *tect_field_, params_.radius_km, where, fed);
}

std::string volcanic_setting(const TectonicState &plates, const TectonicField &f, double radius_km, const Vec3 &where, bool *fed) {
    if (fed) *fed = false;
    if (!f.ready() || !points_somewhere(where)) return "";
    const Vec3 at = normalize(where);
    for (const Hotspot &h : plates.hotspots)
        if (angle_between(h.at, at) * radius_km < 250.0) {
            if (fed) *fed = true;
            return "A plume of hot rock rises under it, so it goes on erupting while the plate carries older volcanoes away.";
        }
    const int cell = f.grid->cell_at(at), edge = f.near_cell[cell];
    if (edge < 0) return "No plate edge feeds it: once its own magma is spent it goes quiet, and weather wears it down.";
    const auto kind = static_cast<Boundary>(f.boundary[edge]);
    const double km = f.near_km[cell];
    if ((kind == Boundary::Margin || kind == Boundary::IslandArc) && km < 280.0) {
        if (fed) *fed = f.upper[edge] != 0;
        return f.upper[edge] ? "One plate dives under another here and its water melts the rock above: such volcanoes keep erupting."
                             : "It stands on the plate that dives, on the wrong side of the trench: nothing feeds it for long.";
    }
    if ((kind == Boundary::Rift || kind == Boundary::Ridge) && km < 220.0) {
        if (fed) *fed = true;
        return "The plates pull apart here and hot rock wells up to fill the gap: such volcanoes keep erupting.";
    }
    if (kind == Boundary::Transform && km < 200.0) return "The plates only slide past each other here. That shakes the ground but melts nothing, so it goes quiet.";
    if (kind == Boundary::Collision && km < 300.0) return "Two continents press together here. That raises mountains but melts little, so it goes quiet.";
    return "No plate edge feeds it: once its own magma is spent it goes quiet, and weather wears it down.";
}

void Simulation::mark_lava(const VolcanoShape &shape, double built) {
    ground_marked_ = true;
    if (craft_.lava.empty()) {
        craft_.lava.assign(elevation_.size(), 0);
        craft_.fresh.assign(elevation_.size(), 0);
    }
    const double cell_km = std::sqrt(4.0 * kPi / grid_->cell_count()) * params_.radius_km;
    for (int32_t c : brush_footprint(*grid_, params_.radius_km, shape.at, volcano_reach_km(shape) + 0.5 * cell_km).cells) {
        const double h = volcano_height_m(shape, params_.radius_km, grid_->center(c), built);
        const double near = angle_between(grid_->center(c), shape.at) * params_.radius_km;
        const double share = std::max(std::clamp(h / 130.0, 0.0, 1.0), near < 0.6 * cell_km ? 0.6 : 0.0);
        const auto v = static_cast<uint8_t>(std::lround(255.0 * share));
        uint8_t &lava = craft_.lava[static_cast<size_t>(c)], &fresh = craft_.fresh[static_cast<size_t>(c)];
        lava = std::max(lava, v);
        fresh = std::max(fresh, v);
        if (!craft_.ejecta.empty()) craft_.ejecta[static_cast<size_t>(c)] = faded(craft_.ejecta[static_cast<size_t>(c)], 1.0 - share);
    }
}

void Simulation::lay_lava(VolcanoSite &site) {
    const double to = std::min(1.0, site.built + site.due);
    if (to <= site.built) return;
    const bool was_sea = ground_m(site.shape.at) <= params_.ocean_level_m;
    auto fine = std::make_shared<FineRelief>(*craft_.fine);
    grow_volcano(*grid_, params_.radius_km, elevation_, *fine, site.shape, site.built, to, relief());
    if (fine->serial() != craft_.fine->serial()) craft_.fine = std::move(fine);
    mark_lava(site.shape, to);
    site.built = to;
    site.due = 0.0;
    land_changed(kGradual);
    // The summit is a hollow: an island shows first on its rim.
    if (was_sea) {
        const Vec3 e = east_at(site.shape.at);
        const Vec3 rim = normalize(site.shape.at + e * (0.09 * site.shape.radius_km / params_.radius_km));
        if (std::max(ground_m(site.shape.at), ground_m(rim)) > params_.ocean_level_m)
            craft_.tell(StoryKind::Volcano, time_years_, &site.shape.at, "An island rose from the sea",
                        "Lava built it up from the sea floor at " + place_text(site.shape.at) + ". " + volcanic_setting(site.shape.at));
    }
}

void Simulation::begin_age(const Vec3 &where) {
    VolcanicAge age;
    age.center = where;
    age.start_years = time_years_;
    age.years_left = acts::kVolcanicAgeYears;
    fate_.ages.push_back(age);
    ++fate_.volcanic_ages;
    // The province: one great sheet, and the long fissures that fed it, each building at its own time.
    const uint64_t seed = hash64(config_.seed ^ (static_cast<uint64_t>(craft_.next_id) << 20) ^ 0xA6Eull);
    Rng rng(seed);
    const Vec3 east = east_at(where), north = cross(where, east);
    for (int i = 0; i < 6; ++i) {
        if (craft_.volcanoes.size() >= Craft::kMaxVolcanoes) break;
        VolcanoSite s;
        s.id = craft_.next_id++;
        s.source = static_cast<int32_t>(VolcanoSource::Province);
        s.shape.form = VolcanoForm::LavaField;
        s.shape.seed = seed + static_cast<uint64_t>(i);
        s.start_years = time_years_;
        if (i == 0) {
            s.shape.at = where;
            s.shape.radius_km = 0.85 * acts::kProvinceRadiusKm;
            s.shape.height_m = acts::kProvinceHeightM;
            s.span_years = acts::kVolcanicAgeYears;
            s.due = 0.15;
        } else {
            const double turn = kTwoPi * (i + rng.next_double()) / 5.0, far = (120.0 + 300.0 * rng.next_double()) / params_.radius_km;
            s.shape.at = normalize(where * std::cos(far) + (east * std::cos(turn) + north * std::sin(turn)) * std::sin(far));
            s.shape.radius_km = 110.0 + 90.0 * rng.next_double();
            s.shape.height_m = 250.0 + 250.0 * rng.next_double();
            s.span_years = acts::kVolcanicAgeYears * (0.35 + 0.6 * rng.next_double());
            s.due = 0.05;
        }
        lay_lava(s);
        craft_.volcanoes.push_back(s);
    }
    craft_.tell(StoryKind::VolcanicAge, time_years_, &where, "A volcanic age began",
                "Lava poured out over the land round " + place_text(where) + " for three million years.");
    crust_follows();
}

double Simulation::volcanic_outgassing() const {
    double out = 0.0;
    for (const VolcanoSite &s : craft_.volcanoes) {
        // A province's gas is its age's. The plates' own volcanoes are part of the planet's steady breath.
        if (s.source != static_cast<int32_t>(VolcanoSource::Player) || s.built >= 1.0) continue;
        const double km3 = 0.9 * s.shape.radius_km * s.shape.radius_km * s.shape.height_m * 1e-3;
        out += std::min(4.0, km3 / 3.0e4 / std::max(0.05, s.span_years * 1e-6));
    }
    return std::min(out, 12.0);
}

// The plates' volcanoes grow mountains of their own; one whose plate edge or
// plume has gone falls quiet.
bool Simulation::sync_volcanoes() {
    if (craft_.rules < 1 || synced_plates_ == tectonic_serial_) return false;
    synced_plates_ = tectonic_serial_;
    std::vector<uint8_t> held(craft_.volcanoes.size(), 0);
    const size_t before = craft_.volcanoes.size();
    bool changed = false;
    for (const Volcano &v : tect_field_->volcanoes) {
        bool found = false;
        for (size_t i = 0; i < before && !found; ++i) {
            const VolcanoSite &s = craft_.volcanoes[i];
            if (s.source == static_cast<int32_t>(VolcanoSource::Player) || s.source == static_cast<int32_t>(VolcanoSource::Province) ||
                angle_between(s.shape.at, v.at) * params_.radius_km > 60.0)
                continue;
            held[i] = 1;
            found = true;
        }
        if (found || craft_.volcanoes.size() >= Craft::kMaxVolcanoes) continue;
        VolcanoSite s;
        s.id = craft_.next_id++;
        // Its shape and its hour come from the place, so the same plates always build the same mountains.
        const uint64_t seed = hash64(config_.seed ^ (static_cast<uint64_t>(v.cell) << 24) ^ 0x70B0ull);
        Rng rng(seed);
        s.shape.seed = seed;
        // Off the centre of its plate cell, so that arcs are not strings of beads.
        const double turn = kTwoPi * rng.next_double(), off = v.kind == VolcanoKind::Hotspot ? 0.0 : 35.0 * rng.next_double() / params_.radius_km;
        const Vec3 e = east_at(v.at), n = cross(v.at, e);
        s.shape.at = normalize(v.at + (e * std::cos(turn) + n * std::sin(turn)) * off);
        const double size = 0.7 + 0.7 * rng.next_double();
        s.start_years = time_years_ + 1.5e6 * rng.next_double();
        switch (v.kind) {
            case VolcanoKind::Arc:
                s.source = static_cast<int32_t>(VolcanoSource::Arc);
                s.shape.form = rng.next_double() < 0.15 ? VolcanoForm::Caldera : VolcanoForm::Cone;
                s.shape.radius_km = 30.0 * size;
                s.shape.height_m = 2100.0 * size;
                s.span_years = 1.2e6;
                break;
            case VolcanoKind::Rift:
                s.source = static_cast<int32_t>(VolcanoSource::Rift);
                s.shape.form = rng.next_double() < 0.5 ? VolcanoForm::LavaField : VolcanoForm::Shield;
                s.shape.radius_km = 40.0 * size;
                s.shape.height_m = 700.0 * size;
                s.span_years = 2.0e6;
                break;
            case VolcanoKind::Hotspot:
                s.source = static_cast<int32_t>(VolcanoSource::Hotspot);
                s.shape.form = VolcanoForm::Shield;
                s.shape.radius_km = 85.0;
                s.shape.height_m = 3200.0;
                s.span_years = 2.5e6;
                s.start_years = time_years_;
                break;
        }
        craft_.volcanoes.push_back(s);
        changed = true;
    }
    // Quiet or awake again, as the plates now say.
    for (size_t i = 0; i < before; ++i) {
        VolcanoSite &s = craft_.volcanoes[i];
        if (s.source == static_cast<int32_t>(VolcanoSource::Player) || s.source == static_cast<int32_t>(VolcanoSource::Province)) continue;
        if (held[i]) {
            if (s.quiet_years != -1.0) { s.quiet_years = -1.0; changed = true; }
        } else if (s.active()) {
            s.quiet_years = time_years_;
            changed = true;
        }
    }
    // One that never erupted leaves no trace.
    const size_t after_add = craft_.volcanoes.size();
    craft_.volcanoes.erase(std::remove_if(craft_.volcanoes.begin(), craft_.volcanoes.end(),
                                          [](const VolcanoSite &s) { return !s.active() && s.built <= 0.0; }),
                           craft_.volcanoes.end());
    if (craft_.volcanoes.size() != after_add) changed = true;
    return changed;
}

void Simulation::step_nature(double dt) {
    if (locked()) return;
    bool craft_changed = false;
    if (craft_.dust_wm2 < 0.0) {
        const double before_dust = craft_.dust_wm2;
        craft_.dust_wm2 *= std::exp(-dt / craft::kDustFadeYears);
        if (craft_.dust_wm2 > -0.01) craft_.dust_wm2 = 0.0;
        if (craft_.dust_wm2 != before_dust) craft_changed = true;
    }
    const size_t inf_before = craft_.influences.size();
    craft_.influences.erase(std::remove_if(craft_.influences.begin(), craft_.influences.end(),
                                           [&](const Influence &i) { return i.share(time_years_) < 0.02; }),
                            craft_.influences.end());
    if (craft_.influences.size() != inf_before) craft_changed = true;
    if (sync_volcanoes()) craft_changed = true;
    // Mountains grow by shares of their span. Laying lava reshapes the ground, so each waits
    // until a visible share is due, and only a few are laid in one tick: the rest keep. The
    // player's own go first and in the smallest shares, to be watched. The plates' own are
    // many, so one is laid a tick, and where their stages would pass in moments they grow in
    // three, not nine: as many mountains finish, for a third of the work.
    int laid = 0, laid_natural = 0;
    auto natural = [](const VolcanoSite &s) {
        return s.source != static_cast<int32_t>(VolcanoSource::Player) && s.source != static_cast<int32_t>(VolcanoSource::Province);
    };
    for (const bool turn : {false, true}) for (VolcanoSite &s : craft_.volcanoes) {
        if (!s.active() || natural(s) != turn) continue;
        if (s.built >= 1.0) {
            if (s.source == static_cast<int32_t>(VolcanoSource::Province)) {
                s.quiet_years = time_years_;
                craft_changed = true;
            } else if (s.source == static_cast<int32_t>(VolcanoSource::Player) &&
                     time_years_ > s.start_years + s.span_years + craft::kActiveYears) {
                bool fed = false;
                volcanic_setting(s.shape.at, &fed);
                if (!fed) {
                    s.quiet_years = time_years_;
                    craft_.tell(StoryKind::VolcanoQuiet, time_years_, &s.shape.at, "A volcano went quiet",
                                "Nothing fed the one at " + place_text(s.shape.at) + " any longer.");
                    craft_changed = true;
                }
            }
            continue;
        }
        if (time_years_ < s.start_years) continue;
        s.due = std::min(1.0 - s.built, s.due + dt / s.span_years);
        // A province is a thousand kilometres of ground: fewer, larger flows.
        const double step = turn ? (dt > craft::kHurriedTickYears ? 0.34 : 0.12)
                                 : (s.source == static_cast<int32_t>(VolcanoSource::Province) ? 0.1 : 0.05);
        if ((s.due >= step || s.built + s.due >= 1.0) && laid < 3 && (!turn || laid_natural < 1)) {
            lay_lava(s);
            ++laid;
            laid_natural += turn ? 1 : 0;
            craft_changed = true;
        }
    }
    // Weather: once in a while, the small shapes wear and the marks fade.
    if (craft_.rules < 1) {
        if (craft_changed) ++craft_serial_;
        return;
    }
    const double since = time_years_ - craft_.worn_years;
    if (since < craft::kWearYears) {
        if (since < 0.0) craft_.worn_years = time_years_;
        if (craft_changed) ++craft_serial_;
        return;
    }
    ground_marked_ = true;
    craft_.worn_years = time_years_;
    craft_changed = true;
    if (!craft_.fine->empty()) {
        auto fine = std::make_shared<FineRelief>(*craft_.fine);
        // Under the sea there is no rain and no ice to wear them.
        const double deep = params_.ocean_level_m - 200.0;
        wear_relief(*fine, 1.0 - std::pow(1.0 - craft::kWearShare, since / craft::kWearYears),
                    [&](const Vec3 &d) { return elevation_[grid_->cell_at(d)] < deep ? 0.15 : 1.0; });
        craft_.fine = std::move(fine);
        land_changed(kGradual);
    }
    auto fade = [&](std::vector<uint8_t> &v, double years) {
        const double keep = std::exp(-since / years);
        uint8_t most = 0;
        for (uint8_t &x : v) {
            x = faded(x, keep);
            most = std::max(most, x);
        }
        return most;
    };
    if (!craft_.ejecta.empty() && fade(craft_.ejecta, craft::kEjectaFadeYears) == 0) craft_.ejecta.clear();
    if (!craft_.lava.empty()) {
        fade(craft_.fresh, craft::kFreshFadeYears);
        if (fade(craft_.lava, craft::kLavaFadeYears) == 0) {
            craft_.lava.clear();
            craft_.fresh.clear();
        }
    }
    if (craft_changed) ++craft_serial_;
}

// The climate's regional terms, every tick: the influences fade. They come
// from the saved state alone, so a loaded world goes on exactly the same.
void Simulation::refresh_regional() {
    if (!craft_.regional()) {
        if (!climate_->regional().land_wm2.empty()) climate_->set_regional({});
        return;
    }
    if (ground_marked_) {
        ground_albedo_ = ground_albedo(craft_, *climate_);
        ground_marked_ = false;
    }
    climate_->set_regional(regional_climate(craft_, *climate_, params_.radius_km, time_years_, ground_albedo_,
                                            climate_->annual_insolation(orbit())));
}

}  // namespace societas
