#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/util/binary_io.h"

using namespace societas;

namespace {

struct Opening {
    Land land;
    SocietyWorld world;
    Species species;
    Society society;

    Opening() {
        land.world(world);
        species = species_at(land);
        society = farming_society(world, species);
        society.challenges = {};
        add_group(society, world, land.at(0, 0), 120.0, 1.0).well_seasons = 0;
    }
};

void judge(Society &s, SocietyWorld &world, int seasons) {
    for (int i = 0; i < seasons; ++i) {
        ++s.season;
        s.challenges.season(s, world, s.season / 4.0);
    }
}

}  // namespace

TEST_CASE("challenge offers are deterministic, expire, and reject stale acceptance") {
    Opening f;
    auto &s = f.society;
    Society twin = s;
    s.challenges.refresh(s, f.world);
    twin.challenges.refresh(twin, f.world);
    REQUIRE(s.challenges.offers.size() == 2);
    ByteWriter first, second;
    s.challenges.save(first);
    twin.challenges.save(second);
    CHECK(first.bytes() == second.bytes());
    const int id = s.challenges.offers.front().id;
    judge(s, f.world, 7);
    CHECK(s.challenges.available(s, id));
    judge(s, f.world, 1);
    CHECK_FALSE(s.challenges.available(s, id));
    REQUIRE_FALSE(s.challenges.offers.empty());
    CHECK(s.challenges.offers.front().id > id);
    CHECK(s.acumen == 0);
}

TEST_CASE("challenge progress and quoted rewards survive save and pay once") {
    Opening f;
    auto &s = f.society;
    s.challenges.refresh(s, f.world);
    REQUIRE(s.challenges.offers.size() == 2);
    const auto offer = s.challenges.offers[1];
    REQUIRE(offer.acumen == 1);
    s.challenges.accept(s, f.world, offer.id, 0.0);
    REQUIRE(s.challenges.active.id == offer.id);
    CHECK_FALSE(s.challenges.available(s, s.challenges.offers.front().id));
    CHECK(s.acumen == 0);
    judge(s, f.world, 4);
    ByteWriter bytes;
    s.save(bytes);
    ByteReader reader(bytes.bytes().data(), bytes.bytes().size());
    Society loaded;
    REQUIRE(loaded.load(reader, f.world.grid().cell_count()));
    REQUIRE(reader.at_end());
    CHECK(loaded.challenges.active.target == offer.target);
    CHECK(loaded.challenges.hits == 4);
    const int origin = loaded.challenges.origin;
    REQUIRE(loaded.entry(origin) != nullptr);
    CHECK(loaded.entry(origin)->open);
    const double mana = loaded.mana;
    judge(loaded, f.world, offer.terms().seasons - 4);
    CHECK(loaded.challenges.kept);
    CHECK(loaded.acumen == offer.acumen);
    CHECK(loaded.mana == mana + offer.mana);
    CHECK_FALSE(loaded.entry(origin)->open);
    REQUIRE_FALSE(loaded.record.empty());
    CHECK(loaded.record.back().cause_record == origin);
    judge(loaded, f.world, 20);
    CHECK(loaded.acumen == offer.acumen);
    CHECK(loaded.mana == mana + offer.mana);
}

TEST_CASE("a cargo challenge rewards deliveries without claiming a player intervention") {
    Opening f;
    auto &s = f.society;
    Route r;
    r.id = s.next_route++;
    r.from = s.groups.front().id;
    r.to = add_group(s, f.world, f.land.at(300, 0), 140.0, 1.0).id;
    r.open = true;
    r.good = economy::kSalt;
    r.carried_bits = 1;
    s.routes.push_back(r);
    // The board rotates a subset of the eligible offers every eight seasons.
    challenges::Offer offer;
    for (int round = 0; round < 8 && offer.id < 0; ++round) {
        s.season = s.challenges.refresh_at;
        s.challenges.refresh(s, f.world);
        for (const auto &o : s.challenges.offers)
            if (std::string(o.terms().title) == "The Way Stays Open") offer = o;
    }
    REQUIRE(offer.id >= 0);
    s.challenges.accept(s, f.world, offer.id, 0.0);
    const int origin = s.challenges.origin;
    const double mana = s.mana;
    judge(s, f.world, offer.terms().seasons - 1);
    Society missed = s;
    missed.routes.front().carried_bits = 0;
    missed.challenges.note_spending();
    judge(missed, f.world, 1);
    CHECK_FALSE(missed.challenges.kept);
    CHECK(missed.mana == mana);
    CHECK(missed.acumen == 0);
    judge(s, f.world, 1);
    REQUIRE(s.challenges.kept);
    CHECK(s.mana == mana + offer.mana);
    CHECK(s.acumen == offer.acumen);
    CHECK_FALSE(s.play.jump_ready());
    REQUIRE_FALSE(s.record.empty());
    CHECK(s.record.back().cause_record == origin);
    CHECK(s.record.back().text.find(offer.terms().condition) != std::string::npos);
    CHECK(s.record.back().text.find("Challenge reward:") != std::string::npos);
}

TEST_CASE("challenge verdict requires a fed final season") {
    Opening f;
    auto &s = f.society;
    s.challenges.refresh(s, f.world);
    REQUIRE_FALSE(s.challenges.offers.empty());
    const auto offer = s.challenges.offers.front();
    s.challenges.accept(s, f.world, offer.id, 0.0);
    const double mana = s.mana;
    judge(s, f.world, offer.terms().seasons - 1);
    s.groups.front().hunger = 0.5;
    judge(s, f.world, 1);
    CHECK(s.challenges.last.id == offer.id);
    CHECK_FALSE(s.challenges.kept);
    CHECK(s.mana == mana);
}

TEST_CASE("a discovery challenge waits for its named port's actual landfall and a fed colony") {
    Opening f;
    auto &s = f.society;
    auto &port = s.groups.front();
    for (int cell = 0; cell < f.world.grid().cell_count(); ++cell) {
        if (!f.world.land(cell).coast || !f.world.land(cell).settle) continue;
        port.cell = cell;
        break;
    }
    REQUIRE(f.world.land(port.cell).coast);
    port.survival.home = Home::Village;
    port.population = economy::kMinBoatPeople * 2.0;
    port.econ.timber_met = port.econ.fiber_met = 1.0;
    port.outlook_crowd = 0.25;
    const int parent = port.id;
    s.peoples.front().sail_since = 0.0;
    s.challenges.refresh(s, f.world);
    const auto found = std::find_if(s.challenges.offers.begin(), s.challenges.offers.end(), [](const auto &offer) {
        return std::string(offer.terms().title) == "The Far Shore Has a Name";
    });
    REQUIRE(found != s.challenges.offers.end());
    const auto offer = *found;
    s.challenges.accept(s, f.world, offer.id, 0.0);
    REQUIRE(s.challenges.active.id == offer.id);
    judge(s, f.world, 4);
    CHECK(s.challenges.hits == 0);
    const int home = add_group(s, f.world, f.land.at(300, 0), 140.0, 1.0).id;
    s.challenges.note_landfall(parent, home, false);
    CHECK(s.challenges.active.b == -1);
    s.challenges.note_landfall(parent, home, true);
    judge(s, f.world, offer.terms().seasons - 4);
    CHECK(s.challenges.kept);
    CHECK(s.acumen == offer.acumen);
}

TEST_CASE("a witness challenge counts the actual event only when the player is watching nearby") {
    Opening f;
    auto &s = f.society;
    s.groups.front().survival.home = Home::Camp;
    s.challenges.refresh(s, f.world);
    const auto it = std::find_if(s.challenges.offers.begin(), s.challenges.offers.end(), [](const auto &offer) {
        return std::string(offer.terms().title) == "The First Smoke From Home";
    });
    REQUIRE(it != s.challenges.offers.end());
    const auto offer = *it;
    s.challenges.accept(s, f.world, offer.id, 0.0);
    REQUIRE(s.challenges.active.witness());
    s.challenges.witness_event(challenges::Board::Hearth, offer.a, offer.cell, f.world);
    CHECK(s.challenges.active.baseline == 0);
    s.challenges.observed_cell = offer.cell;
    s.challenges.witness_event(challenges::Board::Lesson, offer.a, offer.cell, f.world);
    CHECK(s.challenges.active.baseline == 0);
    s.challenges.witness_event(challenges::Board::Hearth, offer.a, offer.cell, f.world);
    judge(s, f.world, 1);
    CHECK(s.challenges.last.id == offer.id);
    CHECK(s.challenges.kept);
    CHECK(s.acumen == offer.acumen);
}

TEST_CASE("a pilgrimage challenge requires three journeys after acceptance") {
    Opening f;
    auto &s = f.society;
    const int from = s.groups.front().id;
    const int to = add_group(s, f.world, f.land.at(300, 0), 140.0, 1.0).id;
    s.projects.push_back({Society::Pilgrimage, from, to, s.group(from)->cell, 0, 0, 1});
    s.challenges.refresh(s, f.world);
    const auto offer = std::find_if(s.challenges.offers.begin(), s.challenges.offers.end(), [](const auto &o) {
        return std::string(o.terms().title) == "The Steps Worn by Feet";
    });
    REQUIRE(offer != s.challenges.offers.end());
    const int id = offer->id;
    ++s.projects.front().reading;  // a journey before the player accepts
    s.challenges.accept(s, f.world, id, 0.0);
    REQUIRE(s.challenges.active.id == id);
    CHECK(s.challenges.active.baseline == 2);
    s.projects.front().reading += 2;
    judge(s, f.world, 15);
    CHECK(s.challenges.hits == 0);
    ++s.projects.front().reading;
    judge(s, f.world, 1);
    CHECK(s.challenges.last.id == id);
    CHECK(s.challenges.kept);
    CHECK(s.acumen == 1);
}
