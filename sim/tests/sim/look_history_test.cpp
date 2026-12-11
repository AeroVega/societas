// Peoples You Can Tell Apart: the scripted history the audit and the
// before/after captures use. The default planet from the start of Part 2,
// watching (no player commands), saved paused at a few years. Run by
// tools/peoples-apart.ps1; skipped by default like the other writers.
//   build/sim_tests -tc="peoples you can tell apart: write*" --no-skip
//   LOOK_SEEDS=1,2,3 build/sim_tests -tc="peoples you can tell apart: survey*" --no-skip   (choose a world)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

// The chosen world: seed 22 (the default world, seed 1, never parts into peoples at aac0ad8: its known land holds one);
// see docs/sprints/peoples-you-can-tell-apart/audit.md.
constexpr uint64_t kLookSeed = 22;
constexpr double kLookYears[] = {600.0, 900.0, 1100.0};

void start_watching(Simulation &sim, uint64_t seed) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));

}

void print_peoples(const Simulation &sim, double year) {
    const Society &s = sim.society();
    std::printf("== year %.0f: %zu peoples, %zu groups, %zu contacts\n", year, s.peoples.size(), s.groups.size(), s.contacts.size());
    for (const People &p : s.peoples) {
        std::printf("  people %d parent %d founded y%.0f groups %d pop %.0f way %s", p.id, p.parent, p.founded_years, p.groups,
                    p.population, life_way_name(p.way));
        int32_t biggest = -1;
        for (const Group &g : s.groups)
            if (g.people == p.id && (biggest < 0 || g.population > s.groups[biggest].population)) biggest = static_cast<int32_t>(&g - s.groups.data());
        if (biggest >= 0) {
            const Group &g = s.groups[biggest];
            const Vec3 &c = sim.grid().center(g.cell);
            std::printf(" | biggest group %d pop %.0f at (%.3f %.3f %.3f)", g.id, g.population, c.x, c.y, c.z);
        }
        std::printf("\n    practices:");
        for (int k = 0; k < culture::kPractices; ++k)
            if (p.culture.practice_since[k] >= 0.0)
                std::printf(" %d(since y%.0f, from %d)", k, p.culture.practice_since[k], p.culture.learned_from[k]);
        std::printf("\n");
    }
    for (const Contact &c : s.contacts)
        std::printf("  contact %d-%d state %d current %d familiar %.2f carried_last %.1f cost %.1f met y%.0f war %d\n", c.a, c.b,
                    static_cast<int>(c.state), c.current ? 1 : 0, c.culture.familiar, c.carried_last, c.cost, c.met_years, c.war ? 1 : 0);
}

}  // namespace

// Choosing the world: prints each seed's peoples at the candidate years.
TEST_CASE("peoples you can tell apart: survey the worlds (diagnostic)" * doctest::skip()) {
    std::vector<uint64_t> seeds{1};
    if (const char *e = std::getenv("LOOK_SEEDS")) {
        seeds.clear();
        for (const char *p = e; *p;) {
            seeds.push_back(std::strtoull(p, nullptr, 10));
            while (*p && *p != ',') ++p;
            if (*p == ',') ++p;
        }
    }
    for (const uint64_t seed : seeds) {
        std::printf("##### seed %llu\n", static_cast<unsigned long long>(seed));
        Simulation sim;
        start_watching(sim, seed);
        const double t0 = sim.time_years();
        const double end = std::getenv("LOOK_END") ? std::atof(std::getenv("LOOK_END")) : 1000.0;
        double next = 100.0;
        size_t peoples = 0, contacts = 0;
        while (sim.time_years() - t0 < end) {
            sim.step();
            if (sim.paused()) sim.apply(Command::set_paused(false));
            const Society &s = sim.society();
            if (sim.time_years() - t0 >= next) {
                std::printf("  y%.0f: %zu peoples, %zu groups, %zu contacts\n", sim.time_years() - t0, s.peoples.size(), s.groups.size(),
                            s.contacts.size());
                next += 100.0;
            }
            if (s.peoples.size() != peoples || s.contacts.size() != contacts) {
                peoples = s.peoples.size();
                contacts = s.contacts.size();
                print_peoples(sim, sim.time_years() - t0);
            }
        }
    }
}

// The saves (tools/peoples-apart.ps1 runs this): build/peoples_apart_y<year>.societas, saved paused.
TEST_CASE("peoples you can tell apart: write the scripted history's saves (tool)" * doctest::skip()) {
    Simulation sim;
    start_watching(sim, kLookSeed);
    const double t0 = sim.time_years();
    size_t next = 0;
    while (next < std::size(kLookYears) && sim.time_years() - t0 < kLookYears[std::size(kLookYears) - 1] + 30.0) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
        if (sim.time_years() - t0 >= kLookYears[next]) {
            sim.apply(Command::set_paused(true));
            const std::vector<uint8_t> bytes = sim.save();
            sim.apply(Command::set_paused(false));
            const std::string path = "build/peoples_apart_y" + std::to_string(static_cast<int>(kLookYears[next])) + ".societas";
            FILE *fp = std::fopen(path.c_str(), "wb");
            REQUIRE(fp != nullptr);
            std::fwrite(bytes.data(), 1, bytes.size(), fp);
            std::fclose(fp);
            std::printf("y%.2f SAVED %s\n", sim.time_years() - t0, path.c_str());
            print_peoples(sim, sim.time_years() - t0);
            ++next;
        }
    }
    CHECK(next == std::size(kLookYears));
}
