// How the places, roads and rivers of a world stand on its land as it is drawn, for tools
// (game/scripts/ground_survey.gd) and for choosing what to fix: measured with the same rules
// (sim/buildable.h) that the sites, the roads and the harbours follow. Nothing here changes the world.
#include <algorithm>
#include <array>
#include <cmath>

#include "place_plans.h"
#include "sim_core.h"
#include "sim_internal.h"
#include "societas/sim/buildable.h"
#include "societas/sim/region.h"
#include "societas/sim/settlements.h"
#include "societas/sim/shore_site.h"
#include "societas/util/parallel.h"

using namespace godot;
namespace core = societas;

using namespace societas_bindings;

namespace {

constexpr double kFootprintReachM = 620.0;
constexpr double kRoadStepM = 40.0;
constexpr double kRiverStepM = 100.0;
constexpr float kBridgeKm = 0.075f;

}  // namespace

double SimCore::close_relief() { return core::buildable::kCloseRelief; }

Dictionary SimCore::find_shore(const Vector3 &from, const Vector3 &sea) const {
    Dictionary out;
    const auto snap = current_snapshot();
    if (!snap || !snap->grid || !snap->has_planet) return out;
    std::shared_ptr<const RiverMaskMirror> water;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        water = river_mask_;
    }
    const core::DrawnLand land = drawn_land(*snap, water.get());
    const double sea_m = snap->params.ocean_level_m;
    core::ShoreGround ground;
    ground.height_m = [&](const core::Vec3 &d) {
        const core::DrawnLand::Ground g = land.at(d);
        // (a lake on the way is not the sea)
        return core::buildable::kCloseRelief * ((g.height_m < sea_m ? g.height_m : std::max(g.height_m, g.surface_m)) - sea_m);
    };
    if (water && !water->is_empty())
        ground.river_clear_km = [&](const core::Vec3 &d) { return static_cast<double>(water->clearance_dir(to_godot(d))); };
    const core::ShoreSite s = core::find_shore(core::normalize(to_core(from)), core::normalize(to_core(sea)), snap->params.radius_km, ground);
    if (!s.found) return out;
    out["at"] = to_godot(s.at);
    out["inland"] = to_godot(s.inland);
    out["gentle"] = s.gentle;
    out["walked"] = s.walked;
    out["climb_m"] = s.climb_m;
    out["along_km"] = s.along_km;
    return out;
}

Dictionary SimCore::survey_ground() const {
    Dictionary out;
    const auto snap = current_snapshot();
    if (!snap || !snap->grid || !snap->has_planet) return out;
    const core::Snapshot &s = *snap;
    std::shared_ptr<const RiverMaskMirror> water;
    {
        std::lock_guard<std::mutex> lock(spatial_mu_);
        water = river_mask_;
    }
    if (!water) return out;
    const double planet_m = s.params.radius_km * 1000.0;
    const core::DrawnLand wet_land = drawn_land(s, water.get());

    // --- Places: the homes they ask for, the homes their plan finds room for, and the ground round them.
    struct Place {
        int group, k, cell, homes;
        double people;
        Vector3 site;
        uint64_t ground;
        int planned = 0;
        core::buildable::Footprint room;
        std::array<float, 3> grade{};  // mean grade from the square out to 70, 150 and 400 m, as drawn
        float height = 0;
    };
    std::vector<Place> places;
    {
        std::lock_guard<std::mutex> lock(settle_mu_);
        for (const core::Group &g : s.society.groups) {
            const auto site = village_site_overrides_.find(g.id);
            const auto ground = site_keys_.find(g.id);
            if (g.survival.mobile() || site == village_site_overrides_.end() || ground == site_keys_.end()) continue;
            const double people = core::main_place_people(g.population);
            places.push_back({g.id, -1, g.cell, core::home_plots(people), people, site->second, ground->second});
            const auto away = outlying_sites_.find(g.id);
            if (away == outlying_sites_.end()) continue;
            const int n = std::min(core::outlying_places(g.population), static_cast<int>(away->second.size()));
            for (int k = 0; k < n; ++k) {
                const double some = core::outlying_people(g.population, n, k);
                places.push_back({g.id, k, g.cell, core::home_plots(some), some, away->second[static_cast<size_t>(k)], ground->second});
            }
        }
    }
    core::parallel_for(static_cast<int>(places.size()), core::parallel_threads(), [&](int begin, int end) {
        for (int i = begin; i < end; ++i) {
            Place &p = places[static_cast<size_t>(i)];
            const auto plan = place_plans_.get(s, p.cell, p.k, p.site, water.get(), p.ground, p.homes);
            p.planned = std::min(p.homes, static_cast<int>(plan->plan.homes.size()));
            const auto ground = ground_round(s, water.get(), p.site);
            p.room = core::buildable::footprint(*ground, kFootprintReachM, 1e12);
            const double mid = ground->height_m(0.0, 0.0);
            p.height = static_cast<float>(mid);
            const double far[3] = {70.0, 150.0, 400.0};
            for (int r = 0; r < 3; ++r) {
                double sum = 0.0;
                for (int a = 0; a < 12; ++a)
                    sum += std::fabs(ground->height_m(far[r] * std::cos(a * 0.5235987756), far[r] * std::sin(a * 0.5235987756)) - mid);
                p.grade[static_cast<size_t>(r)] = static_cast<float>(sum / 12.0 / far[r]);
            }
        }
    }, 2);
    {
        PackedInt32Array group, k, homes, planned;
        PackedVector3Array site;
        PackedFloat32Array people, open_m2, reach_m, grade_70, grade_150, grade_400, height_m;
        for (const Place &p : places) {
            group.push_back(p.group);
            k.push_back(p.k);
            homes.push_back(p.homes);
            planned.push_back(p.planned);
            site.push_back(p.site);
            people.push_back(static_cast<float>(p.people));
            open_m2.push_back(static_cast<float>(p.room.open_m2));
            reach_m.push_back(static_cast<float>(p.room.reach_m));
            grade_70.push_back(p.grade[0]);
            grade_150.push_back(p.grade[1]);
            grade_400.push_back(p.grade[2]);
            height_m.push_back(p.height);
        }
        Dictionary d;
        d["group"] = group;
        d["k"] = k;
        d["homes"] = homes;
        d["planned"] = planned;
        d["site"] = site;
        d["people"] = people;
        d["open_m2"] = open_m2;
        d["reach_m"] = reach_m;
        d["grade_70"] = grade_70;
        d["grade_150"] = grade_150;
        d["grade_400"] = grade_400;
        d["height_m"] = height_m;
        out["places"] = d;
    }

    // --- Roads, over the ground with its rivers, but not where a bridge carries them.
    std::shared_ptr<TradeViewData> trade;
    {
        std::lock_guard<std::mutex> lock(trade_mu_);
        trade = active_trade_;
    }
    if (const auto laid = trade ? lay_roads(*trade) : nullptr; laid) {
        struct Road {
            core::buildable::WayGrade grade;
            Vector3 worst;
            double km = 0.0, straight_km = 0.0;
        };
        std::vector<Road> roads(laid->roads.size());
        core::parallel_for(static_cast<int>(roads.size()), core::parallel_threads(), [&](int begin, int end) {
            for (int i = begin; i < end; ++i) {
                Road &r = roads[static_cast<size_t>(i)];
                const auto &points = laid->roads[static_cast<size_t>(i)].points;
                if (points.size() < 2) continue;
                std::vector<double> high;
                std::vector<Vector3> at;
                double left = 0.0;
                for (size_t p = 1; p < points.size(); ++p) {
                    const Vector3 a = points[p - 1].normalized(), b = points[p].normalized();
                    const double len = a.distance_to(b) * planet_m;
                    for (; left < len; left += kRoadStepM) {
                        at.push_back(a.lerp(b, static_cast<float>(left / len)).normalized());
                        high.push_back(water->clearance_dir(at.back()) < kBridgeKm && !high.empty()
                                           ? high.back() : core::buildable::kCloseRelief * std::max(0.0, wet_land.standing_m(to_core(at.back()))));
                    }
                    left -= len;
                    r.km += 0.001 * len;
                }
                r.grade = core::buildable::grade_of(high, kRoadStepM);
                r.straight_km = 0.001 * planet_m * points.front().normalized().distance_to(points.back().normalized());
                double most = -1.0;
                for (size_t p = 1; p < high.size(); ++p)
                    if (std::fabs(high[p] - high[p - 1]) > most) {
                        most = std::fabs(high[p] - high[p - 1]);
                        r.worst = at[p];
                    }
            }
        }, 2);
        PackedInt64Array edge;
        PackedVector3Array a, b, worst;
        PackedFloat32Array km, straight_km, steepest, steep_km, too_steep_km;
        for (size_t i = 0; i < roads.size(); ++i) {
            const Road &r = roads[i];
            edge.push_back(static_cast<int64_t>(trade->road_edges[i].edge_key));
            a.push_back(trade->road_edges[i].dir_a);
            b.push_back(trade->road_edges[i].dir_b);
            worst.push_back(r.worst);
            km.push_back(static_cast<float>(r.km));
            straight_km.push_back(static_cast<float>(r.straight_km));
            steepest.push_back(static_cast<float>(r.grade.steepest));
            steep_km.push_back(static_cast<float>(0.001 * r.grade.steep_m));
            too_steep_km.push_back(static_cast<float>(0.001 * r.grade.too_steep_m));
        }
        Dictionary d;
        d["edge"] = edge;
        d["a"] = a;
        d["b"] = b;
        d["worst"] = worst;
        d["km"] = km;
        d["straight_km"] = straight_km;
        d["steepest"] = steepest;
        d["steep_km"] = steep_km;
        d["too_steep_km"] = too_steep_km;
        out["roads"] = d;
    }

    // --- Rivers: the ground along the middle of each, which the water is painted on, from its source down.
    struct Run {
        int first = 0, last = 0;  // of the mask's segments
        double up_m = 0.0, up_km = 0.0, km = 0.0, nominal_m = 0.0;
        int over = 0;  // what the climb crosses: 1 a lake, 2 the sea, 0 neither
        Vector3 worst;
    };
    std::vector<Run> runs;
    for (int i = 0; i < static_cast<int>(water->segments.size()); ++i) {
        const auto &seg = water->segments[static_cast<size_t>(i)];
        if (runs.empty() || water->segments[static_cast<size_t>(i) - 1].reach != seg.reach ||
            water->segments[static_cast<size_t>(i) - 1].b != seg.a)
            runs.push_back({i, i});
        runs.back().last = i;
    }
    core::parallel_for(static_cast<int>(runs.size()), core::parallel_threads(), [&](int begin, int end) {
        for (int i = begin; i < end; ++i) {
            Run &r = runs[static_cast<size_t>(i)];
            std::vector<double> high;
            std::vector<Vector3> at;
            std::vector<uint8_t> wet;
            for (int k = r.first; k <= r.last; ++k) {
                const auto &seg = water->segments[static_cast<size_t>(k)];
                if (std::max(seg.past.x, seg.past.y) > 0.0f) break;  // past its mouth
                r.nominal_m = std::max(r.nominal_m, static_cast<double>(seg.end_m - seg.start_m));
                const double len = seg.a.distance_to(seg.b) * planet_m;
                const int n = std::max(1, static_cast<int>(len / kRiverStepM));
                for (int j = 0; j < n; ++j) {
                    at.push_back(seg.a.lerp(seg.b, static_cast<float>(j) / n).normalized());
                    const core::DrawnLand::Ground g = wet_land.at(to_core(at.back()));  // (a lake's own level, in a lake)
                    wet.push_back(g.height_m < s.params.ocean_level_m ? 2 : g.surface_m > g.height_m ? 1 : 0);
                    high.push_back(core::buildable::kCloseRelief * std::max(0.0, std::max(g.height_m, g.surface_m) - s.params.ocean_level_m));
                }
                r.km += 0.001 * len;
            }
            int where = 0;
            r.up_m = core::buildable::uphill(high, &where);
            if (!at.empty()) r.worst = at[static_cast<size_t>(where)];
            if (r.up_m > 0.0) {
                const auto from = std::min_element(high.begin(), high.begin() + where + 1) - high.begin();
                for (size_t k = static_cast<size_t>(from); k <= static_cast<size_t>(where); ++k) r.over = std::max(r.over, static_cast<int>(wet[k]));
            }
            for (size_t k = 1; k < high.size(); ++k)
                if (high[k] > high[k - 1] + 0.5) r.up_km += 0.001 * kRiverStepM;
        }
    }, 8);
    {
        PackedInt32Array reach, over;
        PackedVector3Array worst;
        PackedFloat32Array km, up_m, up_km, nominal_m, half_km;
        for (const Run &r : runs) {
            reach.push_back(water->segments[static_cast<size_t>(r.first)].reach);
            worst.push_back(r.worst);
            over.push_back(r.over);
            km.push_back(static_cast<float>(r.km));
            up_m.push_back(static_cast<float>(r.up_m));
            up_km.push_back(static_cast<float>(r.up_km));
            nominal_m.push_back(static_cast<float>(r.nominal_m));
            half_km.push_back(water->segments[static_cast<size_t>(r.last)].half_km.x);
        }
        Dictionary d;
        d["reach"] = reach;
        d["worst"] = worst;
        d["km"] = km;
        d["over"] = over;
        d["up_m"] = up_m;
        d["up_km"] = up_km;
        d["nominal_m"] = nominal_m;
        d["half_km"] = half_km;
        out["rivers"] = d;
    }
    return out;
}
