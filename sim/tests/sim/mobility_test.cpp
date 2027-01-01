// Research only: the two opt-in rules for people without a village (sim/mobility.h), each on land made for it.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"
#include "societas/sim/living.h"

using namespace societas;
using namespace societas::mobility;

namespace {
struct Scene {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    explicit Scene(const Land &land, bool rounds, bool fission) : l(land) {
        l.world(w);
        people::ResearchRules r;
        r.rounds = rounds;
        r.fission = fission;
        REQUIRE(w.set_research_rules(r));
        w.mobility.on = true;
        sp = species_at(l);
        s = farming_society(w, sp);
        s.cultivation = false;
        if (s.peoples.empty()) add_people(s, l.home, "Far");
    }
    Group &band(int cell, double n, double stores, Home home = Home::Camp) {
        Group &g = add_group(s, w, cell, n, stores);
        g.way = Way::Foraging;
        g.survival.home = home;
        g.tamed = {};
        detail::econ_follow(g);
        return g;
    }
    detail::Ctx ctx() { return {s, w, sp, {}, 100.0}; }
    int villages() const {
        return static_cast<int>(std::count_if(s.groups.begin(), s.groups.end(),
                                              [](const Group &g) { return g.survival.home == Home::Village; }));
    }
    int parted(Part p) const { return w.mobility.parted[static_cast<size_t>(p)]; }
};

int best_shore(const Land &l, SocietyWorld &w) {
    int best = -1;
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (l.on_land(c) && w.land(c).settle && (best < 0 || w.land(c).forage_water > w.land(best).forage_water)) best = c;
    return best;
}

double food_of(const Group &g) {
    double sum = 0.0;
    for (const double k : g.econ.stock) sum += k;
    return sum;
}

}  // namespace

TEST_CASE("research: a camp settles where staying feeds it as well as moving, by the land in reach and not the cell") {
    for (const int level : {6, 8}) {
        CAPTURE(level);
        Scene a(Land(level), true, false);
        const int inland = a.l.at(0.0, 0.0), shore = best_shore(a.l, a.w);
        REQUIRE(a.w.land(shore).forage_water > 0.0f);
        const auto look = [&](int cell, double n) {
            a.s.groups.clear();
            const Group &g = a.band(cell, n, 0.13);
            detail::Ctx x = a.ctx();
            return detail::weigh_settling(x, g, 0);
        };
        CHECK(look(shore, 60.0) == Choice::Food);         // rich fishing: settled at once, farming or no
        CHECK(look(shore, 200.0) == Choice::LeanSeason);  // the same waters do not carry this many all year
        CHECK(look(inland, 60.0) == Choice::LeanSeason);  // nor does one inland camp the first band
        CHECK(look(inland, 2000.0) == Choice::Packed);    // moving no longer feeds them, and a crop would
        a.s.groups.clear();
        Group &g = a.band(inland, 60.0, 0.13);
        g.tamed = living::kFoodAndHerds;
        detail::Ctx x = a.ctx();
        CHECK(detail::weigh_settling(x, g, 0) == Choice::KnownFields);  // farmers go on farming
    }
    Land dry;
    for (int c = 0; c < dry.grid->cell_count(); ++c) dry.rain[c] = 380.0f;  // 285 mm in a lean year
    Scene d(dry, true, false);
    int cell = d.l.at(0.0, 0.0);
    REQUIRE_FALSE(d.w.land(cell).river);
    const Group &g = d.band(cell, 60.0, 0.13);
    detail::Ctx x = d.ctx();
    CHECK(detail::weigh_settling(x, g, 0) == Choice::Dry);
}

TEST_CASE("research: with rounds alone a band lives on without a village, and between two seasons' countries it goes back and forth") {
    Land l;
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (l.on_land(c) && l.x(c) > 0.0) l.temp[c] = 2.0f;  // cold country beside warm
    for (const bool contrast : {false, true})
        for (const bool rounds : {false, true}) {
            CAPTURE(contrast);
            CAPTURE(rounds);
            Scene a(contrast ? l : Land(), rounds, false);
            a.band(a.l.at(0.0, 0.0), contrast ? 200.0 : 60.0, 0.2, Home::Band);
            run(a.s, a.w, a.sp, 40.0);
            const Ledger &m = a.w.mobility;
            CHECK((a.villages() == 0) == rounds);
            CHECK((m.people_years[3] == 0.0) == rounds);
            CHECK(m.daughters.empty());  // nobody parts by the other rule
            CHECK(std::all_of(m.parted.begin(), m.parted.end(), [](int32_t v) { return v == 0; }));
            if (!rounds) {
                CHECK(m.people_years[2] == 0.0);
                for (const Group &g : a.s.groups) CHECK(g.rounds->choice == Choice::None);
            } else if (contrast) {
                CHECK(m.returns >= 10);
                CHECK(m.people_years[2] > m.people_years[1]);  // mostly in camps they had left standing
            } else {
                CHECK(m.moves <= 2);  // no reason to go: they do not wander
            }
        }
}

TEST_CASE("research: a camp is remembered with its building, which decays, and its used ground, which grows back") {
    Scene a(Land(), true, false);
    Group &g = a.band(a.l.at(0.0, 0.0), 60.0, 0.2);
    const int first = g.cell, other = a.l.at(500.0, 0.0);
    g.survival.work = 0.3;
    g.survival.wintered = true;
    detail::use_ground(g, 4);
    const double all = detail::fresh_ground(g, a.w.land(first), first, 10.0);
    detail::leave_camp(g, 10.0);
    g.cell = other;
    CHECK(detail::camp_standing(g, first, 11.0) == doctest::Approx(0.3 * kCampKeeps));
    CHECK(detail::camp_standing(g, first, 10.0 + 20.0) == 0.0);
    CHECK(detail::fresh_ground(g, a.w.land(first), first, 10.5) == doctest::Approx(all + 2.0));
    CHECK(detail::fresh_ground(g, a.w.land(first), first, 12.0) == doctest::Approx(all + 4.0));
    g.cell = first;
    g.survival.home = Home::Band;
    g.survival.work = 0.0;
    detail::reach_camp(g, 10.5);
    CHECK(g.survival.home == Home::Camp);
    CHECK(g.survival.wintered);
    CHECK(g.rounds->returned);
    CHECK(g.survival.work == doctest::Approx(0.3 * std::sqrt(kCampKeeps)));
}

TEST_CASE("research: with fission alone a band parts in two, and people, food and what they know come out even") {
    for (const Home home : {Home::Band, Home::Camp})
        for (const int level : {6, 8}) {
            CAPTURE(level);
            Scene b(Land(level), false, true);
            Group &g = b.band(b.l.at(0.0, 0.0), 120.0, 0.3, home);
            g.tamed = 1;
            const double people = g.population, stores = g.stores, goods = food_of(g);
            const int32_t folk = g.people, id = g.id;
            detail::Ctx x = b.ctx();
            detail::part_bands(x);
            REQUIRE(b.s.groups.size() == 2);
            const Group &from = b.s.groups[0], &d = b.s.groups[1];
            CHECK(from.population + d.population == doctest::Approx(people).epsilon(1e-12));
            const double eaten = b.w.mobility.provisions;
            CHECK(eaten > 0.0);
            CHECK(from.stores + d.stores + eaten == doctest::Approx(stores).epsilon(1e-9));
            CHECK(food_of(from) + food_of(d) + eaten == doctest::Approx(goods).epsilon(1e-9));
            CHECK(d.stores <= detail::survival_capacity(d) * d.population + 1e-9);
            CHECK(std::min(from.population, d.population) >= kLeastBand);
            CHECK(d.parent == id);
            CHECK(d.people == folk);
            CHECK(d.tamed == from.tamed);
            CHECK(d.survival.home == Home::Band);
            CHECK(d.cell != from.cell);
            CHECK(from.rounds->choice == Choice::None);
            detail::part_bands(x);  // a year later: ten between partings
            CHECK(b.s.groups.size() == 2);
        }
}

TEST_CASE("research: a band that is small, hungry or without land to go to does not part, and a village never does by this rule") {
    const auto tried = [](const Land &l, double n, double stores, double hunger, Home home, bool fission) {
        Scene b(l, false, fission);
        Group &g = b.band(b.l.at(0.0, 0.0), n, stores, home);
        g.hunger = hunger;
        detail::Ctx x = b.ctx();
        if (fission) detail::part_bands(x);
        return std::pair<size_t, std::array<int32_t, kParts>>{b.s.groups.size(), b.w.mobility.parted};
    };
    const auto why = [&](const Land &l, double n, double stores, double hunger, Part p) {
        const auto [groups, parted] = tried(l, n, stores, hunger, Home::Band, true);
        CHECK(groups == 1);
        CHECK(parted[static_cast<size_t>(p)] == 1);
    };
    const Land l;
    why(l, 60.0, 0.3, 0.0, Part::Few);
    why(l, 120.0, 0.3, 0.2, Part::Unready);
    why(l, 120.0, 0.05, 0.0, Part::Unready);
    Land alone;  // one cell of land in the sea
    const int home = alone.at(0.0, 0.0);
    for (int c = 0; c < alone.grid->cell_count(); ++c)
        if (c != home) alone.elev[c] = -3000.0f;
    why(alone, 120.0, 0.3, 0.0, Part::Unreachable);
    Land desert;
    for (int c = 0; c < desert.grid->cell_count(); ++c)
        if (c != desert.at(0.0, 0.0)) desert.rain[c] = 120.0f;
    CHECK(tried(desert, 120.0, 0.3, 0.0, Home::Band, true).first == 1);
    CHECK(tried(l, 120.0, 0.3, 0.0, Home::Village, true).first == 1);

    // Nobody parts unless the rule is on, and none of it is the game's own.
    Scene off(l, false, false);
    off.band(off.l.at(0.0, 0.0), 120.0, 0.3, Home::Band);
    run(off.s, off.w, off.sp, 3.0);
    CHECK(off.w.mobility.daughters.empty());
}

TEST_CASE("research: rounds and fission go with the game's own bars only, and a new or loaded world has neither") {
    WorldConfig config;
    config.seed = 7;
    config.use_presets = true;
    config.grid_level = 5;
    config.climate_level = 5 - kClimateLevelOffset;
    std::string error;
    Simulation sim;
    REQUIRE(sim.create(config, error));
    SocietyWorld &w = sim.society_world_mut();
    CHECK_FALSE(w.research_rules().rounds);
    CHECK_FALSE(w.research_rules().fission);
    people::ResearchRules both;
    both.rounds = both.fission = true;
    for (int k = 0; k < 3; ++k) {
        people::ResearchRules r = both;
        (k == 0 ? r.sow_people : k == 1 ? r.split_crowding : r.plots) = k == 0 ? 6.0 : k == 1 ? 0.25 : 0.005;
        CHECK_FALSE(w.set_research_rules(r));
        CHECK_FALSE(w.research_rules().rounds);
    }
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.society_world_mut().set_research_rules(both));
    sim.society_world_mut().mobility.on = true;
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    for (int i = 0; i < 8; ++i) {
        sim.apply(Command::set_paused(false));
        sim.step();
    }
    REQUIRE(sim.society_world().mobility.people_years[1] > 0.0);
    std::vector<uint8_t> saved = sim.save();
    REQUIRE(sim.load(saved.data(), saved.size(), error));
    const auto plain = [&] {
        const SocietyWorld &now = sim.society_world();
        CHECK_FALSE(now.research_rules().rounds);
        CHECK_FALSE(now.research_rules().fission);
        CHECK_FALSE(now.mobility.on);
        CHECK(now.mobility.people_years[1] == 0.0);
        for (const Group &g : sim.society().groups) {
            CHECK(g.rounds->choice == Choice::None);
            CHECK(g.rounds->camps[0].cell < 0);
        }
    };
    plain();
    REQUIRE(sim.society_world_mut().set_research_rules(both));
    REQUIRE(sim.create(config, error));
    plain();
}

TEST_CASE("research: looking at the bands, or counting them, changes nothing they do") {
    const auto lived = [](bool view, bool counted) {
        Scene a(Land(), true, true);
        a.w.mobility.on = counted;
        a.band(a.l.at(0.0, 0.0), 200.0, 0.3, Home::Band);
        std::vector<double> out;
        for (int year = 0; year < 40; ++year) {
            if (view) aggregates::set_view(a.s, a.w, true, a.l.home, 5000.0);  // near enough that nobody is merged
            run(a.s, a.w, a.sp, 1.0);
            for (const Group &g : a.s.groups) {
                CHECK_FALSE(g.merged);
                out.insert(out.end(), {double(g.id), double(g.cell), g.population, g.stores, double(g.survival.home), g.survival.work});
            }
        }
        CHECK(a.s.groups.size() > 1);
        return out;
    };
    const std::vector<double> plain = lived(false, false);
    CHECK(lived(true, false) == plain);
    CHECK(lived(false, true) == plain);
}
