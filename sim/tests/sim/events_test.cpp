// Events you can see (sprint 4): where each volcanic age erupts, the ash and
// haze it puts in the air, comet strikes, steam over warm seas, the sky's
// optics, and the illustrative pace that keeps events readable at speed.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/sim_runner.h"
#include "societas/sim/simulation.h"
#include "societas/sim/sky.h"

using namespace societas;

namespace {

constexpr int kSpeed1My = 10;
constexpr int kSpeed100ky = 9;

WorldConfig small_world(uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.start_mode = StartMode::Seeded;
    cfg.grid_level = 5;
    cfg.climate_level = 4;
    cfg.use_presets = true;
    return cfg;
}

void run(Simulation &sim, int ticks) {
    for (int i = 0; i < ticks; ++i) sim.step();
}

double ash_near(const Simulation &sim, const Vec3 &where) {
    return sim.aerosols().ash()[sim.climate().coarse().cell_at(where)];
}

double co2(const Simulation &sim) { return sim.atmosphere().partial_bar[gas_index("carbon_dioxide")]; }

const Vec3 kProvince = normalize(Vec3{1.0, 0.0, 0.3});

}  // namespace

TEST_CASE("a volcanic age erupts where it was placed and fills the air") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(), error));
    sim.apply(Command::set_speed(kSpeed100ky));
    run(sim, 3);
    CHECK(sim.aerosols().clear_sky());
    sim.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), kProvince));
    run(sim, 20);
    REQUIRE(sim.fate().ages.size() == 1);
    const VolcanicAge &age = sim.fate().ages[0];
    CHECK(angle_between(age.center, kProvince) < 1e-9);
    CHECK(age.erupting());
    CHECK(sim.fate().erupting_count() == 1);
    CHECK(sim.age_shown(age) == 1.0);
    // Ash over the province, none on the far side of the planet; haze everywhere in its band.
    CHECK(ash_near(sim, kProvince) > 0.5);
    CHECK(ash_near(sim, -kProvince) == 0.0);
    CHECK(sim.aerosols().mean_haze() > 0.08);
    // The snapshot carries the age, the air and the sky.
    auto snap = build_snapshot(sim, 1, 2);
    REQUIRE(snap->ages.size() == 1);
    CHECK(snap->ages[0].erupting);
    CHECK(snap->sky.mean_haze > 0.08);
    double most_ash = 0.0;
    for (size_t i = 0; i < snap->texture_e.size(); i += 4)
        most_ash = std::max(most_ash, snap->texture_e[i] / 255.0 * Snapshot::kEAshMax);
    CHECK(most_ash > 0.5);
    CHECK(snap->texture_e_key == 0);  // the air changes: the view uploads it each snapshot
}

TEST_CASE("overlapping volcanic ages each outgas for their own span, and their haze adds up") {
    Simulation one, two;
    std::string error;
    REQUIRE(one.create(small_world(), error));
    REQUIRE(two.create(small_world(), error));
    for (Simulation *s : {&one, &two}) {
        s->apply(Command::set_speed(kSpeed1My));
        run(*s, 5);
        s->apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), kProvince));
    }
    two.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), normalize(Vec3{-0.5, 0.8, -0.2})));
    run(one, 30);
    run(two, 30);  // 1 million years
    CHECK(two.fate().erupting_count() == 2);
    CHECK(two.aerosols().mean_haze() > 1.6 * one.aerosols().mean_haze());
    CHECK(co2(two) > co2(one));
    // Both end together after their 3 million years: no stretched tail.
    run(two, 61);
    CHECK(two.fate().erupting_count() == 0);
    CHECK(two.fate().volcanic_years_left() == 0.0);
}

TEST_CASE("an ended age lingers at least a few seconds of real time at geological speed, then clears") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(), error));
    sim.apply(Command::set_speed(kSpeed1My));
    run(sim, 3);
    sim.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), kProvince));
    run(sim, 91);  // 3 million years and a tick: the age has ended
    REQUIRE(sim.fate().erupting_count() == 0);
    REQUIRE(sim.fate().ages.size() == 1);
    CHECK(sim.age_shown(sim.fate().ages[0]) > 0.9);
    CHECK(sim.events_slowed());
    CHECK(sim.aerosols().mean_haze() > 0.05);
    // At 30 ticks a second, kLingerSeconds is 240 ticks; then the age is gone.
    run(sim, static_cast<int>(sky::kLingerSeconds * kTickHz) + 2);
    CHECK(sim.fate().ages.empty());
    CHECK_FALSE(sim.events_slowed());
    run(sim, 10);
    CHECK(sim.aerosols().clear_sky());
}

TEST_CASE("the illustrative pace stretches events only when they would pass too fast to see") {
    // At 1 month per second the real fade (a year, 12 s) is already readable.
    CHECK_FALSE(event_slowed(1.0 / 12.0));
    CHECK(event_shown(0.5, 1.0 / 12.0) == doctest::Approx(0.5));
    // At 1 million years per second an event fades over 8 s, 8 million years.
    CHECK(event_slowed(1e6));
    CHECK(event_shown(4e6, 1e6) == doctest::Approx(0.5));
    CHECK(event_shown(9e6, 1e6) == 0.0);
    CHECK(event_shown(0.0, 1e6) == 1.0);
}

TEST_CASE("a comet strike is kept where it struck and throws dust into the air") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(), error));
    sim.apply(Command::set_speed(3));  // 1 month per second
    const Vec3 where = normalize(Vec3{0.2, -0.9, 0.3});
    sim.apply(Command::make_act(static_cast<int32_t>(ActKind::Comet), where));
    run(sim, 30);  // a month
    REQUIRE(sim.fate().strikes.size() == 1);
    CHECK(angle_between(sim.fate().strikes[0].center, where) < 1e-9);
    CHECK(sim.strike_shown(sim.fate().strikes[0]) > 0.8);
    CHECK(ash_near(sim, where) > 0.3);
    // The dust settles; within about two years of real fade the strike is forgotten.
    sim.apply(Command::set_speed(4));  // 1 year per second
    run(sim, 30 * 12);
    CHECK(sim.fate().strikes.empty());
}

TEST_CASE("ages and strikes survive a save and load") {
    Simulation a;
    std::string error;
    REQUIRE(a.create(small_world(), error));
    a.apply(Command::make_act(static_cast<int32_t>(ActKind::Comet), normalize(Vec3{0.0, 1.0, 0.0})));
    a.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), kProvince));
    a.apply(Command::set_speed(kSpeed100ky));
    run(a, 10);
    const auto bytes = a.save();
    Simulation b;
    REQUIRE_MESSAGE(b.load(bytes.data(), bytes.size(), error), error);
    CHECK(b.state_hash() == a.state_hash());
    REQUIRE(b.fate().ages.size() == 1);
    REQUIRE(b.fate().strikes.size() == 1);
    CHECK(b.fate().ages[0].years_left == a.fate().ages[0].years_left);
    CHECK(angle_between(b.fate().ages[0].center, kProvince) < 1e-12);
    // The air is not saved: a loaded planet regrows it from the fate.
    CHECK(b.aerosols().clear_sky());
    run(a, 10);
    run(b, 10);
    CHECK(b.state_hash() == a.state_hash());
    CHECK(b.aerosols().mean_haze() == doctest::Approx(a.aerosols().mean_haze()).epsilon(0.05));
}

TEST_CASE("steam rises with the sea's temperature and is absent on a temperate planet") {
    CHECK(steam_from_sea(15.0) == 0.0);
    CHECK(steam_from_sea(31.9) == 0.0);
    CHECK(steam_from_sea(36.0) > 0.05);
    CHECK(steam_from_sea(40.0) > steam_from_sea(35.0));
    CHECK(steam_from_sea(45.0) > steam_from_sea(40.0));
    CHECK(steam_from_sea(54.0) == 1.0);
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(), error));
    auto snap = build_snapshot(sim, 1, 2);
    const float most = *std::max_element(snap->climate.steam.begin(), snap->climate.steam.end());
    CHECK(most == 0.0f);
    // So texture E holds still: the view need not upload it each snapshot.
    CHECK(snap->texture_e_key != 0);
    auto again = build_snapshot(sim, 2, 2);
    CHECK(again->texture_e_key == snap->texture_e_key);
}

// Sprint 12 (review F6.1): textures A to D, the fine climate and the elevation
// are rebuilt and uploaded only when the climate shown or the terrain changed.
TEST_CASE("a snapshot of an unchanged world keeps its textures and matches a fresh one") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(), error));
    sim.apply(Command::set_paused(true));
    sim.step();
    auto first = build_snapshot(sim, 1, 2);
    REQUIRE(first->texture_ad_fresh);
    REQUIRE(first->texture_ad_key != 0);
    sim.step();  // paused: nothing moves
    auto lent = build_snapshot(sim, 2, 2);
    auto kept = build_snapshot(sim, 3, 2, std::move(lent));
    CHECK_FALSE(kept->texture_ad_fresh);
    CHECK(kept->texture_ad_key == first->texture_ad_key);
    CHECK(kept->texture_a == first->texture_a);
    CHECK(kept->texture_d == first->texture_d);
    CHECK(kept->climate.temperature_c == first->climate.temperature_c);
    // Time runs: the climate steps, so they are rebuilt.
    sim.apply(Command::set_paused(false));
    sim.step();
    auto moved = build_snapshot(sim, 4, 2, std::move(kept));
    CHECK(moved->texture_ad_fresh);
    CHECK(moved->texture_ad_key != first->texture_ad_key);
}

TEST_CASE("the sky reading dims and reddens with haze and thick air, darkens under ash") {
    const SkyReading earth = read_sky(1.01325, 9.80665, 15.0, 0.0, 0.0, 0.0);
    for (int k = 0; k < 3; ++k) CHECK(earth.light[k] == doctest::Approx(1.0));
    CHECK(earth.air_column == doctest::Approx(1.0));
    const SkyReading hazy = read_sky(1.01325, 9.80665, 15.0, 0.0, 0.4, 0.0);
    CHECK(hazy.light[1] < 0.75);
    CHECK(hazy.light[0] > hazy.light[2]);  // the light through haze is redder
    const SkyReading thick = read_sky(5.0, 9.80665, 15.0, 0.0, 0.0, 0.0);
    CHECK(thick.air_column > 4.0);
    CHECK(thick.light[0] / thick.light[2] > 1.5);
    const SkyReading ashen = read_sky(1.01325, 9.80665, 15.0, 0.5, 0.0, 0.0);
    CHECK(ashen.light[1] < 0.6);
    // A warmer planet holds more vapour, a frozen one less.
    CHECK(read_sky(1.01325, 9.80665, 30.0, 0.0, 0.0, 0.0).vapour_column > 2.0);
    CHECK(read_sky(1.01325, 9.80665, -20.0, 0.0, 0.0, 0.9).vapour_column < 0.2);
    // Half the gravity holds twice the column for the same pressure.
    CHECK(read_sky(1.01325, 4.9, 15.0, 0.0, 0.0, 0.0).air_column == doctest::Approx(2.0).epsilon(0.01));
}

TEST_CASE("a volcanic age shows in the sky reading while it erupts") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(), error));
    sim.apply(Command::set_speed(kSpeed100ky));
    run(sim, 3);
    const auto before = build_snapshot(sim, 1, 2);
    sim.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), kProvince));
    run(sim, 30);
    const auto during = build_snapshot(sim, 2, 2);
    CHECK(during->sky.light[1] < before->sky.light[1] - 0.05);
    CHECK(during->sky.mean_haze > before->sky.mean_haze + 0.05);
}

// Where the snapshot's and the air's time goes at the play grid (level 8).
//   build/sim_tests -tc="events timings" --no-skip
TEST_CASE("events timings" * doctest::skip(true)) {
    using Clock = std::chrono::steady_clock;
    auto ms = [](Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); };
    WorldConfig cfg;
    cfg.seed = 1;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_speed(kSpeed1My));
    run(sim, 3);
    auto t0 = Clock::now();
    for (int i = 0; i < 10; ++i) (void)sim.climate().cloud_cover();
    MESSAGE("cloud cover: " << ms(t0) / 10 << " ms");
    t0 = Clock::now();
    for (int i = 0; i < 5; ++i) (void)build_snapshot(sim, 1, 4);
    MESSAGE("snapshot, clear air: " << ms(t0) / 5 << " ms");
    sim.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), kProvince));
    run(sim, 10);
    t0 = Clock::now();
    for (int i = 0; i < 10; ++i) sim.step();
    MESSAGE("1 My/s tick with an eruption: " << ms(t0) / 10 << " ms");
    t0 = Clock::now();
    for (int i = 0; i < 5; ++i) (void)build_snapshot(sim, 1, 4);
    MESSAGE("snapshot, eruption: " << ms(t0) / 5 << " ms");
    Aerosols a;
    t0 = Clock::now();
    for (int i = 0; i < 10; ++i)
        a.step(sim.climate().coarse(), 6371.0, sim.climate().wind_east(), sim.climate().wind_north(),
               sim.aerosol_sources(), 33000.0);
    MESSAGE("aerosol step: " << ms(t0) / 10 << " ms");
}

TEST_CASE("a pinned rain shows both skies before any water has fallen") {
    WeatherEvent rain;
    rain.start_years = 10.0;
    rain.end_years = 10.5;
    rain.rain_mm = 240.0;
    WeatherEvent echo = rain;
    echo.parent = rain.id;
    echo.rain_mm = 0.0;
    echo.hold_share = 0.2;
    for (const auto &e : {rain, echo}) {
        const double speed = 7.0 / 365.25;
        CHECK(event_shown(e, 9.99, speed) == 0.0);
        CHECK(event_shown(e, 10.0, speed) > 0.0);
        CHECK(event_shown(e, 10.0, speed) < event_shown(e, 10.1, speed));
        CHECK(event_ground_shown(e, 10.0, speed) == 0.0);
        CHECK(event_share(e, 9.75, 10.0) == 0.0);
        CHECK(event_shown(e, 10.55, speed) == 0.0);
    }
}

// Owner decision, Dec 7, 2026: nothing the view animates may freeze at a slow
// speed. A weather event's clouds and ground tint fade in a few seconds of
// play at the slow speeds instead of over 0.04 and 0.12 planet years, and at
// a week a second and faster the fades are the planet years they were.
TEST_CASE("a weather event comes and goes on screen at the slow speeds") {
    WeatherEvent e;
    e.start_years = 10.0;
    e.end_years = 10.5;
    const double day_a_second = 1.0 / 365.25;
    const double week_a_second = 7.0 / 365.25;
    // Six seconds of play at a day a second: well shown now, barely so by the old fade.
    const double six_s = 10.0 + 6.0 * day_a_second;
    CHECK(event_shown(e, six_s, day_a_second) > 0.95);
    CHECK(event_ground_shown(e, six_s, day_a_second) > 0.5);
    CHECK(event_shown(e, six_s, 1.0) < 0.5);  // a year a second: the planet years' fade
    // At the slowest speed (a second a second) the clouds still arrive within seconds.
    const double second_a_second = 1.0 / (365.25 * 86400.0);
    CHECK(event_shown(e, 10.0 + 6.0 * second_a_second, second_a_second) > 0.95);
    // And they go: five seconds after its end the event has faded.
    CHECK(event_shown(e, 10.5 + 6.0 * day_a_second, day_a_second) < 0.05);
    // A week a second and up keeps the planet years' fades.
    CHECK(event_shown(e, 10.02, week_a_second) == doctest::Approx(event_shown(e, 10.02)));
    CHECK(event_ground_shown(e, 10.06, week_a_second) == doctest::Approx(event_ground_shown(e, 10.06)));
    // Never outside its span plus the fade.
    CHECK(event_shown(e, 9.99, day_a_second) == 0.0);
    CHECK(event_shown(e, 11.0, day_a_second) == 0.0);
}
