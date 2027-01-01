// Technology web Phase 6 (docs/sprints/phase-6-counting-credit-rule.md): keeping count, lending, teaching and
// rule. The scenarios there were written before the rules.
#include <algorithm>
#include <cmath>
#include <ostream>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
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

// One year of culture and nothing else: no food, trade, births or moves to follow.
void culture_year(Society &s, SocietyWorld &w, Species &sp) {
    detail::Ctx x{s, w, sp, {}, s.season_end_years()};
    detail::yearly_culture(x);
    s.season_start_years += 1.0;
}

double food_left_after_a_year(Group g) {
    detail::econ_follow(g);
    detail::econ_spoil(g, 1.0);
    return g.stores;
}

}  // namespace

TEST_CASE("phase 6: a kept count saves stored food, and a better count saves more") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Far");
    Group plain = add_group(s, w, l.at(0.0, 0.0), 500.0, 1.0);
    Group tallied = plain, written = plain;
    give(tallied, kTallies);
    give(written, kTallies);
    give(written, kWriting);
    const double a = food_left_after_a_year(plain), b = food_left_after_a_year(tallied), c = food_left_after_a_year(written);
    REQUIRE(a < plain.stores);  // food does spoil
    CHECK(b > a);
    CHECK(c > b);
    CHECK(c < plain.stores);  // records keep food; they never add to it
}

TEST_CASE("phase 6: a count of the seasons takes more from a season and keeps part of a bad one") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Far");
    Group g = add_group(s, w, l.at(0.0, 0.0), 500.0, 1.0);
    SeasonFood bad;
    bad.total = 0.6;
    bad.flood = 0.4;
    SeasonFood without = bad, with = bad;
    detail::culture_shield(g, without);
    give(g, kCalendar);
    detail::culture_shield(g, with);
    CHECK(without.total == 0.6);
    CHECK(with.total > without.total);
    CHECK(with.flood < without.flood);
    CHECK(with.total < 1.0);  // a bad season stays bad
}

TEST_CASE("phase 6: without tallies a calendar is not taken up, however useful the land would make it") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Far");
    add_group(s, w, l.at(0.0, 0.0), 500.0, 1.2);
    s.groups[0].culture.known.set(kCalendar);
    for (int y = 0; y < 60; ++y) {
        s.groups[0].stores = 0.0;  // nothing laid by, so no count of it to start from
        culture_year(s, w, sp);
    }
    const GroupCulture &c = s.groups[0].culture;
    CHECK(c.use[kCalendar] == 0.0f);
    CHECK(c.against[kCalendar] == static_cast<uint8_t>(Against::Rests));
}

TEST_CASE("phase 6: a herding people knots its counts and never writes; a farming seat writes") {
    Land l;
    l.band(1100.0, 1100.0, [&](int c) {
        l.rain[c] = 220.0f;
        l.temp[c] = 9.0f;
    });
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Field");
    add_people(s, l.grid->center(l.at(900.0, 0.0)), "Grass");
    const int grass = herding_cell(l, w, 900.0, 0.0);
    REQUIRE(grass >= 0);
    add_group(s, w, l.at(0.0, 0.0), 1500.0, 1.2, 0);
    add_group(s, w, grass, 300.0, 1.2, 1);
    REQUIRE(s.groups[1].way == Way::Herding);
    for (int y = 0; y < 2500; ++y) {
        // The town is a chief's seat that sends goods out; the herders have their beasts and no one over them.
        s.peoples[0].culture.coordination = 0.6;
        s.peoples[0].culture.hierarchy = 0.7;
        s.peoples[0].culture.polity = Polity::Chiefs;
        s.peoples[0].culture.seat = s.groups[0].id;
        for (Group &g : s.groups) {
            g.stores = g.population * 1.2;
            g.econ.timber_met = 1.0;
            g.econ.fiber_met = 1.0;
        }
        culture_year(s, w, sp);
    }
    const GroupCulture &town = s.groups[0].culture, &herders = s.groups[1].culture;
    CHECK(town.uses(kTallies));
    CHECK(town.uses(kWriting));
    CHECK(herders.uses(kKnots));
    CHECK(!herders.knows(kWriting));
}

namespace {

double food(const Society &s) {
    double n = 0.0;
    for (const Group &g : s.groups) n += g.stores;
    return n;
}

// Two linked villages: the first with food to spare and a custom of lending, the second short.
struct Loan {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    Loan() {
        l.world(w);
        sp = species_at(l);
        s = farming_society(w, sp);
        add_people(s, l.home, "Far");
        add_group(s, w, l.at(0.0, 0.0), 500.0, 3.0);
        add_group(s, w, l.at(100.0, 0.0), 400.0, 0.3);
        for (Group &g : s.groups) {
            detail::econ_follow(g);
            g.food_year = 1.1;
        }
        give(s.groups[0], kTallies);
        give(s.groups[0], kLending);
        s.groups[1].food_year = 0.6;
        s.groups[1].econ.hungry_year = true;
        TradeLink link;
        link.a = s.groups[0].id;
        link.b = s.groups[1].id;
        link.land = 2.0;
        link.path = {s.groups[0].cell, s.groups[1].cell};
        s.links.push_back(link);
    }
    void season(double years_on) {
        detail::Ctx x{s, w, sp, {}, s.season_end_years() + years_on};
        detail::seasonal_credit(x);
    }
};

}  // namespace

TEST_CASE("phase 6: food lent leaves one store for another, and comes back after a harvest") {
    Loan t;
    const double all = food(t.s), lender = t.s.groups[0].stores;
    t.season(0.0);
    REQUIRE(t.s.accounts.debts.size() == 1);
    const counting::Debt d = t.s.accounts.debts.front();
    CHECK(d.lent > 0.0);
    CHECK(d.owed == doctest::Approx(d.lent));  // kin on trust: nothing on top
    CHECK(t.s.groups[0].stores == doctest::Approx(lender - d.lent));
    CHECK(food(t.s) == doctest::Approx(all));
    t.s.groups[1].stores = 800.0;  // a good harvest
    t.s.groups[1].econ.stock[economy::kGrain] = 800.0;
    t.s.groups[1].econ.hungry_year = false;
    const double before = food(t.s);
    t.season(1.0);
    CHECK(t.s.accounts.debts.front().state == counting::DebtState::Repaid);
    CHECK(food(t.s) == doctest::Approx(before));
    CHECK(t.s.groups[0].stores == doctest::Approx(lender));
    CHECK(t.s.groups[1].culture.standing > 0.5f);
}

TEST_CASE("phase 6: a loan not repaid is lost to the lender, told, and remembered against the borrower") {
    Loan t;
    t.season(0.0);
    REQUIRE(t.s.accounts.debts.size() == 1);
    const double all = food(t.s);
    t.s.groups[1].stores = 0.0;
    for (int k = 0; k < economy::kKinds; ++k) t.s.groups[1].econ.stock[k] = 0.0;
    t.season(1.0);
    CHECK(t.s.accounts.debts.front().state == counting::DebtState::Owing);  // not yet given up
    t.season(2.5);
    CHECK(t.s.accounts.debts.front().state == counting::DebtState::Defaulted);
    CHECK(t.s.accounts.food_lost > 0.0);
    CHECK(food(t.s) <= all);
    CHECK(t.s.groups[1].culture.standing < counting::kStandingNeeded);
    // And nobody lends to them again while their name is bad.
    t.s.groups[1].econ.hungry_year = true;
    t.s.groups[1].food_year = 0.5;
    t.season(3.0);
    CHECK(t.s.accounts.made == 1);
}

TEST_CASE("phase 6: a loan whose lender has died out lapses without marking the borrower") {
    Loan t;
    t.season(0.0);
    REQUIRE(t.s.accounts.debts.size() == 1);
    const float standing = t.s.groups[1].culture.standing;
    t.s.groups[0].population = 0.0;
    t.season(1.0);
    CHECK(t.s.accounts.debts.front().state == counting::DebtState::Defaulted);
    CHECK(t.s.groups[1].culture.standing >= standing);
}

TEST_CASE("phase 6: keepers come from the fields") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Far");
    Group &g = add_group(s, w, l.at(0.0, 0.0), 500.0, 1.0);
    const double before = detail::hands_free(g);
    give(g, kMemoryKeeping);
    detail::Ctx x{s, w, sp, {}, s.season_end_years()};
    for (int y = 0; y < 30; ++y) detail::yearly_keepers(x);
    CHECK(g.culture.keepers > 1.0f);
    CHECK(detail::hands_free(g) < before);
    CHECK(detail::teaching_strength(g) > 0.4);
    CHECK(detail::teaching_strength(g) <= kOralTeaching);
    const float taught = g.culture.keepers;
    g.econ.hungry_year = true;
    detail::yearly_keepers(x);
    CHECK(g.culture.keepers < taught);  // hunger sends them back
}

TEST_CASE("phase 6: an unwritten craft nobody uses can be forgotten and found again; a written one is kept") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Plain");
    add_people(s, l.grid->center(l.at(900.0, 0.0)), "Letters");
    add_group(s, w, l.at(0.0, 0.0), 200.0, 1.0, 0);
    add_group(s, w, l.at(900.0, 0.0), 200.0, 1.0, 1);
    give(s.groups[0], kIronWork, 0.0f);
    give(s.groups[1], kIronWork, 0.0f);
    give(s.groups[1], kTallies);
    give(s.groups[1], kWriting);
    for (int y = 0; y < 400; ++y) {
        s.groups[1].culture.use[kWriting] = 1.0f;
        culture_year(s, w, sp);
    }
    CHECK(!s.groups[0].culture.knows(kIronWork));
    CHECK(s.groups[0].culture.lost[kIronWork]);
    CHECK(s.groups[0].culture.heard[kIronWork] >= static_cast<float>(kHeardOf));  // they know it can be done
    CHECK(s.groups[1].culture.knows(kIronWork));
    CHECK(std::count_if(s.annals.begin(), s.annals.end(), [](const Annal &a) { return a.kind == AnnalKind::Lost; }) == 1);
}

TEST_CASE("phase 6: villages that trade and keep count make a league; with no way to keep count they are only councils") {
    for (const bool counts : {true, false}) {
        CAPTURE(counts);
        Land l;
        SocietyWorld w;
        l.world(w);
        Species sp = species_at(l);
        Society s = farming_society(w, sp);
        add_people(s, l.home, "Far");
        for (int i = 0; i < 6; ++i) add_group(s, w, l.at(130.0 * i - 300.0, 0.0), 300.0, 1.2);
        for (int y = 0; y < 60; ++y) {
            for (Group &g : s.groups) {
                if (counts) give(g, kWeights);
                g.merged = true;  // the regional path's way of counting what villages pass to each other
                g.econ.last.write().in[economy::kGrain] = 0.2 * g.population;
            }
            culture_year(s, w, sp);
        }
        CHECK(s.peoples[0].culture.polity == (counts ? Polity::League : Polity::Elders));
        CHECK(s.peoples[0].culture.seat == -1);
    }
}

TEST_CASE("phase 6: a share taken from the hungry is resented more where nothing sets it down, and the rule loses standing") {
    double legitimacy[2] = {}, tension[2] = {};
    for (int written = 0; written < 2; ++written) {
        Land l;
        SocietyWorld w;
        l.world(w);
        Species sp = species_at(l);
        Society s = farming_society(w, sp);
        add_people(s, l.home, "Far");
        add_group(s, w, l.at(0.0, 0.0), 2500.0, 1.0);
        for (int i = 1; i < 4; ++i) add_group(s, w, l.at(110.0 * i, 0.0), 300.0, 1.0);
        for (int y = 0; y < 3; ++y) {
            PeopleCulture &c = s.peoples[0].culture;
            c.coordination = 0.6;
            c.hierarchy = 0.7;
            c.polity = Polity::Chiefs;
            c.seat = s.groups[0].id;
            for (size_t i = 0; i < s.groups.size(); ++i) {
                Group &g = s.groups[i];
                g.econ.hungry_year = i > 0;
                g.last_harvest = 200.0;
                g.stores = 300.0;
                if (written) {
                    give(g, kTallies);
                    give(g, kWriting);
                    give(g, kWrittenLaw);
                }
            }
            culture_year(s, w, sp);
        }
        legitimacy[written] = s.peoples[0].culture.legitimacy;
        tension[written] = s.peoples[0].culture.tension;
    }
    CHECK(legitimacy[0] < kLegitimacyStart);
    CHECK(legitimacy[1] > legitimacy[0]);
    CHECK(tension[1] < tension[0]);
}

TEST_CASE("phase 6: loans, keepers, lost crafts and legitimacy are saved and come back") {
    Loan t;
    t.season(0.0);
    REQUIRE(t.s.accounts.debts.size() == 1);
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 7;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    for (int i = 0; i < 40; ++i) sim.apply(Command::of(CommandType::NextSeason));
    const auto a = sim.save();
    Simulation copy;
    REQUIRE(copy.load(a.data(), a.size(), error));
    CHECK(copy.state_hash() == sim.state_hash());
    ByteWriter w;
    t.s.accounts.save(w);
    counting::Accounts back;
    ByteReader r(w.bytes().data(), w.bytes().size());
    REQUIRE(back.load(r));
    REQUIRE(back.debts.size() == 1);
    CHECK(back.debts[0].lent == t.s.accounts.debts[0].lent);
    CHECK(back.debts[0].debtor == t.s.accounts.debts[0].debtor);
}

TEST_CASE("phase 6: off screen, with no links between villages, a region's villages still lend") {
    Loan t;
    t.s.links.clear();
    t.s.groups[1].cell = t.s.groups[0].cell;  // one region
    t.s.aggregates.any = true;
    for (Group &g : t.s.groups) g.merged = true;
    const double all = food(t.s);
    t.season(0.0);
    REQUIRE(t.s.accounts.debts.size() == 1);
    CHECK(food(t.s) == doctest::Approx(all));
}
