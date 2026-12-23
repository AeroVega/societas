#pragma once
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
                                         const RiverMaskMirror *water, uint64_t ground, int homes);
    void clear();

private:
    struct Entry {
        uint64_t key = 0;
        std::shared_ptr<const PlacePlan> plan;
    };
    std::mutex mu_;
    std::unordered_map<int64_t, Entry> entries_;
};

// The built-up ground of a place of `homes` homes: discs (metres east, metres north, radius in metres).
std::vector<godot::Vector3> footprint(const PlacePlan &place, int homes);

}  // namespace societas_bindings
