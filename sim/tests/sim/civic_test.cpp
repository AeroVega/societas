// Technology web Phase 7 (docs/sprints/phase-7-towns-health-power.md): water, sickness and power. The
// scenarios there, written before the rules.
#include <algorithm>
#include <cmath>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::culture;

namespace {

void give(Group &g, int p, float use = 1.0f) {
    g.culture.known.set(p);
    g.culture.heard[p] = 1.0f;
    g.culture.use[p] = use;
    g.culture.from[p] = g.people;
}

// The made-up continent raised into a low dome, so that rivers run off it, with a dry country in its west.
struct Country {
    Land land;
    SocietyWorld world;
    Species sp;
    int river = -1, dry = -1;

    Country() {
        for (int c = 0; c < land.grid->cell_count(); ++c) {
            if (!land.on_land(c)) continue;
            const double d = angle_between(land.grid->center(c), land.home) * Land::R;
            land.elev[c] = static_cast<float>(900.0 - 0.45 * d);
            if (land.x(c) < -600.0) land.rain[c] = 180.0f;
        }
        land.world(world);
        sp = species_at(land);
        double most = 0.0;
        for (int c = 0; c < land.grid->cell_count(); ++c) {
            if (!land.on_land(c) || !world.land(c).settle) continue;
            const LandYield &y = world.land(c);
            if (y.river && y.flow_km3 > most && land.x(c) > -500.0) {
                most = y.flow_km3;
                river = c;
            }
            if (!y.river && !y.lake_shore && land.x(c) < -700.0 && dry < 0) dry = c;
        }
        REQUIRE(river >= 0);
        REQUIRE(dry >= 0);
    }
    Society society() {
        Society s = farming_society(world, sp);
        add_people(s, land.home, "Far");
        return s;
    }
};

// A year of water, works, machines and sickness, and nothing else.
void civic_year(Society &s, Country &c) {
    detail::Ctx x{s, c.world, c.sp, {}, s.season_end_years()};
    detail::yearly_civic(x);
    s.season_start_years += 1.0;
    s.season += people::kSeasons;
}

Group &village(Society &s, Country &c, int cell, double people) {
    Group &g = add_group(s, c.world, cell, people, 1.0);
    g.econ.timber_met = 1.0;
    g.econ.fiber_met = 1.0;
    return g;
}

void link(Society &s, const Group &a, const Group &b) {
    TradeLink l;
    l.a = std::min(a.id, b.id);
    l.b = std::max(a.id, b.id);
    l.land = 1.0;
    l.path = {(a.id < b.id ? a : b).cell, (a.id < b.id ? b : a).cell};
    l.modes = {TravelMode::Land};
    s.links.push_back(l);
}

std::string closed(Society &s, Country &c, const TradeLink &l) {
    detail::Ctx x{s, c.world, c.sp, {}, s.season_start_years};
    return detail::link_closed(x, l);
}

}  // namespace

TEST_CASE("phase 7: a dry village is short of clean water, and a crowded riverside one has plenty of foul") {
    Country c;
    Society s = c.society();
    village(s, c, c.dry, 9000.0);
    village(s, c, c.river, 16000.0);
    civic_year(s, c);
    const civic::Place &dry = s.groups[0].civics, &wet = s.groups[1].civics;
    CHECK(dry.supply < 0.7f);
    CHECK(dry.clean > wet.clean);
    CHECK(wet.supply == 1.0f);
    CHECK(wet.clean < 0.6f);
}

TEST_CASE("phase 7: wells answer a want of water, drains and guarded springs answer foul water, and neither does the other's work") {
    Country c;
    const auto after = [&](int cell, double people, std::vector<int> ways) {
        Society s = c.society();
        Group &g = village(s, c, cell, people);
        for (const int p : ways) give(g, p);
        for (int y = 0; y < 30; ++y) {
            s.groups[0].population = people;  // the same crowd, so only the works differ
            civic_year(s, c);
        }
        return s.groups[0].civics;
    };
    const civic::Place plain = after(c.dry, 12000.0, {});
    const civic::Place wells = after(c.dry, 12000.0, {kWells});
    const civic::Place drained = after(c.dry, 12000.0, {kDrains, kGuardedSprings});
    CHECK(wells.supply > plain.supply + 0.1f);
    CHECK(drained.supply == plain.supply);

    const civic::Place foul = after(c.river, 16000.0, {});
    const civic::Place cleared = after(c.river, 16000.0, {kDrains, kGuardedSprings});
    const civic::Place dug = after(c.river, 16000.0, {kWells});
    CHECK(cleared.clean > foul.clean + 0.2f);
    CHECK(dug.clean == foul.clean);
}

TEST_CASE("phase 7: a village outgrows its wells, and loses them without timber to mend them") {
    Country c;
    Society s = c.society();
    give(village(s, c, c.dry, 4000.0), kWells);
    const auto years = [&](int n, double people) {
        for (int y = 0; y < n; ++y) {
            s.groups[0].population = people;
            civic_year(s, c);
        }
        return s.groups[0].civics.supply;
    };
    const float served = years(40, 4000.0);
    REQUIRE(served > 0.9f);
    s.groups[0].population = 6000.0;
    civic_year(s, c);
    CHECK(s.groups[0].civics.supply < served - 0.08f);  // the same wells, half as many mouths again
    const float grown = years(40, 6000.0);
    CHECK(grown > 0.9f);                                // more were dug
    s.groups[0].econ.timber_met = 0.0;
    const float neglected = years(10, 6000.0);
    CHECK(neglected < grown - 0.3f);
    s.groups[0].econ.timber_met = 1.0;
    CHECK(years(40, 6000.0) > 0.9f);
    CHECK(years(40, 40000.0) < 0.6f);  // dry ground holds only so much to dig to
}

TEST_CASE("phase 7: a small village by clean water needs none of it and suffers nothing") {
    Country c;
    Society s = c.society();
    village(s, c, c.river, 150.0);
    for (int y = 0; y < 100; ++y) civic_year(s, c);
    CHECK(s.groups[0].population == 150.0);
    CHECK(s.groups[0].civics.supply == 1.0f);
    CHECK(s.groups[0].civics.clean == 1.0f);
    CHECK(s.civics.fouled == 0.0);
}

TEST_CASE("phase 7: a fever travels the ties between villages and never reaches one without them, and the Record says where from") {
    Country c;
    Society s = c.society();
    village(s, c, c.river, 1500.0);
    village(s, c, c.dry, 1500.0);
    village(s, c, c.river, 1500.0);  // no ties
    link(s, s.groups[0], s.groups[1]);
    REQUIRE(closed(s, c, s.links[0]).empty());
    for (int y = 0; y < 200 && s.groups[1].civics.struck[civic::kFever] < 0.0f; ++y) {
        s.groups[0].civics.struck[civic::kFever] = static_cast<float>(s.season_end_years()) - 1.0f;  // sick there still
        civic_year(s, c);
    }
    CHECK(s.groups[1].civics.struck[civic::kFever] >= 0.0f);
    CHECK(s.groups[1].population < 1500.0);
    CHECK(s.groups[1].civics.immune[civic::kFever] > 0.0f);
    CHECK(s.groups[2].civics.struck[civic::kFever] < 0.0f);
    CHECK(s.groups[2].civics.sick == 0.0f);
    REQUIRE(!s.civics.outbreaks.empty());
    CHECK(s.civics.outbreaks[0].group == s.groups[0].id);
    const bool told = std::any_of(s.record.begin(), s.record.end(), [&](const RecordEntry &e) {
        return e.title.find("spotted fever goes out from") != std::string::npos;
    });
    CHECK(told);
    // Those who had it are spared for a while, and less as the born replace them.
    const float immune = s.groups[1].civics.immune[civic::kFever];
    s.links.clear();
    for (int y = 0; y < 30; ++y) civic_year(s, c);
    CHECK(s.groups[1].civics.immune[civic::kFever] < 0.6f * immune);
}

TEST_CASE("phase 7: shut gates keep sickness out and keep trade out with it") {
    Country c;
    Society s = c.society();
    constexpr int kPairs = 200;
    for (int i = 0; i < kPairs; ++i) {
        village(s, c, c.river, 1000.0);
        Group &other = village(s, c, c.river, 1000.0);
        if (i % 2) give(other, culture::kIsolation);
    }
    for (int i = 0; i < kPairs; ++i) link(s, s.groups[2 * i], s.groups[2 * i + 1]);
    for (int i = 0; i < kPairs; ++i) s.groups[2 * i].civics.struck[civic::kFever] = static_cast<float>(s.season_end_years()) - 1.0f;
    civic_year(s, c);
    int open_struck = 0, shut_struck = 0, shut_links = 0;
    for (int i = 0; i < kPairs; ++i) {
        const bool struck = s.groups[2 * i + 1].civics.struck[civic::kFever] >= 0.0f;
        (i % 2 ? shut_struck : open_struck) += struck;
        if (i % 2) shut_links += closed(s, c, s.links[static_cast<size_t>(i)]) == "gates shut against sickness";
    }
    CHECK(open_struck > 3 * std::max(1, shut_struck));
    CHECK(shut_links == kPairs / 2);
    CHECK(s.civics.shut == kPairs / 2);
    // The gates open again the next year.
    civic_year(s, c);
    s.season_start_years += 1.0;
    CHECK(closed(s, c, s.links[1]).empty());
}

TEST_CASE("phase 7: tending the sick saves lives and takes hands") {
    Country c;
    const auto dead_of = [&](bool tend) {
        Society s = c.society();
        for (int i = 0; i < 100; ++i) {
            Group &source = village(s, c, c.river, 1000.0);
            source.civics.struck[civic::kFever] = static_cast<float>(s.season_end_years()) - 1.0f;
            Group &g = village(s, c, c.river, 1000.0);
            if (tend) give(g, kTending);
        }
        for (int i = 0; i < 100; ++i) link(s, s.groups[2 * i], s.groups[2 * i + 1]);
        civic_year(s, c);
        double dead = 0.0;
        for (int i = 0; i < 100; ++i) dead += 1000.0 - s.groups[2 * i + 1].population;
        return dead;
    };
    const double plain = dead_of(false), tended = dead_of(true);
    REQUIRE(plain > 0.0);
    CHECK(tended < 0.75 * plain);
    Society s = c.society();
    Group g = village(s, c, c.river, 1000.0), nursing = g;
    give(nursing, kTending);
    CHECK(detail::hands_free(nursing) < detail::hands_free(g));
}

TEST_CASE("phase 7: clean water keeps the flux away") {
    Country c;
    const auto dead_of = [&](bool clear) {
        Society s = c.society();
        for (int i = 0; i < 60; ++i) {
            Group &g = village(s, c, c.river, 12000.0);
            if (clear) {
                give(g, kDrains);
                give(g, kGuardedSprings);
                g.civics.drains_for = 15000.0f;
                g.civics.drains = 1.0f;
            }
        }
        for (int y = 0; y < 60; ++y) {
            for (Group &g : s.groups) g.population = 12000.0;
            civic_year(s, c);
        }
        return s.civics.dead[civic::kFlux] + s.civics.fouled;
    };
    const double foul = dead_of(false), clean = dead_of(true);
    CHECK(clean < 0.5 * foul);
}

TEST_CASE("phase 7: a water mill wants a stream, a windmill wants wind, and where there is neither nothing turns") {
    Country c;
    const auto run = [&](int cell, int mill, double wind_ms) {
        c.world.set_winds(c.land.grid, std::vector<float>(static_cast<size_t>(c.land.grid->cell_count()), static_cast<float>(wind_ms)));
        Society s = c.society();
        give(village(s, c, cell, 2000.0), mill);
        for (int y = 0; y < 5; ++y) civic_year(s, c);
        return s.groups[0].civics;
    };
    const civic::Place on_river = run(c.river, kWatermill, 2.0), on_dry = run(c.dry, kWatermill, 2.0);
    CHECK(on_river.power > 0.3f);
    CHECK(on_dry.power == 0.0f);
    CHECK(on_dry.mill_idle == civic::Idle::Stream);
    const civic::Place windy = run(c.dry, kWindmill, 8.0), still = run(c.dry, kWindmill, 2.0);
    CHECK(windy.drive == civic::Power::Wind);
    CHECK(windy.power > 0.3f);
    CHECK(still.power == 0.0f);
    CHECK(still.mill_idle == civic::Idle::Wind);
}

TEST_CASE("phase 7: a working mill frees hands for crafts, and one that stands still frees none") {
    Country c;
    Society s = c.society();
    Group g = village(s, c, c.river, 2000.0);
    give(g, kWeaving);
    give(g, kPottery);
    give(g, kWatermill);
    g.way = Way::Farming;
    Group turning = g;
    turning.civics.power = 0.8f;
    CHECK(craft_people(turning) > craft_people(g));
    CHECK(mill_saving(g) == 0.0);
    // The fields still grow what a plain farm grows.
    const auto fields = [](const Group &v) { return detail::culture_labour(v) * farm_saving(v) * detail::hands_free(v); };
    CHECK(fields(turning) >= 0.99 * fields(g));
}

TEST_CASE("phase 7: a furnace burns wood, goes cold without it and lights again when it comes back") {
    Country c;
    Society s = c.society();
    give(village(s, c, c.river, 2000.0), kFurnaces);
    Group &g = s.groups[0];
    g.econ.stock[economy::kTimber] = 1000.0;
    for (int y = 0; y < 3; ++y) civic_year(s, c);
    CHECK(s.groups[0].civics.heat > 0.3f);
    CHECK(s.groups[0].econ.stock[economy::kTimber] < 1000.0);
    s.groups[0].econ.stock[economy::kTimber] = 0.0;
    civic_year(s, c);
    CHECK(s.groups[0].civics.heat == 0.0f);
    CHECK(s.groups[0].civics.furnace_idle == civic::Idle::Fuel);
    s.groups[0].econ.stock[economy::kTimber] = 1000.0;
    civic_year(s, c);
    CHECK(s.groups[0].civics.heat > 0.3f);
}

TEST_CASE("phase 7: a pump wins back part of a deep vein") {
    Country c;
    Society s = c.society();
    Group &g = village(s, c, c.river, 2000.0);
    SocietyWorld::Outcrop rock;
    rock.good = economy::kCopper;
    rock.reserve = 100.0;
    rock.root = c.river;
    s.ore_drawn.push_back({c.river, economy::kCopper, 70.0f, 1});
    const double dry = detail::ore_yield_factor(s, g, rock);
    g.civics.pump = 1.0f;
    const double pumped = detail::ore_yield_factor(s, g, rock);
    CHECK(pumped > dry);
    CHECK(pumped <= 1.0);
    s.ore_drawn[0].drawn = 100.0f;
    CHECK(detail::ore_yield_factor(s, g, rock) == 0.0);  // an empty vein stays empty
}

TEST_CASE("phase 7: lifting wheels water more fields on a river and reach it when it runs low") {
    Country c;
    Society s = c.society();
    Group &g = village(s, c, c.river, 2000.0);
    g.way = Way::Farming;
    give(g, kWaterLift);
    g.econ.stock[economy::kTimber] = 1000.0;
    const double before = detail::culture_land(c.world, g);
    for (int y = 0; y < 3; ++y) civic_year(s, c);
    CHECK(s.groups[0].civics.lift > 0.3f);
    CHECK(detail::culture_land(c.world, s.groups[0]) > before);
    SeasonFood low;
    low.total = 0.5;
    low.low_river = 0.4;
    low.flood = 0.1;
    detail::culture_shield(s.groups[0], low);
    CHECK(low.total > 0.5);
    CHECK(low.low_river < 0.4);
    CHECK(low.flood == 0.1);  // a wheel does nothing against a flood
}

TEST_CASE("phase 7: a way known and not used changes nothing") {
    Country c;
    Society s = c.society();
    village(s, c, c.river, 2000.0);
    village(s, c, c.river, 2000.0);
    for (const int p : {kWells, kGuardedSprings, kDrains, kWatermill, kWindmill, kFurnaces, kPumps, kWaterLift}) give(s.groups[1], p, 0.0f);
    for (Group &g : s.groups) g.econ.stock[economy::kTimber] = 500.0;
    for (int y = 0; y < 5; ++y) civic_year(s, c);
    const Group &a = s.groups[0], &b = s.groups[1];
    CHECK(a.population == b.population);
    CHECK(a.civics.supply == b.civics.supply);
    CHECK(a.civics.clean == b.civics.clean);
    CHECK(a.econ.stock[economy::kTimber] == b.econ.stock[economy::kTimber]);
    CHECK(mill_saving(b) == 0.0);
}

TEST_CASE("phase 7: what a village holds of water and sickness is saved and read back") {
    civic::Place p;
    p.supply = 0.5f;
    p.wells_for = 900.0f;
    p.drive = civic::Power::Wind;
    p.furnace_idle = civic::Idle::Fuel;
    p.immune = {0.25f, 0.5f};
    p.struck = {12.0f, civic::kNever};
    p.outbreak = {0, civic::kNoOutbreak};
    civic::State st;
    st.outbreaks.push_back({});
    st.outbreaks[0].cell = 3;
    st.outbreaks[0].places = 4;
    st.dead = {10.0, 20.0};
    st.told_mill = true;
    ByteWriter w;
    st.save(w);
    p.save(w);
    ByteReader r(w.bytes().data(), w.bytes().size());
    civic::State st2;
    civic::Place q;
    REQUIRE(st2.load(r, 100));
    REQUIRE(q.load(r, st2.outbreaks.size()));
    CHECK(st2.outbreaks[0].places == 4);
    CHECK(st2.told_mill);
    CHECK(q.wells_for == 900.0f);
    CHECK(q.drive == civic::Power::Wind);
    CHECK(q.furnace_idle == civic::Idle::Fuel);
    CHECK(q.immune[1] == 0.5f);
    CHECK(q.outbreak[0] == 0);
}

TEST_CASE("phase 7: the view is told what shows of a village's water, power and health") {
    Group g;
    g.survival.home = Home::Village;
    CHECK(civic::seen(g, 100.0) == 0u);
    give(g, kWells);
    give(g, kDrains);
    give(g, kFurnaces);
    g.civics.wells_for = 3200.0f;
    g.civics.drains = 0.8f;
    g.civics.power = 0.5f;
    g.civics.drive = civic::Power::Wind;
    g.civics.sick = 0.15f;
    g.civics.shut_until = 101.0;
    g.civics.lift = 0.6f;
    uint32_t v = civic::seen(g, 100.0);
    CHECK((v & civic::kSeenWindTurns) != 0u);
    CHECK((v & civic::kSeenWaterTurns) == 0u);
    CHECK(((v >> civic::kSeenWells) & 7u) == 3u);
    CHECK((v & civic::kSeenDrains) != 0u);
    CHECK((v & civic::kSeenFurnace) != 0u);
    CHECK((v & civic::kSeenFurnaceLit) == 0u);   // no heat: cold, with no smoke
    CHECK(((v >> civic::kSeenSick) & 3u) == 2u);
    CHECK((v & civic::kSeenShut) != 0u);
    CHECK((v & civic::kSeenLiftTurns) != 0u);
    CHECK((v & civic::kSeenPumpTurns) == 0u);
    // A mill that stands still does not turn, and gates open again.
    g.civics.power = 0.0f;
    v = civic::seen(g, 102.0);
    CHECK((v & civic::kSeenWindTurns) == 0u);
    CHECK((v & civic::kSeenShut) == 0u);
}
