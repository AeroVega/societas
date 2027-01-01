#include <array>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::economy;

namespace {

struct Valleys {
    Land land;
    SocietyWorld world;
    Species species;
    Society society;
    std::array<int, 7> north, south;

    Valleys() {
        for (int c = 0; c < land.grid->cell_count(); ++c) {
            if (land.on_land(c)) land.elev[c] = 3100.0f;
            land.rain[c] = 2700.0f;
        }
        north = valley(330.0);
        south = valley(-330.0);
        land.world(world);
        species = species_at(land);
        society = farming_society(world, species);
        society.known_km = people::kMaxKnownKm;
    }

    std::array<int, 7> valley(double y) {
        std::array<int, 7> cells{};
        cells[0] = land.at(-430.0, y);
        const Vec3 coast = land.grid->center(land.at(850.0, y));
        for (size_t i = 0; i < cells.size(); ++i) {
            const int c = cells[i];
            land.elev[c] = i + 1 == cells.size() ? -300.0f : 60.0f - 5.0f * static_cast<float>(i);
            if (i + 1 == cells.size()) break;
            int best = -1;
            for (int e = land.grid->neighbor_begin(c); e < land.grid->neighbor_end(c); ++e) {
                const int next = land.grid->neighbor(e);
                if (best < 0 || dot(land.grid->center(next), coast) > dot(land.grid->center(best), coast)) best = next;
            }
            cells[i + 1] = best;
        }
        return cells;
    }

    int village(int cell) {
        auto &g = add_group(society, world, cell, 800.0, 1.0);
        g.econ.stock[kTimber] = g.population * kNeedTimber;
        return g.id;
    }

    Group &group(int id) {
        const auto it = std::find_if(society.groups.begin(), society.groups.end(), [id](const Group &g) { return g.id == id; });
        REQUIRE(it != society.groups.end());
        return *it;
    }

    void tree_trade(int from, int to) {
        group(from).econ.stock[kTimber] = 10000.0;
        group(to).econ.stock[kTimber] = 0.0;
        group(to).econ.timber_met = 0.4;
        detail::Ctx ctx{society, world, species, {}, society.season_end_years()};
        detail::seasonal_trade(ctx);
    }

    const Route *timber(int from, int to) {
        for (const Route &route : society.routes)
            if (route.good == kTimber && route.from == from && route.to == to) return &route;
        return nullptr;
    }

    void steepen() {
        // Raise the upstream plain without changing the downhill direction.
        for (int i = 0; i < 3; ++i) land.elev[north[i]] += 620.0f;
        land.world(world);
        refresh_trade_geography(society, world, species, society.season_end_years());
    }
};

}  // namespace

TEST_CASE("river trade follows connected water and transfers at the villages joined by a road") {
    Valleys v;
    const int upstream = v.village(v.north[0]);
    v.village(v.north[2]);
    v.village(v.north[3]);
    const int downstream = v.village(v.north[5]);
    const int other_up = v.village(v.south[0]);
    const int other_down = v.village(v.south[4]);

    v.tree_trade(upstream, downstream);
    const Route *first = v.timber(upstream, downstream);
    REQUIRE((first && first->open));
    CHECK(first->river > 0.0);
    CHECK(first->land == 0.0);
    CHECK(first->path == std::vector<int32_t>(v.north.begin(), v.north.begin() + 6));
    const double total = first->total;
    v.group(upstream).econ.stock[kTimber] = 0.0;
    v.tree_trade(other_up, other_down);
    const Route *other = v.timber(other_up, other_down);
    REQUIRE((other && other->open));
    CHECK(other->path == std::vector<int32_t>(v.south.begin(), v.south.begin() + 5));
    v.group(other_up).econ.stock[kTimber] = 0.0;

    v.steepen();
    CHECK_FALSE(v.timber(upstream, downstream)->open);
    CHECK(v.timber(upstream, downstream)->total == total);
    CHECK(v.timber(other_up, other_down)->open);
    SocietyView view;
    build_society_view(view, v.society, v.world, 0.0);
    const auto rapid = std::find_if(view.rivers.begin(), view.rivers.end(), [&](const SocietyView::River &r) {
        return r.cell == v.north[2] && r.to == v.north[3];
    });
    REQUIRE(rapid != view.rivers.end());
    CHECK(rapid->passage == RiverPassage::Rapids);
    v.tree_trade(upstream, downstream);
    const Route *detour = v.timber(upstream, downstream);
    REQUIRE((detour && detour->open));
    const double detour_total = detour->total;
    CHECK(detour_total > total);
    REQUIRE(detour->path == std::vector<int32_t>(v.north.begin(), v.north.begin() + 6));
    CHECK(detour->modes == std::vector<TravelMode>{TravelMode::River, TravelMode::River, TravelMode::Land,
                                                  TravelMode::River, TravelMode::River});

    ByteWriter writer;
    v.society.save(writer);
    ByteReader reader(writer.bytes().data(), writer.bytes().size());
    Society reopened;
    REQUIRE(reopened.load(reader, v.world.grid().cell_count()));
    CHECK(reader.at_end());
    v.society = std::move(reopened);
    CHECK(v.timber(upstream, downstream)->modes[2] == TravelMode::Land);
    CHECK(v.timber(upstream, downstream)->total == detour_total);
}

TEST_CASE("river trade stops at rapids when the merchants have no land leg in reach") {
    Valleys v;
    const int upstream = v.village(v.north[0]);
    const int downstream = v.village(v.north[5]);
    v.village(v.south[0]);
    v.village(v.south[4]);
    v.tree_trade(upstream, downstream);
    REQUIRE(v.timber(upstream, downstream) != nullptr);
    const double before = v.timber(upstream, downstream)->total;
    v.steepen();
    v.tree_trade(upstream, downstream);
    const Route *closed = v.timber(upstream, downstream);
    REQUIRE(closed != nullptr);
    CHECK_FALSE(closed->open);
    CHECK(closed->total == before);
}

TEST_CASE("river trade keeps a short land alternative when the cargo would cost more to load") {
    Valleys v;
    for (float &elevation : v.land.elev)
        if (elevation > 3000.0f) elevation = 75.0f;
    v.land.world(v.world);
    const int seller = v.village(v.north[1]);
    const int buyer = v.village(v.north[2]);
    const int other = add_people(v.society, v.land.grid->center(v.north[2]), "Neighbours").id;
    v.group(buyer).people = other;
    v.group(buyer).food_year = 0.2;
    v.group(seller).stores = 4000.0;
    v.group(seller).econ.stock[kLivestock] = 4000.0;
    Contact contact;
    contact.a = 0;
    contact.b = other;
    contact.group_a = seller;
    contact.group_b = buyer;
    v.society.contacts.push_back(contact);
    detail::Ctx ctx{v.society, v.world, v.species, {}, v.society.season_end_years()};
    detail::seasonal_trade(ctx);
    REQUIRE(std::any_of(v.society.links.begin(), v.society.links.end(), [&](const TradeLink &link) {
        return link.a == seller && link.b == buyer && link.river > 0.0;
    }));
    REQUIRE(std::any_of(v.society.routes.begin(), v.society.routes.end(), [&](const Route &route) {
        return route.from == seller && route.to == buyer && route.good == kLivestock && route.open &&
               route.land > 0.0 && route.river == 0.0;
    }));
}

TEST_CASE("river trade can turn into a tributary at a real drainage junction") {
    Valleys v;
    const HexGrid &grid = *v.land.grid;
    const int junction = v.north[2];
    int branch = -1;
    for (int e = grid.neighbor_begin(junction); e < grid.neighbor_end(junction); ++e) {
        const int c = grid.neighbor(e);
        if (v.land.elev[c] < 3000.0f) continue;
        bool touches_lower_reach = false;
        for (int edge = grid.neighbor_begin(c); edge < grid.neighbor_end(c); ++edge)
            touches_lower_reach = touches_lower_reach || v.land.elev[grid.neighbor(edge)] < v.land.elev[junction];
        if (!touches_lower_reach) {
            branch = c;
            break;
        }
    }
    REQUIRE(branch >= 0);
    v.land.elev[branch] = v.land.elev[junction] + 8.0f;
    v.land.world(v.world);
    REQUIRE(v.world.drainage().receiver[branch] == junction);
    REQUIRE(v.world.drainage().receiver[v.north[1]] == junction);
    const int seller = v.village(v.north[0]);
    const int buyer = v.village(branch);
    v.tree_trade(seller, buyer);
    const Route *r = v.timber(seller, buyer);
    REQUIRE((r && r->open));
    CHECK(r->path == std::vector<int32_t>{v.north[0], v.north[1], junction, branch});
    CHECK(r->modes == std::vector<TravelMode>(3, TravelMode::River));
}

TEST_CASE("river passage reserves draft, refuses dry and steep edges, and carries through lakes") {
    Drainage d;
    d.land = {1, 1};
    d.lake = {0, 0};
    d.receiver = {1, -1};
    d.filled_m = {50.0f, 40.0f};
    d.flow_km3 = {32.0f, 64.0f};
    std::vector<float> land{50.0f, 40.0f};
    CHECK(river_reach(d, land, 0, 25.0, 1.0).passage == RiverPassage::Open);
    CHECK(river_reach(d, land, 0, 25.0, 0.07).passage == RiverPassage::Shallow);
    CHECK(river_reach(d, land, 0, 25.0, 0.0).passage == RiverPassage::Dry);
    CHECK(river_reach(d, land, 0, 2.0, 1.0).passage == RiverPassage::Rapids);
    land = {48.0f, 40.0f};
    d.lake = {1, 1};
    d.filled_m = {52.0f, 52.0f};
    d.flow_km3 = {0.05f, 0.05f};
    CHECK(river_reach(d, land, 0, 25.0, 1.0).passage == RiverPassage::Lake);
}

// A Living Town's TownFlow with river legs: river arrivals and departures are
// counted as river, never as land haulage, and a transfer village on the way
// counts nothing (it is a hop, not a delivery).
TEST_CASE("town flow counts river cargo as river and nothing at the transfer villages") {
    Valleys v;
    const int upstream = v.village(v.north[0]);
    const int transfer_a = v.village(v.north[2]);
    const int transfer_b = v.village(v.north[3]);
    const int downstream = v.village(v.north[5]);
    v.village(v.south[0]);
    v.village(v.south[4]);
    v.tree_trade(upstream, downstream);
    const Route *r = v.timber(upstream, downstream);
    REQUIRE((r && r->open));
    REQUIRE(r->modes.front() == TravelMode::River);
    REQUIRE(r->modes.back() == TravelMode::River);
    const TownFlow &out = v.group(upstream).econ.flow.read();
    const TownFlow &in = v.group(downstream).econ.flow.read();
    CHECK(out.season_river_out[kTimber] > 0.0);
    CHECK(out.season_land_out[kTimber] == 0.0);
    CHECK(in.season_river_in[kTimber] > 0.0);
    CHECK(in.season_land_in[kTimber] == 0.0);
    CHECK(in.season_sea_in[kTimber] == 0.0);
    CHECK(in.port_sea_in[kTimber] == 0.0);
    CHECK(in.season_river_in[kTimber] == doctest::Approx(r->arrived));
    for (const int id : {transfer_a, transfer_b}) {
        const TownFlow &t = v.group(id).econ.flow.read();
        CHECK(t.season_river_in[kTimber] == 0.0);
        CHECK(t.season_river_out[kTimber] == 0.0);
        CHECK(t.season_land_in[kTimber] == 0.0);
        CHECK(t.season_land_out[kTimber] == 0.0);
    }

    // The river counters are saved with the rest of the village's flow.
    ByteWriter writer;
    v.society.save(writer);
    ByteReader reader(writer.bytes().data(), writer.bytes().size());
    Society reopened;
    REQUIRE(reopened.load(reader, v.world.grid().cell_count()));
    const Group *again = reopened.group(downstream);
    REQUIRE(again != nullptr);
    CHECK(again->econ.flow->season_river_in[kTimber] == in.season_river_in[kTimber]);
}

// A route that runs down the river to its mouth and then crosses water: the
// harbour is the village at the river mouth where the sea part begins, and the
// landing is the village where it ends.
TEST_CASE("a mixed river and sea route puts its ports at the villages where the sea part begins and ends") {
    Valleys v;
    const HexGrid &grid = *v.land.grid;
    const int mouth_cell = v.north[5], sea_cell = v.north[6];
    int far_cell = -1;
    for (int e = grid.neighbor_begin(sea_cell); e < grid.neighbor_end(sea_cell); ++e) {
        const int c = grid.neighbor(e);
        if (c != mouth_cell && v.land.on_land(c) && std::find(v.north.begin(), v.north.end(), c) == v.north.end()) {
            far_cell = c;
            break;
        }
    }
    REQUIRE(far_cell >= 0);
    const int upstream = v.village(v.north[0]);
    const int mouth = v.village(mouth_cell);
    const int far = v.village(far_cell);
    Route r;
    r.from = upstream;
    r.to = far;
    r.path = {v.north[0], v.north[1], v.north[2], v.north[3], v.north[4], mouth_cell, sea_cell, far_cell};
    r.modes = {TravelMode::River, TravelMode::River, TravelMode::River, TravelMode::River, TravelMode::River,
               TravelMode::Sea, TravelMode::Sea};
    r.river = 1.0;
    r.sea = 1.0;
    int32_t embark = -1, landing = -1;
    route_port_cells(r, v.world.elevation(), v.world.sea(), embark, landing);
    CHECK(embark == mouth_cell);
    CHECK(landing == far_cell);
    CHECK(resolve_port_group(v.society, grid, embark, upstream) == mouth);
    CHECK(resolve_port_group(v.society, grid, landing, far) == far);
}

// A village at a river mouth takes timber down the river and salt over the
// water: each counted once, by the way it came.
TEST_CASE("a sea route and a river route deliver to the same village, each counted by its way") {
    Valleys v;
    const HexGrid &grid = *v.land.grid;
    const int mouth_cell = v.north[5], sea_cell = v.north[6];
    int far_cell = -1;
    for (int e = grid.neighbor_begin(sea_cell); e < grid.neighbor_end(sea_cell); ++e) {
        const int c = grid.neighbor(e);
        if (c != mouth_cell && v.land.on_land(c) && std::find(v.north.begin(), v.north.end(), c) == v.north.end()) {
            far_cell = c;
            break;
        }
    }
    REQUIRE(far_cell >= 0);
    v.society.peoples.front().sail_since = 0.0;
    // The far shore first: the crossing's boats are kept at the lower id's end, and the mouth
    // (short of timber, as it buys it) could not keep them.
    const int far = v.village(far_cell);
    const int upstream = v.village(v.north[0]);
    const int mouth = v.village(mouth_cell);
    // The network once (by land), then a crossing of the water between the mouth and the far shore.
    {
        detail::Ctx ctx{v.society, v.world, v.species, {}, v.society.season_end_years()};
        detail::build_links(ctx);
    }
    TradeLink sea;
    sea.a = std::min(mouth, far);
    sea.b = std::max(mouth, far);
    sea.sea = 0.1;
    sea.sailor = v.group(mouth).people;
    sea.path = {mouth_cell, sea_cell, far_cell};
    sea.modes = {TravelMode::Sea, TravelMode::Sea};
    sea.port_a = mouth_cell;
    sea.port_b = far_cell;
    if (sea.a != mouth) {
        std::reverse(sea.path.begin(), sea.path.end());
        std::swap(sea.port_a, sea.port_b);
    }
    // Only the water joins the two shores (the overland way round is left out).
    v.society.links.erase(std::remove_if(v.society.links.begin(), v.society.links.end(),
                                         [&](const TradeLink &l) { return l.a == sea.a && l.b == sea.b; }),
                          v.society.links.end());
    v.society.links.push_back(sea);
    v.society.storm_until = -1e9;
    for (const int id : {upstream, mouth, far}) {
        v.group(id).econ.fiber_met = 1.0;
        v.group(id).econ.timber_met = 1.0;
        v.group(id).econ.salt_met = 1.0;
    }
    v.group(far).econ.stock[kSalt] = 10000.0;
    v.group(mouth).econ.stock[kSalt] = 0.0;
    v.group(mouth).econ.salt_met = 0.2;
    v.group(upstream).econ.stock[kSalt] = 0.0;
    {
        detail::Ctx ctx{v.society, v.world, v.species, {}, v.society.season_end_years()};
        INFO("the crossing: " << detail::link_closed(ctx, v.society.links.back()));
        REQUIRE(detail::link_closed(ctx, v.society.links.back()).empty());
    }
    v.tree_trade(upstream, mouth);
    const Route *timber = v.timber(upstream, mouth);
    REQUIRE((timber && timber->open));
    CHECK(timber->sea == 0.0);
    const Route *salt = nullptr;
    for (const Route &route : v.society.routes)
        if (route.good == kSalt && route.to == mouth && route.open) salt = &route;
    REQUIRE(salt != nullptr);
    INFO("salt route: land " << salt->land << ", sea " << salt->sea << ", closed: " << salt->closed_why);
    CHECK(salt->from == far);
    CHECK(salt->by_sea());
    const TownFlow &m = v.group(mouth).econ.flow.read();
    CHECK(m.season_river_in[kTimber] > 0.0);
    CHECK(m.season_land_in[kTimber] == 0.0);
    CHECK(m.season_sea_in[kTimber] == 0.0);
    CHECK(m.season_sea_in[kSalt] > 0.0);
    CHECK(m.season_river_in[kSalt] == 0.0);
    CHECK(m.season_land_in[kSalt] == 0.0);
    CHECK(m.port_sea_in[kSalt] > 0.0);  // the mouth is its own harbour
    CHECK(m.port_sea_in[kTimber] == 0.0);
    CHECK(v.group(far).econ.flow->port_sea_out[kSalt] > 0.0);
}

// Before the first village: a band or camp keeps no boats and no links. A river
// route to a village that has become a camp closes, and opens again once the
// place is a village.
TEST_CASE("a river route closes while one end is a camp and reopens when it is a village again") {
    Valleys v;
    const int upstream = v.village(v.north[0]);
    const int downstream = v.village(v.north[5]);
    v.village(v.south[0]);
    v.village(v.south[4]);
    v.tree_trade(upstream, downstream);
    const Route *r = v.timber(upstream, downstream);
    REQUIRE((r && r->open && r->river > 0.0));

    v.group(downstream).survival.home = Home::Camp;
    {
        detail::Ctx ctx{v.society, v.world, v.species, {}, v.society.season_end_years()};
        TradeLink l;
        l.a = upstream;
        l.b = downstream;
        l.path = {v.north[0], v.north[5]};
        CHECK(detail::link_closed(ctx, l) == "one end of the route has become a camp");
    }
    detail::econ_begin_season(v.group(downstream));
    v.tree_trade(upstream, downstream);
    CHECK(std::none_of(v.society.links.begin(), v.society.links.end(), [&](const TradeLink &l) {
        return l.river > 0.0 && (l.a == downstream || l.b == downstream);
    }));
    r = v.timber(upstream, downstream);
    REQUIRE(r != nullptr);
    CHECK_FALSE(r->open);
    CHECK(v.group(downstream).econ.flow->season_river_in[kTimber] == 0.0);

    v.group(downstream).survival.home = Home::Village;
    v.tree_trade(upstream, downstream);
    r = v.timber(upstream, downstream);
    REQUIRE(r != nullptr);
    CHECK(r->open);
    CHECK(r->river > 0.0);
}

namespace {

struct Heard {
    bool linked = false, knows = false;
    float heard = 0.0f;
    int32_t from = -1;
};

// Two villages of two peoples at the ends of the north valley, nothing else
// between them but the river (the mountains close the land around it). The
// upstream village keeps granaries a year at a time; the river carries timber.
Heard hear_downstream(bool blocked) {
    Valleys v;
    add_people(v.society, v.world.grid().center(v.north[5]), "Kesh");
    const int upstream = v.village(v.north[0]);
    const int downstream = v.village(v.north[5]);
    v.group(downstream).people = 1;
    v.village(v.south[0]);
    v.village(v.south[4]);
    Contact met;  // the two peoples know each other, at peace
    met.a = 0;
    met.b = 1;
    met.group_a = upstream;
    met.group_b = downstream;
    v.society.contacts.push_back(met);
    if (blocked) v.steepen();
    Heard out;
    for (int year = 0; year < 60 && !out.knows; ++year) {
        Group &giver = v.group(upstream);
        giver.culture.known.set(culture::kGranaries);
        giver.culture.heard[culture::kGranaries] = 1.0f;
        giver.culture.use[culture::kGranaries] = 1.0f;
        giver.culture.from[culture::kGranaries] = 0;
        v.tree_trade(upstream, downstream);
        out.linked = out.linked || std::any_of(v.society.links.begin(), v.society.links.end(), [&](const TradeLink &l) {
            return (l.a == upstream && l.b == downstream) || (l.a == downstream && l.b == upstream);
        });
        detail::Ctx ctx{v.society, v.world, v.species, {}, v.society.season_end_years()};
        detail::yearly_culture(ctx);
        v.society.season_start_years += 1.0;
        out.knows = v.group(downstream).culture.knows(culture::kGranaries);
    }
    const Group &taker = v.group(downstream);
    out.heard = taker.culture.heard[culture::kGranaries];
    out.from = taker.culture.from[culture::kGranaries];
    return out;
}

}  // namespace

TEST_CASE("a navigable river carries a practice between two peoples; a river blocked by rapids carries nothing") {
    const Heard open = hear_downstream(false);
    CHECK(open.linked);
    CHECK(open.knows);
    CHECK(open.from == 0);
    const Heard shut = hear_downstream(true);
    CHECK_FALSE(shut.linked);
    CHECK_FALSE(shut.knows);
    CHECK(shut.heard == 0.0f);
}

TEST_CASE("a save with a mixed river route, a camp's cache, a town's flow and a chief's seat reopens byte for byte") {
    Valleys v;
    const int upstream = v.village(v.north[0]);
    v.village(v.north[2]);
    v.village(v.north[3]);
    const int downstream = v.village(v.north[5]);
    const int camp = v.village(v.south[0]);
    v.village(v.south[4]);
    v.steepen();
    v.tree_trade(upstream, downstream);
    const Route *route = v.timber(upstream, downstream);
    REQUIRE((route && route->open));
    REQUIRE(std::count(route->modes.begin(), route->modes.end(), TravelMode::Land) == 1);
    REQUIRE(std::count(route->modes.begin(), route->modes.end(), TravelMode::River) == 4);
    const double river_in = v.group(downstream).econ.flow->season_river_in[kTimber];
    REQUIRE(river_in > 0.0);
    const std::vector<TravelMode> modes = route->modes;

    Group &c = v.group(camp);
    c.survival.home = Home::Camp;
    c.survival.fire = true;
    c.survival.cache_cell = v.south[1];
    c.survival.cache[kGrain] = 37.5;
    c.survival.provision = Provision::Stored;
    const double c_cached = c.survival.cached_food();
    REQUIRE(c_cached > 0.0);
    People &people = v.society.peoples.front();
    people.culture.seat = downstream;
    people.culture.hierarchy = 0.55;
    v.group(downstream).culture.seat_days = 0.0;
    v.group(upstream).culture.tribute = 21.0;

    ByteWriter first;
    v.society.save(first);
    ByteReader reader(first.bytes().data(), first.bytes().size());
    Society reopened;
    REQUIRE(reopened.load(reader, v.world.grid().cell_count()));
    CHECK(reader.at_end());
    ByteWriter again;
    reopened.save(again);
    CHECK(again.bytes() == first.bytes());

    v.society = std::move(reopened);
    CHECK(v.timber(upstream, downstream)->modes == modes);
    CHECK(v.group(downstream).econ.flow->season_river_in[kTimber] == river_in);
    CHECK(v.group(camp).survival.home == Home::Camp);
    CHECK(v.group(camp).survival.cache_cell == v.south[1]);
    CHECK(v.group(camp).survival.cached_food() == c_cached);
    CHECK(v.society.peoples.front().culture.seat == downstream);
    CHECK(v.group(upstream).culture.tribute == 21.0);
}

TEST_CASE("a landing voice follows its route across two centuries and falls quiet when it closes") {
    Valleys v;
    const int upstream = v.village(v.north[0]);
    const int downstream = v.village(v.north[5]);
    v.tree_trade(upstream, downstream);
    REQUIRE(v.timber(upstream, downstream));
    Group &g = v.group(upstream);
    g.way = Way::Farming;
    g.tamed = living::kFoodAndHerds;
    g.season_river = 2.0;
    g.problem = 0;
    Problem p;
    p.id = 0;
    p.kind = ProblemKind::Flood;
    p.stage = ProblemStage::Warning;
    p.cause = "The river is high.";
    v.society.problems.push_back(p);
    for (int year = 0; year <= 200; year += 2) {
        v.society.season = year * 4;
        v.society.problems[0].kind = year < 100 ? ProblemKind::Flood : ProblemKind::Drought;
        v.society.problems[0].cause = year < 100 ? "The river is high." : "The river is low.";
        g.season_river = year < 100 ? 2.0 : 0.5;
        detail::Ctx ctx{v.society, v.world, v.species, {}, static_cast<double>(year)};
        detail::seasonal_voices(ctx);
    }
    const RecurringVoiceKey key{v.north[0], RecurringRole::RiverLanding};
    auto found = std::find_if(v.society.recurring_voices.begin(), v.society.recurring_voices.end(),
                              [&](const RecurringVoice &voice) { return voice.key == key; });
    REQUIRE(found != v.society.recurring_voices.end());
    CHECK(found->active);
    REQUIRE(found->history.size() > 2);
    CHECK(found->history.front().years == doctest::Approx(0.0));
    CHECK(found->history.back().years == doctest::Approx(198.0));
    CHECK(std::any_of(found->history.begin(), found->history.end(), [](const Voice &word) {
        return !word.misleading && word.text.find("river is high") != std::string::npos;
    }));
    CHECK(std::any_of(found->history.begin(), found->history.end(), [](const Voice &word) {
        return !word.misleading && word.text.find("river is low") != std::string::npos;
    }));
    // A raised riverbed blocks the old route, as a silted reach would.
    // The simulation has no sediment process; this changes the terrain directly.
    v.land.elev[v.north[3]] += 620.0f;
    v.land.world(v.world);
    refresh_trade_geography(v.society, v.world, v.species, 202.0);
    REQUIRE_FALSE(v.timber(upstream, downstream)->open);
    CHECK_FALSE(found->active);  // geography refresh ends it immediately
    REQUIRE_FALSE(found->changes.empty());
    CHECK(found->changes.back().text.find("shape of the land") != std::string::npos);
    detail::Ctx ctx{v.society, v.world, v.species, {}, 202.0};
    detail::seasonal_voices(ctx);
    CHECK_FALSE(found->active);
    CHECK(std::any_of(v.society.record.begin(), v.society.record.end(), [&](const RecordEntry &entry) {
        return entry.title == found->label + " falls quiet";
    }));
}

TEST_CASE("a granary voice ends when the village stops using the practice") {
    Valleys v;
    const int id = v.village(v.north[0]);
    Group &g = v.group(id);
    g.culture.use[culture::kGranaries] = 1.0f;
    g.problem = 0;
    g.season_river = 1.0;
    Problem p;
    p.id = 0;
    p.kind = ProblemKind::Drought;
    p.stage = ProblemStage::Warning;
    p.cause = "A dry year.";
    v.society.problems.push_back(p);
    detail::Ctx first{v.society, v.world, v.species, {}, 0.0};
    detail::seasonal_voices(first);
    REQUIRE(v.society.recurring_voices.size() == 1);
    CHECK(v.society.recurring_voices[0].key.role == RecurringRole::Granary);
    REQUIRE(v.society.recurring_voices[0].history.size() == 1);
    g.culture.use[culture::kGranaries] = 0.0f;
    g.culture.use[culture::kDrying] = 1.0f;
    detail::Ctx later{v.society, v.world, v.species, {}, 2.0};
    detail::seasonal_voices(later);
    CHECK_FALSE(v.society.recurring_voices[0].active);
    CHECK(v.society.record.back().cause == "The village no longer uses raised granaries.");
}

TEST_CASE("large lakes grant shore harbor status and allow sailing across water regardless of salinity") {
    Land l;
    const auto &g = l.grid;
    for (int c = 0; c < g->cell_count(); ++c) {
        if (!l.on_land(c)) continue;
        const double km = angle_between(g->center(c), l.home) * Land::R;
        l.elev[c] = 600.0f;
        l.temp[c] = 12.0f;
        l.rain[c] = 1500.0f;
        if (km < 380.0) l.elev[c] = static_cast<float>(600.0 - 500.0 * (1.0 - km / 380.0));
    }
    SocietyWorld w;
    l.world(w);
    const Drainage &d = w.drainage();
    int lake_cell = -1, shore_cell = -1;
    for (int c = 0; c < g->cell_count(); ++c) {
        if (!d.large_lake(c)) continue;
        for (int e = g->neighbor_begin(c); e < g->neighbor_end(c); ++e) {
            const int k = g->neighbor(e);
            if (d.land[k] && !d.lake[k]) {
                lake_cell = c;
                shore_cell = k;
                break;
            }
        }
        if (shore_cell >= 0) break;
    }
    REQUIRE(lake_cell >= 0);
    REQUIRE(shore_cell >= 0);
    const LandYield ly = w.land(shore_cell);
    CHECK(ly.lake_shore);
    CHECK(ly.large_lake_shore);
    // Freshwater Great Lake shore should NOT be a salt source.
    CHECK(!d.salt_lake(lake_cell));
    CHECK(!ly.salt);
    // Without sailing, crossing into the large lake is blocked; with sailing, it uses open-water sail cost.
    int e_to_lake = -1;
    for (int e = g->neighbor_begin(shore_cell); e < g->neighbor_end(shore_cell); ++e)
        if (g->neighbor(e) == lake_cell) e_to_lake = e;
    REQUIRE(e_to_lake >= 0);
    CHECK(std::isinf(w.trade_step(shore_cell, e_to_lake, false)));
    CHECK(std::isfinite(w.trade_step(shore_cell, e_to_lake, true)));
}
