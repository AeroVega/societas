// Living Resources (sim/living.h): native areas, taming, spread along trade,
// the crop's yield, the plough's draught animal, the power that lets a wild
// kind cross into new land, and the save. Scenarios on the made-up land,
// native areas on real worlds; diagnostics run whole games (--no-skip).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::detail;

namespace {

uint8_t bit(int k) { return static_cast<uint8_t>(1u << k); }

// A society on the made-up land with no wild ranges at all, knowing the whole land.
Society bare_society(SocietyWorld &w, const Species &sp, double mana = 1000.0) {
    Society s = farming_society(w, sp);
    s.living.ranges.clear();
    s.living.firsts.clear();
    s.living.placed = true;
    living::sync_living(s, w, 0.0);
    s.known_km = 4000.0;
    s.mana = mana;
    return s;
}

living::Range range_at(int kind, int cell, double km) {
    living::Range r;
    r.kind = kind;
    r.cell = cell;
    r.radius_km = static_cast<float>(km);
    return r;
}

// A wintered village ready to sow at the end of the lean season, if it may.
Group &ready_village(Society &s, SocietyWorld &w, int cell) {
    Group &g = add_group(s, w, cell, 60.0, 1.0, 0);
    g.way = Way::Foraging;
    g.tamed = 0;
    g.survival.home = Home::Village;
    g.survival.wintered = true;
    g.survival.fire = true;
    return g;
}

void lean_season(Ctx &x, Group &g) {
    const SeasonWeather sw;
    survival_finish(x, g, x.world.land(g.cell), sw, 3);
}

double env_or(const char *name, double fallback) {
    const char *v = std::getenv(name);
    return v && *v ? std::atof(v) : fallback;
}

}  // namespace

TEST_CASE("each wild ancestor has a climate it thrives in") {
    // The cool-country grain on temperate, dry-summer land; not in the tropics' heat or the tundra.
    CHECK(living::fit(living::kCoolGrain, 12.0, 500.0, false) == doctest::Approx(1.0));
    CHECK(living::fit(living::kCoolGrain, 27.0, 500.0, false) == 0.0);
    CHECK(living::fit(living::kCoolGrain, -5.0, 500.0, false) == 0.0);
    // The marsh grain needs water: rain, or a river's floods.
    CHECK(living::fit(living::kMarshGrain, 24.0, 600.0, false) == 0.0);
    CHECK(living::fit(living::kMarshGrain, 24.0, 600.0, true) == doctest::Approx(1.0));
    CHECK(living::fit(living::kMarshGrain, 24.0, 2000.0, false) == doctest::Approx(1.0));
    // The cold-country herd where nothing else grazes.
    CHECK(living::fit(living::kColdHerd, -8.0, 300.0, false) > 0.9);
    CHECK(living::fit(living::kGreatGrazer, -8.0, 300.0, false) == 0.0);
    // Only the great grazer pulls a plough.
    for (int k = 0; k < living::kKinds; ++k) CHECK(living::kind(k).draught == (k == living::kGreatGrazer));
}

TEST_CASE("native areas are decided from the planet's climate and its seed") {
    auto ranges_of = [](uint64_t seed) {
        Simulation sim;
        WorldConfig cfg;
        cfg.seed = seed;
        cfg.use_presets = true;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::of(CommandType::Commit));
        REQUIRE(sim.locked());
        const Society &s = sim.society();
        REQUIRE(s.living.placed);
        SocietyWorld &w = sim.society_world_mut();
        for (const living::Range &r : s.living.ranges) {
            CHECK(r.native());
            CHECK(r.radius_km >= living::kRangeMinKm * (living::is_animal(r.kind) ? living::kAnimalRange : 1.0));
            CHECK(r.radius_km <= living::kRangeMaxKm * (living::is_animal(r.kind) ? living::kAnimalRange : 1.0));
            CHECK(w.height_m(r.cell) > 0.0);
            CHECK(living::fit_at(w, r.kind, r.cell) >= living::kWildFit);
            for (const living::Range &o : s.living.ranges)
                if (&o != &r && o.kind == r.kind) CHECK(w.distance_km(r.cell, o.cell) >= living::kHearthApartKm);
        }
        // Wild where the ranges are, and only where the kind fits.
        size_t wild = 0;
        for (size_t c = 0; c < s.living.wild.size(); ++c) {
            if (!s.living.wild[c]) continue;
            ++wild;
            for (int k = 0; k < living::kKinds; ++k)
                if ((s.living.wild[c] >> k) & 1u) CHECK(living::fit_at(w, k, static_cast<int>(c)) >= living::kWildFit);
        }
        CHECK((wild > 0) == !s.living.ranges.empty());
        // The homeland has a wild plant whose range covers its start.
        bool home_plant = false;
        for (const living::Range &r : s.living.ranges) {
            if (living::is_animal(r.kind)) continue;
            double in = 0.0, all = 0.0;  // most of the opening's people live where it grows wild
            for (const Group &g : s.groups) {
                all += g.population;
                if ((living::wild_at(s, g.cell) >> r.kind) & 1u) in += g.population;
            }
            home_plant = home_plant || in > 0.5 * all;
        }
        CHECK(home_plant);
        std::vector<std::pair<int, int>> out;
        for (const living::Range &r : s.living.ranges) out.emplace_back(r.kind, r.cell);
        return out;
    };
    const auto a = ranges_of(1), again = ranges_of(1), b = ranges_of(22);
    CHECK(a == again);
    CHECK(a != b);
    CHECK(!a.empty());
}

TEST_CASE("a village sows only a crop it holds or one that grows wild where it lives") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Ctx x{s, w, sp, {}, 0.0};
    const int cell = l.at(0.0, 0.0), other = l.at(700.0, 0.0);
    // No crop anywhere: the village keeps gathering, however good its land.
    {
        Group &g = ready_village(s, w, cell);
        lean_season(x, g);
        CHECK(g.way == Way::Foraging);
        CHECK(g.tamed == 0);
    }
    // The cool-country grain grows wild here: they tame it and sow it.
    s.living.ranges.push_back(range_at(living::kCoolGrain, cell, 300.0));
    living::sync_living(s, w, 0.0);
    CHECK((living::wild_at(s, cell) & bit(living::kCoolGrain)) != 0);
    CHECK((living::wild_at(s, other) & bit(living::kCoolGrain)) == 0);
    {
        Group &g = s.groups.back();
        lean_season(x, g);
        CHECK(g.way == Way::Farming);
        CHECK(g.tamed == bit(living::kCoolGrain));
        CHECK(g.crop == living::kCoolGrain);
        REQUIRE(s.living.firsts.size() == 1);
        CHECK(s.living.firsts[0].kind == living::kCoolGrain);
        CHECK(last_of(s, RecordKind::Culture)->title == "The first sown cool-country grain");
    }
    // Far from the wild grass, a village that carries its seed sows it too.
    {
        Group &g = ready_village(s, w, other);
        g.tamed = bit(living::kCoolGrain);
        lean_season(x, g);
        CHECK(g.way == Way::Farming);
        CHECK(s.living.firsts.size() == 1);  // the first is the first
    }
    // A band carries seed with it to the land it founds.
    {
        Group &from = s.groups.back();
        from.population = 400.0;
        Group &child = found_group(x, from, l.at(-700.0, 300.0), 0.3, 1.0);
        CHECK(child.tamed == bit(living::kCoolGrain));
    }
}

TEST_CASE("a village with no crop that fits comes, in time, to tend garden plants") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Ctx x{s, w, sp, {}, 0.0};
    const int bare = l.at(0.0, 0.0), rich = l.at(-700.0, 0.0);
    s.living.ranges.push_back(range_at(living::kCoolGrain, rich, 300.0));
    living::sync_living(s, w, 0.0);
    for (const living::Range &r : s.living.ranges) CHECK(r.kind < living::kWildKinds);
    for (uint8_t b : s.living.wild) CHECK(((b >> living::kGardenPlants) & 1u) == 0);  // never wild
    s.groups.clear();
    ready_village(s, w, bare);
    ready_village(s, w, rich);
    int tended = -1;
    for (int year = 0; year < 500 && tended < 0; ++year) {
        s.season = static_cast<int64_t>(year) * people::kSeasons;
        x.now = year;
        yearly_living(x);
        if (s.groups[0].tamed & bit(living::kGardenPlants)) tended = year;
    }
    INFO("tended in year " << tended);
    CHECK(tended > 0);  // slowly, not at once
    // Where a better crop grows wild, no one turns to garden plants.
    CHECK((s.groups[1].tamed & bit(living::kGardenPlants)) == 0);
    // They sow them, for less than a real grain would give.
    Group &g = s.groups[0];
    lean_season(x, g);
    CHECK(g.way == Way::Farming);
    CHECK(g.crop == living::kGardenPlants);
    CHECK(living::field_factor(w, g, g.cell) < kind_factor(w, living::kCoolGrain, g.cell, 0));
    CHECK(living::field_factor(w, g, g.cell) > 0.0);
}

TEST_CASE("a band keeps herds only of an animal it holds or one that runs wild where it lives") {
    Land l;
    l.band(900.0, 600.0, [&](int c) { l.rain[c] = 330.0f; });  // dry grass beyond x = 600 km
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Ctx x{s, w, sp, {}, 0.0};
    const int cell = herding_cell(l, w, 900.0, 0.0);
    REQUIRE(cell >= 0);
    Group &g = add_group(s, w, cell, 60.0, 1.0, 0);
    g.way = Way::Foraging;
    g.tamed = 0;
    g.survival.home = Home::Band;
    survival_finish(x, g, w.land(cell), SeasonWeather{}, 1);
    CHECK(g.way == Way::Foraging);
    s.living.ranges.push_back(range_at(living::kHillFlock, cell, 300.0));
    living::sync_living(s, w, 0.0);
    survival_finish(x, s.groups.back(), w.land(cell), SeasonWeather{}, 1);
    CHECK(s.groups.back().way == Way::Herding);
    CHECK(s.groups.back().herd == living::kHillFlock);
}

TEST_CASE("the crop sets the fields' yield, and a plough needs a draught animal") {
    Land l;
    SocietyWorld w;
    l.world(w);  // 15 C and 600 mm: the cool-country grain's own land
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Group &g = add_group(s, w, l.at(0.0, 0.0), 500.0, 1.0, 0);
    REQUIRE(g.way == Way::Farming);
    g.tamed = bit(living::kCoolGrain);
    const double cool = culture_land(w, g);
    g.tamed = bit(living::kWarmGrain);
    const double warm = culture_land(w, g);
    g.tamed = 0;
    const double none = culture_land(w, g);
    g.tamed = bit(living::kMarshGrain);  // no floods and too little rain: it fails here
    const double marsh = culture_land(w, g);
    CHECK(cool == doctest::Approx(w.land(g.cell).farm()));  // the old single grain's yield
    CHECK(warm < cool);
    CHECK(warm > none);
    CHECK(marsh == doctest::Approx(none));
    CHECK(none == doctest::Approx(people::kGatherAlongside * w.land(g.cell).forage));
    // A plough: only with the great grazer.
    g.tamed = bit(living::kCoolGrain) | bit(living::kHillFlock);
    CHECK_FALSE(living::draught(w, g));
    g.tamed |= bit(living::kGreatGrazer);
    CHECK(living::draught(w, g));
}

TEST_CASE("crops and herds travel along trade, taken up only where they grow") {
    Land l;
    l.band(900.0, 600.0, [&](int c) { l.temp[c] = 29.0f; });  // a hot land beyond x = 600 km
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Ctx x{s, w, sp, {}, 0.0};
    Group &a = add_group(s, w, l.at(-300.0, 0.0), 500.0, 1.0, 0);
    const int32_t other = add_people(s, w.grid().center(l.at(300.0, 0.0)), "Tavi").id;  // a neighbouring people
    Group &b = add_group(s, w, l.at(300.0, 0.0), 500.0, 1.0, other);
    Group &c = add_group(s, w, l.at(900.0, 0.0), 500.0, 1.0, other);
    s.groups[0].tamed = bit(living::kCoolGrain);
    s.groups[1].tamed = 0;
    s.groups[2].tamed = 0;
    (void)a;
    (void)b;
    (void)c;
    TradeLink ab, bc;
    ab.a = s.groups[0].id;
    ab.b = s.groups[1].id;
    bc.a = s.groups[1].id;
    bc.b = s.groups[2].id;
    s.links = {ab, bc};
    int arrived_b = -1;
    for (int year = 0; year < 200; ++year) {
        s.season = static_cast<int64_t>(year) * people::kSeasons;
        x.now = year;
        yearly_living(x);
        if (arrived_b < 0 && (s.groups[1].tamed & bit(living::kCoolGrain))) arrived_b = year;
    }
    CHECK(arrived_b >= 0);                                            // along trade, within one climate
    CHECK((s.groups[2].tamed & bit(living::kCoolGrain)) == 0);        // never into the heat, where it fails
    CHECK(living::fit_at(w, living::kCoolGrain, s.groups[2].cell) < living::kUseFit);
    // The neighbours' first of it is in the record.
    bool told = false;
    for (const RecordEntry &e : s.record) told = told || (e.kind == RecordKind::Culture && e.title.find("cool-country grain") != std::string::npos);
    CHECK(told);
}

TEST_CASE("the player can let a wild plant cross into new land, at a price, with a record") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    const int source = l.at(-1000.0, 0.0), target = l.at(600.0, 0.0);
    s.living.ranges.push_back(range_at(living::kCoolGrain, source, 400.0));
    living::sync_living(s, w, 0.0);
    Group &g = add_group(s, w, target, 3000.0, 1.0, 0);
    g.way = Way::Foraging;
    g.tamed = 0;
    const Vec3 at = w.grid().center(target);
    // No wild herd anywhere: refused, with the reason.
    const PowerPlan herd = plan_power(s, w, powers::kSpreadTool, at, false, 0.0);
    CHECK_FALSE(herd.valid);
    CHECK(herd.reason.find("No wild herd") != std::string::npos);
    // The cool-country grain, 1,200 km off: a plan, priced by the people who could take it up.
    const PowerPlan plan = plan_power(s, w, powers::kSpreadTool, at, true, 0.0);
    REQUIRE(plan.valid);
    CHECK(plan.kind == living::kCoolGrain);
    CHECK(plan.source == 0);
    CHECK(plan.people == doctest::Approx(3000.0));
    CHECK(plan.cost == doctest::Approx(scaled_cost(living::kSpreadCost, 3000.0)));
    REQUIRE(!plan.effects.empty());
    CHECK(plan.effects.front().group == s.groups.back().id);
    CHECK(plan.effects.front().after > plan.effects.front().before);
    CHECK(!plan.cells.empty());
    const double mana = s.mana;
    REQUIRE(use_power(s, w, sp, plan, 0.0));
    CHECK(s.mana == doctest::Approx(mana - plan.cost));
    REQUIRE(s.living.ranges.size() == 2);
    CHECK(s.living.ranges[1].from == 0);
    CHECK(s.living.ranges[1].kind == living::kCoolGrain);
    living::sync_living(s, w, 0.0);
    CHECK((living::wild_at(s, target) & bit(living::kCoolGrain)) != 0);
    // Once it grows there, the same plan is refused.
    const PowerPlan again = plan_power(s, w, powers::kSpreadTool, at, true, 0.0);
    CHECK_FALSE(again.valid);
    CHECK(again.reason.find("already grow here") != std::string::npos);
    // Thirty years on, the record says who keeps it.
    Ctx x{s, w, sp, {}, 0.0};
    Group &v = s.groups.back();
    v.tamed = bit(living::kCoolGrain);
    v.way = Way::Farming;
    x.now = living::kFollowYears + 1.0;
    yearly_living(x);
    const RecordEntry *e = s.entry(s.living.ranges[1].record);
    REQUIRE(e != nullptr);
    CHECK_FALSE(e->open);
    CHECK(e->effect.find("1 place lives by the cool-country grain") != std::string::npos);
}

TEST_CASE("the wild ranges, the first tamed and each group's kinds are saved") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    s.living.ranges.push_back(range_at(living::kRootCrop, l.at(0.0, 0.0), 500.0));
    s.living.ranges.push_back(range_at(living::kGreatGrazer, l.at(300.0, 0.0), 200.0));
    s.living.ranges.back().from = 0;
    s.living.ranges.back().record = 4;
    s.living.firsts.push_back({living::kRootCrop, l.at(0.0, 0.0), 0, 0, 12.5f});
    add_group(s, w, l.at(0.0, 0.0), 100.0, 1.0, 0).tamed = bit(living::kRootCrop) | bit(living::kGreatGrazer);
    add_group(s, w, l.at(400.0, 0.0), 100.0, 1.0, 0).tamed = 0;
    ByteWriter wr;
    s.save(wr);
    Society t;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(t.load(rd, l.grid->cell_count()));
    ByteWriter again;
    t.save(again);
    CHECK(again.bytes() == wr.bytes());
    REQUIRE(t.living.ranges.size() == 2);
    CHECK(t.living.ranges[1].from == 0);
    CHECK(t.living.ranges[1].record == 4);
    CHECK(t.living.firsts.size() == 1);
    CHECK(t.groups[0].tamed == (bit(living::kRootCrop) | bit(living::kGreatGrazer)));
    CHECK(t.groups[1].tamed == 0);
    // A range that names a later range as its source is refused.
    t.living.ranges[0].from = 1;
    ByteWriter bad;
    t.save(bad);
    Society u;
    ByteReader rb(bad.bytes().data(), bad.bytes().size());
    CHECK_FALSE(u.load(rb, l.grid->cell_count()));
}

TEST_CASE("a game from before Living Resources gets native areas, and its farmers and herders their kinds") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.living = living::State{};  // as a version-35 save loads
    Group &farm = add_group(s, w, l.at(0.0, 0.0), 500.0, 1.0, 0);
    REQUIRE(farm.way == Way::Farming);
    farm.tamed = 0;
    Group &band = add_group(s, w, l.at(500.0, 0.0), 50.0, 1.0, 0);
    band.way = Way::Foraging;
    band.tamed = 0;
    living::sync_living(s, w, 100.0);
    CHECK(s.living.placed);
    CHECK((s.groups[0].tamed & bit(living::kCoolGrain)) != 0);
    CHECK((s.groups[0].tamed & bit(living::kGreatGrazer)) != 0);
    CHECK(s.groups[0].crop == living::kCoolGrain);
    CHECK(s.groups[1].tamed == 0);
    CHECK(culture_land(w, s.groups[0]) == doctest::Approx(w.land(s.groups[0].cell).farm()));
}

// --- Diagnostics -------------------------------------------------------------------------------

// A whole game on a seeded world: where the wild ancestors live, then when
// farming and herding begin and how far they spread. SOCIETAS_SEED (1),
// SOCIETAS_YEARS (1500), SOCIETAS_EVERY (100). With SOCIETAS_SPREAD=<year>
// the player lets a wild plant spread once, from that year on as soon as one
// is in reach of a place (the largest places tried first), with mana given for it.
TEST_CASE("living resources over a long game (diagnostic)" * doctest::skip()) {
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
    const double years = env_or("SOCIETAS_YEARS", 1500.0);
    const double every = env_or("SOCIETAS_EVERY", 100.0);
    const double spread_year = env_or("SOCIETAS_SPREAD", -1.0);
    SocietyWorld &w = sim.society_world_mut();
    const Vec3 home = w.home();
    std::printf("seed %llu: wild ancestors (km from the homeland)\n", static_cast<unsigned long long>(cfg.seed));
    int near = 0;
    for (const living::Range &r : sim.society().living.ranges) {
        const double km = w.distance_km(home, w.grid().center(r.cell));
        near += km - r.radius_km < people::kMaxKnownKm;
        std::printf("  %-20s %6.0f km, radius %4.0f km\n", living::kind(r.kind).name, km, r.radius_km);
    }
    std::printf("  %d of %zu ranges reach within %.0f km of the homeland\n", near, sim.society().living.ranges.size(), people::kMaxKnownKm);
    double next_print = every;
    bool spread_done = false;
    int spread_tried = -1000;  // tried every 10 years until a plant can be let in
    double first_farm = -1.0, first_herd = -1.0;
    const auto clock0 = std::chrono::steady_clock::now();
    const double start = sim.era_years();
    std::printf("%6s %10s %6s %6s %6s %6s  %s\n", "year", "people", "groups", "farm", "herd", "forage", "kinds held (places)");
    while (sim.era_years() - start < years) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
        const Society &s = sim.society();
        const double t = sim.era_years() - start;
        for (const Group &g : s.groups) {
            if (first_farm < 0.0 && g.way == Way::Farming) first_farm = t;
            if (first_herd < 0.0 && g.way == Way::Herding) first_herd = t;
        }
        if (spread_year >= 0.0 && !spread_done && t >= spread_year && static_cast<int>(t) >= spread_tried + 10) {
            spread_tried = static_cast<int>(t);
            // As a player would: of the places a plant can be let in, the one where it
            // would feed the most people better (the preview's places, before and after).
            PowerPlan best;
            int best_cell = -1;
            double best_gain = 0.0;
            for (const Group &g : s.groups) {
                const PowerPlan plan = sim.plan_power(powers::kSpreadTool, w.grid().center(g.cell), true);
                if (!plan.valid) continue;
                double gain = 0.0;
                for (const PowerPlan::Effect &fx : plan.effects) gain += fx.after > fx.before ? fx.people : 0.0;
                if (gain > best_gain) {
                    best = plan;
                    best_cell = g.cell;
                    best_gain = gain;
                }
            }
            if (best_cell >= 0) {
                std::printf("  year %.0f: %s for %.1f mana\n    %s\n", t, best.name.c_str(), best.cost, best.summary.c_str());
                const_cast<Society &>(s).mana += best.cost;  // given, so the spending doesn't depend on the savings
                sim.apply(Command::power(powers::kSpreadTool, w.grid().center(best_cell), true));
                spread_done = true;
            }
        }
        if (t >= next_print) {
            next_print += every;
            int farm = 0, herd = 0, forage = 0;
            int held[living::kKinds] = {};
            for (const Group &g : s.groups) {
                farm += g.way == Way::Farming;
                herd += g.way == Way::Herding;
                forage += g.way == Way::Foraging;
                for (int k = 0; k < living::kKinds; ++k) held[k] += (g.tamed >> k) & 1u;
            }
            std::string kinds;
            for (int k = 0; k < living::kKinds; ++k)
                if (held[k]) kinds += std::string(kinds.empty() ? "" : ", ") + living::kind(k).name + " (" + std::to_string(held[k]) + ")";
            std::printf("%6.0f %10.0f %6zu %6d %6d %6d  %s\n", t, s.population(), s.groups.size(), farm, herd, forage, kinds.c_str());
        }
    }
    const Society &s = sim.society();
    std::printf("first farming group: year %.0f; first herders: year %.0f\n", first_farm, first_herd);
    // Why foragers forage: their home, and whether a crop they hold or that grows wild there fits.
    int stage[3] = {}, crop_fits = 0, wild_fits = 0, no_fields = 0;
    for (const Group &g : s.groups) {
        if (g.way != Way::Foraging) continue;
        ++stage[std::clamp(static_cast<int>(g.survival.home) - 1, 0, 2)];
        crop_fits += living::field_factor(w, g, g.cell) > 0.0 || living::flood_factor(w, g, g.cell) > 0.0;
        const uint8_t wild = static_cast<uint8_t>(living::wild_at(s, g.cell) & living::kPlants);
        wild_fits += living::best_factor(w, wild, g.cell, 0) > 0.0 || living::best_factor(w, wild, g.cell, 1) > 0.0;
        no_fields += w.land(g.cell).fields <= 0.0 && w.land(g.cell).floodplain <= 0.0;
    }
    std::printf("foragers: %d bands, %d camps, %d villages; a held crop fits for %d, a wild one for %d; no field land for %d\n", stage[0],
                stage[1], stage[2], crop_fits, wild_fits, no_fields);
    for (const living::FirstTame &f : s.living.firsts)
        std::printf("  first tamed %-20s year %6.0f, %5.0f km from the homeland\n", living::kind(f.kind).name, f.years - start,
                    w.distance_km(home, w.grid().center(f.cell)));
    for (const RecordEntry &e : s.record)
        if (e.kind == RecordKind::Intervention && e.title.find("The wild") == 0)
            std::printf("  %s: %s\n", e.title.c_str(), e.effect.c_str());
    const double minutes = std::chrono::duration<double>(std::chrono::steady_clock::now() - clock0).count() / 60.0;
    std::printf("%.1f minutes, %.1f simulated years a second\n", minutes, years / (minutes * 60.0));
}

// Where each world's wild ancestors fall relative to its homeland, over many seeds.
TEST_CASE("wild ancestors near the homeland, by seed (diagnostic)" * doctest::skip()) {
    const int seeds = static_cast<int>(env_or("SOCIETAS_SEEDS", 30.0));
    for (int seed = 1; seed <= seeds; ++seed) {
        Simulation sim;
        WorldConfig cfg;
        cfg.seed = static_cast<uint64_t>(seed);
        cfg.use_presets = true;
        std::string error;
        if (!sim.create(cfg, error)) continue;
        sim.apply(Command::of(CommandType::Commit));
        if (!sim.locked()) continue;
        SocietyWorld &w = sim.society_world_mut();
        int plants = 0, animals = 0;
        uint8_t kinds = 0;
        for (const living::Range &r : sim.society().living.ranges) {
            if (w.distance_km(w.home(), w.grid().center(r.cell)) - r.radius_km > people::kMaxKnownKm) continue;
            kinds |= bit(r.kind);
            (living::is_animal(r.kind) ? animals : plants)++;
        }
        std::printf("seed %2d: %2zu ranges; within %.0f km of the homeland %d plant and %d animal ranges: %s\n", seed,
                    sim.society().living.ranges.size(), people::kMaxKnownKm, plants, animals, living::kinds_words(kinds).c_str());
    }
}
