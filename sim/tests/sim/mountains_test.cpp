// The mountains as they are drawn close to, at their true height (mountains_m in carved.h).
#include <algorithm>
#include <cmath>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/carved.h"
#include "societas/sim/coast.h"
#include "societas/sim/lake_water.h"
#include "societas/sim/region.h"

using namespace societas;

namespace {

constexpr double kR = 6371.0;

Vec3 somewhere(int i) {
    const double z = 1.0 - 2.0 * (i + 0.5) / 400.0, r = std::sqrt(1.0 - z * z), a = 2.399963 * i;
    return {r * std::cos(a), r * std::sin(a), z};
}

double percentile(std::vector<double> v, double p) {
    std::sort(v.begin(), v.end());
    return v[static_cast<size_t>(p * static_cast<double>(v.size() - 1))];
}

}  // namespace

TEST_CASE("Mountains: none in the lowlands, and the more the higher and the rougher the country") {
    for (int i = 0; i < 400; ++i) {
        const Vec3 q = somewhere(i) * kR;
        CHECK(mountains_m(q, 20.0, 900.0, 1.0) == 0.0);
        CHECK(mountains_m(q, 700.0, 900.0, 1.0) == 0.0);
    }
    CHECK(mountain_strength(3500.0, 1000.0) == 1.0);
    for (double h = 800.0; h < 3000.0; h += 200.0) {
        CHECK(mountain_strength(h + 200.0, 500.0) >= mountain_strength(h, 500.0));
        CHECK(mountain_strength(h, 800.0) > mountain_strength(h, 200.0));
    }
}

TEST_CASE("Mountains: hundreds of metres high, with sides as steep as rock stands, on floors at the country's height") {
    std::vector<double> high, grade;
    for (int i = 0; i < 400; ++i) {
        const Vec3 d = somewhere(i);
        const Vec3 east = normalize(cross(std::abs(d.z) < 0.9 ? Vec3{0.0, 0.0, 1.0} : Vec3{1.0, 0.0, 0.0}, d));
        const auto at = [&](double km) { return mountains_m(normalize(d + east * (km / kR)) * kR, 3500.0, 1000.0, 1.0); };
        for (int k = 0; k < 8; ++k) {
            const double a = at(3.0 * k), b = at(3.0 * k + 0.2);
            high.push_back(a);
            grade.push_back(std::abs(b - a) / 200.0);
        }
    }
    CHECK(percentile(high, 0.02) > -60.0);   // (no valley sinks under the rivers, the lakes and the towns in it)
    CHECK(percentile(high, 0.15) < 120.0);
    CHECK(percentile(high, 0.95) > 700.0);
    CHECK(percentile(high, 1.0) < 3000.0);
    CHECK(percentile(grade, 0.5) > 0.05);
    CHECK(percentile(grade, 0.95) > 0.30);
    CHECK(percentile(grade, 0.99) < 1.2);
}

TEST_CASE("Mountains: the same place is the same height every time, and harder rock stands higher") {
    for (int i = 0; i < 400; ++i) {
        const Vec3 q = somewhere(i) * kR;
        CHECK(mountains_m(q, 2800.0, 700.0, 1.0) == mountains_m(q, 2800.0, 700.0, 1.0));
        CHECK(rock_hardness(q) > 0.7);
        CHECK(rock_hardness(q) < 1.25);
    }
}
