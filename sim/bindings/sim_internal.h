#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector2i.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "societas/sim/region.h"
#include "societas/sim/sim_runner.h"
#include "societas/terrain/road_line.h"

namespace societas_bindings {

struct WildlifeStage;  // sim_wildlife.cpp

inline godot::Vector3 to_godot(const societas::Vec3 &v) {
    return godot::Vector3(static_cast<real_t>(v.x), static_cast<real_t>(v.z), static_cast<real_t>(-v.y));
}

inline societas::Vec3 to_core(const godot::Vector3 &v) {
    return societas::Vec3{v.x, -v.z, v.y};
}

// Whether a vector from a script says a direction at all.
inline bool pointing(const godot::Vector3 &v) { return v.is_finite() && v.length_squared() > 1e-12f; }

inline godot::Color lightened_color(const godot::Color &c, float amount) {
    return godot::Color(c.r + (1.0f - c.r) * amount, c.g + (1.0f - c.g) * amount, c.b + (1.0f - c.b) * amount, c.a);
}

inline void frame_at(const godot::Vector3 &dir, godot::Vector3 &up, godot::Vector3 &north, godot::Vector3 &east) {
    up = dir.normalized();
    north = godot::Vector3(0, 1, 0) - up * up.dot(godot::Vector3(0, 1, 0));
    if (north.length() < 1e-5f) north = godot::Vector3(0, 0, -1);
    north.normalize();
    east = north.cross(up);
}

// Pre-allocated Variant keys for hot Dictionaries built per snapshot or on demand.
// Allocated once and leaked cleanly on process exit like TradeKeys in sim_core.cpp.
struct StateKeys {
#define K(name) const godot::Variant name{godot::StringName(#name)}
    // Group fields
    K(id);
    K(cell);
    K(direction);
    K(population);
    K(fishing_water);
    K(on_river);
    K(farming);
    K(way);
    K(people);
    K(raided_years);
    K(first_crop);
    K(crop);
    K(herd);
    K(tamed);
    K(fibre_crop);
    K(bred);
    K(ills);
    K(ill_ago);
    K(exposed);
    K(stores_years);
    K(food_year);
    K(ration_ahead);
    K(harvest_outlook);
    K(last_harvest_ratio);
    K(hunger);
    K(hungry_seasons);
    K(season_rain);
    K(season_river);
    K(season_warm_c);
    K(food);
    K(place);
    K(problem);
    K(trouble_stage);
    K(parent);
    K(founded_years);
    K(above_flood);
    K(above_flood_years);
    K(uphill_direction);
    K(apart_since);
    K(diverged_since);
    K(divergence);
    K(level);
    K(home);
    K(hearth);
    K(insulated);
    K(provision);
    K(cache_cell);
    K(cache_direction);
    K(inspire);
    K(council);
    K(practices);
    K(stone);
    K(beliefs);
    K(polity);
    K(seat);
    // Towns and Cities.
    K(roles);
    K(footprint);

    // TownActivity / economy flow fields
    K(stock);
    K(craft);
    K(specialty);
    K(salt_met);
    K(timber_met);
    K(fiber_met);
    K(wool_met);
    K(imported_stock);
    K(season_made);
    K(season_used);
    K(season_sea_in);
    K(season_land_in);
    K(season_sea_out);
    K(season_land_out);
    K(season_river_in);
    K(season_river_out);
    K(port_sea_in);
    K(port_sea_out);
    K(reserve_draw);
    K(storm_blocked_goods);
    K(storm_draw_goods);
    K(local_shift_goods);
    K(sea_closed_by_storm);
    K(local_work_shift);

    // People fields
    K(look);
    K(name);
    K(own_name);
    K(renamed);
    K(barrier);
    K(origin);
    K(way_name);
    K(salt);
    K(salt_traded);
    K(groups);
    K(poorest);
    K(happiness);
    K(heart);
    K(sail_since);
    K(has_hunger);
    K(field_pattern);

    // Layout batch wrapper
    K(group);
    K(activity);
#undef K
};

inline const StateKeys &state_keys() {
    static const StateKeys *keys = new StateKeys;
    return *keys;
}

inline godot::PackedFloat64Array pack_goods(const std::array<double, societas::economy::kKinds> &arr) {
    godot::PackedFloat64Array out;
    out.resize(societas::economy::kKinds);
    double *w = out.ptrw();
    for (int k = 0; k < societas::economy::kKinds; ++k) w[k] = arr[k];
    return out;
}

inline void put_flow_fields(godot::Dictionary &d, const societas::GroupEconomy &econ) {
    const StateKeys &K = state_keys();
    const societas::TownFlow &fl = econ.flow;
    d[K.imported_stock] = pack_goods(fl.imported_stock);
    d[K.season_made] = pack_goods(fl.season_made);
    d[K.season_used] = pack_goods(fl.season_used);
    d[K.season_sea_in] = pack_goods(fl.season_sea_in);
    d[K.season_land_in] = pack_goods(fl.season_land_in);
    d[K.season_sea_out] = pack_goods(fl.season_sea_out);
    d[K.season_land_out] = pack_goods(fl.season_land_out);
    d[K.season_river_in] = pack_goods(fl.season_river_in);
    d[K.season_river_out] = pack_goods(fl.season_river_out);
    d[K.port_sea_in] = pack_goods(fl.port_sea_in);
    d[K.port_sea_out] = pack_goods(fl.port_sea_out);
    d[K.reserve_draw] = pack_goods(fl.reserve_draw);
    d[K.storm_blocked_goods] = static_cast<int64_t>(fl.storm_blocked_goods);
    d[K.storm_draw_goods] = static_cast<int64_t>(fl.storm_draw_goods);
    d[K.local_shift_goods] = static_cast<int64_t>(fl.local_shift_goods);
    d[K.sea_closed_by_storm] = fl.sea_closed_by_storm != 0;
    d[K.local_work_shift] = fl.local_work_shift != 0;
}

godot::Dictionary group_to_dict(const societas::Snapshot &s, size_t idx, const societas::Group &g,
                                const std::unordered_map<int, int> &missions);
godot::Dictionary town_activity_to_dict(const societas::Group &g);
uint64_t compute_land_use_key(const societas::LandUse &lu);

struct RiverMaskMirror {
    static constexpr double kCellKm = 24.0;
    static constexpr double kReachKm = 6.0;
    static constexpr double kFar = 1.0e9;

    struct Segment {
        godot::Vector3 a;
        godot::Vector3 b;
        godot::Vector2 half_km;  // radius at each endpoint
        int32_t reach = -1;
        float start_m = 0, end_m = 0;
        int32_t water = -1;  // into `waters`
        godot::Vector2 past;  // at each end, how far its water has died away past a mouth (CachedRiverSphere::Meeting::beyond)
    };
    // What some segments also do to the land round them, a value at each end (ChannelSample).
    struct Water {
        godot::Vector2 silt_km;
        float fall_m = 0;
        godot::Vector2 fall_km;
    };

    // The silt a river's mouth sends out into the sea.
    struct Plume {
        godot::Vector3 at, out, side;  // the mouth, the way it runs, and the side the turning world bends it to
        float wide_km = 0, long_km = 0, strength = 0;
    };

    int64_t serial = 0;
    double planet_km = 6371.0;
    double step_world = 24.0 / 6371.0;
    godot::Vector3 up{0, 1, 0}, north{0, 0, -1}, east{1, 0, 0};
    std::vector<Segment> segments;
    std::vector<Water> waters;
    std::unordered_map<uint64_t, std::vector<int32_t>> buckets;
    std::vector<Plume> plumes;
    std::unordered_map<uint64_t, std::vector<int32_t>> plume_buckets;

    static inline uint64_t pack_cell(int32_t x, int32_t y, int32_t z) {
        return (static_cast<uint64_t>(x & 0x1FFFFF)) |
               (static_cast<uint64_t>(y & 0x1FFFFF) << 21) |
               (static_cast<uint64_t>(z & 0x1FFFFF) << 42);
    }

    bool is_empty() const { return segments.empty(); }
    void add_plume(const Plume &plume);
    double plume_at(const godot::Vector3 &dir) const;

    void rebuild_global_vecs(int64_t new_serial, double new_planet_km, const std::vector<godot::Vector3> &seg_a,
                             const std::vector<godot::Vector3> &seg_b, const std::vector<godot::Vector2> &seg_half,
                             const std::vector<int32_t> &seg_reach);

    godot::Vector3 dir_of(const godot::Vector2 &p) const;

    struct NearestDirHit {
        float dist = static_cast<float>(kFar);
        godot::Vector3 away;
        godot::Vector3 middle;
        double bed_m = 0;
        float half_km = 0.0f;
        int32_t reach = -1;
        int32_t water = -1;
        float t = 0.0f;  // along the segment
        float past = 0.0f;  // of its water, how far it has died away past a mouth: at 1 nothing of it is drawn
        float silt_km = 0, built_km = static_cast<float>(-kFar);  // ChannelSample
    };

    NearestDirHit nearest_dir(const godot::Vector3 &dir) const;
    float clearance_dir(const godot::Vector3 &dir) const { return nearest_dir(dir).dist; }
    bool covers_footprint_dir(const godot::Vector3 *corners, int count, float margin) const;
    godot::Vector3 pushed_dir(const godot::Vector3 &dir, float margin_km) const;
    std::vector<godot::Vector3> banks_dir(const godot::Vector3 &dir, float margin_km) const;
};

// The rivers as the drawn land asks about them (core::DrawnLand).
societas::ChannelQuery channel_query(std::shared_ptr<const RiverMaskMirror> mask);
// The land as it is drawn close up. `rivers` must outlive it.
societas::DrawnLand drawn_land(const societas::Snapshot &s, const RiverMaskMirror *rivers);

struct ClearanceMirror {
    struct Entry {
        int32_t id = 0;
        godot::AABB box;
    };
    int64_t serial = 0;
    double step = 1.0;
    std::vector<Entry> entries;
    std::unordered_map<uint64_t, std::vector<int32_t>> buckets;
    std::vector<uint64_t> dirty_keys;

    static inline uint64_t pack_cell(int32_t x, int32_t y, int32_t z) {
        // 21 bits per coordinate (covers +/-1M cells cleanly)
        return (static_cast<uint64_t>(x & 0x1FFFFF)) |
               (static_cast<uint64_t>(y & 0x1FFFFF) << 21) |
               (static_cast<uint64_t>(z & 0x1FFFFF) << 42);
    }

    void reset(int64_t new_serial, double new_step);
    void fast_reset(int64_t new_serial, double new_step);
    void rebuild(int64_t new_serial, double new_step, const godot::PackedVector3Array &mins,
                 const godot::PackedVector3Array &sizes);
    void add(int32_t id, const godot::AABB &box);
    bool overlaps(const godot::AABB &box) const;
    // Whether hit(id) is true of any box that `box` meets.
    template <class F>
    bool any_over(const godot::AABB &box, F &&hit) const {
        if (entries.empty()) return false;
        const godot::Vector3 end = box.position + box.size;
        const int x0 = static_cast<int>(std::floor(box.position.x / step)), x1 = static_cast<int>(std::floor(end.x / step));
        const int y0 = static_cast<int>(std::floor(box.position.y / step)), y1 = static_cast<int>(std::floor(end.y / step));
        const int z0 = static_cast<int>(std::floor(box.position.z / step)), z1 = static_cast<int>(std::floor(end.z / step));
        const auto met = [&](const Entry &e) { return box.intersects(e.box) && hit(e.id); };
        // A box across more cells than there are entries (a whole terrain tile) is quicker held against each.
        if ((x1 - x0 + 1.0) * (y1 - y0 + 1.0) * (z1 - z0 + 1.0) > static_cast<double>(entries.size()))
            return std::any_of(entries.begin(), entries.end(), met);
        for (int x = x0; x <= x1; ++x)
            for (int y = y0; y <= y1; ++y)
                for (int z = z0; z <= z1; ++z) {
                    const auto it = buckets.find(pack_cell(x, y, z));
                    if (it == buckets.end()) continue;
                    for (const int32_t idx : it->second)
                        if (met(entries[static_cast<size_t>(idx)])) return true;
                }
        return false;
    }
};

// A place's people out in its streets (SimCore::set_street_folk, game/scripts/street_life.gd).
struct StreetWalker {
    int route = 0;
    float offset = 0, speed = 1, lane = 0;            // s into the round, m/s, m to the right of the way
    int pose_out = 0, load_out = 0, pose_back = 0, load_back = 0;
    int pose_end = 0, load_end = 0;
    float secs_end = 0;
    int pose_home = 0, load_home = 0;
    float secs_home = 0;
    float face_end = -100, face_home = -100;          // radians from east to north; below -50, as they came
    float seed = 0, scale = 1;
    float comes = 0, leaves = 1e9f;                   // when on the crew's clock
};
struct StreetCrew {
    godot::Vector3 site;
    double ground_r = 1.0;
    double from = 0.0;                                // the view's clock when it was set
    std::vector<std::vector<godot::Vector3>> routes;  // metres east and north, z metres above ground_r
    std::vector<std::vector<float>> along;            // metres from the start of the route, at each point
    std::vector<StreetWalker> people;
};
constexpr int kFolkStride = 18;

// The built-up ground of every place: one box a place, and within it the pieces of ground it covers.
struct TownGround {
    struct Place {
        int32_t group = -1;
        std::shared_ptr<const std::vector<godot::AABB>> pieces;
    };
    ClearanceMirror boxes;  // each entry's id is its place's index
    std::vector<Place> places;

    void add(int32_t group, std::shared_ptr<const std::vector<godot::AABB>> pieces);
    bool overlaps(const godot::AABB &box) const;
    int32_t group_at(const godot::Vector3 &point) const;  // -1 for open country
};

struct CachedRiverSphere {
    int64_t serial = 0;
    double planet_km = 6371.0;
    std::vector<godot::Vector3> from_dirs;
    std::vector<godot::Vector3> to_dirs;
    std::vector<godot::Vector3> course_dirs_flat;
    std::vector<int32_t> course_starts;
    std::vector<godot::Vector3> seg_a;
    std::vector<godot::Vector3> seg_b;
    std::vector<godot::Vector2> seg_half;
    std::vector<godot::Vector3> seg_style;
    std::vector<int32_t> seg_reach;
    std::vector<float> fall_km;  // per reach: where along it its waterfall is, below 0 for none
    // The segments near a mouth, in their own order: how far the river's water has become that of the sea
    // or lake it runs into (0 to 1), and past the mouth how far it has spread and died away (0 to 1).
    struct Meeting {
        int32_t segment = 0;
        bool lake = false;
        godot::Vector2 meet, beyond;  // at each end
        godot::Vector2 spread;        // and how many times wider than its bed it is drawn
    };
    std::vector<Meeting> meetings;
    struct Fall {
        godot::Vector3 at, way;  // about where the river goes over, and the way it goes there
        float half_km = 0.0f;
        bool to_sea = false;     // a stream that leaps off a sea cliff
    };
    std::vector<Fall> falls;
};

struct RiverCoursesCache {
    struct CourseEdge {
        godot::Vector3 from;
        godot::Vector3 to;
        int32_t reach_index = -1;
        std::vector<godot::Vector3> points;
    };
    int64_t geometry_serial = 0;
    std::vector<CourseEdge> edges;
    // Key by quantized endpoint pair to match river_path(a, b) lookup fast.
    struct EdgeKey {
        int64_t ax, ay, az, bx, by, bz;
        bool operator==(const EdgeKey &o) const {
            return ax == o.ax && ay == o.ay && az == o.az && bx == o.bx && by == o.by && bz == o.bz;
        }
    };
    struct EdgeKeyHash {
        size_t operator()(const EdgeKey &k) const {
            uint64_t h = 0xcbf29ce484222325ull;
            auto mix = [&](int64_t v) {
                h ^= static_cast<uint64_t>(v);
                h *= 0x100000001b3ull;
            };
            mix(k.ax); mix(k.ay); mix(k.az); mix(k.bx); mix(k.by); mix(k.bz);
            return static_cast<size_t>(h);
        }
    };
    std::unordered_map<EdgeKey, size_t, EdgeKeyHash> by_endpoints;
    static EdgeKey make_key(const godot::Vector3 &a, const godot::Vector3 &b);
    bool find_path(const godot::Vector3 &a, const godot::Vector3 &b, const std::vector<uint8_t> *passages,
                   std::vector<godot::Vector3> &out, bool &reversed) const;
};

struct TradeRouteSummary {
    int32_t id = -1;
    int32_t from = -1;
    int32_t to = -1;
    int32_t good = 0;
    int32_t from_port = -1;
    int32_t to_port = -1;
    bool open = false;
    bool carried_last_season = false;
    bool storm_closed = false;
    double arrived = 0.0;
    double arrived_last = 0.0;
    double delivered = 1.0;
    double land_days = 0.0;
    double river_days = 0.0;
    double sea_days = 0.0;
    double closed_years = -1.0;
    std::string closed_why;
    bool carts = false;  // Capabilities You Can See: both ends cart their loads (the wheel)
    bool rail = false;   // a line with trains runs between these two neighbours: no wagons on it
};

// Simulation indices stay in cells and modes. Only the drawn path is denser.
constexpr int kWaySteps = 12;

struct TradeHoverBlock {
    godot::Vector3 center;
    float radius = 0.0f;
    uint32_t pt_begin = 0;
    uint32_t pt_end = 0;
};

struct TradePairEntry {
    int32_t a = -1;
    int32_t b = -1;
    bool open = false;
    bool sea = false;
    uint64_t cells_hash = 0;  // signed int64(cells_hash) matches sig
    uint64_t pair_hash = 0;
    int32_t dup_index = 1;
    std::string key;
    double traffic = 0.0;
    int32_t main_good = -1;
    double main_amount = -1.0;
    int32_t wet_first = -1;
    int32_t wet_last = -1;
    godot::Vector3 mid;
    float half_km = 0.0f;
    float reach = 0.0f;
    std::vector<int32_t> cells;
    std::vector<godot::Vector3> path_dirs;   // unit directions of cells
    std::vector<godot::Vector3> points;      // placed points on surface (+ lift)
    std::vector<uint8_t> wet;                // per cell: 1 if sea else 0
    std::vector<uint8_t> modes;              // TravelMode per edge (0 LAND, 1 RIVER, 2 SEA)
    uint32_t route_begin = 0;
    uint32_t route_end = 0;
    uint32_t hover_block_begin = 0;
    uint32_t hover_block_end = 0;
};

struct RiverRunEntry {
    std::vector<godot::Vector3> points;
    std::vector<godot::Vector3> cell_dirs;
    godot::Vector3 mid;
    float reach = 0.0f;
    double traffic[2] = {0.0, 0.0};
    bool active = true;
};

struct SeaLandingEntry {
    int32_t land_cell = -1;
    godot::Vector3 land_dir;
    godot::Vector3 sea_dir;
    int32_t group_id = -1;
    double group_dist = 1e9;
    bool busy = false;
    bool storm_closed = false;
    double amount = 0.0;
    uint32_t goods_mask = 0;
    double port_flow = 0.0;
};

struct RoadEdgeEntry {
    uint64_t edge_key = 0;
    int32_t cell_a = -1;
    int32_t cell_b = -1;
    godot::Vector3 dir_a;
    godot::Vector3 dir_b;
    bool paved = false;
    std::vector<godot::Vector3> points;
};

struct TradeSpatialBucket {
    godot::Vector3 center;
    float radius = 0.0f;
    std::vector<uint32_t> pair_indices;
};

// The roads as they are laid past the rivers (core road_line.h), and where they go over them. One line for the
// far roads, the close ones, the wagons and the crossings.
struct RoadLine {  // one way past the rivers, before it is set on the ground
    std::vector<societas::Vec3> points;
    std::vector<societas::RoadOverWater> over;
};
struct LaidRoad {
    std::vector<godot::Vector3> points;
    std::vector<float> until;  // km along it to each point
};
struct LaidCrossing {
    godot::Vector3 from, to, mid;
    float half_km = 0;
    int32_t cells[2] = {-1, -1};  // where the reach it crosses begins and ends
    bool paved = false;
};
struct LaidRoads {
    uint64_t key = 0;        // the roads, the rivers and the land it was laid for
    uint64_t roads_key = 0;  // TradeViewData's
    int64_t rivers = 0;      // RiverMaskMirror's serial
    std::vector<LaidRoad> roads;                      // as TradeViewData::road_edges
    std::unordered_map<uint64_t, uint32_t> by_edge;   // RoadEdgeEntry::edge_key, for the roads that were turned
    std::vector<LaidCrossing> crossings;
};

struct TradeViewData {
    uint64_t roads_key = 0;
    uint64_t sea_landings_key = 0;
    double planet_km = 6371.0;
    double exaggeration = 1.0;
    godot::Vector3 known_center;
    double known_angle = 0.0;
    std::vector<TradePairEntry> pairs;
    std::vector<TradeSpatialBucket> pair_buckets;
    std::vector<uint32_t> large_pair_indices;
    std::vector<TradeSpatialBucket> hover_buckets;
    std::vector<uint32_t> hover_large_pairs;
    std::vector<TradeHoverBlock> hover_blocks;
    std::vector<uint32_t> sea_pair_indices;
    std::vector<TradeRouteSummary> routes;
    std::vector<RiverRunEntry> river_runs;
    std::vector<SeaLandingEntry> sea_landings;
    std::vector<RoadEdgeEntry> road_edges;
    std::vector<godot::Transform3D> dock_transforms;
    std::vector<godot::Transform3D> cargo_transforms;
    uint64_t dock_hash = 0;
    uint64_t cargo_hash = 0;
};

struct PlacedSettlement {
    int32_t id = -1;
    int32_t cell = -1;
    godot::Vector3 dir;
    godot::Vector3 pos;
};

struct PlacesDiffState {
    // The layout worker consumes this diff before the next one can be requested.
    std::shared_ptr<const societas::Snapshot> snapshot;
    godot::String geo_key;
    uint64_t roads_key = 0;
    uint64_t sea_landings_key = 0;
    std::unordered_map<int32_t, uint64_t> group_sigs;
    std::unordered_map<int32_t, uint64_t> style_sigs;  // what its homes and yards look like, without the day's stocks
    std::unordered_map<int32_t, uint64_t> cache_sigs;
    std::unordered_map<std::string, uint64_t> ruin_sigs;
};

// Stable historical identity derived from immutable Mark fields (no save change).
std::string atlas_ruin_key(const societas::Mark &m);

}  // namespace societas_bindings
