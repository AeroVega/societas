#include "place_plans.h"

#include <algorithm>
#include <cmath>

#include "sim_internal.h"
#include "societas/sim/lake_water.h"
#include "societas/sim/region.h"

using namespace godot;
namespace core = societas;

namespace societas_bindings {

namespace {

constexpr double kCloseRelief = 12.0;  // RegionView.EXAGGERATION: plots are judged on the ground as drawn
constexpr double kNodeM = 24.0;        // the ground is read on a grid this fine; the drawn land is smooth between
constexpr double kDryM = 1.5;          // PlacesView.DRY_MIN_M
constexpr int kShoreNodes = 4;         // a sea or lake shore is looked for this many nodes away
constexpr double kNoWater = 1e6;
constexpr double kRiverSideKm = 0.45;  // a place this near a river's bank grows along it
constexpr double kShoreSideKm = 1.0;   // and this near a shore has its way down to it

// The drawn ground round one site.
class DrawnGround : public core::TownGround {
public:
    DrawnGround(const core::Snapshot &s, const RiverMaskMirror *water, const Vector3 &site)
        : s_(s), water_(water), planet_m_(s.params.radius_km * 1000.0), at_(core::normalize(to_core(site))) {
        const core::Vec3 pole = to_core(Vector3(0, 1, 0));  // the frame the game draws a place in (RegionView.frame_at)
        north_ = pole - at_ * core::dot(pole, at_);
        if (core::dot(north_, north_) < 1e-10) north_ = to_core(Vector3(0, 0, -1));
        north_ = core::normalize(north_);
        east_ = core::cross(north_, at_);
        river_ = water_ && water_->nearest_dir(site).dist < 3.0;
        // Only a place near a shore has to look for one.
        for (int i = 0; i < 12 && !shore_; ++i) {
            const double a = i * 0.5235987755982988;
            for (double r : {150.0, 400.0, 800.0, 1500.0, 2600.0})
                shore_ = shore_ || raw_m(r * std::cos(a), r * std::sin(a)) < kDryM;
        }
    }

    double height_m(double x, double y) const override {
        return kCloseRelief * blend(x, y, [this](int i, int j) { return static_cast<double>(node(i, j)); });
    }

    double water_m(double x, double y) const override {
        double d = kNoWater;
        if (river_) d = 1000.0 * static_cast<double>(water_->clearance_dir(to_godot(dir(x, y))));
        if (shore_) d = std::min(d, blend(x, y, [this](int i, int j) { return static_cast<double>(shore_node(i, j)); }));
        return d;
    }

    // The water the place looks to, and the way to it.
    core::Waterfront front(double &to_x, double &to_y) const {
        if (river_) {
            const auto hit = water_->nearest_dir(to_godot(at_));
            const core::Vec3 to = to_core(hit.middle) - at_;
            to_x = core::dot(to, east_);
            to_y = core::dot(to, north_);
            const double len = std::hypot(to_x, to_y);
            if (hit.dist < kRiverSideKm && len > 1e-9) {
                to_x /= len;
                to_y /= len;
                return core::Waterfront::River;
            }
        }
        to_x = 0.0;
        to_y = 1.0;
        if (!shore_) return core::Waterfront::None;
        for (double r = 60.0; r <= 1000.0 * kShoreSideKm; r += 60.0) {
            // The middle of the wet part of the ring, so the way leads into the bay and not along it.
            double wx = 0.0, wy = 0.0;
            for (int i = 0; i < 24; ++i) {
                const double a = i * 0.2617993877991494;
                if (raw_m(r * std::cos(a), r * std::sin(a)) >= kDryM) continue;
                wx += std::cos(a);
                wy += std::sin(a);
            }
            const double len = std::hypot(wx, wy);
            if (len < 0.5) continue;
            to_x = wx / len;
            to_y = wy / len;
            return core::Waterfront::Shore;
        }
        return core::Waterfront::None;
    }

private:
    core::Vec3 dir(double x, double y) const {
        return core::normalize(at_ + east_ * (x / planet_m_) + north_ * (y / planet_m_));
    }
    // Metres above the sea; below 0 in the sea and in a lake.
    double raw_m(double x, double y) const {
        const core::Vec3 d = dir(x, y);
        if (!s_.terrain_mask)
            return core::region_height_m(*s_.grid, s_.elevation, s_.config.seed, s_.params.radius_km, d, 1.0, s_.fine.get()) - s_.params.ocean_level_m;
        double low = 1e30;
        for (int side : {33, 41})
            low = std::min(low, core::terrain_elevation_m(*s_.grid, s_.elevation, *s_.terrain_mask, s_.config.seed,
                                                          s_.params.radius_km, s_.params.ocean_level_m, kCloseRelief, d, side,
                                                          s_.lake_water.get(), s_.fine.get()));
        return low - s_.params.ocean_level_m;
    }
    static int64_t index(int i, int j) { return (static_cast<int64_t>(i) << 32) ^ (static_cast<int64_t>(j) & 0xffffffffll); }
    float node(int i, int j) const {
        const auto [it, fresh] = heights_.try_emplace(index(i, j), 0.0f);
        if (fresh) it->second = static_cast<float>(raw_m(i * kNodeM, j * kNodeM));
        return it->second;
    }
    // From a node to the shoreline: the crossing between it and the wet nodes round it.
    float shore_node(int i, int j) const {
        const auto it = shores_.find(index(i, j));
        if (it != shores_.end()) return it->second;
        const double here = node(i, j);
        const bool wet = here < kDryM;
        double least = kNodeM * (kShoreNodes + 1);
        for (int a = -kShoreNodes; a <= kShoreNodes; ++a)
            for (int b = -kShoreNodes; b <= kShoreNodes; ++b) {
                const double there = node(i + a, j + b);
                if ((there < kDryM) == wet) continue;
                least = std::min(least, kNodeM * std::hypot(a, b) * std::clamp((here - kDryM) / (here - there), 0.0, 1.0));
            }
        const float d = static_cast<float>(wet ? -least : least >= kNodeM * (kShoreNodes + 1) ? kNoWater : least);
        shores_.emplace(index(i, j), d);
        return d;
    }
    template <class F>
    static double blend(double x, double y, F &&f) {
        const double u = x / kNodeM, v = y / kNodeM;
        const int i = static_cast<int>(std::floor(u)), j = static_cast<int>(std::floor(v));
        const double a = u - i, b = v - j;
        return (f(i, j) * (1 - a) + f(i + 1, j) * a) * (1 - b) + (f(i, j + 1) * (1 - a) + f(i + 1, j + 1) * a) * b;
    }

    const core::Snapshot &s_;
    const RiverMaskMirror *water_;
    const double planet_m_;
    const core::Vec3 at_;
    core::Vec3 north_, east_;
    bool river_ = false, shore_ = false;
    mutable std::unordered_map<int64_t, float> heights_, shores_;
};

}  // namespace

uint64_t PlacePlans::key_of(const core::Snapshot &s, const Vector3 &site, uint64_t ground) {
    uint64_t key = ground;
    const float at[3] = {site.x, site.y, site.z};
    core::fnv1a(key, at, sizeof(at));
    core::fnv1a(key, &s.config.seed, sizeof(s.config.seed));
    return key;
}

std::shared_ptr<const PlacePlan> PlacePlans::peek(const core::Snapshot &s, int cell, int k, const Vector3 &site,
                                                  uint64_t ground, int homes) const {
    const uint64_t key = key_of(s, site, ground);
    std::lock_guard<std::mutex> lock(mu_);
    const auto it = entries_.find(static_cast<int64_t>(cell) * 64 + k + 1);
    if (it == entries_.end() || it->second.key != key || it->second.plan->asked < std::min(homes, core::town_plan::kMostPlots)) return {};
    return it->second.plan;
}

std::shared_ptr<const PlacePlan> PlacePlans::get(const core::Snapshot &s, int cell, int k, const Vector3 &site,
                                                 const RiverMaskMirror *water, uint64_t ground, int homes) {
    if (auto known = peek(s, cell, k, site, ground, homes)) return known;
    const int64_t id = static_cast<int64_t>(cell) * 64 + k + 1;
    const uint64_t key = key_of(s, site, ground);
    // Laid out with room to grow, so a growing place is seldom laid out again.
    auto made = std::make_shared<PlacePlan>();
    made->asked = std::min(core::town_plan::kMostPlots, std::max(k < 0 ? 40 : 16, homes + homes / 2));
    const DrawnGround land(s, water, site);
    made->site.seed = s.config.seed;
    made->site.id = static_cast<int32_t>(id);
    made->site.front = land.front(made->site.to_water_x, made->site.to_water_y);
    made->plan = core::plan_town(made->site, land, made->asked);
    std::lock_guard<std::mutex> lock(mu_);
    Entry &e = entries_[id];
    // Another thread may have laid out a larger one meanwhile.
    if (e.key != key || !e.plan || e.plan->asked < made->asked) e = Entry{key, made};
    return e.plan;
}

void PlacePlans::clear() {
    std::lock_guard<std::mutex> lock(mu_);
    entries_.clear();
}

std::vector<Vector3> footprint(const PlacePlan &place, int homes) {
    const core::TownPlan &plan = place.plan;
    constexpr double kDisc = 70.0;
    const float age = plan.age_of(homes);
    struct Bin {
        double x = 0, y = 0;
        int n = 0;
        std::vector<Vector3> plots;
    };
    std::vector<std::pair<int64_t, Bin>> bins;
    std::unordered_map<int64_t, size_t> where;
    const auto add = [&](double x, double y, double r) {
        const int64_t i = static_cast<int64_t>(std::floor(x / kDisc)), j = static_cast<int64_t>(std::floor(y / kDisc));
        const auto [it, fresh] = where.try_emplace((i << 32) ^ (j & 0xffffffffll), bins.size());
        if (fresh) bins.push_back({it->first, {}});
        Bin &b = bins[it->second].second;
        b.x += x;
        b.y += y;
        ++b.n;
        b.plots.emplace_back(static_cast<float>(x), static_cast<float>(y), static_cast<float>(r));
    };
    add(0.0, 0.0, core::town_plan::kSquare + 6.0);
    for (const core::TownPlot &p : plan.homes)
        if (p.age <= age) add(p.x, p.y, 11.0);
    for (const core::TownPlot &p : plan.yards)
        if (p.age <= age) add(p.x, p.y, 19.0);
    for (const core::TownPlot &p : plan.compounds)
        if (p.age <= age) add(p.x, p.y, 32.0);
    // The way down to its landing, and the bank either side of it.
    if (plan.has_landing && plan.landing_age <= age)
        for (const double t : {0.0, 0.5, 1.0})
            add(plan.landing_x + place.site.to_water_x * t * plan.landing_water_m,
                plan.landing_y + place.site.to_water_y * t * plan.landing_water_m, 13.0 + 13.0 * t);
    std::vector<Vector3> out;
    out.reserve(bins.size());
    for (const auto &[at, b] : bins) {
        const double x = b.x / b.n, y = b.y / b.n;
        double r = 0.0;
        for (const Vector3 &p : b.plots) r = std::max(r, std::hypot(p.x - x, p.y - y) + p.z);
        out.emplace_back(static_cast<float>(x), static_cast<float>(y), static_cast<float>(r));
    }
    return out;
}

std::vector<float> built_gaps(const std::vector<Vector3> &discs, int &side, float &step_km) {
    constexpr double kOpenM = 40.0;  // the farthest gap anything asks about
    constexpr int kMostSide = 160;
    double half = 0.0;
    for (const Vector3 &d : discs) half = std::max(half, static_cast<double>(std::max(std::fabs(d.x), std::fabs(d.y)) + d.z));
    half += kOpenM;
    double step = 16.0;
    side = static_cast<int>(std::ceil(2.0 * half / step)) + 1;
    if (side > kMostSide) {
        side = kMostSide;
        step = 2.0 * half / (side - 1);
    }
    step_km = static_cast<float>(0.001 * step);
    const double first = -0.5 * (side - 1) * step;
    std::vector<float> gaps(static_cast<size_t>(side) * side, static_cast<float>(0.001 * kOpenM));
    for (const Vector3 &d : discs) {
        const double reach = d.z + kOpenM;
        const auto from = [&](double v) { return std::clamp(static_cast<int>(std::floor((v - reach - first) / step)), 0, side - 1); };
        const auto to = [&](double v) { return std::clamp(static_cast<int>(std::ceil((v + reach - first) / step)), 0, side - 1); };
        for (int j = from(d.y); j <= to(d.y); ++j)
            for (int i = from(d.x); i <= to(d.x); ++i) {
                float &gap = gaps[static_cast<size_t>(j) * side + i];
                gap = std::min(gap, static_cast<float>(0.001 * (std::hypot(first + i * step - d.x, first + j * step - d.y) - d.z)));
            }
    }
    return gaps;
}

}  // namespace societas_bindings
