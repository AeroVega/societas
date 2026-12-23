// Where new places are founded beside the ones already there (settlements.h, namespace founding), how the people
// of a district live over it (namespace outlying), and that a world saved before those rules keeps its places.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/settlements.h"
#include "societas/sim/simulation.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::detail;

namespace {

LandYield country(double people_km2, bool water) {
    LandYield y;
    y.area_km2 = 780.0;
    y.forage = people_km2 * y.area_km2;
    y.land = y.settle = true;
    y.river = water;
    return y;
}

std::vector<uint8_t> read_file(const char *path) {
    std::vector<uint8_t> bytes;
    if (std::FILE *f = std::fopen(path, "rb")) {
        std::fseek(f, 0, SEEK_END);
        bytes.resize(static_cast<size_t>(std::ftell(f)));
        std::fseek(f, 0, SEEK_SET);
        if (std::fread(bytes.data(), 1, bytes.size(), f) != bytes.size()) bytes.clear();
        std::fclose(f);
    }
    return bytes;
}

// Every place: who it is, where it stands, what it has been, how many live there and what it is called.
uint64_t places_print(const Society &s) {
    uint64_t h = kFnvOffset;
    for (const Group &g : s.groups) {
        const int32_t n[4] = {g.id, g.cell, g.best_rank, g.rank};
        fnv1a(h, n, sizeof(n));
        fnv1a(h, &g.population, sizeof(g.population));
        fnv1a(h, g.name.data(), g.name.size());
    }
    return h;
}

}  // namespace

TEST_CASE("founding: watered, easy, good land takes neighbours and thin or hard land keeps them off") {
    using founding::kEasyDays;
    using founding::kHardDays;
    const double easy = 0.5 * kEasyDays, hard = kHardDays + 0.2;
    const LandYield rich_river = country(1.3 * founding::kRich, true), rich = country(1.3 * founding::kRich, false);
    const LandYield plain_river = country(0.8 * founding::kGood, true), plain = country(0.8 * founding::kGood, false);
    const LandYield thin = country(0.5 * founding::kThin, false), thin_river = country(0.5 * founding::kThin, true);

    CHECK(elbow_room(rich_river, easy, true, false) > elbow_room(rich, easy, true, false));
    CHECK(elbow_room(rich_river, easy, true, false) > elbow_room(plain_river, easy, true, false));
    CHECK(elbow_room(plain_river, easy, true, false) > elbow_room(plain, easy, true, false));
    CHECK(elbow_room(plain, easy, true, false) == 0);   // free country on every side
    CHECK(elbow_room(thin, easy, true, false) == -1);   // and two districts of it here
    CHECK(elbow_room(thin_river, easy, true, false) > elbow_room(thin, easy, true, false));  // an oasis
    // A market feeds some who live beside it, where the way is easy; hard ground costs a neighbour.
    CHECK(elbow_room(plain, easy, true, true) == elbow_room(plain, easy, true, false) + 1);
    CHECK(elbow_room(rich_river, hard, true, true) < elbow_room(rich_river, easy, true, false));
    // Before anyone sows, and in a people's first generations, free country on every side however rich.
    CHECK(elbow_room(rich_river, easy, false, true) == 0);
    for (double food : {0.2, 2.0, 5.0, 40.0, 400.0})
        for (bool water : {false, true}) {
            const int room = elbow_room(country(food, water), easy, true, true);
            CHECK(room >= -1);
            CHECK(room <= founding::kMostNeighbours);
        }
}

TEST_CASE("founding: settlers stay off land that is lived on or worked, and a district fills as its land allows") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Society s;
    const int cell = l.at(0.0, 0.0);
    // The first generations have the pick of the country: nothing but free land on every side will do, and
    // they weigh nothing but what it feeds.
    CHECK_FALSE(taken_land(s).established);
    s.cultivation = true;
    s.season = founding::kPioneerYears * people::kSeasons - 1;
    TakenLand taken = taken_land(s);
    CHECK_FALSE(taken.established);
    CHECK(founding_draw(w, taken, cell) == 1.0);
    const int beside = l.grid->neighbor(l.grid->neighbor_begin(cell));
    taken.take(beside);
    CHECK_FALSE(open_to_settlers(w, taken, cell));
    ++s.season;
    taken = taken_land(s);
    REQUIRE(taken.established);
    CHECK(open_to_settlers(w, taken, cell));
    taken.take(cell);
    CHECK_FALSE(open_to_settlers(w, taken, cell));
    taken.release(cell);
    CHECK(taken.cells.empty());

    // One neighbour more each time: open until the land's room is used up, and never again after that.
    const int room = elbow_room(w.land(cell), w.travel(cell), true, false);
    int neighbours = 0;
    for (int e = l.grid->neighbor_begin(cell); e < l.grid->neighbor_end(cell); ++e) {
        taken.take(l.grid->neighbor(e));
        CHECK(open_to_settlers(w, taken, cell) == (++neighbours <= room));
    }
    CHECK(neighbours > room);  // it does fill
}

TEST_CASE("outlying: a district's people add up over its main place and its hamlets, and none vanish at a rank") {
    double last_main = 0.0;
    int last_places = 0;
    for (double people = 5.0; people < 400000.0; people *= 1.07) {
        const double here = main_place_people(people);
        const int n = outlying_places(people);
        CHECK(here > 0.0);
        CHECK(here <= people);
        CHECK(here > last_main);        // growth never empties the main place
        CHECK(n >= last_places);        // nor gives up a hamlet
        CHECK(n <= outlying::kMost);
        double away = 0.0;
        for (int k = 0; k < n; ++k) {
            away += outlying_people(people, n, k);
            CHECK(outlying_people(people, n, k) < here);
        }
        if (n > 0) CHECK(here + away == doctest::Approx(people));
        last_main = here;
        last_places = n;
    }
    CHECK(outlying_places(outlying::kAlone) == 0);
}

TEST_CASE("a world saved by version 51 opens with every place where it stood") {
    // sim/tests/data/settled_v51.societas: 900 years of a small planet, saved by the build before version 52
    // (main at 3af730d). What it held then:
    constexpr size_t kPlaces = 171, kRecords = 240;
    constexpr uint64_t kPrint = 0x9b59eafc78f5367ull;

    const std::vector<uint8_t> old = read_file("sim/tests/data/settled_v51.societas");
    REQUIRE_MESSAGE(!old.empty(), "run the tests from the repository's root");
    Simulation sim;
    std::string error;
    REQUIRE_MESSAGE(sim.load(old.data(), old.size(), error), error);
    CHECK(sim.society().groups.size() == kPlaces);
    CHECK(sim.society().record.size() == kRecords);
    CHECK(places_print(sim.society()) == kPrint);
    for (const Group &g : sim.society().groups) {
        CHECK(g.site_rule == 0);          // drawn where it was drawn before
        CHECK(g.peak >= g.population);
    }

    // Written again it is a version 52 save of the same world.
    const std::vector<uint8_t> bytes = sim.save();
    Simulation again;
    REQUIRE_MESSAGE(again.load(bytes.data(), bytes.size(), error), error);
    CHECK(places_print(again.society()) == kPrint);
    CHECK(again.state_hash() == sim.state_hash());

    // Played on, the settled places stay where they are; what is founded from now on chooses its ground.
    std::vector<std::pair<int32_t, int32_t>> settled;
    for (const Group &g : sim.society().groups)
        if (!g.survival.mobile()) settled.emplace_back(g.id, g.cell);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double until = sim.time_years() + 40.0;
    while (sim.time_years() < until) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
    }
    int moved = 0, still = 0, founded = 0;
    for (const Group &g : sim.society().groups) {
        const auto was = std::find_if(settled.begin(), settled.end(), [&](const auto &p) { return p.first == g.id; });
        if (was == settled.end()) {
            founded += g.site_rule == towns::kSiteRule;
            continue;
        }
        moved += was->second != g.cell;
        still += g.site_rule == 0;
    }
    CHECK(moved == 0);
    CHECK(still > 0);
    CHECK(founded > 0);
}
