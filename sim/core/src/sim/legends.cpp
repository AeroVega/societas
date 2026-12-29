// Legendary beasts: the kinds, their homes, and the eons that made or lost them. See sim/legends.h.
// What happens between them and people is in legends_season.cpp.
#include "societas/sim/legends.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

#include "society_internal.h"
#include "societas/climate/climate.h"
#include "societas/sim/eon.h"
#include "societas/util/noise.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"

namespace societas {

using detail::key_of;
using detail::unit;

namespace legends {

namespace {

double ramp(double a, double b, double x) {
    if (a == b) return x >= b ? 1.0 : 0.0;
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
// 0 outside lo0..hi0, 1 within lo1..hi1.
double band(double lo0, double lo1, double hi1, double hi0, double x) { return ramp(lo0, lo1, x) * (1.0 - ramp(hi1, hi0, x)); }

constexpr KindRules kRules[kKinds] = {
    // id, name, words, sea, temper, length, mass, gravity, air, lifespan, mature, births,
    //   home, least, range, most, roam, arise, last, head start, notice, sign, sight, harm, harm most, hunted
    {"gonda", "Gonda", "the thing under the sand", false, Temper::Dangerous, 136.0, 110.0, 0.55, 0.0, 240.0, 40.0, 0.045,
     3.0e4, 1.2e6, 2.5e6, 24, 90.0, 1.4e-4, 60.0, 140.0, 80.0, 0.010, 0.0018, 0.0016, 6.0, 0.0},
    {"ingalomber", "Ingalomber", "the arms of the deep", true, Temper::Dangerous, 184.0, 95.0, 0.0, 0.0, 160.0, 25.0, 0.065,
     8.0e5, 6.0e7, 2.5e7, 28, 420.0, 1.4e-4, 60.0, 0.0, 260.0, 0.006, 0.0016, 0.0014, 9.0, 0.0},
    {"lacereon", "Lacereon", "the long back in the warm shallows", true, Temper::Defensive, 112.0, 40.0, 0.0, 0.0, 130.0, 18.0, 0.075,
     7.0e4, 9.0e5, 4.0e6, 26, 300.0, 3.3e-4, 60.0, 60.0, 160.0, 0.012, 0.0030, 0.0012, 4.0, 0.10},
    {"scrimador", "Scrimador", "the leaf that flies", false, Temper::Defensive, 28.0, 0.16, 0.8, 0.45, 90.0, 12.0, 0.120,
     3.0e4, 8.0e5, 1.5e6, 30, 120.0, 1.7e-4, 60.0, 180.0, 60.0, 0.004, 0.0028, 0.0010, 2.0, 0.05},
    {"mirewallow", "Mirewallow", "the old one in the water", false, Temper::Defensive, 52.0, 24.0, 0.7, 0.0, 180.0, 30.0, 0.070,
     9.0e3, 2.5e5, 5.0e5, 24, 40.0, 2.8e-4, 60.0, 60.0, 45.0, 0.012, 0.0024, 0.0012, 3.0, 0.10},
    {"ornadon", "Ornadon", "the walking hill", false, Temper::Peaceful, 48.0, 70.0, 1.0, 0.0, 180.0, 28.0, 0.065,
     3.0e4, 1.2e6, 2.0e6, 24, 60.0, 1.2e-3, 60.0, 200.0, 70.0, 0.010, 0.0060, 0.0, 0.0, 0.10},
    {"archnid", "Archnid", "the knocking in the hill", false, Temper::Dangerous, 22.0, 0.45, 0.9, 0.0, 110.0, 16.0, 0.085,
     1.0e4, 3.0e5, 5.0e5, 28, 12.0, 7.0e-4, 60.0, 120.0, 32.0, 0.010, 0.0010, 0.050, 12.0, 0.0},
    {"beyunga", "Beyunga", "the island that dives", true, Temper::Peaceful, 232.0, 2400.0, 0.0, 0.0, 400.0, 60.0, 0.030,
     2.4e5, 4.0e6, 8.0e6, 20, 260.0, 4.6e-4, 60.0, 100.0, 200.0, 0.005, 0.0045, 0.0010, 12.0, 0.05},
    {"rimbore", "Rimbore", "the one that opens the ice", true, Temper::Peaceful, 74.0, 900.0, 0.0, 0.0, 220.0, 35.0, 0.035,
     5.0e4, 7.0e5, 3.0e6, 22, 350.0, 2.0e-4, 60.0, 60.0, 220.0, 0.012, 0.0040, 0.0008, 6.0, 0.15},
};

}  // namespace

const KindRules &rules(int kind) { return kRules[std::clamp(kind, 0, kKinds - 1)]; }

int kind_of(const std::string &id) {
    for (int k = 0; k < kKinds; ++k)
        if (id == kRules[k].id) return k;
    return -1;
}

const char *end_name(End e) {
    switch (e) {
        case End::Living: return "living";
        case End::Habitat: return "its home was lost";
        case End::Hunted: return "hunted out";
        case End::Dwindled: return "too few for too long";
        case End::HardAge: return "a hard age";
        case End::Time: return "time";
    }
    return "";
}

double body_scale(int kind, double gravity_g, double air) {
    const KindRules &r = rules(kind);
    const double g = std::clamp(gravity_g, 0.1, 5.0), a = std::clamp(air, 0.05, 20.0);
    return std::clamp(std::pow(g, -r.gravity_power) * std::pow(a, r.air_power), 0.3, 1.45);
}

// --- Homes ------------------------------------------------------------------------------------------

Habitats::Habitats(SocietyWorld &world) : generation_(world.generation()) {
    const HexGrid &grid = world.grid();
    const int n = grid.cell_count();
    cell_km_ = 1.0746 * std::sqrt(4.0 * 3.14159265358979 / n) * world.radius_km();
    cave_.assign(static_cast<size_t>(n), 0.0f);
    cold_.assign(static_cast<size_t>(n), 0.0f);
    shelf_.assign(static_cast<size_t>(n), 0);
    // Rock that water dissolves lies in belts a few hundred kilometres wide, where old warm seas stood.
    const GradientNoise lime(hash64(world.seed() ^ 0x11335707ull));
    parallel_for(n, 16, [&](int begin, int end) {
        for (int c = begin; c < end; ++c)
            if (world.height_m(c) > 0.0)
                cave_[static_cast<size_t>(c)] = static_cast<float>(ramp(0.02, 0.22, lime.fbm(grid.center(c) * 7.0, 3)));
    });
    // The sea's warmth along each latitude: a cold current is water colder than its neighbours east and west.
    constexpr int kBelts = 45;
    std::array<double, kBelts> sum{}, weight{};
    const auto belt = [](const Vec3 &p) { return (std::asin(std::clamp(p.z, -1.0, 1.0)) / 3.14159265358979 + 0.5) * kBelts - 0.5; };
    for (int c = 0; c < n; ++c) {
        if (world.height_m(c) > 0.0) continue;
        const size_t b = static_cast<size_t>(std::clamp(static_cast<int>(std::lround(belt(grid.center(c)))), 0, kBelts - 1));
        sum[b] += world.normal_temp(c) * grid.area(c);
        weight[b] += grid.area(c);
    }
    for (int b = 0; b < kBelts; ++b)
        if (weight[static_cast<size_t>(b)] > 0.0) sum[static_cast<size_t>(b)] /= weight[static_cast<size_t>(b)];
    const auto mean_at = [&](double at) {
        const int a = std::clamp(static_cast<int>(std::floor(at)), 0, kBelts - 1), b = std::min(a + 1, kBelts - 1);
        const double wa = weight[static_cast<size_t>(a)], wb = weight[static_cast<size_t>(b)];
        const double t = std::clamp(at - a, 0.0, 1.0);
        if (wa <= 0.0 && wb <= 0.0) return std::numeric_limits<double>::quiet_NaN();
        if (wa <= 0.0) return sum[static_cast<size_t>(b)];
        if (wb <= 0.0) return sum[static_cast<size_t>(a)];
        return sum[static_cast<size_t>(a)] * (1.0 - t) + sum[static_cast<size_t>(b)] * t;
    };
    std::vector<int32_t> coast;
    for (int c = 0; c < n; ++c) {
        const bool sea = world.height_m(c) <= 0.0;
        if (sea) {
            const double m = mean_at(belt(grid.center(c)));
            if (std::isfinite(m)) cold_[static_cast<size_t>(c)] = static_cast<float>(m - world.normal_temp(c));
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e)
                if (world.height_m(grid.neighbor(e)) > 0.0) {
                    coast.push_back(c);
                    break;
                }
        }
    }
    // Rings out from the coasts over the sea.
    const auto spread = [&](std::vector<int32_t> ring, std::vector<uint8_t> &mark, double km, bool over_sea) {
        for (const int32_t c : ring) mark[static_cast<size_t>(c)] = 1;
        for (int r = static_cast<int>(std::ceil(km / cell_km_)); r > 0 && !ring.empty(); --r) {
            std::vector<int32_t> next;
            for (const int32_t c : ring)
                for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                    const int32_t k = grid.neighbor(e);
                    if (mark[static_cast<size_t>(k)] || (world.height_m(k) <= 0.0) != over_sea) continue;
                    mark[static_cast<size_t>(k)] = 1;
                    next.push_back(k);
                }
            ring = std::move(next);
        }
    };
    spread(std::move(coast), shelf_, 1300.0, true);
}

double Habitats::cell_km2(const SocietyWorld &world, int cell) {
    return world.grid().area(cell) * world.radius_km() * world.radius_km();
}

double Habitats::fit(SocietyWorld &world, int kind, int cell) const {
    const size_t c = static_cast<size_t>(cell);
    const double h = world.height_m(cell), t = world.normal_temp(cell), rain = world.normal_rain(cell);
    if (rules(kind).sea) {
        if (h > 0.0) return 0.0;
        switch (kind) {
            case kIngalomber:  // the abyss, whatever the water above it, but not under the ice
                return ramp(2300.0, 3600.0, -h) * ramp(1.0, 5.0, t);
            case kLacereon:  // warm shallow water on a shelf: it has no gills to dive below about 260 m
                return band(22.0, 25.0, 31.0, 34.0, t) * band(10.0, 40.0, 150.0, 260.0, -h) * (shelf_[c] ? 1.0 : 0.3);
            case kBeyunga:  // cold water that wells up off a coast and feeds the plankton
                return shelf_[c] ? band(1.0, 4.0, 15.0, 19.0, t) * ramp(0.35, 1.3, cold_[c]) * ramp(40.0, 120.0, -h) : 0.0;
            case kRimbore:  // where the sea freezes and opens again, best over the shelf where weed and shellfish grow
                // (a planet's sea averages either well under freezing or well over it, so the band is wide)
                return band(-10.0, -7.0, 1.5, 4.5, t) * ramp(20.0, 80.0, -h) * (shelf_[c] ? 1.0 : 0.3);
            default: return 0.0;
        }
    }
    if (h <= 0.0 || (world.drainage().lake[c] && kind != kMirewallow)) return 0.0;
    switch (kind) {
        case kGonda:  // loose sand: hot, all but rainless, and level
            return (1.0 - ramp(90.0, 210.0, rain)) * ramp(13.0, 19.0, t) * (1.0 - ramp(4.0, 11.0, world.slope_m_per_km(cell))) *
                   (1.0 - ramp(1300.0, 2200.0, h));
        case kScrimador:  // tall evergreen forest that has stood for ages
            return world.land(cell).biome == kBiomeTropicalRainforest
                       ? ramp(1700.0, 2300.0, rain) * ramp(20.5, 23.5, t) * ramp(0.3, 0.55, world.land(cell).forest) * (1.0 - ramp(700.0, 1500.0, h))
                       : 0.0;
        case kMirewallow: {  // water that stands or crawls over warm, flat, wet ground
            const Drainage &d = world.drainage();
            if (d.lake[c] && (d.salt_lake(cell) || d.large_lake(cell))) return 0.0;
            const double wet = d.lake[c] ? 1.0 : ramp(0.4, 6.0, d.flow_km3[c] * 780.0 / cell_km2(world, cell));  // (a coarser cell gathers more water)
            return wet * ramp(1200.0, 1700.0, rain) * ramp(9.0, 15.0, t) * (1.0 - ramp(1.2, 3.6, world.slope_m_per_km(cell))) *
                   (1.0 - ramp(350.0, 700.0, h));
        }
        case kOrnadon:  // the fir and spruce of the cold north and south, on ground it can walk
            return world.land(cell).biome == kBiomeBorealForest
                       ? ramp(0.2, 0.45, world.land(cell).forest) * (1.0 - ramp(8.0, 22.0, world.slope_m_per_km(cell))) * (1.0 - ramp(1400.0, 2400.0, h))
                       : 0.0;
        case kArchnid:  // caves: limestone in hills, with rain enough to have carved it and to carry food down
            return cave_[c] * ramp(500.0, 900.0, rain) * ramp(1.0, 7.0, t) * band(3.0, 8.0, 45.0, 80.0, world.slope_m_per_km(cell)) *
                   band(60.0, 200.0, 2200.0, 3000.0, h);
        default: return 0.0;
    }
}

std::vector<Habitats::Patch> Habitats::patches(SocietyWorld &world, int kind, double least_km2) const {
    const HexGrid &grid = world.grid();
    const int n = grid.cell_count();
    std::vector<float> good(static_cast<size_t>(n));
    parallel_for(n, 16, [&](int begin, int end) {
        for (int c = begin; c < end; ++c) good[static_cast<size_t>(c)] = static_cast<float>(fit(world, kind, c));
    });
    std::vector<Patch> out;
    std::vector<uint8_t> seen(static_cast<size_t>(n), 0);
    for (int c0 = 0; c0 < n; ++c0) {
        if (seen[static_cast<size_t>(c0)] || good[static_cast<size_t>(c0)] < kFit) continue;
        Patch p;
        p.cells.push_back(c0);
        seen[static_cast<size_t>(c0)] = 1;
        float best = -1.0f;
        for (size_t i = 0; i < p.cells.size(); ++i) {
            const int c = p.cells[i];
            const float f = good[static_cast<size_t>(c)];
            p.km2 += f * cell_km2(world, c);
            if (f > best) {
                best = f;
                p.heart = c;
            }
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                const int k = grid.neighbor(e);
                if (seen[static_cast<size_t>(k)] || good[static_cast<size_t>(k)] < kFit) continue;
                seen[static_cast<size_t>(k)] = 1;
                p.cells.push_back(k);
            }
        }
        if (p.km2 >= least_km2) out.push_back(std::move(p));
    }
    std::stable_sort(out.begin(), out.end(), [](const Patch &a, const Patch &b) { return a.km2 > b.km2; });
    return out;
}

std::vector<int32_t> Habitats::reach(SocietyWorld &world, int kind, const std::vector<int32_t> &from, double most_km2,
                                     const std::vector<int32_t> &spoiled) const {
    const HexGrid &grid = world.grid();
    std::vector<int32_t> open = from, out;
    std::sort(open.begin(), open.end());
    open.erase(std::unique(open.begin(), open.end()), open.end());
    std::vector<int32_t> starts = open;
    std::vector<uint8_t> seen(static_cast<size_t>(grid.cell_count()), 0);
    for (const int32_t c : open) seen[static_cast<size_t>(c)] = 1;
    double km2 = 0.0;
    const auto good = [&](int32_t c) {
        return !std::binary_search(spoiled.begin(), spoiled.end(), c) ? fit(world, kind, c) : 0.0;
    };
    for (size_t i = 0; i < open.size() && km2 < most_km2; ++i) {
        const int32_t c = open[i];
        const double f = good(c);
        if (f >= kFit) {
            out.push_back(c);
            km2 += f * cell_km2(world, c);
        } else if (i >= starts.size()) {
            continue;  // (an animal standing on lost ground can still step off it)
        }
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int32_t k = grid.neighbor(e);
            if (seen[static_cast<size_t>(k)]) continue;
            seen[static_cast<size_t>(k)] = 1;
            if (good(k) >= kFit) open.push_back(k);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

Vec3 site(const HexGrid &grid, const Beast &b, int32_t cell) {
    const Vec3 at = grid.center(cell);
    const uint64_t k = key_of(0x5173ull, static_cast<uint64_t>(b.id), static_cast<uint64_t>(cell), 1);
    const double a = 2.0 * 3.14159265358979 * unit(k), r = 0.42 * std::sqrt(unit(k ^ 0x9E37ull));
    const double step = 1.0746 * std::sqrt(4.0 * 3.14159265358979 / grid.cell_count());
    const Vec3 up = std::fabs(at.z) < 0.9 ? Vec3{0.0, 0.0, 1.0} : Vec3{1.0, 0.0, 0.0};
    const Vec3 east = normalize(cross(up, at)), north = cross(at, east);
    return normalize(at + east * (std::cos(a) * r * step) + north * (std::sin(a) * r * step));
}

Vec3 met_at(const Society &s, const HexGrid &grid, double radius_km, const Sighting &e) {
    if (e.cell < 0 || e.cell >= grid.cell_count()) return {0.0, 0.0, 1.0};
    Beast b;
    b.id = e.beast;
    const Vec3 far = site(grid, b, e.cell);
    const Group *g = s.group(e.group);
    const Population *p = s.legends.population(e.population);
    if (!g || !p) return far;
    // Out from the village toward the animal's own country: the first of its ground on the way.
    const Vec3 from = grid.center(g->cell);
    const double gap = std::acos(std::clamp(dot(from, far), -1.0, 1.0)) * radius_km;
    for (double km = 4.0; km < gap; km += 2.0) {
        const Vec3 at = normalize(from * (1.0 - km / gap) + far * (km / gap));
        const int32_t c = grid.cell_at(at);
        if (c == e.cell || std::binary_search(p->range.begin(), p->range.end(), c)) return at;
    }
    return far;
}

Whereabouts whereabouts(const Society &s, const HexGrid &grid, double radius_km, const Population &p, const Beast &b, double now_years) {
    Whereabouts w;
    // One on a hunt is where its prey is.
    if (b.prey >= 0 && b.nights > 0 && b.lost == 0)
        if (const Group *g = s.group(b.prey)) {
            w.at = grid.center(g->cell);
            w.met = true;
            w.group = g->id;
            return w;
        }
    for (auto e = s.legends.sightings.rbegin(); e != s.legends.sightings.rend(); ++e) {
        if (now_years - e->years > 1.1 * s.season_years) break;
        if (e->population != p.id || e->beast != b.id || e->cell != b.cell) continue;
        if (e->what != Happening::Sign && e->what != Happening::Sighting && e->what != Happening::Harm) continue;
        w.at = met_at(s, grid, radius_km, *e);
        w.met = true;
        w.group = e->group;
        return w;
    }
    w.at = site(grid, b, b.cell);
    return w;
}

// --- A population set down --------------------------------------------------------------------------

namespace {

int32_t room_for(const SocietyWorld &, const KindRules &r, double km2, double scale) {
    // A smaller body needs less: food goes as mass to the three quarters, mass as length cubed.
    const double need = r.home_km2 * std::pow(scale, 2.25);
    return static_cast<int32_t>(std::clamp(km2 / need, 0.0, static_cast<double>(r.most)));
}

double habitat_km2(SocietyWorld &world, const Habitats &hab, int kind, const std::vector<int32_t> &cells) {
    double km2 = 0.0;
    for (const int32_t c : cells) km2 += hab.fit(world, kind, c) * Habitats::cell_km2(world, c);
    return km2;
}

// A population with its animals in place, or one with none when the ground holds too few.
Population settle(State &st, SocietyWorld &world, const Habitats &hab, int kind, int32_t heart, double now, uint64_t key) {
    const KindRules &r = rules(kind);
    Population p;
    p.kind = kind;
    p.heart = heart;
    p.scale = static_cast<float>(body_scale(kind, st.gravity_g, st.air));
    p.range = hab.reach(world, kind, {heart}, r.range_km2, {});
    p.home_km2 = p.now_km2 = habitat_km2(world, hab, kind, p.range);
    const int32_t room = room_for(world, r, p.home_km2, p.scale);
    if (room < kLeastBreeders + 1 || p.range.empty()) return p;
    const int32_t count = std::max(kLeastBreeders + 1, static_cast<int32_t>(std::lround(room * (0.6 + 0.35 * unit(key ^ 0xC0ull)))));
    p.id = st.next_population++;
    for (int32_t i = 0; i < count; ++i) {
        Beast b;
        b.id = p.next_beast++;
        // Better ground is likelier; a few tries, each as likely to be kept as it is good.
        for (int tries = 0; tries < 12; ++tries) {
            const uint64_t k = key_of(key, 0xBEA5ull, static_cast<uint64_t>(i), static_cast<uint64_t>(tries));
            b.cell = p.range[static_cast<size_t>(unit(k) * static_cast<double>(p.range.size()))];
            if (unit(k ^ 0x77ull) < hab.fit(world, kind, b.cell)) break;
        }
        b.from = b.cell;
        // Most of a population is young, but few of a long-lived one are very young.
        const double u = unit(key_of(key, 0xA6Eull, static_cast<uint64_t>(i), 2));
        b.born_years = static_cast<float>(now - r.lifespan_years * 0.9 * std::pow(u, 1.25));
        p.beasts.push_back(b);
    }
    p.peak = count;
    return p;
}

// Land where the bones of a lineage could come to light: in its home, or on the coast by it.
int32_t bones_cell(SocietyWorld &world, const Habitats &hab, int kind, const Habitats::Patch &patch, uint64_t key) {
    const int32_t c = patch.cells[static_cast<size_t>(unit(key) * static_cast<double>(patch.cells.size()))];
    if (!rules(kind).sea) return world.drainage().lake[static_cast<size_t>(c)] ? -1 : c;
    for (const int32_t k : world.rings(c, static_cast<int>(std::ceil(500.0 / hab.cell_km()))))
        if (world.height_m(k) > 0.0 && !world.drainage().lake[static_cast<size_t>(k)]) return k;
    return -1;
}

}  // namespace

Habitats::Homes Habitats::homes(SocietyWorld &world) const {
    Homes out;
    for (int kind = 0; kind < kKinds; ++kind) out[static_cast<size_t>(kind)] = patches(world, kind, rules(kind).least_km2);
    return out;
}

void live_through_the_ages(State &st, SocietyWorld &world, const Habitats::Homes &homes_by_kind, const EonHistory &eon, const HexGrid &coarse,
                           double emerged_years, double gravity_g, double air, uint64_t luck) {
    st = State{};
    st.lived = true;
    st.gravity_g = gravity_g;
    st.air = air;
    if (!world.ready() || eon.arrival_myr.size() != static_cast<size_t>(coarse.cell_count())) return;
    const Habitats &hab = world.habitats();
    const double end_myr = emerged_years * 1e-6;
    // When animals of any size could first live on land and in the sea: with, and a little before, life ashore.
    double ashore_myr = eon::kNeverMyr;
    for (const Milestone &m : eon.milestones)
        if (m.kind == MilestoneKind::LifeAshore) ashore_myr = m.years * 1e-6;
    const Chapter *hard = nullptr;
    for (const Chapter &c : eon.chapters)
        if (c.kind == ChapterKind::Pressure) hard = &c;
    for (int kind = 0; kind < kKinds; ++kind) {
        const KindRules &r = rules(kind);
        if (body_scale(kind, gravity_g, air) < kMinBodyScale) continue;  // no body of this plan could be a giant here
        const std::vector<Habitats::Patch> &homes = homes_by_kind[static_cast<size_t>(kind)];
        for (size_t i = 0; i < homes.size() && i < static_cast<size_t>(kMaxPatches); ++i) {
            const Habitats::Patch &home = homes[i];
            const int k = coarse.cell_at(world.grid().center(home.heart));
            const double reached = r.sea ? ashore_myr - 120.0 : static_cast<double>(eon.arrival_myr[static_cast<size_t>(k)]);
            if (!(reached < eon::kNeverMyr * 0.5)) continue;
            const double start = std::max(reached + r.head_start_myr, end_myr - kAnimalsMyr + r.head_start_myr);
            const double size = std::min(kMaxPatchRate, home.km2 / (r.least_km2 * kPatchGrowth));
            const uint64_t key = key_of(world.seed() ^ luck, 0x1E6E4Dull, static_cast<uint64_t>(kind), i);
            double began = -1.0;
            const auto lose = [&](double at, End why) {
                Lineage l{kind, home.heart, static_cast<float>(began), static_cast<float>(at), why};
                const uint64_t bones = key_of(key, 0xB02E5ull, static_cast<uint64_t>(at / kEpochMyr), 1);
                if (unit(bones) < kFossilChance) {
                    const int32_t c = bones_cell(world, hab, kind, home, bones ^ 0x3ull);
                    if (c >= 0) st.remains.push_back({kind, c, static_cast<float>(end_myr - at), 0.0f, -1});
                }
                if (st.lineages.size() < kMaxLineages) st.lineages.push_back(l);
                began = -1.0;
            };
            // An epoch at a time, each with its own draw, so an epoch's luck does not hang on what came before it.
            for (int64_t epoch = static_cast<int64_t>(std::ceil(start / kEpochMyr)); static_cast<double>(epoch) * kEpochMyr < end_myr; ++epoch) {
                const double at = static_cast<double>(epoch) * kEpochMyr;
                const uint64_t draw = key_of(key, 0xE50Cull, static_cast<uint64_t>(epoch), 0);
                if (began < 0.0) {
                    if (unit(draw) < r.arise_per_myr * kEpochMyr * size) began = at;
                    continue;
                }
                // The planet's hard age, where there was one: what lived on failing ground went with it.
                if (hard && !eon.survival.empty() && std::fabs(hard->years * 1e-6 - at) <= 0.5 * kEpochMyr) {
                    const uint8_t s = eon.survival[static_cast<size_t>(k)];
                    const double left = r.sea ? 0.85 : (s & 128) ? 0.0 : (s & 127) / 127.0;
                    if (unit(draw ^ 0x4A6Eull) > left) {
                        lose(at, End::HardAge);
                        continue;
                    }
                }
                if (unit(draw ^ 0x71Eull) < kEpochMyr / (r.last_myr * std::min(1.0, 0.5 + 0.5 * size))) lose(at, End::Time);
            }
            if (began < 0.0) continue;
            Population p = settle(st, world, hab, kind, home.heart, 0.0, key ^ 0x90Full);
            if (p.beasts.empty()) continue;
            p.age_myr = end_myr - began;
            st.populations.push_back(std::move(p));
        }
    }
    // Ours is one of the histories in which two or three kinds were alive when the first people came. Left to
    // the draws above that is about one planet in a hundred, so what they lack is drawn again, each kind and
    // home by the odds it had: none in country it could not live in, and none before its time.
    const uint64_t dice = key_of(world.seed() ^ luck, 0xBEA57ull, 0, 0);
    const int want = unit(dice) < 0.5 ? kFewestKinds : kMostKinds;
    std::array<bool, kKinds> lives{};
    const auto kinds_alive = [&] { return static_cast<int>(std::count(lives.begin(), lives.end(), true)); };
    for (const Population &p : st.populations) lives[static_cast<size_t>(p.kind)] = true;
    while (kinds_alive() > kMostKinds) {  // (the youngest kind did not last)
        const auto last = std::min_element(st.populations.begin(), st.populations.end(), [](const Population &a, const Population &b) { return a.age_myr < b.age_myr; });
        const int32_t kind = last->kind;
        lives[static_cast<size_t>(kind)] = false;
        st.populations.erase(std::remove_if(st.populations.begin(), st.populations.end(), [&](const Population &p) { return p.kind == kind; }), st.populations.end());
    }
    for (const bool relict : {false, true}) {
        if (kinds_alive() >= want) break;
        struct Chance {
            double key;
            int kind;
            int32_t heart;
            double start;
        };
        std::vector<Chance> chances;
        for (int kind = 0; kind < kKinds; ++kind) {
            const KindRules &r = rules(kind);
            const double scale = body_scale(kind, gravity_g, air);
            if (lives[static_cast<size_t>(kind)] || scale < kMinBodyScale) continue;
            // A relict home is smaller than a lineage likes, but holds enough of them to go on breeding.
            const std::vector<Habitats::Patch> homes =
                relict ? hab.patches(world, kind, r.home_km2 * std::pow(scale, 2.25) * kRelictRoom) : homes_by_kind[static_cast<size_t>(kind)];
            for (size_t i = 0; i < homes.size() && i < static_cast<size_t>(kMaxPatches); ++i) {
                const int k = coarse.cell_at(world.grid().center(homes[i].heart));
                const double reached = r.sea ? ashore_myr - 120.0 : static_cast<double>(eon.arrival_myr[static_cast<size_t>(k)]);
                if (!(reached < eon::kNeverMyr * 0.5)) continue;
                double start = std::max(reached + r.head_start_myr, end_myr - kAnimalsMyr + r.head_start_myr);
                for (const Lineage &l : st.lineages)  // (never two lineages of a kind in one home at once)
                    if (l.kind == kind && l.cell == homes[i].heart) start = std::max(start, static_cast<double>(l.ended_myr));
                if (end_myr - start < kEpochMyr) continue;
                const double size = std::min(kMaxPatchRate, homes[i].km2 / (r.least_km2 * kPatchGrowth));
                const double odds = r.arise_per_myr * size * std::min(end_myr - start, r.last_myr);
                const double u = std::max(1e-12, unit(key_of(dice, 0xC4A2CEull, static_cast<uint64_t>(kind), i)));
                chances.push_back({-std::log(u) / odds, kind, homes[i].heart, start});
            }
        }
        std::stable_sort(chances.begin(), chances.end(), [](const Chance &a, const Chance &b) { return a.key < b.key; });
        for (const Chance &c : chances) {
            if (kinds_alive() >= want) break;
            if (lives[static_cast<size_t>(c.kind)]) continue;
            const uint64_t key = key_of(dice, 0x5E771Eull, static_cast<uint64_t>(c.kind), static_cast<uint64_t>(c.heart));
            Population p = settle(st, world, hab, c.kind, c.heart, 0.0, key);
            if (p.beasts.empty()) continue;
            // How long it has lived: as lineages of its kind last, within the time there was.
            const double last = rules(c.kind).last_myr, span = end_myr - c.start;
            p.age_myr = std::clamp(-last * std::log(1.0 - unit(key ^ 0xA6Eull) * (1.0 - std::exp(-span / last))), 0.0, span);
            lives[static_cast<size_t>(c.kind)] = true;
            st.populations.push_back(std::move(p));
        }
    }
}

bool place(Society &s, SocietyWorld &world, int kind, const Vec3 &where, double now, std::string &why) {
    why.clear();
    if (!world.ready() || kind < 0 || kind >= kKinds || !(length(where) >= 1e-9)) {
        why = "no such beast, or no such place";
        return false;
    }
    State &st = s.legends;
    const Habitats &hab = world.habitats();
    const int32_t at = world.grid().cell_at(normalize(where));
    int32_t best = -1;
    double score = 0.0;
    // Only country with room for a few of them; near enough, or failing that anywhere on the planet.
    const double room = rules(kind).home_km2 * std::pow(body_scale(kind, st.gravity_g, st.air), 2.25) * (kLeastBreeders + 2.0);
    for (const Habitats::Patch &p : hab.patches(world, kind, room))
        for (const int32_t c : p.cells) {
            const double v = hab.fit(world, kind, c) / (1.0 + world.distance_km(at, c) / 300.0);
            if (v > score) {
                score = v;
                best = c;
            }
        }
    if (best < 0) {
        why = std::string("no home for a ") + rules(kind).id + " on this planet";
        return false;
    }
    Population p = settle(st, world, hab, kind, best, now, key_of(world.seed(), 0xDE7ull, static_cast<uint64_t>(kind), static_cast<uint64_t>(st.next_population)));
    if (p.beasts.empty()) {
        why = std::string("too little ground there for a ") + rules(kind).id;
        return false;
    }
    p.placed = true;
    // A developer asked to see it here: one of them stands on the ground asked for.
    p.beasts.front().cell = p.beasts.front().from = best;
    st.populations.push_back(std::move(p));
    return true;
}

void sync(Society &s, SocietyWorld &world) { world.set_shunned(s.legends.shunned); }

// --- Saves -------------------------------------------------------------------------------------------

const Population *State::population(int32_t id) const {
    for (const Population &p : populations)
        if (p.id == id) return &p;
    return nullptr;
}

void State::save(ByteWriter &w) const {
    w.put<uint8_t>(lived ? 1 : 0);
    w.put(gravity_g);
    w.put(air);
    w.put(next_population);
    w.put<uint32_t>(static_cast<uint32_t>(populations.size()));
    for (const Population &p : populations) {
        w.put(p.id);
        w.put(p.kind);
        w.put(p.age_myr);
        w.put(p.ended_years);
        w.put(static_cast<int32_t>(p.end));
        w.put(p.heart);
        w.put(p.home_km2);
        w.put(p.now_km2);
        w.put(p.scale);
        w.put(p.strain);
        for (const int32_t v : {p.next_beast, p.peak, p.born, p.died, p.hunted, p.lost}) w.put(v);
        w.put<uint8_t>(p.placed ? 1 : 0);
        w.put<uint32_t>(static_cast<uint32_t>(p.beasts.size()));
        for (const Beast &b : p.beasts) {
            w.put(b.id);
            w.put(b.cell);
            w.put(b.from);
            w.put(b.born_years);
            w.put(b.prey);
            w.put(b.wounds);
            for (const int32_t v : {b.nights, b.taken, b.lost}) w.put(v);
        }
        w.put_array(p.range);
    }
    w.put<uint32_t>(static_cast<uint32_t>(lineages.size()));
    for (const Lineage &l : lineages) {
        w.put(l.kind);
        w.put(l.cell);
        w.put(l.began_myr);
        w.put(l.ended_myr);
        w.put(static_cast<int32_t>(l.end));
    }
    w.put<uint32_t>(static_cast<uint32_t>(remains.size()));
    for (const Remains &m : remains) {
        w.put(m.kind);
        w.put(m.cell);
        w.put(m.ago_myr);
        w.put(m.years);
        w.put(m.found_by);
    }
    w.put<uint32_t>(static_cast<uint32_t>(lore.size()));
    for (const Lore &l : lore) {
        w.put(l.people);
        w.put(l.population);
        w.put(l.kind);
        w.put(static_cast<int32_t>(l.stage));
        w.put(l.first_years);
        w.put(l.last_years);
        w.put(l.harm_years);
        for (const int32_t v : {l.signs, l.sightings, l.harms, l.cell, l.harm_cell, l.heard_from, l.record, l.myth}) w.put(v);
        w.put(l.dead);
        w.put<uint8_t>(l.careful ? 1 : 0);
        w.put_string(l.name);
    }
    w.put<uint32_t>(static_cast<uint32_t>(sightings.size()));
    for (const Sighting &m : sightings) {
        w.put(m.years);
        w.put(static_cast<int32_t>(m.what));
        for (const int32_t v : {m.kind, m.population, m.beast, m.people, m.group, m.cell}) w.put(v);
    }
    w.put<uint32_t>(static_cast<uint32_t>(shunned.size()));
    for (const auto &[cell, days] : shunned) {
        w.put(cell);
        w.put(days);
    }
}

bool State::load(ByteReader &r, int cells, bool hunts) {
    *this = State{};
    const auto cell_ok = [cells](int32_t c, bool none = false) { return (none && c == -1) || (c >= 0 && c < cells); };
    const auto finite = [&r](float &v) { return r.get(v) && std::isfinite(v); };
    const auto finite_d = [&r](double &v) { return r.get(v) && std::isfinite(v); };
    // A count the bytes left can't hold is corrupt, found before anything is allocated for it.
    const auto count = [&r](uint32_t &n, size_t least_bytes, uint32_t most) { return r.get(n) && n <= most && n <= r.remaining() / least_bytes; };
    const auto kind_ok = [](int32_t k) { return k >= 0 && k < kKinds; };
    uint8_t flag = 0;
    if (!r.get(flag) || flag > 1 || !finite_d(gravity_g) || gravity_g <= 0.0 || !finite_d(air) || air < 0.0 || !r.get(next_population) || next_population < 0)
        return false;
    lived = flag != 0;
    uint32_t n = 0;
    if (!count(n, 80, 4096)) return false;
    populations.resize(n);
    for (Population &p : populations) {
        int32_t end = 0;
        uint32_t beasts = 0;
        if (!r.get(p.id) || p.id < 0 || p.id >= next_population || !r.get(p.kind) || !kind_ok(p.kind) || !finite_d(p.age_myr) ||
            !finite_d(p.ended_years) || !r.get(end) || end < 0 || end > static_cast<int32_t>(End::Time) || !r.get(p.heart) || !cell_ok(p.heart) ||
            !finite_d(p.home_km2) || !finite_d(p.now_km2) || !finite(p.scale) || p.scale <= 0.0f || !finite(p.strain))
            return false;
        p.end = static_cast<End>(end);
        for (int32_t *v : {&p.next_beast, &p.peak, &p.born, &p.died, &p.hunted, &p.lost})
            if (!r.get(*v) || *v < 0) return false;
        if (!r.get(flag) || flag > 1 || !count(beasts, 16, 4096)) return false;
        p.placed = flag != 0;
        p.beasts.resize(beasts);
        for (Beast &b : p.beasts) {
            if (!r.get(b.id) || b.id < 0 || b.id >= p.next_beast || !r.get(b.cell) || !cell_ok(b.cell) || !r.get(b.from) || !cell_ok(b.from) ||
                !finite(b.born_years))
                return false;
            if (!hunts) continue;
            if (!r.get(b.prey) || b.prey < -1 || !finite(b.wounds) || b.wounds < 0.0f || b.wounds > 1.0f) return false;
            for (int32_t *v : {&b.nights, &b.taken, &b.lost})
                if (!r.get(*v) || *v < 0) return false;
        }
        if (!r.get_array(p.range, static_cast<size_t>(cells)) || !std::is_sorted(p.range.begin(), p.range.end()) ||
            !std::all_of(p.range.begin(), p.range.end(), [&](int32_t c) { return cell_ok(c); }) || (p.living() && p.beasts.empty()))
            return false;
    }
    if (!count(n, 20, 4096)) return false;
    lineages.resize(n);
    for (Lineage &l : lineages) {
        int32_t end = 0;
        if (!r.get(l.kind) || !kind_ok(l.kind) || !r.get(l.cell) || !cell_ok(l.cell) || !finite(l.began_myr) || !finite(l.ended_myr) || !r.get(end) ||
            end < 0 || end > static_cast<int32_t>(End::Time))
            return false;
        l.end = static_cast<End>(end);
    }
    if (!count(n, 20, 65536)) return false;
    remains.resize(n);
    for (Remains &m : remains)
        if (!r.get(m.kind) || !kind_ok(m.kind) || !r.get(m.cell) || !cell_ok(m.cell) || !finite(m.ago_myr) || !finite(m.years) || !r.get(m.found_by))
            return false;
    if (!count(n, 60, 1u << 20)) return false;
    lore.resize(n);
    for (Lore &l : lore) {
        int32_t stage = 0;
        if (!r.get(l.people) || !r.get(l.population) || l.population < -1 || l.population >= next_population || !r.get(l.kind) || !kind_ok(l.kind) ||
            !r.get(stage) || stage < 0 || stage > static_cast<int32_t>(Knowing::Known) || !finite(l.first_years) || !finite(l.last_years) || !finite(l.harm_years))
            return false;
        l.stage = static_cast<Knowing>(stage);
        for (int32_t *v : {&l.signs, &l.sightings, &l.harms, &l.cell, &l.harm_cell, &l.heard_from, &l.record, &l.myth})
            if (!r.get(*v)) return false;
        if (!cell_ok(l.cell, true) || !cell_ok(l.harm_cell, true) || !finite(l.dead) || !r.get(flag) || flag > 1 || !r.get_string(l.name, 256)) return false;
        l.careful = flag != 0;
    }
    if (!count(n, 36, 65536)) return false;
    sightings.resize(n);
    for (Sighting &m : sightings) {
        int32_t what = 0;
        if (!finite_d(m.years) || !r.get(what) || what < 0 || what > static_cast<int32_t>(Happening::Night)) return false;
        m.what = static_cast<Happening>(what);
        for (int32_t *v : {&m.kind, &m.population, &m.beast, &m.people, &m.group, &m.cell})
            if (!r.get(*v)) return false;
        if (!kind_ok(m.kind) || !cell_ok(m.cell)) return false;
    }
    if (!count(n, 8, static_cast<uint32_t>(cells))) return false;
    shunned.resize(n);
    int32_t last = -1;
    for (auto &[cell, days] : shunned) {
        if (!r.get(cell) || !cell_ok(cell) || cell <= last || !finite(days) || days < 1.0f || days > 10.0f) return false;
        last = cell;
    }
    return true;
}

}  // namespace legends

}  // namespace societas
