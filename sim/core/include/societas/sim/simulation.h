#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "societas/atmosphere/aerosol.h"
#include "societas/atmosphere/atmosphere.h"
#include "societas/climate/climate.h"
#include "societas/climate/storms.h"
#include "societas/grid/hex_grid.h"
#include "societas/orbit/orbit.h"
#include "societas/planet/planet.h"
#include "societas/planet/presets.h"
#include "societas/sim/commands.h"
#include "societas/sim/craft.h"
#include "societas/sim/eon.h"
#include "societas/sim/ages.h"
#include "societas/sim/fate.h"
#include "societas/sim/hardships.h"
#include "societas/sim/history.h"
#include "societas/sim/life.h"
#include "societas/sim/look.h"
#include "societas/sim/play.h"
#include "societas/sim/society.h"
#include "societas/tectonics/tectonics.h"
#include "societas/terrain/terrain.h"

namespace societas {

// What a save slot lists without loading the planet: the first bytes of a
// version 2 file hold it (3.3).
struct SaveInfo {
    uint32_t version = 0;
    std::string name;        // the slot's name, from the player
    std::string saved_at;    // real date and time, from the game (the core keeps no wall clock)
    double time_years = 0.0; // simulated time
    std::string summary;     // the start and the presets, for the slot list
};

// How a new planet starts.
struct WorldConfig {
    uint64_t seed = 1;
    StartMode start_mode = StartMode::Seeded;
    std::string template_name;              // for StartMode::Template
    std::vector<uint8_t> template_png;      // heightmap bytes for StartMode::Template
    // With use_presets, the presets set the parameters and the ocean level is
    // solved from the terrain for their ocean share; `params` is ignored.
    // Without, `params` are used as given (tools, tests, old saves).
    bool use_presets = false;
    PresetChoice presets = PresetChoice::earth_like();
    PlanetParams params;
    bool developer_mode = false;  // start with the engine's full ranges open
    int grid_level = -1;     // -1: from the planet radius (2.2)
    int climate_level = -1;  // -1: grid level minus kClimateLevelOffset
    // Start with an Earth-like moon already in place, with no impact (tests
    // and tools that want a steady tilt). Players make theirs by impact.
    bool start_moon = false;
    // The runner makes the planet and then keeps its clock still, not one tick
    // run, until SimRunner::release (the formation film plays over it).
    bool hold = false;
    // How its winds and seas run (Climate::Circulation).
    int circulation = Climate::kLatestCirculation;
    // Phase 4: how mineral beds are laid (0 = legacy 155 km cubes for pre-v60 saves, 1 = geological provinces).
    int ore_rule = 2;
};

// Seconds of real time per tick and the time speeds, in simulated years per
// real second. The tick dt is fixed per speed, never measured from the wall
// clock, so a run is reproducible from its command log. The last five are
// the geological speeds (3.2), where the climate runs in its annual mode.
constexpr double kTickHz = 30.0;
constexpr int kSpeedCount = 11;
constexpr std::array<double, kSpeedCount> kSpeeds = {
    1.0 / constants::kHoursPerYear,       // 1 hour per second
    1.0 / constants::kDaysPerYear,        // 1 day per second
    7.0 / constants::kDaysPerYear,        // 1 week per second
    1.0 / 12.0,                           // 1 month per second
    1.0,                                  // 1 year per second
    10.0,                                 // 10 years per second
    100.0,                                // 100 years per second
    1e3,                                  // 1,000 years per second
    1e4,                                  // 10,000 years per second
    1e5,                                  // 100,000 years per second
    1e6,                                  // 1 million years per second
};
constexpr std::array<const char *, kSpeedCount> kSpeedNames = {
    "1 hour/s",     "1 day/s",       "1 week/s",       "1 month/s",       "1 year/s",          "10 years/s",
    "100 years/s",  "1,000 years/s", "10,000 years/s", "100,000 years/s", "1 million years/s"};
constexpr int kDefaultSpeedIndex = 3;
constexpr int kFirstGeologicalSpeed = 6;
// The climate switches to its annual mode when a tick covers at least this
// share of the planet's year: shorter steps resolve the seasons, longer ones
// would only alias them.
constexpr double kAnnualClimateYearShare = 0.5;
constexpr int kClimateLevelOffset = 2;

// What last stopped Part 2's clock, for the event trace and the interface. Not saved.
enum class StopCause : int32_t {
    None = 0,
    Asked = 1,      // the player or the interface (SetPaused)
    News = 2,       // Society::interrupt has the event
    Decision = 3,   // Carry the flame waits for a choice
    Step = 4,       // a single season or year asked for has been taken
    JumpEnded = 5,  // the generation has passed
    YearReached = 6,  // PlaytestAid::RunToYear
    Result = 7,     // RunUntil::Result: an act the player made was judged
};
struct ClockStop {
    uint64_t serial = 0;  // counts the stops of this world
    StopCause cause = StopCause::None;
    double years = -1.0;  // the era clock then
    std::string why;      // in words, for the player (empty when they asked)
    int32_t record = -1;  // Result: the act's entry in the record
};

// What became of the last edit to the land the player gave: made, or why not. Neither saved nor hashed.
struct EditReply {
    uint64_t serial = 0;  // counts the answers of this world
    bool made = false;
    std::string why;      // in words, when it was refused
};

// A playtester's hold on Part 2's clock. Tools' settings, not the world's: neither saved nor hashed.
struct Playtest {
    bool uncapped = false;
    double run_to_years = -1.0;  // the era year to stop on (-1: none)
};

// The whole simulated world: parameters, terrain, atmosphere, climate, clock
// and the command log. Single-threaded; SimRunner owns one on its thread.
class StartAssessor;

class Simulation {
public:
    Simulation();
    ~Simulation();
    Simulation(const Simulation &) = delete;
    Simulation &operator=(const Simulation &) = delete;

    // Builds a new planet. Returns false (with a message) on bad input, such
    // as an undecodable template.
    bool create(const WorldConfig &config, std::string &error);

    // Applies a command now and records it with the current tick.
    void apply(const Command &command);
    // Advances one tick: time moves by the speed's dt unless paused, and each
    // layer runs when its interval is due.
    void step();
    // Recomputes terrain-derived inputs if a command changed them. step()
    // calls it; callers that read state between steps may too.
    void settle();

    // --- State -------------------------------------------------------------
    const WorldConfig &config() const { return config_; }
    const PlanetParams &params() const { return params_; }
    // The presets the planet was made with, the parameters they set (the
    // center of the tuning band) and the limits that apply now.
    const PresetChoice &presets() const { return presets_; }
    const PlanetParams &band_center() const { return band_center_; }
    bool developer_mode() const { return developer_mode_; }
    ParamLimits limits() const { return developer_mode_ ? engine_limits() : band_limits(band_center_); }
    const HexGrid &grid() const { return *grid_; }
    std::shared_ptr<const HexGrid> grid_ptr() const { return grid_; }
    int grid_generation() const { return grid_generation_; }
    const std::vector<float> &elevation() const { return elevation_; }
    const AtmosphereState &atmosphere() const { return atmosphere_; }
    const Climate &climate() const { return *climate_; }
    // The storms this climate makes (climate/storms.h). Part 2: made with the frozen year, on the era clock.
    // Null in Part 1, where the climate is still moving and the runner makes one beside the simulation.
    const std::shared_ptr<const storms::Regime> &storms() const { return storms_; }
    // The same for Part 1, on a copy of the climate (recording its year takes a moment: any thread).
    struct StormJob {
        std::shared_ptr<Climate> climate;
        PlanetParams params;
        ClimateDrivers drivers;  // (its orbit is set by run())
        double time_years = 0.0;
        uint64_t seed = 0;
        std::shared_ptr<const storms::Regime> run();
    };
    StormJob storm_job() const;
    // Changes whenever the terrain-derived inputs are recomputed (unique
    // across planets), so views can tell when terrain-bound data changed.
    uint64_t terrain_serial() const { return terrain_serial_; }
    uint64_t hardship_edit() const { return hardship_edit_; }
    // Where the story begins (sim/start.h): the player's chosen start, the
    // last ChooseStart in the command log (none after the commit: the species
    // holds it then), and the land as the opening would meet it, built once
    // for a given planet state.
    bool has_chosen_start() const;
    Vec3 chosen_start() const;
    std::shared_ptr<StartAssessor> start_assessor() const;
    // The annual land climate the people will meet: the planet as the commit will leave it
    // (the eons add oxygen to the air and the climate settles a few steps under it), by cell,
    // as half floats (degrees C, mm a year); dry and sea cells are zero.
    void settled_land_normals(std::vector<uint16_t> &temp, std::vector<uint16_t> &rain) const;
    bool shaping() const { return stroke_open_; }
    const std::vector<float> &hardship_sunlight() const { return climate_->annual_insolation_swing(orbit()); }
    Greenhouse greenhouse() const { return compute_greenhouse(atmosphere_); }
    int climate_level() const { return climate_->coarse().level(); }
    PlanetPhysics physics() const { return derive_physics(params_.radius_km); }
    Orbit orbit() const { return Orbit(effective_params()); }
    // The parameters the physics sees: the player's, with a moonless
    // planet's tilt wandering about them over millions of years.
    PlanetParams effective_params() const;
    double tilt_wander_deg() const;
    double tilt_wander_at(double years) const;  // and at another age of the planet
    Orbit orbit_at(double years) const;
    // Part 2 keeps its own clock from the emergence, so the sun moves smoothly at its slow speeds.
    SunState sun() const {
        return locked() && species_.present() ? orbit().at(species_.emerged_years, era_years_ * orbit().year_years())
                                              : orbit().at(time_years_);
    }

    uint64_t tick() const { return tick_; }
    // The planet's age in Earth years (in Part 2 derived from the era clock).
    double time_years() const { return time_years_; }
    // Part 2's clock (owner's decision 4, Dec 6, 2026): the planet's own years
    // since the emergence, exact at any speed. The society, its record and its
    // weather count in it; zero in Part 1.
    double era_years() const { return era_years_; }
    // The planet's year in Earth years.
    double year_earth_years() const { return orbit().year_years(); }
    int speed_index() const { return speed_index_; }
    bool paused() const { return paused_; }
    // Years a second at the current speed: Part 1's speeds in Earth years, or
    // Part 2's own in the planet's years (a season to 30 years a second). The
    // speeds below a season (a second to a week a second) count the planet's
    // own seconds, minutes, hours, days and weeks, its day divided as Earth's
    // is, unless `earth_units()` (Options: "Count Earth years, not the
    // planet's") makes them Earth's. Owner decision, Dec 7, 2026.
    double speed_years_per_second() const;
    bool earth_units() const { return earth_units_; }
    // The planet's day in Earth days for the slow speeds: its mean solar day,
    // or an Earth day where there is none (a tidally locked planet) or it is
    // too long for a week to stay shorter than a season.
    double slow_day_earth_days() const;
    double tick_dt_years() const { return speed_years_per_second() / kTickHz; }
    // True when a tick covers enough of a year that the climate runs in its
    // annual mode (always at geological speeds on the preset planets).
    bool annual_climate() const;
    // Global annual mean surface temperature.
    double mean_temperature_c() const { return climate_->global_annual_mean_temperature(); }
    const History &history() const { return history_; }

    // First life (roadmap milestone 3): the odds now, the prebiotic
    // chemistry built up so far and, once life has appeared, when and where.
    // The chemistry builds while time runs, at the odds' pace.
    const LifeState &life() const { return life_; }
    const LifeOdds &life_odds() const { return life_odds_; }
    const ShoreMap &shores() const { return shores_; }

    // The planet's fate (sim/fate.h): the runaways' warning signs, the water
    // the planet has gained and lost, and the acts in progress.
    const FateState &fate() const { return fate_; }
    const FateReading &fate_reading() const { return fate_reading_; }
    // Water held in ice sheets now, as a global ocean layer (m).
    double ice_locked_m() const;
    // Ash and haze in the air (atmosphere/aerosol.h): derived each tick from
    // the fate's eruptions and strikes, carried on the climate's winds, not
    // saved. The sources as they show now (the illustrative pace included).
    const Aerosols &aerosols() const { return aerosols_; }
    std::vector<AerosolSource> aerosol_sources() const;
    // How strongly each age and strike shows now (1 while erupting, then
    // fading; sim/fate.h, event_shown), in the order of fate().ages and
    // fate().strikes.
    double age_shown(const VolcanicAge &age) const;
    double strike_shown(const Strike &strike) const;
    int strike_severity(const Strike &strike) const;  // 0 local to 4 world-changing (ImpactPlan)
    // True while an ended event is shown slowed (the time bar says so).
    bool events_slowed() const;

    // Part 1 and Part 2 (sim/eon.h, sim/society.h). In Part 2 the planet is
    // locked: parameter changes, brushes, acts, undo and redo are ignored,
    // and time runs at Part 2's own speeds (society::kSpeeds).
    Era era() const { return era_; }
    bool locked() const { return era_ == Era::Intelligence; }
    // The age of life between them (sim/ages.h): the clock stands at a completed
    // chapter, and the player may shape the land as far as the chapter allows.
    bool in_ages() const { return era_ == Era::Ages; }
    const AgesState &ages() const { return ages_; }
    // The climate still settles round a change to this chapter.
    bool age_settling() const { return era_ == Era::Ages && ages_.settling > 0; }
    // Whether the chapter allows a command, and in words why not.
    bool age_allows(const Command &c, std::string &why) const;
    // Closes the chapter now standing: what the player began is finished and all
    // that is still to come is planned again. False, and why, when no first
    // people could follow; the world is then left half closed, so callers keep a
    // copy (advance_age) or work on one (look_ahead).
    bool close_chapter(std::string &reason);
    int herd_range() const { return herd_range_; }
    int glacial_kind() const { return glacial_kind_; }
    int glacial_from() const { return glacial_from_; }
    int glacial_to() const { return glacial_to_; }
    int glacial_shelf() const { return glacial_shelf_; }
    living::Refuge refuge() const { return refuge_; }
    const EonHistory &eon() const { return eon_; }
    const Species &species() const { return species_; }
    const Society &society() const { return society_; }
    // Native diagnostics only, to measure the former approximation against
    // full simulation. Camera position has no path here through SimRunner.
    void set_diagnostic_aggregate_view(const Vec3 &where, double reach_rad = 0.0);
    // The world the society lives on: the normals, rivers and the land's
    // yields (derived from saved state; rebuilt at the commit and on load).
    const SocietyWorld &society_world() const { return society_world_; }
    SocietyWorld &society_world_mut() { return society_world_; }
    // The Dawn of Peoples (sim/dawn.h): makes this an experimental world, for good. Only a research run or the
    // development demonstration asks for it, and only before the people's first season: false, and nothing changes, else.
    bool begin_dawn(const dawn::Rules &rules);
    void trace_dawn() { society_.dawn.trace = true; }  // research only: keep how each community weighed leaving
    bool experimental() const { return society_.dawn.on(); }
    // Sprint 11 (tests and the walkthrough's saves): storms close every sea crossing for `years`.
    void storm_the_sea(double years) { close_the_sea(society_, era_years_ + years); bump_society_serial(); }
    // What the view draws of the society (texture G and the rivers), brought
    // up to date if a season or the player's weather changed it.
    const SocietyView &society_view();
    const SocietyView &society_view_cached() const { return society_view_; }
    // What a weather tool would do if cast at `where` now (for the preview).
    ToolPreview preview_weather(WeatherTool tool, const Vec3 &where, int turn = 0);
    // What moving the river nearest `where` through it would do (sprint 7).
    RiverPlan plan_river(const Vec3 &where);
    // Sprint 10: what a stroke of the land brush, or laying bare salt, would do here.
    ShapePlan plan_shape(const Vec3 &where, bool raise, double step_m, int rings = 0);
    RevealPlan plan_reveal(const Vec3 &where);
    // Restless Ground: what easing the ground here would do, and the volcanoes
    // and faults the view shows in and near the known land.
    // What an act would be judged by, before it is made: of a plan already worked out, or of the command.
    template <class Plan>
    Watch plan_goal(const Plan &plan) {
        return locked() && society_world_.ready() ? goal_of(society_, society_world_, plan, era_years_) : Watch{};
    }
    Watch act_goal(const Command &command);
    EasePlan plan_ease(const Vec3 &where);
    // Powers That Grow: what a spring, a pass, plague or blight (a dock index) would do here.
    PowerPlan plan_power(int tool, const Vec3 &where, bool open = true);
    // Sandbox and Chronicles (sim/modes.h, sim/play.h): the resource editor's place and plans.
    ResourceSite resource_site(const Vec3 &where, int rings = 0);
    ResourcePlan plan_resource(int kind, int good, bool add, const Vec3 &where, int rings = 0, double amount = 0.0,
                               int group = -1);
    // How a player could add to a group's food: rain or a change to the land, by the previews' own forecasts.
    FoodAdvice food_advice(int group);
    RouteStory route_story(int a, int b);
    PlayMode play_mode() const { return society_.mode; }
    bool jumping() const { return society_.play.jump.running(); }
    std::vector<GroundSight> ground_sights() const;
    const GroundMap *ground() const { return society_world_.ground(); }
    // Sprint 11: where salt can be laid bare in the known land (cached until the land, the salt or the known land changes).
    const std::vector<int32_t> &reveal_candidates();
    // Where a pass would bring two places nearer, around `where` (pass_sites, worked out again as the view moves on).
    const std::vector<PassSite> &pass_candidates(const Vec3 &where);
    // Sprint 11: each group's settlement level (people.h), in the society's group order.
    std::vector<int32_t> settlement_levels();
    // Ordinary annual food production without player weather (person-years), in the society's group order.
    std::vector<float> ordinary_foods();
    // Towns and Cities: each footprint cell beyond a place's own, as (index in the society's group order, cell) pairs.
    std::vector<int32_t> settlement_footprints() const;
    // Each people's look (sim/look.h), in the society's order of peoples; derived, never saved.
    std::vector<PeopleLook> people_looks();
    // Changes whenever the player reshapes the ground (the view rebuilds its close-up terrain).
    // It changes with every act that reshapes the ground in Part 2: the brush, salt, a pass.
    int32_t land_serial() const { return society_.land_serial(); }
    // The climate's normals kept at the commit, one per display cell (half floats).
    const std::vector<uint16_t> &normal_temperature() const { return normal_temp_; }
    const std::vector<uint16_t> &normal_rain() const { return normal_rain_; }
    // Changes when the history or the rains change (unique across planets),
    // so views know when life's spread or the rain must be redrawn.
    uint64_t eon_serial() const { return eon_serial_; }
    uint64_t society_serial() const { return society_serial_; }
    // Part 2's fastest live speed: Sandbox caps at modes::kSandboxTopSpeed (1 year/s),
    // Chronicles at modes::kChroniclesTopSpeed (1 week/s), except during a Time Jump or playtest override.
    int max_speed_index() const {
        if (!locked()) return kSpeedCount - 1;
        if (society_.play.jump.running() || playtest_.uncapped) return society::kLastSpeedIndex;
        return std::min(society::kLastSpeedIndex, society_.rules().top_speed);
    }
    const Playtest &playtest() const { return playtest_; }
    const ClockStop &last_stop() const { return last_stop_; }
    const EditReply &edit_reply() const { return edit_reply_; }
    // The prevailing wind at a place now (m/s, east and north), from the climate.
    void wind_at(const Vec3 &where, double &east, double &north) const;

    // Undo and redo (3.5): one step per brush drag (BeginStroke..EndStroke,
    // or a lone stroke) or parameter change, up to kUndoDepth. Not saved.
    static constexpr size_t kUndoDepth = 50;
    static constexpr size_t kWorldSteps = 8;  // whole worlds kept among them
    size_t undo_count() const { return undo_.size(); }
    size_t redo_count() const { return redo_.size(); }
    // Gravity's limits on relief for this planet, and whether the stroke in
    // progress (or the last one) ran into them.
    ReliefLimits relief() const { return relief_limits(params_.radius_km); }
    bool stroke_limited() const { return stroke_limited_; }
    const std::vector<RecordedCommand> &command_log() const { return log_; }

    // What undoing (or redoing) next would do, in words ("" when nothing). An
    // event that changed the whole world takes it back to the moment before,
    // clock included; `rewinds` says so and gives that moment.
    struct UndoLabel {
        std::string text;
        bool rewinds = false;
        double years = 0.0;
    };
    UndoLabel undo_label(bool redo = false) const;

    // Reimagine Part One (sim/craft.h): what the worldbuilder and the
    // planet's geology have made, and what an order would do if given now.
    const Craft &craft() const { return craft_; }
    std::shared_ptr<const Craft> craft_view() const;  // a copy for the view, made again only after a change
    uint64_t craft_serial() const { return craft_serial_; }
    ImpactPlan plan_impact(const Impactor &body, const Vec3 &where) const;
    // The height of the ground as drawn, without its seeded detail (m).
    double ground_m(const Vec3 &where) const;
    // Why the last shaping order did nothing ("" when it did something).
    const std::string &shaping_refusal() const { return shaping_refusal_; }
    // The newest winds, seas and geology are not this world's yet (an older save).
    bool nature_outdated() const {
        return era_ == Era::Worldbuilding && (climate_->circulation() != Climate::kLatestCirculation || craft_.rules != Craft::kLatestRules);
    }
    // Whether the plates feed volcanoes near a place, and how, in words.
    std::string volcanic_setting(const Vec3 &where, bool *fed = nullptr) const;

    // Tectonics (Restless Ground): the plates as saved, and what they make of
    // the ground (derived). In Part 1 the player edits them and, while time
    // runs, their boundaries rework the land; at the commit they freeze.
    const TectonicState &tectonics() const { return tectonics_; }
    const TectonicField &tectonic_field() const { return *tect_field_; }
    // Shared copies for the view, replaced (never changed) at each rebuild.
    std::shared_ptr<const TectonicField> tectonic_field_ptr() const { return tect_field_; }
    std::shared_ptr<const TectonicState> tectonic_view() const { return tect_view_; }
    // Changes whenever the plates or what they derive change (unique across planets).
    uint64_t tectonic_serial() const { return tectonic_serial_; }
    // Why the last plate edit was refused ("" when it was made).
    const std::string &plate_refusal() const { return plate_refusal_; }

    // Wall time spent in each layer during the last step, in milliseconds.
    struct LayerTimes {
        double orbit_ms = 0, atmosphere_ms = 0, terrain_ms = 0, climate_ms = 0;
        double fate_ms = 0, life_ms = 0, aerosol_ms = 0, society_ms = 0;  // sprint 12
    };
    const LayerTimes &last_layer_times() const { return layer_times_; }

    // FNV-1a over every piece of simulation state, for determinism checks.
    uint64_t state_hash() const;

    // --- Save and load (3.3) -------------------------------------------------
    // Only the current save version is loaded; older saves are refused with a
    // clear message (backwards compatibility is not kept during development).
    // 65: great storms' memory (sim/storm_lore.h).
    // 66: meetings over the sea and reunions; four new practices are saved with the web by name.
    // 67: legendary biomes (sim/wonders.h).
    // 68: the technology web's Phase 6: practice sets wider than a word, loans, keepers and legitimacy.
    // 71: why each village's steamers lie idle (70, the same phase before release, still loads).
    // 72: what the record let go (sim/record_archive.h).
    static constexpr uint32_t kSaveVersion = 72;
    // The oldest version that still loads. 64: land carved by its rivers, and one way water runs over it; an
    // older world's towns stand on rivers this version would not draw.
    static constexpr uint32_t kOldestSaveVersion = 64;
    // `info` supplies the name and date; the time and summary come from the state.
    std::vector<uint8_t> save(const SaveInfo &info = SaveInfo{}) const;
    bool load(const uint8_t *data, size_t size, std::string &error);
    // Reads only a save's header, so a slot list never loads whole planets.
    // Works on a prefix of the file (a few kilobytes are enough).
    static bool read_info(const uint8_t *data, size_t size, SaveInfo &out, std::string &error);
    // "Seeded world, seed 1 Â· Gentle: Earth-like on every axis"
    std::string summary() const;

private:
    void rebuild_grid(int level);
    int pick_climate_level(int level) const;
    void rebuild_climate(bool spin_up);
    // The climate's terrain inputs and the shores; with `circulate`, the winds' shape and the sea too.
    void refresh_terrain_derived(bool circulate = true);
    void land_changed(uint64_t calm_ticks);
    void update_life(double dt_years);
    ClimateDrivers drivers(const Orbit &orbit, double dt = 0.0) const;  // over a tick of `dt` years
    void on_params_changed(const PlanetParams &old_params);
    void record_history();
    void act(int32_t kind, const Vec3 &where);
    void moon_impact(const Vec3 &where, double mass, double distance);
    // `now` lets the sea follow at once (after an act); otherwise it follows
    // every tenth tick, so a loaded planet keeps the same rhythm.
    void update_fate(double dt_years, bool now = false);
    void read_fate();  // the reading only, changing no state
    // Part 2.
    void commit_world();
    bool begin_ages();
    void show_chapter(int index);
    void advance_age(bool to_the_end);
    void restore_chapter();
    void emerge();
    void step_ages();
    void capture_base();
    void restore_base(bool refresh = true);
    void replan_base();
    EonPlan replan(const std::vector<Chapter> *was_ahead = nullptr) const;
    void under_influence(const std::vector<Influence> &held, EonPlan &plan) const;
    void quiet_sky();
    void settle_climate(int steps);
    void keep_plan(EonPlan &plan, double commit_years);
    void name_species(const std::string &name);
    void cast_weather(WeatherTool tool, const Vec3 &where, int turn);
    void move_river(const Vec3 &where);
    void shape_land(const Vec3 &where, bool raise, double step_m, int rings = 0);
    void reveal_salt(const Vec3 &where);
    void edit_plates(const Command &command);
    void rebuild_tectonics();          // the field and the land's targets, from the state
    void step_tectonics();             // Part 1: the boundaries rework the land, the crust is read again
    void crust_follows();              // the crust read again after the land changed by a command
    void ease_ground(const Vec3 &where);  // Part 2 (sim/upheaval.h)
    void use_power(int tool, const Vec3 &where, bool open);  // Powers That Grow (sim/powers.h)
    void rename_people(int32_t people, const std::string &name);
    // Towns and Cities: a place, a region, a volcano, a fault or a Great Person, by the player.
    void rename(NameKind kind, int32_t id, const Vec3 &where, const std::string &name);
    void update_society();
    void build_society_world();
    void make_storms();  // from the year just frozen
    void remake_storms();  // after the ground changed in Part 2
    std::shared_ptr<const storms::Regime> storms_;
    void populate_wildlife(bool from_its_history);  // Living ecology: the animals this planet has (sim/wildlife.h)
    void sources_changed();  // the resource editor's natural sources, set again on the world
    void finish_jump();      // a jump's end: the report, ordinary speed, paused
    void step_part2();
    void advance_to(double years);
    bool canonical(Command &c) const;
    // Reimagine Part One (sim/shaping.cpp).
    bool canonical_shaping(Command &c) const;
    void shape(const Command &c);
    void sculpt_dab(const Command &c);
    void remember(const ReliefEdit &edit);  // a change to the land, kept for the open stroke's undo
    void strike(const Impactor &body, const Vec3 &where, const ImpactPlan &plan, const char *what);
    void begin_age(const Vec3 &where);
    void moon_scars(const Vec3 &where, const MoonImpact &m);
    void mark_ejecta(const Vec3 &where, const ImpactPlan &plan, double heading, uint64_t seed);
    void mark_lava(const VolcanoShape &shape, double built);
    void step_nature(double dt_years);
    bool sync_volcanoes();
    void lay_lava(VolcanoSite &site);
    double volcanic_outgassing() const;  // the growing mountains', times Earth's volcanism
    void refresh_regional();
    void begin_world_step(const std::string &label);  // keeps the whole world, for a true undo
    bool rewind(const std::vector<uint8_t> &world);
    void reshape_rain(const std::vector<int32_t> &slopes, const std::vector<double> &oro_before);
    void advance_clock(double dt_years);
    void show_season();  // Part 2: the frozen climate at the season now
    double homeland_spring(double now) const;
    void bump_eon_serial();
    void bump_society_serial();
    // Parameters with `incoming`'s masked fields, within the current limits;
    // fields outside the mask keep their current values, unclamped (the
    // simulation moves the ocean level beyond the band).
    PlanetParams within_limits(const PlanetParams &incoming, uint32_t mask) const;

    struct UndoStep {
        bool terrain = false;
        std::vector<int32_t> cells;  // terrain: the cells the step changed
        std::vector<float> before, after;
        PlanetParams params_before, params_after;
        bool plates = false;         // a plate edit: the plates before and after
        TectonicState plates_before, plates_after;
        // The ground below a cell's size, for a terrain step (tiles are shared, so a copy is small).
        std::shared_ptr<const FineRelief> fine_before, fine_after;
        std::shared_ptr<const std::vector<Diversion>> guides_before, guides_after;  // set when the step changed them
        // An event that changed the whole world: the saved world before it, and (once undone) after it.
        std::shared_ptr<const std::vector<uint8_t>> world_before, world_after;
        double years = 0.0;
        // Endowments, influences and the ground's colour.
        bool lists = false;
        std::vector<Endowment> endow_before, endow_after;
        std::vector<Influence> influence_before, influence_after;
        std::vector<int8_t> pale_before, pale_after;
        std::string label;
    };
    void brush(const BrushStroke &stroke);
    void close_stroke();
    void push_undo(UndoStep step);
    void restore(const UndoStep &step, bool forward);
    void clear_undo();

    WorldConfig config_;
    PlanetParams params_;
    PresetChoice presets_ = PresetChoice::earth_like();
    PlanetParams band_center_;
    bool developer_mode_ = false;
    std::shared_ptr<const HexGrid> grid_;
    int grid_generation_ = 0;
    std::vector<float> elevation_;
    AtmosphereState atmosphere_;
    std::unique_ptr<Climate> climate_;

    uint64_t tick_ = 0;
    double time_years_ = 0.0;
    double time_carry_ = 0.0;
    double era_years_ = 0.0;  // Part 2's clock: planet years since the emergence
    std::vector<PassSite> pass_sites_;      // pass_candidates' cache, and what it was worked out from
    Vec3 pass_sites_at_{0.0, 0.0, 1.0};
    std::string pass_sites_key_;
    void cut_pass(const Pass &pass);        // draws an opened or closed pass on the land (shape_pass)
    std::vector<int32_t> reveal_cells_;     // sprint 11: reveal_candidates' cache
    std::string reveal_key_;  // sprint 11: time below the clock's resolution, carried tick to tick (slow speeds)
    int speed_index_ = kDefaultSpeedIndex;
    bool earth_units_ = false;  // the slow speeds in Earth's units (a view setting, not saved)
    bool paused_ = false;
    Playtest playtest_;
    ClockStop last_stop_;
    EditReply edit_reply_;
    void stopped(StopCause cause, std::string why = {}, int32_t record = -1);
    double atmosphere_last_ = 0.0;
    bool terrain_dirty_ = true;
    // The winds' shape and the sea are solved again at this tick, or every
    // kCirculationTicks while the land moves on its own or under the brush.
    static constexpr uint64_t kGradual = ~uint64_t(0), kSliderRest = 5, kCirculationTicks = 30;
    uint64_t circulation_due_ = kGradual;
    uint64_t terrain_serial_ = 0;
    uint64_t hardship_edit_ = 0;
    std::vector<RecordedCommand> log_;
    History history_;
    LifeState life_;
    LifeOdds life_odds_;  // derived from the state: neither saved nor hashed
    FateState fate_;
    FateReading fate_reading_;  // derived
    Aerosols aerosols_;         // derived (pictures of the air)
    double aerosol_dt_ = 0.0;   // years since the air last stepped
    ShoreMap shores_;     // terrain-derived
    LayerTimes layer_times_;
    Era era_ = Era::Worldbuilding;
    EonHistory eon_;
    AgesState ages_;
    living::Refuge refuge_;
    int herd_range_ = -1;
    int glacial_kind_ = -1, glacial_from_ = -1, glacial_to_ = -1, glacial_shelf_ = -1;
    Species species_;
    Society society_;
    std::vector<uint16_t> normal_temp_, normal_rain_;
    SocietyWorld society_world_;  // derived
    SocietyView society_view_;    // derived, for the view
    TectonicState tectonics_;
    std::shared_ptr<const TectonicField> tect_field_ = std::make_shared<TectonicField>();  // derived
    std::shared_ptr<const TectonicState> tect_view_ = std::make_shared<TectonicState>();   // the plates at the last rebuild
    UpliftMap uplift_;            // derived (Part 1)
    uint64_t tectonic_serial_ = 0;
    std::string plate_refusal_;
    std::shared_ptr<const GroundMap> ground_;  // derived (Part 2)
    uint64_t ground_serial_ = 0;
    int ground_grid_ = -1;
    uint64_t eon_serial_ = 0;
    uint64_t society_serial_ = 0;
    // The start assessor for the planet state it was built from (derived).
    mutable std::shared_ptr<StartAssessor> start_assessor_;
    mutable uint64_t start_assessor_key_[3] = {0, 0, 0};

    // Undo state: deliberately outside saves and the state hash.
    std::deque<UndoStep> undo_, redo_;
    bool stroke_open_ = false;
    bool stroke_limited_ = false;
    std::vector<int32_t> group_cells_;
    std::vector<float> group_before_;
    std::vector<uint8_t> group_touched_;
    std::shared_ptr<const FineRelief> group_fine_;  // the fine relief at the stroke's start
    std::vector<Diversion> group_guides_;           // and the courses cut before it
    std::string group_label_;

    Craft craft_;
    uint64_t craft_serial_ = 1;
    mutable std::shared_ptr<const Craft> craft_view_;
    mutable uint64_t craft_view_serial_ = 0;
    std::string shaping_refusal_;
    uint64_t synced_plates_ = 0;     // derived: the plates the volcano sites were last matched to
    // Derived: the marks' share of the ground's albedo; worked out again when `ground_marked_`.
    std::vector<float> ground_albedo_;
    bool ground_marked_ = true;
};

}  // namespace societas
