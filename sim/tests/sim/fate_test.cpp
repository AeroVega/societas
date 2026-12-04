// The planet's fate (sprint 3): runaways beyond the thermostat, their warning
// signs, the water inventory and the acts that change it.
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <cstdio>
#include <string>
#include <utility>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

constexpr int kSpeed1My = 10;

WorldConfig small_world(uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.start_mode = StartMode::Seeded;
    cfg.grid_level = 5;
    cfg.climate_level = 4;
    cfg.use_presets = true;
    return cfg;
}

double co2(const Simulation &sim) { return sim.atmosphere().partial_bar[gas_index("carbon_dioxide")]; }

void run(Simulation &sim, int ticks) {
    for (int i = 0; i < ticks; ++i) sim.step();
}

}  // namespace

TEST_CASE("the runaway rules are off on a mild planet and grow fast past their onset") {
    CHECK(fate::runaway_forcing_wm2(15.0) == 0.0);
    CHECK(fate::runaway_forcing_wm2(25.0) == 0.0);
    CHECK(fate::runaway_forcing_wm2(38.0) > 5.0);
    CHECK(fate::runaway_forcing_wm2(44.0) > 3.0 * fate::runaway_forcing_wm2(38.0));
    CHECK(fate::water_escape_m_per_myr(30.0) == 0.0);
    CHECK(fate::water_escape_m_per_myr(45.0) > 50.0);
    // Carbon dioxide's frost cap is far above any mild planet's and closes
    // in on a deep freeze.
    CHECK(fate::co2_frost_cap_bar(15.0) > 0.1);
    CHECK(fate::co2_frost_cap_bar(-30.0) < 2e-3);
    CHECK(fate::co2_frost_cap_bar(-10.0) > fate::co2_frost_cap_bar(-20.0));
}

TEST_CASE("the warning stages rise in order on each side") {
    CHECK(assess_fate(15.0, 0.9, 3e-4, 0.0).stage == FateStage::Calm);
    FateStage last = FateStage::Calm;
    for (double t = 20.0; t <= 60.0; t += 1.0) {
        const FateReading f = assess_fate(t, 1.0, 3e-4, 0.0);
        CHECK(f.stage >= last);
        last = f.stage;
        if (f.stage != FateStage::Calm) CHECK(f.side == Runaway::Hot);
    }
    CHECK(last == FateStage::Lost);
    last = FateStage::Calm;
    double dial = 0.0;
    for (double t = 12.0; t >= -40.0; t -= 1.0) {
        const FateReading f = assess_fate(t, std::clamp((t + 10.0) / 20.0, 0.0, 1.0), 3e-4, 0.0);
        CHECK(f.stage >= last);
        CHECK(f.cold >= dial - 1e-9);
        last = f.stage;
        dial = f.cold;
        if (f.stage != FateStage::Calm) CHECK(f.side == Runaway::Cold);
    }
    CHECK(last == FateStage::Lost);
    CHECK(assess_fate(-2.0, 0.3, 3e-4, 0.0).sign != "");
}

TEST_CASE("a comet raises the sea and leaves a crater; the sea level is no longer a setting in play") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(), error));
    const double level0 = sim.params().ocean_level_m;
    const double share = sim.climate().ocean_area_share();
    const Vec3 where = normalize(Vec3{0.3, 0.4, 0.5});
    const int cell = sim.grid().cell_at(where);
    const double ground0 = sim.elevation()[cell];
    sim.apply(Command::make_act(static_cast<int32_t>(ActKind::Comet), where));
    sim.step();
    CHECK(sim.fate().comets == 1);
    CHECK(sim.elevation()[cell] < ground0 - 500.0);
    const double rise = sim.params().ocean_level_m - level0;
    CHECK(rise == doctest::Approx(acts::kCometWaterM / share).epsilon(0.15));
    // A setting changed afterwards, and its undo, leave the sea where the comet put it.
    PlanetParams p = sim.params();
    p.axial_tilt_deg += 1.0;
    sim.apply(Command::set_params(p, kParamTilt));
    sim.step();
    CHECK(std::fabs(sim.params().ocean_level_m - (level0 + rise)) < 2.0);
    sim.apply(Command::of(CommandType::Undo));
    sim.step();
    CHECK(std::fabs(sim.params().ocean_level_m - (level0 + rise)) < 2.0);
}

TEST_CASE("a volcanic age raises carbon dioxide, warms the planet and adds water, then ends") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(), error));
    sim.apply(Command::set_speed(kSpeed1My));
    run(sim, 15);
    const double c0 = co2(sim), t0 = sim.mean_temperature_c();
    sim.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), normalize(Vec3{1.0, 0.0, 0.2})));
    run(sim, 60);  // 2 million years
    CHECK(co2(sim) > 3.0 * c0);
    CHECK(sim.mean_temperature_c() > t0 + 2.0);
    CHECK(sim.fate().water_added_m > 8.0);
    run(sim, 120);
    CHECK(sim.fate().volcanic_years_left == 0.0);
}

TEST_CASE("the fate survives a save and load") {
    Simulation a;
    std::string error;
    REQUIRE(a.create(small_world(), error));
    a.apply(Command::make_act(static_cast<int32_t>(ActKind::Comet), normalize(Vec3{0.0, 1.0, 0.0})));
    a.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), normalize(Vec3{1.0, 0.0, 0.0})));
    a.apply(Command::set_speed(kSpeed1My));
    run(a, 10);
    const auto bytes = a.save();
    Simulation b;
    REQUIRE(b.load(bytes.data(), bytes.size(), error));
    CHECK(b.state_hash() == a.state_hash());
    CHECK(b.fate().comets == 1);
    CHECK(b.fate().volcanic_ages == 1);
    run(a, 5);
    run(b, 5);
    CHECK(b.state_hash() == a.state_hash());
}

namespace {
// Runs `ages` volcanic ages at once on the default planet; returns the most
// advanced stage seen and the stage after `myr` million years.
std::pair<FateStage, FateStage> volcanic_run(int ages, double myr) {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(), error));
    sim.apply(Command::set_speed(kSpeed1My));
    run(sim, 15);
    for (int i = 0; i < ages; ++i)
        sim.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), normalize(Vec3{1.0, 0.0, 0.2})));
    FateStage worst = FateStage::Calm;
    for (int k = 0; k < static_cast<int>(myr * 30.0); ++k) {
        sim.step();
        worst = std::max(worst, sim.fate_reading().stage);
    }
    return {worst, sim.fate_reading().stage};
}

std::pair<FateStage, FateStage> orbit_run(double ratio, double myr) {
    WorldConfig cfg = small_world();
    cfg.developer_mode = true;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_speed(kSpeed1My));
    run(sim, 15);
    PlanetParams p = sim.params();
    p.orbit_ratio = ratio;
    sim.apply(Command::set_params(p, kParamOrbitRatio));
    FateStage worst = FateStage::Calm;
    for (int k = 0; k < static_cast<int>(myr * 30.0); ++k) {
        sim.step();
        worst = std::max(worst, sim.fate_reading().stage);
    }
    return {worst, sim.fate_reading().stage};
}
}  // namespace

TEST_CASE("piling up volcanic ages boils the oceans away; fewer warn and recover") {
    const auto [worst2, end2] = volcanic_run(2, 14.0);
    CHECK(worst2 >= FateStage::FirstSign);  // the signs show
    CHECK(worst2 < FateStage::Alarm);
    CHECK(end2 == FateStage::Calm);         // and the thermostat brings it back
    const auto [worst4, end4] = volcanic_run(4, 6.0);
    CHECK(worst4 == FateStage::Lost);
    CHECK(end4 == FateStage::Lost);         // there is no way back
}

TEST_CASE("a planet pushed far out freezes past the point of no return; a smaller push holds") {
    const auto [worst_small, end_small] = orbit_run(1.06, 15.0);
    CHECK(worst_small >= FateStage::FirstSign);
    CHECK(end_small < FateStage::Alarm);
    const auto [worst_big, end_big] = orbit_run(1.12, 8.0);
    CHECK(worst_big == FateStage::Lost);
    CHECK(end_big == FateStage::Lost);
}

// How the runaways play out (prints trajectories; used to place the stages).
//   build/sim_tests -tc="fate calibration*" --no-skip
TEST_CASE("fate calibration report" * doctest::skip()) {
    for (int ages : {2, 3, 4}) {
        Simulation sim;
        std::string error;
        REQUIRE(sim.create(small_world(), error));
        sim.apply(Command::set_speed(kSpeed1My));
        run(sim, 15);
        for (int i = 0; i < ages; ++i)
            sim.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), normalize(Vec3{1.0, 0.0, 0.2})));
        std::printf("\n%d volcanic ages at once:\n", ages);
        for (int k = 0; k < 24; ++k) {
            run(sim, 15);  // half a million years
            const FateReading &f = sim.fate_reading();
            std::printf("  %5.1f My  T %6.1f C  CO2 %.4f bar  vapour %6.1f W/m2  sea %+7.1f m  stage %d %s\n",
                        sim.time_years() * 1e-6, f.mean_c, co2(sim), f.vapour_forcing_wm2,
                        sim.fate().sea_shift_m, static_cast<int>(f.stage), f.sign.c_str());
        }
    }
    for (double ratio : {1.03, 1.06, 1.09, 1.12}) {
        WorldConfig cfg = small_world();
        cfg.developer_mode = true;
        Simulation sim;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::set_speed(kSpeed1My));
        run(sim, 15);
        PlanetParams p = sim.params();
        p.orbit_ratio = ratio;
        sim.apply(Command::set_params(p, kParamOrbitRatio));
        std::printf("\norbit ratio %.2f:\n", ratio);
        for (int k = 0; k < 20; ++k) {
            run(sim, 30);
            const FateReading &f = sim.fate_reading();
            std::printf("  %5.1f My  T %6.1f C  liquid %.2f  CO2 %.5f bar (cap %.5f)  sea %+7.1f m  stage %d %s\n",
                        sim.time_years() * 1e-6, f.mean_c, f.liquid_share, co2(sim), f.co2_cap_bar,
                        sim.fate().sea_shift_m, static_cast<int>(f.stage), f.sign.c_str());
        }
    }
}

TEST_CASE("an Earth-like moon needs an Earth-like impact and leaves an Earth-like spin and tilt") {
    const MoonImpact m = design_moon(moon::kEarthMoonMass, moon::kEarthMoonDistance, 11.2);
    CHECK(m.impactor_mass == doctest::Approx(0.1).epsilon(0.02));
    CHECK(m.speed_kms == doctest::Approx(11.2).epsilon(0.02));
    CHECK(m.angle_deg == doctest::Approx(45.0));
    CHECK(m.day_hours == doctest::Approx(24.0));
    CHECK(m.tilt_deg == doctest::Approx(23.4));
    CHECK(m.tide == doctest::Approx(1.0));
    // A bigger, closer moon: a bigger impactor and stronger tides.
    const MoonImpact big = design_moon(0.025, 40.0, 11.2);
    CHECK(big.impactor_mass > m.impactor_mass);
    CHECK(big.tide > 5.0);
    CHECK(moon_steadiness(0.0) == 0.0);
    CHECK(moon_steadiness(moon::kEarthMoonMass) == 1.0);
}

TEST_CASE("the moon-forming impact makes a moon once, sets the spin and tilt, and its tides help first life") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small_world(), error));
    sim.apply(Command::set_speed(kSpeed1My));
    run(sim, 5);
    const double shores_before = sim.life_odds().factor[kLifeShores];
    sim.apply(Command::moon_impact(normalize(Vec3{0.2, -0.5, 0.6}), 0.02, 45.0));
    run(sim, 2);
    REQUIRE(sim.fate().has_moon());
    const MoonImpact m = design_moon(0.02, 45.0, sim.physics().escape_velocity_kms);
    CHECK(sim.params().axial_tilt_deg == doctest::Approx(m.tilt_deg));
    CHECK(sim.params().day_length_hours == doctest::Approx(m.day_hours));
    CHECK(sim.band_center().axial_tilt_deg == doctest::Approx(m.tilt_deg));
    CHECK(sim.life_odds().tide > 2.0);
    CHECK(sim.life_odds().factor[kLifeShores] > shores_before);
    // There is only one moon-forming impact.
    sim.apply(Command::moon_impact(normalize(Vec3{1.0, 0.0, 0.0}), 0.005, 80.0));
    run(sim, 1);
    CHECK(sim.fate().moon_mass == doctest::Approx(0.02));
    // It survives a save.
    const auto bytes = sim.save();
    Simulation b;
    REQUIRE(b.load(bytes.data(), bytes.size(), error));
    CHECK(b.fate().moon_distance == doctest::Approx(45.0));
    CHECK(b.state_hash() == sim.state_hash());
}

TEST_CASE("without a moon the tilt wanders over millions of years; a moon holds it steady") {
    double lo = 1e9, hi = -1e9, lo_m = 1e9, hi_m = -1e9;
    for (bool with_moon : {false, true}) {
        WorldConfig cfg = small_world();
        cfg.start_moon = with_moon;
        Simulation sim;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        CHECK(sim.tilt_wander_deg() == 0.0);  // a new planet starts at its chosen tilt
        sim.apply(Command::set_speed(kSpeed1My));
        for (int k = 0; k < 30 * 12; ++k) {
            sim.step();
            const double t = sim.orbit().tilt_rad() * kRadToDeg;
            (with_moon ? lo_m : lo) = std::min(with_moon ? lo_m : lo, t);
            (with_moon ? hi_m : hi) = std::max(with_moon ? hi_m : hi, t);
        }
    }
    CHECK(hi - lo > 6.0);
    CHECK(hi_m - lo_m == doctest::Approx(0.0));
}

TEST_CASE("the sea the planet's water moved stays put when developer mode closes") {
    WorldConfig cfg = small_world();
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    for (int i = 0; i < 8; ++i)
        sim.apply(Command::make_act(static_cast<int32_t>(ActKind::Comet), normalize(Vec3{0.1 * i, 1.0, 0.2})));
    sim.step();
    const double level = sim.params().ocean_level_m;
    REQUIRE(level - sim.band_center().ocean_level_m > 200.0);  // well past the old ±150 m band
    sim.apply(Command::set_developer_mode(true));
    sim.apply(Command::set_developer_mode(false));
    sim.step();
    CHECK(sim.params().ocean_level_m == doctest::Approx(level).epsilon(1e-6));
}

TEST_CASE("an older save's tilt starts its wander where it loaded, not with a jump") {
    std::ifstream f("sim/tests/data/near_life_level4.societas", std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    REQUIRE(!bytes.empty());
    Simulation sim;
    std::string error;
    REQUIRE_MESSAGE(sim.load(bytes.data(), bytes.size(), error), error);
    REQUIRE(sim.time_years() > 1e6);  // far enough in that a wander from time zero would show
    CHECK(sim.tilt_wander_deg() == 0.0);
    CHECK(sim.orbit().tilt_rad() * kRadToDeg == doctest::Approx(sim.params().axial_tilt_deg));
}
