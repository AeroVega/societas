#include <cmath>
#include <cstdio>
#include <cstring>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "societas/util/binary_io.h"

using namespace societas;

namespace {

WorldConfig small_world(uint64_t seed = 5) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.start_mode = StartMode::Seeded;
    cfg.grid_level = 4;
    cfg.climate_level = 3;
    return cfg;
}

// A scripted session: commands at fixed ticks, as the runner would apply them.
void play_session(Simulation &sim, int ticks) {
    for (int t = 0; t < ticks; ++t) {
        if (t == 3) sim.apply(Command::set_speed(4));
        if (t == 10) {
            BrushStroke b;
            b.center = Vec3{0.2, 0.9, 0.1};
            b.radius_km = 1200.0;
            b.strength = 2000.0;
            sim.apply(Command::stroke(b));
        }
        if (t == 20) {
            PlanetParams p = sim.params();
            p.axial_tilt_deg = 60.0;
            p.ocean_level_m = 150.0;
            sim.apply(Command::set_params(p));
        }
        if (t == 30) sim.apply(Command::set_paused(true));
        if (t == 31) {
            BrushStroke b;
            b.kind = BrushKind::Smooth;
            b.center = Vec3{0.2, 0.9, 0.1};
            b.radius_km = 800.0;
            b.strength = 0.5;
            sim.apply(Command::stroke(b));
        }
        if (t == 35) sim.apply(Command::set_paused(false));
        sim.step();
    }
}

// Replays a log onto a freshly created simulation.
void replay(Simulation &sim, const std::vector<RecordedCommand> &log, uint64_t ticks) {
    size_t next = 0;
    while (sim.tick() < ticks) {
        while (next < log.size() && log[next].tick == sim.tick()) sim.apply(log[next++].command);
        sim.step();
    }
}

}  // namespace

TEST_CASE("a new planet starts from each source") {
    std::string error;
    Simulation sim;
    WorldConfig cfg = small_world();
    cfg.start_mode = StartMode::Blank;
    REQUIRE(sim.create(cfg, error));
    for (float v : sim.elevation()) CHECK(v == kBlankElevationM);
    cfg.start_mode = StartMode::Template;
    cfg.template_png = {1, 2, 3};
    CHECK_FALSE(sim.create(cfg, error));
    CHECK_FALSE(error.empty());
    // A failed create leaves the previous planet intact.
    CHECK(sim.elevation().size() == static_cast<size_t>(HexGrid::cell_count_for_level(4)));
}

TEST_CASE("the default planet uses the level for its size") {
    WorldConfig cfg;
    cfg.start_mode = StartMode::Blank;
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    CHECK(sim.grid().level() == 8);
}

TEST_CASE("replaying recorded commands reproduces the state") {
    std::string error;
    Simulation a;
    REQUIRE(a.create(small_world(), error));
    play_session(a, 60);
    CHECK(a.command_log().size() == 6);

    Simulation b;
    REQUIRE(b.create(small_world(), error));
    replay(b, a.command_log(), a.tick());
    CHECK(b.tick() == a.tick());
    CHECK(b.time_years() == a.time_years());
    CHECK(b.elevation() == a.elevation());
    CHECK(b.state_hash() == a.state_hash());

    // A different seed gives a different state.
    Simulation c;
    REQUIRE(c.create(small_world(6), error));
    replay(c, a.command_log(), a.tick());
    CHECK(c.state_hash() != a.state_hash());
}

TEST_CASE("time advances by the fixed tick dt unless paused") {
    std::string error;
    Simulation sim;
    REQUIRE(sim.create(small_world(), error));
    sim.apply(Command::set_speed(4));
    for (int i = 0; i < 30; ++i) sim.step();
    CHECK(sim.time_years() == doctest::Approx(1.0));
    sim.apply(Command::set_paused(true));
    for (int i = 0; i < 30; ++i) sim.step();
    CHECK(sim.time_years() == doctest::Approx(1.0));
    CHECK(sim.tick() == 60);
}

TEST_CASE("save and load round-trip") {
    std::string error;
    Simulation a;
    REQUIRE(a.create(small_world(), error));
    play_session(a, 45);
    const std::vector<uint8_t> bytes = a.save();

    Simulation b;
    REQUIRE_MESSAGE(b.load(bytes.data(), bytes.size(), error), error);
    CHECK(b.state_hash() == a.state_hash());
    CHECK(b.params() == a.params());
    CHECK(b.command_log().size() == a.command_log().size());
    CHECK(b.save() == bytes);
    // Both continue identically.
    for (int i = 0; i < 40; ++i) { a.step(); b.step(); }
    CHECK(b.state_hash() == a.state_hash());
}

TEST_CASE("corrupt saves are rejected without touching the current planet") {
    std::string error;
    Simulation a;
    REQUIRE(a.create(small_world(), error));
    const std::vector<uint8_t> good = a.save();
    const uint64_t hash = a.state_hash();

    std::vector<uint8_t> bad = good;
    bad[0] = 'X';
    CHECK_FALSE(a.load(bad.data(), bad.size(), error));
    bad = good;
    bad[8] = 99;  // version
    CHECK_FALSE(a.load(bad.data(), bad.size(), error));
    CHECK(error.find("version") != std::string::npos);
    for (size_t cut : {size_t(4), size_t(20), good.size() / 2, good.size() - 1}) {
        CHECK_FALSE(a.load(good.data(), cut, error));
    }
    bad = good;
    bad.push_back(0);
    CHECK_FALSE(a.load(bad.data(), bad.size(), error));
    // A command log longer than the file could hold: refused before anything
    // is allocated for it (with no exceptions, a 6 GB allocation would abort).
    ByteWriter appendix;
    a.society().save_appendix(appendix);
    REQUIRE(good.size() > 8 + appendix.bytes().size());
    const auto log_offset = good.size() - appendix.bytes().size() - 8;
    uint64_t count = 1;
    std::memcpy(&count, good.data() + log_offset, 8);
    REQUIRE(count == 0);  // a fresh planet's log precedes the society appendix
    bad = good;
    count = uint64_t(1) << 25;
    std::memcpy(bad.data() + log_offset, &count, 8);
    CHECK_FALSE(a.load(bad.data(), bad.size(), error));
    CHECK(error.find("command log") != std::string::npos);
    CHECK(a.state_hash() == hash);
    // A fresh planet saves empty arrays; reading one copies nothing.
    ByteWriter w;
    w.put<uint64_t>(0);
    ByteReader r(w.bytes().data(), w.bytes().size());
    std::vector<float> none{1.0f};
    CHECK(r.get_array(none, 16));
    CHECK(none.empty());
    CHECK(r.at_end());
}

TEST_CASE("every simulation gets its own grid generation: a new planet or a load never looks like the last") {
    std::string error;
    Simulation a, b;
    REQUIRE(a.create(small_world(), error));
    REQUIRE(b.create(small_world(), error));
    CHECK(a.grid_generation() != b.grid_generation());
    const std::vector<uint8_t> bytes = a.save();
    Simulation c;
    REQUIRE(c.load(bytes.data(), bytes.size(), error));
    CHECK(c.grid_generation() != a.grid_generation());
    CHECK(c.grid_generation() != b.grid_generation());
}

TEST_CASE("changing the radius changes the level and the starting atmosphere") {
    std::string error;
    WorldConfig cfg;
    cfg.start_mode = StartMode::Seeded;
    cfg.params.radius_km = constants::kMinRadiusKm;
    cfg.developer_mode = true;  // in play the radius is fixed by the size preset
    Simulation sim;
    REQUIRE(sim.create(cfg, error));
    CHECK(sim.grid().level() == 7);
    const double p0 = sim.atmosphere().total_bar();
    const int gen = sim.grid_generation();
    PlanetParams p = sim.params();
    p.radius_km = constants::kEarthRadiusKm;
    sim.apply(Command::set_params(p));
    CHECK(sim.grid().level() == 8);
    CHECK(sim.grid_generation() != gen);
    CHECK(sim.elevation().size() == static_cast<size_t>(sim.grid().cell_count()));
    CHECK(sim.atmosphere().total_bar() > p0);
}

TEST_CASE("partial parameter updates merge when applied, not when sent") {
    std::string error;
    Simulation sim;
    WorldConfig cfg = small_world();
    cfg.developer_mode = true;  // values outside the tuning band
    REQUIRE(sim.create(cfg, error));
    PlanetParams a;
    a.eccentricity = 0.2;
    PlanetParams b;
    b.axial_tilt_deg = 50.0;  // b still carries the default eccentricity
    sim.apply(Command::set_params(a, kParamEccentricity));
    sim.apply(Command::set_params(b, kParamTilt));
    CHECK(sim.params().eccentricity == doctest::Approx(0.2));
    CHECK(sim.params().axial_tilt_deg == doctest::Approx(50.0));
    // The mask survives a save and a replay.
    const auto bytes = sim.save();
    Simulation c;
    REQUIRE(c.load(bytes.data(), bytes.size(), error));
    CHECK(c.command_log()[0].command.param_mask == kParamEccentricity);
}

namespace {
std::vector<uint8_t> read_file(const char *path) {
    std::vector<uint8_t> bytes;
    FILE *f = std::fopen(path, "rb");
    if (!f) return bytes;
    std::fseek(f, 0, SEEK_END);
    bytes.resize(static_cast<size_t>(std::ftell(f)));
    std::fseek(f, 0, SEEK_SET);
    const size_t got = std::fread(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
    bytes.resize(got);
    return bytes;
}
}  // namespace

// Backwards compatibility is not a priority (Connie, Dec 4, 2026): a save
// from an older version is refused with a message, never loaded wrong. The
// fixture was written by the sprint 1 code (version 1).
TEST_CASE("a save from an older version is refused with a message") {
    const std::vector<uint8_t> v1 = read_file("sim/tests/data/v1_level4.societas");
    REQUIRE_MESSAGE(v1.size() == 67488u, "run the tests from the repository root, with Git LFS pulled");
    uint32_t version = 0;
    std::memcpy(&version, v1.data() + 8, sizeof(version));
    CHECK(version == 1);

    std::string error;
    Simulation sim;
    REQUIRE(sim.create(small_world(5), error));
    const uint64_t hash = sim.state_hash();
    CHECK_FALSE(sim.load(v1.data(), v1.size(), error));
    CHECK(error.find("older version") != std::string::npos);
    CHECK(sim.state_hash() == hash);

    // Version 20 has precisely the same layout up to the new promises appendix.
    auto legacy = sim.save();
    // No villages yet, so there are no variable-width goods ledgers.
    REQUIRE(sim.society().groups.empty());
    ByteWriter play_section;  // Sandbox and Chronicles (version 50)
    sim.society().save_play(play_section);
    legacy.resize(legacy.size() - play_section.bytes().size());
    ByteWriter atlas_section;
    sim.society().save_atlas(atlas_section);
    legacy.resize(legacy.size() - atlas_section.bytes().size());
    ByteWriter projects_section;
    sim.society().save_projects(projects_section);
    legacy.resize(legacy.size() - projects_section.bytes().size());
    ByteWriter acumen_section;
    sim.society().save_acumen_works(acumen_section);
    legacy.resize(legacy.size() - acumen_section.bytes().size());
    ByteWriter challenges_section;
    sim.society().challenges.save(challenges_section);
    legacy.resize(legacy.size() - challenges_section.bytes().size());
    ByteWriter living_section;  // Living Resources (version 36)
    sim.society().living.save(living_section, sim.society().groups);
    legacy.resize(legacy.size() - living_section.bytes().size());
    legacy[8] = 35;
    Simulation from_news;
    REQUIRE(from_news.load(legacy.data(), legacy.size(), error));
    CHECK(from_news.state_hash() == hash);
    ByteWriter news_section;  // News That Scales (version 35)
    sim.society().save_news(news_section);
    legacy.resize(legacy.size() - news_section.bytes().size());
    ByteWriter powers_section;  // Powers That Grow (version 34)
    sim.society().save_powers(powers_section);
    legacy.resize(legacy.size() - powers_section.bytes().size());
    ByteWriter follows;
    sim.society().save_follows(follows);
    legacy.resize(legacy.size() - follows.bytes().size());
    legacy[8] = 32;
    Simulation from_capabilities;
    REQUIRE(from_capabilities.load(legacy.data(), legacy.size(), error));
    CHECK(from_capabilities.state_hash() == hash);
    ByteWriter capabilities;
    sim.society().save_capabilities(capabilities);
    legacy.resize(legacy.size() - capabilities.bytes().size());
    legacy[8] = 31;
    Simulation from_bridges;
    REQUIRE(from_bridges.load(legacy.data(), legacy.size(), error));
    CHECK(from_bridges.state_hash() == hash);
    ByteWriter bridges;
    sim.society().save_bridges(bridges);
    legacy.resize(legacy.size() - bridges.bytes().size());
    legacy[8] = 30;
    Simulation from_towns;
    REQUIRE(from_towns.load(legacy.data(), legacy.size(), error));
    CHECK(from_towns.state_hash() == hash);
    ByteWriter towns;
    sim.society().save_towns(towns);
    legacy.resize(legacy.size() - towns.bytes().size());
    legacy[8] = 29;
    Simulation from_reach;
    REQUIRE(from_reach.load(legacy.data(), legacy.size(), error));
    CHECK(from_reach.state_hash() == hash);
    ByteWriter reach;
    sim.society().save_reach(reach);
    legacy.resize(legacy.size() - reach.bytes().size());
    legacy[8] = 28;
    Simulation from_finds;
    REQUIRE(from_finds.load(legacy.data(), legacy.size(), error));
    CHECK(from_finds.state_hash() == hash);
    ByteWriter finds;
    sim.society().save_finds(finds);
    legacy.resize(legacy.size() - finds.bytes().size());
    legacy[8] = 27;
    Simulation from_climate;
    REQUIRE(from_climate.load(legacy.data(), legacy.size(), error));
    CHECK(from_climate.state_hash() == hash);
    legacy[8] = 26;
    Simulation from_acumen;
    REQUIRE(from_acumen.load(legacy.data(), legacy.size(), error));
    CHECK(from_acumen.state_hash() == hash);
    ByteWriter lives;
    sim.society().save_lives(lives);
    legacy.resize(legacy.size() - lives.bytes().size());
    legacy[8] = 25;
    Simulation from_trial;
    REQUIRE(from_trial.load(legacy.data(), legacy.size(), error));
    CHECK(from_trial.state_hash() == hash);
    ByteWriter trial;
    sim.society().flame.trial.save(trial);
    legacy.resize(legacy.size() - trial.bytes().size());
    legacy[8] = 24;
    Simulation from_bowl;
    REQUIRE(from_bowl.load(legacy.data(), legacy.size(), error));
    CHECK(from_bowl.state_hash() == hash);
    ByteWriter memory;
    sim.society().shared_fire.save(memory);
    legacy.resize(legacy.size() - memory.bytes().size());
    legacy[8] = 23;
    Simulation from_fire;
    REQUIRE(from_fire.load(legacy.data(), legacy.size(), error));
    CHECK(from_fire.state_hash() == hash);
    ByteWriter fire;
    sim.society().flame.save(fire);
    legacy.resize(legacy.size() - fire.bytes().size());
    legacy[8] = 22;
    Simulation from_rain;
    REQUIRE(from_rain.load(legacy.data(), legacy.size(), error));
    CHECK(from_rain.state_hash() == hash);
    ByteWriter traces;
    sim.society().save_traces(traces);
    legacy.resize(legacy.size() - traces.bytes().size());
    legacy[8] = 21;
    Simulation from_promises;
    REQUIRE(from_promises.load(legacy.data(), legacy.size(), error));
    CHECK(from_promises.state_hash() == hash);
    ByteWriter appendix;
    sim.society().promises.save(appendix);
    legacy.resize(legacy.size() - appendix.bytes().size());
    legacy[8] = 20;
    Simulation upgraded;
    REQUIRE(upgraded.load(legacy.data(), legacy.size(), error));
    CHECK(upgraded.state_hash() == hash);

    // Version 19 predates the current ruins layout.
    std::vector<uint8_t> old = sim.save();
    const uint32_t previous = 19;
    std::memcpy(old.data() + 8, &previous, sizeof(previous));
    error.clear();
    CHECK_FALSE(sim.load(old.data(), old.size(), error));
    CHECK(error.find("older version") != std::string::npos);
    CHECK(sim.state_hash() == hash);

    // A damaged file is refused too, never half loaded.
    const std::vector<uint8_t> good = sim.save();
    for (size_t cut : {size_t(12), size_t(200), good.size() / 2, good.size() - 1}) {
        error.clear();
        CHECK_FALSE(sim.load(good.data(), cut, error));
        CHECK_FALSE(error.empty());
    }
    CHECK(sim.state_hash() == hash);
}

TEST_CASE("saves keep the history and the annual climate") {
    std::string error;
    Simulation a;
    REQUIRE(a.create(small_world(), error));
    a.apply(Command::set_speed(10));
    for (int i = 0; i < 41; ++i) a.step();
    REQUIRE(a.history().samples().size() > 5);
    const auto bytes = a.save();
    Simulation b;
    REQUIRE(b.load(bytes.data(), bytes.size(), error));
    CHECK(b.history().samples().size() == a.history().samples().size());
    CHECK(b.climate().land_swing() == a.climate().land_swing());
    CHECK(b.state_hash() == a.state_hash());
    for (int i = 0; i < 20; ++i) { a.step(); b.step(); }
    CHECK(b.state_hash() == a.state_hash());
}

TEST_CASE("a slot list reads a save's header from its first bytes") {
    std::string error;
    WorldConfig cfg = small_world(9);
    cfg.use_presets = true;
    cfg.presets.index[kAxisTilt] = preset_index(kAxisTilt, "steep");
    Simulation sim;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_speed(10));
    for (int i = 0; i < 3; ++i) sim.step();
    SaveInfo info;
    info.name = "Steep world";
    info.saved_at = "2026-12-03 18:30";
    const auto bytes = sim.save(info);
    SaveInfo got;
    REQUIRE_MESSAGE(Simulation::read_info(bytes.data(), 2048, got, error), error);
    CHECK(got.version == Simulation::kSaveVersion);
    CHECK(got.name == "Steep world");
    CHECK(got.saved_at == "2026-12-03 18:30");
    CHECK(got.time_years == sim.time_years());
    CHECK(got.summary.find("Seeded world, seed 9") == 0);
    CHECK(got.summary.find("Moderate: 1 harder choice") != std::string::npos);
    // The header doesn't change what loads.
    Simulation b;
    REQUIRE(b.load(bytes.data(), bytes.size(), error));
    CHECK(b.state_hash() == sim.state_hash());
    // Version 1 files have no header, but their clock is readable.
    const auto v1 = read_file("sim/tests/data/v1_level4.societas");
    REQUIRE_FALSE(v1.empty());
    REQUIRE(Simulation::read_info(v1.data(), 2048, got, error));
    CHECK(got.version == 1);
    CHECK(got.time_years == doctest::Approx(1.0));
    CHECK(got.summary.find("earlier version") != std::string::npos);
    // Not a save.
    const uint8_t junk[16] = {1, 2, 3};
    CHECK_FALSE(Simulation::read_info(junk, sizeof(junk), got, error));
}
