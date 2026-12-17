// Towns and Cities (sim/settlements.h): places that grow past one cell, earn
// ranks from their people and roles, take in villages, and shrink. The
// diagnostic (run with --no-skip) follows a long history; the checks cover
// the rules.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/settlements.h"
#include "societas/sim/simulation.h"
#include "societas/sim/upheaval.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

double env_or(const char *name, double fallback) {
    const char *v = std::getenv(name);
    return v && *v ? std::atof(v) : fallback;
}

bool confluence(SocietyWorld &w, int c) {
    const auto &d = w.drainage();
    if (!d.river(c)) return false;
    int in = 0;
    for (int e = w.grid().neighbor_begin(c); e < w.grid().neighbor_end(c); ++e) {
        const int k = w.grid().neighbor(e);
        if (d.receiver[k] == c && d.river(k)) ++in;
    }
    return in >= 2;
}

}  // namespace

// SOCIETAS_SEED, SOCIETAS_YEARS; SOCIETAS_MAP (a path): at the end, every
// settled cell and every place, for tools/towns-map.py.
TEST_CASE("towns timeline (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = static_cast<uint64_t>(env_or("SOCIETAS_SEED", 1.0));
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    const double years = env_or("SOCIETAS_YEARS", 1500.0);
    const double every = env_or("SOCIETAS_EVERY", 100.0);
    double next_print = every;
    int32_t seen = 0;
    auto clock0 = std::chrono::steady_clock::now();
    const auto start = clock0;
    while (sim.time_years() - t0 < years) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
        const Society &s = sim.society();
        for (const RecordEntry &e : s.record)
            if (e.id >= seen) {
                seen = e.id + 1;
                if (e.kind == RecordKind::Settlement && e.title.find("becomes a town") == std::string::npos &&
                    e.title.find("takes in") == std::string::npos)
                    std::printf("  y%6.0f  %s  [%s]\n", e.years, e.title.c_str(), e.title.find("no longer") != std::string::npos ? e.cause.c_str() : "");
            }
        const double age = sim.time_years() - t0;
        // SOCIETAS_SAVE_AT (years, comma separated) and SOCIETAS_SAVE (a path prefix): paused saves there.
        if (const char *path = std::getenv("SOCIETAS_SAVE"); path && *path) {
            static std::vector<double> at;
            static bool parsed = false;
            if (!parsed) {
                parsed = true;
                if (const char *list = std::getenv("SOCIETAS_SAVE_AT"))
                    for (const char *p = list; *p;) {
                        at.push_back(std::atof(p));
                        while (*p && *p != ',') ++p;
                        if (*p == ',') ++p;
                    }
            }
            if (!at.empty() && age >= at.front()) {
                sim.apply(Command::set_paused(true));
                const std::vector<uint8_t> bytes = sim.save();
                const std::string file = std::string(path) + "_y" + std::to_string(static_cast<int>(at.front())) + ".societas";
                if (FILE *fp = std::fopen(file.c_str(), "wb")) {
                    std::fwrite(bytes.data(), 1, bytes.size(), fp);
                    std::fclose(fp);
                    std::printf("year %.0f: SAVED %s (%zu bytes)\n", age, file.c_str(), bytes.size());
                }
                at.erase(at.begin());
                sim.apply(Command::set_paused(false));
            }
        }
        if (age < next_print) continue;
        next_print += every;
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - clock0).count();
        clock0 = std::chrono::steady_clock::now();
        SocietyWorld &w = sim.society_world_mut();
        int ranks[6] = {0, 0, 0, 0, 0, 0}, cells = 0, biggest = 1;
        double townsfolk = 0.0;
        for (const Group &g : s.groups) {
            ++ranks[std::clamp(static_cast<int>(settlement_level(g, w.land(g.cell), sim.time_years())), 0, 5)];
            cells += g.footprint();
            biggest = std::max(biggest, g.footprint());
            if (g.rank >= 3) townsfolk += g.population;
        }
        std::printf("year %5.0f: %9.0f people, %5zu groups (%d cells), %zu peoples; towns %d, cities %d, great %d "
                    "(%.0f%% of people), widest %d cells; %6.0f ms per %.0f years\n",
                    age, s.population(), s.groups.size(), cells, s.peoples.size(), ranks[3], ranks[4], ranks[5],
                    100.0 * townsfolk / std::max(1.0, s.population()), biggest, ms, every);
        std::fflush(stdout);
    }
    const double total_s = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    const Society &s = sim.society();
    SocietyWorld &w = sim.society_world_mut();
    std::printf("simulated %.0f years in %.1f s: %.1f years a second\n", years, total_s, years / total_s);
    // Where the places stand, against the land people live on.
    struct Tally {
        int n = 0, river = 0, coast = 0, confluence = 0, great_river = 0;
    };
    std::map<int, Tally> by_rank;
    Tally all_cells;
    std::vector<uint8_t> lived(static_cast<size_t>(w.grid().cell_count()), 0);
    for (const Group &g : s.groups)
        for (const int c : w.rings(g.cell, 2)) lived[static_cast<size_t>(c)] = 1;
    for (int c = 0; c < w.grid().cell_count(); ++c) {
        const LandYield &y = w.land(c);
        if (!lived[static_cast<size_t>(c)] || !y.land || !y.settle || y.farm() <= 0.0) continue;
        ++all_cells.n;
        all_cells.river += y.river;
        all_cells.coast += y.coast;
        all_cells.confluence += confluence(w, c);
        all_cells.great_river += y.flow_km3 >= 50.0;
    }
    for (const Group &g : s.groups) {
        const int r = g.survival.home != Home::Village || g.way != Way::Farming ? -1 : std::max(2, g.rank);
        if (r < 0) continue;
        Tally &t = by_rank[r];
        const LandYield &y = w.land(g.cell);
        ++t.n;
        t.river += y.river;
        t.coast += y.coast;
        t.confluence += confluence(w, g.cell);
        t.great_river += y.flow_km3 >= 50.0;
    }
    auto share = [](int k, int n) { return n ? 100.0 * k / n : 0.0; };
    std::printf("on river / coast / where rivers meet / on a great river (>= 50 km3):\n");
    std::printf("  farmland near people: %5d cells  %4.0f%% %4.0f%% %4.0f%% %4.0f%%\n", all_cells.n,
                share(all_cells.river, all_cells.n), share(all_cells.coast, all_cells.n),
                share(all_cells.confluence, all_cells.n), share(all_cells.great_river, all_cells.n));
    for (const auto &[r, t] : by_rank)
        std::printf("  %-12s %5d places %4.0f%% %4.0f%% %4.0f%% %4.0f%%\n", rank_name(r), t.n, share(t.river, t.n),
                    share(t.coast, t.n), share(t.confluence, t.n), share(t.great_river, t.n));
    // Roles of the towns.
    int role_n[towns::kRoleCount] = {};
    for (const Group &g : s.groups)
        if (g.rank >= 3)
            for (int i = 0; i < towns::kRoleCount; ++i) role_n[i] += (g.roles >> i) & 1;
    std::printf("roles of the towns: market %d, port %d, seat %d, crossing %d, shrine %d\n", role_n[0], role_n[1], role_n[2],
                role_n[3], role_n[4]);
    std::map<int, int> widths;
    for (const Group &g : s.groups)
        if (g.rank >= 3) ++widths[g.footprint()];
    std::printf("towns by footprint (cells: places):");
    for (const auto &[n, k] : widths) std::printf(" %d:%d", n, k);
    std::printf("\n");
    // The largest places.
    std::vector<const Group *> top;
    for (const Group &g : s.groups) top.push_back(&g);
    std::sort(top.begin(), top.end(), [](const Group *a, const Group *b) { return a->population > b->population; });
    for (size_t i = 0; i < std::min<size_t>(15, top.size()); ++i) {
        const Group &g = *top[i];
        const LandYield &y = w.land(g.cell);
        std::printf("  %-12s %-10s %8.0f people, %2d cells, %s; %s%s%s, flow %.0f km3, since %.0f\n", g.name.c_str(),
                    rank_name(g.rank), g.population, g.footprint(), roles_words(g.roles).c_str(), y.river ? "river " : "",
                    y.coast ? "coast " : "", confluence(w, g.cell) ? "confluence" : "", y.flow_km3, g.rank_since);
    }
    int emptied = 0, fallen = 0, taken = 0;
    for (const Mark &m : s.marks) emptied += m.cause == RuinCause::Decline;
    for (const RecordEntry &e : s.record) {
        fallen += e.kind == RecordKind::Settlement && e.title.find("no longer") != std::string::npos;
        taken += e.kind == RecordKind::Settlement && e.title.find("takes in") != std::string::npos;
    }
    std::printf("quarters left as ruins (kept): %d; towns fallen (in the record): %d; villages taken in (in the record): %d\n",
                emptied, fallen, taken);
    if (const char *path = std::getenv("SOCIETAS_MAP"); path && *path) {
        if (FILE *fp = std::fopen(path, "w")) {
            std::fprintf(fp, "kind,lat,lon,a,b,c\n");
            auto ll = [&](int c, double &lat, double &lon) {
                const Vec3 v = w.grid().center(c);
                lat = std::asin(std::clamp(v.z, -1.0, 1.0)) * 57.29578;
                lon = std::atan2(v.y, v.x) * 57.29578;
            };
            for (int c = 0; c < w.grid().cell_count(); ++c) {
                const LandYield &y = w.land(c);
                if (!lived[static_cast<size_t>(c)] || !y.land) continue;
                double lat, lon;
                ll(c, lat, lon);
                std::fprintf(fp, "cell,%.3f,%.3f,%d,%d,%d\n", lat, lon, y.river ? (y.flow_km3 >= 50.0 ? 2 : 1) : 0, y.coast ? 1 : 0,
                             confluence(w, c) ? 1 : 0);
            }
            for (const Group &g : s.groups) {
                double lat, lon;
                ll(g.cell, lat, lon);
                std::fprintf(fp, "place,%.3f,%.3f,%d,%.0f,%d\n", lat, lon, settlement_level(g, w.land(g.cell), sim.time_years()) == SettlementLevel::Farmsteads ? 0 : static_cast<int>(settlement_level(g, w.land(g.cell), sim.time_years())), g.population, g.footprint());
                for (const int c : g.extent) {
                    ll(c, lat, lon);
                    std::fprintf(fp, "quarter,%.3f,%.3f,%d,0,0\n", lat, lon, g.rank);
                }
            }
            for (const Mark &m : s.marks) {
                if (m.cause != RuinCause::Decline) continue;
                double lat, lon;
                ll(m.cell, lat, lon);
                std::fprintf(fp, "ruin,%.3f,%.3f,0,0,0\n", lat, lon);
            }
            std::fclose(fp);
            std::printf("map: %s\n", path);
        }
    }
}

// --- The rules ---

namespace {

// A made-up continent, its world, and a farming society.
struct Fix {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    explicit Fix(int level = 6, float rain = 600.0f) : l(level) {
        l.rain.assign(l.rain.size(), rain);
        l.world(w);
        sp = species_at(l);
        s = farming_society(w, sp);
    }
    // A farming village's cell near the middle whose six neighbours are all land to settle, off any river.
    int plain(int skip = 0) {
        for (int c = 0; c < l.grid->cell_count(); ++c) {
            if (!l.on_land(c) || std::hypot(l.x(c), l.y(c)) > 500.0) continue;
            if (!usable(c) || w.drainage().river(c) || w.drainage().lake[static_cast<size_t>(c)]) continue;
            bool all = true;
            for (const int k : w.rings(c, 2)) all = all && usable(k);
            if (all && skip-- <= 0) return c;
        }
        return -1;
    }
    bool usable(int c) {
        const LandYield &y = w.land(c);
        return y.land && y.settle && y.farm() > 0.0;
    }
    Group &place(int cell, double pop, int32_t people = 0) {
        Group &g = add_group(s, w, cell, pop, 1.0, people);
        g.way = Way::Farming;
        g.tamed = living::kFoodAndHerds;
        g.survival.home = Home::Village;
        return g;
    }
    Group &at(int32_t id) { return *s.group(id); }
    void seat(int32_t id) {
        People *p = s.people_of(at(id).people);
        p->culture.polity = culture::Polity::Chiefs;
        p->culture.seat = id;
    }
    // An established market: this year's trade, and years of it behind.
    void market(int32_t id) {
        at(id).econ.last.in[economy::kGrain] = std::max(at(id).population, towns::kMarketGoods);
        at(id).trade_avg = at(id).econ.last.in[economy::kGrain];
    }
    // Crowded enough to send people away (more people, not more land).
    void crowd(int32_t id) {
        Group &g = at(id);
        while (detail::crowding(w, g) < 1.05 * people::kSplitCrowding) g.population *= 1.1;
        g.stores = g.population;
    }
    // One year of the town rules.
    void year(double now = 1000.0) {
        detail::Ctx x{s, w, sp, {}, now};
        detail::yearly_settlements(x);
    }
    bool adjacent(int a, int b) {
        for (int e = w.grid().neighbor_begin(a); e < w.grid().neighbor_end(a); ++e)
            if (w.grid().neighbor(e) == b) return true;
        return false;
    }
    bool told(const char *words) {
        for (const RecordEntry &e : s.record)
            if (e.kind == RecordKind::Settlement && e.title.find(words) != std::string::npos) return true;
        return false;
    }
};

}  // namespace

TEST_CASE("a crowded town that is a chief's seat takes one neighbouring cell a year and works its land") {
    Fix f;
    const int cell = f.plain();
    REQUIRE(cell >= 0);
    const int32_t id = f.place(cell, 1.1 * footprint_people(2)).id;
    f.seat(id);
    f.crowd(id);
    REQUIRE(f.at(id).population >= footprint_people(2));
    REQUIRE(f.at(id).population >= towns::kTownPeople);
    const double land_before = detail::culture_land(f.w, f.at(id));
    f.year();
    const Group &g = f.at(id);
    CHECK((g.roles & towns::kSeat) != 0);
    CHECK(g.rank == static_cast<int>(SettlementLevel::Town));
    REQUIRE(g.extent.size() == 1);
    CHECK(f.adjacent(cell, g.extent[0]));
    CHECK(g.footprint() == 2);
    CHECK(detail::culture_land(f.w, g) > land_before);
    CHECK(f.told("becomes a town"));
}

TEST_CASE("a town keeps to its first ring, and takes a cell a year at most") {
    Fix f;
    const int cell = f.plain();
    REQUIRE(cell >= 0);
    const int32_t id = f.place(cell, 5000.0).id;
    f.seat(id);
    CHECK(rank_ring(0) == 0);
    CHECK(rank_ring(static_cast<int>(SettlementLevel::Town)) == 1);
    CHECK(rank_ring(static_cast<int>(SettlementLevel::City)) == 2);
    CHECK(rank_ring(static_cast<int>(SettlementLevel::GreatCity)) == 3);
    const std::vector<int32_t> ring1 = f.w.rings(cell, 1);
    size_t taken = 0;
    for (int year = 0; year < 12; ++year) {
        f.at(id).population = 400000.0;  // far more people than any footprint of a town asks
        f.crowd(id);
        f.year(1000.0 + year);
        const Group &g = f.at(id);
        CHECK(g.rank == static_cast<int>(SettlementLevel::Town));  // one role: never a city
        CHECK(g.extent.size() <= taken + 1);                       // a cell a year at most
        taken = g.extent.size();
        for (const int32_t c : g.extent) CHECK(std::find(ring1.begin(), ring1.end(), c) != ring1.end());
    }
    CHECK(taken >= 5);  // it does fill its first ring
    CHECK(taken <= 6);
}

TEST_CASE("each cell asks more people than the one before, and a town short of the next cell does not grow") {
    for (int n = 1; n < towns::kMaxFootprint; ++n)
        CHECK(footprint_people(n + 2) - footprint_people(n + 1) > footprint_people(n + 1) - footprint_people(n));
    CHECK(footprint_people(1) == doctest::Approx(towns::kFootprintPeople));
    Fix f(6, 150.0f);  // poor, dry land: a few thousand people crowd it
    const int cell = f.plain();
    REQUIRE(cell >= 0);
    const int32_t id = f.place(cell, 0.99 * footprint_people(2)).id;
    f.seat(id);
    REQUIRE(f.at(id).population >= towns::kTownPeople);
    REQUIRE(f.at(id).population < footprint_people(2));
    INFO("crowding " << detail::crowding(f.w, f.at(id)) << " of " << people::kSplitCrowding);
    CHECK(detail::crowding(f.w, f.at(id)) >= people::kSplitCrowding);
    f.year();
    CHECK(f.at(id).rank == static_cast<int>(SettlementLevel::Town));
    CHECK(f.at(id).extent.empty());
    // With the people for the next cell it grows.
    f.at(id).population = 1.01 * footprint_people(2);
    f.year();
    CHECK(f.at(id).extent.size() == 1);
}

TEST_CASE("a town takes in a smaller village of its own people on the cell it grows into, and not a village of another") {
    SUBCASE("a smaller village of its own people becomes a quarter") {
        Fix f;
        const int cell = f.plain();
        REQUIRE(cell >= 0);
        const int32_t id = f.place(cell, 1.1 * footprint_people(2)).id;
        f.seat(id);
        f.crowd(id);
        std::vector<int32_t> villages;  // on every neighbour, so the one it grows into is one of them
        for (const int c : f.w.rings(cell, 1))
            if (c != cell) villages.push_back(f.place(c, 100.0).id);
        REQUIRE(villages.size() == 6);
        const double before = f.at(id).population;
        f.year();
        const Group &g = f.at(id);
        REQUIRE(g.extent.size() == 1);
        int emptied = 0;
        for (const int32_t v : villages) {
            if (f.at(v).cell == g.extent[0]) {
                CHECK(f.at(v).population == 0.0);
                ++emptied;
            } else {
                CHECK(f.at(v).population == 100.0);
            }
        }
        CHECK(emptied == 1);
        CHECK(g.population == doctest::Approx(before + 100.0));
        CHECK(f.told("takes in"));
    }
    SUBCASE("a village of another people blocks the cells beside it") {
        Fix f;
        const int cell = f.plain();
        REQUIRE(cell >= 0);
        const int32_t id = f.place(cell, 1.1 * footprint_people(2)).id;
        f.seat(id);
        f.crowd(id);
        add_people(f.s, f.l.grid->center(cell), "Others");
        const int32_t other = f.s.peoples.back().id;
        const std::vector<int32_t> ring1 = f.w.rings(cell, 1), ring2 = f.w.rings(cell, 2);
        int far = -1;
        for (const int c : ring2)
            if (std::find(ring1.begin(), ring1.end(), c) == ring1.end()) {
                far = c;
                break;
            }
        REQUIRE(far >= 0);
        f.place(far, 100.0, other);
        f.year();
        const Group &g = f.at(id);
        REQUIRE(g.extent.size() == 1);  // the other neighbours are free
        CHECK_FALSE(f.adjacent(far, g.extent[0]));
        CHECK(g.extent[0] != far);
        CHECK(f.told("takes in") == false);
    }
}

TEST_CASE("a larger town within central reach keeps a smaller crowded town from growing") {
    Fix f(7, 150.0f);  // cells about 55 km apart; poor land, so a few thousand people crowd a cell
    const int a = f.plain();
    REQUIRE(a >= 0);
    int b = -1;
    for (const int c : f.w.rings(a, 1))
        if (c != a) {
            b = c;
            break;
        }
    REQUIRE(b >= 0);
    // The smaller town holds two cells, is crowded and has the people for a third: within
    // central_km(3) (about 62 km) no larger town may stand.
    REQUIRE(f.w.distance_km(f.l.grid->center(a), f.l.grid->center(b)) < central_km(3));
    const int32_t small = f.place(a, 1.1 * footprint_people(3)).id;
    f.seat(small);
    int side = -1;  // one of its own neighbours, away from the larger town
    for (const int c : f.w.rings(a, 1))
        if (c != a && c != b && !f.adjacent(c, b)) side = c;
    REQUIRE(side >= 0);
    f.at(small).extent.push_back(side);
    REQUIRE(detail::crowding(f.w, f.at(small)) >= people::kSplitCrowding);
    // The larger holds three cells already, a market, and has not the people for a fourth, so it stays put.
    const int32_t big = f.place(b, 1.3 * footprint_people(3)).id;
    f.market(big);
    for (const int c : f.w.rings(b, 1))  // two of its own neighbours, away from the small town
        if (c != b && c != a && c != side && !f.adjacent(c, a) && !f.adjacent(c, side) && f.at(big).extent.size() < 2)
            f.at(big).extent.push_back(c);
    REQUIRE(f.at(big).extent.size() == 2);
    REQUIRE(f.at(big).population > f.at(small).population);
    REQUIRE(f.at(big).population < footprint_people(4));
    f.year();
    REQUIRE(f.at(big).rank == static_cast<int>(SettlementLevel::Town));
    REQUIRE(f.at(small).rank == static_cast<int>(SettlementLevel::Town));
    CHECK(f.at(big).extent.size() == 2);
    CHECK(f.at(small).extent.size() == 1);
    // Where the larger town is gone, the smaller one grows.
    f.at(big).population = 0.0;
    f.year();
    CHECK(f.at(small).extent.size() == 2);
}

TEST_CASE("a town whose people fall short of its footprint gives up its outermost cell, one a year") {
    Fix f;
    const int cell = f.plain();
    REQUIRE(cell >= 0);
    const std::vector<int32_t> ring1 = f.w.rings(cell, 1), ring2 = f.w.rings(cell, 2);
    std::vector<int32_t> inner, outer;
    for (const int c : ring1)
        if (c != cell) inner.push_back(c);
    for (const int c : ring2)
        if (std::find(ring1.begin(), ring1.end(), c) == ring1.end()) outer.push_back(c);
    REQUIRE(inner.size() >= 2);
    REQUIRE(!outer.empty());
    const int32_t id = f.place(cell, 8000.0).id;
    f.seat(id);
    // Taken in the order: a ring-1 cell, the ring-2 cell, another ring-1 cell.
    f.at(id).extent = {inner[0], outer[0], inner[1]};
    REQUIRE(f.at(id).population < towns::kReleaseShare * footprint_people(4));
    const size_t records = f.s.record.size();
    f.year();
    REQUIRE(f.at(id).extent.size() == 2);
    CHECK(f.at(id).extent == std::vector<int32_t>{inner[0], inner[1]});  // the outer ring's cell went
    int declined = 0;
    for (const Mark &m : f.s.marks)
        if (m.cause == RuinCause::Decline) {
            ++declined;
            CHECK(m.kind == MarkKind::Abandoned);
            CHECK(m.cell == outer[0]);
        }
    CHECK(declined == 1);
    CHECK(f.s.record.size() > records);
    CHECK(f.told("stands empty"));
    // Of cells of the same ring, the last taken goes.
    f.year();
    REQUIRE(f.at(id).extent.size() == 1);
    CHECK(f.at(id).extent[0] == inner[0]);
    CHECK(f.s.marks.size() == 2);
    // At two cells, 8,000 people are enough (0.8 of 7,071).
    f.year();
    CHECK(f.at(id).extent.size() == 1);
}

TEST_CASE("ranks need roles, and hold down to three quarters of the people that earned them") {
    Fix f;
    const int cell = f.plain();
    REQUIRE(cell >= 0);
    const int32_t id = f.place(cell, 60000.0).id;
    // A large district with no role.
    f.year();
    CHECK(f.at(id).roles == 0);
    CHECK(f.at(id).rank == 0);
    // One role and 5,000 people: a town.
    f.seat(id);
    f.at(id).population = towns::kTownPeople;
    f.year();
    CHECK(f.at(id).rank == static_cast<int>(SettlementLevel::Town));
    CHECK(f.at(id).best_rank == static_cast<int>(SettlementLevel::Town));
    CHECK(f.at(id).rank_since == 1000.0);
    // It holds at 0.8; below 0.75 it falls, once it has stayed short for years.
    const double later = towns::kRankMemoryYears + 1.0;
    f.at(id).population = 0.8 * towns::kTownPeople;
    f.year(1001.0);
    CHECK(f.at(id).rank == static_cast<int>(SettlementLevel::Town));
    f.at(id).population = 0.74 * towns::kTownPeople;
    f.year(1002.0);
    CHECK(f.at(id).rank == static_cast<int>(SettlementLevel::Town));  // a bad year takes no rank away
    f.year(1002.0 + later);
    CHECK(f.at(id).rank == 0);
    CHECK(f.at(id).best_rank == static_cast<int>(SettlementLevel::Town));  // the highest it reached is kept
    f.at(id).population = towns::kTownPeople;
    f.year(1020.0);
    CHECK(f.told("is a town again"));
    // A city needs 20,000 and two roles.
    f.at(id).population = towns::kCityPeople;
    f.year(1021.0);
    CHECK(f.at(id).rank == static_cast<int>(SettlementLevel::Town));
    f.market(id);
    f.year(1022.0);
    CHECK(role_count(f.at(id).roles) == 2);
    CHECK(f.at(id).rank == static_cast<int>(SettlementLevel::City));
    f.at(id).population = 0.8 * towns::kCityPeople;
    f.year(1023.0);
    CHECK(f.at(id).rank == static_cast<int>(SettlementLevel::City));
    f.at(id).population = 0.74 * towns::kCityPeople;
    f.year(1024.0);
    CHECK(f.at(id).rank == static_cast<int>(SettlementLevel::City));
    f.year(1024.0 + later);
    CHECK(f.at(id).rank == static_cast<int>(SettlementLevel::Town));
    // Without its roles a town is a town no more, once it has gone without them for years.
    f.at(id).population = towns::kTownPeople;
    f.s.people_of(0)->culture.seat = -1;
    f.at(id).econ.last = GoodsLedger{};
    // A market's quiet years: it stays a market while its trade over the years holds (see kMarketYears) ...
    REQUIRE(f.at(id).trade_avg >= towns::kMarketKeep);
    double now = 1040.0;
    f.year(now);
    CHECK((f.at(id).roles & towns::kMarket) != 0);
    CHECK(f.at(id).rank == static_cast<int>(SettlementLevel::Town));
    // ... then it is a market no more, and ten years after that no longer a town.
    while ((f.at(id).roles & towns::kMarket) != 0 && now < 1200.0) f.year(now += 1.0);
    CHECK(f.at(id).trade_avg < towns::kMarketKeep);
    const double unmarket = now;
    CHECK(unmarket > 1045.0);
    while (f.at(id).rank != 0 && now < 1200.0) f.year(now += 1.0);
    CHECK(f.at(id).rank == 0);
    CHECK(now - unmarket >= towns::kRankMemoryYears);
}

TEST_CASE("a market is made by years of trade, not one busy year, and kept through quiet years while its average holds") {
    Fix f;
    const int cell = f.plain();
    REQUIRE(cell >= 0);
    const int32_t id = f.place(cell, 8000.0).id;
    // One busy year is not a market: its average has not reached the mark.
    f.at(id).econ.last.in[economy::kGrain] = 2.0 * towns::kMarketGoods;
    f.year(1000.0);
    CHECK((f.at(id).roles & towns::kMarket) == 0);
    CHECK(f.at(id).rank < static_cast<int>(SettlementLevel::Town));
    // Steady trade builds its average; in about kMarketYears it is a market, and a town.
    int made = -1;
    for (int y = 1; y <= 30 && made < 0; ++y) {
        f.year(1000.0 + y);
        if (f.at(id).roles & towns::kMarket) made = y;
    }
    CHECK(made >= 0.5 * towns::kMarketYears);
    CHECK(made <= 1.5 * towns::kMarketYears);
    CHECK(f.at(id).rank == static_cast<int>(SettlementLevel::Town));
    for (int y = made + 1; y <= 40; ++y) f.year(1000.0 + y);
    CHECK(f.at(id).trade_avg > 1.5 * towns::kMarketGoods);
    // A quiet year after them takes nothing away.
    f.at(id).econ.last = GoodsLedger{};
    f.year(1041.0);
    CHECK((f.at(id).roles & towns::kMarket) != 0);
    // A place that lost its market needs its average back, not one busy year, to be one again.
    int y = 42;
    for (; y <= 80 && (f.at(id).roles & towns::kMarket); ++y) f.year(1000.0 + y);
    REQUIRE((f.at(id).roles & towns::kMarket) == 0);
    CHECK(y - 41 > 0.5 * towns::kMarketYears);   // years of quiet first
    f.at(id).econ.last.in[economy::kGrain] = 2.0 * towns::kMarketGoods;
    f.year(1000.0 + y);
    CHECK((f.at(id).roles & towns::kMarket) == 0);
    // A game from before the ranks kept no market's years: its last year stands for them.
    const int32_t old = f.place(f.w.rings(cell, 3).back(), 8000.0).id;
    f.at(old).econ.last.in[economy::kGrain] = towns::kMarketGoods;
    f.s.towns_quiet = true;
    f.year(1000.0 + y + 1);
    CHECK((f.at(old).roles & towns::kMarket) != 0);
    CHECK(f.at(old).rank == static_cast<int>(SettlementLevel::Town));
}

TEST_CASE("a place keeps its name through every change, and names come from the people who found it") {
    Fix f;
    const int cell = f.plain();
    REQUIRE(cell >= 0);
    // Founded from another group, it is named at once.
    const int32_t first = f.place(cell, 2000.0).id;
    detail::Ctx x{f.s, f.w, f.sp, {}, 50.0};
    const int target = f.w.rings(cell, 1)[1];
    const Group &child = detail::found_group(x, f.at(first), target, 0.3, 50.0);
    const int32_t child_id = child.id;
    CHECK_FALSE(child.name.empty());
    CHECK(child.name == place_name(f.w.seed(), child.people, child_id));
    // A group without one is named at the harvest.
    CHECK(f.at(first).name.empty());
    f.at(first).population = 8000.0;
    f.seat(first);
    f.year();
    const std::string name = f.at(first).name;
    CHECK_FALSE(name.empty());
    CHECK(f.at(first).rank == static_cast<int>(SettlementLevel::Town));  // a rank changed ...
    f.at(first).population = 1000.0;
    f.year(1001.0);
    f.year(1002.0 + towns::kRankMemoryYears);
    CHECK(f.at(first).rank == 0);  // ... and changed back
    CHECK(f.at(first).name == name);
    // The same inputs give the same name; other places mostly other names.
    CHECK(place_name(7, 0, 12) == place_name(7, 0, 12));
    std::map<std::string, int> names;
    for (int g = 1; g <= 40; ++g) ++names[place_name(7, 0, g)];
    CHECK(names.size() >= 20);
    // (A larger village is never taken in by a smaller town, so the merged place never takes the taken village's name.)
}

TEST_CASE("towns and ranks survive a save, and a footprint cell out of range is refused") {
    Fix f;
    const int cell = f.plain();
    REQUIRE(cell >= 0);
    const int32_t id = f.place(cell, 30000.0).id;
    f.place(f.w.rings(cell, 3).back(), 300.0);
    {
        Group &g = f.at(id);
        g.name = "Karuvale";
        g.rank = static_cast<int>(SettlementLevel::City);
        g.best_rank = static_cast<int>(SettlementLevel::GreatCity);
        g.roles = towns::kMarket | towns::kPort | towns::kShrine;
        g.rank_since = 421.5;
        g.renamed = true;
        const std::vector<int32_t> r1 = f.w.rings(cell, 1);
        g.extent = {r1[1], r1[2], f.w.rings(cell, 2).back()};
    }
    const int cells = f.l.grid->cell_count();
    auto same = [&](const Society &a, const Society &b) {
        REQUIRE(a.groups.size() == b.groups.size());
        for (size_t i = 0; i < a.groups.size(); ++i) {
            const Group &p = a.groups[i], &q = b.groups[i];
            CHECK(p.name == q.name);
            CHECK(p.rank == q.rank);
            CHECK(p.best_rank == q.best_rank);
            CHECK(p.roles == q.roles);
            CHECK(p.rank_since == q.rank_since);
            CHECK(p.renamed == q.renamed);
            CHECK(p.extent == q.extent);
        }
    };
    SUBCASE("the whole society") {
        ByteWriter w;
        f.s.save(w);
        Society back;
        ByteReader r(w.bytes().data(), w.bytes().size());
        REQUIRE(back.load(r, cells));
        same(f.s, back);
        CHECK(back.group(id)->name == "Karuvale");
    }
    SUBCASE("the towns section alone, and a bad cell") {
        ByteWriter w;
        f.s.save_towns(w);
        Society back = f.s;
        for (Group &g : back.groups) {
            g.name.clear();
            g.rank = g.best_rank = 0;
            g.roles = 0;
            g.rank_since = -1.0;
            g.renamed = false;
            g.extent.clear();
        }
        {
            ByteReader r(w.bytes().data(), w.bytes().size());
            REQUIRE(back.load_towns(r, cells));
            same(f.s, back);
        }
        {  // a cell past the planet's
            ByteReader r(w.bytes().data(), w.bytes().size());
            Society small = f.s;
            CHECK_FALSE(small.load_towns(r, f.w.rings(cell, 2).back()));
        }
        {  // a footprint cell that is the place's own
            Society bad = f.s;
            bad.group(id)->extent[0] = cell;
            ByteWriter bw;
            bad.save_towns(bw);
            ByteReader r(bw.bytes().data(), bw.bytes().size());
            CHECK_FALSE(f.s.load_towns(r, cells));
        }
        {  // too many cells for any footprint
            Society bad = f.s;
            bad.group(id)->extent.clear();
            for (int c = 0; c < towns::kMaxFootprint; ++c) bad.group(id)->extent.push_back((cell + 1 + c) % cells);
            ByteWriter bw;
            bad.save_towns(bw);
            ByteReader r(bw.bytes().data(), bw.bytes().size());
            Society t = f.s;
            CHECK_FALSE(t.load_towns(r, cells));
        }
    }
}

namespace {
void commit_small(Simulation &sim) {
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    cfg.grid_level = 5;
    cfg.climate_level = 3;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
}
}  // namespace

TEST_CASE("a game's towns survive a save and load, and the player can rename what the world named") {
    Simulation sim;
    commit_small(sim);
    auto &s = const_cast<Society &>(sim.society());
    REQUIRE(!s.groups.empty());
    Group &g = s.groups.front();
    const int32_t id = g.id;
    const HexGrid &grid = sim.grid();
    std::vector<int32_t> around;
    for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell) && around.size() < 3; ++e) around.push_back(grid.neighbor(e));
    g.name = "Orm";
    g.rank = static_cast<int>(SettlementLevel::Town);
    g.best_rank = static_cast<int>(SettlementLevel::City);
    g.roles = towns::kSeat | towns::kCrossing;
    g.rank_since = 12.25;
    g.extent = around;
    g.renamed = false;

    SUBCASE("a save reloads with the same towns") {
        const std::vector<uint8_t> bytes = sim.save();
        Simulation copy;
        std::string error;
        REQUIRE(copy.load(bytes.data(), bytes.size(), error));
        const Group *h = copy.society().group(id);
        REQUIRE(h != nullptr);
        CHECK(h->name == "Orm");
        CHECK(h->rank == static_cast<int>(SettlementLevel::Town));
        CHECK(h->best_rank == static_cast<int>(SettlementLevel::City));
        CHECK(h->roles == (towns::kSeat | towns::kCrossing));
        CHECK(h->rank_since == 12.25);
        CHECK(h->extent == around);
        CHECK(copy.settlement_footprints().size() == 2 * around.size());
        CHECK(copy.state_hash() == sim.state_hash());
    }
    SUBCASE("renaming a place") {
        const size_t named = [&] {
            size_t n = 0;
            for (const RecordEntry &e : sim.society().record) n += e.kind == RecordKind::Named;
            return n;
        }();
        sim.apply(Command::rename(NameKind::Place, id, "  Karth  "));
        const Group *h = sim.society().group(id);
        CHECK(h->name == "Karth");
        CHECK(h->renamed);
        size_t after = 0;
        for (const RecordEntry &e : sim.society().record) after += e.kind == RecordKind::Named;
        CHECK(after == named + 1);
        CHECK(sim.society().record.back().kind == RecordKind::Named);
        CHECK(sim.society().record.back().text.find("Orm") != std::string::npos);
        // The same name again, or none, changes nothing.
        sim.apply(Command::rename(NameKind::Place, id, "Karth"));
        sim.apply(Command::rename(NameKind::Place, id, "   "));
        sim.apply(Command::rename(NameKind::Place, id + 1000, "Nowhere"));
        sim.apply(Command::rename(NameKind::Volcano, -1, "Nowhere"));
        sim.apply(Command::rename(NameKind::Person, 1 << 20, "Nobody"));
        Command odd = Command::rename(NameKind::Place, id, "Nowhere");
        odd.act = kLastNameKind + 1;
        sim.apply(odd);
        size_t again = 0;
        for (const RecordEntry &e : sim.society().record) again += e.kind == RecordKind::Named;
        CHECK(again == after);
        // And the new name survives a save.
        const std::vector<uint8_t> bytes = sim.save();
        Simulation copy;
        std::string error;
        REQUIRE(copy.load(bytes.data(), bytes.size(), error));
        CHECK(copy.society().group(id)->name == "Karth");
        CHECK(copy.society().group(id)->renamed);
    }
    SUBCASE("renaming a region: its places and the ground in it take the new name, and it survives a save") {
        // A village away from the homeland, whose place is named for its region.
        int far = g.cell;
        for (int step = 0; step < 8; ++step) far = grid.neighbor(grid.neighbor_begin(far));
        const Vec3 at = grid.center(far);
        const std::string old = region_name(1, at);
        Group away = g;
        away.id = 1 << 20;
        away.cell = far;
        away.extent.clear();
        away.place = "the open land of " + old;
        s.groups.push_back(away);
        sim.apply(Command::rename(NameKind::Region, -1, "Vellmark", at));
        CHECK(sim.society().names.regions.at(region_at(at)) == "Vellmark");
        CHECK(region_name(1, at, &sim.society().names) == "Vellmark");
        CHECK(sim.society().group(away.id)->place == "the open land of Vellmark");
        s.groups.pop_back();  // made up for the test: the save holds only the game's own
        CHECK(sim.society().record.back().text == "You call " + old + " Vellmark.");
        const std::vector<uint8_t> bytes = sim.save();
        Simulation copy;
        std::string error;
        REQUIRE(copy.load(bytes.data(), bytes.size(), error));
        CHECK(copy.society().names.regions.at(region_at(at)) == "Vellmark");
        CHECK(copy.state_hash() == sim.state_hash());
    }
    SUBCASE("renaming a volcano and a fault, and a Great Person") {
        const GroundMap *ground = sim.ground();
        REQUIRE(ground != nullptr);
        REQUIRE(!ground->volcanoes.empty());
        REQUIRE(!ground->faults.empty());
        const std::string before = feature_name(*ground, 1, UpheavalKind::Eruption, 0);
        sim.apply(Command::rename(NameKind::Volcano, 0, "Mount Hollin"));
        CHECK(feature_name(*ground, 1, UpheavalKind::Eruption, 0, &sim.society().names) == "Mount Hollin");
        CHECK(sim.society().record.back().text == "You call " + before + " Mount Hollin.");
        sim.apply(Command::rename(NameKind::Fault, 0, "the Long Crack"));
        CHECK(feature_name(*ground, 1, UpheavalKind::Quake, 0, &sim.society().names) == "the Long Crack");
        CHECK(feature_name(*ground, 1, UpheavalKind::Eruption, 0, &sim.society().names) == "Mount Hollin");  // each its own
        GreatPerson life{g.id, g.cell, 0, 0, "Aru", "home", 0};
        s.lives.push_back(life);
        sim.apply(Command::rename(NameKind::Person, static_cast<int32_t>(s.lives.size()) - 1, "Ama"));
        CHECK(sim.society().lives.back().name == "Ama");
        const std::vector<uint8_t> bytes = sim.save();
        Simulation copy;
        std::string error;
        REQUIRE(copy.load(bytes.data(), bytes.size(), error));
        CHECK(copy.society().names.features.size() == 2);
        CHECK(copy.society().lives.back().name == "Ama");
        CHECK(copy.state_hash() == sim.state_hash());
    }
}
