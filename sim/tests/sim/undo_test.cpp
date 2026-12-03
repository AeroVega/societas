// Undo and redo, and gravity's limit on relief (sprint 2, phase 3).
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

WorldConfig world(uint64_t seed = 4) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.start_mode = StartMode::Seeded;
    cfg.use_presets = true;
    cfg.grid_level = 5;
    cfg.climate_level = 4;
    return cfg;
}

BrushStroke stroke(double x, double y, double z, BrushKind kind = BrushKind::Raise, double strength = 800.0) {
    BrushStroke b;
    b.kind = kind;
    b.center = Vec3{x, y, z};
    b.radius_km = 900.0;
    b.strength = strength;
    return b;
}

// A drag: begin, three strokes moving east, end.
void drag(Simulation &sim, double z = 0.3) {
    sim.apply(Command::of(CommandType::BeginStroke));
    for (int i = 0; i < 3; ++i) sim.apply(Command::stroke(stroke(1.0, 0.1 * i, z)));
    sim.apply(Command::of(CommandType::EndStroke));
}

double max_elevation(const Simulation &sim) { return *std::max_element(sim.elevation().begin(), sim.elevation().end()); }
double min_elevation(const Simulation &sim) { return *std::min_element(sim.elevation().begin(), sim.elevation().end()); }

}  // namespace

TEST_CASE("relief limits scale inversely with surface gravity") {
    const ReliefLimits earth = relief_limits(constants::kEarthRadiusKm);
    CHECK(earth.max_height_m == doctest::Approx(9000.0));
    CHECK(earth.max_depth_m == doctest::Approx(11000.0));
    const ReliefLimits mars = relief_limits(constants::kMinRadiusKm);
    CHECK(mars.max_height_m == doctest::Approx(9000.0 * constants::kEarthRadiusKm / constants::kMinRadiusKm));
    CHECK(mars.max_height_m > 16000.0);
    const ReliefLimits big = relief_limits(constants::kMaxRadiusKm);
    CHECK(big.max_height_m == doctest::Approx(3600.0));
    CHECK(big.max_depth_m == doctest::Approx(4400.0));
}

TEST_CASE("brushes stop at gravity's limit and say so") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(), error));
    const ReliefLimits r = sim.relief();
    sim.apply(Command::of(CommandType::BeginStroke));
    for (int i = 0; i < 40; ++i) sim.apply(Command::stroke(stroke(0.0, 1.0, 0.2, BrushKind::Raise, 2000.0)));
    CHECK(sim.stroke_limited());
    sim.apply(Command::of(CommandType::EndStroke));
    CHECK(max_elevation(sim) == doctest::Approx(r.max_height_m));
    CHECK(sim.stroke_limited());  // the flag stays for the view until the next stroke begins
    for (int i = 0; i < 40; ++i) sim.apply(Command::stroke(stroke(0.0, -1.0, -0.2, BrushKind::Lower, 2000.0)));
    CHECK(min_elevation(sim) == doctest::Approx(-r.max_depth_m));
    // A gentle stroke away from the limits is not flagged.
    sim.apply(Command::stroke(stroke(1.0, 0.0, 0.0, BrushKind::Raise, 10.0)));
    CHECK_FALSE(sim.stroke_limited());
}

TEST_CASE("created terrain respects the relief limits of its planet") {
    // A super-Earth's gravity allows about 5.6 km; the templates reach 9 km.
    PresetChoice c = PresetChoice::earth_like();
    c.index[kAxisSize] = preset_index(kAxisSize, "super_earth");
    WorldConfig cfg = world();
    cfg.presets = c;
    cfg.start_mode = StartMode::Template;
    FILE *f = std::fopen("game/assets/templates/supercontinent.png", "rb");
    REQUIRE_MESSAGE(f != nullptr, "run the tests from the repository root");
    std::fseek(f, 0, SEEK_END);
    cfg.template_png.resize(static_cast<size_t>(std::ftell(f)));
    std::fseek(f, 0, SEEK_SET);
    REQUIRE(std::fread(cfg.template_png.data(), 1, cfg.template_png.size(), f) == cfg.template_png.size());
    std::fclose(f);
    Simulation sim;
    std::string error;
    REQUIRE_MESSAGE(sim.create(cfg, error), error);
    const ReliefLimits r = sim.relief();
    CHECK(r.max_height_m < 6000.0);
    CHECK(max_elevation(sim) <= r.max_height_m);
    CHECK(min_elevation(sim) >= -r.max_depth_m);
}

TEST_CASE("one drag is one undo step, and redo puts it back exactly") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(), error));
    const std::vector<float> before = sim.elevation();
    drag(sim);
    const std::vector<float> after = sim.elevation();
    CHECK(after != before);
    CHECK(sim.undo_count() == 1);
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.elevation() == before);
    CHECK(sim.undo_count() == 0);
    CHECK(sim.redo_count() == 1);
    sim.apply(Command::of(CommandType::Redo));
    CHECK(sim.elevation() == after);
    // Nothing more to redo; undoing past the start does nothing.
    sim.apply(Command::of(CommandType::Redo));
    CHECK(sim.elevation() == after);
    sim.apply(Command::of(CommandType::Undo));
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.elevation() == before);
}

TEST_CASE("a parameter change is an undo step; a new action clears redo") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(), error));
    const PlanetParams p0 = sim.params();
    PlanetParams p;
    p.axial_tilt_deg = 25.0;
    sim.apply(Command::set_params(p, kParamTilt));
    const PlanetParams p1 = sim.params();
    drag(sim);
    CHECK(sim.undo_count() == 2);
    sim.apply(Command::of(CommandType::Undo));  // the drag
    sim.apply(Command::of(CommandType::Undo));  // the tilt
    CHECK(sim.params() == p0);
    sim.apply(Command::of(CommandType::Redo));
    CHECK(sim.params() == p1);
    CHECK(sim.redo_count() == 1);
    sim.apply(Command::set_params(p0, kParamOceanLevel));  // no change: not a step
    CHECK(sim.redo_count() == 1);
    drag(sim, -0.4);  // a new action
    CHECK(sim.redo_count() == 0);
}

TEST_CASE("the undo history keeps 50 steps") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(), error));
    std::vector<std::vector<float>> states{sim.elevation()};
    for (int i = 0; i < 60; ++i) {
        sim.apply(Command::stroke(stroke(std::cos(i * 0.7), std::sin(i * 0.7), 0.1 * (i % 5))));
        states.push_back(sim.elevation());
    }
    CHECK(sim.undo_count() == Simulation::kUndoDepth);
    for (int i = 0; i < 70; ++i) sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.elevation() == states[60 - Simulation::kUndoDepth]);
}

TEST_CASE("undo restores terrain and settings, not the climate in between") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(world(), error));
    sim.apply(Command::set_speed(10));
    for (int i = 0; i < 5; ++i) sim.step();
    drag(sim);
    for (int i = 0; i < 30; ++i) sim.step();
    const double time = sim.time_years();
    const double co2 = sim.atmosphere().partial_bar[gas_index("carbon_dioxide")];
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.time_years() == time);
    CHECK(sim.atmosphere().partial_bar[gas_index("carbon_dioxide")] == co2);
}

TEST_CASE("replaying a log with undo and redo reproduces the state exactly") {
    auto play = [](Simulation &sim) {
        PlanetParams p;
        for (int t = 0; t < 60; ++t) {
            if (t == 2) drag(sim);
            if (t == 5) {
                p.axial_tilt_deg = 21.0;
                sim.apply(Command::set_params(p, kParamTilt));
            }
            if (t == 9) sim.apply(Command::of(CommandType::Undo));
            if (t == 12) sim.apply(Command::of(CommandType::Undo));
            if (t == 15) sim.apply(Command::of(CommandType::Redo));
            if (t == 20) {
                sim.apply(Command::of(CommandType::BeginStroke));
                sim.apply(Command::stroke(stroke(0.3, 0.9, 0.0, BrushKind::Smooth, 0.8)));
            }
            if (t == 21) sim.apply(Command::stroke(stroke(0.4, 0.9, 0.0, BrushKind::Lower, 600.0)));
            if (t == 22) sim.apply(Command::of(CommandType::EndStroke));
            if (t == 30) sim.apply(Command::of(CommandType::Undo));
            sim.step();
        }
    };
    Simulation a;
    std::string error;
    REQUIRE(a.create(world(), error));
    play(a);
    Simulation b;
    REQUIRE(b.create(world(), error));
    size_t next = 0;
    while (b.tick() < a.tick()) {
        while (next < a.command_log().size() && a.command_log()[next].tick == b.tick()) b.apply(a.command_log()[next++].command);
        b.step();
    }
    CHECK(b.state_hash() == a.state_hash());
    CHECK(b.elevation() == a.elevation());
    CHECK(b.undo_count() == a.undo_count());
    CHECK(b.redo_count() == a.redo_count());
    // The log survives a save; the undo history does not (author's decision).
    const auto bytes = a.save();
    Simulation c;
    REQUIRE(c.load(bytes.data(), bytes.size(), error));
    CHECK(c.command_log().size() == a.command_log().size());
    CHECK(c.undo_count() == 0);
    CHECK(c.state_hash() == a.state_hash());
}
