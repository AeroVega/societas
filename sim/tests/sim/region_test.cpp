// Close-up terrain for the discovered region (sprint 5): deterministic on
// every visit, bounded detail over the cells, and only where it was asked for.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/region.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

void planet(Simulation &sim, uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
}

}  // namespace

TEST_CASE("cell weights give a cell its own value at its centre and sum to one") {
    const auto grid = HexGrid::get(5);
    for (int c = 0; c < grid->cell_count(); c += 97) {
        int ids[3];
        double w[3];
        cell_weights(*grid, grid->center(c), ids, w);
        double own = 0.0;
        for (int k = 0; k < 3; ++k)
            if (ids[k] == c) own += w[k];
        CHECK(own == doctest::Approx(1.0).epsilon(1e-6));
        const Vec3 off = normalize(grid->center(c) + Vec3{0.003, -0.002, 0.001});
        cell_weights(*grid, off, ids, w);
        CHECK(w[0] + w[1] + w[2] == doctest::Approx(1.0));
        for (double v : w) CHECK(v >= 0.0);
    }
}

TEST_CASE("a region patch is the same on every visit, and after a load") {
    Simulation sim;
    planet(sim);
    const Vec3 centre = normalize(Vec3{0.6, 0.5, 0.3});
    const double R = sim.params().radius_km;
    const RegionPatch a = build_region_patch(sim.grid(), sim.elevation(), sim.config().seed, R, centre, 350.0, 64);
    const RegionPatch b = build_region_patch(sim.grid(), sim.elevation(), sim.config().seed, R, centre, 350.0, 64);
    CHECK(a.fingerprint() == b.fingerprint());
    const auto bytes = sim.save();
    Simulation loaded;
    std::string error;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    const RegionPatch c =
        build_region_patch(loaded.grid(), loaded.elevation(), loaded.config().seed, R, centre, 350.0, 64);
    CHECK(c.fingerprint() == a.fingerprint());
    // The detail is a function of place: the same point gets the same height
    // whichever patch asks for it.
    const Vec3 p = a.dirs[a.side * 20 + 30];
    CHECK(region_height_m(sim.grid(), sim.elevation(), sim.config().seed, R, p, 0.0) ==
          doctest::Approx(region_height_m(loaded.grid(), loaded.elevation(), loaded.config().seed, R, p, 0.0)));
}

TEST_CASE("a region patch covers the disc it was asked for, with bounded detail") {
    Simulation sim;
    planet(sim);
    const Vec3 centre = normalize(Vec3{-0.2, 0.8, 0.4});
    const double R = sim.params().radius_km, radius = 350.0;
    const RegionPatch patch = build_region_patch(sim.grid(), sim.elevation(), sim.config().seed, R, centre, radius, 48);
    REQUIRE(patch.dirs.size() == 48u * 48u);
    CHECK(patch.indices.size() == 47u * 47u * 6u);
    double max_detail = 0.0;
    for (size_t v = 0; v < patch.dirs.size(); ++v) {
        const double km = angle_between(patch.dirs[v], centre) * R;
        CHECK(km <= radius * std::sqrt(2.0) + 1.0);
        CHECK(patch.reach[v] == doctest::Approx(km / radius).epsilon(1e-3));
        double smooth = 0.0;
        for (int k = 0; k < 3; ++k) smooth += patch.weights[3 * v + k] * sim.elevation()[patch.cells[3 * v + k]];
        const double detail = patch.height_m[v] - smooth;
        max_detail = std::max(max_detail, std::fabs(detail));
        CHECK(std::fabs(detail) <= region::kDetailMaxM * 1.6 + 1.0);
        // At and beyond the edge the patch meets the globe's own surface.
        if (patch.reach[v] >= 1.0) CHECK(std::fabs(detail) < 1e-3);
    }
    CHECK(max_detail > 10.0);  // there is detail inside
}

TEST_CASE("the detail differs between planets") {
    Simulation a, b;
    planet(a, 1);
    planet(b, 2);
    const Vec3 p = normalize(Vec3{0.3, 0.3, 0.9});
    const double R = a.params().radius_km;
    const double da = region_height_m(a.grid(), a.elevation(), 1, R, p) - region_height_m(a.grid(), a.elevation(), 2, R, p);
    CHECK(std::fabs(da) > 0.01);
}

// Sprint 11 (the playtest's floating villages and rivers): what stands on the
// close-up land stands on the mesh as drawn. The detail goes finer than the
// mesh's vertices, so the detailed height at a point between them can sit far
// above (or below) the flat triangle the view draws there.
TEST_CASE("things placed on the close-up land stand on its mesh, not on detail the mesh doesn't show") {
    Simulation sim;
    planet(sim);
    const double R = sim.params().radius_km, radius = 700.0, sea = sim.params().ocean_level_m;
    const int side = 60;  // vertices about 24 km apart: as coarse, for this grid, as the game's patch is for its own
    const uint64_t seed = sim.config().seed;
    // A centre over land.
    Vec3 centre = normalize(Vec3{0.6, 0.5, 0.3});
    for (int c = 0; c < sim.grid().cell_count(); c += 37)
        if (sim.elevation()[c] > sea + 400.0) {
            centre = sim.grid().center(c);
            break;
        }
    const RegionPatch patch = build_region_patch(sim.grid(), sim.elevation(), seed, R, centre, radius, side);
    double worst_vertex = 0.0, worst_mid = 0.0, off_before = 0.0;
    int land_mids = 0;
    for (int j = 1; j + 2 < side; j += 3)
        for (int i = 1; i + 2 < side; i += 3) {
            const int a = j * side + i, b = a + 1;
            // At a vertex: the vertex's height, the sea flat.
            const double at_vertex = region_surface_m(sim.grid(), sim.elevation(), seed, R, centre, radius, side, patch.dirs[a], sea);
            worst_vertex = std::max(worst_vertex, std::fabs(at_vertex - std::max<double>(patch.height_m[a], sea)));
            // Halfway along an edge: halfway between its two vertices.
            const Vec3 mid = normalize(patch.dirs[a] + patch.dirs[b]);
            const double on_mesh = region_surface_m(sim.grid(), sim.elevation(), seed, R, centre, radius, side, mid, sea);
            const double expected = 0.5 * (std::max<double>(patch.height_m[a], sea) + std::max<double>(patch.height_m[b], sea));
            worst_mid = std::max(worst_mid, std::fabs(on_mesh - expected));
            // The old placement: the detailed height at the point itself.
            if (patch.height_m[a] > sea && patch.height_m[b] > sea) {
                const double edge = angle_between(centre, mid) * R / radius;
                off_before = std::max(off_before, std::fabs(std::max(region_height_m(sim.grid(), sim.elevation(), seed, R, mid, std::min(edge, 1.0)), sea) - on_mesh));
                ++land_mids;
            }
        }
    MESSAGE("on the mesh: vertices within " << worst_vertex << " m, edge midpoints within " << worst_mid
                                            << " m; the detailed height stood up to " << off_before << " m off it (" << land_mids << " points on land)");
    CHECK(worst_vertex < 0.01);
    CHECK(worst_mid < 2.0);
    CHECK(off_before > 20.0);  // the bug this replaces: detail finer than the mesh
    // Beyond the patch: the globe's own surface.
    const Vec3 far = normalize(centre * std::cos(radius * 2.0 / R) + normalize(cross(centre, Vec3{0, 0, 1})) * std::sin(radius * 2.0 / R));
    CHECK(region_surface_m(sim.grid(), sim.elevation(), seed, R, centre, radius, side, far, sea) ==
          doctest::Approx(std::max(region_height_m(sim.grid(), sim.elevation(), seed, R, far, 1.0), sea)));
}

TEST_CASE("many points at once: the same heights as one at a time, the detail noise built once") {
    Simulation sim;
    planet(sim);
    const double R = sim.params().radius_km, radius = 700.0, sea = sim.params().ocean_level_m;
    const uint64_t seed = sim.config().seed;
    const Vec3 centre = normalize(Vec3{0.6, 0.5, 0.3});
    std::vector<Vec3> dirs;
    std::vector<double> edges;
    for (int k = 0; k < 400; ++k) {
        const double a = 0.0005 * k, b = 0.0007 * ((k * 37) % 400);
        dirs.push_back(normalize(centre + Vec3{a - 0.1, b - 0.14, 0.05 * std::sin(0.1 * k)}));
        edges.push_back((k % 5) * 0.25);  // 0 to 1: the last no detail at all
    }
    std::vector<double> hs, ss;
    region_heights_m(sim.grid(), sim.elevation(), seed, R, dirs, edges, hs);
    region_surfaces_m(sim.grid(), sim.elevation(), seed, R, centre, radius, 60, dirs, sea, ss);
    REQUIRE(hs.size() == dirs.size());
    REQUIRE(ss.size() == dirs.size());
    using Clock = std::chrono::steady_clock;
    const auto t0 = Clock::now();
    std::vector<double> one(dirs.size()), one_s(dirs.size());
    for (size_t i = 0; i < dirs.size(); ++i) {
        one[i] = region_height_m(sim.grid(), sim.elevation(), seed, R, dirs[i], edges[i]);
        one_s[i] = region_surface_m(sim.grid(), sim.elevation(), seed, R, centre, radius, 60, dirs[i], sea);
    }
    const auto t1 = Clock::now();
    region_heights_m(sim.grid(), sim.elevation(), seed, R, dirs, edges, hs);
    region_surfaces_m(sim.grid(), sim.elevation(), seed, R, centre, radius, 60, dirs, sea, ss);
    const auto t2 = Clock::now();
    MESSAGE("400 points, heights and surfaces: one at a time "
            << std::chrono::duration<double, std::milli>(t1 - t0).count() << " ms, at once "
            << std::chrono::duration<double, std::milli>(t2 - t1).count() << " ms");
    for (size_t i = 0; i < dirs.size(); ++i) {
        CHECK(hs[i] == one[i]);
        CHECK(ss[i] == one_s[i]);
    }
}

// The same on the default world, with the patch the game builds for its known
// land: how far the villages stood off the drawn ground before.
TEST_CASE("sprint 11: villages off the drawn ground on the default world (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    while (sim.time_years() - t0 < 500.0) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
    }
    const double R = sim.params().radius_km, sea = sim.params().ocean_level_m;
    // RegionView.build: the patch reaches the known land in steps of 100 km, with more vertices as it grows.
    const double want = std::max(350.0, std::ceil(sim.species().region_km / 100.0) * 100.0);
    const int side = std::clamp(static_cast<int>(220.0 * std::sqrt(want / 350.0)), 220, 400);
    const Vec3 centre = sim.species().origin;
    double worst = 0.0, sum = 0.0;
    int n = 0, over_100 = 0;
    for (const Group &g : sim.society().groups) {
        const Vec3 d = sim.grid().center(g.cell);
        const double edge = std::min(1.0, angle_between(centre, d) * R / want);
        const double before = std::max(region_height_m(sim.grid(), sim.elevation(), sim.config().seed, R, d, edge), sea);
        const double drawn = region_surface_m(sim.grid(), sim.elevation(), sim.config().seed, R, centre, want, side, d, sea);
        worst = std::max(worst, std::fabs(before - drawn));
        sum += std::fabs(before - drawn);
        over_100 += std::fabs(before - drawn) > 100.0 ? 1 : 0;
        ++n;
    }
    std::printf("patch %.0f km, %d vertices across (%.1f km apart): %d villages; before the fix they stood on average %.0f m and at most %.0f m "
                "off the drawn ground (%d over 100 m); at 12x relief that is up to %.1f km on screen\n",
                want, side, 2.0 * want / (side - 1), n, sum / std::max(1, n), worst, over_100, worst * 12.0 / 1000.0);
}

TEST_CASE("cube-sphere mapping and cross-face tile neighbors agree across all edges") {
    for (int f = 0; f < 6; ++f) {
        for (int j = -4; j <= 4; ++j) {
            for (int i = -4; i <= 4; ++i) {
                const double u = i * 0.23, v = j * 0.23;
                const Vec3 d = cube_face_dir(f, u, v);
                int rf = -1;
                double ru = 0.0, rv = 0.0;
                dir_to_cube_face(d, rf, ru, rv);
                CHECK(rf == f);
                CHECK(ru == doctest::Approx(u).epsilon(1e-11));
                CHECK(rv == doctest::Approx(v).epsilon(1e-11));
            }
        }
    }
    auto edge_mid = [](const TerrainTileKey &k, int edge) {
        double u0, u1, v0, v1;
        tile_uv_bounds(k, u0, u1, v0, v1);
        const double um = 0.5 * (u0 + u1), vm = 0.5 * (v0 + v1);
        if (edge == 0) return cube_face_dir(k.face, u0, vm);
        if (edge == 1) return cube_face_dir(k.face, u1, vm);
        if (edge == 2) return cube_face_dir(k.face, um, v0);
        return cube_face_dir(k.face, um, v1);
    };
    for (int lvl : {3, 4, 5, 6, 7, 11, 15, 16}) {
        const int n = 1 << lvl;
        for (int f = 0; f < 6; ++f) {
            for (int e = 0; e < 4; ++e) {
                for (int c : {0, n / 3, n - 1}) {
                    const TerrainTileKey k{f, lvl, e == 0 ? 0 : (e == 1 ? n - 1 : c),
                                           e == 2 ? 0 : (e == 3 ? n - 1 : c)};
                    const TerrainTileKey nb = tile_neighbor(k, e);
                    CHECK(nb.level == k.level);
                    const Vec3 m = edge_mid(k, e);
                    int rev_e = -1;
                    double best = 1e9;
                    for (int cand = 0; cand < 4; ++cand) {
                        const double d = angle_between(m, edge_mid(nb, cand));
                        if (d < best) {
                            best = d;
                            rev_e = cand;
                        }
                    }
                    CHECK(best < 1e-11);
                    CHECK(tile_neighbor(nb, rev_e) == k);
                }
            }
        }
    }
}

TEST_CASE("stitched tile index buffers cover the full grid without cracks or odd border vertices") {
    const int side = 17;
    const int n = side - 1;
    for (uint8_t mask = 0; mask < 16; ++mask) {
        const std::vector<int32_t> idx = build_tile_indices(side, mask);
        REQUIRE(idx.size() % 3 == 0);
        long long doubled_area = 0;
        std::map<std::pair<int32_t, int32_t>, int> dir_edges;
        for (size_t t = 0; t < idx.size(); t += 3) {
            const int32_t a = idx[t], b = idx[t + 1], c = idx[t + 2];
            const int ax = a % side, ay = a / side;
            const int bx = b % side, by = b / side;
            const int cx = c % side, cy = c / side;
            const long long cross2 = static_cast<long long>(bx - ax) * (cy - ay) -
                                     static_cast<long long>(by - ay) * (cx - ax);
            CHECK(cross2 > 0);
            doubled_area += cross2;
            for (int k : {a, b, c}) {
                const int ix = k % side, iy = k / side;
                if (mask & 1u) CHECK(!(ix == 0 && (iy & 1)));
                if (mask & 2u) CHECK(!(ix == n && (iy & 1)));
                if (mask & 4u) CHECK(!(iy == 0 && (ix & 1)));
                if (mask & 8u) CHECK(!(iy == n && (ix & 1)));
            }
            ++dir_edges[{a, b}];
            ++dir_edges[{b, c}];
            ++dir_edges[{c, a}];
        }
        CHECK(doubled_area == 2LL * n * n);
        for (const auto &kv : dir_edges) {
            CHECK(kv.second == 1);
            const auto rev = dir_edges.find({kv.first.second, kv.first.first});
            const int u0 = kv.first.first % side, v0 = kv.first.first / side;
            const int u1 = kv.first.second % side, v1 = kv.first.second / side;
            const bool on_border = (u0 == 0 && u1 == 0) || (u0 == n && u1 == n) || (v0 == 0 && v1 == 0) || (v0 == n && v1 == n);
            if (on_border) CHECK(rev == dir_edges.end());
            else CHECK(rev != dir_edges.end());
        }
    }
}

TEST_CASE("channel relief keeps parent knots, the water grade and the simulation intact") {
    Simulation sim;
    planet(sim);
    const HexGrid &grid = sim.grid();
    const double radius = sim.params().radius_km;
    constexpr double sea = 0;
    const std::vector<float> flat(grid.cell_count(), 450.f);
    const std::vector<uint8_t> known(grid.cell_count(), 255);
    const Vec3 middle = cube_face_dir(0, 0, 0);
    auto river = [&](const Vec3 &d) {
        const double km = radius * length(middle - d);
        return ChannelSample{km - 0.050, 0.050, 450.0};
    };
    auto tile = [&](int level, int x, const ChannelQuery &sample) {
        return build_terrain_tile(grid, flat, known, 31, radius, sea, 12.0,
                                  {0, level, x, 1 << (level - 1)}, 41, sample);
    };
    const auto base = tile(16, 32768, {});
    const auto fine = tile(16, 32768, river);
    const auto coarse = tile(15, 16384, river);
    const auto next = tile(16, 32769, river);
    REQUIRE(fine.height_m.size() == 41 * 41);
    CHECK(fine.height_m.front() == 438.f);
    CHECK(fine.height_m[1] == fine.height_m.front());
    CHECK(fine.height_m[40] > fine.height_m.front());
    for (int y = 0; y <= 40; ++y) {
        CHECK(fine.height_m[41 * y + 40] == next.height_m[41 * y]);
        for (int x = 0; y % 2 == 0 && x <= 40; x += 2)
            CHECK(fine.height_m[41 * y + x] == coarse.height_m[41 * (y / 2) + x / 2]);
    }
    CHECK(tile(16, 32768, river).fingerprint() == fine.fingerprint());
    CHECK(tile(16, 32768, {}).fingerprint() == base.fingerprint());
    CHECK(fine.fingerprint() != base.fingerprint());
}

TEST_CASE("streamed terrain tiles are deterministic across visits and reload on multiple continents") {
    Simulation sim;
    planet(sim);
    const HexGrid &grid = sim.grid();
    const double R = sim.params().radius_km, sea = sim.params().ocean_level_m;
    std::vector<uint8_t> known_mask(static_cast<size_t>(grid.cell_count()), 255);

    const std::array<TerrainTileKey, 3> keys = {
        TerrainTileKey{0, 4, 5, 7},
        TerrainTileKey{2, 5, 11, 19},
        TerrainTileKey{5, 6, 32, 41},
    };
    std::array<uint64_t, 3> prints{};
    for (size_t i = 0; i < keys.size(); ++i) {
        const TerrainTile a =
            build_terrain_tile(grid, sim.elevation(), known_mask, sim.config().seed, R, sea, 12.0, keys[i], 33);
        const TerrainTile b =
            build_terrain_tile(grid, sim.elevation(), known_mask, sim.config().seed, R, sea, 12.0, keys[i], 33);
        CHECK(a.fingerprint() == b.fingerprint());
        prints[i] = a.fingerprint();
    }

    const auto bytes = sim.save();
    Simulation loaded;
    std::string error;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    for (size_t i = 0; i < keys.size(); ++i) {
        const TerrainTile c = build_terrain_tile(loaded.grid(), loaded.elevation(), known_mask, loaded.config().seed, R,
                                                 sea, 12.0, keys[i], 33);
        CHECK(c.fingerprint() == prints[i]);
        // Also check sample_terrain_tile_m matches vertex heights and triangle midpoints.
        double u0, u1, v0, v1;
        tile_uv_bounds(keys[i], u0, u1, v0, v1);
        const double du = (u1 - u0) / (c.side - 1), dv = (v1 - v0) / (c.side - 1);
        for (int vi = 1; vi + 1 < c.side; vi += 7) {
            const size_t idx = static_cast<size_t>(vi) * c.side + static_cast<size_t>(vi);
            const double sampled =
                sample_terrain_tile_m(keys[i], c.side, c.height_m, u0 + vi * du, v0 + vi * dv, sea);
            CHECK(sampled == doctest::Approx(std::max<double>(c.height_m[idx], sea)).epsilon(1e-4));
            if (keys[i].level != region::kTileMaxLevel) continue;
            const double u = u0 + (vi + 0.27) * du, v = v0 + (vi + 0.68) * dv;
            double raw;
            sample_terrain_tile_m(keys[i], c.side, c.height_m, u, v, sea, 12.0 / (R * 1000), 0, &raw);
            CHECK(terrain_elevation_m(loaded.grid(), loaded.elevation(), known_mask, loaded.config().seed,
                                      R, sea, 12.0, cube_face_dir(keys[i].face, u, v), c.side) ==
                  doctest::Approx(raw).epsilon(1e-7));
        }
    }
}

TEST_CASE("nothing is drawn or detailed on unknown land, and tiles follow known colonies planetwide") {
    Simulation sim;
    planet(sim);
    sim.apply(Command::of(CommandType::Commit));
    const HexGrid &grid = sim.grid();
    const double R = sim.params().radius_km, sea = sim.params().ocean_level_m;
    const Vec3 home = sim.species().origin;

    // Pick a distant colony on the opposite hemisphere well outside the homeland disc.
    int colony_cell = -1;
    for (int c = 0; c < grid.cell_count(); ++c) {
        if (sim.elevation()[c] > sea + 50.0 && angle_between(home, grid.center(c)) > 2.2) {
            colony_cell = c;
            break;
        }
    }
    REQUIRE(colony_cell >= 0);

    Society soc = sim.society();
    Group colony;
    colony.id = soc.next_group++;
    colony.cell = colony_cell;
    colony.population = 400.0;
    soc.groups.push_back(colony);
    settle_known_land(soc, sim.society_world());

    const std::vector<uint8_t> mask = build_known_mask(grid, soc.known, home, soc.known_km, R);
    const KnownTileGrid kgrid = build_known_tile_grid(grid, mask);

    // Every unknown cell must be strictly 0 in the mask.
    for (int c = 0; c < grid.cell_count(); ++c) {
        if (!knows_cell(soc, sim.society_world(), c)) CHECK(mask[c] == 0);
    }
    CHECK(known_detail_fade(0.0) == 0.0);

    // Unknown spot far from both home and colony: tile must be marked unknown (0) and selected leaves empty.
    Vec3 unk_dir{0.0, 0.0, 1.0};
    for (int c = 0; c < grid.cell_count(); ++c) {
        if (angle_between(home, grid.center(c)) > 1.2 && angle_between(grid.center(colony_cell), grid.center(c)) > 0.8) {
            unk_dir = grid.center(c);
            break;
        }
    }
    int uf = 0;
    double uu = 0.0, uv = 0.0;
    dir_to_cube_face(unk_dir, uf, uu, uv);
    const int utx = std::clamp(static_cast<int>(std::floor((uu + 1.0) * 32.0)), 0, 63);
    const int uty = std::clamp(static_cast<int>(std::floor((uv + 1.0) * 32.0)), 0, 63);
    CHECK(kgrid.tile_state(uf, 6, utx, uty) == 0);
    const TerrainTile unk_tile =
        build_terrain_tile(grid, sim.elevation(), mask, sim.config().seed, R, sea, 12.0, {uf, 6, utx, uty}, 17);
    CHECK(!unk_tile.has_known);
    CHECK(!unk_tile.all_interior);
    for (size_t i = 0; i < unk_tile.dirs.size(); ++i) {
        CHECK(unk_tile.known[i] == 0.0f);
        CHECK(std::fabs(unk_tile.height_m[i] - globe_height_m(grid, sim.elevation(), unk_tile.dirs[i])) < 1e-2);
    }

    // Looking closely at the colony yields colony tiles, zero unknown tiles, and valid 2:1 balanced stitches.
    const Vec3 col_dir = grid.center(colony_cell);
    const std::array<std::array<double, 4>, 6> dummy_planes{};
    const auto selected = select_terrain_tiles(kgrid, col_dir * 1.04, 0.04, dummy_planes, false, 1.85, 0.02);
    CHECK(!selected.empty());
    bool found_colony_tile = false;
    int cf = 0;
    double cu = 0.0, cv = 0.0;
    dir_to_cube_face(col_dir, cf, cu, cv);
    const int ctx = std::clamp(static_cast<int>(std::floor((cu + 1.0) * 32.0)), 0, 63);
    const int cty = std::clamp(static_cast<int>(std::floor((cv + 1.0) * 32.0)), 0, 63);
    for (const SelectedTile &st : selected) {
        CHECK(st.known_state != 0);
        if (st.key == TerrainTileKey{cf, 6, ctx, cty}) found_colony_tile = true;
    }
    CHECK(found_colony_tile);

    // SocietyView must include the distant colony cell while excluding unknown cells.
    SocietyWorld world = sim.society_world();
    SocietyView sview;
    build_society_view(sview, soc, world, 0.0);
    CHECK(std::binary_search(sview.cells.begin(), sview.cells.end(), colony_cell));
    for (const int32_t c : sview.cells) {
        CHECK(knows_cell(soc, world, c));
    }

    // GPU texture padding (512-wide rows >= grid.cell_count()) must produce identical tiles and states.
    const size_t n_cells = static_cast<size_t>(grid.cell_count());
    const size_t padded_size = ((n_cells + 511u) / 512u) * 512u;
    std::vector<uint8_t> padded_mask(padded_size, 0);
    std::copy(mask.begin(), mask.end(), padded_mask.begin());
    const KnownTileGrid kgrid_padded = build_known_tile_grid(grid, padded_mask);
    CHECK(kgrid_padded.tile_state(cf, 6, ctx, cty) == kgrid.tile_state(cf, 6, ctx, cty));
    CHECK(kgrid_padded.tile_state(uf, 6, utx, uty) == 0);
    const TerrainTile unpadded_col =
        build_terrain_tile(grid, sim.elevation(), mask, sim.config().seed, R, sea, 12.0, {cf, 6, ctx, cty}, 17);
    const TerrainTile padded_col =
        build_terrain_tile(grid, sim.elevation(), padded_mask, sim.config().seed, R, sea, 12.0, {cf, 6, ctx, cty}, 17);
    CHECK(unpadded_col.has_known);
    CHECK(padded_col.has_known == unpadded_col.has_known);
    CHECK(padded_col.all_interior == unpadded_col.all_interior);
    CHECK(padded_col.fingerprint() == unpadded_col.fingerprint());
}

TEST_CASE("terrain anchors intersect drawn triangles and retain the shader shoreline across stitches") {
    constexpr int side = 9;
    constexpr double scale = 12.0 / 6371000.0;
    constexpr double sea = 35.0;
    std::vector<float> heights(side * side);
    for (int i = 0; i < side * side; ++i) heights[i] = (i * 137 % 511) - 250;
    for (int face = 0; face < 6; ++face) {
        TerrainTileKey key{face, 4, 2, 11};
        double u0, u1, v0, v1;
        tile_uv_bounds(key, u0, u1, v0, v1);
        auto vertex = [&](int i) {
            const double u = u0 + (u1-u0) * (i % side) / (side-1);
            const double v = v0 + (v1-v0) * (i / side) / (side-1);
            return cube_face_dir(face, u, v) * (1.0 + scale * std::max<double>(sea, heights[i]));
        };
        for (int mask = 0; mask < 16; ++mask) {
            const auto indices = build_tile_indices(side, mask);
            int wet_on_slope = 0;
            for (size_t i = 0; i < indices.size(); i += 3) {
                const int a = indices[i], b = indices[i+1], c = indices[i+2];
                const Vec3 p = vertex(a)*0.2 + vertex(b)*0.35 + vertex(c)*0.45;
                const double raw = heights[a]*0.2 + heights[b]*0.35 + heights[c]*0.45;
                int f;
                double u, v, elevation;
                dir_to_cube_face(normalize(p), f, u, v);
                const double surface = sample_terrain_tile_m(key, side, heights, u, v, sea, scale, mask, &elevation);
                REQUIRE(std::abs((1 + surface*scale) - length(p)) < 1e-12);
                REQUIRE(std::abs(elevation - raw) < 1e-7);
                if (raw < sea && surface > sea + 1.5) ++wet_on_slope;
            }
            CHECK(wet_on_slope > 0);
        }
    }
}

TEST_CASE("tile vertices stored about the tile's anchor keep the drawn ground on the model to the millimetre") {
    constexpr int side = 9;
    constexpr double R_m = 6371000.0;
    constexpr double scale = 1.0 / R_m;
    constexpr double sea = 0.0;
    std::vector<float> heights(side * side);
    for (int i = 0; i < side * side; ++i) heights[i] = 40.0f + static_cast<float>(i * 137 % 511);
    double worst_anchored = 0.0, worst_planet_space = 0.0;
    for (int face = 0; face < 6; ++face) {
        const TerrainTileKey key{face, region::kTileMaxLevel, 17, 40};
        const Vec3 anchor = terrain_tile_anchor(key);
        // The anchor is exact in float32, so the engine holds it as computed.
        CHECK(anchor.x == static_cast<double>(static_cast<float>(anchor.x)));
        CHECK(anchor.y == static_cast<double>(static_cast<float>(anchor.y)));
        CHECK(anchor.z == static_cast<double>(static_cast<float>(anchor.z)));
        double u0, u1, v0, v1;
        tile_uv_bounds(key, u0, u1, v0, v1);
        auto modelled = [&](int i) {
            const double u = u0 + (u1-u0) * (i % side) / (side-1);
            const double v = v0 + (v1-v0) * (i / side) / (side-1);
            return cube_face_dir(face, u, v) * (1.0 + scale * std::max<double>(sea, heights[i]));
        };
        auto f32 = [](const Vec3 &p) {
            return Vec3{static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)};
        };
        // As build_terrain_tile_arrays stores a vertex (and the engine adds the node's anchor back).
        auto stored = [&](int i) { return anchor + f32(modelled(i) - anchor); };
        for (int mask : {0, 5}) {
            const auto indices = build_tile_indices(side, mask);
            for (size_t i = 0; i < indices.size(); i += 3) {
                const Vec3 p = stored(indices[i])*0.2 + stored(indices[i+1])*0.35 + stored(indices[i+2])*0.45;
                int f;
                double u, v;
                dir_to_cube_face(normalize(p), f, u, v);
                const double drawn = sample_terrain_tile_m(key, side, heights, u, v, sea, scale, mask, nullptr, true);
                const double model = sample_terrain_tile_m(key, side, heights, u, v, sea, scale, mask);
                // Measured in doubles, the point is on the drawn triangle to well under a millimetre.
                REQUIRE(std::abs((1 + drawn*scale) - length(p)) * R_m < 1e-4);
                worst_anchored = std::max(worst_anchored, std::abs(drawn - model));
                // The same corners rounded in planet space, as tiles were once stored.
                const Vec3 q = f32(modelled(indices[i]))*0.2 + f32(modelled(indices[i+1]))*0.35 + f32(modelled(indices[i+2]))*0.45;
                const Vec3 m = modelled(indices[i])*0.2 + modelled(indices[i+1])*0.35 + modelled(indices[i+2])*0.45;
                worst_planet_space = std::max(worst_planet_space, std::abs(length(q) - length(m)) * R_m);
            }
        }
    }
    CHECK(worst_anchored < 0.005);
    // Planet-space float32 parts from the model by its step at the planet's radius (0.38 to 0.76 m).
    CHECK(worst_planet_space > 0.01);
}
