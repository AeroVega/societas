// Sprint 11 (playtest): Part 2's speeds reach down to real time, a second a
// second, with a few between it and a season a second; the old speeds keep
// their names and a year a second stays the default.
#include <cmath>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

TEST_CASE("Part 2's speeds run from a second a second to thirty years a second, slowest first") {
    CHECK(society::kSpeeds.front() == doctest::Approx(1.0 / (365.25 * 86400.0)));
    CHECK(std::string(society::kSpeedNames.front()) == "1 second/s");
    for (size_t i = 1; i < society::kSpeeds.size(); ++i) CHECK(society::kSpeeds[i] > society::kSpeeds[i - 1]);
    CHECK(society::kSpeeds[society::kSeasonSpeed] == 0.25);
    CHECK(std::string(society::kSpeedNames[society::kSeasonSpeed]) == "1 season/s");
    CHECK(society::kSpeeds[society::kDefaultSpeed] == 1.0);
    CHECK(society::kSpeeds[society::kLastSpeedIndex] == 30.0);
    // At least three speeds between a second a second and a season a second.
    CHECK(society::kSeasonSpeed >= 4);
}

// Four and a half billion years in, the clock's resolution is about 30 s:
// at a second a second time moves in such steps, carried so none is lost.
TEST_CASE("at a second a second, a minute and a half of play is a minute and a half of the people's time") {
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    CHECK(sim.speed_index() == society::kDefaultSpeed);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(0));
    sim.apply(Command::set_paused(false));
    CHECK(sim.speed_years_per_second() == doctest::Approx(society::kSpeeds[0]));
    const double t0 = sim.time_years();
    const int ticks = static_cast<int>(std::round(kTickHz)) * 90;  // 90 seconds of play
    for (int i = 0; i < ticks; ++i) sim.step();
    const double seconds = (sim.time_years() - t0) * 365.25 * 86400.0;
    MESSAGE("90 s of play at a second a second: " << seconds << " s of the people's time");
    CHECK(std::fabs(seconds - 90.0) < 31.0);  // within one step of the clock
    // Slower can't go below the first; faster runs through them all.
    sim.apply(Command::set_speed(-3));
    CHECK(sim.speed_index() == 0);
    sim.apply(Command::set_speed(society::kLastSpeedIndex + 5));
    CHECK(sim.speed_index() == society::kLastSpeedIndex);
}
