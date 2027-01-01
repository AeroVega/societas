#pragma once
#include <atomic>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include <godot_cpp/variant/vector3.hpp>

#include "societas/sim/sim_runner.h"
#include "societas/sim/town_plan.h"

namespace societas_bindings {

struct RiverMaskMirror;

// The streets and plots (sim/town_plan.h) of the places of the world on their drawn land, kept so that a
// place is laid out once and read many times. A plan depends only on the site and the ground, never on the
// camera, the terrain tiles in memory or the date: the people only decide how much of it is lived in.
struct PlacePlan {
    societas::TownPlan plan;
    societas::TownSite site;
    int asked = 0;  // the homes it was laid out for
};

class PlacePlans {
public:
    // The plan of the k-th outlying place of a district, or its main place (k = -1), for at least `homes`
    // homes. `ground` names the state of the land and its water.
    std::shared_ptr<const PlacePlan> get(const societas::Snapshot &s, int cell, int k, const godot::Vector3 &site,
                                         const RiverMaskMirror *water, uint64_t ground, int homes,
                                         const std::atomic<bool> *cancel = nullptr);
    // The same plan if it has been laid out already, or nothing.
    std::shared_ptr<const PlacePlan> peek(const societas::Snapshot &s, int cell, int k, const godot::Vector3 &site,
                                          uint64_t ground, int homes) const;
    void clear();

private:
    static uint64_t key_of(const societas::Snapshot &s, const godot::Vector3 &site, uint64_t ground);
    struct Entry {
        uint64_t key = 0;
        std::shared_ptr<const PlacePlan> plan;
    };
    mutable std::mutex mu_;
    std::unordered_map<int64_t, Entry> entries_;
};

// The drawn ground round a site, as the plans read it: metres east and north of it, heights as drawn close up.
std::unique_ptr<societas::TownGround> ground_round(const societas::Snapshot &s, const RiverMaskMirror *water, const godot::Vector3 &site);

// The built-up ground of a place of `homes` homes: discs (metres east, metres north, radius in metres).
std::vector<godot::Vector3> footprint(const PlacePlan &place, int homes);

// The distance to those discs, km (below 0 on them), at the points of a square grid about the site: rows
// from south to north, each from west to east. The last few steps on every side are open ground.
std::vector<float> built_gaps(const std::vector<godot::Vector3> &discs, int &side, float &step_km);

}  // namespace societas_bindings
