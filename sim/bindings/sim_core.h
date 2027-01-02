#pragma once
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/projection.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "place_plans.h"
#include "sim_internal.h"
#include "societas/sim/sim_runner.h"

namespace societas::forecast {
struct Summary;
}

// Godot-facing wrapper around the sim core (sim/core). Thin: it converts
// types and coordinate frames and forwards to SimRunner. No simulation logic.
//
// Frames: the core uses z as the north pole; Godot uses y up. A core vector
// (x, y, z) is the Godot vector (x, z, -y).
//
// Reading data: fetch_snapshot() pins the newest snapshot; every getter then
// reads that same snapshot, so textures and numbers always match.
class SimCore : public godot::RefCounted {
    GDCLASS(SimCore, godot::RefCounted)

protected:
    static void _bind_methods();

public:
    SimCore();
    ~SimCore() override;

    // Lifecycle and commands (asynchronous; applied on the sim thread).
    void start();
    void stop();
    void new_planet(const godot::Dictionary &config);
    void release_hold();  // starts the clock of a planet made with {"hold": true}
    void set_params(const godot::Dictionary &params);
    void brush(int kind, const godot::Vector3 &direction, double radius_km, double strength);
    void set_speed(int index);
    void set_earth_units(bool earth);
    void set_playtest(int aid, bool on, double era_years);  // PlaytestAid
    // The storms (sim_weather.cpp; climate/storms.h). `weather_frame` moves the sky's clock on by a drawn frame
    // and gives every storm to draw; `weather_at` reads the same storms at one place, so the ground agrees with
    // the globe. One storm is WEATHER_STRIDE floats: the direction of its middle and its radius (radians); its
    // kind, its spin, the pole's side (1 north, -1 south) and how far its bands have turned; strength, top,
    // lightning and rain (mm an hour); the way it goes (a unit tangent) and its shape; its strongest wind (m/s),
    // its age (0 to 1), the land under it, and its place in `ids`.
    static constexpr int kWeatherStride = 20;
    godot::Dictionary weather_frame(double delta);
    godot::Dictionary weather_at(const godot::Vector3 &direction) const;
    godot::Dictionary storm_track(int64_t id) const;
    // The climate and weather preview (sim_forecast.cpp; climate/forecast.h). `forecast_layer` may be asked
    // from a worker thread.
    int64_t forecast_key() const;
    godot::Dictionary forecast_layer(const godot::Dictionary &request);
    godot::String forecast_words(const godot::Vector3 &direction, int view, int period, bool difference) const;
    godot::Array forecast_storms() const;
    void forecast_hold(bool hold);
    void forecast_forget();
    // The legendary beasts (sim_legends.cpp).
    godot::Array beasts_near(const godot::Vector3 &direction, double within_km) const;
    godot::Array beast_traces_near(const godot::Vector3 &direction, double within_km) const;
    godot::Array beasts_everywhere() const;   // for developer mode
    void place_beast(const godot::String &kind, const godot::Vector3 &direction);
    // Legendary biomes, for drawing (sim_wonders.cpp). `wonder_maps` may be asked from a worker thread.
    int64_t wonder_key() const;
    godot::Array wonder_maps(int size) const;
    double wonder_flood(const godot::Vector3 &direction) const;
    godot::Array wonder_ties() const;   // for developer mode
    // Circles on the ground where no scenery stands (a cave's mouth in a forest): unit directions and radii.
    // The view that sets them raises the scenery's clearance count (scenery_view.gd).
    void keep_clear(const godot::PackedVector3Array &centres, const godot::PackedFloat64Array &radii_km);
    static godot::Array beast_kinds();
    void set_paused(bool paused);
    void set_developer_mode(bool on);
    void begin_stroke();
    void end_stroke();
    void act(int kind, const godot::Vector3 &direction);
    void moon_impact(const godot::Vector3 &direction, double mass, double distance);
    godot::Dictionary design_moon(double mass, double distance) const;
    void brush_drag(const godot::Vector3 &from, const godot::Vector3 &to, double radius_km);  // moves the land under the brush  // an act at planetary scale (sim/fate.h)
    void undo();
    void redo();
    // Reimagine Part One (sim_shaping.cpp): the worldbuilding toolbox's orders and what it reads back.
    bool shape(const godot::String &tool, const godot::Dictionary &order);
    bool shape_path(int tool, const godot::PackedVector3Array &points, double half_km, double amount_m);
    // The drainage preview (sim/process_preview.h), from the snapshot: may be asked from a worker thread.
    godot::Dictionary drainage_preview(const godot::Dictionary &request) const;
    godot::Dictionary get_craft() const;
    godot::Dictionary plan_impact(const godot::Dictionary &order) const;
    godot::Dictionary volcanic_setting(const godot::Vector3 &direction) const;
    double ground_height_m(const godot::Vector3 &direction) const;
    // The animals near the camera (sim_wildlife.cpp), out of the core's numbers and never back into them.
    void set_wildlife_models(const godot::Array &models);
    godot::PackedInt32Array step_wildlife(double dt, const godot::Vector3 &eye, const godot::Vector3 &target, const godot::Array &planes,
                                          double pixels, double reach, int most, const godot::Vector3 &anchor, double exaggeration,
                                          const godot::Vector3 &sun, bool of_year, const godot::PackedVector3Array &sites,
                                          const godot::PackedInt32Array &site_groups, const godot::PackedFloat32Array &site_km);
    void clear_wildlife();
    godot::Array wildlife_shown() const;
    int wildlife_index(const godot::String &species) const;  // -1: no such animal
    godot::Vector3 wildlife_ground(int species, const godot::Vector3 &direction) const;
    godot::Vector3 wildlife_spot(int species, const godot::Vector3 &direction, double exaggeration) const;
    godot::PackedVector3Array wildlife_range(const godot::String &species, int most) const;
    godot::Array wildlife_at(const godot::Vector3 &direction) const;
    int wildlife_kinds() const;
    godot::Dictionary wildlife_info(int species) const;
    godot::PackedVector3Array wildlife_near(int species, const godot::Vector3 &direction, int most) const;
    godot::Array wildlife_kept(int group) const;    // the animals a place keeps or has tamed
    godot::Array wildlife_lore(int people) const;   // what a people knows of the animals of its land
    godot::Dictionary water_at(const godot::Vector3 &direction) const;
    static godot::Dictionary shaping_rules();
    godot::Ref<godot::Image> marks_image() const;
    static constexpr int kChart = 1024, kChartRim = 2;
    godot::Array relief_chart();
    void forget_relief_chart();
    godot::Ref<godot::Image> worn_land_image();
    static godot::TypedArray<godot::Image> paint_noise_slices();
    godot::PackedInt32Array tile_revisions(const godot::PackedInt64Array &keys) const;
    godot::Dictionary flow_lines(int kind, double spacing_km, double height) const;
    // Part 2 (sprint 5): begin the age of life, name the species, pay for rain.
    void commit();
    // The age of life (sim_ages.cpp): begin it, go on from a chapter, take back what was done to one.
    void begin_ages();
    void advance_age(int stage, bool to_the_end = false);
    void restore_age();
    godot::PackedByteArray get_texture_survival() const;
    int64_t get_texture_survival_key() const;
    void choose_refuge(int kind);
    void herd_passage(int change);
    void glaciation(bool cross);
    void name_species(const godot::String &name);
    void rain(const godot::Vector3 &direction, int turn = 0);
    // {ready, reason, locks: [{id, name, value}], seeds: [{id, title, text, advantage}]} (synchronous).
    godot::Dictionary preview_commit();
    // Where the story begins: choose the start (before the commit), read one place for the picker, and the eons' pick.
    void choose_start(const godot::Vector3 &direction);
    godot::Dictionary start_reading(const godot::Vector3 &direction);
    godot::Dictionary start_suggestion();
    godot::PackedByteArray start_floor_map(int width, int height);
    godot::Dictionary hardship_area(const godot::Vector3 &where) const;
    godot::Array hardship_maps() const;
    godot::PackedByteArray hardship_change_map(int layer) const;
    static godot::Array hardship_presets();
    static godot::Vector2 hardship_time_range();
    // Sprint 6: the second weather tool, how often time stops, the next
    // event, and a weather tool's preview at a place (tool -1: none; the
    // preview arrives in later snapshots under state.preview).
    void clear_skies(const godot::Vector3 &direction, int turn = 0);
    void set_attention(int level);
    void set_news_override(int kind, int mode);
    void run_to_event();
    void run_until(int goal);  // RunUntil
    void set_tool_preview(int tool, const godot::Vector3 &direction, int turn = 0);
    // Sprint 7: move the river nearest a place through it (the preview is
    // tool 2 of set_tool_preview, in later snapshots under state.river_preview),
    // and rename a people.
    void move_river(const godot::Vector3 &direction);
    void rename_people(int people, const godot::String &name);
    // Towns and Cities: rename what the world named. `kind` is a NameKind: 0 a place (a group id),
    // 1 the region at `where`, 2 a volcano and 3 a fault (feature ids), 4 a Great Person (index in lives).
    void rename(int kind, int id, const godot::Vector3 &where, const godot::String &name);
    // The region at a direction: {id, name} (the player's name, or the world's).
    godot::Dictionary region_at(const godot::Vector3 &direction) const;
    // Sprint 10: raise or lower the ground at a place by `step_m` at its
    // centre, and lay bare salt in a dry hollow. Their previews are tools 3
    // and 4 of set_tool_preview (state.shape_preview, state.reveal_preview);
    // the brush's direction and depth for its preview go by set_shape_preview.
    void shape_land(const godot::Vector3 &direction, bool raise, double step_m, int rings = 0);
    // Sandbox and Chronicles (sim/modes.h, sim/play.h).
    void choose_mode(int mode);
    void edit_resource(int kind, int good, bool add, const godot::Vector3 &direction, int rings, double amount, int group,
                       double quoted_cost = -1.0, int quoted_edits = -1);
    void generation_jump(bool start, double years = 0.0);
    godot::Dictionary jump_progress() const;
    godot::Dictionary resource_site(const godot::Vector3 &direction, int rings);
    godot::Dictionary get_salt_reading(int group);
    // What an Acumen choice would be judged by, before it is paid for: {goal, caveat} (empty: nothing to judge).
    godot::Dictionary inspire_goal(int group, int choice) const;
    godot::Dictionary peace_council_goal(int war_record) const;
    godot::Dictionary food_advice(int group);
    godot::Dictionary route_story(int a, int b);
    godot::Dictionary plan_resource(int kind, int good, bool add, const godot::Vector3 &direction, int rings, double amount,
                                    int group);
    void next_season();
    void light_flame(int32_t group, bool pass);
    void flame_year();
    void third_path(int32_t forecast, const godot::Vector3 &site, const godot::String &place);
    godot::Array get_branches() const;
    godot::Dictionary first_gift() const;
    static godot::Array flame_futures(const godot::PackedByteArray &bytes, int32_t group);
    void climate(int32_t tool, const godot::Vector3 &direction, int turn);
    void inspire(int32_t group, int32_t choice);
    void hold_peace_council(int32_t war_record);
    void accept_challenge(int32_t id);
    void observe_challenge(int32_t cell);
    void make_promise(int32_t choice);
    void reveal_salt(const godot::Vector3 &direction);
    // Restless Ground: Part 1's plate edits (edit: 0 push, 1 split, 2 weld,
    // 3 plume; `from` matters for push and split), Part 2's easing of the
    // ground, the plates as a picture and as a list, the ground at a place.
    void edit_plates(int edit, const godot::Vector3 &from, const godot::Vector3 &to, double rate_mm);
    void ease_ground(const godot::Vector3 &direction);
    // Powers That Grow: a spring, a pass (open or closed), plague or blight, by dock index.
    void use_power(int tool, const godot::Vector3 &direction, bool open);
    godot::PackedByteArray plate_map(int width, int height) const;
    godot::Dictionary plate_info() const;
    godot::PackedByteArray knowledge_map(int k, int width, int height) const;  // Capabilities You Can See
    godot::Array knowledge_info() const;
    // A Ledger for a Growing World (sim/ledger.h): a society view's picture, the ledger's rows,
    // and following a place or a people. Both getters read the held snapshot and may run on a worker thread.
    godot::PackedByteArray society_map(int view, int width, int height) const;
    godot::Dictionary ledger_book() const;
    void follow(int kind, int id, bool on);
    godot::Dictionary ground_at(const godot::Vector3 &direction) const;
    static godot::Dictionary plate_rules();
    void set_shape_preview(bool raise, double step_m, int rings = 0);
    // The chronicles: the latest voices, oldest first.
    godot::Array get_voices() const;
    godot::Array get_recurring_voices(bool with_history = false, int cell = -1, int role = -1) const;
    godot::Array get_recurring_markers(godot::Vector3 center, double radius, godot::Vector3 focus, int limit) const;
    // Texture G (Part 2): the society's last season on the known land.
    godot::PackedByteArray get_texture_g() const;
    int64_t get_texture_g_key() const;
    // Texture H (Part 2): per-hex culture ID, secondary ID, population density, and flags.
    godot::PackedByteArray get_texture_h() const;
    int64_t get_texture_h_key() const;
    // Zero-allocation GPU texture synchronization: reuses persistent CPU staging
    // buffers and Image wrappers, issuing in-place ImageTexture::update() calls
    // without allocating per-tick byte arrays or stalling the render thread.
    void sync_gpu_textures(const godot::Ref<godot::ImageTexture> &tex_a,
                           const godot::Ref<godot::ImageTexture> &tex_b,
                           const godot::Ref<godot::ImageTexture> &tex_c,
                           const godot::Ref<godot::ImageTexture> &tex_d,
                           const godot::Ref<godot::ImageTexture> &tex_e,
                           const godot::Ref<godot::ImageTexture> &tex_f, int mask);
    void sync_gpu_texture_g(const godot::Ref<godot::ImageTexture> &tex_g);
    void sync_gpu_texture_h(const godot::Ref<godot::ImageTexture> &tex_h);
    godot::PackedByteArray get_texture_known() const;
    int64_t get_texture_known_key() const;
    void sync_gpu_texture_known(const godot::Ref<godot::ImageTexture> &tex_known);
    godot::PackedByteArray get_texture_lake() const;
    int64_t get_texture_lake_key() const;
    void sync_gpu_texture_lake(const godot::Ref<godot::ImageTexture> &tex_lake);
    bool knows_place(const godot::Vector3 &dir) const;
    double known_detail_at(const godot::Vector3 &dir) const;
    godot::Vector3 nearest_known_place(const godot::Vector3 &dir) const;
    int tile_terrain_state(int face, int level, int tx, int ty) const;
    godot::Dictionary select_terrain_tiles(const godot::Vector3 &cam_pos, double cam_dist,
                                           const godot::Array &frustum_planes, bool use_frustum,
                                           double split_factor, double disp_margin) const;
    godot::Ref<godot::Image> basin_map() const;
    godot::Array surface_cut(const godot::PackedInt64Array &roots, const godot::PackedInt64Array &resident,
                             const godot::Vector3 &target, double distance) const;
    void discard_terrain_tile(int64_t key);
    godot::Vector3 surface_hit(const godot::Vector3 &origin, const godot::Vector3 &offset,
                               const godot::Vector3 &ray, double exaggeration, double limit) const;
    godot::Dictionary build_terrain_tile_arrays(int face, int level, int tx, int ty, int side, double exaggeration);
    godot::PackedInt32Array get_terrain_tile_indices(int side, int stitch_mask) const;
    godot::Dictionary commit_terrain_tiles(const godot::PackedInt32Array &faces, const godot::PackedInt32Array &levels,
                                           const godot::PackedInt32Array &txs, const godot::PackedInt32Array &tys,
                                           const godot::PackedInt64Array &revisions = godot::PackedInt64Array());
    void clear_terrain_tiles();
    // The known land's rivers: {from, to: directions; flow_km3, ratio}.
    godot::Dictionary get_rivers() const;
    // The record of crises and interventions, and the dials over time.
    godot::Array get_record() const;
    godot::Dictionary get_chronicle(const godot::Dictionary &query) const;
    godot::Dictionary get_record_story(int id) const;
    godot::Dictionary record_entry(const societas::RecordEntry &e) const;
    godot::Array get_news_feed() const;
    godot::Array get_weather_traces() const;
    godot::Dictionary get_scores() const;
    // The experimental model of early peoples, for its playtest panel (sim_dawn.cpp). {on: false} in any other world.
    godot::Dictionary get_dawn_view(const godot::Vector3 &near, double since = -1.0, int most = 8) const;
    // Sprint 11: on demand, not in every state: open routes that carried at least `min_carried` a
    // year (0: all), and closed ones on the map for a while (with `with_closed`; else only by sea).
    godot::Array get_trade_routes(double min_carried = 0.0, bool with_closed = true) const;
    godot::Dictionary get_trade_manifest(int id) const;
    godot::Dictionary get_reserve_charter(int id) const;
    godot::Dictionary get_acumen_project(int group, int kind) const;
    godot::Dictionary get_census() const;
    godot::Array get_industry_lines() const;
    godot::Dictionary get_atlas() const;
    godot::Dictionary get_historical_atlas_index() const;
    godot::Dictionary get_historical_atlas_subject(const godot::String &kind, const godot::Variant &id) const;
    // Planetwide sprint: the routes (as get_trade_routes(0, true)) and the pairs of villages
    // they join, which the view drew and laid out from: {routes, pairs: {key: {a, b, sea,
    // routes, path, wet, modes, open, traffic, main_good, main_amount, sig, wet_first,
    // wet_last}}}. A pair is the routes between the same two villages along the same way,
    // its path from the lower id; a closed route shows for `shown_closed_years`.
    // The land as it is drawn close up, whether or not it is drawn now: metres above the sea at each
    // direction, the water's surface on a lake, below 0 only in the sea (DrawnLand, with the valleys of
    // the rivers last built). For what is laid out before the camera gets there: a flight, the shore it
    // ends at.
    godot::PackedFloat32Array drawn_heights(const godot::PackedVector3Array &directions) const;
    // Safe to call from a worker thread, as surface_points is.
    godot::Dictionary get_trade_view(double now_years, double shown_closed_years) const;
    godot::Dictionary get_economy(int group) const;
    godot::Dictionary get_town_activity() const;
    godot::Dictionary get_place_ways(int group) const;  // what a place knows, uses and is working out, for its page
    godot::Dictionary get_way_story(int group, int practice, int annal_id = -1) const;  // phase 2: why here, why not, where from, what followed
    godot::Dictionary get_culture(int people) const;  // knowledge travels: on demand, for the people card
    // `lift` raises each point along its own up (globe radii). Coast tests can sample unclamped relief.
    godot::PackedVector3Array surface_points(const godot::Vector3 &center, double radius_km,
                                             const godot::PackedVector3Array &directions, double exaggeration,
                                             bool detail, double lift = 0.0, bool clamp_sea = true) const;
    // Drawn points and raw elevations (metres) from the same terrain snapshot, and each point's distance
    // from the planet's centre in doubles (the float32 points are good to 0.4 m: placements needing
    // better take the direction and this radius).
    godot::Array land_samples(const godot::Vector3 &center, double radius_km,
                              const godot::PackedVector3Array &directions, double exaggeration) const;
    // How far the ground stands above points on placed models, in metres, measured in doubles. `xforms`
    // holds MultiMesh transforms (rows of the basis, the origin in columns 3, 7 and 11) starting at each
    // of `offsets`, relative to `anchors[i]` (the node's position; empty: the planet's centre); every
    // model-space point of `locals` is taken through each. Two values per pair, instance-major: against
    // the modelled ground, then against the streamed tile's triangle as stored (NaN off the streamed
    // tiles). Positive: the point is buried.
    godot::PackedFloat64Array ground_gaps(const godot::PackedFloat32Array &xforms, const godot::PackedInt32Array &offsets,
                                          const godot::PackedVector3Array &anchors, const godot::PackedVector3Array &locals,
                                          double exaggeration) const;
    // How far each stored (float32) origin, relative to `anchors[i]` (empty: the planet's centre), sits
    // from the origin its placement meant, in metres, the intent taken in doubles: the modelled ground
    // along `directions[i]`, raised by `lifts[i]` (planet radii) along it. Two values per origin: the
    // radial part (positive: stored higher) and the whole distance. The audit's measure of what the
    // stored positions cost a placed model.
    // While on, scenery_fit_tile adds "rounding" to each tile it fits: per kept instance, how far
    // rounding its origin to float32 moved it from the origin meant (radial part, whole distance, metres).
    void set_placement_audit(bool on) { placement_audit_ = on; }
    godot::PackedFloat64Array placement_rounding(const godot::Vector3 &center, double radius_km,
                                                 const godot::PackedVector3Array &directions,
                                                 const godot::PackedFloat64Array &lifts,
                                                 const godot::PackedVector3Array &origins,
                                                 const godot::PackedVector3Array &anchors, double exaggeration) const;
    // Planetwide sprint: culling many spheres in one call (the view's routes). The indices, in
    // order, of the spheres (centres, radii) that can show within `angle` radians of the ray
    // from `origin` along `direction`.
    // [indices, nearest]: the spheres inside the frustum `planes` as CameraCull.includes tests
    // them (radius plus the eye's distance times `turn_margin`), in order, and how near each
    // comes to `eye` (0 when the eye is inside it).
    static godot::Array spheres_in_view(const godot::Array &planes, const godot::Vector3 &eye, double turn_margin,
                                        const godot::PackedVector3Array &centres,
                                        const godot::PackedFloat32Array &radii);
    // {sha, date, dirty}: the commit this build came from (the title screen shows it).
    static godot::Dictionary build_info();
    godot::PackedByteArray get_texture_f() const;
    int64_t get_texture_f_key() const;
    // The rules of Part 2: mana, the tools (cost, reach, length, strength),
    // the speeds, the triggers that earn mana.
    static godot::Dictionary society_rules();
    // A Ledger for a Growing World: the names the ledger and the society views' legends use, from the core.
    static godot::Dictionary ledger_rules();
    void load_bytes(const godot::PackedByteArray &bytes);
    void run_ticks_now(int ticks);

    // Snapshot access.
    int64_t latest_version() const;
    int64_t fetch_snapshot();
    int64_t latest_preview_version() const;
    godot::Dictionary fetch_preview();
    godot::Dictionary get_state() const;
    godot::Dictionary get_frame_state() const;
    godot::Array get_groups() const;
    godot::Dictionary get_group(int id) const;
    godot::Dictionary get_group_exposure(int id) const;
    // What a village's people are living through (sim/street_life.h), by group id: the shared, read-only
    // reading the street view draws and any other view may ask for. Ids that are gone are left out.
    godot::Dictionary get_street_readings(const godot::PackedInt32Array &ids) const;
    godot::Array get_trouble_groups() const;
    godot::Array get_drifting_groups() const;
    godot::Dictionary get_land_use() const;
    godot::Array get_groups_for_layout(const godot::PackedInt32Array &ids) const;
    // Spatial mirrors and C++ accelerated view pipelines.
    double river_clearance(const godot::Vector3 &dir) const;
    godot::Array river_nearest(const godot::Vector3 &dir) const;
    godot::PackedVector3Array river_banks(const godot::Vector3 &dir, double margin_km) const;
    bool river_covers_footprint(const godot::PackedVector3Array &corners, double margin_km) const;
    godot::Dictionary build_river_geometry(int64_t serial, double planet_km, const godot::Vector3 &cam_target,
                                           double window_km);
    godot::Dictionary survey_rivers() const;
    godot::Dictionary survey_ground() const;  // (ground_survey.cpp)
    // Where a harbour lies for a place at `from` whose sea is towards `sea` (sim/shore_site.h). Empty: nowhere.
    godot::Dictionary find_shore(const godot::Vector3 &from, const godot::Vector3 &sea) const;
    static double close_relief();  // how many times its height the land is drawn close up (buildable::kCloseRelief)
    godot::Array waterfalls_near(const godot::Vector3 &dir, double within_km) const;
    godot::Dictionary dry_bed(const godot::PackedVector3Array &districts, double flow_km3) const;
    godot::Dictionary prepare_river_gpu_window(const godot::Vector3 &cam_target, double planet_km,
                                               double window_km) const;
    godot::Array project_river_courses(int64_t geo_serial, int64_t passage_serial,
                                       const godot::Vector3 &known_center, double known_radius_km,
                                       double exaggeration, double lift);
    bool sync_river_passages_from_snapshot();
    double get_river_ratio(int index) const;
    double soundscape_hearth_presence(const godot::Vector3 &focus, double radius_km, bool fire_active, int bearer_id) const;
    void sync_solid_clearance(int64_t serial, double cell_step, const godot::PackedVector3Array &mins,
                              const godot::PackedVector3Array &sizes);
    void sync_road_clearance(int64_t serial, double cell_step, const godot::PackedVector3Array &mins,
                             const godot::PackedVector3Array &sizes);
    void sync_village_people_texture(const godot::Ref<godot::ImageTexture> &tex);
    void sync_village_food_texture(const godot::Ref<godot::ImageTexture> &tex);
    godot::Ref<godot::ImageTexture> sync_river_state_texture(const godot::Ref<godot::ImageTexture> &tex);
    godot::Dictionary prepare_trade_view(double now_years, double shown_closed_years,
                                         const godot::Vector3 &known_center, double known_radius_km,
                                         double exaggeration, double lift, bool close, int band,
                                         int64_t land_serial, int grid_generation,
                                         const godot::PackedInt64Array &prev_chunk_hashes = godot::PackedInt64Array());
    godot::Dictionary commit_trade_view_step(const godot::Ref<godot::MultiMesh> &mm_landings,
                                             const godot::Ref<godot::MultiMesh> &mm_landings1,
                                             const godot::Ref<godot::MultiMesh> &mm_transfers,
                                             const godot::Ref<godot::MultiMesh> &mm_transfers1,
                                             int step_mask);
    void clear_trade_view();
    godot::Dictionary build_trade_line_chunks(int band, double planet_km,
                                              const godot::PackedInt64Array &prev_chunk_hashes = godot::PackedInt64Array()) const;
    godot::PackedInt32Array step_town_activity(const godot::Array &towns, const godot::Array &bounds,
        const godot::Array &meshes, double phase, bool moving, double planet_km, double sea,
        const godot::Vector3 &eye, const godot::Array &planes, double turn_margin,
        const godot::Vector3 &anchor = godot::Vector3());
    // The people of the one place the camera is close to (street_life.gd). `routes` run in metres east and
    // north of the site, z the ground's radius above `ground_r` in metres; `actors` holds kFolkStride numbers
    // each. The crew before goes on until each of its people has left. `now` runs in seconds.
    void set_street_folk(const godot::Vector3 &site, double ground_r, const godot::Array &routes,
                         const godot::PackedFloat32Array &actors, double now, bool at_once);
    int step_street_folk(const godot::Ref<godot::MultiMesh> &mm, double now, double planet_km, int biome,
                         const godot::Vector3 &eye, const godot::Array &planes, double turn_margin,
                         const godot::Vector3 &anchor);
    godot::PackedVector3Array street_folk_at(double now) const;  // where each stands (for tests): metres as routes
    godot::PackedInt32Array step_trade_traffic(
        double phase, double planet_km, double range_scale, double sea_r, double exaggeration,
        const godot::Vector3 &known_center, double known_radius_km, bool close, bool show_dots, bool has_hull0,
        const godot::AABB &sea_hull_bounds, const godot::AABB &wagon_bounds, const godot::AABB &skiff_bounds,
        const godot::Vector3 &cam_pos, const godot::Array &frustum_planes, double turn_margin,
        const godot::Ref<godot::MultiMesh> &mm_boats0, const godot::Ref<godot::MultiMesh> &mm_boats1,
        const godot::Ref<godot::MultiMesh> &mm_wakes, const godot::Ref<godot::MultiMesh> &mm_dots,
        const godot::Ref<godot::MultiMesh> &mm_wagons0, const godot::Ref<godot::MultiMesh> &mm_wagons1,
        const godot::Ref<godot::MultiMesh> &mm_skiffs0, const godot::Ref<godot::MultiMesh> &mm_skiffs1,
        const godot::Ref<godot::MultiMesh> &mm_skiff_wakes, const godot::Vector3 &anchor = godot::Vector3());
    godot::Dictionary hover_trade_route(const godot::Vector2 &screen, const godot::Transform3D &camera,
                                          const godot::Projection &projection, const godot::Vector2 &viewport_size,
                                          double near_plane, double px, const godot::Vector3 &ray_origin,
                                          const godot::Vector3 &ray_dir, double ray_angle) const;
    godot::Array get_sea_landings() const;
    // River crossings (sim/crossings.h): where open routes cross a river and every bridge, as the simulation has them.
    godot::Array get_river_crossings() const;
    // The same crossings within `reach_km` of `focus`, each where a drawn road meets the drawn river (`a` and `b`
    // the last dry places on the road). One that no road goes over now keeps its cell's place, `on_road` false.
    // Lays the roads (lay_roads) if they have changed: ask from a worker. The key changes when the answer does.
    int64_t get_crossing_places_key() const;
    // Whether the roads have been laid past the rivers as they now run. If not, laying them takes a tenth of a second
    // or more: ask for them from a worker.
    bool roads_laid() const;
    godot::Array get_crossing_places(const godot::Vector3 &focus, double reach_km) const;
    // How far the fields have come from the bounds they had to the ones they are given (0..1, 1 at rest), the clouds
    // from the cover they had to the season's (clouds.gdshader), and the snow and ice likewise (season_ice).
    double fields_shown() const;
    double clouds_shown() const;
    double snow_shown() const;
    godot::Array get_trade_road_edges() const;
    godot::Dictionary build_territory_meshes(const godot::Vector3 &center, double radius_km, double exaggeration,
                                             bool detail, double lift, const godot::String &cache_key,
                                             const godot::PackedColorArray &palette, double outline_width_km);
    godot::Ref<godot::ImageTexture> sync_settlements_full(
        const godot::Ref<godot::MultiMesh> &mm, const godot::Ref<godot::ImageTexture> &cluster_tex,
        const godot::Vector3 &known_center, double known_radius_km, double exaggeration, bool close,
        const godot::String &place_key, int64_t look_serial, const godot::PackedInt32Array &look_people_ids,
        const godot::PackedColorArray &wall_colours, const godot::PackedColorArray &roof_colours);
    godot::Ref<godot::ImageTexture> sync_farm_layout();
    bool prepare_farm_layout(bool ease = false);
    godot::Ref<godot::ImageTexture> commit_farm_layout();
    godot::Dictionary sync_land_sites(int64_t land_serial, int64_t river_moves);
    void prefetch_land_sites();
    bool prepare_land_sites(int64_t land_serial, int64_t river_moves);
    godot::Dictionary commit_land_sites();
    godot::Dictionary get_label_candidates(int64_t cached_key, const godot::Vector3 &known_center,
                                           double known_radius_km, double exaggeration, bool close) const;
    int land_people_at(const godot::Vector3 &dir) const;
    void clear_village_sites();
    // The outlying places of a settled district as they are lived in now (sim/settlements.h, namespace
    // outlying): [their directions, their people], the largest first. Empty for a band or a camp.
    godot::Array outlying_places(int group_id) const;
    // The streets and plots of a district's main place (k = -1) or its k-th outlying one (sim/town_plan.h),
    // metres east and north of its "site": "homes", "yards" and "compounds" hold 7 numbers a plot (x, y,
    // facing, age, kind and marks, serial, metres to the water), "homes" as far as the place ever reached and "lived"
    // of them lived in. Empty for a band or a camp. Any thread.
    godot::Dictionary town_plan(int group_id, int k) const;
    // Lays out the main places of these groups side by side, for the town_plan calls that follow.
    void set_place_layout_cancelled(bool stop) { place_layout_cancelled_.store(stop, std::memory_order_relaxed); }
    bool place_layout_cancelled() const { return place_layout_cancelled_.load(std::memory_order_relaxed); }
    void lay_out_places(const godot::PackedInt32Array &group_ids) const;
    // The places within `range_km` of `focus` as last laid out by places_diff, nearest first: [group ids,
    // their k as in town_plan, signatures of all their homes and yards depend on, directions].
    godot::Array near_places(const godot::Vector3 &focus, double range_km) const;
    int place_on_ground(const godot::Vector3 &dir) const;  // the place whose built-up ground (hamlets too) holds a direction, -1 for none
    int town_ground_serial() const { return town_ground_serial_; }
    godot::Dictionary nearest_settlement_on_screen(const godot::Vector2 &screen, const godot::Transform3D &camera,
                                                   const godot::Projection &projection,
                                                   const godot::Vector2 &viewport_size, double near_plane,
                                                   double max_px) const;
    static int nearest_point_on_screen(const godot::PackedVector3Array &points, const godot::Vector2 &screen,
                                       const godot::Transform3D &camera, const godot::Projection &projection,
                                       const godot::Vector2 &viewport_size, double near_plane, double max_px);
    godot::Ref<godot::Image> continent_map_image_with_villages(const godot::Vector3 &center, double half_span_km, int px,
                                                               const godot::PackedColorArray &people_colours,
                                                               double tint) const;
    void places_reset_diff();
    godot::Dictionary places_diff(const godot::String &geo_key, const godot::Vector3 &focus, double range_km);
    // Joins instance buffers (16 floats each) into `mm`, adding `offsets[i]` (if given) to the origins of
    // buffers[i]: each buffer is stored about its own anchor, and offsets[i] is that anchor less the node's.
    int upload_place_multimesh(const godot::Ref<godot::MultiMesh> &mm, const godot::Array &buffers,
                               const godot::PackedVector3Array &offsets = godot::PackedVector3Array());
    // A copy of an instance buffer (16 floats each) with `offset` added to every origin.
    static godot::PackedFloat32Array offset_instances(const godot::PackedFloat32Array &buffer, const godot::Vector3 &offset);
    // Merges per-chunk road ribbon geometry arrays [verts, norms, uvs, cols] into one ArrayMesh array,
    // offsetting each chunk's chunk-local vertices by `offsets[i]` (chunk.centre - draw_at).
    static godot::Array merge_road_meshes(const godot::Array &geos, const godot::PackedVector3Array &offsets);
    // C++ PlacesView chunk index & band assignment (replaces per-frame GDScript dictionary loops).
    void sync_place_chunk_index(const godot::PackedInt32Array &key_tier_bits,
                                const godot::PackedInt32Array &chunk_ids,
                                const godot::PackedVector3Array &centres,
                                const godot::PackedFloat32Array &radii,
                                const godot::PackedInt32Array &tier_masks,
                                const godot::PackedByteArray &flags,
                                const godot::PackedInt32Array &chunk_key_starts,
                                const godot::PackedInt32Array &chunk_keys);
    void reset_place_band_sigs(bool clear_all = false);
    godot::Dictionary assign_place_bands(const godot::Array &planes, const godot::Vector3 &eye,
                                         double turn_margin, double planet_km,
                                         const godot::PackedFloat32Array &limits_km,
                                         const godot::PackedFloat32Array &lod0_in_km,
                                         const godot::PackedFloat32Array &lod0_out_km,
                                         const godot::PackedFloat32Array &lod1_min_km,
                                         double near_road_km, bool force, bool initial);
    godot::Array build_far_road_mesh(double planet_km);
    godot::Array build_far_road_buckets(double planet_km, int bucket_count);
    godot::Dictionary ruin_placement(const godot::Vector3 &mark_dir, int mark_cell, int rank, double extent,
                                     double rot, const godot::Vector3 &toward_dir, double planet_km,
                                     double place_scale, bool compute_way, double near_limit, double road_limit,
                                     const godot::Vector3 &known_center, double known_radius_km,
                                     double exaggeration) const;
    godot::Dictionary scenery_fit_tile(const godot::Vector3 &known_center, double known_radius_km, double exaggeration,
                                       double sea_m, double dry_min_m, double planet_km,
                                       const godot::PackedStringArray &ordered_keys,
                                       const godot::PackedVector3Array &bound_pos,
                                       const godot::PackedVector3Array &bound_size, const godot::PackedByteArray &broad_flags,
                                       const godot::PackedByteArray &reeds_flags, const godot::Dictionary &items_in,
                                       const godot::Vector3 &anchor) const;
    godot::Dictionary scenery_filter_clearances(const godot::AABB &tile_bounds, const godot::PackedStringArray &keys,
                                                const godot::PackedVector3Array &bound_pos,
                                                const godot::PackedVector3Array &bound_size,
                                                const godot::Dictionary &items_in, const godot::Vector3 &anchor) const;
    godot::Dictionary build_map_glyphs(int level, const godot::Vector3 &center, double rho, double planet_km) const;
    godot::Dictionary get_history() const;
    godot::PackedByteArray get_texture_a() const;
    godot::PackedByteArray get_texture_b() const;
    godot::PackedByteArray get_texture_c() const;
    godot::PackedByteArray get_texture_d() const;
    godot::PackedByteArray get_texture_e() const;
    int64_t get_texture_e_key() const;
    int64_t get_texture_ad_key() const;
    int64_t get_texture_c_key() const;
    int64_t planet_requested() const;
    int get_texture_width() const;
    int get_texture_height() const;
    godot::Array get_mesh_arrays() const;         // hex fans: crisp cells (developer mode)
    godot::Array get_smooth_tiles() const;
    godot::Array get_cloud_tiles() const;
    // A globe tile's reach, for culling: {dir, ang (radians), cover (the 384 x 64 cube-face
    // cells it touches; only with want_cover)}. Safe to call from a worker thread.
    static godot::Dictionary tile_reach(const godot::PackedVector3Array &verts, const godot::Vector3 &middle, bool want_cover);
    godot::Array get_smooth_mesh_arrays() const;  // cell-center triangles: no visible hexes
    godot::Dictionary get_map_lookup(int width, int height) const;  // the mini maps: cells and weights per pixel
    int cell_at(const godot::Vector3 &direction) const;
    godot::Dictionary cell_info(int cell) const;
    // Sprint 11: for the continent map: each direction's district and its height above the sea (the globe's surface).
    godot::Dictionary map_samples(const godot::PackedVector3Array &dirs, bool with_height = true) const;
    godot::Vector3 cell_center(int cell) const;

    // Synchronous queries (wait for the current tick).
    godot::Dictionary explain(int cell);
    void set_watched_cell(int cell);
    godot::Dictionary get_watched_explanation() const;
    godot::PackedByteArray save_bytes();
    // Where the planet is saved at the first warning sign of a runaway (SimRunner::keep_safe_point).
    void keep_safe_point(const godot::String &path, const godot::String &name);
    // Saves on the sim thread to an absolute path (see SimRunner::save_to_file).
    void save_to_file(const godot::String &path, const godot::String &name, const godot::String &saved_at,
                      const godot::String &previous_path);
    // {ok, error, version, name, saved_at, time_years, summary} from a save's first bytes.
    static godot::Dictionary read_save_info(const godot::PackedByteArray &head);

    static godot::PackedStringArray speed_names();
    static godot::PackedFloat64Array speed_values();
    static godot::PackedStringArray biome_names();
    // The preset tables: [{id, name, options: [{id, name, summary, difficulty}], earth_like}]
    static godot::Array preset_table();
    // {text, harder_choices, harshest} for a {axis_id: option_id} choice.
    static godot::Dictionary summarize_presets(const godot::Dictionary &choice);

private:
    struct GpuTexChannel {
        godot::Ref<godot::Image> image;
        int width = 0;
        int height = 0;
        godot::Image::Format format = godot::Image::FORMAT_RGBA8;
    };
    static void upload_gpu_channel(GpuTexChannel &ch, const godot::Ref<godot::ImageTexture> &tex,
                                   const void *src, size_t byte_count, int w, int h,
                                   godot::Image::Format fmt, const std::function<void(uint8_t *)> &edit = {});
    void ease_seasons(uint16_t *texels, const societas::Snapshot &s, bool ease);
    godot::Dictionary build_state_impl(bool include_bulk) const;
    godot::Dictionary shaping_state(const societas::Snapshot &s) const;
    godot::Dictionary journey_state(const societas::Snapshot &s) const;
    static godot::Array chapters_array(const std::vector<societas::Chapter> &chapters);
    static int32_t tile_revision_of(const societas::Snapshot &s, const std::shared_ptr<const std::vector<uint32_t>> &rivers,
                                    const societas::TerrainTileKey &key);
    void drop_rivers_of_another_planet(uint64_t planet);
    static std::vector<uint64_t> river_prints_of(const societas_bindings::RiverMaskMirror &next);
    void note_river_change(std::vector<uint64_t> prints);
    void fill_preview_dicts(godot::Dictionary &d, const societas::PreviewSnapshot &pv,
                            const societas::Snapshot &s) const;
    bool update_river_passages(int64_t passage_serial, const godot::PackedByteArray &passages);
    void fill_settlement_buffer(const societas::Snapshot &s, const std::vector<godot::Vector3> &pts,
                                double exaggeration, bool close, const godot::Ref<godot::MultiMesh> &mm);
    societas::storms::ViewClock weather_clock_;
    std::shared_ptr<const societas::storms::Regime> weather_regime_, weather_before_;
    std::vector<societas::storms::Now> weather_now_;
    // The preview's summary of the newest climate asked about, and the one held to compare with.
    mutable std::mutex forecast_mu_;
    std::shared_ptr<const societas::forecast::Summary> forecast_now_, forecast_held_;
    uint64_t weather_planet_ = 0;
    std::shared_ptr<const societas::Snapshot> current_snapshot() const {
        std::lock_guard<std::mutex> lock(held_mu_);
        return held_;
    }
    societas::PlanetParams params_from(const godot::Dictionary &d, const societas::PlanetParams &base) const;
    std::unique_ptr<societas::SimRunner> runner_;
    mutable std::mutex held_mu_;
    std::shared_ptr<const societas::Snapshot> held_;
    std::shared_ptr<const societas::PreviewSnapshot> held_preview_;
    GpuTexChannel gpu_a_, gpu_b_, gpu_c_, gpu_d_, gpu_e_, gpu_f_, gpu_g_, gpu_h_, gpu_known_, gpu_lake_;
    // The cloud over each cell as it was when the last season's came, and that season's: the cover goes from the one
    // to the other over some seconds, or the whole sky would come and go with the seasons at years a second. The snow
    // and ice on it go the same way.
    std::vector<float> cloud_from_, cloud_to_, ice_from_, ice_to_;
    uint64_t seasons_since_ms_ = 0;
    int seasons_grid_ = -1;  // the world they are of
    GpuTexChannel village_people_tex_, village_food_tex_, river_state_tex_, cluster_look_tex_;
    mutable std::mutex farm_mu_;
    godot::Ref<godot::ImageTexture> farm_layout_;
    godot::Ref<godot::Image> farm_img_;
    godot::Ref<godot::Image> pending_farm_img_;
    uint64_t pending_farm_key_ = 0;
    // How far each place's fields reach, km, by group and place, and from where they set out: fields spread (and
    // are given up) over a few seconds of play, so that at years a second the land changes plot by plot and not
    // in leaps. As committed, and as prepared for the next.
    struct Reach {
        float from = 0.0f, to = 0.0f;
    };
    std::unordered_map<uint64_t, Reach> reach_, pending_reach_;
    bool pending_moving_ = false;
    std::atomic<uint64_t> reach_since_ms_{0};
    uint64_t farm_key_ = 0;
    // The ground each main place covers (sync_farm_layout), by cell, kept until the place or its land changes.
    struct BuiltGround {
        uint64_t key = 0;
        bool laid_out = false;  // from its plan; before that, a round of about its size
        std::vector<godot::Vector4> discs;  // direction, radius in km
        // How far each point of a square grid about the site is from that ground, km (below 0 on it): what
        // the ground's shader reads, so that it need not look at every disc.
        int side = 0;
        float step_km = 0.0f;
        std::vector<float> gap_km;
        std::shared_ptr<const std::vector<godot::AABB>> pieces;
    };
    std::unordered_map<int32_t, BuiltGround> built_ground_;
    uint64_t town_ground_key_ = 0;
    uint64_t village_people_hash_ = 0, village_food_hash_ = 0, cluster_look_hash_ = 0;
    int cluster_look_rows_ = 0;
    godot::PackedFloat32Array settlement_buffer_;
    struct CachedTileHeights {
        uint64_t seed = 0;
        int grid_generation = -1;
        double planet_radius_km = 0.0;
        societas::TerrainTileKey key{};
        int64_t ground_revision = 0;
        int side = 0;
        godot::PackedVector3Array vertices;
        godot::AABB bounds;
        double exaggeration = 0;
        bool has_known = false;
        bool all_interior = false;
        float max_morph_err_m = 1e9f;
        bool all_deep_sea = false;
        bool flat_inland = false;
        std::vector<float> height_m;
        std::vector<float> surface_m, shore_km;  // TerrainTile's: empty where there is no lake
        // The height as drawn at (u, v): the ground, or the water over it. `raw`: the ground's own
        // height, always under the sea's level in a lake, as it is in the sea.
        double sample(double u, double v, double sea_m, double scale, uint8_t stitch, double *raw = nullptr,
                      bool float32_vertices = false) const;
    };
    struct ActiveTerrainTiles {
        uint64_t revision = 0;
        std::vector<std::shared_ptr<const CachedTileHeights>> entries;
        std::array<int32_t, 6 * 64 * 64> slot_l6;
        // Slot -2 denotes a refined root. Only those roots need a sparse lookup.
        std::unordered_map<uint64_t, int32_t> leaves;
        int find(int face, double u, double v) const;
        std::vector<uint8_t> stitches;  // parallel to entries
    };
    mutable std::mutex patch_mutex_;
    std::atomic<bool> placement_audit_{false};  // scenery_fit_tile records its float32 rounding (playtest audit)
    uint64_t tile_cache_seed_ = 0;
    int tile_cache_grid_gen_ = -1;
    double tile_cache_planet_km_ = 0.0;
    uint64_t tile_revision_ = 0;
    std::unordered_map<uint64_t, std::shared_ptr<const CachedTileHeights>> tile_heights_cache_;
    std::unordered_map<uint64_t, std::shared_ptr<const CachedTileHeights>> tile_heights_prev_;
    std::shared_ptr<const ActiveTerrainTiles> active_tiles_;
    // surface_points' rule on core directions: each placed on the land as drawn.
    std::vector<societas::Vec3> place_on_land_snap(const societas::Snapshot &s, const godot::Vector3 &center,
                                                   double radius_km, std::vector<societas::Vec3> dirs,
                                                   double exaggeration, bool detail, bool clamp_sea = true,
                                                   std::vector<double> *elevations = nullptr) const;
    // territory_wash's & outline placed points: guarded for worker-thread territory builds.
    mutable std::mutex wash_mu_;
    godot::String wash_key_;
    std::unordered_map<int32_t, int32_t> wash_at_;
    std::vector<godot::Vector3> wash_points_;

    // Spatial mirrors (updated on main thread, snapshotted cleanly by workers).
    mutable std::mutex spatial_mu_;
    std::shared_ptr<const societas_bindings::RiverMaskMirror> river_mask_;
    // Which blocks of ground the last change of channels touched (as GroundWatch counts the land's).
    std::shared_ptr<const std::vector<uint32_t>> river_counts_;
    std::vector<uint64_t> river_prints_;
    uint32_t river_count_ = 0;
    std::atomic<uint64_t> rivers_of_{0};  // the planet (Snapshot::planet_serial) river_mask_ belongs to
    // The small relief's pictures for the globe, and the relief they show (main thread).
    std::array<godot::Ref<godot::Image>, 6> chart_faces_, chart_waters_;
    std::vector<float> chart_ground_;    // the cells' heights and lakes as the pictures show them
    std::vector<uint8_t> chart_kinds_;
    double chart_sea_ = 0.0, chart_radius_ = 0.0;
    uint64_t chart_water_key_ = 0;
    std::shared_ptr<const societas::FineRelief> chart_of_;
    std::shared_ptr<const societas_bindings::ClearanceMirror> solid_clearance_;
    std::shared_ptr<const std::vector<std::pair<godot::Vector3, float>>> kept_clear_;  // (direction, reach on a unit planet)
    std::shared_ptr<const societas_bindings::TownGround> town_ground_;  // the built-up ground of every place
    int town_ground_serial_ = 0;                                         // counts its changes
    std::shared_ptr<const societas_bindings::ClearanceMirror> road_clearance_;
    std::shared_ptr<const societas_bindings::RiverCoursesCache> river_courses_;
    std::shared_ptr<const std::vector<uint8_t>> river_passages_;
    int64_t river_passage_serial_ = 0;
    std::shared_ptr<const societas_bindings::CachedRiverSphere> river_sphere_;

    // TradeView caches (worker builds pending_trade_, main commits to active_trade_).
    mutable std::mutex trade_mu_;
    // The roads laid past the rivers: on the first ask after a change, by a worker (a road that a river winds along
    // takes a millisecond or more). `laid_roads_` alone is what is ready, for the main thread.
    mutable std::mutex laying_mu_;
    mutable std::shared_ptr<const societas_bindings::LaidRoads> laid_roads_;  // under trade_mu_
    mutable std::unordered_map<uint64_t, societas_bindings::RoadLine> road_lines_;  // under laying_mu_: by the way each was laid for
    std::unordered_map<uint64_t, float> way_since_;  // under trade_mu_: when each stretch of a way was first drawn, s
    std::shared_ptr<const societas_bindings::LaidRoads> lay_roads(const societas_bindings::TradeViewData &trade) const;
    mutable std::mutex trade_cache_mu_;
    std::shared_ptr<societas_bindings::TradeViewData> pending_trade_;
    std::shared_ptr<societas_bindings::TradeViewData> active_trade_;
    std::vector<std::shared_ptr<societas_bindings::TradeViewData>> retired_trades_;
    uint64_t dock_mm_hash_ = 0;
    uint64_t cargo_mm_hash_ = 0;
    godot::String trade_placed_geo_key_;
    std::unordered_map<uint64_t, std::vector<godot::Vector3>> trade_placed_cache_;
    mutable std::array<godot::PackedFloat32Array, 16> mm_scratch_;
    // Capabilities You Can See: pack trains on the land routes of villages that
    // do not cart their loads (the wheel); set once by trade_view.gd.
    godot::Ref<godot::MultiMesh> pack_mm0_, pack_mm1_;
    godot::AABB pack_bounds_;
    godot::Ref<godot::MultiMesh> walkers_mm_;  // the people who go with carts and pack trains
public:
    void set_trade_pack_meshes(const godot::Ref<godot::MultiMesh> &mm0, const godot::Ref<godot::MultiMesh> &mm1,
                               const godot::AABB &bounds, const godot::Ref<godot::MultiMesh> &walkers);
    godot::Dictionary trade_way(int route) const;
private:
    societas_bindings::ClearanceMirror trade_occupied_;
    societas_bindings::ClearanceMirror town_occupied_;
    std::vector<societas_bindings::StreetCrew> street_crews_;  // main thread: the crew now, last, and those leaving
    std::shared_ptr<societas_bindings::WildlifeStage> wildlife_stage_;  // main thread
    std::vector<uint32_t> trade_cand_pairs_;
    std::vector<uint32_t> trade_far_buckets_;

    // Settlements & village site override caches.
    struct FarmGeoEntry {
        godot::Vector3 center;
        float reach = 0.0f;
        godot::Vector3 bank_away;
        uint8_t has_bank = 0;
    };
    mutable std::mutex settle_mu_;
    std::vector<societas_bindings::PlacedSettlement> placed_settlements_;
    godot::String settle_pos_key_;
    godot::String settle_pos_base_;  // the part of it a label's placement shares
    std::unordered_map<uint64_t, godot::Vector3> settle_pos_cache_;
    std::unordered_map<int32_t, godot::Vector3> village_site_overrides_;
    std::unordered_map<int32_t, uint64_t> site_keys_;
    // Private until the ordinary site sync consumes the exact same inputs.
    struct SiteChoice {
        int32_t group_id = -1;
        uint64_t key = 0;
        godot::Vector3 site;
        std::vector<godot::Vector3> outlying;
    };
    std::vector<SiteChoice> prefetched_sites_;
    uint64_t prefetched_planet_ = 0;
    int prefetched_grid_ = -1;
    std::weak_ptr<const societas_bindings::RiverMaskMirror> prefetched_water_;
    std::unordered_map<int32_t, std::vector<godot::Vector3>> outlying_sites_;  // group id -> its district's other sites
    std::unordered_map<uint64_t, godot::Vector3> mark_sites_;  // where the places that ended stood, by mark_site_key
    int64_t sites_land_ = 0, sites_rivers_ = 0;                // the land the sites were last read from
    uint64_t village_site_revision_ = 0;
    std::atomic<bool> place_layout_cancelled_{false};
    mutable societas_bindings::PlacePlans place_plans_;
    godot::Dictionary land_sites_cache_;
    bool land_sites_cache_valid_ = false;
    bool pending_sites_dirty_ = false;
    std::vector<int32_t> pending_sites_removed_;
    std::vector<std::pair<int32_t, godot::Vector3>> pending_sites_updated_;
    uint64_t farm_roads_routes_key_ = 0;
    int farm_roads_cells_ = -1;
    std::unordered_map<int, int> farm_roads_cache_;
    std::vector<int32_t> farm_solid_cells_;
    int64_t farm_solid_serial_ = -1;
    int farm_solid_cells_n_ = -1;
    uint64_t farm_geo_key_ = 0;
    std::unordered_map<uint64_t, FarmGeoEntry> farm_geo_cache_;
    std::vector<float> farm_data_buf_;

    // PlacesView layout diff & C++ band index.
    societas_bindings::PlacesDiffState places_diff_;
    struct PlaceBandIndex {
        int32_t key_count = 0;
        std::vector<int32_t> key_tier_bit;
        std::vector<int32_t> chunk_ids;
        std::vector<godot::Vector3> centres;
        std::vector<float> radii;
        std::vector<int32_t> tier_masks;
        std::vector<uint8_t> flags;
        std::vector<int32_t> chunk_key_starts;
        std::vector<int32_t> chunk_keys;
        std::unordered_map<int32_t, int32_t> prev_mid;
        std::unordered_map<int32_t, int32_t> prev_near;
        std::vector<uint64_t> prev_mid_sig;
        std::vector<uint64_t> prev_near_sig;
        std::vector<std::vector<int32_t>> mid_buckets;
        std::vector<std::vector<int32_t>> near_buckets;
    };
    PlaceBandIndex place_bands_;

    godot::PackedFloat32Array place_upload_scratch_;

    // Cached Godot Variants for build_state_impl() so unchanged arrays/dicts
    // (eon, marks, myths, contacts, problems, land_edits, deposits, river_populated)
    // are not rebuilt into fresh Dictionaries and UTF-8 Strings on every snapshot.
    mutable std::mutex state_cache_mu_;
    mutable uint64_t cache_eon_key_ = 0;
    mutable godot::Dictionary cached_eon_;
    mutable uint64_t cache_circ_key_ = 0;
    mutable godot::Array cached_circumstances_;
    mutable uint64_t cache_marks_key_ = 0;
    mutable godot::Array cached_marks_;
    mutable uint64_t cache_myths_key_ = 0;
    mutable godot::Array cached_myths_;
    mutable uint64_t cache_contacts_key_ = 0;
    mutable godot::Array cached_contacts_;
    mutable uint64_t cache_problems_key_ = 0;
    mutable godot::Array cached_problems_;
    mutable uint64_t cache_land_edits_key_ = 0;
    mutable godot::Array cached_land_edits_;
    mutable godot::Array cached_land_changed_;
    mutable uint64_t cache_deposits_key_ = 0;
    mutable godot::Array cached_deposits_;
    mutable uint64_t cache_rpop_key_ = 0;
    mutable godot::PackedByteArray cached_rpop_;
    mutable uint64_t cache_atlas_index_key_ = 0;
    mutable godot::Dictionary cached_atlas_index_;
};
