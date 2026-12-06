// Sprint 10 diagnostics on the default world (seed 1): where a notch through
// a ridge, or higher ground beside a floodplain, would matter at the map's
// real scale, and what the people do with it, edit against no edit.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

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

// The cheapest route cost between two cells (days on easy ground).
double route_cost(SocietyWorld &w, int a, int b, double cap = 200.0) {
    w.search({a}, cap);
    return w.searched_cost(b);
}

void print_since(const Simulation &sim, double t0, int32_t from_id) {
    for (const RecordEntry &e : sim.society().record)
        if (e.id >= from_id && (e.kind == RecordKind::Ground || e.kind == RecordKind::Deposit || e.cause_record >= 0 ||
                                e.kind == RecordKind::Contact || e.kind == RecordKind::People || e.kind == RecordKind::Moved))
            std::printf("    y%6.1f [%d] %s (cause_record %d)\n", e.years - t0, (int)e.kind, e.title.c_str(), e.cause_record);
}

}  // namespace

TEST_CASE("sprint 10: narrow ridges between low land on the default world (diagnostic)" * doctest::skip()) {
    Simulation sim;
    default_world(sim);
    const double t0 = sim.time_years();
    run_to(sim, t0, 150.0);
    SocietyWorld &w = sim.society_world_mut();
    const Society &s = sim.society();
    const HexGrid &g = w.grid();
    const double sea = w.sea();
    struct Cand {
        int c, a, b;
        double through, around, after;
    };
    std::vector<Cand> cands;
    for (int c = 0; c < g.cell_count(); ++c) {
        if (w.distance_km(w.home(), g.center(c)) > s.known_km || w.elevation()[c] <= sea) continue;
        if (w.travel(c) < 2.0) continue;
        // Two low neighbours not next to each other.
        for (int e1 = g.neighbor_begin(c); e1 < g.neighbor_end(c); ++e1)
            for (int e2 = e1 + 1; e2 < g.neighbor_end(c); ++e2) {
                const int a = g.neighbor(e1), b = g.neighbor(e2);
                if (w.elevation()[a] <= sea || w.elevation()[b] <= sea) continue;
                if (w.travel(a) > 1.6 || w.travel(b) > 1.6) continue;
                bool adj = false;
                for (int e = g.neighbor_begin(a); e < g.neighbor_end(a); ++e) adj = adj || g.neighbor(e) == b;
                if (adj || e2 - e1 < 2 || e2 - e1 > 4) continue;
                const double through = route_cost(w, a, b);
                cands.push_back({c, a, b, through, 0.0, 0.0});
            }
    }
    std::printf("ridge candidates: %zu\n", cands.size());
    // How much a 500 m notch (centre) would save on the a-b crossing.
    std::sort(cands.begin(), cands.end(), [](const Cand &x, const Cand &y) { return x.through > y.through; });
    std::set<int> seen;
    int shown = 0;
    for (const Cand &k : cands) {
        if (seen.count(k.c) || shown >= 25) continue;
        seen.insert(k.c);
        double near_km = 1e9;
        for (const Group &gr : s.groups) near_km = std::min(near_km, w.distance_km(gr.cell, k.c));
        std::printf("  ridge %d h=%.0f travel %.2f, a-b route %.1f days, nearest village %.0f km, %s\n", k.c,
                    w.elevation()[k.c] - sea, w.travel(k.c), k.through, near_km, w.place_of(k.c).c_str());
        ++shown;
    }
}

TEST_CASE("sprint 10: a notch and a refuge on the default world, against no edit (diagnostic)" * doctest::skip()) {
    const char *env_cell = std::getenv("NOTCH_CELL");
    const char *env_year = std::getenv("EDIT_YEAR");
    const char *env_mode = std::getenv("EDIT_MODE");   // "lower" or "raise"
    const char *env_strokes = std::getenv("EDIT_STROKES");
    const char *env_span = std::getenv("RUN_YEARS");
    REQUIRE(env_cell != nullptr);
    const int cell = std::atoi(env_cell);
    const double edit_year = env_year ? std::atof(env_year) : 150.0;
    const bool raise = env_mode && std::string(env_mode) == "raise";
    const int strokes = env_strokes ? std::atoi(env_strokes) : 3;
    const double span = env_span ? std::atof(env_span) : 150.0;
    Simulation a, b;
    default_world(a);
    default_world(b);
    const double t0 = a.time_years();
    run_to(a, t0, edit_year);
    run_to(b, t0, edit_year);
    const Vec3 at = a.grid().center(cell);
    int32_t from_id = a.society().next_record;
    {
        SocietyWorld &w = a.society_world_mut();
        std::printf("before: cell %d h=%.0f travel %.2f river %d flood ground %d, %s\n", cell, w.elevation()[cell] - w.sea(),
                    w.travel(cell), int(w.drainage().river(cell)), int(w.land(cell).river && w.land(cell).floodplain > 0.0),
                    w.place_of(cell).c_str());
    }
    double paid = 0.0;
    for (int i = 0; i < strokes; ++i) {
        const ShapePlan p = a.plan_shape(at, raise, 200.0);
        std::printf("  stroke %d: valid %d cost %.1f mana %.1f days %.2f -> %.2f %s %s\n", i, int(p.valid), p.cost,
                    a.society().mana, p.days_before, p.days_after, p.summary.c_str(), p.reason.c_str());
        // The diagnostic pays for the stroke whatever the mana (what matters here is the people's answer).
        Society &so = const_cast<Society &>(a.society());
        if (so.mana < p.cost) so.mana = p.cost;
        paid += p.cost;
        a.apply(Command::shape_land(at, raise, 200.0));
        Society &sb = const_cast<Society &>(b.society());
        sb.mana = a.society().mana;  // the same mana both sides, so only the land differs
    }
    {
        SocietyWorld &w = a.society_world_mut();
        std::printf("after: cell %d h=%.0f travel %.2f river %d flood ground %d; paid %.1f mana\n", cell,
                    w.elevation()[cell] - w.sea(), w.travel(cell), int(w.drainage().river(cell)),
                    int(w.land(cell).river && w.land(cell).floodplain > 0.0), paid);
    }
    run_to(a, t0, edit_year + span);
    run_to(b, t0, edit_year + span);
    auto summary = [&](const char *tag, Simulation &sim) {
        const Society &s = sim.society();
        std::printf("%s: %zu groups, %zu peoples, %zu contacts, pop %.0f\n", tag, s.groups.size(), s.peoples.size(),
                    s.contacts.size(), s.population());
        for (const Contact &k : s.contacts) {
            bool through = false;
            for (int c : k.path) through = through || c == cell;
            std::printf("  contact %d-%d cost %.1f state %d current %d through %d\n", k.a, k.b, k.cost, (int)k.state,
                        int(k.current), int(through));
        }
        int near = 0;
        for (const Group &gr : s.groups)
            if (sim.society_world().distance_km(gr.cell, cell) < 120.0) ++near;
        std::printf("  villages within 120 km of the edit: %d\n", near);
        for (const LandEdit &e : s.land_edits)
            std::printf("  edit %d route_record %d settle_record %d route_before %d\n", e.id, e.route_record, e.settle_record,
                        int(e.route_before));
    };
    summary("EDIT", a);
    print_since(a, t0, from_id);
    summary("NO EDIT", b);
    print_since(b, t0, from_id);
}

TEST_CASE("sprint 10: barriers a notch could open, seeds 1 to 6 (diagnostic)" * doctest::skip()) {
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        Simulation sim;
        WorldConfig cfg;
        cfg.seed = seed;
        cfg.use_presets = true;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::of(CommandType::Commit));
        sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        sim.apply(Command::set_speed(society::kLastSpeedIndex));
        sim.apply(Command::set_paused(false));
        const double t0 = sim.time_years();
        run_to(sim, t0, 120.0);
        SocietyWorld &w = sim.society_world_mut();
        const Society &s = sim.society();
        const HexGrid &g = w.grid();
        const double sea = w.sea();
        struct Bar {
            int a, b, top;
            double cost, gain;
        };
        std::vector<Bar> bars;
        int considered = 0;
        double best_ratio = 0.0;
        for (int a = 0; a < g.cell_count(); ++a) {
            if (w.distance_km(w.home(), g.center(a)) > s.known_km || w.elevation()[a] <= sea || w.travel(a) > 1.5) continue;
            ++considered;
            const std::vector<int32_t> ring = w.rings(a, 3);
            w.search({a}, 60.0);
            for (const int32_t b : ring) {
                if (b <= a || w.elevation()[b] <= sea || w.travel(b) > 1.5) continue;
                const double km = w.distance_km(a, b);
                if (km < 70.0) continue;
                const double cost = w.searched_cost(b);
                const double straight = km / 28.0;
                if (cost < 1e9) best_ratio = std::max(best_ratio, cost / straight);
                if (!(cost > 2.0 * straight) || cost > 59.0) continue;
                // The highest cell on the straight line between them.
                int top = -1;
                for (int k = 1; k < 8; ++k) {
                    const Vec3 p = normalize(g.center(a) * (1.0 - k / 8.0) + g.center(b) * (k / 8.0));
                    const int c = g.cell_at(p);
                    if (top < 0 || w.elevation()[c] > w.elevation()[top]) top = c;
                }
                bars.push_back({a, b, top, cost, cost / straight});
            }
        }
        std::sort(bars.begin(), bars.end(), [](const Bar &x, const Bar &y) { return x.gain > y.gain; });
        std::printf("considered %d, best ratio %.2f\n", considered, best_ratio);
        std::printf("seed %llu: %zu groups, %zu peoples, known %.0f km, barriers %zu\n", (unsigned long long)seed,
                    s.groups.size(), s.peoples.size(), s.known_km, bars.size());
        std::set<int> tops;
        for (const Bar &k : bars) {
            if (tops.count(k.top) || tops.size() >= 6) continue;
            tops.insert(k.top);
            double near_km = 1e9;
            for (const Group &gr : s.groups) near_km = std::min(near_km, w.distance_km(gr.cell, k.top));
            std::printf("  top %d h=%.0f travel %.2f: %d-%d %.0f km apart, route %.1f days (x%.1f), nearest village %.0f km, %s\n",
                        k.top, w.elevation()[k.top] - sea, w.travel(k.top), k.a, k.b, w.distance_km(k.a, k.b), k.cost, k.gain,
                        near_km, w.place_of(k.top).c_str());
        }
    }
}

// For each high district in the known land: lower it as three full strokes
// would (500 m at the centre, 250 m around), rebuild the world, and count the
// village pairs whose route crosses one of the society's thresholds.
TEST_CASE("sprint 10: notches that change who can reach whom (diagnostic)" * doctest::skip()) {
    const char *env_year = std::getenv("SCAN_YEAR");
    const double year = env_year ? std::atof(env_year) : 300.0;
    Simulation sim;
    default_world(sim);
    const double t0 = sim.time_years();
    run_to(sim, t0, year);
    SocietyWorld &w = sim.society_world_mut();
    const Society &s = sim.society();
    const HexGrid &g = w.grid();
    const double sea = w.sea();
    const double thresholds[] = {peoples::kTouchCost, peoples::kRaidCost, peoples::kPioneerCost, peoples::kContactCost};
    std::vector<int> cells;
    for (const Group &gr : s.groups) cells.push_back(gr.cell);
    auto costs = [&](SocietyWorld &ww) {
        std::vector<double> out;
        for (size_t i = 0; i < cells.size(); ++i) {
            ww.search({cells[i]}, 40.0);
            for (size_t j = i + 1; j < cells.size(); ++j) out.push_back(ww.searched_cost(cells[j]));
        }
        return out;
    };
    const std::vector<double> base = costs(w);
    std::vector<uint16_t> th(sim.normal_temperature()), rh(sim.normal_rain());
    struct Hit {
        int cell;
        int crossings;
        double saved;
    };
    std::vector<Hit> hits;
    int tried = 0;
    for (int c = 0; c < g.cell_count(); ++c) {
        if (w.distance_km(w.home(), g.center(c)) > s.known_km || w.elevation()[c] <= sea + 700.0) continue;
        if (w.travel(c) < 1.8) continue;
        bool near_group = false;
        for (int gc : cells) near_group = near_group || w.distance_km(gc, c) < 200.0;
        if (!near_group) continue;
        if (++tried > 160) break;
        std::vector<float> elev = w.elevation();
        elev[c] = static_cast<float>(std::max(sea + 5.0, elev[c] - 500.0));
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const int k = g.neighbor(e);
            if (elev[k] > sea) elev[k] = static_cast<float>(std::max(sea + 5.0, elev[k] - 250.0));
        }
        SocietyWorld w2;
        w2.build(sim.grid_ptr(), elev, sea, w.radius_km(), sim.config().seed, th, rh, w.home(), s.diversions);
        const std::vector<double> after = costs(w2);
        int crossings = 0;
        double saved = 0.0;
        for (size_t i = 0; i < base.size(); ++i) {
            for (double t : thresholds)
                if (base[i] > t && after[i] <= t) ++crossings;
            if (base[i] < 1e9 && after[i] < 1e9) saved = std::max(saved, base[i] - after[i]);
        }
        hits.push_back({c, crossings, saved});
    }
    std::sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) {
        return a.crossings != b.crossings ? a.crossings > b.crossings : a.saved > b.saved;
    });
    std::printf("year %.0f: %zu villages, tried %d high districts\n", year, cells.size(), tried);
    for (size_t i = 0; i < hits.size() && i < 12; ++i) {
        const int c = hits[i].cell;
        std::printf("  cell %d h=%.0f travel %.2f: %d threshold crossings, up to %.1f days saved, %s\n", c,
                    w.elevation()[c] - sea, w.travel(c), hits[i].crossings, hits[i].saved, w.place_of(c).c_str());
    }
}

namespace {

// Seed 1 with a ridge raised in Part 1 across the way from the homeland to
// its dry plain: `height` m with the Part 1 brush, `half_km` each side.
void ridge_world(Simulation &sim, double height, double half_km, double offset) {
    Simulation probe;
    default_world(probe);
    const Vec3 o = probe.species().origin, p = probe.species().plain;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    const double R = sim.params().radius_km;
    const Vec3 axis = normalize(cross(o, p));
    const double span = angle_between(o, p);
    const double a = span * offset;
    const Vec3 m = normalize(o * std::cos(a) + normalize(p - o * dot(o, p)) * std::sin(a));
    sim.apply(Command::of(CommandType::BeginStroke));
    for (double t = -half_km; t <= half_km; t += 25.0) {
        BrushStroke b;
        b.kind = BrushKind::Raise;
        b.center = normalize(m * std::cos(t / R) + axis * std::sin(t / R));
        b.radius_km = 45.0;
        b.strength = height;
        sim.apply(Command::stroke(b));
    }
    sim.apply(Command::of(CommandType::EndStroke));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    std::printf("probe origin->plain %.0f km; ridge world origin moved %.0f km, plain moved %.0f km\n", span * R,
                angle_between(o, sim.species().origin) * R, angle_between(p, sim.species().plain) * R);
}

}  // namespace

TEST_CASE("sprint 10: a ridge world from Part 1 (diagnostic)" * doctest::skip()) {
    const double height = std::getenv("RIDGE_M") ? std::atof(std::getenv("RIDGE_M")) : 900.0;
    const double half = std::getenv("RIDGE_HALF_KM") ? std::atof(std::getenv("RIDGE_HALF_KM")) : 300.0;
    const double off = std::getenv("RIDGE_AT") ? std::atof(std::getenv("RIDGE_AT")) : 0.5;
    Simulation sim;
    ridge_world(sim, height, half, off);
    const double t0 = sim.time_years();
    for (double y : {50.0, 150.0, 250.0, 350.0}) {
        run_to(sim, t0, y);
        const Society &s = sim.society();
        std::printf("year %.0f: %zu groups, %zu peoples, %zu contacts, mana %.0f\n", y, s.groups.size(), s.peoples.size(),
                    s.contacts.size(), s.mana);
        for (const Contact &k : s.contacts)
            std::printf("  contact %d-%d cost %.1f state %d current %d\n", k.a, k.b, k.cost, (int)k.state, int(k.current));
        for (const People &p : s.peoples)
            std::printf("  people %d %s: %d groups, way %d, barrier '%s'\n", p.id, p.name.c_str(), p.groups, (int)p.way,
                        p.barrier.c_str());
    }
    // The ridge's crossing on the straight way from the homeland to the plain.
    SocietyWorld &w = sim.society_world_mut();
    const Vec3 o = sim.species().origin, p = sim.species().plain;
    for (int k = 0; k <= 20; ++k) {
        const double f = k / 20.0;
        const Vec3 at = normalize(o * (1.0 - f) + p * f);
        const int c = w.grid().cell_at(at);
        std::printf("  along %.2f: cell %d h=%.0f travel %.2f %s\n", f, c, w.elevation()[c] - w.sea(), w.travel(c),
                    w.place_of(c).c_str());
    }
}

TEST_CASE("sprint 10: where salt can be laid bare on the default world (diagnostic)" * doctest::skip()) {
    Simulation sim;
    default_world(sim);
    const double t0 = sim.time_years();
    run_to(sim, t0, 1.0);
    SocietyWorld &w = sim.society_world_mut();
    const HexGrid &g = w.grid();
    int n = 0, refused = 0;
    std::map<std::string, int> reasons;
    for (int c = 0; c < g.cell_count(); ++c) {
        const double km = w.distance_km(w.home(), g.center(c));
        if (km > 1500.0 || !w.drainage().land[c]) continue;
        const RevealPlan p = sim.plan_reveal(g.center(c));
        if (!p.valid) {
            ++refused;
            reasons[p.reason.substr(0, 40)]++;
            continue;
        }
        ++n;
        std::printf("  salt cell %d at %.0f km: hollow %.1f m, rain %.0f, pet %.0f, %s\n", c, km, p.hollow_m, p.rain_mm, p.pet_mm,
                    w.place_of(c).c_str());
    }
    std::printf("supported %d, refused %d within 1,500 km\n", n, refused);
    for (const auto &[r, k] : reasons) std::printf("  %5d  %s...\n", k, r.c_str());
}
