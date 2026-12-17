// Living Resources (sim/living.h): native areas, taming, spread along trade,
// fibre, settling by what people hold, herd sickness,
// the crop's yield, the plough's draught animal, the power that lets a wild
// kind cross into new land, and the save. Scenarios on the made-up land,
// native areas on real worlds; diagnostics run whole games (--no-skip).
#include <algorithm>
#include <array>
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

living::Bits bit(int k) { return living::bit(k); }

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

// One year of herd sickness, as the yearly pass runs it.
void sickness_year(Society &s, Ctx &x, int year) {
    s.season = static_cast<int64_t>(year) * people::kSeasons;
    x.now = year;
    yearly_sickness(x);
}

TradeLink link_of(int32_t a, int32_t b) {
    TradeLink l;
    l.a = std::min(a, b);
    l.b = std::max(a, b);
    return l;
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
            if (living::is_animal(r.kind) || living::is_fibre(r.kind)) continue;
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
    for (living::Bits b : s.living.wild) CHECK(((b >> living::kGardenPlants) & 1u) == 0);  // never wild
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
    CHECK(living::field_factor(w, g, g.cell) < kind_factor(w, g, living::kCoolGrain, g.cell, 0));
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

TEST_CASE("a fibre plant adds to the fibre a farming village makes") {
    Land l;
    SocietyWorld w;
    l.world(w);  // 15 C and 600 mm: the cool-country fibre's land, too cool for the hot-country one
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Group &g = add_group(s, w, l.at(0.0, 0.0), 500.0, 1.0, 0);
    REQUIRE(g.way == Way::Farming);
    const double wild = make_rate(w, g.cell, economy::kFiber);
    g.tamed = bit(living::kCoolGrain);
    CHECK(make_rate(w, g.cell, economy::kFiber, &g) == doctest::Approx(wild));
    const double fields = culture_land(w, g);
    g.tamed |= bit(living::kCoolFibre);
    CHECK(make_rate(w, g.cell, economy::kFiber, &g) == doctest::Approx(wild + living::kFibreCrop));
    CHECK(culture_land(w, g) == doctest::Approx(fields));  // fibre feeds no one
    CHECK(living::crop_of(w, g) == living::kCoolGrain);
    g.tamed = bit(living::kCoolFibre);
    CHECK(living::crop_of(w, g) == -1);  // nor is it the crop they live by
    g.tamed = bit(living::kCoolGrain) | bit(living::kHotFibre);
    CHECK(make_rate(w, g.cell, economy::kFiber, &g) == doctest::Approx(wild));  // it fails here
    // Gatherers and herders sow nothing (their flock's wool is its own good: see the wool test).
    g.tamed = bit(living::kCoolFibre) | bit(living::kHillFlock);
    g.way = Way::Foraging;
    CHECK(make_rate(w, g.cell, economy::kFiber, &g) == doctest::Approx(wild));
    g.way = Way::Herding;
    CHECK(make_rate(w, g.cell, economy::kFiber, &g) == doctest::Approx(wild));
    // A fibre plant has wild ranges like any other, and spreads where it fits.
    CHECK(living::fit(living::kHotFibre, 26.0, 900.0, false) == doctest::Approx(1.0));
    CHECK(living::fit(living::kCoolFibre, 26.0, 900.0, false) == 0.0);
}

TEST_CASE("people settle where the crops and herds they hold, or find wild, will feed them") {
    Land l;
    // Cool land west of x = -100 km, where only the cool-country grain grows; hot land east of it.
    for (int c = 0; c < l.grid->cell_count(); ++c) l.temp[c] = l.x(c) < -100.0 ? 5.0f : 29.0f;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Ctx x{s, w, sp, {}, 0.0};
    const int cool = l.at(-330.0, 0.0), hot = l.at(330.0, 0.0);
    Group &g = add_group(s, w, l.at(0.0, 0.0), 500.0, 1.0, 0);
    g.tamed = bit(living::kCoolGrain);
    // The land as their seed makes it: fields where it grows, gathering where it fails.
    CHECK(living::settle_value(s, w, g, cool) == doctest::Approx(w.land(cool).farm()));
    CHECK(living::settle_value(s, w, g, hot) == doctest::Approx(w.land(hot).forage));
    const std::vector<int32_t> taken = {g.cell};
    const int with_cool = best_land(x, g, taken, 5, 1.0, false, 0);
    REQUIRE(with_cool >= 0);
    CHECK(l.x(with_cool) < -100.0);
    g.tamed = bit(living::kWarmGrain);
    const int with_warm = best_land(x, g, taken, 5, 1.0, false, 0);
    REQUIRE(with_warm >= 0);
    CHECK(l.x(with_warm) > -100.0);
    // A crop growing wild there counts as theirs: they would tame it.
    g.tamed = 0;
    const double before = living::settle_value(s, w, g, hot);
    s.living.ranges.push_back(range_at(living::kWarmGrain, hot, 300.0));
    living::sync_living(s, w, 0.0);
    CHECK(living::settle_value(s, w, s.groups[0], hot) > before);
}

TEST_CASE("a herd's sickness rises among crowded keepers, passes on, and kills strangers to it most") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Ctx x{s, w, sp, {}, 0.0};
    const living::Bits grazer = bit(living::kGreatGrazer);
    Group &a = add_group(s, w, l.at(0.0, 0.0), 1500.0, 1.0, 0);  // a place that keeps the great grazer; crowded later
    a.tamed = bit(living::kCoolGrain) | grazer;
    const int32_t other = add_people(s, w.grid().center(l.at(800.0, 0.0)), "Tavi").id;
    Group &b = add_group(s, w, l.at(800.0, 0.0), 1000.0, 1.0, other);   // strangers to it, a trade link away once it has risen
    b.tamed = bit(living::kCoolGrain);
    Group &c = add_group(s, w, l.at(-150.0, 0.0), 1000.0, 1.0, 0);  // neighbours who keep it too
    c.tamed = bit(living::kCoolGrain) | grazer;
    Group &d = add_group(s, w, l.at(0.0, 900.0), 1000.0, 1.0, other);  // out of touch
    d.tamed = bit(living::kCoolGrain);
    Group &e = add_group(s, w, l.at(150.0, 0.0), 1000.0, 1.0, 0);  // farmers beside the keepers
    e.tamed = bit(living::kCoolGrain);
    Group &f = add_group(s, w, l.at(0.0, -400.0), 400000.0, 1.0, 0);  // a great town that trades with them: enough to keep it going round
    f.tamed = bit(living::kCoolGrain);
    (void)b;
    (void)c;
    (void)d;
    (void)e;
    (void)f;
    s.links = {link_of(s.groups[0].id, s.groups[2].id), link_of(s.groups[0].id, s.groups[4].id), link_of(s.groups[0].id, s.groups[5].id)};
    // Generations beside the keepers: the farmers have lived with the herd's lesser ills.
    for (int year = 0; year < 60; ++year) sickness_year(s, x, year);
    for (const Group &g : s.groups) CHECK(g.ills == 0);  // too few close beside the herd for it to rise
    CHECK(living::exposed(s.groups[4], living::kGreatGrazer));
    CHECK(!living::exposed(s.groups[1], living::kGreatGrazer));
    CHECK(!living::exposed(s.groups[3], living::kGreatGrazer));
    s.groups[0].population = 6000.0;
    // It rises only where many keep the herd close.
    int rose = -1;
    double a_before = 0.0;
    for (int year = 60; year < 5000 && rose < 0; ++year) {
        a_before = s.groups[0].population;
        sickness_year(s, x, year);
        if (s.groups[0].ills) rose = year;
        CHECK(s.groups[1].ills == 0);
    }
    REQUIRE(rose >= 0);
    CHECK(s.groups[0].ills == grazer);
    CHECK(s.groups[0].population == doctest::Approx(a_before * (1.0 - living::kSickKeeper)));
    REQUIRE(s.living.sicknesses.size() == 1);
    CHECK(s.living.sicknesses[0].kind == living::kGreatGrazer);
    CHECK(s.living.sicknesses[0].dead == doctest::Approx(a_before * living::kSickKeeper));
    REQUIRE(last_of(s, RecordKind::Problem));
    CHECK(last_of(s, RecordKind::Problem)->title == "A sickness from the great grazer");
    // It passes along trade and to neighbours: lightly among those long beside the herd, heavily among strangers.
    s.links.push_back(link_of(s.groups[0].id, s.groups[1].id));
    const double b0 = s.groups[1].population, c0 = s.groups[2].population, d0 = s.groups[3].population, e0 = s.groups[4].population;
    for (int year = rose + 1; year < rose + 200; ++year) sickness_year(s, x, year);
    CHECK(s.groups[1].ills == grazer);
    CHECK(s.groups[2].ills == grazer);
    CHECK(s.groups[3].ills == 0);
    CHECK(s.groups[3].population == doctest::Approx(d0));
    CHECK(s.groups[1].population == doctest::Approx(b0 * (1.0 - living::kSickStranger)));
    CHECK(s.groups[2].population == doctest::Approx(c0 * (1.0 - living::kSickKeeper)));
    CHECK(s.groups[4].ills == grazer);  // they have lived beside its ills
    CHECK(s.groups[4].population == doctest::Approx(e0 * (1.0 - living::kSickKeeper)));
    bool told_tavi = false;
    for (const RecordEntry &r : s.record) told_tavi = told_tavi || r.title == "The great grazer's sickness reaches the Tavi";
    CHECK(told_tavi);
    // Among so many joined together it keeps going round: the seasoned stay seasoned, and so do those they found.
    for (const size_t i : {0, 1, 2, 4}) CHECK(living::going(s.groups[i], living::kGreatGrazer));
    Group &child = found_group(x, s.groups[1], l.at(800.0, 400.0), 0.3, 300.0);
    CHECK(child.ills == grazer);
    CHECK(living::going(child, living::kGreatGrazer));
}

TEST_CASE("a village counts as exposed to a herd once it has traded or neighboured with its keepers for generations") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Ctx x{s, w, sp, {}, 0.0};
    const int k = living::kHillFlock;
    Group &keepers = add_group(s, w, l.at(0.0, 0.0), 800.0, 1.0, 0);
    keepers.tamed = bit(living::kCoolGrain) | bit(k);
    Group &near = add_group(s, w, l.at(0.0, 150.0), 800.0, 1.0, 0);  // neighbours, no trade
    near.tamed = bit(living::kCoolGrain);
    Group &trade = add_group(s, w, l.at(700.0, 0.0), 800.0, 1.0, 0);  // trade partners, far off
    trade.tamed = bit(living::kCoolGrain);
    Group &apart = add_group(s, w, l.at(-700.0, 0.0), 800.0, 1.0, 0);  // neither
    apart.tamed = bit(living::kCoolGrain);
    (void)near;
    (void)trade;
    (void)apart;
    s.links = {link_of(s.groups[0].id, s.groups[2].id)};
    CHECK(living::exposed(s.groups[0], k));  // keeping it is exposure enough
    for (int year = 0; year < 45; ++year) sickness_year(s, x, year);
    CHECK(!living::exposed(s.groups[1], k));  // 45 years: not yet
    CHECK(!living::exposed(s.groups[2], k));
    for (int year = 45; year < 50; ++year) sickness_year(s, x, year);
    CHECK(living::exposed(s.groups[1], k));  // 50 years: two generations
    CHECK(living::exposed(s.groups[2], k));
    CHECK(!living::exposed(s.groups[3], k));
    CHECK(s.groups[3].among[living::herd_slot(k)] == 0);
    // Away from the herd, it fades as it came.
    s.groups[0].tamed = bit(living::kCoolGrain);
    for (int year = 50; year < 60; ++year) sickness_year(s, x, year);
    CHECK(!living::exposed(s.groups[1], k));
    // A stranger loses five times what one long beside the keepers does.
    Group &g = s.groups[3];
    g.ills = 0;
    const double share_stranger = living::kSickStranger * living::unguarded(g, k);
    g.among[living::herd_slot(k)] = static_cast<uint8_t>(living::kExposedYears);
    CHECK(living::exposed(g, k));
    CHECK(share_stranger == doctest::Approx(5.0 * living::kSickKeeper * living::unguarded(g, k)));
}

TEST_CASE("a herd's sickness keeps going round only among many joined people; a small, cut-off place loses it and meets it again") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Ctx x{s, w, sp, {}, 0.0};
    const living::Bits grazer = bit(living::kGreatGrazer);
    const size_t slot = living::herd_slot(living::kGreatGrazer);
    // The mainland: 350,000 keepers joined by trade, among whom the sickness goes round.
    for (const double xk : {0.0, -300.0}) {
        Group &m = add_group(s, w, l.at(xk, 0.0), 175000.0, 1.0, 0);
        m.tamed = bit(living::kCoolGrain) | grazer;
        m.ills = grazer;
    }
    // An isle of 5,000 that came through it once, out of touch with the mainland.
    const int32_t isle = add_people(s, w.grid().center(l.at(0.0, 900.0)), "Isle").id;
    Group &i = add_group(s, w, l.at(0.0, 900.0), 5000.0, 1.0, isle);
    i.tamed = bit(living::kCoolGrain);
    i.ills = grazer;
    // Two small villages of keepers, joined to each other: too few to keep it.
    for (const double yk : {0.0, 150.0}) {
        Group &p = add_group(s, w, l.at(800.0, yk), 1500.0, 1.0, 0);
        p.tamed = bit(living::kCoolGrain) | grazer;
        p.ills = grazer;
    }
    s.links = {link_of(s.groups[0].id, s.groups[1].id), link_of(s.groups[3].id, s.groups[4].id)};
    for (int year = 1; year <= 15; ++year) sickness_year(s, x, year);
    CHECK(s.groups[0].ill_ago[slot] == 0);  // among so many it never dies out
    CHECK(s.groups[1].ill_ago[slot] == 0);
    CHECK(s.groups[2].ill_ago[slot] == 15);  // on the isle it died out after the outbreak
    CHECK(s.groups[3].ill_ago[slot] == 15);
    CHECK(!living::open_to(s.groups[2], living::kGreatGrazer));  // too few born since for it to take hold
    CHECK(living::unguarded(s.groups[2], living::kGreatGrazer) == doctest::Approx(15.0 / living::kSickMemory));
    // Thirty years on, the small villages meet the mainland's trade: it strikes those born since.
    for (int year = 16; year <= 30; ++year) sickness_year(s, x, year);
    CHECK(s.groups[3].ill_ago[slot] == 30);
    s.links.push_back(link_of(s.groups[0].id, s.groups[3].id));
    int struck_p = -1;
    double p_before = 0.0, p_unguarded = 0.0;
    for (int year = 31; year <= 80 && struck_p < 0; ++year) {
        p_before = s.groups[3].population;
        p_unguarded = living::unguarded(s.groups[3], living::kGreatGrazer);
        sickness_year(s, x, year);
        if (s.groups[3].ill_ago[slot] == 0) struck_p = year;
    }
    REQUIRE(struck_p > 0);
    CHECK(p_unguarded >= 0.5);
    CHECK(p_unguarded < 1.0);
    CHECK(s.groups[3].population == doctest::Approx(p_before * (1.0 - living::kSickKeeper * p_unguarded)));
    // Sixty-five years without it on the isle, as on the Faroes before 1846: then a ship's
    // trade brings it, and it strikes nearly everyone, as it would strangers.
    for (int year = struck_p + 1; year <= 65; ++year) sickness_year(s, x, year);
    CHECK(s.groups[2].ill_ago[slot] == 65);
    CHECK(living::unguarded(s.groups[2], living::kGreatGrazer) == doctest::Approx(1.0));
    s.links.push_back(link_of(s.groups[1].id, s.groups[2].id));
    int struck_isle = -1;
    double isle_before = 0.0;
    for (int year = 66; year <= 120 && struck_isle < 0; ++year) {
        isle_before = s.groups[2].population;
        sickness_year(s, x, year);
        if (s.groups[2].ill_ago[slot] == 0) struck_isle = year;
    }
    REQUIRE(struck_isle > 0);
    CHECK(s.groups[2].population == doctest::Approx(isle_before * (1.0 - living::kSickStranger)));
    const RecordEntry *told = last_of(s, RecordKind::Problem);
    REQUIRE(told != nullptr);
    CHECK(told->title == "The great grazer's sickness returns to the Isle");
    CHECK(told->text.find("years without it") != std::string::npos);
    CHECK(s.groups[0].ill_ago[slot] == 0);  // and on the mainland it went round all along
}

TEST_CASE("wool is its own good: flocks give it, cold lands and weaving towns want it, and it goes by trade") {
    Land l;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (!l.on_land(c)) continue;
        l.temp[c] = 6.0f;                          // cold winters everywhere
        if (l.x(c) > 470.0) l.rain[c] = 300.0f;    // dry grass beyond the ridge: herders
    }
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    const int pasture = herding_cell(l, w, 560.0, 0.0);
    REQUIRE(pasture >= 0);
    Group &h = add_group(s, w, pasture, 600.0, 1.0, 0);
    REQUIRE(h.way == Way::Herding);
    const double flock_fit = living::fit_for(w, &h, living::kHillFlock, pasture);
    REQUIRE(flock_fit >= living::kUseFit);
    // A flock's wool: the hill flock's in full, the cold-country herd's half, the great grazer's none.
    h.tamed = bit(living::kHillFlock);
    CHECK(make_rate(w, pasture, economy::kWool, &h) == doctest::Approx(economy::kWoolMake * living::fit_share(flock_fit)));
    CHECK(makes_well(w, pasture, economy::kWool, &h));
    CHECK(make_rate(w, pasture, economy::kFiber, &h) == doctest::Approx(make_rate(w, pasture, economy::kFiber)));  // wool is not fibre
    CHECK(make_rate(w, pasture, economy::kWool) == 0.0);
    h.tamed = bit(living::kGreatGrazer);
    CHECK(make_rate(w, pasture, economy::kWool, &h) == 0.0);
    h.tamed = bit(living::kColdHerd);
    const double cold_fit = living::fit_for(w, &h, living::kColdHerd, pasture);
    CHECK(make_rate(w, pasture, economy::kWool, &h) ==
          doctest::Approx(cold_fit >= living::kUseFit ? 0.5 * economy::kWoolMake * living::fit_share(cold_fit) : 0.0));
    // They shear the herd they live by: beside cattle that do better on their grass, no wool.
    h.tamed = bit(living::kHillFlock) | bit(living::kGreatGrazer);
    CHECK(make_rate(w, pasture, economy::kWool, &h) ==
          doctest::Approx(living::herd_of(w, h) == living::kHillFlock ? economy::kWoolMake * living::fit_share(flock_fit) : 0.0));
    h.tamed = bit(living::kHillFlock);
    h.way = Way::Foraging;
    CHECK(make_rate(w, pasture, economy::kWool, &h) == 0.0);
    h.way = Way::Herding;
    // Who wants it: the cold, and a town of weavers anywhere.
    Group &f = add_group(s, w, l.at(300.0, 0.0), 1500.0, 1.0, 0);
    REQUIRE(f.way == Way::Farming);
    f.tamed = bit(living::kCoolGrain);
    const LandYield &cold = w.land(f.cell);
    CHECK(wool_need(f, cold) == doctest::Approx(economy::kNeedWool * (economy::kWoolWarmLand - cold.temp_c) /
                                                (economy::kWoolWarmLand - economy::kWoolColdLand)));
    LandYield warm = cold;
    warm.temp_c = 25.0;
    CHECK(wool_need(f, warm) == 0.0);
    f.rank = static_cast<int32_t>(SettlementLevel::Town);
    f.culture.use[culture::kWeaving] = 1.0f;
    CHECK(wool_need(f, warm) == doctest::Approx(economy::kWoolCloth));
    f.rank = 0;
    f.culture.use[culture::kWeaving] = 0.0f;
    // The flock's people sell their wool to the farmers, who keep none.
    const int32_t herders = s.groups[0].id, farmers = s.groups[1].id;
    for (int year = 0; year < 20; ++year) {
        for (Group &g : s.groups) {
            g.last_split_years = 1e9;
            g.last_pioneer_years = 1e9;
        }
        run(s, w, sp, 1.0);
    }
    const Route *wool = nullptr;
    for (const Route &r : s.routes)
        if (r.from == herders && r.to == farmers && r.good == economy::kWool) wool = &r;
    REQUIRE(wool != nullptr);
    CHECK(wool->total > 0.0);
    const Group *fg = s.group(farmers);
    REQUIRE(fg != nullptr);
    CHECK(fg->econ.last.made[economy::kWool] == 0.0);
    CHECK(fg->econ.wool_met > 0.0);
    const Group *hg = s.group(herders);
    REQUIRE(hg != nullptr);
    CHECK(hg->econ.last.made[economy::kWool] > 0.0);
}

TEST_CASE("a game from before the fibre plants keeps its kinds and gains the fibres' native areas") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    add_group(s, w, l.at(0.0, 0.0), 100.0, 1.0, 0);
    add_group(s, w, l.at(400.0, 0.0), 100.0, 1.0, 0);
    // A version-36 living section: one range, garden plants (then kind 7) first tamed, kinds a byte a group.
    ByteWriter v;
    v.put<uint8_t>(1);
    v.put<uint32_t>(1);
    v.put<int32_t>(living::kCoolGrain);
    v.put<int32_t>(l.at(0.0, 0.0));
    v.put(500.0f);
    v.put(0.0f);
    v.put<int32_t>(-1);
    v.put<int32_t>(-1);
    v.put<int32_t>(0);
    v.put<uint8_t>(0);
    v.put<uint32_t>(1);
    v.put<int32_t>(7);
    v.put<int32_t>(l.at(400.0, 0.0));
    v.put<int32_t>(1);
    v.put<int32_t>(0);
    v.put(20.0f);
    v.put<uint32_t>(2);
    v.put<uint8_t>(0x81);  // the cool-country grain and garden plants
    v.put<uint8_t>(0x30);  // the hill flock and the great grazer
    living::State st;
    ByteReader r(v.bytes().data(), v.bytes().size());
    REQUIRE(st.load(r, l.grid->cell_count(), s.groups, 36));
    CHECK(s.groups[0].tamed == (bit(living::kCoolGrain) | bit(living::kGardenPlants)));
    CHECK(s.groups[1].tamed == (bit(living::kHillFlock) | bit(living::kGreatGrazer)));
    CHECK(s.groups[0].ills == 0);
    REQUIRE(st.firsts.size() == 1);
    CHECK(st.firsts[0].kind == living::kGardenPlants);
    CHECK(st.fibres_missing);
    s.living = st;
    living::sync_living(s, w, 50.0);
    CHECK_FALSE(s.living.fibres_missing);
    CHECK(s.living.ranges[0].kind == living::kCoolGrain);
    for (size_t i = 1; i < s.living.ranges.size(); ++i) CHECK(living::is_fibre(s.living.ranges[i].kind));
}

TEST_CASE("a kind grown at the edge of its climate is bred for the land, and the bred kind spreads beyond") {
    Land l;
    l.band(300.0, 600.0, [&](int c) { l.temp[c] = 3.0f; });    // cool margin, 0 < x < 600 km
    l.band(1000.0, 800.0, [&](int c) { l.temp[c] = -0.5f; });  // too cold for the wild grain beyond
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Ctx x{s, w, sp, {}, 0.0};
    Group &a = add_group(s, w, l.at(450.0, 0.0), 500.0, 1.0, 0);   // grows it at the cold edge
    Group &b = add_group(s, w, l.at(620.0, 0.0), 500.0, 1.0, 0);   // beyond where it can grow wild
    Group &c = add_group(s, w, l.at(-300.0, 0.0), 500.0, 1.0, 0);  // where it thrives
    for (Group *g : {&a, &b, &c}) g->way = Way::Farming;
    s.groups[0].tamed = bit(living::kCoolGrain);
    s.groups[1].tamed = 0;
    s.groups[2].tamed = bit(living::kCoolGrain);
    const int cold = s.groups[1].cell;
    REQUIRE(living::fit_at(w, living::kCoolGrain, cold) < living::kUseFit);
    REQUIRE(living::fit_reach(w, living::kCoolGrain, cold) >= living::kUseFit);
    const size_t gi = static_cast<size_t>(living::kCoolGrain);
    int arrived_b = -1;
    double a_at_50 = 0.0;
    for (int year = 0; year < 300; ++year) {
        s.season = static_cast<int64_t>(year) * people::kSeasons;
        x.now = year;
        yearly_living(x);
        if (year == 50) a_at_50 = living::shift_of(s.groups[0], living::kCoolGrain);
        if (arrived_b < 0 && (s.groups[1].tamed & bit(living::kCoolGrain))) arrived_b = year;
    }
    // Slowly: a step of half a degree in 25 years, toward the land's own climate and no further.
    CHECK(a_at_50 == doctest::Approx(-1.0));
    CHECK(living::shift_of(s.groups[0], living::kCoolGrain) == doctest::Approx(3.0 - living::kind(living::kCoolGrain).temp_lo1));
    CHECK(s.groups[2].adapt[gi] == 0);  // where it thrives it stays as it was
    // The bred kind crosses into land its wild ancestor never could, and is bred on.
    INFO("arrived in year " << arrived_b);
    CHECK(arrived_b >= 75);
    REQUIRE(arrived_b >= 0);
    CHECK(s.groups[1].crop == living::kCoolGrain);
    CHECK(living::shift_of(s.groups[1], living::kCoolGrain) < living::shift_of(s.groups[0], living::kCoolGrain));
    CHECK(living::fit_for(w, &s.groups[1], living::kCoolGrain, cold) >= living::kUseFit);
    REQUIRE(s.living.breds.size() == 1);
    CHECK(s.living.breds[0].kind == living::kCoolGrain);
    CHECK(s.living.breds[0].colder);
    bool told = false;
    for (const RecordEntry &e : s.record) told = told || e.title == "The cool-country grain, bred for colder land";
    CHECK(told);
    // Migrants take it as bred.
    Group &child = found_group(x, s.groups[1], l.at(700.0, 0.0), 0.3, 100.0);
    CHECK(child.adapt[gi] == s.groups[1].adapt[gi]);
}

TEST_CASE("grain and livestock carry their kind: seed, stock and sickness go with the goods") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = bare_society(w, sp);
    Ctx x{s, w, sp, {}, 0.0};
    const living::Bits grazer = bit(living::kGreatGrazer);
    Group &a = add_group(s, w, l.at(-600.0, 0.0), 3000.0, 1.0, 0);
    a.way = Way::Farming;
    a.tamed = bit(living::kCoolGrain) | grazer;
    a.ills = grazer;
    const int32_t other = add_people(s, w.grid().center(l.at(600.0, 0.0)), "Tavi").id;
    Group &b = add_group(s, w, l.at(600.0, 0.0), 1000.0, 1.0, other);  // far off, no trade link: only the routes
    b.way = Way::Farming;
    b.tamed = 0;
    Group &c = add_group(s, w, l.at(600.0, 600.0), 1000.0, 1.0, other);  // gets only grain
    c.way = Way::Farming;
    c.tamed = 0;
    living::sync_living(s, w, 0.0);
    CHECK(living::goods_kind(s, economy::kGrain, s.groups[0].id) == living::kCoolGrain);
    CHECK(living::goods_kind(s, economy::kLivestock, s.groups[0].id) == living::kGreatGrazer);
    CHECK(living::goods_kind(s, economy::kSalt, s.groups[0].id) == -1);
    auto route = [&](int32_t id, int good, int32_t to) {
        Route r;
        r.id = id;
        r.from = s.groups[0].id;
        r.to = to;
        r.good = good;
        r.arrived_last = 50.0;
        return r;
    };
    s.routes = {route(1, economy::kGrain, s.groups[1].id), route(2, economy::kLivestock, s.groups[1].id), route(3, economy::kGrain, s.groups[2].id)};
    for (int year = 0; year < 60; ++year) {
        s.season = static_cast<int64_t>(year) * people::kSeasons;
        x.now = year;
        yearly_living(x);
    }
    CHECK((s.groups[1].tamed & bit(living::kCoolGrain)) != 0);  // seed with the grain
    CHECK((s.groups[1].tamed & grazer) != 0);                   // breeding stock with the livestock
    CHECK((s.groups[2].tamed & bit(living::kCoolGrain)) != 0);
    CHECK((s.groups[2].tamed & grazer) == 0);                   // grain brings no herd
    CHECK(s.groups[1].adapt[static_cast<size_t>(living::kCoolGrain)] == s.groups[0].adapt[static_cast<size_t>(living::kCoolGrain)]);
    // The herd's sickness rides with the livestock, not with the grain, from a place where it
    // goes round (a town of keepers great enough that it never dies out there).
    s.groups[0].population = 400000.0;
    s.groups[0].ill_ago.fill(0);
    s.groups[1].ills = s.groups[2].ills = 0;
    s.groups[1].tamed = s.groups[2].tamed = bit(living::kCoolGrain);
    for (int year = 60; year < 80; ++year) {
        s.season = static_cast<int64_t>(year) * people::kSeasons;
        x.now = year;
        yearly_sickness(x);
    }
    CHECK(s.groups[1].ills == grazer);
    CHECK(s.groups[2].ills == 0);
    // A root crop keeps worse than grain.
    Group roots = s.groups[0], grain = s.groups[0];
    roots.crop = living::kRootCrop;
    grain.crop = living::kCoolGrain;
    roots.econ.stock[economy::kGrain] = grain.econ.stock[economy::kGrain] = 1000.0;
    econ_spoil(roots, 1.0);
    econ_spoil(grain, 1.0);
    CHECK(1000.0 - roots.econ.stock[economy::kGrain] == doctest::Approx(living::kRootSpoil * (1000.0 - grain.econ.stock[economy::kGrain])));
}

TEST_CASE("the wild ranges, the first tamed, each group's kinds and sicknesses, and its wool are saved") {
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
    s.living.sicknesses.push_back({living::kGreatGrazer, l.at(0.0, 0.0), 0, 0, 40.0f, 1234.5});
    Group &first = add_group(s, w, l.at(0.0, 0.0), 100.0, 1.0, 0);
    first.tamed = bit(living::kRootCrop) | bit(living::kGreatGrazer) | bit(living::kHotFibre) | bit(living::kGardenPlants);
    first.ills = bit(living::kGreatGrazer);
    first.adapt[static_cast<size_t>(living::kRootCrop)] = -250;
    first.adapt[static_cast<size_t>(living::kGreatGrazer)] = 75;
    first.among = {200, 35, 0};
    first.ill_ago = {0, 45, 255};
    first.econ.stock[economy::kWool] = 12.5;
    first.econ.wool_met = 0.75;
    s.living.breds.push_back({living::kRootCrop, l.at(0.0, 0.0), 0, 0, 80.0f, true});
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
    REQUIRE(t.living.sicknesses.size() == 1);
    CHECK(t.living.sicknesses[0].dead == doctest::Approx(1234.5));
    CHECK(t.groups[0].tamed ==
          (bit(living::kRootCrop) | bit(living::kGreatGrazer) | bit(living::kHotFibre) | bit(living::kGardenPlants)));
    CHECK(t.groups[0].ills == bit(living::kGreatGrazer));
    CHECK(t.groups[0].adapt[static_cast<size_t>(living::kRootCrop)] == -250);
    CHECK(t.groups[0].adapt[static_cast<size_t>(living::kGreatGrazer)] == 75);
    CHECK(t.groups[0].among == std::array<uint8_t, 3>{200, 35, 0});
    CHECK(t.groups[0].ill_ago == std::array<uint8_t, 3>{0, 45, 255});
    CHECK(t.groups[0].econ.stock[economy::kWool] == doctest::Approx(12.5));
    CHECK(t.groups[0].econ.wool_met == doctest::Approx(0.75));
    REQUIRE(t.living.breds.size() == 1);
    CHECK(t.living.breds[0].colder);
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
        const living::Bits wild = static_cast<living::Bits>(living::wild_at(s, g.cell) & living::kFood);
        wild_fits += living::best_factor(w, wild, g.cell, 0) > 0.0 || living::best_factor(w, wild, g.cell, 1) > 0.0;
        no_fields += w.land(g.cell).fields <= 0.0 && w.land(g.cell).floodplain <= 0.0;
    }
    std::printf("foragers: %d bands, %d camps, %d villages; a held crop fits for %d, a wild one for %d; no field land for %d\n", stage[0],
                stage[1], stage[2], crop_fits, wild_fits, no_fields);
    for (const living::FirstTame &f : s.living.firsts)
        std::printf("  first tamed %-20s year %6.0f, %5.0f km from the homeland\n", living::kind(f.kind).name, f.years - start,
                    w.distance_km(home, w.grid().center(f.cell)));
    // Herd sickness: where each rose, all it killed, the places where it goes round now, those it
    // died out in (and those of them open to it again), and the places exposed to its herd.
    for (const living::FirstSick &f : s.living.sicknesses) {
        int seasoned = 0, going = 0, open = 0, exposed = 0, kept = 0;
        for (const Group &g : s.groups) {
            seasoned += (g.ills >> f.kind) & 1u;
            going += living::going(g, f.kind);
            open += ((g.ills >> f.kind) & 1u) && living::open_to(g, f.kind);
            exposed += living::exposed(g, f.kind);
            kept += (g.tamed >> f.kind) & 1u;
        }
        std::printf("  sickness of the %-17s year %6.0f, %5.0f km from the homeland; %8.0f dead; %d places came through it, "
                    "%d where it goes round, %d where it died out long enough to strike again; %d exposed (%d keep it) of %zu\n",
                    living::kind(f.kind).name, f.years - start, w.distance_km(home, w.grid().center(f.cell)), f.dead, seasoned, going, open,
                    exposed, kept, s.groups.size());
    }
    // Wool: who makes it, who sells it, and how far the routes carry it.
    {
        int makers = 0, specialists = 0, routes = 0, sea = 0;
        double made = 0.0, carried = 0.0, met = 0.0, want = 0.0;
        for (const Group &g : s.groups) {
            makers += g.econ.last.made[economy::kWool] > 0.0;
            specialists += g.econ.specialty == economy::kWool && g.econ.craft > 0.0;
            made += g.econ.last.made[economy::kWool];
            const double need = wool_need(g, w.land(g.cell));
            if (need > 0.0) {
                met += g.econ.wool_met * g.population;
                want += g.population;
            }
        }
        double longest = 0.0;
        for (const Route &r : s.routes) {
            if (!r.open || r.good != economy::kWool) continue;
            ++routes;
            sea += r.by_sea();
            carried += r.arrived_last;
            const Group *a = s.group(r.from), *b = s.group(r.to);
            if (a && b) longest = std::max(longest, w.distance_km(a->cell, b->cell));
        }
        std::printf("wool: %d places shear it (%d live by selling it), %.0f made a year; %d open routes (%d by sea, the longest %.0f km) "
                    "carried %.0f; wool needs met %.2f where it is wanted\n",
                    makers, specialists, made, routes, sea, longest, carried, want > 0.0 ? met / want : 0.0);
        for (const RecordEntry &e : s.record)
            if (e.kind == RecordKind::Trade && e.title.find("turns to wool") != std::string::npos) {
                std::printf("  first wool village: year %.0f, %s\n", e.years - start, e.title.c_str());
                break;
            }
    }
    for (const RecordEntry &e : s.record)
        if (e.kind == RecordKind::Problem && e.title.find("sickness") != std::string::npos)
            std::printf("    year %6.0f %s: %.0f to %.0f people. %s\n", e.years - start, e.title.c_str(), e.before_people, e.after_people,
                        e.cause.c_str());
    // Kinds bred for their land: the first beyond the wild climate, and the places living by a bred kind.
    for (const living::FirstBred &f : s.living.breds)
        std::printf("  bred %-20s for %s land: year %6.0f, %5.0f km from the homeland\n", living::kind(f.kind).name, f.colder ? "colder" : "hotter",
                    f.years - start, w.distance_km(home, w.grid().center(f.cell)));
    {
        int bred = 0, beyond = 0;
        double most = 0.0;
        for (const Group &g : s.groups)
            for (const int k : {g.way == Way::Farming ? static_cast<int>(g.crop) : -1, g.way != Way::Foraging ? static_cast<int>(g.herd) : -1}) {
                if (k < 0 || living::shift_of(g, k) == 0.0) continue;
                ++bred;
                beyond += living::fit_at(w, k, g.cell) < living::kUseFit;
                most = std::max(most, std::fabs(living::shift_of(g, k)));
            }
        std::printf("bred: %d crops and herds lived by are bred for their land (%d beyond the wild climate), at most %.1f C\n", bred, beyond, most);
    }
    // Fibre: the places that hold a fibre plant, fibre needs met, and the peoples who sail.
    {
        int with = 0, farmers = 0;
        double met_with = 0.0, met_without = 0.0;
        for (const Group &g : s.groups) {
            if (g.way != Way::Farming) continue;
            ++farmers;
            const bool f = living::fibre_factor(w, g) > 0.0;
            with += f;
            (f ? met_with : met_without) += g.econ.fiber_met;
        }
        int sailing = 0;
        for (const People &p : s.peoples) sailing += p.sail_since >= 0.0;
        std::printf("fibre: %d of %d farming places sow a fibre plant; fibre needs met %.2f with one, %.2f without; %d of %zu peoples sail\n",
                    with, farmers, with ? met_with / with : 0.0, farmers > with ? met_without / (farmers - with) : 0.0, sailing,
                    s.peoples.size());
    }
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
        living::Bits kinds = 0;
        for (const living::Range &r : sim.society().living.ranges) {
            if (w.distance_km(w.home(), w.grid().center(r.cell)) - r.radius_km > people::kMaxKnownKm) continue;
            kinds |= bit(r.kind);
            (living::is_animal(r.kind) ? animals : plants)++;
        }
        std::printf("seed %2d: %2zu ranges; within %.0f km of the homeland %d plant and %d animal ranges: %s\n", seed,
                    sim.society().living.ranges.size(), people::kMaxKnownKm, plants, animals, living::kinds_words(kinds).c_str());
    }
}
