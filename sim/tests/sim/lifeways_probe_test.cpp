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
    // Phase 7: how big places are, what water they have, what turns their wheels and what sickness has done.
    {
        const Society &so = sim.society();
        std::vector<double> sizes;
        double river = 0.0, short_of = 0.0, foul = 0.0, mill_w = 0.0, mill_a = 0.0, hot = 0.0, lifted = 0.0, pumped = 0.0, timber = 0.0;
        int shut = 0;
        SocietyWorld &world = const_cast<SocietyWorld &>(w);
        std::vector<double> naturals, winds, flows;
        for (const Group &g : so.groups) {
            if (g.survival.mobile()) continue;
            sizes.push_back(g.population);
            river += world.land(g.cell).river;
            short_of += g.civics.supply < 0.9f;
            foul += g.civics.clean < 0.7f;
            mill_w += g.civics.drive == civic::Power::Water && g.civics.power >= 0.15f;
            mill_a += g.civics.drive == civic::Power::Wind && g.civics.power >= 0.15f;
            hot += g.civics.heat >= 0.15f;
            lifted += g.civics.lift >= 0.15f;
            pumped += g.civics.pump >= 0.15f;
            shut += civic::gates_shut(g, so.season_start_years);
            naturals.push_back(civic::natural_water(world, g));
            winds.push_back(civic::wind_power(world, g));
            if (world.land(g.cell).river) flows.push_back(civic::stream_power(world, g));
            timber += g.population > 0.0 ? g.econ.stock[economy::kTimber] / g.population : 0.0;
        }
        const auto at = [](std::vector<double> &v, double q) {
            if (v.empty()) return 0.0;
            std::sort(v.begin(), v.end());
            return v[static_cast<size_t>(q * static_cast<double>(v.size() - 1))];
        };
        const double n = std::max<size_t>(1, sizes.size());
        std::printf("        towns: size p10 %.0f p50 %.0f p90 %.0f max %.0f; water p10 %.0f p50 %.0f; on rivers %.0f%%; wind p50 %.2f p90 %.2f; stream p50 %.2f; timber held p50 %.2f\n",
                    at(sizes, 0.1), at(sizes, 0.5), at(sizes, 0.9), at(sizes, 1.0), at(naturals, 0.1), at(naturals, 0.5), 100.0 * river / n,
                    at(winds, 0.5), at(winds, 0.9), at(flows, 0.5), timber / n);
        int big[civic::kSicknesses] = {}, places[civic::kSicknesses] = {};
        for (const civic::Epidemic &o : so.civics.outbreaks) {
            ++big[o.kind];
            places[o.kind] = std::max(places[o.kind], o.places);
        }
        std::printf("        civics: short %.1f%% foul %.1f%% watermills %.1f%% windmills %.1f%% furnaces %.0f lifts %.0f pumps %.0f shut %d; flux %d (dead %.0f, widest %d), fever %d (dead %.0f, widest %d), filth dead %.0f\n",
                    100.0 * short_of / n, 100.0 * foul / n, 100.0 * mill_w / n, 100.0 * mill_a / n, hot, lifted, pumped, shut, big[0],
                    so.civics.dead[0], places[0], big[1], so.civics.dead[1], places[1], so.civics.fouled);
    }
    if (std::getenv("PROBE_INDUSTRY")) {  // workshops, engines, lines and who buys from whom
        const Society &so = sim.society();
        int open = 0, working = 0, idle[7] = {}, engines = 0, fleets = 0, iron_way = 0, cloth_way = 0, drive[4] = {}, running = 0, iron_used = 0;
        double made = 0.0, hands = 0.0, pop = 0.0, coal = 0.0;
        for (const Group &g : so.groups) {
            pop += g.population;
            iron_used += g.culture.uses(culture::kIronWork);
            coal += g.econ.last->used[economy::kCoal];
            if (g.works.engines > 0.0f) ++engines;
            if (g.works.fleet > 0.0f) ++fleets;
            if (!g.works.open()) continue;
            ++open;
            working += g.works.made_last > 0.0f;
            ++idle[static_cast<int>(g.works.idle)];
            ++drive[static_cast<int>(g.works.drive)];
            (g.works.recipe == industry::Recipe::Iron ? iron_way : cloth_way) += 1;
            made += g.works.made_last;
            hands += g.works.hands;
        }
        double line_cells = 0.0, line_load = 0.0;
        for (const industry::Rail &r : so.industry.rails) {
            running += r.running;
            line_cells += r.cells;
            line_load += r.carried_last;
        }
        double ware_routes = 0.0, ware_arrived = 0.0, iron_arrived = 0.0;
        for (const Route &r : so.routes) {
            if (r.arrived_last <= 0.0) continue;
            if (r.good == economy::kWares) ware_routes += 1.0, ware_arrived += r.arrived_last;
            if (r.good == economy::kIron) iron_arrived += r.arrived_last;
        }
        std::printf("        industry: pop %.0f villages %zu ironworking %d | workshops %d (%d made; iron %d cloth %d; hand/water/wind/steam %d/%d/%d/%d; "
                    "idle work/material/fuel/hands/demand/upkeep %d/%d/%d/%d/%d/%d) hands %.0f made %.0f\n",
                    pop, so.groups.size(), iron_used, open, working, iron_way, cloth_way, drive[0], drive[1], drive[2], drive[3], idle[0], idle[1],
                    idle[2], idle[3], idle[4], idle[5], hands, made);
        std::printf("        engines %d fleets %d lines %zu (%d running, %.0f cells, %.0f carried) ware routes %.0f carrying %.0f, iron carried %.0f, "
                    "coal used %.0f, all wares %.0f\n",
                    engines, fleets, so.industry.rails.size(), running, line_cells, line_load, ware_routes, ware_arrived, iron_arrived, coal,
                    so.industry.wares_made);
    }
    if (std::getenv("PROBE_CIVIC")) {  // example villages for captures and playtests, by id
        const Society &so = sim.society();
        const auto show = [&](const char *what, auto fits) {
            std::vector<const Group *> at;
            for (const Group &g : so.groups)
                if (!g.survival.mobile() && fits(g)) at.push_back(&g);
            std::sort(at.begin(), at.end(), [](const Group *a, const Group *b) { return a->population > b->population; });
            std::printf("        %s (%zu):", what, at.size());
            for (size_t i = 0; i < at.size() && i < 4; ++i)
                std::printf(" #%d %s %.0f (water %.2f clean %.2f)", at[i]->id, (at[i]->name.empty() ? at[i]->place : at[i]->name).c_str(),
                            at[i]->population, at[i]->civics.supply, at[i]->civics.clean);
            std::printf("\n");
        };
        // By climate and water at hand: who lives on dry ground, how big, and how watered.
        const char *bins[4] = {"rain <250", "250-500", "500-800", ">800"};
        for (int off = 0; off < 2; ++off)
            for (int b = 0; b < 4; ++b) {
                std::vector<double> pops;
                double supply = 0.0, temp = 0.0;
                int known = 0, used = 0;
                for (const Group &g : so.groups) {
                    if (g.survival.mobile()) continue;
                    const LandYield &y = const_cast<SocietyWorld &>(w).land(g.cell);
                    const int rb = y.rain_mm < 250 ? 0 : y.rain_mm < 500 ? 1 : y.rain_mm < 800 ? 2 : 3;
                    if (rb != b || (y.river || y.lake_shore) != (off == 0)) continue;
                    pops.push_back(g.population);
                    supply += g.civics.supply;
                    temp += y.temp_c;
                    known += g.culture.knows(culture::kWells);
                    used += g.culture.uses(culture::kWells);
                }
                if (pops.empty()) continue;
                std::sort(pops.begin(), pops.end());
                const double n = static_cast<double>(pops.size());
                std::printf("        %s %-9s villages %5zu p50 %6.0f p90 %6.0f max %6.0f supply %.2f temp %.1f wells %d/%d\n",
                            off == 0 ? "by water" : "dry foot", bins[b], pops.size(), pops[pops.size() / 2],
                            pops[pops.size() * 9 / 10], pops.back(), supply / n, temp / n, used, known);
            }
        show("water mill turning", [](const Group &g) { return g.civics.drive == civic::Power::Water && g.civics.power > 0.4f; });
        show("windmill turning", [](const Group &g) { return g.civics.drive == civic::Power::Wind && g.civics.power > 0.4f; });
        show("mill idle", [](const Group &g) { return g.civics.drive != civic::Power::None && g.civics.power < 0.15f; });
        show("short of water", [](const Group &g) { return g.civics.supply < 0.8f; });
        show("foul water", [](const Group &g) { return g.civics.clean < 0.6f; });
        show("wells and short no more", [](const Group &g) { return g.civics.wells_for > 500.0f && g.civics.supply > 0.95f; });
        show("sick this year", [](const Group &g) { return g.civics.sick > 0.05f; });
    }
    if (std::getenv("PROBE_CHAIN")) {
        int shown = 0;
        for (const counting::Debt &d : sim.society().accounts.debts) {
            if (d.state != counting::DebtState::Owing || shown >= 6) continue;
            const Group *from = nullptr, *to = nullptr;
            for (const Group &g : sim.society().groups) {
                if (g.id == d.creditor) from = &g;
                if (g.id == d.debtor) to = &g;
            }
            if (!from || !to) continue;
            ++shown;
            std::printf("        owing: #%d (%s, keepers %.0f, people %d) owes #%d (%s) food for %.0f\n", to->id,
                        (to->name.empty() ? to->place : to->name).c_str(), to->culture.keepers, to->people, from->id,
                        (from->name.empty() ? from->place : from->name).c_str(), 4.0 * d.owed);
        }
        // How each of Phase 6's practices was found and passed on: the permanent annals.
        const Society &so = sim.society();
        const double began = so.record.empty() ? 0.0 : so.record.front().years;
        const auto place = [&](int32_t group, int32_t cell) {
            for (const Group &g : so.groups)
                if (g.id == group) return (g.name.empty() ? g.place : g.name) + " #" + std::to_string(g.id);
            return std::string("cell ") + std::to_string(cell);
        };
        for (int p = culture::kTallies; p < culture::kPractices; ++p) {
            int by[culture::kLastAnnalKind + 1] = {};
            const culture::Annal *first = nullptr, *learned = nullptr, *refused = nullptr;
            for (const culture::Annal &a : so.annals) {
                if (a.practice != p) continue;
                ++by[static_cast<int>(a.kind)];
                if (a.kind == culture::AnnalKind::WorkedOut && !first) first = &a;
                if (a.kind == culture::AnnalKind::Learned && !learned) learned = &a;
                if (a.kind == culture::AnnalKind::Refused && !refused) refused = &a;
            }
            std::printf("        %-20s worked out %3d, learned %3d, carried %3d, lapsed %3d, refused %3d, forgotten %3d",
                        culture::practice_short(p), by[0], by[1], by[2], by[3], by[4], by[5]);
            if (first)
                std::printf("; first y%.0f at %s: %s", first->years - began, place(first->group, first->cell).c_str(),
                            culture::route_by(p, first->route));
            if (learned)
                std::printf("; first taught y%.0f to %s from %s", learned->years - began, place(learned->group, learned->cell).c_str(),
                            place(-1, learned->from_cell).c_str());
            if (refused)
                std::printf("; first refusal y%.0f at %s: %s", refused->years - began, place(refused->group, refused->cell).c_str(),
                            culture::why_not(p, refused->route).c_str());
            std::printf("\n");
        }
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
        // A playtest save that opens without asking for the people's name.
        if (const char *save = std::getenv("PROBE_SAVE")) {
            sim.apply(Command::name_species("Orunu"));
            const std::vector<uint8_t> out = sim.save();
            if (FILE *fp = std::fopen(save, "wb")) {
                std::fwrite(out.data(), 1, out.size(), fp);
                std::fclose(fp);
            }
        }
        if (!std::getenv("PROBE_CONTINUE")) return;
    } else {
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::of(CommandType::Commit));
    }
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
