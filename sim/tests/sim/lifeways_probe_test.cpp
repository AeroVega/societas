// A diagnostic, not a check (run with --no-skip): how a planet's peoples live, part and meet as
// centuries pass with no player. It only reads the society, so two builds can run it side by side.
//   PROBE_SEED=7 PROBE_YEARS=2000 build/sim_tests -tc="lifeways probe*" --no-skip
// Also PROBE_VIEW=far (the camera on the other side of the planet, so every region is aggregated)
// and PROBE_SAVE=build/name (writes name_y<year>.societas at each checkpoint).
// PROBE_LOAD=file.societas reports on a saved world instead.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

int env_int(const char *name, int fallback) {
    const char *v = std::getenv(name);
    return v ? std::atoi(v) : fallback;
}

void report(const Simulation &sim, double year, double seconds) {
    const Society &s = sim.society();
    const SocietyWorld &w = sim.society_world();
    double pop = 0.0, by_way[3] = {0.0, 0.0, 0.0};
    int villages = 0, bands = 0, nonfarm_villages = 0;
    double biggest_nonfarm = 0.0;
    std::map<int32_t, double> mass_pop;
    std::map<int32_t, std::set<int32_t>> mass_peoples;
    std::array<int, culture::kPractices> used{};
    std::array<int, culture::kPractices> known{};
    for (const Group &g : s.groups) {
        pop += g.population;
        by_way[static_cast<int>(g.way)] += g.population;
        if (g.survival.mobile())
            ++bands;
        else {
            ++villages;
            if (g.way != Way::Farming) {
                ++nonfarm_villages;
                biggest_nonfarm = std::max(biggest_nonfarm, g.population);
            }
        }
        const int32_t m = w.landmass(g.cell);
        mass_pop[m] += g.population;
        mass_peoples[m].insert(g.people);
        for (int p = 0; p < culture::kPractices; ++p) {
            used[static_cast<size_t>(p)] += g.culture.uses(p);
            known[static_cast<size_t>(p)] += g.culture.knows(p);
        }
    }
    int lands = 0;
    for (const auto &[m, n] : mass_pop) lands += n >= 100.0;
    int current = 0, oversea = 0, alive = 0;
    std::map<int, int> ways;
    for (const People &p : s.peoples)
        if (p.population > 0.0) {
            ++alive;
            ++ways[static_cast<int>(p.way)];
        }
    for (const Contact &c : s.contacts) {
        current += c.current;
        const Group *a = s.group(c.group_a), *b = s.group(c.group_b);
        oversea += c.current && a && b && w.landmass(a->cell) != w.landmass(b->cell);
    }
    int sailing = 0, voyages = 0;
    for (const People &p : s.peoples) {
        sailing += p.sail_since >= 0.0 && p.population > 0.0;
        voyages += p.voyages;
    }
    std::printf("y%5.0f  pop %9.0f  forage %4.1f%% farm %4.1f%% herd %4.1f%%  villages %4d (nonfarm %4d, biggest %6.0f) bands %4d\n",
                year, pop, 100.0 * by_way[0] / std::max(1.0, pop), 100.0 * by_way[1] / std::max(1.0, pop),
                100.0 * by_way[2] / std::max(1.0, pop), villages, nonfarm_villages, biggest_nonfarm, bands);
    std::printf("        peoples %d (lifeways", alive);
    for (const auto &[way, n] : ways) std::printf(" %s:%d", life_way_name(static_cast<LifeWay>(way)), n);
    std::printf(")  contacts %d current, %d over sea, %zu ever  lands peopled %d  sailing %d voyages %d  %.0f s\n", current, oversea,
                s.contacts.size(), lands, sailing, voyages, seconds);
    // Living without fields: how many people, and which villages have held on to it for centuries.
    const double now = s.season_start_years;
    double unfarmed = 0.0, old_pop = 0.0;
    int old500 = 0, old1000 = 0, sea = 0, reunions = 0;
    for (const Group &g : s.groups) {
        if (g.way != Way::Farming) unfarmed += g.population;
        if (!g.survival.mobile() && g.way != Way::Farming) {
            old500 += now - g.founded_years >= 500.0;
            old_pop += now - g.founded_years >= 500.0 ? g.population : 0.0;
            old1000 += now - g.founded_years >= 1000.0;
        }
    }
    for (const Contact &c : s.contacts) {
        sea += c.current && c.sea;
        reunions += c.reunions;
    }
    std::printf("        without fields %.2f%% of people; villages unfarmed 500y+ %d (%.0f people), 1000y+ %d; meetings by ship now %d; reunions %d\n",
                100.0 * unfarmed / std::max(1.0, pop), old500, old_pop, old1000, sea, reunions);
    // Who works the fields: farming places' people, less those on a specialty, at war or living by a craft.
    double farmers = 0.0, crafts = 0.0, exported = 0.0;
    for (const Group &g : s.groups) {
        if (g.way != Way::Farming) continue;
        const double made = g.econ.craft + craft_people(g);
        farmers += g.population * std::max(0.0, 1.0 - made - g.culture.war_hands);
        crafts += g.population * made;
        exported += g.population * g.econ.craft;
    }
    std::printf("        work the fields %.1f%% of all people; live by crafts and trade %.1f%% (export alone %.1f%%)\n",
                100.0 * farmers / std::max(1.0, pop), 100.0 * crafts / std::max(1.0, pop), 100.0 * exported / std::max(1.0, pop));
    std::printf("        used/known:");
    for (int p = 0; p < culture::kPractices; ++p)
        std::printf(" %s %d/%d;", culture::practice_short(p), used[static_cast<size_t>(p)], known[static_cast<size_t>(p)]);
    std::printf("\n");
    {
        const counting::Accounts &a = sim.society().accounts;
        std::printf("        loans %d (repaid %d, unpaid %d, put off %d); food lent %.0f, repaid %.0f, lost %.0f\n", a.made, a.repaid,
                    a.defaulted, a.put_off, a.food_lent, a.food_repaid, a.food_lost);
        int rule[culture::kLastPolity + 1] = {};
        for (const People &p : sim.society().peoples) {
            const bool lives = std::any_of(sim.society().groups.begin(), sim.society().groups.end(),
                                           [&](const Group &g) { return g.people == p.id && !g.survival.mobile(); });
            if (lives) ++rule[static_cast<int>(p.culture.polity)];
        }
        double keepers = 0.0, people = 0.0;
        for (const Group &g : sim.society().groups) {
            keepers += g.culture.keepers;
            people += g.population;
        }
        int forgotten = 0;
        for (const culture::Annal &an : sim.society().annals) forgotten += an.kind == culture::AnnalKind::Lost;
        std::printf("        rule: bands %d, councils %d, chiefs %d, leagues %d; keepers %.2f%% of people; crafts forgotten %d\n", rule[0],
                    rule[1], rule[2], rule[3], 100.0 * keepers / std::max(1.0, people), forgotten);
    }
    std::fflush(stdout);
}

}  // namespace

TEST_CASE("lifeways probe: how a planet's peoples live, part and meet (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = static_cast<uint64_t>(env_int("PROBE_SEED", 7));
    cfg.use_presets = true;
    std::string error;
    if (const char *path = std::getenv("PROBE_LOAD")) {
        std::vector<uint8_t> bytes;
        if (FILE *fp = std::fopen(path, "rb")) {
            for (int c; (c = std::fgetc(fp)) != EOF;) bytes.push_back(static_cast<uint8_t>(c));
            std::fclose(fp);
        }
        const bool ok = sim.load(bytes.data(), bytes.size(), error);
        if (!ok) std::printf("LOAD %s\n", error.c_str());
        REQUIRE(ok);
        const Society &s = sim.society();
        report(sim, s.record.empty() ? 0.0 : s.season_start_years - s.record.front().years, 0.0);
        return;
    }
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const char *view = std::getenv("PROBE_VIEW");
    if (view && std::string(view) == "far") sim.set_diagnostic_aggregate_view(sim.species().origin * -1.0, 0.0);
    const double years = env_int("PROBE_YEARS", 2000), every = env_int("PROBE_EVERY", 250);
    const double t0 = sim.era_years();
    double next = every;
    const auto began = std::chrono::steady_clock::now();
    std::set<int32_t> told;
    int32_t seen = 0;
    while (sim.era_years() - t0 < years) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
        for (const RecordEntry &e : sim.society().record)
            if (e.id >= seen) {
                seen = e.id + 1;
                if (e.kind == RecordKind::Contact || e.title.find("Voyagers find") != std::string::npos ||
                    e.title.find("sail out of sight") != std::string::npos)
                    std::printf("  y%5.0f %s | %s\n", e.years - (sim.society().record.empty() ? 0.0 : sim.society().record.front().years), e.title.c_str(), e.text.c_str());
            }
        const double age = sim.era_years() - t0;
        if (age >= next) {
            next += every;
            const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
            report(sim, age, seconds);
            if (const char *save = std::getenv("PROBE_SAVE")) {
                sim.apply(Command::set_paused(true));
                const std::vector<uint8_t> bytes = sim.save();
                sim.apply(Command::set_paused(false));
                const std::string path = std::string(save) + "_y" + std::to_string(static_cast<int>(age)) + ".societas";
                if (FILE *fp = std::fopen(path.c_str(), "wb")) {
                    std::fwrite(bytes.data(), 1, bytes.size(), fp);
                    std::fclose(fp);
                }
            }
        }
    }
}
