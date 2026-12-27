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
    REQUIRE(sim.locked());
    // Reproduce the old camera-dependent workload separately from the full
    // simulation. Both use the same seed, saved state, commands and elapsed years.
    if (const char *view = std::getenv("SOCIETAS_COST_VIEW")) {
        const std::string mode(view);
        REQUIRE((mode == "home" || mode == "away" || mode == "orbit"));
        const Vec3 home = sim.society_world().home();
        sim.set_diagnostic_aggregate_view(mode == "away" ? home * -1.0 : home, mode == "orbit" ? 1.0 : 0.0);
    }
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.era_years();
    std::printf("loaded: %zu groups, %.0f people\n", sim.society().groups.size(), sim.society().population());
    const auto a = std::chrono::steady_clock::now();
    while (sim.era_years() - t0 < years) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
    }
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count();
    const double elapsed = sim.era_years() - t0;
    const auto &soc = sim.society();
    const auto merged = std::count_if(soc.groups.begin(), soc.groups.end(), [](const Group &g) { return g.merged; });
    std::printf("COST years=%.9f ms=%.4f groups=%zu people=%.6f merged=%zu records=%zu annals=%zu state=%llu\n",
                elapsed, s * 1000.0, soc.groups.size(), soc.population(), static_cast<size_t>(merged), soc.record.size(),
                soc.annals.size(), static_cast<unsigned long long>(sim.state_hash()));
    if (const char *out = std::getenv("SOCIETAS_COST_OUT")) {
        const auto end = sim.save();
        std::ofstream file(out, std::ios::binary);
        file.write(reinterpret_cast<const char *>(end.data()), static_cast<std::streamsize>(end.size()));
        file.close();
        REQUIRE(file.good());
    }
    std::printf("ran %.0f years in %.1f s: %.2f simulated years a second, %.0f ms a year; now %zu groups, %.0f people\n", years, s,
                elapsed / s, 1000.0 * s / elapsed, sim.society().groups.size(), sim.society().population());
}

#ifdef _WIN32
#include <windows.h>

#include <atomic>
#include <thread>

namespace {

// A sampling profiler for the thread that made it: about every 0.7 ms it
// suspends the thread and walks its stack with the x64 unwind tables. Nothing
// may allocate while the thread is suspended (it may hold the heap's lock).
class StackSampler {
public:
    StackSampler() {
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &target_, 0, FALSE, DUPLICATE_SAME_ACCESS);
        thread_ = std::thread([this] { run(); });
    }
    ~StackSampler() {
        stop();
        CloseHandle(target_);
    }
    void stop() {
        stop_ = true;
        if (thread_.joinable()) thread_.join();
    }
    // One line per sample, innermost frame first; the first line gives the module's base address.
    void write(const char *path) const {
        FILE *f = std::fopen(path, "w");
        if (!f) return;
        std::fprintf(f, "base %llx\n", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr))));
        for (const std::vector<uint64_t> &st : stacks_) {
            for (const uint64_t pc : st) std::fprintf(f, "%llx ", static_cast<unsigned long long>(pc));
            std::fprintf(f, "\n");
        }
        std::fclose(f);
    }
    size_t samples() const { return stacks_.size(); }

private:
    void run() {
        uint64_t frames[96];
        while (!stop_.load()) {
            int n = 0;
            if (SuspendThread(target_) != static_cast<DWORD>(-1)) {
                CONTEXT c{};
                c.ContextFlags = CONTEXT_FULL;
                if (GetThreadContext(target_, &c)) {
                    while (n < 96 && c.Rip) {
                        frames[n++] = c.Rip;
                        DWORD64 image = 0;
                        PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(c.Rip, &image, nullptr);
                        if (!fn) {  // a leaf: the return address is on top of the stack
                            c.Rip = *reinterpret_cast<DWORD64 *>(c.Rsp);
                            c.Rsp += 8;
                            continue;
                        }
                        void *handler = nullptr;
                        DWORD64 frame = 0;
                        RtlVirtualUnwind(UNW_FLAG_NHANDLER, image, c.Rip, fn, &c, &handler, &frame, nullptr);
                    }
                }
                ResumeThread(target_);
            }
            if (n > 0) stacks_.emplace_back(frames, frames + n);
            const auto until = std::chrono::steady_clock::now() + std::chrono::microseconds(700);
            while (std::chrono::steady_clock::now() < until) {
            }
        }
    }
    HANDLE target_ = nullptr;
    std::atomic<bool> stop_{false};
    std::vector<std::vector<uint64_t>> stacks_;
    std::thread thread_;
};

}  // namespace

// Where a saved world's simulated years go: SOCIETAS_LOAD (a save), SOCIETAS_YEARS
// (default 20). Prints the tick and the running snapshot's cost through the
// runner, then samples the society's step and writes build/samples.txt for
// tools/profile-samples.py. The default test binary is stripped: link an
// unstripped copy of the same objects to name the functions (see that script).
TEST_CASE("where a saved world's years go (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("SOCIETAS_LOAD");
    REQUIRE(path);
    std::ifstream in(path, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    REQUIRE(!bytes.empty());
    const double years = std::getenv("SOCIETAS_YEARS") ? std::atof(std::getenv("SOCIETAS_YEARS")) : 20.0;
    // Only the stack-sampled simulation below can opt into historical aggregates.
    // The runner always measures the current game, with every region in full.
    // SOCIETAS_VIEW: "home" (the homeland) or "lat,lon" in degrees: the camera's view, so
    // regions far from it are aggregates (sim/aggregates.h). Unset: every region in full.
    const char *view_text = std::getenv("SOCIETAS_VIEW");
    // SOCIETAS_REACH: how far the screen reaches over the ground from the view, in km (default 0, a close view).
    const double reach_km = std::getenv("SOCIETAS_REACH") ? std::atof(std::getenv("SOCIETAS_REACH")) : 0.0;
    auto view_of = [&](const Simulation &at) {
        if (std::string(view_text) == "home") return at.society_world().home();
        double lat = 0.0, lon = 0.0;
        std::sscanf(view_text, "%lf,%lf", &lat, &lon);
        lat *= kDegToRad;
        lon *= kDegToRad;
        // As the game gives them (pace_check.gd), in the sim's axes (sim_internal.h's to_core).
        return Vec3{std::cos(lat) * std::sin(lon), -std::cos(lat) * std::cos(lon), std::sin(lat)};
    };
    {
        // A tick at 30 years a second and the snapshot published after it, as the game's sim thread runs them.
        SimRunner runner;
        runner.load(bytes);
        runner.run_ticks_now(0);
        REQUIRE(runner.latest()->message.empty());
        runner.push(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        runner.push(Command::set_speed(society::kLastSpeedIndex));
        runner.push(Command::set_paused(false));
        runner.run_ticks_now(0);
        double total = 0.0, publish = 0.0;
        const int n = 10;
        for (int i = 0; i < n; ++i) {
            const auto a = std::chrono::steady_clock::now();
            runner.run_ticks_now(1);
            total += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
            publish += runner.latest()->publish_ms;
        }
        std::printf("a tick and its snapshot: %.1f ms, of which the snapshot %.1f ms (mean of %d)\n", total / n, publish / n, n);
    }
    Simulation sim;
    std::string error;
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    if (view_text) sim.set_diagnostic_aggregate_view(view_of(sim), reach_km / sim.society_world().radius_km());
    const double t0 = sim.era_years();
    const auto start = std::chrono::steady_clock::now();
    StackSampler sampler;
    while (sim.era_years() - t0 < years) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    sampler.stop();
    sampler.write("build/samples.txt");
    size_t merged = 0;
    for (const Group &g : sim.society().groups) merged += g.merged;
    std::printf("%.0f years: %.1f ms a year, %zu villages at the end (%zu in aggregate regions); %zu stack samples in build/samples.txt\n",
                years, ms / years, sim.society().groups.size(), merged, sampler.samples());
}
#endif
