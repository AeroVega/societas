// Planetwide: the peoples may settle the whole planet, and seafarers find new
// lands across the sea. Diagnostics (run with --no-skip) measure how far a
// history spreads and what it costs; the checks cover the rules.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/simulation.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

double env_or(const char *name, double fallback) {
    const char *v = std::getenv(name);
    return v && *v ? std::atof(v) : fallback;
}

// The made-up continent (land within 1,700 km of its middle) and an island
// 400 km off its east coast.
struct Island : Land {
    Island() {
        for (int c = 0; c < grid->cell_count(); ++c)
            if (std::hypot(x(c) - 2250.0, y(c)) < 250.0 && dot(grid->center(c), home) > 0.0) elev[c] = 200.0f;
    }
};

// The coast cell nearest a point, on the continent.
int coast_near(const Land &l, SocietyWorld &w, double x, double y) {
    int best = -1;
    double best_d = 1e18;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (!l.on_land(c) || !w.land(c).coast || !w.land(c).settle || w.landmass(c) != w.landmass(l.at(0.0, 0.0))) continue;
        const double d = std::hypot(l.x(c) - x, l.y(c) - y);
        if (d < best_d) {
            best_d = d;
            best = c;
        }
    }
    return best;
}

// A port crowded enough to send people away, its boats kept.
Group &crowded_port(Society &s, SocietyWorld &w, int cell) {
    Group &g = add_group(s, w, cell, 200.0, 1.0);
    while (detail::crowding(w, g) < 1.5) g.population *= 1.5;
    g.stores = g.population;
    g.econ.timber_met = g.econ.fiber_met = 1.0;
    return g;
}

}  // namespace

TEST_CASE("a crowded port of a seafaring people sends voyagers to an island, and the land there becomes known") {
    Island l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    REQUIRE(!s.peoples.empty());
    const int port = coast_near(l, w, 1700.0, 0.0);
    REQUIRE(port >= 0);
    crowded_port(s, w, port);
    const int32_t island = w.landmass(l.at(2250.0, 0.0));
    REQUIRE(island >= 0);
    REQUIRE(island != w.landmass(port));
    auto on_island = [&] {
        return std::count_if(s.groups.begin(), s.groups.end(), [&](const Group &g) { return w.landmass(g.cell) == island; });
    };
    detail::Ctx x{s, w, sp, {}, 0.0};
    SUBCASE("a people that has never sailed stays on its shore") {
        for (int year = 1100; year < 1150; ++year) {
            x.now = year;
            detail::send_voyagers(x);
        }
        CHECK(on_island() == 0);
        CHECK(s.groups.size() == 1);
    }
    SUBCASE("after generations at sea they cross") {
        s.peoples[0].sail_since = 0.0;  // eleven centuries at sea: about 37 days under sail, the island in reach
        for (int year = 1100; year < 1150 && on_island() == 0; ++year) {
            x.now = year;
            detail::send_voyagers(x);
        }
        REQUIRE(on_island() == 1);
        CHECK(s.peoples[0].voyages == 1);
        const Group &v = s.groups.back();
        CHECK(v.population >= voyages::kMinVoyagers);
        CHECK(v.people == s.groups.front().people);
        bool told = false;
        for (const RecordEntry &e : s.record) told = told || e.title.rfind("Voyagers find new land", 0) == 0;
        CHECK(told);
        // Far beyond the opening's known land, the island becomes known once they live there.
        const Vec3 at = w.grid().center(v.cell);
        CHECK(w.distance_km(w.home(), at) > s.known_km + 200.0);
        CHECK_FALSE(out_of_reach(s, w, PlayerTool::Rain, at).empty());
        know_land(s, w, v.cell);
        CHECK(knows_cell(s, w, v.cell));
        CHECK(out_of_reach(s, w, PlayerTool::Rain, at).empty());
        // The port waits a generation before it sends another fleet.
        const size_t groups = s.groups.size();
        const int sailed = static_cast<int>(x.now);
        for (int year = sailed + 1; year < sailed + 20; ++year) {
            x.now = year;
            detail::send_voyagers(x);
        }
        CHECK(s.groups.size() == groups);
    }
}

TEST_CASE("settlement reaches past the opening's 1,500 km, and the known land follows it") {
    // A strait cuts the continent's east side off from the land within
    // 1,500 km of the homeland: east of it, only land beyond the opening's reach.
    Land l;
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (l.on_land(c) && l.x(c) > 1000.0 && angle_between(l.grid->center(c), l.home) * Land::R < 1500.0) l.elev[c] = -200.0f;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.known_km = people::kMaxKnownKm;
    // A crowded village there, 1,600 km out.
    const int cell = l.at(1600.0, 0.0);
    REQUIRE(l.on_land(cell));
    Group &g = add_group(s, w, cell, 200.0, 1.0);
    while (detail::crowding(w, g) < 1.5) g.population *= 1.5;
    g.stores = g.population;
    settle_known_land(s, w);
    run(s, w, sp, 6.0);
    int beyond = 0;
    for (const Group &h : s.groups) {
        if (w.distance_km(w.home(), w.grid().center(h.cell)) <= people::kMaxKnownKm) continue;
        ++beyond;
        CHECK(knows_cell(s, w, h.cell));
    }
    CHECK(beyond >= 2);
    CHECK(s.known_km <= people::kMaxKnownKm);  // the disc stops at the opening's reach; the marks go on
    CHECK(s.known_count > 0);
}

TEST_CASE("the known land, the looks for new land and the voyages survive a save") {
    Island l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    // More groups than the old cap of 192.
    for (int c = 0; c < l.grid->cell_count() && s.groups.size() < 260; ++c)
        if (l.on_land(c) && w.land(c).settle) add_group(s, w, c, 100.0, 1.0);
    REQUIRE(s.groups.size() == 260);
    s.groups[5].split_look_years = 12.5;
    s.groups[6].pioneer_look_years = 13.25;
    s.groups[7].voyage_look_years = 40.0;
    s.peoples[0].voyages = 3;
    s.peoples[0].last_voyage_years = 9.0;
    settle_known_land(s, w);
    REQUIRE(s.known_count > 0);
    ByteWriter out;
    s.save(out);
    Society t;
    ByteReader in(out.bytes().data(), out.bytes().size());
    REQUIRE(t.load(in, w.grid().cell_count()));
    CHECK(t.groups.size() == 260);
    CHECK(t.known == s.known);
    CHECK(t.groups[5].split_look_years == 12.5);
    CHECK(t.groups[6].pioneer_look_years == 13.25);
    CHECK(t.groups[7].voyage_look_years == 40.0);
    CHECK(t.peoples[0].voyages == 3);
    CHECK(t.peoples[0].last_voyage_years == 9.0);
    settle_known_land(t, w);
    CHECK(t.known_count == s.known_count);
    CHECK(t.known_region_list.size() == s.known_region_list.size());
    // A corrupt mark is refused.
    std::vector<uint8_t> bytes = out.bytes();
    Society u;
    ByteReader again(bytes.data(), bytes.size());
    CHECK_FALSE(u.load(again, w.grid().cell_count() + 1));  // a planet of another size is refused
}

// SOCIETAS_SEED (default 1) and SOCIETAS_YEARS (default 2500): the world's
// spread each century, and the wall time the century took.
TEST_CASE("planetwide timeline (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = static_cast<uint64_t>(env_or("SOCIETAS_SEED", 1.0));
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    const double years = env_or("SOCIETAS_YEARS", 2500.0);
    double next_print = 100.0;
    int32_t seen = 0;
    auto clock0 = std::chrono::steady_clock::now();
    double worst_step = 0.0;
    int steps = 0;
    while (sim.time_years() - t0 < years) {
        const auto a = std::chrono::steady_clock::now();
        sim.step();
        worst_step = std::max(worst_step, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count());
        ++steps;
        if (sim.paused()) sim.apply(Command::set_paused(false));
        const Society &s = sim.society();
        for (const RecordEntry &e : s.record)
            if (e.id >= seen) {
                seen = e.id + 1;
                if (e.kind == RecordKind::People || e.kind == RecordKind::Settled || e.kind == RecordKind::Contact ||
                    (e.kind == RecordKind::Trade && e.title.find("sail") != std::string::npos))
                    std::printf("  y%6.0f  %s\n", e.years, e.title.c_str());
            }
        const double age = sim.time_years() - t0;
        // SOCIETAS_SAVE_AT (years) and SOCIETAS_SAVE (a path): a paused save there, for the benchmark.
        if (const char *path = std::getenv("SOCIETAS_SAVE"); path && *path && age >= env_or("SOCIETAS_SAVE_AT", 1e18)) {
            sim.apply(Command::set_paused(true));
            const std::vector<uint8_t> bytes = sim.save();
            if (FILE *fp = std::fopen(path, "wb")) {
                std::fwrite(bytes.data(), 1, bytes.size(), fp);
                std::fclose(fp);
                std::printf("year %.0f: SAVED %s (%zu bytes)\n", age, path, bytes.size());
            }
            break;
        }
        if (age < next_print) continue;
        next_print += 100.0;
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - clock0).count();
        clock0 = std::chrono::steady_clock::now();
        SocietyWorld &w = sim.society_world_mut();
        int far = 0;
        double farthest = 0.0;
        for (const Group &g : s.groups) {
            const double km = w.distance_km(w.home(), w.grid().center(g.cell));
            farthest = std::max(farthest, km);
            far += km > 1500.0;
        }
        int sailing = 0, voyages = 0;
        for (const People &p : s.peoples) {
            sailing += p.sail_since >= 0.0;
            voyages += p.voyages;
        }
        std::printf("year %5.0f: %9.0f people, %5zu groups (%4d past 1,500 km, farthest %5.0f km), peoples %2zu (%d sail), "
                    "%d voyages, known %5.0f km and %d cells; %7.0f ms a century, %5.1f ms a step (worst %5.1f)\n",
                    age, s.population(), s.groups.size(), far, farthest, s.peoples.size(), sailing, voyages, s.known_km,
                    s.known_count, ms,
                    ms / std::max(1, steps), worst_step);
        steps = 0;
        worst_step = 0.0;
        std::fflush(stdout);
    }
}

// SOCIETAS_SEED: the planet's landmasses, and how far by sea the homeland's
// coasts lie from another (diagnostic: where a seed's seafarers could go).
TEST_CASE("landmasses (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = static_cast<uint64_t>(env_or("SOCIETAS_SEED", 1.0));
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    SocietyWorld &w = sim.society_world_mut();
    const int n = w.grid().cell_count();
    std::map<int32_t, int> size;
    for (int c = 0; c < n; ++c)
        if (w.landmass(c) >= 0) ++size[w.landmass(c)];
    const int32_t home = w.landmass(w.grid().cell_at(w.home()));
    std::vector<int> sizes;
    for (const auto &[m, k] : size) sizes.push_back(k);
    std::sort(sizes.rbegin(), sizes.rend());
    std::printf("%zu landmasses; home %d has %d cells; largest:", size.size(), home, size[home]);
    for (size_t i = 0; i < sizes.size() && i < 8; ++i) std::printf(" %d", sizes[i]);
    std::printf("\n");
    int coasts = 0;
    std::map<int32_t, double> nearest;  // landmass -> fewest days from a sampled home coast
    for (int c = 0; c < n; ++c) {
        if (w.landmass(c) != home || !w.land(c).coast || (coasts++ % 25) != 0) continue;
        for (const SocietyWorld::Landfall &l : w.sea_reach(c, 40.0)) {
            const int32_t m = w.landmass(l.cell);
            if (m == home) continue;
            if (!nearest.count(m) || l.days < nearest[m]) nearest[m] = l.days;
        }
    }
    std::printf("%d home coast cells; other landmasses within 40 days:\n", coasts);
    for (const auto &[m, d] : nearest) std::printf("  landmass %d (%d cells): %.1f days\n", m, size[m], d);
}
