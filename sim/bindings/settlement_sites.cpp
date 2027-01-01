#include "settlement_sites.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "place_plans.h"
#include "societas/sim/buildable.h"
#include "societas/sim/lake_water.h"
#include "societas/sim/region.h"
#include "societas/sim/settlements.h"

using namespace godot;
namespace core = societas;

namespace societas_bindings {

namespace {

inline Vector3 offset_dir(const Vector3 &c, const Vector3 &north, const Vector3 &east, double x, double y,
                          double place_scale, double planet_km) {
    const double s = place_scale / planet_km;
    return (c + (east * static_cast<real_t>(x) + north * static_cast<real_t>(y)) * static_cast<real_t>(s))
        .normalized();
}

constexpr double kVillageYardKm = 0.070;
// The buildings stand on the land as drawn. A village's yard is first choice only where its drawn grade stays
// within kSiteMaxGrade (rise over run), as the layout keeps each building's footprint (PlacesView.MAX_GRADE): the
// plinths that level the buildings then stay low.
constexpr double kCloseRelief = core::buildable::kCloseRelief;
constexpr double kSiteMaxGrade = 0.10;

// Site rule 0: the rule places were founded by before save version 52, kept so that each of them stands
// where it did as nearly as the shores and rivers allow. Use the same underlying relief on both sides of a
// tile handoff. Choosing from resident triangles would move a home when the camera returned.
Vector3 founded_before_v52(const core::Snapshot &s, const core::Group &g, const RiverMaskMirror *water) {
    const auto &grid = *s.grid;
    const double radius = s.params.radius_km;
    const Vector3 center = to_godot(grid.center(g.cell));
    Vector3 origin = default_village_dir(grid, g, grid.cell_count());
    // Flood memory can point to a distant high cell. Keep its bearing
    // but bring the search (including its last resort) back onto home land.
    if (grid.cell_at(to_core(origin)) != g.cell) {
        const float span = center.distance_to(origin);
        const float limit = grid.neighbor_distance(grid.neighbor_begin(g.cell)) * 0.38f;
        origin = center.lerp(origin, std::min(1.0f, limit / span)).normalized();
        if (grid.cell_at(to_core(origin)) != g.cell) origin = center;
    }
    Vector3 up, north, east;
    frame_at(origin, up, north, east);
    const core::DrawnLand land = drawn_land(s, water);
    auto height = [&](const Vector3 &d) {
        const double h = core::region_height_m(grid, s.elevation, s.config.seed, radius, to_core(d), 1.0, s.fine.get()) - s.params.ocean_level_m;
        return h > 2.0 ? h : land.wet(to_core(d)) ? std::min(h, 0.0) : 2.0;  // the drawn shore runs a little way off the smooth one
    };
    // Keep the broad relief for ranking, but validate the winning yard on the ground as drawn.
    auto clearance = [&](const Vector3 &d) { return land.standing_m(to_core(d)); };
    Vector3 best = origin;
    int quality = 0;
    double score = -1e30;
    const double phase = (static_cast<uint32_t>(g.cell) * 2654435761u >> 16) * (6.283185307 / 65536);
    const double reach = std::min(g.above_flood() ? 2.0 : 11.5, grid.neighbor_distance(grid.neighbor_begin(g.cell)) * radius * 0.46);
    auto consider = [&](const Vector3 &d, double shore_km) {
        if (grid.cell_at(to_core(d)) != g.cell) return;
        const double bank = water ? water->clearance_dir(d) : 100;
        const double h = height(d);
        if (bank < 0.045 || (h < 2 && quality >= 3)) return;
        // Prefer room for the whole yard and the buildings' bank clearance.
        // Keep constrained sites eligible on narrow spits and islands.
        const double hx = height(offset_dir(d, north, east, kVillageYardKm, 0, 1, radius));
        const double hy = height(offset_dir(d, north, east, 0, kVillageYardKm, 1, radius));
        const double grade = std::hypot(hx - h, hy - h) / kVillageYardKm;
        const bool exposed = bank >= kVillageYardKm + 0.035 && hx >= 1.5 && hy >= 1.5 &&
            (h > 30.0 || (height(offset_dir(d, north, east, -kVillageYardKm, 0, 1, radius)) >= 1.5 &&
                          height(offset_dir(d, north, east, 0, -kVillageYardKm, 1, radius)) >= 1.5));
        const double distance = origin.distance_to(d) * radius;
        const double access = g.above_flood() ? 0.0 : 4.0 / (1.0 + 3.0 * std::min(bank, shore_km));
        const double value = (exposed ? 2.0 : 0.0) + access + 1.2 / (1 + std::abs(h - 12) * 0.04) -
                             0.06 * grade - distance * (g.above_flood() ? 1.5 : 0.025);
        if (quality == 4 && value <= score) return;
        const double dry = clearance(d);
        if (dry <= 0.0) return;
        bool yard = dry >= 1.5 && bank >= kVillageYardKm + 0.035;
        double rise = 0.0;  // the drawn yard's greatest rise or fall from its middle, metres
        for (int i = 0; yard && i < 8; ++i) {
            const double angle = i * 0.7853981633974483;
            const double edge = clearance(offset_dir(d, north, east, kVillageYardKm * std::cos(angle),
                                                     kVillageYardKm * std::sin(angle), 1, radius));
            yard = edge >= 1.5;
            rise = std::max(rise, std::abs(edge - dry) * kCloseRelief);
        }
        const bool level = rise <= kSiteMaxGrade * kVillageYardKm * 1000.0;
        // A level yard above the floods first, then a steep one above them, then any yard.
        const int rank = yard ? (h >= 2 ? (level ? 4 : 3) : 2) : 1;
        const double worth = rank == 3 ? value - rise : value;  // of the steep yards, the least steep
        if (rank > quality || (rank == quality && worth > score)) {
            quality = rank;
            score = worth;
            best = d;
        }
    };
    consider(origin, 100.0);
    for (int i = 0; i < 18; ++i) {
        const double angle = phase + i * 2.39996323;
        const double r = reach * std::sqrt((i + 0.4) / 18.0);
        const Vector3 d = offset_dir(origin, north, east, r * std::cos(angle), r * std::sin(angle), 1, radius);
        consider(d, 100.0);
        if (!water || g.above_flood()) continue;
        const auto river = water->nearest_dir(d);
        if (river.dist > 3.0 || river.away.is_zero_approx()) continue;
        for (double setback : {0.07, 0.16, 0.35}) {
            for (double side : {1.0, -1.0})
                consider((river.middle + river.away * (side * (river.half_km + setback) / radius)).normalized(), 100.0);
        }
    }
    // Trace real coastlines toward each wet neighbour. A coastal cell can
    // have its buildable shore well outside the spiral around its centre.
    if (!g.above_flood() && height(center) > 0.0) {
        for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e) {
            const int neighbour = grid.neighbor(e);
            if (s.elevation[neighbour] > s.params.ocean_level_m) continue;
            Vector3 wet = to_godot(grid.center(neighbour));
            Vector3 dry = center;
            for (int i = 0; i < 16; ++i) {
                const Vector3 mid = (wet + dry).normalized();
                (land.wet(to_core(mid)) ? wet : dry) = mid;
            }
            const double span = dry.distance_to(center) * radius;
            if (span <= 0.0) continue;
            for (double setback : {0.12, 0.28, 0.55, 1.0, 2.0})
                consider(dry.lerp(center, std::min(1.0, setback / span)).normalized(), setback);
        }
    }
    // A lake's towns stand by its water too, on whichever shore of their cell has the best ground.
    if (!g.above_flood() && s.lake_water && !s.lake_water->empty()) {
        for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e) {
            const int neighbour = grid.neighbor(e);
            if (!core::lake_cell(s.lake_water.get(), neighbour)) continue;
            Vector3 wet = to_godot(grid.center(neighbour));
            Vector3 dry = center;
            for (int i = 0; i < 16; ++i) {
                const Vector3 mid = (wet + dry).normalized();
                (land.wet(to_core(mid)) ? wet : dry) = mid;
            }
            const double span = dry.distance_to(center) * radius;
            if (span <= 0.0) continue;
            for (double setback : {0.22, 0.45, 0.9, 1.8})
                consider(dry.lerp(center, std::min(1.0, setback / span)).normalized(), setback);
        }
    }
    // A low island or displaced flood refuge may have no dry candidates
    // near the original site. Search the rest of the home cell.
    if (quality < 2) {
        consider(center, 100.0);
        for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e) {
            const auto adjacent = to_godot(grid.center(grid.neighbor(e)));
            for (float t : {0.15f, 0.30f, 0.45f})
                consider(center.lerp(adjacent, t).normalized(), 100.0);
        }
    }
    return best;
}

// --- Site rule 1: the best ground a district has -----------------------------------------------------

constexpr double kEdgeKm = 0.9;          // a site keeps this far inside its district, so two never meet across the line
constexpr double kHamletGapKm = 1.5;     // between two outlying places, more or less
constexpr double kHamletOffKm = 1.3;     // from the main place
constexpr int kSpiral = 34;              // points looked at across a district, besides the banks and shores near them
constexpr int kLookedOver = 14;          // of the best of them, how many yards are measured on the drawn ground
constexpr double kNoRoom = 8.0;          // what a site with no ground for a town loses: more than any water is worth

struct Spot {
    Vector3 dir;
    double shore_km = 1e9;  // from a sea or lake shore
    double score = 0.0;
};

// The land of one district as its founders would read it.
struct Survey {
    const core::Snapshot &s;
    const RiverMaskMirror *water;
    const core::HexGrid &grid;
    const int cell;
    const double radius;
    const Vector3 centre;
    const core::DrawnLand land;
    Vector3 up, north, east;

    Survey(const core::Snapshot &snap, int c, const RiverMaskMirror *w)
        : s(snap), water(w), grid(*snap.grid), cell(c), radius(snap.params.radius_km), centre(to_godot(snap.grid->center(c))),
          land(drawn_land(snap, w)) {
        frame_at(centre, up, north, east);
    }

    Vector3 at(const Vector3 &d, double x_km, double y_km) const { return offset_dir(d, north, east, x_km, y_km, 1, radius); }
    // The land's own relief, metres above the sea, the same at every distance of the camera.
    double height(const Vector3 &d) const {
        return std::max(1.0, core::region_height_m(grid, s.elevation, s.config.seed, radius, to_core(d), 1.0, s.fine.get()) - s.params.ocean_level_m);
    }
    // The ground as drawn close up; below 0 in the sea and in a lake.
    double drawn(const Vector3 &d) const { return land.standing_m(to_core(d)); }
    bool wet(const Vector3 &d) const { return land.wet(to_core(d)); }
    // From the district's own line, km (below 0 outside it).
    double inside_km(const Vector3 &d) const {
        double least = 1e9;
        const double own = d.distance_to(centre);
        for (int e = grid.neighbor_begin(cell); e < grid.neighbor_end(cell); ++e)
            least = std::min(least, 0.5 * (static_cast<double>(d.distance_to(to_godot(grid.center(grid.neighbor(e))))) - own));
        return least * radius;
    }

    // What the ground offers a place: water at hand (more at a confluence, a river's mouth or a sheltered
    // bay), level land for fields and a dry stand above the river.
    double worth(Spot &p) const {
        const Vector3 &d = p.dir;
        const double h = height(d);
        double water_worth = 0.0;
        double river_worth = 0.0, stand = 0.0;
        if (water) {
            const auto r = water->nearest_dir(d);
            if (r.dist < RiverMaskMirror::kReachKm) {
                river_worth = 3.2 / (1.0 + 1.8 * std::max(0.0, r.dist - 0.12)) * (0.75 + 0.25 * std::min(1.0, r.half_km / 0.12));
                if (r.dist < 1.0) {
                    for (int i = 0; i < 6; ++i) {
                        const double a = i * 1.0471975512;
                        const auto near = water->nearest_dir(at(d, 0.8 * std::cos(a), 0.8 * std::sin(a)));
                        if (near.reach != r.reach && near.dist < 0.35) {
                            river_worth += 1.2;  // where two rivers meet
                            break;
                        }
                    }
                    const double over = h - height(r.middle);
                    if (over >= 2.0 && over <= 35.0) stand = 0.5;
                }
            }
        }
        double shore_worth = 0.0;
        if (p.shore_km < 6.0) {
            shore_worth = 3.0 / (1.0 + 1.8 * std::max(0.0, p.shore_km - 0.2));
            if (p.shore_km < 1.5) {
                int open = 0;
                for (int i = 0; i < 8; ++i) {
                    const double a = i * 0.7853981633974483;
                    open += wet(at(d, 2.2 * std::cos(a), 2.2 * std::sin(a)));
                }
                // Land on most sides is a bay or an inlet; water on most is a bare headland.
                shore_worth += open == 0 ? 0.0 : std::clamp((4.5 - open) / 2.5, -1.0, 1.0);
            }
        }
        water_worth = std::max(river_worth, shore_worth) + 0.4 * std::min(river_worth, shore_worth);
        double climb = 0.0;
        for (int i = 0; i < 6; ++i) {
            const double a = 0.5 + i * 1.0471975512;
            climb += std::abs(height(at(d, 1.2 * std::cos(a), 1.2 * std::sin(a))) - h) / 1200.0;
        }
        const double level = 1.7 * (1.0 - std::min(1.6, climb / 6.0 / 0.05));
        return water_worth + level + stand;
    }

    // The yard round a site as drawn: what it costs to build there. A dry, level yard costs nothing.
    double yard_cost(const Vector3 &d, bool &fits) const {
        fits = false;
        const double bank = water ? water->clearance_dir(d) : 100.0;
        const double mid = drawn(d);
        if (mid < 1.5 || bank < 0.06) return 1e9;
        double rise = 0.0;
        bool dry = bank >= kVillageYardKm + 0.02;
        for (int i = 0; i < 8; ++i) {
            const double a = i * 0.7853981633974483;
            const double edge = drawn(at(d, kVillageYardKm * std::cos(a), kVillageYardKm * std::sin(a)));
            dry = dry && edge >= 1.5;
            rise = std::max(rise, std::abs(edge - mid) * kCloseRelief);
        }
        fits = dry;
        const double most = kSiteMaxGrade * kVillageYardKm * 1000.0;
        return (rise <= most ? 0.0 : 1.2 + 0.12 * (rise - most)) + (dry ? 0.0 : 4.0);
    }

    // Room to grow: how much of the ground a town would cover is dry land.
    double room(const Vector3 &d) const {
        int dry = 0;
        for (int i = 0; i < 8; ++i) {
            const double a = 0.2 + i * 0.7853981633974483;
            const Vector3 e = at(d, 0.35 * std::cos(a), 0.35 * std::sin(a));
            dry += drawn(e) >= 1.5 && (!water || water->clearance_dir(e) > 0.03);
        }
        return 0.15 * dry;
    }

    // How much of the ground a town needs lies round a site, all of it within reach of its square over ground that
    // streets can climb: 1 for all of it, 0 for a ledge under a cliff.
    double town_ground(const Vector3 &d) const {
        namespace b = core::buildable;
        return b::footprint(*ground_round(s, water, d), b::kTownReachM, b::kTownRoomM2).open_m2 / b::kTownRoomM2;
    }
    bool hamlet_ground(const Vector3 &d) const {
        namespace b = core::buildable;
        return b::footprint(*ground_round(s, water, d), b::kHamletReachM, b::kHamletRoomM2).open_m2 >= b::kHamletRoomM2;
    }

    void add(std::vector<Spot> &out, const Vector3 &d, double shore_km) const {
        if (inside_km(d) < kEdgeKm || (water && water->clearance_dir(d) < 0.06) || wet(d)) return;
        Spot p{d, shore_km, 0.0};
        p.score = worth(p) + 0.3 * (2.0 * whim(static_cast<int>(out.size())) - 1.0);
        out.push_back(p);
    }
    // A point of open ground, and the banks of the river near it.
    void add_ground(std::vector<Spot> &out, const Vector3 &d) const {
        add(out, d, 1e9);
        if (!water) return;
        const auto river = water->nearest_dir(d);
        if (river.dist > 4.5 || river.away.is_zero_approx()) return;
        for (double side : {1.0, -1.0})
            for (double setback : {0.11, 0.24})
                add(out, (river.middle + river.away * (side * (river.half_km + setback) / radius)).normalized(), 1e9);
    }

    // The banks, shores and open ground of the district, each with its worth, in a fixed order.
    std::vector<Spot> spots() const {
        std::vector<Spot> out;
        const double spacing = grid.neighbor_distance(grid.neighbor_begin(cell)) * radius;
        const double phase = 6.283185307 * whim(1001);
        for (int i = 0; i < kSpiral; ++i) {
            // Spread over the whole district, but off any pattern the eye could follow.
            const double a = phase + i * 2.39996323 + 1.1 * (whim(2000 + i) - 0.5);
            const double r = 0.56 * spacing * std::sqrt((i + 0.4) / kSpiral) * (0.8 + 0.4 * whim(3000 + i));
            add_ground(out, at(centre, r * std::cos(a), r * std::sin(a)));
        }
        // Shores, traced along rays toward each wet neighbour and the corners beside it.
        const int n0 = grid.neighbor_begin(cell), n1 = grid.neighbor_end(cell);
        for (int e = n0; e < n1; ++e) {
            const int here = grid.neighbor(e);
            const bool sea = s.elevation[here] <= s.params.ocean_level_m;
            if (!sea && !core::lake_cell(s.lake_water.get(), here)) continue;
            const Vector3 out_dir = to_godot(grid.center(here));
            for (double turn : {0.0, 0.32, -0.32}) {
                const Vector3 side = out_dir.cross(centre).normalized();
                Vector3 wet_end = (out_dir + side * (turn * out_dir.distance_to(centre))).normalized();
                Vector3 dry_end = centre;
                if (!wet(wet_end) || wet(dry_end)) continue;
                for (int i = 0; i < 14; ++i) {
                    const Vector3 mid = (wet_end + dry_end).normalized();
                    (wet(mid) ? wet_end : dry_end) = mid;
                }
                const double span = dry_end.distance_to(centre) * radius;
                if (span <= 0.0) continue;
                for (double setback : {0.2, 0.42, 0.9})
                    add(out, dry_end.lerp(centre, std::min(1.0, setback / span)).normalized(), setback);
            }
        }
        return out;
    }

    // A small number of its own for each spot of a district: one clan's choice between two equal banks.
    double whim(int k) const {
        uint64_t h = core::kFnvOffset;
        const int64_t v[3] = {static_cast<int64_t>(s.config.seed), cell, k};
        core::fnv1a(h, v, sizeof(v));
        h ^= h >> 29;
        return static_cast<double>((h * 0x9E3779B97F4A7C15ull) >> 40) / 16777216.0;
    }
};

}  // namespace

Vector3 default_village_dir(const core::HexGrid &grid, const core::Group &g, int cells) {
    if (g.cell < 0 || g.cell >= cells) return Vector3(0, 1, 0);
    Vector3 at = to_godot(grid.center(g.cell));
    if (g.above_flood() && g.uphill >= 0 && g.uphill < cells) {
        const Vector3 up = to_godot(grid.center(g.uphill));
        if (up != Vector3()) at = at.slerp(up, 0.46f);
    }
    return at.normalized();
}

namespace {

// After a flood that is told of, a place builds again on the first good ground above the water, on the side
// the land rises (Group::uphill): a terrace a walk from the old village, whose fields it still works.
Vector3 above_the_flood(const Survey &land, const Vector3 &old_site, int uphill) {
    constexpr double kNearKm = 0.7, kFarKm = 4.0, kRiseM = 8.0;
    double level = land.height(old_site);
    if (land.water)
        if (const auto r = land.water->nearest_dir(old_site); r.dist < RiverMaskMirror::kReachKm) level = land.height(r.middle);
    const Vector3 rising = to_godot(land.grid.center(uphill)) - old_site;
    const double bearing = std::atan2(rising.dot(land.north), rising.dot(land.east));
    double best = -1e30;
    Vector3 site = old_site;
    for (double km = kNearKm; km <= kFarKm; km *= 1.3) {
        for (int i = 0; i < 16; ++i) {
            const double turn = i * 0.39269908169872414;
            const Vector3 d = land.at(old_site, km * std::cos(bearing + turn), km * std::sin(bearing + turn));
            if (land.inside_km(d) < kEdgeKm || (land.water && land.water->clearance_dir(d) < 0.25)) continue;
            const double score = 4.0 * std::clamp((land.height(d) - level) / kRiseM, 0.0, 1.0) - km + 0.4 * std::cos(turn);
            if (score <= best) continue;
            bool fits = false;
            const double cost = land.yard_cost(d, fits);
            if (!fits || score - cost <= best) continue;
            const double stands = score - cost - kNoRoom * (1.0 - land.town_ground(d));
            if (stands <= best) continue;
            best = stands;
            site = d;
        }
    }
    return site;
}

}  // namespace

Vector3 site_of(const core::Snapshot &s, const core::Mark &m, const RiverMaskMirror *water) {
    core::Group g;
    g.cell = m.cell;
    g.site_rule = m.site_rule;
    g.toward = m.market;
    g.uphill = m.uphill;
    g.above_flood_years = m.uphill >= 0 ? m.years : -1.0;
    return choose_site(s, g, water);
}

namespace {

Vector3 pick_main_site(const core::Snapshot &s, const core::Group &g, const RiverMaskMirror *water,
                       const Survey &land, std::vector<Spot> spots) {
    if (g.toward >= 0 && g.toward < land.grid.cell_count()) {
        // Drawn by the market next door: the nearer to it, the better.
        const Vector3 market = to_godot(land.grid.center(g.toward));
        const double spacing = land.centre.distance_to(market);
        for (Spot &p : spots) p.score += 2.0 * std::clamp(1.25 - p.dir.distance_to(market) / spacing, 0.0, 1.0);
    }
    std::stable_sort(spots.begin(), spots.end(), [](const Spot &a, const Spot &b) { return a.score > b.score; });
    double best = -1e30;
    Vector3 site;
    bool roomy = false;  // where none of the best has the ground for a town, the rest of the district is looked over
    for (int i = 0; i < static_cast<int>(spots.size()) && (i < kLookedOver || !roomy); ++i) {
        if (spots[i].score + 1.2 <= best) break;  // no yard could make up for it
        bool fits = false;
        const double cost = land.yard_cost(spots[i].dir, fits);
        if (cost >= 1e8) continue;
        double score = spots[i].score - cost + land.room(spots[i].dir);
        if (score <= best || !fits) continue;
        const double ground = land.town_ground(spots[i].dir);
        score -= kNoRoom * (1.0 - ground);
        if (score <= best) continue;
        best = score;
        site = spots[i].dir;
        roomy = ground >= 1.0;
    }
    if (best <= -1e29) return founded_before_v52(s, g, water);
    return g.above_flood() && g.uphill >= 0 && g.uphill < land.grid.cell_count() ? above_the_flood(land, site, g.uphill) : site;
}

std::vector<Vector3> pick_outlying_sites(const Survey &land, const Vector3 &main_site, std::vector<Spot> spots) {
    std::vector<Vector3> out;
    // More of the ground within a walk of the main place, where most of its people's fields are.
    for (int i = 0; i < kSpiral; ++i) {
        const double a = 6.283185307 * land.whim(4000 + i);
        const double r = kHamletOffKm * std::pow(9.0, land.whim(5000 + i));
        land.add_ground(spots, land.at(main_site, r * std::cos(a), r * std::sin(a)));
    }
    for (Spot &p : spots) {
        const double km = p.dir.distance_to(main_site) * land.radius;
        p.score += 2.0 * std::exp(-std::max(0.0, km - 1.5) / 4.0);
    }
    std::stable_sort(spots.begin(), spots.end(), [](const Spot &a, const Spot &b) { return a.score > b.score; });
    std::vector<Vector3> seen;  // the sites there would be if all ground were level, so that leaving one out moves no other
    for (const Spot &p : spots) {
        if (static_cast<int>(out.size()) >= core::outlying::kMost) break;
        if (p.score < 0.8) break;  // steep, dry ground: no one stays
        if (p.dir.distance_to(main_site) * land.radius < kHamletOffKm) continue;
        const double gap = kHamletGapKm * (0.75 + 1.25 * land.whim(6000 + static_cast<int>(seen.size())));
        if (std::any_of(seen.begin(), seen.end(), [&](const Vector3 &o) { return o.distance_to(p.dir) * land.radius < gap; }))
            continue;
        bool fits = false;
        if (land.yard_cost(p.dir, fits) > 4.0 || !fits) continue;
        seen.push_back(p.dir);
        if (land.hamlet_ground(p.dir)) out.push_back(p.dir);
    }
    return out;
}

}  // namespace

Vector3 choose_site(const core::Snapshot &s, const core::Group &g, const RiverMaskMirror *water) {
    if (g.site_rule == 0) return founded_before_v52(s, g, water);
    const Survey land(s, g.cell, water);
    return pick_main_site(s, g, water, land, land.spots());
}

std::vector<Vector3> outlying_sites(const core::Snapshot &s, int cell, const Vector3 &main_site, const RiverMaskMirror *water) {
    if (cell < 0 || cell >= s.grid->cell_count()) return {};
    const Survey land(s, cell, water);
    return pick_outlying_sites(land, main_site, land.spots());
}

void choose_site_and_outlying(const core::Snapshot &s, const core::Group &g, const RiverMaskMirror *water,
                              bool want_outlying, Vector3 &site_out, std::vector<Vector3> &outlying_out) {
    outlying_out.clear();
    if (g.site_rule == 0) {
        site_out = founded_before_v52(s, g, water);
        if (want_outlying) outlying_out = outlying_sites(s, g.cell, site_out, water);
        return;
    }
    const Survey land(s, g.cell, water);
    std::vector<Spot> base_spots = land.spots();
    if (want_outlying) {
        site_out = pick_main_site(s, g, water, land, base_spots);
        outlying_out = pick_outlying_sites(land, site_out, std::move(base_spots));
    } else {
        site_out = pick_main_site(s, g, water, land, std::move(base_spots));
    }
}

}  // namespace societas_bindings
