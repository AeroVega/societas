// The Dawn of Peoples (sim/dawn.h): each thing the experimental model must do, on land made for it.
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"
#include "societas/sim/dawn.h"
#include "societas/sim/living.h"
#include "societas/sim/sim_runner.h"

using namespace societas;
using namespace societas::dawn;

namespace {

constexpr Rules kAll{true, true, true};
constexpr Rules kRefined{true, true, true, true};

double plots_of(const Group &g) { return g.plots.share > 0.0 ? g.plots.share : g.way == Way::Farming ? 1.0 : 0.0; }

struct Scene {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    explicit Scene(const Land &land) : l(land) {
        l.world(w);
        sp = species_at(l);
        s = farming_society(w, sp);
        s.cultivation = false;
        if (s.peoples.empty()) add_people(s, l.home, "Far");
    }
    Group &band(int cell, double n, double stores, Home home = Home::Band) {
        Group &g = add_group(s, w, cell, n, stores);
        g.way = Way::Foraging;
        g.survival.home = home;
        g.tamed = {};
        detail::econ_follow(g);
        return g;
    }
    // After the bands are placed. They are as ready to look round as anyone: the tests are of what follows.
    void begin(const Rules &rules = kAll, double bent = 0.5) {
        detail::dawn_begin(s, w, rules);
        for (Group &g : s.groups) {
            g.life.bent = bent;
            g.life.parted = -100.0;
        }
        detail::Ctx x = ctx();
        detail::dawn_season(x, 0);
    }
    detail::Ctx ctx() { return {s, w, sp, {}, s.season_start_years}; }
    double events(What e) const { return s.dawn.counts.events[static_cast<size_t>(e)]; }
    double hands(What e) const { return s.dawn.counts.people[static_cast<size_t>(e)]; }
    int best(const std::function<double(const LandYield &)> &worth, double within_km = 1200.0) {
        int found = -1;
        double most = -1.0;
        for (int c = 0; c < l.grid->cell_count(); ++c) {
            if (!l.on_land(c) || !w.land(c).settle || angle_between(l.grid->center(c), l.home) * Land::R > within_km) continue;
            if (const double v = worth(w.land(c)); v > most) {
                most = v;
                found = c;
            }
        }
        return found;
    }
};

double water(const LandYield &y) { return y.forage_water; }

// People and food at one moment, with everything the model has written off since it began.
struct Books {
    double people = 0.0, food = 0.0;
};
Books books(const Society &s) {
    const Counts &c = s.dawn.counts;
    Books b;
    for (const Group &g : s.groups) {
        b.people += g.population;
        b.food += g.stores + g.survival.cached_food();
    }
    b.people += c.dead + c.people[static_cast<size_t>(What::ScoutsLost)] + c.people[static_cast<size_t>(What::Ended)] - c.born;
    b.food += c.fare + c.left;
    return b;
}

// Runs `years`, a season at a time, checking after each that nobody came from nowhere, that hands and ground are
// shared out no more than once, and that every community is of a size people live in.
void live(Scene &a, double years, const std::function<void()> &each = [] {}) {
    const double end = a.s.season_start_years + years;
    while (a.s.season_start_years < end - 1e-9) {
        const double before = books(a.s).people;
        advance_society(a.s, a.w, a.sp, a.s.season_end_years());
        CHECK(books(a.s).people == doctest::Approx(before).epsilon(1e-9));
        for (const Group &g : a.s.groups) {
            CHECK(g.life.on);
            CHECK(std::isfinite(g.population));
            CHECK(g.population >= kEnds - 1.0);
            CHECK(g.stores >= 0.0);
            CHECK(detail::hands_left(g) >= 0.0);
            CHECK(detail::hands_left(g) + g.life.work.lost <= 1.0 + 1e-6);
            CHECK(std::fabs(g.stores - (g.econ.stock[economy::kGrain] + g.econ.stock[economy::kLivestock] + g.econ.stock[economy::kFish] +
                                        g.econ.stock[economy::kWild])) < 1e-6 * std::max(1.0, g.stores));
        }
        for (const int32_t c : a.s.dawn.used) CHECK((a.s.dawn.drawn[static_cast<size_t>(c)] > 0.0f && a.s.dawn.drawn[static_cast<size_t>(c)] <= 1.0f));
        each();
    }
}

// Land where nothing people sow will grow: cold, and good for hunting and fishing.
Land cold_country() {
    Land l(8);
    for (float &t : l.temp) t = 0.5f;
    return l;
}

}  // namespace

TEST_CASE("scout routes match fresh paths after travel changes inside and outside the frontier") {
    Land l(8);
    SocietyWorld w;
    l.world(w);
    const int home = l.at(0, 0);
    const int edge = l.grid->neighbor_begin(home);
    const int next = l.grid->neighbor(edge);
    const double limit = w.step_cost(home, edge) * 0.99;
    w.scout_search(home, limit);
    CHECK(w.searched_owner(next) == -1);
    w.set_roads({next});
    w.scout_search(home, limit);
    CHECK(w.searched_owner(next) == 0);
    w.set_roads({});
    w.scout_search(home, limit);
    CHECK(w.searched_owner(next) == -1);

    const auto compare = [&] {
        const double days = kScoutDays + 4.0;
        const auto cells = w.search({home}, days);
        std::vector<double> costs;
        std::vector<std::vector<int32_t>> paths;
        for (int c : cells) {
            costs.push_back(w.searched_cost(c));
            paths.push_back(w.path_back(c));
        }
        w.search({l.at(1000, 0)}, 2.0);
        REQUIRE(w.scout_search(home, days) == cells);
        for (size_t i = 0; i < cells.size(); ++i) {
            CHECK(w.searched_cost(cells[i]) == costs[i]);
            CHECK(w.path_back(cells[i]) == paths[i]);
        }
    };
    compare();
    compare();
    w.set_passes({{next, 0.5f}});
    compare();
    w.set_shunned({{home, 2.0f}});
    compare();
    w.set_roads({l.at(1400, 0)});
    compare();
}

TEST_CASE("dawn: a prosperous community sends out a daughter before it is crowded, and both live well") {
    Scene a{Land(8)};
    a.band(a.best(water), 95.0, 0.5, Home::Camp);
    a.begin();
    bool parted = false;
    for (int year = 0; year < 40 && !parted; ++year) {
        live(a, 1.0);
        parted = a.events(What::Founded) > 0.0;
    }
    REQUIRE(parted);
    const Event e = *std::find_if(a.s.dawn.events.begin(), a.s.dawn.events.end(), [](const Event &v) { return v.what == What::Founded; });
    CHECK(e.here > kPrudent);                                            // nobody was short of anything
    CHECK(e.reasons[static_cast<size_t>(Reason::Pressure)] == 0.0f);
    CHECK(e.there > kViable);
    CHECK(e.people >= kLeast);
    const int32_t parent = e.group, daughter = e.other;
    live(a, 15.0);
    REQUIRE(a.s.group(parent));
    REQUIRE(a.s.group(daughter));
    CHECK(a.s.group(daughter)->parent == parent);
    CHECK(a.s.group(daughter)->people == a.s.group(parent)->people);     // a new home is not a new people
    CHECK(a.s.population() > 1.15 * 95.0);  // more of them than one place had, or would have had
    for (const int32_t id : {parent, daughter}) {
        CHECK(a.s.group(id)->population >= kLeast);
        CHECK(a.s.group(id)->hungry_seasons == 0);
    }
}

TEST_CASE("dawn: people stay where every other place is barren or out of reach, however ready they are to go") {
    // One green place in an open desert.
    Land l(8);
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (std::hypot(l.x(c), l.y(c)) > 20.0) {
            l.rain[c] = 30.0f;
            l.temp[c] = 26.0f;
        }
    Scene a(l);
    a.band(l.at(0.0, 0.0), 120.0, 0.5, Home::Camp);
    a.begin(kAll, 0.9);
    a.s.groups[0].life.tension = 1.0;
    live(a, 40.0, [&] {
        // Nobody rushes out into it: wherever they live, they still work the green ground.
        for (const Group &g : a.s.groups) CHECK(std::hypot(l.x(g.cell), l.y(g.cell)) < 65.0);
    });
    for (const Event &e : a.s.dawn.events)
        if (e.what == What::Founded) CHECK(e.there >= kViable);
    CHECK(a.s.population() > 60.0);

    // One island, and no way off it that they know of.
    Land sea(8);
    const int island = sea.at(0.0, 0.0);
    for (int c = 0; c < sea.grid->cell_count(); ++c)
        if (c != island) sea.elev[c] = -3000.0f;
    Scene b(sea);
    b.band(island, 60.0, 0.5, Home::Camp);
    b.begin(kAll, 0.9);
    b.s.groups[0].life.tension = 1.0;
    live(b, 40.0);
    CHECK(b.events(What::Founded) == 0.0);
    CHECK(b.events(What::Moved) == 0.0);
    CHECK(b.s.dawn.counts.stayed[static_cast<size_t>(Stay::Nowhere)] > 0.0);
    CHECK(b.s.population() > 40.0);
}

TEST_CASE("dawn: people on the move divide, explore, come home and hold many places without sowing anything") {
    Land l(8);
    for (float &t : l.temp) t = 1.0f;
    for (float &r : l.rain) r = 380.0f;
    Scene a(l);
    const int inland = a.best([](const LandYield &y) { return y.forage_water > 0.0 ? 0.0 : y.forage; }, 500.0);
    a.band(inland, 90.0, 0.2);
    a.begin();
    live(a, 100.0, [&] {
        for (const Group &g : a.s.groups) CHECK(plots_of(g) == 0.0);
    });
    CHECK(a.events(What::Founded) >= 3.0);
    CHECK(a.events(What::ScoutsOut) >= 3.0);
    CHECK(a.events(What::ScoutsHome) >= 2.0);
    CHECK(a.events(What::ScoutsHome) + a.events(What::ScoutsLost) <= a.events(What::ScoutsOut));
    CHECK(a.s.groups.size() >= 4);
    // Somebody going to look at a place is not somebody living there: everyone who lives anywhere came by a founding or a move.
    CHECK(static_cast<double>(a.s.groups.size()) == 1.0 + a.events(What::Founded) - a.events(What::Rejoined) - a.events(What::Ended));
    CHECK(a.s.dawn.counts.lived[0] + a.s.dawn.counts.lived[1] > 0.0);
}

TEST_CASE("dawn: a fishing people can settle for good, prosper, and go on sending out daughters without a field") {
    Scene a(cold_country());
    a.band(a.best(water), 70.0, 0.3);
    a.begin();
    live(a, 160.0);
    int villages = 0;
    for (const Group &g : a.s.groups) {
        CHECK(plots_of(g) == 0.0);
        villages += g.survival.home == Home::Village;
        CHECK(g.hunger < 0.15);
    }
    CHECK(villages >= 2);
    double from_villages = 0.0;
    for (const Event &e : a.s.dawn.events)
        if (e.what == What::Founded)
            from_villages += std::any_of(a.s.dawn.events.begin(), a.s.dawn.events.end(), [&](const Event &v) {
                return v.what == What::Village && v.group == e.group && v.years < e.years; });
    CHECK(from_villages >= 2.0);
    CHECK(a.s.population() > 3.0 * 70.0);
}

TEST_CASE("dawn: a camp becomes a village over many years, and a village is not a farm") {
    Scene a{Land(8)};
    a.band(a.best(water), 60.0, 0.2);
    a.begin();
    double most = 0.0, village = -1.0, plots_then = 1.0;
    int building = 0;
    live(a, 60.0, [&] {
        const Group &g = a.s.groups.front();
        if (village >= 0.0) return;
        CHECK(g.survival.work - most < 0.06);  // no season builds more than a pitched camp
        building += g.survival.work > most + 1e-6;
        most = std::max(most, g.survival.work);
        if (g.survival.home == Home::Village) {
            village = a.s.season_start_years;
            plots_then = plots_of(g);
        }
    });
    MESSAGE("village in year " << village << ", after building in " << building << " seasons");
    CHECK(village >= 12.0);
    CHECK(village <= 60.0);
    CHECK(building >= 30);
    CHECK(plots_then < 0.1);
}

TEST_CASE("dawn: where the wild ground fills up and a crop grows, gardens grow into fields over a generation or more") {
    Land l(8);
    for (float &r : l.rain) r = 750.0f;
    Scene a(l);
    const int home = a.best([](const LandYield &y) { return y.forage_water > 0.0 ? 0.0 : y.fields; }, 400.0);
    Group &g = a.band(home, 80.0, 0.3, Home::Camp);
    g.tamed = living::kFood;  // they hold seed, as people beside farmers do; whether to use it is up to them
    a.begin(Rules{true, false, true});
    a.w.measure_food = true;
    const int32_t id = g.id;
    double first = -1.0, half = -1.0, was = 0.0, step = 0.0, grain_before_half = 0.0;
    live(a, 220.0, [&] {
        const Group *h = a.s.group(id);
        REQUIRE(h);
        const double now = plots_of(*h);
        if (first < 0.0 && now > 0.0) first = a.s.season_start_years;
        if (half < 0.0 && now >= 0.5) half = a.s.season_start_years;
        if (now < 0.89) step = std::max(step, now - was);  // (from nine tenths on they are farmers outright)
        if (now > 0.0 && now < 0.5) grain_before_half = std::max(grain_before_half, a.w.receipts.grain);
        was = now;
    });
    MESSAGE("first gardens in year " << first << ", half their work in year " << half << ", at most " << step << " more in a year");
    REQUIRE(first >= 0.0);
    REQUIRE(half >= 0.0);
    CHECK(first >= 5.0);
    CHECK(half - first >= 8.0);
    CHECK(step <= 0.25);
    CHECK(grain_before_half > 0.0);  // real food from real plots, before anyone would call them farmers
}

TEST_CASE("dawn: two communities on one rich country share its food, and neither takes what the other has taken") {
    Scene a(cold_country());
    const int here = a.best(water, 900.0);
    int beside = -1;
    for (int e = a.w.grid().neighbor_begin(here); e < a.w.grid().neighbor_end(here); ++e)
        if (const int c = a.w.grid().neighbor(e); a.w.land(c).settle && (beside < 0 || a.w.land(c).forage > a.w.land(beside).forage)) beside = c;
    REQUIRE(beside >= 0);
    a.band(here, 180.0, 0.3, Home::Camp);
    a.begin(Rules{true, false, false});
    const auto reach = [&](const Group &g) { return g.life.year.wild + g.life.year.water; };
    const double alone = reach(a.s.groups[0]);
    a.s.groups.clear();
    a.band(here, 180.0, 0.3, Home::Camp);
    a.band(beside, 180.0, 0.3, Home::Camp);
    a.begin(Rules{true, false, false});
    detail::Ctx x = a.ctx();
    for (int i = 0; i < 3; ++i) detail::dawn_season(x, 0);  // each settles down beside the other
    const Group &p = a.s.groups[0], &q = a.s.groups[1];
    CHECK(reach(p) < alone);
    // Everything both reach is no more than the country grows.
    double all = 0.0;
    std::vector<int32_t> cells;
    for (const Group *g : {&p, &q})
        for (const int32_t c : g->life.work.cell)
            if (c >= 0 && std::find(cells.begin(), cells.end(), c) == cells.end()) {
                cells.push_back(c);
                all += a.w.land(c).forage;
            }
    CHECK(reach(p) + reach(q) < all);
    // The same whichever of them is asked first.
    const double first = reach(p), second = reach(q);
    a.s.groups.clear();
    a.band(beside, 180.0, 0.3, Home::Camp);
    a.band(here, 180.0, 0.3, Home::Camp);
    a.begin(Rules{true, false, false});
    detail::Ctx y = a.ctx();
    for (int i = 0; i < 3; ++i) detail::dawn_season(y, 0);
    CHECK(reach(a.s.groups[1]) == doctest::Approx(first).epsilon(1e-5));
    CHECK(reach(a.s.groups[0]) == doctest::Approx(second).epsilon(1e-5));
    live(a, 40.0);
    // (Only the ground's account is on: they may send out others as the game's own people do.) Both go on beside each other.
    for (const int cell : {here, beside})
        CHECK(std::any_of(a.s.groups.begin(), a.s.groups.end(), [&](const Group &g) { return g.cell == cell && g.hunger < 0.15; }));
    CHECK(a.s.population() > 300.0);
}

TEST_CASE("dawn: over a narrow strait a foothold becomes the start of more, and wide water stops people who have not learnt it") {
    for (const bool narrow : {true, false}) {
        CAPTURE(narrow);
        Land l = cold_country();
        // A home shore 170 km deep, water, and a country beyond it.
        const double wide = narrow ? 45.0 : 260.0;
        for (int c = 0; c < l.grid->cell_count(); ++c)
            if (l.on_land(c) && (l.x(c) < -170.0 || std::fabs(l.y(c)) > 260.0 || (l.x(c) > 0.0 && l.x(c) < wide))) l.elev[c] = -3000.0f;
        Scene a(l);
        int home = -1;
        for (int c = 0; c < l.grid->cell_count(); ++c)
            if (l.on_land(c) && l.x(c) < 0.0 && l.x(c) > -40.0 && std::fabs(l.y(c)) < 60.0 && a.w.land(c).coast && a.w.land(c).settle) home = c;
        REQUIRE(home >= 0);
        a.band(home, 110.0, 0.4, Home::Camp);
        a.begin(kAll, 0.8);
        live(a, 160.0);
        int over = 0;
        for (const Group &g : a.s.groups) over += l.x(g.cell) > 0.0;
        double onward = 0.0;
        for (const Event &e : a.s.dawn.events)
            if (e.what == What::Founded) onward += l.x(e.from) > 0.0 && l.x(e.to) > 0.0;
        if (narrow) {
            CHECK(a.s.dawn.counts.by_sea >= 1.0);
            CHECK(over >= 3);
            CHECK(onward >= 1.0);  // some of them were founded from the far side
        } else {
            CHECK(over == 0);
        }
    }
}

TEST_CASE("dawn: a long drought makes people move, part, share or die, and makes nobody") {
    struct After {
        double people = 0.0, least = 1e18, acts = 0.0, dead = 0.0;
    };
    const auto history = [](bool drought) {
        Land l(8);
        for (float &r : l.rain) r = 620.0f;
        Scene a(l);
        // Two farming villages and a fishing one, all of one people.
        const int fields = a.best([](const LandYield &y) { return y.forage_water > 0.0 ? 0.0 : y.fields; }, 300.0);
        for (const int c : {fields, a.w.rings(fields, 3).back()}) {
            Group &g = a.band(c, 320.0, 0.5, Home::Village);
            g.way = Way::Farming;
            g.tamed = living::kFood;
            g.survival.work = 0.6;
            detail::econ_follow(g);
        }
        a.band(a.best(water, 500.0), 70.0, 0.5, Home::Camp);
        a.begin();
        live(a, 10.0);
        const auto acts = [&] {
            return a.events(What::Founded) + a.events(What::Moved) + a.events(What::GaveUp) + a.events(What::Rejoined) + a.events(What::Helped) + a.events(What::GardensLeft);
        };
        const double acts_before = acts(), dead_before = a.s.dawn.counts.died;
        if (drought) {
            WeatherEvent dry;
            dry.id = a.s.next_event++;
            dry.tool = WeatherTool::ClearSkies;
            dry.center = a.l.home;
            dry.radius_km = 3000.0;
            dry.start_years = a.s.season_start_years;
            dry.end_years = dry.start_years + 5.0;
            dry.hold_share = 0.9;
            a.s.events.push_back(dry);
        }
        After out;
        live(a, 8.0, [&] { out.least = std::min(out.least, a.s.population()); });
        out.acts = acts() - acts_before;
        out.dead = a.s.dawn.counts.died - dead_before;
        live(a, 30.0);  // (and `live` has counted everyone, every season)
        out.people = a.s.population();
        return out;
    };
    const After calm = history(false), dry = history(true);
    MESSAGE("without: " << calm.least << " at the fewest, " << calm.acts << " acts, " << calm.dead << " dead of hunger, " << calm.people << " in the end");
    MESSAGE("with:    " << dry.least << " at the fewest, " << dry.acts << " acts, " << dry.dead << " dead of hunger, " << dry.people << " in the end");
    CHECK(dry.acts > calm.acts);
    CHECK(dry.dead > calm.dead);
    CHECK(dry.least < calm.least);
    CHECK(dry.people > 0.0);  // (they may be more in the end: a drought also spreads people over more ground)
}

TEST_CASE("dawn: parting, joining, moving and ending keep the books of people and food") {
    // Parting: decided with nothing else happening in between.
    Scene a{Land(8)};
    a.band(a.best(water), 200.0, 0.6, Home::Camp);
    a.begin();
    a.s.groups[0].life.tension = 1.0;
    a.s.groups[0].survival.cache_cell = a.w.rings(a.s.groups[0].cell, 1)[1];
    a.s.groups[0].survival.cache[economy::kWild] = 3.0;
    Books was = books(a.s);
    detail::Ctx x = a.ctx();
    detail::dawn_parting(x, true);
    REQUIRE(a.s.groups.size() == 2);
    CHECK(books(a.s).people == doctest::Approx(was.people).epsilon(1e-12));
    CHECK(books(a.s).food == doctest::Approx(was.food).epsilon(1e-9));
    CHECK(a.s.dawn.counts.fare > 0.0);  // the way cost something
    CHECK(std::min(a.s.groups[0].population, a.s.groups[1].population) >= kLeast);
    CHECK(a.s.groups[1].stores <= detail::survival_capacity(a.s.groups[1]) * a.s.groups[1].population + 1e-9);
    CHECK(a.s.groups[1].life.known.size() >= 1);  // they know where they came from
    detail::dawn_parting(x, true);                // and nobody parts twice
    CHECK(a.s.groups.size() == 2);

    // Joining: too few to go on, with kin beside them.
    a.s.groups[1].stores *= 15.0 / a.s.groups[1].population;
    detail::econ_follow(a.s.groups[1]);
    a.s.groups[1].population = 15.0;
    a.s.groups[1].tamed = living::kFood;
    a.s.groups[1].culture.known.set(culture::kWeirs);
    was = books(a.s);
    detail::dawn_parting(x, true);
    REQUIRE(a.s.groups.size() == 1);
    CHECK(a.events(What::Rejoined) == 1.0);
    CHECK(books(a.s).people == doctest::Approx(was.people).epsilon(1e-12));
    CHECK(books(a.s).food == doctest::Approx(was.food).epsilon(1e-9));
    CHECK((a.s.groups[0].tamed & living::kFood) != 0);  // what they kept and knew goes with them
    CHECK(a.s.groups[0].culture.knows(culture::kWeirs));

    // Ending: too few, and nobody anywhere.
    a.s.groups[0].stores *= 4.0 / a.s.groups[0].population;
    detail::econ_follow(a.s.groups[0]);
    a.s.groups[0].population = 4.0;
    a.s.groups[0].survival.cache = {};
    a.s.groups[0].survival.cache_cell = -1;
    was = books(a.s);
    detail::dawn_parting(x, true);
    CHECK(a.s.groups.empty());
    CHECK(a.events(What::Ended) == 1.0);
    CHECK(books(a.s).people == doctest::Approx(was.people).epsilon(1e-12));
    CHECK(books(a.s).food == doctest::Approx(was.food).epsilon(1e-9));
    run(a.s, a.w, a.sp, 5.0);  // an empty land goes on without anyone
    CHECK(a.s.groups.empty());

    // A village left whole, after years its ground would not feed it.
    Land l(8);
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (std::hypot(l.x(c), l.y(c)) < 110.0) l.rain[c] = 40.0f;
    Scene b(l);
    b.band(l.at(0.0, 0.0), 60.0, 0.4, Home::Village);
    b.begin();
    b.s.groups[0].life.hungry = 6;
    b.s.groups[0].survival.work = 0.5;
    b.s.groups[0].life.parted = b.s.season_start_years;  // (they cannot part: they have just done so)
    const int from = b.s.groups[0].cell, better = l.at(150.0, 0.0);
    b.s.groups[0].life.known = {{better, static_cast<float>(b.s.season_start_years), 0.9f, 1.0f, 6.0f, false}};
    was = books(b.s);
    detail::Ctx z = b.ctx();
    detail::dawn_parting(z, true);
    CHECK(b.events(What::GaveUp) == 1.0);
    CHECK(b.s.groups[0].cell == better);
    CHECK(from != better);
    CHECK(b.s.groups[0].survival.home == Home::Band);
    CHECK(b.s.groups[0].survival.work == 0.0);
    CHECK(books(b.s).people == doctest::Approx(was.people).epsilon(1e-12));
    CHECK(books(b.s).food == doctest::Approx(was.food).epsilon(1e-9));
}

TEST_CASE("dawn: refined, a small river feeds fewer than a great one, less in a dry year, and a coast as before") {
    // The water within reach, with the refinement and without.
    const Land l(8);
    const auto reached = [&](int cell, const Rules &rules) {
        Scene a(l);
        a.band(cell, 60.0, 0.4, Home::Camp);
        a.begin(rules);
        return a.s.groups[0].life.year.water;
    };
    Scene probe(l);
    const auto inland = [](const LandYield &y) { return y.river && !y.coast && !y.lake_shore; };
    const int great = probe.best([&](const LandYield &y) { return inland(y) ? y.flow_km3 : -1.0; });
    int small = -1;  // a small river with no greater water within reach of a camp on it
    double least = 1e18;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (!l.on_land(c) || !probe.w.land(c).settle || !inland(probe.w.land(c)) || angle_between(l.grid->center(c), l.home) * Land::R > 1200.0) continue;
        double most = 0.0;
        for (const int n : probe.w.rings(c, 1)) most = std::max(most, inland(probe.w.land(n)) ? probe.w.land(n).flow_km3 : water(probe.w.land(n)) > 0.0 ? 1e9 : 0.0);
        if (most < least) {
            least = most;
            small = c;
        }
    }
    REQUIRE(small >= 0);
    REQUIRE(inland(probe.w.land(great)));
    REQUIRE(inland(probe.w.land(small)));
    MESSAGE("rivers of " << probe.w.land(small).flow_km3 << " and " << probe.w.land(great).flow_km3 << " km3 a year");
    REQUIRE(probe.w.land(small).flow_km3 < 0.5 * kRiverFishKm3);
    REQUIRE(probe.w.land(great).flow_km3 > 2.0 * probe.w.land(small).flow_km3);
    const double kept_small = reached(small, kRefined) / reached(small, kAll), kept_great = reached(great, kRefined) / reached(great, kAll);
    CHECK(kept_small < 0.8);
    CHECK(kept_great > kept_small);

    Scene a(l);
    Group &g = a.band(small, 60.0, 0.4);
    a.begin(kRefined);
    SeasonWeather dry, wet;
    dry.river = 0.4;
    wet.river = 1.6;
    const LandYield &river = a.w.land(small);
    CHECK(detail::dawn_low_water(g, river, dry) < 0.9);
    CHECK(detail::dawn_low_water(g, river, wet) == 1.0);
    LandYield coast = river;
    coast.coast = true;
    CHECK(detail::dawn_low_water(g, coast, dry) == 1.0);
    g.life.rules.ecology = false;
    CHECK(detail::dawn_low_water(g, river, dry) == 1.0);
}

TEST_CASE("dawn: refined, people with animals live from herds where the grass feeds them better, in camps and villages, and nowhere else") {
    Land steppe(8);
    for (float &r : steppe.rain) r = 300.0f;
    for (float &t : steppe.temp) t = 9.0f;
    const auto grass_of = [](Scene &a) {
        return a.best([](const LandYield &y) { return y.forage_water > 0.0 || y.river ? -1.0 : y.herd - y.forage; }, 500.0);
    };
    struct Seen {
        int herding = 0, villages_herding = 0, daughters_herding = 0, all = 0;
        double herd_food = 0.0;
    };
    const auto after = [&](living::Bits animals, bool on_grass) {
        Scene a(on_grass ? steppe : cold_country());
        const int home = on_grass ? grass_of(a) : a.best(water);
        if (on_grass) REQUIRE(a.w.land(home).herd > a.w.land(home).forage);
        a.band(home, 70.0, 0.4, Home::Camp).tamed = animals;
        a.s.wildlife.born = animals == 0;  // animals come from their herds in the wild, and here there are none
        a.begin(kRefined);
        a.w.measure_food = true;
        Seen out;
        live(a, 140.0, [&] {
            out.herd_food += a.w.receipts.herd;
            // However much grass there is, a herder's animals feed little more than people::kHerdLabour of them.
            for (const Group &g : a.s.groups) {
                const auto &year = g.econ.last;  // (against what they ate, as some may have left since)
                const double ate = year.used[economy::kGrain] + year.used[economy::kLivestock] + year.used[economy::kFish] + year.used[economy::kWild];
                if (g.way == Way::Herding && ate > 20.0) CHECK(year.made[economy::kLivestock] < 1.25 * people::kHerdLabour * ate);
            }
        });
        for (const Group &g : a.s.groups) {
            const bool herds = g.way == Way::Herding;
            ++out.all;
            out.herding += herds;
            out.villages_herding += herds && g.survival.home == Home::Village;
            out.daughters_herding += herds && g.parent >= 0;
            if (herds) CHECK((g.tamed & living::kAnimals) != 0);
        }
        return out;
    };
    const Seen keepers = after(living::kAnimals, true), none = after(0, true), fishers = after(living::kAnimals, false);
    MESSAGE(keepers.herding << " of " << keepers.all << " herd, " << keepers.villages_herding << " in villages; by the water " << fishers.herding << " of " << fishers.all);
    CHECK(keepers.herding >= 1);
    CHECK(keepers.daughters_herding >= 1);  // a daughter takes the animals with her
    CHECK(keepers.herd_food > 0.0);
    CHECK(none.herding == 0);               // grass alone makes nobody a herder
    CHECK(none.herd_food == 0.0);
    CHECK(fishers.herding * keepers.all < keepers.herding * fishers.all);  // nor do animals where the water feeds them better

    // The same weighing in a village, which the engine's own rule never gives one.
    Scene v(steppe);
    const int grass = grass_of(v);
    Group &g = v.band(grass, 70.0, 0.5, Home::Village);
    g.survival.work = 0.5;
    g.tamed = living::kAnimals;
    v.begin(kRefined);
    v.s.groups[0].life.stay = 1.0;
    const double before = books(v.s).food;
    detail::Ctx x = v.ctx();
    detail::dawn_settle(x, v.s.groups[0], v.w.land(grass), 3, false);
    CHECK(v.s.groups[0].way == Way::Herding);
    CHECK(books(v.s).food + v.s.dawn.counts.cleared + v.s.dawn.counts.built == doctest::Approx(before).epsilon(1e-9));  // and it is paid for
}

TEST_CASE("dawn: refined, a year lived off the stores is remembered as a bad one, by how far it fell short") {
    const auto remembered = [](const Rules &rules, double made, double hunger) {
        Scene a(cold_country());
        a.band(a.best(water), 60.0, 0.6, Home::Camp);
        a.begin(rules);
        Group &g = a.s.groups[0];
        g.founded_years = a.s.season_start_years - 20.0;
        g.econ.year.clear();
        g.econ.year.made[economy::kFish] = made * 60.0;
        g.econ.year.used[economy::kFish] = 60.0;
        g.hunger = hunger;
        detail::Ctx x = a.ctx();
        detail::dawn_parting(x, true);
        return a.s.groups[0].life.lean;
    };
    CHECK(remembered(kRefined, 1.2, 0.0) == 0.0);
    CHECK(remembered(kRefined, 0.85, 0.0) == doctest::Approx(0.5 * kBadYear));
    CHECK(remembered(kRefined, 0.3, 0.0) == doctest::Approx(kBadYear));
    CHECK(remembered(kRefined, 1.2, 0.5) == doctest::Approx(kBadYear));
    CHECK(remembered(kAll, 0.3, 0.0) == 0.0);  // the Phase 7 model remembers hunger only
}

TEST_CASE("dawn: the same beginning gives the same history, and what is saved is all of it") {
    for (const Rules &rules : {kAll, kRefined}) {
        CAPTURE(rules.ecology);
        const auto bytes = [](const Society &s) {
            ByteWriter w;
            s.save(w);
            s.save_dawn(w);
            return w.bytes();
        };
        const auto start = [&] {
            auto a = std::make_unique<Scene>(Land(8));
            a->band(a->best(water), 140.0, 0.3);
            a->band(a->l.at(0.0, 0.0), 80.0, 0.3);
            a->begin(rules);
            return a;
        };
        const auto a = start(), b = start();
        live(*a, 60.0);
        live(*b, 25.0);
        // Read back halfway, in the middle of a year, it goes on as if nothing had happened.
        ByteWriter w;
        b->s.save_dawn(w);
        Society back = b->s;
        back.dawn = {};
        for (Group &g : back.groups) {
            g.life = {};
            g.plots = {};
        }
        ByteReader r(w.bytes().data(), w.bytes().size());
        REQUIRE(back.load_dawn(r, b->w.grid().cell_count()));
        CHECK(r.at_end());
        CHECK(back.dawn.rules.ecology == rules.ecology);
        b->s = back;
        live(*b, 35.0);
        CHECK(a->s.groups.size() > 3);
        CHECK(bytes(a->s) == bytes(b->s));
        // Cut short or changed, it is refused and not half read.
        for (const size_t keep : {size_t(0), size_t(3), size_t(40), w.bytes().size() / 2, w.bytes().size() - 1}) {
            Society broken = b->s;
            ByteReader cut(w.bytes().data(), keep);
            CHECK_FALSE(broken.load_dawn(cut, b->w.grid().cell_count()));
        }
    }
}

TEST_CASE("dawn: an experimental world is one from its first season, keeps its own kind of save, and no other world changes") {
    WorldConfig config;
    config.seed = 7;
    config.use_presets = true;
    config.grid_level = 6;
    config.climate_level = 4;
    std::string error;
    Simulation plain;
    REQUIRE(plain.create(config, error));
    CHECK_FALSE(plain.begin_dawn(kAll));  // nobody lives there yet
    plain.apply(Command::of(CommandType::Commit));
    REQUIRE(plain.locked());
    plain.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    plain.apply(Command::set_speed(society::kLastSpeedIndex));
    plain.apply(Command::set_paused(true));
    const std::vector<uint8_t> first = plain.save();
    const uint64_t hash = plain.state_hash();
    CHECK_FALSE(plain.begin_dawn(Rules{}));                    // nothing asked for
    CHECK_FALSE(plain.begin_dawn(Rules{false, true, true}));   // both stand on the ground's account
    CHECK_FALSE(plain.begin_dawn(Rules{true, true, false, true}));  // and the refinement on all three
    CHECK(plain.state_hash() == hash);
    CHECK(plain.save() == first);

    Simulation dawn;
    REQUIRE(dawn.load(first.data(), first.size(), error));
    REQUIRE(dawn.begin_dawn(kAll));
    CHECK(dawn.experimental());
    CHECK_FALSE(dawn.begin_dawn(Rules{true, false, false}));   // and it stays what it is
    CHECK(dawn.state_hash() != hash);
    const std::vector<uint8_t> start = dawn.save();
    CHECK(!std::equal(first.begin(), first.begin() + 8, start.begin()));  // another signature: older games refuse it
    CHECK(std::equal(first.begin() + 8, first.begin() + 12, start.begin() + 8));
    SaveInfo info;
    REQUIRE(Simulation::read_info(start.data(), start.size(), info, error));
    CHECK(info.summary.find("Experimental early peoples") == 0);
    REQUIRE(Simulation::read_info(first.data(), first.size(), info, error));
    CHECK(info.summary.find("Experimental") == std::string::npos);

    const auto go = [](Simulation &sim, int ticks) {
        for (int i = 0; i < ticks; ++i) {
            sim.apply(Command::set_paused(false));
            sim.step();
        }
    };
    go(dawn, 40);
    CHECK_FALSE(plain.begin_dawn(Rules{false, false, false}));
    const std::vector<uint8_t> mid = dawn.save();
    Simulation again;
    REQUIRE(again.load(mid.data(), mid.size(), error));
    CHECK(again.experimental());
    CHECK(again.society().dawn.rules.branch);
    CHECK(again.state_hash() == dawn.state_hash());
    CHECK(again.save() == mid);
    go(dawn, 60);
    go(again, 60);
    CHECK(again.state_hash() == dawn.state_hash());
    CHECK(again.save() == dawn.save());
    // Passed off as an ordinary save, or cut short, it is refused.
    std::vector<uint8_t> passed_off = mid;
    std::copy(first.begin(), first.begin() + 8, passed_off.begin());
    CHECK_FALSE(again.load(passed_off.data(), passed_off.size(), error));
    CHECK_FALSE(again.load(mid.data(), mid.size() - 5, error));
    std::vector<uint8_t> dressed_up = first;
    std::copy(start.begin(), start.begin() + 8, dressed_up.begin());
    CHECK_FALSE(again.load(dressed_up.data(), dressed_up.size(), error));
    CHECK(error.find("experiment") != std::string::npos);

    // A new or an ordinary loaded world is an ordinary one, and an old world cannot be made experimental.
    REQUIRE(again.load(first.data(), first.size(), error));
    CHECK_FALSE(again.experimental());
    go(again, 8);
    CHECK_FALSE(again.begin_dawn(kAll));
    for (const Group &g : again.society().groups) CHECK_FALSE(g.life.on);
    REQUIRE(dawn.create(config, error));
    CHECK_FALSE(dawn.experimental());
}

TEST_CASE("dawn: where the player looks, and how the world is drawn, changes nothing in an experimental world") {
    WorldConfig config;
    config.seed = 3;
    config.use_presets = true;
    config.grid_level = 6;
    config.climate_level = 4;
    std::string error;
    Simulation base;
    REQUIRE(base.create(config, error));
    base.apply(Command::of(CommandType::Commit));
    REQUIRE(base.begin_dawn(kAll));
    base.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    base.apply(Command::set_speed(society::kLastSpeedIndex));
    base.apply(Command::set_paused(true));
    const std::vector<uint8_t> start = base.save();
    constexpr int kTicks = 300;
    Simulation headless, watched;
    REQUIRE(headless.load(start.data(), start.size(), error));
    REQUIRE(watched.load(start.data(), start.size(), error));
    SimRunner runner;
    runner.load(start);
    runner.run_ticks_now(0);
    const int cells = base.grid().cell_count();
    for (int i = 0; i < kTicks; ++i) {
        headless.apply(Command::set_paused(false));
        headless.step();
        watched.apply(Command::set_paused(false));
        watched.set_diagnostic_aggregate_view(watched.grid().center((i * 911) % cells), 0.1);  // far regions are never merged here
        watched.step();
        watched.society_view();
        runner.set_watched_cell((i * 37) % cells);
        if (i % 5 == 0) runner.set_preview(1, headless.grid().center((i * 71) % cells));
        runner.push(Command::set_paused(false));
        runner.run_ticks_now(1);
    }
    CHECK(headless.society().groups.size() > 3);
    CHECK(watched.state_hash() == headless.state_hash());
    CHECK(runner.save() == headless.save());
}
