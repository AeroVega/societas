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
    // Part 2's speeds are the planet's years a second (sprint 12); below a
    // season they count the planet's own seconds (Dec 7, 2026), real ones with
    // the Earth-units setting, which this test uses: the default planet's
    // solar day is not exactly 24 hours.
    sim.apply(Command::set_earth_units(true));
    CHECK(sim.speed_years_per_second() * sim.year_earth_years() == doctest::Approx(society::kSpeeds[0]));
    const double e0 = sim.era_years();
    const int ticks = static_cast<int>(std::round(kTickHz)) * 90;  // 90 seconds of play
    for (int i = 0; i < ticks; ++i) sim.step();
    const double seconds = (sim.era_years() - e0) * sim.year_earth_years() * 365.25 * 86400.0;
    MESSAGE("90 s of play at a second a second: " << seconds << " s of the people's time");
    // Sprint 12 (review F1): the era clock counts from the emergence, so it is
    // exact (Sprint 11 moved in steps of about 30 s, the planet's age's resolution).
    CHECK(std::fabs(seconds - 90.0) < 1e-3);
    // Slower can't go below the first; faster runs through them all.
    sim.apply(Command::set_speed(-3));
    CHECK(sim.speed_index() == 0);
    sim.apply(Command::set_speed(society::kLastSpeedIndex + 5));
    CHECK(sim.speed_index() == society::kLastSpeedIndex);
}

// Sprint 12 (owner's decision 4): Part 2 counts the planet's years. On a
// short-year and a long-year planet a year a second is one of the planet's
// years a second, and it has four seasons, whatever its length in Earth years.
TEST_CASE("Part 2 counts the planet's years on a short-year and a long-year planet") {
    for (const double zone_au : {0.386, 2.0}) {
        WorldConfig cfg;
        cfg.seed = 1;
        cfg.grid_level = 5;
        cfg.climate_level = 3;
        cfg.developer_mode = true;
        cfg.params.zone_distance_au = zone_au;
        Simulation sim;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        const double year = sim.year_earth_years();
        MESSAGE("zone at " << zone_au << " AU: a year of " << year << " Earth years");
        CHECK(year == doctest::Approx(zone_au < 1.0 ? 0.24 : 2.8).epsilon(0.03));
        sim.apply(Command::of(CommandType::Commit));
        REQUIRE(sim.locked());
        sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        sim.apply(Command::set_speed(society::kSeasonSpeed));
        sim.apply(Command::set_paused(false));
        // A season a second: thirty ticks a season, four seasons a planet year.
        const int64_t s0 = sim.society().season;
        for (int i = 0; i < 4 * 30 + 1; ++i) sim.step();  // one tick past the year's end
        CHECK(sim.society().season - s0 == 4);
        CHECK(sim.era_years() == doctest::Approx(121.0 / 120.0));
        CHECK(sim.time_years() - sim.species().emerged_years == doctest::Approx(year * 121.0 / 120.0).epsilon(1e-6));
        // A year a second: one planet year a second.
        sim.apply(Command::set_speed(society::kDefaultSpeed));
        CHECK(sim.speed_years_per_second() == 1.0);
        const double e0 = sim.era_years();
        for (int i = 0; i < 30; ++i) sim.step();
        CHECK(sim.era_years() - e0 == doctest::Approx(1.0));
        // Below a season, the planet's own day (Dec 7, 2026): a day a second is
        // one of its days, which the planet's spin and year set (an Earth day
        // is 1.0 only on a planet that turns once a day against the stars).
        sim.apply(Command::set_speed(3));
        CHECK(sim.speed_years_per_second() * year * 365.25 == doctest::Approx(sim.slow_day_earth_days()));
        // The Options row switches them, and nothing else, to Earth's units.
        sim.apply(Command::set_earth_units(true));
        CHECK(sim.earth_units());
        CHECK(sim.speed_years_per_second() * year * 365.25 == doctest::Approx(1.0));
        sim.apply(Command::set_speed(society::kSeasonSpeed));
        CHECK(sim.speed_years_per_second() == 0.25);
        sim.apply(Command::set_earth_units(false));
    }
}

// Owner decision, Dec 7, 2026: the slow speeds count the planet's own day.
// On a planet with a 30-hour day, an hour a second is a thirtieth of its day,
// which is 30/24 of Earth's hour; "Count Earth years" switches it back.
TEST_CASE("the slow speeds count the planet's own day, and the Options row switches them to Earth's") {
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.grid_level = 5;
    cfg.climate_level = 3;
    cfg.developer_mode = true;
    cfg.params.day_length_hours = 30.0;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    const double year = sim.year_earth_years();
    const double day = sim.slow_day_earth_days();
    MESSAGE("a planet day of " << day << " Earth days on a year of " << year * 365.25 << " Earth days");
    CHECK(day > 1.2);  // a 30-hour spin: a day of about 1.25 Earth days
    const double kUnits[] = {1.0 / 86400.0, 60.0 / 86400.0, 3600.0 / 86400.0, 1.0, 7.0};  // Earth days of the speeds' names
    for (int i = 0; i < society::kSeasonSpeed; ++i) {
        sim.apply(Command::set_speed(i));
        // The planet's own units: the planet's day times the unit, a day a second being one of its days.
        CHECK(sim.speed_years_per_second() * year * 365.25 == doctest::Approx(day * kUnits[i]));
    }
    // A planet's hour a second is a thirtieth of its day a second.
    sim.apply(Command::set_speed(2));
    const double planet_hour = sim.speed_years_per_second();
    sim.apply(Command::set_earth_units(true));
    CHECK(sim.speed_years_per_second() * year * 365.25 == doctest::Approx(1.0 / 24.0));
    CHECK(planet_hour / sim.speed_years_per_second() == doctest::Approx(day));
    // The setting is not saved and the speeds from a season up don't change.
    sim.apply(Command::set_speed(society::kDefaultSpeed));
    CHECK(sim.speed_years_per_second() == 1.0);
    sim.apply(Command::set_earth_units(false));
    CHECK_FALSE(sim.earth_units());
    // Time runs: a tick at a day a second advances the era by that many planet years.
    sim.apply(Command::set_speed(3));
    sim.apply(Command::set_paused(false));
    const double e0 = sim.era_years();
    for (int i = 0; i < static_cast<int>(std::round(kTickHz)) * 10; ++i) sim.step();
    CHECK((sim.era_years() - e0) * year * 365.25 == doctest::Approx(10.0 * day).epsilon(1e-6));
}
