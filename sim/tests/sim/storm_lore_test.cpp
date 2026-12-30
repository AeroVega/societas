// What great storms do to people and what people make of it (sim/storm_lore.h). The storm model is
// recalibrated from time to time, so nothing here names a storm, a season or a place: each case searches
// for one that fits.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "societas/sim/storm_lore.h"

using namespace societas;

namespace {

// A lot's storms, copied: the regime's cache may let go of the lot while a loop reads it.
std::vector<storms::Storm> list(const storms::SeasonRef &lot) { return lot->storms; }

void commit_world(Simulation &sim, uint64_t seed, int grid = 7, int climate = 5) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = grid;
    cfg.climate_level = climate;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
}

// A society, its world and its species, apart from the simulation that made them.
struct Copy {
    Society s;
    SocietyWorld world;
    Species species;
    explicit Copy(const Simulation &sim) : s(sim.society()), world(sim.society_world()), species(sim.species()) {
        world.set_storms(sim.storms());
    }
    void run_to(double years) {
        int guard = 0;
        do {
            advance_society(s, world, species, years);
        } while (years >= s.season_end_years() && guard++ < 1000);
    }
    std::vector<uint8_t> bytes() const {
        ByteWriter w;
        s.save(w);
        return w.bytes();
    }
};

struct Found {
    storms::Storm storm;
    int cell = -1;
    storm_lore::Passing pass;
};

// The first storm after `from` that brings `least` m/s or more to a coast where people can live.
Found find_strike(SocietyWorld &world, double from, double least) {
    const storms::Regime *regime = world.storms();
    REQUIRE(regime != nullptr);
    const HexGrid &grid = world.grid();
    for (int64_t index = static_cast<int64_t>(std::ceil(from * 4.0)); index < static_cast<int64_t>(from * 4.0) + 4000; ++index) {
        const auto lot = regime->season(index);
        for (const storms::Storm &st : lot->storms) {
            if (st.peak_ms < least) continue;
            for (const storms::Node &n : st.track) {
                if (n.wind_ms < least || n.land > 0.6f) continue;
                for (const int c : world.rings(grid.cell_at(n.at), 8)) {
                    const LandYield &y = world.land(c);
                    if (!y.settle || !y.coast || y.farm() <= 0.0) continue;
                    const storm_lore::Passing p = storm_lore::passing(st, grid.center(c), regime->year_days(), world.radius_km());
                    if (p.wind_ms >= least && p.years >= from) return {st, c, p};
                }
            }
        }
    }
    return {};
}

// Puts the first village on a shore a storm will reach.
Found to_the_shore(Copy &c, double least) {
    const Found f = find_strike(c.world, c.s.season_end_years() + 1.0, least);
    REQUIRE(f.cell >= 0);
    REQUIRE_FALSE(c.s.groups.empty());
    Group &g = c.s.groups.front();
    g.cell = f.cell;
    g.survival.home = Home::Village;
    g.way = Way::Farming;
    g.population = 600.0;
    return f;
}

bool struck_by(const Society &s, uint64_t storm, int32_t group) {
    return std::any_of(s.stormlore.recent.begin(), s.stormlore.recent.end(),
                       [&](const storm_lore::Strike &k) { return k.storm == storm && k.group == group; });
}

}  // namespace

TEST_CASE("storms: a season's rain keeps the climate's mean, and nothing changes where no cyclone comes") {
    Simulation sim;
    commit_world(sim, 3, 6, 4);
    SocietyWorld with(sim.society_world()), without(sim.society_world());
    with.set_storms(sim.storms());
    without.set_storms(nullptr);
    const storms::Normals &n = sim.storms()->normals();
    const HexGrid &grid = with.grid();
    double sum_with = 0.0, sum_without = 0.0;
    int corridor = 0, outside = 0;
    for (int c = 0; c < grid.cell_count() && (corridor < 24 || outside < 200); c += 37) {
        if (!with.land(c).land) continue;
        const storms::Spot sp = storms::spot(grid.center(c));
        double expected = 0.0;
        for (int k = 0; k < storms::kSeasons; ++k)
            expected += sp.of(n.storm_rain_mm, static_cast<size_t>(k) * storms::kCells) +
                        sp.of(n.storm_rain_var, static_cast<size_t>(k) * storms::kCells);
        const bool in = expected > 1.0 && with.land(c).rain_mm > 200.0 && corridor < 24;
        if (!in && (expected >= storm_lore::kTraceRainMm || outside >= 200 || with.drainage().river(c))) continue;
        (in ? corridor : outside) += 1;
        for (int k = 0; k < (in ? 240 : 8); ++k) {
            const double from = k * 0.25, to = from + 0.25;
            const SeasonWeather a = with.season_weather(c, k / 4, k, from, to, {});
            const SeasonWeather b = without.season_weather(c, k / 4, k, from, to, {});
            if (in) {
                sum_with += a.rain;
                sum_without += b.rain;
            } else if (sp.of(*with.storms()->storm_rain(k)) < storm_lore::kTraceRainMm) {
                CHECK(a.rain == b.rain);  // bit for bit
                CHECK(a.river == b.river);
            }
        }
    }
    REQUIRE(corridor > 0);
    REQUIRE(outside > 0);
    std::printf("storm rain: %d places in the corridors, mean %.3f of normal with storms, %.3f without\n", corridor,
                sum_with / (corridor * 240.0), sum_without / (corridor * 240.0));
    CHECK(sum_with / sum_without > 0.95);
    CHECK(sum_with / sum_without < 1.07);
}

TEST_CASE("storms: a strike is applied once, in its hour, whatever the length of a tick") {
    Simulation sim;
    commit_world(sim, 3);
    Copy ticks(sim);
    const Found f = to_the_shore(ticks, 30.0);
    Copy jump = ticks;
    const double end = f.pass.years + 3.0;
    for (double t = ticks.s.season_start_years; t < end; t += 0.013) ticks.run_to(t);
    ticks.run_to(end);
    jump.run_to(end);
    const int32_t id = jump.s.groups.front().id;
    CHECK(struck_by(jump.s, f.storm.id, id));
    CHECK(std::count_if(jump.s.stormlore.recent.begin(), jump.s.stormlore.recent.end(),
                        [&](const storm_lore::Strike &k) { return k.storm == f.storm.id && k.group == id; }) == 1);
    CHECK(ticks.bytes() == jump.bytes());

    // The same strikes whether the village is watched or far from the view.
    Copy far = jump;
    const auto strikes = storm_lore::strikes_between(far.s, far.world, far.s.season_start_years, far.s.season_start_years + 30.0);
    for (Group &g : far.s.groups) g.merged = true;
    const auto again = storm_lore::strikes_between(far.s, far.world, far.s.season_start_years, far.s.season_start_years + 30.0);
    REQUIRE(strikes.size() == again.size());
    for (size_t i = 0; i < strikes.size(); ++i) {
        CHECK(strikes[i].storm == again[i].storm);
        CHECK(strikes[i].years == again[i].years);
        CHECK(strikes[i].wind_ms == again[i].wind_ms);
    }
}

TEST_CASE("storms: a save in the middle of a season carries on the same, and an old save remembers none") {
    Simulation sim;
    commit_world(sim, 3);
    Copy c(sim);
    const Found f = to_the_shore(c, 30.0);
    c.run_to(f.pass.years + 0.001);  // struck, and the season not over
    REQUIRE(c.s.stormlore.done_years >= f.pass.years);
    const auto bytes = c.bytes();
    Copy back(sim);
    ByteReader r(bytes.data(), bytes.size());
    REQUIRE(back.s.load(r, back.world.grid().cell_count()));
    CHECK(back.bytes() == bytes);
    c.run_to(f.pass.years + 2.0);
    back.run_to(f.pass.years + 2.0);
    CHECK(back.bytes() == c.bytes());

    // Save version 64 ends before the storms' memory, and what later versions wrote after it.
    ByteWriter memory;
    c.s.save_storms(memory);
    c.s.wonders.save(memory);
    const auto all = c.bytes();
    ByteWriter body;
    c.s.save_body(body);
    ByteReader old(all.data(), all.size() - memory.bytes().size());
    Society loaded = sim.society();
    std::string error;
    REQUIRE(loaded.load_body(old, c.world.grid().cell_count()));
    REQUIRE(loaded.load_appendix(old, c.world.grid().cell_count(), false, 64, error));
    CHECK(loaded.stormlore.lore.empty());
    CHECK(loaded.stormlore.recent.empty());
}

TEST_CASE("storms: losses fall as knowledge and building grow") {
    storm_lore::Exposure low;
    low.surge = 1.0;
    low.flood = true;
    low.boats = true;
    double before = 1e9;
    for (const double know : {0.0, 0.35, 0.65, 1.0}) {
        const storm_lore::Damage d = storm_lore::damage(52.0, low, know);
        const double all = d.crop + d.stores + d.homes + d.catch_ + d.deaths;
        CHECK(all < before);
        before = all;
    }
    storm_lore::Exposure built = low;
    built.built = built.granaries = built.masonry = built.watch = built.harbour = true;
    built.polity = 2;
    const storm_lore::Damage a = storm_lore::damage(52.0, low, 0.0), b = storm_lore::damage(52.0, built, 1.0);
    CHECK(b.deaths < 0.25 * a.deaths);
    CHECK(b.stores < 0.4 * a.stores);
    CHECK(b.homes < 0.4 * a.homes);
    // A gale is a nuisance, not a disaster.
    const storm_lore::Damage gale = storm_lore::damage(20.0, low, 0.0);
    CHECK(gale.deaths == 0.0);
    CHECK(gale.stores < 0.02);
    CHECK(gale.crop < 0.03);
}

TEST_CASE("storms: the strikes that hurt outlast the many that hardly did") {
    storm_lore::State st;
    const auto strike = [](double years, float wind) {
        storm_lore::Strike k;
        k.years = years;
        k.wind_ms = wind;
        return k;
    };
    st.keep(strike(9.0, 58.0f));   // long repaired: the first to go, however hard it blew
    st.keep(strike(10.0, 44.0f));
    for (int i = 0; i < 200; ++i) st.keep(strike(10.01 + 0.001 * i, 24.0f + 0.01f * static_cast<float>(i)));
    CHECK(st.recent.size() == storm_lore::kMaxRecent);
    CHECK(st.recent.front().wind_ms == 44.0f);
    CHECK(std::is_sorted(st.recent.begin(), st.recent.end(),
                         [](const storm_lore::Strike &a, const storm_lore::Strike &b) { return a.years < b.years; }));
    // A year on it makes way, whatever comes.
    st.keep(strike(11.1, 21.0f));
    CHECK(st.recent.front().wind_ms != 44.0f);
    CHECK(st.recent.back().wind_ms == 21.0f);
}

TEST_CASE("storms: what a people knows and fears fades without them") {
    storm_lore::Lore l;
    l.know = 0.8f;
    l.know_years = 100.0;
    CHECK(l.known_at(100.0) == doctest::Approx(0.8));
    CHECK(l.known_at(100.0 + storm_lore::kKnowHalfYears) == doctest::Approx(0.4));
    CHECK(l.known_at(500.0) < 0.05);

    Simulation sim;
    commit_world(sim, 3);
    Copy c(sim);
    const Found f = to_the_shore(c, 30.0);
    const int32_t people = c.s.groups.front().people;
    c.s.stormlore.scars.push_back({people, f.cell, 1.0f, c.s.season_start_years});
    const double fresh = storm_lore::shun(c.s, c.world, people, f.cell);
    CHECK(fresh < 0.5);
    c.s.season_start_years += 200.0;
    CHECK(storm_lore::shun(c.s, c.world, people, f.cell) > 0.9);
}

TEST_CASE("storms: a coast that is struck again and again writes it down, and the entries link") {
    Simulation sim;
    commit_world(sim, 3);
    Copy c(sim);
    const Found f = to_the_shore(c, 33.0);
    // Three centuries of a village held on that shore, whatever else befalls it.
    double worst = 0.0;
    const double start = c.s.season_start_years;
    std::vector<RecordEntry> told;  // (kept here: a full record lets its oldest go)
    int seen = -1;
    for (double t = start; t < start + 300.0; t += 0.25) {
        c.run_to(t);
        for (const RecordEntry &e : c.s.record)
            if (e.id > seen) {
                seen = e.id;
                if (e.kind == RecordKind::Storm) told.push_back(e);
            }
        Group &g = c.s.groups.front();
        g.cell = f.cell;
        g.survival.home = Home::Village;
        g.population = std::max(g.population, 600.0);
        g.stores = std::max(g.stores, 300.0);
        if (const storm_lore::Lore *l = c.s.stormlore.lore_of(g.people)) worst = std::max<double>(worst, l->worst_wind);
    }
    int entries = 0, linked = 0;
    for (const RecordEntry &first : told) {
        const RecordEntry *now = c.s.entry(first.id);  // (a storm's later villages add to its entry)
        const RecordEntry &e = now ? *now : first;
        ++entries;
        if (e.cause_record >= 0) ++linked;
        CHECK_FALSE(e.title.empty());
        CHECK_FALSE(e.text.empty());
        CHECK_FALSE(e.cause.empty());
        CHECK_FALSE(e.effect.empty());
        if (e.has_after) {  // (a storm's entry once said "food for 0 months" of villages with full stores)
            CHECK(e.before_food_year > 0.0);
            CHECK(e.after_food_year <= e.before_food_year);
            CHECK((e.effect.rfind("One person died", 0) != 0 || std::round(e.before_people) - std::round(e.after_people) == 1.0));
        }
        std::printf("year %.0f: %s\n  %s\n  Because: %s\n  Effect: %s\n  Next: %s\n", std::floor(e.years) + 1, e.title.c_str(), e.text.c_str(),
                    e.cause.c_str(), e.effect.c_str(), e.next.c_str());
    }
    std::printf("worst wind %.0f m/s; %d storm entries in 300 years, %d linked\n", worst, entries, linked);
    CHECK(worst >= 33.0);
    CHECK(entries >= 1);
    CHECK(entries <= 3 * 14);  // a handful a century, not one a year
    if (entries > 1) CHECK(linked >= 1);
    const int stories = static_cast<int>(std::count_if(c.s.myths.begin(), c.s.myths.end(), [](const Myth &m) { return m.kind == MythKind::Storm; }));
    std::printf("%d stories of storms and rains\n", stories);
    for (const Myth &m : c.s.myths)
        if (m.kind == MythKind::Storm) std::printf("  %s: %s %s\n", m.title.c_str(), m.story.c_str(), m.effect.c_str());
}

TEST_CASE("storms: a world without them is left alone") {
    Simulation sim;
    commit_world(sim, 3);
    Copy c(sim);
    c.world.set_storms(nullptr);
    c.run_to(c.s.season_start_years + 120.0);
    CHECK(c.s.stormlore.lore.empty());
    CHECK(c.s.stormlore.recent.empty());
    CHECK(c.s.stormlore.scars.empty());
    CHECK(std::none_of(c.s.record.begin(), c.s.record.end(), [](const RecordEntry &e) { return e.kind == RecordKind::Storm; }));
}

// The table for a change to storms: build/sim_tests "-tc=storms: grow the worlds*" --no-skip
TEST_CASE("storms: grow the worlds with and without" * doctest::skip(true)) {
    const char *only = std::getenv("STORM_SEEDS");
    const std::string seeds = only ? only : "1 3 7 22";
    const char *until_env = std::getenv("STORM_YEARS");
    const double until = until_env ? std::atof(until_env) : 600.0;
    size_t at = 0;
    while (at < seeds.size()) {
        const size_t next = std::min(seeds.find(' ', at), seeds.size());
        const uint64_t seed = static_cast<uint64_t>(std::stoul(seeds.substr(at, next - at)));
        at = next + 1;
        for (const bool storms_on : {false, true}) {
            Simulation sim;
            commit_world(sim, seed, -1, -1);
            if (!storms_on) const_cast<SocietyWorld &>(sim.society_world()).set_storms(nullptr);
            sim.apply(Command::set_speed(society::kLastSpeedIndex));
            sim.apply(Command::set_paused(false));
            const auto t0 = std::chrono::steady_clock::now();
            double deaths = 0.0, struck_dead = 0.0;
            int64_t season = -1;
            uint64_t last_storm = 0;
            double last_years = -1e30;
            int strikes = 0;
            int last_record = -1, kinds[2] = {0, 0};
            double counted_year = -1.0;
            while (sim.era_years() < until) {
                if (sim.paused()) sim.apply(Command::set_paused(false));
                sim.step();
                const Society &s = sim.society();
                if (s.season == season) continue;
                season = s.season;
                if (!s.scores.empty() && s.scores.back().years > counted_year) {
                    counted_year = s.scores.back().years;
                    deaths += s.scores.back().deaths;
                }
                for (const storm_lore::Strike &k : s.stormlore.recent)
                    if (k.years > last_years) {
                        ++strikes;
                        struck_dead += k.dead;
                        last_years = k.years;
                        last_storm = k.storm;
                    }
                for (const RecordEntry &e : s.record)
                    if (e.id > last_record) {
                        last_record = e.id;
                        ++kinds[0];
                        if (e.kind == RecordKind::Storm) {
                            ++kinds[1];
                            std::printf("  [seed %llu year %.0f] %s | %s | Because: %s | Effect: %s | Next: %s\n",
                                        static_cast<unsigned long long>(seed), std::floor(e.years) + 1, e.title.c_str(), e.text.c_str(),
                                        e.cause.c_str(), e.effect.c_str(), e.next.c_str());
                        }
                    }
            }
            (void)last_storm;
            for (const Myth &m : sim.society().myths)
                if (m.kind == MythKind::Storm) std::printf("  [story, year %.0f] %s | %s | %s\n", std::floor(m.years) + 1, m.title.c_str(), m.story.c_str(), m.effect.c_str());
            const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            const Society &s = sim.society();
            std::printf("TABLE seed %llu %s: people %.0f, places %zu, peoples %zu, deaths %.0f, entries %d (storm %d), strikes %d, "
                        "storm dead %.0f, %.2f years/s\n",
                        static_cast<unsigned long long>(seed), storms_on ? "with   " : "without", s.population(), s.groups.size(), s.peoples.size(),
                        deaths, kinds[0], kinds[1], strikes, struck_dead, sim.era_years() / secs);
            std::fflush(stdout);
        }
    }
}

// Finds a storm to follow from the sky to the record, and writes the world as it was just before it formed.
// STORM_SEEDS=1 STORM_YEARS=400 build/sim_tests "-tc=storms: find one to follow*" --no-skip lists the storms that
// reached the record. With STORM_ID=<id> it grows the same world again and writes build/worlds/storm_<seed>.societas.
TEST_CASE("storms: find one to follow" * doctest::skip(true)) {
    const char *only = std::getenv("STORM_SEEDS");
    const uint64_t seed = only ? std::strtoull(only, nullptr, 10) : 1;
    const char *until_env = std::getenv("STORM_YEARS");
    const char *id_env = std::getenv("STORM_ID");
    const uint64_t wanted = id_env ? std::strtoull(id_env, nullptr, 10) : 0;
    Simulation sim;
    commit_world(sim, seed, -1, -1);
    const storms::Regime &regime = *sim.storms();
    const auto storm_of = [&](uint64_t id) {
        for (const storms::Storm &st : list(regime.season(static_cast<int64_t>(id / 1024))))
            if (st.id == id) return st;
        return storms::Storm{};
    };
    double until = until_env ? std::atof(until_env) : 400.0;
    // Four days before it forms.
    if (wanted) until = storm_of(wanted).start_years - 4.0 / regime.year_days();
    int last_record = -1;
    while (sim.era_years() < until) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        const double left = until - sim.era_years();
        sim.apply(Command::set_speed(left > 5.0 ? society::kLastSpeedIndex : left > 0.05 ? society::kSeasonSpeed : 3));
        sim.step();
        if (wanted) continue;
        const Society &s = sim.society();
        for (const RecordEntry &e : s.record) {
            if (e.id <= last_record) continue;
            last_record = e.id;
            if (e.kind != RecordKind::Storm) continue;
            uint64_t id = 0;
            float wind = 0.0f, dead = 0.0f;
            int villages = 0, group = -1;
            for (const storm_lore::Strike &k : s.stormlore.recent)
                if (k.record == e.id) id = k.storm, group = k.group;
            for (const storm_lore::Strike &k : s.stormlore.recent)
                if (id && k.storm == id) ++villages, wind = std::max(wind, k.wind_ms), dead += k.dead;
            std::printf("[%.3f] %s | %s | %s\n", e.years, e.title.c_str(), e.text.c_str(), e.cause.c_str());
            if (!id) continue;
            const storms::Storm st = storm_of(id);
            const Group *g = s.group(group);
            std::printf("    %s %llu: start %.4f end %.4f, peak %.0f m/s, landfall node %d of %zu, %d villages, wind there %.0f, dead %.1f, group %d of %.0f people\n",
                        storms::kind_name(st.kind), static_cast<unsigned long long>(id), st.start_years, st.end_years, st.peak_ms, st.landfall, st.track.size(), villages, wind, dead,
                        group, g ? g->population : 0.0);
            std::fflush(stdout);
        }
    }
    if (!wanted) return;
    const std::string path = "build/worlds/storm_" + std::to_string(seed) + ".societas";
    const std::vector<uint8_t> bytes = sim.save();
    std::FILE *f = std::fopen(path.c_str(), "wb");
    REQUIRE(f != nullptr);
    std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
    std::printf("wrote %s at year %.4f\n", path.c_str(), sim.era_years());
}

// What that storm did, measured: the world build/worlds/storm_<seed>.societas run on twice, with its storms and
// without them. STORM_SEEDS=7 STORM_ID=107526 build/sim_tests "-tc=storms: what one storm did*" --no-skip
TEST_CASE("storms: what one storm did (diagnostic)" * doctest::skip(true)) {
    const char *seed = std::getenv("STORM_SEEDS");
    const char *id_env = std::getenv("STORM_ID");
    REQUIRE(seed != nullptr);
    REQUIRE(id_env != nullptr);
    const uint64_t wanted = std::strtoull(id_env, nullptr, 10);
    std::FILE *f = std::fopen(("build/worlds/storm_" + std::string(seed) + ".societas").c_str(), "rb");
    REQUIRE(f != nullptr);
    std::vector<uint8_t> bytes;
    uint8_t part[65536];
    for (size_t n = 0; (n = std::fread(part, 1, sizeof part, f)) > 0;) bytes.insert(bytes.end(), part, part + n);
    std::fclose(f);
    for (const bool storms_on : {true, false}) {
        Simulation sim;
        std::string error;
        REQUIRE(sim.load(bytes.data(), bytes.size(), error));
        sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        if (!storms_on) const_cast<SocietyWorld &>(sim.society_world()).set_storms(nullptr);
        const double from = sim.era_years();
        std::vector<storm_lore::Strike> seen;
        for (const double after : {0.0, 0.1, 0.5, 1.0, 2.0, 5.0}) {
            sim.apply(Command::set_speed(society::kSeasonSpeed));
            while (sim.era_years() < from + after) {
                if (sim.paused()) sim.apply(Command::set_paused(false));
                sim.step();
                for (const storm_lore::Strike &k : sim.society().stormlore.recent)
                    if (k.storm == wanted && std::none_of(seen.begin(), seen.end(), [&](const auto &o) { return o.group == k.group; })) seen.push_back(k);
            }
            const Society &s = sim.society();
            double store = 0.0;
            for (const Group &g : s.groups) store += g.stores;
            std::printf("%s year %.2f: %.0f people in %zu places, stores %.0f\n", storms_on ? "with   " : "without", sim.era_years(), s.population(), s.groups.size(), store);
        }
        for (const storm_lore::Strike &k : seen)
            std::printf("  struck: group %d at year %.4f, wind %.0f m/s, dead %.1f, stores lost %.1f, crop lost %.0f%%, record %d\n", k.group, k.years, k.wind_ms, k.dead, k.lost,
                        100.0 * k.crop, k.record);
        for (const RecordEntry &e : sim.society().record)
            if (e.years >= from && e.kind == RecordKind::Storm) std::printf("  record: [%.3f] %s | %s | %s | %s | %s\n", e.years, e.title.c_str(), e.text.c_str(), e.cause.c_str(), e.effect.c_str(), e.next.c_str());
        std::fflush(stdout);
    }
}
