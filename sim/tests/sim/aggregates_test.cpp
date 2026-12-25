// Simulation Pace, path 3: regions far from the view live as aggregates
// (sim/aggregates.h, docs/sprints/simulation-pace.md).
#include <string>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

// A village near the view and one far across the continent (about 2,400 km).
struct TwoEnds {
    Land land;
    SocietyWorld world;
    Species sp;
    Society s;
    int32_t near_id = -1, far_id = -1;
    Vec3 near_at, far_at;

    TwoEnds(double far_people = 300.0, double far_stores = 1.0) {
        land.world(world);
        sp = species_at(land);
        s = farming_society(world, sp);
        s.challenges = {};
        near_id = add_group(s, world, land.at(-1200.0, 0.0), 300.0, 1.0).id;
        far_id = add_group(s, world, land.at(1200.0, 0.0), far_people, far_stores).id;
        near_at = world.grid().center(s.group(near_id)->cell);
        far_at = world.grid().center(s.group(far_id)->cell);
    }
    const Group &near() const { return *s.group(near_id); }
    const Group &far() const { return *s.group(far_id); }
};

}  // namespace

TEST_CASE("with no view, every village is simulated in full") {
    TwoEnds t;
    run(t.s, t.world, t.sp, 2.0);
    CHECK_FALSE(t.s.aggregates.any);
    CHECK_FALSE(t.near().merged);
    CHECK_FALSE(t.far().merged);
}

TEST_CASE("a region far from the view lives as an aggregate, its village where it was") {
    TwoEnds t;
    aggregates::set_view(t.s, t.world, true, t.near_at);
    const int far_cell = t.far().cell;
    const double far_people = t.far().population;
    run(t.s, t.world, t.sp, 10.0);
    REQUIRE(t.s.group(t.far_id));
    CHECK(t.s.aggregates.any);
    CHECK_FALSE(t.near().merged);
    CHECK(t.far().merged);
    CHECK(aggregates::merged_at(t.s, t.world, t.far_at));
    CHECK_FALSE(aggregates::merged_at(t.s, t.world, t.near_at));
    // It stays put and keeps living: its people change with its harvests.
    CHECK(t.far().cell == far_cell);
    CHECK(t.far().population != doctest::Approx(far_people));
    CHECK(t.far().population > 0.0);
    // No voices speak from it.
    for (const Voice &v : t.s.voices) {
        INFO(v.years, " ", voice_topic_name(v.topic), " ", v.text);
        CHECK(v.group != t.far_id);
    }

    // The view comes near: the same village is in full at once, where it was.
    aggregates::set_view(t.s, t.world, true, t.far_at);
    CHECK_FALSE(t.far().merged);
    CHECK(t.far().cell == far_cell);
    CHECK_FALSE(aggregates::merged_at(t.s, t.world, t.far_at));
    run(t.s, t.world, t.sp, 1.0);
    CHECK_FALSE(t.far().merged);
    CHECK(t.near().merged);  // and the village it left behind is now far
}

TEST_CASE("a tool can be used only near the view") {
    TwoEnds t;
    aggregates::set_view(t.s, t.world, true, t.near_at);
    run(t.s, t.world, t.sp, 1.0);
    REQUIRE(t.far().merged);
    const std::string far = out_of_reach(t.s, t.world, PlayerTool::Rain, t.far_at);
    CHECK(far.find("Too far from the view") == 0);
    CHECK(out_of_reach(t.s, t.world, PlayerTool::Rain, t.near_at).empty());
}

TEST_CASE("an event wakes the region it lands in") {
    TwoEnds t;
    aggregates::set_view(t.s, t.world, true, t.near_at);
    run(t.s, t.world, t.sp, 1.0);
    REQUIRE(t.far().merged);
    // News that does not change the land leaves it as it is.
    RecordEntry quiet;
    quiet.kind = RecordKind::Myth;
    quiet.years = t.s.season_start_years;
    quiet.has_place = true;
    quiet.place = t.far_at;
    t.s.add(quiet);
    run(t.s, t.world, t.sp, 0.25);
    CHECK(t.far().merged);
    // The ground moving there brings it back in full, for a while.
    RecordEntry quake;
    quake.kind = RecordKind::Upheaval;
    quake.years = t.s.season_start_years;
    quake.has_place = true;
    quake.place = t.far_at;
    t.s.add(quake);
    run(t.s, t.world, t.sp, 0.25);
    CHECK_FALSE(t.far().merged);
    run(t.s, t.world, t.sp, aggregates::kWakeYears - 2.0);
    CHECK_FALSE(t.far().merged);
    run(t.s, t.world, t.sp, 3.0);
    CHECK(t.far().merged);
}

TEST_CASE("famine in an aggregate region enters the record") {
    // Far more people than the land and their stores can feed.
    TwoEnds t(200000.0, 0.0);
    aggregates::set_view(t.s, t.world, true, t.near_at);
    run(t.s, t.world, t.sp, 2.0);
    REQUIRE(t.far().merged);
    const RecordEntry *famine = nullptr;
    for (const RecordEntry &e : t.s.record)
        if (e.kind == RecordKind::Survival && e.title.find("Famine in the lands around") == 0) famine = &e;
    REQUIRE(famine);
    CHECK(famine->has_place);
    CHECK(t.far().population < 200000.0);
}

TEST_CASE("an aggregate's villages save and load as any other") {
    TwoEnds t;
    aggregates::set_view(t.s, t.world, true, t.near_at);
    run(t.s, t.world, t.sp, 3.0);
    REQUIRE(t.far().merged);
    ByteWriter bytes;
    t.s.save(bytes);
    ByteReader reader(bytes.bytes().data(), bytes.bytes().size());
    Society restored;
    REQUIRE(restored.load(reader, t.world.grid().cell_count()));
    REQUIRE(reader.at_end());
    const Group *g = restored.group(t.far_id);
    REQUIRE(g);
    CHECK(g->cell == t.far().cell);
    CHECK(g->population == doctest::Approx(t.far().population));
    CHECK(g->stores == doctest::Approx(t.far().stores));
    CHECK_FALSE(g->merged);  // a loaded game sets its view again
    CHECK_FALSE(restored.aggregates.any);
}

TEST_CASE("a crowded village in an aggregate region founds a village on free land near by") {
    TwoEnds t;
    {
        // Crowded: twice the people its land can take.
        Group &far = *t.s.group(t.far_id);
        far.population *= 2.0 * people::kSplitCrowding / detail::crowding(t.world, far);
        far.stores = far.population;
    }
    aggregates::set_view(t.s, t.world, true, t.near_at);
    run(t.s, t.world, t.sp, 3.0);
    REQUIRE(t.far().merged);
    int founded = 0;
    for (const Group &g : t.s.groups) {
        if (g.parent != t.far_id) continue;
        ++founded;
        // Settled as its parent lives, an aggregate's village like it.
        CHECK(g.merged);
        CHECK(g.survival.home == t.far().survival.home);
        CHECK(g.way == t.far().way);
        CHECK(t.world.distance_km(t.far().cell, g.cell) < 600.0);
    }
    CHECK(founded >= 1);
}

TEST_CASE("the land in full follows how far the screen reaches, up to a cap") {
    TwoEnds t;
    // The view about 950 km from the far village and 1,450 km from the near one.
    const Vec3 view = t.world.grid().center(t.land.at(250.0, 0.0));
    aggregates::set_view(t.s, t.world, true, view);
    run(t.s, t.world, t.sp, 1.0);
    REQUIRE(t.far().merged);
    REQUIRE(t.near().merged);
    // Zoomed out until the screen reaches past the far village: in full at once, and it stays so.
    aggregates::set_view(t.s, t.world, true, view, 1000.0);
    CHECK_FALSE(t.far().merged);
    run(t.s, t.world, t.sp, 1.0);
    CHECK_FALSE(t.far().merged);
    // Zoomed out to the whole globe: the reach counts only to kMaxReachKm, so the near village stays an aggregate.
    aggregates::set_view(t.s, t.world, true, view, 8000.0);
    CHECK(t.s.aggregates.near_km == doctest::Approx(aggregates::kMaxReachKm + aggregates::kMarginKm));
    run(t.s, t.world, t.sp, 1.0);
    CHECK_FALSE(t.far().merged);
    CHECK(t.near().merged);
    // Zoomed in again: an aggregate once its region is past the edge.
    aggregates::set_view(t.s, t.world, true, view, 0.0);
    run(t.s, t.world, t.sp, 0.25);
    CHECK(t.far().merged);
}

TEST_CASE("a band caught in an aggregate region still settles into a village off screen") {
    TwoEnds t(120.0, 0.15);
    Group &far = *t.s.group(t.far_id);
    far.survival = Survival{};
    far.survival.home = Home::Band;
    far.way = Way::Foraging;
    aggregates::set_view(t.s, t.world, true, t.near_at);
    run(t.s, t.world, t.sp, 25.0);
    REQUIRE(t.s.group(t.far_id));
    CHECK(t.far().merged);
    CHECK(t.far().survival.home == Home::Village);
}
