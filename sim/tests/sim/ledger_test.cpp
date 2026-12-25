// A Ledger for a Growing World (sim/ledger.h): the society views' cells and
// picture, the ledger's rows, the yearly samples behind growth, and the
// places and peoples the player follows. Scenarios on the made-up land.
#include <algorithm>
#include <cmath>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/ledger.h"
#include "societas/sim/simulation.h"
#include "societas/util/half.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

// Two peoples on the made-up land, a few years on so their land is worked out.
struct TwoPeoples {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    int32_t big = -1, small = -1, hungry = -1;
    TwoPeoples() {
        l.world(w);
        sp = species_at(l);
        s = farming_society(w, sp);
        People &other = add_people(s, l.grid->center(l.at(600.0, 0.0)), "Others");
        const int32_t them = other.id;
        big = add_group(s, w, l.at(0.0, 0.0), 4000.0, 1.5, 0).id;
        add_group(s, w, l.at(-150.0, 60.0), 800.0, 1.5, 0);
        small = add_group(s, w, l.at(600.0, 0.0), 500.0, 1.5, them).id;
        hungry = add_group(s, w, l.at(650.0, 120.0), 700.0, 0.0, them).id;
        run(s, w, sp, 2.0);
    }
    std::vector<int32_t> levels() const {
        std::vector<int32_t> out;
        for (const Group &g : s.groups) out.push_back(settlement_level_now(g));
        return out;
    }
    static int32_t settlement_level_now(const Group &g) { return g.population > 3000.0 ? 4 : 2; }
    size_t index_of(int32_t id) const {
        for (size_t i = 0; i < s.groups.size(); ++i)
            if (s.groups[i].id == id) return i;
        return s.groups.size();
    }
};

}  // namespace

TEST_CASE("the society views mark each people's land, its places and their reach") {
    TwoPeoples t;
    REQUIRE(!t.s.land.cell.empty());
    const std::vector<int32_t> levels = t.levels();
    const HexGrid &grid = *t.l.grid;
    const int32_t big_cell = t.s.group(t.big)->cell;

    // Peoples: every cell a people uses carries its code; outline cells are borders.
    const auto peoples = ledger::cells(t.s, grid, levels, ledger::View::Peoples);
    REQUIRE(peoples.size() == static_cast<size_t>(grid.cell_count()) * 4);
    for (size_t i = 0; i < t.s.land.cell.size(); ++i) {
        const size_t c = static_cast<size_t>(t.s.land.cell[i]);
        CHECK(peoples[c * 4 + 3] == 255);
        CHECK(peoples[c * 4 + 1] == ledger::people_code(t.s.land.people[i]));
    }
    int borders = 0;
    for (const int32_t c : t.s.land.edge_inside) borders += peoples[static_cast<size_t>(c) * 4] == 255;
    CHECK(borders > 0);
    // Sea is left alone.
    CHECK(peoples[static_cast<size_t>(t.l.at(2500.0, 0.0)) * 4 + 3] == 0);

    // Settlements: a city reaches three rings, a village one; its own cell is nearest.
    const auto places = ledger::cells(t.s, grid, levels, ledger::View::Settlements);
    CHECK(places[static_cast<size_t>(big_cell) * 4 + 0] == 5);  // rank 4 (a city) + 1
    CHECK(places[static_cast<size_t>(big_cell) * 4 + 2] == 255);
    int city_cells = 0, village_cells = 0;
    for (int c = 0; c < grid.cell_count(); ++c) {
        if (places[static_cast<size_t>(c) * 4 + 0] == 5) ++city_cells;
        if (places[static_cast<size_t>(c) * 4 + 0] == 3) ++village_cells;
    }
    CHECK(city_cells > 1);  // its own cell and the used land round it

    // Food: the hungry place reads lower than the fed one.
    const auto food = ledger::cells(t.s, grid, levels, ledger::View::Food);
    const Group &fed = *t.s.group(t.big);
    const Group &poor = *t.s.group(t.hungry);
    CHECK(food[static_cast<size_t>(fed.cell) * 4 + 1] == 255);  // a place's own cell
    if (poor.food_year < fed.food_year)
        CHECK(food[static_cast<size_t>(poor.cell) * 4 + 0] <= food[static_cast<size_t>(fed.cell) * 4 + 0]);

    // Population: densest on the big place's own cell, fading beyond it.
    const auto pop = ledger::cells(t.s, grid, levels, ledger::View::Population);
    const uint8_t own = pop[static_cast<size_t>(big_cell) * 4];
    const int32_t ring = grid.neighbor(grid.neighbor_begin(big_cell));
    CHECK(own > 100);
    CHECK(pop[static_cast<size_t>(ring) * 4] < own);

    // Speech: the two peoples' lines parted long ago (or never joined): two families.
    const auto families = ledger::speech_families(t.s, t.s.season_start_years);
    REQUIRE(families.size() == t.s.peoples.size());
    CHECK(families[0] == t.s.peoples[0].id);
}

TEST_CASE("trade and conflict views follow routes, raids and wars") {
    TwoPeoples t;
    const HexGrid &grid = *t.l.grid;
    const std::vector<int32_t> levels = t.levels();
    // A busy route between the two peoples' places, by land.
    Route r;
    r.id = t.s.next_route++;
    r.from = t.big;
    r.to = t.small;
    r.good = 0;
    r.open = true;
    r.arrived_last = 500.0;
    const int32_t from = t.s.group(t.big)->cell, mid = t.l.at(300.0, 0.0), to = t.s.group(t.small)->cell;
    r.path = {from, mid, to};
    r.modes = {TravelMode::Land, TravelMode::Land};
    t.s.routes.push_back(r);
    const auto trade = ledger::cells(t.s, grid, levels, ledger::View::Trade);
    CHECK(trade[static_cast<size_t>(mid) * 4 + 0] > 0);
    CHECK(trade[static_cast<size_t>(mid) * 4 + 1] == 1);  // good 0, + 1
    CHECK(trade[static_cast<size_t>(mid) * 4 + 2] == 0);  // by land
    CHECK(trade[static_cast<size_t>(t.l.at(-600.0, -600.0)) * 4 + 0] == 0);

    // A raid lately on the small place shows on the conflict view, and fades with the years.
    t.s.groups[t.index_of(t.small)].raided_years = t.s.season_start_years - 5.0;
    const auto fresh = ledger::cells(t.s, grid, levels, ledger::View::Conflict);
    t.s.groups[t.index_of(t.small)].raided_years = t.s.season_start_years - 50.0;
    const auto old = ledger::cells(t.s, grid, levels, ledger::View::Conflict);
    t.s.groups[t.index_of(t.small)].raided_years = t.s.season_start_years - 500.0;
    const auto gone = ledger::cells(t.s, grid, levels, ledger::View::Conflict);
    const size_t at = static_cast<size_t>(to) * 4 + 1;
    CHECK(fresh[at] > old[at]);
    CHECK(old[at] > 0);
    CHECK(gone[at] == 0);
}

TEST_CASE("the society view's picture: each pixel takes its cell's bytes") {
    const HexGrid grid(4);
    std::vector<uint8_t> cells(static_cast<size_t>(grid.cell_count()) * 4, 0);
    for (int c = 0; c < grid.cell_count(); ++c) {
        cells[static_cast<size_t>(c) * 4 + 0] = static_cast<uint8_t>(c % 251);
        cells[static_cast<size_t>(c) * 4 + 3] = 255;
    }
    const auto px = ledger::map(cells, grid, 64, 32);
    REQUIRE(px.size() == 64u * 32u * 4u);
    const auto lookup = ledger::map_cells(grid, 64, 32);
    REQUIRE(lookup->size() == 64u * 32u);
    for (size_t i = 0; i < lookup->size(); ++i) {
        CHECK(px[i * 4] == (*lookup)[i] % 251);
        CHECK(px[i * 4 + 3] == 255);
    }
    // (1, 0, 0) is longitude 0, latitude 0: the middle of the picture, in or beside its cell.
    const int a = grid.cell_at({1.0, 0.0, 0.0});
    const int mid = (*lookup)[16 * 64 + 32];
    bool near = mid == a;
    for (int k = grid.neighbor_begin(a); k < grid.neighbor_end(a); ++k) near = near || grid.neighbor(k) == mid;
    CHECK(near);
    // The lookup is shared and cached.
    CHECK(ledger::map_cells(grid, 64, 32).get() == lookup.get());
    // Wrong sizes give an empty picture, not a crash.
    const auto none = ledger::map({}, grid, 8, 4);
    CHECK(std::all_of(none.begin(), none.end(), [](uint8_t b) { return b == 0; }));
}

TEST_CASE("the ledger's rows: peoples add up their places, growth compares with years before") {
    TwoPeoples t;
    const std::vector<int32_t> levels = t.levels();
    ledger::Book b = ledger::book(t.s, t.sp, levels, t.s.season_start_years);
    REQUIRE(b.peoples.size() == 2);
    REQUIRE(b.places.size() == t.s.groups.size());
    double sum = 0.0;
    for (const auto &p : b.places) sum += p.population;
    CHECK(b.peoples[0].population + b.peoples[1].population == doctest::Approx(sum));
    CHECK(b.peoples[0].largest == t.big);
    CHECK(b.peoples[0].cities == 1);
    CHECK(b.peoples[1].name == "the Others");
    CHECK(b.knowledge.size() == static_cast<size_t>(culture::kPractices));
    // Two years of samples: growth is known, over the years between them.
    REQUIRE(t.s.past.size() >= 2);
    CHECK(b.places[0].growth.years > 0.0);
    // A sample with half the people: a place that doubled reads +100%.
    Society half = t.s;
    for (auto &y : half.past)
        for (auto &v : y.group_people) v *= 0.5f;
    const ledger::Growth g = ledger::group_growth(half, t.big, t.s.group(t.big)->population);
    CHECK(g.share > 0.9);  // twice the people, and what it grew in the years between
    // The samples keep only the last kPastYears years.
    run(t.s, t.w, t.sp, 15.0);
    CHECK(t.s.past.size() == ledger::kPastYears);
    // Routes: the busiest pair first.
    Route r1, r2;
    r1.from = t.big; r1.to = t.small; r1.good = 0; r1.arrived_last = 10.0; r1.path = {1, 2};
    r2.from = t.small; r2.to = t.big; r2.good = 2; r2.arrived_last = 30.0; r2.path = {2, 1};
    Route r3 = r1;
    r3.to = t.hungry; r3.arrived_last = 5.0;
    t.s.routes = {r1, r2, r3};
    b = ledger::book(t.s, t.sp, t.levels(), t.s.season_start_years);
    REQUIRE(b.routes.size() == 2);
    CHECK(b.routes[0].carried == doctest::Approx(40.0));
    CHECK(b.routes[0].routes == 2);
    CHECK(b.routes[0].main_good == 2);
    CHECK(b.routes[0].goods == 0b101u);
}

TEST_CASE("following places and peoples: no doubles, a cap, saved and loaded") {
    TwoPeoples t;
    CHECK(ledger::follow(t.s, ledger::FollowKind::Place, t.big, true));
    CHECK(!ledger::follow(t.s, ledger::FollowKind::Place, t.big, true));      // already followed
    CHECK(!ledger::follow(t.s, ledger::FollowKind::Place, 99999, true));      // no such place
    CHECK(!ledger::follow(t.s, ledger::FollowKind::People, 99999, true));     // no such people
    CHECK(ledger::follow(t.s, ledger::FollowKind::People, 1, true));
    CHECK(ledger::follows(t.s, ledger::FollowKind::People, 1));
    CHECK(!ledger::follows(t.s, ledger::FollowKind::People, 0));
    ByteWriter wr;
    t.s.save(wr);
    Society back;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(back.load(rd, t.l.grid->cell_count()));
    REQUIRE(back.follows.size() == 2);
    CHECK(back.follows[0].kind == ledger::FollowKind::Place);
    CHECK(back.follows[0].id == t.big);
    CHECK(back.past.empty());  // derived: a loaded game starts without samples
    CHECK(ledger::follow(back, ledger::FollowKind::Place, t.big, false));
    CHECK(!ledger::follow(back, ledger::FollowKind::Place, t.big, false));
    // The cap.
    Society full = t.s;
    full.follows.clear();
    for (int i = 0; i < 40; ++i) {
        Group g = full.groups.back();
        g.id = full.next_group++;
        full.groups.push_back(g);
        ledger::follow(full, ledger::FollowKind::Place, g.id, true);
    }
    CHECK(full.follows.size() == ledger::kMaxFollows);
}

TEST_CASE("Sprint 7 charts: detailed annual samples, lowest-reserve place, comparison slices and save roundtrip") {
    TwoPeoples t;
    run(t.s, t.w, t.sp, 3.0);
    REQUIRE(!t.s.scores.empty());
    const ScoreSample &last = t.s.scores.back();
    CHECK(last.detailed);
    CHECK(last.population > 0.0);
    CHECK(last.poorest_group >= 0);
    CHECK_FALSE(last.poorest_name.empty());
    CHECK(last.reserves_avg >= 0.0);
    CHECK(last.bands + last.villages + last.towns + last.cities == static_cast<int32_t>(t.s.groups.size()));
    CHECK(last.forest_left >= 0.0);
    CHECK(last.forest_left <= 1.0);
    REQUIRE(!t.s.chart_slices.empty());
    CHECK(t.s.chart_slices.back().peoples.size() >= 1);
    CHECK(t.s.chart_slices.back().places.size() >= 1);

    ByteWriter wr;
    t.s.save(wr);
    Society back;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(back.load(rd, t.l.grid->cell_count()));
    REQUIRE(back.scores.size() == t.s.scores.size());
    CHECK(back.scores.back().detailed == last.detailed);
    CHECK(back.scores.back().poorest_group == last.poorest_group);
    CHECK(back.scores.back().poorest_name == last.poorest_name);
    CHECK(back.scores.back().food_made == doctest::Approx(last.food_made));
    CHECK(back.scores.back().food_eaten == doctest::Approx(last.food_eaten));
    CHECK(back.scores.back().forest_left == doctest::Approx(last.forest_left));
    CHECK(back.chart_slices.size() == t.s.chart_slices.size());
}
