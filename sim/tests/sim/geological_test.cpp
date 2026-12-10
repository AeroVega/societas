// Geological time (sprint 2, phase 1): speeds up to 1 million years per
// second, the climate's annual mode, and the carbonate-silicate thermostat.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

constexpr int kSpeed1ky = 7;
constexpr int kSpeed1My = 10;

WorldConfig world(int level, int climate_level, uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.start_moon = true;  // a steady tilt: these tests watch the thermostat, not the tilt's wander
    cfg.start_mode = StartMode::Seeded;
    cfg.grid_level = level;
    cfg.climate_level = climate_level;
    return cfg;
}

double co2(const Simulation &sim) { return sim.atmosphere().partial_bar[gas_index("carbon_dioxide")]; }

void run(Simulation &sim, int ticks) {
    for (int i = 0; i < ticks; ++i) sim.step();
}

bool all_finite(const Simulation &sim) {
    for (double p : sim.atmosphere().partial_bar)
        if (!std::isfinite(p) || p < 0.0) return false;
    if (!std::isfinite(sim.climate().global_mean_temperature())) return false;
    for (float t : sim.climate().ocean_temperature())
        if (!std::isfinite(t)) return false;
    for (float t : sim.climate().land_temperature())
        if (!std::isfinite(t)) return false;
    for (float p : sim.climate().precipitation())
        if (!std::isfinite(p) || p < 0.0f) return false;
    return true;
}

// Nudges the orbit ratio at geological speed after a settling million years
// and records the response: the coldest (or warmest) point and the end.
struct Response {
    double t_start, t_extreme, t_end;
    double co2_start, co2_end;
    int extreme_tick;
};
Response nudge_orbit(double ratio, int ticks_after) {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(5, 4), error));
    sim.apply(Command::set_speed(kSpeed1My));
    run(sim, 30);
    Response r{};
    r.t_start = sim.mean_temperature_c();
    r.co2_start = co2(sim);
    PlanetParams p;
    p.orbit_ratio = ratio;
    sim.apply(Command::set_params(p, kParamOrbitRatio));
    const bool cooling = ratio > 1.0;
    r.t_extreme = r.t_start;
    for (int i = 0; i < ticks_after; ++i) {
        sim.step();
        const double t = sim.mean_temperature_c();
        if (cooling ? t < r.t_extreme : t > r.t_extreme) {
            r.t_extreme = t;
            r.extreme_tick = i;
        }
    }
    r.t_end = sim.mean_temperature_c();
    r.co2_end = co2(sim);
    MESSAGE("orbit " << ratio << ": " << r.t_start << " C -> extreme " << r.t_extreme << " C at tick "
                     << r.extreme_tick << " -> " << r.t_end << " C; CO2 " << r.co2_start * 1e6 << " -> "
                     << r.co2_end * 1e6 << " ubar");
    return r;
}

}  // namespace

TEST_CASE("geological speeds run the climate in its annual mode") {
    CHECK(kSpeedCount == 11);
    CHECK(kSpeeds[kSpeed1My] == 1e6);
    CHECK(std::string(kSpeedNames[kSpeed1My]) == "1 million years/s");
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(4, 3), error));
    for (int s = 0; s < kSpeedCount; ++s) {
        sim.apply(Command::set_speed(s));
        CHECK(sim.annual_climate() == (s >= kFirstGeologicalSpeed));
    }
    // A tick at 1 million years per second is about 33,000 years.
    CHECK(sim.tick_dt_years() == doctest::Approx(33333.3).epsilon(1e-4));
}

TEST_CASE("seasonal_mean_ramp averages a clamped ramp over a sinusoidal year") {
    // No swing: the plain clamp.
    CHECK(seasonal_mean_ramp(-1.0, 8.0, 3.0, 0.0) == 0.0);
    CHECK(seasonal_mean_ramp(-1.0, 8.0, -5.0, 0.0) == doctest::Approx(0.5));
    CHECK(seasonal_mean_ramp(-1.0, 8.0, -20.0, 0.0) == 1.0);
    // Against a brute-force average.
    for (double mean : {-25.0, -9.0, -3.0, 0.0, 4.0, 12.0}) {
        for (double amp : {0.5, 3.0, 10.0, 30.0}) {
            double sum = 0.0;
            const int n = 100000;
            for (int i = 0; i < n; ++i) {
                const double t = mean + amp * std::cos(2.0 * 3.14159265358979 * (i + 0.5) / n);
                sum += std::clamp((-1.0 - t) / 8.0, 0.0, 1.0);
            }
            CHECK(seasonal_mean_ramp(-1.0, 8.0, mean, amp) == doctest::Approx(sum / n).epsilon(1e-4));
        }
    }
    // A cell whose annual mean is above freezing still has winter ice.
    CHECK(seasonal_mean_ramp(-1.0, 8.0, 2.0, 8.0) > 0.05);
}

TEST_CASE("the orbit phase stays precise billions of years in") {
    PlanetParams p;
    p.eccentricity = 0.1;
    const Orbit o(p);
    REQUIRE(o.year_years() == 1.0);
    for (double f : {0.1, 0.3, 0.77}) {
        const SunState now = o.at(f), later = o.at(4e9 + f);
        CHECK(later.declination == doctest::Approx(now.declination).epsilon(1e-5));
        CHECK(later.distance_au == doctest::Approx(now.distance_au).epsilon(1e-7));
    }
}

TEST_CASE("the Earth-like start is in carbonate-silicate balance") {
    const GasSpec &g = gas_table()[gas_index("carbon_dioxide")];
    const AtmosphereState start = starting_atmosphere(constants::kEarthRadiusKm);
    const double p0 = start.partial_bar[gas_index("carbon_dioxide")];
    // Facts first: the source is Earth's volcanic outgassing, and at the
    // default start the sink equals it.
    CHECK(g.outgassing_bar_per_myr == doctest::Approx(0.04));
    CHECK(weathering_rate(g, p0, g.weathering_ref_c) == doctest::Approx(g.outgassing_bar_per_myr).epsilon(1e-12));
    // A fixed point: no change at the reference temperature, even on huge steps.
    AtmosphereState s = start;
    AtmosphereInputs in;
    in.mean_temperature_c = g.weathering_ref_c;
    for (double dt : {1.0, 1e3, 33333.3, 1e6}) {
        step_atmosphere(s, in, dt);
        CHECK(s.partial_bar[gas_index("carbon_dioxide")] == doctest::Approx(p0).epsilon(1e-6));
    }
}

TEST_CASE("the atmosphere step stays stable, positive and monotone on huge steps") {
    const int c = gas_index("carbon_dioxide");
    for (double temp : {-80.0, -20.0, 5.0, 13.7, 30.0, 80.0, 200.0}) {
        AtmosphereState s = starting_atmosphere(constants::kEarthRadiusKm);
        AtmosphereInputs in;
        in.mean_temperature_c = temp;
        double prev = s.partial_bar[c];
        int direction = 0;
        for (int i = 0; i < 300; ++i) {
            step_atmosphere(s, in, 33333.3);
            const double p = s.partial_bar[c];
            REQUIRE(std::isfinite(p));
            REQUIRE(p >= 0.0);
            const int d = p > prev ? 1 : (p < prev ? -1 : 0);
            // With the temperature held, CO2 approaches its balance without overshooting.
            if (direction != 0 && d != 0) CHECK(d == direction);
            if (d != 0) direction = d;
            prev = p;
        }
        // Warmer than the reference: CO2 drawn down; colder: CO2 builds up.
        const double p0 = starting_atmosphere(constants::kEarthRadiusKm).partial_bar[c];
        if (temp > 14.0) CHECK(s.partial_bar[c] < p0);
        if (temp < 13.0) CHECK(s.partial_bar[c] > p0);
    }
    // Not a number in, never a number out.
    AtmosphereState s = starting_atmosphere(constants::kEarthRadiusKm);
    AtmosphereInputs in;
    in.mean_temperature_c = std::nan("");
    step_atmosphere(s, in, 33333.3);
    for (double p : s.partial_bar) CHECK(std::isfinite(p));
}

TEST_CASE("the default planet holds steady over 10 million years") {
    WorldConfig cfg;  // the default planet: Earth-like, seed 1, level 8 with climate level 6
    cfg.seed = 1;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    const double t0 = sim.mean_temperature_c();
    const double c0 = co2(sim);
    sim.apply(Command::set_speed(kSpeed1My));
    double lo = t0, hi = t0;
    for (int i = 0; i < 300; ++i) {  // 10 million years
        sim.step();
        lo = std::min(lo, sim.mean_temperature_c());
        hi = std::max(hi, sim.mean_temperature_c());
    }
    MESSAGE("start " << t0 << " C, range " << lo << " to " << hi << " C over 10 Myr; CO2 " << c0 * 1e6 << " -> "
                     << co2(sim) * 1e6 << " ubar; liquid ocean " << sim.climate().liquid_ocean_share());
    CHECK(sim.time_years() == doctest::Approx(1e7).epsilon(1e-6));
    CHECK(lo > t0 - 1.0);
    CHECK(hi < t0 + 1.0);
    CHECK(co2(sim) == doctest::Approx(c0).epsilon(0.25));
    CHECK(sim.climate().liquid_ocean_share() > 0.8);
}

TEST_CASE("moving the orbit outward cools the planet, then CO2 builds up and warms it back") {
    const Response r = nudge_orbit(1.02, 60);  // 2 million years
    CHECK(r.t_extreme < r.t_start - 2.0);      // first it cools
    CHECK(r.extreme_tick < 10);                // within a few hundred thousand years
    CHECK(r.co2_end > r.co2_start * 1.3);      // then CO2 builds up
    CHECK(r.t_end > r.t_extreme + 1.0);        // and warms it back
    CHECK(r.t_end < r.t_start);                // part of the way
}

TEST_CASE("moving the orbit inward warms the planet, then CO2 falls and cools it back") {
    const Response r = nudge_orbit(0.98, 60);
    CHECK(r.t_extreme > r.t_start + 2.0);
    CHECK(r.extreme_tick < 10);
    CHECK(r.co2_end < r.co2_start / 1.3);
    // About 1 C back (0.96 since the plates rework the land as time runs, 1.02 before).
    CHECK(r.t_end < r.t_extreme - 0.8);
    CHECK(r.t_end > r.t_start);
}

TEST_CASE("the thermostat relaxes over a few hundred thousand years") {
    // After an orbit nudge the climate settles within a few ticks, and CO2
    // then climbs toward its new balance. Time the e-folding of that climb.
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(5, 4), error));
    sim.apply(Command::set_speed(kSpeed1My - 1));  // 100,000 years per second: about 3,300 years a tick
    run(sim, 300);                                 // a million years to balance
    PlanetParams p;
    p.orbit_ratio = 1.02;
    sim.apply(Command::set_params(p, kParamOrbitRatio));
    run(sim, 3);  // the climate settles; CO2 has barely moved
    const double start = sim.time_years();
    std::vector<std::pair<double, double>> series;
    for (int i = 0; i < 1200; ++i) {  // four million years
        sim.step();
        series.push_back({sim.time_years() - start, std::log(co2(sim))});
    }
    const double end = series.back().second;
    const double gap0 = end - series.front().second;
    double t_efold = -1.0;
    for (const auto &[t, v] : series)
        if (t_efold < 0.0 && end - v < gap0 / std::exp(1.0)) t_efold = t;
    // By the end it has stopped moving: the new balance.
    const double late = series[series.size() - 30].second;
    MESSAGE("CO2 climbs by a factor " << std::exp(gap0) << "; e-folding " << t_efold << " years");
    CHECK(gap0 > std::log(1.3));
    CHECK(std::fabs(end - late) < 0.01);
    CHECK(t_efold > 1.5e5);
    CHECK(t_efold < 4e5);
}

TEST_CASE("no speed produces NaN or negative pressures") {
    std::string error;
    for (int speed = 0; speed < kSpeedCount; ++speed) {
        Simulation sim;
        REQUIRE(sim.create(world(4, 3), error));
        sim.apply(Command::set_speed(speed));
        run(sim, 60);
        CHECK_MESSAGE(all_finite(sim), "speed " << speed);
    }
    // And on the hardest orbits the engine allows, at full speed.
    struct Case { double ratio, ecc, tilt; bool locked; };
    for (Case k : {Case{min_orbit_ratio(), 0.0, 23.4, false}, Case{max_orbit_ratio(), 0.0, 23.4, false},
                   Case{1.0, constants::kMaxEccentricity, 90.0, false}, Case{1.0, 0.2, 0.0, true}}) {
        WorldConfig cfg = world(4, 3);
        cfg.params.orbit_ratio = k.ratio;
        cfg.params.eccentricity = k.ecc;
        cfg.params.axial_tilt_deg = k.tilt;
        cfg.params.tidally_locked = k.locked;
        Simulation sim;
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::set_speed(kSpeed1My));
        run(sim, 150);
        CHECK_MESSAGE(all_finite(sim), "ratio " << k.ratio << " ecc " << k.ecc << " tilt " << k.tilt);
    }
}

TEST_CASE("1,000 and 1 million years per second end close to the same state") {
    auto end_state = [](int speed, double &t, double &c) {
        Simulation sim;
        std::string error;
        REQUIRE(sim.create(world(4, 3), error));
        PlanetParams p;
        p.orbit_ratio = 1.02;
        sim.apply(Command::set_params(p, kParamOrbitRatio));
        sim.apply(Command::set_speed(speed));
        while (sim.time_years() < 1e6 - 1.0) sim.step();
        t = sim.mean_temperature_c();
        c = co2(sim);
    };
    double t_slow, c_slow, t_fast, c_fast;
    end_state(kSpeed1ky, t_slow, c_slow);
    end_state(kSpeed1My, t_fast, c_fast);
    MESSAGE("1 Myr after a nudge: 1,000 y/s " << t_slow << " C, " << c_slow * 1e6 << " ubar; 1 My/s " << t_fast
                                              << " C, " << c_fast * 1e6 << " ubar");
    CHECK(t_fast == doctest::Approx(t_slow).epsilon(0.03));
    CHECK(c_fast == doctest::Approx(c_slow).epsilon(0.05));
}

TEST_CASE("the annual mode agrees with the seasons it averages") {
    // The default planet's annual mean, from a year of seasons and from the annual mode.
    std::string error;
    Simulation seasonal;
    REQUIRE(seasonal.create(world(6, 5), error));
    seasonal.apply(Command::set_speed(3));  // 1 month per second
    double sum = 0.0;
    for (int i = 0; i < 360; ++i) {  // one year
        seasonal.step();
        sum += seasonal.climate().global_mean_temperature();
    }
    const double seasonal_mean = sum / 360.0;
    Simulation annual;
    REQUIRE(annual.create(world(6, 5), error));
    annual.apply(Command::set_speed(kFirstGeologicalSpeed));  // 100 years per second
    run(annual, 10);
    // Same CO2 (the atmosphere barely moves in a few hundred years).
    const double annual_mean = annual.climate().global_mean_temperature();
    MESSAGE("seasonal mode, mean over a year: " << seasonal_mean << " C; annual mode: " << annual_mean
                                                << " C; liquid ocean " << seasonal.climate().liquid_ocean_share()
                                                << " vs " << annual.climate().liquid_ocean_share());
    CHECK(std::fabs(annual_mean - seasonal_mean) < 0.4);
    CHECK(std::fabs(annual.climate().liquid_ocean_share() - seasonal.climate().liquid_ocean_share()) < 0.05);
}

TEST_CASE("the annual mode agrees with the seasons on a strongly tilted planet") {
    // At 60 degrees of tilt the annual mode once ran 2.5 C warm: the seasonal
    // step understated the flux of a polar ocean far from its equilibrium, the
    // swing's radiation ignored water vapour, snow lingering into spring was
    // missed, and the rain belts stood still. The seasons are given four
    // years to settle; the planet's CO2 barely moves in that time.
    std::string error;
    WorldConfig cfg = world(5, 4);
    cfg.params.axial_tilt_deg = 60.0;
    Simulation seasonal;
    REQUIRE(seasonal.create(cfg, error));
    seasonal.apply(Command::set_speed(3));  // 1 month per second
    run(seasonal, 3 * 360);
    double sum = 0.0;
    for (int i = 0; i < 360; ++i) {
        seasonal.step();
        sum += seasonal.climate().global_mean_temperature();
    }
    const double seasonal_mean = sum / 360.0;
    Simulation annual;
    REQUIRE(annual.create(cfg, error));
    annual.apply(Command::set_speed(kFirstGeologicalSpeed));
    run(annual, 10);
    const double annual_mean = annual.climate().global_mean_temperature();
    MESSAGE("60 degrees of tilt: seasonal mode, mean over a year " << seasonal_mean << " C; annual mode " << annual_mean
                                                                   << " C");
    CHECK(std::fabs(annual_mean - seasonal_mean) < 0.6);
}

TEST_CASE("the history records CO2 and temperature as time runs") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(4, 3), error));
    CHECK(sim.history().samples().size() == 1);
    sim.apply(Command::set_speed(kSpeed1My));
    run(sim, 40);
    CHECK(sim.history().samples().size() == 1 + 40 / History::kTicksPerSample);
    const HistorySample &last = sim.history().samples().back();
    CHECK(last.time_years == doctest::Approx(sim.time_years()));
    CHECK(last.co2_bar == co2(sim));
    // Pausing stops the record.
    sim.apply(Command::set_paused(true));
    run(sim, 40);
    CHECK(sim.history().samples().size() == 1 + 40 / History::kTicksPerSample);
    sim.apply(Command::set_paused(false));
    run(sim, 4 * static_cast<int>(History::kCapacity));
    CHECK(sim.history().samples().size() == History::kCapacity);
    // Oldest first.
    for (size_t i = 1; i < sim.history().samples().size(); ++i)
        CHECK(sim.history().samples()[i].time_years > sim.history().samples()[i - 1].time_years);
}

// Prints what the thermostat calibration needs. Run with:
//   build/sim_tests -tc="thermostat calibration*" --no-skip
TEST_CASE("thermostat calibration report" * doctest::skip(true)) {
    WorldConfig cfg;
    cfg.seed = 1;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    std::printf("default planet (level %d/%d): annual mean at creation %.3f C, CO2 %.1f ubar\n", sim.grid().level(),
                sim.climate_level(), sim.mean_temperature_c(), co2(sim) * 1e6);
    sim.apply(Command::set_speed(kFirstGeologicalSpeed));
    run(sim, 10);
    std::printf("after 10 annual ticks at 100 y/s: %.3f C\n", sim.mean_temperature_c());
}
