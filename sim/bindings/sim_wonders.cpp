// Legendary biomes (sim/wonders.h) as the view draws them: where each one's ground lies, as a small map laid
// flat on the globe about its heart. The painted land and the plants that stand on it read the same map, so
// they agree from orbit to the ground. It is for drawing only: nothing here is told to a player.
#include "sim_core.h"

#include <algorithm>
#include <cmath>

#include "societas/sim/wonders.h"
#include "societas/util/noise.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"

using namespace godot;
using namespace societas_bindings;
namespace core = societas;
namespace wonders = societas::wonders;

// Changes when the ground any of them holds does.
int64_t SimCore::wonder_key() const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap->has_planet || !snap->grid || !snap->society.wonders.arose) return 0;
    uint64_t key = core::hash64(snap->planet_serial ^ (static_cast<uint64_t>(snap->grid_generation) << 32));
    for (const wonders::Region &r : snap->society.wonders.regions)
        if (r.living()) key = core::hash64(key ^ (static_cast<uint64_t>(r.id + 1) << 40) ^ static_cast<uint64_t>(std::llround(r.now_km2)));
    return static_cast<int64_t>(key | 1u);
}

// {kind, heart, east, north, reach (the sine of the angle from the heart to the map's edge), map (`size` squared
// bytes, how fully each spot is taken), km2, floor_m} for each living one. Slow enough for a worker thread.
Array SimCore::wonder_maps(int size) const {
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Snapshot &s = *snap;
    if (!s.has_planet || !s.grid) return out;
    size = std::clamp(size, 16, 1024);
    const core::HexGrid &grid = *s.grid;
    const double km = s.params.radius_km;
    const double cell = std::sqrt(4.0 * 3.14159265358979 / grid.cell_count());  // about how wide one is (radians)
    for (const wonders::Region &r : s.society.wonders.regions) {
        if (!r.living() || r.cells.empty() || r.cells.back() >= grid.cell_count() || r.heart < 0) continue;
        const core::Vec3 heart = grid.center(r.heart);
        core::Vec3 east{-heart.y, heart.x, 0.0};
        east = core::length(east) > 1e-6 ? core::normalize(east) : core::Vec3{1.0, 0.0, 0.0};
        const core::Vec3 north = core::cross(heart, east);
        double least = 1.0, floor_m = 1e9;
        for (const int32_t c : r.cells) {
            least = std::min(least, core::dot(heart, grid.center(c)));
            floor_m = std::min(floor_m, static_cast<double>(s.elevation[static_cast<size_t>(c)]));
        }
        // (Flat to the globe's face: past a quarter of the way round it folds. None is a tenth of that.)
        const double reach = std::sin(std::min(std::acos(std::clamp(least, -1.0, 1.0)) + 2.2 * cell, 1.2));
        const core::GradientNoise ragged(core::hash64(s.config.seed ^ (0x30ADull + static_cast<uint64_t>(r.id))));
        // (a basin keeps to the bed that was laid level for it: LakeWater::bed)
        const double stray_far = (r.kind == wonders::kMirrorBasin ? 1.1 : 1.7) * cell;
        const auto wet = [&](int k) {
            return s.elevation[static_cast<size_t>(k)] < s.params.ocean_level_m || (s.lake_water && core::lake_cell(s.lake_water.get(), k));
        };
        PackedByteArray map;
        map.resize(static_cast<int64_t>(size) * size);
        uint8_t *to = map.ptrw();
        core::parallel_for(size, core::parallel_threads(), [&](int begin, int end) {
            for (int j = begin; j < end; ++j)
                for (int i = 0; i < size; ++i) {
                    const double x = ((i + 0.5) / size * 2.0 - 1.0) * reach, y = ((j + 0.5) / size * 2.0 - 1.0) * reach;
                    uint8_t &here = to[static_cast<int64_t>(j) * size + i];
                    here = 0;
                    if (x * x + y * y >= 1.0) continue;
                    const core::Vec3 even = heart * std::sqrt(1.0 - x * x - y * y) + east * x + north * y;
                    // (read a little to one side, by a way that wanders: the cells' own corners never show)
                    const core::Vec3 p = even * (km / 90.0);
                    const auto stray = [&](double shift) { return ragged.fbm(p + core::Vec3{shift, 2.0 * shift, 5.0}, 5, 2.1, 0.55); };
                    const core::Vec3 at = core::normalize(even + (east * stray(11.0) + north * stray(37.0)) * stray_far);
                    const int c = grid.cell_at(at);
                    double sum = 0.0, held = 0.0;
                    const auto add = [&](int k) {
                        if (wet(k)) return;   // (the ground goes on to the water's edge)
                        const double d = core::length(grid.center(k) - at) / (0.62 * cell);
                        const double w = std::exp(-d * d);
                        sum += w;
                        held += w * r.at(k);
                    };
                    add(c);
                    for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) add(grid.neighbor(e));
                    double hold = sum > 0.0 ? held / sum : 0.0;
                    if (hold > 0.0) hold += 0.62 * ragged.fbm(at * (km / 95.0), 5, 2.1, 0.62) * std::min(1.0, 3.0 * hold * (1.25 - hold));
                    const double t = std::clamp((hold - 0.30) / 0.30, 0.0, 1.0);
                    here = static_cast<uint8_t>(std::lround(255.0 * t * t * (3.0 - 2.0 * t)));
                }
        }, 4);
        Dictionary d;
        d["id"] = r.id;
        d["kind"] = r.kind;
        d["name"] = String(wonders::rules(r.kind).id);
        d["heart"] = to_godot(heart);
        d["east"] = to_godot(east);
        d["north"] = to_godot(north);
        d["reach"] = reach;
        d["size"] = size;
        d["map"] = map;
        d["km2"] = r.now_km2;
        d["floor_m"] = floor_m;
        out.append(d);
    }
    return out;
}

// How deep the season's water stands on the salt at a place, 0 to 1 (wonders::flood).
double SimCore::wonder_flood(const Vector3 &direction) const {
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    if (!snap->has_planet || !pointing(direction)) return 0.0;
    return wonders::flood(core::normalize(to_core(direction)), snap->species.origin, snap->era_years - std::floor(snap->era_years));
}

// For the developers' pictures and tests: how each people stands to each region.
Array SimCore::wonder_ties() const {
    static const char *const kStances[] = {"none", "passed", "worked", "kept", "shunned"};
    Array out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    for (const wonders::Tie &t : snap->society.wonders.ties) {
        Dictionary d;
        d["people"] = t.people;
        d["region"] = t.region;
        d["stance"] = String(kStances[static_cast<int>(t.stance)]);
        d["name"] = String::utf8(t.name.c_str());
        d["met"] = t.met;
        out.append(d);
    }
    return out;
}
