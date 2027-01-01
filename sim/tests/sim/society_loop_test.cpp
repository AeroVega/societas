// The loop's promises (sprint 6): early answers are cheap and late ones save
// less; clear skies bring a flood down; time stops for what matters; the
// preview tells the truth; the hungry move to better land; a people never
// dies out; the first crop earns mana once when it actually comes in.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

void committed(Simulation &sim, uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
}

void run_years(Simulation &sim, double years) {
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double end = sim.time_years() + years;
    int guard = 0;
    while (sim.time_years() < end && guard++ < 200000) {
        if (sim.paused()) {
            sim.apply(Command::set_speed(society::kLastSpeedIndex));
            sim.apply(Command::set_paused(false));
        }
        sim.step();
    }
}

// Advances a copy of the society to the start of a given season of the year.
void advance_to_season(Society &s, SocietyWorld &world, Species &sp, int season_of_year) {
    int guard = 0;
    while (s.season_of_year() != season_of_year && guard++ < 16) advance_society(s, world, sp, s.season_end_years());
}

// The driest farming group, off the rivers if there is one (its crop then
// follows its own rain alone); -1 if none farms yet.
int driest_farming_group(const Society &s, SocietyWorld &world) {
    int best = -1, best_river = -1;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const Group &g = s.groups[i];
        if (g.way != Way::Farming || g.first_crop) continue;
        int &slot = world.land(g.cell).river ? best_river : best;
        if (slot < 0 || world.land(g.cell).rain_mm < world.land(s.groups[slot].cell).rain_mm) slot = static_cast<int>(i);
    }
    return best >= 0 ? best : best_river;
}

}  // namespace

TEST_CASE("rain called early in the growing season saves more of the harvest than rain called late") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    run_years(sim, 120.0);
    REQUIRE(sim.society().cultivation);
    SocietyWorld &world = sim.society_world_mut();
    Society early = sim.society();
    Species sp = sim.species();
    advance_to_season(early, world, sp, 0);
    // A dry year over the whole known land (an echo stands in for the
    // weather: it has no record of its own).
    WeatherEvent dry;
    dry.id = 8000;
    dry.parent = 7999;
    dry.center = sp.origin;
    dry.radius_km = 3000.0;
    dry.start_years = early.season_start_years;
    dry.end_years = early.season_start_years + 1.0;
    dry.hold_share = 0.6;
    early.events.push_back(dry);
    refresh_outlooks(early, world, sp, early.season_start_years);
    Society late = early;
    Species sp_late = sp;
    advance_to_season(late, world, sp_late, 2);
    const int gi = driest_farming_group(early, world);
    // REQUIRE doesn't stop a test case in this build (no exceptions): return.
    if (gi < 0) {
        FAIL_CHECK("no farming group yet");
        return;
    }
    const int32_t id = early.groups[gi].id;
    const Vec3 at = world.grid().center(early.groups[gi].cell);
    auto outlook = [&](const Society &s) {
        for (const Group &g : s.groups)
            if (g.id == id) return g.harvest_outlook;
        return 0.0;
    };
    early.mana = late.mana = 100.0;
    const double early_before = outlook(early);
    REQUIRE(cast_weather(early, world, sp, WeatherTool::Rain, at, early.season_start_years, 0.0, 0.0));
    const double early_gain = outlook(early) - early_before;
    // Late: the same rain once two of the three growing seasons are past.
    const double late_before = outlook(late);
    REQUIRE(cast_weather(late, world, sp_late, WeatherTool::Rain, at, late.season_start_years, 0.0, 0.0));
    const double late_gain = outlook(late) - late_before;
    MESSAGE("dry farm land " << world.land(early.groups[gi].cell).rain_mm << " mm: early gain " << early_gain
                             << ", late gain " << late_gain);
    CHECK(early_gain > 0.05);
    CHECK(late_gain >= 0.0);
    CHECK(early_gain > 1.5 * late_gain);
    // Both cost the same, but for the few born near by since: late is dearer for what it saves.
    CHECK(early.mana == doctest::Approx(late.mana).epsilon(0.005));
}

TEST_CASE("clear skies over the upper river bring its flood down") {
    Simulation sim;
    committed(sim);
    SocietyWorld &world = sim.society_world_mut();
    const Drainage &d = world.drainage();
    int cell = -1;
    for (const int c : d.order)
        if (d.river(c) && d.basin_km2[c] > 300000.0 && world.land(c).floodplain > 0.0 &&
            (cell < 0 || d.basin_km2[c] < d.basin_km2[cell]))
            cell = c;
    REQUIRE(cell >= 0);
    const double t = sim.society().season_end_years();
    WeatherEvent clear;
    clear.id = 777;
    clear.tool = WeatherTool::ClearSkies;
    clear.center = normalize(Vec3{d.basin_x[cell], d.basin_y[cell], d.basin_z[cell]});
    clear.radius_km = 600.0;
    clear.start_years = t;
    clear.end_years = t + 0.5;
    clear.hold_share = 0.7;
    const SeasonWeather before = world.season_weather(cell, 0, 0, t, t + 0.25, {}, true);
    const SeasonWeather after = world.season_weather(cell, 0, 0, t, t + 0.25, {clear}, true);
    CHECK(after.river < before.river - 0.02);
    // On a river in flood, that is food saved on the floodplain.
    SeasonWeather flood = before;
    flood.river = flood.river_natural = 2.2;
    SeasonWeather calmer = flood;
    calmer.river = 2.2 + (after.river - before.river);
    const LandYield &y = world.land(cell);
    CHECK(season_food(y, Way::Farming, calmer).total > season_food(y, Way::Farming, flood).total);
}

TEST_CASE("a river gauge learns only from a completed high water season") {
    Simulation sim;
    committed(sim, 3);  // (whose home river one rain can raise far enough)
    SocietyWorld &world = sim.society_world_mut();
    Society quiet = sim.society();
    Species species = sim.species();
    REQUIRE(quiet.gauge_cell >= 0);
    // The gauge stands on whatever river is nearest home, which may be too great for one rain to raise;
    // put it on the smallest river with a floodplain, where one can.
    const Drainage &d = world.drainage();
    int cell = -1;
    for (const int32_t c : d.order)
        if (d.river(c) && !d.lake[c] && d.basin_km2[c] > 30000.0 && world.land(c).floodplain > 0.0 && world.distance_km(world.grid().cell_at(world.home()), c) < 0.8 * quiet.known_km &&
            (cell < 0 || d.basin_km2[c] < d.basin_km2[cell]))
            cell = c;
    REQUIRE(cell >= 0);
    quiet.gauge_cell = cell;
    quiet.gauge_first_season = quiet.season;
    refresh_outlooks(quiet, world, species, quiet.season_start_years);
    CHECK(quiet.gauge_expected_flow <= 1.5);
    CHECK_FALSE(quiet.gauge_improved);
    Society improved_quiet = quiet;
    improved_quiet.gauge_improved = true;
    CHECK_FALSE(improved_quiet.gauge_high_water());
    Society played = quiet;
    played.mana = 100.0;
    const Vec3 basin = normalize(Vec3{d.basin_x[cell], d.basin_y[cell], d.basin_z[cell]});
    REQUIRE(cast_weather(played, world, species, WeatherTool::Rain, basin, played.season_start_years, 0.0, 0.0));
    Society flood = played;
    CHECK(flood.gauge_expected_flow > 1.5);
    CHECK_FALSE(flood.gauge_improved);
    CHECK_FALSE(flood.gauge_high_water());
    Society improved_flood = flood;
    improved_flood.gauge_improved = true;
    CHECK(improved_flood.gauge_high_water());
    advance_society(flood, world, species, flood.season_end_years());
    CHECK(flood.gauge_last_flow > 1.5);
    CHECK(flood.gauge_improved);
    CHECK(flood.gauge_high_water());
    ByteWriter writer;
    flood.save(writer);
    ByteReader reader(writer.bytes().data(), writer.bytes().size());
    Society restored;
    REQUIRE(restored.load(reader, world.grid().cell_count()));
    CHECK(restored.gauge_cell == cell);
    CHECK(restored.gauge_improved);
    CHECK(restored.gauge_last_flow == doctest::Approx(flood.gauge_last_flow));
    Society dry_channel = flood;
    for (int c : world.drainage().order) {
        if (!world.drainage().river(c)) {
            dry_channel.gauge_cell = c;
            break;
        }
    }
    REQUIRE_FALSE(world.drainage().river(dry_channel.gauge_cell));
    refresh_outlooks(dry_channel, world, species, dry_channel.season_start_years);
    CHECK_FALSE(dry_channel.gauge_active);
    CHECK_FALSE(dry_channel.gauge_high_water());
    CHECK(dry_channel.gauge_improved);
}

TEST_CASE("a world saves and reopens its earned river gauge") {
    Simulation sim;
    committed(sim, 3);  // (whose home river one rain can raise far enough)
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    run_years(sim, 0.3); // let the season in which the gauge appeared finish
    const int cell = sim.society().gauge_cell;
    REQUIRE(cell >= 0);
    const Vec3 at = sim.society_world_mut().grid().center(cell);
    sim.apply(Command::rain(at));
    run_years(sim, 1.0);
    REQUIRE(sim.society().gauge_improved);
    const auto bytes = sim.save();
    Simulation restored;
    std::string error;
    REQUIRE(restored.load(bytes.data(), bytes.size(), error));
    CHECK(restored.society().gauge_cell == cell);
    CHECK(restored.society().gauge_improved);
}

TEST_CASE("Part 2 begins at the homeland's spring, with the whole growing season ahead") {
    for (const uint64_t seed : {1ull, 2ull, 3ull}) {
        Simulation sim;
        committed(sim, seed);
        CHECK(sim.society().season == 0);
        // Sprint 12: the society's clock (the era's planet years) starts at zero there.
        CHECK(sim.era_years() == 0.0);
        CHECK(sim.society().season_start_years == sim.era_years());
        CHECK(sim.species().emerged_years == sim.time_years());
    }
}

TEST_CASE("muted attention and never overrides leave the clock alone") {
    Simulation sim;
    committed(sim);
    Society s = sim.society();
    Species species = sim.species();
    detail::Ctx ctx{s, sim.society_world_mut(), species, {}, 10.0};
    s.attention = Attention::Never;
    for (int event : {kInterruptWarning, kInterruptCrisis, kInterruptRaidWarning, kInterruptRaid}) {
        detail::notify(ctx, event, "Trouble", true, {}, -1);
        CHECK_FALSE(ctx.req.pause);
        CHECK_FALSE(ctx.req.slow);
        CHECK(s.interrupt.years < 0.0);
    }
    s.attention = Attention::Problems;
    for (int event : {kInterruptWarning, kInterruptCrisis, kInterruptRaidWarning, kInterruptRaid}) {
        s.news.set_override(event, news::Override::Never);
        detail::notify(ctx, event, "Trouble", true, {}, -1);
        CHECK_FALSE(ctx.req.pause);
        CHECK_FALSE(ctx.req.slow);
        CHECK(s.interrupt.years < 0.0);
    }
    s.run_until = RunUntil::Event;
    detail::notify(ctx, kInterruptWarning, "Trouble", true, {}, -1);
    CHECK_FALSE(ctx.req.pause);
    CHECK(s.run_until == RunUntil::Event);
    s.attention = Attention::Crises;
    s.news.set_override(kInterruptPeace, news::Override::Never);
    detail::notify(ctx, kInterruptPeace, "Peace", true, {}, -1);
    CHECK_FALSE(ctx.req.slow);
    CHECK(s.run_until == RunUntil::Event);
}

TEST_CASE("individual pause preferences distinguish events and keep the cause of the stop") {
    Simulation sim;
    committed(sim);
    Society s = sim.society();
    Species species = sim.species();
    s.attention = Attention::Problems;
    s.news.set_override(kInterruptRaidWarning, news::Override::Never);
    s.news.set_override(kInterruptRaid, news::Override::Always);
    s.news.set_override(kInterruptWar, news::Override::Always);
    detail::Ctx ctx{s, sim.society_world_mut(), species, {}, 10.0};
    detail::notify(ctx, kInterruptRaidWarning, "Warning", true, {}, -1);
    CHECK_FALSE(ctx.req.pause);
    CHECK_FALSE(ctx.req.slow);
    detail::notify(ctx, kInterruptRaid, "Raid", true, {}, -1);
    CHECK(ctx.req.pause);
    CHECK(s.interrupt.kind == kInterruptRaid);
    detail::notify(ctx, kInterruptWar, "War", true, {}, -1);
    CHECK(s.interrupt.kind == kInterruptRaid);
}

TEST_CASE("fast-forward skips muted events and stops for an enabled event") {
    Simulation sim;
    committed(sim);
    Society s = sim.society();
    Species species = sim.species();
    s.attention = Attention::Problems;
    for (int k = 0; k < news::kKinds; ++k) s.news.set_override(k, news::Override::Never);
    s.news.set_override(kInterruptRaid, news::Override::Always);
    s.run_until = RunUntil::Event;
    detail::Ctx ctx{s, sim.society_world_mut(), species, {}, 10.0};
    for (const int event : {kInterruptWarning, kInterruptCrisis, kInterruptMove, kInterruptRaidWarning, kInterruptPeace}) {
        detail::notify(ctx, event, "Unchecked", true, {}, -1);
        CHECK_FALSE(ctx.req.pause);
        CHECK_FALSE(ctx.req.slow);
        CHECK(s.interrupt.years < 0.0);
        CHECK(s.run_until == RunUntil::Event);
    }
    detail::notify(ctx, kInterruptRaid, "Raid", true, {}, -1);
    CHECK(ctx.req.pause);
    CHECK(s.run_until == RunUntil::None);
    CHECK(s.interrupt.kind == kInterruptRaid);
}

TEST_CASE("a well supplied market town has room to grow in place") {
    Simulation sim;
    committed(sim);
    SocietyWorld &world = sim.society_world_mut();
    Group town = sim.society().groups.front();
    town.way = Way::Farming;
    town.tamed = living::kAll;
    town.survival.home = Home::Village;
    town.population = std::max(10000.0, world.land(town.cell).farm());
    town.well_seasons = people::kSeasons;
    town.econ.last.write().in[economy::kGrain] = 2.0 * town.population;
    town.rank = static_cast<int32_t>(SettlementLevel::Town);  // a town is a rank now: its people and a market (sim/settlements.h)
    const double now = town.founded_years + 150.0;
    REQUIRE(settlement_level(town, world.land(town.cell), now) == SettlementLevel::Town);
    CHECK(detail::crowding(world, town) > people::kSplitCrowding);
    CHECK_FALSE(detail::stay_and_grow(world, town, now));
    town.econ.food_in = 1.5 * town.population;
    CHECK(detail::stay_and_grow(world, town, now));
    town.well_seasons = 0;
    CHECK_FALSE(detail::stay_and_grow(world, town, now));
}

TEST_CASE("fast-forward keeps going with no stops selected and ends on an eligible event or manual control") {
    // Never: nothing stops it.
    Simulation quiet;
    committed(quiet);
    quiet.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    quiet.apply(Command::of(CommandType::RunToEvent));
    const double end = quiet.time_years() + 300.0;
    while (quiet.time_years() < end) {
        quiet.step();
        REQUIRE_FALSE(quiet.paused());
    }
    CHECK(quiet.speed_index() == society::kLastSpeedIndex);
    CHECK(quiet.society().run_until == RunUntil::Event);
    CHECK(quiet.society().interrupt.years < 0.0);
    // Taking the clock back, by a pause or a speed, ends a fast forward.
    quiet.apply(Command::of(CommandType::RunToEvent));
    REQUIRE(quiet.society().run_until == RunUntil::Event);
    quiet.apply(Command::set_paused(true));
    CHECK(quiet.society().run_until == RunUntil::None);
    quiet.apply(Command::of(CommandType::RunToEvent));
    quiet.apply(Command::set_speed(society::kLastSpeedIndex));
    CHECK(quiet.society().run_until == RunUntil::None);
    // Select events and verify the actual clock stops for one of them.
    quiet.apply(Command::set_attention(static_cast<int32_t>(Attention::Problems)));
    const int eligible = (1 << kInterruptMana) | (1 << kInterruptSettled) | (1 << kInterruptHarvest) | (1 << kInterruptMove);
    for (int k = 0; k < news::kKinds; ++k) {
        const auto ov = (eligible & (1 << k)) ? news::Override::Always : news::Override::Never;
        quiet.apply(Command::news_override(k, static_cast<int32_t>(ov)));
    }
    quiet.apply(Command::set_speed(society::kDefaultSpeed));
    quiet.apply(Command::of(CommandType::RunToEvent));
    CHECK(quiet.speed_index() == society::kLastSpeedIndex);
    CHECK_FALSE(quiet.paused());
    int guard = 0;
    while (!quiet.paused() && guard++ < 60000) quiet.step();
    CHECK(quiet.paused());
    CHECK(quiet.society().run_until == RunUntil::None);
    CHECK((eligible & (1 << quiet.society().interrupt.kind)) != 0);
}

TEST_CASE("the preview tells what the weather will do before it is paid for") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    run_years(sim, 150.0);
    SocietyWorld &world = sim.society_world_mut();
    const int gi = driest_farming_group(sim.society(), world);
    if (gi < 0) {
        FAIL_CHECK("no farming group yet");
        return;
    }
    const Group g = sim.society().groups[gi];
    const Vec3 at = world.grid().center(g.cell);
    const ToolPreview pv = sim.preview_weather(WeatherTool::Rain, at);
    REQUIRE(pv.valid);
    // Powers That Grow: the price is the base price scaled by the people the rain touches.
    CHECK(pv.base_cost == tool_rules(WeatherTool::Rain).cost);
    CHECK(pv.people >= g.population);
    CHECK(pv.cost == doctest::Approx(scaled_cost(pv.base_cost, pv.people)));
    CHECK(pv.cost > pv.base_cost);
    CHECK(pv.radius_km == tool_rules(WeatherTool::Rain).radius_km);
    CHECK(pv.years == tool_rules(WeatherTool::Rain).years);
    CHECK_FALSE(pv.summary.empty());
    const auto it = std::find_if(pv.effects.begin(), pv.effects.end(), [&](const ToolPreview::Effect &e) { return e.group == g.id; });
    REQUIRE(it != pv.effects.end());
    // The preview changed nothing.
    CHECK(sim.society().events.empty());
    // Casting gives what the preview said.
    sim.apply(Command::rain(at));
    for (const Group &h : sim.society().groups)
        if (h.id == g.id) {
            CHECK(h.harvest_outlook == doctest::Approx(it->after).epsilon(1e-9));
            CHECK(h.food_year == doctest::Approx(it->food_after).epsilon(1e-9));
        }
    // Its echo is downwind of it, and the preview said where.
    REQUIRE(sim.society().events.size() == 2);
    CHECK(angle_between(sim.society().events[1].center, pv.downwind) < 1e-9);
}

TEST_CASE("a hungry village sends people to better land") {
    Simulation sim;
    committed(sim);
    SocietyWorld &world = sim.society_world_mut();
    Society s = sim.society();
    Species sp = sim.species();
    s.attention = Attention::Never;
    REQUIRE_FALSE(s.groups.empty());
    // Put a hungry village on poor land with better land within reach.
    int poor = -1;
    for (const int c : world.rings(s.groups[0].cell, 4)) {
        const LandYield &y = world.land(c);
        if (!y.land || !y.settle) continue;
        if (poor < 0 || y.forage < world.land(poor).forage) poor = c;
    }
    REQUIRE(poor >= 0);
    Group &g = s.groups[0];
    g.survival.home = Home::Village;
    g.cell = poor;
    g.population = 3.0 * world.land(poor).forage;  // far more than the land feeds, in any season
    g.stores = 0.0;
    g.hungry_seasons = people::kHungerSeasonsToMove;
    g.hunger = 0.6;
    const int32_t id = g.id;
    const size_t groups = s.groups.size();
    advance_society(s, world, sp, s.season_end_years());
    REQUIRE(s.groups.size() == groups + 1);
    const Group &moved = s.groups.back();
    CHECK(moved.parent == id);
    CHECK(world.land(moved.cell).forage > world.land(poor).forage);
    const Group *stayed = s.group(id);
    REQUIRE(stayed != nullptr);
    CHECK(moved.population ==
          doctest::Approx(stayed->population * people::kMoveShare / (1.0 - people::kMoveShare)).epsilon(1e-6));
    CHECK(std::any_of(s.record.begin(), s.record.end(), [](const RecordEntry &e) { return e.kind == RecordKind::Moved; }));
}

// Growth stops short of crowding (the preventive check), so no run of the
// default world reaches this kind; the path must still work when a land
// can no longer feed its people.
TEST_CASE("a people its land can't feed is warned of crowding, not of the weather") {
    Simulation sim;
    committed(sim);
    SocietyWorld &world = sim.society_world_mut();
    Society s = sim.society();
    Species sp = sim.species();
    s.attention = Attention::Never;
    REQUIRE_FALSE(s.groups.empty());
    s.groups[0].survival.home = Home::Village;
    const int32_t id = s.groups[0].id;
    const double forage = world.land(s.groups[0].cell).forage;
    // Hold them above what their land feeds for a few years: the weather
    // names the cause when it bites; in calm seasons it is the crowding,
    // a sign first, then a warning.
    const Problem *crowding = nullptr;
    for (int season = 0; season < 40 && !(crowding && crowding->stage >= ProblemStage::Warning); ++season) {
        Group *g = nullptr;
        for (Group &x : s.groups)
            if (x.id == id) g = &x;
        REQUIRE(g != nullptr);
        g->population = 1.3 * forage;
        g->stores = std::max(g->stores, 0.2 * g->population);
        advance_society(s, world, sp, s.season_end_years());
        crowding = nullptr;
        for (const Problem &p : s.problems)
            if (p.kind == ProblemKind::Crowding && std::find(p.groups.begin(), p.groups.end(), id) != p.groups.end())
                crowding = &p;
    }
    REQUIRE(crowding != nullptr);
    CHECK(crowding->stage >= ProblemStage::Warning);
    CHECK_FALSE(crowding->place.empty());
    CHECK(crowding->cause.find("more people than their land can feed") != std::string::npos);
}

TEST_CASE("a people can shrink but never dies out") {
    Simulation sim;
    committed(sim);
    SocietyWorld &world = sim.society_world_mut();
    Society s = sim.society();
    Species sp = sim.species();
    s.attention = Attention::Never;
    // Starve everyone: no stores, a land that gives nothing for years.
    for (Group &g : s.groups) {
        g.stores = 0.0;
        g.population = 60.0;
    }
    std::vector<WeatherEvent> drought;
    for (int k = 0; k < 40; ++k) {
        WeatherEvent e;
        e.id = 5000 + k;
        e.tool = WeatherTool::ClearSkies;
        e.center = sim.species().origin;
        e.radius_km = 2000.0;
        e.start_years = s.season_start_years;
        e.end_years = s.season_start_years + 30.0;
        e.hold_share = 0.95;
        e.parent = 4999;  // an echo: no record of its own
        drought.push_back(e);
    }
    s.events = drought;
    for (int i = 0; i < 80; ++i) advance_society(s, world, sp, s.season_end_years());
    CHECK(s.population() > 0.0);
    for (const Group &g : s.groups) CHECK(g.population >= people::kMinGroup - 1e-9);
}

TEST_CASE("the first harvest follows local sowing and earns mana once") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::rain(sim.species().plain));
    run_years(sim, 0.5);
    CHECK_FALSE(sim.society().cultivation);
    run_years(sim, 9.5);
    CHECK(sim.society().cultivation);
    CHECK(sim.society().first_harvest_years > 0.0);
    CHECK((sim.society().earned & kEarnedFirstHarvest) != 0u);
    const double mana = sim.society().mana;
    CHECK(mana >= society::kStartMana - tool_rules(WeatherTool::Rain).cost + society::kFirstHarvestMana);
    // The crop belongs to people with a durable site and local sowing.
    CHECK(std::any_of(sim.society().groups.begin(), sim.society().groups.end(),
                      [](const Group &g) { return g.survival.home == Home::Village && g.last_harvest > 0.0; }));
    // Each trigger explains itself once.
    int first_harvest_mana = 0;
    for (const RecordEntry &e : sim.society().record)
        if (e.kind == RecordKind::Mana && e.title.find("The first harvest") != std::string::npos) ++first_harvest_mana;
    CHECK(first_harvest_mana == 1);
}

// A diagnostic, not a check (run with --no-skip): 30 minutes of play at a
// year a second on the default world, the default attention, twice: once a
// scripted player answers each warning with the advised tool while mana
// lasts, once nobody acts. The people's own clock is seasons, not ticks, so
// running at the top speed gives the same history as a year a second.
namespace {
struct PlayStats {
    int pauses = 0, warnings = 0, crises = 0, averted = 0, answered = 0, casts = 0, unwarned = 0;
    double mana_spent = 0.0, mana_earned = 0.0, deaths = 0.0, left = 0.0;
    double first_warning_years = -1.0;
    int kinds[4] = {0, 0, 0, 0};
};

PlayStats play_half_hour(bool answer) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_speed(9));
    while (sim.time_years() < 3e6) sim.step();
    sim.apply(Command::of(CommandType::Commit));
    const double t0 = sim.time_years();
    PlayStats st;
    double last_mana = sim.society().mana;
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    std::set<int32_t> seen_warn, seen_crisis, counted;
    while (sim.time_years() - t0 < 1800.0) {
        sim.step();
        const Society &s = sim.society();
        if (s.mana > last_mana) st.mana_earned += s.mana - last_mana;
        last_mana = s.mana;
        for (const Problem &p : s.problems) {
            if (p.record < 0) continue;
            if (seen_warn.insert(p.id).second) {
                if (st.warnings < 6 && !answer) {
                    std::printf("  warning y%.1f %s, %zu groups, %.0f people, food_year %.2f, outlook %.2f\n",
                                sim.time_years() - t0, problem_kind_name(p.kind), p.groups.size(), p.people, p.food_year,
                                p.harvest_outlook);
                    for (const int32_t id : p.groups)
                        if (const Group *g = s.group(id)) {
                            const LandYield &y = sim.society_world_mut().land(g->cell);
                            std::printf("    group %d: %.0f people, stores %.2f yr, room %.2f, last harvest %.2f, food_year %.2f, hunger %.2f, T %.1f, warm %.1f, rain %.2f\n",
                                        g->id, g->population, g->stores / g->population, y.for_way(g->way) / g->population,
                                        g->last_harvest_ratio, g->food_year, g->hunger, y.temp_c, g->season_warm_c, g->season_rain);
                        }
                }
                ++st.warnings;
                if (p.warned_years < 0.0) {
                    ++st.unwarned;  // its first word was hunger
                    if (!answer) {
                        int farming = 0;
                        double fy = 0.0, lh = 0.0, out = 0.0, w = 0.0, stores = 0.0;
                        for (const int32_t gid : p.groups)
                            if (const Group *g = s.group(gid)) {
                                farming += g->way == Way::Farming;
                                fy += g->food_year * g->population;
                                lh += g->last_harvest_ratio * g->population;
                                out += g->harvest_outlook * g->population;
                                stores += g->stores;
                                w += g->population;
                            }
                        if (w > 0.0)
                            std::printf("  UNWARNED y%.2f season %lld %s: %zu groups (%d farming), %.0f people, stores %.2f yr, food_year %.2f, last harvest %.2f, outlook %.2f, returns %d\n",
                                        sim.time_years() - t0, static_cast<long long>(s.season % 4), problem_kind_name(p.kind),
                                        p.groups.size(), farming, w, stores / w, fy / w, lh / w, out / w, p.returns);
                    }
                }
                ++st.kinds[static_cast<int>(p.kind)];
                if (st.first_warning_years < 0.0) st.first_warning_years = sim.time_years() - t0;
            }
            if (p.crisis_years >= 0.0 && seen_crisis.insert(p.id).second) ++st.crises;
            if (p.stage == ProblemStage::Over && counted.insert(p.id).second) {
                st.averted += p.averted;
                st.deaths += p.deaths;
                st.left += p.left;
            }
        }
        if (!sim.paused()) continue;
        ++st.pauses;
        if (answer) {
            // Answer the newest warning or crisis with the advised tool.
            const Problem *pick = nullptr;
            for (const Problem &p : s.problems)
                if ((p.stage == ProblemStage::Warning || p.stage == ProblemStage::Crisis) && p.record >= 0) pick = &p;
            if (pick) {
                const WeatherTool tool = pick->kind == ProblemKind::Flood || pick->kind == ProblemKind::Cold
                                             ? WeatherTool::ClearSkies
                                             : WeatherTool::Rain;
                const double cost = tool_rules(tool).cost;
                if (s.mana >= cost) {
                    st.mana_spent += cost;
                    ++st.casts;
                    ++st.answered;
                    const Vec3 target = pick->target;
                    sim.apply(tool == WeatherTool::Rain ? Command::rain(target) : Command::clear_skies(target));
                    last_mana = sim.society().mana;
                }
            }
        }
        sim.apply(Command::set_speed(society::kLastSpeedIndex));
        sim.apply(Command::set_paused(false));
    }
    const ScoreSample sc = score_now(sim.society(), sim.time_years());
    std::printf("%s: %d pauses, %d warnings (drought %d, flood %d, cold %d, crowding %d), first at year %.1f; "
                "%d came as hunger, unwarned; %d reached hunger, %d averted; %d answered; mana earned %.0f, spent %.0f, left %.0f; "
                "%.0f died, %.0f left their land; end: %.0f people in %zu places, poorest %.0f%%, happiness %.0f%%\n",
                answer ? "answering" : "watching", st.pauses, st.warnings, st.kinds[0], st.kinds[1], st.kinds[2],
                st.kinds[3], st.first_warning_years, st.unwarned, st.crises, st.averted, st.answered, st.mana_earned,
                st.mana_spent, sim.society().mana, st.deaths, st.left, sc.population, sim.society().groups.size(),
                sc.poorest * 100.0, sc.happiness * 100.0);
    return st;
}
}  // namespace

TEST_CASE("half an hour of play, answering and watching (diagnostic)" * doctest::skip()) {
    const PlayStats a = play_half_hour(true);
    const PlayStats w = play_half_hour(false);
    CHECK(a.warnings >= 3);
    CHECK(w.warnings >= 3);
}

// A diagnostic (run with --no-skip): the screenshot run's first warning,
// answered with rain upstream, against the same moment left alone.
TEST_CASE("the first warning answered and ignored (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_speed(9));
    while (sim.time_years() < 3e6) sim.step();
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::rain(sim.species().plain));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const Problem *p = nullptr;
    for (int guard = 0; guard < 20000 && !p; ++guard) {
        sim.step();
        if (sim.paused()) {
            for (const Problem &q : sim.society().problems)
                if (q.stage == ProblemStage::Warning) p = &q;
            if (!p) sim.apply(Command::set_paused(false));
        }
    }
    if (!p) {
        FAIL_CHECK("no warning");
        return;
    }
    const Problem warned = *p;
    const std::vector<uint8_t> moment = sim.save();
    auto report = [&](Simulation &s, const char *tag) {
        for (const Group &g : s.society().groups)
            if (std::find(warned.groups.begin(), warned.groups.end(), g.id) != warned.groups.end())
                std::printf("%s: group %d river %.2f rain %.2f last harvest %.2f food_year %.2f hunger %.2f\n", tag, g.id,
                            g.season_river, g.season_rain, g.last_harvest_ratio, g.food_year, g.hunger);
    };
    for (int variant = 0; variant < 3; ++variant) {
        Simulation s;
        REQUIRE(s.load(moment.data(), moment.size(), error));
        s.apply(Command::set_attention(0));
        if (variant >= 1) {
            s.apply(Command::rain(warned.target));
            if (variant == 2) {
                // The same, without its echo downwind.
                Society copy = s.society();
                (void)copy;
            }
            const WeatherEvent &main_rain = s.society().events[s.society().events.size() - 2];
            const WeatherEvent &echo = s.society().events.back();
            const double home_km = angle_between(main_rain.center, s.grid().center(s.society().group(warned.groups[0])->cell)) * 6371.0;
            const double echo_km = angle_between(echo.center, s.grid().center(s.society().group(warned.groups[0])->cell)) * 6371.0;
            std::printf("rain %.0f km from the village, its echo %.0f km; flow at the village: rain %.3f km3, echo %.3f km3, normal %.3f\n",
                        home_km, echo_km, s.society_world_mut().event_flow(main_rain).at(s.society().group(warned.groups[0])->cell),
                        s.society_world_mut().event_flow(echo).at(s.society().group(warned.groups[0])->cell),
                        s.society_world().drainage().flow_km3[s.society().group(warned.groups[0])->cell]);
        }
        s.apply(Command::set_paused(false));
        const double end = s.time_years() + 0.3;
        while (s.time_years() < end) s.step();
        report(s, variant == 0 ? "ignored" : "answered");
    }
}

// Sprint 12 (decision 3): the weather reaches only the known land, so where
// the game says the weather could answer a trouble is always in reach, and the
// first rain on the homeland's plain can be cast.
TEST_CASE("every trouble's answer and the plain's first rain lie in the known land") {
    Simulation sim;
    committed(sim);
    const Society &s = sim.society();
    auto in_reach = [&](const Vec3 &at) { return knows_place(s, sim.society_world(), at); };
    CHECK(in_reach(sim.species().plain));
    CHECK(sim.preview_weather(WeatherTool::Rain, sim.species().plain).valid);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    int seen = 0;
    for (int i = 0; i < 6000 && sim.era_years() < 400.0; ++i) {
        sim.step();
        for (const Problem &p : s.problems) {
            ++seen;
            INFO("problem " << p.id);
            CHECK(in_reach(p.target));
        }
    }
    // Planetwide: no edge to the land they settle, but every place a group
    // lives is known land, and the tools reach it.
    for (const Group &g : s.groups) {
        INFO("group " << g.id);
        CHECK(knows_cell(s, sim.society_world(), g.cell));
        CHECK(out_of_reach(s, sim.society_world(), PlayerTool::Rain, sim.grid().center(g.cell)).empty());
    }
    MESSAGE(seen << " problem readings checked");
    CHECK(seen > 0);
}

// Owner decision, Dec 7, 2026: too many trouble targets distract from play.
