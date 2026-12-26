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
