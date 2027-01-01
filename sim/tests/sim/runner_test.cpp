#include <filesystem>
#include <fstream>
#include <iterator>
#include <chrono>
#include <thread>

#include "doctest/doctest.h"
#include "societas/sim/globe_mesh.h"
#include "societas/sim/sim_runner.h"
#include "societas/sim/society.h"
#include "societas/sim/simulation.h"
#include "timing.h"
#include "societas/util/half.h"
#include "societas/util/thread_scratch.h"

using namespace societas;

namespace {
WorldConfig tiny() {
    WorldConfig cfg;
    cfg.seed = 11;
    cfg.grid_level = 4;
    cfg.climate_level = 3;
    return cfg;
}

template <typename Pred>
bool wait_for(Pred &&pred, int timeout_ms = 20000) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < end) {
        if (pred()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}
}  // namespace

TEST_CASE("half floats round-trip the values the view needs") {
    for (float v : {0.0f, 1.0f, -1.0f, 0.5f, 8848.0f, -10994.0f, 37.25f, 1e-5f, 65504.0f}) {
        const float back = half_to_float(float_to_half(v));
        CHECK(back == doctest::Approx(v).epsilon(1e-3).scale(1e-4));
    }
    CHECK(std::isinf(half_to_float(float_to_half(1e6f))));
    for (int id = 0; id < 2048; ++id) CHECK(half_to_float(float_to_half(static_cast<float>(id))) == id);
}

TEST_CASE("globe mesh: one fan per cell, shared corners, consistent winding") {
    const auto g = HexGrid::get(3);
    const GlobeMesh m = build_globe_mesh(*g);
    CHECK(m.center_count == g->cell_count());
    CHECK(m.corner_count == g->corner_count());
    CHECK(m.positions.size() == static_cast<size_t>(m.center_count + m.corner_count) * 3);
    CHECK(m.indices.size() == static_cast<size_t>(g->total_neighbor_entries()) * 3);
    for (size_t t = 0; t < m.indices.size(); t += 3) {
        const int a = m.indices[t], b = m.indices[t + 1], c = m.indices[t + 2];
        CHECK(a < m.center_count);  // the fan center comes first (flat cell id)
        CHECK(b >= m.center_count);
        CHECK(c >= m.center_count);
        auto p = [&](int v) { return Vec3{m.positions[3 * v], m.positions[3 * v + 1], m.positions[3 * v + 2]}; };
        // Clockwise seen from outside: the normal points inward.
        CHECK(dot(cross(p(b) - p(a), p(c) - p(a)), p(a)) < 0.0);
        // The corner lists the fan's cell among its three cells.
        bool has = false;
        for (int i = 0; i < 3; ++i) has = has || static_cast<int>(m.custom[4 * b + i]) == a;
        CHECK(has);
    }
}

TEST_CASE("snapshot carries every field the view reads") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(tiny(), error));
    const auto snap = build_snapshot(sim, 1, 2);
    const int n = sim.grid().cell_count();
    CHECK(snap->has_planet);
    CHECK(snap->elevation.size() == static_cast<size_t>(n));
    CHECK(snap->climate.temperature_c.size() == static_cast<size_t>(n));
    CHECK(snap->texture_height * Snapshot::kTextureWidth >= n);
    CHECK(snap->texture_a.size() == static_cast<size_t>(snap->texture_height) * Snapshot::kTextureWidth * 4);
    CHECK(half_to_float(snap->texture_a[4 * 7]) == doctest::Approx(snap->elevation[7]).epsilon(2e-3));
    CHECK(half_to_float(snap->texture_b[4 * 7]) == snap->climate.biome[7]);
    CHECK(snap->year_days == doctest::Approx(365.25));
    CHECK(snap->zone_inner_au < 1.0);
    CHECK(snap->zone_outer_au > 1.0);
    CHECK(snap->total_bar == doctest::Approx(0.838).epsilon(0.01));
}

TEST_CASE("runner thread applies commands and publishes snapshots") {
    SimRunner runner;
    runner.set_worker_threads(2);
    runner.start();
    runner.new_planet(tiny());
    REQUIRE(wait_for([&] { return runner.latest()->has_planet && !runner.latest()->busy; }));
    const uint64_t v0 = runner.latest()->version;
    REQUIRE(wait_for([&] { return runner.latest()->version > v0 + 3; }));  // time is running

    runner.push(Command::set_paused(true));
    REQUIRE(wait_for([&] { return runner.latest()->paused; }));
    const double t_paused = runner.latest()->time_years;
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    CHECK(runner.latest()->time_years == t_paused);

    // A brush while paused still updates the published terrain.
    const auto before = runner.latest();
    BrushStroke b;
    b.center = Vec3{0, 0, 1};
    b.radius_km = 2000.0;
    b.strength = 3000.0;
    runner.push(Command::stroke(b));
    REQUIRE(wait_for([&] { return runner.latest()->version > before->version; }));
    const int top = before->grid->cell_at(Vec3{0, 0, 1});
    CHECK(runner.latest()->elevation[top] > before->elevation[top] + 2000.0f);

    // Queries work against the live planet.
    const Explanation x = runner.explain(top);
    CHECK(x.cell == top);
    const std::vector<uint8_t> bytes = runner.save();
    CHECK(bytes.size() > 100);

    // A bad save is reported and leaves the planet alone.
    runner.load({1, 2, 3});
    REQUIRE(wait_for([&] { return !runner.latest()->message.empty(); }));
    CHECK(runner.latest()->has_planet);

    // A good save loads.
    runner.load(bytes);
    REQUIRE(wait_for([&] { return runner.latest()->message.empty() && !runner.latest()->busy; }));
    runner.stop();
    CHECK_FALSE(runner.running());
}

TEST_CASE("synchronous runs give the same state as the simulation alone") {
    SimRunner runner;
    runner.new_planet(tiny());
    runner.push(Command::set_speed(4));
    runner.run_ticks_now(20);
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(tiny(), error));
    sim.apply(Command::set_speed(4));
    for (int i = 0; i < 20; ++i) sim.step();
    CHECK(runner.latest()->tick == sim.tick());
    CHECK(runner.latest()->elevation == sim.elevation());
    FineClimate f;
    sim.climate().downscale(sim.elevation(), sim.params().ocean_level_m, f, 1);
    CHECK(runner.latest()->climate.temperature_c == f.temperature_c);
}

TEST_CASE("a held planet waits at tick 0, and its history after the release is the unheld one") {
    // The formation film plays over a held planet: watched for a minute or
    // skipped at once, the player must get the same world.
    WorldConfig held = tiny();
    held.hold = true;
    SimRunner watched;
    watched.new_planet(held);
    watched.start();
    REQUIRE(wait_for([&] { return watched.latest() && watched.latest()->held; }));
    std::this_thread::sleep_for(std::chrono::milliseconds(300));  // nine ticks' worth of film
    watched.stop();
    watched.run_ticks_now(25);  // still held: nothing runs
    CHECK(watched.latest()->tick == 0);
    CHECK(watched.latest()->held);
    CHECK(watched.latest()->paused);
    watched.release();
    watched.run_ticks_now(40);
    SimRunner plain;
    plain.new_planet(tiny());
    plain.run_ticks_now(40);
    CHECK_FALSE(watched.latest()->held);
    CHECK_FALSE(watched.latest()->paused);
    CHECK(watched.latest()->tick == plain.latest()->tick);
    CHECK(watched.save() == plain.save());
    // A new planet without the hold runs, whatever the last one was.
    watched.new_planet(held);
    watched.new_planet(tiny());
    watched.run_ticks_now(3);
    CHECK(watched.latest()->tick == 3);
}

TEST_CASE("saves are written on the sim thread, atomically, with an autosave rotation") {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "societas_save_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    const std::string path = (dir / "slot.societas").string();
    const std::string previous = (dir / "slot_previous.societas").string();
    SimRunner runner;
    runner.new_planet(tiny());
    runner.run_ticks_now(3);
    SaveInfo info;
    info.name = "First";
    info.saved_at = "2026-12-03 12:00";
    runner.save_to_file(path, info, previous);
    runner.run_ticks_now(0);
    REQUIRE(runner.latest()->saves_done == 1);
    CHECK(runner.latest()->last_save_ok);
    CHECK(fs::exists(path));
    CHECK_FALSE(fs::exists(path + ".tmp"));
    CHECK_FALSE(fs::exists(previous));
    // A second save moves the first aside.
    info.name = "Second";
    runner.run_ticks_now(3);
    runner.save_to_file(path, info, previous);
    runner.run_ticks_now(0);
    CHECK(runner.latest()->saves_done == 2);
    CHECK(fs::exists(previous));
    auto read_name = [](const fs::path &p) {
        std::ifstream in(p, std::ios::binary);
        std::vector<uint8_t> head(4096);
        in.read(reinterpret_cast<char *>(head.data()), static_cast<std::streamsize>(head.size()));
        head.resize(static_cast<size_t>(in.gcount()));
        SaveInfo got;
        std::string error;
        return Simulation::read_info(head.data(), head.size(), got, error) ? got.name : "unreadable: " + error;
    };
    CHECK(read_name(path) == "Second");
    CHECK(read_name(previous) == "First");
    // The saved file loads back.
    std::ifstream in(path, std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    Simulation sim;
    std::string error;
    CHECK_MESSAGE(sim.load(bytes.data(), bytes.size(), error), error);
    CHECK(sim.tick() == runner.latest()->tick);
    // A path that can't be written fails with a message.
    runner.save_to_file((dir / "slot.societas" / "inside_a_file.societas").string(), info);
    runner.run_ticks_now(0);
    CHECK_FALSE(runner.latest()->last_save_ok);
    CHECK_FALSE(runner.latest()->last_save_message.empty());
    fs::remove_all(dir, ec);
}

TEST_CASE("the first warning sign is saved at the tick that shows it, however fast time runs") {
    namespace fs = std::filesystem;
    const fs::path path = fs::temp_directory_path() / "societas_safe_point_test" / "safe.societas";
    std::error_code ec;
    fs::remove_all(path.parent_path(), ec);
    SimRunner runner;
    runner.keep_safe_point(path.string(), "Last safe point");
    WorldConfig cfg = tiny();
    cfg.seed = 1;
    runner.new_planet(cfg);
    for (int i = 0; i < 4; ++i)
        runner.push(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), normalize(Vec3{1.0, 0.1, 0.0})));
    runner.push(Command::set_speed(10));
    runner.push(Command::set_paused(false));
    runner.run_ticks_now(0);
    CHECK_FALSE(runner.latest()->safe_point);
    int stage = 0;
    // The view hears of it only now and then: here once the alarm is up.
    for (int i = 0; i < 40 && stage < static_cast<int>(FateStage::Alarm); ++i) {
        runner.run_ticks_now(25);
        stage = static_cast<int>(runner.latest()->fate_reading.stage);
    }
    REQUIRE(stage >= static_cast<int>(FateStage::Alarm));
    CHECK(runner.latest()->safe_point);
    std::ifstream in(path, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    Simulation sim;
    std::string error;
    REQUIRE_MESSAGE(sim.load(bytes.data(), bytes.size(), error), error);
    CHECK(sim.fate_reading().stage > FateStage::Calm);
    CHECK(sim.fate_reading().stage < FateStage::Alarm);
    // Another planet has none of its own yet.
    runner.new_planet(tiny());
    runner.run_ticks_now(0);
    CHECK_FALSE(runner.latest()->safe_point);
    in.close();
    fs::remove_all(path.parent_path(), ec);
}

TEST_CASE("smooth globe mesh: one vertex per cell, one triangle per corner, same winding") {
    const auto g = HexGrid::get(4);
    const GlobeMesh m = build_smooth_globe_mesh(*g);
    CHECK(m.center_count == g->cell_count());
    CHECK(m.positions.size() == static_cast<size_t>(g->cell_count()) * 3);
    CHECK(m.indices.size() == static_cast<size_t>(g->corner_count()) * 3);
    // Euler: V - E + F = 2 with E = 3F / 2 for a closed triangle mesh.
    CHECK(g->cell_count() - g->corner_count() / 2 == 2);
    std::vector<int> uses(g->cell_count(), 0);
    for (size_t t = 0; t < m.indices.size(); t += 3) {
        auto p = [&](int v) { return Vec3{m.positions[3 * v], m.positions[3 * v + 1], m.positions[3 * v + 2]}; };
        const int a = m.indices[t], b = m.indices[t + 1], c = m.indices[t + 2];
        CHECK(dot(cross(p(b) - p(a), p(c) - p(a)), p(a)) < 0.0);
        ++uses[a];
        ++uses[b];
        ++uses[c];
    }
    // Every cell is the center of a fan of as many triangles as it has neighbors.
    for (int c = 0; c < g->cell_count(); ++c) CHECK(uses[c] == g->neighbor_count(c));
    // Texture C carries the slope and annual rain for the smooth view.
    SimRunner runner;
    runner.new_planet(tiny());
    runner.run_ticks_now(1);
    const auto snap = runner.latest();
    REQUIRE(snap->texture_c.size() == snap->texture_a.size());
    double rain = 0.0;
    for (size_t i = 2; i < snap->texture_c.size(); i += 4) rain += half_to_float(snap->texture_c[i]);
    CHECK(rain > 0.0);
}

TEST_CASE("saves overwrite a slot and rotate the autosave every time") {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "societas_overwrite_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    const std::string slot = (dir / "named.societas").string();
    const std::string autosave = (dir / "autosave.societas").string();
    const std::string previous = (dir / "autosave_previous.societas").string();
    SimRunner runner;
    runner.new_planet(tiny());
    runner.run_ticks_now(1);
    SaveInfo info;
    for (int i = 0; i < 4; ++i) {
        info.name = "save " + std::to_string(i);
        runner.save_to_file(slot, info);  // the same named slot, again and again
        runner.run_ticks_now(1);
        CHECK_MESSAGE(runner.latest()->last_save_ok, "overwrite " << i << ": " << runner.latest()->last_save_message);
        runner.save_to_file(autosave, info, previous);  // the autosave rotation, past its third turn
        runner.run_ticks_now(1);
        CHECK_MESSAGE(runner.latest()->last_save_ok, "autosave " << i << ": " << runner.latest()->last_save_message);
    }
    CHECK(fs::exists(slot));
    CHECK(fs::exists(previous));
    fs::remove_all(dir, ec);
}

TEST_CASE("a save requested just before the runner stops is still written") {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "societas_stop_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    const std::string path = (dir / "last.societas").string();
    {
        SimRunner runner;
        runner.new_planet(tiny());
        runner.start();
        REQUIRE(wait_for([&] { return runner.latest()->has_planet && !runner.latest()->busy; }));
        runner.save_to_file(path, SaveInfo{});
        runner.stop();  // e.g. Quit to title right after Save
    }
    CHECK(fs::exists(path));
    fs::remove_all(dir, ec);
}

TEST_CASE("when the age of life stops time itself, the view hears of it") {
    SimRunner runner;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    runner.new_planet(cfg);
    runner.start();
    REQUIRE(wait_for([&] { return runner.latest()->has_planet && !runner.latest()->busy; }, 60000));
    runner.push(Command::of(CommandType::Commit));
    REQUIRE(wait_for([&] { return runner.latest()->era == Era::Intelligence; }, 60000));
    // Warnings and crises stop time (the default); run at the top speed,
    // so the pause comes on a later tick than any command.
    REQUIRE(runner.latest()->society.interrupt.years < 0.0);
    runner.push(Command::set_speed(society::kLastSpeedIndex));
    runner.push(Command::set_paused(false));
    // The core pauses on the event (the interrupt says what it was), and the
    // published snapshot says so, though no command paused it.
    CHECK(wait_for([&] { return runner.latest()->paused && runner.latest()->society.interrupt.years > 0.0; }, 60000));
    runner.stop();
}

// Sprint 12 (review F10): one queue, in order. A change made before a save
// is in the save; a command made before a load stays on the planet before.
TEST_CASE("the runner handles requests and commands in the order they were made") {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "societas_fifo_test";
    std::error_code ec0;
    fs::create_directories(dir, ec0);
    const std::string path = (dir / "after_edit.societas").string();
    fs::remove(path, ec0);
    SimRunner runner;
    runner.new_planet(tiny());
    runner.run_ticks_now(1);
    REQUIRE(runner.latest()->has_planet);
    const double tilt = runner.latest()->params.axial_tilt_deg;
    PlanetParams p = runner.latest()->params;
    p.axial_tilt_deg = tilt - 1.5;
    runner.push(Command::set_params(p, kParamTilt));
    runner.save_to_file(path, SaveInfo{});
    runner.run_ticks_now(0);
    const double edited = runner.latest()->params.axial_tilt_deg;
    REQUIRE(edited != tilt);
    std::vector<uint8_t> bytes;
    {
        std::ifstream in(path, std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    REQUIRE(!bytes.empty());
    Simulation saved;
    std::string error;
    REQUIRE(saved.load(bytes.data(), bytes.size(), error));
    CHECK(saved.params().axial_tilt_deg == edited);
    // A speed set before the load belongs to the planet before it.
    const int saved_speed = saved.speed_index();
    runner.push(Command::set_speed(saved_speed == 1 ? 2 : 1));
    runner.load(bytes);
    runner.run_ticks_now(0);
    CHECK(runner.latest()->speed_index == saved_speed);
    std::error_code ec;
    fs::remove_all(dir, ec);
}

// The view trusts a snapshot's planet only when it answers its last request.
TEST_CASE("each new planet or load has a serial the snapshots answering it carry") {
    SimRunner runner;
    const uint64_t first = runner.new_planet(tiny());
    CHECK(runner.planet_requested() == first);
    runner.run_ticks_now(1);
    CHECK(runner.latest()->planet_serial == first);
    const std::vector<uint8_t> bytes = runner.save();
    const uint64_t second = runner.load(bytes);
    CHECK(second > first);
    CHECK(runner.latest()->planet_serial == first);  // not handled yet
    runner.run_ticks_now(0);
    CHECK(runner.latest()->planet_serial == second);
    // A load that fails is answered too: the planet before stays, with a message.
    const uint64_t third = runner.load(std::vector<uint8_t>{1, 2, 3});
    runner.run_ticks_now(0);
    CHECK(runner.latest()->planet_serial == third);
    CHECK(runner.latest()->has_planet);
    CHECK_FALSE(runner.latest()->message.empty());
}

// A command or preview wakes the sim thread at once instead of at the next tick.
// "timed": tools/native-tests.ps1 runs it on its own, since it checks how long work takes.
TEST_CASE("the runner wakes for new work" * doctest::test_suite("timed")) {
    SimRunner runner;
    runner.new_planet(tiny());
    runner.start();
    REQUIRE(wait_for([&] { return runner.latest()->has_planet; }));
    runner.push(Command::set_paused(true));
    REQUIRE(wait_for([&] { return runner.latest()->paused; }));
    double total = 0.0;
    const int n = 20;
    const OthersLoad others;
    for (int i = 0; i < n; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(7 * (i % 5)));
        const uint64_t v = runner.latest()->version;
        const auto t0 = std::chrono::steady_clock::now();
        runner.set_watched_cell(i % 10);
        // Spin, not sleep: Windows sleeps in steps of about 15.6 ms.
        while (runner.latest()->version <= v) {
            std::this_thread::yield();
            REQUIRE(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(2));
        }
        total += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }
    runner.stop();
    MESSAGE("a watched cell's snapshot after " << total / n << " ms on average");
    // Waiting for the next tick would average about half a tick (17 ms).
    check_time("the runner wakes", total / n, 12.0, others);
}

TEST_CASE("the runner executes a Time Jump without intermediate snapshot churn and matches direct stepping") {
    Simulation direct;
    WorldConfig cfg;
    cfg.seed = 3;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(direct.create(cfg, error));
    direct.apply(Command::of(CommandType::Commit));
    REQUIRE(direct.locked());
    direct.apply(Command::name_species("Tavi"));
    direct.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Sandbox)));
    direct.apply(Command::set_paused(true));
    const std::vector<uint8_t> start_bytes = direct.save();
    const double from = direct.era_years();

    // Direct reference: 10-year Time Jump.
    direct.apply(Command::generation_jump(true, 10.0));
    REQUIRE(direct.jumping());
    while (direct.jumping()) direct.step();
    REQUIRE(direct.era_years() == doctest::Approx(from + 10.0));

    // Runner: same 10-year jump on the background sim thread.
    SimRunner runner;
    runner.start();
    const uint64_t serial = runner.load(start_bytes);
    REQUIRE(wait_for([&] { return runner.latest()->planet_serial == serial && !runner.latest()->busy; }, 60000));
    const uint64_t v0 = runner.latest()->version;
    runner.push(Command::generation_jump(true, 10.0));
    REQUIRE(wait_for([&] {
        const auto snap = runner.latest();
        return snap->version > v0 && snap->society.play.jumps == 1 && !snap->society.play.jump.running() && snap->paused;
    }, 60000));
    const auto done = runner.latest();
    CHECK(done->era_years == doctest::Approx(from + 10.0));
    // Fast jump publishes only start + finish snapshots (not one every 2 ticks across 10 years).
    CHECK(done->version - v0 <= 3);
    CHECK_FALSE(runner.jump_progress().running);
    const std::vector<uint8_t> runner_bytes = runner.save();
    runner.stop();

    Simulation loaded;
    REQUIRE(loaded.load(runner_bytes.data(), runner_bytes.size(), error));
    CHECK(loaded.era_years() == direct.era_years());
    CHECK(loaded.society().population() == direct.society().population());
    REQUIRE(loaded.society().groups.size() == direct.society().groups.size());
    for (size_t i = 0; i < loaded.society().groups.size(); ++i) {
        CHECK(loaded.society().groups[i].id == direct.society().groups[i].id);
        CHECK(loaded.society().groups[i].cell == direct.society().groups[i].cell);
        CHECK(loaded.society().groups[i].population == direct.society().groups[i].population);
    }
    CHECK(loaded.society().routes.size() == direct.society().routes.size());
    CHECK(loaded.society().record.size() == direct.society().record.size());
    CHECK(loaded.society().play.jump.report.size() == direct.society().play.jump.report.size());
}

TEST_CASE("thread scratch isolates per-thread storage and destroys entries cleanly on thread exit") {
    static std::atomic<int> alive{0};
    static std::atomic<int> destroyed{0};
    struct Tracked {
        std::vector<int> values;
        Tracked() { alive.fetch_add(1, std::memory_order_relaxed); }
        ~Tracked() {
            alive.fetch_sub(1, std::memory_order_relaxed);
            destroyed.fetch_add(1, std::memory_order_relaxed);
        }
    };
    alive.store(0);
    destroyed.store(0);
    static const ThreadScratch<Tracked> scratch;
    constexpr int kThreads = 8;
    std::vector<std::thread> workers;
    std::atomic<int> mismatches{0};
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([t, &mismatches] {
            for (int iter = 0; iter < 50; ++iter) {
                Tracked &mine = scratch.get();
                if (iter == 0) mine.values.assign(16, t);
                if (mine.values.size() != 16 || mine.values[0] != t || mine.values[15] != t)
                    mismatches.fetch_add(1, std::memory_order_relaxed);
            }
        });
    }
    for (auto &th : workers) th.join();
    CHECK(mismatches.load() == 0);
    CHECK(alive.load() == 0);
    CHECK(destroyed.load() == kThreads);
}

// What the game tells the simulation as the camera moves: the watched cell, the tool previews under the
// cursor, and (only while a "watch" challenge is running) the place being looked at. None of it may change
// what happens. Regions are never merged by the view here; that path is reachable only by
// Simulation::set_diagnostic_aggregate_view, which SimRunner does not offer.
TEST_CASE("moving the camera never changes history: two camera paths and a headless run agree byte for byte") {
    WorldConfig cfg;
    cfg.seed = 3;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    Simulation base;
    std::string error;
    REQUIRE(base.create(cfg, error));
    base.apply(Command::of(CommandType::Commit));
    REQUIRE(base.locked());
    base.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    base.apply(Command::set_paused(true));
    const std::vector<uint8_t> start = base.save();
    const int cells = base.grid().cell_count();
    constexpr int kTicks = 400;
    const std::vector<Command> actions = {Command::set_speed(society::kLastSpeedIndex), Command::set_paused(false)};

    Simulation headless;
    REQUIRE(headless.load(start.data(), start.size(), error));
    for (const Command &c : actions) headless.apply(c);
    for (int i = 0; i < kTicks; ++i) {
        if (headless.paused()) headless.apply(Command::set_paused(false));
        headless.step();
    }
    MESSAGE("compared " << headless.era_years() - base.era_years() << " years, " << headless.society().groups.size() << " groups");
    CHECK(headless.era_years() - base.era_years() > 50.0);
    const std::vector<uint8_t> want = headless.save();

    for (const int path : {1, 2}) {
        SimRunner runner;
        const uint64_t serial = runner.load(start);
        for (const Command &c : actions) runner.push(c);
        runner.run_ticks_now(0);
        REQUIRE(runner.latest()->planet_serial == serial);
        for (int i = 0; i < kTicks; ++i) {
            const int cell = (i * (path == 1 ? 37 : 911) + path) % cells;
            const Vec3 where = headless.grid().center(cell);
            if (i % (path == 1 ? 3 : 7) == 0) runner.set_watched_cell(cell);
            if (i % (path == 1 ? 11 : 5) == 0) runner.set_preview(path, where);
            if (i % 13 == 0) runner.set_shape_preview(path == 1, 100.0 * path, path);
            if (i % 17 == 0) {
                Command look = Command::of(CommandType::ObserveChallenge);
                look.act = cell;
                runner.push(look);
            }
            if (runner.latest()->paused) runner.push(Command::set_paused(false));
            runner.run_ticks_now(1);
        }
        const std::vector<uint8_t> got = runner.save();
        CHECK(got.size() == want.size());
        CHECK(got == want);
    }
}

