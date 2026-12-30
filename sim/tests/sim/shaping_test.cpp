// The worldbuilder's tools in a running world (Reimagine Part One): true undo,
// saves and replays, growing volcanoes, impacts, climate influences and the
// natural endowment that goes into the Age of Life.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "doctest/doctest.h"
#include "societas/sim/region.h"
#include "societas/sim/simulation.h"
#include "societas/util/rng.h"

using namespace societas;

namespace {

constexpr int kSpeed1YearPerSecond = 4, kSpeed1My = 10;  // indexes into kSpeeds

WorldConfig world(uint64_t seed = 1, int level = 6, int circulation = Climate::kLatestCirculation) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.start_mode = StartMode::Seeded;
    cfg.use_presets = true;
    cfg.grid_level = level;
    cfg.climate_level = level - 1;
    cfg.circulation = circulation;
    return cfg;
}

void make(Simulation &sim, const WorldConfig &cfg = world()) {
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_paused(true));
}

// Runs `years` at the slow geological pace, whatever that takes.
void run(Simulation &sim, double years, int speed) {
    sim.apply(Command::set_speed(speed));
    sim.apply(Command::set_paused(false));
    const double end = sim.time_years() + years;
    for (int i = 0; i < 4000 && sim.time_years() < end; ++i) sim.step();
    sim.apply(Command::set_paused(true));
}

// The middle of the widest stretch of land (or sea).
Vec3 inland(const Simulation &sim, bool sea = false) {
    const HexGrid &g = sim.grid();
    const double level = sim.params().ocean_level_m;
    std::vector<int> depth(static_cast<size_t>(g.cell_count()), -1), queue;
    for (int c = 0; c < g.cell_count(); ++c)
        if ((sim.elevation()[c] <= level) != sea) {
            depth[c] = 0;
            queue.push_back(c);
        }
    int last = 0;
    for (size_t i = 0; i < queue.size(); ++i) {
        last = queue[i];
        for (int k = g.neighbor_begin(last); k < g.neighbor_end(last); ++k)
            if (const int n = g.neighbor(k); depth[n] < 0) {
                depth[n] = depth[last] + 1;
                queue.push_back(n);
            }
    }
    return g.center(last);
}

Command order(CommandType t, int32_t act, const Vec3 &at, double radius, double strength, double level = 0.0, double hardness = 0.0) {
    return Command::shaping(t, act, at, radius, strength, level, hardness);
}
Command stone(const Vec3 &at, double km, int kind = 0) { return order(CommandType::Impact, kind, at, km, 20.0, 45.0); }

void same_after_load(const Simulation &sim) {
    const auto bytes = sim.save();
    Simulation again;
    std::string error;
    const bool loads = again.load(bytes.data(), bytes.size(), error);
    INFO(error);
    if (!loads) std::printf("load: %s\n", error.c_str());
    REQUIRE(loads);
    CHECK(again.state_hash() == sim.state_hash());
    CHECK(again.save() == bytes);
}

double temperature(const Simulation &sim, const Vec3 &at) {
    return sim.climate().annual_land_temperature()[static_cast<size_t>(sim.climate().mapping().parent(sim.grid().cell_at(at)))];
}

}  // namespace

TEST_CASE("shaping: a sculpted hill undoes, redoes, saves and replays") {
    Simulation sim;
    make(sim);
    const Vec3 at = inland(sim);
    const double before = sim.ground_m(at);
    const auto hash = sim.craft().fine->serial();
    sim.apply(Command::of(CommandType::BeginStroke));
    for (int i = 0; i < 4; ++i) sim.apply(order(CommandType::Sculpt, 0, at, 60.0, 150.0, 0.0, 0.5));
    sim.apply(Command::of(CommandType::EndStroke));
    CHECK(sim.undo_count() == 1);
    CHECK(sim.undo_label().text == "raising the land");
    CHECK_FALSE(sim.undo_label().rewinds);
    const double raised = sim.ground_m(at);
    CHECK(raised > before + 400.0);
    same_after_load(sim);
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.ground_m(at) == doctest::Approx(before));
    CHECK(sim.craft().fine->empty());
    sim.apply(Command::of(CommandType::Redo));
    CHECK(sim.ground_m(at) == doctest::Approx(raised));
    CHECK(sim.craft().fine->serial() != hash);
    sim.step();

    // The same orders make the same world.
    Simulation twin;
    std::string error;
    REQUIRE(twin.create(world(), error));
    for (const auto &rc : sim.command_log()) {
        while (twin.tick() < rc.tick) twin.step();
        twin.apply(rc.command);
    }
    while (twin.tick() < sim.tick()) twin.step();
    CHECK(twin.state_hash() == sim.state_hash());
}

TEST_CASE("shaping: undoing an impact brings back the whole moment before it") {
    Simulation sim;
    make(sim);
    const Vec3 at = inland(sim);
    sim.apply(order(CommandType::Sculpt, 0, at, 200.0, 300.0, 0.0, 0.5));
    run(sim, 3.0, kSpeed1YearPerSecond);
    const uint64_t world_hash = sim.state_hash();
    const double years = sim.time_years(), air = sim.atmosphere().partial_bar[static_cast<size_t>(gas_index("carbon_dioxide"))];
    sim.apply(stone(at, 14.0));
    REQUIRE(sim.craft().scars.size() == 1);
    CHECK(sim.ground_m(at) < -0.0 + sim.craft().scars[0].depth_m + 5000.0);
    CHECK(sim.craft().dust_wm2 < 0.0);
    CHECK(sim.undo_label().rewinds);
    CHECK(sim.undo_label().years == years);
    run(sim, 20.0, kSpeed1YearPerSecond);
    const uint64_t later = sim.state_hash();
    CHECK(sim.time_years() > years + 19.0);
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.state_hash() == world_hash);
    CHECK(sim.time_years() == years);
    CHECK(sim.atmosphere().partial_bar[static_cast<size_t>(gas_index("carbon_dioxide"))] == air);
    CHECK(sim.craft().scars.empty());
    CHECK(sim.paused());
    CHECK(sim.undo_count() == 1);  // the hill before it can still be undone
    sim.apply(Command::of(CommandType::Redo));
    CHECK(sim.state_hash() == later);
    sim.apply(Command::of(CommandType::Undo));
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.undo_count() == 0);
    same_after_load(sim);
}

TEST_CASE("shaping: an impact leaves a crater, a dark sky that clears, and a story") {
    Simulation sim;
    make(sim);
    run(sim, 2.0, kSpeed1YearPerSecond);
    const Vec3 at = inland(sim);
    const double ground = sim.ground_m(at), mean = sim.climate().global_annual_mean_temperature();
    sim.apply(stone(at, 24.0));
    const ImpactScar scar = sim.craft().scars.at(0);
    CHECK(scar.crater_km > 150.0);
    const Vec3 e = east_at(at);
    const Vec3 ring = normalize(at + e * (0.33 * scar.crater_km / sim.params().radius_km));
    CHECK(sim.ground_m(ring) < ground - 500.0);
    const double dust = sim.craft().dust_wm2;
    CHECK(dust < -20.0);
    REQUIRE_FALSE(sim.craft().story.empty());
    CHECK(sim.craft().story.back().kind == StoryKind::Impact);
    double coldest = mean;
    sim.apply(Command::set_paused(false));
    sim.apply(Command::set_speed(kSpeed1YearPerSecond));
    const double end = sim.time_years() + 60.0;
    while (sim.time_years() < end) {
        sim.step();
        coldest = std::min(coldest, sim.climate().global_annual_mean_temperature());
    }
    CHECK(coldest < mean - 2.0);
    CHECK(sim.craft().dust_wm2 > 0.01 * dust);
    CHECK(sim.climate().global_annual_mean_temperature() > coldest + 1.0);
    // Ten million years on, it is worn but there.
    run(sim, 1.0e7, kSpeed1My);
    CHECK(sim.ground_m(ring) < sim.ground_m(normalize(at + e * (0.52 * scar.crater_km / sim.params().radius_km))) - 300.0);
    CHECK(sim.craft().scars.size() == 1);
    same_after_load(sim);
}

TEST_CASE("shaping: the winter after several great impacts at once ends within decades") {
    Simulation sim;
    make(sim);
    run(sim, 2.0, kSpeed1YearPerSecond);
    const Vec3 at = inland(sim);
    const double mean = sim.climate().global_annual_mean_temperature();
    for (int i = 0; i < 4; ++i) sim.apply(stone(normalize(at + east_at(at) * (0.35 * i)), 14.0));
    run(sim, 3.0, kSpeed1YearPerSecond);
    const double winter = sim.climate().global_annual_mean_temperature();
    run(sim, 40.0, kSpeed1YearPerSecond);
    MESSAGE("mean before " << mean << " C, 3 years after four great impacts " << winter << " C, 43 years after "
                           << sim.climate().global_annual_mean_temperature() << " C");
    CHECK(winter < mean - 3.0);
    CHECK(sim.climate().global_annual_mean_temperature() > mean - 3.0);
}

TEST_CASE("shaping: impacts at geological speed do not freeze the planet for an age") {
    // A tick here is far longer than the dust stays up: the climate must feel its average, not its first year.
    Simulation sim;
    make(sim);
    run(sim, 1.0e6, kSpeed1My);
    const Vec3 at = inland(sim);
    const double mean = sim.climate().global_annual_mean_temperature();
    for (int i = 0; i < 3; ++i) sim.apply(stone(normalize(at + east_at(at) * (0.35 * i)), 30.0));
    CHECK(sim.craft().dust_wm2 < -20.0);
    run(sim, 3.0e6, kSpeed1My);
    MESSAGE("mean before " << mean << " C, 3 My after three great impacts " << sim.climate().global_annual_mean_temperature() << " C");
    CHECK(sim.climate().global_annual_mean_temperature() > mean - 3.0);
    CHECK(sim.craft().scars.size() == 3);
}

TEST_CASE("shaping: a volcano raised at sea grows into an island and goes quiet off the plates' edges") {
    Simulation sim;
    make(sim);
    const Vec3 at = inland(sim, true);
    const double floor = sim.ground_m(at);
    REQUIRE(floor < sim.params().ocean_level_m - 500.0);
    sim.apply(order(CommandType::RaiseVolcano, 0, at, 110.0, 8000.0, 1.0e6));
    REQUIRE(sim.craft().volcanoes.size() >= 1);
    const int32_t id = sim.craft().volcanoes.back().id;
    auto mine = [&]() {
        for (const VolcanoSite &v : sim.craft().volcanoes)
            if (v.id == id) return v;
        return VolcanoSite{};
    };
    CHECK(mine().built == doctest::Approx(0.12));
    double last = sim.ground_m(at);
    CHECK(last < sim.params().ocean_level_m);
    run(sim, 3.0e5, kSpeed1My);
    same_after_load(sim);  // half grown
    CHECK(mine().built + mine().due > 0.35);
    run(sim, 1.2e6, kSpeed1My);
    CHECK(mine().built == doctest::Approx(1.0));
    CHECK(sim.ground_m(at) > sim.params().ocean_level_m);
    CHECK(std::any_of(sim.craft().story.begin(), sim.craft().story.end(), [](const StoryEntry &s) { return s.title == "An island rose from the sea"; }));
    bool fed = false;
    CHECK_FALSE(sim.volcanic_setting(at, &fed).empty());
    run(sim, 6.0e6, kSpeed1My);
    CHECK(mine().active() == fed);
}

TEST_CASE("shaping: craft_serial stays steady when nature has nothing to mutate, and advances on change") {
    Simulation sim;
    make(sim);
    sim.apply(Command::set_paused(false));
    sim.apply(Command::set_speed(kSpeed1YearPerSecond));
    sim.step();
    const uint64_t steady = sim.craft_serial();
    for (int i = 0; i < 10; ++i) sim.step();
    CHECK(sim.craft_serial() == steady);
    // An impact creates dust that decays on the next step, advancing craft_serial.
    const Vec3 at = inland(sim);
    sim.apply(stone(at, 14.0));
    const uint64_t after_add = sim.craft_serial();
    CHECK(after_add > steady);
    sim.step();
    CHECK(sim.craft_serial() > after_add);
}

TEST_CASE("shaping: the plates' own volcanoes build mountains, and older worlds keep theirs as they were") {
    Simulation sim, old;
    make(sim);
    make(old, world(1, 6, Climate::kLatitudeBands));
    run(sim, 4.0e6, kSpeed1My);
    run(old, 4.0e6, kSpeed1My);
    size_t grown = 0;
    for (const VolcanoSite &v : sim.craft().volcanoes)
        if (v.source != static_cast<int32_t>(VolcanoSource::Player) && v.built > 0.5) ++grown;
    MESSAGE("natural volcanoes: ", sim.craft().volcanoes.size(), ", grown ", grown, ", fine tiles ", sim.craft().fine->tile_count());
    CHECK(grown > 5);
    CHECK(old.craft().volcanoes.empty());
    CHECK(old.craft().fine->empty());
    CHECK(old.nature_outdated());
    CHECK_FALSE(sim.nature_outdated());
    old.apply(Command::of(CommandType::RenewNature));
    CHECK_FALSE(old.nature_outdated());
    CHECK(old.climate().circulation() == Climate::kLatestCirculation);
    same_after_load(sim);
    same_after_load(old);
}

TEST_CASE("shaping: a climate influence is felt, fades and leaves nothing behind") {
    Simulation sim, plain;
    make(sim);
    make(plain);
    const Vec3 at = inland(sim);
    sim.apply(order(CommandType::Influence, 1, at, 1500.0, 1.0, 1000.0));  // cooler, fading over a thousand years
    CHECK(sim.undo_label().text == "the influence");
    run(sim, 20.0, kSpeed1YearPerSecond);
    run(plain, 20.0, kSpeed1YearPerSecond);
    const double cooler = temperature(plain, at) - temperature(sim, at);
    MESSAGE("a full cool influence: ", cooler, " C");
    CHECK(cooler > 3.0);
    CHECK(cooler < 25.0);
    same_after_load(sim);
    run(sim, 1.0e6, kSpeed1My);
    run(plain, 1.0e6, kSpeed1My);
    CHECK(sim.craft().influences.empty());
    CHECK(temperature(sim, at) == doctest::Approx(temperature(plain, at)).epsilon(0.02));
}

TEST_CASE("shaping: water and air change within what keeps a living planet possible") {
    Simulation sim;
    make(sim);
    const double sea = sim.params().ocean_level_m;
    sim.apply(order(CommandType::PlanetWater, 0, Vec3{0, 0, 1}, 0.0, 200.0));
    CHECK(sim.params().ocean_level_m == doctest::Approx(sea + 200.0).epsilon(0.02));
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.params().ocean_level_m == sea);
    for (int i = 0; i < 12; ++i) sim.apply(order(CommandType::PlanetWater, 0, Vec3{0, 0, 1}, 0.0, -3000.0));
    CHECK_FALSE(sim.shaping_refusal().empty());
    CHECK(sim.climate().ocean_area_share() > 0.03);
    const auto co2 = static_cast<size_t>(gas_index("carbon_dioxide"));
    sim.apply(order(CommandType::Air, static_cast<int32_t>(co2), Vec3{0, 0, 1}, 0.0, 50.0));
    CHECK(sim.atmosphere().partial_bar[co2] == doctest::Approx(0.05));
    const auto n = sim.command_log().size();
    sim.apply(order(CommandType::Air, gas_index("oxygen"), Vec3{0, 0, 1}, 0.0, 0.2));  // life's to make
    CHECK(sim.command_log().size() == n);
}

TEST_CASE("shaping: the endowment is there when the people come") {
    Simulation sim;
    make(sim);
    const Vec3 at = inland(sim);
    int metal = -1;
    for (int g = 0; g < 200 && metal < 0; ++g)
        if (economy::is_mineral(g)) metal = g;
    REQUIRE(metal >= 0);
    Command deposit = order(CommandType::Endow, static_cast<int32_t>(ResourceKind::Deposit), at, 80.0, 0.0);
    deposit.speed_index = metal;
    deposit.flag = true;
    sim.apply(deposit);
    Command soil = order(CommandType::Endow, static_cast<int32_t>(ResourceKind::Soil), at, 200.0, 1.5);
    soil.flag = true;
    sim.apply(soil);
    REQUIRE(sim.craft().endowments.size() == 2);
    sim.apply(Command::of(CommandType::Undo));
    CHECK(sim.craft().endowments.size() == 1);
    sim.apply(Command::of(CommandType::Redo));
    // Food and forests are not the planet's to give before life.
    const auto n = sim.command_log().size();
    Command fish = order(CommandType::Endow, static_cast<int32_t>(ResourceKind::Fish), at, 80.0, 1.0);
    fish.flag = true;
    sim.apply(fish);
    CHECK(sim.command_log().size() == n);
    same_after_load(sim);
    sim.apply(stone(normalize(at + east_at(at) * 0.4), 9.0));
    sim.apply(Command::set_developer_mode(true));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    REQUIRE(sim.society().play.edits.size() == 2);
    const int cell = sim.grid().cell_at(at);
    SocietyWorld ground = sim.society_world();
    CHECK(ground.outcrop(cell).good == metal);
    CHECK(sim.craft().scars.size() == 1);
    CHECK_FALSE(sim.craft().fine->empty());
    const auto before = sim.command_log().size();
    sim.apply(stone(at, 9.0));  // the land is the people's now
    CHECK(sim.command_log().size() == before);
    same_after_load(sim);
}

TEST_CASE("shaping: the moon's making leaves its basin, its lava and its craters") {
    Simulation sim;
    make(sim);
    const Vec3 at = inland(sim);
    sim.apply(Command::moon_impact(at, 0.012, 60.0));
    REQUIRE(sim.fate().has_moon());
    REQUIRE(sim.craft().scars.size() == 1);
    CHECK(sim.craft().scars[0].moon);
    CHECK_FALSE(sim.craft().lava.empty());
    CHECK(sim.craft().lava[static_cast<size_t>(sim.grid().cell_at(at))] > 200);
    CHECK(sim.undo_label().rewinds);
    same_after_load(sim);
    sim.apply(Command::of(CommandType::Undo));
    CHECK_FALSE(sim.fate().has_moon());
}

// What the orders cost at the size the game plays. Run with -tc="shaping: costs*" --no-skip.
TEST_CASE("shaping: costs on the full globe" * doctest::skip(true)) {
    using Clock = std::chrono::steady_clock;
    Simulation sim;
    WorldConfig cfg = world(1, 8);
    cfg.climate_level = 6;
    make(sim, cfg);
    const Vec3 at = inland(sim);
    auto time = [&](const char *what, const Command &c) {
        const auto t0 = Clock::now();
        sim.apply(c);
        const double apply = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
        const auto t1 = Clock::now();
        sim.step();
        std::printf("%-22s apply %7.1f ms, next tick %7.1f ms\n", what, apply, std::chrono::duration<double, std::milli>(Clock::now() - t1).count());
    };
    for (int i = 0; i < 12; ++i) sim.step();
    time("nothing", Command::set_paused(true));
    sim.apply(Command::of(CommandType::BeginStroke));
    time("dab 40 km", order(CommandType::Sculpt, 0, at, 40.0, 100.0));
    time("dab 40 km again", order(CommandType::Sculpt, 0, at, 40.0, 100.0));
    time("dab 1500 km", order(CommandType::Sculpt, 0, at, 1500.0, 100.0));
    time("end of stroke", Command::of(CommandType::EndStroke));
    time("impact 10 km", stone(at, 10.0));
    time("undo", Command::of(CommandType::Undo));
    time("volcano", order(CommandType::RaiseVolcano, 0, at, 90.0, 4000.0, 1.0e6));
    time("influence", order(CommandType::Influence, 1, at, 1500.0, 1.0, 1.0e6));
    time("volcanic age", Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), at));
    sim.apply(Command::set_paused(false));
    sim.apply(Command::set_speed(kSpeed1My));
    double sum = 0.0, most = 0.0;
    int over = 0;
    for (int i = 0; i < 300; ++i) {
        const auto t1 = Clock::now();
        sim.step();
        const double ms = std::chrono::duration<double, std::milli>(Clock::now() - t1).count();
        sum += ms;
        most = std::max(most, ms);
        over += ms > 33.0;
        const auto &l = sim.last_layer_times();
        if (ms > 250.0) std::printf("  tick %d: %.0f ms (climate %.0f, terrain %.0f, fate %.0f, aerosol %.0f)\n", i, ms, l.climate_ms, l.terrain_ms, l.fate_ms, l.aerosol_ms);
    }
    std::printf("300 ticks at 1 My/s: mean %.1f ms, worst %.1f ms, %d over 33 ms; %zu volcanoes, %zu tiles, %zu MB saved\n", sum / 300, most, over,
                sim.craft().volcanoes.size(), sim.craft().fine->tile_count(), sim.save().size() / 1000000);
}

// Where a geological tick's time goes, with and without the new geology. -tc="shaping: geological pace*" --no-skip.
TEST_CASE("shaping: geological pace" * doctest::skip(true)) {
    using Clock = std::chrono::steady_clock;
    for (int circulation : {Climate::kLatitudeBands, Climate::kLatestCirculation}) {
        Simulation sim;
        WorldConfig cfg = world(1, 8, circulation);
        cfg.climate_level = 6;
        make(sim, cfg);
        for (int i = 0; i < 12; ++i) sim.step();
        sim.apply(Command::set_paused(false));
        sim.apply(Command::set_speed(kSpeed1My));
        std::vector<double> all;
        Simulation::LayerTimes sum{};
        for (int i = 0; i < 240; ++i) {
            const auto t = Clock::now();
            sim.step();
            all.push_back(std::chrono::duration<double, std::milli>(Clock::now() - t).count());
            sum.climate_ms += sim.last_layer_times().climate_ms;
            sum.fate_ms += sim.last_layer_times().fate_ms;
            sum.terrain_ms += sim.last_layer_times().terrain_ms;
        }
        double mean = 0.0;
        for (double v : all) mean += v / all.size();
        std::sort(all.begin(), all.end());
        std::printf("circulation %d: mean %.1f, median %.1f, 95%% %.1f, worst %.1f ms; climate %.1f, terrain %.1f, fate %.1f\n", circulation, mean,
                    all[all.size() / 2], all[all.size() * 95 / 100], all.back(), sum.climate_ms / 240, sum.terrain_ms / 240, sum.fate_ms / 240);
    }
}

TEST_CASE("shaping: a dab or a colour that changes nothing leaves no step and no new weather") {
    Simulation sim;
    make(sim);
    const Vec3 at = inland(sim);
    // Smoothing with no strength moves nothing.
    const std::vector<float> before = sim.elevation();
    const bool had = !sim.undo_label(false).text.empty();
    sim.apply(order(CommandType::Sculpt, 2, at, 40.0, 0.0));
    CHECK(sim.elevation() == before);
    CHECK(!sim.undo_label(false).text.empty() == had);
    // Ground already its own colour cannot be given it back.
    sim.apply(order(CommandType::GroundColour, 2, at, 300.0, 1.0));
    CHECK(!sim.shaping_refusal().empty());
    CHECK(!sim.undo_label(false).text.empty() == had);
    // And a dab that does work is a step as before.
    sim.apply(order(CommandType::Sculpt, 0, at, 40.0, 100.0));
    CHECK(sim.undo_label(false).text == "raising the land");
    same_after_load(sim);
}
