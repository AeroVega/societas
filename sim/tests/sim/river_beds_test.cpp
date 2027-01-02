#include <doctest/doctest.h>

#include <vector>

#include "societas/sim/region.h"
#include "societas/sim/river_beds.h"

using namespace societas;
using river_beds::Reach;

namespace {

// A reach of 30 km from one cell to another, its bed laid evenly between two heights.
Reach reach(int from, int to, double high, double low, double country = 1e9) {
    Reach r;
    r.from = from;
    r.to = to;
    for (int i = 0; i <= 30; ++i) {
        r.km.push_back(i);
        r.bed_m.push_back(high + (low - high) * i / 30.0);
        r.most_m.push_back(country);
    }
    return r;
}

void check_never_rises(const Reach &r) {
    for (size_t i = 1; i < r.bed_m.size(); ++i) CHECK(r.bed_m[i] <= r.bed_m[i - 1] + 1e-9);
}

const std::vector<float> kNoLakes(8, -1.0f);

}  // namespace

TEST_CASE("River beds: one the country can carry stays as it was laid") {
    std::vector<Reach> rivers{reach(0, 1, 300.0, 200.0), reach(1, 2, 200.0, 0.0)};
    const std::vector<Reach> laid = rivers;
    river_beds::settle(rivers, kNoLakes);
    for (size_t i = 0; i < rivers.size(); ++i) CHECK(rivers[i].bed_m == laid[i].bed_m);
}

TEST_CASE("River beds: a hollow on the way takes the river down for good, in the next reach too") {
    std::vector<Reach> rivers{reach(1, 2, 200.0, 100.0), reach(0, 1, 300.0, 200.0)};  // (in any order)
    for (size_t i = 20; i < 24; ++i) rivers[1].most_m[i] = 120.0;
    river_beds::settle(rivers, kNoLakes);
    for (const Reach &r : rivers) check_never_rises(r);
    CHECK(rivers[1].bed_m[10] == doctest::Approx(300.0 - 1000.0 / 30.0));  // as it was, above the hollow
    CHECK(rivers[1].bed_m.back() == 120.0);
    CHECK(rivers[0].bed_m.front() == 120.0);
    CHECK(rivers[0].bed_m.back() == 100.0);
}

TEST_CASE("River beds: a stream comes down to the river it joins, where another has cut that lower") {
    std::vector<Reach> rivers{reach(0, 2, 300.0, 200.0), reach(1, 2, 300.0, 200.0), reach(2, 3, 200.0, 0.0)};
    for (double &m : rivers[0].most_m) m = 150.0;
    river_beds::settle(rivers, kNoLakes);
    for (const Reach &r : rivers) check_never_rises(r);
    CHECK(rivers[2].bed_m.front() == 150.0);
    CHECK(rivers[1].bed_m.back() == 150.0);
    CHECK(rivers[1].bed_m[20] == doctest::Approx(300.0 - 2000.0 / 30.0));
}

TEST_CASE("River beds: a river into a lake never lies below it, and one out of it starts at its level") {
    std::vector<float> lakes = kNoLakes;
    lakes[2] = 180.0f;
    std::vector<Reach> rivers{reach(0, 1, 300.0, 200.0, 150.0), reach(1, 2, 200.0, 180.0, 150.0), reach(2, 3, 180.0, 0.0)};
    river_beds::settle(rivers, lakes);
    for (const Reach &r : rivers) check_never_rises(r);
    CHECK(rivers[0].bed_m.back() >= 180.0);
    CHECK(rivers[1].bed_m.back() == 180.0);
    CHECK(rivers[2].bed_m.front() == 180.0);
}

TEST_CASE("River beds: what goes underground does not lower what comes up beyond, and a waterfall keeps its drop") {
    std::vector<Reach> rivers{reach(0, 1, 100.0, 50.0), reach(1, 2, 400.0, 300.0), reach(2, 3, 260.0, 0.0)};
    rivers[0].sunk = true;
    rivers[1].fall_km = 15.0;
    rivers[1].fall_m = 40.0;
    river_beds::settle(rivers, kNoLakes);
    CHECK(rivers[1].bed_m.front() == 400.0);
    CHECK(rivers[1].bed_m.back() == 300.0);  // (as if the fall were not there: 260 below it)
    CHECK(rivers[2].bed_m.front() == 260.0);
}

TEST_CASE("River beds: the higher a bed, the higher the floor of its channel") {
    double last = -1.0;
    for (double bed = 0.0; bed < 6000.0; bed += 0.5) {
        const double floor = bed - channel_cut_m(bed);
        CHECK(floor > last);
        last = floor;
        CHECK(bed_of_floor_m(floor) == doctest::Approx(bed).epsilon(1e-4));
    }
}

TEST_CASE("River beds: one that wades through a lake on its way comes in level with it, and is free of it beyond") {
    std::vector<Reach> rivers{reach(0, 1, 300.0, 200.0), reach(1, 2, 200.0, 100.0)};
    rivers[1].least_m.assign(rivers[1].bed_m.size(), -1.0);
    rivers[1].least_m[10] = 190.0;
    for (double &m : rivers[0].most_m) m = 180.0;
    river_beds::settle(rivers, kNoLakes);
    for (const Reach &r : rivers) check_never_rises(r);
    CHECK(rivers[0].bed_m.back() >= 190.0);
    CHECK(rivers[1].bed_m[10] == 190.0);
    CHECK(rivers[1].bed_m.back() == 100.0);
}

TEST_CASE("River beds: a waterfall is no higher than the river stands over the water it comes to") {
    std::vector<Reach> rivers{reach(0, 1, 20.0, 40.0), reach(0, 1, 100.0, 40.0)};
    for (Reach &r : rivers) {
        r.fall_km = 15.0;
        r.fall_m = 40.0;
    }
    std::vector<Reach> low{rivers[0]}, high{rivers[1]};
    river_beds::settle(low, kNoLakes);
    CHECK(low[0].fall_m == 20.0);
    check_never_rises(low[0]);
    CHECK(low[0].bed_m.front() == 20.0);
    river_beds::settle(high, kNoLakes);
    CHECK(high[0].fall_m == 40.0);
}
