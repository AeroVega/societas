// The drawn water's edge: coasts, river courses and deltas (coast.h, river_course.h, DrawnLand).
#include <algorithm>
#include <cmath>

#include "doctest/doctest.h"
#include "societas/sim/coast.h"
#include "societas/sim/fine_relief.h"
#include "societas/sim/region.h"
#include "societas/sim/river_course.h"

using namespace societas;

namespace {

constexpr double kR = 6371.0;

// Land where `high` says so, sea elsewhere.
struct World {
    std::shared_ptr<const HexGrid> grid = HexGrid::get(6);
    std::vector<float> elevation;
    explicit World(float land_m) {
        for (int c = 0; c < grid->cell_count(); ++c) {
            const Vec3 d = grid->center(c);
            const double shape = std::sin(7.0 * d.x) + std::cos(5.0 * d.y + 1.0) + std::sin(6.0 * d.z);
            elevation.push_back(shape > 0.4 ? land_m * static_cast<float>(0.5 + 0.4 * shape) : -2500.0f);
        }
    }
};

double reach(const std::vector<courses::Point> &line) {
    double most = 0.0;
    for (const auto &p : line) most = std::max(most, std::abs(p.y));
    return most;
}

}  // namespace

TEST_CASE("the drawn coast bends, but every cell keeps its kind at its middle") {
    const World w(300.0f);
    const DrawnLand land(*w.grid, w.elevation, 11, kR, 0.0);
    for (int c = 0; c < w.grid->cell_count(); c += 3) {
        INFO("cell " << c);
        CHECK(land.wet(w.grid->center(c)) == (w.elevation[c] <= 0.0f));
        CHECK((land.standing_m(w.grid->center(c)) > 0.0) == (w.elevation[c] > 0.0f));
    }
}

TEST_CASE("low land comes down to the sea without a step, and the sea floor shelves away from it") {
    const World w(20.0f);  // too low for cliffs
    const DrawnLand land(*w.grid, w.elevation, 11, kR, 0.0);
    int shores = 0;
    for (int c = 0; c < w.grid->cell_count() && shores < 60; ++c)
        for (int e = w.grid->neighbor_begin(c); e < w.grid->neighbor_end(c); ++e) {
            const int k = w.grid->neighbor(e);
            if (w.elevation[c] <= 0.0f || w.elevation[k] > 0.0f) continue;
            const Vec3 a = w.grid->center(c), b = w.grid->center(k);
            const double km = angle_between(a, b) * kR;
            double dry = 0.0, wet = 1.0;
            for (int i = 0; i < 24; ++i) {
                const double mid = 0.5 * (dry + wet);
                (land.wet(normalize(a * (1.0 - mid) + b * mid)) ? wet : dry) = mid;
            }
            auto height = [&](double off_m) {
                const double t = dry - off_m / 1000.0 / km;
                return land.standing_m(normalize(a * (1.0 - t) + b * t));
            };
            double last = height(0.0), steepest = 0.0;
            for (double m = 10.0; m <= 300.0; m += 10.0) {
                const double h = height(m);
                steepest = std::max(steepest, std::abs(h - last));
                last = h;
            }
            CHECK(steepest < 1.5);  // metres in ten metres
            CHECK(std::abs(height(1.0)) < 0.5);
            CHECK(height(-15.0) < 0.0);
            ++shores;
            break;
        }
    CHECK(shores == 60);
}

TEST_CASE("ground shaped finer than a cell is drawn as it was shaped, and joins the land's own coast without a step") {
    const World w(300.0f);
    std::vector<float> elevation = w.elevation;
    FineRelief fine;
    // An island off the shore, and a strait cut through the land, each a few kilometres wide.
    Vec3 island{}, strait{};
    for (int c = 0; c < w.grid->cell_count(); ++c) {
        int same = 0, sides = 0;
        for (int e = w.grid->neighbor_begin(c); e < w.grid->neighbor_end(c); ++e, ++sides)
            same += (w.elevation[w.grid->neighbor(e)] > 0.0f) == (w.elevation[c] > 0.0f);
        if (same == sides) continue;  // cells on the shore, where the coast is bent
        (w.elevation[c] > 0.0f ? strait : island) = w.grid->center(c);
    }
    const ReliefLimits limits = relief_limits(kR);
    auto raise = [&](const Vec3 &at, double to_m) {
        apply_relief(*w.grid, kR, elevation, fine, at, 30.0, [&](const Vec3 &d, double ground) {
            const double km = angle_between(d, at) * kR, t = std::clamp((14.0 - km) / 8.0, 0.0, 1.0);
            return ReliefChange{(to_m - ground) * t * t * (3.0 - 2.0 * t), 0.0, 0.0};
        }, limits);
    };
    raise(island, 400.0);
    raise(strait, -300.0);
    REQUIRE_FALSE(fine.empty());

    const DrawnLand land(*w.grid, elevation, 11, kR, 0.0, {}, nullptr, &fine);
    const DrawnLand plain(*w.grid, elevation, 11, kR, 0.0);
    CHECK_FALSE(land.wet(island));
    CHECK(land.standing_m(island) > 100.0);  // (raised to 400 m; the land's own streams cut into it)
    CHECK(land.wet(strait));
    CHECK(land.standing_m(strait) < -100.0);
    for (const Vec3 &at : {island, strait}) {
        const Vec3 east = normalize(cross(Vec3{0, 0, 1}, at)), north = cross(at, east);
        for (int k = 0; k < 8; ++k) {
            const Vec3 along = east * std::cos(k * 0.785) + north * std::sin(k * 0.785);
            double last = land.standing_m(at), steepest = 0.0;
            for (double km = 0.05; km < 90.0; km += 0.05) {
                const Vec3 d = normalize(at + along * (km / kR));
                const double h = land.standing_m(d);
                CHECK(land.wet(d) == (h < 0.0));
                if (km < 60.0) steepest = std::max(steepest, std::abs(h - last));
                last = h;
                double shaped, rough;
                if (!fine.at(d, shaped, rough)) CHECK(h == plain.standing_m(d));
            }
            INFO("way " << k);
            CHECK(steepest < 60.0);  // metres in fifty: a cliff at most, never a tear
        }
    }
}

TEST_CASE("a coarse tile paints the waterline where the shore is, and leaves the ground as it stands") {
    const World w(900.0f);
    const DrawnLand land(*w.grid, w.elevation, 11, kR, 0.0);
    constexpr int kSide = 33;
    int edges = 0;
    double off = 0.0;
    for (int ty = 0; ty < 8; ++ty)
        for (int tx = 0; tx < 8; ++tx) {
            const TerrainTile tile = build_terrain_tile(*w.grid, w.elevation, {}, 11, kR, 0.0, 1.0, {0, 3, tx, ty}, kSide);
            for (int j = 0; j < kSide; ++j)
                for (int i = 0; i + 1 < kSide; ++i) {
                    const size_t a = static_cast<size_t>(j * kSide + i), b = a + 1;
                    const double ha = tile.height_m[a], hb = tile.height_m[b];
                    REQUIRE((ha < 0.0) == land.wet(tile.dirs[a]));
                    if (ha > 0.0 && !tile.surface_m.empty())
                        CHECK(tile.surface_m[a] == doctest::Approx(land.standing_m(tile.dirs[a])).epsilon(1e-4));
                    if ((ha < 0.0) == (hb < 0.0)) continue;
                    // Painted low, or the whole of a small island would be coloured as crag.
                    CHECK(std::max(ha, hb) < 100.0);
                    double from = 0.0, to = 1.0;
                    for (int k = 0; k < 12; ++k) {
                        const double mid = 0.5 * (from + to);
                        (land.wet(normalize(tile.dirs[a] * (1.0 - mid) + tile.dirs[b] * mid)) == (ha < 0.0) ? from : to) = mid;
                    }
                    off += std::abs(ha / (ha - hb) - from);
                    ++edges;
                }
        }
    REQUIRE(edges > 200);
    // Of an edge's length. The shore bends within an edge this long (about 40 km), so it is never 0; with a bed
    // that only follows the height of the land beside it, it was 0.18, and the coast was drawn in steps.
    CHECK(off / edges < 0.16);
    MESSAGE("mean way between the painted and the true waterline: ", off / edges, " of an edge, over ", edges);
}

TEST_CASE("high ground meets the sea in cliffs in some places and beaches in others") {
    const World w(700.0f);
    const GradientNoise noise = terrain_noise(11);
    const double cell_km = cell_spacing_km(*w.grid, kR);
    int cliffs = 0, beaches = 0;
    for (int c = 0; c < w.grid->cell_count(); ++c)
        for (int e = w.grid->neighbor_begin(c); e < w.grid->neighbor_end(c); ++e) {
            const int k = w.grid->neighbor(e);
            if (w.elevation[c] <= 0.0f || w.elevation[k] > 0.0f) continue;
            const Vec3 d = normalize(w.grid->center(c) + w.grid->center(k));
            const CoastShore shore = coast_shore(w.elevation, 0.0, noise, kR, cell_km, d, shore_cells(*w.grid, noise, kR, cell_km, d));
            const double high = cliff_height_m(shore, noise, kR, d);
            CHECK(high >= 0.0);
            CHECK(high < 60.0);
            if (std::abs(shore.shore_km) < 3.0) ++(high > 8.0 ? cliffs : beaches);
        }
    CHECK(cliffs > 20);
    CHECK(beaches > 20);
}

TEST_CASE("a river's course joins its ends and winds as its slope and ground let it") {
    const courses::Point a{0.0, 0.0}, b{55.0, 0.0}, east{1.0, 0.0};
    const double half = 0.15;
    const double slow = courses::turning(0.05, half, 0.0), quick = courses::turning(12.0, half, 0.0), rock = courses::turning(0.05, half, 1.0);
    CHECK(slow > rock);
    CHECK(rock > quick);
    double lazy = 0.0, steep = 0.0;
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        INFO("seed " << seed);
        const auto line = courses::course(a, b, east, east, half, slow, seed);
        CHECK(line.front().x == a.x);
        CHECK(line.back().x == b.x);
        CHECK(line.back().y == b.y);
        CHECK(reach(line) < 12.0);  // it stays in its valley
        lazy += courses::sinuosity(line) / 12.0;
        steep += courses::sinuosity(courses::course(a, b, east, east, half, quick, seed)) / 12.0;
        const auto again = courses::course(a, b, east, east, half, slow, seed);
        REQUIRE(again.size() == line.size());
        CHECK(again[line.size() / 2].y == line[line.size() / 2].y);
    }
    CHECK(lazy > 1.5);  // a meandering river, by the usual measure
    CHECK(steep < 1.2);
    CHECK(steep >= 1.0);
}

TEST_CASE("a river's course never crosses itself, however its ends are bent") {
    auto side = [](const courses::Point &p, const courses::Point &q, const courses::Point &r) {
        return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x);
    };
    const courses::Point a{0.0, 0.0};
    int crossings = 0;
    for (uint32_t seed = 0; seed < 300; ++seed) {
        const double half = seed % 2 ? 0.15 : 0.04, in = 0.021 * seed, out = -0.047 * seed, span = 8.0 + seed % 40;
        const auto line = courses::course(a, {span, 0.0}, {std::cos(in), std::sin(in)}, {std::cos(out), std::sin(out)}, half,
                                          courses::turning(0.05, half, 0.0), seed * 7919u + 3u);
        for (size_t i = 0; i + 1 < line.size(); ++i)
            for (size_t j = i + 2; j + 1 < line.size(); ++j)
                crossings += side(line[i], line[i + 1], line[j]) * side(line[i], line[i + 1], line[j + 1]) < 0 &&
                             side(line[j], line[j + 1], line[i]) * side(line[j], line[j + 1], line[i + 1]) < 0;
    }
    CHECK(crossings == 0);
}

TEST_CASE("a delta's arms leave the river, spread toward the sea and open at their mouths") {
    const courses::Point forward{1.0, 0.0};
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        INFO("seed " << seed);
        const auto arms = courses::delta({0.0, 0.0}, forward, 8.0, 0.18, seed);
        CHECK(arms.size() >= 3);
        CHECK(arms.size() <= 7);
        CHECK(arms.front().points.front().x == 0.0);
        for (const auto &arm : arms) {
            REQUIRE(arm.silt_km.size() == arm.points.size());
            CHECK(arm.silt_km.back() == 0.0);
            CHECK(arm.half_out <= arm.half_in);
            CHECK(arm.half_in <= 0.18);
            const auto &tip = arm.points.back();
            CHECK(tip.x > 0.4 * std::hypot(tip.x, tip.y));  // toward the sea, not along the coast
            CHECK(std::hypot(tip.x, tip.y) > 4.5);
            // Each begins on another.
            bool joined = arm.points.front().x == 0.0;
            for (const auto &other : arms)
                for (const auto &p : other.points)
                    joined = joined || (&other != &arm && std::hypot(p.x - arm.points.front().x, p.y - arm.points.front().y) < 1e-9);
            CHECK(joined);
        }
    }
}

TEST_CASE("a delta's arms bend like rivers, with no corners in them") {
    for (const double half : {0.018, 0.03, 0.06, 0.18}) {
        for (uint32_t seed = 1; seed <= 20; ++seed) {
            INFO("half width " << half << " km, seed " << seed);
            const auto arms = courses::delta({0.0, 0.0}, {1.0, 0.0}, 2.0 + 34.0 * half, half, seed);
            double sharpest = 1.0;
            size_t points = 0;
            for (const auto &arm : arms) {
                points += arm.points.size();
                CHECK(arm.out.size() == arm.points.size());
                for (size_t k = 1; k + 1 < arm.points.size(); ++k) {
                    const auto &p = arm.points[k - 1], &q = arm.points[k], &r = arm.points[k + 1];
                    CHECK(arm.out[k + 1] >= arm.out[k]);
                    sharpest = std::min(sharpest, ((q.x - p.x) * (r.x - q.x) + (q.y - p.y) * (r.y - q.y)) /
                                                      (std::hypot(q.x - p.x, q.y - p.y) * std::hypot(r.x - q.x, r.y - q.y)));
                }
            }
            CHECK(std::acos(sharpest) < 0.45);
            CHECK(points < 120 * arms.size());
        }
    }
}

TEST_CASE("the silt at the head of a delta lies along its river, with no cliff round it") {
    // A river 60 m up as it comes to the land it has built: that land once lay at the sea's own height all the
    // way to its head, and its round edge cut a cliff across the river.
    const World w(60.0f);
    int inland = -1;
    for (int c = 0; c < w.grid->cell_count() && inland < 0; ++c) {
        bool dry = w.elevation[c] > 0.0f;
        for (int j = w.grid->neighbor_begin(c); j < w.grid->neighbor_end(c); ++j) dry = dry && w.elevation[w.grid->neighbor(j)] > 0.0f;
        if (dry) inland = c;
    }
    REQUIRE(inland >= 0);
    const Vec3 up = w.grid->center(inland);
    const Vec3 east = normalize(cross(std::abs(up.y) < 0.9 ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, up)), north = cross(up, east);
    const double half = 0.3;
    const DrawnLand land(*w.grid, w.elevation, 11, kR, 0.0, [&](const Vec3 &d) {
        const double x = dot(d, east) * kR, y = dot(d, north) * kR;
        ChannelSample out;
        out.half_km = half;
        out.bank_km = std::abs(y) - half;
        out.bed_m = 55.0 - 1.5 * x;
        out.silt_km = 2.3 * std::clamp(1.0 + x / 1.5, 0.0, 1.0);
        out.built_km = out.silt_km - out.bank_km;
        return out;
    });
    for (const double y : {0.0, 0.5, 1.2}) {
        INFO(y << " km from the middle of the river");
        double before = 0.0;
        for (double x = -4.0; x <= 4.0; x += 0.02) {
            const double here = land.standing_m(normalize(up + (east * x + north * y) * (1.0 / kR)));
            CHECK(here > 0.6 * (55.0 - 1.5 * x));
            if (x > -4.0) CHECK(std::abs(here - before) < 2.5);
            before = here;
        }
    }
}

TEST_CASE("A river's course goes round water that is not its own") {
    const std::vector<courses::Point> straight{{0.0, 0.0}, {10.0, 0.0}, {20.0, 0.0}, {30.0, 0.0}};
    const auto pond = [](double x, double y, double radius) {
        return [=](const courses::Point &p) { return radius - std::hypot(p.x - x, p.y - y); };
    };
    const auto wet_km = [](const std::vector<courses::Point> &line, const auto &shore) {
        double most = -1e9;
        for (const courses::Point &p : line) most = std::max(most, shore(p));
        return most;
    };
    SUBCASE("to the nearer side, and ends where it did") {
        const auto shore = pond(15.0, 1.0, 2.5);
        const auto line = courses::around_water(straight, 0.0, 30.0, 0.2, shore);
        CHECK(wet_km(line, shore) <= -0.2);
        CHECK(line.front().y == 0.0);
        CHECK(line.back().x == 30.0);
        CHECK(line.back().y == 0.0);
        for (const courses::Point &p : line) CHECK(p.y <= 1e-9);  // the pond lies to the other side
        for (size_t i = 1; i < line.size(); ++i) CHECK(std::hypot(line[i].x - line[i - 1].x, line[i].y - line[i - 1].y) < 1.0);
    }
    SUBCASE("dry already, or wet only where it may be, it is left alone") {
        CHECK(courses::around_water(straight, 0.0, 30.0, 0.2, pond(15.0, 9.0, 2.5)).size() == straight.size());
        CHECK(courses::around_water(straight, 0.0, 25.0, 0.2, pond(30.0, 0.0, 2.5)).size() == straight.size());
    }
    SUBCASE("with no way round in reach it goes on as it did") {
        const auto line = courses::around_water(straight, 0.0, 30.0, 0.2, pond(15.0, 0.0, 14.0));
        CHECK(line.size() == straight.size());
    }
}

TEST_CASE("The floor of a river's channel never rises on its way past a waterfall") {
    const World w(300.0f);
    int inland = -1;
    for (int c = 0; c < w.grid->cell_count() && inland < 0; ++c) {
        bool dry = w.elevation[c] > 0.0f;
        for (int j = w.grid->neighbor_begin(c); j < w.grid->neighbor_end(c); ++j) dry = dry && w.elevation[w.grid->neighbor(j)] > 0.0f;
        if (dry) inland = c;
    }
    REQUIRE(inland >= 0);
    const Vec3 up = w.grid->center(inland);
    const Vec3 east = normalize(cross(std::abs(up.y) < 0.9 ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, up)), north = cross(up, east);
    constexpr double kDrop = 60.0;
    const DrawnLand land(*w.grid, w.elevation, 11, kR, 0.0, [&](const Vec3 &d) {
        const double x = dot(d, east) * kR, y = dot(d, north) * kR;
        ChannelSample out;
        out.half_km = 0.1;
        out.bank_km = std::abs(y) - out.half_km;
        out.bed_m = 150.0 - 2.0 * x - (x >= 3.0 ? kDrop : 0.0);
        if (std::abs(x) < 3.0) {
            out.fall_m = kDrop;
            out.fall_km = x;
        }
        return out;
    });
    const auto floor = [&](double x) { return land.at(normalize(up + east * (x / kR))).height_m; };
    double before = floor(-5.0);
    for (double x = -4.98; x <= 5.0; x += 0.02) {
        const double here = floor(x);
        INFO(x << " km past the lip");
        CHECK(here <= before + 0.01);
        before = here;
    }
    CHECK(floor(-0.5) - floor(0.5) > 0.7 * kDrop);
}
