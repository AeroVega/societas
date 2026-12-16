// Powers That Grow (sim/powers.h): prices by the people a power touches, the
// yearly income and the milestones that scale, and each new power's effect,
// cost and save. Scenarios on the made-up land.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

// The settleable land cell nearest a point that is not on a river, a lake or a coast.
int dry_cell(const Land &l, SocietyWorld &w, double x, double y) {
    int best = -1;
    double best_d = 1e18;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (!l.on_land(c) || w.drainage().river(c) || w.drainage().lake[c] || !w.land(c).settle || w.land(c).coast) continue;
        const double d = std::hypot(l.x(c) - x, l.y(c) - y);
        if (d < best_d) {
            best_d = d;
            best = c;
        }
    }
    return best;
}

// A society that knows the whole made-up land and has mana to spend.
Society known_society(SocietyWorld &w, const Species &sp, double mana = 1000.0) {
    Society s = farming_society(w, sp);
    s.known_km = 4000.0;
    s.mana = mana;
    return s;
}

void season(Society &s, SocietyWorld &w, Species &sp) { advance_society(s, w, sp, s.season_end_years()); }

const RecordEntry *intervention(const Society &s, const std::string &part) {
    for (auto it = s.record.rbegin(); it != s.record.rend(); ++it)
        if (it->kind == RecordKind::Intervention && it->title.find(part) != std::string::npos) return &*it;
    return nullptr;
}

// The society saved and loaded gives the same bytes.
void same_after_save(const Society &s, int cells) {
    ByteWriter wr;
    s.save(wr);
    Society t;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(t.load(rd, cells));
    ByteWriter again;
    t.save(again);
    CHECK(again.bytes() == wr.bytes());
    CHECK(t.springs.size() == s.springs.size());
    CHECK(t.passes.size() == s.passes.size());
    CHECK(t.outbreaks.size() == s.outbreaks.size());
    CHECK(t.spared.size() == s.spared.size());
    CHECK(t.income_total == s.income_total);
}

}  // namespace

TEST_CASE("a power's price grows with the people it touches, slower than they do") {
    CHECK(cost_scale(0.0) == 1.0);
    CHECK(cost_scale(100000.0) == doctest::Approx(3.38).epsilon(0.01));
    CHECK(cost_scale(1.0e6) == doctest::Approx(8.37).epsilon(0.01));
    CHECK(scaled_cost(10.0, 0.0) == 10.0);
    CHECK(scaled_cost(10.0, 100000.0) == doctest::Approx(33.8));
    // Weather over a town costs more than the same weather over empty land.
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = known_society(w, sp);
    const int empty = dry_cell(l, w, -900.0, 0.0), town = dry_cell(l, w, 600.0, 0.0);
    Group &g = add_group(s, w, town, 60000.0, 1.0, 0);
    double people_empty = -1.0, people_town = -1.0;
    const double cheap = weather_cost(s, w, WeatherTool::Rain, w.grid().center(empty), 0, &people_empty);
    const double dear = weather_cost(s, w, WeatherTool::Rain, w.grid().center(town), 0, &people_town);
    CHECK(people_empty == 0.0);
    CHECK(cheap == tool_rules(WeatherTool::Rain).cost);
    CHECK(people_town == doctest::Approx(g.population));
    CHECK(dear == doctest::Approx(scaled_cost(tool_rules(WeatherTool::Rain).cost, g.population)));
    CHECK(dear > 2.5 * cheap);
    // And the cast pays the scaled price.
    s.mana = 100.0;
    REQUIRE(cast_weather(s, w, sp, WeatherTool::Rain, w.grid().center(town), s.season_start_years, 1.0, 0.0));
    CHECK(s.mana == doctest::Approx(100.0 - dear));
}

TEST_CASE("the yearly income follows how many people the world holds and how well its poorest eat") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = known_society(w, sp);
    CHECK(world_income(s).mana == 0.0);
    Group &a = add_group(s, w, dry_cell(l, w, 0.0, 0.0), 5000.0, 1.0, 0);
    a.food_year = 1.0;
    a.well_seasons = 20;
    const Income full = world_income(s);
    CHECK(full.people == 5000.0);
    CHECK(full.poorest == doctest::Approx(1.0));
    CHECK(full.wellbeing == doctest::Approx(1.0));
    CHECK(full.mana == doctest::Approx(powers::kIncomeRate));
    // Hungry: the floor of it still comes, never more for suffering.
    a.food_year = 0.0;
    a.well_seasons = 0;
    const Income hungry = world_income(s);
    CHECK(hungry.wellbeing == doctest::Approx(powers::kIncomeFloor));
    CHECK(hungry.mana < full.mana);
    // Ten times the people, about two and a half times the income.
    a.food_year = 1.0;
    a.well_seasons = 20;
    a.population = 50000.0;
    CHECK(world_income(s).mana == doctest::Approx(full.mana * std::pow(10.0, powers::kScaleExponent)));
    // It is paid at the harvest, with a record each new century.
    a.population = 5000.0;
    const double before = s.mana;
    for (int q = 0; q < people::kSeasons; ++q) season(s, w, sp);
    CHECK(s.income_total > 0.0);
    CHECK(s.income_year > 0.0);
    CHECK(s.mana >= before + s.income_total - 1e-9);
    same_after_save(s, l.grid->cell_count());
}

TEST_CASE("the first town is a milestone, paid once") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = known_society(w, sp, 0.0);
    Group &g = add_group(s, w, dry_cell(l, w, 0.0, 0.0), 9000.0, 1.0, 0);
    g.best_rank = static_cast<int32_t>(SettlementLevel::Town);
    season(s, w, sp);
    CHECK((s.earned & kEarnedTown) != 0);
    CHECK((s.earned & kEarnedCity) == 0);
    const double after = s.mana;
    CHECK(after >= 15.0);
    s.groups.front().best_rank = static_cast<int32_t>(SettlementLevel::Town);
    season(s, w, sp);
    CHECK(s.mana < after + 15.0);  // not again
}

TEST_CASE("a great spring runs to the sea as a river, feeds land along it, draws down wells near it, and is saved") {
    Land l;
    // A dry corner where it can rise.
    l.band(500.0, 700.0, [&](int c) { l.rain[c] = 350.0f; });
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = known_society(w, sp);
    const int c = dry_cell(l, w, 450.0, 0.0);
    REQUIRE(c >= 0);
    REQUIRE(w.land(c).rain_mm < powers::kSpringDryMm);
    // Refused on wet land, and where a river runs.
    const int wet = dry_cell(l, w, -600.0, 0.0);
    const PowerPlan refused = plan_power(s, w, powers::kSpringTool, w.grid().center(wet), true, s.season_start_years);
    if (w.land(wet).rain_mm >= powers::kSpringDryMm) CHECK_FALSE(refused.valid);
    add_group(s, w, c, 800.0, 1.0, 0);
    const PowerPlan pv = plan_power(s, w, powers::kSpringTool, w.grid().center(c), true, s.season_start_years);
    REQUIRE_MESSAGE(pv.valid, pv.reason);
    CHECK_FALSE(pv.summary.empty());
    CHECK_FALSE(pv.cells.empty());
    CHECK(pv.base_cost == powers::kSpringCost);
    CHECK(pv.cost == doctest::Approx(scaled_cost(pv.base_cost, pv.people)));
    CHECK(pv.cost >= pv.base_cost);
    const double flow_before = w.drainage().flow_km3[c];
    const double feeds_before = w.land(c).farm();
    const double mana = s.mana;
    REQUIRE(use_power(s, w, sp, pv, s.season_start_years));
    CHECK(s.mana == doctest::Approx(mana - pv.cost));
    REQUIRE(s.springs.size() == 1);
    const RecordEntry *e = intervention(s, "spring");
    REQUIRE(e != nullptr);
    CHECK(e->open);
    // The world reads it as a river (the simulation rebuilds the world, then syncs).
    SocietyWorld after;
    l.world(after);
    sync_powers(s, after);
    CHECK(after.drainage().flow_km3[c] == doctest::Approx(flow_before + powers::kSpringKm3).epsilon(0.01));
    const double once = after.drainage().flow_km3[c];
    sync_powers(s, after);  // again, as a pass does: the water is not added twice
    CHECK(after.drainage().flow_km3[c] == once);
    CHECK(after.land(c).farm() > feeds_before);
    // Off its course, nearby, the wells are lower.
    int off = -1;
    for (int k = 0; k < l.grid->cell_count(); ++k) {
        if (!after.land(k).land || std::find(pv.cells.begin(), pv.cells.end(), k) != pv.cells.end() || k == c) continue;
        const double km = after.distance_km(c, k);
        if (km > 60.0 && km < 0.9 * powers::kSpringDrawKm) {
            off = k;
            break;
        }
    }
    REQUIRE(off >= 0);
    CHECK(after.spring_draw(off) > 0.0);
    CHECK(after.land(off).fields <= w.land(off).fields);
    // A second one at the same place is refused.
    CHECK_FALSE(plan_power(s, after, powers::kSpringTool, after.grid().center(c), true, s.season_start_years).valid);
    same_after_save(s, l.grid->cell_count());
}

TEST_CASE("a pass opened makes high ground quicker to cross; closed, slower; both saved") {
    Land l;
    l.band(0.0, 450.0, [&](int c) { l.elev[c] = 2400.0f; });
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = known_society(w, sp);
    add_group(s, w, dry_cell(l, w, -500.0, 0.0), 2000.0, 1.0, 0);
    add_group(s, w, dry_cell(l, w, 500.0, 0.0), 2000.0, 1.0, 0);
    const int c = l.at(0.0, 0.0);
    REQUIRE(w.height_m(c) > 600.0);
    // Refused on low, gentle ground.
    CHECK_FALSE(plan_power(s, w, powers::kPassTool, w.grid().center(dry_cell(l, w, -800.0, 0.0)), true, 0.0).valid);
    const double days = w.travel(c);
    const PowerPlan open = plan_power(s, w, powers::kPassTool, w.grid().center(c), true, s.season_start_years);
    REQUIRE_MESSAGE(open.valid, open.reason);
    CHECK(open.base_cost == powers::kPassCost);
    CHECK(open.cost >= open.base_cost);
    CHECK(open.cells.front() == c);
    CHECK(w.travel(c) == days);  // planning leaves the world as it was
    REQUIRE(use_power(s, w, sp, open, s.season_start_years));
    sync_powers(s, w);
    CHECK(w.travel(c) == doctest::Approx(std::max(0.25, days * powers::kPassOpen)).epsilon(0.01));
    REQUIRE(intervention(s, "pass opened") != nullptr);
    CHECK_FALSE(plan_power(s, w, powers::kPassTool, w.grid().center(c), true, s.season_start_years).valid);
    // Closed again, by a rockfall: slower than it ever was.
    const PowerPlan close = plan_power(s, w, powers::kPassTool, w.grid().center(c), false, s.season_start_years);
    REQUIRE_MESSAGE(close.valid, close.reason);
    REQUIRE(use_power(s, w, sp, close, s.season_start_years));
    sync_powers(s, w);
    CHECK(w.travel(c) == doctest::Approx(days * powers::kPassClosed).epsilon(0.01));
    same_after_save(s, l.grid->cell_count());
}

TEST_CASE("a plague kills in its place, is carried to neighbours, ends, and spares those it struck") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = known_society(w, sp);
    const int a = dry_cell(l, w, 0.0, 0.0), b = dry_cell(l, w, 110.0, 0.0), far = dry_cell(l, w, -1000.0, 0.0);
    add_group(s, w, a, 4000.0, 2.0, 0);
    add_group(s, w, b, 3000.0, 2.0, 0);
    add_group(s, w, far, 3000.0, 2.0, 0);
    REQUIRE(w.distance_km(a, b) < powers::kNearKm);
    Society control = s;
    const int32_t origin = s.groups.front().id;
    const PowerPlan pv = plan_power(s, w, powers::kPlagueTool, w.grid().center(a), true, s.season_start_years);
    REQUIRE_MESSAGE(pv.valid, pv.reason);
    CHECK(pv.base_cost == powers::kPlagueCost);
    CHECK(pv.people > 4000.0);  // the place, and those in its way by the chance it reaches them
    CHECK(pv.people < 4000.0 + 3000.0 + 3000.0);
    CHECK(pv.cost == doctest::Approx(scaled_cost(pv.base_cost, pv.people)));
    REQUIRE(pv.effects.size() >= 2);
    CHECK(pv.effects.front().group == origin);
    CHECK(pv.effects.front().after < pv.effects.front().before);
    // The neighbour is in its way, by a chance under one; the far village is not listed.
    bool near_listed = false, far_listed = false;
    for (const auto &fx : pv.effects) {
        if (fx.group == s.groups[1].id) near_listed = fx.chance > 0.0 && fx.chance < 1.0;
        far_listed = far_listed || fx.group == s.groups[2].id;
    }
    CHECK(near_listed);
    CHECK_FALSE(far_listed);
    REQUIRE(use_power(s, w, sp, pv, s.season_start_years));
    CHECK_FALSE(plan_power(s, w, powers::kPlagueTool, w.grid().center(b), true, s.season_start_years).valid);  // one at a time
    for (int q = 0; q < powers::kSickSeasons; ++q) {
        season(s, w, sp);
        season(control, w, sp);
    }
    const double sick = s.group(origin)->population, well = control.group(origin)->population;
    std::printf("plague: origin %.0f against %.0f without it (%.1f%%)\n", sick, well, 100.0 * sick / well);
    CHECK(sick < 0.9 * well);
    CHECK(sick > 0.75 * well);
    // It runs out; the record is closed with its toll; those it struck are spared.
    for (int q = 0; q < 40 && s.outbreaks.front().active(); ++q) season(s, w, sp);
    const Outbreak &o = s.outbreaks.front();
    CHECK_FALSE(o.active());
    CHECK(o.toll > 0.0);
    // Every place it reached was carried there from one already sick, a step further out.
    for (const auto &k : o.cases) {
        if (k.group == origin) {
            CHECK(k.hop == 0);
            continue;
        }
        const Outbreak::Case *src = o.case_of(k.from);
        REQUIRE(src != nullptr);
        CHECK(k.hop == src->hop + 1);
        CHECK(k.hop <= powers::kMaxHops);
        CHECK(k.season > src->season);
    }
    const RecordEntry *e = s.entry(o.record);
    REQUIRE(e != nullptr);
    CHECK_FALSE(e->open);
    CHECK(e->effect.find("run its course") != std::string::npos);
    // A full record keeps what the plague traced, though it is closed.
    for (size_t i = 0; i < 2 * society::kMaxRecord; ++i) {
        RecordEntry filler;
        filler.years = s.season_start_years;
        filler.kind = RecordKind::Milestone;
        filler.title = "filler";
        s.add(filler);
    }
    CHECK(s.entry(o.record) != nullptr);
    const PowerPlan again = plan_power(s, w, powers::kPlagueTool, w.grid().center(a), true, s.season_start_years);
    CHECK_FALSE(again.valid);
    CHECK(again.reason.find("spared") != std::string::npos);
    same_after_save(s, l.grid->cell_count());
}

TEST_CASE("a blight takes part of the crop for six seasons, only from farms") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = known_society(w, sp);
    const int a = dry_cell(l, w, 0.0, 0.0);
    Group &g = add_group(s, w, a, 3000.0, 2.0, 0);
    REQUIRE(g.way == Way::Farming);
    const int32_t id = g.id;
    // A herding people's place has no crop to lose.
    Society herders = s;
    herders.groups.front().way = Way::Herding;
    const PowerPlan no = plan_power(herders, w, powers::kBlightTool, w.grid().center(a), true, 0.0);
    CHECK_FALSE(no.valid);
    Society control = s;
    const PowerPlan pv = plan_power(s, w, powers::kBlightTool, w.grid().center(a), true, s.season_start_years);
    REQUIRE_MESSAGE(pv.valid, pv.reason);
    CHECK(pv.base_cost == powers::kBlightCost);
    CHECK(pv.effects.front().after == doctest::Approx(pv.effects.front().before * (1.0 - powers::kBlightLoss)));
    const int64_t from = s.season;
    REQUIRE(use_power(s, w, sp, pv, s.season_start_years));
    const Group &blighted = *s.group(id);
    CHECK(blight_loss(s, blighted, from) == powers::kBlightLoss);
    CHECK(blight_loss(s, blighted, from + powers::kBlightSeasons - 1) == powers::kBlightLoss);
    CHECK(blight_loss(s, blighted, from + powers::kBlightSeasons) == 0.0);
    CHECK(blight_loss(control, *control.group(id), from) == 0.0);
    for (int q = 0; q < powers::kBlightSeasons; ++q) {
        season(s, w, sp);
        season(control, w, sp);
    }
    const double kept = s.group(id)->stores + s.group(id)->population, would = control.group(id)->stores + control.group(id)->population;
    std::printf("blight: stores and people %.0f against %.0f without it\n", kept, would);
    CHECK(kept < would);
    same_after_save(s, l.grid->cell_count());
}

TEST_CASE("a wet decade raises the coming harvest of dry farms in reach, and costs by the people") {
    Land l;
    l.band(0.0, 900.0, [&](int c) { l.rain[c] = 300.0f; });
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = known_society(w, sp);
    add_group(s, w, dry_cell(l, w, 0.0, 0.0), 3000.0, 1.0, 0);
    const Vec3 at = w.grid().center(s.groups.front().cell);
    const ToolPreview pv = preview_weather(s, w, sp, WeatherTool::WetDecade, at, s.season_start_years, 1.0, 0.0);
    REQUIRE_MESSAGE(pv.valid, pv.reason);
    CHECK(pv.years == tool_rules(WeatherTool::WetDecade).years);
    CHECK(pv.base_cost == tool_rules(WeatherTool::WetDecade).cost);
    CHECK(pv.cost == doctest::Approx(scaled_cost(pv.base_cost, pv.people)));
    const auto it = std::find_if(pv.effects.begin(), pv.effects.end(), [&](const ToolPreview::Effect &e) { return e.group == s.groups.front().id; });
    REQUIRE(it != pv.effects.end());
    CHECK(it->after > it->before);
    REQUIRE(cast_weather(s, w, sp, WeatherTool::WetDecade, at, s.season_start_years, 1.0, 0.0));
    REQUIRE(!s.events.empty());
    CHECK(s.events.front().end_years - s.events.front().start_years ==
          doctest::Approx(10.0 * s.season_years * people::kSeasons));
}

namespace {

std::vector<uint8_t> read_file(const char *path) {
    std::vector<uint8_t> bytes;
    if (FILE *fp = std::fopen(path, "rb")) {
        uint8_t buf[1 << 16];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), fp)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
        std::fclose(fp);
    }
    return bytes;
}

void print_plan(const char *what, const PowerPlan &pv) {
    std::printf("\n== %s: %s\n   cost %.1f (base %.0f, %.0f people touched)\n   %s\n", what, pv.name.c_str(), pv.cost, pv.base_cost,
                pv.people, pv.summary.c_str());
    for (size_t i = 0; i < pv.effects.size() && i < 6; ++i) {
        const auto &fx = pv.effects[i];
        std::printf("   - %s%s: %.0f people, %.1f -> %.1f, chance %.0f%%%s%s\n", fx.place.c_str(), fx.loses ? " (pays)" : "", fx.people,
                    fx.before, fx.after, fx.chance * 100.0, fx.note.empty() ? "" : "; ", fx.note.c_str());
    }
}

void print_weather(const char *what, const ToolPreview &pv) {
    std::printf("\n== %s: cost %.1f (base %.0f, %.0f people touched)\n   %s\n", what, pv.cost, pv.base_cost, pv.people, pv.summary.c_str());
    int shown = 0;
    for (const auto &fx : pv.effects) {
        if (shown >= 6) break;
        if (std::fabs(fx.food_after - fx.food_before) < 0.01) continue;
        std::printf("   - %s%s: %.0f people, food %.2f -> %.2f years, harvest %.2f -> %.2f\n", fx.place.c_str(), fx.downwind ? " (downwind)" : "",
                    fx.people, fx.food_before, fx.food_after, fx.before, fx.after);
        ++shown;
    }
}

}  // namespace

// Each new power once on a save (SOCIETAS_LOAD, the planetwide save), with its
// preview, then 20 years and what the record traced (run with --no-skip).
TEST_CASE("each new power on a save (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("SOCIETAS_LOAD");
    REQUIRE(path);
    const std::vector<uint8_t> bytes = read_file(path);
    Simulation sim;
    std::string error;
    REQUIRE_MESSAGE(sim.load(bytes.data(), bytes.size(), error), error);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    Society &s = const_cast<Society &>(sim.society());
    SocietyWorld &w = sim.society_world_mut();
    const double start_years = s.season_start_years;
    std::printf("%s: year %.0f, %.0f people in %zu places, %.1f mana, income %.2f a year now\n", path, start_years, s.population(),
                s.groups.size(), s.mana, world_income(s).mana * s.mana_scale);
    const double mana_in_save = s.mana;
    s.mana = 5000.0;
    std::vector<const Group *> by_size;
    for (const Group &g : s.groups) by_size.push_back(&g);
    std::sort(by_size.begin(), by_size.end(), [](const Group *a, const Group *b) { return a->population > b->population; });
    std::vector<int32_t> used;
    auto far_from_used = [&](int cell) {
        for (const int32_t c : used)
            if (w.distance_km(c, cell) < 900.0) return false;
        return true;
    };
    // The four decades over four large farming places far apart.
    const WeatherTool decades[] = {WeatherTool::WetDecade, WeatherTool::DryDecade, WeatherTool::WarmDecade, WeatherTool::ColdDecade};
    const char *decade_names[] = {"a wet decade", "a dry decade", "a warm decade", "a cold decade"};
    int d = 0;
    for (const Group *g : by_size) {
        if (d >= 4) break;
        if (g->way != Way::Farming || !far_from_used(g->cell)) continue;
        const Vec3 at = w.grid().center(g->cell);
        const ToolPreview pv = sim.preview_weather(decades[d], at, 0);
        if (!pv.valid) continue;
        print_weather(decade_names[d], pv);
        const double m = s.mana;
        sim.apply(Command::climate(static_cast<int>(decades[d]), at, 0));
        std::printf("   paid %.1f\n", m - s.mana);
        used.push_back(g->cell);
        ++d;
    }
    // Plague on the largest place; blight on the largest farming place of another people.
    const Group *city = by_size.front();
    const int32_t city_people = city->people;
    PowerPlan pv = sim.plan_power(powers::kPlagueTool, w.grid().center(city->cell));
    print_plan("plague", pv);
    if (pv.valid) sim.apply(Command::power(powers::kPlagueTool, w.grid().center(city->cell)));
    for (const Group *g : by_size)
        if (g->way == Way::Farming && g->people != city_people) {
            pv = sim.plan_power(powers::kBlightTool, w.grid().center(g->cell));
            if (!pv.valid) continue;
            print_plan("blight", pv);
            sim.apply(Command::power(powers::kBlightTool, w.grid().center(g->cell)));
            break;
        }
    // A spring in dry country near one of the large places, the one feeding most.
    PowerPlan best_spring;
    double best_gain = 0.0;
    int tried = 0, dry = 0;
    std::map<std::string, int> why;
    for (const Group *g : by_size) {
        if (tried > 600) break;
        for (const int c : w.rings(g->cell, 6)) {
            if (!w.land(c).land || w.land(c).rain_mm >= powers::kSpringDryMm || w.drainage().flow_km3[c] > powers::kSpringStreamKm3) continue;
            ++tried;
            if (w.land(c).rain_mm < powers::kSpringDryMm) ++dry;
            const PowerPlan p = sim.plan_power(powers::kSpringTool, w.grid().center(c));
            if (!p.valid) {
                ++why[p.reason.substr(0, 40)];
                continue;
            }
            double gain = 1e-6;  // the first valid one, unless one feeds more along its course
            for (const auto &fx : p.effects) gain += std::max(0.0, fx.after - fx.before);
            if (gain > best_gain) {
                best_gain = gain;
                best_spring = p;
            }
        }
    }
    std::printf("\nspring: %d sites tried, %d dry\n", tried, dry);
    for (const auto &[r, n] : why) std::printf("   %5d  %s\n", n, r.c_str());
    print_plan("spring", best_spring);
    if (best_spring.valid) sim.apply(Command::power(powers::kSpringTool, best_spring.center));
    // A pass through high ground between places, the one that changes most.
    PowerPlan best_pass;
    double best_change = 0.0;
    tried = 0;
    for (const Group *g : by_size) {
        if (tried > 120) break;
        for (const int c : w.rings(g->cell, 3)) {
            if (!w.land(c).land || (w.height_m(c) <= 600.0 && w.slope_m_per_km(c) <= 12.0)) continue;
            ++tried;
            const PowerPlan p = sim.plan_power(powers::kPassTool, w.grid().center(c));
            if (!p.valid || p.effects.empty()) continue;
            double change = 0.0;
            for (const auto &fx : p.effects) change += std::fabs((fx.after < 0 ? 100.0 : fx.after) - (fx.before < 0 ? 100.0 : fx.before));
            if (change > best_change) {
                best_change = change;
                best_pass = p;
            }
            if (tried > 120) break;
        }
    }
    print_plan("pass", best_pass);
    if (best_pass.valid) sim.apply(Command::power(powers::kPassTool, best_pass.center, true));
    const double spent = 5000.0 - s.mana;
    std::printf("\nspent %.1f on %d decades and the powers (the save held %.1f)\n", spent, d, mana_in_save);
    // Twenty years on.
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const auto clock0 = std::chrono::steady_clock::now();
    while (sim.society().season_start_years < start_years + 21.0) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
    }
    std::printf("\n%.0f years on (%.1f min): %.0f people, %.1f mana from income since\n", sim.society().season_start_years - start_years,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - clock0).count() / 60.0, sim.society().population(),
                sim.society().income_total);
    for (const RecordEntry &e : sim.society().record) {
        if (e.years < start_years || (e.kind != RecordKind::Intervention && e.kind != RecordKind::Mana)) continue;
        std::printf("\n[%s, year %.0f%s] %s\n  %s\n", e.kind == RecordKind::Mana ? "mana" : "yours", e.years, e.open ? ", open" : "",
                    e.title.c_str(), e.text.c_str());
        if (!e.effect.empty()) std::printf("  Effect: %s\n", e.effect.c_str());
        if (!e.next.empty()) std::printf("  Next: %s\n", e.next.c_str());
    }
}
