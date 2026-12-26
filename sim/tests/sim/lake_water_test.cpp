// Lakes on the drawn land: one flat level a lake's own shores can hold, water
// over every wet cell and dry ground on every dry one.
#include <algorithm>
#include <cmath>

#include "doctest/doctest.h"
#include "societas/sim/lake_water.h"
#include "societas/sim/region.h"

using namespace societas;

namespace {

constexpr double kR = 6371.0;

// A plain at 400 m with one wide bowl in it, filled by a wet climate.
struct Bowl {
    std::shared_ptr<const HexGrid> grid = HexGrid::get(6);
    Vec3 middle = cube_face_dir(0, 0.13, 0.21);
    std::vector<float> elevation;
    Drainage drainage;

    Bowl() {
        const HexGrid &g = *grid;
        elevation.resize(static_cast<size_t>(g.cell_count()));
        for (int c = 0; c < g.cell_count(); ++c) {
            const double km = angle_between(g.center(c), middle) * kR;
            const double z = g.center(c).z;
            elevation[c] = z < -0.7 ? -2000.0f : static_cast<float>(400.0 + 60.0 * (z + 0.7) - 160.0 * std::exp(-km * km / 4.0e5));
        }
        const std::vector<float> temp(elevation.size(), 8.0f), rain(elevation.size(), 1200.0f);
        drainage = build_drainage(g, elevation, 0.0, temp, rain, kR);
    }
    WaterBody &lake() {
        return *std::max_element(drainage.water_bodies.begin(), drainage.water_bodies.end(),
                                 [](const WaterBody &a, const WaterBody &b) { return a.cells.size() < b.cells.size(); });
    }
    // The simulation can keep a low cell beside a lake dry (its water goes to the air). Drain some.
    std::vector<int32_t> dry_out(int count) {
        WaterBody &body = lake();
        std::vector<int32_t> gone;
        for (const int32_t c : body.cells) {
            if (static_cast<int>(gone.size()) >= count) break;
            for (int e = grid->neighbor_begin(c); e < grid->neighbor_end(c); ++e)
                if (!drainage.lake[grid->neighbor(e)]) {
                    gone.push_back(c);
                    break;
                }
        }
        for (const int32_t c : gone) {
            drainage.lake[c] = 0;
            drainage.lake_id[c] = -1;
            body.cells.erase(std::find(body.cells.begin(), body.cells.end(), c));
        }
        return gone;
    }
};

LakeShore shore_at(const Bowl &b, const LakeWater &water, const GradientNoise &noise, const Vec3 &d) {
    int ids[3];
    double w[3];
    cell_weights(*b.grid, d, ids, w);
    return lake_shore(water, noise, d, ids, w);
}

}  // namespace

TEST_CASE("a lake's drawn level leaves the dry land beside it dry") {
    Bowl b;
    REQUIRE(b.lake().cells.size() >= 12);
    const std::vector<int32_t> gone = b.dry_out(3);
    REQUIRE(gone.size() == 3);
    const WaterBody &body = b.lake();
    double under = 0.0;
    for (const int32_t c : gone) under = std::max(under, body.surface_m - b.elevation[c]);
    REQUIRE(under > 0.5);  // the spill level would drown them

    const uint64_t before = b.drainage.fingerprint();
    const LakeWater water = build_lake_water(*b.grid, b.elevation, b.drainage, kR);
    CHECK(b.drainage.fingerprint() == before);  // it only reads the drainage
    const double level = water.level_m[body.cells.front()];
    CHECK(level <= body.surface_m + 1e-3);
    CHECK(level > body.floor_m);

    const GradientNoise noise = terrain_noise(77);
    for (const int32_t c : body.cells) {
        CHECK(water.level_m[c] == doctest::Approx(level));
        CHECK(in_lake(&water, *b.grid, b.grid->center(c)));
        CHECK(shore_at(b, water, noise, b.grid->center(c)).level_m == doctest::Approx(level));
        for (int e = b.grid->neighbor_begin(c); e < b.grid->neighbor_end(c); ++e) {
            const int k = b.grid->neighbor(e);
            if (b.drainage.lake[k]) continue;
            CHECK(shore_at(b, water, noise, b.grid->center(k)).shore_km <= 0.0);
        }
    }
    for (const int32_t c : gone)  // a town may stand on it: the drawn ground there is over the sea's test level
        CHECK(DrawnLand(*b.grid, b.elevation, 77, kR, 0.0, {}, &water).standing_m(b.grid->center(c)) > 100.0);
}

TEST_CASE("the drawn ground meets a lake at its waterline and the water lies flat") {
    Bowl b;
    const LakeWater water = build_lake_water(*b.grid, b.elevation, b.drainage, kR);
    const double level = water.level_m[b.lake().cells.front()];
    const std::vector<uint8_t> known(b.elevation.size(), 255);
    int face;
    double u, v;
    dir_to_cube_face(b.middle, face, u, v);
    constexpr int kLevel = 5, kAcross = 1 << kLevel, kSide = 41;
    const int mx = static_cast<int>((u + 1.0) * 0.5 * kAcross), my = static_cast<int>((v + 1.0) * 0.5 * kAcross);
    auto tile = [&](int tx, const LakeWater *w) {
        return build_terrain_tile(*b.grid, b.elevation, known, 77, kR, 0.0, 12.0, {face, kLevel, tx, my}, kSide, {}, w);
    };
    int wet = 0, dry = 0;
    for (int tx = mx - 5; tx <= mx + 5; ++tx) {
        const TerrainTile t = tile(tx, &water);
        if (t.shore_km.empty()) {  // out of any lake's reach, the ground is as it was
            CHECK(t.fingerprint() == tile(tx, nullptr).fingerprint());
            continue;
        }
        REQUIRE(t.surface_m.size() == t.height_m.size());
        for (size_t i = 0; i < t.height_m.size(); ++i) {
            if (t.shore_km[i] > 0.0f) {
                ++wet;
                CHECK(t.surface_m[i] == doctest::Approx(level).epsilon(1e-5));
                CHECK(t.height_m[i] < level);
            } else {
                CHECK(t.surface_m[i] == t.height_m[i]);
                if (t.shore_km[i] > -2.0f) {
                    ++dry;
                    CHECK(t.height_m[i] > level);
                }
            }
        }
        const TerrainTile next = tile(tx + 1, &water);  // no step in the water between two tiles
        for (int y = 0; y < kSide && !next.surface_m.empty(); ++y) {
            CHECK(t.surface_m[kSide * y + kSide - 1] == next.surface_m[kSide * y]);
            CHECK(t.shore_km[kSide * y + kSide - 1] == next.shore_km[kSide * y]);
        }
        CHECK(tile(tx, &water).fingerprint() == t.fingerprint());
    }
    CHECK(wet > 100);
    CHECK(dry > 10);
    // Nothing can be placed on the water: its ground reads as under the sea's level.
    // (Out on it, with water on every side: on the shore a cell's middle may lie on the dry bank.)
    int out_on_it = -1;
    for (const int32_t c : b.lake().cells) {
        bool all = true;
        // Under the drawn level, not only part of the lake's hollow: a lake that evaporates stands lower than its rim.
        for (int e = b.grid->neighbor_begin(c); e < b.grid->neighbor_end(c); ++e) {
            const int k = b.grid->neighbor(e);
            all = all && b.drainage.lake[k] && b.elevation[k] < level;
        }
        if (all && (out_on_it < 0 || b.elevation[c] < b.elevation[out_on_it])) out_on_it = c;  // the deepest: no island there
    }
    REQUIRE(out_on_it >= 0);
    CHECK(DrawnLand(*b.grid, b.elevation, 77, kR, 0.0, {}, &water).standing_m(b.grid->center(out_on_it)) < 0.0);
}
