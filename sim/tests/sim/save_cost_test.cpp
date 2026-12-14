// What a saved world costs to run and to show: simulated years a second from a
// save, and the snapshot's publish time (diagnostic, run with --no-skip; it
// uses only long-standing interfaces so a base build can run it too).
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/sim_runner.h"
#include "societas/sim/simulation.h"

using namespace societas;

// SOCIETAS_LOAD (a save), SOCIETAS_YEARS (default 100), SOCIETAS_SNAPSHOTS (default 20).
TEST_CASE("cost of a saved world (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("SOCIETAS_LOAD");
    REQUIRE(path);
    std::ifstream in(path, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    REQUIRE(!bytes.empty());
    const double years = std::getenv("SOCIETAS_YEARS") ? std::atof(std::getenv("SOCIETAS_YEARS")) : 100.0;
    const int shots = std::getenv("SOCIETAS_SNAPSHOTS") ? std::atoi(std::getenv("SOCIETAS_SNAPSHOTS")) : 20;
    {
        SimRunner runner;
        runner.load(bytes);
        runner.run_ticks_now(0);
        REQUIRE(runner.latest()->message.empty());
        std::vector<double> ms;
        for (int i = 0; i < shots; ++i) {
            const auto a = std::chrono::steady_clock::now();
            runner.run_ticks_now(0);
            ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count());
        }
        std::sort(ms.begin(), ms.end());
        std::printf("snapshot: median %.2f ms, min %.2f, max %.2f over %d (publish_ms of the last %.2f)\n", ms[ms.size() / 2],
                    ms.front(), ms.back(), shots, runner.latest()->publish_ms);
    }
    Simulation sim;
    std::string error;
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    std::printf("loaded: %zu groups, %.0f people\n", sim.society().groups.size(), sim.society().population());
    const auto a = std::chrono::steady_clock::now();
    while (sim.time_years() - t0 < years) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
    }
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count();
    std::printf("ran %.0f years in %.1f s: %.2f simulated years a second, %.0f ms a year; now %zu groups, %.0f people\n", years, s,
                years / s, 1000.0 * s / years, sim.society().groups.size(), sim.society().population());
}
