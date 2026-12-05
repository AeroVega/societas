#include <algorithm>
#include <cmath>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>

#include "doctest/doctest.h"
#include "societas/grid/grid_mapping.h"
#include "societas/terrain/brush.h"
#include "societas/terrain/terrain.h"

using namespace societas;

namespace {
std::vector<uint8_t> read_file(const std::string &path) {
    std::ifstream f(path, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}
double weighted_volume(const HexGrid &g, const std::vector<float> &a, const std::vector<float> &b, double radius_km) {
    double v = 0.0;
    for (int c = 0; c < g.cell_count(); ++c) v += (a[c] - b[c]) * g.area(c) * radius_km * radius_km;
    return v;
}
}  // namespace

TEST_CASE("blank slate is uniform") {
    std::vector<float> e;
    generate_blank(*HexGrid::get(4), e);
    for (float v : e) CHECK(v == kBlankElevationM);
}

TEST_CASE("seeded generation is deterministic and depends on the seed") {
    const auto g = HexGrid::get(5);
    std::vector<float> a, b, c;
    generate_seeded(*g, 1234, a);
    generate_seeded(*g, 1234, b);
    generate_seeded(*g, 1235, c);
    CHECK(a == b);
    CHECK(a != c);
}

TEST_CASE("seeded planets have about 30% land and plausible relief") {
    for (uint64_t seed : {1ull, 2ull, 99ull}) {
        const auto g = HexGrid::get(6);
        std::vector<float> e;
        generate_seeded(*g, seed, e);
        const double land = land_fraction(*g, e, 0.0);
        CHECK(land == doctest::Approx(0.30).epsilon(0.1));
        float lo = 1e9f, hi = -1e9f;
        for (float v : e) { lo = std::min(lo, v); hi = std::max(hi, v); }
        CHECK(lo < -3000.0f);
        CHECK(hi > 2500.0f);
        CHECK(hi < 9000.0f);
    }
}

TEST_CASE("the same seed looks the same at every level") {
    const auto coarse = HexGrid::get(5);
    const auto fine = HexGrid::get(7);
    std::vector<float> ec, ef;
    generate_seeded(*coarse, 77, ec);
    generate_seeded(*fine, 77, ef);
    CHECK(land_fraction(*coarse, ec, 0.0) == doctest::Approx(land_fraction(*fine, ef, 0.0)).epsilon(0.03));
    // Averaging the fine field over each coarse cell lands close to the coarse field.
    GridMapping map(fine, coarse);
    std::vector<float> restricted(coarse->cell_count());
    map.restrict_mean(ef.data(), restricted.data());
    int agree = 0;
    double sxy = 0, sxx = 0, syy = 0, mx = 0, my = 0;
    const int n = coarse->cell_count();
    for (int c = 0; c < n; ++c) { mx += ec[c]; my += restricted[c]; }
    mx /= n; my /= n;
    for (int c = 0; c < n; ++c) {
        agree += (ec[c] > 0) == (restricted[c] > 0);
        sxy += (ec[c] - mx) * (restricted[c] - my);
        sxx += (ec[c] - mx) * (ec[c] - mx);
        syy += (restricted[c] - my) * (restricted[c] - my);
    }
    CHECK(static_cast<double>(agree) / n > 0.95);
    CHECK(sxy / std::sqrt(sxx * syy) > 0.95);
}

TEST_CASE("brush size in km is resolution-independent") {
    const double radius_km = 6371.0;
    BrushStroke s;
    s.kind = BrushKind::Raise;
    s.center = normalize(Vec3{0.3, -0.5, 0.8});
    s.radius_km = 900.0;
    s.strength = 1000.0;
    double volumes[2];
    int i = 0;
    for (int level : {5, 7}) {
        const auto g = HexGrid::get(level);
        std::vector<float> e(g->cell_count(), 0.0f), before = e;
        apply_brush(*g, radius_km, e, s);
        volumes[i++] = weighted_volume(*g, e, before, radius_km);
        // Nothing outside the radius changes, the center rises by the strength.
        const BrushFootprint fp = brush_footprint(*g, radius_km, s.center, s.radius_km);
        for (double d : fp.distance_km) CHECK(d <= s.radius_km + 1e-6);
        int changed = 0;
        for (int c = 0; c < g->cell_count(); ++c) changed += e[c] != 0.0f;
        CHECK(changed <= static_cast<int>(fp.cells.size()));
        CHECK(e[g->cell_at(s.center)] > 0.9f * s.strength);
    }
    // The volume of a cosine bump of radius r and height h is (1/2 - 2/pi^2) pi r^2 h.
    const double expected = (0.5 - 2.0 / (kPi * kPi)) * kPi * s.radius_km * s.radius_km * s.strength;
    CHECK(volumes[0] == doctest::Approx(expected).epsilon(0.08));
    CHECK(volumes[1] == doctest::Approx(volumes[0]).epsilon(0.05));
}

TEST_CASE("lower undoes raise and smooth flattens a spike") {
    const auto g = HexGrid::get(6);
    std::vector<float> e(g->cell_count(), 100.0f);
    const std::vector<float> start = e;
    BrushStroke s;
    s.center = Vec3{1, 0, 0};
    s.radius_km = 500.0;
    s.strength = 800.0;
    apply_brush(*g, 6371.0, e, s);
    s.kind = BrushKind::Lower;
    apply_brush(*g, 6371.0, e, s);
    for (int c = 0; c < g->cell_count(); ++c) CHECK(e[c] == doctest::Approx(start[c]).epsilon(1e-5));

    const int spike = g->cell_at(Vec3{1, 0, 0});
    e[spike] = 5000.0f;
    s.kind = BrushKind::Smooth;
    s.radius_km = 600.0;
    s.strength = 1.0;
    apply_brush(*g, 6371.0, e, s);
    CHECK(e[spike] < 1500.0f);
    CHECK(e[spike] > 100.0f);
}

TEST_CASE("roughen adds relief on the brush's scale, the same each time, and smooth takes it away") {
    const auto g = HexGrid::get(6);
    std::vector<float> e(g->cell_count(), 100.0f);
    BrushStroke s;
    s.kind = BrushKind::Roughen;
    s.center = normalize(Vec3{0.3, 0.8, 0.5});
    s.radius_km = 1200.0;
    s.strength = 600.0;
    const BrushResult r = apply_brush(*g, 6371.0, e, s);
    REQUIRE(r.changed() > 50);
    auto spread = [&](const std::vector<float> &h) {
        double sum = 0.0, sq = 0.0;
        for (int c : r.cells) {
            sum += h[c];
            sq += h[c] * h[c];
        }
        const double mean = sum / r.cells.size();
        return std::sqrt(std::max(0.0, sq / r.cells.size() - mean * mean));
    };
    const double rough = spread(e);
    CHECK(rough > 60.0);
    // Some land rose and some sank: relief, not a lift.
    int up = 0, down = 0;
    for (int c : r.cells) (e[c] > 100.0f ? up : down) += 1;
    CHECK(up > r.changed() / 5);
    CHECK(down > r.changed() / 5);
    // Deterministic: the same stroke on the same ground gives the same ground.
    std::vector<float> again(g->cell_count(), 100.0f);
    apply_brush(*g, 6371.0, again, s);
    CHECK(again == e);
    // Outside the brush nothing moved.
    CHECK(e[g->cell_at(-s.center)] == 100.0f);
    // Smoothing takes much of it back.
    s.kind = BrushKind::Smooth;
    s.strength = 1.0;
    apply_brush(*g, 6371.0, e, s);
    CHECK(spread(e) < 0.75 * rough);
    // Gravity's limits hold.
    std::vector<float> high(g->cell_count(), 8900.0f);
    s.kind = BrushKind::Roughen;
    s.strength = 3000.0;
    ReliefLimits limits;
    limits.max_height_m = 9000.0;
    limits.max_depth_m = 11000.0;
    const BrushResult capped = apply_brush(*g, 6371.0, high, s, limits);
    CHECK(capped.limited);
    for (float v : high) CHECK(v <= 9000.0f);
}

TEST_CASE("templates decode and look plausible") {
    for (const char *name : {"supercontinent", "archipelago", "twin_continents"}) {
        const std::vector<uint8_t> png = read_file(std::string("game/assets/templates/") + name + ".png");
        REQUIRE_MESSAGE(png.size() > 1000, "template missing (run from the repo root, with Git LFS files pulled): ", name);
        Heightmap map;
        std::string error;
        REQUIRE_MESSAGE(decode_heightmap_png(png.data(), png.size(), map, error), error);
        CHECK(map.width == 1024);
        CHECK(map.height == 512);
        const auto g = HexGrid::get(6);
        std::vector<float> e;
        sample_template(*g, map, e);
        const double land = land_fraction(*g, e, 0.0);
        CHECK(land > 0.1);
        CHECK(land < 0.4);
        // The same template at another level gives the same land share.
        std::vector<float> e4;
        sample_template(*HexGrid::get(4), map, e4);
        CHECK(land_fraction(*HexGrid::get(4), e4, 0.0) == doctest::Approx(land).epsilon(0.1));
    }
    Heightmap map;
    std::string error;
    const uint8_t junk[16] = {1, 2, 3};
    CHECK_FALSE(decode_heightmap_png(junk, sizeof(junk), map, error));
    CHECK_FALSE(error.empty());
}

TEST_CASE("heightmap sampling maps rows to latitude and wraps longitude") {
    Heightmap m;
    m.width = 4;
    m.height = 2;
    m.samples = {0, 0, 0, 0, 65535, 65535, 65535, 65535};  // north low, south high
    CHECK(m.sample_m(kPi / 2, 0.0) == doctest::Approx(kTemplateMinM));
    CHECK(m.sample_m(-kPi / 2, 0.0) == doctest::Approx(kTemplateMaxM));
    CHECK(m.sample_m(0.3, kPi) == doctest::Approx(m.sample_m(0.3, -kPi)));
}

TEST_CASE("the drag brush carries a continent along the drag") {
    const auto g = HexGrid::get(6);
    const double r = 6371.0;
    std::vector<float> e(g->cell_count(), -3000.0f);
    const Vec3 a = normalize(Vec3{1.0, 0.0, 0.0});
    const Vec3 b = normalize(Vec3{std::cos(0.25), std::sin(0.25), 0.0});  // about 1,600 km east
    // A round continent of 900 km radius at a.
    for (int c = 0; c < g->cell_count(); ++c)
        if (angle_between(a, g->center(c)) * r < 900.0) e[c] = 500.0f;
    // Drag it to b in small steps, as the pointer would.
    const int steps = 16;
    Vec3 prev = a;
    for (int i = 1; i <= steps; ++i) {
        const double t = 0.25 * i / steps;
        const Vec3 to{std::cos(t), std::sin(t), 0.0};
        BrushStroke s;
        s.kind = BrushKind::Drag;
        s.from = prev;
        s.center = to;
        s.radius_km = 1600.0;
        apply_brush(*g, r, e, s);
        prev = to;
    }
    CHECK(e[g->cell_at(b)] > 300.0f);   // land has arrived
    CHECK(e[g->cell_at(a)] < -2000.0f); // and the sea has closed in behind
    // A drag of nothing changes nothing.
    std::vector<float> before = e;
    BrushStroke still;
    still.kind = BrushKind::Drag;
    still.from = b;
    still.center = b;
    still.radius_km = 800.0;
    CHECK(apply_brush(*g, r, e, still).changed() == 0);
    CHECK(e == before);
}
