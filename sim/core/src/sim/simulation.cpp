#include "societas/sim/simulation.h"
#include "society_internal.h"

#include "societas/sim/coast.h"
#include "societas/sim/settlements.h"
#include "societas/sim/start.h"
#include "societas/sim/glaciation.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>

#include "societas/terrain/brush.h"
#include "societas/util/binary_io.h"
#include "societas/util/half.h"

namespace societas {

namespace {

// Process-wide, so a fresh Simulation (a new planet or a load) never reuses
// the generation of the one before it.
int next_grid_generation() {
    static std::atomic<int> next{0};
    return ++next;
}

using Clock = std::chrono::steady_clock;
double ms_since(Clock::time_point t0) { return std::chrono::duration<double, std::milli>(Clock::now() - t0).count(); }

constexpr char kSaveMagic[8] = {'S', 'O', 'C', 'I', 'E', 'T', 'A', 'S'};
// An experimental world (sim/dawn.h) signs its saves differently, so a game that knows nothing of it refuses them.
constexpr char kDawnMagic[8] = {'S', 'O', 'C', 'I', 'D', 'A', 'W', 'N'};
bool known_magic(const char *magic) {
    return std::memcmp(magic, kSaveMagic, sizeof(kSaveMagic)) == 0 || std::memcmp(magic, kDawnMagic, sizeof(kDawnMagic)) == 0;
}
constexpr double kAtmosphereIntervalYears = 1.0;
constexpr double kSpinUpYears = 4.0;

void write_params(ByteWriter &w, const PlanetParams &p) {
    w.put(p.radius_km);
    w.put(p.zone_distance_au);
    w.put(p.orbit_ratio);
    w.put(p.eccentricity);
    w.put(p.axial_tilt_deg);
    w.put(p.day_length_hours);
    w.put<uint8_t>(p.tidally_locked ? 1 : 0);
    w.put(p.ocean_level_m);
}

bool read_params(ByteReader &r, PlanetParams &p) {
    uint8_t locked = 0;
    r.get(p.radius_km);
    r.get(p.zone_distance_au);
    r.get(p.orbit_ratio);
    r.get(p.eccentricity);
    r.get(p.axial_tilt_deg);
    r.get(p.day_length_hours);
    r.get(locked);
    r.get(p.ocean_level_m);
    p.tidally_locked = locked != 0;
    // Sprint 12 (review F11): a NaN passes every clamp, so none gets in.
    return r.ok() && std::isfinite(p.radius_km) && std::isfinite(p.zone_distance_au) && std::isfinite(p.orbit_ratio) &&
           std::isfinite(p.eccentricity) && std::isfinite(p.axial_tilt_deg) && std::isfinite(p.day_length_hours) &&
           std::isfinite(p.ocean_level_m);
}

bool finite_vec(const Vec3 &v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

void write_presets(ByteWriter &w, const PresetChoice &c) {
    for (int a = 0; a < kAxisCount; ++a) w.put_string(c.option(a).id);
}

bool read_presets(ByteReader &r, PresetChoice &c) {
    for (int a = 0; a < kAxisCount; ++a) {
        std::string id;
        if (!r.get_string(id, 64)) return false;
        c.index[a] = preset_index(a, id);
        if (c.index[a] < 0) return false;
    }
    return true;
}

void write_command(ByteWriter &w, const RecordedCommand &rc) {
    const Command &c = rc.command;
    w.put(rc.tick);
    w.put(static_cast<int32_t>(c.type));
    write_params(w, c.params);
    w.put(c.param_mask);
    w.put(static_cast<int32_t>(c.brush.kind));
    w.put(c.brush.center.x);
    w.put(c.brush.center.y);
    w.put(c.brush.center.z);
    w.put(c.brush.radius_km);
    w.put(c.brush.strength);
    w.put(c.speed_index);
    w.put<uint8_t>(c.paused ? 1 : 0);
    w.put<uint8_t>(c.flag ? 1 : 0);
    w.put(c.act);
    w.put(c.brush.from.x);  // the drag brush's start
    w.put(c.brush.from.y);
    w.put(c.brush.from.z);
    w.put_string(c.text);   // the species' name (version 6)
    if (static_cast<int32_t>(c.type) >= kFirstShapingCommand) {  // version 53
        w.put(c.level);
        w.put(c.hardness);
        w.put(c.heading);
        w.put<uint32_t>(static_cast<uint32_t>(c.path.size()));
        for (const Vec3 &p : c.path) {
            w.put(p.x);
            w.put(p.y);
            w.put(p.z);
        }
    }
}

bool read_command(ByteReader &r, RecordedCommand &rc) {
    Command &c = rc.command;
    int32_t type = 0, kind = 0;
    uint8_t paused = 0, flag = 0;
    r.get(rc.tick);
    r.get(type);
    read_params(r, c.params);
    r.get(c.param_mask);
    r.get(kind);
    r.get(c.brush.center.x);
    r.get(c.brush.center.y);
    r.get(c.brush.center.z);
    r.get(c.brush.radius_km);
    r.get(c.brush.strength);
    r.get(c.speed_index);
    r.get(paused);
    r.get(flag);
    r.get(c.act);
    r.get(c.brush.from.x);
    r.get(c.brush.from.y);
    r.get(c.brush.from.z);
    r.get_string(c.text, 256);
    if (!r.ok() || type < 0 || type > kLastCommandType || kind < 0 || kind > kLastBrushKind) return false;
    // Sprint 12 (review F11): each type's own fields, checked by what they
    // mean (`act` is an act for Act, an attention for SetAttention).
    const CommandType t = static_cast<CommandType>(type);
    if (t == CommandType::HerdPassage && (c.act < -1 || c.act > 1)) return false;
    if (t == CommandType::Glaciation && (c.act < 0 || c.act > 1)) return false;
    if (t == CommandType::Refuge && (c.act < -1 || c.act >= living::kWildKinds)) return false;
    if ((t == CommandType::Rain || t == CommandType::ClearSkies) && !valid_turn(c.act)) return false;
    if ((t == CommandType::LightFlame || t == CommandType::PassFlame) && c.act < 0) return false;
    if (t == CommandType::ThirdPath && (c.act < 0 || c.act >= Flame::horizon ||
        (!c.text.empty() && std::abs(length(c.brush.center) - 1.0) > 1e-5))) return false;
    if (t == CommandType::Climate && (!valid_turn(c.act) || c.speed_index < 2 ||
        c.speed_index > kLastWeatherTool || !(length(c.brush.center) >= 1e-9))) return false;
    if (t == CommandType::Inspire && (c.act < -1 || (c.act < 0 && c.speed_index != Society::trade_lens_instrument &&
        c.speed_index != Society::CensusRoll && c.speed_index != Society::RiverWatcher && c.speed_index != Society::LongerForecast &&
        c.speed_index != Society::SettlementAtlas) ||
        c.speed_index < 0 || c.speed_index >= Society::options)) return false;
    if (t == CommandType::PeaceCouncil && c.act < 0) return false;
    if (t == CommandType::AcceptChallenge && c.act < 0) return false;
    if (t == CommandType::ObserveChallenge && c.act < -1) return false;
    if (t == CommandType::Promise && !Promises::valid(c.act)) return false;
    if (t == CommandType::Act && (c.act < 0 || c.act > kLastActKind)) return false;
    if (t == CommandType::SetAttention && !valid_attention(c.act)) return false;
    if (t == CommandType::Plates && (c.act < 0 || c.act > kLastPlateEdit)) return false;
    if (t == CommandType::Follow && (c.act < 0 || c.act > ledger::kLastFollowKind)) return false;
    if (t == CommandType::NewsOverride &&
        (c.act < -1 || c.act >= news::kKinds || c.speed_index < 0 || c.speed_index > news::kLastOverride))
        return false;
    if (t == CommandType::SetSpeed && c.speed_index < 0) return false;
    if (!finite_vec(c.brush.center) || !finite_vec(c.brush.from) || !std::isfinite(c.brush.radius_km) ||
        !std::isfinite(c.brush.strength))
        return false;
    if (type >= kFirstShapingCommand) {
        uint32_t points = 0;
        if (!r.get(c.level) || !r.get(c.hardness) || !r.get(c.heading) || !r.get(points) || points > shaping::kMaxPathPoints ||
            !std::isfinite(c.level) || !std::isfinite(c.hardness) || !std::isfinite(c.heading))
            return false;
        c.path.resize(points);
        for (Vec3 &p : c.path)
            if (!r.get(p.x) || !r.get(p.y) || !r.get(p.z) || !finite_vec(p)) return false;
    }
    c.type = t;
    c.brush.kind = static_cast<BrushKind>(kind);
    c.paused = paused != 0;
    c.flag = flag != 0;
    return true;
}

}  // namespace

Simulation::Simulation() { bump_society_serial(); }
Simulation::~Simulation() = default;

void Simulation::rebuild_grid(int level) {
    const auto next = HexGrid::get(level);
    // Where life began keeps its place on the sphere, not its cell number.
    if (grid_ && life_.first_life_cell >= 0 && life_.first_life_cell < grid_->cell_count())
        life_.first_life_cell = next->cell_at(grid_->center(life_.first_life_cell));
    grid_ = next;
    grid_generation_ = next_grid_generation();
    land_changed(0);
}

// The land's derived inputs are due at the next settle; the winds' shape and
// the sea follow within `calm_ticks` (kGradual: at their own pace).
void Simulation::land_changed(uint64_t calm_ticks) {
    terrain_dirty_ = true;
    if (calm_ticks != kGradual) circulation_due_ = tick_ + calm_ticks;
}

void Simulation::clear_undo() {
    undo_.clear();
    redo_.clear();
    stroke_open_ = false;
    stroke_limited_ = false;
    group_cells_.clear();
    group_before_.clear();
    group_touched_.assign(elevation_.size(), 0);
    group_fine_ = craft_.fine;
    group_guides_ = craft_.guides;
    group_label_.clear();
}

void Simulation::push_undo(UndoStep step) {
    if (in_ages()) {
        ++ages_.edits;
        ages_.settling = ages::kEditSteps;
    }
    undo_.push_back(std::move(step));
    if (undo_.size() > kUndoDepth) undo_.pop_front();
    // Whole worlds are large: past the limit the oldest goes, and with it the steps before it.
    size_t worlds = 0;
    for (const UndoStep &s : undo_) worlds += s.world_before ? 1 : 0;
    while (worlds > kWorldSteps) {
        worlds -= undo_.front().world_before ? 1 : 0;
        undo_.pop_front();
    }
    redo_.clear();  // a new action ends the redo chain
}

void Simulation::brush(const BrushStroke &stroke) {
    const BrushResult r = apply_brush(*grid_, params_.radius_km, elevation_, stroke, relief());
    if (r.changed() > 0) land_changed(kGradual);
    const bool lone = !stroke_open_;
    if (lone) stroke_limited_ = false;
    stroke_limited_ = stroke_limited_ || r.limited;
    ReliefEdit edit;
    edit.cells = r.cells;
    edit.before = r.before;
    remember(edit);
    if (lone) {
        stroke_open_ = true;
        close_stroke();
    }
}

void Simulation::close_stroke() {
    if (!stroke_open_) return;
    stroke_open_ = false;
    if (group_cells_.empty() && group_fine_ == craft_.fine && group_guides_ == craft_.guides) return;
    land_changed(0);
    ++hardship_edit_;
    UndoStep step;
    step.terrain = true;
    step.cells = std::move(group_cells_);
    step.before = std::move(group_before_);
    step.after.resize(step.cells.size());
    for (size_t i = 0; i < step.cells.size(); ++i) {
        step.after[i] = elevation_[step.cells[i]];
        group_touched_[step.cells[i]] = 0;
    }
    group_cells_.clear();
    group_before_.clear();
    step.fine_before = group_fine_;
    step.fine_after = craft_.fine;
    group_fine_ = craft_.fine;
    if (group_guides_ != craft_.guides) {
        step.guides_before = std::make_shared<const std::vector<Diversion>>(group_guides_);
        step.guides_after = std::make_shared<const std::vector<Diversion>>(craft_.guides);
        group_guides_ = craft_.guides;
    }
    step.label = group_label_.empty() ? "the last stroke" : group_label_;
    group_label_.clear();
    push_undo(std::move(step));
    crust_follows();
}

void Simulation::restore(const UndoStep &step, bool forward) {
    if (step.lists) {
        craft_.endowments = forward ? step.endow_after : step.endow_before;
        craft_.influences = forward ? step.influence_after : step.influence_before;
        craft_.pale = forward ? step.pale_after : step.pale_before;
        ground_marked_ = true;
        return;
    }
    if (step.plates) {
        tectonics_ = forward ? step.plates_after : step.plates_before;
        rebuild_tectonics();
    }
    if (step.terrain) {
        const std::vector<float> &values = forward ? step.after : step.before;
        for (size_t i = 0; i < step.cells.size(); ++i) elevation_[step.cells[i]] = values[i];
        if (step.fine_before && step.fine_after && step.fine_before != step.fine_after) {
            auto fine = std::make_shared<FineRelief>(*craft_.fine);
            fine->replace_changed(forward ? *step.fine_before : *step.fine_after, forward ? *step.fine_after : *step.fine_before);
            craft_.fine = std::move(fine);
        }
        group_fine_ = craft_.fine;
        if (step.guides_before) craft_.guides = *(forward ? step.guides_after : step.guides_before);
        group_guides_ = craft_.guides;
        land_changed(0);
        if (!step.plates) crust_follows();
    } else if (!step.plates) {
        // Settings come back through the current limits, so undo never
        // steps outside the band either.
        const PlanetParams old = params_;
        params_ = within_limits(forward ? step.params_after : step.params_before,
                                param_difference(step.params_before, step.params_after));
        if (params_ != old) on_params_changed(old);
    }
}

int Simulation::pick_climate_level(int level) const {
    if (config_.climate_level >= 0) return std::min(config_.climate_level, level);
    return std::max(0, level - kClimateLevelOffset);
}

ClimateDrivers Simulation::drivers(const Orbit &orbit, double dt) const {
    ClimateDrivers d;
    d.orbit = &orbit;
    d.greenhouse = compute_greenhouse(atmosphere_);
    // Water vapour on a hot planet and an impact's warm pulse (sim/fate.h),
    // reading the climate's annual mean with the same lag as the atmosphere.
    // The dust of an impact rains out in years: over a long tick it counts by
    // the share of the tick it lasted, or one dark decade would freeze an age.
    const double fades = dt / craft::kDustFadeYears;
    const double dust = craft_.dust_wm2 * (fades > 1e-6 ? -std::expm1(-fades) / fades : 1.0);
    const double extra = fate::runaway_forcing_wm2(climate_->global_annual_mean_temperature()) + fate_.impact_heat_wm2 + dust;
    d.greenhouse.forcing_wm2 += extra;
    d.rotation_hours = orbit.sidereal_day_years() * constants::kHoursPerYear;
    return d;
}

void Simulation::rebuild_climate(bool spin_up) {
    climate_ = std::make_unique<Climate>(grid_, pick_climate_level(grid_->level()));
    climate_->set_circulation(config_.circulation);
    const Orbit o = orbit();
    refresh_terrain_derived();
    if (spin_up) climate_->spin_up(time_years_, std::max(kSpinUpYears, 2.0 * o.year_years()), drivers(o));
}

void Simulation::refresh_terrain_derived(bool circulate) {
    static std::atomic<uint64_t> serial{0};
    terrain_serial_ = ++serial;
    climate_->update_terrain(elevation_, params_, orbit(), circulate);
    if (circulate) circulation_due_ = kGradual;
    shores_ = find_shores(climate_->mapping(), elevation_, params_.ocean_level_m, params_.radius_km);
    terrain_dirty_ = false;
}

void Simulation::update_life(double dt_years) {
    life_odds_ = assess_life(*climate_, shores_, params_.radius_km, history_, time_years_,
                             moon_tide(fate_.moon_mass, fate_.moon_distance));
    if (life_.present()) return;
    life_.progress = std::min(1.0, life_.progress + life_odds_.progress_per_myr * dt_years * 1e-6);
    if (life_.progress >= 1.0) {
        life_.first_life_years = time_years_;
        life_.first_life_cell = first_life_cell(*climate_, shores_, elevation_, params_.ocean_level_m, life_odds_);
        // A pace above zero needs a sea, so there is always a cell; the
        // fallback keeps a saved moment loadable whatever happens.
        if (life_.first_life_cell < 0) life_.first_life_cell = 0;
    }
}

bool Simulation::create(const WorldConfig &config, std::string &error) {
    if (config.use_presets && !config.presets.valid()) {
        error = "unknown preset";
        return false;
    }
    aerosols_.clear();  // a new planet starts with clear air
    aerosol_dt_ = 0.0;
    PlanetParams params = config.use_presets ? params_for(config.presets) : config.params.clamped();
    const int level = config.grid_level >= 0 ? std::min(config.grid_level, HexGrid::kMaxLevel)
                                             : grid_level_for_radius(params.radius_km);
    const auto grid = HexGrid::get(level);

    // Where the sea will stand, from the land before its rivers cut it (they cut down to the sea, never below).
    auto sea_over = [&](const std::vector<float> &plain, const HexGrid &g) {
        if (!config.use_presets) return params.ocean_level_m;
        return ocean_level_for_share(g, plain, ocean_fraction_for(config.presets));
    };
    const auto rough = HexGrid::get(std::min(level, 6));
    std::vector<float> elevation;
    switch (config.start_mode) {
        case StartMode::Blank:
            generate_blank(*grid, elevation);
            break;
        case StartMode::Seeded: {
            const TerrainGenerator gen(config.seed);
            std::vector<float> plain(static_cast<size_t>(rough->cell_count()));
            for (int c = 0; c < rough->cell_count(); ++c) plain[c] = static_cast<float>(gen.elevation_at(rough->center(c)));
            generate_seeded(*grid, config.seed, elevation, sea_over(plain, *rough));
            break;
        }
        case StartMode::Template: {
            Heightmap map;
            if (!decode_heightmap_png(config.template_png.data(), config.template_png.size(), map, error)) return false;
            std::vector<float> plain(static_cast<size_t>(rough->cell_count()));
            for (int c = 0; c < rough->cell_count(); ++c)
                plain[c] = static_cast<float>(map.sample_m(rough->latitude(c), rough->longitude(c)));
            sample_template(*grid, map, elevation, config.seed, sea_over(plain, *rough));
            break;
        }
        default:
            error = "unknown start mode";
            return false;
    }

    // Gravity caps relief on generated and template terrain too.
    const ReliefLimits relief_now = relief_limits(params.radius_km);
    for (float &h : elevation) h = static_cast<float>(relief_now.clamp(h));

    // The oceans preset: flood the terrain to the intended share of sea.
    if (config.use_presets) {
        params.ocean_level_m = std::clamp(ocean_level_for_share(*grid, elevation, ocean_fraction_for(config.presets)),
                                          -constants::kMaxOceanLevelM, constants::kMaxOceanLevelM);
    }

    config_ = config;
    config_.template_png.clear();  // the elevation field is the state from here on
    config_.params = params;
    params_ = params;
    presets_ = config.use_presets ? config.presets : PresetChoice::earth_like();
    band_center_ = params;
    developer_mode_ = config.developer_mode;
    grid_ = grid;
    grid_generation_ = next_grid_generation();
    elevation_ = std::move(elevation);
    atmosphere_ = starting_atmosphere(params_.radius_km);
    tick_ = 0;
    circulation_due_ = kGradual;
    time_years_ = 0.0;
    era_years_ = 0.0;
    speed_index_ = kDefaultSpeedIndex;
    earth_units_ = false;
    playtest_ = Playtest{};
    last_stop_ = ClockStop{};
    paused_ = false;
    atmosphere_last_ = 0.0;
    log_.clear();
    craft_ = Craft{};
    ++craft_serial_;
    if (config.circulation == Climate::kLatitudeBands) craft_.rules = 0;
    craft_.fine = std::make_shared<FineRelief>();
    synced_plates_ = 0;
    ground_marked_ = true;
    rebuild_climate(true);
    // The plates, fitted to the starting land (tectonics/tectonics.h).
    tectonics_ = seed_plates(*grid_, elevation_, params_.ocean_level_m, config_.seed, params_.radius_km);
    history_.clear();
    record_history();
    clear_undo();
    life_ = LifeState{};
    fate_ = FateState{};
    if (config.start_moon) {
        fate_.moon_mass = moon::kEarthMoonMass;
        fate_.moon_distance = moon::kEarthMoonDistance;
        fate_.moon_years = 0.0;
    }
    fate_.ice_reference_m = ice_locked_m();
    era_ = Era::Worldbuilding;
    eon_ = EonHistory{};
    herd_range_ = -1;
    refuge_ = {};
    glacial_kind_ = glacial_from_ = glacial_to_ = glacial_shelf_ = -1;
    species_ = Species{};
    society_ = Society{};
    normal_temp_.clear();
    normal_rain_.clear();
    society_world_ = SocietyWorld{};
    rebuild_tectonics();
    bump_eon_serial();
    bump_society_serial();
    update_life(0.0);
    read_fate();
    return true;
}

bool Simulation::annual_climate() const {
    if (in_ages()) return climate_->last_step_annual();
    // Part 2's ticks are in planet years already.
    return tick_dt_years() >= kAnnualClimateYearShare * (locked() ? 1.0 : orbit().year_years());
}

void Simulation::record_history() {
    // Part 2's planet is frozen: the graph ends at the commit.
    if (locked()) return;
    HistorySample s;
    s.time_years = time_years_;
    const int co2 = gas_index("carbon_dioxide");
    s.co2_bar = co2 >= 0 ? atmosphere_.partial_bar[co2] : 0.0;
    s.total_bar = atmosphere_.total_bar();
    s.mean_temperature_c = climate_->global_annual_mean_temperature();
    history_.push(s);
}

void Simulation::on_params_changed(const PlanetParams &old) {
    if (params_.radius_km != old.radius_km) {
        // A different size is a different planet body: its starting
        // atmosphere follows the new radius (3.7), and the grid level may change.
        atmosphere_ = starting_atmosphere(params_.radius_km);
        const int level = config_.grid_level >= 0 ? grid_->level() : grid_level_for_radius(params_.radius_km);
        const bool new_grid = level != grid_->level();
        if (new_grid) {
            const auto next = HexGrid::get(level);
            std::vector<float> resampled(next->cell_count());
            for (int c = 0; c < next->cell_count(); ++c) resampled[c] = elevation_[grid_->cell_at(next->center(c))];
            elevation_ = std::move(resampled);
        }
        // A new size has new gravity, and so new relief limits.
        const ReliefLimits limits_now = relief();
        for (float &h : elevation_) h = static_cast<float>(limits_now.clamp(h));
        if (new_grid) {
            rebuild_grid(level);
            rebuild_climate(true);
            resample_plates(tectonics_, plate_level_for(level));
        }
        rebuild_tectonics();  // the same plates on a planet of another size
        // Undo steps refer to the old body and grid: a re-formed planet starts afresh.
        clear_undo();
    }
    // Ocean level moves coasts; spin, tilt and orbit move the winds that set
    // maritime reach and currents. A slider sends many settings a second: the
    // sea is solved once it rests.
    land_changed(kSliderRest);
}

// Sprint 12 (review F11): the command as it takes effect, or false when it
// does nothing (the log keeps only these, so a save always reloads and a
// replay does what the game did).
bool Simulation::canonical(Command &c) const {
    if (!finite_vec(c.brush.center) || !finite_vec(c.brush.from) || !std::isfinite(c.brush.radius_km) ||
        !std::isfinite(c.brush.strength))
        return false;
    if (static_cast<int32_t>(c.type) < 0 || static_cast<int32_t>(c.type) > kLastCommandType) return false;
    // Part 2: the planet is locked (sim/eon.h). Its settings, its terrain and
    // the acts stay as the player committed them, whatever the interface sends.
    if (locked()) {
        switch (c.type) {
            case CommandType::SetParams:
            case CommandType::Brush:
            case CommandType::BeginStroke:
            case CommandType::EndStroke:
            case CommandType::Undo:
            case CommandType::Redo:
            case CommandType::Act:
            case CommandType::Commit:
            case CommandType::Plates:
                return false;
            case CommandType::Playtest:
            case CommandType::RunUntil:
                break;
            default:
                if (static_cast<int32_t>(c.type) >= kFirstShapingCommand) return false;
                break;
        }
    }
    // The ages: the clock moves by whole chapters, and the chapter says which tools it allows.
    if (in_ages()) {
        std::string why;
        if (!age_allows(c, why)) return false;
        switch (c.type) {
            case CommandType::SetSpeed:
            case CommandType::SetPaused:
            case CommandType::SetDeveloperMode:
                return false;
            default:
                break;
        }
    }
    // A generation passing: the clock is the jump's until it ends or is stopped.
    if (society_.play.jump.running()) {
        switch (c.type) {
            case CommandType::SetSpeed:
            case CommandType::SetPaused:
            case CommandType::RunToEvent:
            case CommandType::RunUntil:
            case CommandType::NextSeason:
            case CommandType::FlameYear:
            case CommandType::ChooseMode:
                return false;
            default:
                break;
        }
    }
    if (static_cast<int32_t>(c.type) >= kFirstShapingCommand && static_cast<int32_t>(c.type) <= kLastShapingCommand && !canonical_shaping(c))
        return false;
    switch (c.type) {
        case CommandType::BeginAges:
            if (era_ != Era::Worldbuilding) return false;
            break;
        case CommandType::AdvanceAge:
            // Asked twice, it still moves one chapter: the second names one that has passed.
            if (!in_ages() || c.act != ages_.stage) return false;
            break;
        case CommandType::RestoreAge:
            if (!in_ages() || ages_.checkpoint.empty()) return false;
            break;
        case CommandType::SetSpeed:
            c.speed_index = std::clamp(c.speed_index, 0, max_speed_index());
            break;
        case CommandType::ChooseMode:
            // Once, when societies emerge: never back and forth.
            if (!locked() || society_.rules().chosen) return false;
            if (c.act != static_cast<int32_t>(PlayMode::Sandbox) && c.act != static_cast<int32_t>(PlayMode::Chronicles))
                return false;
            break;
        case CommandType::EditResource:
            if (!locked() || !society_world_.ready() || c.act < 0 || c.act > kLastResourceKind ||
                !(length(c.brush.center) >= 1e-9) || c.brush.radius_km < 0.0 || c.brush.radius_km > resources::kMaxRings ||
                c.text.size() > 48)  // "group" or "group;price;edits made"
                return false;
            c.brush.center = normalize(c.brush.center);
            c.brush.radius_km = std::floor(c.brush.radius_km);
            break;
        case CommandType::GenerationJump:
            if (!locked() || (c.act != 0 && c.act != 1)) return false;
            if (c.act == 0 ? !society_.play.jump.running() : (!can_jump(society_) || society_.flame.active())) return false;
            if (c.act == 1) {
                if (!std::isfinite(c.brush.strength) || c.brush.strength < 0.0) return false;
                if (c.brush.strength > 0.0) {
                    c.brush.strength = society_.rules().earned_jump
                                           ? modes::kJumpYears
                                           : std::clamp(std::round(c.brush.strength), modes::kMinJumpYears, modes::kMaxJumpYears);
                }
            }
            break;
        case CommandType::SetAttention:
            if (!valid_attention(c.act)) c.act = std::clamp<int32_t>(c.act, 0, kLastAttention);
            break;
        case CommandType::SetEarthUnits:
            if (!locked() || c.flag == earth_units_) return false;  // Part 2 only; a no-op is not logged
            break;
        case CommandType::Playtest:
            // Part 2 only, and only a change (a no-op is not logged).
            if (!locked() || c.act < 0 || c.act > kLastPlaytestAid) return false;
            if (c.act == static_cast<int32_t>(PlaytestAid::Uncapped) && c.flag == playtest_.uncapped) return false;
            if (c.act == static_cast<int32_t>(PlaytestAid::NoStops) && c.flag == society_.news_never_stops) return false;
            if (c.act == static_cast<int32_t>(PlaytestAid::Observe) && c.flag == society_.observing) return false;
            if (c.act == static_cast<int32_t>(PlaytestAid::Experiment) && c.flag == society_.experimenting) return false;
            if (c.act == static_cast<int32_t>(PlaytestAid::RunToYear) &&
                (c.flag ? !(c.brush.strength > era_years_) || society_.play.jump.running() : playtest_.run_to_years < 0.0))
                return false;
            if (c.act == static_cast<int32_t>(PlaytestAid::Beast) &&
                (!c.flag || c.speed_index < 0 || c.speed_index >= legends::kKinds || !(length(c.brush.center) >= 1e-9)))
                return false;
            break;
        case CommandType::Follow:
            // Part 2 only, and only a change (a no-op is not logged).
            if (!locked() || c.act < 0 || c.act > ledger::kLastFollowKind ||
                ledger::follows(society_, static_cast<ledger::FollowKind>(c.act), c.speed_index) == c.flag)
                return false;
            break;
        case CommandType::NewsOverride:
            if (c.act < -1 || c.act >= news::kKinds || c.speed_index < 0 || c.speed_index > news::kLastOverride)
                return false;
            if (c.act >= 0 && society_.news.override_of(c.act) == static_cast<news::Override>(c.speed_index))
                return false;
            if (c.act == -1 && society_.news.always_mask == 0 && society_.news.never_mask == 0)
                return false;
            break;
        case CommandType::HerdPassage:
            if (!locked() || !paused_ || era_years_ != 0.0 || !species_.name.empty() || refuge_.kinds ||
                herd_range_ < 0 || c.act < -1 || c.act > 1) return false;
            break;
        case CommandType::Glaciation:
            if (!locked() || !paused_ || era_years_ != 0.0 || !species_.name.empty() || refuge_.kinds ||
                glacial_kind_ < 0 || c.act < 0 || c.act > 1) return false;
            break;
        case CommandType::Refuge:
            if (!locked() || !paused_ || era_years_ != 0.0 || !species_.name.empty() || !refuge_.kinds ||
                c.act < -1 || c.act >= living::kWildKinds ||
                (c.act >= 0 && !(refuge_.kinds & living::bit(c.act)))) return false;
            break;
        case CommandType::ChooseStart:
            // Before the commit only; the direction must point somewhere.
            if (locked() || !(length(c.brush.center) >= 1e-9) || !std::isfinite(length(c.brush.center))) return false;
            c.brush.center = normalize(c.brush.center);
            break;
        case CommandType::Act:
            if (c.act < 0 || c.act > kLastActKind) return false;
            break;
        case CommandType::Plates:
            if (c.act < 0 || c.act > kLastPlateEdit || !(length(c.brush.center) >= 1e-9) || !(length(c.brush.from) >= 1e-9))
                return false;
            c.brush.center = normalize(c.brush.center);
            c.brush.from = normalize(c.brush.from);
            break;
        case CommandType::Climate:
            if (c.speed_index < 2 || c.speed_index > kLastWeatherTool) return false;
            [[fallthrough]];
        case CommandType::Rain:
        case CommandType::ClearSkies:
            if (!locked() || !valid_turn(c.act) || !(length(c.brush.center) >= 1e-9)) return false;
            break;
        case CommandType::LightFlame:
        case CommandType::PassFlame:
            if (!locked() || !society_.can_light(c.act, c.type == CommandType::PassFlame)) return false;
            break;
        case CommandType::ThirdPath: {
            const auto &f = society_.flame;
            if (!locked() || !f.active() || f.trial.forecast >= 0 || c.act < 0 || c.act >= Flame::horizon ||
                f.elapsed > Flame::duration - Flame::horizon || f.branches.size() < 2 || c.text.size() > 256 ||
                (!c.text.empty() && std::abs(length(c.brush.center) - 1.0) > 1e-5)) return false;
            break;
        }
        case CommandType::FlameYear:
            if (!locked() || !society_.flame.active() || max_speed_index() < society::kLastSpeedIndex) return false;
            break;
        case CommandType::Inspire:
            if (!locked() || !society_.can_inspire(c.act, c.speed_index)) return false;
            break;
        case CommandType::PeaceCouncil:
            if (!locked() || society_.peace_council_target(c.act) < 0) return false;
            break;
        case CommandType::AcceptChallenge:
            if (!locked() || !society_.challenges.available(society_, c.act)) return false;
            break;
        case CommandType::ObserveChallenge:
            if (!locked() || society_.challenges.active.id < 0 || !society_.challenges.active.witness() ||
                c.act < -1 || c.act >= grid().cell_count() || c.act == society_.challenges.observed_cell) return false;
            break;
        case CommandType::Promise:
            if (!locked() || society_.groups.empty() || !society_.promises.available(c.act)) return false;
            break;
        case CommandType::NextSeason:
            if (!locked() || max_speed_index() < society::kLastSpeedIndex) return false;  // never past a mode's speed cap
            break;
        case CommandType::RunUntil: {
            // Only to something there is to wait for, or back to ordinary time.
            if (!locked()) return false;
            const auto &ws = society_.play.watches;
            const bool open = std::any_of(ws.begin(), ws.end(), [](const Watch &w) { return w.state == 0; });
            if (c.act == static_cast<int32_t>(RunUntil::Result) ? !open
                : c.act == static_cast<int32_t>(RunUntil::Decision) ? !society_.flame.active()
                : c.act == static_cast<int32_t>(RunUntil::Season) ? false
                : c.act != 0 || society_.run_until == RunUntil::None)
                return false;
            break;
        }
        case CommandType::EaseGround:
            if (!locked() || !(length(c.brush.center) >= 1e-9)) return false;
            c.brush.center = normalize(c.brush.center);
            break;
        case CommandType::Power:
            if (!locked() || c.act < powers::kSpringTool || c.act > powers::kLastTool || !(length(c.brush.center) >= 1e-9)) return false;
            c.brush.center = normalize(c.brush.center);
            if (c.act != powers::kPassTool && c.act != powers::kSpreadTool) c.flag = true;  // a pass opens or closes; a spread is a plant or a herd
            break;
        case CommandType::Brush:
        case CommandType::ShapeLand:
            if (static_cast<int32_t>(c.brush.kind) < 0 || static_cast<int32_t>(c.brush.kind) > kLastBrushKind) return false;
            break;
        case CommandType::Undo:
            // After a load (or with nothing done) there is nothing to undo.
            if (undo_.empty() && !(stroke_open_ && (!group_cells_.empty() || group_fine_ != craft_.fine))) return false;
            break;
        case CommandType::Redo:
            if (redo_.empty() || (stroke_open_ && (!group_cells_.empty() || group_fine_ != craft_.fine))) return false;
            break;
        default:
            break;
    }
    if (c.text.size() > 256) c.text.resize(256);
    return true;
}

void Simulation::apply(const Command &raw) {
    Command command = raw;
    if (in_ages()) {
        std::string why;
        if (!age_allows(command, why)) shaping_refusal_ = why;
    }
    if (!canonical(command)) return;
    if (in_ages() && ages_.checkpoint.empty()) {
        // The chapter as it began, kept before its first change.
        AgeTool tool;
        if (ages::tool_of(command, tool)) ages_.checkpoint = save();
    }
    const RunUntil prev_run_until = society_.run_until;
    const double prior_mana = society_.mana;
    const int prior_acumen = society_.acumen;
    const int32_t prior_record = society_.next_record;
    Watch goal = locked() ? act_goal(command) : Watch{};
    log_.push_back({tick_, command});
    ++craft_serial_;
    if (static_cast<int32_t>(command.type) >= kFirstShapingCommand && static_cast<int32_t>(command.type) <= kLastShapingCommand)
        shape(command);
    switch (command.type) {
        case CommandType::Commit:
            commit_world();
            break;
        case CommandType::BeginAges:
            if (begin_ages()) show_chapter(0);
            break;
        case CommandType::AdvanceAge:
            advance_age(command.flag);
            break;
        case CommandType::RestoreAge:
            restore_chapter();
            break;
        case CommandType::ChooseStart:
            break;  // the log holds the choice (has_chosen_start)
        case CommandType::Refuge:
            if (command.act >= 0) {
                living::Range range;
                range.kind = command.act;
                range.cell = refuge_.cell;
                range.radius_km = living::kRangeMinKm;
                society_.living.ranges.push_back(range);
                living::sync_living(society_, society_world_, era_years_);
                society_view_ = SocietyView{};
                for (Milestone &m : eon_.milestones)
                    if (m.kind == MilestoneKind::LifeAshore)
                        m.cause += std::string(" Much later, a refuge at ") + place_text(grid().center(range.cell)) +
                                   " sheltered " + living::kind(range.kind).wild + ".";
                bump_eon_serial();
            }
            refuge_ = {};
            break;
        case CommandType::HerdPassage:
            if (command.act != 0) {
                auto &st = society_.living;
                auto &herd = st.ranges[herd_range_];
                herd.radius_km *= command.act > 0 ? 1.5f : 0.5f;
                st.wild_ranges = static_cast<size_t>(-1);
                living::sync_living(society_, society_world_, era_years_);
                society_view_ = SocietyView{};
                for (Milestone &m : eon_.milestones)
                    if (m.kind == MilestoneKind::ToolUsers)
                        m.cause += std::string(" The ") + living::kind(herd.kind).name +
                                   (command.act > 0 ? " spread farther from " : " retreated toward ") +
                                   place_text(grid().center(herd.cell)) + ".";
                bump_eon_serial();
            }
            herd_range_ = -1;
            break;
        case CommandType::Glaciation:
            if (command.act == 1) {
                living::Range range;
                range.kind = glacial_kind_;
                range.cell = glacial_to_;
                range.radius_km = living::kRangeMinKm;
                society_.living.ranges.push_back(range);
                living::sync_living(society_, society_world_, era_years_);
                society_view_ = SocietyView{};
                for (Milestone &m : eon_.milestones)
                    if (m.kind == MilestoneKind::ToolUsers)
                        m.cause += std::string(" During an ice age, ") + living::kind(range.kind).wild +
                                   " crossed an exposed shelf to " + place_text(grid().center(range.cell)) +
                                   ". The sea rose again, leaving them there.";
            }
            glacial_kind_ = glacial_from_ = glacial_to_ = glacial_shelf_ = -1;
            bump_eon_serial();
            break;
        case CommandType::NameSpecies:
            herd_range_ = -1;
            refuge_ = {};
            glacial_kind_ = glacial_from_ = glacial_to_ = glacial_shelf_ = -1;
            name_species(command.text);
            break;
        case CommandType::Climate:
            cast_weather(static_cast<WeatherTool>(command.speed_index), command.brush.center, command.act);
            break;
        case CommandType::Rain:
            cast_weather(WeatherTool::Rain, command.brush.center, command.act);
            break;
        case CommandType::ClearSkies:
            cast_weather(WeatherTool::ClearSkies, command.brush.center, command.act);
            break;
        case CommandType::SetAttention:
            society_.attention = static_cast<Attention>(command.act);
            break;
        case CommandType::MoveRiver:
            move_river(command.brush.center);
            break;
        case CommandType::RenamePeople:
            rename_people(command.speed_index, command.text);
            break;
        case CommandType::Follow:
            if (locked() && command.act >= 0 && command.act <= ledger::kLastFollowKind)
                ledger::follow(society_, static_cast<ledger::FollowKind>(command.act), command.speed_index, command.flag);
            break;
        case CommandType::NewsOverride:
            if (command.act >= -1 && command.act < news::kKinds &&
                command.speed_index >= 0 && command.speed_index <= news::kLastOverride)
                society_.news.set_override(command.act, static_cast<news::Override>(command.speed_index));
            break;
        case CommandType::Rename:
            if (command.act >= 0 && command.act <= kLastNameKind)
                rename(static_cast<NameKind>(command.act), command.speed_index, command.brush.center, command.text);
            break;
        case CommandType::ShapeLand:
            // Older logs carry a brush's radius here; only Sandbox reads it, as rings.
            shape_land(command.brush.center, command.brush.kind != BrushKind::Lower, command.brush.strength,
                       std::clamp(static_cast<int>(command.brush.radius_km), 0, ground::kBroadRings));
            break;
        case CommandType::RevealSalt:
            reveal_salt(command.brush.center);
            break;
        case CommandType::Plates:
            close_stroke();
            edit_plates(command);
            break;
        case CommandType::EaseGround:
            ease_ground(command.brush.center);
            break;
        case CommandType::Power:
            use_power(command.act, command.brush.center, command.flag);
            break;
        case CommandType::LightFlame:
        case CommandType::PassFlame:
            society_.light(command.act, command.type == CommandType::PassFlame,
                           grid().center(society_.group(command.act)->cell), era_years_);
            refresh_outlooks(society_, society_world_, species_, era_years_);
            bump_eon_serial();
            break;
        case CommandType::ThirdPath:
            society_.flame.trial = {command.act, society_.flame.elapsed, 0, -1, command.brush.center, command.text};
            paused_ = true;
            stopped(StopCause::Decision, "The Third Path begins");
            society_.run_until = RunUntil::None;
            bump_eon_serial();
            break;
        case CommandType::FlameYear: {
            society_.run_until = RunUntil::None;
            paused_ = true;
            stopped(StopCause::Step, "The seasons you asked for have passed");
            double to = society_.season_end_years();
            const auto &fire = society_.flame;
            const int steps = fire.ready > fire.elapsed ? fire.ready - fire.elapsed : people::kSeasons;
            for (int i = 1; i < steps; ++i) to += society_.season_years;
            advance_to(to);
            break;
        }
        case CommandType::Inspire:
            society_.inspire(command.act, command.speed_index, grid(), era_years_);
            bump_eon_serial();
            break;
        case CommandType::PeaceCouncil:
            society_.hold_peace_council(command.act, society_world_, species_, era_years_);
            break;
        case CommandType::AcceptChallenge:
            society_.challenges.accept(society_, society_world_, command.act, era_years_);
            break;
        case CommandType::ObserveChallenge:
            society_.challenges.observed_cell = command.act;
            return;  // no gameplay or view state changes until an event is observed
        case CommandType::ChooseMode:
            society_.mode = static_cast<PlayMode>(command.act);
            speed_index_ = std::min(speed_index_, max_speed_index());
            bump_eon_serial();
            break;
        case CommandType::EditResource: {
            int group = -1;
            ResourceQuote quote;
            if (!command.text.empty()) group = std::atoi(command.text.c_str());
            if (const size_t a = command.text.find(';'), b = command.text.rfind(';'); a != std::string::npos && b > a) {
                quote.cost = std::strtod(command.text.c_str() + a + 1, nullptr);
                quote.edits = std::atoi(command.text.c_str() + b + 1);
            }
            const ResourcePlan plan = societas::plan_resource(
                society_, society_world_, static_cast<ResourceKind>(command.act), command.speed_index, command.flag,
                command.brush.center, static_cast<int>(command.brush.radius_km), command.brush.strength, group, era_years_);
            // The rules hold where the edit is made, whatever the interface offered: an edit the
            // mode refuses, or one not paid for, changes nothing and is not kept in the log.
            ++edit_reply_.serial;
            edit_reply_.why = refuse_edit(society_, plan, quote);
            edit_reply_.made = edit_reply_.why.empty() && societas::edit_resource(society_, society_world_, plan, era_years_);
            if (!edit_reply_.made) {
                if (edit_reply_.why.empty()) edit_reply_.why = "The change was not made. Nothing was spent.";
                log_.pop_back();
                return;
            }
            sources_changed();
            break;
        }
        case CommandType::GenerationJump:
            if (command.act == 1) {
                const double years = (society_.rules().earned_jump || command.brush.strength <= 0.0)
                                         ? modes::kJumpYears
                                         : std::clamp(command.brush.strength, modes::kMinJumpYears, modes::kMaxJumpYears);
                begin_jump(society_, society_world_, era_years_, years);
                society_.run_until = RunUntil::None;
                speed_index_ = society::kLastSpeedIndex;
                paused_ = false;
                bump_eon_serial();
            } else {
                finish_jump();
            }
            break;
        case CommandType::Promise:
            society_.begin_promise(command.act, era_years_);
            bump_eon_serial();
            break;
        case CommandType::NextSeason:
            society_.run_until = RunUntil::None;
            paused_ = true;
            stopped(StopCause::Step, "The season you asked for has passed");
            advance_to(society_.season_end_years());
            break;
        case CommandType::RunToEvent:
            if (!locked()) break;
            society_.run_until = RunUntil::Event;
            speed_index_ = max_speed_index();  // Chronicles: no faster than its ordinary cap
            paused_ = false;
            break;
        case CommandType::RunUntil:
            society_.run_until = static_cast<RunUntil>(command.act);
            if (society_.run_until == RunUntil::None) break;
            // At the speed chosen, but a wait of years never at less than a week a second.
            speed_index_ = std::max(speed_index_, std::min(modes::kChroniclesTopSpeed, max_speed_index()));
            paused_ = false;
            break;
        case CommandType::SetParams: {
            // The core enforces the tuning band (or, in developer mode, the
            // engine's ranges), so no interface can step outside it.
            close_stroke();
            const PlanetParams old = params_;
            params_ = within_limits(command.params, command.param_mask);
            if (params_ == old) break;
            ++hardship_edit_;
            on_params_changed(old);
            if (params_.radius_km == old.radius_km) {
                UndoStep step;
                step.params_before = old;
                step.params_after = params_;
                push_undo(std::move(step));
            }
            break;
        }
        case CommandType::Act:
            close_stroke();
            if (command.act == static_cast<int32_t>(ActKind::VolcanicAge) ||
                command.act == static_cast<int32_t>(ActKind::Comet) ||
                (command.act == static_cast<int32_t>(ActKind::MoonImpact) && !fate_.has_moon()))
                ++hardship_edit_;
            if (command.act == static_cast<int32_t>(ActKind::MoonImpact))
                moon_impact(command.brush.center, command.brush.strength, command.brush.radius_km);
            else
                act(command.act, command.brush.center);
            break;
        case CommandType::BeginStroke:
            close_stroke();
            stroke_open_ = true;
            group_fine_ = craft_.fine;
            group_guides_ = craft_.guides;
            stroke_limited_ = false;
            break;
        case CommandType::EndStroke:
            close_stroke();
            break;
        case CommandType::Undo:
            close_stroke();
            if (!undo_.empty()) {
                ++hardship_edit_;
                UndoStep step = std::move(undo_.back());
                undo_.pop_back();
                if (step.world_before) {
                    // Back to the moment before, exactly: the world, its clock and its log.
                    // The kept world must not hold this order, which comes after it.
                    log_.pop_back();
                    step.world_after = std::make_shared<const std::vector<uint8_t>>(save());
                    rewind(*step.world_before);
                } else {
                    restore(step, false);
                    if (in_ages()) --ages_.edits;
                }
                if (in_ages()) ages_.settling = ages::kEditSteps;
                redo_.push_back(std::move(step));
            }
            break;
        case CommandType::Redo:
            close_stroke();
            if (!redo_.empty()) {
                ++hardship_edit_;
                UndoStep step = std::move(redo_.back());
                redo_.pop_back();
                if (step.world_after) rewind(*step.world_after);
                else {
                    restore(step, true);
                    if (in_ages()) ++ages_.edits;
                }
                if (in_ages()) ages_.settling = ages::kEditSteps;
                undo_.push_back(std::move(step));
            }
            break;
        case CommandType::SetDeveloperMode: {
            close_stroke();
            developer_mode_ = command.flag;
            if (locked()) break;  // the view's raw cells only: no ranges to open
            // Closing developer mode brings the settings back into the band,
            // except the sea level, which the planet's water now moves.
            const PlanetParams old = params_;
            params_ = within_limits(params_, kParamAll & ~kParamOceanLevel);
            if (params_ != old) {
                ++hardship_edit_;
                on_params_changed(old);
            }
            break;
        }
        case CommandType::Brush:
            brush(command.brush);
            break;
        case CommandType::SetSpeed:
            speed_index_ = std::max(0, std::min(max_speed_index(), command.speed_index));
            if (society_.run_until == RunUntil::Event) society_.run_until = RunUntil::None;  // the player took the clock back
            break;
        case CommandType::SetEarthUnits:
            earth_units_ = command.flag;
            break;
        case CommandType::Playtest:
            switch (static_cast<PlaytestAid>(command.act)) {
                case PlaytestAid::Uncapped:
                    playtest_.uncapped = command.flag;
                    speed_index_ = std::min(speed_index_, max_speed_index());
                    break;
                case PlaytestAid::NoStops:
                    society_.news_never_stops = command.flag;
                    break;
                case PlaytestAid::Observe:
                    society_.observing = command.flag;
                    speed_index_ = std::min(speed_index_, max_speed_index());
                    break;
                case PlaytestAid::Experiment:
                    society_.experimenting = command.flag;
                    break;
                case PlaytestAid::RunToYear:
                    playtest_.run_to_years = command.flag ? command.brush.strength : -1.0;
                    if (!command.flag) break;
                    society_.run_until = RunUntil::None;
                    speed_index_ = max_speed_index();
                    paused_ = false;
                    break;
                case PlaytestAid::Beast: {
                    std::string why;
                    legends::place(society_, society_world_, command.speed_index, command.brush.center, era_years_, why);
                    bump_society_serial();
                    break;
                }
            }
            break;
        case CommandType::SetPaused:
            if (command.paused && !paused_) stopped(StopCause::Asked);
            // A run to a year goes on where news stopped it, at the speed it had.
            if (paused_ && !command.paused && playtest_.run_to_years >= 0.0) speed_index_ = max_speed_index();
            paused_ = command.paused;
            // (A run to a result or a decision goes on from a pause.)
            if (paused_ && society_.run_until == RunUntil::Event) society_.run_until = RunUntil::None;
            break;
    }
    if (society_.mana < prior_mana || society_.acumen < prior_acumen) society_.challenges.note_spending();
    // Sandbox and Chronicles: an act on the world is followed until it shows whether it met the goal
    // it was shown with.
    if (!goal.goal.empty())
        for (int32_t id = prior_record; id < society_.next_record; ++id) {
            const RecordEntry *e = society_.entry(id);
            if (e && e->has_place) {
                follow_intervention(society_, id, std::move(goal));
                break;
            }
        }
    if (locked() &&
        ((command.type != CommandType::SetSpeed && command.type != CommandType::SetPaused &&
          command.type != CommandType::SetEarthUnits && command.type != CommandType::SetDeveloperMode) ||
         society_.run_until != prev_run_until)) {
        bump_society_serial();
    }
}

void Simulation::settle() {
    // (In the ages the tick stands still with the clock: the winds and the sea wait for the end of a stroke.)
    const bool due = tick_ >= circulation_due_ ||
                     (!in_ages() && (terrain_dirty_ || climate_->circulation_stale()) && tick_ % kCirculationTicks == 0);
    if (!terrain_dirty_ && !(due && climate_->circulation_stale())) return;
    const auto t0 = Clock::now();
    refresh_terrain_derived(due);
    // New coasts change the odds at once, even while paused (Part 1: life's
    // odds are settled at the commit).
    if (!locked()) update_life(0.0);
    layer_times_.terrain_ms += ms_since(t0);
}

void Simulation::advance_clock(double dt) {
    if (dt < 1e-3) {
        // Sprint 11 (playtest): at the slow speeds a tick (1/30 s of real time at a second a
        // second) is far below the clock's resolution four billion years in (about 30 s):
        // what doesn't fit is carried to the next tick instead of lost.
        const double want = dt + time_carry_;
        const double next = time_years_ + want;
        time_carry_ = want - (next - time_years_);
        time_years_ = next;
    } else {
        time_carry_ = 0.0;
        time_years_ += dt;
    }
}

void Simulation::make_storms() {
    const Orbit o = orbit();
    const double turns = species_.emerged_years / o.year_years();
    storms_ = storms::Regime::make(*climate_, o, effective_params(), config_.seed, turns - std::floor(turns));
}

void Simulation::remake_storms() {
    // The year recorded again from the base on the ground as it is now, as a load does, apart from the
    // climate the world runs on.
    const Orbit o = orbit();
    Climate year(*climate_);
    year.freeze(species_.emerged_years, drivers(o));
    const double turns = species_.emerged_years / o.year_years();
    storms_ = storms::Regime::make(year, o, effective_params(), config_.seed, turns - std::floor(turns));
}

Simulation::StormJob Simulation::storm_job() const {
    StormJob job;
    const Orbit o = orbit();
    job.climate = std::make_shared<Climate>(*climate_);
    job.params = effective_params();
    job.drivers = drivers(o);
    job.drivers.orbit = nullptr;
    job.time_years = time_years_;
    job.seed = config_.seed;
    return job;
}

std::shared_ptr<const storms::Regime> Simulation::StormJob::run() {
    const Orbit o(params);
    drivers.orbit = &o;
    climate->freeze(time_years, drivers);
    drivers.orbit = nullptr;
    return storms::Regime::make(*climate, o, params, seed, 0.0);
}

void Simulation::show_season() {
    if (!climate_->frozen()) return;
    const Orbit o = orbit();
    const double year = o.year_years();
    // The orbit's phase at the emergence, then the era's planet years.
    double into = std::fmod(species_.emerged_years, year);
    if (into < 0.0) into += year;
    const double phase = into / year + era_years_;
    climate_->show_frozen(phase - std::floor(phase), annual_climate());
}

// Part 2: the planet stays as Part 1 left it (owner's decision 1, Dec 6,
// 2026). Its spin, tilt, orbit and moon are locked, and so are its air, its
// sea level and its climate: nothing of Part 1's planet steps. The seasons
// still turn, played back from the year recorded at the commit over the
// frozen climate (Climate::freeze). The society lives on it.
void Simulation::step_part2() {
    auto t0 = Clock::now();
    show_season();
    layer_times_.climate_ms = ms_since(t0);
    if (society_.play.jump.running()) {
        // A generation passing: the real simulation at the top speed, never past the jump's end.
        const double end = society_.play.jump.to_years;
        advance_to(std::min(end, era_years_ + tick_dt_years()));
        if (era_years_ >= end - 1e-9 || society_.groups.empty()) finish_jump();
        return;
    }
    if (paused_) return;
    // The era clock in planet years; the planet's age follows from it.
    const double to = era_years_ + tick_dt_years(), stop_at = playtest_.run_to_years;
    advance_to(stop_at >= 0.0 ? std::min(to, stop_at) : to);
    // (News may have stopped it short of the year: then the run waits to be let on.)
    if (stop_at >= 0.0 && era_years_ >= stop_at) {
        playtest_.run_to_years = -1.0;
        paused_ = true;
        society_.run_until = RunUntil::None;
        stopped(StopCause::YearReached, "The year asked for has begun");
        bump_society_serial();
    }
}

void Simulation::stopped(StopCause cause, std::string why, int32_t record) {
    ++last_stop_.serial;
    last_stop_.cause = cause;
    last_stop_.years = era_years_;
    last_stop_.why = std::move(why);
    last_stop_.record = record;
}

void Simulation::finish_jump() {
    if (!society_.play.jump.running()) return;
    end_jump(society_, society_world_, era_years_);
    // Back to ordinary time, stopped, so the player can look at what changed.
    speed_index_ = std::min(society::kDefaultSpeed, max_speed_index());
    paused_ = true;
    stopped(StopCause::JumpEnded, "The years you let pass are over");
    society_.run_until = RunUntil::None;
    bump_eon_serial();
    bump_society_serial();
}

void Simulation::sources_changed() {
    society_world_.set_sources(source_edits(society_));
    living::sync_living(society_, society_world_, era_years_);  // the editor's wild kinds
    refresh_outlooks(society_, society_world_, species_, era_years_);
    society_view_ = SocietyView{};
    bump_eon_serial();
}

FoodAdvice Simulation::food_advice(int group) {
    FoodAdvice a;
    if (!locked() || !society_world_.ready()) return a;
    const Group *g = society_.group(group);
    if (!g || g->merged || !(g->population > 0.0)) return a;
    a.valid = true;
    a.group = g->id;
    a.place = g->name.empty() ? g->place : g->name;
    a.people = g->population;
    a.stored = g->stores / g->population;
    const FoodOutlook look = food_outlook(society_, society_world_, *g);
    a.ahead = look.food_year;
    const Vec3 at = society_world_.grid().center(g->cell);
    const ToolPreview rain = preview_weather(WeatherTool::Rain, at);
    if (rain.valid) {
        a.rain_cost = rain.cost;
        a.rain_affordable = rain.affordable;
        for (const ToolPreview::Effect &fx : rain.effects)
            if (fx.group == g->id) a.rain_gain = fx.food_after - fx.food_before;
        // The least that counts as weather having helped (sim/modes.h) is the least worth suggesting.
        a.rain_helps = a.rain_gain >= modes::kWeatherGain;
    }
    for (const ResourceKind kind : {ResourceKind::Fish, ResourceKind::Game, ResourceKind::Soil}) {
        ResourcePlan p = societas::plan_resource(society_, society_world_, kind, -1, true, at, 0, 0.0, g->id, era_years_);
        if (!p.valid || !p.has_food || p.food_group != g->id) continue;
        const double gain = p.food_after - p.food_before;
        if (gain < modes::kWeatherGain) continue;
        const double best = a.other.food_after - a.other.food_before;
        // One they can pay for first, then the one that adds most.
        if (!a.has_other || (p.affordable != a.other.affordable ? p.affordable : gain > best)) {
            a.has_other = true;
            a.other = std::move(p);
        }
    }
    a.say = "They hold food for " + months_text(a.stored) + " and can expect enough in the year ahead to last " + months_text(a.ahead);
    a.say += a.ahead >= 1.0 ? ", so they are not short. " : ", less than the year they need. ";
    if (a.rain_helps) {
        a.say += "Rain here would add about " + months_text(a.rain_gain) + " for each of them. Its preview shows who loses water downwind.";
        return a;
    }
    a.say += a.rain_gain <= -0.01 ? "Rain here would cost them about " + months_text(-a.rain_gain) + " of food. " : "Rain here would add little. ";
    if (a.has_other)
        a.say += "This would add more: " + a.other.name + ", about " + months_text(a.other.food_after - a.other.food_before) + ", " +
                 a.other.when + ".";
    else if (look.feeds > 1.1 * a.people)
        a.say += "Their land could feed about " + thousands(std::round(look.feeds)) + " people and they are " +
                 thousands(std::round(a.people)) + ": what limits them is hands, so richer land adds little until they grow.";
    else
        a.say += "No change to the land here adds much food in the year ahead either.";
    return a;
}

RouteStory Simulation::route_story(int a, int b) {
    if (!locked() || !society_world_.ready()) return RouteStory{};
    return societas::route_story(society_, society_world_, a, b, era_years_);
}

ResourceSite Simulation::resource_site(const Vec3 &where, int rings) {
    if (!locked() || !society_world_.ready() || !(length(where) >= 1e-9)) return ResourceSite{};
    return societas::resource_site(society_, society_world_, normalize(where), rings, era_years_);
}

ResourcePlan Simulation::plan_resource(int kind, int good, bool add, const Vec3 &where, int rings, double amount, int group) {
    if (!locked() || !society_world_.ready() || kind < 0 || kind > kLastResourceKind ||
        !(length(where) >= 1e-9))
        return ResourcePlan{};
    return societas::plan_resource(society_, society_world_, static_cast<ResourceKind>(kind), good, add, normalize(where),
                                   std::clamp(rings, 0, resources::kMaxRings), amount, group, era_years_);
}

void Simulation::advance_to(double years) {
    era_years_ = years;
    time_years_ = species_.emerged_years + era_years_ * orbit().year_years();
    auto t0 = Clock::now();
    update_society();
    layer_times_.society_ms = ms_since(t0);
    // After the society, which may have stopped the clock at its season.
    t0 = Clock::now();
    show_season();
    layer_times_.climate_ms += ms_since(t0);
}

void Simulation::step() {
    layer_times_ = LayerTimes{};
    settle();
    if (in_ages()) {
        step_ages();
        return;
    }
    ++tick_;
    if (locked()) {
        step_part2();
        return;
    }
    if (paused_) return;
    const double dt = tick_dt_years();
    const Orbit o = orbit();

    // Climate: runs every tick, with insolation averaged over the tick so
    // fast speeds average the seasons rather than alias them, and in its
    // annual mode when a tick spans most of a year or more.
    auto t0 = Clock::now();
    refresh_regional();
    climate_->step(time_years_, dt, drivers(o, dt), annual_climate());
    layer_times_.climate_ms = ms_since(t0);
    advance_clock(dt);

    // Atmosphere: once per simulated year (every tick at geological speeds),
    // reading the climate's annual mean with a one-step lag (3.7).
    t0 = Clock::now();
    if (time_years_ - atmosphere_last_ >= kAtmosphereIntervalYears) {
        AtmosphereInputs in;
        in.mean_temperature_c = climate_->global_annual_mean_temperature();
        in.escape_velocity_kms = physics().escape_velocity_kms;
        in.relative_sunlight = o.orbit_mean_flux() / constants::kSolarConstant;
        // Volcanic ages overlap: each one still running adds its outgassing.
        // Weathering needs liquid water at the surface: it fades only when
        // nearly all of it has frozen or boiled away.
        {
            const double liquid = climate_->liquid_ocean_share() * std::min(1.0, climate_->ocean_area_share() / 0.05);
            const double w = std::clamp(liquid / 0.15, 0.0, 1.0);
            in.weathering = w * w * (3.0 - 2.0 * w);
        }
        // Each erupting province adds its own outgassing: ages that overlap add up.
        in.volcanism += acts::kVolcanicAgeOutgassing * fate_.erupting_count() + volcanic_outgassing();
        const double elapsed = time_years_ - atmosphere_last_;
        step_atmosphere(atmosphere_, in, elapsed);
        // On a frozen planet carbon dioxide frosts out above its cap (sim/fate.h).
        const int co2 = gas_index("carbon_dioxide");
        const double cap = fate::co2_frost_cap_bar(in.mean_temperature_c);
        double &p = atmosphere_.partial_bar[co2];
        if (p > cap) p = cap + (p - cap) * std::exp(-elapsed / 30000.0);
        atmosphere_last_ = time_years_;
    }
    layer_times_.atmosphere_ms = ms_since(t0);
    // History first, and the sea moved to follow its water with the coasts
    // redrawn, so the odds of life read what a reload would.
    if (tick_ % History::kTicksPerSample == 0) record_history();
    t0 = Clock::now();
    update_fate(dt);
    layer_times_.fate_ms = ms_since(t0);
    t0 = Clock::now();
    step_tectonics();
    step_nature(dt);
    layer_times_.terrain_ms += ms_since(t0);
    settle();
    t0 = Clock::now();
    update_life(dt);
    layer_times_.life_ms = ms_since(t0);
    t0 = Clock::now();
    read_fate();
    layer_times_.fate_ms += ms_since(t0);
    t0 = Clock::now();
    // The air: ash and haze from the eruptions and strikes, on today's winds.
    // At geological speeds a tick is far longer than their lifetimes, so the
    // plume is steady and every second tick is enough (snapshots go out at
    // that rate too).
    aerosol_dt_ += dt;
    if (!annual_climate() || tick_ % 2 == 0) {
        aerosols_.step(climate_->coarse(), params_.radius_km, climate_->wind_east(), climate_->wind_north(),
                       aerosol_sources(), aerosol_dt_);
        aerosol_dt_ = 0.0;
    }
    layer_times_.aerosol_ms = ms_since(t0);
}

double Simulation::age_shown(const VolcanicAge &age) const {
    if (age.erupting()) return 1.0;
    return event_shown(time_years_ - age.end_years, speed_years_per_second());
}

double Simulation::strike_shown(const Strike &strike) const {
    return event_shown(time_years_ - strike.years, speed_years_per_second());
}

int Simulation::strike_severity(const Strike &strike) const {
    for (auto scar = craft_.scars.rbegin(); scar != craft_.scars.rend(); ++scar)
        if (scar->years == strike.years && dot(scar->at, strike.center) > 1.0 - 1e-12) return std::clamp(scar->severity, 0, 4);
    return 2;  // a comet from before the craters kept their records
}

bool Simulation::events_slowed() const {
    if (!event_slowed(speed_years_per_second())) return false;
    for (const VolcanicAge &a : fate_.ages)
        if (!a.erupting() && time_years_ - a.end_years > sky::kRealFadeYears && age_shown(a) > 0.0) return true;
    for (const Strike &k : fate_.strikes)
        if (time_years_ - k.years > sky::kRealFadeYears && strike_shown(k) > 0.0) return true;
    return false;
}

std::vector<AerosolSource> Simulation::aerosol_sources() const {
    std::vector<AerosolSource> out;
    for (const VolcanicAge &a : fate_.ages) {
        const double shown = age_shown(a);
        if (shown <= 0.0) continue;
        AerosolSource s;
        s.center = a.center;
        s.radius_km = sky::kEruptionAshRadiusKm;
        s.ash_depth = sky::kEruptionAshDepth * shown;
        s.haze_depth = sky::kEruptionHazeDepth * shown;
        out.push_back(s);
    }
    for (const Strike &k : fate_.strikes) {
        const double shown = strike_shown(k);
        if (shown <= 0.0) continue;
        // A stone a few hundred metres across raises a local cloud; a body tens
        // of kilometres across veils the whole planet.
        const int severity = strike_severity(k);
        const double reach[] = {0.35, 0.7, 1.0, 2.6, 6.0}, much[] = {0.12, 0.25, 0.45, 0.7, 1.2};
        AerosolSource s;
        s.center = k.center;
        s.radius_km = sky::kStrikeAshRadiusKm * reach[severity];
        s.ash_depth = sky::kStrikeAshDepth * much[severity] * shown;
        s.haze_depth = sky::kStrikeHazeDepth * much[severity] * (severity > 0 ? 1.0 : 0.0) * shown;
        out.push_back(s);
    }
    // The volcanoes the player lit, while they build. (The planet's own erupt
    // now and then over ages; their ash falls out within days.)
    int plumes = 0;
    for (const VolcanoSite &v : craft_.volcanoes) {
        if (!v.active() || v.source != static_cast<int32_t>(VolcanoSource::Player) || ++plumes > 8) continue;
        const double size = std::clamp(v.shape.radius_km / 120.0, 0.25, 1.0);
        AerosolSource s;
        s.center = v.shape.at;
        s.radius_km = sky::kEruptionAshRadiusKm * 0.5 * size;
        s.ash_depth = sky::kEruptionAshDepth * 0.6 * size;
        s.haze_depth = sky::kEruptionHazeDepth * 0.2 * size;
        out.push_back(s);
    }
    return out;
}

bool Simulation::begin_dawn(const dawn::Rules &rules) {
    if (!rules.any() || !rules.valid() || !locked() || !society_world_.ready() || society_.season != 0 || experimental()) return false;
    detail::dawn_begin(society_, society_world_, rules);
    bump_society_serial();
    return true;
}

uint64_t Simulation::state_hash() const {
    uint64_t h = kFnvOffset;
    ByteWriter w;
    write_params(w, params_);
    w.put(config_.seed);
    w.put(tick_);
    w.put(time_years_);
    w.put(era_years_);
    w.put(speed_index_);
    w.put<uint8_t>(paused_);
    w.put(atmosphere_last_);
    write_presets(w, presets_);
    write_params(w, band_center_);
    w.put<uint8_t>(developer_mode_ ? 1 : 0);
    w.put(life_.progress);
    w.put(life_.first_life_years);
    w.put(life_.first_life_cell);
    fate_.save(w);
    w.put(static_cast<int32_t>(era_));
    eon_.save(w);
    if (in_ages()) ages_.save(w);
    species_.save(w);
    society_.save(w);
    if (experimental()) society_.save_dawn(w);
    tectonics_.save(w);
    craft_.hash(h);
    if (climate_->circulation() != Climate::kLatitudeBands) w.put(circulation_due_);
    fnv1a(h, w.bytes().data(), w.bytes().size());
    fnv1a(h, normal_temp_.data(), normal_temp_.size() * sizeof(uint16_t));
    fnv1a(h, normal_rain_.data(), normal_rain_.size() * sizeof(uint16_t));
    fnv1a(h, elevation_.data(), elevation_.size() * sizeof(float));
    fnv1a(h, atmosphere_.partial_bar.data(), atmosphere_.partial_bar.size() * sizeof(double));
    climate_->hash(h);
    history_.hash(h);
    return h;
}

std::string Simulation::summary() const {
    std::string start;
    switch (config_.start_mode) {
        case StartMode::Blank: start = "Blank slate"; break;
        case StartMode::Template: start = "Template: " + config_.template_name; break;
        default: start = "Seeded world, seed " + std::to_string(config_.seed); break;
    }
    return (experimental() ? "Experimental early peoples · " : "") + start + " · " + summarize(presets_).text;
}

std::vector<uint8_t> Simulation::save(const SaveInfo &info) const {
    ByteWriter w;
    w.put_raw(experimental() ? kDawnMagic : kSaveMagic, sizeof(kSaveMagic));
    w.put(kSaveVersion);
    // Version 2: a header for the slot list, prefixed by its size so a
    // reader can skip it.
    {
        ByteWriter h;
        h.put_string(info.name);
        h.put_string(info.saved_at);
        h.put(time_years_);
        h.put_string(summary());
        w.put<uint32_t>(static_cast<uint32_t>(h.bytes().size()));
        w.put_raw(h.bytes().data(), h.bytes().size());
    }
    // Configuration and parameters.
    w.put(config_.seed);
    w.put(static_cast<int32_t>(config_.start_mode));
    w.put_string(config_.template_name);
    w.put<int32_t>(config_.grid_level);
    w.put<int32_t>(config_.climate_level);
    write_params(w, params_);
    w.put<int32_t>(grid_->level());
    // Clock (version 13: Part 2's era clock after the age).
    w.put(tick_);
    w.put(time_years_);
    w.put(era_years_);
    w.put<int32_t>(speed_index_);
    w.put<uint8_t>(paused_ ? 1 : 0);
    w.put(atmosphere_last_);
    // Layer state.
    w.put_array(elevation_);
    w.put_array(atmosphere_.partial_bar);
    climate_->save(w);
    history_.save(w);
    // Presets, the tuning band and developer mode.
    write_presets(w, presets_);
    write_params(w, band_center_);
    w.put<uint8_t>(developer_mode_ ? 1 : 0);
    // First life.
    w.put(life_.progress);
    w.put(life_.first_life_years);
    w.put(life_.first_life_cell);
    // The planet's fate: water, acts in progress, runaways, the moon.
    fate_.save(w);
    // Part 2 (version 6): the era, the eons' history, the species, the society.
    w.put(static_cast<int32_t>(era_));
    eon_.save(w);
    species_.save(w);
    society_.save_body(w);
    // Version 7: the climate's normals at the commit (empty before it).
    w.put_array(normal_temp_);
    w.put_array(normal_rain_);
    // Version 19: the plates.
    tectonics_.save(w);
    // Version 53: the winds' shape and the sea, as last solved.
    climate_->save_circulation(w);
    w.put(circulation_due_);
    craft_.save(w);
    // Version 54: where the journey through the ages stands.
    if (in_ages()) ages_.save(w);
    // Command log.
    w.put<uint64_t>(log_.size());
    for (const auto &rc : log_) write_command(w, rc);
    society_.save_appendix(w);
    if (experimental()) society_.save_dawn(w);
    return std::move(w.bytes());
}

bool Simulation::read_info(const uint8_t *data, size_t size, SaveInfo &out, std::string &error) {
    ByteReader r(data, size);
    char magic[8];
    if (!r.get_raw(magic, sizeof(magic)) || !known_magic(magic)) {
        error = "not a Societas save file";
        return false;
    }
    if (!r.get(out.version) || out.version < 1 || out.version > kSaveVersion) {
        error = "unsupported save version " + std::to_string(out.version);
        return false;
    }
    if (out.version < kOldestSaveVersion) {
        error = "saved by an older version of Societas (save version " + std::to_string(out.version) +
                "); this version loads save versions " + std::to_string(kOldestSaveVersion) + " to " +
                std::to_string(kSaveVersion);
        return false;
    }
    uint32_t header_size = 0;
    if (!r.get(header_size) || !r.get_string(out.name, 4096) || !r.get_string(out.saved_at, 256) ||
        !r.get(out.time_years) || !r.get_string(out.summary, 4096)) {
        error = "corrupt save header";
        return false;
    }
    return true;
}

bool Simulation::load(const uint8_t *data, size_t size, std::string &error) {
    ByteReader r(data, size);
    char magic[8];
    uint32_t version = 0;
    if (!r.get_raw(magic, sizeof(magic)) || !known_magic(magic)) {
        error = "not a Societas save file";
        return false;
    }
    if (!r.get(version) || version < 1 || version > kSaveVersion) {
        error = "unsupported save version " + std::to_string(version);
        return false;
    }
    if (version < kOldestSaveVersion) {
        error = "saved by an older version of Societas (save version " + std::to_string(version) +
                "); this version loads save versions " + std::to_string(kOldestSaveVersion) + " to " +
                std::to_string(kSaveVersion);
        return false;
    }
    {
        uint32_t header_size = 0;
        std::vector<uint8_t> skip;
        if (!r.get(header_size) || header_size > (1u << 20)) {
            error = "corrupt save header";
            return false;
        }
        skip.resize(header_size);
        if (!r.get_raw(skip.data(), skip.size())) {
            error = "corrupt save header";
            return false;
        }
    }
    WorldConfig cfg;
    int32_t mode = 0, grid_level = -1, climate_level = -1, level = 0, speed = 0;
    uint8_t paused = 0;
    PlanetParams params;
    r.get(cfg.seed);
    r.get(mode);
    r.get_string(cfg.template_name);
    r.get(grid_level);
    r.get(climate_level);
    read_params(r, params);
    r.get(level);
    uint64_t tick = 0;
    double time = 0.0, atmo_last = 0.0, era_years = 0.0;
    r.get(tick);
    r.get(time);
    r.get(era_years);
    r.get(speed);
    r.get(paused);
    r.get(atmo_last);
    if (!r.ok() || mode < 0 || mode > 2 || level < 0 || level > HexGrid::kMaxLevel || !std::isfinite(time) ||
        !std::isfinite(era_years) || era_years < 0.0 || !std::isfinite(atmo_last)) {
        error = "corrupt save header";
        return false;
    }
    const size_t cells = static_cast<size_t>(HexGrid::cell_count_for_level(level));
    std::unique_ptr<Climate> loaded_climate;
    std::vector<float> elevation;
    std::vector<double> partial;
    if (!r.get_array(elevation, cells) || elevation.size() != cells || !r.get_array(partial, 64) ||
        partial.size() != gas_table().size() ||
        !std::all_of(elevation.begin(), elevation.end(), [](float v) { return std::isfinite(v); }) ||
        !std::all_of(partial.begin(), partial.end(), [](double v) { return std::isfinite(v) && v >= 0.0; })) {
        error = "corrupt save state";
        return false;
    }
    {
        // Parse the climate into a scratch object so a bad file changes nothing.
        const int clevel = climate_level >= 0 ? std::min<int>(climate_level, level) : std::max(0, level - kClimateLevelOffset);
        loaded_climate = std::make_unique<Climate>(HexGrid::get(level), clevel);
        if (!loaded_climate->load(r)) {
            error = "corrupt climate state";
            return false;
        }
    }
    History history;
    if (!history.load(r)) {
        error = "corrupt history";
        return false;
    }
    PresetChoice presets = PresetChoice::earth_like();
    PlanetParams band_center;
    uint8_t developer_mode = 0;
    if (!read_presets(r, presets)) {
        error = "unknown presets";
        return false;
    }
    if (!read_params(r, band_center) || !r.get(developer_mode)) {
        error = "corrupt tuning band";
        return false;
    }
    band_center = band_center.clamped();
    LifeState life;
    if (!r.get(life.progress) || !r.get(life.first_life_years) || !r.get(life.first_life_cell) ||
        !std::isfinite(life.progress) || life.progress < 0.0 || life.progress > 1.0 ||
        !std::isfinite(life.first_life_years) || life.first_life_cell < -1 ||
        life.first_life_cell >= static_cast<int32_t>(cells) || (life.present() && life.first_life_cell < 0)) {
        error = "corrupt life state";
        return false;
    }
    FateState fate;
    if (!fate.load(r)) {
        error = "corrupt fate state";
        return false;
    }
    int32_t era = 0;
    EonHistory eon;
    Species species;
    Society society;
    const size_t coarse_cells = static_cast<size_t>(loaded_climate->coarse().cell_count());
    AgesState ages_state;
    if (!r.get(era) || era < 0 || era > (version < 54 ? static_cast<int32_t>(Era::Intelligence) : kLastEra)) {
        error = "corrupt history of the eons";
        return false;
    }
    const bool intelligence = era == static_cast<int32_t>(Era::Intelligence), in_the_ages = era == static_cast<int32_t>(Era::Ages);
    if (!eon.load(r, coarse_cells, version) ||
        !species.load(r, cells) || !society.load_body(r, static_cast<int>(cells)) ||
        (era != 0 && !eon.committed()) || (intelligence && !species.present())) {
        error = "corrupt history of the eons";
        return false;
    }
    std::vector<uint16_t> normal_temp, normal_rain;
    auto finite_half = [](uint16_t h) { return std::isfinite(half_to_float(h)); };
    if (!r.get_array(normal_temp, cells) || !r.get_array(normal_rain, cells) ||
        normal_temp.size() != normal_rain.size() || (intelligence && normal_temp.size() != cells) ||
        (!intelligence && !normal_temp.empty()) || !std::all_of(normal_temp.begin(), normal_temp.end(), finite_half) ||
        !std::all_of(normal_rain.begin(), normal_rain.end(), finite_half)) {
        error = "corrupt climate normals";
        return false;
    }
    TectonicState plates;
    if (!plates.load(r) || (plates.level >= 0 && plates.level != plate_level_for(level))) {
        error = "corrupt plates";
        return false;
    }
    // Worlds from before version 53 keep the winds and currents they were made with.
    uint64_t circulation_due = kGradual;
    if (version < 53) {
        loaded_climate->set_circulation(Climate::kLatitudeBands);
    } else if (!loaded_climate->load_circulation(r) || !r.get(circulation_due)) {
        error = "corrupt winds and currents";
        return false;
    }
    const int32_t ore_rule = version >= 70 ? 2 : version >= 60 ? 1 : 0;
    Craft made;
    if (version < 53) {
        made.rules = 0;  // its volcanoes stay as they were
    } else if (!made.load(r, cells)) {
        error = "corrupt shaping of the land";
        return false;
    }
    if (in_the_ages && (!ages_state.load(r, cells, coarse_cells) || eon.milestones.size() != 5 || eon.chapters.size() < 3 ||
                        ages_state.stage + 1 >= static_cast<int32_t>(eon.chapters.size()) || eon.arrival_myr.size() != coarse_cells)) {
        error = "corrupt chapter of the ages";
        return false;
    }
    uint64_t log_count = 0;
    // Each command takes at least its tick and type: a count the bytes left
    // can't hold is corrupt, found before anything is allocated for it.
    constexpr uint64_t kMinCommandBytes = sizeof(uint64_t) + sizeof(int32_t);
    if (!r.get(log_count) || log_count > (1u << 26) || log_count > r.remaining() / kMinCommandBytes) {
        error = "corrupt command log";
        return false;
    }
    std::vector<RecordedCommand> log(static_cast<size_t>(log_count));
    for (auto &rc : log) {
        if (!read_command(r, rc)) {
            error = "corrupt command log";
            return false;
        }
    }
    if (!society.load_appendix(r, static_cast<int>(cells), !intelligence, version, error)) return false;
    if (std::memcmp(magic, kDawnMagic, sizeof(magic)) == 0 && (!intelligence || !society.load_dawn(r, static_cast<int>(cells)))) {
        error = "this experimental world was saved by another version of the experiment, or is corrupt";
        return false;
    }
    if (!r.at_end()) {
        error = "unexpected data after the end of the save";
        return false;
    }

    cfg.start_mode = static_cast<StartMode>(mode);
    cfg.grid_level = grid_level;
    cfg.climate_level = climate_level;
    cfg.params = params.clamped();
    cfg.presets = presets;
    cfg.developer_mode = developer_mode != 0;
    cfg.circulation = loaded_climate->circulation();
    cfg.ore_rule = intelligence ? static_cast<int>(society.ore_rule) : ore_rule;
    config_ = cfg;
    params_ = params.clamped();
    // One sea level in Part 2: the society's, frozen at the commit.
    if (intelligence) params_.ocean_level_m = society.sea_level_m;
    grid_ = HexGrid::get(level);
    grid_generation_ = next_grid_generation();
    elevation_ = std::move(elevation);
    atmosphere_.partial_bar = std::move(partial);
    tick_ = tick;
    time_years_ = time;
    era_years_ = intelligence ? era_years : 0.0;
    speed_index_ = std::max(0, std::min(intelligence ? society::kLastSpeedIndex : kSpeedCount - 1, static_cast<int>(speed)));
    // (Chronicles' cap on the speed is applied below, once the society is in place.)
    earth_units_ = false;  // a view setting: the view sends it again
    playtest_ = Playtest{};
    last_stop_ = ClockStop{};
    paused_ = paused != 0;
    atmosphere_last_ = atmo_last;
    log_ = std::move(log);
    craft_ = std::move(made);
    ++craft_serial_;
    synced_plates_ = 0;
    ground_marked_ = true;
    climate_ = std::move(loaded_climate);
    circulation_due_ = circulation_due;
    refresh_terrain_derived(false);
    history_ = std::move(history);
    life_ = life;
    clear_undo();  // the undo history isn't saved (author's decision)
    presets_ = presets;
    band_center_ = band_center;
    developer_mode_ = developer_mode != 0;
    fate_ = fate;
    if (fate_.ice_reference_m < 0.0) fate_.ice_reference_m = ice_locked_m();
    era_ = static_cast<Era>(era);
    eon_ = std::move(eon);
    ages_ = std::move(ages_state);
    herd_range_ = -1;
    refuge_ = {};
    glacial_kind_ = glacial_from_ = glacial_to_ = glacial_shelf_ = -1;
    species_ = std::move(species);
    society_ = std::move(society);
    normal_temp_ = std::move(normal_temp);
    normal_rain_ = std::move(normal_rain);
    tectonics_ = std::move(plates);
    rebuild_tectonics();
    society_world_ = SocietyWorld{};
    society_world_.set_ore_rule(config_.ore_rule);
    if (locked()) {
        refresh_regional();
        // The frozen climate's seasons, recorded again from the saved base
        // exactly as the commit recorded them.
        const Orbit o = orbit();
        climate_->freeze(species_.emerged_years, drivers(o));
        make_storms();
        build_society_world();
        name_places(society_, society_world_);
        if (version < 61) populate_wildlife(false);  // (its animals were never counted: from here on they are)
        // Before version 56 a pass changed the days to cross and nothing the player could see.
        if (version < 56)
            for (const Pass &p : society_.passes) cut_pass(p);
        speed_index_ = std::min(speed_index_, max_speed_index());
    }
    bump_eon_serial();
    bump_society_serial();
    aerosols_.clear();  // pictures of the air regrow from the fate within a second
    aerosol_dt_ = 0.0;
    update_life(0.0);
    read_fate();
    show_season();
    return true;
}

// --- The planet's fate: water, acts and runaways (sim/fate.h) -------------------

double Simulation::ice_locked_m() const {
    // Land whose annual mean stays below -10 C holds an ice sheet (the
    // climate's own rule), about 1.8 km of ice.
    const HexGrid &g = climate_->coarse();
    const auto &lf = climate_->land_share();
    const auto &ta = climate_->annual_land_temperature();
    double sheet = 0.0;
    for (int c = 0; c < g.cell_count(); ++c)
        if (ta[c] < -10.0f) sheet += g.area(c) * lf[c];
    return sheet / (4.0 * kPi) * fate::kIceSheetThicknessM * 0.917;
}

void Simulation::read_fate() {
    const int co2 = gas_index("carbon_dioxide");
    // A planet with no sea left has no ice creeping across it.
    const double liquid = climate_->ocean_area_share() < 0.01 ? 1.0 : climate_->liquid_ocean_share();
    fate_reading_ = assess_fate(climate_->global_annual_mean_temperature(), liquid, atmosphere_.partial_bar[co2],
                                ice_locked_m());
    // Past the point of no return there is no way back: the planet stays lost.
    if (fate_.lost != 0) apply_lost(fate_reading_, static_cast<Runaway>(fate_.lost));
}

PlanetParams Simulation::within_limits(const PlanetParams &incoming, uint32_t mask) const {
    const PlanetParams limited = limits().apply(merge_params(params_, incoming, mask), band_center_).clamped();
    return merge_params(limited, params_, ~mask & kParamAll);
}

// Without a moon the tilt wanders, slowly and deterministically (seeded): two
// swings of about 4 and 10 million years (a distortion: Mars's chaotic tilt
// wanders further and less regularly). A heavy moon holds it steady.
double Simulation::tilt_wander_deg() const {
    // The tilt locks at the commit with the rest of the orbit (decision 1).
    return tilt_wander_at(locked() && species_.present() ? species_.emerged_years : time_years_);
}

Orbit Simulation::orbit_at(double years) const {
    PlanetParams p = params_;
    p.axial_tilt_deg = std::clamp(p.axial_tilt_deg + tilt_wander_at(years), 0.0, 180.0);
    return Orbit(p);
}

double Simulation::tilt_wander_at(double years) const {
    if (params_.tidally_locked) return 0.0;
    const double amp = moon::kWanderDeg * (1.0 - moon_steadiness(fate_.moon_mass));
    if (amp <= 0.0) return 0.0;
    const double p1 = static_cast<double>(config_.seed % 1000) * 0.0063;
    const double p2 = static_cast<double>((config_.seed / 1000) % 1000) * 0.0071 + 1.3;
    const double t = (years - fate_.wander_origin_years) * 1e-6;
    // Measured from the start (or, for an older save, from when it loaded),
    // so a planet starts at its chosen tilt.
    const double w = 0.6 * (std::sin(kTwoPi * t / 4.1 + p1) - std::sin(p1)) +
                     0.4 * (std::sin(kTwoPi * t / 9.7 + p2) - std::sin(p2));
    return std::round(amp * w);  // whole degrees, so the climate's sunlight cache isn't rebuilt every tick
}

PlanetParams Simulation::effective_params() const {
    PlanetParams p = params_;
    p.axial_tilt_deg = std::clamp(p.axial_tilt_deg + tilt_wander_deg(), 0.0, 180.0);
    return p;
}

void Simulation::act(int32_t kind, const Vec3 &where) {
    const auto action = static_cast<ActKind>(kind);
    if (action == ActKind::Weathering || action == ActKind::Outgas) {
        begin_world_step(action == ActKind::Weathering ? "the weathered rock" : "the volcanic gas");
        double &gas = atmosphere_.partial_bar[gas_index("carbon_dioxide")];
        // As in the long carbon cycle, exposed rock needs liquid water.
        const double wet = std::clamp(climate_->liquid_ocean_share() / 0.15, 0.0, 1.0);
        const double next = action == ActKind::Weathering ? std::max(0.0001, gas * (1.0 - 0.5 * wet))
                                                          : std::min(0.01, gas * 2.0);
        if (action == ActKind::Weathering ? next >= gas : next <= gas) return;
        gas = next;
        ++hardship_edit_;
        read_fate();
        return;
    }
    if (action == ActKind::Erode || action == ActKind::Drift) {
        settle();
        UndoStep step;
        step.terrain = true;
        const auto old = elevation_;
        if (action == ActKind::Drift) {
            step.plates = true;
            step.plates_before = tectonics_;
            drift_plates(tectonics_, *grid_, elevation_, params_.radius_km, params_.ocean_level_m, 5.0);
            read_crust(tectonics_, *grid_, elevation_, params_.ocean_level_m);
            step.plates_after = tectonics_;
            rebuild_tectonics();
        } else {
            FineClimate fine;
            climate_->downscale(elevation_, params_.ocean_level_m, fine);
            const auto water = build_drainage(*grid_, elevation_, params_.ocean_level_m, fine.annual_temperature_c,
                                              fine.annual_precipitation_mm, params_.radius_km,
                                              with_guides(craft_.guides, elevation_));
            erode_land(*grid_, water, fine.annual_temperature_c, elevation_, params_.ocean_level_m, relief().max_height_m);
            crust_follows();
        }
        for (int i = 0; i < grid_->cell_count(); ++i) {
            if (old[i] == elevation_[i]) continue;
            step.cells.push_back(i);
            step.before.push_back(old[i]);
            step.after.push_back(elevation_[i]);
        }
        if (step.cells.empty() && !step.plates) return;
        land_changed(0);
        ++hardship_edit_;
        push_undo(std::move(step));
        return;
    }
    const Vec3 at = normalize(where);
    if (kind == static_cast<int32_t>(ActKind::Comet)) {
        begin_world_step("the comet");
        fate_.water_added_m += acts::kCometWaterM;
        fate_.impact_heat_wm2 += acts::kCometHeatWm2;
        ++fate_.comets;
        // A swarm of ice fell for ages; its largest body left the crater.
        Impactor body;
        body.kind = ImpactorKind::Ice;
        body.diameter_km = 22.0;
        body.speed_kms = 28.0;
        body.angle_deg = 50.0;
        ImpactPlan plan = societas::plan_impact(body, params_.radius_km, physics().gravity_ms2, ground_m(at) < params_.ocean_level_m);
        plan.water_m = plan.heat_wm2 = plan.co2_bar = 0.0;  // the swarm's own water and heat are counted above
        strike(body, at, plan, "A shower of comets");
    } else if (kind == static_cast<int32_t>(ActKind::VolcanicAge)) {
        begin_world_step("the volcanic age");
        begin_age(at);
    } else {
        return;
    }
    update_fate(0.0, true);  // the sea follows at once
    crust_follows();
}

// The moon-forming impact: the planet takes the spin and tilt the impact
// leaves (the tuning band follows), a basin where it struck, and a heat
// pulse; the moon raises tides and steadies the tilt from then on.
void Simulation::moon_impact(const Vec3 &where, double mass, double distance) {
    if (fate_.has_moon()) return;
    begin_world_step("the making of the moon");
    const MoonImpact m = design_moon(mass, distance, physics().escape_velocity_kms);
    fate_.moon_mass = std::clamp(mass, moon::kMinMass, moon::kMaxMass);
    fate_.moon_distance = std::clamp(distance, moon::kMinDistance, moon::kMaxDistance);
    fate_.moon_years = time_years_;
    fate_.impact_heat_wm2 += moon::kImpactHeatWm2;
    const PlanetParams old = params_;
    if (!params_.tidally_locked) {
        params_.axial_tilt_deg = m.tilt_deg;
        params_.day_length_hours = m.day_hours;
        band_center_.axial_tilt_deg = m.tilt_deg;
        band_center_.day_length_hours = m.day_hours;
    }
    moon_scars(normalize(where), m);
    if (params_ != old) on_params_changed(old);
    update_fate(0.0, true);
}

void Simulation::update_fate(double dt, bool now) {
    const double t = climate_->global_annual_mean_temperature();
    const double dt_myr = dt * 1e-6;
    if (dt > 0.0) {
        fate_.impact_heat_wm2 *= std::exp(-dt / acts::kCometHeatYears);
        if (fate_.impact_heat_wm2 < 1e-3) fate_.impact_heat_wm2 = 0.0;
        // Each erupting age outgasses water for its own span, then ends;
        // ended ages stay in the list while they still show in the air.
        for (VolcanicAge &a : fate_.ages) {
            if (!a.erupting()) continue;
            const double active = std::min(dt, a.years_left);
            fate_.water_added_m += acts::kVolcanicWaterMPerMyr * active * 1e-6;
            a.years_left = std::max(0.0, a.years_left - dt);
            if (!a.erupting()) a.end_years = a.start_years + acts::kVolcanicAgeYears;
        }
        fate_.ages.erase(std::remove_if(fate_.ages.begin(), fate_.ages.end(),
                                        [&](const VolcanicAge &a) { return !a.erupting() && age_shown(a) <= 0.0; }),
                         fate_.ages.end());
        fate_.strikes.erase(std::remove_if(fate_.strikes.begin(), fate_.strikes.end(),
                                           [&](const Strike &k) { return strike_shown(k) <= 0.0; }),
                            fate_.strikes.end());
        fate_.water_lost_m += fate::water_escape_m_per_myr(t) * dt_myr;
    }
    // The sea follows the water: what comets and volcanoes added, less what
    // leaked to space and what the ice sheets now hold beyond the start.
    const double locked = ice_locked_m();
    const double share = std::max(climate_->ocean_area_share(), 0.05);
    const double target = (fate_.water_added_m - fate_.water_lost_m - (locked - fate_.ice_reference_m)) / share;
    const double change = target - fate_.sea_shift_m;
    if (std::fabs(change) >= 1.0 && (now || tick_ % 10 == 0)) {
        const double level = std::clamp(params_.ocean_level_m + change, -constants::kMaxOceanLevelM, constants::kMaxOceanLevelM);
        fate_.sea_shift_m += level - params_.ocean_level_m;
        if (level != params_.ocean_level_m) {
            params_.ocean_level_m = level;
            land_changed(now ? 0 : kGradual);
        }
    }
    read_fate();
    if (fate_reading_.stage == FateStage::Lost && fate_.lost == 0) {
        fate_.lost = static_cast<int32_t>(fate_reading_.side);
        fate_.lost_years = time_years_;
    }
}

// --- Part 2: the age of life (sim/eon.h, sim/society.h) ---------------------------------

void Simulation::bump_eon_serial() {
    static std::atomic<uint64_t> serial{0};
    eon_serial_ = ++serial;
}

void Simulation::bump_society_serial() {
    static std::atomic<uint64_t> serial{1};
    society_serial_ = serial.fetch_add(1, std::memory_order_relaxed);
}

// The whole age of life at once: the planet locks, the eons pass, and the first
// tool users appear. The same steps as going through its chapters one by one.
void Simulation::commit_world() {
    if (locked()) return;
    if (!in_ages() && !begin_ages()) return;
    advance_age(true);
}

// The end of the ages: the first tool users appear, and the planet freezes. The
// plan made at the commit (or when a chapter was last shaped) is applied to the
// planet it was made from, and the clock jumps to the species' arrival.
void Simulation::emerge() {
    restore_base();
    clear_undo();
    // What the first people's ground is checked against below.
    const std::shared_ptr<const HardshipSurvey> survey = survey_hardships(*this);
    if (!life_.present()) {
        life_.progress = 1.0;
        life_.first_life_years = ages_.first_life_years;
        life_.first_life_cell = ages_.first_life_cell;
    }
    // Oxygen joins the air (its extra pressure warms the planet a little,
    // through the same pressure broadening any gas adds).
    const int o2 = gas_index("oxygen");
    if (o2 >= 0) atmosphere_.partial_bar[o2] = ages_.oxygen_bar;
    // The eons pass: what was in the air from the acts has long settled.
    time_years_ = ages_.end_years;
    atmosphere_last_ = time_years_;
    quiet_sky();
    // The climate settles under the new air: a few whole-year steps from where
    // it stood, as when the player slows down from geological time.
    land_changed(0);
    settle();
    settle_climate(ages::kSettleSteps);
    const Orbit o = orbit();
    record_history();
    species_ = std::move(ages_.species);
    // The start assessor belongs to the planet as it was: the commit changes
    // the air a little, and its world is the society's from here on.
    start_assessor_.reset();
    ages_ = AgesState{};
    era_ = Era::Intelligence;
    // The plates freeze with the planet: their crust read once more from the
    // land as it stands, and no more reworking of it from here on.
    read_crust(tectonics_, *grid_, elevation_, params_.ocean_level_m);
    tectonics_.crust_years = tectonics_.uplift_years = time_years_;
    rebuild_tectonics();
    // The climate's normals: the locked planet's year, what "normal" means
    // to the people from here on (half floats, as saved).
    {
        FineClimate f;
        climate_->downscale(elevation_, params_.ocean_level_m, f);
        normal_temp_.resize(f.annual_temperature_c.size());
        normal_rain_.resize(f.annual_precipitation_mm.size());
        for (size_t c = 0; c < normal_temp_.size(); ++c) {
            normal_temp_[c] = float_to_half(f.annual_temperature_c[c]);
            normal_rain_[c] = float_to_half(std::max(0.0f, f.annual_precipitation_mm[c]));
        }
    }
    // Part 2 begins at the homeland's next spring, less than a year after the
    // film ends: the people's first year, and the player's first rain, has its
    // whole growing season ahead, whatever moment the world was committed at.
    const double last_spring = homeland_spring(time_years_);
    if (last_spring < time_years_) time_years_ = last_spring + o.year_years();
    species_.emerged_years = time_years_;
    // The planet freezes here: the climate keeps this state, and its seasons
    // play back from a year recorded now (decision 1).
    climate_->freeze(species_.emerged_years, drivers(o));
    make_storms();
    society_ = Society{};
    society_.ore_rule = static_cast<uint8_t>(std::clamp(config_.ore_rule, 0, 2));
    society_.sea_level_m = params_.ocean_level_m;
    // The natural endowment the player gave the planet: the resource editor's own edits, from before anyone was there.
    society_.play.edits = endowment_edits(craft_, *grid_, elevation_, params_.ocean_level_m, params_.radius_km, society_.play.next_edit);
    society_.play.next_edit += static_cast<int32_t>(society_.play.edits.size());
    build_society_world();
    // The floor was checked against the planet before the commit; the eons
    // warm the air a little, so check the people's own world once more, and
    // in the rare case the place just failed, begin at the nearest that passes.
    {
        StartAssessor real(society_world_, survey);
        if (!real.passes(species_.origin_cell)) {
            const int near = real.nearest_valid(species_.origin_cell);
            if (near >= 0) {
                const Vec3 was = species_.origin;
                const std::string was_kind = species_.start_kind;
                species_.origin_cell = near;
                species_.origin = grid_->center(near);
                const StartReading moved = real.read(species_.origin);
                species_.start_difficulty = moved.area.difficulty;
                species_.start_kind = moved.kind;
                // Say so plainly: the choice the player made, and why they do not begin exactly there.
                for (Circumstance &c : species_.circumstances) {
                    if (c.id != "start" || !species_.start_chosen) continue;
                    char km[32];
                    std::snprintf(km, sizeof km, "%.0f", angle_between(was, species_.origin) * params_.radius_km);
                    c.text = "You chose the " + was_kind + " at " + place_text(was) + ". The eons moved the rain and the rivers, and"
                             " that ground no longer held enough food and water for a first band, so the first people begin"
                             " at the nearest ground that does, " + std::string(km) + " km away: the " + species_.start_kind + " at " +
                             place_text(species_.origin) + ". You will not choose again.";
                    c.advantage = species_.start_difficulty < start::kHardStart;
                }
                build_society_world();
            }
        }
    }
    // Part 2 counts the planet's years from here (decision 4): the society's
    // clock starts at zero at the homeland's spring, a year of four seasons.
    era_years_ = 0.0;
    begin_society(society_, society_world_, species_, 0.0, 1.0, 0.0);
    wonders::arise(society_.wonders, society_world_, eon_, time_years_);  // before the animals, some of which live nowhere else
    society_world_.set_wonders(society_.wonders);
    populate_wildlife(true);
    {
        // Legendary beasts: what the eons made, out of the final planet (stepping through the ages and
        // skipping them give the same).
        double air = 0.0;
        for (const double bar : atmosphere_.partial_bar) air += bar;
        legends::live_through_the_ages(society_.legends, society_world_, society_world_.habitats().homes(society_world_), eon_, climate_->coarse(), time_years_, physics().gravity_ms2 / 9.80665, air);
    }
    refuge_ = living::find_refuge(society_, society_world_);
    glacial_kind_ = glacial_from_ = glacial_to_ = glacial_shelf_ = -1;
    const auto connections = glacial_connections(*grid_, elevation_, params_.ocean_level_m, 120.0);
    double best_glacial_distance = 1e30;
    for (const auto &bridge : connections) {
        for (int direction = 0; direction < 2; ++direction) {
            const int from = direction ? bridge.to : bridge.from;
            const int to = direction ? bridge.from : bridge.to;
            for (int kind = living::kFirstAnimal; kind <= living::kColdHerd; ++kind) {
                if (!(society_.living.wild[from] & living::bit(kind)) ||
                    (society_.living.wild[to] & living::bit(kind)) ||
                    living::fit_at(society_world_, kind, to) < living::kWildFit) continue;
                const double distance = society_world_.distance_km(species_.origin_cell, to);
                if (distance >= best_glacial_distance) continue;
                best_glacial_distance = distance;
                glacial_kind_ = kind;
                glacial_from_ = from;
                glacial_to_ = to;
                glacial_shelf_ = bridge.shelf;
            }
        }
    }
    // Use an existing wild herd, never the lineage the player can add.
    double nearest = 1e30;
    for (int i = 0; i < static_cast<int>(society_.living.ranges.size()); ++i) {
        const auto &range = society_.living.ranges[i];
        if (!living::is_animal(range.kind)) continue;
        const double distance = society_world_.distance_km(species_.origin_cell, range.cell);
        if (distance < nearest) {
            nearest = distance;
            herd_range_ = i;
        }
    }
    speed_index_ = society::kSeasonSpeed;  // give the opening's seasonal changes time on screen
    paused_ = true;
    bump_eon_serial();
    bump_society_serial();
    update_life(0.0);
    read_fate();
    show_season();
}

bool Simulation::has_chosen_start() const {
    if (locked()) return species_.start_chosen;
    for (auto it = log_.rbegin(); it != log_.rend(); ++it)
        if (it->command.type == CommandType::ChooseStart) return true;
    return false;
}

Vec3 Simulation::chosen_start() const {
    if (locked()) return species_.origin;
    for (auto it = log_.rbegin(); it != log_.rend(); ++it)
        if (it->command.type == CommandType::ChooseStart) return normalize(it->command.brush.center);
    return Vec3{0.0, 0.0, 1.0};
}

// The land as the opening would meet it, for this planet state: built once,
// then reused until the terrain, the hardship edits or the clock change it.
std::shared_ptr<StartAssessor> Simulation::start_assessor() const {
    uint64_t time_bits = 0;
    static_assert(sizeof(time_bits) == sizeof(time_years_));
    std::memcpy(&time_bits, &time_years_, sizeof(time_bits));
    const uint64_t key[3] = {terrain_serial_, hardship_edit_, time_bits};
    if (!start_assessor_ || std::memcmp(key, start_assessor_key_, sizeof(key)) != 0) {
        start_assessor_ = std::make_shared<StartAssessor>(*this, survey_hardships(*this));
        std::memcpy(start_assessor_key_, key, sizeof(key));
    }
    return start_assessor_;
}

// The last time the homeland's spring began, at or before `now`: the
// people's calendar runs from it, so their harvest falls at the end of the
// homeland's summer. With no tilt there are no seasons, and it is now.
double Simulation::homeland_spring(double now) const {
    const Orbit o = orbit();
    const bool north = species_.origin.z >= 0.0;
    const double year = o.year_years();
    const int steps = 720;
    double prev = o.at(now).declination;
    for (int i = 1; i <= steps; ++i) {
        const double t = now - year * i / steps;
        const double d = o.at(t).declination;
        // Going forward in time from t to the later sample: the sun crosses
        // into the homeland's hemisphere.
        if (north ? (d < 0.0 && prev >= 0.0) : (d > 0.0 && prev <= 0.0)) return t + year / (2.0 * steps);
        prev = d;
    }
    return now;
}

void Simulation::build_society_world() {
    pass_sites_key_.clear();  // (another world, or this one with other water)
    society_view_ = SocietyView{};  // derived from the world being rebuilt
    society_world_.build(grid_, elevation_, society_.sea_level_m, params_.radius_km, config_.seed, normal_temp_,
                         normal_rain_, species_.origin, with_guides(craft_.guides, elevation_, society_.diversions),
                         revealed_cells(society_));
    society_world_.set_ore_rule(society_.ore_rule);
    {
        const std::vector<float> &east = climate_->climatological_wind_east(), &north = climate_->climatological_wind_north();
        std::vector<float> speed(std::min(east.size(), north.size()));
        for (size_t i = 0; i < speed.size(); ++i) speed[i] = std::hypot(east[i], north[i]);
        society_world_.set_winds(HexGrid::get(climate_->coarse().level()), std::move(speed));
    }
    // Restless Ground: the ground the frozen plates made (built once per planet state).
    if (!ground_ || ground_serial_ != tectonic_serial_ || ground_grid_ != grid_generation_) {
        ground_ = build_ground_map(*tect_field_, *grid_, &craft_);
        ground_serial_ = tectonic_serial_;
        ground_grid_ = grid_generation_;
    }
    society_world_.set_ground(ground_, society_.ground_marks);
    society_world_.set_overburden(society_);
    society_world_.set_names(society_.names);
    society_world_.set_sources(source_edits(society_));  // the resource editor's forests, deposits, salt and fish
    {
        // Capabilities You Can See: the roads peoples built speed travel over their cells.
        std::vector<int32_t> roads;
        roads.reserve(society_.roads.size());
        for (const Society::Road &r : society_.roads) roads.push_back(r.cell);
        society_world_.set_roads(roads);
    }
    society_world_.set_storms(storms_);
    society_world_.set_wonders(society_.wonders);  // Legendary biomes: the ground they hold
    sync_powers(society_, society_world_);  // Powers That Grow: great springs and passes
    living::sync_living(society_, society_world_, era_years_);  // Living Resources: the wild ranges on this world
    settle_known_land(society_, society_world_);  // planetwide: the known land's counts on this world
    legends::sync(society_, society_world_);  // where people keep away
    wildlife::sync(society_.wildlife, society_world_);  // Living ecology: what each district can carry now
}

void Simulation::populate_wildlife(bool from_its_history) {
    wildlife::History h;
    if (!eon_.survival.empty()) {
        h.survival = &eon_.survival;
        for (const Chapter &c : eon_.chapters)
            if (c.kind == ChapterKind::Pressure) h.hardship = c.detail;
    }
    h.gravity = physics().gravity_ms2 / 9.81;
    // The wild herds live where the world already has their ranges.
    std::vector<int32_t> ranges;
    for (const living::Range &r : society_.living.ranges)
        if (living::is_animal(r.kind)) ranges.insert(ranges.end(), {r.kind, r.cell, static_cast<int32_t>(std::lround(r.radius_km))});
    wildlife::assemble(society_.wildlife, society_world_, h, &ranges);
    society_.wildlife.natural = from_its_history;
    wildlife::season(society_.wildlife, society_world_, society_.season_of_year());
}

// What an act would be judged by, from the world as it stands before it (goals.cpp). Previews ask it of
// the command the player would give, so what they show is what the act is then followed by.
Watch Simulation::act_goal(const Command &c) {
    if (!locked() || !society_world_.ready()) return {};
    const Vec3 &at = c.brush.center;
    const auto of = [&](const auto &plan) { return plan_goal(plan); };
    switch (c.type) {
        case CommandType::Rain: return of(preview_weather(WeatherTool::Rain, at, c.act));
        case CommandType::ClearSkies: return of(preview_weather(WeatherTool::ClearSkies, at, c.act));
        case CommandType::Climate: return of(preview_weather(static_cast<WeatherTool>(c.speed_index), at, c.act));
        case CommandType::MoveRiver: return of(plan_river(normalize(at)));
        case CommandType::ShapeLand:
            return of(plan_shape(at, c.brush.kind != BrushKind::Lower, c.brush.strength,
                                 std::clamp(static_cast<int>(c.brush.radius_km), 0, ground::kBroadRings)));
        case CommandType::RevealSalt: return of(plan_reveal(at));
        case CommandType::EaseGround: return of(plan_ease(at));
        case CommandType::Power: return of(plan_power(c.act, at, c.flag));
        case CommandType::EditResource:
            return of(plan_resource(c.act, c.speed_index, c.flag, at, static_cast<int>(c.brush.radius_km), c.brush.strength,
                                    c.text.empty() ? -1 : std::atoi(c.text.c_str())));
        case CommandType::Inspire: return goal_of_inspiration(society_, society_world_, c.act, c.speed_index, era_years_);
        case CommandType::PeaceCouncil: return goal_of_council(society_, society_world_, c.act, era_years_);
        default: return {};
    }
}

EasePlan Simulation::plan_ease(const Vec3 &where) {
    if (!locked() || !society_world_.ready()) return EasePlan{};
    return societas::plan_ease(society_, society_world_, normalize(where), era_years_);
}

void Simulation::ease_ground(const Vec3 &where) {
    if (!locked() || !society_world_.ready()) return;
    const EasePlan plan = societas::plan_ease(society_, society_world_, normalize(where), era_years_);
    if (!societas::ease_ground(society_, society_world_, species_, plan, era_years_)) return;
    land_shaped(society_, society_world_, species_, era_years_);  // the outlooks, with the cold year gone
    bump_eon_serial();
}

PowerPlan Simulation::plan_power(int tool, const Vec3 &where, bool open) {
    if (!locked() || !society_world_.ready()) return PowerPlan{};
    return societas::plan_power(society_, society_world_, tool, normalize(where), open, era_years_);
}

void Simulation::use_power(int tool, const Vec3 &where, bool open) {
    if (!locked() || !society_world_.ready()) return;
    const PowerPlan plan = societas::plan_power(society_, society_world_, tool, normalize(where), open, era_years_);
    if (!societas::use_power(society_, society_world_, species_, plan, era_years_)) return;
    if (tool == powers::kSpringTool) {
        build_society_world();  // the drainage again, with the spring's water
        refresh_trade_geography(society_, society_world_, species_, era_years_);
        societas::land_shaped(society_, society_world_, species_, era_years_);
    } else if (tool == powers::kSpreadTool) {
        living::sync_living(society_, society_world_, era_years_);  // the new wild range
        society_view_ = SocietyView{};
    } else if (tool == powers::kPassTool) {
        sync_powers(society_, society_world_);
        cut_pass(society_.passes.back());
        society_view_ = SocietyView{};
        refresh_trade_geography(society_, society_world_, species_, era_years_);
    } else {
        refresh_outlooks(society_, society_world_, species_, era_years_);
    }
    bump_eon_serial();
}

std::vector<GroundSight> Simulation::ground_sights() const {
    if (!locked() || !society_world_.ready()) return {};
    return societas::ground_sights(society_, society_world_, era_years_, society_.known_km + upheaval::kSightMarginKm);
}

void Simulation::wind_at(const Vec3 &where, double &east, double &north) const {
    // The climatological winds frozen at the commit: an echo falls where the
    // year's prevailing wind carries it, whatever the season or the speed.
    const int c = climate_->coarse().cell_at(where);
    east = climate_->climatological_wind_east()[c];
    north = climate_->climatological_wind_north()[c];
}

double Simulation::slow_day_earth_days() const {
    const Orbit o = orbit();
    const double day = o.solar_day_years() * constants::kDaysPerYear;
    if (!std::isfinite(day) || day <= 0.0) return 1.0;
    // A week (7 days) must stay under a season (a quarter of the year).
    return std::min(day, o.year_days() / 40.0);
}

double Simulation::speed_years_per_second() const {
    if (locked()) {
        // Planet years a second (decision 4): a season a second and faster are
        // the planet's seasons and years; the slower speeds are real time.
        const int i = std::clamp(speed_index_, 0, society::kLastSpeedIndex);
        if (i >= society::kSeasonSpeed) return society::kSpeeds[i];
        // A planet's second is its day over 86,400, so on a planet with a
        // 30-hour day an hour a second is 30 / 24 of Earth's.
        return society::kSpeeds[i] * (earth_units_ ? 1.0 : slow_day_earth_days()) / orbit().year_years();
    }
    return kSpeeds[std::clamp(speed_index_, 0, kSpeedCount - 1)];
}

const SocietyView &Simulation::society_view() {
    if (locked() && society_world_.ready()) build_society_view(society_view_, society_, society_world_, era_years_);
    return society_view_;
}

ToolPreview Simulation::preview_weather(WeatherTool tool, const Vec3 &where, int turn) {
    if (!locked() || !society_world_.ready()) return ToolPreview{};
    double east = 0.0, north = 0.0;
    wind_at(where, east, north);
    return societas::preview_weather(society_, society_world_, species_, tool, where, era_years_, east, north, turn);
}

namespace {
// A name as the player typed it: printable, trimmed, at most 40 bytes (whole characters).
std::string clean_name(const std::string &raw) {
    std::string name;
    for (char ch : raw)
        if (static_cast<unsigned char>(ch) >= 32 && ch != 127) name += ch;
    const size_t b = name.find_first_not_of(' '), e = name.find_last_not_of(' ');
    name = b == std::string::npos ? std::string() : name.substr(b, e - b + 1);
    if (name.size() > 40) {
        name.resize(40);
        while (!name.empty() && (static_cast<unsigned char>(name.back()) & 0xC0) == 0x80) name.pop_back();
        if (!name.empty() && static_cast<unsigned char>(name.back()) >= 0xC0) name.pop_back();
    }
    return name;
}
}  // namespace

RiverPlan Simulation::plan_river(const Vec3 &where) {
    if (!locked() || !society_world_.ready()) return RiverPlan{};
    return societas::plan_river(society_, society_world_, where);
}

void Simulation::move_river(const Vec3 &where) {
    if (!locked() || !society_world_.ready()) return;
    const RiverPlan plan = societas::plan_river(society_, society_world_, normalize(where));
    if (!societas::move_river(society_, society_world_, species_, plan, era_years_)) return;
    build_society_world();  // the drainage again, with the new course
    refresh_trade_geography(society_, society_world_, species_, era_years_);
    societas::river_moved(society_, society_world_, species_, era_years_);
    bump_eon_serial();
}

ShapePlan Simulation::plan_shape(const Vec3 &where, bool raise, double step_m, int rings) {
    if (!locked() || !society_world_.ready()) return ShapePlan{};
    return societas::plan_shape(society_, society_world_, normalize(where), raise, step_m, rings);
}

std::vector<int32_t> Simulation::settlement_levels() {
    std::vector<int32_t> out;
    out.reserve(society_.groups.size());
    for (const Group &g : society_.groups)
        out.push_back(static_cast<int32_t>(settlement_level(g, society_world_.land(g.cell), era_years_)));
    return out;
}

std::vector<float> Simulation::ordinary_foods() {
    std::vector<float> out;
    out.reserve(society_.groups.size());
    for (const Group &g : society_.groups)
        out.push_back(static_cast<float>(ordinary_food(society_world_, g)));
    return out;
}

std::vector<int32_t> Simulation::settlement_footprints() const {
    std::vector<int32_t> out;
    for (size_t i = 0; i < society_.groups.size(); ++i)
        for (const int32_t c : society_.groups[i].extent) {
            out.push_back(static_cast<int32_t>(i));
            out.push_back(c);
        }
    return out;
}

std::vector<PeopleLook> Simulation::people_looks() {
    if (!society_world_.ready()) return {};
    return societas::people_looks(society_, society_world_, era_years_);
}

const std::vector<int32_t> &Simulation::reveal_candidates() {
    const std::string key = std::to_string(society_.deposits.size()) + "|" + std::to_string(society_.next_land_edit) + "|" +
                            std::to_string(static_cast<int>(society_.known_km / 25.0)) + "|" + std::to_string(society_.groups.size()) + "|" +
                            std::to_string(society_.known_count);
    if (key != reveal_key_) {
        reveal_key_ = key;
        reveal_cells_ = locked() ? societas::reveal_candidates(society_, society_world_, society_.known_km) : std::vector<int32_t>{};
    }
    return reveal_cells_;
}

const std::vector<PassSite> &Simulation::pass_candidates(const Vec3 &where) {
    if (!locked() || !society_world_.ready()) {
        pass_sites_.clear();
        pass_sites_key_.clear();
        return pass_sites_;
    }
    // Ways change slowly: once a year, and at once with the ground or a pass.
    const std::string key = std::to_string(society_.season / people::kSeasons) + "|" + std::to_string(land_serial());
    if (key != pass_sites_key_ || angle_between(where, pass_sites_at_) * params_.radius_km > 0.35 * powers::kPassViewKm) {
        pass_sites_key_ = key;
        pass_sites_at_ = where;
        pass_sites_ = pass_sites(society_, society_world_, where, 8);
    }
    return pass_sites_;
}

void Simulation::cut_pass(const Pass &pass) {
    // It keeps off the rivers, whose beds are drawn from the ground at their districts, and off people's homes.
    struct Way {
        Vec3 a, b;
    };
    std::vector<Way> rivers;
    std::vector<Vec3> homes;
    const Drainage &drain = society_world_.drainage();
    const Vec3 at = grid_->center(pass.cell);
    const double near = 5.0 * cell_spacing_km(*grid_, params_.radius_km);
    std::vector<int32_t> around{pass.cell};
    for (size_t i = 0; i < around.size(); ++i)
        for (int e = grid_->neighbor_begin(around[i]); e < grid_->neighbor_end(around[i]); ++e) {
            const int32_t k = grid_->neighbor(e);
            if (angle_between(at, grid_->center(k)) * params_.radius_km < near && std::find(around.begin(), around.end(), k) == around.end())
                around.push_back(k);
        }
    if (drain.built())
        for (const int32_t c : around)
            if (drain.river(c) && drain.receiver[c] >= 0) rivers.push_back({grid_->center(c), grid_->center(drain.receiver[c])});
    for (const Group &g : society_.groups)
        if (angle_between(at, grid_->center(g.cell)) * params_.radius_km < near) homes.push_back(grid_->center(g.cell));
    const double R = params_.radius_km;
    const auto room = [&](const Vec3 &d) {
        double river_km = 1e9, home_km = 1e9;
        for (const Way &w : rivers) {
            const Vec3 step = w.b - w.a;
            const double t = std::clamp(dot(d - w.a, step) / std::max(dot(step, step), 1e-18), 0.0, 1.0);
            river_km = std::min(river_km, length(d - (w.a + step * t)) * R);
        }
        for (const Vec3 &h : homes) home_km = std::min(home_km, length(d - h) * R);
        return std::clamp((river_km - 1.2) / 2.8, 0.08, 1.0) * std::clamp((home_km - 4.0) / 5.0, 0.0, 1.0);
    };
    auto fine = std::make_shared<FineRelief>(*craft_.fine);
    shape_pass(*grid_, R, elevation_, *fine, params_.ocean_level_m, config_.seed, relief(), pass, room);
    craft_.fine = std::move(fine);
    ++craft_serial_;
}

RevealPlan Simulation::plan_reveal(const Vec3 &where) {
    if (!locked() || !society_world_.ready()) return RevealPlan{};
    return societas::plan_reveal(society_, society_world_, normalize(where));
}

// Sprint 10: the land brush. The plan is worked out again here, so what is
// paid for is what the land allows now, not what a preview saw.
void Simulation::shape_land(const Vec3 &where, bool raise, double step_m, int rings) {
    if (!locked() || !society_world_.ready()) return;
    const ShapePlan plan = societas::plan_shape(society_, society_world_, normalize(where), raise, step_m, rings);
    const std::vector<float> flow_before = society_world_.drainage().flow_km3;
    // Owner's decision 2: the rain follows the new ground. The slopes the
    // change can touch are its districts and their neighbours.
    std::vector<int32_t> slopes;
    for (const int32_t c : plan.cells) {
        slopes.push_back(c);
        for (int e = grid_->neighbor_begin(c); e < grid_->neighbor_end(c); ++e) slopes.push_back(grid_->neighbor(e));
    }
    std::sort(slopes.begin(), slopes.end());
    slopes.erase(std::unique(slopes.begin(), slopes.end()), slopes.end());
    std::vector<double> oro_before(slopes.size());
    for (size_t i = 0; i < slopes.size(); ++i) oro_before[i] = climate_->year_orographic_factor(slopes[i]);
    if (!societas::shape_land(society_, society_world_, species_, plan, elevation_, normal_temp_, era_years_)) return;
    // The climate's own picture of the land follows too, as it would after a load.
    land_changed(kGradual);
    settle();
    reshape_rain(slopes, oro_before);
    remake_storms();  // the storms now strike people, so a world that went on and one loaded must have the same
    build_society_world();  // the drainage, the yields and the travel costs on the new ground
    refresh_trade_geography(society_, society_world_, species_, era_years_);
    societas::land_shaped(society_, society_world_, species_, era_years_, &flow_before);
    bump_eon_serial();
}

// Owner's decision 2 (Dec 6, 2026): raising or cutting ground changes the
// local rain the way a ridge would, worked out from the frozen year's winds.
// Each slope's rain moves with the factor the downscale gives it (wetter
// windward, drier lee: climate.h, year_orographic_factor). The water a
// windward slope newly wrings from the air is missing downwind: a rain
// shadow over the next few districts along the wind, the nearest losing most.
void Simulation::reshape_rain(const std::vector<int32_t> &slopes, const std::vector<double> &oro_before) {
    constexpr int kShadowSteps = 4;
    constexpr double kShadowShare[kShadowSteps] = {0.4, 0.3, 0.2, 0.1};
    constexpr double kDriestShare = 0.35;  // the downscale's own floor on a slope's factor
    const double sea = society_.sea_level_m;
    const double r2 = params_.radius_km * params_.radius_km;
    auto rain_at = [&](int c) { return static_cast<double>(half_to_float(normal_rain_[c])); };
    auto set_rain = [&](int c, double mm) { normal_rain_[c] = float_to_half(static_cast<float>(std::max(0.0, mm))); };
    std::vector<std::pair<int32_t, double>> wrung;  // a windward slope and the water it took (km2 mm)
    for (size_t i = 0; i < slopes.size(); ++i) {
        const int c = slopes[i];
        if (elevation_[c] <= sea || oro_before[i] <= 0.0) continue;
        const double before = rain_at(c);
        const double after = before * climate_->year_orographic_factor(c) / oro_before[i];
        set_rain(c, after);
        if (after > before) wrung.push_back({c, (after - before) * grid_->area(c) * r2});
    }
    for (const auto &[from, water] : wrung) {
        double east = 0.0, north = 0.0;
        climate_->year_wind_at(from, east, north);
        const double speed = std::hypot(east, north);
        if (speed < 1e-6) continue;
        int at = from;
        for (int k = 0; k < kShadowSteps; ++k) {
            // The neighbour most nearly downwind.
            int next = -1;
            double best = 0.0;
            for (int e = grid_->neighbor_begin(at); e < grid_->neighbor_end(at); ++e) {
                const double along = (grid_->neighbor_dir_east(e) * east + grid_->neighbor_dir_north(e) * north) / speed;
                if (along > best) {
                    best = along;
                    next = grid_->neighbor(e);
                }
            }
            if (next < 0 || elevation_[next] <= sea) break;
            const double rain = rain_at(next);
            const double loss = std::min(water * kShadowShare[k] / (grid_->area(next) * r2), rain * (1.0 - kDriestShare));
            set_rain(next, rain - loss);
            at = next;
        }
    }
}

void Simulation::reveal_salt(const Vec3 &where) {
    if (!locked() || !society_world_.ready()) return;
    const RevealPlan plan = societas::plan_reveal(society_, society_world_, normalize(where));
    if (!societas::reveal_salt(society_, society_world_, species_, plan, era_years_)) return;
    // The yields know the salt; the ground and its drainage didn't move.
    society_view_ = SocietyView{};
    society_world_.set_salt(revealed_cells(society_));
    societas::land_shaped(society_, society_world_, species_, era_years_);
    bump_eon_serial();
}

// --- Restless Ground: the plates (tectonics/tectonics.h) ---------------------------------

void Simulation::rebuild_tectonics() {
    static std::atomic<uint64_t> serial{0};
    tectonic_serial_ = ++serial;
    tect_field_ = std::make_shared<const TectonicField>(derive_field(tectonics_, params_.radius_km, config_.seed));
    tect_view_ = std::make_shared<const TectonicState>(tectonics_);
    uplift_ = locked() ? UpliftMap{} : build_uplift(*tect_field_, *grid_, config_.seed);
}

// The crust follows the land the player shaped: a continent raised from the
// sea meets an ocean plate as a margin, not an island arc.
void Simulation::crust_follows() {
    if (locked() || !tectonics_.valid()) return;
    const std::vector<uint8_t> before = tectonics_.continental;
    read_crust(tectonics_, *grid_, elevation_, params_.ocean_level_m);
    if (tectonics_.continental != before) rebuild_tectonics();
}

void Simulation::edit_plates(const Command &c) {
    plate_refusal_.clear();
    if (locked()) return;
    TectonicState next = tectonics_;
    bool ok = false;
    switch (static_cast<PlateEdit>(c.act)) {
        case PlateEdit::Push:
            ok = push_plate(next, c.brush.from, c.brush.center, c.brush.strength, params_.radius_km, plate_refusal_);
            break;
        case PlateEdit::Split:
            ok = split_plate(next, c.brush.from, c.brush.center, params_.radius_km, plate_refusal_);
            break;
        case PlateEdit::Rift:
        case PlateEdit::Range: {
            // Cut the starting plate, then push both sides across the seam in opposite directions.
            // Work on the copy so even a failed second push leaves no cut.
            const Vec3 a = c.brush.from, b = c.brush.center;
            if (!split_plate(next, a, b, params_.radius_km, plate_refusal_)) break;
            const auto g = HexGrid::get(next.level);
            const int original = tectonics_.plate[g->cell_at(a)];
            const int added = static_cast<int>(next.plates.size()) - 1;
            const Vec3 mid = normalize(a + b), normal = normalize(cross(a, b));
            auto push_side = [&](int plate, Vec3 toward) {
                int nearest = -1;
                for (int i = 0; i < g->cell_count(); ++i)
                    if (next.plate[i] == plate && (nearest < 0 || dot(mid, g->center(i)) > dot(mid, g->center(nearest))))
                        nearest = i;
                const Vec3 at = g->center(nearest);
                return push_plate(next, at, at + toward, c.brush.strength, params_.radius_km, plate_refusal_);
            };
            const double sign = c.act == static_cast<int>(PlateEdit::Range) ? 1.0 : -1.0;
            ok = push_side(original, normal * sign) && push_side(added, normal * -sign);
            break;
        }
        case PlateEdit::Weld:
            ok = weld_plates(next, c.brush.center, plate_refusal_);
            break;
        case PlateEdit::Hotspot:
            ok = toggle_hotspot(next, c.brush.center, params_.radius_km, plate_refusal_);
            break;
    }
    if (!ok) return;
    UndoStep step;
    step.plates = true;
    step.plates_before = std::move(tectonics_);
    step.plates_after = next;
    tectonics_ = std::move(next);
    ++hardship_edit_;
    push_undo(std::move(step));
    rebuild_tectonics();
}

// Part 1, while time runs: the boundaries pull the land toward the shapes
// they build, in steps of at least kStepYears (so a slow clock still adds
// up), and every kCrustYears the crust is read again from the land.
void Simulation::step_tectonics() {
    if (locked() || !tectonics_.valid()) return;
    const double since = time_years_ - tectonics_.uplift_years;
    if (since >= tectonics::kStepYears) {
        const ReliefLimits lim = relief();
        if (apply_uplift(uplift_, elevation_, params_.ocean_level_m, since, -lim.max_depth_m, lim.max_height_m) > 0)
            land_changed(kGradual);
        tectonics_.uplift_years = time_years_;
    } else if (since < 0.0) {
        tectonics_.uplift_years = time_years_;
    }
    if (time_years_ - tectonics_.crust_years >= tectonics::kCrustYears) {
        tectonics_.crust_years = time_years_;
        crust_follows();
    }
}

void Simulation::rename_people(int32_t id, const std::string &raw) {
    if (!locked()) return;
    People *p = society_.people_of(id);
    if (!p) return;
    const std::string name = clean_name(raw);
    if (name.empty() || name == p->name) return;
    const std::string before = people_label(society_, species_, id);
    p->name = name;
    p->renamed = true;
    RecordEntry entry;
    entry.years = era_years_;
    entry.kind = RecordKind::Named;
    entry.title = "Renamed";
    entry.text = "You call " + before + " the " + name + ".";
    entry.people = id;
    society_.add(entry);
}

void Simulation::rename(NameKind kind, int32_t id, const Vec3 &where, const std::string &raw) {
    if (!locked() || !society_world_.ready()) return;
    const std::string name = clean_name(raw);
    if (name.empty()) return;
    RecordEntry entry;
    entry.years = era_years_;
    entry.kind = RecordKind::Named;
    entry.title = "Renamed";
    std::string before;
    switch (kind) {
        case NameKind::Place: {
            Group *g = society_.group(id);
            if (!g || name == g->name) return;
            before = g->name.empty() ? g->place : g->name;
            g->name = name;
            society_.names.keep(name);
            g->renamed = true;
            entry.people = g->people;
            entry.has_place = true;
            entry.place = grid_->center(g->cell);
            break;
        }
        case NameKind::Region: {
            if (!std::isfinite(where.x) || !std::isfinite(where.y) || !std::isfinite(where.z) || length(where) < 1e-9) return;
            const int32_t region = region_at(where);
            before = region_name(config_.seed, where, &society_.names);
            if (name == before) return;
            society_.names.regions[region] = name;
            // The places of the region take the new name; what was written before keeps the old.
            for (Group &g : society_.groups)
                if (region_at(grid_->center(g.cell)) == region) {
                    const size_t at = g.place.rfind(before);
                    if (at != std::string::npos) g.place.replace(at, before.size(), name);
                }
            entry.has_place = true;
            entry.place = normalize(where);
            break;
        }
        case NameKind::Volcano:
        case NameKind::Fault: {
            const GroundMap *g = ground();
            const bool volcano = kind == NameKind::Volcano;
            if (!g || id < 0 || id >= static_cast<int32_t>(volcano ? g->volcanoes.size() : g->faults.size())) return;
            const UpheavalKind uk = volcano ? UpheavalKind::Eruption : UpheavalKind::Quake;
            before = feature_name(*g, config_.seed, uk, id, &society_.names);
            if (name == before) return;
            society_.names.features[NameBook::feature_key(static_cast<int32_t>(uk), id)] = name;
            entry.has_place = true;
            entry.place = g->where(uk, id);
            break;
        }
        case NameKind::Person: {
            if (id < 0 || id >= static_cast<int32_t>(society_.lives.size())) return;
            GreatPerson &p = society_.lives[static_cast<size_t>(id)];
            if (name == p.name) return;
            before = p.name;
            p.name = name;
            society_.names.lives[id] = name;
            entry.has_place = true;
            entry.place = grid_->center(p.cell);
            break;
        }
    }
    society_world_.set_names(society_.names);
    entry.text = "You call " + before + " " + name + ".";
    society_.add(entry);
}

void Simulation::name_species(const std::string &raw) {
    if (!locked()) return;
    // Trim, keep printable text, at most 40 bytes.
    std::string name;
    for (char ch : raw)
        if (static_cast<unsigned char>(ch) >= 32 && ch != 127) name += ch;
    const size_t b = name.find_first_not_of(' '), e = name.find_last_not_of(' ');
    name = b == std::string::npos ? std::string() : name.substr(b, e - b + 1);
    if (name.size() > 40) {
        name.resize(40);
        while (!name.empty() && (static_cast<unsigned char>(name.back()) & 0xC0) == 0x80) name.pop_back();
        if (!name.empty() && static_cast<unsigned char>(name.back()) >= 0xC0) name.pop_back();
    }
    if (name.empty() || name == species_.name) return;
    const bool first = species_.name.empty();
    species_.name = name;
    RecordEntry entry;
    entry.years = era_years_;
    entry.kind = RecordKind::Named;
    entry.title = first ? "Named" : "Renamed";
    entry.text = "You call them the " + name + ".";
    society_.add(entry);
}

void Simulation::cast_weather(WeatherTool tool, const Vec3 &where, int turn) {
    if (!locked()) return;
    double east = 0.0, north = 0.0;
    wind_at(where, east, north);
    if (societas::cast_weather(society_, society_world_, species_, tool, normalize(where), era_years_, east, north, turn))
        bump_eon_serial();
}

void Simulation::set_diagnostic_aggregate_view(const Vec3 &where, double reach_rad) {
    const double reach_km = society_world_.ready() ? std::max(0.0, reach_rad) * society_world_.radius_km() : 0.0;
    aggregates::set_view(society_, society_world_, true, where, reach_km);
}

// The society lives season by season (sim/society.h); it may ask time to
// stop or slow for what happened.
void Simulation::update_society() {
    const size_t events = society_.events.size();
    const double known = society_.known_km;
    const int32_t known_cells = society_.known_count;
    const int64_t season = society_.season;
    ClockRequest req = advance_society(society_, society_world_, species_, era_years_);
    if (society_.play.jump.running()) {
        // The jump does not stop for news: the seasons a pause held back run now, and the
        // report tells what happened.
        int guard = 0;
        while (era_years_ >= society_.season_end_years() && guard++ < 64) {
            const ClockRequest more = advance_society(society_, society_world_, species_, era_years_);
            req.slow = req.slow || more.slow;
        }
        req.pause = false;
        req.slow = false;
    }
    if (req.pause) {
        paused_ = true;
        // The society stopped at the season that asked; a fast tick may have
        // carried the clock past it. Time stops where the society did, so an
        // answer cast now lands in the season the warning was about. Nothing
        // else stepped in this tick (the planet is frozen), so nothing runs
        // ahead of the clock.
        if (era_years_ > society_.season_start_years) {
            era_years_ = society_.season_start_years;
            time_years_ = species_.emerged_years + era_years_ * orbit().year_years();
        }
        // (The news that stops time is of this very moment; Carry the flame stops it without any.)
        if (req.result >= 0) {
            std::string why = "What you did was judged";
            for (const Watch &w : society_.play.watches)
                if (w.record == req.result) why = "\"" + w.what + "\" " + verdict_words(w);
            stopped(StopCause::Result, std::move(why), req.result);
        } else if (society_.interrupt.paused && society_.interrupt.years == society_.season_start_years) {
            stopped(StopCause::News, society_.interrupt.text);
        } else if (req.step) {
            stopped(StopCause::Step, "The season you asked for has passed");
        } else {
            stopped(StopCause::Decision, req.why);
        }
    }
    if (playtest_.run_to_years >= 0.0) req.slow = false;
    if ((req.pause || req.slow) && speed_index_ > society::kDefaultSpeed) speed_index_ = society::kDefaultSpeed;
    // The rains' clouds and the known land are drawn from the history's serial.
    if (society_.events.size() != events || society_.known_km != known || society_.known_count != known_cells) bump_eon_serial();
    if (society_.season != season || society_.events.size() != events || society_.known_km != known ||
        society_.known_count != known_cells || req.pause || req.slow) {
        bump_society_serial();
    }
}

}  // namespace societas

namespace societas {

// What the commit will do to the climate, on a copy: oxygen joins the air, and
// the climate settles under it in six whole steps. The start floor is read on
// this, so a place that passes at the picker is the place the people get.
void Simulation::settled_land_normals(std::vector<uint16_t> &temp, std::vector<uint16_t> &rain) const {
    const double end_years = time_years_ + survey_hardships(*this)->stage.years;  // the commit's clock
    Climate scratch(*climate_);
    AtmosphereState air = atmosphere_;
    const int n2 = gas_index("nitrogen"), o2 = gas_index("oxygen");
    if (n2 >= 0 && o2 >= 0) air.partial_bar[o2] = eon::kOxygenPerNitrogen * air.partial_bar[n2];
    const Orbit o = orbit();
    scratch.update_terrain(elevation_, params_, o);
    for (int i = 0; i < 6; ++i) {
        ClimateDrivers d;
        d.orbit = &o;
        d.greenhouse = compute_greenhouse(air);
        d.greenhouse.forcing_wm2 += fate::runaway_forcing_wm2(scratch.global_annual_mean_temperature());
        d.rotation_hours = o.sidereal_day_years() * constants::kHoursPerYear;
        scratch.step(end_years, 1.0e4, d, true);
    }
    const int n = grid_->cell_count();
    const double sea = params_.ocean_level_m;
    temp.assign(n, 0);
    rain.assign(n, 0);
    for (int c = 0; c < n; ++c) {
        if (elevation_[c] <= sea) continue;
        double t = 0.0, p = 0.0;
        scratch.annual_land_at(c, elevation_[c] - sea, t, p);
        temp[c] = float_to_half(static_cast<float>(t));
        rain[c] = float_to_half(static_cast<float>(std::max(0.0, p)));
    }
}

}  // namespace societas
