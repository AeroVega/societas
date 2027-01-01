// Technology web Phase 8 (docs/sprints/phase-8-industry-networks.md): workshops, engines, lines and ships.
// The sprint's acceptance scenarios, written before the rules were tuned.
#include <algorithm>
#include <cmath>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::culture;
using industry::Drive;
using industry::Idle;
using industry::Kind;
using industry::Recipe;

namespace {

void give(Group &g, int p) {
    g.culture.known.set(p);
    g.culture.heard[p] = 1.0f;
    g.culture.use[p] = 1.0f;
    g.culture.from[p] = g.people;
}

// The made-up continent raised into a low dome, so that rivers run off it, with a dry country in its west.
struct Country {
    Land land;
    SocietyWorld world;
    Species sp;
    int river = -1, dry = -1;

    Country() {
        for (int c = 0; c < land.grid->cell_count(); ++c) {
            if (!land.on_land(c)) continue;
            const double d = angle_between(land.grid->center(c), land.home) * Land::R;
            land.elev[c] = static_cast<float>(900.0 - 0.45 * d);
            if (land.x(c) < -600.0) land.rain[c] = 180.0f;
        }
        land.world(world);
        sp = species_at(land);
        double most = 0.0;
        for (int c = 0; c < land.grid->cell_count(); ++c) {
            if (!land.on_land(c) || !world.land(c).settle) continue;
            const LandYield &y = world.land(c);
            if (y.river && y.flow_km3 > most && land.x(c) > -500.0) {
                most = y.flow_km3;
                river = c;
            }
            if (!y.river && !y.lake_shore && land.x(c) < -700.0 && dry < 0) dry = c;
        }
        REQUIRE(river >= 0);
        REQUIRE(dry >= 0);
    }
    Society society() {
        Society s = farming_society(world, sp);
        add_people(s, land.home, "Far");
        return s;
    }
};

// What trade and the mines bring a village in a year.
struct Supply {
    double iron = 0.0, timber = 0.0, coal = 0.0, fibre = 0.0;
};

Group &town_of(Society &s, Country &c, int cell, double people) {
    Group &g = add_group(s, c.world, cell, people, 1.0);
    g.econ.timber_met = 1.0;
    g.econ.fiber_met = 1.0;
    g.way = Way::Farming;
    g.econ.food_in = 0.25 * people;  // its bread is partly bought, so hands can leave the fields
    return g;
}

// A year of its works and nothing else: stocks topped up to what is sent, four seasons, then the accounts.
void year(Society &s, Country &c, const std::vector<Supply> &sent) {
    detail::Ctx x{s, c.world, c.sp, {}, s.season_end_years()};
    for (size_t i = 0; i < s.groups.size(); ++i) {
        Group &g = s.groups[i];
        const Supply &in = sent[std::min(i, sent.size() - 1)];
        g.econ.stock[economy::kIron] = in.iron;
        g.econ.stock[economy::kTimber] = in.timber;
        g.econ.stock[economy::kCoal] = in.coal;
        g.econ.stock[economy::kFiber] = in.fibre;
        g.econ.stock[economy::kWool] = 0.0;
        g.econ.stock[economy::kWares] = 0.0;
        g.econ.last.write().in[economy::kIron] = in.iron;
        g.econ.last.write().in[economy::kFiber] = in.fibre;
    }
    detail::yearly_industry(x);
    for (Group &g : s.groups)
        for (int season = 0; season < 4; ++season) {
            g.econ.stock[economy::kWares] = 0.0;  // sold on as fast as it is made
            detail::works_season(x, g);
        }
    s.season_start_years += 1.0;
    s.season += people::kSeasons;
}

void years(Society &s, Country &c, const std::vector<Supply> &sent, int n) {
    for (int i = 0; i < n; ++i) year(s, c, sent);
}

int events(const Group &g, Kind kind) {
    int n = 0;
    for (const industry::Event &e : g.works.history) n += e.kind == static_cast<uint8_t>(kind) ? 1 : 0;
    return n;
}

// A settled cell on the sea.
int shore_of(Country &c, int but = -1) {
    for (int cell = 0; cell < c.land.grid->cell_count(); ++cell)
        if (cell != but && c.land.on_land(cell) && c.world.land(cell).settle && c.world.land(cell).coast) return cell;
    return -1;
}

const Supply kRich{20000.0, 40000.0, 0.0, 0.0};
const Supply kPoor{0.0, 40000.0, 0.0, 0.0};

}  // namespace

TEST_CASE("phase 8: with iron to work a town sets up workshops; with the same knowledge and no iron it does not") {
    Country c;
    Society s = c.society();
    for (int i = 0; i < 2; ++i) {
        Group &g = town_of(s, c, c.river, 8000.0);
        give(g, kIronWork);
        give(g, kWorkshops);
    }
    years(s, c, {kRich, kPoor}, 20);
    const industry::Works &rich = s.groups[0].works, &poor = s.groups[1].works;
    CHECK(rich.open());
    CHECK(rich.made_last > 0.0f);
    CHECK(rich.recipe == Recipe::Iron);
    CHECK(events(s.groups[0], Kind::Opened) == 1);
    CHECK_FALSE(poor.open());
    CHECK(poor.made_last == 0.0f);
    CHECK(s.groups[1].culture.uses(kWorkshops));  // it knows how; it has nothing to do it with
}

TEST_CASE("phase 8: nothing is made from nothing") {
    Country c;
    Society s = c.society();
    Group &g = town_of(s, c, c.river, 8000.0);
    give(g, kIronWork);
    give(g, kWorkshops);
    years(s, c, {kRich}, 20);
    detail::Ctx x{s, c.world, c.sp, {}, s.season_end_years()};
    Group &t = s.groups[0];
    t.econ.stock[economy::kIron] = 10.0;
    t.econ.stock[economy::kTimber] = 1000.0;
    t.econ.stock[economy::kWares] = 0.0;
    const double made_before = s.industry.wares_made;
    detail::works_season(x, t);
    const double made = t.econ.stock[economy::kWares];
    CHECK(made == doctest::Approx(10.0 / industry::kIronPer));  // no more than the iron allows
    CHECK(t.econ.stock[economy::kIron] == doctest::Approx(0.0));
    CHECK(t.econ.stock[economy::kTimber] < 1000.0);
    CHECK(s.industry.wares_made - made_before == doctest::Approx(made));
    detail::works_season(x, t);
    CHECK(t.econ.stock[economy::kWares] == doctest::Approx(made));  // no iron left, nothing more
}

TEST_CASE("phase 8: a dry town with fibre makes cloth, a path that needs no ore") {
    Country c;
    Society s = c.society();
    Group &g = town_of(s, c, c.dry, 8000.0);
    give(g, kWeaving);
    give(g, kWorkshops);
    years(s, c, {Supply{0.0, 20000.0, 0.0, 20000.0}}, 20);
    CHECK(s.groups[0].works.recipe == Recipe::Cloth);
    CHECK(s.groups[0].works.made_last > 0.0f);
}

TEST_CASE("phase 8: water drives forges by a stream, and engines do it where there is none, for more fuel") {
    Country c;
    Society s = c.society();
    for (const int cell : {c.river, c.dry}) {
        Group &g = town_of(s, c, cell, 20000.0);
        give(g, kIronWork);
        give(g, kWorkshops);
    }
    give(s.groups[0], kWatermill);
    give(s.groups[0], kWaterForges);
    give(s.groups[1], kBlastFurnaces);
    give(s.groups[1], kMachineTools);
    give(s.groups[1], kSteamEngines);
    s.groups[1].civics.supply = 1.0f;  // wells enough to fill a boiler
    const Supply full{60000.0, 200000.0, 0.0, 0.0};
    years(s, c, {full}, 30);
    const industry::Works &wheel = s.groups[0].works, &fire = s.groups[1].works;
    CHECK(wheel.drive == Drive::Water);
    CHECK(wheel.engines == 0.0f);
    CHECK(wheel.made_last > 0.0f);
    CHECK(fire.drive == Drive::Steam);
    CHECK(fire.engines > 0.0f);
    CHECK(fire.made_last > 0.0f);
    CHECK(fire.powered > 0.3f);

    // Without fuel the engines do nothing at all, and the hands alone make far less.
    detail::Ctx x{s, c.world, c.sp, {}, s.season_end_years()};
    Group &t = s.groups[1];
    const auto season = [&](double timber) {
        t.econ.stock[economy::kIron] = 60000.0;
        t.econ.stock[economy::kTimber] = timber;
        t.econ.stock[economy::kCoal] = 0.0;
        t.econ.stock[economy::kWares] = 0.0;
        t.econ.last.write().asked[economy::kWares] = 1.0e6;
        const double could = t.works.could;
        detail::works_season(x, t);
        return std::make_pair(static_cast<double>(t.works.steam), t.works.could - could);
    };
    const auto fed = season(200000.0);
    const auto starved = season(0.0);
    CHECK(fed.first > 0.5);
    CHECK(starved.first == 0.0);
    CHECK(t.econ.stock[economy::kWares] == 0.0);
}

TEST_CASE("phase 8: cut off from iron its workshops stand, and work again when it comes back") {
    Country c;
    Society s = c.society();
    Group &g = town_of(s, c, c.river, 8000.0);
    give(g, kIronWork);
    give(g, kWorkshops);
    years(s, c, {kRich}, 20);
    const float skilled = s.groups[0].works.skill;
    CHECK(skilled > 0.5f);
    years(s, c, {kPoor}, 3);
    CHECK(s.groups[0].works.made_last == 0.0f);
    CHECK(s.groups[0].works.idle == Idle::Material);
    CHECK(s.groups[0].works.hands == 0.0f);
    CHECK(events(s.groups[0], Kind::Stood) == 1);
    CHECK(s.groups[0].works.skill < skilled);  // and the knack goes
    years(s, c, {kRich}, 3);
    CHECK(s.groups[0].works.made_last > 0.0f);
    CHECK(events(s.groups[0], Kind::Resumed) == 1);
}

TEST_CASE("phase 8: rooms nobody mends fall down, and the village remembers it had them") {
    Country c;
    Society s = c.society();
    Group &g = town_of(s, c, c.river, 8000.0);
    give(g, kIronWork);
    give(g, kWorkshops);
    years(s, c, {kRich}, 20);
    years(s, c, {Supply{}}, 30);
    CHECK_FALSE(s.groups[0].works.open());
    CHECK(events(s.groups[0], Kind::Opened) == 1);
    CHECK(events(s.groups[0], Kind::Closed) == 1);
}

TEST_CASE("phase 8: a town that never takes any of it up is no worse off") {
    Country c;
    Society s = c.society();
    Group &g = town_of(s, c, c.river, 8000.0);
    const double saving = farm_saving(g), hands = detail::hands_free(g);
    years(s, c, {kRich}, 20);
    CHECK(farm_saving(s.groups[0]) == doctest::Approx(saving));
    CHECK(detail::hands_free(s.groups[0]) == doctest::Approx(hands));
    CHECK(s.groups[0].works.history.empty());
    CHECK(industry::seen(s.groups[0]) == 0u);
}

TEST_CASE("phase 8: a line is laid where much goes by one road, costs iron and timber, and stops without fuel") {
    Country c;
    Society s = c.society();
    const Group &a0 = town_of(s, c, c.river, 8000.0);
    const int near = c.land.grid->neighbor(c.land.grid->neighbor_begin(c.river));
    town_of(s, c, near, 4000.0);
    (void)a0;
    give(s.groups[0], kRailways);
    TradeLink l;
    l.a = s.groups[0].id;
    l.b = s.groups[1].id;
    l.land = 1.0;
    l.path = {s.groups[0].cell, s.groups[1].cell};
    l.modes = {TravelMode::Land};
    s.links.push_back(l);
    Route r;
    r.from = s.groups[1].id;
    r.to = s.groups[0].id;
    r.good = economy::kIron;
    r.hops = {s.groups[1].id, s.groups[0].id};
    r.arrived_last = 2.0 * industry::kRailFrom;
    s.routes.push_back(r);
    const Supply stocked{500.0, 2000.0, 0.0, 0.0};
    years(s, c, {stocked}, 3);
    REQUIRE(s.industry.rails.size() == 1);
    CHECK(s.industry.rails[0].running == 1);
    CHECK(s.groups[0].works.line == 2);
    CHECK(events(s.groups[0], Kind::Line) == 1);
    // What a year of it costs.
    year(s, c, {stocked});
    CHECK(s.groups[0].econ.stock[economy::kTimber] + s.groups[1].econ.stock[economy::kTimber] < 4000.0);
    // Nothing to mend or burn: it stops, and in time is given up.
    years(s, c, {Supply{}}, 1);
    REQUIRE(s.industry.rails.size() == 1);
    CHECK(s.industry.rails[0].running == 0);
    CHECK(s.groups[0].works.line == 1);
    years(s, c, {Supply{}}, 12);
    CHECK(s.industry.rails.empty());
    CHECK(events(s.groups[0], Kind::LineLost) == 1);
}

TEST_CASE("phase 8: a port builds steamers out of iron and timber, and lays them up without them") {
    Country c;
    int shore = -1;
    for (int cell = 0; cell < c.land.grid->cell_count() && shore < 0; ++cell)
        if (c.land.on_land(cell) && c.world.land(cell).settle && c.world.land(cell).coast) shore = cell;
    REQUIRE(shore >= 0);
    Society s = c.society();
    give(town_of(s, c, shore, 8000.0), kSteamships);
    years(s, c, {Supply{500.0, 2000.0, 0.0, 0.0}}, 3);
    CHECK(s.groups[0].works.fleet >= 0.5f);
    CHECK(events(s.groups[0], Kind::Fleet) == 1);
    years(s, c, {Supply{}}, 8);
    CHECK(s.groups[0].works.fleet == 0.0f);
    CHECK(events(s.groups[0], Kind::FleetLost) == 1);
}

TEST_CASE("phase 8: an unfed steamer keeps its hull and stops serving until it is mended and fuelled again") {
    Country c;
    const int port = shore_of(c), other = shore_of(c, shore_of(c));
    REQUIRE(port >= 0);
    REQUIRE(other >= 0);
    Society s = c.society();
    give(town_of(s, c, port, 8000.0), kSteamships);
    town_of(s, c, other, 4000.0);
    for (People &p : s.peoples) p.sail_since = 0.0;
    TradeLink l;
    l.a = s.groups[0].id;
    l.b = s.groups[1].id;
    l.sea = 1.0;
    l.sailor = s.groups[0].people;
    l.port_a = port;
    l.port_b = other;
    l.path = {port, other};
    l.modes = {TravelMode::Sea};
    s.links.push_back(l);
    s.links_years = 0.0;  // these links stand; none are worked out afresh
    const auto serves = [&] {
        detail::Ctx x{s, c.world, c.sp, {}, s.season_end_years()};
        detail::seasonal_trade(x);
        REQUIRE(s.links.size() == 1);
        return s.links[0].steam;
    };
    // Exactly what is given is there when the year is reckoned; what is left shows what was taken.
    const auto reckon = [&](double iron, double timber) {
        detail::Ctx x{s, c.world, c.sp, {}, s.season_end_years()};
        Group &g = s.groups[0];
        g.econ.stock[economy::kIron] = iron;
        g.econ.stock[economy::kTimber] = timber;
        g.econ.stock[economy::kCoal] = 0.0;
        detail::yearly_industry(x);
        s.season_start_years += 1.0;
        s.season += people::kSeasons;
    };
    const auto iron = [&] { return s.groups[0].econ.stock[economy::kIron]; };
    const auto timber = [&] { return s.groups[0].econ.stock[economy::kTimber]; };
    const industry::Works &w = s.groups[0].works;

    // Gathered before, launched where there is nothing to burn: a hull, and no service.
    s.groups[0].works.rail_iron = static_cast<float>(industry::kFleetIron);
    s.groups[0].works.rail_timber = static_cast<float>(industry::kFleetTimber);
    reckon(0.0, 0.0);
    REQUIRE(w.fleet == 1.0f);
    CHECK_FALSE(w.sailing());
    CHECK_FALSE(serves());
    reckon(industry::kFleetKeepIron, 0.0);
    CHECK(w.fleet == 1.0f);
    CHECK_FALSE(w.sailing());
    CHECK(w.ships == Idle::Fuel);
    CHECK_FALSE(serves());
    CHECK(events(s.groups[0], Kind::Fleet) == 1);

    // Part of a year's fuel runs nothing and is not burned.
    reckon(industry::kFleetKeepIron, industry::kFleetFuel - 1.0);
    CHECK_FALSE(w.sailing());
    CHECK(timber() == doctest::Approx(industry::kFleetFuel - 1.0));
    CHECK(iron() == doctest::Approx(0.0));

    // Mended and fuelled: it serves, for exactly what it takes.
    reckon(industry::kFleetKeepIron + 5.0, industry::kFleetFuel + 7.0);
    CHECK(w.sailing());
    CHECK(serves());
    CHECK(iron() == doctest::Approx(5.0));
    CHECK(timber() == doctest::Approx(7.0));

    // Saved and read back while laid up and while at work.
    for (const bool fed : {true, false}) {
        reckon(industry::kFleetKeepIron, fed ? industry::kFleetFuel : 0.0);
        ByteWriter out;
        w.save(out);
        ByteReader in(out.bytes().data(), out.bytes().size());
        industry::Works back;
        REQUIRE(back.load(in, Simulation::kSaveVersion));
        CHECK(in.remaining() == 0);
        CHECK(back.fleet == w.fleet);
        CHECK(back.sailing() == fed);
        CHECK(back.ships == w.ships);
    }

    // Unmended, the hull itself wears, and it stops at once.
    reckon(0.0, industry::kFleetFuel);
    CHECK(w.fleet < 1.0f);
    CHECK_FALSE(w.sailing());
    CHECK(timber() == doctest::Approx(industry::kFleetFuel));  // no fuel for a ship that cannot go
}

TEST_CASE("phase 8: a line waits for fuel like any other year, and idle it burns none") {
    Country c;
    Society s = c.society();
    town_of(s, c, c.river, 8000.0);
    const int near = c.land.grid->neighbor(c.land.grid->neighbor_begin(c.river));
    town_of(s, c, near, 4000.0);
    give(s.groups[0], kRailways);
    s.industry.rails.push_back(industry::Rail{s.groups[0].id, s.groups[1].id, 2.0f, 0.0f});
    CHECK(s.industry.rails[0].running == 0);  // no service before a year is paid for
    TradeLink l;
    l.a = s.groups[0].id;
    l.b = s.groups[1].id;
    l.land = 1.0;
    l.path = {s.groups[0].cell, s.groups[1].cell};
    l.modes = {TravelMode::Land};
    s.links.push_back(l);
    s.links_years = 0.0;  // these links stand; none are worked out afresh
    const double iron = 2.0 * industry::kRailKeepIron, mend = 2.0 * industry::kRailKeepTimber, fuel = 2.0 * industry::kRailFuel;
    const auto reckon = [&](double wood) {
        detail::Ctx x{s, c.world, c.sp, {}, s.season_end_years()};
        for (Group &g : s.groups) {
            g.econ.stock[economy::kIron] = iron / 2.0;
            g.econ.stock[economy::kTimber] = wood / 2.0;
            g.econ.stock[economy::kCoal] = 0.0;
        }
        detail::yearly_industry(x);
        detail::seasonal_trade(x);
        return s.groups[0].econ.stock[economy::kTimber] + s.groups[1].econ.stock[economy::kTimber];
    };
    CHECK(reckon(mend + 0.5 * fuel) == doctest::Approx(0.5 * fuel));  // half the fuel: none of it is burned
    CHECK(s.industry.rails[0].running == 0);
    CHECK(s.industry.rails[0].why == static_cast<uint8_t>(Idle::Fuel));
    CHECK(s.industry.rails[0].kept == 1.0f);  // mended: as sound as ever
    CHECK(s.groups[0].works.line == 1);
    CHECK_FALSE(s.links[0].rail);
    CHECK(reckon(mend + fuel + 3.0) == doctest::Approx(3.0));
    CHECK(s.industry.rails[0].running == 1);
    CHECK(s.groups[0].works.line == 2);
    CHECK(s.links[0].rail);
}

TEST_CASE("phase 8: engines that go unmended stand, and burn nothing") {
    Country c;
    Society s = c.society();
    Group &g = town_of(s, c, c.river, 20000.0);
    give(g, kIronWork);
    give(g, kWorkshops);
    give(g, kSteamEngines);
    g.works.rooms = 2000.0f;
    g.works.rooms_kept = 1.0f;
    g.works.engines = 1000.0f;
    g.works.engines_kept = 1.0f;
    g.works.recipe = Recipe::Iron;
    const auto season = [&](double iron) {
        detail::Ctx x{s, c.world, c.sp, {}, s.season_end_years()};
        Group &t = s.groups[0];
        t.econ.stock[economy::kIron] = iron;
        t.econ.stock[economy::kTimber] = 100000.0;
        t.econ.stock[economy::kCoal] = 0.0;
        t.econ.stock[economy::kWares] = 0.0;
        t.econ.last.write().asked[economy::kWares] = 1.0e6;
        t.works.burned = 0.0f;
        detail::works_season(x, t);
    };
    season(0.0);
    CHECK(s.groups[0].works.steam == 0.0f);
    CHECK(s.groups[0].works.burned == 0.0f);
    CHECK(s.groups[0].works.engines == 1000.0f);  // still built
    CHECK(s.groups[0].works.engines_kept < 1.0f);
    season(60000.0);
    CHECK(s.groups[0].works.steam > 0.5f);
    CHECK(s.groups[0].works.burned > 0.0f);
}

TEST_CASE("phase 8: works and lines are saved as they stand") {
    Country c;
    Society s = c.society();
    Group &g = town_of(s, c, c.river, 8000.0);
    give(g, kIronWork);
    give(g, kWorkshops);
    years(s, c, {kRich}, 20);
    ByteWriter w;
    s.groups[0].works.save(w);
    industry::State state = s.industry;
    state.rails.push_back(industry::Rail{1, 2, 3.0f, 40.0f});
    state.save(w);
    ByteReader r(w.bytes().data(), w.bytes().size());
    industry::Works works;
    industry::State back;
    REQUIRE(works.load(r, Simulation::kSaveVersion));
    REQUIRE(back.load(r));
    CHECK(works.rooms == s.groups[0].works.rooms);
    CHECK(works.skill == s.groups[0].works.skill);
    CHECK(works.history.size() == s.groups[0].works.history.size());
    CHECK(back.rails.size() == 1);
    CHECK(back.wares_made == state.wares_made);
}
