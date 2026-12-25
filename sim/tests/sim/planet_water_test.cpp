// Part 1's rivers and lakes beside the simulation, and the ground the view must draw again.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <set>
#include <thread>

#include "doctest/doctest.h"
#include "societas/sim/planet_water.h"
#include "societas/sim/sim_runner.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

WorldConfig world(int level = 6) {
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.start_mode = StartMode::Seeded;
    cfg.use_presets = true;
    cfg.grid_level = level;
    cfg.climate_level = std::max(3, level - 2);
    return cfg;
}

// A cell well inland, with rain.
int inland(const Snapshot &s) {
    const HexGrid &g = *s.grid;
    int best = -1;
    double most = -1.0;
    for (int c = 0; c < g.cell_count(); ++c) {
        if (s.elevation[c] < s.params.ocean_level_m + 150.0 || s.climate.annual_temperature_c[c] < 4.0f) continue;
        bool shore = false;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c) && !shore; ++e)
            for (int f = g.neighbor_begin(g.neighbor(e)); f < g.neighbor_end(g.neighbor(e)) && !shore; ++f)
                shore = s.elevation[g.neighbor(f)] <= s.params.ocean_level_m;
        if (!shore && s.climate.annual_precipitation_mm[c] > most) {
            most = s.climate.annual_precipitation_mm[c];
            best = c;
        }
    }
    return best;
}

}  // namespace

TEST_CASE("planet water: Part 1 has rivers and lakes, and a dug basin fills") {
    SimRunner runner;
    runner.new_planet(world());
    runner.push(Command::set_paused(true));
    runner.run_ticks_now(2);
    const auto first = runner.latest();
    REQUIRE((first->water != nullptr));
    CHECK_FALSE(first->water_behind);
    CHECK(first->rivers.size() > 100);
    CHECK((first->terrain_tiles != nullptr));
    CHECK(first->river_geometry_key != 0);
    REQUIRE((first->ground_counts != nullptr));
    const int c = inland(*first);
    REQUIRE(c >= 0);
    CHECK_FALSE(lake_cell(first->lake_water.get(), c));
    const Vec3 at = first->grid->center(c);
    runner.push(Command::shaping(CommandType::ShapeArea, 0, at, 330.0, 900.0, 0.0, 0.5));
    runner.run_ticks_now(1);
    const auto dug = runner.latest();
    CHECK_FALSE(dug->water_behind);
    CHECK(dug->water->key != first->water->key);
    const WaterBody *lake = dug->water->drainage.water_body_at(dug->grid->cell_at(at));
    REQUIRE(lake != nullptr);
    CHECK(lake->area_km2 > 20000.0);
    CHECK(dug->undo_label.text == "the basin");
    // Only the ground round it is drawn again.
    size_t changed = 0;
    for (size_t b = 0; b < dug->ground_counts->size(); ++b) changed += (*dug->ground_counts)[b] != (*first->ground_counts)[b];
    CHECK(changed > 0);
    CHECK(changed < 2000);
    // Undo empties it again.
    runner.push(Command::of(CommandType::Undo));
    runner.run_ticks_now(1);
    CHECK(runner.latest()->water->river_geometry_key == first->water->river_geometry_key);
}

TEST_CASE("planet water: a survey on its own thread catches up with the land") {
    SimRunner runner;
    runner.start();
    runner.new_planet(world());
    runner.push(Command::set_paused(true));
    auto wait = [&](auto ready) {
        for (int i = 0; i < 1500; ++i) {
            const auto s = runner.latest();
            if (s->has_planet && !s->busy && ready(*s)) return s;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return runner.latest();
    };
    const auto first = wait([](const Snapshot &s) { return s.water && !s.water_behind; });
    REQUIRE((first->water != nullptr));
    const Vec3 at = first->grid->center(inland(*first));
    runner.push(Command::shaping(CommandType::ShapeArea, 0, at, 330.0, 900.0, 0.0, 0.5));
    const auto dug = wait([&](const Snapshot &s) { return !s.water_behind && s.water->key != first->water->key; });
    CHECK_FALSE(dug->water_behind);
    CHECK(dug->water->drainage.water_body_at(dug->grid->cell_at(at)) != nullptr);
    runner.stop();
}

TEST_CASE("planet water: another planet is asked for while the last one's survey still runs") {
    SimRunner runner;
    runner.start();
    runner.new_planet(world(7));
    runner.push(Command::set_paused(true));
    auto wait = [&](auto ready) {
        for (int i = 0; i < 15000; ++i) {
            const auto s = runner.latest();
            if (s->has_planet && !s->busy && ready(*s)) return s;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return runner.latest();
    };
    const auto first = wait([](const Snapshot &s) { return s.water && !s.water_behind; });
    REQUIRE((first->water != nullptr));
    const Vec3 at = first->grid->center(inland(*first));
    for (int round = 0; round < 3; ++round) {
        CAPTURE(round);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        runner.push(Command::shaping(CommandType::ShapeArea, 0, at, 330.0, 900.0, 0.0, 0.5));
        const auto behind = wait([](const Snapshot &s) { return s.water_behind; });
        CHECK(behind->water_behind);  // the survey of the edit is running
        // A refused save is answered at once, and its answer counts as another planet's.
        const uint64_t serial = runner.load({1, 2, 3});
        const auto after = wait([&](const Snapshot &s) { return s.planet_serial == serial; });
        CHECK(after->planet_serial == serial);
        REQUIRE((after->water != nullptr));
        CHECK(after->water->planet == serial);
        // The old survey, done late, does not replace the new one.
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        const auto settled = wait([](const Snapshot &s) { return !s.water_behind; });
        CHECK(settled->water->planet == serial);
        CHECK((settled->water == after->water));
    }
    runner.stop();
}

TEST_CASE("ground watch: small changes add up, and every block under a change is counted") {
    const auto grid = HexGrid::get(6);
    std::vector<float> z(static_cast<size_t>(grid->cell_count()), 10.0f);
    GroundWatch w;
    w.look(grid, z, 0.0, nullptr, nullptr, 0.5);
    const auto a = w.counts();
    w.look(grid, z, 0.0, nullptr, nullptr, 0.5);
    CHECK((w.counts() == a));
    z[1000] += 0.3f;
    w.look(grid, z, 0.0, nullptr, nullptr, 0.5);
    CHECK((w.counts() == a));
    z[1000] += 0.3f;
    w.look(grid, z, 0.0, nullptr, nullptr, 0.5);
    REQUIRE((w.counts() != a));
    int face = 0;
    double u = 0.0, v = 0.0;
    // Every point whose height leans on the cell lies in a counted block.
    const Vec3 at = grid->center(1000), east = east_at(at), north = cross(at, east);
    const double reach = std::sqrt(4.0 * kPi / grid->cell_count());
    for (int i = 0; i < 400; ++i) {
        const double t = i * 2.399963, r = reach * std::sqrt(i / 400.0);
        const Vec3 d = normalize(at * std::cos(r) + (east * std::cos(t) + north * std::sin(t)) * std::sin(r));
        dir_to_cube_face(d, face, u, v);
        const int x = static_cast<int>((u + 1.0) * 32.0), y = static_cast<int>((v + 1.0) * 32.0);
        CHECK(GroundWatch::newest(*w.counts(), face, 6, x, y) > GroundWatch::newest(*a, face, 6, x, y));
        CHECK(GroundWatch::newest(*w.counts(), face, 3, x / 8, y / 8) > GroundWatch::newest(*a, face, 3, x / 8, y / 8));
    }
}

TEST_CASE("ground watch: terrain_serial skip and reset behave cleanly") {
    const auto grid = HexGrid::get(6);
    std::vector<float> z(static_cast<size_t>(grid->cell_count()), 20.0f);
    GroundWatch w;
    w.look(grid, z, 0.0, nullptr, nullptr, 0.5, 100);
    const auto initial = w.counts();
    // Same terrain_serial skips rescanning even if caller passes same buffer.
    w.look(grid, z, 0.0, nullptr, nullptr, 0.5, 100);
    CHECK((w.counts() == initial));
    // Advancing terrain_serial detects edits.
    z[500] += 5.0f;
    w.look(grid, z, 0.0, nullptr, nullptr, 0.5, 101);
    const auto after_edit = w.counts();
    CHECK((after_edit != initial));
    // A change under a coarse tolerance is picked up when the tolerance tightens (pausing),
    // though the terrain serial has not moved since.
    z[900] += 5.0f;
    w.look(grid, z, 0.0, nullptr, nullptr, 12.0, 102);
    const auto coarse = w.counts();
    CHECK((coarse == after_edit));
    w.look(grid, z, 0.0, nullptr, nullptr, 0.05, 102);
    CHECK((w.counts() != coarse));
    // Resetting clears history so a new planet's identical serial starts fresh with a higher counter.
    w.reset();
    w.look(grid, z, 0.0, nullptr, nullptr, 0.5, 101);
    REQUIRE((w.counts() != nullptr));
    CHECK((w.counts() != after_edit));
    CHECK((*w.counts())[0] > (*after_edit)[0]);
}

TEST_CASE("planet water: costs on the full globe" * doctest::skip(true)) {
    SimRunner runner;
    WorldConfig cfg = world(8);
    runner.new_planet(cfg);
    runner.push(Command::set_paused(true));
    runner.run_ticks_now(2);
    auto s = runner.latest();
    std::printf("survey %.0f ms, %zu rivers, %zu water bodies\n", s->water->ms, s->rivers.size(), s->water->drainage.water_bodies.size());
    const Vec3 at = s->grid->center(inland(*s));
    for (double r : {40.0, 1500.0}) {
        runner.push(Command::shaping(CommandType::Sculpt, 0, at, r, 50.0, 0.0, 0.5));
        runner.run_ticks_now(1);
        s = runner.latest();
        std::printf("after a %.0f km dab: survey %.0f ms, publish %.1f ms (the survey is in it here, not in the game)\n", r, s->water->ms, s->publish_ms);
    }
    GroundWatch w;
    auto time = [&](const char *what, const std::vector<float> &z) {
        const auto t = std::chrono::steady_clock::now();
        w.look(s->grid, z, 0.0, s->fine, s->lake_water, 0.05);
        std::printf("ground watch, %s: %.1f ms\n", what, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
    };
    std::vector<float> z = s->elevation;
    time("first", z);
    time("nothing new", z);
    for (float &v : z) v += 1.0f;
    time("everything moved", z);
}
