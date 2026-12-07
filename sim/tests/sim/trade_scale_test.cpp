// Sprint 11 diagnostics on the default world (seed 1): what each village's
// land could make, and where a crossing by sea would be shorter than the way
// round by land, at the map's real scale.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

void default_world(Simulation &sim) {
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
}

void run_to(Simulation &sim, double t0, double year) {
    while (sim.time_years() - t0 < year) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
    }
}

}  // namespace

TEST_CASE("sprint 11: coasts and water crossings on the default world (diagnostic)" * doctest::skip()) {
    Simulation sim;
    default_world(sim);
    const double t0 = sim.time_years();
    for (const double year : {150.0, 300.0, 500.0}) {
        run_to(sim, t0, year);
        SocietyWorld &w = sim.society_world_mut();
        const Society &s = sim.society();
        const HexGrid &g = w.grid();
        std::printf("\n== year %.0f: %zu villages, %zu peoples, %zu contacts, known %.0f km\n", year, s.groups.size(),
                    s.peoples.size(), s.contacts.size(), s.known_km);
        int coastal = 0;
        std::map<int, int> by_people;
        for (const Group &gr : s.groups) {
            const LandYield &y = w.land(gr.cell);
            if (y.coast) {
                ++coastal;
                ++by_people[gr.people];
            }
        }
        std::printf("   coastal villages %d:", coastal);
        for (auto [p, n] : by_people) std::printf(" people %d: %d", p, n);
        std::printf("\n");
        if (year < 300.0) continue;
        // Rain and warmth at each village (what its land could make).
        int wet = 0, dry = 0, warm_wet = 0;
        for (const Group &gr : s.groups) {
            const LandYield &y = w.land(gr.cell);
            if (y.rain_mm > 1200.0) ++wet;
            if (y.rain_mm < 450.0) ++dry;
            if (y.rain_mm > 1500.0 && y.temp_c > 20.0) ++warm_wet;
        }
        std::printf("   rain > 1200 mm: %d, < 450 mm: %d, warm and wet (>1500 mm, >20 C): %d\n", wet, dry, warm_wet);
        // Pairs of coastal villages: the land way against a crossing over water.
        struct Pair {
            int a, b;
            double land, sea_km, straight;
        };
        std::vector<Pair> pairs;
        std::vector<int> coast_cells;
        for (const Group &gr : s.groups)
            if (w.land(gr.cell).coast) coast_cells.push_back(gr.cell);
        for (size_t i = 0; i < coast_cells.size(); ++i) {
            const int a = coast_cells[i];
            // Over land only: sea cells cost too much to use.
            w.search({a}, 80.0);
            std::vector<double> land_cost(coast_cells.size(), 1e9);
            for (size_t j = 0; j < coast_cells.size(); ++j) {
                const int b = coast_cells[j];
                bool touches_sea = false;
                for (const int c : w.path_back(b)) touches_sea = touches_sea || w.elevation()[c] <= w.sea();
                if (!touches_sea) land_cost[j] = w.searched_cost(b);
            }
            for (size_t j = i + 1; j < coast_cells.size(); ++j) {
                const int b = coast_cells[j];
                const double km = w.distance_km(a, b);
                if (km > 900.0) continue;
                // Crossing: the share of the straight line over water.
                int water = 0, steps = 24;
                for (int k = 1; k < steps; ++k) {
                    const double t = static_cast<double>(k) / steps;
                    const Vec3 p = normalize(g.center(a) * (1.0 - t) + g.center(b) * t);
                    if (w.elevation()[g.cell_at(p)] <= w.sea()) ++water;
                }
                const double sea_km = km * water / (steps - 1.0);
                if (sea_km < 60.0) continue;
                pairs.push_back({a, b, land_cost[j], sea_km, km});
            }
        }
        std::sort(pairs.begin(), pairs.end(), [](const Pair &x, const Pair &y) { return x.land / x.straight > y.land / y.straight; });
        std::printf("   coastal pairs with water between them: %zu\n", pairs.size());
        for (size_t i = 0; i < pairs.size() && i < 15; ++i) {
            const Pair &p = pairs[i];
            int pa = -1, pb = -1;
            for (const Group &gr : s.groups) {
                if (gr.cell == p.a) pa = gr.people;
                if (gr.cell == p.b) pb = gr.people;
            }
            std::printf("   %5d (p%d, %s) - %5d (p%d, %s): straight %.0f km, %.0f km of it water; land way %.1f days\n", p.a, pa,
                        w.place_of(p.a).c_str(), p.b, pb, w.place_of(p.b).c_str(), p.straight, p.sea_km, p.land);
        }
    }
}

TEST_CASE("sprint 11: trade on the default world over five centuries (diagnostic)" * doctest::skip()) {
    Simulation sim;
    default_world(sim);
    const double t0 = sim.time_years();
    for (int year = 50; year <= 700; year += 50) {
        run_to(sim, t0, year);
        const Society &s = sim.society();
        int open[economy::kTradeGoods] = {}, sea = 0, specialised = 0, buying = 0;
        double food_trade = 0.0, food_need = 0.0, carried = 0.0;
        for (const Route &r : s.routes)
            if (r.open) {
                ++open[r.good];
                sea += r.by_sea() ? 1 : 0;
                carried += r.arrived_last;
            }
        for (const Group &g : s.groups) {
            specialised += g.econ.craft >= economy::kSpecialisedNotice ? 1 : 0;
            buying += g.econ.buys != 0 ? 1 : 0;
            food_trade += g.econ.last.in[economy::kGrain] + g.econ.last.in[economy::kLivestock] + g.econ.last.in[economy::kFish];
            food_need += g.population;
        }
        std::printf("year %4d: %3zu villages, pop %8.0f | routes grain %d livestock %d fish %d salt %d timber %d fiber %d, by sea %d | "
                    "specialised %d, buying %d, food by trade %.2f%% | sailing:",
                    year, s.groups.size(), s.population(), open[0], open[1], open[2], open[3], open[4], open[5], sea, specialised, buying,
                    100.0 * food_trade / std::max(1.0, food_need));
        for (const People &p : s.peoples) std::printf(" p%d %s", p.id, p.sail_since >= 0.0 ? "yes" : "no");
        std::printf(" | links %zu (sea %d)\n", s.links.size(),
                    static_cast<int>(std::count_if(s.links.begin(), s.links.end(), [](const TradeLink &l) { return l.sea > 0.0; })));
    }
    const Society &s = sim.society();
    for (const RecordEntry &e : s.record)
        if (e.kind == RecordKind::Trade) std::printf("  y%6.1f %s\n", e.years - t0, e.title.c_str());
}

TEST_CASE("sprint 11: sea routes on the default world, year by year (diagnostic)" * doctest::skip()) {
    Simulation sim;
    default_world(sim);
    const double t0 = sim.time_years();
    for (int year = 220; year <= 520; year += 2) {
        run_to(sim, t0, year);
        const Society &s = sim.society();
        int open = 0;
        double carried = 0.0;
        std::string what;
        for (const Route &r : s.routes)
            if (r.open && r.by_sea()) {
                ++open;
                carried += r.arrived_last;
                const Group *a = s.group(r.from), *b = s.group(r.to);
                if (what.size() < 400)
                    what += std::string(" | ") + economy::good_name(r.good) + " " + (a ? a->place : "?") + " -> " + (b ? b->place : "?") +
                            " " + std::to_string(static_cast<int>(r.arrived_last));
            }
        if (open > 0) std::printf("year %d: %d sea routes, %.0f arrived last year%s\n", year, open, carried, what.c_str());
    }
}

// The walkthrough's saves: one seeded run of the default world, paused
// before anyone sails (year 220), with the sea crossing south-west of the
// homeland open (year 258), and two years into a storm spell forced on the
// sea at year 258 (year 260). tools/the-trade-overhaul.ps1 opens them.
TEST_CASE("the trade overhaul: write the walkthrough's saves (tool)" * doctest::skip()) {
    auto write = [](Simulation &sim, const char *path) {
        sim.apply(Command::set_paused(true));
        const std::vector<uint8_t> bytes = sim.save();
        sim.apply(Command::set_paused(false));
        FILE *fp = std::fopen(path, "wb");
        REQUIRE(fp != nullptr);
        std::fwrite(bytes.data(), 1, bytes.size(), fp);
        std::fclose(fp);
        std::printf("y%.2f SAVED %s\n", sim.time_years(), path);
    };
    Simulation sim;
    default_world(sim);
    const double t0 = sim.time_years();
    run_to(sim, t0, 220.0);
    write(sim, "build/trade_y220_before_boats.societas");
    run_to(sim, t0, 258.0);
    write(sim, "build/trade_y258_sea_open.societas");
    int sea = 0;
    for (const Route &r : sim.society().routes) sea += r.open && r.by_sea() ? 1 : 0;
    CHECK(sea > 0);
    sim.storm_the_sea(3.0);
    run_to(sim, t0, 260.0);
    write(sim, "build/trade_y260_storms.societas");
    for (const TradeLink &l : sim.society().links)
        if ((l.a == 20 || l.a == 22 || l.a == 23) && (l.b == 20 || l.b == 22 || l.b == 23))
            std::printf("  link %d-%d land %.2f river %.2f sea %.2f sailor %d port %d\n", l.a, l.b, l.land, l.river, l.sea, l.sailor, l.port_a);
    for (const Route &r : sim.society().routes)
        if (r.by_sea()) {
            const Group *to = sim.society().group(r.to);
            std::printf("  hops:");
            for (int32_t h : r.hops) std::printf(" %d", h);
            std::printf(" sea %.2f land %.2f storm_until-t0 %.2f\n", r.sea, r.land, sim.society().storm_until - t0);
            std::printf("  sea route %s %d->%d open %d closed %.2f why '%s' arrived_last %.0f total %.0f used_last %.0f storm_record %d\n",
                        economy::good_name(r.good), r.from, r.to, r.open ? 1 : 0, r.closed_years - t0, r.closed_why.c_str(), r.arrived_last,
                        r.total, to ? to->econ.last.used[r.good] : -1.0, r.storm_record);
        }
    for (const RecordEntry &e : sim.society().record)
        if (e.kind == RecordKind::Trade && e.years - t0 > 200.0) std::printf("  y%6.1f %s\n", e.years - t0, e.title.c_str());
}

TEST_CASE("sprint 11: settlement levels on the default world (diagnostic)" * doctest::skip()) {
    Simulation sim;
    default_world(sim);
    const double t0 = sim.time_years();
    for (const double year : {150.0, 250.0, 350.0, 500.0}) {
        run_to(sim, t0, year);
        int levels[4] = {};
        SocietyWorld &w = sim.society_world_mut();
        for (const Group &g : sim.society().groups) ++levels[static_cast<int>(settlement_level(g, w.land(g.cell), sim.time_years()))];
        std::printf("year %.0f: %zu villages: farmsteads %d, hamlets %d, villages %d, towns %d\n", year, sim.society().groups.size(),
                    levels[0], levels[1], levels[2], levels[3]);
    }
}
