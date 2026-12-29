// Legendary biomes: the nine kinds, the country each needs, which of them a planet's history made, and how
// they gain and lose ground afterwards. See sim/wonders.h.
#include "societas/sim/wonders.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <queue>

#include "society_internal.h"
#include "societas/climate/climate.h"
#include "societas/sim/eon.h"
#include "societas/sim/upheaval.h"
#include "societas/util/noise.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"

namespace societas {

using detail::key_of;
using detail::unit;

namespace wonders {

namespace {

double ramp(double a, double b, double x) {
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
// 0 outside lo0..hi0, 1 within lo1..hi1.
double band(double lo0, double lo1, double hi1, double hi0, double x) { return ramp(lo0, lo1, x) * (1.0 - ramp(hi1, hi0, x)); }

constexpr KindRules kRules[kKinds] = {
    // id, name, sea, built, least, most, weight, grow, wither
    {"glasswood", "Glasswood", false, true, 2.0e4, 1.4e5, 1.0, 180.0, 60.0},
    {"lantern_marsh", "Lantern Marsh", false, false, 1.5e4, 9.0e4, 1.0, 40.0, 25.0},
    {"crimson_expanse", "Crimson Expanse", false, false, 6.0e4, 3.5e5, 1.0, 400.0, 250.0},
    {"prism_reefs", "Prism Reefs", true, false, 1.5e4, 1.2e5, 1.0, 120.0, 30.0},
    {"skyroot_forest", "Skyroot Forest", false, false, 2.5e4, 1.6e5, 1.0, 350.0, 80.0},
    {"singing_hollows", "Singing Hollows", false, false, 1.5e4, 1.0e5, 1.0, 900.0, 600.0},
    {"frozen_bloom", "Frozen Bloom", false, false, 4.0e4, 2.5e5, 1.0, 30.0, 15.0},
    {"emerald_caldera", "Emerald Caldera", false, false, 7.0e2, 6.0e3, 1.0, 120.0, 60.0},
    {"mirror_basin", "Mirror Basin", false, true, 6.0e3, 7.0e4, 1.0, 40.0, 30.0},
};

// Rings of cells out from `from`, with how far each is (km), as far as `most`.
std::vector<float> far_from(const HexGrid &grid, const std::vector<int32_t> &from, double cell_km, double most) {
    std::vector<float> km(static_cast<size_t>(grid.cell_count()), static_cast<float>(most));
    std::vector<int32_t> ring = from;
    for (const int32_t c : ring) km[static_cast<size_t>(c)] = 0.0f;
    for (double d = cell_km; d < most && !ring.empty(); d += cell_km) {
        std::vector<int32_t> next;
        for (const int32_t c : ring)
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                const int32_t k = grid.neighbor(e);
                if (km[static_cast<size_t>(k)] < most) continue;
                km[static_cast<size_t>(k)] = static_cast<float>(d);
                next.push_back(k);
            }
        ring = std::move(next);
    }
    return km;
}

// No two states that differ share a number, so a world can tell whose ground it was last told of.
uint64_t next_serial() {
    static std::atomic<uint64_t> last{0};
    return ++last;
}

// How far each land cell is from the first people's home on foot (km), as far as `most`; `most` where no walk leads.
std::vector<float> on_foot(const SocietyWorld &world, double most) {
    const HexGrid &grid = world.grid();
    const double cell_km = 1.0746 * std::sqrt(4.0 * 3.14159265358979 / grid.cell_count()) * world.radius_km();
    std::vector<float> km(static_cast<size_t>(grid.cell_count()), static_cast<float>(most));
    std::vector<int32_t> ring{grid.cell_at(world.home())}, next;
    km[static_cast<size_t>(ring[0])] = 0.0f;
    for (double d = cell_km; d < most && !ring.empty(); d += cell_km, ring.swap(next)) {
        next.clear();
        for (const int32_t c : ring)
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                const int32_t k = grid.neighbor(e);
                if (km[static_cast<size_t>(k)] < most || world.height_m(k) <= 0.0) continue;
                km[static_cast<size_t>(k)] = static_cast<float>(d);
                next.push_back(k);
            }
    }
    return km;
}

double cell_km2(const SocietyWorld &world, int cell) { return world.grid().area(cell) * world.radius_km() * world.radius_km(); }

}  // namespace

const KindRules &rules(int kind) { return kRules[std::clamp(kind, 0, kKinds - 1)]; }

int kind_of(const std::string &id) {
    for (int k = 0; k < kKinds; ++k)
        if (id == kRules[k].id) return k;
    return -1;
}

double Region::at(int32_t cell) const {
    const auto i = std::lower_bound(cells.begin(), cells.end(), cell);
    return i == cells.end() || *i != cell ? 0.0 : hold[static_cast<size_t>(i - cells.begin())] / 255.0;
}

const Region *State::region_at(int32_t cell) const {
    const Region *best = nullptr;
    double most = kEdge;
    for (const Region &r : regions)
        if (r.living())
            if (const double v = r.at(cell); v > most) {
                most = v;
                best = &r;
            }
    return best;
}

// --- Habitat ------------------------------------------------------------------------------------------

Lands::Lands(SocietyWorld &world) : generation_(world.generation()) {
    const HexGrid &grid = world.grid();
    const int n = grid.cell_count();
    const double cell_km = 1.0746 * std::sqrt(4.0 * 3.14159265358979 / n) * world.radius_km();
    iron_.assign(static_cast<size_t>(n), 0.0f);
    sand_.assign(static_cast<size_t>(n), 0.0f);
    basin_.assign(static_cast<size_t>(n), 0);
    // What the old seas and rivers left in the rock lies in belts some hundreds of kilometres wide. The
    // simulation has no beds of rock of its own, so the seed lays them, as it lays the caves' limestone.
    const GradientNoise iron(hash64(world.seed() ^ 0x1207BEDull)), sand(hash64(world.seed() ^ 0x5A2D570ull));
    parallel_for(n, 16, [&](int begin, int end) {
        for (int c = begin; c < end; ++c) {
            if (world.height_m(c) <= 0.0) continue;
            iron_[static_cast<size_t>(c)] = static_cast<float>(ramp(-0.02, 0.18, iron.fbm(grid.center(c) * 6.0, 3)));
            sand_[static_cast<size_t>(c)] = static_cast<float>(ramp(-0.02, 0.18, sand.fbm(grid.center(c) * 7.0, 3)));
        }
    });
    std::vector<int32_t> shore, vents;
    for (int c = 0; c < n; ++c) {
        if (world.height_m(c) > 0.0) continue;
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e)
            if (world.height_m(grid.neighbor(e)) > 0.0) {
                shore.push_back(c);
                break;
            }
    }
    inland_km_ = far_from(grid, shore, cell_km, 1200.0);
    if (const GroundMap *g = world.ground())
        for (const Volcano &v : g->volcanoes)
            if (v.cell >= 0 && v.cell < n) vents.push_back(v.cell);
    vent_km_ = far_from(grid, vents, cell_km, 400.0);
    const Drainage &d = world.drainage();
    for (const WaterBody &b : d.water_bodies) {
        if (!b.closed || b.large()) continue;  // (an inland sea is deep, and has a sea's shores)
        for (const int32_t c : b.cells) {
            basin_[static_cast<size_t>(c)] = 1;
            for (const int32_t k : world.rings(c, 2)) basin_[static_cast<size_t>(k)] = 1;
        }
    }
}

double Lands::fit(SocietyWorld &world, int kind, int cell) const {
    const size_t c = static_cast<size_t>(cell);
    const double h = world.height_m(cell), t = world.normal_temp(cell), rain = world.normal_rain(cell);
    if (kind == kPrismReefs) {  // clear, sunlit, warm shallows by a coast
        if (h > 0.0 || h < -200.0) return 0.0;
        return band(22.0, 24.5, 29.5, 31.5, t) * band(4.0, 12.0, 80.0, 180.0, -h) * (1.0 - ramp(120.0, 300.0, inland_km_[c]));
    }
    if (h <= 0.0) return 0.0;
    const Drainage &d = world.drainage();
    const bool lake = d.lake[c] != 0;
    const GroundMap *ground = world.ground();
    const double volcanic = ground ? ground->volcanic[c] : 0.0, quake = ground ? ground->quake[c] : 0.0;
    const double slope = world.slope_m_per_km(cell);
    if (lake && kind != kLanternMarsh && kind != kMirrorBasin) return 0.0;
    switch (kind) {
        case kGlasswood:  // silica from ash that weathers fast, and rain the year round to carry it to the roots
            return ramp(0.03, 0.16, volcanic) * ramp(18.0, 45.0, vent_km_[c]) * band(900.0, 1250.0, 3200.0, 4600.0, rain) *
                   band(6.0, 9.0, 24.0, 28.0, t) * ramp(0.25, 0.5, world.land(cell).forest) * (1.0 - ramp(22.0, 48.0, slope)) *
                   (1.0 - ramp(1700.0, 2600.0, h));
        case kLanternMarsh: {  // warm, still, fresh water that stays, over flat ground
            if (lake && (d.salt_lake(cell) || d.large_lake(cell))) return 0.0;
            const double wet = lake ? 1.0 : ramp(0.5, 5.0, d.flow_km3[c] * 780.0 / cell_km2(world, cell));
            return wet * ramp(1100.0, 1600.0, rain) * band(17.0, 20.0, 29.0, 33.0, t) * (1.0 - ramp(1.0, 3.2, slope)) * (1.0 - ramp(250.0, 550.0, h));
        }
        case kCrimsonExpanse:  // iron-rich beds, weathered red by an age without rain or upheaval
            return iron_[c] * (1.0 - ramp(120.0, 260.0, rain)) * ramp(10.0, 16.0, t) * (1.0 - ramp(7.0, 16.0, slope)) * (1.0 - ramp(0.25, 0.6, quake)) *
                   ramp(120.0, 350.0, inland_km_[c]);
        case kSkyrootForest:  // the wettest rain forest, old, on broken ground that streams have cut
            return world.land(cell).biome == kBiomeTropicalRainforest
                       ? ramp(2100.0, 2900.0, rain) * ramp(21.0, 23.5, t) * band(2.0, 5.0, 30.0, 55.0, slope) * (1.0 - ramp(0.35, 0.7, quake)) * (1.0 - ramp(900.0, 1700.0, h))
                       : 0.0;
        case kSingingHollows:  // soft, well-cemented sandstone standing up in a dry wind
            return sand_[c] * (1.0 - ramp(260.0, 460.0, rain)) * ramp(2.0, 8.0, t) * band(8.0, 14.0, 50.0, 85.0, slope) * (1.0 - ramp(0.3, 0.65, quake)) *
                   (1.0 - ramp(2200.0, 3200.0, h));
        case kFrozenBloom: {  // ice that lasts, melting at its face under a summer sun that hardly sets
            const double lat = std::fabs(std::asin(std::clamp(world.grid().center(cell).z, -1.0, 1.0))) * 180.0 / 3.14159265358979;
            return band(-19.0, -15.0, -8.0, -4.5, t) * ramp(90.0, 220.0, rain) * ramp(48.0, 60.0, lat) * (1.0 - ramp(14.0, 34.0, slope)) * (1.0 - ramp(400.0, 800.0, inland_km_[c]));
        }
        case kEmeraldCaldera:  // inside a volcano's own walls, where rain falls
            return (1.0 - ramp(20.0, 46.0, vent_km_[c])) * ramp(700.0, 1100.0, rain) * band(7.0, 11.0, 26.0, 30.0, t) * (1.0 - ramp(2400.0, 3400.0, h));
        case kMirrorBasin:  // a level floor that water runs into and only the air takes away
            return (lake ? (d.salt_lake(cell) && !d.large_lake(cell) ? 1.0 : 0.0) : basin_[c] ? 1.0 : 0.0) * (1.0 - ramp(330.0, 520.0, rain)) *
                   ramp(1.0, 6.0, t) * (1.0 - ramp(2.5, 7.0, slope)) * ramp(25.0, 90.0, inland_km_[c]);
        default: return 0.0;
    }
}

std::vector<Lands::Patch> Lands::patches(SocietyWorld &world, int kind, double least_km2) const {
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
        double best = -1.0;
        for (size_t i = 0; i < p.cells.size(); ++i) {
            const int c = p.cells[i];
            p.km2 += good[static_cast<size_t>(c)] * cell_km2(world, c);
            // The heart is good ground with good ground round it, not one lucky cell on the rim.
            double v = 2.0 * good[static_cast<size_t>(c)];
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                const int k = grid.neighbor(e);
                v += good[static_cast<size_t>(k)];
                if (seen[static_cast<size_t>(k)] || good[static_cast<size_t>(k)] < kFit) continue;
                seen[static_cast<size_t>(k)] = 1;
                p.cells.push_back(k);
            }
            if (v > best) {
                best = v;
                p.heart = c;
            }
        }
        if (p.km2 >= least_km2) out.push_back(std::move(p));
    }
    std::stable_sort(out.begin(), out.end(), [](const Patch &a, const Patch &b) { return a.km2 > b.km2; });
    return out;
}

// --- Emergence ------------------------------------------------------------------------------------------

namespace {

// The ground a region took, out from its heart: nearer and better ground first, with an uneven front.
void settle(Region &r, SocietyWorld &world, const Lands &lands, double want_km2, uint64_t key) {
    const HexGrid &grid = world.grid();
    const GradientNoise front(key);
    using Next = std::pair<double, int32_t>;
    std::priority_queue<Next, std::vector<Next>, std::greater<Next>> todo;
    std::vector<uint8_t> seen(static_cast<size_t>(grid.cell_count()), 0);
    todo.push({0.0, r.heart});
    seen[static_cast<size_t>(r.heart)] = 1;
    std::vector<std::pair<int32_t, uint8_t>> held;
    double km2 = 0.0;
    while (!todo.empty() && km2 < want_km2) {
        const auto [cost, c] = todo.top();
        todo.pop();
        const double f = lands.fit(world, r.kind, c);
        const double full = ramp(0.10, 0.55, f);
        held.push_back({c, static_cast<uint8_t>(std::lround(255.0 * full))});
        km2 += full * cell_km2(world, c);
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int32_t k = grid.neighbor(e);
            if (seen[static_cast<size_t>(k)]) continue;
            seen[static_cast<size_t>(k)] = 1;
            const double g = lands.fit(world, r.kind, k);
            if (g < kFit) continue;
            todo.push({cost + (1.4 - g) * std::clamp(1.0 + 2.2 * front.fbm(grid.center(k) * 40.0, 2), 0.35, 1.9), k});
        }
    }
    std::sort(held.begin(), held.end());
    for (const auto &[c, v] : held) {
        r.cells.push_back(c);
        r.hold.push_back(v);
    }
}

double ground_km2(const Region &r, const SocietyWorld &world) {
    double km2 = 0.0;
    for (size_t i = 0; i < r.cells.size(); ++i) km2 += r.hold[i] / 255.0 * cell_km2(world, r.cells[i]);
    return km2;
}

}  // namespace

void arise(State &st, SocietyWorld &world, const EonHistory &eon, double emerged_years, const Draw &draw) {
    st = State{};
    st.arose = true;
    if (!world.ready()) return;
    // All but the salt and the bare rock are made by living things, and need an age of life ashore.
    double ashore_myr = eon::kNeverMyr;
    for (const Milestone &m : eon.milestones)
        if (m.kind == MilestoneKind::LifeAshore) ashore_myr = m.years * 1e-6;
    const double now_myr = emerged_years * 1e-6;
    const Lands &lands = world.wonder_lands();
    struct Home {
        int kind;
        Lands::Patch patch;
        double key;   // smaller: drawn sooner
        bool relict;
        int reach;  // 0 within kNearKm on foot of the first home, 1 within kReachKm, 2 beyond (or on the doorstep)
    };
    const std::vector<float> walk = on_foot(world, kReachKm);
    std::vector<Home> homes;
    for (int kind = 0; kind < kKinds; ++kind) {
        const KindRules &r = rules(kind);
        if (!r.built && !draw.all_kinds) continue;
        const bool lifeless = kind == kCrimsonExpanse || kind == kSingingHollows || kind == kMirrorBasin;
        if (!lifeless && !(ashore_myr < now_myr)) continue;
        std::vector<Lands::Patch> all = lands.patches(world, kind, r.least_km2 * kRelict);
        for (size_t i = 0; i < all.size(); ++i) {
            const double km = walk[static_cast<size_t>(all[i].heart)];
            const bool relict = all[i].km2 < r.least_km2;
            const int reach = km < kDoorstepKm ? 2 : km < kNearKm ? 0 : km < kReachKm ? 1 : 2;
            if (i >= 8 && (relict || reach > 0)) continue;  // (the largest, and any full one near)
            // Efraimidis and Spirakis's weighted draw without replacement: each home's key is its luck
            // against its weight, and the smallest are taken.
            const double size = std::min(1.0, all[i].km2 / (3.0 * r.least_km2));
            const double u = std::max(1e-12, unit(key_of(world.seed() ^ draw.luck, 0x3037DE2ull, static_cast<uint64_t>(kind), i)));
            homes.push_back({kind, std::move(all[i]), -std::log(u) / (r.weight * std::max(0.05, size)), relict, reach});
        }
    }
    // Among all the histories this planet could have had, ours is one in which two or three of them came
    // about. Full homes are drawn first; a planet short of them makes do with small, relict ones; and one
    // without even those has fewer, or none.
    std::stable_sort(homes.begin(), homes.end(), [](const Home &a, const Home &b) { return a.relict != b.relict ? !a.relict : a.key < b.key; });
    // One of them lies in country the first people's descendants can walk to, if any there suits: a wonder that
    // stands only where no one will ever come is as good as none. Which kind, and where, is still luck's.
    for (const int reach : {0, 1})
        if (const auto near = std::find_if(homes.begin(), homes.end(), [&](const Home &h) { return h.reach == reach && !h.relict; }); near != homes.end()) {
            std::rotate(homes.begin(), near, near + 1);
            break;
        }
    const uint64_t dice = key_of(world.seed() ^ draw.luck, 0x2023ull, 0, 0);
    const size_t want = static_cast<size_t>(unit(dice) < 0.5 ? kFewest : kMost);
    std::array<bool, kKinds> had{};
    for (const Home &home : homes) {
        if (st.regions.size() >= want) break;
        if (had[static_cast<size_t>(home.kind)]) continue;
        if (std::any_of(st.regions.begin(), st.regions.end(), [&](const Region &r) { return world.distance_km(r.heart, home.patch.heart) < kApartKm; })) continue;
        const KindRules &k = rules(home.kind);
        const uint64_t key = key_of(world.seed() ^ draw.luck, 0x9E0ull, static_cast<uint64_t>(home.kind), static_cast<uint64_t>(home.patch.heart));
        Region r;
        r.id = st.next_region++;
        r.kind = home.kind;
        r.heart = home.patch.heart;
        r.relict = home.relict;
        r.age_myr = static_cast<float>(0.4 + 24.0 * unit(key ^ 0xA9Eull) * unit(key ^ 0xA9Full));
        settle(r, world, lands, std::min(k.most_km2 * (0.55 + 0.45 * unit(key ^ 0x51ull)), home.patch.km2), key);
        r.first_km2 = r.now_km2 = ground_km2(r, world);
        for (size_t i = 0; r.kind == kMirrorBasin && i < r.cells.size(); ++i)
            if (r.hold[i] >= 48) r.floor.push_back(r.cells[i]);
        had[static_cast<size_t>(home.kind)] = true;
        st.regions.push_back(std::move(r));
    }
    st.serial = next_serial();
}

// --- Persistence ------------------------------------------------------------------------------------------

void step(State &st, SocietyWorld &world, int32_t year_index, double now_years, const std::vector<std::pair<int32_t, float>> &taken) {
    if (year_index <= st.year || year_index % kStepYears != 0) return;
    st.year = year_index;
    if (std::none_of(st.regions.begin(), st.regions.end(), [](const Region &r) { return r.living(); })) return;
    const Lands &lands = world.wonder_lands();
    const HexGrid &grid = world.grid();
    const auto cleared = [&](int32_t c) {
        const auto i = std::lower_bound(taken.begin(), taken.end(), c, [](const auto &a, int32_t b) { return a.first < b; });
        return i == taken.end() || i->first != c ? 0.0 : static_cast<double>(i->second);
    };
    for (Region &r : st.regions) {
        if (!r.living()) continue;
        const KindRules &k = rules(r.kind);
        const int up = std::max(1, static_cast<int>(std::lround(255.0 * kStepYears / k.grow_years)));
        const int down = std::max(1, static_cast<int>(std::lround(255.0 * kStepYears / k.wither_years)));
        bool changed = false;
        double by_people = 0.0, by_nature = 0.0;
        std::vector<int32_t> edge;
        for (size_t i = 0; i < r.cells.size(); ++i) {
            const int32_t c = r.cells[i];
            const double f = lands.fit(world, r.kind, c), used = cleared(c);
            int target = static_cast<int>(std::lround(255.0 * ramp(0.10, 0.55, f) * std::max(0.0, 1.0 - used)));
            if (target < 13) target = 0;  // (a few trees standing in the fields are not a forest)
            const int had = r.hold[i], now = had < target ? std::min(target, had + up) : std::max(target, had - down);
            if (now < had) (f >= kFit ? by_people : by_nature) += had - now;
            changed = changed || now != had;
            r.hold[i] = static_cast<uint8_t>(now);
            if (now < 150) continue;
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e)
                if (const int32_t o = grid.neighbor(e); !std::binary_search(r.cells.begin(), r.cells.end(), o)) edge.push_back(o);
        }
        r.now_km2 = ground_km2(r, world);
        // It takes the good ground beside it, a cell here and there, up to its kind's reach.
        std::sort(edge.begin(), edge.end());
        edge.erase(std::unique(edge.begin(), edge.end()), edge.end());
        for (const int32_t c : edge) {
            if (r.now_km2 >= k.most_km2) break;
            if (unit(key_of(world.seed() ^ 0x5B2EADull, static_cast<uint64_t>(r.id), static_cast<uint64_t>(c), static_cast<uint64_t>(static_cast<uint32_t>(year_index)))) >= 1.2 * kStepYears / k.grow_years) continue;
            if (lands.fit(world, r.kind, c) * (1.0 - cleared(c)) < kFit) continue;
            if (const Region *other = st.region_at(c); other && other != &r) continue;
            const auto at = std::lower_bound(r.cells.begin(), r.cells.end(), c);
            r.hold.insert(r.hold.begin() + (at - r.cells.begin()), static_cast<uint8_t>(up));
            r.cells.insert(at, c);
            changed = true;
        }
        size_t kept = 0;
        for (size_t i = 0; i < r.cells.size(); ++i)
            if (r.hold[i] > 0) {
                r.cells[kept] = r.cells[i];
                r.hold[kept++] = r.hold[i];
            }
        r.cells.resize(kept);
        r.hold.resize(kept);
        if (changed) {
            r.now_km2 = ground_km2(r, world);
            st.serial = next_serial();
        }
        if (r.cells.empty()) {
            r.ended_years = now_years;
            r.now_km2 = 0.0;
            r.end = by_people > by_nature ? End::People : End::Climate;
        }
    }
}

// --- What the rest of the world reads ----------------------------------------------------------------------

double flood(const SocietyWorld &world, int32_t cell, double year_fraction) { return flood(world.grid().center(cell), world.home(), year_fraction); }

double flood(const Vec3 &at, const Vec3 &home, double year_fraction) {
    const double z = at.z;
    const bool other_side = z * home.z < 0.0;
    const double peak = std::fabs(z) < 0.53 ? 0.50 : 0.02;  // the end of the rains
    const double away = std::cos(2.0 * 3.14159265358979 * (year_fraction - peak - (other_side ? 0.5 : 0.0)));
    return ramp(-0.3, 0.7, away);
}

const Region *State::region(int32_t id) const {
    for (const Region &r : regions)
        if (r.id == id) return &r;
    return nullptr;
}

const Tie *State::tie(int32_t people, int32_t region) const {
    const auto i = std::lower_bound(ties.begin(), ties.end(), std::pair(people, region), [](const Tie &a, const auto &b) { return std::pair(a.people, a.region) < b; });
    return i == ties.end() || i->people != people || i->region != region ? nullptr : &*i;
}

double State::harvests(int32_t people, int32_t cell, const SocietyWorld &world) const {
    if (ties.empty()) return 0.0;
    const HexGrid &grid = world.grid();
    const Region *r = region_at(cell);
    for (int e = grid.neighbor_begin(cell); !r && e < grid.neighbor_end(cell); ++e) r = region_at(grid.neighbor(e));
    const Tie *t = r ? tie(people, r->id) : nullptr;
    return t && t->stance == Stance::Worked ? 1.0 : 0.0;
}

// --- Saves -------------------------------------------------------------------------------------------------

void State::save(ByteWriter &w) const {
    w.put<uint8_t>(arose ? 1 : 0);
    w.put(next_region);
    w.put(year);
    w.put<uint32_t>(static_cast<uint32_t>(regions.size()));
    for (const Region &r : regions) {
        w.put(r.id);
        w.put(r.kind);
        w.put(r.heart);
        w.put(r.age_myr);
        w.put<uint8_t>(r.relict ? 1 : 0);
        w.put(r.ended_years);
        w.put(static_cast<int32_t>(r.end));
        w.put(r.first_km2);
        w.put(r.now_km2);
        w.put_array(r.cells);
        w.put_array(r.hold);
        w.put_array(r.floor);
    }
    w.put<uint32_t>(static_cast<uint32_t>(ties.size()));
    for (const Tie &t : ties) {
        w.put(t.people);
        w.put(t.region);
        w.put(static_cast<uint8_t>(t.stance));
        w.put(t.met);
        w.put(t.since);
        w.put(t.record);
        w.put_string(t.name);
        w.put<uint8_t>(t.over ? 1 : 0);
    }
}

bool State::load(ByteReader &r, int cells, int32_t next_people) {
    *this = State{};
    uint8_t flag = 0;
    uint32_t n = 0;
    if (!r.get(flag) || flag > 1 || !r.get(next_region) || next_region < 0 || !r.get(year) || !r.get(n) || n > 64) return false;
    arose = flag != 0;
    regions.resize(n);
    for (Region &g : regions) {
        int32_t end = 0;
        if (!r.get(g.id) || g.id < 0 || g.id >= next_region || !r.get(g.kind) || g.kind < 0 || g.kind >= kKinds || !r.get(g.heart) || g.heart < 0 ||
            g.heart >= cells || !r.get(g.age_myr) || !std::isfinite(g.age_myr) || !r.get(flag) || flag > 1 || !r.get(g.ended_years) ||
            !std::isfinite(g.ended_years) || !r.get(end) || end < 0 || end > static_cast<int32_t>(End::People) || !r.get(g.first_km2) ||
            !std::isfinite(g.first_km2) || !r.get(g.now_km2) || !std::isfinite(g.now_km2) || !r.get_array(g.cells, static_cast<size_t>(cells)) ||
            !r.get_array(g.hold, static_cast<size_t>(cells)) || !r.get_array(g.floor, static_cast<size_t>(cells)) || g.cells.size() != g.hold.size() || (g.living() && g.cells.empty()))
            return false;
        g.relict = flag != 0;
        g.end = static_cast<End>(end);
        for (size_t i = 0; i < g.cells.size(); ++i)
            if (g.cells[i] < 0 || g.cells[i] >= cells || (i > 0 && g.cells[i] <= g.cells[i - 1])) return false;
        for (size_t i = 0; i < g.floor.size(); ++i)
            if (g.floor[i] < 0 || g.floor[i] >= cells || (i > 0 && g.floor[i] <= g.floor[i - 1])) return false;
    }
    if (!r.get(n) || n > 200000) return false;
    ties.resize(n);
    for (size_t i = 0; i < ties.size(); ++i) {
        Tie &t = ties[i];
        uint8_t stance = 0;
        if (!r.get(t.people) || t.people < 0 || t.people >= next_people || !r.get(t.region) || t.region < 0 || t.region >= next_region || !r.get(stance) ||
            stance > static_cast<uint8_t>(Stance::Shunned) || !r.get(t.met) || !std::isfinite(t.met) || !r.get(t.since) || !std::isfinite(t.since) ||
            !r.get(t.record) || !r.get_string(t.name, 128) || !r.get(flag) || flag > 1)
            return false;
        t.stance = static_cast<Stance>(stance);
        t.over = flag != 0;
        if (i > 0 && std::pair(ties[i - 1].people, ties[i - 1].region) >= std::pair(t.people, t.region)) return false;
    }
    serial = next_serial();
    return true;
}

}  // namespace wonders

void SocietyWorld::set_wonders(const wonders::State &st) {
    if (st.serial == wonder_state_ && (wonder_of_.empty() || static_cast<int>(wonder_of_.size()) == grid().cell_count())) return;
    wonder_state_ = st.serial;
    std::vector<uint8_t> of, hold;
    for (const wonders::Region &r : st.regions) {
        if (!r.living()) continue;
        of.resize(static_cast<size_t>(grid().cell_count()), 0);
        hold.resize(of.size(), 0);
        for (size_t i = 0; i < r.cells.size(); ++i)
            if (const size_t c = static_cast<size_t>(r.cells[i]); r.hold[i] > hold[c]) {
                of[c] = static_cast<uint8_t>(r.kind + 1);
                hold[c] = r.hold[i];
            }
    }
    if (of == wonder_of_ && hold == wonder_hold_) return;
    wonder_of_ = std::move(of);
    wonder_hold_ = std::move(hold);
    ++wonder_serial_;
}

double SocietyWorld::wonder_near(int cell, int kind) const {
    if (wonder_of_.empty()) return 0.0;
    double most = wonder_kind(cell) == kind ? wonder_hold(cell) : 0.0;
    for (int e = grid().neighbor_begin(cell); e < grid().neighbor_end(cell); ++e)
        if (const int o = grid().neighbor(e); wonder_kind(o) == kind) most = std::max(most, wonder_hold(o));
    return most < wonders::kEdge ? 0.0 : most;
}

}  // namespace societas
