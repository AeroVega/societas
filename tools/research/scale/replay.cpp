#include "common.h"
#include "probe.h"

#include <chrono>
#include <cstring>

// MinGW x64 scalar operator new, driver thread only. Count traffic, not live bytes.
static thread_local uint64_t calls, bytes;
extern "C" void *__real__Znwy(size_t);
extern "C" void *__wrap__Znwy(size_t n) {
    ++calls;
    bytes += n;
    return __real__Znwy(n);
}

namespace probe {
bool slack = false;
bool indexed = false;
bool shadow = false;
Counts counts;
using Clock = std::chrono::steady_clock;
struct Row {
    const char *name = nullptr;
    double ms = 0;
    uint64_t calls = 0, bytes = 0;
};
Row rows[40];
Row *active = nullptr;
Clock::time_point since;

void phase(const char *name) {
    const auto now = Clock::now();
    if (active) {
        active->ms += std::chrono::duration<double, std::milli>(now - since).count();
        active->calls += calls;
        active->bytes += bytes;
    }
    since = now;
    bytes = calls = 0;
    active = nullptr;
    if (!name) return;
    for (auto &row : rows) {
        if (!row.name) row.name = name;
        if (std::strcmp(row.name, name) == 0) {
            active = &row;
            return;
        }
    }
    std::abort();
}
}  // namespace probe

int main(int argc, char **argv) {
    if (argc != 5) {
        std::fprintf(stderr, "usage: scale_replay save baseline|slack|trace|indexed|shadow years new-end-save\n");
        return 2;
    }
    const std::string mode = argv[2];
    probe::slack = mode == "slack";
    probe::indexed = mode == "indexed";
    probe::shadow = mode == "shadow";
    if (!probe::slack && !probe::indexed && !probe::shadow && mode != "baseline" && mode != "trace") return 2;
    char *end;
    const long years = std::strtol(argv[3], &end, 10);
    if (*end || end == argv[3] || years < 0 || years > 100) return 2;
    set_parallel_threads(2);
    const auto worn = read_bytes("game/assets/terrain/worn_land.bin");
    if (!WornLand::use(worn.data(), worn.size())) return 3;
    Simulation sim;
    std::string error;
    {
        const auto data = read_bytes(argv[1]);
        if (!sim.load(data.data(), data.size(), error) || !sim.locked() ||
            sim.grid().level() != 8 || !sim.society().dawn.rules.ecology) {
            std::fprintf(stderr, "expected a Level 8 refined checkpoint: %s\n", error.c_str());
            return 3;
        }
    }
    const auto &s = sim.society();
    if (mode == "trace") {
        sim.trace_dawn();
        sim.society_world_mut().measure_food = true;
        sim.society_world_mut().mobility.on = true;
    }
    const double first = sim.era_years();
    std::printf("mode %s years %ld groups %zu pop %.0f start %016llx\n", argv[2], years, s.groups.size(), s.population(),
                static_cast<unsigned long long>(sim.state_hash()));
    std::printf("group %zu economy %zu ledger %zu flow %zu culture %zu life %zu look %zu season %zu\n",
                sizeof(Group), sizeof(GroupEconomy), sizeof(GoodsLedger), sizeof(TownFlow), sizeof(GroupCulture),
                sizeof(dawn::Life), sizeof(dawn::Look), sizeof(dawn::Season));
    const double t = cpu();
    probe::phase("other");
    while (sim.era_years() - first < years - 1e-6) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        const double before = sim.era_years();
        sim.step();
        if (sim.era_years() <= before) return 3;
    }
    probe::phase(nullptr);
    const double elapsed = cpu() - t;
    const double rss = peak();
    std::printf("cpu_s %.6f peak_mib %.2f groups %zu pop %.0f end %016llx looks %zu seasons %zu\n",
                elapsed, rss, s.groups.size(), s.population(), static_cast<unsigned long long>(sim.state_hash()),
                s.dawn.looks.size(), s.dawn.seasons.size());
    std::puts("phase wall_ms allocations requested_bytes");
    for (const auto &r : probe::rows)
        if (r.name) std::printf("%s %.4f %llu %llu\n", r.name, r.ms, r.calls, r.bytes);
    if (probe::shadow) {
        const auto &c = probe::counts;
        std::printf("looks %d failed %d smaller %d both %d willing %d distant %d sea %d\n",
                    c.looks, c.failed, c.smaller, c.both, c.willing, c.distant, c.sea);
    }
    return write_new(argv[4], sim.save()) ? 0 : 4;
}
