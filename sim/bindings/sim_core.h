#pragma once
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
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/projection.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "societas/sim/sim_runner.h"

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
    void set_params(const godot::Dictionary &params);
    void brush(int kind, const godot::Vector3 &direction, double radius_km, double strength);
    void set_speed(int index);
    void set_earth_units(bool earth);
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
    // Part 2 (sprint 5): begin the age of life, name the species, pay for rain.
    void commit();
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
    void run_to_event();
    void set_tool_preview(int tool, const godot::Vector3 &direction, int turn = 0);
    // Sprint 7: move the river nearest a place through it (the preview is
    // tool 2 of set_tool_preview, in later snapshots under state.river_preview),
    // and rename a people.
    void move_river(const godot::Vector3 &direction);
    void rename_people(int people, const godot::String &name);
    // Sprint 10: raise or lower the ground at a place by `step_m` at its
    // centre, and lay bare salt in a dry hollow. Their previews are tools 3
    // and 4 of set_tool_preview (state.shape_preview, state.reveal_preview);
    // the brush's direction and depth for its preview go by set_shape_preview.
    void shape_land(const godot::Vector3 &direction, bool raise, double step_m);
    void next_season();
    void light_flame(int32_t group, bool pass);
    void flame_year();
    void third_path(int32_t forecast, const godot::Vector3 &site, const godot::String &place);
    godot::Array get_branches() const;
    godot::Dictionary first_gift() const;
    static godot::Array flame_futures(const godot::PackedByteArray &bytes, int32_t group);
    void climate(int32_t tool, const godot::Vector3 &direction, int turn);
    void inspire(int32_t group, int32_t choice);
    void make_promise(int32_t choice);
    void reveal_salt(const godot::Vector3 &direction);
    // Restless Ground: Part 1's plate edits (edit: 0 push, 1 split, 2 weld,
    // 3 plume; `from` matters for push and split), Part 2's easing of the
    // ground, the plates as a picture and as a list, the ground at a place.
    void edit_plates(int edit, const godot::Vector3 &from, const godot::Vector3 &to, double rate_mm);
    void ease_ground(const godot::Vector3 &direction);
    godot::PackedByteArray plate_map(int width, int height) const;
    godot::Dictionary plate_info() const;
    godot::Dictionary ground_at(const godot::Vector3 &direction) const;
    static godot::Dictionary plate_rules();
    void set_shape_preview(bool raise, double step_m);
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
    // Zero-allocation MultiMesh bulk buffer updater for settlements (12 transform +
    // 4 colour + 4 custom floats per instance uploaded in one MultiMesh::set_buffer).
    void sync_settlement_multimesh(const godot::Ref<godot::MultiMesh> &mm,
                                   const godot::PackedVector3Array &surface_points, double exaggeration,
                                   bool close);
    // The known land's rivers: {from, to: directions; flow_km3, ratio}.
    godot::Dictionary get_rivers() const;
    // The record of crises and interventions, and the dials over time.
    godot::Array get_record() const;
    godot::Array get_weather_traces() const;
    godot::Dictionary get_scores() const;
    // Sprint 11: on demand, not in every state: open routes that carried at least `min_carried` a
    // year (0: all), and closed ones on the map for a while (with `with_closed`; else only by sea).
    godot::Array get_trade_routes(double min_carried = 0.0, bool with_closed = true) const;
    // Planetwide sprint: the routes (as get_trade_routes(0, true)) and the pairs of villages
    // they join, which the view drew and laid out from: {routes, pairs: {key: {a, b, sea,
    // routes, path, wet, modes, open, traffic, main_good, main_amount, sig, wet_first,
    // wet_last}}}. A pair is the routes between the same two villages along the same way,
    // its path from the lower id; a closed route shows for `shown_closed_years`.
    // Safe to call from a worker thread, as surface_points is.
    godot::Dictionary get_trade_view(double now_years, double shown_closed_years) const;
    godot::Dictionary get_economy(int group) const;
    godot::Dictionary get_town_activity() const;
    godot::Dictionary get_culture(int people) const;  // knowledge travels: on demand, for the people card
    // Directions placed on the surface as drawn: the close-up patch's
    // detailed terrain around `center` (within `radius_km`), or the globe's
    // smooth surface (detail false), at `exaggeration`.
    void set_region_patch(const godot::Vector3 &center, double radius_km, int side);
    // `lift` raises each point along its own up (globe radii).
    godot::PackedVector3Array surface_points(const godot::Vector3 &center, double radius_km,
                                             const godot::PackedVector3Array &directions, double exaggeration,
                                             bool detail, double lift = 0.0) const;
    // Planetwide sprint: the land each people uses as triangles, [vertices, colours, uvs,
    // custom0] (the view's territory wash): a fan over each cell of `cells`, tinted
    // palette[people mod size], striped with `other`'s colour where two peoples share it, the
    // uv's y marking corners on the outline (`edge_a`, `edge_b`). Each cell's points are
    // placed as surface_points places them, once while `cache_key` and the patch hold.
    godot::Array territory_wash(const godot::Vector3 &center, double radius_km, double exaggeration, bool detail,
                                double lift, const godot::String &cache_key, const godot::PackedInt32Array &cells,
                                const godot::PackedInt32Array &people, const godot::PackedInt32Array &other,
                                const godot::PackedVector3Array &edge_a, const godot::PackedVector3Array &edge_b,
                                const godot::PackedColorArray &palette);
    // Planetwide sprint: culling many spheres in one call (the view's routes). The indices, in
    // order, of the spheres (centres, radii) that can show within `angle` radians of the ray
    // from `origin` along `direction`.
    static godot::PackedInt32Array spheres_near_ray(const godot::Vector3 &origin, const godot::Vector3 &direction,
                                                    double angle, const godot::PackedVector3Array &centres,
                                                    const godot::PackedFloat32Array &radii);
    // [indices, nearest]: the spheres inside the frustum `planes` as CameraCull.includes tests
    // them (radius plus the eye's distance times `turn_margin`), in order, and how near each
    // comes to `eye` (0 when the eye is inside it).
    static godot::Array spheres_in_view(const godot::Array &planes, const godot::Vector3 &eye, double turn_margin,
                                        const godot::PackedVector3Array &centres,
                                        const godot::PackedFloat32Array &radii);
    // The first of `order` (indices into polylines given as `points` from starts[i] to
    // starts[i + 1]) drawn within `px` pixels of `screen`, as the view projects points
    // (Camera3D.unproject_position with `camera` its global transform and `projection` its
    // camera projection; nothing behind the near plane or over the globe's horizon), or -1.
    static int first_polyline_near(const godot::Vector2 &screen, const godot::Transform3D &camera,
                                   const godot::Projection &projection, const godot::Vector2 &viewport_size,
                                   double near, double px, const godot::PackedInt32Array &order,
                                   const godot::PackedVector3Array &points, const godot::PackedInt32Array &starts);
    static godot::PackedStringArray society_speed_names();
    // {sha, date, dirty}: the commit this build came from (the title screen shows it).
    static godot::Dictionary build_info();
    // Close-up terrain over a disc: [vertices, normals, custom0 (three cells
    // and the height), custom1 (three weights and the reach), indices], from
    // the held snapshot, displaced as the globe shader would at `exaggeration`.
    // Safe to call from a worker thread.
    godot::Array get_region_mesh(const godot::Vector3 &center, double radius_km, int side, double exaggeration) const;
    godot::PackedByteArray get_texture_f() const;
    int64_t get_texture_f_key() const;
    // The rules of Part 2: mana, the tools (cost, reach, length, strength),
    // the speeds, the triggers that earn mana.
    static godot::Dictionary society_rules();
    // Extra rain (mm over the whole rain) at `at` from a rain centred on `center`.
    double rain_total_mm(const godot::Vector3 &center, const godot::Vector3 &at) const;
    void load_bytes(const godot::PackedByteArray &bytes);
    void set_publish_interval(int ticks);
    void set_worker_threads(int threads);
    void run_ticks_now(int ticks);

    // Snapshot access.
    int64_t latest_version() const;
    int64_t fetch_snapshot();
    godot::Dictionary get_state() const;
    godot::Dictionary get_history() const;
    godot::PackedByteArray get_texture_a() const;
    godot::PackedByteArray get_texture_b() const;
    godot::PackedByteArray get_texture_c() const;
    godot::PackedByteArray get_texture_d() const;
    godot::PackedByteArray get_texture_e() const;
    int64_t get_texture_e_key() const;
    int64_t get_texture_ad_key() const;
    int64_t planet_requested() const;
    int get_texture_width() const;
    int get_texture_height() const;
    godot::Array get_mesh_arrays() const;         // hex fans: crisp cells (developer mode)
    godot::Array get_smooth_mesh_arrays() const;  // cell-center triangles: no visible hexes
    godot::Dictionary get_map_lookup(int width, int height) const;  // the mini maps: cells and weights per pixel
    godot::Dictionary get_arrow_cells(int level) const;
    int cell_at(const godot::Vector3 &direction) const;
    godot::Dictionary cell_info(int cell) const;
    // Sprint 11: for the continent map: each direction's district and its height above the sea (the globe's surface).
    godot::Dictionary map_samples(const godot::PackedVector3Array &dirs, bool with_height = true) const;
    // Sprint 11: the continent map's picture: `px` square, `half_span_km` from the centre to each side
    // (azimuthal equidistant, north up): sea and land by height, the peoples' lands tinted.
    godot::Ref<godot::Image> continent_map_image(const godot::Vector3 &center, double half_span_km, int px,
                                                 const godot::PackedColorArray &people_colours, double tint) const;
    godot::Vector3 cell_center(int cell) const;

    // Synchronous queries (wait for the current tick).
    godot::Dictionary explain(int cell);
    void set_watched_cell(int cell);
    godot::Dictionary get_watched_explanation() const;
    godot::PackedByteArray save_bytes();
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
                                   godot::Image::Format fmt);
    societas::PlanetParams params_from(const godot::Dictionary &d, const societas::PlanetParams &base) const;
    std::unique_ptr<societas::SimRunner> runner_;
    std::shared_ptr<const societas::Snapshot> held_;
    GpuTexChannel gpu_a_, gpu_b_, gpu_c_, gpu_d_, gpu_e_, gpu_f_, gpu_g_, gpu_h_;
    godot::PackedFloat32Array settlement_buffer_;
    // Sprint 11: the close-up patch the view shows (its centre, reach and
    // vertices across): surface_points places things on it as drawn.
    // Guarded: a worker thread places points too (trade view).
    mutable std::mutex patch_mutex_;
    godot::Vector3 patch_center_;
    double patch_radius_km_ = 0.0;
    int patch_side_ = 0;
    // surface_points' rule on core directions: each placed on the land as drawn.
    std::vector<societas::Vec3> place_on_land(const godot::Vector3 &center, double radius_km,
                                              std::vector<societas::Vec3> dirs, double exaggeration,
                                              bool detail) const;
    // territory_wash's placed points: a cell's centre, then its corners, from wash_at_[cell].
    godot::String wash_key_;
    std::unordered_map<int32_t, int32_t> wash_at_;
    std::vector<godot::Vector3> wash_points_;
};
