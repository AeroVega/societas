// The loop's promises (sprint 6): early answers are cheap and late ones save
// less; clear skies bring a flood down; time stops for what matters; the
// preview tells the truth; the hungry move to better land; a people never
// dies out; the first harvest can still be called with rain.
#include <algorithm>
#include <cmath>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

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

// The driest farming group off the rivers: its crop follows its own rain.
int driest_farming_group(const Society &s, SocietyWorld &world) {
    int best = -1;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const Group &g = s.groups[i];
        if (g.way != Way::Farming || g.first_crop || world.land(g.cell).river) continue;
        if (best < 0 || world.land(g.cell).rain_mm < world.land(s.groups[best].cell).rain_mm) best = static_cast<int>(i);
    }
    return best;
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
    REQUIRE(gi >= 0);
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
    // Both cost the same: late is dearer for what it saves.
    CHECK(early.mana == doctest::Approx(late.mana));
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

TEST_CASE("time stops for what matters: warnings by default, crises always, nothing when asked not to") {
    Simulation sim;
    committed(sim);
    // Run until the first warning; by default, it pauses there and slows to a year a second.
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    int guard = 0;
    while (!sim.paused() && guard++ < 30000) sim.step();
    REQUIRE(sim.paused());
    const Interrupt &i = sim.society().interrupt;
    CHECK(i.paused);
    CHECK(i.years > 0.0);
    CHECK_FALSE(i.text.empty());
    CHECK(sim.speed_index() == society::kDefaultSpeed);
    // Never: nothing stops it.
    Simulation quiet;
    committed(quiet);
    quiet.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    quiet.apply(Command::set_speed(society::kLastSpeedIndex));
    quiet.apply(Command::set_paused(false));
    const double end = quiet.time_years() + 300.0;
    while (quiet.time_years() < end) {
        quiet.step();
        REQUIRE_FALSE(quiet.paused());
    }
    CHECK(quiet.speed_index() == society::kLastSpeedIndex);
    // The next event: top speed, then a pause on the first thing that happens.
    quiet.apply(Command::set_speed(society::kDefaultSpeed));
    quiet.apply(Command::of(CommandType::RunToEvent));
    CHECK(quiet.speed_index() == society::kLastSpeedIndex);
    CHECK_FALSE(quiet.paused());
    guard = 0;
    while (!quiet.paused() && guard++ < 60000) quiet.step();
    CHECK(quiet.paused());
    CHECK_FALSE(quiet.society().run_to_event);
}

TEST_CASE("the preview tells what the weather will do before it is paid for") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    run_years(sim, 150.0);
    SocietyWorld &world = sim.society_world_mut();
    const int gi = driest_farming_group(sim.society(), world);
    REQUIRE(gi >= 0);
    const Group g = sim.society().groups[gi];
    const Vec3 at = world.grid().center(g.cell);
    const ToolPreview pv = sim.preview_weather(WeatherTool::Rain, at);
    REQUIRE(pv.valid);
    CHECK(pv.cost == tool_rules(WeatherTool::Rain).cost);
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

TEST_CASE("a hungry group leaves for better land, and the known land grows") {
    Simulation sim;
    committed(sim);
    SocietyWorld &world = sim.society_world_mut();
    Society s = sim.society();
    Species sp = sim.species();
    s.attention = Attention::Never;
    REQUIRE_FALSE(s.groups.empty());
    // Put a hungry group on poor land with better land within reach.
    int poor = -1;
    for (const int c : world.rings(s.groups[0].cell, 4)) {
        const LandYield &y = world.land(c);
        if (!y.land || !y.settle) continue;
        if (poor < 0 || y.forage < world.land(poor).forage) poor = c;
    }
    REQUIRE(poor >= 0);
    Group &g = s.groups[0];
    g.cell = poor;
    g.population = 400.0;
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
    CHECK(moved.population == doctest::Approx(400.0 * people::kMoveShare).epsilon(0.05));
    CHECK(std::any_of(s.record.begin(), s.record.end(), [](const RecordEntry &e) { return e.kind == RecordKind::Moved; }));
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

TEST_CASE("rain over the dry plain still brings the first harvest, which earns mana once") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::rain(sim.species().plain));
    run_years(sim, 2.0);
    CHECK(sim.society().cultivation);
    CHECK(sim.society().first_harvest_years > 0.0);
    CHECK((sim.society().earned & kEarnedFirstHarvest) != 0u);
    const double mana = sim.society().mana;
    CHECK(mana == doctest::Approx(society::kStartMana - tool_rules(WeatherTool::Rain).cost + society::kFirstHarvestMana)
                      .epsilon(0.5));
    // A village settles the plain.
    CHECK(std::any_of(sim.society().groups.begin(), sim.society().groups.end(),
                      [&](const Group &g) { return g.cell == sim.species().plain_cell && g.way == Way::Farming; }));
    // Each trigger explains itself once.
    int first_harvest_mana = 0;
    for (const RecordEntry &e : sim.society().record)
        if (e.kind == RecordKind::Mana && e.title.find("The first harvest") != std::string::npos) ++first_harvest_mana;
    CHECK(first_harvest_mana == 1);
}
