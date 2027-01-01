// Sprint 11: the trade overhaul. Goods made, used, kept and carried; routes
// that form, strengthen, weaken and reroute; seafaring from timber and fiber;
// a sea route that changes what two villages make and depend on, and what
// happens when storms close it.
#include <cmath>
#include <cstdio>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"
#include "../../core/src/sim/stock.h"

using namespace societas;
using namespace societas::economy;

namespace {

double food_kinds(const Group &g) {
    return g.econ.stock[kGrain] + g.econ.stock[kLivestock] + g.econ.stock[kFish] + g.econ.stock[kWild];
}

const Route *route_of(const Society &s, int32_t from, int32_t to, int good) {
    for (const Route &r : s.routes)
        if (r.from == from && r.to == to && r.good == good) return &r;
    return nullptr;
}

double arrived_total(const Society &s, int32_t to, int good, bool sea_only = false) {
    double t = 0.0;
    for (const Route &r : s.routes)
        if (r.to == to && r.good == good && (!sea_only || r.by_sea())) t += r.total;
    return t;
}

// Two shores of a gulf (level 6, cells about 110 km): cool forest to the
// west, warm grassland to the east, open water between them, and the way
// round by land far beyond reach.
struct Gulf {
    Land l;
    int west = -1, east = -1;
    Gulf() {
        for (int c = 0; c < l.grid->cell_count(); ++c) {
            if (!l.on_land(c)) continue;
            if (std::fabs(l.x(c)) < 200.0) l.elev[c] = -800.0f;  // the gulf, coast to coast
            if (l.x(c) < 0.0) {
                l.temp[c] = 4.0f;    // cool forest: timber, a thin crop
                l.rain[c] = 900.0f;
            } else {
                l.temp[c] = 14.0f;   // grassland: grain, little timber
                l.rain[c] = 550.0f;
            }
        }
    }
    // The coastal cell nearest a point.
    int coast_near(SocietyWorld &w, double x, double y) const {
        int best = -1;
        double bd = 1e18;
        for (int c = 0; c < l.grid->cell_count(); ++c) {
            if (!l.on_land(c) || !w.land(c).coast || !w.land(c).settle) continue;
            const double d = std::hypot(l.x(c) - x, l.y(c) - y);
            if (d < bd) {
                bd = d;
                best = c;
            }
        }
        return best;
    }
};

struct GulfRun {
    Gulf gulf;
    SocietyWorld w;
    Species sp;
    Society s;
    int32_t a = -1, b = -1;  // the timber shore and the grain shore
    explicit GulfRun(bool sailing) {
        gulf.l.world(w);
        const int ca = gulf.coast_near(w, -300.0, 0.0), cb = gulf.coast_near(w, 300.0, 0.0);
        REQUIRE(ca >= 0);
        REQUIRE(cb >= 0);
        // Only the two shores can be lived on: the rest is frozen.
        for (int c = 0; c < gulf.l.grid->cell_count(); ++c)
            if (gulf.l.on_land(c) && c != ca && c != cb) gulf.l.temp[c] = -12.0f;
        gulf.l.world(w);
        REQUIRE(w.land(ca).coast);
        REQUIRE(w.land(cb).coast);
        sp = species_at(gulf.l);
        s = farming_society(w, sp);
        s.peoples.front().sail_since = sailing ? 0.0 : -1.0;
        // The timber shore near its land's limit; the grain shore with room.
        Group &ga = add_group(s, w, ca, 0.0, 0.0);
        ga.population = 0.9 * w.land(ca).for_way(ga.way) / way_labour(ga.way);
        ga.stores = 0.5 * ga.population;
        a = ga.id;
        Group &gb = add_group(s, w, cb, 0.0, 0.0);
        gb.population = 0.55 * w.land(cb).for_way(gb.way) / way_labour(gb.way);
        gb.stores = 1.2 * gb.population;
        b = gb.id;
        stay();
    }
    // They stay where they are and found no new villages (this is about trade).
    void stay() {
        for (Group &g : s.groups) {
            g.last_split_years = 1e9;
            g.last_pioneer_years = 1e9;
        }
    }
    void years(double n) {
        stay();
        run(s, w, sp, n);
    }
};

}  // namespace

TEST_CASE("imported goods follow gifts, splits and timber upkeep before a save") {
    Group donor, kin, daughter;
    donor.stores = donor.econ.stock[kFish] = 8;
    donor.econ.flow.imported_stock[kFish] = 6;
    CHECK(detail::move_food(donor, kin, 4) == 4);
    CHECK(donor.econ.flow.imported_stock[kFish] == 3);
    CHECK(kin.econ.flow.imported_stock[kFish] == 3);
    detail::econ_split(kin, daughter, 0.5);
    CHECK(kin.econ.flow.imported_stock[kFish] == 1.5);
    CHECK(daughter.econ.flow.imported_stock[kFish] == 1.5);
    donor.econ.stock[kTimber] = 10;
    donor.econ.flow.imported_stock[kTimber] = 8;
    detail::consume_stock(donor, kTimber, 5);
    CHECK(donor.econ.flow.imported_stock[kTimber] == 4);
    detail::consume_stock(donor, kTimber, 5);
    CHECK(donor.econ.flow.imported_stock[kTimber] == 0);
}

TEST_CASE("every village's goods add up: made, used, spoiled, carried and lost, season by season") {
    GulfRun g(true);
    int checked = 0;
    for (int season = 0; season < 48; ++season) {
        struct Before {
            int32_t id;
            std::array<double, kKinds> stock;
            GoodsLedger year, last;
        };
        std::vector<Before> before;
        for (Group &gr : g.s.groups) before.push_back({gr.id, gr.econ.stock, gr.econ.year, gr.econ.last});
        const size_t groups = g.s.groups.size();
        advance_society(g.s, g.w, g.sp, g.s.season_end_years());
        for (const Group &gr : g.s.groups) {
            // The food kinds are the food store.
            CHECK(food_kinds(gr) == doctest::Approx(gr.stores).epsilon(1e-9).scale(1.0));
            for (int k = 0; k < kKinds; ++k) {
                CHECK(gr.econ.flow.imported_stock[k] >= 0.0);
                CHECK(gr.econ.flow.imported_stock[k] <= gr.econ.stock[k]);
            }
        }
        if (g.s.groups.size() != groups) continue;  // a village founded: its goods came from another (booked as `other`)
        for (const Before &b : before) {
            const Group *gr = g.s.group(b.id);
            REQUIRE(gr != nullptr);
            const bool rolled = gr->econ.last.made != b.last.made || gr->econ.last.used != b.last.used;
            for (int k = 0; k < kKinds; ++k) {
                auto delta = [&](const std::array<double, kKinds> GoodsLedger::*f) {
                    const double y = (gr->econ.year.*f)[k] - (rolled ? 0.0 : (b.year.*f)[k]);
                    return y + (rolled ? (gr->econ.last.*f)[k] - (b.year.*f)[k] : 0.0);
                };
                const double booked = delta(&GoodsLedger::made) + delta(&GoodsLedger::in) - delta(&GoodsLedger::used) -
                                      delta(&GoodsLedger::spoiled) - delta(&GoodsLedger::out) + delta(&GoodsLedger::other);
                INFO("season " << season << " village " << b.id << " kind " << k << " rolled " << rolled << " stores " << gr->stores
                               << " made " << delta(&GoodsLedger::made) << " in " << delta(&GoodsLedger::in) << " used " << delta(&GoodsLedger::used)
                               << " spoiled " << delta(&GoodsLedger::spoiled) << " out " << delta(&GoodsLedger::out) << " other " << delta(&GoodsLedger::other)
                               << " way " << int(gr->way) << " pop " << gr->population << " stock " << b.stock[k] << " -> " << gr->econ.stock[k] << " groups " << g.s.groups.size());
                CHECK(gr->econ.stock[k] - b.stock[k] == doctest::Approx(booked).epsilon(1e-9).scale(1.0));
                // Nothing here raids or burns, and no village moved: only a flood books food as `other`, and only as a loss.
                if (season > 0) CHECK(delta(&GoodsLedger::other) <= 1e-6 * std::max(1.0, gr->stores));
                ++checked;
            }
        }
    }
    CHECK(checked > 500);
    // And goods went both ways across the water.
    CHECK(arrived_total(g.s, g.a, kGrain) + arrived_total(g.s, g.a, kLivestock) > 0.0);
    CHECK(arrived_total(g.s, g.b, kTimber) > 0.0);
}

TEST_CASE("villages make different things by their land; alone, no village specialises") {
    GulfRun g(false);
    g.years(15.0);  // before either shore has boats
    const Group *a = g.s.group(g.a), *b = g.s.group(g.b);
    REQUIRE((a && b));
    auto food_made = [](const Group &x) {
        return x.econ.last.made[kGrain] + x.econ.last.made[kLivestock] + x.econ.last.made[kFish] + x.econ.last.made[kWild];
    };
    MESSAGE("timber shore: pop " << a->population << ", made timber " << a->econ.last.made[kTimber] << ", food " << food_made(*a)
            << "; timber met " << a->econ.timber_met << ", fiber met " << a->econ.fiber_met);
    MESSAGE("grain shore: pop " << b->population << ", made timber " << b->econ.last.made[kTimber] << ", food " << food_made(*b)
            << "; timber met " << b->econ.timber_met);
    // The forest shore makes the timber it needs in its off-seasons; the grassland shore, with the same hands, can't.
    CHECK(a->econ.timber_met > 0.9);
    CHECK(b->econ.timber_met < 0.8);
    CHECK(a->econ.last.made[kTimber] / a->population > 1.5 * b->econ.last.made[kTimber] / b->population);
    // The grassland feeds more people from the same district.
    CHECK(b->population > 1.3 * a->population);
    // Nothing crosses the water before boats, and alone nobody gives hands to trade.
    CHECK(g.s.peoples.front().sail_since < 0.0);
    CHECK(g.s.links.empty());
    CHECK(g.s.routes.empty());
    CHECK(a->econ.craft == 0.0);
    CHECK(b->econ.craft == 0.0);
}

TEST_CASE("the timber shore learns to sail; one sea route changes what two villages make and depend on; storms close it") {
    GulfRun g(false);  // nobody sails at first: they learn
    g.years(15.0);
    struct Shot {
        double pop, craft, timber_pp, food_pp, timber_met, grain_out;
    };
    auto shot = [&](int32_t id) {
        const Group &x = *g.s.group(id);
        const double food = x.econ.last.made[kGrain] + x.econ.last.made[kLivestock] + x.econ.last.made[kFish] + x.econ.last.made[kWild];
        return Shot{x.population, x.econ.craft, x.econ.last.made[kTimber] / x.population, food / x.population, x.econ.timber_met,
                    x.econ.last.out[kGrain] + x.econ.last.out[kLivestock]};
    };
    const Shot a0 = shot(g.a), b0 = shot(g.b);
    CHECK(g.s.links.empty());
    // Timber and fiber at a coast they fish: within a few decades they sail.
    double sailed = -1.0;
    for (int y = 0; y < 30 && sailed < 0.0; ++y) {
        g.years(1.0);
        sailed = g.s.peoples.front().sail_since;
    }
    REQUIRE(sailed >= 0.0);
    CHECK(sailed >= kBoatYears - 1.0);
    const double t_open = g.s.season_start_years;
    g.years(30.0);
    const Shot a1 = shot(g.a), b1 = shot(g.b);
    const Group *a = g.s.group(g.a), *b = g.s.group(g.b);
    for (const Route &r : g.s.routes)
        MESSAGE("route " << std::string(good_name(r.good)) << " " << r.from << "->" << r.to << " sea " << r.sea << " delivered "
                         << r.delivered << " arrived last " << r.arrived_last << (r.open ? std::string(" open") : " closed: " + r.closed_why));
    MESSAGE("before boats: timber shore pop " << a0.pop << " craft " << a0.craft << " timber/person " << a0.timber_pp << " food/person "
            << a0.food_pp << "; grain shore pop " << b0.pop << " timber/person " << b0.timber_pp << " timber met " << b0.timber_met);
    MESSAGE("sea route open: timber shore pop " << a1.pop << " craft " << a1.craft << " timber/person " << a1.timber_pp << " food/person "
            << a1.food_pp << "; grain shore pop " << b1.pop << " timber/person " << b1.timber_pp << " timber met " << b1.timber_met
            << " grain out " << b1.grain_out);
    // The timber shore puts hands to timber, makes more of it a head, makes less food a head, and sends timber across.
    CHECK(a1.craft >= kSpecialisedNotice);
    CHECK(a1.timber_pp > 1.5 * a0.timber_pp);
    CHECK(a1.food_pp < 0.9 * a0.food_pp);
    CHECK(a->econ.last.out[kTimber] > 0.0);
    // It lives partly on food from across the water: it depends on the route.
    const double by_sea = arrived_total(g.s, g.a, kGrain, true) + arrived_total(g.s, g.a, kLivestock, true) + arrived_total(g.s, g.a, kFish, true);
    MESSAGE("food that came by sea to the timber shore: " << by_sea / (g.s.season_start_years - t_open) << " a year, for " << a1.pop << " people");
    CHECK(by_sea / (g.s.season_start_years - t_open) > 0.05 * a1.pop);
    // The grain shore stops cutting most of its own timber, has what it needs, and sends grain.
    CHECK(b1.timber_pp < 0.7 * b0.timber_pp);
    CHECK(b1.timber_met > b0.timber_met + 0.2);
    CHECK(arrived_total(g.s, g.b, kTimber, true) > 0.0);
    CHECK(arrived_total(g.s, g.a, kGrain, true) > 0.0);
    // The record tells of the boats, the timber shore's turn and the first cargo.
    bool turned = false, boats = false, sail = false;
    for (const RecordEntry &e : g.s.record) {
        turned = turned || e.title.find("turns to timber") != std::string::npos;
        boats = boats || e.title.find("Boats carry") != std::string::npos;
        sail = sail || e.title.find("sail out of sight of land") != std::string::npos;
    }
    CHECK(turned);
    CHECK(boats);
    CHECK(sail);

    // Storms close the sea for three years: the food stops, the timber shore
    // gives hands back to its fields, and the grain shore cuts its own timber again.
    close_the_sea(g.s, g.s.season_start_years + 3.0);
    g.years(3.0);
    const Shot a2 = shot(g.a), b2 = shot(g.b);
    MESSAGE("storms: timber shore pop " << a2.pop << " craft " << a2.craft << " food/person " << a2.food_pp << "; grain shore timber/person "
            << b2.timber_pp << " timber met " << b2.timber_met);
    CHECK(a->econ.last.in[kGrain] + a->econ.last.in[kLivestock] + a->econ.last.in[kFish] == 0.0);
    CHECK(b->econ.last.in[kTimber] == 0.0);
    CHECK(a2.craft < a1.craft);
    CHECK(b2.timber_pp > 1.3 * b1.timber_pp);
    bool closed = false, storms = false;
    for (const Route &r : g.s.routes) closed = closed || (r.by_sea() && !r.open && r.closed_why == "storms close the sea");
    for (const RecordEntry &e : g.s.record) storms = storms || e.title.find("Storms close the sea") != std::string::npos;
    CHECK(closed);
    CHECK(storms);
    // The storms pass; the boats come again.
    g.years(4.0);
    bool reopened = false;
    for (const Route &r : g.s.routes) reopened = reopened || (r.by_sea() && r.open && r.arrived_last > 0.0);
    CHECK(reopened);
}

TEST_CASE("a coast with timber and fiber learns to sail; a dry coast doesn't") {
    for (const bool wet : {true, false}) {
        Land l;
        for (int c = 0; c < l.grid->cell_count(); ++c) {
            l.temp[c] = wet ? 24.0f : 22.0f;
            l.rain[c] = wet ? 1800.0f : 200.0f;  // seasonal forest: timber and fiber; or hot desert
        }
        SocietyWorld w;
        l.world(w);
        Species sp = species_at(l);
        Society s = farming_society(w, sp);
        int coast = -1;
        for (int c = 0; c < l.grid->cell_count(); ++c)
            if (w.land(c).coast && w.land(c).settle && (coast < 0 || l.x(c) > l.x(coast))) coast = c;
        REQUIRE(coast >= 0);
        Group &g = add_group(s, w, coast, 0.0, 0.0);
        g.population = std::max(400.0, 0.7 * w.land(coast).for_way(g.way) / way_labour(g.way));
        g.stores = 0.6 * g.population;
        run(s, w, sp, 30.0);
        const People &p = s.peoples.front();
        INFO("wet " << wet << ": boat years " << p.boat_years << ", timber met " << s.groups.front().econ.timber_met
                    << ", fiber met " << s.groups.front().econ.fiber_met);
        if (wet) {
            CHECK(p.sail_since >= 0.0);
            CHECK(p.sail_since >= kBoatYears - 1.0);
            REQUIRE(p.sail_record >= 0);
            bool told = false;
            for (const RecordEntry &e : s.record) told = told || e.title.find("sail out of sight of land") != std::string::npos;
            CHECK(told);
        } else {
            CHECK(p.sail_since < 0.0);
        }
    }
}

TEST_CASE("routes form and strengthen with need, weaken without it, and reroute to a nearer supplier") {
    // Flat grassland: three villages in a row. The middle one is short of timber; a forest village far
    // to the west supplies it, until a forest village to the east, nearer, has timber to spare (an
    // established supplier keeps the trade otherwise: a new one must be clearly cheaper).
    Land l;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        l.temp[c] = 14.0f;
        l.rain[c] = std::fabs(l.x(c)) > 250.0 ? 1200.0f : 550.0f;  // forest beyond 250 km either way; grassland between
    }
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int mid = l.at(0.0, 0.0), far_west = l.at(-660.0, 0.0), near_east = l.at(330.0, 0.0);
    Group &m = add_group(s, w, mid, 1500.0, 1.0);
    const int32_t mid_id = m.id;
    Group &west = add_group(s, w, far_west, 1500.0, 1.0);
    const int32_t west_id = west.id;
    for (Group &g : s.groups) g.last_split_years = 1e9;
    run(s, w, sp, 6.0);
    const Route *from_west = route_of(s, west_id, mid_id, kTimber);
    REQUIRE(from_west != nullptr);
    CHECK(from_west->open);
    const double early = from_west->arrived_last;
    CHECK(early > 0.0);
    // A forest village nearer, to the east, with timber laid by: it takes the trade.
    add_group(s, w, near_east, 1500.0, 1.0);
    const int32_t east_id = s.groups.back().id;
    s.groups.back().econ.stock[kTimber] = 4000.0;
    for (Group &g : s.groups) g.last_split_years = 1e9;
    run(s, w, sp, 4.0);
    from_west = route_of(s, west_id, mid_id, kTimber);
    const Route *from_east = route_of(s, east_id, mid_id, kTimber);
    REQUIRE(from_east != nullptr);
    CHECK(from_east->open);
    CHECK(from_east->delivered > 0.0);
    REQUIRE(from_west != nullptr);
    CHECK(!from_west->open);
    CHECK(from_west->closed_why.find("nearer or surer supplier") != std::string::npos);
    // The middle village no longer needs timber (given stocks enough): the route weakens.
    for (Group &g : s.groups)
        if (g.id == mid_id) g.econ.stock[kTimber] = 3.0 * g.population;
    run(s, w, sp, 1.0);
    from_east = route_of(s, east_id, mid_id, kTimber);
    REQUIRE(from_east != nullptr);
    CHECK(from_east->arrived < 0.25 * std::max(1.0, from_east->arrived_last));
}

TEST_CASE("transport cost: timber isn't carried far over land, and nothing crosses the sea before boats") {
    // Grain shore and timber shore joined by a long land way (a land bridge far north), and no boats.
    for (const double gap : {330.0, 1430.0}) {
        Land l;
        for (int c = 0; c < l.grid->cell_count(); ++c) {
            l.temp[c] = 14.0f;
            l.rain[c] = l.x(c) < -100.0 ? 1300.0f : 550.0f;
        }
        SocietyWorld w;
        l.world(w);
        Species sp = species_at(l);
        Society s = farming_society(w, sp);
        const int forest = l.at(-200.0 - (gap - 330.0), 0.0), plain = l.at(130.0, 0.0);
        add_group(s, w, forest, 1500.0, 1.0);
        const int32_t f = s.groups.back().id;
        add_group(s, w, plain, 1500.0, 1.0);
        const int32_t p = s.groups.back().id;
        // Villages between them, so a way runs through the network.
        for (double x = -100.0 - (gap - 330.0); x < 0.0; x += 220.0) add_group(s, w, l.at(x, 0.0), 300.0, 1.0);
        for (Group &g : s.groups) g.last_split_years = 1e9;
        run(s, w, sp, 6.0);
        const double timber_in = arrived_total(s, p, kTimber);
        double from_forest = 0.0;
        if (const Route *r = route_of(s, f, p, kTimber)) from_forest = r->total;
        INFO("gap " << gap << " km: timber in " << timber_in << ", from the forest " << from_forest);
        if (gap < 500.0)
            CHECK(timber_in > 0.0);  // the plain can choose a closer wooded supplier on its land network
        else
            CHECK(from_forest == 0.0);  // a plausible exchange (forest and need), prevented by the cost of carrying it
    }
    // Across the gulf, without boats: no link, no route, whatever each side has and lacks.
    GulfRun g(false);
    g.years(10.0);
    CHECK(g.s.links.empty());
    CHECK(g.s.routes.empty());
}

// Sprint 11 (playtest): not every village is the same: a few farmsteads, a
// hamlet, a village, a town, by their people, their land, their trade and
// how long they have lived there.
TEST_CASE("settlement levels follow the people, their land, their trade and how long they have lived there") {
    Gulf gulf;
    SocietyWorld w;
    gulf.l.world(w);
    const int cell = gulf.coast_near(w, 300.0, 0.0);
    REQUIRE(cell >= 0);
    const LandYield &y = w.land(cell);
    Group g;
    g.cell = cell;
    g.way = Way::Farming;
    g.tamed = living::kFoodAndHerds;
    g.founded_years = 0.0;
    auto level = [&](double pop, double age, double traded_pp) {
        g.population = pop;
        g.econ.last = GoodsLedger{};
        g.econ.last.out[kTimber] = traded_pp * pop;
        return settlement_level(g, y, age);
    };
    g.survival.home = Home::Band;
    CHECK(level(60.0, 1.0, 0.0) == SettlementLevel::Farmsteads);
    g.survival.home = Home::Camp;
    CHECK(level(5000.0, 300.0, 2.0) == SettlementLevel::Hamlet);
    g.survival.home = Home::Village;
    CHECK(level(60.0, 1.0, 0.0) == SettlementLevel::Village);       // even a small village looks settled
    CHECK(level(20000.0, 1.0, 0.0) > SettlementLevel::Hamlet);      // many people
    // The score only separates places below a village now, and a village home is one at least: age and trade no longer lift a place
    // above it (a town is a rank, below).
    CHECK(level(20000.0, 200.0, 2.0) == SettlementLevel::Village);
    // A full, old market scores a village at most: a town is a rank now (Group::rank), earned by people and roles.
    CHECK(level(0.95 * y.farm() / way_labour(Way::Farming), 300.0, 2.0) == SettlementLevel::Village);
    g.rank = static_cast<int32_t>(SettlementLevel::Town);
    CHECK(level(0.95 * y.farm() / way_labour(Way::Farming), 300.0, 2.0) == SettlementLevel::Town);
    g.rank = static_cast<int32_t>(SettlementLevel::City);
    CHECK(level(60.0, 1.0, 0.0) == SettlementLevel::City);
    g.rank = 0;
    g.way = Way::Herding;
    g.tamed = living::kFoodAndHerds;
    g.survival.home = Home::Camp;
    CHECK(level(5000.0, 300.0, 2.0) == SettlementLevel::Hamlet);    // herders keep camps
}

// Sprint 12 (owner's decision 5, review F3): food follows the one biome rule.
// Each test district takes one biome's normals on otherwise equal land.
TEST_CASE("each biome yields the foods it can, as much as its table allows") {
    struct Case {
        int biome;
        float temp, rain;
    };
    const Case cases[] = {{kBiomeIceSheet, -14.0f, 300.0f},   {kBiomeTundra, -5.0f, 350.0f},
                          {kBiomeBorealForest, 0.0f, 500.0f}, {kBiomeHotDesert, 24.0f, 150.0f},
                          {kBiomeGrassland, 12.0f, 600.0f},   {kBiomeTemperateForest, 12.0f, 1000.0f},
                          {kBiomeSavanna, 24.0f, 1000.0f},    {kBiomeTropicalRainforest, 26.0f, 2800.0f}};
    Land l;
    std::vector<int> cells;
    for (size_t i = 0; i < std::size(cases); ++i) {
        const int c = l.at(-900.0 + 260.0 * static_cast<double>(i), -600.0);
        REQUIRE(l.on_land(c));
        l.temp[c] = cases[i].temp;
        l.rain[c] = cases[i].rain;
        cells.push_back(c);
    }
    SocietyWorld w;
    l.world(w);
    auto per_km2 = [&](int c, double v) { return v / w.land(c).area_km2; };
    for (size_t i = 0; i < std::size(cases); ++i) {
        const LandYield &y = w.land(cells[i]);
        INFO(biome_name(cases[i].biome));
        CHECK(y.biome == cases[i].biome);
        const BiomeFood &f = biome_food(cases[i].biome);
        if (f.grain == 0.0) CHECK(y.fields == 0.0);
        if (f.livestock == 0.0) CHECK(y.herd == 0.0);
        if (f.wild == 0.0) CHECK(y.forage - y.forage_water == 0.0);
    }
    const auto at = [&](int biome) {
        for (size_t i = 0; i < std::size(cases); ++i)
            if (cases[i].biome == biome) return cells[i];
        return -1;
    };
    // Nothing on an ice sheet; no grain on the tundra (the old rule farmed it down to -4 C).
    CHECK_FALSE(w.land(at(kBiomeIceSheet)).settle);
    CHECK(w.land(at(kBiomeTundra)).fields == 0.0);
    CHECK(w.land(at(kBiomeTundra)).herd > 0.0);
    // Rain-fed grain grows best on grassland: more than in the forests and the savanna.
    const double grass = per_km2(at(kBiomeGrassland), w.land(at(kBiomeGrassland)).fields);
    CHECK(grass > per_km2(at(kBiomeTemperateForest), w.land(at(kBiomeTemperateForest)).fields));
    CHECK(grass > per_km2(at(kBiomeSavanna), w.land(at(kBiomeSavanna)).fields));
    CHECK(grass > per_km2(at(kBiomeTropicalRainforest), w.land(at(kBiomeTropicalRainforest)).fields));
    // Herds: the rainforest has almost no grass to graze.
    CHECK(per_km2(at(kBiomeTropicalRainforest), w.land(at(kBiomeTropicalRainforest)).herd) <
          0.2 * per_km2(at(kBiomeSavanna), w.land(at(kBiomeSavanna)).herd));
    // The forest is called forest by the same rule.
    CHECK(forest_biome(w.land(at(kBiomeTemperateForest)).biome));
    CHECK_FALSE(forest_biome(w.land(at(kBiomeGrassland)).biome));
}

TEST_CASE("town flow tracks sea arrivals, imported stocks, storm reserve drawdown, local shift, recovery, and save reload") {
    GulfRun g(true);
    g.years(35.0);
    const Group *a = g.s.group(g.a), *b = g.s.group(g.b);
    REQUIRE((a && b));
    // Open crossing: sea arrivals, exports, port flows, and imported stocks are populated truthfully.
    CHECK(a->econ.flow.season_sea_out[kTimber] > 0.0);
    CHECK(b->econ.flow.season_sea_in[kTimber] > 0.0);
    CHECK(b->econ.flow.port_sea_in[kTimber] > 0.0);
    CHECK(a->econ.flow.port_sea_out[kTimber] > 0.0);
    CHECK(b->econ.flow.imported_stock[kTimber] > 0.0);
    CHECK(b->econ.flow.imported_stock[kTimber] <= b->econ.stock[kTimber] + 1e-9);
    CHECK(a->econ.flow.sea_closed_by_storm == 0);
    CHECK(b->econ.flow.sea_closed_by_storm == 0);
    CHECK(b->econ.flow.storm_blocked_goods == 0u);
    CHECK(a->econ.flow.imported_stock[kGrain] > 0.0);

    // Storms close the crossing for strictly < 3.0 years: sea flow stops, reserves draw down, local work shifts back.
    close_the_sea(g.s, g.s.season_start_years + 3.0);
    bool saw_draw = false;
    bool saw_local_shift = false;
    for (int s_i = 0; s_i < 11; ++s_i) {
        g.years(0.25);
        a = g.s.group(g.a);
        b = g.s.group(g.b);
        REQUIRE((a && b));
        CHECK(b->econ.flow.season_sea_in[kTimber] == 0.0);
        CHECK(b->econ.flow.port_sea_in[kTimber] == 0.0);
        CHECK(a->econ.flow.season_sea_out[kTimber] == 0.0);
        CHECK(a->econ.flow.port_sea_out[kTimber] == 0.0);
        CHECK(b->econ.flow.sea_closed_by_storm == 1);
        CHECK((b->econ.flow.storm_blocked_goods & (1u << kTimber)) != 0u);
        if (b->econ.flow.reserve_draw[kTimber] > 1e-6 || (b->econ.flow.storm_draw_goods & (1u << kTimber)) != 0u)
            saw_draw = true;
        if (b->econ.flow.local_work_shift != 0u || a->econ.flow.local_work_shift != 0u) saw_local_shift = true;
    }
    CHECK(saw_draw);
    CHECK(saw_local_shift);
    // When storm_until is reached, sea trade recovers.
    g.years(0.5);
    a = g.s.group(g.a);
    b = g.s.group(g.b);
    REQUIRE((a && b));
    CHECK(b->econ.flow.season_sea_in[kTimber] > 0.0);
    CHECK(b->econ.flow.sea_closed_by_storm == 0);

    // Verify full save/load round-trip preserves TownFlow state identically via Simulation.
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string err;
    Simulation sim;
    REQUIRE(sim.create(cfg, err));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    // The world opens with bands (Before the First Village); the first harbour
    // trades after about 550 years on seed 1. Run until a port carries goods.
    auto sea_flow = [&]() {
        for (const Group &gr : sim.society().groups)
            for (int k = 0; k < kKinds; ++k)
                if (gr.econ.flow.port_sea_in[k] > 0.0 || gr.econ.flow.port_sea_out[k] > 0.0) return true;
        return false;
    };
    const double t0 = sim.time_years();
    bool any_sea_flow = false;
    while (!any_sea_flow && sim.time_years() - t0 < 1000.0) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
        any_sea_flow = sim.time_years() - t0 >= 418.0 && sea_flow();
    }
    REQUIRE(any_sea_flow);
    const std::vector<uint8_t> bytes = sim.save();
    Simulation copy;
    REQUIRE(copy.load(bytes.data(), bytes.size(), err));
    CHECK(copy.state_hash() == sim.state_hash());
}
