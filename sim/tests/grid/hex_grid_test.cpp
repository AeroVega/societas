#include <chrono>
#include <cmath>
#include <initializer_list>
#include <set>

#include "doctest/doctest.h"
#include "societas/grid/grid_mapping.h"
#include "societas/grid/hex_grid.h"
#include "societas/util/rng.h"

using namespace societas;

namespace {
Vec3 random_direction(Rng &rng) {
    for (;;) {
        Vec3 v{rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1)};
        const double l = length(v);
        if (l > 1e-3 && l <= 1.0) return v / l;
    }
}
}  // namespace

TEST_CASE("cell count is 10 n^2 + 2 with exactly 12 pentagons") {
    for (int level = 0; level <= 6; ++level) {
        const auto grid = HexGrid::get(level);
        const int n = 1 << level;
        CHECK(grid->cell_count() == 10 * n * n + 2);
        int pentagons = 0, hexagons = 0;
        for (int c = 0; c < grid->cell_count(); ++c) {
            if (grid->neighbor_count(c) == 5) ++pentagons;
            else if (grid->neighbor_count(c) == 6) ++hexagons;
        }
        CHECK(pentagons == 12);
        CHECK(pentagons + hexagons == grid->cell_count());
    }
    CHECK(HexGrid::cell_count_for_level(6) == 40962);
    CHECK(HexGrid::cell_count_for_level(7) == 163842);
    CHECK(HexGrid::cell_count_for_level(8) == 655362);
}

TEST_CASE("chart walks agree with cell_at across faces, corners and ties") {
    for (int level : {0, 3, 6}) {
        const auto grid = HexGrid::get(level);
        int previous = -1;
        Rng rng(41);
        for (int i = 0; i < 2000; ++i) {
            const Vec3 d = random_direction(rng);
            const int c = grid->cell_at(d);
            CHECK(grid->cell_near(d, previous) == c);
            const int e = grid->neighbor_begin(c) + i % grid->neighbor_count(c);
            const int n = grid->neighbor(e);
            CHECK(grid->cell_near(d, n) == c);
            for (Vec3 edge : {grid->center(c) + grid->center(n), grid->corner(grid->cell_corner(e))}) {
                CHECK(grid->cell_near(edge, c) == grid->cell_at(edge));
                CHECK(grid->cell_near(edge, n) == grid->cell_at(edge));
            }
            previous = c;
        }
    }
}

TEST_CASE("neighbors are symmetric, distinct and not self") {
    const auto grid = HexGrid::get(5);
    for (int c = 0; c < grid->cell_count(); ++c) {
        std::set<int> seen;
        for (int e = grid->neighbor_begin(c); e < grid->neighbor_end(c); ++e) {
            const int nb = grid->neighbor(e);
            CHECK(nb != c);
            CHECK(seen.insert(nb).second);
            bool back = false;
            for (int k = grid->neighbor_begin(nb); k < grid->neighbor_end(nb); ++k)
                back = back || grid->neighbor(k) == c;
            CHECK(back);
        }
    }
}

TEST_CASE("neighbors are ordered counter-clockwise and directions are unit tangents") {
    const auto grid = HexGrid::get(4);
    for (int c = 0; c < grid->cell_count(); ++c) {
        const int b = grid->neighbor_begin(c), cnt = grid->neighbor_count(c);
        for (int k = 0; k < cnt; ++k) {
            const Vec3 &p = grid->center(grid->neighbor(b + k));
            const Vec3 &q = grid->center(grid->neighbor(b + (k + 1) % cnt));
            const Vec3 &o = grid->center(c);
            CHECK(dot(cross(p - o, q - o), o) > 0.0);
            const double e = grid->neighbor_dir_east(b + k), n = grid->neighbor_dir_north(b + k);
            CHECK(std::sqrt(e * e + n * n) == doctest::Approx(1.0).epsilon(1e-4));
            CHECK(grid->neighbor_distance(b + k) > 0.0f);
            CHECK(grid->edge_length(b + k) > 0.0f);
        }
    }
}

TEST_CASE("cell areas sum to the sphere and vary little") {
    for (int level : {3, 6}) {
        const auto grid = HexGrid::get(level);
        double sum = 0.0, lo = 1e9, hi = 0.0;
        for (int c = 0; c < grid->cell_count(); ++c) {
            sum += grid->area(c);
            lo = std::min(lo, grid->area(c));
            hi = std::max(hi, grid->area(c));
        }
        CHECK(sum == doctest::Approx(4.0 * kPi).epsilon(1e-9));
        // Sine-weighted subdivision keeps the largest cell within 30% of the smallest.
        CHECK(hi / lo < 1.3);
        MESSAGE("level " << level << " max/min cell area ratio " << hi / lo);
    }
}

TEST_CASE("Euler characteristic of the cell complex is 2") {
    const auto grid = HexGrid::get(4);
    const long cells = grid->cell_count();
    const long corners = grid->corner_count();
    const long edges = grid->total_neighbor_entries() / 2;
    CHECK(cells - edges + corners == 2);
    // Each corner is shared by exactly three cells.
    CHECK(corners == 2 * cells - 4);
}

TEST_CASE("latitude and longitude match the center vector") {
    const auto grid = HexGrid::get(4);
    for (int c = 0; c < grid->cell_count(); ++c) {
        const double lat = grid->latitude(c), lon = grid->longitude(c);
        const Vec3 v{std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)};
        CHECK(angle_between(v, grid->center(c)) < 1e-5);
    }
}

TEST_CASE("cell_at returns the nearest center") {
    Rng rng(42);
    for (int level : {0, 1, 3, 5}) {
        const auto grid = HexGrid::get(level);
        for (int i = 0; i < 4000; ++i) {
            const Vec3 d = random_direction(rng);
            const int fast = grid->cell_at(d);
            const int slow = grid->cell_at_brute_force(d);
            if (fast != slow) {
                // Ties are acceptable: both must be equally near.
                CHECK(dot(d, grid->center(fast)) == doctest::Approx(dot(d, grid->center(slow))).epsilon(1e-12));
            }
        }
        // Every center maps to itself.
        for (int c = 0; c < grid->cell_count(); c += std::max(1, grid->cell_count() / 500))
            CHECK(grid->cell_at(grid->center(c)) == c);
    }
}

TEST_CASE("grid build is deterministic") {
    const HexGrid a(5), b(5);
    CHECK(a.fingerprint() == b.fingerprint());
    CHECK(a.fingerprint() != HexGrid(4).fingerprint());
}

TEST_CASE("parent and child links between levels") {
    const auto fine = HexGrid::get(5);
    const auto coarse = HexGrid::get(3);
    GridMapping map(fine, coarse);
    int total_children = 0;
    for (int c = 0; c < coarse->cell_count(); ++c) {
        CHECK(map.child_end(c) > map.child_begin(c));
        for (int e = map.child_begin(c); e < map.child_end(c); ++e) {
            CHECK(map.parent(map.child(e)) == c);
            ++total_children;
        }
    }
    CHECK(total_children == fine->cell_count());
    // Coarse centers are also fine centers when levels double the frequency.
    for (int c = 0; c < coarse->cell_count(); ++c) {
        const int f = fine->cell_at(coarse->center(c));
        CHECK(angle_between(fine->center(f), coarse->center(c)) < 1e-9);
        CHECK(map.parent(f) == c);
    }
    // Interpolation weights form a partition of unity and reproduce a linear field.
    std::vector<float> coarse_field(coarse->cell_count()), fine_field(fine->cell_count());
    for (int c = 0; c < coarse->cell_count(); ++c) coarse_field[c] = static_cast<float>(coarse->center(c).z);
    map.interpolate(coarse_field.data(), fine_field.data());
    double worst = 0.0;
    for (int f = 0; f < fine->cell_count(); ++f) {
        float wsum = 0.0f;
        for (int k = 0; k < 3; ++k) wsum += map.interp_weight(f, k);
        CHECK(wsum == doctest::Approx(1.0f).epsilon(1e-5));
        worst = std::max(worst, std::fabs(fine_field[f] - fine->center(f).z));
    }
    CHECK(worst < 0.02);
    // Restriction of a constant is that constant.
    std::vector<float> ones(fine->cell_count(), 3.0f), out(coarse->cell_count());
    map.restrict_mean(ones.data(), out.data());
    for (float v : out) CHECK(v == doctest::Approx(3.0f));
}

TEST_CASE("level 8 build time" * doctest::skip(false)) {
    const auto t0 = std::chrono::steady_clock::now();
    const HexGrid grid(8);
    const auto t1 = std::chrono::steady_clock::now();
    CHECK(grid.cell_count() == 655362);
    MESSAGE("level 8 grid build: " << std::chrono::duration<double, std::milli>(t1 - t0).count() << " ms");
    Rng rng(7);
    const int samples = 200000;
    const auto t2 = std::chrono::steady_clock::now();
    long sink = 0;
    for (int i = 0; i < samples; ++i) sink += grid.cell_at(random_direction(rng));
    const auto t3 = std::chrono::steady_clock::now();
    CHECK(sink > 0);
    MESSAGE("level 8 cell_at: " << std::chrono::duration<double, std::nano>(t3 - t2).count() / samples << " ns per lookup");
    for (int i = 0; i < 300; ++i) {
        const Vec3 d = random_direction(rng);
        const int fast = grid.cell_at(d), slow = grid.cell_at_brute_force(d);
        CHECK(dot(d, grid.center(fast)) == doctest::Approx(dot(d, grid.center(slow))).epsilon(1e-12));
    }
}
