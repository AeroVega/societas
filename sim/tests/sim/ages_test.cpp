// The age of life, a chapter at a time (sim/ages.h): a journey nobody edits ends
// in exactly the world a straight commit gives, however it was paused or saved;
// what the player shapes on the way persists and changes only what is still to
// come; and a land no people could begin on is refused, never a dead end.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/sim_runner.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

using Picks = std::vector<std::pair<int, const char *>>;
using World = std::unique_ptr<Simulation>;

WorldConfig small_world(uint64_t seed, const Picks &picks = {}) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 5;
    cfg.climate_level = 4;
    cfg.presets = PresetChoice::earth_like();
    for (const auto &p : picks) cfg.presets.index[p.first] = preset_index(p.first, p.second);
    return cfg;
}

World made(const WorldConfig &cfg) {
    World s = std::make_unique<Simulation>();
    std::string error;
    REQUIRE(s->create(cfg, error));
    s->apply(Command::set_paused(true));
    return s;
}

World again(const Simulation &sim) {
    World s = std::make_unique<Simulation>();
    std::string error;
    const auto bytes = sim.save();
    const bool ok = s->load(bytes.data(), bytes.size(), error);
    INFO(error);
    REQUIRE(ok);
    return s;
}

Command advance(const Simulation &s, bool to_the_end = false) {
    Command c = Command::of(CommandType::AdvanceAge);
    c.act = s.ages().stage;
    c.flag = to_the_end;
    return c;
}

const Chapter &standing(const Simulation &s) { return s.eon().chapters[static_cast<size_t>(s.ages().stage)]; }

int index_of(const Simulation &s, ChapterKind k) {
    for (size_t i = 0; i < s.eon().chapters.size(); ++i)
        if (s.eon().chapters[i].kind == k) return static_cast<int>(i);
    return -1;
}

void go_to(Simulation &s, ChapterKind k) {
    if (s.era() == Era::Worldbuilding) s.apply(Command::of(CommandType::BeginAges));
    REQUIRE(s.in_ages());
    while (s.in_ages() && standing(s).kind < k) s.apply(advance(s));
    REQUIRE(s.in_ages());
}

void rest(Simulation &s, int ticks = 20) {
    for (int i = 0; i < ticks; ++i) s.step();
}

Command raise(const Vec3 &at, double radius_km, double metres) {
    return Command::shaping(CommandType::Sculpt, 0, at, radius_km, metres, 0.0, 0.5);
}

}  // namespace

TEST_CASE("ages: a watched journey ends in the world a straight commit gives") {
    for (const auto &cfg : {small_world(1), small_world(3, {{kAxisOceans, "dry"}}), small_world(2, {{kAxisOrbit, "cool"}})}) {
        const World start = made(cfg);
        const World straight = again(*start);
        straight->apply(Command::of(CommandType::Commit));
        REQUIRE(straight->locked());

        World watched = again(*start);
        watched->apply(Command::of(CommandType::BeginAges));
        REQUIRE(watched->in_ages());
        const std::vector<Chapter> chapters = watched->eon().chapters;
        CHECK(chapters.front().kind == ChapterKind::World);
        CHECK(chapters.back().kind == ChapterKind::ToolUsers);
        int stops = 0;
        while (watched->in_ages()) {
            CHECK(watched->time_years() == standing(*watched).years);
            CHECK_FALSE(watched->fate().lost != 0);
            rest(*watched, 7 * stops + 3);  // however long it is looked at
            if (stops % 2 == 1) {
                const uint64_t was = watched->state_hash();
                watched = again(*watched);  // and saved and loaded on the way
                CHECK(watched->state_hash() == was);
            }
            watched->apply(advance(*watched));
            ++stops;
            REQUIRE(stops < 10);
        }
        CHECK(stops == static_cast<int>(chapters.size()) - 1);
        CHECK(watched->locked());
        CHECK(watched->state_hash() == straight->state_hash());
        // And from the middle, straight to the end.
        const World half = again(*start);
        go_to(*half, ChapterKind::Oxygen);
        half->apply(advance(*half, true));
        CHECK(half->locked());
        CHECK(half->state_hash() == straight->state_hash());
        // The two go on alike.
        for (Simulation *s : {watched.get(), straight.get()}) {
            s->apply(Command::name_species("Tuma"));
            s->apply(Command::set_paused(false));
            rest(*s, 60);
        }
        CHECK(watched->state_hash() == straight->state_hash());
    }
}

TEST_CASE("ages: the chapters stand in order, on ground that fits them") {
    for (uint64_t seed : {1, 5, 9}) {
        const World s = made(small_world(seed));
        s->apply(Command::of(CommandType::BeginAges));
        REQUIRE(s->in_ages());
        const EonHistory &h = s->eon();
        const double sea = s->params().ocean_level_m;
        const auto height = [&](const Vec3 &d) { return s->elevation()[s->grid().cell_at(d)] - sea; };
        for (size_t i = 1; i < h.chapters.size(); ++i) {
            CHECK(h.chapters[i].years >= h.chapters[i - 1].years);
            CHECK(h.chapters[i].kind > h.chapters[i - 1].kind);
            CHECK_FALSE(h.chapters[i].title.empty());
            CHECK_FALSE(h.chapters[i].cause.empty());
            CHECK(length(h.chapters[i].place) == doctest::Approx(1.0));
        }
        const Chapter &ashore = h.chapters[index_of(*s, ChapterKind::LifeAshore)];
        CHECK(height(ashore.place) > 0.0);
        CHECK(height(ashore.from) <= 0.0);
        CHECK(angle_between(ashore.place, ashore.from) * s->params().radius_km < 700.0);
        const Chapter &roots = h.chapters[index_of(*s, ChapterKind::TakesRoot)];
        CHECK(height(roots.place) > 0.0);
        CHECK(roots.years > ashore.years);
        CHECK(roots.share > 0.0);
        // Life has reached the ground the forests are seen on.
        CHECK(h.arrival_myr[s->climate().coarse().cell_at(roots.place)] * 1e6 < roots.years);
        const Chapter &air = h.chapters[index_of(*s, ChapterKind::Oxygen)];
        CHECK(height(air.place) <= 0.0);
        CHECK(height(air.place) >= -eon::kShelfDepthM);
        // The milestones are the same moments.
        CHECK(h.chapters[index_of(*s, ChapterKind::FirstLife)].years == h.milestones[1].years);
        CHECK(ashore.years == h.milestones[3].years);
        CHECK(h.chapters.back().years == h.milestones[4].years);
    }
}

// The share of all the sea that is joined to the water at or beside a cell.
double sea_beside(const Simulation &s, const Vec3 &at) {
    const HexGrid &g = s.grid();
    const auto wet = [&](int c) { return s.elevation()[c] <= s.params().ocean_level_m; };
    std::vector<uint8_t> seen(g.cell_count(), 0);
    std::vector<int> queue;
    const auto visit = [&](int c) {
        if (wet(c) && !seen[c]) seen[c] = 1, queue.push_back(c);
    };
    const int from = g.cell_at(at);
    visit(from);
    for (int k = g.neighbor_begin(from); k < g.neighbor_end(from); ++k) visit(g.neighbor(k));
    double joined = 0.0, all = 0.0;
    for (size_t q = 0; q < queue.size(); ++q) {
        joined += g.area(queue[q]);
        for (int k = g.neighbor_begin(queue[q]); k < g.neighbor_end(queue[q]); ++k) visit(g.neighbor(k));
    }
    for (int c = 0; c < g.cell_count(); ++c) all += wet(c) ? g.area(c) : 0.0;
    return all > 0.0 ? joined / all : 0.0;
}

TEST_CASE("ages: life begins on a sea it can spread from") {
    for (uint64_t seed : {1u, 2u, 3u, 7u, 22u}) {
        INFO("seed ", seed);
        World s = made(small_world(seed));
        s->apply(Command::of(CommandType::BeginAges));
        const int i = index_of(*s, ChapterKind::FirstLife);
        REQUIRE(i >= 0);
        CHECK(sea_beside(*s, s->eon().chapters[static_cast<size_t>(i)].place) >= 0.02);
    }
}

TEST_CASE("ages: report" * doctest::skip(true)) {
    const std::vector<std::pair<const char *, WorldConfig>> worlds = {
        {"earth 1", small_world(1)}, {"earth 2", small_world(2)}, {"earth 5", small_world(5)},
        {"dry", small_world(3, {{kAxisOceans, "dry"}})}, {"cold", small_world(2, {{kAxisOrbit, "cool"}})},
        {"hot", small_world(2, {{kAxisOrbit, "warm"}})}, {"water", small_world(4, {{kAxisOceans, "water_world"}})},
        {"earth 7", small_world(7)}, {"earth 11", small_world(11)}, {"earth 22", small_world(22)}, {"hot dry", small_world(6, {{kAxisOrbit, "warm"}, {kAxisOceans, "dry"}})},
        {"locked", small_world(1, {{kAxisDayLength, "locked"}})}, {"tilt", small_world(1, {{kAxisTilt, "extreme"}})}};
    for (const auto &w : worlds) {
        const World s = made(w.second);
        s->apply(Command::of(CommandType::BeginAges));
        std::cout << "== " << w.first << " T " << s->mean_temperature_c() << " moon " << s->fate().moon_mass << "\n";
        if (!s->in_ages()) {
            std::cout << "   not ready: " << preview_commit(*s).reason << "\n";
            continue;
        }
        while (s->in_ages()) {
            const Chapter &c = standing(*s);
            std::cout << "   " << chapter_id(c.kind) << " " << c.years / 1e9 << " Gy T " << s->mean_temperature_c() << " sea " << s->params().ocean_level_m
                      << " | " << c.title << " | " << c.where << " | " << c.cause << "\n";
            s->apply(advance(*s));
        }
        const Chapter &c = s->eon().chapters.back();
        std::cout << "   " << chapter_id(c.kind) << " " << c.years / 1e9 << " | " << c.title << " | " << c.where << "\n";
    }
}

// A world of the game's own size from a save: AGES_WORLD=<file> build/sim_tests -tc="ages: a touch" -ns
TEST_CASE("ages: a touch" * doctest::skip(true)) {
    std::ifstream in(std::getenv("AGES_WORLD"), std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const World s = std::make_unique<Simulation>();
    std::string error;
    REQUIRE(s->load(bytes.data(), bytes.size(), error));
    const auto tell = [](const char *what, const std::vector<Chapter> &chapters) {
        std::cout << "== " << what << "\n";
        for (const Chapter &c : chapters)
            std::cout << "   " << chapter_id(c.kind) << "." << c.detail << " " << c.years / 1e6 << " My, " << c.share << " | " << c.title << " | " << c.where << "\n";
    };
    if (const char *run = std::getenv("AGES_RUN")) {
        s->apply(Command::set_paused(false));
        s->apply(Command::set_speed(std::atoi(run)));
        for (int i = 0; i < 600; ++i) s->step();
        std::cout << "ran to " << s->time_years() / 1e6 << " My\n";
    }
    s->apply(Command::set_paused(true));
    if (!s->in_ages()) s->apply(Command::of(CommandType::BeginAges));
    if (s->ages().stage == 0) s->apply(advance(*s));
    while (s->in_ages()) {
        tell(chapter_id(standing(*s).kind), s->eon().chapters);
        const World w = again(*s);
        w->apply(raise(Vec3{0.0, 1.0, 0.0}, 40.0, 1.0));
        const AgesOutlook ahead = look_ahead(w->save());
        tell("touched", ahead.chapters);
        for (const std::string &line : ahead.changes) std::cout << "   > " << line << "\n";
        s->apply(advance(*s));
    }
}

TEST_CASE("ages: what is shaped stays, and only what is to come changes") {
    const World s = made(small_world(1));
    go_to(*s, ChapterKind::FirstLife);
    const EonHistory before = s->eon();
    const double clock = s->time_years();
    const Chapter ashore = before.chapters[index_of(*s, ChapterKind::LifeAshore)];
    // The coast life would have climbed is raised into a cold plateau, and an influence is laid elsewhere.
    s->apply(raise(ashore.place, 900.0, 2500.0));
    s->apply(raise(ashore.place, 900.0, 2500.0));
    s->apply(Command::shaping(CommandType::Influence, 2, Vec3{1.0, 0.0, 0.0}, 1500.0, 1.0, 1e6));
    CHECK(s->ages().edits == 3);
    CHECK(s->age_settling());
    rest(*s);
    CHECK_FALSE(s->age_settling());
    CHECK(s->time_years() == clock);
    const float high = s->elevation()[s->grid().cell_at(ashore.place)];
    s->apply(advance(*s));
    REQUIRE(s->in_ages());
    CHECK(s->ages().refusal == "");
    CHECK(standing(*s).kind == ChapterKind::Oxygen);
    CHECK(s->ages().shaped);
    CHECK(s->craft().influences.empty());  // it held through the age, then faded
    // History stands.
    CHECK(s->eon().commit_years == before.commit_years);
    CHECK(s->eon().chapters[0].years == before.chapters[0].years);
    CHECK(s->eon().chapters[1].years == before.chapters[1].years);
    CHECK(s->eon().chapters[1].cause == before.chapters[1].cause);
    CHECK(s->life().first_life_years == before.chapters[1].years);
    CHECK(s->elevation()[s->grid().cell_at(ashore.place)] == high);
    // The future does not.
    const Chapter moved = s->eon().chapters[index_of(*s, ChapterKind::LifeAshore)];
    CHECK(angle_between(moved.place, ashore.place) * s->params().radius_km > 100.0);
    // A later chapter keeps an earlier plan's outcome, and the end comes once.
    go_to(*s, ChapterKind::TakesRoot);
    const EonHistory rooted = s->eon();
    s->apply(raise(rooted.chapters.back().place, 300.0, 200.0));
    rest(*s);
    const World copy = again(*s);
    CHECK(copy->state_hash() == s->state_hash());
    for (Simulation *w : {s.get(), copy.get()}) {
        w->apply(advance(*w, true));
        REQUIRE(w->locked());
    }
    CHECK(copy->state_hash() == s->state_hash());
    CHECK(s->eon().milestones[3].years == rooted.milestones[3].years);
    CHECK(s->eon().milestones[4].years > rooted.chapters[index_of(*s, ChapterKind::TakesRoot)].years);
    CHECK(s->species().present());
    CHECK_FALSE(s->society().groups.empty());
    s->apply(advance(*s));
    s->apply(Command::of(CommandType::Commit));
    CHECK(copy->state_hash() == s->state_hash());
    // The land keeps the player's mark in the people's own world.
    CHECK(s->elevation()[s->grid().cell_at(ashore.place)] == high);
}

TEST_CASE("ages: look_ahead with green_before_hint matches unhinted look_ahead") {
    const World s = made(small_world(1));
    go_to(*s, ChapterKind::FirstLife);
    const double hint = green_share(*s);
    s->apply(raise(s->eon().chapters.back().place, 600.0, 1200.0));
    rest(*s);
    const std::vector<uint8_t> bytes = s->save();
    const AgesOutlook plain = look_ahead(bytes);
    const AgesOutlook hinted = look_ahead(bytes, hint);
    CHECK(hinted.valid == plain.valid);
    CHECK(hinted.reason == plain.reason);
    CHECK(hinted.changes == plain.changes);
    CHECK(hinted.green_before == doctest::Approx(plain.green_before));
    CHECK(hinted.green_share == doctest::Approx(plain.green_share));
    REQUIRE(hinted.chapters.size() == plain.chapters.size());
    for (size_t i = 0; i < plain.chapters.size(); ++i) {
        CHECK(hinted.chapters[i].kind == plain.chapters[i].kind);
        CHECK(hinted.chapters[i].years == doctest::Approx(plain.chapters[i].years));
        CHECK(hinted.chapters[i].title == plain.chapters[i].title);
        CHECK(hinted.chapters[i].where == plain.chapters[i].where);
    }
}

// A band's place and a hardship can hang on a hair, and a world committed at once
// has a climate still finding its balance: neither is the player's doing.
TEST_CASE("ages: a touch at the pole does not move what was to come") {
    for (const WorldConfig &cfg : {small_world(1), small_world(2), small_world(7), small_world(4, {{kAxisOceans, "water_world"}}),
                                   small_world(6, {{kAxisOrbit, "warm"}, {kAxisOceans, "dry"}})}) {
        CAPTURE(cfg.seed);
        const World s = made(cfg);
        for (const ChapterKind at : {ChapterKind::FirstLife, ChapterKind::TakesRoot}) {
            go_to(*s, at);
            const World touched = again(*s);
            touched->apply(raise(Vec3{0.0, 0.0, 1.0}, 60.0, 1.0));
            REQUIRE(touched->ages().edits == 1);
            const AgesOutlook ahead = look_ahead(touched->save());
            REQUIRE(ahead.valid);
            for (const std::string &line : ahead.changes) FAIL_CHECK(line);
            const std::vector<Chapter> &was = s->eon().chapters;
            REQUIRE(ahead.chapters.size() == was.size());
            for (size_t i = 0; i < was.size(); ++i) {
                CHECK(ahead.chapters[i].kind == was[i].kind);
                CHECK(ahead.chapters[i].detail == was[i].detail);
                CHECK(angle_between(ahead.chapters[i].place, was[i].place) * s->params().radius_km < 300.0);
            }
        }
    }
}

TEST_CASE("ages: rain laid over the land holds through the next age and no longer") {
    const auto rain = [](Simulation &w, const Vec3 &at) {
        for (const double turn : {0.0, 0.5, -0.5})
            w.apply(Command::shaping(CommandType::Influence, 2, normalize(at + Vec3{0.0, 0.0, 1.0} * turn), 3000.0, 1.0, 1e6));
    };
    for (const uint64_t seed : {1, 13, 25}) {  // a wandering tilt, and two droughts
        CAPTURE(seed);
        const World s = made(small_world(seed));
        go_to(*s, ChapterKind::LifeAshore);
        const int hard = index_of(*s, ChapterKind::Pressure);
        REQUIRE(hard > 0);
        const Chapter foreseen = s->eon().chapters[hard];
        // Two ages before the hard one: it has faded by then.
        const World early = again(*s), plain = again(*s);
        rain(*early, foreseen.from);
        plain->apply(raise(Vec3{0.0, 0.0, 1.0}, 60.0, 1.0));
        for (Simulation *w : {early.get(), plain.get()}) w->apply(advance(*w));
        REQUIRE(early->eon().chapters.size() == plain->eon().chapters.size());
        CHECK(early->eon().chapters[hard].detail == foreseen.detail);
        CHECK(early->eon().chapters[hard].share == doctest::Approx(plain->eon().chapters[hard].share).epsilon(0.02));
        CHECK(early->eon().chapters[hard].years == doctest::Approx(foreseen.years).epsilon(1e-3));
        // Just before it: a drought costs less, or never comes.
        s->apply(advance(*s));
        REQUIRE(standing(*s).kind == ChapterKind::TakesRoot);
        rain(*s, foreseen.from);
        const World straight = again(*s);
        s->apply(advance(*s));
        const int now = index_of(*s, ChapterKind::Pressure);
        if (foreseen.detail == static_cast<int32_t>(PressureKind::Drought) && now > 0) CHECK(s->eon().chapters[now].share < 0.95 * foreseen.share);
        CHECK(s->craft().influences.empty());
        straight->apply(advance(*straight, true));
        while (s->in_ages()) s->apply(advance(*s));
        CHECK(s->state_hash() == straight->state_hash());
    }
}

TEST_CASE("ages: how long a change was watched does not matter") {
    const World a = made(small_world(5));
    go_to(*a, ChapterKind::LifeAshore);
    const World b = again(*a);
    const Vec3 at = a->eon().chapters[index_of(*a, ChapterKind::TakesRoot)].place;
    for (Simulation *s : {a.get(), b.get()}) s->apply(raise(at, 400.0, 900.0));
    rest(*a, 40);
    rest(*b, 2);
    for (Simulation *s : {a.get(), b.get()}) s->apply(advance(*s));
    REQUIRE(a->in_ages());
    CHECK(a->state_hash() == b->state_hash());
}

TEST_CASE("ages: undo, and the chapter as it was") {
    const World s = made(small_world(1));
    go_to(*s, ChapterKind::LifeAshore);
    const World untouched = again(*s);
    const Vec3 at = standing(*s).place;
    s->apply(raise(at, 300.0, 600.0));
    s->apply(Command::shaping(CommandType::RaiseVolcano, 0, at, 60.0, 2500.0, 1.0e6));
    CHECK(s->ages().edits == 2);
    s->apply(Command::of(CommandType::Undo));
    CHECK(s->ages().edits == 1);
    s->apply(Command::of(CommandType::Undo));
    CHECK(s->ages().edits == 0);
    CHECK(s->elevation() == untouched->elevation());
    s->apply(Command::of(CommandType::Redo));
    s->apply(Command::of(CommandType::Redo));
    CHECK(s->ages().edits == 2);
    CHECK_FALSE(s->craft().volcanoes.empty());
    // Undone altogether, the journey is the one nobody touched.
    s->apply(Command::of(CommandType::Undo));
    s->apply(Command::of(CommandType::Undo));
    rest(*s);
    const World undone = again(*s);
    undone->apply(advance(*undone));
    const World plain = again(*untouched);
    plain->apply(advance(*plain));
    CHECK(undone->state_hash() == plain->state_hash());
    // After a load the undo history is gone, but the chapter can still be had back.
    s->apply(raise(at, 500.0, 1500.0));
    const World loaded = again(*s);
    CHECK(loaded->undo_count() == 0);
    loaded->apply(Command::of(CommandType::RestoreAge));
    CHECK(loaded->ages().edits == 0);
    CHECK(loaded->ages().checkpoint.empty());
    CHECK(loaded->state_hash() == untouched->state_hash());
}

TEST_CASE("ages: a land no people could begin on is refused, and the way back is open") {
    const World s = made(small_world(1));
    go_to(*s, ChapterKind::TakesRoot);
    // All the land is sunk under the sea.
    for (int pass = 0; pass < 12; ++pass)
        for (int c = 0; c < s->grid().cell_count(); ++c)
            if (s->elevation()[c] > s->params().ocean_level_m - 50.0)
                s->apply(Command::shaping(CommandType::Sculpt, 1, s->grid().center(c), 1500.0, 9000.0, 0.0, 1.0));
    const int stage = s->ages().stage;
    s->apply(advance(*s));
    REQUIRE(s->in_ages());
    CHECK(s->ages().stage == stage);
    CHECK_FALSE(s->ages().refusal.empty());
    CHECK(s->ages().edits > 0);
    const AgesOutlook ahead = look_ahead(s->save());
    CHECK(ahead.ready);
    CHECK_FALSE(ahead.valid);
    CHECK(ahead.reason == s->ages().refusal);
    s->apply(Command::of(CommandType::RestoreAge));
    CHECK(s->ages().edits == 0);
    s->apply(advance(*s, true));
    CHECK(s->locked());
}

TEST_CASE("ages: the look ahead says what then happens") {
    const World s = made(small_world(2));
    go_to(*s, ChapterKind::FirstLife);
    s->apply(raise(s->eon().chapters[index_of(*s, ChapterKind::LifeAshore)].place, 700.0, 3000.0));
    rest(*s, 5);
    const uint64_t was = s->state_hash();
    const AgesOutlook ahead = look_ahead(s->save());
    CHECK(s->state_hash() == was);
    REQUIRE(ahead.valid);
    s->apply(advance(*s));
    REQUIRE(ahead.chapters.size() == s->eon().chapters.size());
    for (size_t i = 0; i < ahead.chapters.size(); ++i) {
        CHECK(ahead.chapters[i].years == s->eon().chapters[i].years);
        CHECK(ahead.chapters[i].cause == s->eon().chapters[i].cause);
    }
    CHECK_FALSE(ahead.changes.empty());
    CHECK(ahead.green_share != ahead.green_before);
    for (const std::string &line : ahead.changes) MESSAGE(line);
}

TEST_CASE("ages: the view hears of a change, and of what it would do") {
    SimRunner runner;
    WorldConfig cfg = small_world(2);
    runner.new_planet(cfg);
    runner.push(Command::of(CommandType::BeginAges));
    runner.run_ticks_now(1);
    auto now = runner.latest();
    REQUIRE(now->journey.stage == 0);
    CHECK(now->era == Era::Ages);
    CHECK(now->chapters.size() >= 6);
    CHECK_FALSE(now->journey.outlook);
    Command on = Command::of(CommandType::AdvanceAge);
    on.act = 0;
    runner.push(on);
    runner.push(on);  // pressed twice: it moves once
    runner.run_ticks_now(1);
    now = runner.latest();
    REQUIRE(now->journey.stage == 1);
    CHECK(now->time_years == now->chapters[1].years);
    const uint64_t cover = now->texture_f_key;
    runner.push(raise(now->chapters[3].place, 700.0, 3000.0));
    runner.run_ticks_now(20);
    now = runner.latest();
    CHECK(now->journey.edits == 1);
    CHECK_FALSE(now->journey.settling);
    CHECK(now->texture_f_key != cover);
    REQUIRE(now->journey.outlook);
    CHECK(now->journey.outlook->ready);
    CHECK_FALSE(now->journey.outlook_behind);
    runner.push(Command::of(CommandType::RestoreAge));
    runner.run_ticks_now(1);
    now = runner.latest();
    CHECK(now->journey.edits == 0);
    CHECK_FALSE(now->journey.outlook);
    on.act = 1;
    on.flag = true;
    runner.push(on);
    runner.run_ticks_now(1);
    now = runner.latest();
    CHECK(now->era == Era::Intelligence);
    CHECK(now->journey.stage == -1);
    CHECK(now->chapters.size() >= 6);
}

TEST_CASE("ages: each chapter allows its own tools") {
    const World s = made(small_world(1));
    s->apply(Command::of(CommandType::BeginAges));
    REQUIRE(s->in_ages());
    const Vec3 at = s->eon().chapters[index_of(*s, ChapterKind::LifeAshore)].place;
    // Nothing yet at the world as it was made.
    uint64_t was = s->state_hash();
    s->apply(raise(at, 300.0, 500.0));
    CHECK(s->state_hash() == was);
    CHECK_FALSE(s->shaping_refusal().empty());
    go_to(*s, ChapterKind::FirstLife);
    was = s->state_hash();
    // The planet's own settings stay as they were committed.
    PlanetParams p = s->params();
    p.axial_tilt_deg += 5.0;
    s->apply(Command::set_params(p));
    s->apply(Command::shaping(CommandType::PlanetWater, 0, Vec3{1, 0, 0}, 0.0, 100.0));
    s->apply(Command::shaping(CommandType::Air, gas_index("carbon_dioxide"), Vec3{1, 0, 0}, 0.0, 0.01));
    s->apply(Command::set_paused(false));
    s->apply(Command::shaping(CommandType::Impact, 0, at, 60.0, 30.0, 45.0));  // world-changing
    CHECK(s->state_hash() == was);
    CHECK_FALSE(s->shaping_refusal().empty());
    s->apply(Command::shaping(CommandType::Impact, 0, at, 0.4, 15.0, 45.0));  // a crater the land heals from
    CHECK(s->ages().edits == 1);
    CHECK(s->craft().scars.size() == 1);
    // Asked twice, it moves one chapter.
    const Command on = advance(*s);
    s->apply(on);
    s->apply(on);
    CHECK(standing(*s).kind == ChapterKind::Oxygen);
}

// What each step costs on the game's own grid:
//   build/sim_tests -tc="ages: what each step costs" -ns
TEST_CASE("ages: what each step costs" * doctest::skip(true)) {
    const auto timed = [](const char *what, auto &&run) {
        const auto began = std::chrono::steady_clock::now();
        run();
        std::cout << what << ": " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\n";
    };
    WorldConfig cfg;
    cfg.use_presets = true;
    const World s = made(cfg);
    rest(*s);
    const World straight = again(*s);
    timed("straight commit", [&] { straight->apply(Command::of(CommandType::Commit)); });
    std::cout << "save after it: " << straight->save().size() << " bytes\n";
    timed("begin the ages", [&] { s->apply(Command::of(CommandType::BeginAges)); });
    std::cout << "save in the ages: " << s->save().size() << " bytes\n";
    while (s->in_ages()) {
        const World edited = again(*s), rained = again(*s);
        std::cout << "at " << chapter_id(standing(*s).kind) << "\n";
        timed("  on", [&] { s->apply(advance(*s)); });
        if (edited->ages().stage == 0) continue;
        edited->apply(raise(Vec3{0.0, 1.0, 0.0}, 600.0, 800.0));
        std::cout << "  save with an edit: " << edited->save().size() << " bytes\n";
        const std::vector<uint8_t> bytes = edited->save();
        timed("  look ahead", [&] { look_ahead(bytes); });
        timed("  on after an edit", [&] { edited->apply(advance(*edited)); });
        rained->apply(Command::shaping(CommandType::Influence, 2, Vec3{0.0, 1.0, 0.0}, 3000.0, 1.0, 1e6));
        timed("  on after an influence", [&] { rained->apply(advance(*rained)); });
    }
}

// The saves of versions 51 and 53 were written by the builds of their day (main at 3af730d and at cfa8242).
World opened(const char *path) {
    std::ifstream in(path, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    REQUIRE_MESSAGE(!bytes.empty(), "run the tests from the repository's root");
    World s = std::make_unique<Simulation>();
    std::string error;
    const bool ok = s->load(bytes.data(), bytes.size(), error);
    INFO(error);
    REQUIRE(ok);
    return s;
}

TEST_CASE("ages: a world saved before them can live through them") {
    for (const char *path : {"sim/tests/data/near_life_level4.societas", "sim/tests/data/world_v53.societas"}) {
        CAPTURE(path);
        const World s = opened(path);
        REQUIRE(s->era() == Era::Worldbuilding);
        s->apply(Command::set_paused(true));
        const World straight = again(*s);
        straight->apply(Command::of(CommandType::Commit));
        REQUIRE(straight->era() == Era::Intelligence);
        s->apply(Command::of(CommandType::BeginAges));
        REQUIRE(s->in_ages());
        CHECK(s->eon().chapters.size() >= 6);
        const World halfway = again(*s);
        CHECK(halfway->state_hash() == s->state_hash());
        while (s->in_ages()) s->apply(advance(*s));
        CHECK(s->era() == Era::Intelligence);
        CHECK(s->state_hash() == straight->state_hash());
    }
}

TEST_CASE("ages: a people saved before them plays on, with no chapters to look back on") {
    for (const char *path : {"sim/tests/data/settled_v51.societas", "sim/tests/data/people_v53.societas"}) {
        CAPTURE(path);
        const World s = opened(path);
        REQUIRE(s->era() == Era::Intelligence);
        CHECK(s->eon().milestones.size() == 5);
        CHECK(s->eon().chapters.empty());
        CHECK_FALSE(s->in_ages());
        const size_t groups = s->society().groups.size();
        CHECK(groups > 0);
        // The ages are behind them: nothing begins them again.
        const uint64_t stood = s->state_hash();
        for (const CommandType c : {CommandType::BeginAges, CommandType::AdvanceAge, CommandType::RestoreAge}) s->apply(Command::of(c));
        CHECK(s->state_hash() == stood);
        CHECK(s->society().groups.size() == groups);
        const World saved = again(*s);
        CHECK(saved->state_hash() == stood);
        for (Simulation *w : {s.get(), saved.get()}) {
            w->apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
            w->apply(Command::set_speed(0));
            w->apply(Command::set_paused(false));
            rest(*w);
        }
        CHECK(s->time_years() > 0.0);
        CHECK(saved->state_hash() == s->state_hash());
        CHECK_FALSE(s->society().groups.empty());
    }
}
