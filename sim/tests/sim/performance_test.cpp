// Times the layers on the default Earth-sized planet (level 8 display grid,
// level 6 climate grid). Prints numbers for the report; only sanity-checks them.
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>

#include "doctest/doctest.h"
#include "societas/hydrology/drainage.h"
#include "societas/sim/sim_runner.h"
#include "societas/util/parallel.h"
#include "timing.h"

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

// tools/native-tests.ps1 runs this suite on its own, after the tests it runs side by side.
TEST_SUITE_BEGIN("timed");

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
    const OthersLoad others;
    auto a = Clock::now();
    apply_brush(*g, 6371.0, e, s);
    const double t = ms(a, Clock::now());
    MESSAGE("3000 km smooth stroke at level 8: " << t << " ms");
    check_time("a 3,000 km smooth stroke", t, 1500.0, others);
}

// The budget (technical design: 33 ms a tick at 30 Hz, a snapshot every second
// tick) is tick + half a snapshot. Each is timed on its own, over many samples
// (sprint 12: the snapshot was one noisy sample), and the strict 33 ms result is
// printed whatever budget the check uses (50 ms locally, 120 ms on CI, unless
// SOCIETAS_STRICT_PERF=1).
namespace {
struct BudgetRun {
    double tick = 0.0, tick_worst = 0.0, snapshot = 0.0, snapshot_worst = 0.0;
    OthersLoad others;  // from the first tick on
};

// `n` ticks; after every second one, a snapshot into the buffers of one the
// runner would lend (the one before), plus `extra` (the view, a preview).
template <typename Extra>
BudgetRun time_budget(Simulation &sim, int n, Extra extra) {
    BudgetRun r;
    Simulation::LayerTimes lt;
    // The runner's own thread count (the worker pool's size).
    const int threads = parallel_threads();
    std::shared_ptr<Snapshot> spare = build_snapshot(sim, 1, threads);
    r.others = OthersLoad();
    int snaps = 0;
    for (int i = 0; i < n; ++i) {
        auto a = Clock::now();
        sim.step();
        const double t = ms(a, Clock::now());
        r.tick += t;
        r.tick_worst = std::max(r.tick_worst, t);
        const auto &l = sim.last_layer_times();
        lt.climate_ms += l.climate_ms / n;
        lt.atmosphere_ms += l.atmosphere_ms / n;
        lt.terrain_ms += l.terrain_ms / n;
        lt.fate_ms += l.fate_ms / n;
        lt.life_ms += l.life_ms / n;
        lt.aerosol_ms += l.aerosol_ms / n;
        lt.society_ms += l.society_ms / n;
        if (i % 2 == 1) {
            auto b = Clock::now();
            extra();
            auto snap = build_snapshot(sim, static_cast<uint64_t>(i + 2), threads, std::move(spare));
            const double u = ms(b, Clock::now());
            r.snapshot += u;
            r.snapshot_worst = std::max(r.snapshot_worst, u);
            ++snaps;
            spare = std::move(snap);
        }
    }
    r.tick /= n;
    r.snapshot /= std::max(1, snaps);
    MESSAGE("layers: climate " << lt.climate_ms << ", atmosphere " << lt.atmosphere_ms << ", terrain " << lt.terrain_ms
                               << ", fate " << lt.fate_ms << ", life " << lt.life_ms << ", aerosols " << lt.aerosol_ms
                               << ", society " << lt.society_ms << " ms");
    return r;
}

void report(const char *what, const BudgetRun &r) {
    const double total = r.tick + 0.5 * r.snapshot;
    MESSAGE(std::string(what) << ": tick " << r.tick << " ms (worst " << r.tick_worst << "), snapshot " << r.snapshot
                 << " ms (worst " << r.snapshot_worst << "); tick + half a snapshot " << total
                 << " ms; strict 33 ms: " << (total < 33.0 ? "pass" : "MISS"));
}
}  // namespace

TEST_CASE("a 1 million year per second tick fits the 33 ms budget") {
    WorldConfig cfg;
    cfg.seed = 1;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_speed(10));
    for (int i = 0; i < 3; ++i) sim.step();  // first annual ticks warm the caches
    const BudgetRun r = time_budget(sim, 40, [] {});
    report("1 My/s", r);
    check_time("1 My/s", r.tick + 0.5 * r.snapshot, tick_budget_ms(), r.others);
}

namespace {
// Part 2 on the default world, 300 years in: a people of a few hundred
// thousand in many places, after a rain.
void start_part2(Simulation &sim) {
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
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
}
}  // namespace

// Part 2 at its top speed (30 years a second, four seasons a tick), with the
// society's view and its textures in each snapshot and a weather tool's preview.
TEST_CASE("a 30 years per second tick in the age of life fits the 33 ms budget") {
    Simulation sim;
    start_part2(sim);
    const Vec3 at = sim.species().origin;
    ToolPreview pv;
    const BudgetRun r = time_budget(sim, 60, [&] {
        (void)sim.society_view();
        pv = sim.preview_weather(WeatherTool::Rain, at);
    });
    MESSAGE("Part 2 with " << sim.society().population() << " people in " << sim.society().groups.size() << " places");
    report("Part 2 at 30 years/s", r);
    CHECK(pv.valid);
    check_time("Part 2 at 30 years/s", r.tick + 0.5 * r.snapshot, tick_budget_ms(), r.others);
}

// Sprint 12: Part 2 at its default speed (a year a second), where the frozen
// climate's seasons change the textures most snapshots.
TEST_CASE("a year per second tick in the age of life fits the 33 ms budget") {
    Simulation sim;
    start_part2(sim);
    sim.apply(Command::set_speed(society::kDefaultSpeed));
    const Vec3 at = sim.species().origin;
    const BudgetRun r = time_budget(sim, 60, [&] {
        (void)sim.society_view();
        (void)sim.preview_weather(WeatherTool::Rain, at);
    });
    report("Part 2 at 1 year/s", r);
    check_time("Part 2 at 1 year/s", r.tick + 0.5 * r.snapshot, tick_budget_ms(), r.others);
}

// Sprint 12 (review section 4): the whole planet's drainage at level 8, what
// moving a river or reshaping land rebuilds.
TEST_CASE("the drainage of a level 8 planet") {
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    FineClimate f;
    sim.climate().downscale(sim.elevation(), sim.params().ocean_level_m, f, 4);
    double total = 0.0;
    const int n = 3;
    Drainage d;
    const OthersLoad others;
    for (int i = 0; i < n; ++i) {
        auto a = Clock::now();
        d = build_drainage(sim.grid(), sim.elevation(), sim.params().ocean_level_m, f.annual_temperature_c,
                           f.annual_precipitation_mm, sim.params().radius_km);
        total += ms(a, Clock::now());
    }
    MESSAGE("build_drainage at level " << sim.grid().level() << " (" << sim.grid().cell_count()
                                         << " cells): " << total / n << " ms");
    check_time("build_drainage", total / n, 2000.0, others);
}

TEST_SUITE_END();
