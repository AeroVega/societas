#include <array>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::economy;

namespace {

// A valley that runs to the sea through flat high land: a river as big as the rain makes it. The
// chain of cells is the river's course; its two banks are the land on either hand.
struct River {
    Land land;
    SocietyWorld world;
    Species species;
    Society society;
    std::array<int, 7> course{};

    explicit River(float rain_mm, float plain_m = 400.0f) {
        for (int c = 0; c < land.grid->cell_count(); ++c) {
            if (land.on_land(c)) land.elev[c] = plain_m;
            land.rain[c] = rain_mm;
        }
        const double y = 0.0;
        course[0] = land.at(-430.0, y);
        const Vec3 coast = land.grid->center(land.at(850.0, y));
        for (size_t i = 0; i < course.size(); ++i) {
            const int c = course[i];
            land.elev[c] = i + 1 == course.size() ? -300.0f : 60.0f - 5.0f * static_cast<float>(i);
            if (i + 1 == course.size()) break;
            int best = -1;
            for (int e = land.grid->neighbor_begin(c); e < land.grid->neighbor_end(c); ++e) {
                const int next = land.grid->neighbor(e);
                if (best < 0 || dot(land.grid->center(next), coast) > dot(land.grid->center(best), coast)) best = next;
            }
            course[i + 1] = best;
        }
        land.world(world);
        species = species_at(land);
        society = farming_society(world, species);
        society.known_km = people::kMaxKnownKm;
    }

    const Drainage &d() const { return world.drainage(); }
    const HexGrid &grid() const { return world.grid(); }

    // A bank cell on each side of the river at the course's cell `i`.
    std::array<int, 2> banks(int i) const {
        std::array<int, 2> out{-1, -1};
        const int cell = course[static_cast<size_t>(i)];
        for (int e = grid().neighbor_begin(cell); e < grid().neighbor_end(cell); ++e) {
            const int k = grid().neighbor(e);
            if (!d().land[k]) continue;
            const int bank = river_bank(d(), grid(), cell, k);
            if (bank > 0 && out[bank - 1] < 0) out[static_cast<size_t>(bank - 1)] = k;
        }
        return out;
    }

    Group &village(int cell, double people = 800.0) {
        Group &g = add_group(society, world, cell, people, 1.0);
        g.econ.stock[kTimber] = g.population * kNeedTimber;
        return g;
    }

    const TradeLink *link(int32_t a, int32_t b) const {
        for (const TradeLink &l : society.links)
            if (l.a == std::min(a, b) && l.b == std::max(a, b) && l.land > 0.0) return &l;
        return nullptr;
    }

    void rebuild() {
        detail::Ctx ctx{society, world, species, {}, society.season_end_years()};
        detail::build_links(ctx);
    }
};

}  // namespace

TEST_CASE("a step crosses a river only between its far bank and its course") {
    River r(250.0f);
    const int mid = r.course[4];
    REQUIRE(r.d().river(mid));
    const auto banks = r.banks(4);  // near bank, far bank
    REQUIRE(banks[0] >= 0);
    REQUIRE(banks[1] >= 0);
    const int up = r.course[3], down = r.course[5];
    CHECK(river_crossing_cell(r.d(), r.grid(), banks[1], mid) == mid);
    CHECK(river_crossing_cell(r.d(), r.grid(), mid, banks[1]) == mid);  // the same either way
    CHECK(river_crossing_cell(r.d(), r.grid(), banks[0], mid) == -1);   // a village on a river stands on its near bank
    CHECK(river_crossing_cell(r.d(), r.grid(), up, mid) == -1);         // along the river's own course
    CHECK(river_crossing_cell(r.d(), r.grid(), mid, down) == -1);
    CHECK(river_crossing_cell(r.d(), r.grid(), banks[0], banks[0]) == -1);
    CHECK(river_bank(r.d(), r.grid(), r.course[0], banks[1]) == 0);     // a river's source has no far bank: walk round it
}

TEST_CASE("a big river costs days to cross, and a ferry or a bridge costs less") {
    River r(250.0f);
    const int mid = r.course[4];
    const auto banks = r.banks(4);
    REQUIRE((banks[0] >= 0 && banks[1] >= 0));
    CHECK(crossings::river_width_m(r.d().flow_km3[mid]) > 100.0);
    CHECK(r.world.crossing_kind(mid, nullptr) == CrossingKind::Raft);
    const double raft = r.world.crossing_extra(banks[1], mid);
    CHECK(raft >= crossings::kRaftDays);
    CHECK(r.world.crossing_extra(mid, banks[1]) == raft);
    CHECK(r.world.crossing_extra(banks[0], mid) == 0.0);

    CrossingServices ferry{{mid, CrossingKind::Ferry}};
    r.world.set_crossing_services(&ferry);
    CHECK(r.world.crossing_extra(banks[1], mid) == doctest::Approx(crossings::kFerryDays));
    CrossingServices bridge{{mid, CrossingKind::Bridge}};
    r.world.set_crossing_services(&bridge);
    CHECK(r.world.crossing_extra(banks[1], mid) == doctest::Approx(crossings::kBridgeDays));
    r.world.set_crossing_services(nullptr);
    CHECK(crossings::kBridgeDays < crossings::kFerryDays);
    CHECK(crossings::kFerryDays < raft);
}

TEST_CASE("a small stream does not block a way") {
    River r(150.0f);
    // The stream is small enough to wade wherever it is a river at all.
    bool any = false;
    for (int i = 0; i < 6; ++i) {
        const int c = r.course[static_cast<size_t>(i)];
        if (!r.d().river(c)) continue;
        any = true;
        CHECK(r.d().flow_km3[c] < crossings::kFordMaxKm3);
        CHECK(r.world.crossing_kind(c, nullptr) == CrossingKind::Ford);
        const auto banks = r.banks(i);
        if (banks[1] >= 0) CHECK(r.world.crossing_extra(banks[1], c) == doctest::Approx(crossings::kFordDays));
    }
    CHECK(any);
}

TEST_CASE("a land link across a big river carries the cost of crossing it") {
    River r(600.0f);
    const auto banks = r.banks(5);
    REQUIRE((banks[0] >= 0 && banks[1] >= 0));
    // Short of timber and fiber they keep no boats, so no ferry: a raft.
    Group &ga = r.village(banks[0]);
    ga.econ.timber_met = ga.econ.fiber_met = 0.0;
    Group &gb = r.village(banks[1]);
    gb.econ.timber_met = gb.econ.fiber_met = 0.0;
    const int32_t a = ga.id, b = gb.id;
    r.rebuild();
    const TradeLink *across = r.link(a, b);
    REQUIRE(across != nullptr);
    const auto crossings = r.world.crossings_along(across->path, across->modes, nullptr);
    REQUIRE_FALSE(crossings.empty());
    // The river's own crossing is the biggest; the others are the streams that run into it.
    const RiverCrossing big = *std::max_element(crossings.begin(), crossings.end(),
                                                [](const RiverCrossing &p, const RiverCrossing &q) { return p.days < q.days; });
    CHECK(big.kind == CrossingKind::Raft);
    CHECK(big.days >= crossings::kRaftDays);
    double total = 0.0;
    for (const RiverCrossing &c : crossings) total += c.days;
    CHECK(across->land >= total);
    const double raft_days = across->land;

    // The same two villages after a bridge: the way is the same, the days are fewer.
    Bridge bridge;
    bridge.cell = big.cell;
    bridge.group = a;
    bridge.people = 0;
    r.society.bridges.push_back(bridge);
    r.rebuild();
    const TradeLink *bridged = r.link(a, b);
    REQUIRE(bridged != nullptr);
    CHECK(bridged->land < raft_days);
    const CrossingServices services = crossing_services(r.society, r.world);
    REQUIRE(services.count(bridge.cell) == 1);
    CHECK(services.at(bridge.cell) == CrossingKind::Bridge);
    CHECK(r.world.crossing_kind(bridge.cell, &services) == CrossingKind::Bridge);
}

TEST_CASE("a village that keeps boats runs a ferry at the river beside it") {
    River r(600.0f);
    const auto banks = r.banks(5);
    REQUIRE((banks[0] >= 0 && banks[1] >= 0));
    Group &g = r.village(banks[0], 800.0);
    g.econ.timber_met = 1.0;
    g.econ.fiber_met = 1.0;
    const CrossingServices services = crossing_services(r.society, r.world);
    REQUIRE_FALSE(services.empty());
    for (const auto &[cell, kind] : services) {
        CHECK(kind == CrossingKind::Ferry);
        CHECK(r.d().river(cell));
    }
    // Short of timber, it keeps no boats and runs no ferry.
    g.econ.timber_met = 0.1;
    CHECK(crossing_services(r.society, r.world).empty());
}

TEST_CASE("a people with the labour bridges a river where goods cross it in numbers") {
    River r(600.0f);
    const auto banks = r.banks(5);
    REQUIRE((banks[0] >= 0 && banks[1] >= 0));
    Group &a = r.village(banks[0]);
    a.econ.timber_met = 1.0;
    Group &b = r.village(banks[1]);
    const int32_t from = a.id, to = b.id;
    People &people = add_people(r.society, r.land.grid->center(banks[0]), "Builders");
    a.people = b.people = people.id;
    r.rebuild();
    const TradeLink *across = r.link(from, to);
    REQUIRE(across != nullptr);
    const auto along = r.world.crossings_along(across->path, across->modes, nullptr);
    REQUIRE_FALSE(along.empty());
    const int cell = std::max_element(along.begin(), along.end(), [](const RiverCrossing &p, const RiverCrossing &q) { return p.days < q.days; })->cell;

    Route route;
    route.id = 0;
    route.from = from;
    route.to = to;
    route.good = kGrain;
    route.hops = {from, to};
    route.path = across->path;
    route.modes = across->modes;
    route.sent_last = 5000.0;
    r.society.routes.push_back(route);

    detail::Ctx ctx{r.society, r.world, r.species, {}, 50.0};
    // Not enough coordination, no bridge.
    r.society.peoples.back().culture.coordination = 0.05;
    detail::build_bridges(ctx);
    CHECK(r.society.bridges.empty());
    // Little traffic, no bridge.
    r.society.peoples.back().culture.coordination = 0.6;
    r.society.peoples.back().culture.polity = culture::Polity::Elders;  // a great river takes a council's or a chief's works
    r.society.routes.back().sent_last = 10.0;
    detail::build_bridges(ctx);
    CHECK(r.society.bridges.empty());
    // A bridgewright helps at a busy ferry below its usual threshold.
    Society taught = r.society;
    const bool ferried = detail::services_of(taught, r.world).count(cell) != 0;
    taught.routes.back().sent_last = 0.85 * (ferried ? crossings::kBridgeTrafficFerry : crossings::kBridgeTrafficRaft);
    taught.acumen = Society::cost(Society::bridgewright);
    taught.inspire(from, Society::bridgewright, r.world.grid(), 0.0);
    taught.season += 64;
    detail::Ctx taught_ctx{taught, r.world, r.species, {}, 50.0};
    detail::build_bridges(taught_ctx);
    CHECK_FALSE(taught.bridges.empty());
    // Enough of both.
    r.society.routes.back().sent_last = 5000.0;
    const size_t records = r.society.record.size();
    detail::build_bridges(ctx);
    REQUIRE_FALSE(r.society.bridges.empty());
    const size_t built = r.society.bridges.size();
    const auto at = std::find_if(r.society.bridges.begin(), r.society.bridges.end(), [&](const Bridge &b) { return b.cell == cell; });
    REQUIRE(at != r.society.bridges.end());
    CHECK(at->people == people.id);
    CHECK(at->years == 50.0);
    CHECK(r.society.record.size() == records + built);
    CHECK(r.society.record.back().title.find("bridge") != std::string::npos);
    // Each is built once.
    detail::build_bridges(ctx);
    CHECK(r.society.bridges.size() == built);

    // And it is saved.
    ByteWriter writer;
    r.society.save(writer);
    ByteReader reader(writer.bytes().data(), writer.bytes().size());
    Society reopened;
    REQUIRE(reopened.load(reader, r.world.grid().cell_count()));
    CHECK(reader.at_end());
    REQUIRE(reopened.bridges.size() == built);
    CHECK(reopened.bridges[0].cell == r.society.bridges[0].cell);
    CHECK(reopened.bridges[0].record == r.society.bridges[0].record);
}

TEST_CASE("the links across a river are worked out the same way twice") {
    auto links_of = []() {
        River r(600.0f);
        const auto banks = r.banks(5);
        r.village(banks[0]);
        r.village(banks[1]);
        r.village(r.banks(3)[0]);
        r.village(r.banks(3)[1]);
        r.rebuild();
        std::vector<std::pair<std::vector<int32_t>, double>> out;
        for (const TradeLink &l : r.society.links) out.emplace_back(l.path, l.land);
        return out;
    };
    const auto first = links_of(), second = links_of();
    CHECK(!first.empty());
    CHECK(first == second);
}
