// The technology web's rules (docs/technology-web.md): what each thing rests on and what drives
// people to it is data (sim/core/data/technology.toml); these check how the simulation reads it.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::culture;

namespace {

void give(Group &g, int p, float use = 1.0f) {
    g.culture.known |= 1u << p;
    g.culture.heard[p] = 1.0f;
    g.culture.use[p] = use;
    g.culture.from[p] = g.people;
}

// One year of culture and nothing else: no food, trade, births or moves to follow.
void culture_year(Society &s, SocietyWorld &w, Species &sp) {
    detail::Ctx x{s, w, sp, {}, s.season_end_years()};
    detail::yearly_culture(x);
    s.season_start_years += 1.0;
}

double hands_used(const GroupCulture &c) {
    double n = 0.0;
    for (int p = 0; p < kPractices; ++p) n += c.use[p];
    return n;
}

}  // namespace

TEST_CASE("the web's data and the game's list of practices agree, and every reason has words") {
    const char *ids[kPractices] = {"granaries", "canals", "plough", "palisades", "drying", "pottery", "weaving",
                                   "copper", "bronze", "iron", "wheel", "roads", "masonry", "terraces",
                                   "weirs", "tended_wild", "outrigger", "star_paths"};
    for (int p = 0; p < kPractices; ++p) {
        CHECK(practice_named(ids[p]) == p);
        CHECK(std::string(practice_name(p)) != "");
        CHECK(std::string(practice_does(p)) != "");
        CHECK(why_not(p, static_cast<uint8_t>(Against::Hands)) != "");
        CHECK(why_not(p, static_cast<uint8_t>(Against::None)) == "");
        CHECK(why_not(p, static_cast<uint8_t>(Against::Unknown)) == "");
    }
    CHECK(practice_named("gunpowder") == -1);
    CHECK(why_not(kPlough, static_cast<uint8_t>(Against::Material)).find("oxen") != std::string::npos);
    CHECK(why_not(kPractices, 0) == "");
}

TEST_CASE("the hidden amount is fixed by the seed, differs by region and by practice, and is 1 on average") {
    double sum = 0.0;
    int n = 0, early = 0, late = 0;
    std::set<double> seen;
    for (int32_t region = 0; region < 400; ++region)
        for (int p = 0; p < kPractices; ++p) {
            const double a = hidden_amount(7, region, p);
            REQUIRE(a > 0.0);
            REQUIRE(a == hidden_amount(7, region, p));
            sum += a;
            ++n;
            early += a < 0.5;
            late += a > 2.0;
            seen.insert(a);
        }
    CHECK(sum / n == doctest::Approx(1.0).epsilon(0.03));
    CHECK(static_cast<int>(seen.size()) > n * 99 / 100);
    CHECK(early > n / 10);  // some regions come to a thing in half the time
    CHECK(late > n / 50);   // and some take over twice as long
    CHECK(hidden_amount(7, 3, kIronWork) != hidden_amount(8, 3, kIronWork));
}

TEST_CASE("trouble alone sets the pace: no push, no work, however long; and the region's amount sets the date") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Far");
    add_group(s, w, l.at(0.0, 0.0), 500.0, 1.2, 0);
    add_group(s, w, l.at(-900.0, 0.0), 500.0, 1.2, 1);
    REQUIRE(w.region_of(s.groups[0].cell) != w.region_of(s.groups[1].cell));
    for (Group &g : s.groups) g.econ.timber_met = 1.0;
    int found[2] = {-1, -1};
    for (int y = 0; y < 400; ++y) {
        for (int i = 0; i < 2; ++i) {
            s.groups[i].econ.year.spoiled[economy::kWild] = s.groups[i].population;  // a full year's push toward pottery
            s.groups[i].econ.fiber_met = 1.0;
        }
        culture_year(s, w, sp);
        for (int i = 0; i < 2; ++i)
            if (found[i] < 0 && s.groups[i].culture.knows(kPottery)) found[i] = y;
    }
    REQUIRE((found[0] > 0 && found[1] > 0));
    CHECK(found[0] != found[1]);
    const bool first_is_quicker = hidden_amount(w.seed(), w.region_of(s.groups[0].cell), kPottery) <
                                  hidden_amount(w.seed(), w.region_of(s.groups[1].cell), kPottery);
    CHECK((found[0] < found[1]) == first_is_quicker);
    for (const Group &g : s.groups) {
        CHECK(g.culture.work[kIronWork] == 0.0f);  // no iron near, so no start on it in 400 years
        CHECK(!g.culture.knows(kIronWork));
        CHECK(g.culture.work[kCopperWork] == 0.0f);
    }
}

TEST_CASE("a village has only so many hands: what suits it least lapses, and it says why") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_group(s, w, l.at(0.0, 0.0), 150.0, 1.2, 0);
    Group &g = s.groups.front();
    REQUIRE(g.way == Way::Farming);
    g.econ.timber_met = 1.0;
    const int crafts[] = {kGranaries, kPottery, kWeaving, kWheel, kPlough};
    for (const int p : crafts) give(g, p);
    const double before = hands_used(g.culture);
    for (int y = 0; y < 60; ++y) culture_year(s, w, sp);
    CHECK(hands_used(g.culture) < before);
    int full = 0, kept = 0;
    for (const int p : crafts) {
        kept += g.culture.uses(p);
        full += !g.culture.uses(p) && g.culture.against[p] == static_cast<uint8_t>(Against::Hands);
        CHECK(g.culture.knows(p));  // they still know how
    }
    CHECK(kept >= 1);
    CHECK(full >= 1);
    // A town has room for what the village let go.
    g.population = 15000.0;
    for (int y = 0; y < 60; ++y) culture_year(s, w, sp);
    int town = 0;
    for (const int p : crafts) town += g.culture.uses(p);
    CHECK(town > kept);
}

TEST_CASE("roads come without the wheel where a chief's seat is days away; copper never without a kiln") {
    GroupCulture c;
    CHECK(c.teach(kRoads, 0));
    CHECK(!c.knows(kWheel));
    GroupCulture d;
    CHECK(d.teach(kCopperWork, 0));
    CHECK(d.knows(kPottery));
    CHECK(d.route[kCopperWork] == kTaught);
}

TEST_CASE("the trouble a village is in now decides which work it keeps, and a full village names that work") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_group(s, w, l.at(0.0, 0.0), 150.0, 1.2, 0);
    Group &g = s.groups.front();
    g.econ.timber_met = 1.0;
    const int crafts[] = {kGranaries, kPottery, kWeaving, kWheel};
    for (const int p : crafts) give(g, p);
    for (int y = 0; y < 60; ++y) culture_year(s, w, sp);
    int dropped = -1;
    for (const int p : crafts)
        if (!g.culture.uses(p) && g.culture.against[p] == static_cast<uint8_t>(Against::Hands)) dropped = p;
    REQUIRE(dropped >= 0);
    const std::string why = why_not(dropped, g.culture);
    CHECK(why.find("Their hands are full with ") == 0);
    CHECK(why.find(practice_short(dropped)) == std::string::npos);
    // Trouble that only this would ease, year after year: it comes back, and something else gives way.
    for (int y = 0; y < 60; ++y) {
        g.culture.need[dropped] = 5.0f;
        culture_year(s, w, sp);
    }
    CHECK(g.culture.uses(dropped));
    CHECK(why_not(dropped, g.culture) == "");
}

TEST_CASE("bands come to weirs and tended land, and to nothing else; both feed people, and farmers leave them be") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    int river = -1;
    for (const int c : w.rings(l.at(250.0, 0.0), 4))
        if (river < 0 && w.land(c).settle && w.land(c).forage_water > 0.0) river = c;
    REQUIRE(river >= 0);
    add_group(s, w, river, 60.0, 0.5, 0);
    Group &g = s.groups.front();
    g.way = Way::Foraging;
    g.survival.home = Home::Camp;
    REQUIRE(g.survival.mobile());
    for (int y = 0; y < 600; ++y) {
        g.culture.need[kPalisades] = 5.0f;
        culture_year(s, w, sp);
    }
    CHECK(g.culture.knows(kWeirs));
    CHECK(g.culture.uses(kWeirs));
    CHECK((g.culture.known & ~((1u << kWeirs) | (1u << kTendedWild))) == 0u);
    // What the land gives them.
    const LandYield &bare = w.land(river);
    g.culture.use[kWeirs] = 1.0f;
    g.culture.use[kTendedWild] = 1.0f;
    const LandYield y = detail::worked_land(bare, g);
    CHECK(y.forage_water == doctest::Approx(bare.forage_water * (1.0 + kWeirFish)));
    CHECK(y.forage - y.forage_water == doctest::Approx((bare.forage - bare.forage_water) * (1.0 + kTendedFood)));
    CHECK(y.fields == bare.fields);
    CHECK(detail::culture_land(w, g) == doctest::Approx(y.forage));
    // Once they farm, fields feed them so much better that the weirs rot.
    g.survival.home = Home::Village;
    g.way = Way::Farming;
    for (int k = 0; k < 60; ++k) culture_year(s, w, sp);
    CHECK(g.culture.knows(kWeirs));
    CHECK(!g.culture.uses(kWeirs));
    CHECK(g.culture.against[kWeirs] == static_cast<uint8_t>(Against::Land));
}

TEST_CASE("outriggers and star paths carry voyagers farther, never past the farthest reach") {
    Group port;
    const double first = detail::voyage_reach(port, 0.0);
    CHECK(first == doctest::Approx(voyages::kFirstDays));
    port.culture.use[kOutrigger] = 1.0f;
    CHECK(detail::voyage_reach(port, 0.0) == doctest::Approx(first * (1.0 + kOutriggerReach)));
    port.culture.use[kOutrigger] = 0.0f;
    port.culture.use[kStarPaths] = 1.0f;
    CHECK(detail::voyage_reach(port, 0.0) == doctest::Approx(detail::voyage_reach(Group(), kStarYears)));
    port.culture.use[kOutrigger] = 1.0f;
    CHECK(detail::voyage_reach(port, 5000.0) == doctest::Approx(voyages::kFarDays));
}

TEST_CASE("everything a village and a people know of the web's newest things is saved and comes back") {
    GroupCulture g;
    PeopleCulture c;
    for (int p = kOldPractices; p < kPractices; ++p) {
        const size_t q = static_cast<size_t>(p);
        g.use[q] = 0.25f + 0.05f * (p - kOldPractices);
        g.heard[q] = 0.75f;
        g.need[q] = 2.5f;
        g.work[q] = 0.5f;
        g.from[q] = p;
        g.known |= 1u << p;
        c.word[q] = "word" + std::to_string(p);
        c.practice_since[q] = 100.0 + p;
        c.practice_faded[q] = 50.0;
        c.learned_from[q] = 3;
        c.word_from[q] = 4;
        c.practice_record[q] = 5;
    }
    ByteWriter w;
    save_web(w, {&g}, {&c});
    GroupCulture g2;
    PeopleCulture c2;
    ByteReader r(w.bytes().data(), w.bytes().size());
    REQUIRE(load_web(r, {&g2}, {&c2}));
    CHECK(g2.known == g.known);
    CHECK(g2.use == g.use);
    CHECK(g2.heard == g.heard);
    CHECK(g2.need == g.need);
    CHECK(g2.work == g.work);
    CHECK(g2.from == g.from);
    CHECK(c2.word == c.word);
    CHECK(c2.practice_since == c.practice_since);
    CHECK(c2.practice_faded == c.practice_faded);
    CHECK(c2.learned_from == c.learned_from);
    CHECK(c2.word_from == c.word_from);
    CHECK(c2.practice_record == c.practice_record);
    // Cut short, it is refused rather than half read.
    ByteReader cut(w.bytes().data(), w.bytes().size() - 3);
    CHECK(!load_web(cut, {&g2}, {&c2}));
}
