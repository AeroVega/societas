// The shaped ground: craters, volcanoes, valleys and the sculpting hand, on the
// cells and on the fine relief below them.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/landforms.h"
#include "societas/sim/region.h"
#include "societas/util/noise.h"
#include "societas/util/parallel.h"

using namespace societas;

namespace {

constexpr double kR = 6371.0;

struct Land {
    std::shared_ptr<const HexGrid> grid;
    std::vector<float> z;
    FineRelief fine;
    ReliefLimits limits = relief_limits(kR);
    explicit Land(int level = 7, float height = 500.0f) : grid(HexGrid::get(level)), z(grid->cell_count(), height) {}
    double at(const Vec3 &d) const { return globe_height_m(*grid, z, d, &fine); }
};

Vec3 dir(double lat, double lon) {
    const double a = lat * kDegToRad, b = lon * kDegToRad;
    return {std::cos(a) * std::cos(b), std::cos(a) * std::sin(b), std::sin(a)};
}
Vec3 away(const Vec3 &c, double km, double turn) {
    const Vec3 e = east_at(c), n = cross(c, e);
    return normalize(c * std::cos(km / kR) + (e * std::cos(turn) + n * std::sin(turn)) * std::sin(km / kR));
}

// A shaded picture of the ground round a place, `span` km across.
void picture(const Land &land, const Vec3 &c, double span, const std::string &path, int n = 420) {
    const Vec3 e = east_at(c), no = cross(c, e);
    std::vector<double> h((n + 1) * (n + 1));
    for (int j = 0; j <= n; ++j)
        for (int i = 0; i <= n; ++i) {
            const double x = (i / double(n) - 0.5) * span, y = (0.5 - j / double(n)) * span;
            h[j * (n + 1) + i] = region_height_m(*land.grid, land.z, 7, kR, normalize(c + (e * x + no * y) / kR), 0.0, &land.fine);
        }
    std::FILE *f = std::fopen(path.c_str(), "wb");
    REQUIRE(f);
    std::fprintf(f, "P5\n%d %d\n255\n", n, n);
    const double k = 12.0 / (1000.0 * span / n);
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const double a = (h[j * (n + 1) + i + 1] - h[j * (n + 1) + i]) * k, b = (h[(j + 1) * (n + 1) + i] - h[j * (n + 1) + i]) * k;
            const double s = (a * 0.6 + b * 0.6 + 0.75) / std::sqrt(1 + a * a + b * b);
            std::fputc(static_cast<int>(std::clamp(40 + 215 * s, 0.0, 255.0)), f);
        }
    std::fclose(f);
}

}  // namespace

TEST_CASE("fine relief: the drawn ground is the cells and the detail together, and the cells hold the mean") {
    Land land;
    const Vec3 c = dir(20.0, 44.9);  // over the edge between two cube faces
    const ReliefFunction hill = [&](const Vec3 &d, double) {
        const double km = angle_between(d, c) * kR;
        return ReliefChange{km < 40.0 ? 800.0 * 0.5 * (1.0 + std::cos(kPi * km / 40.0)) : 0.0, 0.0, 0.0};
    };
    const ReliefEdit e = apply_relief(*land.grid, kR, land.z, land.fine, c, 40.0, hill, land.limits);
    CHECK(e.changed() > 0);
    CHECK_FALSE(land.fine.empty());
    // The ground everywhere is the function asked for, to a few metres.
    double worst = 0.0;
    for (double km = 0.0; km < 90.0; km += 3.0)
        for (int k = 0; k < 24; ++k) {
            const Vec3 d = away(c, km, kTwoPi * k / 24.0);
            worst = std::max(worst, std::fabs(land.at(d) - 500.0 - hill(d, 0.0).add_m));
        }
    MESSAGE("worst difference from the hill asked for: " << worst << " m, tiles " << land.fine.tile_count());
    CHECK(worst < 12.0);
    // The cells hold its volume: 800 m times the mean of the falloff over the disc.
    double volume = 0.0;
    for (int cell = 0; cell < land.grid->cell_count(); ++cell) volume += (land.z[cell] - 500.0) * land.grid->area(cell);
    const double want = 800.0 * kPi * std::pow(40.0 / kR, 2.0) * (0.5 - 2.0 / (kPi * kPi));
    CHECK(volume == doctest::Approx(want).epsilon(0.08));

    // Saved and read back exactly; a damaged block is refused.
    ByteWriter w;
    land.fine.save(w);
    FineRelief back;
    ByteReader r(w.bytes().data(), w.bytes().size());
    REQUIRE(back.load(r));
    CHECK(back.serial() == land.fine.serial());
    CHECK(back.height_m(c) == land.fine.height_m(c));
    CHECK(FineRelief::changed(back, land.fine).empty());
    ByteReader cut(w.bytes().data(), w.bytes().size() / 2);
    CHECK_FALSE(back.load(cut));
}

TEST_CASE("fine relief: moving a cell's own height leaves the drawn ground where it was") {
    Land land;
    const int c = land.grid->cell_at(dir(-35.0, 100.0));
    std::vector<Vec3> spots;
    std::vector<double> before;
    for (int k = 0; k < 60; ++k) {
        spots.push_back(away(land.grid->center(c), 1.3 * k, 0.7 * k));
        before.push_back(land.at(spots.back()));
    }
    const ReliefEdit e = shift_cells(*land.grid, kR, land.z, land.fine, {{c, -300.0f}}, land.limits);
    CHECK(e.changed() == 1);
    CHECK(land.z[c] == 200.0f);
    for (size_t i = 0; i < spots.size(); ++i) CHECK(std::fabs(land.at(spots[i]) - before[i]) < 9.0);
}

TEST_CASE("impacts: bigger, faster and steeper bodies leave bigger craters") {
    Impactor a;
    const double g = 9.81;
    const ImpactPlan ten = plan_impact(a, kR, g, false);
    MESSAGE("10 km stone: " << ten.crater_km << " km, " << ten.depth_m << " m deep, " << ten.energy_mt << " Mt, " << severity_name(ten.severity));
    CHECK(ten.crater_km > 90.0);   // Chicxulub: a 10 to 15 km body, about 180 km
    CHECK(ten.crater_km < 200.0);
    CHECK(ten.severity == 3);
    CHECK(ten.dust_wm2 < -20.0);
    a.diameter_km = 1.0;
    const ImpactPlan one = plan_impact(a, kR, g, false);
    CHECK(one.crater_km < 0.25 * ten.crater_km);
    CHECK(one.severity <= 1);
    CHECK(one.dust_wm2 > -10.0);
    a.kind = ImpactorKind::Iron;
    CHECK(plan_impact(a, kR, g, false).crater_km > one.crater_km);
    a.kind = ImpactorKind::Ice;
    CHECK(plan_impact(a, kR, g, false).crater_km < one.crater_km);
    a.diameter_km = 200.0;
    CHECK(plan_impact(a, kR, g, false).water_m > 2.0);
    a.angle_deg = 10.0;
    CHECK(plan_impact(a, kR, g, false).stretch > 1.5);
}

TEST_CASE("craters: a raised rim round a floor below the land, and no two alike") {
    Land a, b;
    Impactor body;
    body.diameter_km = 5.0;
    const ImpactPlan plan = plan_impact(body, kR, 9.81, false);
    const Vec3 c = dir(10.0, 10.0);
    make_crater(*a.grid, kR, a.z, a.fine, c, plan, 0.0, 1, a.limits);
    make_crater(*b.grid, kR, b.z, b.fine, c, plan, 0.0, 2, b.limits);
    const double r = 0.5 * plan.crater_km;
    double rim = 0.0, floor = 0.0, rim_lo = 1e9, rim_hi = -1e9, differ = 0.0;
    for (int k = 0; k < 36; ++k) {
        const double t = kTwoPi * k / 36.0;
        double top = -1e9;
        for (double s = 0.85; s < 1.2; s += 0.02) top = std::max(top, a.at(away(c, s * r, t)));
        rim += top / 36.0;
        rim_lo = std::min(rim_lo, top);
        rim_hi = std::max(rim_hi, top);
        floor += a.at(away(c, 0.35 * r, t)) / 36.0;
        differ = std::max(differ, std::fabs(a.at(away(c, r, t)) - b.at(away(c, r, t))));
    }
    MESSAGE("crater " << plan.crater_km << " km: rim " << rim << " (" << rim_lo << " to " << rim_hi << "), floor " << floor);
    CHECK(rim > 500.0 + 0.5 * plan.rim_m);
    CHECK(floor < 500.0 - 0.4 * plan.depth_m);
    CHECK(rim_hi - rim_lo > 0.15 * plan.rim_m);  // a natural rim, not a lathe's
    CHECK(differ > 60.0);
    CHECK(std::fabs(a.at(away(c, 3.2 * r, 1.0)) - 500.0) < 5.0);  // and the land beyond is untouched
}

TEST_CASE("volcanoes: grown in steps or at once, the mountain is the same") {
    for (int form = 0; form <= kLastVolcanoForm; ++form) {
        Land once, steps;
        VolcanoShape v;
        v.form = static_cast<VolcanoForm>(form);
        v.at = dir(-12.0, 60.0);
        v.radius_km = 60.0;
        v.height_m = form == 3 ? 600.0 : 3000.0;
        v.seed = 5 + form;
        grow_volcano(*once.grid, kR, once.z, once.fine, v, 0.0, 1.0, once.limits);
        for (int i = 0; i < 10; ++i) grow_volcano(*steps.grid, kR, steps.z, steps.fine, v, i / 10.0, (i + 1) / 10.0, steps.limits);
        double top = 0.0, worst = 0.0;
        for (double km = 0.0; km < 70.0; km += 2.5)
            for (int k = 0; k < 12; ++k) {
                const Vec3 d = away(v.at, km, kTwoPi * k / 12.0);
                top = std::max(top, once.at(d) - 500.0);
                worst = std::max(worst, std::fabs(once.at(d) - steps.at(d)));
            }
        MESSAGE("form " << form << ": " << top << " m high, steps differ by " << worst);
        CHECK(top > 0.5 * v.height_m);
        CHECK(worst < 0.02 * v.height_m + 8.0);
    }
}

TEST_CASE("paths: a valley falls all the way, a strait is open water and a bridge is land") {
    Land land;
    const GradientNoise bumps(3);
    for (int c = 0; c < land.grid->cell_count(); ++c) land.z[c] = static_cast<float>(700.0 + 500.0 * bumps.fbm(land.grid->center(c) * 40.0, 3));
    PathOrder o;
    o.tool = PathTool::River;
    o.points = {dir(0.0, 0.0), dir(2.0, 3.0), dir(1.0, 7.0)};
    o.half_km = 8.0;
    o.amount_m = 200.0;
    std::vector<std::pair<int32_t, int32_t>> course;  // the river swings to either side of the line drawn, from end to end of it
    shape_path(*land.grid, kR, land.z, land.fine, o, 0.0, land.limits, &course);
    REQUIRE(course.size() > 10);
    std::vector<int32_t> cells{course.front().first};
    for (const auto &[from, to] : course) {
        CHECK(from == cells.back());
        cells.push_back(to);
    }
    const std::vector<int32_t> drawn = path_cells(*land.grid, o.points);
    CHECK(std::min(cells.front(), cells.back()) == std::min(drawn.front(), drawn.back()));
    CHECK(std::max(cells.front(), cells.back()) == std::max(drawn.front(), drawn.back()));
    for (size_t i = 1; i < cells.size(); ++i) CHECK(land.z[cells[i]] < land.z[cells[i - 1]]);
    // And each cell's lowest way out is the next cell along.
    for (size_t i = 0; i + 1 < cells.size(); ++i) {
        const HexGrid &g = *land.grid;
        int low = -1;
        for (int e = g.neighbor_begin(cells[i]); e < g.neighbor_end(cells[i]); ++e)
            if (low < 0 || land.z[g.neighbor(e)] < land.z[low]) low = g.neighbor(e);
        CHECK(low == cells[i + 1]);
    }
    o.tool = PathTool::Strait;
    o.points = {dir(20.0, 0.0), dir(20.0, 8.0)};
    o.amount_m = 150.0;
    shape_path(*land.grid, kR, land.z, land.fine, o, 0.0, land.limits);
    for (int32_t c : path_cells(*land.grid, o.points)) CHECK(land.z[c] < -50.0f);
    // Open water all the way along the drawn ground too: somewhere across the channel at every step.
    for (double lon = 0.4; lon < 7.6; lon += 0.4) {
        double low = 1e9;
        for (double lat = 19.85; lat < 20.36; lat += 0.02) low = std::min(low, land.at(dir(lat, lon)));
        CHECK(low < -60.0);
    }
    o.tool = PathTool::LandBridge;
    o.points = {dir(20.0, 2.0), dir(20.0, 6.0)};
    o.amount_m = 80.0;
    shape_path(*land.grid, kR, land.z, land.fine, o, 0.0, land.limits);
    for (int32_t c : path_cells(*land.grid, o.points)) CHECK(land.z[c] > 0.0f);
}

TEST_CASE("sculpting: flat ground is flat at the height asked for, and undo by copy is exact") {
    Land land;
    const GradientNoise bumps(3);
    for (int c = 0; c < land.grid->cell_count(); ++c) land.z[c] = static_cast<float>(700.0 + 500.0 * bumps.fbm(land.grid->center(c) * 40.0, 3));
    const Land before = land;
    SculptDab dab;
    dab.mode = SculptMode::Flatten;
    dab.center = dir(30.0, -70.0);
    dab.radius_km = 45.0;
    dab.strength = 1.0;
    dab.hardness = 1.0;
    dab.level_m = 420.0;
    for (int i = 0; i < 4; ++i) sculpt(*land.grid, kR, land.z, land.fine, dab, land.limits);
    for (int k = 0; k < 40; ++k) {
        const Vec3 d = away(dab.center, 0.7 * k, 1.9 * k);
        CHECK(std::fabs(region_height_m(*land.grid, land.z, 7, kR, d, 0.0, &land.fine) - 420.0) < 25.0);
    }
    dab.mode = SculptMode::Smooth;
    sculpt(*land.grid, kR, land.z, land.fine, dab, land.limits);
    CHECK(land.fine.serial() != before.fine.serial());
    land.fine = before.fine;  // tiles are shared, never changed in place
    land.z = before.z;
    CHECK(land.at(dab.center) == before.at(dab.center));
}

TEST_CASE("landforms never depend on the number of threads") {
    const int was = parallel_threads();
    uint64_t prints[2];
    std::vector<float> z[2];
    for (int i = 0; i < 2; ++i) {
        set_parallel_threads(i ? 7 : 1);
        Land land;
        make_crater(*land.grid, kR, land.z, land.fine, dir(44.0, 45.0), plan_impact(Impactor{}, kR, 9.81, false), 0.4, 9, land.limits);
        prints[i] = land.fine.serial();
        z[i] = land.z;
    }
    set_parallel_threads(was);
    CHECK(prints[0] == prints[1]);
    CHECK(z[0] == z[1]);
}

// Shaded pictures of every landform: SOCIETAS_DUMP=<folder>.
#include <chrono>
TEST_CASE("landforms: dump pictures" * doctest::skip()) {
    const char *folder = std::getenv("SOCIETAS_DUMP");
    REQUIRE(folder);
    const std::string base = std::string(folder) + "/";
    auto timed = [&](const char *name, Land &land, const Vec3 &c, double span, auto &&f) {
        const auto t0 = std::chrono::steady_clock::now();
        const ReliefEdit e = f();
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        MESSAGE(name << ": " << ms << " ms, " << e.changed() << " cells, " << land.fine.tile_count() << " tiles");
        picture(land, c, span, base + name + ".pgm");
    };
    const Vec3 c = dir(12.0, 20.0);
    int seed = 3;
    for (double size : {1.0, 3.0, 8.0, 25.0}) {
        Land land(8);
        Impactor body;
        body.diameter_km = size;
        body.angle_deg = size == 3.0 ? 11.0 : 45.0;
        const ImpactPlan p = plan_impact(body, kR, 9.81, false);
        timed(("crater_" + std::to_string(static_cast<int>(size))).c_str(), land, c, 3.2 * p.crater_km,
              [&] { return make_crater(*land.grid, kR, land.z, land.fine, c, p, 0.5, ++seed, land.limits); });
    }
    for (int form = 0; form <= kLastVolcanoForm; ++form) {
        Land land(8);
        VolcanoShape v;
        v.form = static_cast<VolcanoForm>(form);
        v.at = c;
        v.radius_km = form == 1 ? 35.0 : 90.0;
        v.height_m = form == 3 ? 500.0 : 3500.0;
        v.seed = 11 + form;
        timed(("volcano_" + std::to_string(form)).c_str(), land, c, 2.8 * v.radius_km,
              [&] { return grow_volcano(*land.grid, kR, land.z, land.fine, v, 0.0, 1.0, land.limits); });
    }
    for (int tool = 0; tool <= kLastPathTool; ++tool) {
        Land land(8);
        const GradientNoise bumps(3);
        for (int k = 0; k < land.grid->cell_count(); ++k)
            land.z[k] = static_cast<float>((tool == 4 ? -300.0 : 600.0) + 500.0 * bumps.fbm(land.grid->center(k) * 25.0, 3));
        PathOrder o;
        o.tool = static_cast<PathTool>(tool);
        o.points = {dir(10.5, 18.0), dir(12.5, 19.5), dir(11.8, 21.0), dir(13.5, 22.5)};
        o.half_km = tool == 2 ? 7.0 : 18.0;
        o.amount_m = tool == 1 ? 2200.0 : tool >= 3 ? 150.0 : 500.0;
        timed(("path_" + std::to_string(tool)).c_str(), land, c, 700.0,
              [&] { return shape_path(*land.grid, kR, land.z, land.fine, o, 0.0, land.limits); });
    }
    for (int tool = 0; tool <= kLastAreaTool; ++tool) {
        Land land(8);
        const GradientNoise bumps(3);
        for (int k = 0; k < land.grid->cell_count(); ++k) {
            const Vec3 p = land.grid->center(k);
            land.z[k] = static_cast<float>(tool == 2 ? 3000.0 * (p.y - c.y) * 3.0 : (tool == 3 ? 1500.0 : 600.0) + 900.0 * bumps.fbm(p * 25.0, 3));
        }
        AreaOrder o;
        o.tool = static_cast<AreaTool>(tool);
        o.center = c;
        o.radius_km = 110.0;
        o.amount_m = tool == 1 ? 1200.0 : 800.0;
        timed(("area_" + std::to_string(tool)).c_str(), land, c, 420.0,
              [&] { return shape_area(*land.grid, kR, land.z, land.fine, o, 0.0, land.limits); });
    }
    Land land(8);
    SculptDab dab;
    dab.center = c;
    for (double r : {20.0, 80.0, 150.0, 600.0}) {
        dab.radius_km = r;
        for (int m = 0; m <= kLastSculptMode; ++m) {
            dab.mode = static_cast<SculptMode>(m);
            dab.strength = m == 2 || m == 4 ? 0.5 : 250.0;
            const auto t0 = std::chrono::steady_clock::now();
            sculpt(*land.grid, kR, land.z, land.fine, dab, land.limits);
            MESSAGE("dab r " << r << " mode " << m << ": " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() << " ms");
        }
    }
}

TEST_CASE("sculpting: raised land has a coast of its own, and piles into peaks rather than a table") {
    Land land(7, -4000.0f);
    const Vec3 c = dir(12.0, 20.0);
    SculptDab dab;
    dab.mode = SculptMode::Raise;
    dab.center = c;
    dab.radius_km = 700.0;
    dab.strength = 1500.0;
    dab.hardness = 0.4;
    for (int i = 0; i < 5; ++i) sculpt(*land.grid, kR, land.z, land.fine, dab, land.limits);
    // Where the shore lies, all round: an outline drawn by the brush alone would be a circle.
    double nearest = 1e9, farthest = 0.0;
    for (int k = 0; k < 72; ++k) {
        double km = 0.0;
        while (km < 700.0 && land.at(away(c, km, kTwoPi * k / 72.0)) > 0.0) km += 5.0;
        nearest = std::min(nearest, km);
        farthest = std::max(farthest, km);
    }
    MESSAGE("shore from " << nearest << " to " << farthest << " km out");
    CHECK(nearest > 150.0);
    CHECK(farthest <= 700.0);
    CHECK(farthest - nearest > 60.0);
    // Pressed on and on, it nears gravity's limit without going flat against it.
    for (int i = 0; i < 30; ++i) sculpt(*land.grid, kR, land.z, land.fine, dab, land.limits);
    double low = 1e9, high = -1e9;
    for (double km = 0.0; km < 250.0; km += 25.0)
        for (int k = 0; k < 12; ++k) {
            const double h = land.at(away(c, km, kTwoPi * k / 12.0));
            low = std::min(low, h);
            high = std::max(high, h);
        }
    MESSAGE("the heart of it stands from " << low << " to " << high << " m, the limit " << land.limits.max_height_m);
    CHECK(high < land.limits.max_height_m);
    CHECK(high - low > 500.0);
}
