// Town plans (sim/town_plan.h): a place's streets and plots come from its ground and grow in one order.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>

#include "doctest/doctest.h"
#include "societas/sim/settlements.h"
#include "societas/sim/town_plan.h"

using namespace societas;

namespace {

struct MadeGround : TownGround {
    std::function<double(double, double)> height = [](double, double) { return 20.0; };
    std::function<double(double, double)> water = [](double, double) { return 1e6; };
    double height_m(double x, double y) const override { return height(x, y); }
    double water_m(double x, double y) const override { return water(x, y); }
};

// A river 60 m north of the site, bending as it goes.
double bend(double x) { return 60.0 + 25.0 * std::sin(x / 180.0); }
MadeGround riverside() {
    MadeGround g;
    g.water = [](double x, double y) { return bend(x) - y; };
    g.height = [](double x, double y) { return 6.0 + 0.04 * std::max(0.0, bend(x) - y); };
    return g;
}
MadeGround hillside() {
    MadeGround g;
    g.height = [](double x, double y) { return 200.0 + 0.16 * y + 5.0 * std::sin(x / 90.0); };
    return g;
}

TownSite river_site(int id) { return TownSite{7, id, Waterfront::River, 0.0, 1.0}; }
TownSite inland_site(int id) { return TownSite{7, id, Waterfront::None, 0.0, 0.0}; }

bool same(const TownPlot &a, const TownPlot &b) { return a.x == b.x && a.y == b.y && a.face == b.face && a.age == b.age && a.kind == b.kind; }

double nearest_street(const TownPlan &p, double x, double y) {
    double d = 1e18;
    for (const TownStreet &s : p.streets)
        for (size_t i = 0; i + 1 < s.nodes.size(); ++i) {
            const double ax = s.nodes[i].x, ay = s.nodes[i].y, bx = s.nodes[i + 1].x - ax, by = s.nodes[i + 1].y - ay;
            const double t = std::clamp(((x - ax) * bx + (y - ay) * by) / std::max(1e-9, bx * bx + by * by), 0.0, 1.0);
            d = std::min(d, std::hypot(x - ax - t * bx, y - ay - t * by));
        }
    return d;
}

}  // namespace

TEST_CASE("an interrupted town plan discards the work and a fresh request lays out the same homes") {
    std::atomic<bool> stop{false};
    MadeGround ground;
    int samples = 0;
    ground.height = [&](double, double) {
        if (++samples == 200) stop.store(true);
        return 20.0;
    };
    const TownSite site = inland_site(9);
    const TownPlan discarded = plan_town(site, ground, 700, &stop);
    REQUIRE(stop.load());
    CHECK(discarded.homes.empty());
    CHECK(discarded.streets.empty());
    const int interrupted_samples = samples;
    stop.store(false);
    const TownPlan resumed = plan_town(site, ground, 700, &stop);
    const TownPlan expected = plan_town(site, MadeGround{}, 700);
    CHECK(samples - interrupted_samples > interrupted_samples);
    REQUIRE(!expected.homes.empty());
    REQUIRE(resumed.homes.size() == expected.homes.size());
    CHECK(std::equal(expected.homes.begin(), expected.homes.end(), resumed.homes.begin(), same));
}

TEST_CASE("a town plan only adds to itself as a place grows") {
    for (const MadeGround &g : {riverside(), hillside(), MadeGround{}})
        for (int id : {3, 40, 511}) {
            const TownSite site = &g != nullptr && g.water(0, 0) < 1e3 ? river_site(id) : inland_site(id);
            const TownPlan big = plan_town(site, g, 900);
            REQUIRE(big.homes.size() > 300);
            for (int n : {12, 60, 200}) {
                const TownPlan small = plan_town(site, g, n);
                REQUIRE(static_cast<int>(small.homes.size()) == n);
                for (int i = 0; i < n; ++i) CHECK(same(small.homes[i], big.homes[i]));
                for (size_t i = 0; i < small.yards.size(); ++i) CHECK(same(small.yards[i], big.yards[i]));
                for (size_t i = 0; i < small.compounds.size(); ++i) CHECK(same(small.compounds[i], big.compounds[i]));
                CHECK(small.age_of(n) == big.age_of(n));
                // The gardens between its houses are the same however far ahead it was laid out.
                const float now = small.age_of(n);
                const auto kept = [now](const TownPlan &p) {
                    std::vector<int> serials;
                    for (const TownPlot &c : p.closes)
                        if (c.since <= now && c.age > now) serials.push_back(c.serial);
                    std::sort(serials.begin(), serials.end());
                    return serials;
                };
                CHECK(kept(small) == kept(big));
                CHECK(!kept(small).empty());
                // Its streets are the beginnings of the bigger place's.
                for (size_t k = 0; k < small.streets.size(); ++k) {
                    REQUIRE(k < big.streets.size());
                    CHECK(small.streets[k].nodes[0].x == big.streets[k].nodes[0].x);
                }
            }
            for (size_t i = 1; i < big.homes.size(); ++i) CHECK(big.homes[i].age >= big.homes[i - 1].age);
        }
}

TEST_CASE("plots keep off the water, the square, steep ground and one another, and stand by a street or the square") {
    for (int which = 0; which < 3; ++which)
        for (int id = 0; id < 6; ++id) {
            const MadeGround g = which == 0 ? riverside() : which == 1 ? hillside() : MadeGround{};
            const TownPlan p = plan_town(which == 0 ? river_site(id) : inland_site(id), g, 700);
            CHECK(p.homes.size() > 250);
            double closest = 1e18, dry = 1e18, middle = 1e18, far_street = 0.0;
            for (size_t i = 0; i < p.homes.size(); ++i) {
                const TownPlot &a = p.homes[i];
                dry = std::min(dry, g.water(a.x, a.y));
                middle = std::min(middle, static_cast<double>(std::hypot(a.x, a.y)));
                if (a.kind != PlotKind::Backland && !a.on_square) far_street = std::max(far_street, nearest_street(p, a.x, a.y));
                for (size_t j = i + 1; j < p.homes.size(); ++j)
                    closest = std::min(closest, static_cast<double>(std::hypot(a.x - p.homes[j].x, a.y - p.homes[j].y)));
            }
            CHECK(closest >= town_plan::kPlotWidth - 0.1);
            CHECK(dry >= town_plan::kPlotDry - 0.1);
            CHECK(middle > town_plan::kSquare);
            CHECK(far_street < 16.0);
            // Room for its granaries, pens and workshops, and for a few large works.
            CHECK(p.yards.size() >= 12);
            CHECK(p.compounds.size() >= 6);
        }
}

TEST_CASE("houses close round the square, and all but one of the large works stand clear of it") {
    for (int which = 0; which < 3; ++which)
        for (int id = 0; id < 6; ++id) {
            const MadeGround g = which == 0 ? riverside() : which == 1 ? hillside() : MadeGround{};
            const TownPlan p = plan_town(which == 0 ? river_site(id) : inland_site(id), g, 700);
            int facing = 0, near_works = 0;
            for (const TownPlot &h : p.homes) {
                if (!h.on_square) continue;
                // Its door looks onto the square.
                facing += std::cos(h.face) * -h.x + std::sin(h.face) * -h.y > 0.9 * std::hypot(h.x, h.y);
            }
            for (const TownPlot &c : p.compounds) near_works += std::hypot(c.x, c.y) < 100.0;
            CHECK(facing >= 6);
            CHECK(near_works <= 1);
        }
}

TEST_CASE("a river town follows its bank and has a way down to the water; an inland one needs none") {
    const TownPlan river = plan_town(river_site(9), riverside(), 400);
    CHECK(river.has_landing);
    CHECK(std::fabs(bend(river.landing_x) - river.landing_y) < 40.0);
    double along = 0.0, away = 0.0;
    for (const TownPlot &h : river.homes) {
        along += h.x * h.x;
        away += h.y * h.y;
    }
    CHECK(along > 1.5 * away);  // longer than it is deep
    const TownPlan inland = plan_town(inland_site(9), MadeGround{}, 400);
    CHECK_FALSE(inland.has_landing);
    // The same place asked again is the same place; another is not.
    const TownPlan again = plan_town(inland_site(9), MadeGround{}, 400);
    CHECK(same(again.homes[399], inland.homes[399]));
    const TownPlan other = plan_town(inland_site(10), MadeGround{}, 400);
    CHECK_FALSE(same(other.homes[20], inland.homes[20]));
}

TEST_CASE("no ground, no plots: a site hemmed in keeps what fits") {
    MadeGround islet;
    islet.water = [](double x, double y) { return 70.0 - std::hypot(x, y); };
    const TownPlan p = plan_town(TownSite{7, 1, Waterfront::Shore, 1.0, 0.0}, islet, 500);
    CHECK(p.homes.size() < 60);
    for (const TownPlot &h : p.homes) CHECK(std::hypot(h.x, h.y) < 58.0);
    MadeGround cliff;
    cliff.height = [](double x, double) { return 300.0 + 0.8 * x; };
    CHECK(plan_town(inland_site(1), cliff, 100).homes.empty());
}

TEST_CASE("homes for the people, and the people of a district between its places") {
    CHECK(home_plots(0.0) == 0);
    CHECK(home_plots(30.0) == 5);
    CHECK(home_plots(600.0) == 100);
    int before = 0;
    for (double p = 10.0; p < 3e5; p *= 1.3) {
        const int n = home_plots(p);
        CHECK(n >= before);
        before = n;
        // Everyone sleeps somewhere, once.
        double all = main_place_people(p);
        const int k = outlying_places(p);
        for (int i = 0; i < k; ++i) {
            CHECK(outlying_people(p, k, i) > 0.0);
            if (i > 0) CHECK(outlying_people(p, k, i) < outlying_people(p, k, i - 1));
            all += outlying_people(p, k, i);
        }
        if (k > 0) CHECK(all == doctest::Approx(p));
        CHECK(main_place_people(p * 1.05) > main_place_people(p));
    }
    CHECK(outlying_places(120.0) == 0);
    CHECK(outlying_places(1e5) == outlying::kMost);
}

// SOCIETAS_PLAN: a folder for the plans as text (kind x y face age), to look at.
TEST_CASE("town plan drawings (diagnostic)" * doctest::skip()) {
    const char *dir = std::getenv("SOCIETAS_PLAN");
    REQUIRE(dir);
    for (int which = 0; which < 3; ++which) {
        const MadeGround g = which == 0 ? riverside() : which == 1 ? hillside() : MadeGround{};
        const auto t0 = std::chrono::steady_clock::now();
        const TownPlan p = plan_town(which == 0 ? river_site(5) : inland_site(5), g, 2000);
        std::printf("plan %d: %zu homes, %zu yards, %zu compounds, %zu streets, %.1f ms\n", which, p.homes.size(), p.yards.size(), p.compounds.size(), p.streets.size(),
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        const std::string path = std::string(dir) + "/plan" + std::to_string(which) + ".txt";
        FILE *f = std::fopen(path.c_str(), "w");
        REQUIRE(f);
        for (const TownPlot &h : p.homes) std::fprintf(f, "h%d %f %f %f %f\n", static_cast<int>(h.kind), h.x, h.y, h.face, h.age);
        for (const TownPlot &h : p.yards) std::fprintf(f, "y %f %f %f %f\n", h.x, h.y, h.face, h.age);
        for (const TownPlot &h : p.compounds) std::fprintf(f, "c %f %f %f %f\n", h.x, h.y, h.face, h.age);
        for (const TownStreet &s : p.streets)
            for (size_t i = 0; i + 1 < s.nodes.size(); ++i)
                std::fprintf(f, "s%d %f %f %f %f %f\n", s.rank, s.nodes[i].x, s.nodes[i].y, s.nodes[i + 1].x, s.nodes[i + 1].y, s.nodes[i + 1].age);
        std::fclose(f);
    }
}
