#include "societas/sim/simulation.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

#include "societas/terrain/brush.h"
#include "societas/util/binary_io.h"

namespace societas {

namespace {

using Clock = std::chrono::steady_clock;
double ms_since(Clock::time_point t0) { return std::chrono::duration<double, std::milli>(Clock::now() - t0).count(); }

constexpr char kSaveMagic[8] = {'S', 'O', 'C', 'I', 'E', 'T', 'A', 'S'};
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
    return r.ok();
}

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
    w.put<uint8_t>(c.flag ? 1 : 0);  // version 2
}

bool read_command(ByteReader &r, RecordedCommand &rc, uint32_t version) {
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
    if (version >= 2) r.get(flag);
    const int32_t last_type = version >= 2 ? kLastCommandType : kLastCommandTypeV1;
    if (!r.ok() || type < 0 || type > last_type || kind < 0 || kind > 2) return false;
    c.type = static_cast<CommandType>(type);
    c.brush.kind = static_cast<BrushKind>(kind);
    c.paused = paused != 0;
    c.flag = flag != 0;
    return true;
}

}  // namespace

Simulation::Simulation() = default;
Simulation::~Simulation() = default;

void Simulation::rebuild_grid(int level) {
    const auto next = HexGrid::get(level);
    // Where life began keeps its place on the sphere, not its cell number.
    if (grid_ && life_.first_life_cell >= 0 && life_.first_life_cell < grid_->cell_count())
        life_.first_life_cell = next->cell_at(grid_->center(life_.first_life_cell));
    grid_ = next;
    ++grid_generation_;
    terrain_dirty_ = true;
}

void Simulation::clear_undo() {
    undo_.clear();
    redo_.clear();
    stroke_open_ = false;
    stroke_limited_ = false;
    group_cells_.clear();
    group_before_.clear();
    group_touched_.assign(elevation_.size(), 0);
}

void Simulation::push_undo(UndoStep step) {
    undo_.push_back(std::move(step));
    if (undo_.size() > kUndoDepth) undo_.pop_front();
    redo_.clear();  // a new action ends the redo chain
}

void Simulation::brush(const BrushStroke &stroke) {
    const BrushResult r = apply_brush(*grid_, params_.radius_km, elevation_, stroke, relief());
    if (r.changed() > 0) terrain_dirty_ = true;
    const bool lone = !stroke_open_;
    if (lone) stroke_limited_ = false;
    stroke_limited_ = stroke_limited_ || r.limited;
    if (group_touched_.size() != elevation_.size()) group_touched_.assign(elevation_.size(), 0);
    // Remember each cell's height before its first change in this drag.
    for (size_t i = 0; i < r.cells.size(); ++i) {
        const int c = r.cells[i];
        if (group_touched_[c]) continue;
        group_touched_[c] = 1;
        group_cells_.push_back(c);
        group_before_.push_back(r.before[i]);
    }
    if (lone) {
        stroke_open_ = true;
        close_stroke();
    }
}

void Simulation::close_stroke() {
    if (!stroke_open_) return;
    stroke_open_ = false;
    if (group_cells_.empty()) return;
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
    push_undo(std::move(step));
}

void Simulation::restore(const UndoStep &step, bool forward) {
    if (step.terrain) {
        const std::vector<float> &values = forward ? step.after : step.before;
        for (size_t i = 0; i < step.cells.size(); ++i) elevation_[step.cells[i]] = values[i];
        terrain_dirty_ = true;
    } else {
        // Settings come back through the current limits, so undo never
        // steps outside the band either.
        const PlanetParams old = params_;
        params_ = limits().apply(forward ? step.params_after : step.params_before, band_center_).clamped();
        if (params_ != old) on_params_changed(old);
    }
}

int Simulation::pick_climate_level(int level) const {
    if (config_.climate_level >= 0) return std::min(config_.climate_level, level);
    return std::max(0, level - kClimateLevelOffset);
}

ClimateDrivers Simulation::drivers(const Orbit &orbit) const {
    ClimateDrivers d;
    d.orbit = &orbit;
    d.greenhouse = compute_greenhouse(atmosphere_);
    d.rotation_hours = orbit.sidereal_day_years() * constants::kHoursPerYear;
    return d;
}

void Simulation::rebuild_climate(bool spin_up) {
    climate_ = std::make_unique<Climate>(grid_, pick_climate_level(grid_->level()));
    const Orbit o = orbit();
    refresh_terrain_derived();
    if (spin_up) climate_->spin_up(time_years_, std::max(kSpinUpYears, 2.0 * o.year_years()), drivers(o));
}

void Simulation::refresh_terrain_derived() {
    climate_->update_terrain(elevation_, params_, orbit());
    shores_ = find_shores(climate_->mapping(), elevation_, params_.ocean_level_m, params_.radius_km);
    terrain_dirty_ = false;
}

void Simulation::update_life(double dt_years) {
    life_odds_ = assess_life(*climate_, shores_, params_.radius_km, history_, time_years_);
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
    PlanetParams params = config.use_presets ? params_for(config.presets) : config.params.clamped();
    const int level = config.grid_level >= 0 ? std::min(config.grid_level, HexGrid::kMaxLevel)
                                             : grid_level_for_radius(params.radius_km);
    const auto grid = HexGrid::get(level);

    std::vector<float> elevation;
    switch (config.start_mode) {
        case StartMode::Blank:
            generate_blank(*grid, elevation);
            break;
        case StartMode::Seeded:
            generate_seeded(*grid, config.seed, elevation);
            break;
        case StartMode::Template: {
            Heightmap map;
            if (!decode_heightmap_png(config.template_png.data(), config.template_png.size(), map, error)) return false;
            sample_template(*grid, map, elevation);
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
    ++grid_generation_;
    elevation_ = std::move(elevation);
    atmosphere_ = starting_atmosphere(params_.radius_km);
    tick_ = 0;
    time_years_ = 0.0;
    speed_index_ = kDefaultSpeedIndex;
    paused_ = false;
    atmosphere_last_ = 0.0;
    log_.clear();
    rebuild_climate(true);
    history_.clear();
    record_history();
    clear_undo();
    life_ = LifeState{};
    update_life(0.0);
    return true;
}

bool Simulation::annual_climate() const {
    return tick_dt_years() >= kAnnualClimateYearShare * orbit().year_years();
}

void Simulation::record_history() {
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
        }
        // Undo steps refer to the old body and grid: a re-formed planet starts afresh.
        clear_undo();
    }
    // Ocean level moves coasts; spin, tilt and orbit move the winds that set
    // maritime reach and currents.
    terrain_dirty_ = true;
}

void Simulation::apply(const Command &command) {
    log_.push_back({tick_, command});
    switch (command.type) {
        case CommandType::SetParams: {
            // The core enforces the tuning band (or, in developer mode, the
            // engine's ranges), so no interface can step outside it.
            close_stroke();
            const PlanetParams old = params_;
            params_ = limits().apply(merge_params(params_, command.params, command.param_mask), band_center_).clamped();
            if (params_ == old) break;
            on_params_changed(old);
            if (params_.radius_km == old.radius_km) {
                UndoStep step;
                step.params_before = old;
                step.params_after = params_;
                push_undo(std::move(step));
            }
            break;
        }
        case CommandType::BeginStroke:
            close_stroke();
            stroke_open_ = true;
            stroke_limited_ = false;
            break;
        case CommandType::EndStroke:
            close_stroke();
            break;
        case CommandType::Undo:
            close_stroke();
            if (!undo_.empty()) {
                UndoStep step = std::move(undo_.back());
                undo_.pop_back();
                restore(step, false);
                redo_.push_back(std::move(step));
            }
            break;
        case CommandType::Redo:
            close_stroke();
            if (!redo_.empty()) {
                UndoStep step = std::move(redo_.back());
                redo_.pop_back();
                restore(step, true);
                undo_.push_back(std::move(step));
            }
            break;
        case CommandType::SetDeveloperMode: {
            close_stroke();
            developer_mode_ = command.flag;
            // Closing developer mode brings the parameters back into the band.
            const PlanetParams old = params_;
            params_ = limits().apply(params_, band_center_).clamped();
            if (params_ != old) on_params_changed(old);
            break;
        }
        case CommandType::Brush:
            brush(command.brush);
            break;
        case CommandType::SetSpeed:
            speed_index_ = std::max(0, std::min(kSpeedCount - 1, command.speed_index));
            break;
        case CommandType::SetPaused:
            paused_ = command.paused;
            break;
    }
}

void Simulation::settle() {
    if (!terrain_dirty_) return;
    const auto t0 = Clock::now();
    refresh_terrain_derived();
    // New coasts change the odds at once, even while paused.
    update_life(0.0);
    layer_times_.terrain_ms = ms_since(t0);
}

void Simulation::step() {
    layer_times_ = LayerTimes{};
    settle();
    ++tick_;
    if (paused_) return;
    const double dt = tick_dt_years();
    const Orbit o = orbit();

    // Climate: runs every tick, with insolation averaged over the tick so
    // fast speeds average the seasons rather than alias them, and in its
    // annual mode when a tick spans most of a year or more.
    auto t0 = Clock::now();
    climate_->step(time_years_, dt, drivers(o), annual_climate());
    layer_times_.climate_ms = ms_since(t0);
    time_years_ += dt;

    // Atmosphere: once per simulated year (every tick at geological speeds),
    // reading the climate's annual mean with a one-step lag (3.7).
    t0 = Clock::now();
    if (time_years_ - atmosphere_last_ >= kAtmosphereIntervalYears) {
        AtmosphereInputs in;
        in.mean_temperature_c = climate_->global_annual_mean_temperature();
        in.escape_velocity_kms = physics().escape_velocity_kms;
        in.relative_sunlight = o.orbit_mean_flux() / constants::kSolarConstant;
        step_atmosphere(atmosphere_, in, time_years_ - atmosphere_last_);
        atmosphere_last_ = time_years_;
    }
    layer_times_.atmosphere_ms = ms_since(t0);
    update_life(dt);
    if (tick_ % History::kTicksPerSample == 0) record_history();
}

uint64_t Simulation::state_hash() const {
    uint64_t h = kFnvOffset;
    ByteWriter w;
    write_params(w, params_);
    w.put(tick_);
    w.put(time_years_);
    w.put(speed_index_);
    w.put<uint8_t>(paused_);
    w.put(atmosphere_last_);
    write_presets(w, presets_);
    write_params(w, band_center_);
    w.put<uint8_t>(developer_mode_ ? 1 : 0);
    w.put(life_.progress);
    w.put(life_.first_life_years);
    w.put(life_.first_life_cell);
    fnv1a(h, w.bytes().data(), w.bytes().size());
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
    return start + " · " + summarize(presets_).text;
}

std::vector<uint8_t> Simulation::save(const SaveInfo &info) const {
    ByteWriter w;
    w.put_raw(kSaveMagic, sizeof(kSaveMagic));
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
    // Clock.
    w.put(tick_);
    w.put(time_years_);
    w.put<int32_t>(speed_index_);
    w.put<uint8_t>(paused_ ? 1 : 0);
    w.put(atmosphere_last_);
    // Layer state.
    w.put_array(elevation_);
    w.put_array(atmosphere_.partial_bar);
    climate_->save(w);
    history_.save(w);
    // Presets, the tuning band and developer mode (version 2).
    write_presets(w, presets_);
    write_params(w, band_center_);
    w.put<uint8_t>(developer_mode_ ? 1 : 0);
    // First life (version 3).
    w.put(life_.progress);
    w.put(life_.first_life_years);
    w.put(life_.first_life_cell);
    // Command log.
    w.put<uint64_t>(log_.size());
    for (const auto &rc : log_) write_command(w, rc);
    return std::move(w.bytes());
}

bool Simulation::read_info(const uint8_t *data, size_t size, SaveInfo &out, std::string &error) {
    ByteReader r(data, size);
    char magic[8];
    if (!r.get_raw(magic, sizeof(magic)) || std::memcmp(magic, kSaveMagic, sizeof(magic)) != 0) {
        error = "not a Societas save file";
        return false;
    }
    if (!r.get(out.version) || out.version < 1 || out.version > kSaveVersion) {
        error = "unsupported save version " + std::to_string(out.version);
        return false;
    }
    if (out.version >= 2) {
        uint32_t header_size = 0;
        if (!r.get(header_size) || !r.get_string(out.name, 4096) || !r.get_string(out.saved_at, 256) ||
            !r.get(out.time_years) || !r.get_string(out.summary, 4096)) {
            error = "corrupt save header";
            return false;
        }
        return true;
    }
    // Version 1 has no header: its clock sits after the configuration.
    uint64_t seed = 0, tick = 0;
    int32_t mode = 0, grid_level = 0, climate_level = 0, level = 0;
    std::string template_name;
    PlanetParams params;
    r.get(seed);
    r.get(mode);
    r.get_string(template_name);
    r.get(grid_level);
    r.get(climate_level);
    read_params(r, params);
    r.get(level);
    r.get(tick);
    if (!r.get(out.time_years)) {
        error = "corrupt save header";
        return false;
    }
    out.summary = (mode == 2 ? "Template: " + template_name
                             : (mode == 0 ? std::string("Blank slate") : "Seeded world, seed " + std::to_string(seed))) +
                  " · saved by an earlier version";
    return true;
}

bool Simulation::load(const uint8_t *data, size_t size, std::string &error) {
    ByteReader r(data, size);
    char magic[8];
    uint32_t version = 0;
    if (!r.get_raw(magic, sizeof(magic)) || std::memcmp(magic, kSaveMagic, sizeof(magic)) != 0) {
        error = "not a Societas save file";
        return false;
    }
    if (!r.get(version) || version < 1 || version > kSaveVersion) {
        error = "unsupported save version " + std::to_string(version);
        return false;
    }
    if (version >= 2) {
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
    double time = 0.0, atmo_last = 0.0;
    r.get(tick);
    r.get(time);
    r.get(speed);
    r.get(paused);
    r.get(atmo_last);
    if (!r.ok() || mode < 0 || mode > 2 || level < 0 || level > HexGrid::kMaxLevel) {
        error = "corrupt save header";
        return false;
    }
    const size_t cells = static_cast<size_t>(HexGrid::cell_count_for_level(level));
    std::unique_ptr<Climate> loaded_climate;
    std::vector<float> elevation;
    std::vector<double> partial;
    if (!r.get_array(elevation, cells) || elevation.size() != cells || !r.get_array(partial, 64) ||
        partial.size() != gas_table().size()) {
        error = "corrupt save state";
        return false;
    }
    {
        // Parse the climate into a scratch object so a bad file changes nothing.
        const int clevel = climate_level >= 0 ? std::min<int>(climate_level, level) : std::max(0, level - kClimateLevelOffset);
        loaded_climate = std::make_unique<Climate>(HexGrid::get(level), clevel);
        if (!loaded_climate->load(r, version)) {
            error = "corrupt climate state";
            return false;
        }
    }
    History history;
    if (version >= 2 && !history.load(r)) {
        error = "corrupt history";
        return false;
    }
    PresetChoice presets = PresetChoice::earth_like();
    PlanetParams band_center = params.clamped();
    uint8_t developer_mode = 0;
    if (version >= 2) {
        if (!read_presets(r, presets)) {
            error = "unknown presets";
            return false;
        }
        if (!read_params(r, band_center) || !r.get(developer_mode)) {
            error = "corrupt tuning band";
            return false;
        }
        band_center = band_center.clamped();
    }
    LifeState life;
    if (version >= 3) {
        if (!r.get(life.progress) || !r.get(life.first_life_years) || !r.get(life.first_life_cell) ||
            !std::isfinite(life.progress) || life.progress < 0.0 || life.progress > 1.0 ||
            !std::isfinite(life.first_life_years) || life.first_life_cell < -1 ||
            life.first_life_cell >= static_cast<int32_t>(cells) || (life.present() && life.first_life_cell < 0)) {
            error = "corrupt life state";
            return false;
        }
    }
    uint64_t log_count = 0;
    if (!r.get(log_count) || log_count > (1u << 26)) {
        error = "corrupt command log";
        return false;
    }
    std::vector<RecordedCommand> log(static_cast<size_t>(log_count));
    for (auto &rc : log) {
        if (!read_command(r, rc, version)) {
            error = "corrupt command log";
            return false;
        }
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
    config_ = cfg;
    params_ = params.clamped();
    grid_ = HexGrid::get(level);
    ++grid_generation_;
    elevation_ = std::move(elevation);
    atmosphere_.partial_bar = std::move(partial);
    tick_ = tick;
    time_years_ = time;
    speed_index_ = std::max(0, std::min(kSpeedCount - 1, static_cast<int>(speed)));
    paused_ = paused != 0;
    atmosphere_last_ = atmo_last;
    log_ = std::move(log);
    climate_ = std::move(loaded_climate);
    refresh_terrain_derived();
    history_ = std::move(history);
    life_ = life;
    clear_undo();  // the undo history isn't saved (author's decision)
    presets_ = presets;
    band_center_ = band_center;
    developer_mode_ = developer_mode != 0;
    if (version < 2) record_history();  // version 1 kept no history: start it here
    update_life(0.0);
    return true;
}

}  // namespace societas
