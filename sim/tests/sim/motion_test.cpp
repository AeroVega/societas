// Peoples in motion (sprint 9): the land each people uses, routes' traffic,
// peoples that part when contact is lost, and war.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

bool adjacent(const HexGrid &g, int a, int b) {
    for (int e = g.neighbor_begin(a); e < g.neighbor_end(a); ++e)
        if (g.neighbor(e) == b) return true;
    return false;
}

// A cell two steps from `a` (not next to it), on land.
int two_away(const Land &l, int a) {
    const HexGrid &g = *l.grid;
    for (int e = g.neighbor_begin(a); e < g.neighbor_end(a); ++e) {
        const int k = g.neighbor(e);
        for (int f = g.neighbor_begin(k); f < g.neighbor_end(k); ++f) {
            const int j = g.neighbor(f);
            if (j != a && !adjacent(g, a, j) && l.on_land(j)) return j;
        }
    }
    return -1;
}

int index_of(const LandUse &u, int cell) {
    for (size_t i = 0; i < u.cell.size(); ++i)
        if (u.cell[i] == cell) return static_cast<int>(i);
    return -1;
}

}  // namespace

// --- Phase 2: the land each people uses ---------------------------------------------------------

TEST_CASE("a people's land is where its villages live and work; empty land stays no one's, sea too") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int a = l.at(0.0, 0.0);
    add_group(s, w, a, 2000.0, 1.0, 0);
    const LandUse u = land_use(s.groups, *l.grid, l.elev, 0.0);
    const HexGrid &g = *l.grid;
    REQUIRE(index_of(u, a) >= 0);
    CHECK(u.people[index_of(u, a)] == 0);
    CHECK(u.other[index_of(u, a)] == -1);
    int ring = 0;
    for (int e = g.neighbor_begin(a); e < g.neighbor_end(a); ++e) {
        const int k = g.neighbor(e);
        CHECK(index_of(u, k) >= 0);  // the land the village works
        ++ring;
    }
    // Nothing else: the village and the land it works, no more.
    CHECK(static_cast<int>(u.cell.size()) == 1 + ring);
    const int far = l.at(600.0, 0.0);
    CHECK(index_of(u, far) < 0);
    // Every outline edge bounds a cell the people uses, against one it doesn't.
    REQUIRE(!u.edge_a.empty());
    for (size_t i = 0; i < u.edge_a.size(); ++i) CHECK(index_of(u, u.edge_inside[i]) >= 0);

    // A village on the coast: the sea beside it is no one's.
    Land coast;
    int shore = -1;
    for (int c = 0; c < coast.grid->cell_count() && shore < 0; ++c) {
        if (!coast.on_land(c)) continue;
        for (int e = coast.grid->neighbor_begin(c); e < coast.grid->neighbor_end(c); ++e)
            if (!coast.on_land(coast.grid->neighbor(e))) shore = c;
    }
    REQUIRE(shore >= 0);
    std::vector<Group> one(1);
    one[0].cell = shore;
    one[0].population = 500.0;
    const LandUse cu = land_use(one, *coast.grid, coast.elev, 0.0);
    for (const int c : cu.cell) CHECK(coast.on_land(c));
}

TEST_CASE("land two peoples both work is mixed; land between far villages is no one's") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Kesh");
    const int a = l.at(0.0, 0.0);
    const int b = two_away(l, a);
    REQUIRE(b >= 0);
    add_group(s, w, a, 2000.0, 1.0, 0);
    add_group(s, w, b, 2000.0, 1.0, 1);
    const LandUse u = land_use(s.groups, *l.grid, l.elev, 0.0);
    const HexGrid &g = *l.grid;
    int mixed = 0;
    for (int e = g.neighbor_begin(a); e < g.neighbor_end(a); ++e) {
        const int k = g.neighbor(e);
        if (!adjacent(g, k, b)) continue;
        const int i = index_of(u, k);
        REQUIRE(i >= 0);
        CHECK(((u.people[i] == 0 && u.other[i] == 1) || (u.people[i] == 1 && u.other[i] == 0)));
        ++mixed;
    }
    CHECK(mixed >= 1);
    // Each village's own district is its people's alone.
    CHECK(u.people[index_of(u, a)] == 0);
    CHECK(u.other[index_of(u, a)] == -1);
    CHECK(u.people[index_of(u, b)] == 1);
    CHECK(u.other[index_of(u, b)] == -1);
    // Far apart, nothing between them is anyone's, and nothing is mixed.
    Society far = farming_society(w, sp);
    add_people(far, l.home, "Kesh");
    add_group(far, w, a, 2000.0, 1.0, 0);
    add_group(far, w, l.at(700.0, 0.0), 2000.0, 1.0, 1);
    const LandUse fu = land_use(far.groups, *l.grid, l.elev, 0.0);
    for (const int32_t o : fu.other) CHECK(o == -1);
    CHECK(index_of(fu, l.at(350.0, 0.0)) < 0);
}

// --- Phase 2: a route's traffic -----------------------------------------------------------------

TEST_CASE("a route's traffic is the food it carried last year: busy in a lean year, nothing once no one needs it") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int a = l.at(0.0, 0.0), b = l.at(330.0, 0.0);
    add_people(s, w.grid().center(b), "Kesh");
    const int32_t rich = add_group(s, w, a, 2000.0, 1.5, 0).id;
    const int32_t hungry = add_group(s, w, b, 2000.0, 1.0, 1).id;
    run(s, w, sp, 1.0);
    REQUIRE(s.contacts.size() == 1);
    CHECK(s.contacts[0].carried_last == 0.0);  // they met; nothing carried yet
    // A lean year for the second people.
    for (Group &g : s.groups) {
        if (g.id == hungry) {
            g.stores = 0.1 * g.population;
            g.food_year = 0.4;
        }
        if (g.id == rich) g.stores = 1.5 * g.population;
    }
    advance_society(s, w, sp, s.season_end_years());
    const double carried = s.contacts[0].food_ab + s.contacts[0].food_ba;
    REQUIRE(carried > 50.0);
    run(s, w, sp, 1.0);  // the year turns: what the route carried is its traffic
    const double busy = s.contacts[0].carried_last;
    CHECK(busy >= carried);
    // Saved and loaded, the traffic is the same.
    ByteWriter wr;
    s.save(wr);
    Society back;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(back.load(rd, l.grid->cell_count()));
    REQUIRE(back.contacts.size() == 1);
    CHECK(back.contacts[0].carried_last == s.contacts[0].carried_last);
    // Plenty on both sides: no one needs food, the route goes quiet.
    for (int y = 0; y < 3; ++y) {
        for (Group &g : s.groups) {
            g.stores = 1.5 * g.population;
            g.food_year = 1.5;
        }
        run(s, w, sp, 1.0);
    }
    INFO("busy " << busy << ", later " << s.contacts[0].carried_last);
    CHECK(s.contacts[0].carried_last < 0.1 * busy);
}
