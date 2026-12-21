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

void reopen(const std::vector<uint8_t> &bytes, Simulation &into) {
    std::string error;
    REQUIRE(into.load(bytes.data(), bytes.size(), error));
}

// A save as version 49 wrote it: the same bytes without the modes' section.
std::vector<uint8_t> as_version_49(const Simulation &sim) {
    std::vector<uint8_t> bytes = sim.save();
    ByteWriter play;
    sim.society().save_play(play);
    bytes.resize(bytes.size() - play.bytes().size());
    const uint32_t v = 49;
    std::memcpy(bytes.data() + 8, &v, sizeof v);
    return bytes;
}

// The largest village, and its cell's centre.
const Group &biggest(const Simulation &sim) {
    const auto &gs = sim.society().groups;
    REQUIRE(!gs.empty());
    return *std::max_element(gs.begin(), gs.end(), [](const Group &a, const Group &b) { return a.population < b.population; });
}

}  // namespace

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
        c.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Classic)));  // not a choice to make
        c.apply(Command::choose_mode(99));
        CHECK(c.play_mode() == PlayMode::Unchosen);
    }

    SUBCASE("speeds: Sandbox runs at every speed, Chronicles at ordinary ones") {
        sb.apply(Command::set_speed(society::kLastSpeedIndex));
        ch.apply(Command::set_speed(society::kLastSpeedIndex));
        CHECK(sb.speed_index() == society::kLastSpeedIndex);
        CHECK(ch.speed_index() == modes::kChroniclesTopSpeed);
        ch.apply(Command::of(CommandType::RunToEvent));
        CHECK(ch.speed_index() == modes::kChroniclesTopSpeed);
        CHECK(ch.speed_years_per_second() == doctest::Approx(1.0));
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

TEST_CASE("modes: a game saved before the modes keeps its rules and its progress until the player chooses") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::name_species("Tavi"));
    run_years(sim, 3.0);
    mut(sim).mana = 37.0;
    mut(sim).acumen = 3;
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    Simulation old;
    reopen(as_version_49(sim), old);
    CHECK(old.play_mode() == PlayMode::Classic);
    CHECK(old.society().mana == 37.0);
    CHECK(old.society().acumen == 3);
    CHECK(old.society().rules().pays);
    CHECK_FALSE(old.society().rules().earned_jump);
    CHECK(old.speed_index() == society::kLastSpeedIndex);  // its speed is kept
    CHECK(old.society().record.size() == sim.society().record.size());
    // Choosing later works, once.
    old.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
    CHECK(old.play_mode() == PlayMode::Chronicles);
    CHECK(old.speed_index() == modes::kChroniclesTopSpeed);
    CHECK(old.society().mana == 37.0);

    // An old save from before the people were named chooses with the name.
    Simulation unnamed;
    committed(unnamed);
    Simulation old_unnamed;
    reopen(as_version_49(unnamed), old_unnamed);
    CHECK(old_unnamed.play_mode() == PlayMode::Unchosen);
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
        if (!maker || g.econ.last.made[economy::kTimber] > maker->econ.last.made[economy::kTimber]) maker = &g;
    REQUIRE(maker != nullptr);
    const int gid = maker->id;
    const double made_before = maker->econ.last.made[economy::kTimber];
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
    if (after) CHECK(after->econ.last.made[economy::kTimber] < made_before);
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
        // An intervention: a forest planted beside the biggest village.
        const Group &g = biggest(ch);
        const Vec3 at = ch.grid().center(g.cell);
        mut(ch).mana = 500.0;
        ResourcePlan plan = ch.plan_resource(static_cast<int>(ResourceKind::Forest), -1, true, at, 0);
        if (!plan.valid) plan = ch.plan_resource(static_cast<int>(ResourceKind::Forest), -1, false, at, 0);
        REQUIRE(plan.valid);
        ch.apply(Command::edit_resource(static_cast<int>(ResourceKind::Forest), -1, plan.add, at, 0));
        REQUIRE(ch.society().play.watches.size() == 1);
        const int acumen = ch.society().acumen;
        run_years(ch, 2.5);
        const Watch &w = ch.society().play.watches.front();
        INFO("watch state " << int(w.state) << ": " << w.outcome);
        REQUIRE(w.state == 1);  // held
        CHECK(ch.society().acumen == acumen + modes::kHeldAcumen);
        CHECK(ch.society().play.jump_ready());
        CHECK(jump_qualification(ch.society()).empty());
        // Taking it is the player's choice: time runs on at ordinary speed until then.
        run_years(ch, 0.5);
        CHECK(ch.society().play.jump_ready());
        ch.apply(Command::set_speed(modes::kChroniclesTopSpeed));
        const double from = ch.era_years();
        ch.apply(Command::generation_jump(true));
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
        CHECK(ch.speed_index() == society::kDefaultSpeed);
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

    SUBCASE("Sandbox: no gate, and it can be stopped") {
        Simulation sb;
        reopen(bytes, sb);
        sb.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Sandbox)));
        CHECK(can_jump(sb.society()));
        const double from = sb.era_years();
        sb.apply(Command::generation_jump(true));
        REQUIRE(sb.jumping());
        for (int i = 0; i < 3; ++i) sb.step();  // a tick is a year at the top speed: three years
        sb.apply(Command::generation_jump(false));
        CHECK_FALSE(sb.jumping());
        CHECK(sb.era_years() > from + 1.0);
        CHECK(sb.era_years() < from + modes::kJumpYears);
        CHECK(sb.paused());
        CHECK(sb.society().play.jumps == 1);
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
    if (std::getenv("SOCIETAS_VIEW")) sim.set_view(true, sim.species().origin, 1000.0 / sim.params().radius_km);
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
        v.made = g->econ.last.made[economy::kTimber];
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
        if (!maker || g.econ.last.made[economy::kTimber] > maker->econ.last.made[economy::kTimber]) maker = &g;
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
