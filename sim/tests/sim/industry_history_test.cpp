// A connected industrial history followed through time, on a world taken from a long run (diagnostic).
// PROBE_LOAD names the save; PROBE_SAVE, if set, is where the moments are kept. The ways are given as a
// Sandbox player would give them, to the village at an iron bed and to the towns near it; everything after
// that is the simulation's own.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::culture;

namespace {

std::string name_of(const Group &g) { return g.name.empty() ? g.place : g.name; }

void give(Group &g, std::initializer_list<int> ways) {
    for (const int p : ways) {
        g.culture.known.set(p);
        g.culture.heard[p] = 1.0f;
        g.culture.use[p] = 1.0f;
        g.culture.from[p] = g.people;
    }
}

void keep(Simulation &sim, const char *moment) {
    const char *to = std::getenv("PROBE_SAVE");
    if (!to) return;
    sim.apply(Command::set_paused(true));
    const std::vector<uint8_t> bytes = sim.save();
    sim.apply(Command::set_paused(false));
    const std::string path = std::string(to) + "_" + moment + ".societas";
    if (FILE *fp = std::fopen(path.c_str(), "wb")) {
        std::fwrite(bytes.data(), 1, bytes.size(), fp);
        std::fclose(fp);
    }
}

void show_works(Simulation &sim, double t, const std::vector<int32_t> &watched) {
    const Society &s = sim.society();
    std::printf("t%4.0f world: wares ever %.0f, lines %zu\n", t, s.industry.wares_made, s.industry.rails.size());
    for (const int32_t id : watched) {
        const Group *g = s.group(id);
        if (!g) {
            std::printf("      #%d is gone\n", id);
            continue;
        }
        const industry::Works &w = g->works;
        double iron_in = 0.0, wares_out = 0.0;
        std::string from;
        for (const Route &r : s.routes) {
            if (r.arrived_last <= 0.0) continue;
            if (r.to == id && r.good == economy::kIron) {
                iron_in += r.arrived_last;
                if (const Group *f = s.group(r.from)) from += " " + name_of(*f);
            }
            if (r.from == id && r.good == economy::kWares) wares_out += r.sent_last;
        }
        std::printf("      #%d %-12s pop %6.0f rooms %5.0f hands %5.0f made %6.0f %-6s drive %d why '%s' engines %4.0f steam %.2f line %d | iron in "
                    "%.0f from%s; iron dug %.0f; wares out %.0f\n",
                    id, name_of(*g).c_str(), g->population, w.rooms, w.hands, w.made_last,
                    w.recipe == industry::Recipe::Iron ? "iron" : w.recipe == industry::Recipe::Cloth ? "cloth" : "-",
                    static_cast<int>(w.drive), industry::idle_words(w.idle), w.engines, w.steam, static_cast<int>(w.line), iron_in, from.c_str(),
                    g->econ.last->made[economy::kIron], wares_out);
        {
            SocietyWorld &sw = sim.society_world_mut();
            int finds = 0;
            for (const auto &f : s.finds) finds += f.people == g->people && f.good == economy::kIron;
            std::printf("        uses iron %d shops %d; buys iron %d; stock iron %.0f timber %.0f (met %.2f); iron finds %d; own bed %d cover %.0f; kept rooms %.2f\n",
                        g->culture.uses(kIronWork), g->culture.uses(kWorkshops), (g->econ.buys >> economy::kIron) & 1,
                        g->econ.stock[economy::kIron], g->econ.stock[economy::kTimber], g->econ.timber_met, finds,
                        sw.outcrop(g->cell).good, sw.outcrop(g->cell).cover, w.rooms_kept);
        }
    }
}

void run(Simulation &sim, double years) {
    const double until = sim.era_years() + years;
    while (sim.era_years() < until) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
    }
}

}  // namespace

TEST_CASE("industry history: a network followed through time (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("PROBE_LOAD");
    REQUIRE(path != nullptr);
    std::vector<uint8_t> bytes;
    if (FILE *fp = std::fopen(path, "rb")) {
        for (int c; (c = std::fgetc(fp)) != EOF;) bytes.push_back(static_cast<uint8_t>(c));
        std::fclose(fp);
    }
    Simulation sim;
    std::string error;
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    sim.apply(Command::name_species("Orunu"));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    run(sim, 1.0);  // (the links are worked out)

    Society &s = const_cast<Society &>(sim.society());
    SocietyWorld &world = sim.society_world_mut();
    const auto grid_near = [&](int cell) {
        std::vector<int> cells{cell};
        for (int e = world.grid().neighbor_begin(cell); e < world.grid().neighbor_end(cell); ++e) cells.push_back(world.grid().neighbor(e));
        return cells;
    };
    // The mine and the town: tied neighbours. The mine already digs iron, from a deposit (not a bog bed)
    // left in it; the town digs none of its own and is the biggest such neighbour.
    int32_t mine = -1, town = -1;
    int bed = -1;
    double best = 0.0;
    for (const Group &g : s.groups) {
        if (g.survival.mobile() || g.way != Way::Farming || g.econ.last->made[economy::kIron] <= 0.0) continue;
        for (const int c : grid_near(g.cell)) {
            const auto o = world.outcrop(c);
            if (o.good != economy::kIron || o.cover > 55.0 || o.reserve <= 20000.0) continue;
            for (const TradeLink &l : s.links) {
                const Group *other = l.a == g.id ? s.group(l.b) : l.b == g.id ? s.group(l.a) : nullptr;
                if (!other || other->way != Way::Farming || other->survival.mobile() || other->econ.last->made[economy::kIron] > 0.0) continue;
                const double pair = other->population + 0.001 * g.population;  // (the biggest town that digs none)
                if (pair > best) mine = g.id, town = other->id, bed = c, best = pair;
            }
            break;
        }
    }
    REQUIRE(mine >= 0);
    std::vector<int32_t> near{mine};
    for (int hop = 0; hop < 3; ++hop) {
        const std::vector<int32_t> now = near;
        for (const TradeLink &l : s.links)
            for (const int32_t id : now) {
                const int32_t other = l.a == id ? l.b : l.b == id ? l.a : -1;
                if (other >= 0 && std::find(near.begin(), near.end(), other) == near.end()) near.push_back(other);
            }
    }
    // The crafts are renewed every few years, as a Sandbox player could: left alone, those with nothing to
    // work lapse, and what is followed here is materials, labour, building and carriage.
    const auto grant = [&] {
        for (const int32_t id : near)
            if (Group *g = s.group(id)) give(*g, {kIronWork, kRoads, kWeights});
        give(*s.group(mine), {kFurnaces, kCanals});
        give(*s.group(town), {kWorkshops, kWatermill, kWaterForges, kFurnaces, kBlastFurnaces, kMachineTools, kStandardParts, kSteamEngines,
                              kRailways});
    };
    const auto held = [&](double years) {
        for (double done = 0.0; done < years; done += 5.0) {
            grant();
            run(sim, 5.0);
        }
    };
    grant();
    const std::vector<int32_t> watched{town, mine};
    std::printf("mine #%d (bed %d), town #%d, %zu villages within three ties\n", mine, bed, town, near.size());

    for (int t = 25; t <= 200; t += 25) {
        held(25.0);
        show_works(sim, t, watched);
        if (t == 100) keep(sim, "grown");
    }
    keep(sim, "mature");
    // The disruption: every iron bed within reach of those villages gives out.
    std::vector<std::pair<int32_t, SourceEdit>> gone = world.sources();
    for (const int32_t id : near)
        if (const Group *g = s.group(id))
            for (const int c : grid_near(g->cell))
                if (world.outcrop(c).good == economy::kIron) {
                    SourceEdit e;
                    e.mineral = -2;
                    gone.push_back({c, e});
                }
    std::sort(gone.begin(), gone.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    gone.erase(std::unique(gone.begin(), gone.end(), [](const auto &a, const auto &b) { return a.first == b.first; }), gone.end());
    world.set_sources(gone);
    for (const int32_t id : near)
        if (Group *g = s.group(id)) g->econ.stock[economy::kIron] = 0.0;
    std::printf("the beds give out\n");
    for (int t = 205; t <= 300; t += t < 225 ? 5 : 25) {
        held(t <= 225 ? 5.0 : 25.0);
        show_works(sim, t, watched);
        if (t == 215) keep(sim, "cut");
    }
    keep(sim, "after");
    for (const int32_t id : watched)
        if (const Group *g = s.group(id))
            for (const industry::Event &e : g->works.history)
                std::printf("annal #%d y%.0f kind %d why %d other %d\n", id, e.years, e.kind, e.why, e.other);
}

// A save to look at, not a history: the biggest river town and its neighbours are given every industrial craft
// and kept stocked, so that what each looks like at work can be seen and captured.
TEST_CASE("industry showcase: a town supplied and at work (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("PROBE_LOAD");
    REQUIRE(path != nullptr);
    std::vector<uint8_t> bytes;
    if (FILE *fp = std::fopen(path, "rb")) {
        for (int c; (c = std::fgetc(fp)) != EOF;) bytes.push_back(static_cast<uint8_t>(c));
        std::fclose(fp);
    }
    Simulation sim;
    std::string error;
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    sim.apply(Command::name_species("Orunu"));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    run(sim, 1.0);

    Society &s = const_cast<Society &>(sim.society());
    SocietyWorld &world = sim.society_world_mut();
    int32_t town = -1;
    double best = 0.0;
    for (const Group &g : s.groups)
        if (!g.survival.mobile() && g.way == Way::Farming && g.population > best && world.land(g.cell).river) town = g.id, best = g.population;
    REQUIRE(town >= 0);
    std::vector<int32_t> near{town};
    for (const TradeLink &l : s.links) {
        const int32_t other = l.a == town ? l.b : l.b == town ? l.a : -1;
        if (other >= 0 && near.size() < 6) near.push_back(other);
    }
    for (int year = 0; year < 40; ++year) {
        for (const int32_t id : near)
            if (Group *g = s.group(id)) {
                give(*g, {kRoads, kWeights, kIronWork, kWorkshops, kWatermill, kWaterForges, kFurnaces, kBlastFurnaces, kMachineTools,
                          kStandardParts, kSteamEngines, kRailways});
                g->econ.stock[economy::kIron] = std::max(g->econ.stock[economy::kIron], 2.0 * g->population);
                g->econ.stock[economy::kTimber] = std::max(g->econ.stock[economy::kTimber], 4.0 * g->population);
                // The first neighbour has no wheel in any stream, so that its engines are what drive it.
                if (near.size() > 1 && id == near[1])
                    for (const int p : {kWatermill, kWaterForges, kWindmill}) g->culture.use[p] = 0.0f;
            }
        run(sim, 1.0);
    }
    show_works(sim, 40, near);
    keep(sim, "showcase");

    // And the same towns cut off: nothing in store to mend or burn when the year is reckoned, nor for a season
    // after. What was built still stands; none of it works.
    Species species = sim.species();
    detail::Ctx x{s, world, species, {}, s.season_end_years()};
    const auto empty = [&] {
        for (const int32_t id : near)
            if (Group *g = s.group(id))
                for (const int k : {economy::kIron, economy::kTimber, economy::kCoal}) g->econ.stock[k] = 0.0;
    };
    empty();
    detail::yearly_industry(x);
    for (const int32_t id : near)
        if (Group *g = s.group(id)) {
            detail::works_season(x, *g);
            CHECK(g->works.steam == 0.0f);
        }
    for (const industry::Rail &l : s.industry.rails)
        if (std::find(near.begin(), near.end(), l.a) != near.end() && std::find(near.begin(), near.end(), l.b) != near.end())
            CHECK(l.running == 0);  // (a line with a fed village at its far end can still be fuelled from there)
    show_works(sim, 41, near);
    keep(sim, "showcase-idle");
}
