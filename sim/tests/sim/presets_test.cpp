// Presets, the tuning band and the habitability sweep (sprint 2, phase 2).
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <set>
#include <thread>

#include "doctest/doctest.h"
#include "societas/sim/habitability.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

WorldConfig preset_world(const PresetChoice &c, StartMode mode = StartMode::Seeded, uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.start_mode = mode;
    cfg.use_presets = true;
    cfg.presets = c;
    cfg.grid_level = 5;
    cfg.climate_level = 4;
    return cfg;
}

std::string describe(const PresetChoice &c) {
    std::string s;
    for (int a = 0; a < kAxisCount; ++a) s += std::string(a ? " " : "") + axis_id(a) + "=" + c.option(a).id;
    return s;
}

struct Outcome {
    PresetChoice choice;
    Habitability start, end, back;
    double pace_end = 0.0;  // the odds of first life after 5 million years, settled (1: Earth-like)
};

// Creates each combination on a small grid and assesses it three times: as
// created (after its seasonal spin-up), after 5 million years at 1 million
// years per second, and after one more planetary year back at 1 year per
// second, where the seasons play out again.
std::vector<Outcome> sweep(const std::vector<PresetChoice> &choices) {
    std::vector<Outcome> out(choices.size());
    std::atomic<size_t> next{0};
    auto worker = [&] {
        for (size_t i = next++; i < choices.size(); i = next++) {
            Simulation sim;
            std::string error;
            out[i].choice = choices[i];
            if (!sim.create(preset_world(choices[i]), error)) continue;
            out[i].start = assess_habitability(sim);
            sim.apply(Command::set_speed(10));
            for (int t = 0; t < 150; ++t) sim.step();
            out[i].end = assess_habitability(sim);
            // The pace once the climate settles: a new planet's CO2 is still
            // finding its balance in its first few million years.
            out[i].pace_end = sim.life_odds().pace / std::max(sim.life_odds().factor[kLifeSteady], 1e-9);
            sim.apply(Command::set_speed(4));
            const int year_ticks = static_cast<int>(std::ceil(sim.orbit().year_years() * kTickHz));
            for (int t = 0; t < year_ticks; ++t) sim.step();
            out[i].back = assess_habitability(sim);
        }
    };
    const int threads = std::max(1, static_cast<int>(std::thread::hardware_concurrency()) - 2);
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t) pool.emplace_back(worker);
    for (auto &th : pool) th.join();
    return out;
}

std::vector<PresetChoice> all_choices() {
    std::vector<PresetChoice> all;
    PresetChoice c;
    std::function<void(int)> rec = [&](int axis) {
        if (axis == kAxisCount) {
            all.push_back(c);
            return;
        }
        for (int i = 0; i < static_cast<int>(preset_options(axis).size()); ++i) {
            c.index[axis] = i;
            rec(axis + 1);
        }
    };
    rec(0);
    return all;
}

// Every combination of the first and last option on each axis, plus each
// option on one axis with the rest Earth-like.
std::vector<PresetChoice> corners_and_sweeps() {
    std::set<std::array<int32_t, kAxisCount>> seen;
    std::vector<PresetChoice> out;
    auto add = [&](const PresetChoice &c) {
        if (seen.insert(c.index).second) out.push_back(c);
    };
    for (int mask = 0; mask < (1 << kAxisCount); ++mask) {
        PresetChoice c;
        for (int a = 0; a < kAxisCount; ++a)
            c.index[a] = (mask >> a & 1) ? static_cast<int>(preset_options(a).size()) - 1 : 0;
        add(c);
    }
    for (int a = 0; a < kAxisCount; ++a) {
        for (int i = 0; i < static_cast<int>(preset_options(a).size()); ++i) {
            PresetChoice c = PresetChoice::earth_like();
            c.index[a] = i;
            add(c);
        }
    }
    return out;
}

// Life must be reachable on every combination, not only water: after 5
// million years, once the climate settles, the odds of first life are at
// least this fraction of an Earth-like planet's (so first life comes within
// 400 million years even on the hardest, before the player shapes anything).
constexpr double kMinLifePace = 0.25;

void check_living(const std::vector<Outcome> &outcomes) {
    int failures = 0;
    const Outcome *slowest = nullptr;
    for (const Outcome &o : outcomes) {
        for (const Habitability *h : {&o.start, &o.end, &o.back}) {
            if (h->habitable) continue;
            ++failures;
            MESSAGE(std::string(h == &o.start ? "start: " : (h == &o.end ? "after 5 Myr: " : "back to seasons: "))
                    << describe(o.choice) << ": mean " << h->mean_temperature_c
                                                               << " C, liquid ocean " << h->liquid_ocean_share
                                                               << ", twilight liquid " << h->twilight_liquid_share);
        }
        if (!slowest || o.pace_end < slowest->pace_end) slowest = &o;
        if (o.pace_end < kMinLifePace) {
            ++failures;
            MESSAGE("life out of reach: " << describe(o.choice) << ": pace " << o.pace_end);
        }
    }
    if (slowest) MESSAGE("slowest odds of life: " << describe(slowest->choice) << ": pace " << slowest->pace_end);
    CHECK(failures == 0);
}

}  // namespace

TEST_CASE("the preset tables: six axes, an Earth-like option on each") {
    const int sizes[kAxisCount] = {4, 4, 4, 4, 4, 3};
    for (int a = 0; a < kAxisCount; ++a) {
        const auto &opts = preset_options(a);
        CHECK(static_cast<int>(opts.size()) == sizes[a]);
        int gentle = 0;
        std::set<std::string> ids;
        for (const auto &o : opts) {
            gentle += o.difficulty == Difficulty::Gentle;
            ids.insert(o.id);
            CHECK(preset_index(a, o.id) >= 0);
        }
        CHECK(gentle == 1);
        CHECK(ids.size() == opts.size());
        CHECK(opts[earth_like_index(a)].id == "earth");
    }
    // Earth-like is Earth.
    const PlanetParams p = params_for(PresetChoice::earth_like());
    CHECK(p.radius_km == constants::kEarthRadiusKm);
    CHECK(p.day_length_hours == 24.0);
    CHECK_FALSE(p.tidally_locked);
    CHECK(p.axial_tilt_deg == 23.4);
    CHECK(p.orbit_ratio == 1.0);
    CHECK(p.eccentricity == doctest::Approx(0.017));
    CHECK(p.zone_distance_au == 1.0);
    CHECK(ocean_fraction_for(PresetChoice::earth_like()) == doctest::Approx(0.7));
    // Tidally locked is the hardest day-length preset.
    const auto &days = preset_options(kAxisDayLength);
    CHECK(days[preset_index(kAxisDayLength, "locked")].difficulty == Difficulty::Hard);
    CHECK(days[preset_index(kAxisDayLength, "locked")].values.tidally_locked);
    // Year length moves the zone and keeps the sunlight.
    PresetChoice c = PresetChoice::earth_like();
    c.index[kAxisYearLength] = preset_index(kAxisYearLength, "very_long");
    const Orbit o(params_for(c));
    CHECK(o.orbit_mean_flux() == doctest::Approx(Orbit(p).orbit_mean_flux()));
    CHECK(o.year_years() == doctest::Approx(std::pow(2.0, 1.5)));
}

TEST_CASE("the difficulty summary counts the harder choices") {
    PresetChoice c = PresetChoice::earth_like();
    CHECK(summarize(c).harder_choices == 0);
    CHECK(summarize(c).text == "Gentle: Earth-like on every axis");
    c.index[kAxisTilt] = preset_index(kAxisTilt, "steep");
    c.index[kAxisOceans] = preset_index(kAxisOceans, "dry");
    CHECK(summarize(c).text == "Moderate: 2 harder choices");
    c.index[kAxisDayLength] = preset_index(kAxisDayLength, "locked");
    CHECK(summarize(c).harshest == Difficulty::Hard);
    CHECK(summarize(c).text == "Hard: 3 harder choices");
}

TEST_CASE("the oceans preset floods any terrain to its share of sea") {
    for (const char *ocean : {"dry", "earth", "water_world"}) {
        PresetChoice c = PresetChoice::earth_like();
        c.index[kAxisOceans] = preset_index(kAxisOceans, ocean);
        const double target = ocean_fraction_for(c);
        for (uint64_t seed : {1u, 2u, 77u}) {
            Simulation sim;
            std::string error;
            REQUIRE(sim.create(preset_world(c, StartMode::Seeded, seed), error));
            const double sea = 1.0 - land_fraction(sim.grid(), sim.elevation(), sim.params().ocean_level_m);
            CHECK(sea == doctest::Approx(target).epsilon(0.01));
            CHECK(sim.band_center().ocean_level_m == sim.params().ocean_level_m);
        }
    }
    // A blank slate is uniform, so it floods entirely: a water world to sculpt from.
    Simulation blank;
    std::string error;
    REQUIRE(blank.create(preset_world(PresetChoice::earth_like(), StartMode::Blank), error));
    CHECK(land_fraction(blank.grid(), blank.elevation(), blank.params().ocean_level_m) == 0.0);
}

TEST_CASE("the core holds the parameters inside the tuning band") {
    PresetChoice c = PresetChoice::earth_like();
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(preset_world(c), error));
    const int created = sim.grid_generation();
    const PlanetParams center = sim.band_center();
    PlanetParams wild;
    wild.radius_km = 12000.0;
    wild.zone_distance_au = 5.0;
    wild.orbit_ratio = 1.6;
    wild.eccentricity = 0.3;
    wild.axial_tilt_deg = 90.0;
    wild.day_length_hours = 1000.0;
    wild.tidally_locked = true;
    wild.ocean_level_m = 3000.0;
    sim.apply(Command::set_params(wild));
    const PlanetParams &p = sim.params();
    CHECK(p.radius_km == center.radius_km);  // fixed: it would re-form the planet
    CHECK(p.zone_distance_au == doctest::Approx(center.zone_distance_au * 1.05));
    CHECK(p.orbit_ratio == doctest::Approx(center.orbit_ratio + 0.02));
    CHECK(p.eccentricity == doctest::Approx(center.eccentricity + 0.02));
    CHECK(p.axial_tilt_deg == doctest::Approx(center.axial_tilt_deg + 3.0));
    CHECK(p.day_length_hours == doctest::Approx(center.day_length_hours * 1.15));
    CHECK(p.tidally_locked == center.tidally_locked);
    CHECK(p.ocean_level_m == doctest::Approx(center.ocean_level_m + 150.0));
    PlanetParams low = wild;
    low.eccentricity = 0.0;
    low.axial_tilt_deg = 0.0;
    sim.apply(Command::set_params(low, kParamEccentricity | kParamTilt));
    CHECK(sim.params().eccentricity == 0.0);  // the band never goes below the engine's range
    CHECK(sim.params().axial_tilt_deg == doctest::Approx(center.axial_tilt_deg - 3.0));
    CHECK(sim.grid_generation() == created);  // the grid was not rebuilt

    // Developer mode opens the engine's ranges; leaving it brings the planet back.
    sim.apply(Command::set_developer_mode(true));
    sim.apply(Command::set_params(wild, kParamTilt | kParamEccentricity | kParamTidallyLocked));
    CHECK(sim.params().axial_tilt_deg == 90.0);
    CHECK(sim.params().eccentricity == 0.3);
    CHECK(sim.params().tidally_locked);
    sim.apply(Command::set_developer_mode(false));
    CHECK(sim.params().axial_tilt_deg == doctest::Approx(center.axial_tilt_deg + 3.0));
    CHECK(sim.params().eccentricity == doctest::Approx(center.eccentricity + 0.02));
    CHECK_FALSE(sim.params().tidally_locked);
    CHECK(sim.limits().radius_km.lo == sim.limits().radius_km.hi);
}

TEST_CASE("replay with developer mode and saves keep the presets and the band") {
    PresetChoice c = PresetChoice::earth_like();
    c.index[kAxisTilt] = preset_index(kAxisTilt, "steep");
    c.index[kAxisYearLength] = preset_index(kAxisYearLength, "long");
    Simulation a;
    std::string error;
    REQUIRE(a.create(preset_world(c), error));
    PlanetParams p;
    p.axial_tilt_deg = 80.0;
    for (int t = 0; t < 40; ++t) {
        if (t == 5) a.apply(Command::set_params(p, kParamTilt));
        if (t == 10) a.apply(Command::set_developer_mode(true));
        if (t == 12) a.apply(Command::set_params(p, kParamTilt));
        if (t == 20) a.apply(Command::set_developer_mode(false));
        a.step();
    }
    CHECK(a.params().axial_tilt_deg == doctest::Approx(43.0));
    Simulation b;
    REQUIRE(b.create(preset_world(c), error));
    size_t next = 0;
    while (b.tick() < a.tick()) {
        while (next < a.command_log().size() && a.command_log()[next].tick == b.tick()) b.apply(a.command_log()[next++].command);
        b.step();
    }
    CHECK(b.state_hash() == a.state_hash());

    const auto bytes = a.save();
    Simulation loaded;
    REQUIRE_MESSAGE(loaded.load(bytes.data(), bytes.size(), error), error);
    CHECK(loaded.presets() == c);
    CHECK(loaded.band_center() == a.band_center());
    CHECK_FALSE(loaded.developer_mode());
    CHECK(loaded.state_hash() == a.state_hash());
    CHECK(loaded.command_log()[1].command.type == CommandType::SetDeveloperMode);
}

// Every push runs the extremes and each option alone. Mixed settings are in the sample and
// the full sweep below: run them after changing the climate or the presets.
TEST_CASE("every preset combination starts and stays a living planet (corners, axis sweeps)") {
    const auto choices = corners_and_sweeps();
    const auto t0 = std::chrono::steady_clock::now();
    const auto outcomes = sweep(choices);
    MESSAGE(choices.size() << " combinations in "
                           << std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() << " s");
    check_living(outcomes);
}

// Every 16th of all 3,072 combinations. Minutes; run with:
//   build/sim_tests -tc="every preset combination*sample*" --no-skip
TEST_CASE("every preset combination starts and stays a living planet (a sample)" * doctest::skip(true)) {
    std::vector<PresetChoice> choices;
    const auto all = all_choices();
    for (size_t i = 7; i < all.size(); i += 16) choices.push_back(all[i]);
    check_living(sweep(choices));
}

// All 3,072 combinations. Slow; run with:
//   build/sim_tests -tc="every preset combination*all*" --no-skip
TEST_CASE("every preset combination starts and stays a living planet (all)" * doctest::skip(true)) {
    const auto choices = all_choices();
    REQUIRE(choices.size() == 3072u);
    const auto t0 = std::chrono::steady_clock::now();
    const auto outcomes = sweep(choices);
    double lo = 1e9, hi = -1e9, worst_liquid = 1.0;
    for (const auto &o : outcomes) {
        lo = std::min(lo, o.end.mean_temperature_c);
        hi = std::max(hi, o.end.mean_temperature_c);
        worst_liquid = std::min(worst_liquid, o.end.locked ? o.end.twilight_liquid_share : o.end.liquid_ocean_share);
    }
    MESSAGE(choices.size() << " combinations in "
                           << std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()
                           << " s; mean temperatures " << lo << " to " << hi << " C after 5 Myr; least liquid "
                           << worst_liquid);
    check_living(outcomes);
}

// Diagnostic: the combinations whose description contains every term of
// SOCIETAS_SWEEP (space separated), e.g. "day_length=locked".
TEST_CASE("preset sweep subset" * doctest::skip(true)) {
    const char *env = std::getenv("SOCIETAS_SWEEP");
    std::vector<std::string> terms;
    if (env) {
        std::string s = env, cur;
        for (char ch : s + " ") {
            if (ch == ' ') { if (!cur.empty()) terms.push_back(cur); cur.clear(); } else cur += ch;
        }
    }
    std::vector<PresetChoice> picked;
    for (const auto &c : all_choices()) {
        const std::string d = describe(c) + " ";
        bool ok = true;
        for (const auto &t : terms) ok = ok && d.find(t + " ") != std::string::npos;
        if (ok) picked.push_back(c);
    }
    const auto outcomes = sweep(picked);
    int fails = 0;
    double worst = 1e9, coldest_start = 1e9;
    for (const auto &o : outcomes) {
        coldest_start = std::min(coldest_start, o.start.mean_temperature_c);
        for (const Habitability *h : {&o.start, &o.end, &o.back}) {
            const double v = h->locked ? h->twilight_liquid_share : h->liquid_ocean_share;
            worst = std::min(worst, v);
            if (!h->habitable) ++fails;
        }
    }
    std::printf("%zu combinations, %d failing assessments, least liquid %.3f, coldest start %.2f C\n", picked.size(),
                fails, worst, coldest_start);
}
