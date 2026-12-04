// The mini maps' lookup from flat-map pixels to the smooth globe.
#include <cmath>

#include "doctest/doctest.h"
#include "societas/sim/globe_mesh.h"

using namespace societas;

TEST_CASE("every map pixel blends three cells around its own place on the globe") {
    const auto grid = HexGrid::get(5);
    const int w = 128, h = 64;
    const MapLookup m = build_map_lookup(*grid, w, h);
    REQUIRE(m.width == w);
    REQUIRE(m.height == h);
    REQUIRE(m.cells.size() == static_cast<size_t>(w * h * 3));
    // Half the angle between neighbouring cell centres, roughly.
    const double cell = 1.2 * std::sqrt(4.0 * kPi / grid->cell_count());
    double worst = 0.0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const double lat = kPi / 2.0 - (y + 0.5) / h * kPi;
            const double lon = -kPi + (x + 0.5) / w * 2.0 * kPi;
            const Vec3 d{std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)};
            const size_t o = 3 * (static_cast<size_t>(y) * w + x);
            double sum = 0.0;
            Vec3 blend{0.0, 0.0, 0.0};
            for (int i = 0; i < 3; ++i) {
                const int c = m.cells[o + i];
                REQUIRE(c >= 0);
                REQUIRE(c < grid->cell_count());
                CHECK(m.weights[o + i] >= 0.0f);
                sum += m.weights[o + i];
                blend = blend + grid->center(c) * m.weights[o + i];
            }
            CHECK(sum == doctest::Approx(1.0).epsilon(1e-5));
            // The blend of the three centres lands on the pixel's own direction.
            const double angle = std::acos(std::min(1.0, dot(normalize(blend), d)));
            worst = std::max(worst, angle);
        }
    }
    CHECK(worst < 0.1 * cell);
}
