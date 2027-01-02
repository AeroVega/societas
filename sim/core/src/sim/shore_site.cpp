#include "societas/sim/shore_site.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "societas/sim/buildable.h"

namespace societas {
namespace {

constexpr int kProbes = 48;  // from the place to the sea
// Straight on, then parallel ways round a river's mouth or a headland (km).
constexpr double kAsideKm[] = {0.0, -0.18, 0.18, -0.5, 0.5, -1.0, 1.0, -1.8, 1.8, -3.0, 3.0};
constexpr double kRiverKm = 0.025;  // a quay stands this far from a river's bank

constexpr double kWalkKm = 15.0;   // along the coast each way: half a district, and the next place has its own harbour
constexpr double kPaceKm = 0.1;
constexpr double kLookKm = 0.05;   // how finely the waterline is looked for at each pace
constexpr int kLook = 16;          // and how far to either side: a cove or a headland this deep is followed round

constexpr double kBackKm = buildable::kShoreBackM / 1000.0;
constexpr double kMostClimbM = buildable::kShoreGrade * buildable::kShoreBackM;
constexpr double kStepM = 15.0;            // and none of it a wall: no step this long may be steeper than a cart's road
constexpr double kQuayKm = 0.008, kPierKm = 0.012;  // dry for the quay behind the edge, water for the pier before it

class Search {
public:
    Search(double planet_km, const ShoreGround &ground) : R_(planet_km), ground_(ground) {}

    bool dry(const Vec3 &p) const { return ground_.height_m(p) >= 0.0; }

    // The water's edge between dry land and the sea, on the land's side.
    Vec3 edge(Vec3 land, Vec3 sea) const {
        for (int i = 0; i < 15 && length(sea - land) * R_ > 0.0005; ++i) {
            const Vec3 mid = normalize(land + sea);
            (dry(mid) ? land : sea) = mid;
        }
        return land;
    }

    bool clear(const Vec3 &p) const { return !ground_.river_clear_km || ground_.river_clear_km(p) >= kRiverKm; }

    // Whether a quay can stand at this shore at all; keeps it if it is the lowest so far.
    bool offer(const Vec3 &shore, const Vec3 &inland_way, bool walked, double along_km) {
        const auto back = [&](double km) { return normalize(shore + inland_way * (km / R_)); };
        if (!clear(shore) || !clear(back(0.04)) || !dry(back(kQuayKm)) || dry(back(-kPierKm))) return false;
        const Vec3 behind = back(kBackKm);
        double wall = 0.0, last = ground_.height_m(shore);
        const double from = last;
        for (double m = kStepM; m < buildable::kShoreBackM + 0.5; m += kStepM) {
            const double here = ground_.height_m(back(m / 1000.0));
            wall = std::max(wall, here - last);
            last = here;
        }
        const double climb = last - from;
        if (walked && climb < -1.0) return false;  // a spit, with water again behind it
        // The gentlest shore by its worst: how many times over what it may be.
        const double hard = std::max(climb / kMostClimbM, wall / (buildable::kRoadMostGrade * kStepM));
        if (!best.found || hard < hardness_) {
            hardness_ = hard;
            best = {true, hard < 1.0, walked, shore, behind, climb, along_km};
        }
        return true;
    }

    ShoreSite best;

private:
    double R_;
    const ShoreGround &ground_;
    double hardness_ = 0.0;
};

}  // namespace

ShoreSite find_shore(const Vec3 &from, const Vec3 &sea, double planet_km, const ShoreGround &ground) {
    Search search(planet_km, ground);
    const Vec3 across_raw = cross(from, sea);
    if (length(across_raw) < 1e-12) return search.best;
    const Vec3 across = normalize(across_raw);
    Vec3 first_edge{0, 0, 0}, first_inland{0, 0, 0};
    bool met = false;
    for (const double aside : kAsideKm) {
        Vec3 last{0, 0, 0}, start{0, 0, 0};
        bool was_dry = false;
        for (int i = 0; i < kProbes; ++i) {
            const double t = static_cast<double>(i) / (kProbes - 1);
            const Vec3 here = normalize(normalize(from * (1.0 - t) + sea * t) + across * (aside / planet_km));
            const bool is_dry = search.dry(here);
            if (i == 0) start = here;
            if (i > 0 && was_dry && !is_dry) {
                const Vec3 shore = search.edge(last, here);
                Vec3 inland = start - shore;
                inland = inland - shore * dot(inland, shore);
                if (length(inland) * planet_km < 0.001) break;
                inland = normalize(inland);
                if (!met) {
                    met = true;
                    first_edge = shore;
                    first_inland = inland;
                }
                search.offer(shore, inland, false, 0.0);
                break;
            }
            was_dry = is_dry;
            last = here;
        }
        if (search.best.gentle) return search.best;
    }
    if (!met) return search.best;

    // Cliffs, or river mouths, all along there. Both ways along the coast by turns, so that the nearest wins.
    struct Walker {
        Vec3 at, inland;
        double side;
        bool going = true;
    };
    Walker ways[2] = {{first_edge, first_inland, 1.0}, {first_edge, first_inland, -1.0}};
    for (int pace = 1; pace <= static_cast<int>(kWalkKm / kPaceKm); ++pace) {
        for (Walker &w : ways) {
            if (!w.going) continue;
            const Vec3 ahead = normalize(cross(w.inland, w.at)) * w.side;
            const Vec3 stand = normalize(w.at + ahead * (kPaceKm / planet_km));
            // The nearest waterline to either side, land behind and sea before.
            const bool here = search.dry(stand);
            w.going = false;
            Vec3 prev = stand;
            for (int k = 1; k <= kLook; ++k) {
                const Vec3 next = normalize(stand + w.inland * ((here ? -1.0 : 1.0) * k * kLookKm / planet_km));
                if (search.dry(next) != here) {
                    const Vec3 shore = here ? search.edge(prev, next) : search.edge(next, prev);
                    const Vec3 along = (shore - w.at) * w.side;
                    if (length(along) * planet_km < 0.01) break;
                    const Vec3 inland = normalize(cross(shore, normalize(along)));
                    // (kept to the landward side)
                    w.inland = dot(inland, w.inland) >= 0.0 ? inland : inland * -1.0;
                    w.at = shore;
                    w.going = true;
                    break;
                }
                prev = next;
            }
            if (!w.going) continue;
            search.offer(w.at, w.inland, true, pace * kPaceKm);
            if (search.best.gentle) return search.best;
        }
        if (!ways[0].going && !ways[1].going) break;
    }
    return search.best;
}

}  // namespace societas
