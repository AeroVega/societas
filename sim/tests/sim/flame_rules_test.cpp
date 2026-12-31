// The rules of Carry the flame, the Third Path, the Spare Bowl and steered storms, on whatever history the
// machine makes. society_test.cpp follows one seed's exact history, which differs between Windows and Linux
// (docs/research-station.md), so the tests here look through several worlds for one where a rule is in play
// and check what must hold there. They name no village, season or count.
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

// Each seed under both ways the winds have run: two different histories.
struct World {
    uint64_t seed;
    int circulation;
};
std::vector<World> worlds() {
    std::vector<World> out;
    for (const uint64_t seed : {106, 8, 1, 7, 22, 3, 5, 11})
        for (const int circulation : {static_cast<int>(Climate::kLatitudeBands), static_cast<int>(Climate::kLatestCirculation)})
            out.push_back({seed, circulation});
    return out;
}

void next(Simulation &sim, int seasons = 1) {
    for (int i = 0; i < seasons; ++i) sim.apply(Command::of(CommandType::NextSeason));
}

Command torch(int id, bool pass = false) {
    auto c = Command::of(pass ? CommandType::PassFlame : CommandType::LightFlame);
    c.act = id;
    return c;
}

// A world eight years on with the first flame lit, so villages are about to send out bands.
std::unique_ptr<Simulation> lit(const World &world) {
    auto sim = std::make_unique<Simulation>();
    WorldConfig cfg;
    cfg.seed = world.seed;
    cfg.circulation = world.circulation;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim->create(cfg, error));
    sim->apply(Command::of(CommandType::Commit));
    REQUIRE(sim->locked());
    next(*sim, 32);
    REQUIRE_FALSE(sim->society().groups.empty());
    sim->apply(torch(sim->society().groups.front().id));
    REQUIRE(sim->society().flame.active());
    return sim;
}

// The first branch that may take the fire and has not yet held it for a year, else -1.
int heir(const Society &s) {
    for (const auto &b : s.flame.branches)
        if (b.carried < people::kSeasons && s.can_light(b.id, true)) return b.id;
    return -1;
}

void same_after_reload(const Simulation &sim) {
    const auto bytes = sim.save();
    Simulation copy;
    std::string error;
    REQUIRE(copy.load(bytes.data(), bytes.size(), error));
    CHECK(copy.state_hash() == sim.state_hash());
    CHECK_FALSE(copy.load(bytes.data(), bytes.size() - 1, error));
    CHECK(copy.state_hash() == sim.state_hash());
}

// The watch run out, passing the fire on whenever the rules allow (from season `wait`), or never.
void finish_watch(Simulation &sim, bool pass, int wait = 0) {
    const Flame &fire = sim.society().flame;
    for (int i = 0; i < Flame::duration && fire.active(); ++i) {
        const int id = pass && fire.elapsed >= wait ? heir(sim.society()) : -1;
        if (id >= 0) sim.apply(torch(id, true));
        next(sim);
    }
}

}  // namespace

TEST_CASE("Flame rules: a new branch stops the run, and only kin who may can take the fire") {
    int split = 0;
    for (const World &world : worlds()) {
        auto sim = lit(world);
        const Society &s = sim->society();
        const Flame &fire = s.flame;
        for (const int kind : {kInterruptCrisis, kInterruptWarning})
            sim->apply(Command::news_override(kind, static_cast<int32_t>(news::Override::Never)));
        size_t known = fire.branches.size();
        for (int stops = 0; stops < 4 && fire.active(); ++stops) {
            sim->apply(Command::run_until(static_cast<int32_t>(RunUntil::Decision)));
            for (int i = 0; i < 20000 && !sim->paused(); ++i) sim->step();
            REQUIRE(sim->paused());
            CHECK(sim->last_stop().cause == StopCause::Decision);
            const std::string &why = sim->last_stop().why;
            if (fire.branches.size() > known) {
                CHECK(why.find("new band") != std::string::npos);
                for (size_t i = known; i < fire.branches.size(); ++i) {
                    const auto &b = fire.branches[i];
                    CHECK(fire.index(b.parent) >= 0);
                    CHECK(b.born == fire.elapsed);
                    CHECK(b.carried == 0);
                }
                known = fire.branches.size();
                break;  // a split family: now the handing on
            } else if (fire.active()) {
                CHECK(why.find("passed on") != std::string::npos);
                CHECK(fire.elapsed == fire.ready);
            }
        }
        if (!fire.active() || fire.branches.size() < 2) continue;
        ++split;
        if (fire.elapsed < fire.ready) next(*sim, fire.ready - fire.elapsed);
        const int32_t bearer = fire.bearer;
        CHECK_FALSE(s.can_light(bearer, true));
        for (const auto &g : s.groups)
            if (fire.index(g.id) < 0) CHECK_FALSE(s.can_light(g.id, true));
        const int to = heir(s);
        if (to < 0) continue;
        sim->apply(torch(to, true));
        CHECK(fire.bearer == to);
        CHECK(fire.ready == fire.elapsed + people::kSeasons);
        CHECK(fire.need_for(to) == Flame::need);
        CHECK(fire.need_for(bearer) == 1.0);
        CHECK_FALSE(s.can_light(bearer, true));  // it stays four seasons
        same_after_reload(*sim);
    }
    CHECK(split > 0);
}

TEST_CASE("Flame rules: handing the fire on decides how many hold it, and the watch pays by its goals") {
    int shared_more = 0, homes = 0;
    for (const World &world : worlds()) {
        auto sim = lit(world);
        const auto start = sim->save();
        int held[2] = {0, 0};
        for (const bool pass : {false, true}) {
            Simulation path;
            std::string error;
            REQUIRE(path.load(start.data(), start.size(), error));
            const Society &s = path.society();
            const Flame &fire = s.flame;
            finish_watch(path, pass, 16);
            CHECK_FALSE(fire.active());
            REQUIRE(fire.verdict >= 0);
            CHECK(fire.fed <= fire.elapsed);
            int carried = 0;
            bool alive = false;
            for (const auto &b : fire.branches) {
                carried += b.carried;
                alive = alive || s.group(b.id) != nullptr;
            }
            CHECK(carried <= fire.elapsed);
            held[pass] = fire.shared();
            const bool kept = alive && fire.fed >= Flame::goal;
            const auto verdict = std::find_if(s.record.begin(), s.record.end(),
                                              [&](const RecordEntry &e) { return e.id == fire.verdict; });
            REQUIRE(verdict != s.record.end());
            CHECK((verdict->title.rfind("A generation fed", 0) == 0) == kept);
            CHECK((verdict->text.find("mana for sharing") != std::string::npos) == (kept && fire.shared() >= Flame::share_goal));
            CHECK((verdict->text.find("Acumen") != std::string::npos) == kept);
            const SharedFire &bowl = s.shared_fire;
            if (!bowl.homes.empty()) {
                ++homes;
                CHECK(bowl.homes.size() >= 2);
                CHECK(bowl.source == fire.verdict);
                CHECK(bowl.ends - s.season == Flame::duration);
                for (const int id : bowl.homes) {
                    REQUIRE(fire.index(id) >= 0);
                    CHECK(fire.branches[static_cast<size_t>(fire.index(id))].carried >= people::kSeasons);
                }
            }
            same_after_reload(path);
        }
        CHECK(held[0] <= 1);  // never handed on, only the first bearers hold it
        shared_more += held[1] > held[0];
    }
    CHECK(shared_more > 0);
    CHECK(homes > 0);
}

TEST_CASE("Flame rules: a shared fire's gifts go between its homes by a real route, and stop when it ends") {
    int gifted = 0;
    for (const World &world : worlds()) {
        if (gifted) break;
        auto sim = lit(world);
        finish_watch(*sim, true, 16);
        const Society &s = sim->society();
        const SharedFire &m = s.shared_fire;
        if (!m.active(s.season)) continue;
        bool first = true;
        for (int i = 0; i <= Flame::duration && m.active(s.season); ++i) {
            const int before = m.gifts;
            next(*sim);
            CHECK(m.arrived <= m.sent + 1e-9);
            if (m.gifts == before) continue;
            CHECK(m.member(m.from));
            CHECK(m.member(m.to));
            CHECK(m.from != m.to);
            if (!first) continue;
            first = false;
            ++gifted;
            CHECK(m.first_arrived > 0.0);
            CHECK(m.first_arrived <= m.first_sent);
            const auto route = std::find_if(s.routes.begin(), s.routes.end(), [&](const auto &r) { return r.id == m.route; });
            REQUIRE(route != s.routes.end());
            CHECK_FALSE(m.path.empty());
            const auto record = std::find_if(s.record.begin(), s.record.end(), [&](const auto &e) { return e.id == m.record; });
            REQUIRE(record != s.record.end());
            CHECK(record->cause_record == m.source);
            same_after_reload(*sim);
        }
        CHECK_FALSE(m.active(s.season));
        const double total = m.arrived;
        next(*sim, 12);
        CHECK(m.arrived == total);
    }
    CHECK(gifted > 0);
}

TEST_CASE("Flame rules: a Third Path is frozen when taken and judged by the meals that follow") {
    int judged = 0;
    for (const World &world : worlds()) {
        if (judged >= 2) break;
        auto sim = lit(world);
        const Society &s = sim->society();
        const Flame &fire = s.flame;
        auto challenge = Command::of(CommandType::ThirdPath);
        challenge.act = 4;
        challenge.text = "the far shore";
        challenge.brush.center = Vec3{1, 0, 0};
        sim->apply(challenge);
        CHECK(fire.trial.forecast == -1);  // no branch to compare yet
        for (int i = 0; i < 40 && fire.active() && fire.branches.size() < 2; ++i) next(*sim);
        if (!fire.active() || fire.branches.size() < 2 || fire.elapsed > Flame::duration - Flame::horizon) continue;
        for (const int invalid : {-1, Flame::horizon}) {
            auto bad = challenge;
            bad.act = invalid;
            sim->apply(bad);
            CHECK(fire.trial.forecast == -1);
        }
        const int fed = fire.fed, start = fire.elapsed, acumen = s.acumen;
        sim->apply(challenge);
        REQUIRE(fire.trial.running());
        auto again = challenge;
        again.act = 0;
        sim->apply(again);
        CHECK(fire.trial.forecast == 4);
        same_after_reload(*sim);
        while (fire.trial.running() && fire.active()) next(*sim);
        REQUIRE(fire.trial.record >= 0);
        ++judged;
        CHECK(fire.trial.score() == fire.fed - fed);
        CHECK(fire.elapsed - start <= Flame::horizon);
        CHECK(fire.trial.place == challenge.text);
        const auto result = std::find_if(s.record.begin(), s.record.end(),
                                         [&](const RecordEntry &e) { return e.id == fire.trial.record; });
        REQUIRE(result != s.record.end());
        const bool better = result->title == "A third path";
        CHECK(better == (fire.trial.score() > 4 && result->title != "No hearth remains"));
        if (fire.active()) CHECK(s.acumen == acumen + (better ? 1 : 0));
        const int32_t record = fire.trial.record;
        next(*sim);
        CHECK(fire.trial.record == record);
    }
    CHECK(judged > 0);
}

TEST_CASE("Flame rules: a turned storm costs more, lands where its preview said, and can change whose river suffers") {
    bool matters = false;
    for (const World &world : worlds()) {
        if (matters) break;
        auto sim = lit(world);
        next(*sim, 400);
        sim->apply(Command::of(CommandType::Promise));  // mana enough to turn a storm
        const Society &s = sim->society();
        for (size_t i = 0; i < s.groups.size() && i < 12 && !matters; ++i) {
            const Vec3 at = sim->grid().center(s.groups[i].cell);
            const uint64_t before = sim->state_hash();
            const ToolPreview straight = sim->preview_weather(WeatherTool::Rain, at);
            const ToolPreview left = sim->preview_weather(WeatherTool::Rain, at, -1);
            const ToolPreview right = sim->preview_weather(WeatherTool::Rain, at, 1);
            CHECK(sim->state_hash() == before);
            if (!straight.valid || !left.valid || !right.valid) continue;
            CHECK(left.cost > straight.cost);
            CHECK(angle_between(straight.downwind, left.downwind) > 0.01);
            CHECK(angle_between(left.downwind, right.downwind) > 0.01);
            for (const ToolPreview *turned : {&left, &right})
                if (turned->river_group != straight.river_group || turned->river_change != straight.river_change) matters = true;
            if (!matters) continue;
            const ToolPreview &cast = left.river_group != straight.river_group || left.river_change != straight.river_change ? left : right;
            REQUIRE(cast.affordable);
            const size_t traces = s.weather_traces.size();
            sim->apply(Command::rain(at, cast.turn));
            REQUIRE(s.weather_traces.size() == traces + 1);
            CHECK(s.weather_traces.back().turn == cast.turn);
            REQUIRE_FALSE(s.events.empty());
            CHECK(length(s.events.back().center - cast.downwind) < 1e-8);
            same_after_reload(*sim);
        }
    }
    CHECK(matters);
}
