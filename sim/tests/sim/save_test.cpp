// Sprint 12 (review F11): saves that can't be corrupted by what the game
// logs, and loads that refuse what isn't a number.
#include <cmath>
#include <cstring>
#include <limits>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {
WorldConfig small() {
    WorldConfig cfg;
    cfg.seed = 5;
    cfg.grid_level = 4;
    cfg.climate_level = 3;
    return cfg;
}

bool reloads(const Simulation &sim) {
    const std::vector<uint8_t> bytes = sim.save();
    Simulation copy;
    std::string error;
    const bool ok = copy.load(bytes.data(), bytes.size(), error);
    if (!ok) MESSAGE("load refused: " << error);
    return ok;
}
}  // namespace

TEST_CASE("a command the interface sends out of range is logged as it took effect, and the save reloads") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small(), error));
    // An attention past the last one: the core clamps it. The log used to keep
    // the raw value, which the loader (checking it as an act) refused.
    Command c = Command::set_attention(99);
    sim.apply(c);
    REQUIRE(!sim.command_log().empty());
    CHECK(sim.command_log().back().command.act == kLastAttention);
    sim.apply(Command::set_speed(1000));
    CHECK(sim.command_log().back().command.speed_index == sim.max_speed_index());
    CHECK(reloads(sim));
    // A command with a point that isn't a number does nothing and isn't logged.
    const size_t n = sim.command_log().size();
    Command bad = Command::of(CommandType::Rain);
    bad.brush.center = Vec3{std::numeric_limits<double>::quiet_NaN(), 0.0, 1.0};
    sim.apply(bad);
    CHECK(sim.command_log().size() == n);
}

TEST_CASE("an undo with nothing to undo isn't logged, so a replay does what the game did") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small(), error));
    BrushStroke b;
    b.center = Vec3{0.0, 0.0, 1.0};
    b.radius_km = 600.0;
    b.strength = 500.0;
    sim.apply(Command::stroke(b));
    const std::vector<uint8_t> bytes = sim.save();
    Simulation loaded;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    const size_t n = loaded.command_log().size();
    // The undo history isn't saved: undo after a load does nothing live.
    loaded.apply(Command::of(CommandType::Undo));
    loaded.apply(Command::of(CommandType::Redo));
    CHECK(loaded.command_log().size() == n);
    // Before the save it did something, and it is logged.
    const size_t m = sim.command_log().size();
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.command_log().size() == m + 1);
}

TEST_CASE("a save holding a value that isn't a number is refused") {
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(small(), error));
    std::vector<uint8_t> bytes = sim.save();
    // Find the elevation field by its first values and poison one height.
    const std::vector<float> &e = sim.elevation();
    REQUIRE(e.size() > 8);
    const uint8_t *pattern = reinterpret_cast<const uint8_t *>(e.data());
    const size_t len = 8 * sizeof(float);
    size_t at = std::string::npos;
    for (size_t i = 0; i + len <= bytes.size(); ++i)
        if (std::memcmp(bytes.data() + i, pattern, len) == 0) {
            at = i;
            break;
        }
    REQUIRE(at != std::string::npos);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    std::memcpy(bytes.data() + at + 3 * sizeof(float), &nan, sizeof(float));
    Simulation copy;
    CHECK_FALSE(copy.load(bytes.data(), bytes.size(), error));
    MESSAGE("refused: " << error);
}

TEST_CASE("strokes the player undid don't count as land they shaped") {
    std::vector<RecordedCommand> log;
    auto add = [&](const Command &c) { log.push_back({0, c}); };
    BrushStroke b;
    b.kind = BrushKind::Raise;
    b.center = Vec3{0.0, 0.0, 1.0};
    for (int i = 0; i < 4; ++i) add(Command::stroke(b));  // four lone strokes
    CHECK(standing_brushes(log).size() == 4);
    for (int i = 0; i < 3; ++i) add(Command::of(CommandType::Undo));
    CHECK(standing_brushes(log).size() == 1);
    add(Command::of(CommandType::Redo));
    CHECK(standing_brushes(log).size() == 2);
    // A drag is one step: undone whole.
    add(Command::of(CommandType::BeginStroke));
    for (int i = 0; i < 5; ++i) add(Command::stroke(b));
    add(Command::of(CommandType::EndStroke));
    CHECK(standing_brushes(log).size() == 7);
    add(Command::of(CommandType::Undo));
    CHECK(standing_brushes(log).size() == 2);
    // A new stroke ends the redo chain.
    add(Command::stroke(b));
    add(Command::of(CommandType::Redo));
    CHECK(standing_brushes(log).size() == 3);
}
