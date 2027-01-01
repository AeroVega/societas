// Phase 5 of the technology web (docs/sprints/phase-5-food-sea-reunion.md): food kept, gardens and herds for
// those without fields, hulls for longer voyages, and kin who meet again across the water.
#include <algorithm>
#include <cmath>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "societas/util/binary_io.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::culture;

namespace {

void give(Group &g, int p, float use = 1.0f) {
    g.culture.known.set(p);
    g.culture.heard[p] = 1.0f;
    g.culture.use[p] = use;
    g.culture.from[p] = g.people;
}

void culture_years(Society &s, SocietyWorld &w, Species &sp, int years, void (*each)(Society &) = nullptr) {
    for (int y = 0; y < years; ++y) {
        if (each) each(s);
        detail::Ctx x{s, w, sp, {}, s.season_end_years()};
        detail::yearly_culture(x);
        s.season_start_years += 1.0;
    }
}

int coast_cell(const Land &l, SocietyWorld &w, double x_km) {
    int best = -1;
    for (const int c : w.rings(l.at(x_km, 0.0), 6))
        if (w.land(c).settle && w.land(c).coast && (best < 0 || std::fabs(l.x(c) - x_km) < std::fabs(l.x(best) - x_km))) best = c;
    return best;
}

}  // namespace

TEST_CASE("smoke-houses: a fishing place whose catch spoils works them out, and they keep more for longer") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Smoke");
    add_group(s, w, l.at(0.0, 0.0), 400.0, 0.5, 0);
    Group &g = s.groups.front();
    g.way = Way::Foraging;
    g.survival.home = Home::Village;
    culture_years(s, w, sp, 400, [](Society &so) {
        Group &v = so.groups.front();
        v.way = Way::Foraging;
        v.econ.timber_met = 1.0;
        v.econ.year.write().spoiled[economy::kFish] = 0.3 * v.population;
    });
    REQUIRE(g.culture.knows(kSmokeHouses));
    CHECK(g.culture.uses(kSmokeHouses));
    // Meat, fish and game keep longer, and a place without fields stores more.
    Group bare = g;
    bare.culture.use[kSmokeHouses] = 0.0f;
    for (Group *v : {&g, &bare}) {
        v->econ.stock = {};
        v->econ.stock[economy::kFish] = 100.0;
        v->econ.stock[economy::kWild] = 100.0;
        v->stores = 200.0;
        detail::econ_spoil(*v, 1.0);
    }
    CHECK(g.stores > bare.stores);
    CHECK(detail::larder_room(g) == doctest::Approx(1.0 + kSmokeRoom * g.culture.use[kSmokeHouses]));
    g.way = Way::Farming;
    CHECK(detail::larder_room(g) == 1.0);  // grain has its granaries
}

TEST_CASE("smoke-houses: grain country and treeless country know them and leave them cold") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Grain");
    add_group(s, w, l.at(0.0, 0.0), 600.0, 1.2, 0);
    add_group(s, w, l.at(-600.0, 0.0), 300.0, 0.5, 0);
    Group &farmers = s.groups[0];
    Group &bare = s.groups[1];
    REQUIRE(farmers.way == Way::Farming);
    bare.way = Way::Foraging;
    give(farmers, kSmokeHouses, 0.0f);
    give(bare, kSmokeHouses, 0.0f);
    culture_years(s, w, sp, 40, [](Society &so) {
        so.groups[0].way = Way::Farming;
        so.groups[0].econ.timber_met = 1.0;
        so.groups[1].way = Way::Foraging;
        so.groups[1].econ.timber_met = 0.0;
        so.groups[1].econ.fiber_met = 1.0;
    });
    CHECK(!farmers.culture.uses(kSmokeHouses));
    CHECK(farmers.culture.against[kSmokeHouses] == static_cast<uint8_t>(Against::Land));
    CHECK(!bare.culture.uses(kSmokeHouses));
    CHECK(bare.culture.against[kSmokeHouses] == static_cast<uint8_t>(Against::Material));
}

TEST_CASE("kitchen gardens: a little crop beside a living without fields, never for farmers, never without seed") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Beds");
    add_group(s, w, l.at(0.0, 0.0), 200.0, 0.5, 0);
    Group &g = s.groups.front();
    g.way = Way::Foraging;
    give(g, kGardens, 0.0f);
    culture_years(s, w, sp, 30, [](Society &so) { so.groups.front().way = Way::Foraging; });
    REQUIRE(g.culture.uses(kGardens));
    const LandYield &land = w.land(g.cell);
    const double beds = detail::garden_food(land, g);
    CHECK(beds > 0.0);
    CHECK(beds <= kGardenFed * g.population + 1e-9);
    CHECK(detail::worked_land(land, g).forage == doctest::Approx(land.forage + beds));
    g.way = Way::Farming;
    CHECK(detail::garden_food(land, g) == 0.0);

    // Frozen country grows no crop: nobody keeps beds there.
    Land cold;
    for (float &t : cold.temp) t = -15.0f;
    SocietyWorld cw;
    cold.world(cw);
    Species csp = species_at(cold);
    Society cs = farming_society(cw, csp);
    add_people(cs, cold.home, "Ice");
    add_group(cs, cw, cold.at(0.0, 0.0), 200.0, 0.5, 0);
    cs.groups.front().way = Way::Foraging;
    cs.groups.front().tamed = 0;
    give(cs.groups.front(), kGardens, 0.0f);
    culture_years(cs, cw, csp, 30, [](Society &so) { so.groups.front().way = Way::Foraging; });
    CHECK(!cs.groups.front().culture.uses(kGardens));
}

TEST_CASE("milking and felt: herders get more from the herd and feel less cold; others have no use for it") {
    Land l;
    for (float &r : l.rain) r = 320.0f;
    for (float &t : l.temp) t = 4.0f;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Grass");
    add_group(s, w, l.at(0.0, 0.0), 200.0, 0.5, 0);
    add_group(s, w, l.at(400.0, 0.0), 200.0, 0.5, 0);
    Group &herd = s.groups[0];
    Group &other = s.groups[1];
    herd.way = Way::Herding;
    other.way = Way::Foraging;
    give(other, kMilkFelt, 0.0f);
    culture_years(s, w, sp, 500, [](Society &so) {
        so.groups[0].way = Way::Herding;
        so.groups[1].way = Way::Foraging;
    });
    REQUIRE(herd.culture.knows(kMilkFelt));  // the cold nights teach it
    CHECK(herd.culture.uses(kMilkFelt));
    CHECK(!other.culture.uses(kMilkFelt));
    const LandYield &land = w.land(herd.cell);
    CHECK(detail::worked_land(land, herd).herd == doctest::Approx(land.herd * (1.0 + kMilk * herd.culture.use[kMilkFelt])));
    Group bare = herd;
    bare.culture.use[kMilkFelt] = 0.0f;
    CHECK(detail::survival_need(herd, land, SeasonWeather{}, 3) < detail::survival_need(bare, land, SeasonWeather{}, 3));
}

TEST_CASE("sewn-plank ships reach farther than canoes, and need timber and fibre") {
    Group port;
    port.culture.use[kOutrigger] = 1.0f;
    const double canoe = detail::voyage_reach(port, 300.0);
    port.culture.use[kPlankShips] = 1.0f;
    CHECK(detail::voyage_reach(port, 300.0) > canoe);
    CHECK(detail::voyage_reach(port, 5000.0) == doctest::Approx(voyages::kFarDays));

    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Bare");
    const int shore = coast_cell(l, w, 1650.0);
    REQUIRE(shore >= 0);
    add_group(s, w, shore, 400.0, 1.0, 0);
    Group &g = s.groups.front();
    give(g, kPlankShips, 0.0f);
    culture_years(s, w, sp, 30, [](Society &so) { so.groups.front().econ.timber_met = 0.0; });
    CHECK(!g.culture.uses(kPlankShips));
    CHECK(g.culture.against[kPlankShips] != static_cast<uint8_t>(Against::None));
}

TEST_CASE("crafts employ people: better tools let fewer farm, and nobody goes short for it") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Craft");
    add_group(s, w, l.at(0.0, 0.0), 400.0, 0.5, 0);
    Group &g = s.groups.front();
    g.way = Way::Farming;
    CHECK(craft_people(g) == 0.0);  // nothing to make, so everyone farms
    // Each craft or better tool taken up never sends anyone back to the fields.
    double crafts = 0.0;
    for (const int p : {kPottery, kWeaving, kGranaries, kCanals, kWheel, kIronWork}) {
        give(g, p);
        CHECK(craft_people(g) >= crafts);
        crafts = craft_people(g);
    }
    CHECK(crafts > 0.15);
    CHECK(crafts <= kMostCrafts);
    CHECK(detail::hands_free(g) == doctest::Approx(1.0 - crafts));
    // Where the land isn't the limit, those left on the fields still grow what a plain farm would.
    const double a_head = way_labour(g.way) * detail::culture_labour(g) * farm_saving(g) * detail::hands_free(g);
    CHECK(a_head >= doctest::Approx(kFarmKept));
    // War and export crafts take their hands from the same people.
    Group at_war = g;
    at_war.culture.war_hands = 0.3f;
    CHECK(craft_people(at_war) <= crafts);
    CHECK(detail::hands_free(at_war) <= detail::hands_free(g));
    // Herders and bands have no such split.
    g.way = Way::Herding;
    CHECK(craft_people(g) == 0.0);
}

// --- Kin across the water ---------------------------------------------------------------------------

namespace {

// The made-up continent cut by a strait some `width_km` wide: a sailing people on the west shore, its long-parted
// kin (or strangers) on the east.
struct Strait {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    int west = -1, east = -1;
    int32_t wp = -1, ep = -1;

    Strait(double width_km, bool kin, double sailed_for) {
        for (int c = 0; c < l.grid->cell_count(); ++c)
            if (l.on_land(c) && std::fabs(l.x(c)) < 0.5 * width_km) l.elev[c] = -3000.0f;
        l.world(w);
        sp = species_at(l);
        s = farming_society(w, sp);
        s.season_start_years = 2000.0;
        People &a = add_people(s, l.grid->center(l.at(-width_km, 0.0)), "Westfolk");
        a.sail_since = sailed_for < 0.0 ? -1.0 : s.season_start_years - sailed_for;
        wp = a.id;
        People &b = add_people(s, l.grid->center(l.at(width_km, 0.0)), "Eastfolk");
        ep = b.id;
        if (kin) {
            b.parent = wp;
            b.founded_years = s.season_start_years - 600.0;
        }
        west = coast_cell(l, w, -0.5 * width_km - 60.0);
        east = coast_cell(l, w, 0.5 * width_km + 60.0);
        REQUIRE((west >= 0 && east >= 0));
        REQUIRE(w.landmass(west) != w.landmass(east));
        for (const auto &[cell, people_id] : {std::pair<int, int32_t>{west, wp}, {east, ep}}) {
            Group &g = add_group(s, w, cell, 500.0, 1.0, people_id);
            g.survival.home = Home::Village;
            g.econ.timber_met = 1.0;
            g.econ.fiber_met = 1.0;
        }
    }
    void years(int n) {
        for (int y = 0; y < n; ++y) {
            detail::Ctx x{s, w, sp, {}, s.season_start_years};
            detail::yearly_peoples(x);
            s.season_start_years += 1.0;
        }
    }
    const Contact *contact() const {
        for (const Contact &c : s.contacts)
            if (c.a == wp && c.b == ep) return &c;
        return nullptr;
    }
};

}  // namespace

TEST_CASE("kin across the water: a contact voyage finds them, and the record says how long they were apart") {
    Strait t(800.0, true, 900.0);
    t.years(150);
    const Contact *c = t.contact();
    REQUIRE(c != nullptr);
    CHECK(c->sea);
    CHECK(c->current);
    CHECK(c->reunions == 1);
    const RecordEntry *e = nullptr;
    for (const RecordEntry &r : t.s.record)
        if (r.kind == RecordKind::Contact && r.title.find("meet again") != std::string::npos) e = &r;
    REQUIRE(e != nullptr);
    MESSAGE(e->title << " | " << e->text << " | " << e->cause << " | " << e->effect);
    CHECK(e->text.find("years after their forebears parted") != std::string::npos);
    CHECK(e->cause.find("sailed out of sight of land") != std::string::npos);

    // It is saved with the world.
    ByteWriter bw;
    t.s.save(bw);
    Society back;
    ByteReader br(bw.bytes().data(), bw.bytes().size());
    REQUIRE(back.load(br, t.l.grid->cell_count()));
    REQUIRE(back.contacts.size() == t.s.contacts.size());
    const auto kept = std::find_if(back.contacts.begin(), back.contacts.end(), [&](const Contact &k) { return k.a == t.wp && k.b == t.ep; });
    REQUIRE(kept != back.contacts.end());
    CHECK(kept->sea);
    CHECK(kept->reunions == 1);
    CHECK(kept->seen_years == t.contact()->seen_years);

    // A reunion is told once: lost a second time, they just take the sea road up again.
    t.s.people_of(t.wp)->sail_since = -1.0;
    t.years(static_cast<int>(voyages::kSeaHoldYears + voyages::kReunionYears) + 10);
    CHECK(!t.contact()->current);
    CHECK(t.contact()->reunions == 1);
    t.s.people_of(t.wp)->sail_since = t.s.season_start_years - 900.0;
    t.years(150);
    CHECK(t.contact()->current);
    CHECK(t.contact()->reunions == 1);
}

TEST_CASE("a people comes back to its kin once: a later cousin's return is no second reunion") {
    Strait t(800.0, true, 900.0);
    Contact earlier;  // the Eastfolk have already had their reunion, with other cousins
    earlier.a = t.ep;
    earlier.b = add_people(t.s, t.l.home, "Northfolk").id;
    earlier.reunions = 1;
    t.s.contacts.push_back(earlier);
    t.years(150);
    REQUIRE(t.contact() != nullptr);
    CHECK(t.contact()->current);
    CHECK(t.contact()->reunions == 0);
}

TEST_CASE("strangers across the water meet, but it is no reunion") {
    Strait t(800.0, false, 900.0);
    t.years(150);
    const Contact *c = t.contact();
    REQUIRE(c != nullptr);
    CHECK(c->reunions == 0);
    bool told = false;
    for (const RecordEntry &r : t.s.record) told = told || r.title.find("across the sea") != std::string::npos;
    CHECK(told);
    // Nor when they lose each other for centuries and return.
    t.s.people_of(t.wp)->sail_since = -1.0;
    t.years(static_cast<int>(voyages::kSeaHoldYears + voyages::kReunionYears) + 10);
    t.s.people_of(t.wp)->sail_since = t.s.season_start_years - 900.0;
    t.years(150);
    CHECK(t.contact()->current);
    CHECK(t.contact()->reunions == 0);
}

TEST_CASE("nothing forces a meeting: no ships, or a sea too wide for them, and the two stay apart") {
    Strait landsmen(800.0, true, -1.0);
    landsmen.years(200);
    CHECK(landsmen.contact() == nullptr);
    Strait wide(1400.0, true, 0.0);  // new sailors dare about 320 km
    wide.years(40);
    CHECK(wide.contact() == nullptr);
}
