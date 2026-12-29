// First life: the odds, the shores they read, the chemistry they build and
// the moment life appears (roadmap milestone 3, first slice).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

constexpr int kSpeed1My = 10;

WorldConfig world(uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.grid_level = 5;
    cfg.climate_level = 4;
    return cfg;
}

void run(Simulation &sim, int ticks) {
    for (int i = 0; i < ticks; ++i) sim.step();
}

// A tropical cell of deep, open sea with nothing shallower than 1,000 m
// within clear_km.
int open_tropical_sea(const Simulation &sim, double clear_km) {
    const HexGrid &g = sim.grid();
    const double sea = sim.params().ocean_level_m;
    const double min_dot = std::cos(clear_km / sim.params().radius_km);
    std::vector<int> shallow;
    for (int c = 0; c < g.cell_count(); ++c)
        if (sim.elevation()[c] > sea - 1000.0) shallow.push_back(c);
    for (int c = 0; c < g.cell_count(); ++c) {
        if (std::fabs(g.latitude(c)) > 0.3 || sim.elevation()[c] > sea - 2000.0) continue;
        bool open = true;
        for (int j : shallow) {
            if (dot(g.center(c), g.center(j)) > min_dot) {
                open = false;
                break;
            }
        }
        if (open) return c;
    }
    return -1;
}

}  // namespace

TEST_CASE("low coasts are found where land meets sea, and nowhere else") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(), error));
    const ShoreMap &s = sim.shores();
    const HexGrid &g = sim.grid();
    const double sea = sim.params().ocean_level_m;
    REQUIRE(!s.fine_cells.empty());
    for (int f : s.fine_cells) {
        const double h = sim.elevation()[f] - sea;
        CHECK(std::fabs(h) <= kShoreBandM);
        bool across = false;
        for (int e = g.neighbor_begin(f); e < g.neighbor_end(f); ++e)
            across = across || ((sim.elevation()[g.neighbor(e)] - sea > 0.0) != (h > 0.0));
        CHECK(across);
    }
    // A blank slate is flat land with no sea: no coast, no sea floor, no
    // odds at all until the player carves a sea.
    WorldConfig blank = world();
    blank.start_mode = StartMode::Blank;
    Simulation flat;
    REQUIRE(flat.create(blank, error));
    CHECK(flat.shores().fine_cells.empty());
    CHECK(flat.life_odds().factor[kLifeShores] == 0.0);
    CHECK(flat.life_odds().pace == 0.0);
    CHECK(flat.life_odds().weakest == kLifeWater);
}

TEST_CASE("an Earth-like planet has Earth-like odds") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(), error));
    const LifeOdds &o = sim.life_odds();
    MESSAGE("water " << o.factor[kLifeWater] << ", warmth " << o.factor[kLifeWarmth] << " (sea " << o.sea_temperature_c
                     << " C), shores " << o.factor[kLifeShores] << " (" << o.shore_km << " km), vents "
                     << o.factor[kLifeVents] << ", steady " << o.factor[kLifeSteady] << ": pace " << o.pace
                     << ", weakest " << std::string(life_factor_id(o.weakest)));
    CHECK(o.factor[kLifeWater] > 0.95);
    CHECK(o.factor[kLifeWarmth] > 0.95);
    CHECK(o.factor[kLifeVents] == doctest::Approx(1.0));
    CHECK(o.factor[kLifeSteady] == doctest::Approx(1.0));
    CHECK(o.factor[kLifeShores] > 0.2);
    CHECK(o.factor[kLifeShores] < 0.9);
    CHECK(o.pace > 0.6);
    CHECK(o.pace < 1.5);
    CHECK(o.weakest == kLifeShores);  // the lever the brush works
    CHECK(sim.life().progress == 0.0);
    CHECK_FALSE(sim.life().present());
}

TEST_CASE("raising islands in a warm sea adds shores and quickens the pace") {
    // Level 6 (cells about 110 km wide), so an island's flanks span cells.
    WorldConfig cfg = world();
    cfg.grid_level = 6;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_paused(true));
    const LifeOdds before = sim.life_odds();
    const int c = open_tropical_sea(sim, 900.0);
    REQUIRE(c >= 0);
    // A gentle swell, raised until its top just breaks the surface: a low
    // island ringed by shallows. (A steep one has no low coast.)
    BrushStroke b;
    b.kind = BrushKind::Raise;
    b.center = sim.grid().center(c);
    b.radius_km = 700.0;
    b.strength = 100.0;
    for (int i = 0; i < 80 && sim.elevation()[c] <= sim.params().ocean_level_m; ++i) sim.apply(Command::stroke(b));
    sim.apply(Command::stroke(b));  // (and once more, so that its shore is longer than one cell's)
    sim.step();  // paused: settles the terrain and the odds, no time passes
    REQUIRE(sim.elevation()[c] > sim.params().ocean_level_m);
    const LifeOdds &after = sim.life_odds();
    MESSAGE("shores " << before.shore_km << " -> " << after.shore_km << " km; pace " << before.pace << " -> "
                      << after.pace);
    CHECK(after.shore_km > before.shore_km + 50.0);
    CHECK(after.pace > before.pace);
}

TEST_CASE("a frozen planet's odds fall to the vents' floor") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(), error));
    sim.apply(Command::set_developer_mode(true));
    PlanetParams p;
    p.orbit_ratio = 1.5;  // 44% of Earth's sunlight
    sim.apply(Command::set_params(p, kParamOrbitRatio));
    sim.apply(Command::set_speed(kFirstGeologicalSpeed));
    run(sim, 10);
    const LifeOdds &o = sim.life_odds();
    MESSAGE("liquid ocean " << sim.climate().liquid_ocean_share() << ": water " << o.factor[kLifeWater] << ", pace "
                            << o.pace << ", weakest " << std::string(life_factor_id(o.weakest)));
    CHECK(o.factor[kLifeWater] < 0.3);
    CHECK(o.pace < 0.5);
    CHECK(o.pace > 0.0);
    CHECK(o.weakest == kLifeWater);
}

TEST_CASE("a swinging climate slows the chemistry until it settles") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(), error));
    sim.apply(Command::set_speed(kSpeed1My));
    run(sim, 40);
    CHECK(sim.life_odds().factor[kLifeSteady] == doctest::Approx(1.0).epsilon(0.02));
    PlanetParams p;
    p.orbit_ratio = 1.02;
    sim.apply(Command::set_params(p, kParamOrbitRatio));
    run(sim, 20);
    const double shaken = sim.life_odds().factor[kLifeSteady];
    MESSAGE("after a nudge: climate swing " << sim.life_odds().climate_swing_c << " C, steady " << shaken);
    CHECK(shaken < 0.9);
    run(sim, 400);  // 13 million years: the nudge leaves the window
    CHECK(sim.life_odds().factor[kLifeSteady] > shaken);
}

TEST_CASE("the chemistry builds at the odds' pace and first life appears at the best cradle") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(), error));
    sim.apply(Command::set_speed(kSpeed1My));
    run(sim, 30);  // a million years
    const double expected = sim.life_odds().progress_per_myr * 1.0;
    CHECK(sim.life().progress == doctest::Approx(expected).epsilon(0.05));
    int ticks = 30;
    while (!sim.life().present() && ticks < 12000) {
        sim.step();
        ++ticks;
    }
    REQUIRE(sim.life().present());
    const double myr = sim.life().first_life_years * 1e-6;
    MESSAGE("first life after " << myr << " million years at pace " << sim.life_odds().pace);
    CHECK(myr > 40.0);
    CHECK(myr < 250.0);
    CHECK(sim.life().progress == 1.0);
    const int cell = sim.life().first_life_cell;
    REQUIRE(cell >= 0);
    // It starts where the leading route runs: the best cradle on the coast,
    // or the vents in the deepest liquid sea.
    const LifeTuning tu;
    const LifeOdds &o = sim.life_odds();
    const bool shore_route = tu.pond_weight * o.factor[kLifeWater] * o.factor[kLifeWarmth] * o.factor[kLifeShores] >=
                             tu.vent_weight * o.factor[kLifeVents];
    MESSAGE("route: " << (shore_route ? "shore" : "vents"));
    if (shore_route) {
        CHECK(sim.shores().fine[cell] == 1);
        CHECK(cradle_value(sim.climate(), sim.shores(), cell) > 0.3f);
    } else {
        CHECK(sim.elevation()[cell] < sim.params().ocean_level_m - 3000.0);
        CHECK(sim.climate().annual_ocean_temperature()[sim.climate().mapping().parent(cell)] > -1.8f);
    }
    // Life stays; the moment does not move.
    const double when = sim.life().first_life_years;
    run(sim, 30);
    CHECK(sim.life().first_life_years == when);
    CHECK(sim.life().first_life_cell == cell);
}

TEST_CASE("saves keep the chemistry") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(), error));
    sim.apply(Command::set_speed(kSpeed1My));
    run(sim, 300);  // 10 million years
    REQUIRE(sim.life().progress > 0.03);
    const auto bytes = sim.save();
    Simulation loaded;
    REQUIRE_MESSAGE(loaded.load(bytes.data(), bytes.size(), error), error);
    CHECK(loaded.life().progress == sim.life().progress);
    CHECK(loaded.state_hash() == sim.state_hash());
    CHECK(loaded.life_odds().pace == doctest::Approx(sim.life_odds().pace));

    // A corrupt life state is refused. The life state (20 bytes) sits before
    // the planet's fate, Part 2's
    // state and the climate's normals (empty before the commit) and the
    // command log with the society appendix. These speed commands have equal size.
    REQUIRE(sim.fate().ages.empty());
    REQUIRE(sim.fate().strikes.empty());
    REQUIRE_FALSE(sim.locked());
    ByteWriter part2;
    part2.put<int32_t>(0);
    EonHistory{}.save(part2);
    Species{}.save(part2);
    Society{}.save_body(part2);
    part2.put_array(std::vector<uint16_t>{});  // the climate's normals (empty before the commit)
    part2.put_array(std::vector<uint16_t>{});
    sim.tectonics().save(part2);  // Restless Ground: the plates, after the normals
    sim.climate().save_circulation(part2);  // the winds' shape and the sea, and when they are due
    part2.put<uint64_t>(0);
    sim.craft().save(part2);  // what the worldbuilder made of the land
    sim.society().save_appendix(part2);
    sim.fate().save(part2);
    const size_t kLifeBytes = 20, kAfterLife = part2.bytes().size();
    sim.apply(Command::set_speed(kSpeed1My));
    const auto longer = sim.save();
    const size_t per_command = longer.size() - bytes.size();
    const size_t log_bytes = 8 + (sim.command_log().size() - 1) * per_command;
    std::vector<uint8_t> bad = bytes;
    const double too_much = 2.0;
    std::memcpy(bad.data() + bad.size() - log_bytes - kAfterLife - kLifeBytes, &too_much, sizeof(too_much));
    Simulation refused;
    CHECK_FALSE(refused.load(bad.data(), bad.size(), error));
    CHECK(error == "corrupt life state");
}

// Prints what the shore scale's calibration needs: coast lengths and odds on
// the play grid (level 8 for Earth's size) and the test grid. Run with:
//   build/sim_tests -tc="life calibration report" --no-skip
TEST_CASE("life calibration report" * doctest::skip(true)) {
    auto report = [](const WorldConfig &cfg, const char *label) {
        Simulation sim;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        const LifeOdds &o = sim.life_odds();
        std::printf("%-28s level %d: coast %8.0f km, shores %.3f, water %.2f, warmth %.2f (sea %.1f C), vents %.2f, "
                    "pace %.3f, weakest %s\n",
                    label, sim.grid().level(), o.shore_km, o.factor[kLifeShores], o.factor[kLifeWater],
                    o.factor[kLifeWarmth], o.sea_temperature_c, o.factor[kLifeVents], o.pace,
                    life_factor_id(o.weakest));
    };
    for (uint64_t seed : {1, 2, 3, 4, 5}) {
        WorldConfig cfg;
        cfg.seed = seed;
        cfg.use_presets = true;
        report(cfg, ("seed " + std::to_string(seed)).c_str());
        cfg.grid_level = 5;
        cfg.climate_level = 4;
        report(cfg, ("seed " + std::to_string(seed) + ", test grid").c_str());
    }
    for (const char *axis_option : {"dry", "water_world"}) {
        WorldConfig cfg;
        cfg.use_presets = true;
        cfg.presets.index[kAxisOceans] = preset_index(kAxisOceans, axis_option);
        report(cfg, axis_option);
    }
}

// Distribution of each climate cell's low-coast share on the play grid.
//   build/sim_tests -tc="shore share report" --no-skip
TEST_CASE("shore share report" * doctest::skip(true)) {
    for (uint64_t seed : {1, 2, 3}) {
        WorldConfig cfg;
        cfg.seed = seed;
        cfg.use_presets = true;
        Simulation sim;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        std::vector<float> s;
        for (float v : sim.shores().coarse_share)
            if (v > 0.0f) s.push_back(v);
        std::sort(s.begin(), s.end());
        auto pct = [&](double p) { return s[static_cast<size_t>(p * (s.size() - 1))]; };
        std::printf("seed %llu: %zu of %d climate cells have low coast; share p50 %.2f p90 %.2f p99 %.2f max %.2f; "
                    "top 16 mean %.2f\n",
                    static_cast<unsigned long long>(seed), s.size(), sim.climate().coarse().cell_count(), pct(0.5),
                    pct(0.9), pct(0.99), s.back(),
                    [&] {
                        double m = 0.0;
                        for (size_t i = s.size() - 16; i < s.size(); ++i) m += s[i] / 16.0;
                        return m;
                    }());
    }
}

// Writes the flow test's fixture: a small Earth-like planet whose chemistry
// is at 99%, so the play scene reaches first life within a second or two.
//   build/sim_tests -tc="write the near-life fixture" --no-skip
TEST_CASE("write the near-life fixture" * doctest::skip(true)) {
    WorldConfig cfg;
    cfg.seed = 3;
    cfg.use_presets = true;
    cfg.grid_level = 4;
    cfg.climate_level = 2;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_speed(kSpeed1My));
    while (sim.life().progress < 0.99) sim.step();
    REQUIRE_FALSE(sim.life().present());
    SaveInfo info;
    info.name = "Near life";
    info.saved_at = "2026-12-03 12:00";
    const auto bytes = sim.save(info);
    std::FILE *f = std::fopen("sim/tests/data/near_life_level4.societas", "wb");
    REQUIRE(f != nullptr);
    std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
    std::printf("wrote %zu bytes at %.1f million years, chemistry %.4f, pace %.3f\n", bytes.size(),
                sim.time_years() * 1e-6, sim.life().progress, sim.life_odds().pace);
}

// Writes build/near_life_play.societas: the default planet on the play grid
// with its chemistry at 99%, for screenshots of the moment (not committed).
//   build/sim_tests -tc="write a near-life play save" --no-skip
TEST_CASE("write a near-life play save" * doctest::skip(true)) {
    WorldConfig cfg;
    cfg.use_presets = true;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_speed(kSpeed1My));
    while (sim.life().progress < 0.993) sim.step();
    const auto bytes = sim.save(SaveInfo{});
    std::FILE *f = std::fopen("build/near_life_play.societas", "wb");
    REQUIRE(f != nullptr);
    std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
    std::printf("wrote %zu bytes at %.1f million years, pace %.3f\n", bytes.size(), sim.time_years() * 1e-6,
                sim.life_odds().pace);
}

// Timings of the life layer on the play grid.
//   build/sim_tests -tc="life timings" --no-skip
TEST_CASE("life timings" * doctest::skip(true)) {
    WorldConfig cfg;
    cfg.use_presets = true;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    auto time_ms = [](auto fn) {
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 10; ++i) fn();
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 10.0;
    };
    const double shores = time_ms([&] {
        (void)find_shores(sim.climate().mapping(), sim.elevation(), sim.params().ocean_level_m, sim.params().radius_km);
    });
    const double odds = time_ms([&] {
        (void)assess_life(sim.climate(), sim.shores(), sim.params().radius_km, sim.history(), sim.time_years());
    });
    const double cradles = time_ms([&] { (void)cradle_scores(sim.climate(), sim.shores()); });
    std::printf("level %d: find_shores %.2f ms, assess_life %.2f ms, cradle_scores %.2f ms\n", sim.grid().level(),
                shores, odds, cradles);
}
