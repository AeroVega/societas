// Time and the chronicle: watching faster, slower or not at all gives the same history; what the
// record lets go is kept in the archive; and the chronicle gathers and ranks without inventing.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/digest.h"
#include "societas/sim/record_archive.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

void begin_watched(Simulation &sim, uint64_t seed = 3) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::name_species("Tavi"));
    sim.apply(Command::choose_mode(static_cast<int32_t>(PlayMode::Chronicles)));
    sim.apply(Command::playtest(PlaytestAid::Observe, true));
    sim.apply(Command::playtest(PlaytestAid::NoStops, true));
}

// Everything the society holds, as it would be saved.
std::vector<uint8_t> history_of(const Simulation &sim) {
    ByteWriter w;
    sim.society().save(w);
    return w.bytes();
}

void run_to(Simulation &sim, int speed, double year) {
    sim.apply(Command::set_speed(speed));
    sim.apply(Command::set_paused(false));
    sim.apply(Command::playtest(PlaytestAid::RunToYear, true, year));
    // (A run to a year takes the top speed; the chosen one is set again after.)
    sim.apply(Command::set_speed(speed));
    for (int i = 0; i < 4000000 && !sim.paused(); ++i) sim.step();
    REQUIRE(sim.paused());
}

RecordEntry entry(int id, double years, RecordKind kind, const Vec3 &at = {0, 0, 1}) {
    RecordEntry e;
    e.id = id;
    e.years = years;
    e.kind = kind;
    e.title = "entry " + std::to_string(id);
    e.has_place = true;
    e.place = at;
    return e;
}

}  // namespace

TEST_CASE("chronicle: the speed time is watched at does not change what happens") {
    const double year = 60.0;
    std::vector<uint8_t> first;
    for (const int speed : {society::kSeasonSpeed, society::kDefaultSpeed, society::kLastSpeedIndex}) {
        Simulation sim;
        begin_watched(sim);
        run_to(sim, speed, year);
        CHECK(sim.era_years() == year);
        CHECK(sim.speed_index() == speed);
        if (first.empty())
            first = history_of(sim);
        else
            CHECK(history_of(sim) == first);
    }
}

TEST_CASE("chronicle: while time stands, stepping the world changes nothing in its history") {
    Simulation sim;
    begin_watched(sim);
    run_to(sim, society::kDefaultSpeed, 25.0);
    const std::vector<uint8_t> before = history_of(sim);
    const double at = sim.era_years();
    for (int i = 0; i < 900; ++i) sim.step();  // half a minute of a game's ticks
    CHECK(sim.era_years() == at);
    CHECK(history_of(sim) == before);
}

TEST_CASE("chronicle: the archive keeps what it is given, shares its full pages and copies the open one") {
    RecordArchive a;
    const int n = static_cast<int>(RecordArchive::kPage) + 10;
    for (int i = 0; i < n; ++i) a.push(entry(i, i * 0.1, RecordKind::Settled));
    CHECK(a.size() == static_cast<size_t>(n));
    RecordArchive copy = a;
    a.push(entry(n, 100.0, RecordKind::War));
    CHECK(copy.size() == static_cast<size_t>(n));
    CHECK(a.size() == static_cast<size_t>(n + 1));
    REQUIRE(a.find(3) != nullptr);
    CHECK(a.find(3) == copy.find(3));  // a full page is one page
    CHECK(copy.find(n) == nullptr);

    ByteWriter w;
    a.save(w);
    ByteReader r(w.bytes().data(), w.bytes().size());
    RecordArchive back;
    REQUIRE(back.load(r, n + 1));
    CHECK(back.size() == a.size());
    REQUIRE(back.find(n) != nullptr);
    CHECK(back.find(n)->title == a.find(n)->title);
    // An entry from beyond the record's count is a broken file.
    ByteReader again(w.bytes().data(), w.bytes().size());
    CHECK_FALSE(back.load(again, n));
}

TEST_CASE("chronicle: a full archive forgets everyday entries and keeps the turning points") {
    RecordArchive a;
    const int n = static_cast<int>(RecordArchive::kMax + RecordArchive::kPage);
    // A war among the oldest entries, which are otherwise camps being settled.
    for (int i = 0; i < n; ++i) a.push(entry(i, i * 0.01, i == 5 ? RecordKind::War : RecordKind::Settled));
    CHECK(a.size() == RecordArchive::kMax + 2);  // the war, and the first camp ever settled
    CHECK(a.dropped() == RecordArchive::kPage - 2);
    CHECK(a.dropped_lasting() == 0);
    CHECK(a.find(0) != nullptr);
    CHECK(a.find(1) == nullptr);
    CHECK(a.find(5) != nullptr);
    CHECK(a.find(n - 1) != nullptr);

    ByteWriter w;
    a.save(w);
    ByteReader r(w.bytes().data(), w.bytes().size());
    RecordArchive back;
    REQUIRE(back.load(r, n));
    CHECK(back.size() == a.size());
    CHECK(back.dropped() == a.dropped());
    CHECK(back.find(5) != nullptr);
}

TEST_CASE("chronicle: a full archive keeps what a kept entry names as its cause, and the first harvest") {
    RecordArchive a;
    std::vector<RecordEntry> record;
    const int n = static_cast<int>(RecordArchive::kMax + RecordArchive::kPage);
    RecordEntry still = entry(n, 1000.0, RecordKind::Moved);
    still.cause_record = 7;  // cited by an entry the record still holds
    record.push_back(still);
    for (int i = 0; i < n; ++i) {
        RecordEntry e = entry(i, i * 0.01, i == 11 || i == 12 ? RecordKind::Harvest : RecordKind::Settled);
        if (i == static_cast<int>(RecordArchive::kPage) + 3) e.cause_record = 8;  // cited from a later page
        a.push(e, &record);
    }
    CHECK(a.find(7) != nullptr);
    CHECK(a.find(8) != nullptr);
    CHECK(a.find(11) != nullptr);
    CHECK(a.find(12) != nullptr);
    CHECK(a.find(9) == nullptr);
}

TEST_CASE("chronicle: a cause that is no longer kept is told apart from no cause at all") {
    Society s;
    RecordEntry orphan = entry(3, 60.0, RecordKind::Settled);
    orphan.cause_record = 1;
    s.record.push_back(orphan);
    s.record.push_back(entry(4, 61.0, RecordKind::Settled));
    s.next_record = 5;
    bool missing = false;
    CHECK(digest::grew_from(s, 3, 6, &missing).empty());
    CHECK(missing);
    CHECK(digest::grew_from(s, 4, 6, &missing).empty());
    CHECK_FALSE(missing);
}

TEST_CASE("chronicle: entries let go before there was an archive are counted as unrecorded") {
    Simulation sim;
    begin_watched(sim);
    Society &s = const_cast<Society &>(sim.society());
    s.record = {entry(40, 10.0, RecordKind::Settled)};  // as a version 71 save would open
    s.archive.clear();
    s.next_record = 41;
    const digest::Chronicle c = digest::chronicle(s, sim.grid(), digest::Query{});
    CHECK(c.held == 1);
    CHECK(c.unrecorded == 40);
}

TEST_CASE("chronicle: the slowest speed moves history, by a second for each second") {
    Simulation sim;
    begin_watched(sim);
    run_to(sim, society::kDefaultSpeed, 25.0);
    sim.apply(Command::set_speed(0));
    sim.apply(Command::set_paused(false));
    const double at = sim.era_years(), dt = sim.tick_dt_years();
    for (int i = 0; i < 900; ++i) sim.step();
    CHECK(dt > 0.0);
    CHECK(sim.era_years() - at == doctest::Approx(900.0 * dt).epsilon(1e-3));
    CHECK(sim.era_years() - at < 1e-5);  // half a minute of watching: a few minutes of history at most
}

TEST_CASE("chronicle: letting events stop time, or not, gives the same history") {
    std::vector<std::string> first;
    for (const Attention level : {Attention::Never, Attention::Everything}) {
        Simulation sim;
        begin_watched(sim);
        sim.apply(Command::playtest(PlaytestAid::NoStops, false));
        sim.apply(Command::set_attention(static_cast<int32_t>(level)));
        int stops = 0;
        sim.apply(Command::playtest(PlaytestAid::RunToYear, true, 60.0));
        for (int i = 0; i < 4000000 && sim.era_years() < 60.0; ++i) {
            if (sim.paused()) {
                ++stops;
                sim.apply(Command::set_paused(false));
            }
            sim.step();
        }
        if (level == Attention::Never) CHECK(stops == 0);
        else CHECK(stops > 0);
        std::vector<std::string> told;
        for (const RecordEntry &e : sim.society().record) told.push_back(std::to_string(e.years) + " " + e.text);
        for (const Group &g : sim.society().groups) told.push_back(std::to_string(g.cell) + " " + std::to_string(g.population));
        if (first.empty())
            first = told;
        else
            CHECK(told == first);
    }
}

TEST_CASE("chronicle: a watcher's experimental tools are free while open, and opening them changes nothing") {
    Simulation sim;
    begin_watched(sim);
    run_to(sim, society::kDefaultSpeed, 25.0);
    const std::vector<uint8_t> before = history_of(sim);
    CHECK(sim.society().rules().pays);
    CHECK_FALSE(sim.society().rules().edit_stocks);
    sim.apply(Command::playtest(PlaytestAid::Experiment, true));
    CHECK(sim.society().free_play());
    CHECK(sim.society().rules().broad_land);
    CHECK(sim.society().rules().edit_stocks);
    CHECK(sim.society().mode == PlayMode::Chronicles);
    CHECK(sim.max_speed_index() == society::kLastSpeedIndex);
    CHECK(history_of(sim) == before);

    const std::vector<uint8_t> bytes = sim.save(SaveInfo{});
    Simulation back;
    std::string error;
    REQUIRE_MESSAGE(back.load(bytes.data(), bytes.size(), error), error);
    CHECK_FALSE(back.society().experimenting);  // opened by hand each time, never carried by a save
    CHECK(back.society().mode == PlayMode::Chronicles);

    sim.apply(Command::playtest(PlaytestAid::Experiment, false));
    CHECK(sim.society().rules().pays);
}

TEST_CASE("chronicle: a record that overflows loses nothing, and survives a save") {
    Simulation sim;
    begin_watched(sim);
    // Fill the record well past its length through its own door.
    Society &s = const_cast<Society &>(sim.society());
    const int32_t first = s.next_record;
    for (int i = 0; i < 700; ++i) {
        RecordEntry e = entry(0, i * 0.05, RecordKind::Settled);
        e.title = "made " + std::to_string(i);
        s.add(e);
    }
    CHECK(s.record.size() <= society::kMaxRecord);
    CHECK(s.record.size() + s.archive.size() == static_cast<size_t>(s.next_record));
    for (int32_t id = first; id < s.next_record; ++id) REQUIRE(digest::find(s, id) != nullptr);

    const std::vector<uint8_t> bytes = sim.save(SaveInfo{});
    Simulation back;
    std::string error;
    REQUIRE_MESSAGE(back.load(bytes.data(), bytes.size(), error), error);
    CHECK(back.society().record.size() == s.record.size());
    CHECK(back.society().archive.size() == s.archive.size());
    CHECK(digest::find(back.society(), first) != nullptr);
}

TEST_CASE("chronicle: repeats are gathered by what the simulation says they share, and followed places come first") {
    Simulation sim;
    begin_watched(sim);
    Society &s = const_cast<Society &>(sim.society());
    const HexGrid &grid = sim.grid();
    s.record.clear();
    s.archive.clear();
    REQUIRE(!s.groups.empty());
    const Vec3 home = grid.center(s.groups.front().cell);
    const Vec3 far = home * -1.0;

    for (int i = 0; i < 5; ++i) s.record.push_back(entry(i, 10.0 + i, RecordKind::Raid, far));   // one district, close together
    s.record.push_back(entry(5, 40.0, RecordKind::Raid, far));                                   // the same, much later
    RecordEntry a = entry(6, 41.0, RecordKind::Problem, far), b = entry(7, 70.0, RecordKind::Problem, far);
    a.problem = b.problem = 4;                                                                    // one problem, decades apart
    s.record.push_back(a);
    s.record.push_back(b);
    s.record.push_back(entry(8, 71.0, RecordKind::Settled, home));
    RecordEntry paid = entry(9, 72.0, RecordKind::Mana, far);
    paid.title = "An account";                                                                    // not history
    s.record.push_back(paid);
    s.next_record = 10;

    digest::Query q;
    digest::Chronicle c = digest::chronicle(s, grid, q);
    CHECK(c.held == 10);
    CHECK(c.total_entries == 9);
    REQUIRE(c.total_moments == 4);
    CHECK(c.moments[0].lead->id == 8);  // newest first
    CHECK(c.moments[1].count == 2);     // the problem
    CHECK(c.moments[2].count == 1);     // the later raid
    CHECK(c.moments[3].count == 5);
    CHECK_FALSE(c.moments[0].followed);

    s.follows.push_back({ledger::FollowKind::Place, s.groups.front().id});
    q.followed_only = true;
    c = digest::chronicle(s, grid, q);
    REQUIRE(c.total_moments == 1);
    CHECK(c.moments[0].lead->id == 8);
    CHECK(c.moments[0].followed);

    q = digest::Query{};
    q.limit = 2;
    q.offset = 2;
    c = digest::chronicle(s, grid, q);
    CHECK(c.moments.size() == 2);
    CHECK(c.total_moments == 4);
}

TEST_CASE("chronicle: a story is read back and forward along its causes, into the archive") {
    Society s;
    s.archive.push(entry(0, 1.0, RecordKind::River));
    RecordEntry mid = entry(1, 30.0, RecordKind::Moved);
    mid.cause_record = 0;
    s.archive.push(mid);
    RecordEntry late = entry(2, 60.0, RecordKind::Settled);
    late.cause_record = 1;
    s.record.push_back(late);
    const auto before = digest::grew_from(s, 2, 6);
    REQUIRE(before.size() == 2);
    CHECK(before[0]->id == 1);
    CHECK(before[1]->id == 0);
    const auto after = digest::led_to(s, 0, 6);
    REQUIRE(after.size() == 1);
    CHECK(after[0]->id == 1);
}

// How much there is to tell, and what telling it costs, on a saved world:
//   CHRONICLE_SAVE=<file> build/sim_tests.exe -tc="chronicle volume*" --no-skip
// CHRONICLE_YEARS (100) is how far it runs, at thirty years a second with no stops.
TEST_CASE("chronicle volume of a saved world" * doctest::skip()) {
    const char *path = std::getenv("CHRONICLE_SAVE");
    REQUIRE(path != nullptr);
    const char *years_env = std::getenv("CHRONICLE_YEARS");
    const double years = years_env ? std::atof(years_env) : 100.0;
    std::ifstream in(path, std::ios::binary);
    REQUIRE(static_cast<bool>(in));
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const auto load = [&](Simulation &sim) {
        std::string error;
        REQUIRE_MESSAGE(sim.load(bytes.data(), bytes.size(), error), error);
        sim.apply(Command::playtest(PlaytestAid::Observe, true));
        sim.apply(Command::playtest(PlaytestAid::NoStops, true));
    };
    using Clock = std::chrono::steady_clock;
    const auto ms = [](Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); };

    std::vector<uint8_t> first;
    for (const int speed : {society::kDefaultSpeed, society::kLastSpeedIndex}) {
        Simulation sim;
        load(sim);
        const double from = sim.era_years();
        const int32_t record_before = sim.society().next_record;
        const int32_t news_before = sim.society().news.next_id;
        const auto t = Clock::now();
        run_to(sim, speed, std::floor(from) + years);
        const double run_ms = ms(t);
        const double ran = sim.era_years() - from;
        const Society &s = sim.society();
        digest::Query q;
        q.from_years = from;
        q.limit = 5;
        const auto t2 = Clock::now();
        const digest::Chronicle all = digest::chronicle(s, sim.grid(), q);
        const double digest_ms = ms(t2);
        q.min_weight = digest::kConsequential;
        const digest::Chronicle matters = digest::chronicle(s, sim.grid(), q);
        ByteWriter w;
        s.archive.save(w);
        const auto t3 = Clock::now();
        size_t copied = 0;
        for (int i = 0; i < 100; ++i) {
            const RecordArchive copy = s.archive;
            copied += copy.size();
        }
        const double copy_us = ms(t3) * 10.0;
        std::printf("speed %s: years %.1f in %.0f ms; record entries %d (%.2f a year), news items %d, in the record %zu, "
                    "archived %zu (%zu bytes), dropped %llu (turning points %llu)\n",
                    society::kSpeedNames[static_cast<size_t>(speed)], ran, run_ms, s.next_record - record_before,
                    (s.next_record - record_before) / ran, s.news.next_id - news_before, s.record.size(), s.archive.size(),
                    w.bytes().size(), static_cast<unsigned long long>(s.archive.dropped()),
                    static_cast<unsigned long long>(s.archive.dropped_lasting()));
        std::printf("  chronicle of the span: %d entries in %d moments; %d of weight %.0f or more (%.2f a year); made in %.2f ms; "
                    "archive copy %.2f us (%zu)\n",
                    all.total_entries, all.total_moments, matters.total_moments, digest::kConsequential,
                    matters.total_moments / ran, digest_ms, copy_us, copied / 100);
        std::printf("  by kind:");
        for (size_t k = 0; k < all.by_kind.size(); ++k)
            if (all.by_kind[k]) std::printf(" %zu=%d", k, all.by_kind[k]);
        std::printf("\n");
        for (const digest::Moment &m : matters.moments)
            std::printf("    %.1f  (x%d, %.1f) %s\n", m.last_years, m.count, m.weight, m.lead->title.c_str());
        const std::vector<uint8_t> h = history_of(sim);
        if (first.empty())
            first = h;
        else
            CHECK(h == first);
    }
}
