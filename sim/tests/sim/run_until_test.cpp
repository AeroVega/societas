// Let Time Run (December 24 playtest plan, Sprint 4): time let run to a result or a decision
// passes over milestones, stops for a crisis, and every stop says why.
#include <algorithm>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

void begin(Simulation &sim, PlayMode mode = PlayMode::Chronicles) {
    WorldConfig cfg;
    cfg.seed = 3;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::name_species("Tavi"));
    sim.apply(Command::choose_mode(static_cast<int32_t>(mode)));
}

// Seasons at once, as no player can: Chronicles refuses it under its speed cap.
void seasons(Simulation &sim, int n) {
    sim.apply(Command::playtest(PlaytestAid::Uncapped, true));
    for (int i = 0; i < n; ++i) sim.apply(Command::of(CommandType::NextSeason));
    sim.apply(Command::playtest(PlaytestAid::Uncapped, false));
}

Society &mut(Simulation &sim) { return const_cast<Society &>(sim.society()); }

// Plants a forest at the first community, paid for, so that its result is followed.
void act(Simulation &sim) {
    mut(sim).mana = 100.0;
    const size_t had = sim.society().play.watches.size();
    for (const ResourceKind kind : {ResourceKind::Forest, ResourceKind::Game, ResourceKind::Soil}) {
        sim.apply(Command::edit_resource(static_cast<int>(kind), -1, true, sim.grid().center(sim.society().groups.front().cell)));
        if (sim.society().play.watches.size() > had) return;
    }
    FAIL("no act could be made");
}

void run(Simulation &sim) {
    for (int i = 0; i < 200000 && !sim.paused(); ++i) sim.step();
    REQUIRE(sim.paused());
}

constexpr int32_t kResult = static_cast<int32_t>(RunUntil::Result), kDecision = static_cast<int32_t>(RunUntil::Decision);

}  // namespace

TEST_CASE("run until: a two-year watch ends with one stop, at its result, no faster than the cap") {
    Simulation sim;
    begin(sim);
    seasons(sim, 8);
    act(sim);
    // Every kind of milestone is one the ordinary clock would stop for.
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Everything)));
    sim.apply(Command::set_speed(1));
    const uint64_t stops = sim.last_stop().serial;
    const Watch before = sim.society().play.watches.back();
    sim.apply(Command::run_until(kResult));
    REQUIRE_FALSE(sim.paused());
    CHECK(sim.speed_index() == modes::kChroniclesTopSpeed);
    run(sim);
    int crises = 0;
    while (sim.last_stop().cause == StopCause::News) {
        const int kind = sim.society().interrupt.kind;
        CHECK((kind == kInterruptCrisis || kind == kInterruptWar || kind == kInterruptUpheaval || kind == kInterruptRaid));
        CHECK(sim.last_stop().why == sim.society().interrupt.text);
        ++crises;
        sim.apply(Command::set_paused(false));  // Continue: the run goes on
        CHECK(sim.society().run_until == RunUntil::Result);
        run(sim);
    }
    const Watch &w = sim.society().play.watches.back();
    CHECK(sim.last_stop().cause == StopCause::Result);
    CHECK(sim.last_stop().record == before.record);
    CHECK(sim.last_stop().why.find(before.what) != std::string::npos);
    CHECK(sim.last_stop().serial == stops + 1 + static_cast<uint64_t>(crises));
    CHECK(w.state != 0);
    CHECK(sim.society().season - before.season == modes::kHoldSeasons);  // stopped in the season it was judged
    CHECK(sim.society().run_until == RunUntil::None);
}

TEST_CASE("run until: it survives a pause, a speed and a save, and can be given up") {
    Simulation sim;
    begin(sim);
    const size_t logged = sim.command_log().size();
    sim.apply(Command::run_until(kResult));    // nothing is followed
    sim.apply(Command::run_until(kDecision));  // no flame is carried
    sim.apply(Command::run_until(0));
    sim.apply(Command::run_until(static_cast<int32_t>(RunUntil::Event)));  // RunToEvent's
    sim.apply(Command::run_until(9));
    CHECK(sim.command_log().size() == logged);
    act(sim);
    sim.apply(Command::run_until(kResult));
    sim.apply(Command::set_paused(true));
    CHECK(sim.last_stop().cause == StopCause::Asked);
    CHECK(sim.last_stop().why.empty());
    sim.apply(Command::set_speed(3));
    CHECK(sim.society().run_until == RunUntil::Result);
    const std::vector<uint8_t> bytes = sim.save();
    Simulation back;
    std::string error;
    REQUIRE(back.load(bytes.data(), bytes.size(), error));
    CHECK(back.society().run_until == RunUntil::Result);
    CHECK(back.state_hash() == sim.state_hash());
    back.apply(Command::set_paused(false));
    back.apply(Command::run_until(0));
    CHECK(back.society().run_until == RunUntil::None);
    CHECK_FALSE(back.paused());  // ordinary time runs on
}

TEST_CASE("run until: a season takes its time in Chronicles, and cannot be had at once") {
    Simulation sim;
    begin(sim);
    sim.apply(Command::set_paused(true));
    const auto hash = sim.state_hash();
    sim.apply(Command::of(CommandType::NextSeason));
    CHECK(sim.state_hash() == hash);
    const int64_t season = sim.society().season;
    const double from = sim.era_years();
    sim.apply(Command::run_until(static_cast<int32_t>(RunUntil::Season)));
    sim.apply(Command::run_until(static_cast<int32_t>(RunUntil::Season)));  // pressed twice, it is still one season
    int ticks = 0;
    while (!sim.paused() && ++ticks < 20000) sim.step();
    CHECK(sim.society().season == season + 1);
    CHECK(sim.last_stop().cause == StopCause::Step);
    CHECK(sim.society().run_until == RunUntil::None);
    // No faster than the clock at its cap (30 ticks a second).
    CHECK(ticks / 30.0 >= (sim.era_years() - from) / sim.speed_years_per_second() - 0.1);
}

TEST_CASE("run until: Sandbox keeps a faster speed the player chose") {
    Simulation sim;
    begin(sim, PlayMode::Sandbox);
    act(sim);
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::run_until(kResult));
    CHECK(sim.speed_index() == society::kLastSpeedIndex);
}

TEST_CASE("run until: only a crisis that matters stops a run; near an old act is not enough") {
    Simulation sim;
    begin(sim);
    act(sim);
    Society s = sim.society();
    Species species = sim.species();
    s.attention = Attention::Problems;
    s.run_until = RunUntil::Result;
    const Watch w = s.play.watches.back();
    const auto told = [&](int kind, int group, double people) {
        detail::Ctx ctx{s, sim.society_world_mut(), species, {}, 500.0};
        news::Event ev;
        ev.kind = kind;
        ev.text = "Something";
        ev.group_id = group;
        ev.people = people;
        ev.has_place = true;
        ev.place = sim.grid().center(w.cell);
        detail::notify_event(ctx, ev);
        CHECK_FALSE(ctx.req.slow);
        return ctx.req.pause;
    };
    REQUIRE(w.group >= 0);
    for (const int kind : {kInterruptSettled, kInterruptMana, kInterruptHarvest, kInterruptMove, kInterruptCulture, kInterruptWarning, kInterruptPeace})
        CHECK_FALSE(told(kind, w.group, 1e6));
    s.news.set_override(kInterruptCrisis, news::Override::Never);
    CHECK_FALSE(told(kInterruptCrisis, w.group, 10.0));  // "Don't stop for this again" holds in a run too
    s.news.set_override(kInterruptCrisis, news::Override::Auto);
    CHECK(told(kInterruptCrisis, w.group, 10.0));
    CHECK(s.run_until == RunUntil::Result);  // and Continue goes on with it
}

TEST_CASE("run until: the flame's watch goes from decision to decision, and past its goal to its end") {
    Simulation sim;
    begin(sim);
    seasons(sim, 30);
    auto light = Command::of(CommandType::LightFlame);
    light.act = sim.society().groups.front().id;
    sim.apply(light);
    const Flame &fire = sim.society().flame;
    REQUIRE(fire.active());
    int stops = 0;
    while (fire.active() && stops < 100) {
        const bool met = fire.fed >= Flame::goal;
        const int was = fire.elapsed;
        sim.apply(Command::run_until(kDecision));
        run(sim);
        ++stops;
        CHECK_FALSE(sim.last_stop().why.empty());
        CHECK(fire.elapsed > was);
        if (sim.last_stop().cause == StopCause::Decision && fire.active()) CHECK_FALSE(met);
    }
    MESSAGE("the flame's 100 seasons took " << stops << " runs; " << fire.fed << " fed");
    CHECK_FALSE(fire.active());
    CHECK(sim.last_stop().cause == StopCause::Decision);
    CHECK(sim.society().run_until == RunUntil::None);
    CHECK(stops < 25);  // it took 25 presses of "Up to a year"
}
