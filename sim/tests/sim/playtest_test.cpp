// Clear Instruments (December 24 playtest plan, 1.2 and 1.7): a playtester's hold on Part 2's
// clock. It lifts Chronicles' speed cap, keeps news from stopping time and runs to a chosen
// year; it is never saved; and the clock says what last stopped it.
#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

void begin_chronicles(Simulation &sim, uint64_t seed = 3) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::name_species("Tavi"));
    sim.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
    REQUIRE(sim.play_mode() == PlayMode::Chronicles);
}

// Runs until time stops, at most `ticks`.
void run(Simulation &sim, int ticks) {
    for (int i = 0; i < ticks && !sim.paused(); ++i) sim.step();
}

}  // namespace

TEST_CASE("playtest: the speed cap comes off Chronicles and goes back on") {
    Simulation sim;
    begin_chronicles(sim);
    CHECK(sim.max_speed_index() == modes::kChroniclesTopSpeed);
    sim.apply(Command::playtest(PlaytestAid::Uncapped, true));
    CHECK(sim.max_speed_index() == society::kLastSpeedIndex);
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    CHECK(sim.speed_index() == society::kLastSpeedIndex);
    sim.apply(Command::set_speed(0));
    sim.apply(Command::of(CommandType::RunToEvent));
    CHECK(sim.speed_index() == society::kLastSpeedIndex);
    // Asked for twice, it is logged once.
    const size_t logged = sim.command_log().size();
    sim.apply(Command::playtest(PlaytestAid::Uncapped, true));
    CHECK(sim.command_log().size() == logged);
    sim.apply(Command::playtest(PlaytestAid::Uncapped, false));
    CHECK(sim.max_speed_index() == modes::kChroniclesTopSpeed);
    CHECK(sim.speed_index() == modes::kChroniclesTopSpeed);
}

TEST_CASE("playtest: a run stops on its year exactly, whatever the speed, and says so") {
    Simulation sim;
    begin_chronicles(sim);
    sim.apply(Command::playtest(PlaytestAid::NoStops, true));
    for (const bool uncapped : {false, true}) {
        sim.apply(Command::playtest(PlaytestAid::Uncapped, uncapped));
        const double to = std::floor(sim.era_years()) + 7.3;
        sim.apply(Command::playtest(PlaytestAid::RunToYear, true, to));
        CHECK_FALSE(sim.paused());
        CHECK(sim.speed_index() == sim.max_speed_index());
        run(sim, 16000);
        CHECK(sim.paused());
        CHECK(sim.era_years() == to);
        CHECK(sim.playtest().run_to_years == -1.0);
        CHECK(sim.last_stop().cause == StopCause::YearReached);
        CHECK(sim.last_stop().years == to);
    }
}

TEST_CASE("playtest: a century passes with no news stopping or slowing it, and the news is still told") {
    Simulation sim;
    begin_chronicles(sim);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Everything)));
    sim.apply(Command::playtest(PlaytestAid::Uncapped, true));
    sim.apply(Command::playtest(PlaytestAid::NoStops, true));
    sim.apply(Command::playtest(PlaytestAid::RunToYear, true, 100.0));
    const uint64_t stops = sim.last_stop().serial;
    const size_t told = sim.society().news.feed.size();
    int ticks = 0;
    while (!sim.paused() && ticks++ < 200) {
        sim.step();
        if (!sim.paused()) REQUIRE(sim.speed_index() == society::kLastSpeedIndex);
    }
    CHECK(sim.era_years() == 100.0);
    CHECK(sim.last_stop().serial == stops + 1);
    CHECK(sim.society().news.feed.size() > told);
}

TEST_CASE("playtest: news that stops a run leaves its year standing, and it goes on when time does") {
    Simulation sim;
    begin_chronicles(sim);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Everything)));
    sim.apply(Command::playtest(PlaytestAid::Uncapped, true));
    sim.apply(Command::playtest(PlaytestAid::RunToYear, true, 100.0));
    int news = 0;
    for (int i = 0; i < 4000 && sim.playtest().run_to_years >= 0.0; ++i) {
        sim.step();
        if (!sim.paused() || sim.playtest().run_to_years < 0.0) continue;
        ++news;
        REQUIRE(sim.last_stop().cause == StopCause::News);
        REQUIRE(sim.last_stop().years == sim.era_years());
        sim.apply(Command::set_paused(false));
        CHECK(sim.speed_index() == society::kLastSpeedIndex);
    }
    CHECK(news > 0);
    CHECK(sim.era_years() == 100.0);
}

TEST_CASE("playtest: a year gone by, no year at all or an unknown aid is refused, and a run can be called off") {
    Simulation sim;
    begin_chronicles(sim);
    sim.apply(Command::playtest(PlaytestAid::NoStops, true));
    sim.apply(Command::playtest(PlaytestAid::RunToYear, true, 3.0));
    run(sim, 6000);
    REQUIRE(sim.era_years() == 3.0);
    for (const double year : {3.0, 1.0, -5.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
        sim.apply(Command::playtest(PlaytestAid::RunToYear, true, year));
        CHECK(sim.playtest().run_to_years == -1.0);
        CHECK(sim.paused());
    }
    sim.apply(Command::playtest(static_cast<PlaytestAid>(kLastPlaytestAid + 1), true));
    sim.apply(Command::playtest(PlaytestAid::RunToYear, true, 50.0));
    CHECK(sim.playtest().run_to_years == 50.0);
    sim.apply(Command::playtest(PlaytestAid::RunToYear, false));
    CHECK(sim.playtest().run_to_years == -1.0);
    CHECK_FALSE(sim.paused());
    sim.apply(Command::set_paused(true));
    CHECK(sim.last_stop().cause == StopCause::Asked);
    sim.apply(Command::playtest(PlaytestAid::Uncapped, true));  // (a season at once is past the cap)
    sim.apply(Command::of(CommandType::NextSeason));
    CHECK(sim.last_stop().cause == StopCause::Step);
}

TEST_CASE("playtest: the aids are not the world's: a save opens without them, at a speed its mode allows") {
    Simulation sim;
    begin_chronicles(sim);
    const uint64_t hash = sim.state_hash();
    sim.apply(Command::playtest(PlaytestAid::Uncapped, true));
    sim.apply(Command::playtest(PlaytestAid::NoStops, true));
    CHECK(sim.state_hash() == hash);
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::playtest(PlaytestAid::RunToYear, true, 40.0));
    for (int i = 0; i < 10; ++i) sim.step();
    const std::vector<uint8_t> bytes = sim.save();
    Simulation back;
    std::string error;
    REQUIRE(back.load(bytes.data(), bytes.size(), error));
    CHECK_FALSE(back.playtest().uncapped);
    CHECK_FALSE(back.society().news_never_stops);
    CHECK(back.playtest().run_to_years == -1.0);
    CHECK(back.speed_index() <= modes::kChroniclesTopSpeed);
    // Opened over a world that had them, too.
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    CHECK_FALSE(sim.playtest().uncapped);
    CHECK(sim.playtest().run_to_years == -1.0);
}

TEST_CASE("playtest: nothing to hold before the people have emerged") {
    WorldConfig cfg;
    cfg.seed = 3;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    const size_t logged = sim.command_log().size();
    sim.apply(Command::playtest(PlaytestAid::Uncapped, true));
    sim.apply(Command::playtest(PlaytestAid::RunToYear, true, 10.0));
    CHECK(sim.command_log().size() == logged);
    CHECK_FALSE(sim.playtest().uncapped);
}

// Simulation First: Chronicles is watched unless the game's retired management layer is on.
TEST_CASE("playtest: a world that is watched lets its years pass freely, and is the same world") {
    Simulation watched, managed;
    begin_chronicles(watched);
    begin_chronicles(managed);
    const uint64_t hash = watched.state_hash();
    watched.apply(Command::playtest(PlaytestAid::Observe, true));
    CHECK(watched.society().observing);
    CHECK(watched.state_hash() == hash);
    CHECK(watched.max_speed_index() == society::kLastSpeedIndex);
    CHECK(managed.max_speed_index() == modes::kChroniclesTopSpeed);
    CHECK(watched.society().rules().pays);  // what a power costs is not touched
    const size_t logged = watched.command_log().size();
    watched.apply(Command::playtest(PlaytestAid::Observe, true));  // already so
    CHECK(watched.command_log().size() == logged);

    // Thirty years at once, unearned: refused to the managed world, which lives them at its own pace.
    for (Simulation *s : {&watched, &managed}) s->apply(Command::playtest(PlaytestAid::NoStops, true));
    managed.apply(Command::generation_jump(true, 30.0));
    CHECK_FALSE(managed.society().play.jump.running());
    watched.apply(Command::generation_jump(true, 30.0));
    REQUIRE(watched.society().play.jump.running());
    run(watched, 60000);
    managed.apply(Command::playtest(PlaytestAid::RunToYear, true, watched.era_years()));
    run(managed, 60000);
    REQUIRE(watched.era_years() >= 29.9);
    REQUIRE(managed.era_years() == watched.era_years());
    REQUIRE(watched.society().groups.size() == managed.society().groups.size());
    for (size_t i = 0; i < watched.society().groups.size(); ++i) {
        CHECK(watched.society().groups[i].cell == managed.society().groups[i].cell);
        CHECK(watched.society().groups[i].population == managed.society().groups[i].population);
        CHECK(watched.society().groups[i].stores == managed.society().groups[i].stores);
    }

    // Managed again, it runs no faster than it did.
    watched.apply(Command::set_speed(modes::kSandboxTopSpeed));
    CHECK(watched.speed_index() == modes::kSandboxTopSpeed);
    watched.apply(Command::playtest(PlaytestAid::Observe, false));
    CHECK(watched.speed_index() == modes::kChroniclesTopSpeed);
}

TEST_CASE("playtest: a save does not say whether its world was watched") {
    Simulation sim;
    begin_chronicles(sim);
    sim.apply(Command::playtest(PlaytestAid::Observe, true));
    sim.apply(Command::set_speed(modes::kSandboxTopSpeed));
    for (int i = 0; i < 10; ++i) sim.step();
    const std::vector<uint8_t> bytes = sim.save();
    std::string error;
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    CHECK_FALSE(sim.society().observing);
    CHECK(sim.speed_index() <= modes::kChroniclesTopSpeed);
    const uint64_t hash = sim.state_hash();
    sim.apply(Command::playtest(PlaytestAid::Observe, true));
    CHECK(sim.state_hash() == hash);
}
