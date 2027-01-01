#include "doctest/doctest.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

TEST_CASE("the Acumen atlas preserves the first survey and a later settlement name survives reload") {
    Land land;
    SocietyWorld world;
    land.world(world);
    auto s = farming_society(world, species_at(land));
    s.challenges = {};
    const int cell = land.at(0, 0);
    auto &g = add_group(s, world, cell, 160, 1.0);
    g.name = "Before";
    s.acumen = Society::cost(Society::SettlementAtlas);
    REQUIRE(s.can_inspire(-1, Society::SettlementAtlas));
    s.inspire(-1, Society::SettlementAtlas, world.grid(), 0.0);
    CHECK(s.atlas_season == -1);
    ++s.season;
    s.season_projects(world, 0.25, false);
    CHECK(s.atlas_season == 1);
    g.name = "After";
    s.roads.push_back({cell, g.people});
    ++s.season;
    s.season_projects(world, 0.5, false);
    CHECK(s.atlas_season == 1);
    CHECK_FALSE(s.can_inspire(-1, Society::SettlementAtlas));

    ByteWriter bytes;
    s.save(bytes);
    ByteReader reader(bytes.bytes().data(), bytes.bytes().size());
    Society restored;
    REQUIRE(restored.load(reader, world.grid().cell_count()));
    REQUIRE(reader.at_end());
    const auto today = restored.survey_atlas(world.grid(), world.elevation());
    const auto saved_home = std::find_if(restored.atlas.begin(), restored.atlas.end(), [cell](const auto &row) { return row.cell == cell; });
    const auto current_home = std::find_if(today.begin(), today.end(), [cell](const auto &row) { return row.cell == cell; });
    REQUIRE(saved_home != restored.atlas.end());
    REQUIRE(current_home != today.end());
    CHECK(saved_home->name == "Before");
    CHECK(current_home->name == "After");
    CHECK((saved_home->features & Society::AtlasRoad) == 0);
    CHECK((current_home->features & Society::AtlasRoad) != 0);
}

TEST_CASE("Acumen projects maintain canals and teach a common measure through existing exchange") {
    Land land;
    SocietyWorld world;
    land.world(world);
    auto s = farming_society(world, species_at(land));
    const int a = add_group(s, world, land.at(0, 0), 160, 1.0).id;
    const int b = add_group(s, world, land.at(300, 0), 160, 1.0).id;
    for (const int id : {a, b}) {
        auto &g = *s.group(id);
        g.culture.teach(culture::kCanals, g.people);
        g.culture.use[culture::kCanals] = 0.6f;
        g.econ.stock[economy::kTimber] = 4.0;
    }
    Route r;
    r.id = s.next_route++;
    r.from = a;
    r.to = b;
    r.open = true;
    r.carried_bits = 1;
    r.cargo_years = 0.75;
    s.routes.push_back(r);
    s.acumen = 20;
    REQUIRE(s.can_inspire(a, Society::SpringInspection));
    s.inspire(a, Society::SpringInspection, world.grid(), 0.0);
    REQUIRE(s.can_inspire(a, Society::KeeperOfWeights));
    s.inspire(a, Society::KeeperOfWeights, world.grid(), 0.0);
    CHECK_FALSE(s.can_inspire(b, Society::KeeperOfWeights));
    CHECK_FALSE(s.common_measure(a, b));
    s.season = 3;
    s.season_projects(world, 0.75, true);
    CHECK(s.common_measure(b, a));
    CHECK(s.group(a)->econ.stock[economy::kTimber] == 4.0);
    s.season = 4;
    s.season_projects(world, 1.0, false);
    CHECK(s.group(a)->econ.stock[economy::kTimber] == doctest::Approx(3.9));
    CHECK(s.group(a)->culture.use[culture::kCanals] == doctest::Approx(0.635));
    CHECK(s.group(b)->econ.stock[economy::kTimber] == 4.0);
    s.routes.front().open = false;
    s.season = 7;
    s.season_projects(world, 1.75, true);
    CHECK_FALSE(s.common_measure(a, b));
    CHECK(s.project(Society::KeeperOfWeights)->reading == 2);
}

TEST_CASE("Acumen seed exchange pays both farms' stocks and carries the growers' strains") {
    Land land;
    SocietyWorld world;
    land.world(world);
    auto species = species_at(land);
    auto s = farming_society(world, species);
    const int from = add_group(s, world, land.at(0, 0), 192, 1.0).id;
    const int to = add_group(s, world, land.at(300, 0), 192, 1.0).id;
    auto &a = *s.group(from);
    auto &b = *s.group(to);
    a.crop = living::kCoolGrain;
    b.crop = living::kWarmGrain;
    for (auto *farm : {&a, &b}) {
        farm->way = Way::Farming;
        farm->tamed = living::bit(farm->crop);
        farm->adapt[farm->crop] = -4;
        farm->econ.stock[economy::kGrain] = farm->stores;
    }
    Route r;
    r.id = s.next_route++;
    r.from = from;
    r.to = to;
    r.open = true;
    r.carried_bits = 1;
    r.cargo_years = 0.75;
    s.routes.push_back(r);
    s.acumen = Society::cost(Society::SeedExchange);
    REQUIRE(s.can_inspire(from, Society::SeedExchange));
    s.inspire(from, Society::SeedExchange, world.grid(), 0.0);
    s.season = 3;
    s.season_projects(world, 0.75, true, &species);
    CHECK(s.acumen == 0);
    CHECK(s.project(Society::SeedExchange) == nullptr);
    CHECK(a.tamed == b.tamed);
    CHECK(a.adapt[b.crop] == b.adapt[b.crop]);
    CHECK(b.adapt[a.crop] == a.adapt[a.crop]);
    for (const auto *farm : {&a, &b}) {
        CHECK(farm->stores == doctest::Approx(191.8));
        CHECK(farm->econ.stock[economy::kGrain] == doctest::Approx(farm->stores));
    }
}

TEST_CASE("capability callings teach every practice and leave uptake to the new crafts' normal rules") {
    Land land;
    SocietyWorld world;
    land.world(world);
    const auto species = species_at(land);
    const auto original = farming_society(world, species);
    int practices = 0;
    for (int choice = 0; choice < Society::options; ++choice) {
        const int p = Society::calling_practice(choice);
        if (p < 0) continue;
        CAPTURE(choice);
        Society s = original;
        const int id = add_group(s, world, land.at(0, 0), 500, 1).id;
        s.acumen = Society::cost(choice);
        REQUIRE(s.can_inspire(id, choice));
        s.inspire(id, choice, world.grid(), 0.0);
        REQUIRE(s.lives.size() == 1);
        CHECK(s.acumen == 0);
        CHECK_FALSE(s.can_inspire(id, choice));
        s.season += 64;
        s.remember(world, 16.0);
        CHECK(s.group(id)->culture.knows(p));
        if (choice >= 10) CHECK(s.group(id)->culture.use[p] == 0.0);
        practices |= 1 << p;
    }
    // Every practice up to kOldPractices has its teacher; what the web has gained since has none yet.
    CHECK(practices == (1 << culture::kOldPractices) - 1);
}

TEST_CASE("a reserve charter sends real grain after trade and the trade lens preserves the last shipment") {
    Land land;
    SocietyWorld world;
    land.world(world);
    auto species = species_at(land);
    auto s = farming_society(world, species);
    const int start = land.at(0, 0);
    int end = -1;
    for (int e = world.grid().neighbor_begin(start); e < world.grid().neighbor_end(start); ++e) {
        const int cell = world.grid().neighbor(e);
        if (world.land(cell).land) { end = cell; break; }
    }
    REQUIRE(end >= 0);
    const int donor = add_group(s, world, start, 100, 1).id;
    const int taker = add_group(s, world, end, 100, 1).id;
    for (auto &g : s.groups) {
        g.survival.home = Home::Village;
        g.culture.use[culture::kGranaries] = 1.0f;
        g.econ.stock[economy::kGrain] = g.stores;
    }
    TradeLink link;
    link.a = donor;
    link.b = taker;
    link.land = 2.0;
    link.path = {start, end};
    link.modes = {TravelMode::Land};
    s.links.push_back(link);
    s.links_years = 0.0;
    s.acumen = 5;
    REQUIRE(s.can_inspire(donor, Society::reserve_charter));
    s.inspire(donor, Society::reserve_charter, world.grid(), 0.0);
    CHECK(s.acumen == 2);
    REQUIRE(s.reserve_charters.size() == 1);
    CHECK(s.charter_members(taker).empty());
    s.inspire(-1, Society::trade_lens_instrument, world.grid(), 0.0);
    CHECK(s.trade_lens);
    CHECK(s.acumen == 0);
    CHECK_FALSE(s.can_inspire(-1, Society::trade_lens_instrument));
    auto *receiver = s.group(taker);
    receiver->stores = 0.0;
    receiver->food_year = 0.05;
    receiver->econ.stock[economy::kGrain] = 0.0;
    detail::Ctx x{s, world, species, {}, 0.25};
    detail::seasonal_trade(x);
    CHECK(s.group(donor)->stores >= 50.0);
    CHECK(s.group(donor)->stores < 100.0);
    CHECK(receiver->stores > 0.0);
    const auto shipment = std::find_if(s.routes.begin(), s.routes.end(), [](const Route &r) { return r.good == economy::kGrain; });
    REQUIRE(shipment != s.routes.end());
    CHECK(shipment->cargo_years == x.now);
    CHECK(shipment->cargo_sent == doctest::Approx(100.0 - s.group(donor)->stores));
    CHECK(shipment->cargo_arrived == doctest::Approx(receiver->stores));
    CHECK(s.record.back().cause_record == s.reserve_charters.front().record);
    shipment->open = false;
    ByteWriter bytes;
    s.save(bytes);
    ByteReader reader(bytes.bytes().data(), bytes.bytes().size());
    Society restored;
    REQUIRE(restored.load(reader, world.grid().cell_count()));
    CHECK(restored.trade_lens);
    CHECK(restored.reserve_charters.front().members == s.reserve_charters.front().members);
    REQUIRE(restored.routes.size() == s.routes.size());
    const auto &saved = restored.routes[shipment - s.routes.begin()];
    CHECK_FALSE(saved.open);
    CHECK(saved.cargo_sent == shipment->cargo_sent);
    CHECK(saved.cargo_arrived == shipment->cargo_arrived);
}

TEST_CASE("a pilot speeds up coastal practice while timber and fibre still matter") {
    Land land;
    SocietyWorld world;
    land.world(world);
    auto species = species_at(land);
    auto s = farming_society(world, species);
    int coast = -1;
    for (int cell = 0; cell < world.grid().cell_count(); ++cell)
        if (world.land(cell).coast && world.land(cell).settle) { coast = cell; break; }
    REQUIRE(coast >= 0);
    auto &port = add_group(s, world, coast, 2.0 * economy::kMinBoatPeople, 1.0);
    const int id = port.id;
    port.survival.home = Home::Village;
    port.econ.year.write().used[economy::kTimber] = 10000.0;
    port.econ.year.write().used[economy::kFiber] = 10000.0;
    s.acumen = Society::cost(Society::pilot);
    s.inspire(id, Society::pilot, world.grid(), 0.0);
    REQUIRE(s.lives.size() == 1);
    s.season += 64;
    Society no_fibre = s;
    no_fibre.group(id)->econ.year.write().used[economy::kFiber] = 0.0;
    detail::Ctx inadequate{no_fibre, world, species, {}, 16.0};
    detail::yearly_trade(inadequate);
    CHECK(no_fibre.peoples.front().boat_years == 0.0);
    detail::Ctx qualified{s, world, species, {}, 16.0};
    detail::yearly_trade(qualified);
    CHECK(s.peoples.front().boat_years == 2.0);
    CHECK(s.peoples.front().sail_since < 0.0);
}

TEST_CASE("Acumen projects use real grain and cargo, and the census renews at harvest") {
    Land land;
    SocietyWorld world;
    land.world(world);
    const auto species = species_at(land);
    auto s = farming_society(world, species);
    s.challenges = {};
    const int town_id = add_group(s, world, land.at(0, 0), 480, 1.0).id;
    const int farm_id = add_group(s, world, land.at(350, 0), 300, 1.0).id;
    const int other_id = add_people(s, world.grid().center(s.group(farm_id)->cell), "Others").id;
    s.group(farm_id)->people = other_id;
    auto &town = *s.group(town_id);
    town.survival.home = Home::Village;
    town.rank = static_cast<int>(SettlementLevel::Town);
    town.best_rank = town.rank;
    town.rank_since = 0;
    town.econ.stock[economy::kGrain] = town.stores;
    s.season = 3;
    Contact contact;
    contact.a = town.people;
    contact.b = other_id;
    contact.group_a = town_id;
    contact.group_b = farm_id;
    contact.last_trade_years = 0.0;
    s.contacts.push_back(contact);
    for (int good : {economy::kGrain, economy::kSalt}) {
        Route r;
        r.id = s.next_route++;
        r.from = farm_id;
        r.to = town_id;
        r.good = good;
        r.hops = {farm_id, town_id};
        r.carried_bits = 1;
        s.routes.push_back(r);
    }
    s.acumen = 20;
    REQUIRE(s.can_inspire(town_id, Society::HarvestFeast));
    s.inspire(town_id, Society::HarvestFeast, world.grid(), 0.0);
    CHECK(town.stores == 470.0);
    CHECK(town.econ.stock[economy::kGrain] == 470.0);
    CHECK(s.contacts.front().culture.familiar == doctest::Approx(0.04));
    CHECK_FALSE(s.can_inspire(town_id, Society::HarvestFeast));

    s.inspire(town_id, Society::MarketTruce, world.grid(), 0.0);
    CHECK(s.market_truce(0, other_id));
    s.inspire(town_id, Society::TradeFair, world.grid(), 0.0);
    REQUIRE(s.project(Society::TradeFair) != nullptr);
    s.inspire(-1, Society::CensusRoll, world.grid(), 0.0);
    s.inspire(town_id, Society::Seismograph, world.grid(), 0.0);
    REQUIRE(s.project(Society::Seismograph) != nullptr);
    REQUIRE(s.census.size() == 2);
    CHECK(s.census.front().population == 480.0);
    town.population += 10.0;
    for (auto &route : s.routes) {
        route.cargo_years = 1.0;
        route.cargo_sent = 5.0;
        route.cargo_arrived = 4.0;
    }
    ++s.season;
    s.season_projects(world, 1.0, true);
    CHECK(s.contacts.front().culture.familiar == doctest::Approx(0.12));
    CHECK(s.census.front().population == 490.0);
    CHECK(s.census_season == 4);
    s.season += 16;
    s.season_projects(world, 5.0, false);
    CHECK_FALSE(s.market_truce(0, other_id));

    ByteWriter bytes;
    s.save(bytes);
    ByteReader reader(bytes.bytes().data(), bytes.bytes().size());
    Society restored;
    REQUIRE(restored.load(reader, world.grid().cell_count()));
    REQUIRE(reader.at_end());
    CHECK(restored.census.front().population == 490.0);
    CHECK(restored.project(Society::Seismograph)->a == town.cell);
}

TEST_CASE("a monument is built from real stocks and draws a pilgrimage before it becomes a ruin") {
    Land land;
    SocietyWorld world;
    land.world(world);
    auto species = species_at(land);
    auto s = farming_society(world, species);
    s.challenges = {};
    const int site = add_group(s, world, land.at(0, 0), 300, 1).id;
    const int home = add_group(s, world, land.at(350, 0), 300, 1).id;
    for (auto &g : s.groups) {
        g.survival.home = Home::Village;
        g.econ.stock[economy::kGrain] = g.stores;
        g.econ.stock[economy::kTimber] = 12.0;
        g.culture.use[culture::kMasonry] = 1.0f;
    }
    Myth local;
    local.id = s.next_myth++;
    local.people = s.group(site)->people;
    local.place = world.grid().center(s.group(site)->cell);
    s.myths.push_back(local);
    s.acumen = 10;
    REQUIRE(s.can_inspire(site, Society::StoneCircle));
    s.inspire(site, Society::StoneCircle, world.grid(), 0.0);
    REQUIRE(s.project(Society::StoneCircle) != nullptr);
    CHECK(s.project(Society::StoneCircle)->reading == 0);
    ++s.season;
    s.season_projects(world, 1.0, true);
    CHECK(s.group(site)->econ.stock[economy::kTimber] == 9.0);
    CHECK(s.project(Society::StoneCircle)->reading == 1);
    Route route;
    route.id = s.next_route++;
    route.from = home;
    route.to = site;
    route.good = economy::kGrain;
    route.hops = {home, site};
    route.carried_bits = 1;
    route.cargo_years = 1.0;
    route.sent = route.cargo_sent = 10.0;
    route.arrived = route.cargo_arrived = 8.0;
    s.routes.push_back(route);
    REQUIRE(s.can_inspire(home, Society::Pilgrimage));
    s.inspire(home, Society::Pilgrimage, world.grid(), 1.0);
    s.season += 4;
    s.season_projects(world, 2.0, true);
    REQUIRE(s.project(Society::Pilgrimage) != nullptr);
    CHECK(s.project(Society::Pilgrimage)->reading == 1);
    CHECK(s.group(home)->stores < 300.0);

    s.groups.erase(s.groups.begin());
    ++s.season;
    s.season_projects(world, 2.25, false);
    CHECK(s.project(Society::StoneCircle)->reading == 2);
    ByteWriter bytes;
    s.save(bytes);
    ByteReader reader(bytes.bytes().data(), bytes.bytes().size());
    Society restored;
    REQUIRE(restored.load(reader, world.grid().cell_count()));
    REQUIRE(restored.project(Society::StoneCircle) != nullptr);
    CHECK(restored.project(Society::StoneCircle)->reading == 2);
}

TEST_CASE("alliances and water councils consume real provisions and require usable contact") {
    Land land;
    SocietyWorld world;
    land.world(world);
    auto species = species_at(land);
    auto s = farming_society(world, species);
    s.challenges = {};
    const int from = add_group(s, world, land.at(0, 0), 480, 1).id;
    const int to = add_group(s, world, land.at(350, 0), 480, 1).id;
    const int neighbour = add_people(s, world.grid().center(s.group(to)->cell), "Neighbours").id;
    s.group(to)->people = neighbour;
    for (auto &g : s.groups) {
        g.survival.home = Home::Village;
        g.econ.stock[economy::kGrain] = g.stores;
        g.econ.stock[economy::kTimber] = 12;
        g.culture.teach(culture::kCanals, g.people);
        g.culture.use[culture::kCanals] = 0.5f;
    }
    Contact c;
    c.a = 0;
    c.b = neighbour;
    c.group_a = from;
    c.group_b = to;
    c.culture.familiar = 0.4;
    s.contacts.push_back(c);
    Route r;
    r.id = s.next_route++;
    r.from = from;
    r.to = to;
    r.river = 2.0;
    r.good = economy::kGrain;
    r.hops = {from, to};
    r.carried_bits = 1;
    r.cargo_years = 0;
    s.routes.push_back(r);
    s.acumen = 8;
    REQUIRE(s.can_inspire(from, Society::MarriageAlliance));
    REQUIRE(s.can_inspire(from, Society::WaterCouncil));
    s.inspire(from, Society::MarriageAlliance, world.grid(), 0);
    s.inspire(from, Society::WaterCouncil, world.grid(), 0);
    s.season += 4;
    s.season_projects(world, 1, true);
    REQUIRE(s.project(Society::MarriageAlliance) != nullptr);
    CHECK(s.project(Society::MarriageAlliance)->reading == 1);
    CHECK(s.group(from)->stores == 479.5);
    CHECK(s.contacts.front().culture.familiar == doctest::Approx(0.45));
    CHECK(s.group(from)->econ.stock[economy::kTimber] == doctest::Approx(11.88));
    CHECK(s.group(to)->culture.use[culture::kCanals] == doctest::Approx(0.54));
    s.contacts.front().war = true;
    s.season_projects(world, 2, true);
    CHECK(s.project(Society::MarriageAlliance) == nullptr);
    CHECK(s.project(Society::WaterCouncil) == nullptr);
}

TEST_CASE("refuge waits for a band's own safe move and then pays grain from its host's stores") {
    Land land;
    const int host_cell = land.at(0, 0);
    std::vector<int> near;
    for (int e = land.grid->neighbor_begin(host_cell); e < land.grid->neighbor_end(host_cell); ++e) {
        const int cell = land.grid->neighbor(e);
        if (land.on_land(cell)) near.push_back(cell);
    }
    REQUIRE(near.size() >= 2);
    int site = -1, camp = -1;
    for (int cell : near) {
        for (int e = land.grid->neighbor_begin(cell); e < land.grid->neighbor_end(cell); ++e) {
            const int neighbour = land.grid->neighbor(e);
            if (neighbour != host_cell && std::find(near.begin(), near.end(), neighbour) != near.end()) {
                site = cell;
                camp = neighbour;
                break;
            }
        }
        if (camp >= 0) break;
    }
    REQUIRE(camp >= 0);
    for (int cell = 0; cell < land.grid->cell_count(); ++cell)
        if (cell != host_cell && cell != site && land.on_land(cell)) land.temp[cell] = -25.0f;
    SocietyWorld world;
    land.world(world);
    auto species = species_at(land);
    auto s = farming_society(world, species);
    const int host_id = add_group(s, world, host_cell, 300, 1.0).id;
    const int band_id = add_group(s, world, camp, 50, 0.0).id;
    auto *host = s.group(host_id);
    host->survival.home = Home::Village;
    host->econ.stock[economy::kGrain] = 300.0;
    s.group(band_id)->survival.home = Home::Band;
    s.group(band_id)->hunger = 0.4;
    Mark former;
    former.cell = site;
    former.group = band_id;
    former.cause = RuinCause::Flood;
    s.marks.push_back(former);
    TradeLink link;
    link.a = host_id;
    link.b = band_id;
    s.links.push_back(link);
    s.acumen = 3;
    REQUIRE(s.can_inspire(host_id, Society::RefugeCompact));
    s.inspire(host_id, Society::RefugeCompact, world.grid(), 0.0);
    CHECK(s.group(band_id)->cell == camp);
    CHECK(host->stores == 300.0);
    detail::Ctx x{s, world, species, {}, 0.25};
    detail::survival_moves(x);
    CHECK(s.group(band_id)->cell == site);
    CHECK(host->stores == 293.75);
    CHECK(s.group(band_id)->stores == 6.25);
    CHECK(s.project(Society::RefugeCompact)->reading == 1);
}
