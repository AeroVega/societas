#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/simulation.h"
#include "societas/sim/street_life.h"

using namespace societas;

namespace {

const char *kNames[] = {"ordinary", "thriving", "lean", "struck", "mending"};
const char *kCauses[] = {"-", "drought", "flood", "cold", "crowding", "storm", "raid", "hunger"};

std::vector<uint8_t> file_of(const char *path) {
    std::vector<uint8_t> bytes;
    if (FILE *f = std::fopen(path, "rb")) {
        uint8_t buf[1 << 16];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), f)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
        std::fclose(f);
    }
    return bytes;
}

}  // namespace

// How often each condition holds in a grown world, season by season, and which places to look at:
// STREET_SAVE=<world>, STREET_SEASONS=<n>.
TEST_CASE("street life: survey a saved world (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("STREET_SAVE");
    REQUIRE(path);
    const std::vector<uint8_t> bytes = file_of(path);
    Simulation sim;
    std::string error;
    REQUIRE_MESSAGE(sim.load(bytes.data(), bytes.size(), error), error);
    const int seasons = std::getenv("STREET_SEASONS") ? std::atoi(std::getenv("STREET_SEASONS")) : 24;
    std::map<std::pair<int, int>, int> seen;
    std::map<int, std::string> path_of;
    std::vector<double> food, rivers, trade, craft, met, stores;
    long all = 0;
    int64_t season = -1;
    sim.apply(Command::set_speed(5));  // a season a second
    for (int k = 0; k < seasons;) {
        const Society &s = sim.society();
        if (s.season != season) {
            season = s.season;
            ++k;
            for (const Group &g : s.groups) {
                if (g.survival.mobile()) continue;
                const bool on_river = sim.society_world().drainage().river(g.cell);
                const street::Reading r = street::read(s, g, on_river, sim.era_years());
                ++seen[{static_cast<int>(r.condition), static_cast<int>(r.cause)}];
                ++all;
                food.push_back(g.food_year);
                trade.push_back(g.trade_avg / g.population);
                craft.push_back(g.econ.craft);
                met.push_back(std::min({g.econ.salt_met, g.econ.timber_met, g.econ.fiber_met}));
                stores.push_back(g.stores / g.population);
                if (on_river) rivers.push_back(g.season_river);
                path_of[g.id] += "OTLSM"[static_cast<int>(r.condition)];
                if (r.condition == street::Condition::Struck || (k == seasons && r.condition != street::Condition::Ordinary))
                    std::printf("%8.2f %5d %-14s pop %5.0f %s %s %.2f river %.2f rain %.2f food %.2f stores %.2f\n", sim.era_years(), g.id,
                                g.name.c_str(), g.population, kNames[static_cast<int>(r.condition)], kCauses[static_cast<int>(r.cause)],
                                r.strength, g.season_river, g.season_rain, g.food_year, g.stores / g.population);
            }
        }
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
    }
    for (const auto &[key, n] : seen)
        std::printf("%-9s %-9s %6d  %5.1f%%\n", kNames[key.first], kCauses[key.second], n, 100.0 * n / all);
    const std::pair<const char *, std::vector<double> *> figures[] = {
        {"food_year", &food}, {"river", &rivers}, {"trade a head", &trade}, {"craft", &craft}, {"needs met", &met}, {"stores", &stores}};
    for (const auto &[name, v] : figures) {
        std::sort(v->begin(), v->end());
        std::printf("quantiles %-13s", name);
        for (const double q : {0.05, 0.25, 0.5, 0.75, 0.9, 0.97}) std::printf(" %6.2f", v->empty() ? 0.0 : (*v)[size_t(q * (v->size() - 1))]);
        std::printf("\n");
    }
    for (const auto &[id, text] : path_of) std::printf("path %d %s\n", id, text.c_str());
}

namespace {

// A settled farming village with nothing the matter, on a river, in a world of its own.
struct Village {
    Society s;
    Village() {
        s.groups.emplace_back();
        Group &g = s.groups[0];
        g.id = 7;
        g.cell = 3;
        g.population = 200.0;
        g.way = Way::Farming;
        g.survival.home = Home::Village;
        g.food_year = 1.3;
        g.ration_ahead = 1.0;
        g.trade_avg = 20.0;
        g.well_seasons = 3;
    }
    Group &g() { return s.groups[0]; }
    street::Reading at(double now = 100.0, bool river = true) const { return street::read(s, s.groups[0], river, now); }
    void strike(double when, float lost, float dead = 0.0f) {
        storm_lore::Strike k;
        k.group = 7;
        k.cell = 3;
        k.years = when;
        k.lost = lost;
        k.dead = dead;
        s.stormlore.recent.push_back(k);
    }
};

}  // namespace

TEST_CASE("street life: a village with nothing the matter goes about its day") {
    Village v;
    const street::Reading r = v.at();
    CHECK(r.condition == street::Condition::Ordinary);
    CHECK(r.cause == street::Cause::None);
    CHECK_FALSE(r.short_of_food);
    CHECK(r.high_water == 0.0);
}

TEST_CASE("street life: thriving takes years of plenty and goods changing hands") {
    Village v;
    v.g().food_year = 1.9;
    v.g().well_seasons = 12;
    v.g().trade_avg = 200.0;
    CHECK(v.at().condition == street::Condition::Thriving);
    SUBCASE("not without trade") {
        v.g().trade_avg = 10.0;
        CHECK(v.at().condition == street::Condition::Ordinary);
    }
    SUBCASE("not soon after hunger") {
        v.g().well_seasons = 2;
        CHECK(v.at().condition == street::Condition::Ordinary);
    }
    SUBCASE("not for people on the move") {
        v.g().survival.home = Home::Camp;
        CHECK(v.at().condition == street::Condition::Ordinary);
    }
}

TEST_CASE("street life: of two conditions the one people act on first is read") {
    Village v;
    Group &g = v.g();
    g.food_year = 0.2;
    g.hunger = 0.4;
    CHECK(v.at().condition == street::Condition::Lean);
    CHECK(v.at().hungry);
    // The river over the flood ground comes before hunger, and hunger is still told beside it.
    g.season_river = 2.6;
    street::Reading r = v.at();
    CHECK(r.condition == street::Condition::Struck);
    CHECK(r.cause == street::Cause::Flood);
    CHECK(r.hungry);
    CHECK(r.high_water > 0.5);
    // A storm this season comes before the river, and raiders after the storm before the storm.
    v.strike(99.9, 20.0f);
    CHECK(v.at().cause == street::Cause::Storm);
    g.raided_years = 99.95;
    CHECK(v.at().cause == street::Cause::Raid);
    g.raided_years = 99.85;
    CHECK(v.at().cause == street::Cause::Storm);
}

TEST_CASE("street life: high water only reaches those who live where it stands") {
    Village v;
    v.g().season_river = 2.6;
    CHECK(v.at().cause == street::Cause::Flood);
    CHECK(v.at(100.0, false).condition == street::Condition::Ordinary);
    v.g().above_flood_years = 50.0;
    CHECK(v.at().condition == street::Condition::Ordinary);
    CHECK(v.at().high_water == 0.0);
}

TEST_CASE("street life: a blow is struck, then mended, then past") {
    Village v;
    v.strike(100.0, 20.0f);
    CHECK(v.at(100.0).condition == street::Condition::Struck);
    CHECK(v.at(100.0 + street::kFreshYears).condition == street::Condition::Struck);
    const street::Reading early = v.at(100.3), late = v.at(100.9);
    CHECK(early.condition == street::Condition::Mending);
    CHECK(early.cause == street::Cause::Storm);
    CHECK(late.strength < early.strength);
    CHECK(v.at(101.1).condition == street::Condition::Ordinary);
    // Hunger while mending is hunger.
    v.g().hunger = 0.4;
    CHECK(v.at(100.3).condition == street::Condition::Lean);
    // And a storm that is still to come, or cost them nothing, is no blow.
    Village calm;
    calm.strike(100.0, 0.0f);
    CHECK(calm.at(100.1).condition == street::Condition::Ordinary);
    calm.strike(105.0, 50.0f);
    CHECK(calm.at(100.1).condition == street::Condition::Ordinary);
}

TEST_CASE("street life: hunger leaves a year of mending behind it") {
    Village v;
    v.g().ate_recent = 0.8;
    const street::Reading r = v.at();
    CHECK(r.condition == street::Condition::Mending);
    CHECK(r.cause == street::Cause::Hunger);
    v.g().ate_recent = 0.99;
    CHECK(v.at().condition == street::Condition::Ordinary);
    v.g().year_flood = 0.2;
    CHECK(v.at().cause == street::Cause::Flood);
    CHECK(v.at().condition == street::Condition::Mending);
}

TEST_CASE("street life: a reading is the same after a save, and changes nothing") {
    Land land{6};
    SocietyWorld world;
    const int cell = land.at(0.0, 0.0);
    land.rain[cell] = 650.0f;
    land.world(world);
    Species sp = species_at(land);
    Society s = farming_society(world, sp);
    Group &g = add_group(s, world, cell, 200.0, 1.2, 0);
    g.way = Way::Farming;
    g.season_river = 2.6;
    const int32_t id = g.id;
    const auto bytes = [](const Society &of) {
        ByteWriter w;
        of.save(w);
        return w.bytes();
    };
    const auto before = bytes(s);
    const double now = s.season_start_years;
    const street::Reading a = street::read(s, *s.group(id), true, now);
    CHECK(bytes(s) == before);
    CHECK(a.condition == street::Condition::Struck);
    Society again;
    ByteReader r(before.data(), before.size());
    REQUIRE(again.load(r, land.grid->cell_count()));
    REQUIRE(again.group(id));
    const street::Reading b = street::read(again, *again.group(id), true, now);
    CHECK(b.condition == a.condition);
    CHECK(b.cause == a.cause);
    CHECK(b.strength == doctest::Approx(a.strength));
    CHECK(b.high_water == doctest::Approx(a.high_water));
}

TEST_CASE("street life: a storm opens homes by its wind and the repairs follow the seasons") {
    Village v;
    const auto homes = [&](double now) { return street::storm_homes(v.s, v.g(), now); };
    CHECK(homes(100.0).share == 0.0);
    v.strike(100.0, 20.0f);
    storm_lore::Strike &k = v.s.stormlore.recent[0];
    k.storm = 41;
    k.wind_ms = 41.0f;
    const double some = homes(100.1).share;
    CHECK(some > 0.15);
    CHECK(some < 0.35);
    CHECK(homes(100.1).season == 0);
    CHECK(homes(100.3).season == 1);
    CHECK(homes(100.9).season == 3);
    CHECK(homes(100.9).share == some);  // the same homes, further on
    CHECK(homes(101.1).share == 0.0);
    // They have holes in their roofs whatever else presses harder.
    v.g().hunger = 0.4;
    v.g().food_year = 0.2;
    CHECK(v.at(100.3).condition == street::Condition::Lean);
    CHECK(homes(100.3).share == some);
    k.wind_ms = 60.0f;
    CHECK(homes(100.1).share > 0.8);
    v.g().culture.use[culture::kMasonry] = 1.0f;
    CHECK(homes(100.1).share < 0.6);
    // A lighter storm after it doesn't make the great one's damage good.
    v.strike(100.2, 5.0f);
    v.s.stormlore.recent[1].storm = 42;
    v.s.stormlore.recent[1].wind_ms = 36.0f;
    CHECK(homes(100.3).storm == 41u);
    v.g().survival.home = Home::Camp;
    CHECK(homes(100.1).share == 0.0);
}
