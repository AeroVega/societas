// Peoples in motion (sprint 9): the land each people uses, routes' traffic,
// peoples that part when contact is lost, and war.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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

// A cell two steps from `a` (not next to it), on land, sharing as many
// neighbours with it as any (two, on a hex grid).
int two_away(const Land &l, int a) {
    const HexGrid &g = *l.grid;
    int best = -1, best_shared = 0;
    for (int e = g.neighbor_begin(a); e < g.neighbor_end(a); ++e) {
        const int k = g.neighbor(e);
        for (int f = g.neighbor_begin(k); f < g.neighbor_end(k); ++f) {
            const int j = g.neighbor(f);
            if (j == a || adjacent(g, a, j) || !l.on_land(j)) continue;
            int shared = 0;
            for (int h = g.neighbor_begin(j); h < g.neighbor_end(j); ++h) shared += adjacent(g, a, g.neighbor(h)) ? 1 : 0;
            if (shared > best_shared) {
                best_shared = shared;
                best = j;
            }
        }
    }
    return best;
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

// Sprint 12 (review F4.2): a district three peoples work keeps all three; the
// third used to be dropped, from the borders and from any war over that land.
TEST_CASE("land three peoples work keeps all three") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Kesh");
    add_people(s, l.home, "Vor");
    const HexGrid &g = *l.grid;
    const int x = l.at(0.0, 0.0);
    // Three of its neighbours that don't touch each other: every other one round it.
    std::vector<int> around;
    for (int e = g.neighbor_begin(x); e < g.neighbor_end(x); ++e) around.push_back(g.neighbor(e));
    REQUIRE(around.size() >= 6);
    for (int k = 0; k < 3; ++k) {
        REQUIRE(l.on_land(around[2 * k]));
        add_group(s, w, around[2 * k], 2000.0, 1.0, k);
    }
    const LandUse u = land_use(s.groups, g, l.elev, 0.0);
    const int i = index_of(u, x);
    REQUIRE(i >= 0);
    for (int p = 0; p < 3; ++p) CHECK(u.uses_at(i, p));
    CHECK(u.shares_at(i, 0, 1));
    CHECK(u.shares_at(i, 0, 2));
    CHECK(u.shares_at(i, 1, 2));
    CHECK(u.more_begin[i + 1] - u.more_begin[i] == 1);
    // Each of the three outlines its land there.
    for (int p = 0; p < 3; ++p) {
        bool edged = false;
        for (size_t k = 0; k < u.edge_inside.size(); ++k) edged = edged || (u.edge_inside[k] == x && u.edge_people[k] == p);
        CHECK(edged);
    }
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

TEST_CASE("herders' land reaches two steps over land, never across a strait") {
    Land l;
    const HexGrid &g = *l.grid;
    const int a = l.at(0.0, 0.0);
    // A strait: one neighbour of the village is sea. The district beyond it,
    // next to no other of the village's neighbours, is across the water.
    const int k = g.neighbor(g.neighbor_begin(a));
    l.elev[k] = -200.0f;
    int beyond = -1;
    for (int f = g.neighbor_begin(k); f < g.neighbor_end(k) && beyond < 0; ++f) {
        const int j = g.neighbor(f);
        if (j == a || adjacent(g, a, j) || !l.on_land(j)) continue;
        int via_land = 0;
        for (int h = g.neighbor_begin(j); h < g.neighbor_end(j); ++h) {
            const int m = g.neighbor(h);
            via_land += m != k && adjacent(g, a, m) && l.on_land(m) ? 1 : 0;
        }
        if (via_land == 0) beyond = j;
    }
    REQUIRE(beyond >= 0);
    std::vector<Group> herd(1);
    herd[0].cell = a;
    herd[0].population = 2000.0;
    herd[0].way = Way::Herding;
    const LandUse u = land_use(herd, g, l.elev, 0.0);
    CHECK(index_of(u, k) < 0);       // the sea is no one's
    CHECK(index_of(u, beyond) < 0);  // nor the shore across it
    // Two steps out over land, the herds do reach.
    int far = 0;
    for (const int32_t c : u.cell) far += c != a && !adjacent(g, a, c) ? 1 : 0;
    CHECK(far > 0);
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

// --- Phase 3: a split you can understand --------------------------------------------------------

namespace {

int people_records(const Society &s) {
    int n = 0;
    for (const RecordEntry &e : s.record) n += e.title.rfind("A people of their own", 0) == 0 ? 1 : 0;
    return n;
}

int drift_records(const Society &s) {
    int n = 0;
    for (const RecordEntry &e : s.record) n += e.kind == RecordKind::People && e.title.rfind("Drifting apart", 0) == 0 ? 1 : 0;
    return n;
}

// The land the mountain cases share: a ridge 330 km east of the homeland, and
// beyond it, optionally, dry grass where people herd.
void mountain_land(Land &l, bool dry_beyond, bool ridge = true) {
    if (ridge) l.band(330.0, 280.0, [&](int c) { l.elev[c] = 3500.0f; });
    if (dry_beyond)
        for (int c = 0; c < l.grid->cell_count(); ++c)
            if (l.on_land(c) && l.x(c) > 470.0) l.rain[c] = 300.0f;
}

}  // namespace

TEST_CASE("a long, well-connected river corridor stays one people, however far it reaches") {
    Land l;
    // A valley along the x axis, falling east to the sea: a river runs its length.
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (l.on_land(c)) {
            l.elev[c] = static_cast<float>(60.0 + 0.35 * (1650.0 - l.x(c)) + 1.5 * std::fabs(l.y(c)));
            l.rain[c] = 900.0f;
        }
    SocietyWorld w;
    l.world(w);
    int river = 0, along = 0;
    for (double x = -1200.0; x <= 1300.0; x += 110.0) {
        ++along;
        river += w.drainage().river(l.at(x, 0.0)) ? 1 : 0;
    }
    INFO("river cells along the corridor: " << river << " of " << along);
    REQUIRE(river * 2 >= along);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    for (double x = -1320.0; x <= 1330.0; x += 220.0) add_group(s, w, l.at(x, 0.0), 1500.0, 1.0);
    // Its ends lie 1,300 km from the homeland each way: far, but the river makes the way quick.
    CHECK(angle_between(l.grid->center(l.at(1320.0, 0.0)), l.home) * Land::R > 1200.0);
    run(s, w, sp, 300.0);
    INFO("peoples " << s.peoples.size() << ", groups " << s.groups.size());
    CHECK(s.peoples.size() == 1);
    CHECK(people_records(s) == 0);
    for (const Group &g : s.groups) CHECK(g.apart_since < 0.0);
}

TEST_CASE("a short mountain crossing: out of touch, the far side takes up herding, and after that a people of its own") {
    Land l;
    mountain_land(l, true);
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_group(s, w, l.at(0.0, 0.0), 1500.0, 1.0);
    const int far_cell = herding_cell(l, w, 660.0, 0.0);
    REQUIRE(far_cell >= 0);
    const int32_t far = add_group(s, w, far_cell, 800.0, 1.0).id;
    REQUIRE(s.group(far)->way == Way::Herding);
    run(s, w, sp, 40.0);
    // Out of touch, and living differently: the record says so before anything parts.
    CHECK(s.peoples.size() == 1);
    CHECK(drift_records(s) == 1);
    const Group *g = s.group(far);
    REQUIRE(g != nullptr);
    CHECK(g->apart_since >= 0.0);
    CHECK((g->divergence & peoples::kPracticeWay) != 0);
    // Saved and loaded mid-drift, the history goes on the same.
    ByteWriter wr;
    s.save(wr);
    Society copy;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(copy.load(rd, l.grid->cell_count()));
    Species sp2 = sp;
    run(s, w, sp, 100.0);
    run(copy, w, sp2, 100.0);
    ByteWriter a, b;
    s.save(a);
    copy.save(b);
    CHECK(a.bytes() == b.bytes());
    INFO("peoples " << s.peoples.size());
    REQUIRE(s.peoples.size() >= 2);
    CHECK(s.peoples[1].barrier == "the mountains");
    CHECK(s.peoples[1].way == LifeWay::Herders);
    const RecordEntry *e = last_of(s, RecordKind::People);
    REQUIRE(e != nullptr);
    CHECK(e->title.rfind("A people of their own", 0) == 0);
    CHECK(e->cause.find("mountains") != std::string::npos);
    CHECK(e->cause.find("herders") != std::string::npos);
    // The drift was told before the parting.
    int drift_at = -1, people_at = -1;
    for (size_t i = 0; i < s.record.size(); ++i) {
        if (s.record[i].title.rfind("Drifting apart", 0) == 0 && drift_at < 0) drift_at = static_cast<int>(i);
        if (s.record[i].title.rfind("A people of their own", 0) == 0) people_at = static_cast<int>(i);
    }
    CHECK((drift_at >= 0 && people_at > drift_at));
    CHECK(s.record[people_at].cause_record == s.record[drift_at].id);  // the parting traces back to the drift
}

TEST_CASE("out of touch across the mountains but living the same way: still one people") {
    Land l;
    mountain_land(l, false);
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_group(s, w, l.at(0.0, 0.0), 1500.0, 1.0);
    add_group(s, w, l.at(660.0, 0.0), 800.0, 1.0);
    run(s, w, sp, 200.0);
    INFO("peoples " << s.peoples.size());
    CHECK(s.peoples.size() == 1);
    CHECK(people_records(s) == 0);
    CHECK(drift_records(s) == 0);
}

TEST_CASE("a brief interruption: the way reopens before their ways have long been apart, and they stay one people") {
    Land l;
    mountain_land(l, true);
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_group(s, w, l.at(0.0, 0.0), 1500.0, 1.0);
    const int far_cell = herding_cell(l, w, 660.0, 0.0);
    REQUIRE(far_cell >= 0);
    const int32_t far = add_group(s, w, far_cell, 800.0, 1.0).id;
    run(s, w, sp, 30.0);
    REQUIRE(s.group(far) != nullptr);
    CHECK(s.group(far)->apart_since >= 0.0);
    // The way opens (the test lowers the ridge): villages fill the land between and link them again.
    Land open;
    mountain_land(open, true, false);
    SocietyWorld w2;
    open.world(w2);
    run(s, w2, sp, 170.0);
    INFO("peoples " << s.peoples.size() << ", groups " << s.groups.size());
    CHECK(s.peoples.size() == 1);
    CHECK(people_records(s) == 0);
    for (const Group &g : s.groups) CHECK(g.apart_since < 0.0);
}

// --- Phase 4: one war worth watching ------------------------------------------------------------

namespace {

int titled(const Society &s, const char *prefix) {
    int n = 0;
    for (const RecordEntry &e : s.record) n += e.title.rfind(prefix, 0) == 0 ? 1 : 0;
    return n;
}

// Two peoples side by side: the Folk at the homeland, the Kesh `apart` cells
// to the east (2: they share the land between; 3: they don't). The Kesh go
// hungry while the Folk's stores are full.
struct Neighbours {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    int32_t folk = -1, kesh = -1;
    explicit Neighbours(int apart) {
        l.world(w);
        sp = species_at(l);
        s = farming_society(w, sp);
        const int a = l.at(0.0, 0.0);
        const int b = apart == 2 ? two_away(l, a) : l.at(330.0, 0.0);
        add_people(s, w.grid().center(b), "Kesh");
        folk = add_group(s, w, a, 3000.0, 1.5, 0).id;
        kesh = add_group(s, w, b, 2000.0, 1.0, 1).id;
        run(s, w, sp, 1.0);  // they meet
    }
    void hungry_season() {
        for (Group &g : s.groups) {
            if (g.people == 1) {
                g.stores = 0.05 * g.population;
                g.food_year = 0.35;
            } else {
                g.stores = std::max(g.stores, 1.5 * g.population);
            }
        }
        advance_society(s, w, sp, s.season_end_years());
    }
    const Contact *contact() const { return s.contacts.empty() ? nullptr : &s.contacts.front(); }
};

}  // namespace

TEST_CASE("war: neighbours who share land, one side pressed for seasons, go to war; it shows, costs, and ends") {
    Neighbours n(2);
    REQUIRE(n.contact() != nullptr);
    // The land they share.
    const LandUse u = land_use(n.s.groups, *n.l.grid, n.l.elev, 0.0);
    int shared = 0;
    for (const int32_t o : u.other) shared += o >= 0 ? 1 : 0;
    REQUIRE(shared >= war::kMinCells);
    int season = 0;
    for (; season < 12 && !n.contact()->war; ++season) n.hungry_season();
    INFO("war after " << season << " seasons");
    REQUIRE(n.contact()->war);
    CHECK(season >= war::kPressSeasons);  // not at the first hungry season
    CHECK(titled(n.s, "War:") == 1);
    CHECK(n.contact()->state == ContactState::Raiding);
    CHECK(n.contact()->war_stake >= war::kStake);
    // Saved and loaded mid-war, it goes on the same.
    ByteWriter wr;
    n.s.save(wr);
    Society copy;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(copy.load(rd, n.l.grid->cell_count()));
    ByteWriter again;
    copy.save(again);
    CHECK(again.bytes() == wr.bytes());
    // Sprint 12 (review section 4): and the loaded copy goes on the same,
    // stepped season by season beside the original (the test used to only
    // save it again).
    Neighbours m(2);
    m.s = copy;
    // No trade while it lasts; both sides lose people.
    const double carried = n.contact()->food_total;
    int seasons = 0;
    while (n.contact()->war && seasons < 2 * war::kMaxSeasons) {
        n.hungry_season();
        m.hungry_season();
        ++seasons;
        if (n.contact()->war) {
            CHECK(n.contact()->food_total == carried);
            CHECK(n.contact()->state == ContactState::Raiding);  // never "trading" while at war
        }
    }
    INFO("war lasted " << seasons << " seasons; deaths " << n.contact()->war_deaths_a << " / " << n.contact()->war_deaths_b);
    {
        ByteWriter a, b;
        n.s.save(a);
        m.s.save(b);
        CHECK(a.bytes() == b.bytes());
    }
    REQUIRE(!n.contact()->war);
    CHECK(titled(n.s, "Peace:") == 1);
    CHECK(n.contact()->war_deaths_a + n.contact()->war_deaths_b > 0.0);
    const RecordEntry *peace = last_of(n.s, RecordKind::War);
    REQUIRE(peace != nullptr);
    CHECK(peace->cause_record >= 0);  // it traces back to the war's beginning
    // No new war for a generation, whatever the hunger.
    for (int k = 0; k < 8; ++k) n.hungry_season();
    CHECK(!n.contact()->war);
    CHECK(titled(n.s, "War:") == 1);
}

TEST_CASE("each side's pressure counts on its own: three seasons of one and one of the other is no war") {
    Neighbours n(2);
    REQUIRE(n.contact() != nullptr);
    for (int season = 0; season < war::kPressSeasons - 1; ++season) n.hungry_season();  // the Kesh, pressed
    REQUIRE(!n.contact()->war);
    REQUIRE(n.contact()->pressed_b == war::kPressSeasons - 1);
    // The Kesh are fed; now the Folk go short, for one season.
    for (Group &g : n.s.groups) {
        if (g.people == 0) {
            g.stores = 0.05 * g.population;
            g.food_year = 0.35;
        } else {
            g.stores = std::max(g.stores, 1.5 * g.population);
            g.food_year = std::max(g.food_year, 1.1);
        }
    }
    advance_society(n.s, n.w, n.sp, n.s.season_end_years());
    INFO("pressed: Folk " << n.contact()->pressed_a << ", Kesh " << n.contact()->pressed_b);
    CHECK(!n.contact()->war);
    CHECK(n.contact()->pressed_a <= 1);
    CHECK(titled(n.s, "War:") == 0);
}

TEST_CASE("raids that don't become war: hungry neighbours who share no land raid, and that is all") {
    // Sprint 7's raid: far too many for their land, nothing stored, beside full stores 330 km away.
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int a = l.at(0.0, 0.0), b = l.at(330.0, 0.0);
    add_people(s, w.grid().center(b), "Kesh");
    add_group(s, w, a, 6.0 * w.land(a).farm() / people::kFarmLabour, 0.0, 0);
    add_group(s, w, b, 400.0, 1.5, 1);
    for (int season = 0; season < 16 && s.marks.empty(); ++season) advance_society(s, w, sp, s.season_end_years());
    REQUIRE(!s.contacts.empty());
    CHECK(s.contacts[0].raids >= 1);
    CHECK(titled(s, "War:") == 0);
    CHECK(!s.contacts[0].war);
}

TEST_CASE("the same neighbours, fed before the pressure lasts (rain on their fields), stay at peace") {
    Neighbours n(2);
    n.hungry_season();
    n.hungry_season();  // two seasons pressed: one short of war
    REQUIRE(!n.contact()->war);
    // Their harvest comes in (what rain on their land would do): the pressure goes.
    for (int season = 0; season < 12; ++season) {
        for (Group &g : n.s.groups) {
            g.stores = std::max(g.stores, 1.2 * g.population);
            g.food_year = std::max(g.food_year, 1.1);
        }
        advance_society(n.s, n.w, n.sp, n.s.season_end_years());
    }
    CHECK(!n.contact()->war);
    CHECK(titled(n.s, "War:") == 0);
}

// A diagnostic (run with --no-skip): the default world from the start of
// Part 2, watching, printing each war season by season.
TEST_CASE("wars on the default world (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    int32_t seen = 0;
    double last_print = -1.0;
    const double years = std::getenv("WAR_YEARS") ? std::atof(std::getenv("WAR_YEARS")) : 700.0;
    while (sim.time_years() - t0 < years) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
        const Society &s = sim.society();
        for (const RecordEntry &e : s.record)
            if (e.id >= seen) {
                seen = e.id + 1;
                if (e.kind == RecordKind::War || e.kind == RecordKind::People || e.kind == RecordKind::Raid)
                    std::printf("  y%6.1f %s\n     %s | %s | %s\n", e.years, e.title.c_str(), e.text.c_str(), e.cause.c_str(),
                                e.effect.c_str());
            }
        for (const Contact &c : s.contacts)
            if (c.war && s.season_start_years != last_print) {
                last_print = s.season_start_years;
                double pa = 0.0, pb = 0.0;
                for (const Group &g : s.groups) (g.people == c.a ? pa : g.people == c.b ? pb : pa) += 0.0;
                std::printf("    war %d-%d season %d: shared %d (of %d), strength %.0f / %.0f, deaths %.0f / %.0f, left %d / %d\n", c.a,
                            c.b, c.war_seasons, c.war_cells, c.war_cells_start, c.war_strength_a, c.war_strength_b, c.war_deaths_a,
                            c.war_deaths_b, c.war_left_a, c.war_left_b);
            }
    }
}

// The walkthrough's saves (tools/peoples-in-motion.ps1 runs this): the
// default world (seed 1) from the start of Part 2, watching, saved paused
// at year 100 (a village drifting apart, before it parts) and year 510
// (before the third war, the longest of the first five). Written to build/peoples_in_motion_y100.societas
// and build/peoples_in_motion_y510.societas.
TEST_CASE("peoples in motion: write the walkthrough's saves (tool)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    const std::pair<double, const char *> saves[] = {{100.0, "build/peoples_in_motion_y100.societas"},
                                                     {510.0, "build/peoples_in_motion_y510.societas"}};
    size_t next = 0;
    int32_t seen = 0;
    while (sim.time_years() - t0 < 530.0) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
        if (next < 2 && sim.time_years() - t0 >= saves[next].first) {
            sim.apply(Command::set_paused(true));
            const std::vector<uint8_t> bytes = sim.save();
            sim.apply(Command::set_paused(false));
            FILE *fp = std::fopen(saves[next].second, "wb");
            REQUIRE(fp != nullptr);
            std::fwrite(bytes.data(), 1, bytes.size(), fp);
            std::fclose(fp);
            std::printf("y%.2f SAVED %s\n", sim.time_years() - t0, saves[next].second);
            ++next;
        }
        for (const RecordEntry &e : sim.society().record)
            if (e.id >= seen) {
                seen = e.id + 1;
                if (e.kind == RecordKind::War || e.kind == RecordKind::People)
                    std::printf("  y%6.1f %s\n", e.years, e.title.c_str());
            }
    }
    CHECK(next == 2);
}
