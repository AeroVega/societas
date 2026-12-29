// From worldbuilding to intelligent life (sprint 5): the commit and its
// locks, the story seeds, the eons' history and the first tool users.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

WorldConfig earthlike(uint64_t seed = 1, int level = 5) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = level;
    cfg.climate_level = level - 2;
    return cfg;
}

void make(Simulation &sim, const WorldConfig &cfg) {
    std::string error;
    REQUIRE(sim.create(cfg, error));
}

int oxygen() { return gas_index("oxygen"); }

const Milestone &milestone(const Simulation &sim, MilestoneKind kind) {
    for (const Milestone &m : sim.eon().milestones)
        if (m.kind == kind) return m;
    FAIL("missing milestone");
    return sim.eon().milestones.front();
}

}  // namespace

TEST_CASE("the lock list covers every planet parameter, the moon, the water and the air") {
    Simulation sim;
    make(sim, earthlike());
    const CommitPreview p = preview_commit(sim);
    std::set<std::string> ids;
    for (const LockItem &l : p.locks) {
        CHECK_FALSE(l.name.empty());
        CHECK_FALSE(l.value.empty());
        ids.insert(l.id);
    }
    for (uint32_t bit = 1; bit <= kParamAll; bit <<= 1) {
        const std::string id = lock_for_param(bit);
        CHECK_MESSAGE(!id.empty(), "parameter bit ", bit, " has no lock");
        CHECK_MESSAGE(ids.count(id) == 1, "lock ", id, " is missing from the list");
    }
    for (const char *id : {"moon", "water", "air", "star"}) CHECK(ids.count(id) == 1);
    // The land stays the player's until the first people come (sim/ages.h tool_rule).
    CHECK(ids.count("terrain") == 0);
}

TEST_CASE("story seeds each name a physical cause") {
    Simulation sim;
    make(sim, earthlike());
    const CommitPreview p = preview_commit(sim);
    CHECK(p.ready);
    REQUIRE(p.seeds.size() >= 4);
    std::set<std::string> ids;
    for (const StorySeed &s : p.seeds) {
        ids.insert(s.id);
        CHECK_FALSE(s.title.empty());
        CHECK(s.text.size() > 40);
    }
    for (const char *id : {"steady", "fertile", "barriers", "shelf"}) CHECK(ids.count(id) == 1);
    // A moon changes the steadiness seed from a pressure to an advantage.
    WorldConfig moon = earthlike();
    moon.start_moon = true;
    Simulation with_moon;
    make(with_moon, moon);
    auto steady = [](const CommitPreview &cp) {
        for (const StorySeed &s : cp.seeds)
            if (s.id == "steady") return s.advantage;
        return false;
    };
    CHECK_FALSE(steady(p));
    CHECK(steady(preview_commit(with_moon)));
}

TEST_CASE("committing locks the planet's settings, terrain and acts") {
    Simulation sim;
    make(sim, earthlike());
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.era() == Era::Intelligence);
    REQUIRE(sim.locked());
    const PlanetParams params = sim.params();
    const std::vector<float> elevation = sim.elevation();
    const int comets = sim.fate().comets;

    PlanetParams p = params;
    p.axial_tilt_deg = 40.0;
    p.orbit_ratio = 1.05;
    sim.apply(Command::set_params(p));
    BrushStroke b;
    b.center = sim.species().origin;
    b.radius_km = 800.0;
    b.strength = 2000.0;
    sim.apply(Command::of(CommandType::BeginStroke));
    sim.apply(Command::stroke(b));
    sim.apply(Command::of(CommandType::EndStroke));
    sim.apply(Command::make_act(static_cast<int32_t>(ActKind::Comet), b.center));
    sim.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), b.center));
    sim.apply(Command::of(CommandType::Undo));
    sim.apply(Command::set_developer_mode(true));
    sim.apply(Command::set_params(p));
    sim.step();
    CHECK(sim.params().axial_tilt_deg == params.axial_tilt_deg);
    CHECK(sim.params().orbit_ratio == params.orbit_ratio);
    CHECK(sim.elevation() == elevation);
    CHECK(sim.fate().comets == comets);
    CHECK(sim.fate().ages.empty());
    CHECK(sim.undo_count() == 0);
    // Committing twice changes nothing.
    const double t = sim.time_years();
    sim.apply(Command::of(CommandType::Commit));
    CHECK(sim.time_years() == t);
    // Part 2 has its own speeds, up to 30 years a second.
    sim.apply(Command::set_speed(10));
    CHECK(sim.speed_index() == society::kLastSpeedIndex);
    CHECK(sim.speed_years_per_second() == society::kSpeeds[society::kLastSpeedIndex]);
}

// Sprint 12 (owner's decision 1): the planet stays as Part 1 left it. Its sea
// level, air and climate do not move after the commit, though the seasons
// still turn, and the review's old test (one step) never reached the tenth
// tick where the sea used to follow the ice.
TEST_CASE("after the commit the planet is frozen and only the seasons turn") {
    Simulation sim;
    make(sim, earthlike(2));  // (its land lies mostly in one half, so the whole planet's mean swings)
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    const double sea = sim.params().ocean_level_m;
    CHECK(sea == sim.society().sea_level_m);
    const std::vector<double> air = sim.atmosphere().partial_bar;
    const std::vector<float> annual_t = sim.climate().annual_land_temperature();
    const std::vector<float> annual_p = sim.climate().annual_precipitation();
    const size_t samples = sim.history().samples().size();
    const FateStage stage = sim.fate_reading().stage;
    // A season a second: four ticks of a year, with the climate shown in its seasons.
    sim.apply(Command::set_speed(society::kSeasonSpeed));
    sim.apply(Command::set_paused(false));
    std::vector<float> first;
    double coldest = 1e9, warmest = -1e9;
    for (int i = 0; i < 120; ++i) {
        sim.step();
        const double t = sim.climate().global_mean_temperature();
        coldest = std::min(coldest, t);
        warmest = std::max(warmest, t);
    }
    CHECK(sim.params().ocean_level_m == sea);
    CHECK(sim.atmosphere().partial_bar == air);
    CHECK(sim.climate().annual_land_temperature() == annual_t);
    CHECK(sim.climate().annual_precipitation() == annual_p);
    CHECK(sim.history().samples().size() == samples);
    CHECK(sim.fate_reading().stage == stage);
    // The seasons turn: the planet's mean temperature swings through the year.
    MESSAGE("frozen seasons: global mean " << coldest << " to " << warmest << " C");
    CHECK(warmest - coldest > 0.5);
    // At thirty years a second the view shows the year's means.
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    for (int i = 0; i < 40; ++i) sim.step();
    CHECK(sim.params().ocean_level_m == sea);
    CHECK(sim.atmosphere().partial_bar == air);
    CHECK(sim.climate().annual_land_temperature() == annual_t);
}

// The frozen seasons are rebuilt on load from the saved base exactly as the
// commit built them: a loaded copy steps to the same state.
TEST_CASE("a frozen planet's seasons come back the same after a load") {
    Simulation sim;
    make(sim, earthlike());
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kSeasonSpeed));
    sim.apply(Command::set_paused(false));
    for (int i = 0; i < 37; ++i) sim.step();
    const std::vector<uint8_t> bytes = sim.save();
    Simulation copy;
    std::string error;
    REQUIRE(copy.load(bytes.data(), bytes.size(), error));
    CHECK(copy.state_hash() == sim.state_hash());
    for (int i = 0; i < 50; ++i) {
        sim.step();
        copy.step();
    }
    CHECK(copy.state_hash() == sim.state_hash());
    CHECK(copy.climate().ocean_temperature() == sim.climate().ocean_temperature());
    CHECK(copy.climate().precipitation() == sim.climate().precipitation());
}

// The weather's echo falls where the frozen year's prevailing wind carries
// it, whatever the speed (the live winds swung with the season and switched
// to annual means at speed).
TEST_CASE("the wind the weather tools read does not depend on the speed or the season") {
    Simulation sim;
    make(sim, earthlike());
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    const Vec3 at = sim.species().origin;
    double e0 = 0.0, n0 = 0.0;
    sim.wind_at(at, e0, n0);
    sim.apply(Command::set_paused(false));
    for (int speed : {society::kSeasonSpeed, society::kDefaultSpeed, society::kLastSpeedIndex}) {
        sim.apply(Command::set_speed(speed));
        for (int i = 0; i < 7; ++i) {
            sim.step();
            double e = 0.0, n = 0.0;
            sim.wind_at(at, e, n);
            CHECK(e == e0);
            CHECK(n == n0);
        }
    }
}

TEST_CASE("a world without a sea cannot commit") {
    WorldConfig cfg;
    cfg.seed = 2;
    cfg.start_mode = StartMode::Blank;
    cfg.grid_level = 4;
    cfg.climate_level = 2;
    cfg.params.ocean_level_m = -12000.0;  // no sea at all
    Simulation sim;
    make(sim, cfg);
    const CommitPreview p = preview_commit(sim);
    CHECK_FALSE(p.ready);
    CHECK_FALSE(p.reason.empty());
    sim.apply(Command::of(CommandType::Commit));
    CHECK(sim.era() == Era::Worldbuilding);
    CHECK_FALSE(sim.eon().committed());
}

TEST_CASE("the eons run from the world as built to the first tool users") {
    Simulation sim;
    make(sim, earthlike());
    const double t0 = sim.time_years();
    REQUIRE(sim.atmosphere().partial_bar[oxygen()] == 0.0);
    const double pressure = sim.atmosphere().total_bar();
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    const auto &ms = sim.eon().milestones;
    REQUIRE(ms.size() == 5);
    for (int k = 0; k <= kLastMilestoneKind; ++k) CHECK(static_cast<int>(ms[k].kind) == k);
    for (const Milestone &m : ms) {
        CHECK_FALSE(m.title.empty());
        CHECK_FALSE(m.where.empty());
        CHECK(m.cause.size() > 30);
        CHECK(std::fabs(length(m.place) - 1.0) < 1e-9);
    }
    CHECK(ms[0].years == t0);
    CHECK(sim.eon().commit_years == t0);
    // After first life the milestones come in order, after the commit.
    for (size_t k = 2; k < ms.size(); ++k) CHECK(ms[k].years > ms[k - 1].years);
    CHECK(ms[2].years >= t0 + eon::kMinGapYears);
    // Billions of years pass, as on Earth.
    const double span = ms.back().years - ms[1].years;
    CHECK(span > 2.5e9);
    CHECK(span < 6.0e9);
    // The clock stands at the species' arrival (its homeland's next spring,
    // within a year), paused, at a season a second.
    CHECK(sim.time_years() >= ms.back().years);
    CHECK(sim.time_years() - ms.back().years < sim.orbit().year_years());
    CHECK(sim.species().emerged_years == sim.time_years());
    CHECK(sim.paused());
    CHECK(sim.speed_index() == society::kSeasonSpeed);
    CHECK(sim.speed_years_per_second() == 0.25);
    // Life is there, where and when the film says.
    CHECK(sim.life().present());
    CHECK(sim.life().first_life_years == ms[1].years);
    // Oxygen at Earth's ratio to nitrogen, and the air a little thicker.
    const double o2 = sim.atmosphere().partial_bar[oxygen()];
    CHECK(o2 == doctest::Approx(eon::kOxygenPerNitrogen * sim.atmosphere().partial_bar[gas_index("nitrogen")]));
    CHECK(sim.atmosphere().total_bar() == doctest::Approx(pressure + o2));
    CHECK(sim.eon().pressure_after_bar == doctest::Approx(sim.atmosphere().total_bar()));
    // The air from the acts settled long ago.
    CHECK(sim.fate().ages.empty());
    CHECK(sim.fate().strikes.empty());
}

TEST_CASE("the first tool users arise on long-greened, fertile land") {
    Simulation sim;
    make(sim, earthlike(1, 7));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    const Species &sp = sim.species();
    REQUIRE(sp.present());
    CHECK(sp.emerged_years == sim.time_years());
    CHECK(sp.name.empty());
    REQUIRE(sp.origin_cell >= 0);
    CHECK(sim.elevation()[sp.origin_cell] > sim.params().ocean_level_m);
    const Climate &cl = sim.climate();
    const int coarse = cl.mapping().parent(sp.origin_cell);
    // Life reached the homeland long before the species appeared.
    CHECK(sim.eon().arrival_myr[coarse] * 1e6 < sp.emerged_years - 1.0e8);
    // The land feeds it: enough rain and warmth for real plant growth.
    const Explanation e = cl.explain(sp.origin_cell, sim.elevation(), sim.params().ocean_level_m);
    MESSAGE("homeland at ", place_text(sp.origin), ": ", e.annual_precipitation_mm, " mm, ", e.annual_temperature_c,
            " C; plain ", sp.plain_rain_mm, " mm of ", sp.grain_need_mm, " needed, ", sp.plain_where);
    CHECK(food_index(e.annual_temperature_c, e.annual_precipitation_mm) > 0.2);
    // It inherits a few circumstances, at least one of them the player's own choice.
    CHECK(sp.circumstances.size() >= 4);
    CHECK(std::any_of(sp.circumstances.begin(), sp.circumstances.end(), [](const Circumstance &c) { return c.your_choice; }));
    CHECK(std::any_of(sp.circumstances.begin(), sp.circumstances.end(), [](const Circumstance &c) { return c.id == "plain"; }));
    // The dry plain: land near the homeland, short of the grain's need in a normal year.
    REQUIRE(sp.plain_cell >= 0);
    CHECK(sim.elevation()[sp.plain_cell] > sim.params().ocean_level_m);
    CHECK(angle_between(sp.origin, sp.plain) * sim.params().radius_km <= 2.0 * eon::kPlainMaxKm + 120.0);
    CHECK(sp.plain_rain_mm < sp.grain_need_mm);
}

TEST_CASE("life spreads from where it came ashore") {
    Simulation sim;
    make(sim, earthlike(1, 6));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    const Milestone &ashore = milestone(sim, MilestoneKind::LifeAshore);
    const Milestone &oxygen_m = milestone(sim, MilestoneKind::Oxygen);
    const HexGrid &g = sim.climate().coarse();
    const auto &share = sim.climate().land_share();
    const auto &arrival = sim.eon().arrival_myr;
    REQUIRE(arrival.size() == static_cast<size_t>(g.cell_count()));
    const int landing = g.cell_at(ashore.place);
    double first_land = 1e12, last_land = 0.0, first_sea = 1e12;
    int never = 0, land = 0;
    for (int c = 0; c < g.cell_count(); ++c) {
        if (share[c] >= 0.5f) {
            ++land;
            first_land = std::min(first_land, static_cast<double>(arrival[c]));
            if (arrival[c] >= eon::kNeverMyr) ++never;
            else last_land = std::max(last_land, static_cast<double>(arrival[c]));
        } else {
            first_sea = std::min(first_sea, static_cast<double>(arrival[c]));
        }
    }
    // Ashore first at the landing site, then outward; the land greens within
    // a few hundred million years.
    CHECK(arrival[landing] == doctest::Approx(first_land).epsilon(1e-6));
    CHECK(first_land == doctest::Approx(ashore.years * 1e-6).epsilon(1e-6));
    CHECK(last_land - first_land < 800.0);
    CHECK(never == 0);
    // The landing site's land neighbours are reached after it.
    for (int e = g.neighbor_begin(landing); e < g.neighbor_end(landing); ++e)
        if (share[g.neighbor(e)] >= 0.5f) CHECK(arrival[g.neighbor(e)] >= arrival[landing]);
    // Sea life fills the seas around the time oxygen builds up.
    CHECK(first_sea * 1e6 >= sim.eon().commit_years);
    CHECK(first_sea * 1e6 <= oxygen_m.years);
    CHECK(land > 0);
}

TEST_CASE("the same world and seed give the same history") {
    Simulation a, b, c;
    make(a, earthlike(4));
    make(b, earthlike(4));
    make(c, earthlike(9));
    for (Simulation *s : {&a, &b, &c}) s->apply(Command::of(CommandType::Commit));
    REQUIRE(a.locked());
    REQUIRE(c.locked());
    CHECK(a.state_hash() == b.state_hash());
    for (size_t k = 0; k < a.eon().milestones.size(); ++k) {
        CHECK(a.eon().milestones[k].years == b.eon().milestones[k].years);
        CHECK(a.eon().milestones[k].cause == b.eon().milestones[k].cause);
    }
    CHECK(a.species().origin_cell == b.species().origin_cell);
    CHECK(a.time_years() != c.time_years());
}

TEST_CASE("the history, the species and the lock survive a save") {
    Simulation sim;
    make(sim, earthlike());
    sim.apply(Command::name_species("Too early"));  // ignored before the commit
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    CHECK(sim.species().name.empty());
    sim.apply(Command::name_species("  Hearthfolk  "));
    CHECK(sim.species().name == "Hearthfolk");
    REQUIRE_FALSE(sim.society().record.empty());
    CHECK(sim.society().record.back().kind == RecordKind::Named);
    const std::vector<uint8_t> bytes = sim.save();
    Simulation loaded;
    make(loaded, earthlike(7, 4));
    std::string error;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    CHECK(loaded.state_hash() == sim.state_hash());
    CHECK(loaded.era() == Era::Intelligence);
    CHECK(loaded.species().name == "Hearthfolk");
    CHECK(loaded.eon().milestones.size() == 5);
    CHECK(loaded.eon().arrival_myr == sim.eon().arrival_myr);
    // Still locked after the load.
    PlanetParams p = loaded.params();
    p.axial_tilt_deg += 10.0;
    loaded.apply(Command::set_params(p));
    CHECK(loaded.params().axial_tilt_deg == sim.params().axial_tilt_deg);
    // The commit replays from the command log too.
    Simulation replay;
    make(replay, earthlike());
    replay.apply(Command::of(CommandType::Commit));
    CHECK(replay.eon().milestones.back().years == sim.eon().milestones.back().years);
}

TEST_CASE("Life ashore shelters one native lineage, once, without teaching or moving the bands") {
    for (uint64_t seed : {1, 22}) {
        Simulation sim;
        make(sim, earthlike(seed));
        Command act = Command::of(CommandType::Refuge);
        sim.apply(act);
        CHECK(sim.command_log().empty());
        sim.apply(Command::of(CommandType::Commit));
        const auto offer = sim.refuge();
        REQUIRE(offer.kinds != 0);
        const auto &s = sim.society();
        const auto before = living::wild_at(s, offer.cell);
        const auto count = s.living.ranges.size();
        const auto bands = s.groups;
        CHECK((before & offer.kinds) == 0);
        act.act = 100;
        sim.apply(act);
        CHECK(sim.refuge().kinds == offer.kinds);
        act.act = 0;
        while (!(offer.kinds & living::bit(act.act))) ++act.act;
        sim.apply(act);
        CHECK(living::wild_at(s, offer.cell) == (before | living::bit(act.act)));
        REQUIRE(s.living.ranges.size() == count + 1);
        CHECK(s.living.ranges.back().native());
        REQUIRE(s.groups.size() == bands.size());
        for (size_t i = 0; i < bands.size(); ++i) {
            CHECK(s.groups[i].cell == bands[i].cell);
            CHECK(s.groups[i].tamed == bands[i].tamed);
        }
        const auto hash = sim.state_hash();
        sim.apply(act);
        CHECK(sim.state_hash() == hash);
        const auto bytes = sim.save();
        Simulation loaded;
        std::string error;
        REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
        CHECK(loaded.state_hash() == hash);
        CHECK(loaded.refuge().kinds == 0);
        CHECK(living::wild_at(loaded.society(), offer.cell) == living::wild_at(s, offer.cell));
        Simulation replay;
        make(replay, earthlike(seed));
        for (const auto &entry : sim.command_log()) replay.apply(entry.command);
        CHECK(replay.state_hash() == hash);
        Simulation untouched;
        make(untouched, earthlike(seed));
        untouched.apply(Command::of(CommandType::Commit));
        act.act = -1;
        untouched.apply(act);
        CHECK(untouched.refuge().kinds == 0);
        CHECK(untouched.society().living.ranges.size() == count);
        CHECK(living::wild_at(untouched.society(), offer.cell) == before);
    }
}

TEST_CASE("an ice age crossing leaves a wild herd on the far shore") {
    Simulation sim;
    make(sim, earthlike(26));
    sim.apply(Command::of(CommandType::Commit));
    if (sim.refuge().kinds) {
        Command decline = Command::of(CommandType::Refuge);
        decline.act = -1;
        sim.apply(decline);
    }
    REQUIRE(sim.glacial_kind() >= 0);
    const int kind = sim.glacial_kind(), destination = sim.glacial_to();
    const auto before = living::wild_at(sim.society(), destination);
    const auto count = sim.society().living.ranges.size();
    Command cross = Command::of(CommandType::Glaciation);
    cross.act = 1;
    sim.apply(cross);
    CHECK(sim.glacial_kind() == -1);
    CHECK(sim.society().living.ranges.size() == count + 1);
    CHECK(living::wild_at(sim.society(), destination) == (before | living::bit(kind)));
    const auto hash = sim.state_hash();
    sim.apply(cross);
    CHECK(sim.state_hash() == hash);
    const auto bytes = sim.save();
    Simulation loaded;
    std::string error;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    CHECK(loaded.state_hash() == hash);
    CHECK(living::wild_at(loaded.society(), destination) == living::wild_at(sim.society(), destination));
    Simulation replay;
    make(replay, earthlike(26));
    for (const auto &entry : sim.command_log()) replay.apply(entry.command);
    CHECK(replay.state_hash() == hash);
    Simulation declined;
    make(declined, earthlike(26));
    declined.apply(Command::of(CommandType::Commit));
    if (declined.refuge().kinds) {
        Command leave_refuge = Command::of(CommandType::Refuge);
        leave_refuge.act = -1;
        declined.apply(leave_refuge);
    }
    const auto unchanged = declined.society().living.ranges.size();
    cross.act = 0;
    declined.apply(cross);
    CHECK(declined.glacial_kind() == -1);
    CHECK(declined.society().living.ranges.size() == unchanged);
    CHECK(living::wild_at(declined.society(), destination) == before);
}

TEST_CASE("wide shallow seas bring oxygen sooner") {
    // The same planet with a higher sea: more of it floods into shallow shelf.
    WorldConfig low = earthlike(3);
    WorldConfig high = earthlike(3);
    Simulation a, b;
    make(a, low);
    make(b, high);
    PlanetParams p = b.params();
    b.apply(Command::set_developer_mode(true));
    p.ocean_level_m += 600.0;
    b.apply(Command::set_params(p, kParamOceanLevel));
    b.settle();
    for (Simulation *s : {&a, &b}) s->apply(Command::of(CommandType::Commit));
    REQUIRE(a.locked());
    REQUIRE(b.locked());
    auto gap = [](const Simulation &s) {
        return s.eon().milestones[2].years - s.eon().milestones[1].years;
    };
    const double sa = a.eon().shelf_share, sb = b.eon().shelf_share;
    MESSAGE("shelf: ", sa, " / ", sb, "; oxygen gap: ", gap(a) * 1e-9, " / ", gap(b) * 1e-9, " billion years");
    REQUIRE(std::fabs(sa - sb) > 0.001);
    CHECK((sa > sb) == (gap(a) < gap(b)));
    // The shelf factor sets the oxygen interval relative to the following
    // interval. Both are fitted inside the hardship survey's total span.
    auto factor = [](double s) {
        return std::clamp(std::sqrt(eon::kEarthShelfShare / std::max(s, 0.005)), 0.6, 1.6);
    };
    auto relative = [&](const Simulation &s) {
        return gap(s) / (s.eon().milestones[3].years - s.eon().milestones[2].years);
    };
    CHECK(relative(a) / relative(b) == doctest::Approx(factor(sa) / factor(sb)).epsilon(1e-6));
}

TEST_CASE("words for places, times and amounts") {
    CHECK(thousands(1240.4) == "1,240");
    CHECK(thousands(999.0) == "999");
    CHECK(thousands(1234567.0) == "1,234,567");
    CHECK(years_text(3.9e9) == "3.9 billion years");
    CHECK(years_text(4.0e9) == "4 billion years");
    CHECK(years_text(6.2e8) == "620 million years");
    CHECK(years_text(12.0) == "12 years");
    CHECK(place_text(Vec3{1.0, 0.0, 0.0}) == "0°N, 0°E");
    CHECK(place_text(normalize(Vec3{0.0, -1.0, 1.0})) == "45°N, 90°W");
    const Vec3 here = normalize(Vec3{1.0, 0.0, 0.2});
    CHECK(bearing_text(here, normalize(Vec3{1.0, 0.1, 0.2})) == "east");
    CHECK(bearing_text(here, normalize(Vec3{1.0, 0.0, 0.3})) == "north");
}

// Owner decision, Dec 7, 2026: the first tool users' homeland follows the one
// biome rule, like everything else. The old closed-canopy test (1,000 mm at
// 5 C) counted only the wetter, warmer part of the forest biomes, so a
// temperate forest at 800 mm was open land to it.
TEST_CASE("the eons' forest is the biome rule's forest, with no closed-canopy exception") {
    int differ_from_old = 0;
    for (double t = -15.0; t <= 35.0; t += 1.0) {
        for (double r = 0.0; r <= 4000.0; r += 50.0) {
            const bool by_biome = forest_biome(land_biome(t, r));
            INFO("temperature " << t << " C, rain " << r << " mm");
            CHECK(homeland_forest(t, r) == by_biome);
            if (by_biome != (r >= 1000.0 && t >= 5.0)) ++differ_from_old;
        }
    }
    CHECK(differ_from_old > 0);  // the rules differed, so this check could fail
    CHECK(homeland_forest(10.0, 800.0));  // temperate forest, open to the old test
    CHECK_FALSE(homeland_forest(10.0, 500.0));  // grassland
}


TEST_CASE("the last migration changes wild reach once before the first spring") {
    for (int change : {-1, 0, 1}) {
        Simulation sim;
        make(sim, earthlike());
        sim.apply(Command::of(CommandType::Commit));
        const int index = sim.herd_range();
        REQUIRE(index >= 0);
        Command pass = Command::of(CommandType::HerdPassage);
        pass.act = change;
        sim.apply(pass);
        CHECK(sim.herd_range() == index);
        Command decline = Command::of(CommandType::Refuge);
        decline.act = -1;
        sim.apply(decline);
        const auto &st = sim.society().living;
        const auto wild = st.wild;
        const double before = st.ranges[index].radius_km;
        sim.apply(pass);
        CHECK(sim.herd_range() == -1);
        CHECK(st.ranges[index].radius_km == doctest::Approx(before * (1.0 + change * 0.5)));
        if (change) CHECK(wild != st.wild);
        else CHECK(wild == st.wild);
        const auto hash = sim.state_hash();
        sim.apply(pass);
        CHECK(sim.state_hash() == hash);
        const auto bytes = sim.save();
        Simulation loaded;
        std::string error;
        REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
        CHECK(loaded.state_hash() == hash);
        CHECK(loaded.society().living.wild == st.wild);
    }
}
