#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "societas/sim/ages.h"
#include "societas/sim/simulation.h"
#include "societas/sim/planet_water.h"
#include "societas/sim/region.h"
#include "societas/sim/sky.h"
#include "societas/sim/start.h"

namespace societas {

// Immutable picture of the world for the view (technical design 4.2). The
// sim thread builds a new one and swaps a pointer; readers keep theirs as
// long as they like.
struct Snapshot {
    uint64_t version = 0;
    // Sprint 12 (review F10): the last new-planet or load request this
    // snapshot answers (SimRunner::new_planet and load return it). The view
    // trusts a snapshot's planet only when this is the request it last made.
    uint64_t planet_serial = 0;
    bool has_planet = false;
    bool busy = false;          // a new planet or a load is in progress
    std::string message;        // last error or status line, if any
    // The last save to a file: how many have finished, and how the last went.
    uint64_t saves_done = 0;
    bool safe_point = false;  // the runner saved this planet's first warning sign (keep_safe_point)
    bool last_save_ok = false;
    std::string last_save_path;
    std::string last_save_message;

    // Clock and controls.
    uint64_t tick = 0;
    double time_years = 0.0;
    // Sprint 12 (decision 4): Part 2's clock, the planet's years since the
    // emergence (what the society's times count in), and the planet's year in
    // Earth years (for the Earth-years calendar and the sun's pace).
    double era_years = 0.0;
    double year_earth_years = 1.0;
    int speed_index = kDefaultSpeedIndex;
    bool paused = false;          // stopped by the player, or held
    bool held = false;            // WorldConfig::hold, until SimRunner::release
    bool annual_climate = false;  // the climate shows whole-year means (geological speeds)

    // Planet.
    int grid_generation = 0;
    uint64_t terrain_serial = 0;
    std::shared_ptr<const HexGrid> grid;
    int climate_level = 0;
    WorldConfig config;  // without template bytes
    std::string summary;  // the start and the presets, as a slot list shows them
    PlanetParams params;
    PresetChoice presets;
    PlanetParams band_center;
    bool developer_mode = false;
    ParamLimits limits;  // what the player may set now: the band, or the engine's ranges
    ReliefLimits relief;  // gravity's limits on terrain height
    bool stroke_limited = false;  // the stroke in progress (or the last) hit them
    size_t undo_count = 0, redo_count = 0;
    PlanetPhysics physics{};

    // Orbit and sun.
    double year_days = 0.0;
    double solar_day_hours = 0.0;  // infinity when tidally locked
    double sunlight_relative = 1.0;        // orbit-mean sunlight / Earth's
    double flux_now_wm2 = 0.0;
    double distance_au = 1.0;
    double semi_major_axis_au = 1.0, perihelion_au = 1.0, aphelion_au = 1.0;
    double zone_inner_au = 0.0, zone_outer_au = 0.0;
    SunState sun;

    // Atmosphere.
    std::vector<double> partial_bar;
    double total_bar = 0.0;
    double greenhouse_wm2 = 0.0;

    // Climate summary.
    double global_mean_temperature_c = 0.0;
    double annual_mean_temperature_c = 0.0;
    double ocean_share = 0.0;
    double liquid_ocean_share = 0.0;

    // CO2 and temperature over the last stretch of time, oldest first.
    std::vector<HistorySample> history;

    std::shared_ptr<const HardshipSurvey> hardships;
    std::shared_ptr<const HardshipSurvey> before_hardship_edit;
    struct HardshipChange {
        int layer = -1;
        int cell = -1;
        float amount = 0.0f;
    } hardship_change;
    uint64_t hardship_key = 0;
    uint64_t hardship_edit = 0;

    // The planet's fate: water, acts and the runaways' warning signs.
    FateState fate;
    FateReading fate_reading;
    double tilt_wander_deg = 0.0;  // a moonless planet's tilt, off its setting now
    double escape_velocity_kms = 11.2;

    // Events in the air (sprint 4): each volcanic age and comet strike that
    // still shows, how strongly (1 while erupting, then fading), and whether
    // an ended one is shown slowed at this speed (the illustrative pace).
    struct AgeView {
        Vec3 center;
        double start_years = 0.0, years_left = 0.0, shown = 0.0;
        bool erupting = false;
    };
    struct StrikeView {
        Vec3 center;
        double years = 0.0, shown = 0.0;
        int severity = 2;  // 0 local to 4 world-changing
    };
    std::vector<AgeView> ages;
    std::vector<StrikeView> strikes;
    bool events_slowed = false;
    // The sky's optics: the air, vapour, ash, haze and ice that colour the light.
    SkyReading sky;

    // Part 2 (sprints 5 and 6): the era, the eons' history (without its
    // per-cell field, which texture F carries), the species and its society,
    // the player's weather and how strongly each shows now, the rivers of the
    // known land, and a weather tool's preview when one is armed.
    Era era = Era::Worldbuilding;
    int max_speed_index = kSpeedCount - 1;
    Playtest playtest;    // a playtester's hold on the clock, and what last stopped it
    ClockStop last_stop;
    EditReply edit_reply;
    double speed_years_per_second = 1.0 / 12.0;
    // The pace time actually keeps, in the same years a second, measured over
    // the last second or so of running time (-1: not known yet, or paused). A
    // large world can take longer than a tick's share of a second to simulate,
    // and then the clock falls behind the speed chosen.
    double achieved_years_per_second = -1.0;
    bool earth_units = false;  // the slow speeds count Earth's units (Options)
    double commit_years = -1.0, oxygen_years = 0.0;
    double pressure_before_bar = 0.0, pressure_after_bar = 0.0;
    std::vector<Milestone> milestones;
    // The age of life (sim/ages.h): its chapters, kept in Part 2 too, and while
    // it lasts where the journey stands and what the player's changes would do.
    std::vector<Chapter> chapters;
    // The hardship's reach over the display cells, laid out as texture F: the share of
    // life each keeps (R) and its ice (G), 8 bits each. Null for a world that met none.
    std::shared_ptr<const std::vector<uint8_t>> texture_survival;
    uint64_t texture_survival_key = 0;
    struct AgesView {
        int stage = -1;  // the completed chapter the world stands at (-1: not in the ages)
        int edits = 0;
        bool shaped = false, settling = false, has_checkpoint = false;
        std::string refusal, note;
        double green_share = 0.0;
        std::shared_ptr<const AgesOutlook> outlook;  // null while nothing has changed
        bool outlook_behind = false;                 // one for the world as it is now is on its way
    } journey;
    living::Refuge refuge;
    int herd_range = -1;
    int glacial_kind = -1, glacial_from = -1, glacial_to = -1, glacial_shelf = -1;
    FilmPlan film;
    std::vector<StorySeed> seeds;
    Species species;
    Society society;
    struct EventView {
        int32_t id = 0;
        int32_t tool = 0;        // WeatherTool
        bool player = true;      // false: the echo downwind
        Vec3 center;
        double radius_km = 0.0;
        double start_years = 0.0, end_years = 0.0;
        double rain_mm = 0.0, hold_share = 0.0;
        double shown = 0.0;      // its clouds (or clear sky), 0 to 1
        double ground = 0.0;     // its wet (or parched) ground, 0 to 1
    };
    std::vector<EventView> events;
    ScoreSample score;
    std::vector<SocietyView::River> rivers;
    std::vector<RouteCrossing> crossings;  // where routes cross rivers, and the bridges (sim/crossings.h)
    std::vector<bool> fishing_water;
    std::vector<bool> river_homes;  // same order as society.groups
    int preview_tool = -1;       // the tool previewed (-1: none; 2: moving a river)
    ToolPreview preview;
    RiverPlan river_plan;        // sprint 7: what moving a river would do, when that tool is armed
    ShapePlan shape_plan;        // sprint 10: what a stroke of the land brush would do, when armed
    RevealPlan reveal_plan;      // sprint 10: whether salt lies here, when that tool is armed
    std::vector<int32_t> reveal_cells;  // sprint 11: where it could, in the known land (that tool armed)
    std::vector<PassSite> pass_sites;   // where a pass would bring two places nearer (that tool armed, to open one)
    EasePlan ease_plan;          // Restless Ground: what easing the ground here would do (that tool armed)
    ActGoal goal;                // what the armed tool's act would be judged by
    PowerPlan power_plan;        // Powers That Grow: a spring, a pass, plague or blight (that tool armed)
    std::vector<GroundSight> ground_sights;  // Part 2: the volcanoes and faults the peoples know
    // Restless Ground: the plates and what they make, shared and replaced
    // whole when tectonic_serial changes; the last plate edit's refusal.
    std::shared_ptr<const TectonicState> plates;
    std::shared_ptr<const TectonicField> plate_field;
    uint64_t tectonic_serial = 0;
    std::string plate_refusal;
    std::vector<int32_t> settlement_levels;  // sprint 11: each group's SettlementLevel, in the society's group order
    std::vector<float> ordinary_foods;       // ordinary annual production without player weather, per group
    std::vector<int32_t> settlement_footprints;  // Towns and Cities: (group index, cell) pairs, each footprint cell beyond a place's own
    std::vector<PeopleLook> people_looks;    // each people's look, in the society's order of peoples (empty before the commit)

    // Precomputed view keys (computed on the sim thread inside build_snapshot
    // so the main thread's get_frame_state() doesn't re-hash routes/rivers/land).
    uint64_t land_use_key = 0;
    uint64_t routes_key = 0;
    int routes_open = 0;
    int routes_by_sea = 0;
    uint64_t river_geometry_key = 0;
    uint64_t river_passage_key = 0;
    uint64_t river_colour_key = 0;
    std::vector<uint8_t> river_populated;
    uint64_t voice_key = 0;
    uint64_t recurring_key = 0;
    uint64_t record_key = 0;
    uint64_t trouble_key = 0;
    uint64_t drifting_key = 0;
    uint64_t marks_key = 0;
    uint64_t myths_key = 0;
    uint64_t contacts_key = 0;
    uint64_t problems_key = 0;
    uint64_t deposits_key = 0;
    uint64_t river_populated_key = 0;
    uint64_t society_serial = 0;
    uint64_t society_derived_key = 0;
    uint64_t sky_key = 0;
    uint64_t ground_sights_key = 0;
    uint64_t history_key = 0;
    uint64_t looks_key = 0;
    uint64_t footprints_serial = 0;
    uint64_t texture_e_build_key = 0;
    double score_era_years = -1.0;

    // Per-cell fields on the display grid.
    std::vector<float> elevation;
    FineClimate climate;

    // GPU-ready data: four RGBA half-float images and one RGBA8 image,
    // kTextureWidth texels wide, cell id i at (i % width, i / width).
    //   A: elevation m, temperature C, precipitation mm/yr, ice 0..1
    //   B: biome id, wind east m/s, wind north m/s, annual temperature C
    //   C: surface slope east and north (m/km), annual precipitation mm, unused
    //   D: cloud cover 0..1, ocean current east and north m/s, seasonal ice range
    //   E (8 bits a channel, see the kE constants): ash and haze optical
    //     depth, steam 0..1, the current's heat W/m2
    static constexpr int kTextureWidth = 2048;
    static constexpr double kEAshMax = 6.0, kEHazeMax = 4.0, kEHeatMax = 40.0;
    int texture_height = 0;
    std::vector<uint16_t> texture_a, texture_b, texture_c, texture_d;
    std::vector<uint8_t> texture_e;
    // Sprint 12: A to D (with the elevation and the fine climate) change only
    // with the climate shown, the terrain and the grid, or while the player's
    // weather shows (key 0: changed every snapshot). The view uploads them
    // only when the key changes; texture_ad_fresh says this snapshot rebuilt them.
    uint64_t texture_ad_key = 0;
    bool texture_ad_fresh = true;
    // Texture C (slopes + annual precipitation) only changes with annual
    // climate, terrain, or grid — stays constant across Part 2's weekly seasons.
    uint64_t texture_c_key = 0;
    bool texture_c_fresh = true;
    // Texture E changes every snapshot while the air holds ash or haze or a
    // sea steams (key 0); otherwise only with the terrain (key: the terrain's
    // serial), so the view can skip uploading an unchanged texture.
    uint64_t texture_e_key = 0;
    //   F (8 bits a channel, sprint 5): when life reached the cell, in fifths
    //     of a million years of the planet's age over R (high byte) and G
    //     (low byte), 65535 where it never did; the potential vegetation on
    //     land or sea life at sea, 0 to 1; the paid rain's wet ground, 0 to 1.
    // Key 0 while a paid rain shows; otherwise it changes with the history
    // and the grid, and in Part 2 also with the terrain and once a simulated
    // year (the vegetation follows the climate's yearly means). Part 1 never
    // shows it, so a brush stroke doesn't rebuild it.
    static constexpr double kFArrivalPerMyr = 5.0;
    std::vector<uint8_t> texture_f;
    uint64_t texture_f_key = 0;
    //   G (8 bits a channel, sprint 6, Part 2 only): the last season's soil
    //     water relative to normal (128 normal, 255 twice), the share of the
    //     land under fields, the crop relative to normal (128 normal), and
    //     flood water on a river's plain. Empty in Part 1; rebuilt when its
    //     key changes (a season, the player's weather, the people).
    std::vector<uint8_t> texture_g;
    std::vector<int32_t> texture_g_cells;
    uint64_t texture_g_key = 0;
    //   H (8 bits a channel, Part 2 only): zero-allocation per-hex GPU lookup
    //     carrying culture ID (R: 0 unclaimed, 1..254 = people_id % 254 + 1),
    //     secondary/contested culture ID (G: 0 none), log-normalized population
    //     density (B: 0..255), and packed flags (A: bit 0 land_use, bit 1
    //     border, bit 2 contested, bit 3 war frontier).
    std::vector<uint8_t> texture_h;
    std::vector<int32_t> texture_h_cells;
    uint64_t texture_h_key = 0;
    //   Known (8 bits R8, Part 2 only): 0 = unknown land/sea, 64..255 = known inward ramp.
    std::vector<uint8_t> texture_known;
    uint64_t texture_known_key = 0;
    //   Lake (16-bit half RGBAH, Part 2 only): the lake's drawn level (m, LakeWater),
    //     salinity (0..1), log10(area_km2), and presence (1 standing water,
    //     0.25 dry salt pan, 0 dry; a dry bank carries its lake's other values).
    std::vector<uint16_t> texture_lake;
    uint64_t texture_lake_key = 0;
    std::shared_ptr<const LakeWater> lake_water;  // what the texture and the drawn ground are made from
    // The terrain streamed up close: every land cell and its margin of sea (build_terrain_mask), whatever
    // the people know. Built once for a planet's grid, so it is carried from snapshot to snapshot.
    std::shared_ptr<const std::vector<uint8_t>> terrain_mask;
    std::shared_ptr<const KnownTileGrid> terrain_tiles;
    int terrain_grid_generation = -1;

    // Reimagine Part One. The ground below a cell's size (both parts), what the
    // player and the planet's geology have made, and what undo would take back.
    std::shared_ptr<const FineRelief> fine;
    std::shared_ptr<const Craft> craft;
    uint64_t craft_serial = 0;
    Simulation::UndoLabel undo_label, redo_label;
    std::string shaping_refusal;
    bool nature_outdated = false;
    // Part 1: where its water runs, a survey made beside the simulation. While
    // `water_behind`, the land has changed since and a new one is on its way.
    std::shared_ptr<const PlanetWater> water;
    bool water_behind = false;
    // The storms of this climate (climate/storms.h), and their clock: the planet's own years (`weather_years`)
    // and how many pass a second (0: paused). Null until the first is made.
    std::shared_ptr<const storms::Regime> storms;
    double weather_years = 0.0, weather_rate = 0.0;
    // Which blocks of ground changed (GroundWatch).
    std::shared_ptr<const std::vector<uint32_t>> ground_counts;

    // Explanation of the watched cell (cell < 0 when none), computed on the
    // sim thread so the view never waits for it.
    Explanation watched;

    // Timings of the tick that produced this snapshot (ms).
    Simulation::LayerTimes layer_times;
    double tick_ms = 0.0;
    double publish_ms = 0.0;
};

// Lightweight tool preview payload updated independently of full world snapshots
// so pointer movement with an armed tool never triggers a full build_snapshot().
struct PreviewSnapshot {
    ActGoal goal;
    uint64_t version = 0;
    uint64_t planet_serial = 0;
    int preview_tool = -1;
    ToolPreview preview;
    RiverPlan river_plan;
    ShapePlan shape_plan;
    RevealPlan reveal_plan;
    std::vector<int32_t> reveal_cells;
    std::vector<PassSite> pass_sites;
    EasePlan ease_plan;
    PowerPlan power_plan;
};

// Builds a snapshot from a simulation (on the calling thread). `reuse`, an
// older snapshot nobody else holds, lends its large buffers, which saves
// allocating and clearing tens of megabytes each time. When `refresh_seasonal_ad`
// is false in Part 2, unchanged terrain/annual snapshots reuse `prev`'s
// downscaled climate and textures A/B/D instead of downscaling all fine cells.
std::shared_ptr<Snapshot> build_snapshot(const Simulation &sim, uint64_t version, int threads = 4,
                                         std::shared_ptr<Snapshot> reuse = nullptr, const Snapshot *prev = nullptr,
                                         bool refresh_seasonal_ad = true);

// Owns a Simulation on its own thread. Commands go in through a queue and are
// applied at the next tick boundary; snapshots come out. Thread-safe.
class SimRunner {
public:
    SimRunner();
    ~SimRunner();
    SimRunner(const SimRunner &) = delete;
    SimRunner &operator=(const SimRunner &) = delete;

    void start();
    void stop();
    bool running() const { return running_.load(); }

    // Asynchronous requests and commands, handled on the sim thread in the
    // order they were made (one queue: a command made before a save is in
    // the save, and none made before a new planet or a load reaches it).
    // new_planet and load return the request's planet serial.
    uint64_t new_planet(const WorldConfig &config);
    uint64_t load(std::vector<uint8_t> bytes);
    void push(const Command &command);
    // Lets a planet made with WorldConfig::hold start its clock. No effect otherwise.
    void release();
    // The planet serial of the last new-planet or load request made.
    uint64_t planet_requested() const { return requested_serial_.load(); }
    // Writes a save on the sim thread, between ticks, so the view never waits:
    // to path.tmp first, then renamed over path. With keep_previous, an
    // existing file at path is first moved to previous_path (autosave
    // rotation). The result appears in a later snapshot.
    void save_to_file(const std::string &path, const SaveInfo &info, const std::string &previous_path = "");
    // Where to save the planet at the first warning sign of a runaway. The runner saves it itself, between
    // the tick that shows the sign and the next: at a million years a second the alarm can follow
    // within a few ticks, before a view that watches the snapshots could ask for a save. "" for never.
    void keep_safe_point(const std::string &path, const std::string &name);

    // The newest snapshot (never null after construction).
    std::shared_ptr<const Snapshot> latest() const;
    // The newest lightweight tool preview (never null after construction).
    std::shared_ptr<const PreviewSnapshot> latest_preview() const;
    // Lightweight live progress while a Time Jump runs without publishing
    // intermediate heavy snapshots. Cheap to read every frame.
    struct JumpProgress {
        uint64_t serial = 0;
        uint64_t planet_serial = 0;
        bool running = false;
        double era_years = 0.0;
        double from_years = -1.0;
        double to_years = -1.0;
        double population = 0.0;
        int32_t group_count = 0;
        double years_per_second = 0.0;
        double elapsed_seconds = 0.0;
    };
    JumpProgress jump_progress() const;
    // Hands a previously held snapshot or preview back to the sim thread so
    // heavy buffer destruction never stalls the main/render thread.
    void retire(std::shared_ptr<const Snapshot> snap);
    void retire(std::shared_ptr<const PreviewSnapshot> pv);

    // The cell whose explanation each snapshot carries (-1 for none). Setting
    // it publishes a fresh snapshot soon, even while paused.
    void set_watched_cell(int cell);
    // A weather tool to preview at a place in each snapshot (tool -1: none).
    void set_preview(int tool, const Vec3 &where, int turn = 0);
    // Sprint 10: the land brush's direction and depth for its preview.
    void set_shape_preview(bool raise, double step_m, int rings = 0);
    // Sandbox and Chronicles: the resource editor's place and one edit's plan (synchronous).
    // What an act would be judged by, before it is given (Simulation::act_goal).
    Watch act_goal(const Command &command);
    ResourceSite resource_site(const Vec3 &where, int rings);
    FoodAdvice food_advice(int group);
    RouteStory route_story(int a, int b);
    ResourcePlan plan_resource(int kind, int good, bool add, const Vec3 &where, int rings, double amount, int group);
    SaltReading read_salt(int group);

    // Synchronous queries; they wait for the current tick to finish.
    std::vector<uint8_t> save();
    Explanation explain(int cell);
    // What committing would lock and seed, and whether the world is ready.
    CommitPreview preview_commit();
    // Where the story begins (sim/start.h): one place read for the picker,
    // and the eons' own pick, where the picker begins. Synchronous, and the
    // first call after a change to the planet builds its fine-resolution land.
    StartReading start_reading(const Vec3 &where);
    StartReading start_suggestion();
    std::vector<uint8_t> start_floor_map(int width, int height);

    // Threads the simulation uses (the one worker pool, util/parallel.h, and
    // the snapshot's downscale). The sim keeps some hardware threads free for
    // rendering (technical design 4.2); the default is half of them.
    void set_worker_threads(int n);

    // For tests and scripted runs without the thread: handle pending
    // requests and advance n ticks right now, publishing at the end.
    void run_ticks_now(int n);

private:
    struct Request {
        enum Kind { NewPlanet, Load, Save, Apply } kind;
        WorldConfig config;
        std::vector<uint8_t> bytes;
        std::string path, previous_path;
        SaveInfo info;
        Command command;       // Apply
        uint64_t serial = 0;   // NewPlanet, Load
    };
    void enqueue(Request req);
    void write_save(const Request &req);
    void watch_fate();  // after a tick: the safe point
    void finish_saves();  // on stop: applies queued commands and writes queued saves, in order
    void loop();
    bool handle_queue();  // returns true if the world changed
    PreviewSnapshot compute_preview_locked();  // under sim_mutex_
    void publish_preview();
    void publish(double tick_ms = 0.0);
    void update_jump_progress_locked();  // under sim_mutex_
    void drain_retired();
    std::shared_ptr<Snapshot> take_spare();  // a published snapshot only the pool still holds

    mutable std::mutex sim_mutex_;    // guards sim_ and has_planet_
    std::unique_ptr<Simulation> sim_;
    bool has_planet_ = false;

    std::mutex safe_mutex_;  // guards the two below
    std::string safe_path_, safe_name_;
    int fate_stage_ = 0;  // after the last tick
    bool safe_point_ = false;

    std::mutex queue_mutex_;
    std::deque<Request> queue_;
    std::atomic<int> queued_{0};             // items in queue_, for the wait's predicate
    std::atomic<uint64_t> requested_serial_{0};
    uint64_t planet_serial_ = 0;             // the last planet request handled (sim thread)

    mutable std::mutex snapshot_mutex_;
    std::shared_ptr<const Snapshot> latest_;
    std::shared_ptr<const Snapshot> last_published_;
    mutable std::mutex preview_snap_mutex_;
    std::shared_ptr<const PreviewSnapshot> latest_preview_;
    uint64_t preview_version_ = 0;
    mutable std::mutex jump_mutex_;
    JumpProgress jump_progress_;
    std::chrono::steady_clock::time_point jump_wall_start_{};
    double jump_start_era_ = 0.0;
    bool jump_wall_active_ = false;
    bool jump_first_published_ = false;
    std::mutex retire_mutex_;
    std::vector<std::shared_ptr<const Snapshot>> retired_snapshots_;
    std::vector<std::shared_ptr<const PreviewSnapshot>> retired_previews_;
    std::vector<std::shared_ptr<Snapshot>> pool_;  // recently published (sim thread only)
    uint64_t version_ = 0;
    std::chrono::steady_clock::time_point last_ad_downscale_wall_{};
    bool has_ad_downscale_wall_ = false;
    uint64_t last_ad_terrain_serial_ = 0;
    int last_ad_grid_generation_ = -1;
    bool last_ad_annual_ = false;
    uint64_t cached_looks_serial_ = 0;
    double cached_looks_era_ = -1.0;
    uint64_t cached_footprints_serial_ = 0;
    std::vector<int32_t> cached_settlement_levels_;
    std::vector<float> cached_ordinary_foods_;
    std::vector<int32_t> cached_settlement_footprints_;
    std::vector<PeopleLook> cached_people_looks_;
    std::shared_ptr<const HardshipSurvey> hardships_;
    std::shared_ptr<const HardshipSurvey> before_hardship_edit_;
    Snapshot::HardshipChange hardship_change_;
    uint64_t hardship_key_ = 0, hardship_edit_ = 0, hardship_tick_ = 0;
    std::string last_message_;
    double last_tick_ms_ = 0.0;
    uint64_t saves_done_ = 0;
    bool last_save_ok_ = false;
    std::string last_save_path_, last_save_message_;

    // The pace measure (sim thread): the clock and the wall time where its
    // window began, the speed it measures, and the last full window's pace.
    struct Pace {
        double clock = 0.0;
        std::chrono::steady_clock::time_point wall{};
        int speed = -1;
        bool open = false;
        double achieved = -1.0;
    } pace_;
    void measure_pace(bool time_runs);

    static constexpr uint64_t kPublishInterval = 2;  // publish every N ticks while time runs (15 Hz)
    std::atomic<bool> running_{false};
    std::atomic<bool> busy_{false};
    std::atomic<int> worker_threads_{0};  // set from the pool's size in the constructor
    std::atomic<int> watched_cell_{-1};
    std::atomic<bool> force_publish_{false};
    std::atomic<bool> clock_held_{false};  // WorldConfig::hold: the planet stands, no tick runs
    std::atomic<bool> preview_dirty_{false};
    std::mutex preview_mutex_;
    int preview_tool_ = -1;
    int preview_turn_ = 0;
    Vec3 preview_at_{0.0, 0.0, 1.0};
    bool preview_raise_ = true;
    double preview_step_m_ = ground::kDefaultStepM;
    int preview_rings_ = 0;
    // Part 1's survey of its water (sim/planet_water.h), on a thread of its own.
    struct WaterJob {
        std::shared_ptr<const Snapshot> from;
        uint64_t key = 0, planet = 0;
    };
    // The storms of a climate still being shaped, made on a thread of their own (Part 1).
    void storms_loop();
    void follow_storms(const std::shared_ptr<Snapshot> &snap, uint64_t climate_serial);  // under sim_mutex_
    std::thread storms_thread_;
    std::mutex storms_mutex_;
    std::condition_variable storms_wake_;
    std::unique_ptr<Simulation::StormJob> storms_job_;   // under storms_mutex_, as the next four
    uint64_t storms_job_planet_ = 0;
    bool storms_stop_ = false, storms_busy_ = false;
    std::shared_ptr<const storms::Regime> storms_done_;
    uint64_t storms_planet_ = 0;                         // the planet storms_done_ is of
    uint64_t storms_climate_ = 0;                        // (sim thread) the climate last asked for
    std::chrono::steady_clock::time_point storms_asked_{};
    void water_loop();
    void follow_water(const std::shared_ptr<Snapshot> &snap, uint64_t climate_serial);  // publishes the last survey, asks for the next
    void watch_ground(Snapshot &snap, double tolerance_m);
    static std::shared_ptr<const PlanetWater> survey(const WaterJob &job);
    std::thread water_thread_;
    std::mutex water_mutex_;
    std::condition_variable water_wake_;
    WaterJob water_job_;                                // under water_mutex_, as the next two
    bool water_stop_ = false;
    std::shared_ptr<const PlanetWater> water_done_;
    std::atomic<bool> water_busy_{false};
    std::chrono::steady_clock::time_point water_asked_{};  // (sim thread)
    GroundWatch ground_watch_;                          // (sim thread)
    // What the player's changes to a chapter would do (look_ahead), on a thread of its own.
    struct OutlookJob {
        std::vector<uint8_t> world;
        uint64_t key = 0;
        double green_before = -1.0;
    };
    void outlook_loop();
    void follow_outlook(const std::shared_ptr<Snapshot> &snap);  // under sim_mutex_
    std::thread outlook_thread_;
    std::mutex outlook_mutex_;
    std::condition_variable outlook_wake_;
    OutlookJob outlook_job_;                            // under outlook_mutex_, as the next four
    bool outlook_stop_ = false, outlook_busy_ = false;
    std::shared_ptr<const AgesOutlook> outlook_done_;
    uint64_t outlook_key_ = 0;
    // Cached green_share at the start of the current Age of Life chapter (before edits),
    // avoiding a second full Simulation deserialization inside look_ahead().
    uint64_t chapter_green_planet_ = 0;
    int32_t chapter_green_stage_ = -1;
    double chapter_green_before_ = -1.0;
    std::thread thread_;
    std::condition_variable wake_;
    std::mutex wake_mutex_;
};

}  // namespace societas
