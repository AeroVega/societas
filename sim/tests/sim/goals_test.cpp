// What an act is judged by (sim/play.h, goals.cpp): the preview states the goal the act is then followed by,
// and no result contradicts its own numbers. And the ground a pass cuts (passes.cpp), in a running world.
#include <algorithm>
#include <string>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/fine_relief.h"
#include "societas/sim/simulation.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

void committed(Simulation &sim) {
    WorldConfig cfg;
    cfg.seed = 3;
    cfg.use_presets = true;
    cfg.grid_level = 7;
    cfg.climate_level = 5;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    const double end = sim.era_years() + 4.0;
    while (sim.era_years() < end) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
    }
    const_cast<Society &>(sim.society()).mana = 5000.0;
    const_cast<Society &>(sim.society()).acumen = 200;
}

bool has(const std::string &text, const char *part) { return text.find(part) != std::string::npos; }

}  // namespace

TEST_CASE("an act is followed by the very goal its preview showed") {
    Simulation sim;
    committed(sim);
    const auto &groups = sim.society().groups;
    REQUIRE(!groups.empty());
    const Group &g = *std::max_element(groups.begin(), groups.end(), [](const Group &a, const Group &b) { return a.population < b.population; });
    const int32_t id = g.id;
    const HexGrid &grid = sim.grid();
    const Vec3 home = grid.center(g.cell);
    std::vector<std::pair<const char *, Command>> acts;
    acts.push_back({"rain", Command::rain(home)});
    acts.push_back({"a forest", Command::edit_resource(static_cast<int32_t>(ResourceKind::Forest), -1, false, home)});
    acts.push_back({"land", Command::shape_land(home, true, 4.0)});
    acts.push_back({"a Great Person", Command::inspire(id, 0)});
    for (const Group &o : groups)
        if (o.id != id) {  // (one teacher at a time in a community)
            acts.push_back({"a bridgewright", Command::inspire(o.id, Society::bridgewright)});
            break;
        }
    acts.push_back({"a blight", Command::power(powers::kBlightTool, home)});
    for (int c = 0; c < grid.cell_count(); ++c)
        if (sim.plan_power(powers::kPassTool, grid.center(c), true).valid) {
            acts.push_back({"a pass", Command::power(powers::kPassTool, grid.center(c), true)});
            break;
        }
    int followed = 0;
    for (const auto &[what, act] : acts) {
        CAPTURE(what);
        const Watch goal = sim.act_goal(act);
        const uint64_t before = sim.state_hash();
        CHECK(sim.act_goal(act).goal == goal.goal);  // asking changes nothing
        CHECK(sim.state_hash() == before);
        const size_t count = sim.society().play.watches.size();
        sim.apply(act);
        const auto &watches = sim.society().play.watches;
        if (goal.goal.empty()) {  // refused, or nothing to judge: then it isn't followed either
            CHECK(watches.size() == count);
            continue;
        }
        INFO(goal.goal);
        CHECK(watches.size() == count + 1);
        if (watches.size() != count + 1) continue;
        CHECK(watches.back().goal == goal.goal);
        CHECK(watches.back().state == kFollowed);
        CHECK(std::any_of(goal.goal.begin(), goal.goal.end(), [](char ch) { return ch >= '0' && ch <= '9'; }));  // it has a number
        ++followed;
    }
    CHECK(followed >= 4);
}

TEST_CASE("Weather verdict waits for settlement and counts the entire footprint") {
    Land l;
    SocietyWorld world;
    l.world(world);
    Species sp = species_at(l);
    Society s = farming_society(world, sp);
    Watch w;
    w.aim = Aim::Weather;
    w.group = add_group(s, world, 0, 100, 1).id;
    w.people = 100;
    w.credit = 24;  // exactly two percent of a year's food
    w.record = 12;
    s.events.resize(2);
    auto &local = s.events[0];
    auto &echo = s.events[1];
    local.record = echo.record = w.record;
    local.helped = 2.0;  // event totals are person-years
    s.season = w.span + 1;
    CHECK(detail::judge(s, world, w) == kFollowed);
    local.settled = echo.settled = true;
    s.season = 2;
    echo.harmed = 3.0;
    CHECK(detail::judge(s, world, w) == kMissed);
    CHECK(has(w.outcome, "downwind"));
    echo.harmed = 2.0;
    CHECK(detail::judge(s, world, w) == kMissed);
    echo.harmed = 1.0;
    CHECK(detail::judge(s, world, w) == kMet);
    w.credit = 23.0;
    CHECK(detail::judge(s, world, w) == kFellShort);
}

TEST_CASE("Weather voices give the two places with the largest opposite changes the floor") {
    Land l;
    SocietyWorld world;
    l.world(world);
    Species sp = species_at(l);
    Society s = farming_society(world, sp);
    for (int i = 0; i < 4; ++i) add_group(s, world, i, 100, 1);
    auto &trace = s.weather_traces.emplace_back();
    trace.record = 41;
    trace.credit(s.groups[0], false, 10);
    trace.credit(s.groups[0], true, -9);
    trace.credit(s.groups[1], false, 6);
    trace.credit(s.groups[2], true, -4);
    trace.credit(s.groups[3], true, -1);
    detail::Ctx ctx{s, world, sp, {}, s.season_end_years()};
    detail::seasonal_voices(ctx, {trace.record});
    REQUIRE(s.voices.size() == 2);
    CHECK(s.voices[0].group == s.groups[1].id);
    CHECK(has(s.voices[0].truth, "increased"));
    CHECK(s.voices[1].group == s.groups[2].id);
    CHECK(has(s.voices[1].truth, "downwind"));
    CHECK(has(s.voices[1].truth, "reduced"));
}

TEST_CASE("a result's words agree with its numbers: met, short of the goal, no change, or missed") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    int cell = -1;
    for (int c = 0; c < l.grid->cell_count() && cell < 0; ++c)
        if (l.on_land(c) && w.land(c).settle && !w.land(c).coast) cell = c;
    REQUIRE(cell >= 0);
    const int32_t id = add_group(s, w, cell, 1880.0, 1.0).id;
    Group &g = *std::find_if(s.groups.begin(), s.groups.end(), [&](const Group &o) { return o.id == id; });
    g.name = "Paika";
    g.ate_recent = 1.0f;
    const auto judged = [&](Aim aim, double people, double harvest) {
        Watch at;
        at.aim = aim;
        at.group = id;
        at.cell = cell;
        at.place = "Paika";
        at.people = 1880.0;
        at.harvest = 1000.0;
        at.base = detail::culture_land(w, g);  // the river's water as it was
        at.season = s.season - at.span;
        g.population = people;
        g.last_harvest = harvest;
        at.state = static_cast<uint8_t>(detail::judge(s, w, at));
        return at;
    };
    // The playtest's river: 1,880 people grew to 1,970, and the game said that nothing changed.
    Watch river = judged(Aim::River, 1970.0, 1000.0);
    CHECK(river.state == kFellShort);
    CHECK(has(river.outcome, "1,970, from 1,880 (up 4.8%, goal 6%)"));
    CHECK_FALSE(has(river.outcome, "nothing"));
    CHECK(judged(Aim::River, 2010.0, 1000.0).state == kMet);
    CHECK(judged(Aim::River, 1880.0, 1200.0).state == kMet);
    CHECK(judged(Aim::River, 1880.0, 1000.0).state == kNoChange);
    CHECK(judged(Aim::River, 1700.0, 1000.0).state != kMet);
    CHECK(judged(Aim::Relief, 1970.0, 1000.0).state == kFellShort);
    CHECK(judged(Aim::Relief, 1800.0, 900.0).state == kMissed);
    // Each verdict has its own words.
    CHECK(std::string(verdict_words(river)) != verdict_words(judged(Aim::River, 2010.0, 1000.0)));
    CHECK(std::string(verdict_words(river)) != verdict_words(judged(Aim::River, 1880.0, 1000.0)));
}

TEST_CASE("a pass cuts the ground that is drawn, and leaves the districts' heights alone") {
    Simulation sim;
    committed(sim);
    const HexGrid &grid = sim.grid();
    int cell = -1;
    double highest = 0.0;
    for (int c = 0; c < grid.cell_count(); ++c)
        if (sim.elevation()[static_cast<size_t>(c)] > highest && sim.plan_power(powers::kPassTool, grid.center(c), true).valid) {
            cell = c;
            highest = sim.elevation()[static_cast<size_t>(c)];
        }
    REQUIRE(cell >= 0);
    const Vec3 at = grid.center(cell);
    const std::vector<float> heights = sim.elevation();
    const auto ground = [&] { return sim.craft().fine->height_m(at); };
    const double before = ground();
    sim.apply(Command::power(powers::kPassTool, at, true));
    REQUIRE(sim.society().passes.size() == 1);
    CHECK(sim.elevation() == heights);
    CHECK(ground() < before - 200.0);  // cut through
    CHECK_FALSE(sim.society().passes.back().crossed);
    // It lasts through a save.
    const std::vector<uint8_t> bytes = sim.save();
    Simulation again;
    std::string error;
    REQUIRE(again.load(bytes.data(), bytes.size(), error));
    CHECK(again.craft().fine->serial() == sim.craft().fine->serial());
    CHECK(again.state_hash() == sim.state_hash());
    // Closed, rock stands where the way was.
    const double open = ground();
    sim.apply(Command::power(powers::kPassTool, at, false));
    REQUIRE_FALSE(sim.society().passes.back().open);
    CHECK(sim.elevation() == heights);
    CHECK(ground() > open + 200.0);
}

TEST_CASE("the places a pass would link are shown with what its preview says of them") {
    Land l;
    l.band(0.0, 300.0, [&](int c) { l.elev[c] = 2400.0f; });
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.known_km = 4000.0;
    s.mana = 1000.0;
    int west = -1, east = -1;
    double near_west = 1e18, near_east = 1e18;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (!l.on_land(c) || !w.land(c).settle) continue;
        const double a = std::hypot(l.x(c) + 260.0, l.y(c)), b = std::hypot(l.x(c) - 260.0, l.y(c));
        if (a < near_west) near_west = a, west = c;
        if (b < near_east) near_east = b, east = c;
    }
    add_group(s, w, west, 3000.0, 1.0);
    add_group(s, w, east, 3000.0, 1.0);
    const std::vector<PassSite> sites = pass_sites(s, w, l.grid->center(l.at(0.0, 0.0)), 8);
    REQUIRE(!sites.empty());
    CHECK(w.passes().empty());  // looking leaves the world as it was
    for (const PassSite &site : sites) {
        const PowerPlan plan = plan_power(s, w, powers::kPassTool, l.grid->center(site.cell), true, s.season_start_years);
        REQUIRE_MESSAGE(plan.valid, plan.reason);
        REQUIRE(!plan.effects.empty());
        CHECK(plan.effects.front().group == site.a);
        CHECK(plan.effects.front().before == site.before);
        CHECK(plan.effects.front().after == site.after);
        CHECK(site.after <= site.before - 1.0);
    }
}
