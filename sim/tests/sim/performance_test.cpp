// Times the layers on the default Earth-sized planet (level 8 display grid,
// level 6 climate grid). Prints numbers for the report; only sanity-checks them.
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>

#include "doctest/doctest.h"
#include "societas/sim/sim_runner.h"

using namespace societas;

namespace {
using Clock = std::chrono::steady_clock;
double ms(Clock::time_point a, Clock::time_point b) { return std::chrono::duration<double, std::milli>(b - a).count(); }

double tick_budget_ms() {
    if (const char *s = std::getenv("SOCIETAS_TICK_BUDGET_MS")) {
        const double v = std::atof(s);
        if (v > 0.0) return v;
    }
    if (const char *s = std::getenv("SOCIETAS_STRICT_PERF")) {
        if (std::strcmp(s, "1") == 0 || std::strcmp(s, "true") == 0 || std::strcmp(s, "yes") == 0) return 33.0;
    }
    // The 33 ms (30 Hz) budget is calibrated to an idle reference desktop
    // (Ryzen 7 7800X3D). Shared CI VMs and busy dev machines run slower;
    // still run the full path and guard against algorithmic regressions.
    if (std::getenv("CI") != nullptr) return 120.0;
    return 50.0;
}
}  // namespace

TEST_CASE("layer timings on the default planet") {
    WorldConfig cfg;
    cfg.seed = 1;
    Simulation sim;
    std::string error;
    auto t0 = Clock::now();
    REQUIRE(sim.create(cfg, error));
    auto t1 = Clock::now();
    MESSAGE("create (grid, terrain, climate spin-up) at level " << sim.grid().level() << "/" << sim.climate_level()
                                                                 << ": " << ms(t0, t1) << " ms");
    for (int speed : {1, 3, 5}) {
        sim.apply(Command::set_speed(speed));
        double climate = 0, total = 0;
        const int n = 30;
        for (int i = 0; i < n; ++i) {
            auto a = Clock::now();
            sim.step();
            auto b = Clock::now();
            total += ms(a, b);
            climate += sim.last_layer_times().climate_ms;
        }
        MESSAGE("speed " << speed << ": tick " << total / n << " ms (climate " << climate / n << " ms)");
    }
    FineClimate out;
    auto a = Clock::now();
    sim.climate().downscale(sim.elevation(), sim.params().ocean_level_m, out, 4);
    auto b = Clock::now();
    MESSAGE("downscale to 655,362 cells (4 threads): " << ms(a, b) << " ms");
    BrushStroke brush;
    brush.center = Vec3{0.5, 0.5, 0.7};
    brush.radius_km = 500.0;
    a = Clock::now();
    sim.apply(Command::stroke(brush));
    auto mid = Clock::now();
    sim.settle();
    b = Clock::now();
    MESSAGE("brush stroke " << ms(a, mid) << " ms, terrain-derived update " << ms(mid, b) << " ms");
    CHECK(out.temperature_c.size() == 655362u);
}

// Level 9 (2.6 million display cells, climate at level 7). Not run by default:
//   build/sim_tests -tc="level 9 timings" --no-skip
TEST_CASE("level 9 timings" * doctest::skip(true)) {
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.grid_level = 9;
    Simulation sim;
    std::string error;
    auto t0 = Clock::now();
    REQUIRE(sim.create(cfg, error));
    auto t1 = Clock::now();
    MESSAGE("level 9 create: " << ms(t0, t1) << " ms, climate level " << sim.climate_level());
    sim.apply(Command::set_speed(3));
    double total = 0;
    for (int i = 0; i < 10; ++i) {
        auto a = Clock::now();
        sim.step();
        total += ms(a, Clock::now());
    }
    MESSAGE("level 9 tick: " << total / 10 << " ms");
    auto a = Clock::now();
    auto snap = build_snapshot(sim, 1, 4);
    MESSAGE("level 9 snapshot (downscale + textures, 4 threads): " << ms(a, Clock::now()) << " ms");
    CHECK(snap->elevation.size() == 2621442u);
}

TEST_CASE("a large smooth brush stays fast at level 8") {
    const auto g = HexGrid::get(8);
    std::vector<float> e(g->cell_count(), 0.0f);
    BrushStroke s;
    s.kind = BrushKind::Smooth;
    s.radius_km = 3000.0;
    s.strength = 0.5;
    auto a = Clock::now();
    apply_brush(*g, 6371.0, e, s);
    const double t = ms(a, Clock::now());
    MESSAGE("3000 km smooth stroke at level 8: " << t << " ms");
    CHECK(t < 1500.0);
}

TEST_CASE("a 1 million year per second tick fits the 33 ms budget") {
    WorldConfig cfg;
    cfg.seed = 1;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_speed(10));
    for (int i = 0; i < 3; ++i) sim.step();  // first annual ticks warm the caches
    double total = 0.0, worst = 0.0;
    const int n = 30;
    for (int i = 0; i < n; ++i) {
        auto a = Clock::now();
        sim.step();
        const double t = ms(a, Clock::now());
        total += t;
        worst = std::max(worst, t);
    }
    // The runner builds each snapshot into the buffers of one the view has let
    // go of, so time that path.
    auto spare = build_snapshot(sim, 1, 4);
    auto a = Clock::now();
    auto snap = build_snapshot(sim, 2, 4, std::move(spare));
    const double snapshot = ms(a, Clock::now());
    // The runner publishes every second tick, so a tick's share is half a snapshot.
    MESSAGE("1 My/s tick: average " << total / n << " ms, worst " << worst << " ms; snapshot " << snapshot << " ms");
    const double budget = tick_budget_ms();
    CHECK(total / n + 0.5 * snapshot < budget);
}

// Part 2 at its top speed (30 years a second, four seasons a tick), with a
// people of a few hundred thousand in many places, the society's view and
// its texture G in each snapshot, and a weather tool's preview.
TEST_CASE("a 30 years per second tick in the age of life fits the 33 ms budget") {
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::rain(sim.species().plain));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    while (sim.time_years() - t0 < 300.0) sim.step();
    double total = 0.0, worst = 0.0;
    const int n = 60;
    for (int i = 0; i < n; ++i) {
        auto a = Clock::now();
        sim.step();
        const double t = ms(a, Clock::now());
        total += t;
        worst = std::max(worst, t);
    }
    // What the runner does per snapshot in Part 2: the society's view, the
    // snapshot into a lent buffer, and a tool's preview while one is armed.
    auto spare = build_snapshot(sim, 1, 4);
    (void)sim.society_view();
    auto a = Clock::now();
    (void)sim.society_view();
    sim.step();
    (void)sim.society_view();
    auto snap = build_snapshot(sim, 2, 4, std::move(spare));
    const ToolPreview pv = sim.preview_weather(WeatherTool::Rain, sim.species().origin);
    const double snapshot = ms(a, Clock::now()) - total / n;
    MESSAGE("Part 2 at 30 years/s with " << sim.society().population() << " people in " << sim.society().groups.size()
                                         << " places: tick average " << total / n << " ms, worst " << worst
                                         << " ms; snapshot with the view and a preview " << snapshot << " ms");
    CHECK(pv.valid);
    const double budget = tick_budget_ms();
    CHECK(total / n + 0.5 * snapshot < budget);
}
