// Sandbox and Chronicles (sim/modes.h, sim/play.h): one world, two ways to
// play it. The rules hold where commands execute, not only in the interface.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/eon.h"
#include "societas/sim/simulation.h"
#include "societas/util/binary_io.h"

using namespace societas;

namespace {

void committed(Simulation &sim, uint64_t seed = 3) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 7;
    cfg.climate_level = 5;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
}

void run_years(Simulation &sim, double years) {
    const double end = sim.era_years() + years;
    while (sim.era_years() < end) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
    }
}

Society &mut(Simulation &sim) { return const_cast<Society &>(sim.society()); }
SocietyWorld &land_of(Simulation &sim) { return const_cast<SocietyWorld &>(sim.society_world()); }

void reopen(const std::vector<uint8_t> &bytes, Simulation &into) {
    std::string error;
    REQUIRE(into.load(bytes.data(), bytes.size(), error));
}

// The largest village, and its cell's centre.
const Group &biggest(const Simulation &sim) {
    const auto &gs = sim.society().groups;
    REQUIRE(!gs.empty());
    return *std::max_element(gs.begin(), gs.end(), [](const Group &a, const Group &b) { return a.population < b.population; });
}

}  // namespace

TEST_CASE("modes: a good that rose short of the goal is never said to have stood still") {
    using modes::short_of_goal;
    // The December 24 playtest's three (R66, R77, R79).
    CHECK(short_of_goal("grain", 10049.0, 9139.0) == "Grain rose 9.96%, just short of the 10% goal: 10,049 a year, from 9,139.");
    CHECK(short_of_goal("grain", 21734.0, 20933.0) == "Grain rose 3.8%, short of the 10% goal: 21,734 a year, from 20,933.");
    CHECK(short_of_goal("timber", 7016.0, 6681.0) == "Timber rose 5%, short of the 10% goal: 7,016 a year, from 6,681.");
    // A near miss never rounds up to the goal.
    CHECK(short_of_goal("salt", 109999.0, 100000.0) == "Salt rose 9.99%, just short of the 10% goal: 109,999 a year, from 100,000.");
    CHECK(short_of_goal("fish", 90.0, 100.0) == "Fish fell 10%: 90 a year, from 100.");
    CHECK(short_of_goal("fish", 99999.0, 100000.0) == "Fish fell less than 0.1%: 99,999 a year, from 100,000.");
    CHECK(short_of_goal("wild food", 100.2, 100.0) == "Wild food did not change: 100 a year, as when you acted.");
    CHECK(short_of_goal("fish", 0.0, 0.0) == "Fish did not change: 0 a year, as when you acted.");
    CHECK(short_of_goal("fish", 1.0, 0.0) == "Fish rose by too little to count: 1 a year, from 0.");
}

TEST_CASE("counts and their nouns agree") {
    CHECK(counted(0, "season") == "0 seasons");
    CHECK(counted(1, "season") == "1 season");
    CHECK(counted(1.4, "person-year") == "1 person-year");
    CHECK(counted(1.6, "person-year") == "2 person-years");
    CHECK(counted(1, "new community", "new communities") == "1 new community");
    CHECK(counted(1240, "new community", "new communities") == "1,240 new communities");
    CHECK(counted(1, "has", "have") == "1 has");
}

TEST_CASE("modes: both branches from the same emergence save keep their own rules, through a save") {
    Simulation first;
    committed(first);
    first.apply(Command::name_species("Tavi"));
    CHECK(first.play_mode() == PlayMode::Unchosen);
    CHECK(first.max_speed_index() == society::kLastSpeedIndex);
    const std::vector<uint8_t> emergence = first.save();

    Simulation sb, ch;
    reopen(emergence, sb);
    reopen(emergence, ch);
    sb.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Sandbox)));
    ch.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
    REQUIRE(sb.play_mode() == PlayMode::Sandbox);
    REQUIRE(ch.play_mode() == PlayMode::Chronicles);

    SUBCASE("the choice is made once") {
        ch.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Sandbox)));
        CHECK(ch.play_mode() == PlayMode::Chronicles);
        Simulation c;
        reopen(emergence, c);
        c.apply(Command::choose_mode(3));  // invalid mode
        c.apply(Command::choose_mode(99));
        CHECK(c.play_mode() == PlayMode::Unchosen);
    }

    SUBCASE("speeds: Sandbox caps at 1 year/s, Chronicles at 1 week/s") {
        sb.apply(Command::set_speed(society::kLastSpeedIndex));
        ch.apply(Command::set_speed(society::kLastSpeedIndex));
        CHECK(sb.max_speed_index() == modes::kSandboxTopSpeed);
        CHECK(sb.speed_index() == modes::kSandboxTopSpeed);
        CHECK(std::string(society::kSpeedNames[sb.speed_index()]) == "1 year/s");
        sb.apply(Command::of(CommandType::RunToEvent));
        CHECK(sb.speed_index() == modes::kSandboxTopSpeed);
        CHECK(ch.speed_index() == modes::kChroniclesTopSpeed);
        ch.apply(Command::of(CommandType::RunToEvent));
        CHECK(ch.speed_index() == modes::kChroniclesTopSpeed);
        CHECK(std::string(society::kSpeedNames[ch.speed_index()]) == "1 week/s");  // owner's decision, December 24, 2026
    }

    SUBCASE("Mana: free in Sandbox, paid and refused when short in Chronicles") {
        run_years(sb, 2.0);
        run_years(ch, 2.0);
        mut(sb).mana = 0.0;
        mut(ch).mana = 0.0;
        const Vec3 at = sb.species().origin;
        const int c0 = sb.grid().cell_at(at);
        const float h_sb = sb.elevation()[c0], h_ch = ch.elevation()[c0];
        const ShapePlan free_plan = sb.plan_shape(at, true, ground::kMinStepM);
        const ShapePlan paid_plan = ch.plan_shape(at, true, ground::kMinStepM);
        REQUIRE(free_plan.valid);
        REQUIRE(paid_plan.valid);
        CHECK(free_plan.affordable);
        CHECK_FALSE(paid_plan.affordable);
        const uint64_t ch_before = ch.state_hash();
        sb.apply(Command::shape_land(at, true, ground::kMinStepM));
        ch.apply(Command::shape_land(at, true, ground::kMinStepM));
        CHECK(sb.elevation()[c0] == doctest::Approx(h_sb + ground::kMinStepM));
        CHECK(sb.society().mana == 0.0);
        CHECK(ch.elevation()[c0] == h_ch);  // refused where it executes
        CHECK(ch.state_hash() == ch_before);
        // With the Mana, Chronicles pays for the same change.
        mut(ch).mana = paid_plan.cost + 1.0;
        ch.apply(Command::shape_land(at, true, ground::kMinStepM));
        CHECK(ch.elevation()[c0] == doctest::Approx(h_ch + ground::kMinStepM));
        CHECK(ch.society().mana == doctest::Approx(1.0));
    }

    SUBCASE("Sandbox shapes land at a geological scale; Chronicles keeps the small brush") {
        const Vec3 at = sb.species().origin;
        const ShapePlan wide = sb.plan_shape(at, true, ground::kBroadMaxStepM, ground::kBroadRings);
        const ShapePlan small = ch.plan_shape(at, true, ground::kBroadMaxStepM, ground::kBroadRings);
        REQUIRE(wide.valid);
        REQUIRE(small.valid);
        CHECK(wide.step_m == ground::kBroadMaxStepM);
        CHECK(small.step_m == ground::kMaxStepM);
        CHECK(small.cells.size() <= 7);
        CHECK(wide.cells.size() > 500);  // the ground within 31 rings, the sea floor too when raising
        MESSAGE("a 31-ring stroke moves " << wide.cells.size() << " districts: " << wide.summary);
        // Gravity: a stroke repeated never lifts rock past the height it can stand at.
        const double top = relief_limits(sb.params().radius_km).max_height_m;
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 6; ++i) sb.apply(Command::shape_land(at, true, ground::kBroadMaxStepM, ground::kBroadRings));
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        MESSAGE("six 31-ring strokes took " << secs << " s");
        float highest = -1e9f;
        for (const int32_t c : wide.cells) highest = std::max(highest, sb.elevation()[c]);
        CHECK(highest <= top + 1.0);
        // Three strokes lift the centre the 6 km Sandbox allows above Part 1's land; the rest are refused there.
        CHECK(sb.society().land_edits.size() == 3);
        // And anywhere on the planet, not only the land the people know.
        int far = -1;
        for (int c = 0; c < sb.grid().cell_count() && far < 0; ++c)
            if (!out_of_reach(ch.society(), ch.society_world(), PlayerTool::ShapeLand, sb.grid().center(c)).empty() &&
                out_of_reach(sb.society(), sb.society_world(), PlayerTool::ShapeLand, sb.grid().center(c)).empty())
                far = c;
        CHECK(far >= 0);
    }

    SUBCASE("Acumen: free in Sandbox, paid and refused when short in Chronicles") {
        mut(sb).acumen = 0;
        mut(ch).acumen = 0;
        auto c = Command::of(CommandType::Inspire);
        c.act = sb.society().groups.front().id;
        c.speed_index = 0;  // a Great Person's birth
        const uint64_t ch_before = ch.state_hash();
        sb.apply(c);
        ch.apply(c);
        CHECK(sb.society().lives.size() == 1);
        CHECK(sb.society().acumen == 0);
        CHECK(ch.society().lives.empty());
        CHECK(ch.state_hash() == ch_before);
        mut(ch).acumen = Society::cost(0);
        ch.apply(c);
        CHECK(ch.society().lives.size() == 1);
        CHECK(ch.society().acumen == 0);
    }

    SUBCASE("each branch reopens as itself") {
        run_years(sb, 1.0);
        run_years(ch, 1.0);
        Simulation sb2, ch2;
        reopen(sb.save(), sb2);
        reopen(ch.save(), ch2);
        CHECK(sb2.play_mode() == PlayMode::Sandbox);
        CHECK(ch2.play_mode() == PlayMode::Chronicles);
        CHECK(sb2.state_hash() == sb.state_hash());
        CHECK(ch2.state_hash() == ch.state_hash());
        ch2.apply(Command::set_speed(society::kLastSpeedIndex));
        CHECK(ch2.speed_index() == modes::kChroniclesTopSpeed);
        run_years(sb, 2.0);
        run_years(sb2, 2.0);
        CHECK(sb2.state_hash() == sb.state_hash());
    }
}

TEST_CASE("resources: goods are edited only in Sandbox; sources in both, Chronicles pays Mana") {
    Simulation base;
    committed(base);
    base.apply(Command::name_species("Tavi"));
    run_years(base, 20.0);
    const std::vector<uint8_t> bytes = base.save();
    Simulation sb, ch;
    reopen(bytes, sb);
    reopen(bytes, ch);
    sb.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Sandbox)));
    ch.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
    const Group &g = biggest(sb);
    const int gid = g.id;
    const Vec3 at = sb.grid().center(g.cell);

    SUBCASE("stocks") {
        const double grain = g.econ.stock[economy::kGrain];
        const ResourcePlan sp = sb.plan_resource(static_cast<int>(ResourceKind::Stock), economy::kGrain, true, at, 0, 50.0, gid);
        REQUIRE(sp.valid);
        CHECK(sp.cost == 0.0);
        sb.apply(Command::edit_resource(static_cast<int>(ResourceKind::Stock), economy::kGrain, true, at, 0, 50.0, gid));
        CHECK(sb.society().group(gid)->econ.stock[economy::kGrain] == doctest::Approx(grain + 50.0));
        const ResourcePlan cp = ch.plan_resource(static_cast<int>(ResourceKind::Stock), economy::kGrain, true, at, 0, 50.0, gid);
        CHECK_FALSE(cp.valid);
        CHECK(cp.reason.find("Chronicles") != std::string::npos);
        const uint64_t before = ch.state_hash();
        const size_t log = ch.command_log().size();
        ch.apply(Command::edit_resource(static_cast<int>(ResourceKind::Stock), economy::kGrain, true, at, 0, 50.0, gid));
        CHECK(ch.state_hash() == before);
        CHECK(ch.command_log().size() == log);  // refused at execution, not kept
        // Taking away in Sandbox: no lower than nothing.
        sb.apply(Command::edit_resource(static_cast<int>(ResourceKind::Stock), economy::kGrain, false, at, 0, 1e9, gid));
        CHECK(sb.society().group(gid)->econ.stock[economy::kGrain] == doctest::Approx(0.0));
    }

    SUBCASE("a forest planted: Mana in Chronicles, free in Sandbox, the land's own cover changes") {
        const int cell = sb.grid().cell_at(at);
        const double cover = ch.society_world_mut().land(cell).forest;
        const ResourcePlan cp = ch.plan_resource(static_cast<int>(ResourceKind::Forest), -1, true, at, 0);
        const ResourcePlan sp = sb.plan_resource(static_cast<int>(ResourceKind::Forest), -1, true, at, 0);
        if (cover >= 0.999) {
            CHECK_FALSE(cp.valid);
            return;
        }
        REQUIRE(cp.valid);
        REQUIRE(sp.valid);
        CHECK(cp.cost == doctest::Approx(resources::kForestCost));
        CHECK(sp.cost == 0.0);
        mut(ch).mana = cp.cost - 0.5;
        const uint64_t before = ch.state_hash();
        ch.apply(Command::edit_resource(static_cast<int>(ResourceKind::Forest), -1, true, at, 0));
        CHECK(ch.state_hash() == before);  // short of Mana: refused
        mut(ch).mana = cp.cost + 2.0;
        ch.apply(Command::edit_resource(static_cast<int>(ResourceKind::Forest), -1, true, at, 0));
        CHECK(ch.society().mana == doctest::Approx(2.0));
        CHECK(ch.society_world_mut().land(cell).forest > cover);
        CHECK(ch.society().play.edits.size() == 1);
        // No timber appears in anyone's yard: only the land changed.
        CHECK(ch.society().group(gid)->econ.stock[economy::kTimber] == doctest::Approx(sb.society().group(gid)->econ.stock[economy::kTimber]));
        // Saved and reopened, the forest is still there.
        Simulation again;
        reopen(ch.save(), again);
        CHECK(again.society_world_mut().land(cell).forest == doctest::Approx(ch.society_world_mut().land(cell).forest));
        CHECK(again.state_hash() == ch.state_hash());
    }

    SUBCASE("a deposit added is under the ground, not in a village's stores") {
        int mineral = -1;
        for (int k : {economy::kCopper, economy::kIron, economy::kSilver, economy::kGold, economy::kLead})
            if (sb.plan_resource(static_cast<int>(ResourceKind::Deposit), k, true, at, 0).valid) {
                mineral = k;
                break;
            }
        REQUIRE(mineral >= 0);
        const double held = g.econ.stock[mineral];
        const size_t finds = sb.society().finds.size();
        sb.apply(Command::edit_resource(static_cast<int>(ResourceKind::Deposit), mineral, true, at, 0));
        CHECK(sb.society().group(gid)->econ.stock[mineral] == held);
        CHECK(sb.society().finds.size() == finds);
        const ResourceSite site = sb.resource_site(at);
        bool there = false;
        for (const ResourceRow &r : site.rows)
            if (r.kind == ResourceKind::Deposit && r.good == mineral) there = r.present;
        CHECK(there);
        // And taken away again: nothing there.
        sb.apply(Command::edit_resource(static_cast<int>(ResourceKind::Deposit), mineral, false, at, 0));
        const ResourceSite after = sb.resource_site(at);
        for (const ResourceRow &r : after.rows)
            if (r.kind == ResourceKind::Deposit) CHECK_FALSE(r.present);
    }

    SUBCASE("every good has a source: soil feeds fields and herds, game feeds gathering; both come back after a save") {
        const int cell = sb.grid().cell_at(at);
        const LandYield y0 = sb.society_world_mut().land(cell);
        const double farmed0 = y0.fields + y0.floodplain + y0.herd, gathered0 = y0.forage - y0.forage_water;
        // Every good the economy trades or eats has a source the editor can change, or is held.
        for (int k = 0; k < economy::kKinds; ++k) {
            bool sourced = false;
            for (int kind = 0; kind <= kLastResourceKind && !sourced; ++kind) {
                ResourceEdit e;
                e.kind = static_cast<ResourceKind>(kind);
                for (int good = -1; good < std::max(economy::kKinds, living::kKinds) && !sourced; ++good) {
                    e.good = good;
                    sourced = natural_source(e.kind) && resource_good(e.kind, e.good) == k &&
                              (e.kind != ResourceKind::Deposit || economy::is_mineral(good)) &&
                              (e.kind != ResourceKind::Wild || (good >= 0 && good < living::kWildKinds));
                }
            }
            INFO("good " << economy::good_name(k));
            // wool: from the herds (a wild herd's flock, kept); glasswood: from the glass wood, which is not made
            // to order; wares: made in workshops from what the land gives.
            CHECK((sourced || k == economy::kWool || k == economy::kGlasswood || k == economy::kWares));
        }
        const ResourcePlan cp = ch.plan_resource(static_cast<int>(ResourceKind::Soil), -1, true, at, 0);
        const ResourcePlan sp = sb.plan_resource(static_cast<int>(ResourceKind::Soil), -1, true, at, 0);
        REQUIRE(cp.valid);
        REQUIRE(sp.valid);
        CHECK(cp.cost == doctest::Approx(resources::kSoilCost));
        CHECK(sp.cost == 0.0);
        sb.apply(Command::edit_resource(static_cast<int>(ResourceKind::Soil), -1, true, at, 0));
        const LandYield y1 = sb.society_world_mut().land(cell);
        CHECK(y1.fields + y1.floodplain + y1.herd == doctest::Approx(farmed0 * (1.0 + resources::kSoilStep)));
        CHECK(y1.forage == doctest::Approx(y0.forage));
        // Worn out twice: below where it began, as a removal must be.
        sb.apply(Command::edit_resource(static_cast<int>(ResourceKind::Soil), -1, false, at, 0));
        sb.apply(Command::edit_resource(static_cast<int>(ResourceKind::Soil), -1, false, at, 0));
        const LandYield y2 = sb.society_world_mut().land(cell);
        CHECK(y2.fields + y2.floodplain + y2.herd == doctest::Approx(farmed0 * (1.0 - resources::kSoilStep)));
        // Game: the land's gathering, not the water's catch.
        sb.apply(Command::edit_resource(static_cast<int>(ResourceKind::Game), -1, false, at, 0));
        const LandYield y3 = sb.society_world_mut().land(cell);
        CHECK(y3.forage - y3.forage_water == doctest::Approx(gathered0 * (1.0 - resources::kGameStep)));
        CHECK(y3.forage_water == doctest::Approx(y0.forage_water));
        Simulation again;
        reopen(sb.save(), again);
        const LandYield y4 = again.society_world_mut().land(cell);
        CHECK(y4.fields == doctest::Approx(y3.fields));
        CHECK(y4.forage == doctest::Approx(y3.forage));
    }

    SUBCASE("what people keep is theirs: taken or given only in Sandbox, and a wild kind taken leaves it") {
        const Group &v = *sb.society().group(gid);
        int kept = -1;
        for (int k = 0; k < living::kKinds && kept < 0; ++k)
            if ((v.tamed >> k) & 1u) kept = k;
        REQUIRE(kept >= 0);
        // Chronicles refuses, at execution too.
        const ResourcePlan cp = ch.plan_resource(static_cast<int>(ResourceKind::Kept), kept, false, at, 0);
        CHECK_FALSE(cp.valid);
        const uint64_t before = ch.state_hash();
        ch.apply(Command::edit_resource(static_cast<int>(ResourceKind::Kept), kept, false, at, 0));
        CHECK(ch.state_hash() == before);
        // Sandbox: the wild stands go first, and the village still keeps its own.
        if (sb.plan_resource(static_cast<int>(ResourceKind::Wild), kept, false, at, 0).valid) {
            sb.apply(Command::edit_resource(static_cast<int>(ResourceKind::Wild), kept, false, at, 0));
            CHECK(((sb.society().group(gid)->tamed >> kept) & 1u) == 1u);
        }
        const ResourcePlan sp = sb.plan_resource(static_cast<int>(ResourceKind::Kept), kept, false, at, 0);
        REQUIRE(sp.valid);
        CHECK(sp.cost == 0.0);
        sb.apply(Command::edit_resource(static_cast<int>(ResourceKind::Kept), kept, false, at, 0));
        CHECK(((sb.society().group(gid)->tamed >> kept) & 1u) == 0u);
        // And given back.
        if (sb.plan_resource(static_cast<int>(ResourceKind::Kept), kept, true, at, 0).valid) {
            sb.apply(Command::edit_resource(static_cast<int>(ResourceKind::Kept), kept, true, at, 0));
            CHECK(((sb.society().group(gid)->tamed >> kept) & 1u) == 1u);
        }
        Simulation again;
        reopen(sb.save(), again);
        CHECK(again.society().group(gid)->tamed == sb.society().group(gid)->tamed);
        CHECK(again.state_hash() == sb.state_hash());
    }
}

TEST_CASE("resources: a town that loses its forest adapts through the simulation, nothing scripted") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::name_species("Tavi"));
    sim.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Sandbox)));
    run_years(sim, 40.0);
    // The village that makes the most timber.
    const Group *maker = nullptr;
    for (const Group &g : sim.society().groups)
        if (!maker || g.econ.last->made[economy::kTimber] > maker->econ.last->made[economy::kTimber]) maker = &g;
    REQUIRE(maker != nullptr);
    const int gid = maker->id;
    const double made_before = maker->econ.last->made[economy::kTimber];
    INFO("timber made the year before: " << made_before);
    REQUIRE(made_before > 0.0);
    const Vec3 at = sim.grid().center(maker->cell);
    const ResourcePlan plan = sim.plan_resource(static_cast<int>(ResourceKind::Forest), -1, false, at, 2);
    REQUIRE(plan.valid);
    CHECK(plan.cost == 0.0);
    CHECK_FALSE(plan.affected.empty());
    bool names_maker = false;
    for (const auto &a : plan.affected) names_maker = names_maker || a.group == gid;
    CHECK(names_maker);
    sim.apply(Command::edit_resource(static_cast<int>(ResourceKind::Forest), -1, false, at, 2));
    for (int c : plan.cells) CHECK(sim.society_world_mut().land(c).forest == doctest::Approx(0.0));
    run_years(sim, 3.0);
    const Group *after = sim.society().group(gid);
    if (after) CHECK(after->econ.last->made[economy::kTimber] < made_before);
    // The editor's change is part of the record, traced to the player.
    bool told = false;
    for (const RecordEntry &e : sim.society().record) told = told || (e.kind == RecordKind::Intervention && e.title.find("orest") != std::string::npos);
    CHECK(told);
}

TEST_CASE("the generation's jump: earned in Chronicles, free in Sandbox, 30 real years, then ordinary time") {
    Simulation base;
    committed(base);
    base.apply(Command::name_species("Tavi"));
    run_years(base, 6.0);
    const std::vector<uint8_t> bytes = base.save();

    SUBCASE("Chronicles") {
        Simulation ch;
        reopen(bytes, ch);
        ch.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
        std::string why;
        CHECK_FALSE(can_jump(ch.society(), &why));
        CHECK_FALSE(jump_qualification(ch.society()).empty());
        const uint64_t before = ch.state_hash();
        ch.apply(Command::generation_jump(true));
        CHECK_FALSE(ch.jumping());
        CHECK(ch.state_hash() == before);
        mut(ch).mana = 500.0;
        const int acumen = ch.society().acumen;
        // Holding means making the difference it was made for. First, a forest taken where
        // no one lives on or beside it: nothing changes for anyone, so it earns nothing.
        const HexGrid &grid = ch.grid();
        std::vector<char> lived(static_cast<size_t>(grid.cell_count()), 0);
        for (const Group &g : ch.society().groups) {
            lived[static_cast<size_t>(g.cell)] = 1;
            for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e) lived[static_cast<size_t>(grid.neighbor(e))] = 1;
        }
        int idle = -1;
        for (int c = 0; c < grid.cell_count() && idle < 0; ++c) {
            if (lived[static_cast<size_t>(c)]) continue;
            bool beside = false;
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) beside = beside || lived[static_cast<size_t>(grid.neighbor(e))];
            if (!beside && ch.plan_resource(static_cast<int>(ResourceKind::Forest), -1, false, grid.center(c), 0).valid) idle = c;
        }
        const Group *maker = nullptr;
        for (const Group &g : ch.society().groups)
            if (ch.plan_resource(static_cast<int>(ResourceKind::Forest), -1, false, grid.center(g.cell), 0).valid &&
                (!maker || g.econ.last->made[economy::kTimber] > maker->econ.last->made[economy::kTimber]))
                maker = &g;
        REQUIRE(idle >= 0);
        REQUIRE(maker);
        REQUIRE(maker->econ.last->made[economy::kTimber] > 10.0);
        const Vec3 idle_at = grid.center(idle), maker_at = grid.center(maker->cell);
        ch.apply(Command::edit_resource(static_cast<int>(ResourceKind::Forest), -1, false, idle_at, 0));
        REQUIRE(ch.society().play.watches.size() == 1);
        CHECK(ch.society().play.watches.front().aim == Aim::Goods);
        CHECK_FALSE(ch.society().play.watches.front().goal.empty());
        CHECK(ch.society().play.watches.front().goal.find("Starting output was 0 a year") != std::string::npos);
        run_years(ch, 2.5);
        {
            const Watch &w = ch.society().play.watches.front();
            INFO("watch state " << int(w.state) << ": " << w.outcome);
            CHECK(w.state == kNoChange);  // made no difference
            CHECK(ch.society().acumen == acumen);
            CHECK_FALSE(ch.society().play.jump_ready());
        }
        // Then the forest of the place that makes the most timber: it makes less, and lives on.
        ch.apply(Command::edit_resource(static_cast<int>(ResourceKind::Forest), -1, false, maker_at, 0));
        REQUIRE(ch.society().play.watches.size() == 2);
        run_years(ch, 2.5);
        const Watch &w = ch.society().play.watches.back();
        INFO("watch state " << int(w.state) << ": " << w.outcome);
        REQUIRE(w.state == kMet);
        CHECK(w.goal.find("Starting output was ") != std::string::npos);
        CHECK(w.goal.find(" now.") == std::string::npos);
        CHECK(ch.society().acumen == acumen + modes::kHeldAcumen);
        CHECK(ch.society().play.jump_ready());
        CHECK(jump_qualification(ch.society()).empty());
        // Taking it is the player's choice: time runs on at ordinary speed until then.
        run_years(ch, 0.5);
        CHECK(ch.society().play.jump_ready());
        ch.apply(Command::set_speed(modes::kChroniclesTopSpeed));
        const double from = ch.era_years();
        ch.apply(Command::generation_jump(true, 100.0));  // Chronicles always jumps 30 years
        REQUIRE(ch.jumping());
        CHECK_FALSE(ch.society().play.jump_ready());  // spent
        ch.apply(Command::set_paused(true));          // the clock is the jump's
        CHECK_FALSE(ch.paused());
        const auto t0 = std::chrono::steady_clock::now();
        int ticks = 0;
        while (ch.jumping() && ticks < 100000) {
            ch.step();
            ++ticks;
        }
        const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        MESSAGE("a 30-year jump on a seed-3 level-7 world: " << ticks << " ticks, " << wall << " s of simulation");
        CHECK_FALSE(ch.jumping());
        CHECK(ch.era_years() == doctest::Approx(from + modes::kJumpYears));
        CHECK(ch.paused());
        CHECK(ch.speed_index() == modes::kChroniclesTopSpeed);
        CHECK(ch.last_stop().cause == StopCause::JumpEnded);
        CHECK(ch.society().play.jumps == 1);
        CHECK_FALSE(ch.society().play.jump.report.empty());
        CHECK(ch.society().play.jump.report_years - ch.society().play.jump.report_from == doctest::Approx(modes::kJumpYears));
        // The next jump must be earned again.
        CHECK_FALSE(can_jump(ch.society()));
        ch.apply(Command::set_speed(society::kLastSpeedIndex));
        CHECK(ch.speed_index() == modes::kChroniclesTopSpeed);
        // The report survives a save.
        Simulation again;
        reopen(ch.save(), again);
        CHECK(again.society().play.jump.report.size() == ch.society().play.jump.report.size());
        CHECK(again.state_hash() == ch.state_hash());
    }

    SUBCASE("Sandbox: no gate, custom lengths, and it can be stopped") {
        Simulation sb;
        reopen(bytes, sb);
        sb.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Sandbox)));
        CHECK(can_jump(sb.society()));
        const double from = sb.era_years();
        sb.apply(Command::generation_jump(true, 10.0));
        REQUIRE(sb.jumping());
        int ticks = 0;
        while (sb.jumping() && ticks < 100) {
            sb.step();
            ++ticks;
        }
        CHECK_FALSE(sb.jumping());
        CHECK(sb.era_years() == doctest::Approx(from + 10.0));
        CHECK(sb.paused());
        CHECK(sb.speed_index() == modes::kSandboxTopSpeed);
        CHECK(sb.society().play.jumps == 1);
        CHECK(sb.society().play.jump.report_years - sb.society().play.jump.report_from == doctest::Approx(10.0));
        // A second jump can be stopped early and replays the same from the log.
        const double from2 = sb.era_years();
        sb.apply(Command::generation_jump(true, 30.0));
        REQUIRE(sb.jumping());
        for (int i = 0; i < 3; ++i) sb.step();  // a tick is a year at the top speed: three years
        sb.apply(Command::generation_jump(false));
        CHECK_FALSE(sb.jumping());
        CHECK(sb.era_years() > from2 + 1.0);
        CHECK(sb.era_years() < from2 + modes::kJumpYears);
        CHECK(sb.paused());
        CHECK(sb.society().play.jumps == 2);
        // A jump taken and stopped replays the same from the log.
        Simulation again;
        reopen(sb.save(), again);
        CHECK(again.state_hash() == sb.state_hash());
    }
}

// Times a 30-year jump on the save SOCIETAS_LOAD (run with --no-skip): the cost of the real
// simulation, without any rendering. With SOCIETAS_VIEW set, far regions run as aggregates
// round the homeland, as they do with the game's camera over it (Simulation::set_view).
TEST_CASE("a generation's jump on a saved world, timed (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("SOCIETAS_LOAD");
    REQUIRE(path);
    std::vector<uint8_t> bytes;
    if (FILE *fp = std::fopen(path, "rb")) {
        uint8_t buf[1 << 16];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), fp)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
        std::fclose(fp);
    }
    Simulation sim;
    std::string error;
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    std::printf("%s: loads as %s, year %.0f, %zu villages\n", path, play_mode_name(sim.play_mode()), sim.era_years(),
                sim.society().groups.size());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    if (std::getenv("SOCIETAS_VIEW")) sim.set_diagnostic_aggregate_view(sim.species().origin, 1000.0 / sim.params().radius_km);
    sim.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Sandbox)));
    const double from = sim.era_years();
    const size_t villages = sim.society().groups.size();
    sim.apply(Command::generation_jump(true));
    REQUIRE(sim.jumping());
    const auto t0 = std::chrono::steady_clock::now();
    double worst = 0.0;
    int ticks = 0;
    while (sim.jumping()) {
        const auto a = std::chrono::steady_clock::now();
        sim.step();
        worst = std::max(worst, std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count());
        ++ticks;
    }
    const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("jump: %.1f years in %d ticks, %.1f s (%.2f years/s, worst tick %.0f ms); villages %zu -> %zu; report %zu changes\n",
                sim.era_years() - from, ticks, wall, (sim.era_years() - from) / wall, worst * 1000.0, villages,
                sim.society().groups.size(), sim.society().play.jump.report.size());
    for (const JumpChange &c : sim.society().play.jump.report) std::printf("  - %s: %s\n", c.title.c_str(), c.text.c_str());
    CHECK(sim.era_years() == doctest::Approx(from + modes::kJumpYears));
    CHECK(sim.paused());
}

namespace {

struct TimberView {
    double made = 0.0, met = 0.0, bought = 0.0;
    int sellers = 0;
};

TimberView timber_of(const Society &s, int gid) {
    TimberView v;
    if (const Group *g = s.group(gid)) {
        v.made = g->econ.last->made[economy::kTimber];
        v.met = g->econ.timber_met;
    }
    for (const Route &r : s.routes)
        if (r.open && r.to == gid && r.good == economy::kTimber) {
            v.bought += r.arrived_last;
            ++v.sellers;
        }
    return v;
}

}  // namespace

// Resource edits on the save SOCIETAS_LOAD (run with --no-skip): the biggest timber maker loses
// its forest, and a big village far from it gets a bed of gold. Prints who adapted, which trade
// changed and whether the gold was found; asserts only what the edit itself must do.
TEST_CASE("resource edits on a saved world, followed (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("SOCIETAS_LOAD");
    REQUIRE(path);
    std::vector<uint8_t> bytes;
    if (FILE *fp = std::fopen(path, "rb")) {
        uint8_t buf[1 << 16];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), fp)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
        std::fclose(fp);
    }
    Simulation sim;
    std::string error;
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
    mut(sim).mana = 10000.0;
    const Group *maker = nullptr;
    for (const Group &g : sim.society().groups)
        if (!maker || g.econ.last->made[economy::kTimber] > maker->econ.last->made[economy::kTimber]) maker = &g;
    REQUIRE(maker);
    const int gid = maker->id;
    const std::string name = maker->name.empty() ? maker->place : maker->name;
    const Vec3 at = sim.grid().center(maker->cell);
    // Who sells timber now, and how much.
    std::map<int, double> sent_before;
    for (const Route &r : sim.society().routes)
        if (r.open && r.good == economy::kTimber) sent_before[r.from] += r.sent_last;
    const TimberView before = timber_of(sim.society(), gid);
    const ResourcePlan plan = sim.plan_resource(static_cast<int>(ResourceKind::Forest), -1, false, at, 0);
    REQUIRE(plan.valid);
    std::printf("Clear the forest at %s (%zu districts, %.0f Mana in Chronicles): %s\n", name.c_str(), plan.cells.size(),
                plan.cost, plan.summary.c_str());
    for (const auto &a : plan.affected) std::printf("  plan names %s: %s\n", a.place.c_str(), a.how.c_str());
    const double mana = sim.society().mana;
    sim.apply(Command::edit_resource(static_cast<int>(ResourceKind::Forest), -1, false, at, 0));
    CHECK(sim.society().mana == doctest::Approx(mana - plan.cost));
    for (int c : plan.cells) CHECK(sim.society_world_mut().land(c).forest == doctest::Approx(0.0));
    // The gold: at the biggest village at least 300 km away, where none lies.
    const Group *far = nullptr;
    for (const Group &g : sim.society().groups)
        if (sim.society_world().distance_km(g.cell, maker->cell) > 300.0 && (!far || g.population > far->population)) far = &g;
    int far_id = -1;
    std::vector<int32_t> gold_cells;
    if (far) {
        far_id = far->id;
        const Vec3 there = sim.grid().center(far->cell);
        const ResourcePlan gold = sim.plan_resource(static_cast<int>(ResourceKind::Deposit), economy::kGold, true, there, 0);
        std::printf("Lay gold at %s: %s\n", (far->name.empty() ? far->place : far->name).c_str(),
                    gold.valid ? gold.summary.c_str() : gold.reason.c_str());
        if (gold.valid) {
            gold_cells = gold.cells;
            sim.apply(Command::edit_resource(static_cast<int>(ResourceKind::Deposit), economy::kGold, true, there, 0));
        }
    }
    for (int year = 1; year <= 30; ++year) {
        run_years(sim, 1.0);
        if (year == 2 || year == 10 || year == 30) {
            const TimberView v = timber_of(sim.society(), gid);
            std::printf("year +%d at %s: timber made %.0f (was %.0f), need met %.0f%% (was %.0f%%), bought %.0f from %d sellers (was %.0f from %d)\n",
                        year, name.c_str(), v.made, before.made, 100.0 * v.met, 100.0 * before.met, v.bought, v.sellers,
                        before.bought, before.sellers);
        }
    }
    std::map<int, double> sent_after;
    for (const Route &r : sim.society().routes)
        if (r.open && r.good == economy::kTimber) sent_after[r.from] += r.sent_last;
    int shown = 0;
    for (const auto &[from, amount] : sent_after) {
        const double was = sent_before.count(from) ? sent_before[from] : 0.0;
        if (amount - was < 50.0 || shown >= 5) continue;
        const Group *g = sim.society().group(from);
        std::printf("  sells more timber: %s %.0f -> %.0f a year\n", g ? (g->name.empty() ? g->place : g->name).c_str() : "?", was, amount);
        ++shown;
    }
    bool found = false;
    for (const Society::Find &f : sim.society().finds)
        if (f.good == economy::kGold && std::find(gold_cells.begin(), gold_cells.end(), f.cell) != gold_cells.end()) found = true;
    double gold_held = 0.0;
    if (const Group *g = sim.society().group(far_id)) gold_held = g->econ.stock[economy::kGold];
    std::printf("gold after 30 years: %s; held at the village %.0f\n", found ? "found" : "not found", gold_held);
    // What the record tells of the two places (the edits and what followed from them).
    for (const RecordEntry &e : sim.society().record) {
        if (e.years < sim.era_years() - 32.0) continue;
        const bool ours = e.kind == RecordKind::Intervention || e.kind == RecordKind::Deposit ||
                          (e.has_place && (sim.society_world().distance_km(e.place, at) < 150.0 ||
                                           (far_id >= 0 && sim.society().group(far_id) &&
                                            sim.society_world().distance_km(e.place, sim.grid().center(sim.society().group(far_id)->cell)) < 150.0)) &&
                           (e.kind == RecordKind::Trade || e.title.find("old") != std::string::npos || e.title.find("imber") != std::string::npos));
        if (ours) std::printf("  record, year %.0f: %s. %s\n", e.years, e.title.c_str(), e.text.c_str());
    }
    for (const Watch &w : sim.society().play.watches) {
        const RecordEntry *e = mut(sim).entry(w.record);
        std::printf("  followed: %s -> %s (record %d %s)\n", w.what.c_str(), w.outcome.c_str(), w.record, e ? "kept" : "gone");
    }
    std::printf("record: %zu entries, from year %.0f\n", sim.society().record.size(),
                sim.society().record.size() > 1 ? sim.society().record[1].years : 0.0);
}

// Interventions judged on the save SOCIETAS_LOAD (run with --no-skip): how
// many places are in want, and what becomes of rain where they are and where
// they aren't, a forest cleared and planted, and ore laid, in Chronicles.
TEST_CASE("interventions judged by what they were for, on a saved world (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("SOCIETAS_LOAD");
    REQUIRE(path);
    std::vector<uint8_t> bytes;
    if (FILE *fp = std::fopen(path, "rb")) {
        uint8_t buf[1 << 16];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), fp)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
        std::fclose(fp);
    }
    Simulation sim;
    std::string error;
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
    mut(sim).mana = 10000.0;
    int want = 0, problem = 0, hungry = 0, short_fed = 0, outlook = 0, harvest = 0;
    const Group *wanting = nullptr, *easy = nullptr;
    for (const Group &g : sim.society().groups) {
        const ProblemStage st = group_trouble_stage(g);
        const bool p = st == ProblemStage::Warning || st == ProblemStage::Crisis, h = g.hunger > 0.02,
                   f = g.ate_recent < modes::kNeedFed, hv = g.harvest_outlook < 0.9,
                   o = std::max({g.outlook_dry, g.outlook_flood, g.outlook_cold}) >= 0.1;
        problem += p;
        hungry += h;
        short_fed += f;
        harvest += hv;
        outlook += o;
        const bool w = p || h || f || o;
        want += w;
        if (w && g.population > 200 && (!wanting || g.population > wanting->population)) wanting = &g;
        if (!w && (!easy || g.population > easy->population)) easy = &g;
    }
    std::printf("%zu places: %d in want (problem %d, hungry %d, ate <%.0f%% %d, poor harvest outlook %d, bad-year outlook %d)\n",
                sim.society().groups.size(), want, problem, hungry, modes::kNeedFed * 100.0, short_fed, harvest, outlook);
    const Group *maker = nullptr, *hamlet = nullptr;
    for (const Group &g : sim.society().groups) {
        if (!maker || g.econ.last->made[economy::kTimber] > maker->econ.last->made[economy::kTimber]) maker = &g;
        if (g.population > 100 && g.population < 600 && (!hamlet || g.econ.last->made[economy::kTimber] < hamlet->econ.last->made[economy::kTimber]))
            hamlet = &g;
    }
    // Weather where it answers the trouble: rain on the worst drought outlook, clear skies on the worst flood.
    const Group *dry = nullptr, *wet = nullptr;
    for (const Group &g : sim.society().groups) {
        if (g.population < 200) continue;
        if (g.outlook_dry > 0.05 && (!dry || g.outlook_dry > dry->outlook_dry)) dry = &g;
        if (g.outlook_flood > 0.05 && (!wet || g.outlook_flood > wet->outlook_flood)) wet = &g;
    }
    std::printf("worst drought outlook: %s %.2f; worst flood outlook: %s %.2f\n", dry ? dry->place.c_str() : "-",
                dry ? dry->outlook_dry : 0.0, wet ? wet->place.c_str() : "-", wet ? wet->outlook_flood : 0.0);
    if (dry) sim.apply(Command::rain(sim.grid().center(dry->cell)));
    if (wet) sim.apply(Command::clear_skies(sim.grid().center(wet->cell)));
    std::vector<std::pair<const char *, Vec3>> acts;
    if (wanting) acts.push_back({"rain where they are in want", sim.grid().center(wanting->cell)});
    if (easy) acts.push_back({"rain where they are not", sim.grid().center(easy->cell)});
    const Vec3 maker_at = maker ? sim.grid().center(maker->cell) : Vec3{};
    const Vec3 hamlet_at = hamlet ? sim.grid().center(hamlet->cell) : Vec3{};
    for (const auto &[what, at] : acts) {
        sim.apply(Command::rain(at));
        std::printf("%s: %zu watches\n", what, sim.society().play.watches.size());
    }
    if (maker) sim.apply(Command::edit_resource(static_cast<int>(ResourceKind::Forest), -1, false, maker_at, 0));
    if (hamlet) sim.apply(Command::edit_resource(static_cast<int>(ResourceKind::Forest), -1, true, hamlet_at, 0));
    if (hamlet) sim.apply(Command::edit_resource(static_cast<int>(ResourceKind::Deposit), economy::kCopper, true, hamlet_at, 0));
    for (const Watch &w : sim.society().play.watches)
        std::printf("  following \"%s\" at %s (aim %d, need %d): %s\n", w.what.c_str(), w.place.c_str(), static_cast<int>(w.aim),
                    w.need ? 1 : 0, w.goal.c_str());
    run_years(sim, 2.25);
    for (const Watch &w : sim.society().play.watches)
        std::printf("  two years on, \"%s\": state %d: %s\n", w.what.c_str(), w.state, w.outcome.c_str());
    std::printf("ready: %d, acumen %d\n", sim.society().play.jump_ready() ? 1 : 0, sim.society().acumen);
    run_years(sim, 13.0);
    for (const Watch &w : sim.society().play.watches)
        if (w.aim == Aim::Find) std::printf("  fifteen years on, \"%s\": state %d: %s\n", w.what.c_str(), w.state, w.outcome.c_str());
}

TEST_CASE("resources: what came of an edit stays in a full record while it is recent") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::name_species("Tavi"));
    sim.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Sandbox)));
    run_years(sim, 6.0);
    const Vec3 at = sim.grid().center(biggest(sim).cell);
    int mineral = -1;
    for (int k : {economy::kCopper, economy::kIron, economy::kSilver, economy::kGold, economy::kLead})
        if (mineral < 0 && sim.plan_resource(static_cast<int>(ResourceKind::Deposit), k, true, at, 0).valid) mineral = k;
    REQUIRE(mineral >= 0);
    sim.apply(Command::edit_resource(static_cast<int>(ResourceKind::Deposit), mineral, true, at, 0));
    REQUIRE(!sim.society().play.edits.empty());
    Society &s = mut(sim);
    const int32_t edit = s.play.edits.back().record;
    RecordEntry news;
    news.years = sim.era_years();
    news.kind = RecordKind::Deposit;
    news.title = "Found";
    news.cause_record = edit;
    const int32_t found = s.add(news).id;
    // A busy world: many more entries than the record holds, all newer.
    for (size_t i = 0; i < 2 * society::kMaxRecord; ++i) {
        RecordEntry filler;
        filler.years = sim.era_years();
        filler.kind = RecordKind::Trade;
        filler.title = "Cargo";
        s.add(filler);
    }
    CHECK(s.entry(edit) != nullptr);
    CHECK(s.entry(found) != nullptr);
    CHECK(s.record.size() <= society::kMaxRecord);
}

// How often a route's end has something said there (SOCIETAS_LOAD, --no-skip).
TEST_CASE("route ends with voices, on a saved world (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("SOCIETAS_LOAD");
    REQUIRE(path);
    std::vector<uint8_t> bytes;
    if (FILE *fp = std::fopen(path, "rb")) {
        uint8_t buf[1 << 16];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), fp)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
        std::fclose(fp);
    }
    Simulation sim;
    std::string error;
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    std::vector<const Route *> routes;
    for (const Route &r : sim.society().routes)
        if (r.open && r.arrived_last > 0.0) routes.push_back(&r);
    std::sort(routes.begin(), routes.end(), [](const Route *a, const Route *b) { return a->arrived_last > b->arrived_last; });
    int ends = 0, own = 0, any = 0, both = 0, shown = 0, traders = 0;
    for (const Route *r : routes) {
        const RouteStory st = sim.route_story(r->from, r->to);
        if (!st.valid) continue;
        ++shown;
        int with = 0;
        for (const RouteEnd *e : {&st.a, &st.b}) {
            ++ends;
            const bool from_here = std::any_of(e->said.begin(), e->said.end(), [](const auto &v) { return v.own; });
            own += from_here;
            any += !e->said.empty();
            with += !e->said.empty();
        }
        both += with == 2;
        if (shown <= 3)
            for (const RouteEnd *e : {&st.a, &st.b})
                std::printf("  %s's %s: \"%s\"\n", e->place.c_str(), e->trader.speaker.c_str(), e->trader.text.c_str());
        traders += !st.a.trader.text.empty() + !st.b.trader.text.empty();
        if (shown <= 3)
            for (const RouteEnd *e : {&st.a, &st.b})
                for (const auto &v : e->said)
                    std::printf("  %s: \"%s\" (%s%s)\n", e->place.c_str(), v.text.c_str(), v.speaker.c_str(), v.own ? "" : ", nearby");
    }
    std::printf("%d routes, %zu voices kept: %d of %d ends heard from their own place, %d with a voice at all; %d routes heard at both ends; %d ends with a trader\n",
                shown, sim.society().voices.size(), own, ends, any, both, traders);
}

TEST_CASE("weather is judged against the same seasons without it") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::name_species("Tavi"));
    sim.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
    run_years(sim, 6.0);
    mut(sim).mana = 1000.0;
    const Group &g = biggest(sim);
    sim.apply(Command::rain(sim.grid().center(g.cell)));
    REQUIRE(sim.society().play.watches.size() == 1);
    CHECK(sim.society().play.watches.front().aim == Aim::Weather);
    const int32_t record = sim.society().play.watches.front().record;
    run_years(sim, 2.5);
    const Watch &w = sim.society().play.watches.front();
    INFO("state " << int(w.state) << ", credit " << w.credit << ": " << w.outcome);
    REQUIRE(w.state != 0);
    // The watch reads the trace's own reckoning (food with the weather, less without it).
    double traced = 0.0, net = 0.0;
    bool found = false;
    for (const WeatherTrace &t : sim.society().weather_traces)
        if (t.record == record)
            for (const WeatherTrace::Change &c : t.changes) {
                net += c.local + c.downwind;
                if (c.group == w.group) {
                    traced = c.local + c.downwind;
                    found = true;
                }
            }
    if (found) CHECK(w.credit == doctest::Approx(traced));
    const bool gave = w.credit / (std::max(1.0, w.people) * 12.0) >= modes::kWeatherGain;
    CHECK(w.met() == (gave && net > 1e-9));
    CHECK(w.judged_years - w.years < 2.0);
    CHECK(w.outcome.find("without it") != std::string::npos);
}

TEST_CASE("a route's two ends each have a trader speaking of it, from its numbers") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::name_species("Tavi"));
    run_years(sim, 20.0);
    // A route between two real villages, as the trade would leave it (seed 3 trades little this early).
    std::vector<const Group *> live;
    for (const Group &g : sim.society().groups)
        if (g.population > 0.0) live.push_back(&g);
    REQUIRE(live.size() >= 2);
    Route made;
    made.id = mut(sim).next_route++;
    made.from = live[0]->id;
    made.to = live[1]->id;
    made.good = 0;
    made.open = true;
    made.since = sim.era_years() - 2.0;
    made.sent_last = 60.0;
    made.arrived_last = 50.0;
    made.delivered = 50.0 / 60.0;
    made.path = {live[0]->cell, live[1]->cell};
    made.modes = {TravelMode::Land};
    // Only the made route joins them (the history may already trade between these two).
    auto &routes = mut(sim).routes;
    routes.erase(std::remove_if(routes.begin(), routes.end(),
                                [&](const Route &old) {
                                    return (old.from == made.from && old.to == made.to) ||
                                           (old.from == made.to && old.to == made.from);
                                }),
                 routes.end());
    mut(sim).routes.push_back(made);
    const Route *r = &mut(sim).routes.back();
    const RouteStory st = sim.route_story(r->from, r->to);
    REQUIRE(st.valid);
    const RouteEnd &from = st.a.group == r->from ? st.a : st.b, &to = st.a.group == r->from ? st.b : st.a;
    REQUIRE_FALSE(from.trader.text.empty());
    REQUIRE_FALSE(to.trader.text.empty());
    // Each names the other end, and the good; the two are different people.
    CHECK(from.trader.text.find(to.place) != std::string::npos);
    CHECK(to.trader.text.find(from.place) != std::string::npos);
    CHECK(from.trader.text.find(economy::good_name(r->good)) != std::string::npos);
    CHECK(from.trader.speaker != to.trader.speaker);
    // Its losses and its youth are the route's own numbers.
    CHECK(to.trader.text.find("Of every load, 17% is lost") != std::string::npos);
    CHECK(from.trader.text.find("We lose 17%") != std::string::npos);
    CHECK(from.trader.text.find("only began") != std::string::npos);
    MESSAGE(from.place << ": " << from.trader.text << " / " << to.place << ": " << to.trader.text);
    // How the way stands, and its last load: none yet, then the season's own; closed, it says why and keeps it.
    CHECK(st.status == RouteStory::Status::Active);
    CHECK(st.load.route == -1);
    Route &way = mut(sim).routes.back();
    way.cargo_years = sim.era_years();
    way.cargo_sent = 12.0;
    way.cargo_arrived = 10.0;
    // What is said there about other things, or the same thing twice, is not said of this way.
    Voice v;
    v.group = way.from;
    v.people = live[0]->people;
    v.years = sim.era_years();
    for (const char *text : {"The river is low.", "Our grain goes far.", "Our grain goes far."}) {
        v.id = mut(sim).next_voice++;
        v.text = text;
        mut(sim).voices.push_back(v);
    }
    const RouteStory loaded = sim.route_story(way.from, way.to);
    CHECK(loaded.load.route == way.id);
    CHECK(loaded.load.sent == 12.0);
    CHECK(loaded.load.arrived == 10.0);
    const RouteEnd &giver = loaded.a.group == way.from ? loaded.a : loaded.b;
    int about = 0;
    for (const auto &said : giver.said) {
        CHECK(said.text != "The river is low.");
        about += said.text == "Our grain goes far.";
    }
    CHECK(about == 1);
    way.arrived_last = way.arrived = 0.0;
    CHECK(sim.route_story(way.from, way.to).status == RouteStory::Status::Quiet);
    way.open = false;
    way.closed_years = sim.era_years();
    way.closed_why = "war";
    const RouteStory shut = sim.route_story(way.from, way.to);
    CHECK(shut.status == RouteStory::Status::Closed);
    CHECK(shut.closed_why == "war");
    CHECK(shut.load.route == way.id);
}

TEST_CASE("Sandbox crosses the shore: the sea floor rises into land, and a coast sunk moves its people") {
    Simulation sb;
    committed(sb, 7);  // (a people with a village on the coast by its 30th year)
    sb.apply(Command::name_species("Tavi"));
    sb.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Sandbox)));
    run_years(sb, 30.0);
    const double sea = sb.society_world().sea();
    const auto dry = [&](int c) { return land_of(sb).land(c).settle; };
    const auto all_dry = [&]() {
        for (const Group &g : sb.society().groups)
            if (g.population > 0.0 && !dry(g.cell)) return false;
        return true;
    };
    REQUIRE(all_dry());

    // A lived coast, sunk: the strokes go under the sea and its people move.
    const Group *coast = nullptr;
    for (const Group &g : sb.society().groups)
        if (g.population > 0.0 && land_of(sb).land(g.cell).coast && (!coast || g.population > coast->population))
            coast = &g;
    REQUIRE(coast);
    const int32_t id = coast->id;
    const int was = coast->cell;
    const Vec3 at = sb.grid().center(was);
    // Chronicles keeps the shore: the same strokes stop above the sea.
    Simulation ch;
    reopen(sb.save(), ch);
    mut(ch).mode = PlayMode::Chronicles;
    const ShapePlan held = ch.plan_shape(at, false, ground::kBroadMaxStepM, ground::kBroadRings);
    if (held.valid)
        for (const float h : held.after_m) CHECK(h >= ground::kShoreM - 0.01);
    // Lowered until it is under the sea (a stroke at sea lowers nothing more: only raising works there).
    for (int i = 0; i < 4; ++i) sb.apply(Command::shape_land(at, false, ground::kBroadMaxStepM, 3));
    REQUIRE_FALSE(sb.society().land_edits.empty());
    CHECK(sb.elevation()[was] <= sea);
    CHECK_FALSE(land_of(sb).land(was).land);
    CHECK(all_dry());
    // Moved to dry ground, or gone into their kin's village (an emptied place goes at once).
    const Group *moved = sb.society().group(id);
    if (moved) CHECK(moved->cell != was);
    for (const Group &g : sb.society().groups) CHECK(g.population > 0.0);
    bool told = false;
    for (const RecordEntry &e : sb.society().record)
        if (e.title.find("The water took") != std::string::npos && e.cause_record == sb.society().land_edits.front().record) told = true;
    CHECK(told);
    MESSAGE("sunk: " << sb.society().land_edits.front().cells.size() << " districts; "
                     << (moved ? moved->place + ", " + std::to_string(moved->population) + " people" : std::string("joined their kin")));

    // The sea floor raised: a shallow sea a few rings off a coast becomes land.
    int shallow = -1;
    for (int c = 0; c < sb.grid().cell_count() && shallow < 0; ++c)
        if (!land_of(sb).land(c).land && sb.elevation()[c] > sea - 1500.0 && sb.elevation()[c] < sea - 200.0 &&
            out_of_reach(sb.society(), sb.society_world(), PlayerTool::ShapeLand, sb.grid().center(c)).empty())
            shallow = c;
    REQUIRE(shallow >= 0);
    CHECK_FALSE(ch.plan_shape(sb.grid().center(shallow), true, ground::kBroadMaxStepM, 4).valid);
    const ShapePlan up = sb.plan_shape(sb.grid().center(shallow), true, ground::kBroadMaxStepM, 4);
    REQUIRE(up.valid);
    CHECK(up.summary.find("from the sea") != std::string::npos);
    MESSAGE("raised: " << up.summary);
    sb.apply(Command::shape_land(sb.grid().center(shallow), true, ground::kBroadMaxStepM, 4));
    CHECK(sb.elevation()[shallow] > sea);
    CHECK(land_of(sb).land(shallow).land);

    // The world goes on, and keeps through a save.
    run_years(sb, 5.0);
    CHECK(all_dry());
    Simulation back;
    reopen(sb.save(), back);
    CHECK(back.elevation()[shallow] == sb.elevation()[shallow]);
    CHECK(back.elevation()[was] == sb.elevation()[was]);
    CHECK(land_of(back).land(shallow).land);
    CHECK(back.save() == sb.save());
}

// The shore crossed on the save SOCIETAS_LOAD (run with --no-skip), in
// Sandbox: the biggest coastal place sunk under the sea, an island raised off
// the homeland, each stroke timed, then five years run.
TEST_CASE("the shore crossed on a saved world (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("SOCIETAS_LOAD");
    REQUIRE(path);
    std::vector<uint8_t> bytes;
    if (FILE *fp = std::fopen(path, "rb")) {
        uint8_t buf[1 << 16];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), fp)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
        std::fclose(fp);
    }
    Simulation sim;
    std::string error;
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Sandbox)));
    const double sea = sim.society_world().sea();
    const auto wet = [&]() {
        int n = 0;
        for (const Group &g : sim.society().groups) n += g.population > 0.0 && !land_of(sim).land(g.cell).settle;
        return n;
    };
    const auto timed = [&](const Vec3 &at, bool raise, int rings) {
        const auto t0 = std::chrono::steady_clock::now();
        sim.apply(Command::shape_land(at, raise, ground::kBroadMaxStepM, rings));
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    };
    REQUIRE(wet() == 0);
    const Group *coast = nullptr;
    for (const Group &g : sim.society().groups)
        if (g.population > 0.0 && land_of(sim).land(g.cell).coast && (!coast || g.population > coast->population)) coast = &g;
    REQUIRE(coast);
    const int32_t id = coast->id;
    const int was = coast->cell;
    const std::string name = coast->place;
    const double people_before = sim.society().population();
    std::printf("sinking %s at district %d (%.0f people, rank %d, %zu districts)\n", name.c_str(), was, coast->population, coast->rank,
                coast->extent.size() + 1);
    const ShapePlan down = sim.plan_shape(sim.grid().center(was), false, ground::kBroadMaxStepM, 3);
    std::printf("  plan: %s\n", down.summary.c_str());
    double secs = 0.0;
    for (int i = 0; i < 4; ++i) secs += timed(sim.grid().center(was), false, 3);
    const Group *g = sim.society().group(id);
    std::printf("  4 strokes (%zu taken): %.2f s; centre %.0f m; %d places on water; %s now at %s (%.0f people)\n",
                sim.society().land_edits.size(), secs, sim.elevation()[was] - sea, wet(), name.c_str(), g ? g->place.c_str() : "joined their kin",
                g ? g->population : 0.0);
    int told = 0;
    for (const RecordEntry &e : sim.society().record)
        if (e.title.find("The water took") != std::string::npos) {
            ++told;
            if (told <= 6) std::printf("  record: %s\n", e.text.c_str());
        }
    std::printf("  %d places moved or lost; people %.0f -> %.0f\n", told, people_before, sim.society().population());
    CHECK(wet() == 0);
    // An island off the homeland: the nearest shallow sea to the origin.
    int shallow = -1;
    double best = 1e18;
    for (int c = 0; c < sim.grid().cell_count(); ++c)
        if (!land_of(sim).land(c).land && sim.elevation()[c] > sea - 1500.0 && sim.elevation()[c] < sea - 300.0) {
            const double km = angle_between(sim.grid().center(c), sim.species().origin);
            if (km < best) {
                best = km;
                shallow = c;
            }
        }
    REQUIRE(shallow >= 0);
    const ShapePlan up = sim.plan_shape(sim.grid().center(shallow), true, ground::kBroadMaxStepM, 6);
    std::printf("raising district %d: %s\n", shallow, up.summary.c_str());
    secs = timed(sim.grid().center(shallow), true, 6);
    std::printf("  1 stroke: %.2f s; centre %.0f m; land now: %d\n", secs, sim.elevation()[shallow] - sea,
                int(land_of(sim).land(shallow).land));
    const auto t0 = std::chrono::steady_clock::now();
    run_years(sim, 5.0);
    std::printf("five years: %.1f s; %d places on water; %zu places\n",
                std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), wet(), sim.society().groups.size());
    CHECK(wet() == 0);
    int on_new = 0;
    for (const Group &o : sim.society().groups)
        if (o.population > 0.0)
            for (size_t i = 0; i < up.cells.size(); ++i)
                if (up.cells[i] == o.cell && up.before_m[i] <= 0.0f) ++on_new;
    std::map<int32_t, int> per_cell;
    for (const Group &o : sim.society().groups)
        if (o.population > 0.0) ++per_cell[o.cell];
    int shared = 0;
    for (const auto &[c, n] : per_cell) shared += n > 1 ? n : 0;
    std::printf("  places on the risen land: %d; places sharing a district anywhere: %d\n", on_new, shared);
    Simulation back;
    const std::vector<uint8_t> saved = sim.save();
    REQUIRE(back.load(saved.data(), saved.size(), error));
    CHECK(back.save() == saved);
}

// Sprint "A decision that can be trusted": what a preview says is what is paid, made and kept.
namespace {

const ResourceKind kFoodKinds[] = {ResourceKind::Fish, ResourceKind::Game, ResourceKind::Soil};

Vec3 at_home(Simulation &sim, int group) { return sim.grid().center(sim.society().group(group)->cell); }

}  // namespace

TEST_CASE("an edit's food forecast is what the village can expect once it is made, and asking changes nothing") {
    int counted = 0, moved = 0;
    for (const double years : {0.3, 40.0}) {
        Simulation base;
        committed(base, 1);
        base.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
        run_years(base, years);
        const std::vector<uint8_t> bytes = base.save();
        const int gid = biggest(base).id;
        // As they are, with more land than hands to work it; and so many that the land is what limits them.
        for (const bool crowded : {false, true})
        for (const ResourceKind kind : kFoodKinds)
            for (const bool add : {true, false}) {
                Simulation sim;
                reopen(bytes, sim);
                mut(sim).mana = 100.0;
                if (crowded) {
                    Group *many = mut(sim).group(gid);
                    many->population = 3.0 * food_outlook(sim.society(), land_of(sim), *many).feeds;
                    if (!(many->population > 0.0)) continue;
                }
                const Vec3 at = at_home(sim, gid);
                const uint64_t before = sim.state_hash();
                const ResourcePlan p = sim.plan_resource(static_cast<int>(kind), -1, add, at, 0, 0.0, gid);
                CHECK(sim.state_hash() == before);
                if (!p.valid) continue;
                REQUIRE(p.has_food);
                const Group *g = sim.society().group(p.food_group);
                CAPTURE(p.forecast);
                if (!crowded) CHECK(p.food_before == doctest::Approx(g->food_year));
                // Asked again, the land is as it was.
                CHECK(sim.plan_resource(static_cast<int>(kind), -1, add, at, 0, 0.0, gid).food_after == p.food_after);
                sim.apply(Command::edit_resource(static_cast<int>(kind), -1, add, at, 0, 0.0, gid, p.cost, 0));
                CAPTURE(sim.edit_reply().why);
                REQUIRE(sim.edit_reply().made);
                CHECK(sim.society().group(p.food_group)->food_year == doctest::Approx(p.food_after));
                CHECK(sim.society().mana == doctest::Approx(100.0 - p.cost));
                ++counted;
                moved += std::fabs(p.food_after - p.food_before) > 0.01 ? 1 : 0;
                if (add) CHECK(p.food_after >= p.food_before - 1e-9);
            }
    }
    CHECK(counted >= 6);
    CHECK(moved >= 1);
}

TEST_CASE("an edit is charged once, at the price shown, or refused with the reason") {
    Simulation sim;
    committed(sim, 1);
    sim.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
    run_years(sim, 0.3);
    const int gid = biggest(sim).id;
    const Vec3 at = at_home(sim, gid);
    const int kind = static_cast<int>(ResourceKind::Game);
    const ResourcePlan p = sim.plan_resource(kind, -1, true, at, 0, 0.0, gid);
    REQUIRE(p.valid);
    // In their first year nothing has been counted yet: that is not the same as making none.
    CHECK(p.goal.find("No whole year has been counted") != std::string::npos);
    CHECK(p.goal.find("more than 1 unit") != std::string::npos);
    CHECK(p.caveat.find("Counting starts from nothing") != std::string::npos);
    const auto refused = [&](const Command &c, const char *why) {
        const uint64_t before = sim.state_hash();
        const size_t log = sim.command_log().size();
        sim.apply(c);
        CHECK_FALSE(sim.edit_reply().made);
        CAPTURE(sim.edit_reply().why);
        CHECK(sim.edit_reply().why.find(why) != std::string::npos);
        CHECK(sim.state_hash() == before);
        CHECK(sim.command_log().size() == log);
    };
    const Command quoted = Command::edit_resource(kind, -1, true, at, 0, 0.0, gid, p.cost, 0);
    mut(sim).mana = p.cost - 1.0;
    refused(quoted, "and you have");
    mut(sim).mana = 4.0 * p.cost;
    refused(Command::edit_resource(kind, -1, true, at, 0, 0.0, gid, p.cost - 1.0, 0), "price changed");
    sim.apply(quoted);
    REQUIRE(sim.edit_reply().made);
    CHECK(sim.society().play.edits.size() == 1);
    CHECK(sim.society().mana == doctest::Approx(3.0 * p.cost));
    refused(quoted, "already done");  // the same press, delivered twice
    // Looked at again, a second step is a new decision.
    sim.apply(Command::edit_resource(kind, -1, true, at, 0, 0.0, gid, p.cost, 1));
    CHECK(sim.edit_reply().made);
    CHECK(sim.society().mana == doctest::Approx(2.0 * p.cost));

    // The receipt: what it changed, what it cost and what they could expect then, through a save.
    Simulation again;
    reopen(sim.save(), again);
    const Society &s = again.society();
    REQUIRE(s.play.edits.size() == 2);
    const ResourceEdit &first = s.play.edits.front();
    CHECK(first.cost == doctest::Approx(p.cost));
    std::string change = p.before + " → " + p.after;
    change[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(change[0])));
    CHECK(edit_change(s, first) == change);
    CHECK(s.mana == doctest::Approx(2.0 * p.cost));
    const auto rec = std::find_if(s.record.begin(), s.record.end(), [&](const RecordEntry &e) { return e.id == first.record; });
    REQUIRE(rec != s.record.end());
    CHECK(rec->before_food_year == doctest::Approx(p.food_before));
}

TEST_CASE("rain is suggested only where its own forecast adds food, and anything else suggested does too") {
    int rain = 0, other = 0, none = 0;
    for (const uint64_t seed : {1, 3}) {
        Simulation sim;
        committed(sim, seed);
        sim.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
        for (const double years : {0.3, 30.0, 60.0}) {
            run_years(sim, years);
            for (const Group &g : sim.society().groups) {
                if (g.merged) continue;
                const uint64_t before = sim.state_hash();
                const FoodAdvice a = sim.food_advice(g.id);
                CHECK(sim.state_hash() == before);
                REQUIRE(a.valid);
                CAPTURE(a.say);
                CHECK(a.ahead == doctest::Approx(g.food_year));
                CHECK_FALSE(a.say.empty());
                double gain = 0.0;
                const ToolPreview pv = sim.preview_weather(WeatherTool::Rain, sim.grid().center(g.cell));
                for (const auto &fx : pv.effects)
                    if (fx.group == g.id) gain = fx.food_after - fx.food_before;
                CHECK(a.rain_helps == (gain >= modes::kWeatherGain));
                CHECK((a.say.find("Rain here would add about") != std::string::npos) == a.rain_helps);
                if (a.has_other) {
                    CHECK(a.other.valid);
                    CHECK(a.other.food_after - a.other.food_before >= modes::kWeatherGain);
                }
                rain += a.rain_helps;
                other += a.has_other;
                none += !a.rain_helps && !a.has_other;
            }
        }
    }
    MESSAGE("rain helps " << rain << ", another change " << other << ", neither " << none);
    CHECK(rain + other + none > 0);
    CHECK(other + none > 0);
}

// Richer land lets the hands gather more (people::kLandHandShare): a fish change adds food to a forager
// village whose hands are the limit, where before it added none.
TEST_CASE("a fish change adds food to a forager village whose hands are the limit") {
    Simulation base;
    committed(base, 1);
    base.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
    run_years(base, 40.0);
    const std::vector<uint8_t> bytes = base.save();
    const int gid = biggest(base).id;
    Simulation sim;
    reopen(bytes, sim);
    mut(sim).mana = 100.0;
    mut(sim).group(gid)->way = Way::Foraging;
    const ResourcePlan p = sim.plan_resource(static_cast<int>(ResourceKind::Fish), -1, true, at_home(sim, gid), 0, 0.0, gid);
    REQUIRE(p.valid);
    REQUIRE(p.has_food);
    CAPTURE(p.food_before);
    CAPTURE(p.food_after);
    CHECK(p.food_after > p.food_before * 1.02);
}
