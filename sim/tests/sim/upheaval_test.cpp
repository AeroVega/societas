// Restless Ground in Part 2 (sim/upheaval.h): the ground's calendar, the
// cold summers from real volcanoes, the player's easing, and the record.
#include <algorithm>
#include <cmath>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "societas/sim/upheaval.h"

using namespace societas;

namespace {

GroundMap one_volcano(double interval, double great_share, double lat_deg = 40.0) {
    GroundMap g;
    Volcano v;
    v.id = 0;
    const double lat = lat_deg * kPi / 180.0;
    v.at = Vec3{std::cos(lat), 0.0, std::sin(lat)};
    v.interval_years = interval;
    v.great_share = great_share;
    g.volcanoes.push_back(v);
    return g;
}

void committed(Simulation &sim, uint64_t seed) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 7;
    cfg.climate_level = 5;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
}

void run_years(Simulation &sim, double years) {
    const double end = sim.time_years() + years;
    while (sim.time_years() < end) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
    }
}

}  // namespace

TEST_CASE("each volcano keeps its own calendar: one event a slot, the same every time, none before the people settle") {
    const GroundMap g = one_volcano(500.0, 0.3);
    for (int64_t slot = 0; slot < 40; ++slot) {
        const Upheaval a = upheaval_in_slot(7, g, UpheavalKind::Eruption, 0, slot);
        const Upheaval b = upheaval_in_slot(7, g, UpheavalKind::Eruption, 0, slot);
        CHECK(a.years == b.years);
        CHECK(a.size == b.size);
        CHECK(a.size >= 1);
        CHECK(a.size <= 2);
    }
    // Over a long span: about one in each interval, and some of them great.
    const auto all = upheavals_between(7, g, {}, UpheavalKind::Eruption, 0, 0.0, 50000.0);
    CHECK(all.size() >= 90);
    CHECK(all.size() <= 110);
    const auto great = std::count_if(all.begin(), all.end(), [](const Upheaval &u) { return u.size >= 2; });
    CHECK(great > 10);
    CHECK(great < 50);
    for (size_t i = 1; i < all.size(); ++i) CHECK(all[i].years > all[i - 1].years);
    // No two closer than a fifth of the interval: never twice in a lifetime by chance.
    for (size_t i = 1; i < all.size(); ++i) CHECK(all[i].years - all[i - 1].years > 0.2 * 500.0);
    // The people's first lifetimes are quiet.
    for (const Upheaval &u : all) CHECK(u.years >= upheaval::kQuietOpeningYears);
    // Another seed, another calendar.
    const auto other = upheavals_between(8, g, {}, UpheavalKind::Eruption, 0, 0.0, 50000.0);
    CHECK(other.front().years != all.front().years);
}

TEST_CASE("an eased event never comes, and the calendar goes on after it") {
    const GroundMap g = one_volcano(400.0, 0.2);
    const Upheaval first = next_upheaval(3, g, {}, UpheavalKind::Eruption, 0, 0.0);
    REQUIRE(first.feature == 0);
    GroundMark m;
    m.kind = UpheavalKind::Eruption;
    m.feature = 0;
    m.slot = first.slot;
    m.eased = true;
    const std::vector<GroundMark> marks{m};
    const Upheaval after = next_upheaval(3, g, marks, UpheavalKind::Eruption, 0, 0.0);
    REQUIRE(after.feature == 0);
    CHECK(after.slot == first.slot + 1);
    CHECK(after.years > first.years);
    const auto span = upheavals_between(3, g, marks, UpheavalKind::Eruption, 0, 0.0, first.years + 1.0);
    CHECK(span.empty());
    // Marks are saved whole.
    ByteWriter w;
    m.save(w);
    ByteReader r(w.bytes().data(), w.bytes().size());
    GroundMark back;
    REQUIRE(back.load(r));
    CHECK(back.slot == m.slot);
    CHECK(back.eased);
}

TEST_CASE("a great eruption cools its own hemisphere for a summer or two; from the tropics, both") {
    // Every eruption great, so the first one decides.
    for (const double lat : {40.0, -40.0, 5.0}) {
        const GroundMap g = one_volcano(300.0, 1.0, lat);
        const Upheaval u = next_upheaval(11, g, {}, UpheavalKind::Eruption, 0, 0.0);
        REQUIRE(u.size == 2);
        const int32_t year = static_cast<int32_t>(std::floor(u.years)) + 1;
        const VolcanicCold cold = volcanic_cold(11, g, {}, year);
        INFO("latitude " << lat << ", eruption " << u.years << ", year " << year);
        CHECK(cold.volcano == 0);
        if (lat > upheaval::kTropicsDeg) {
            CHECK(cold.north_c >= upheaval::kColdMinC * 0.5);
            CHECK(cold.south_c == 0.0);
        } else if (lat < -upheaval::kTropicsDeg) {
            CHECK(cold.south_c >= upheaval::kColdMinC * 0.5);
            CHECK(cold.north_c == 0.0);
        } else {
            CHECK(cold.north_c > 0.0);
            CHECK(cold.south_c > 0.0);
        }
        CHECK(std::max(cold.north_c, cold.south_c) <= upheaval::kColdMaxC);
        // Long before it, nothing.
        const VolcanicCold calm = volcanic_cold(11, g, {}, static_cast<int32_t>(u.years) - 100);
        CHECK(calm.north_c == 0.0);
        CHECK(calm.south_c == 0.0);
    }
    // Eased away, the cold summer never comes either.
    const GroundMap g = one_volcano(300.0, 1.0, 40.0);
    const Upheaval u = next_upheaval(11, g, {}, UpheavalKind::Eruption, 0, 0.0);
    GroundMark m;
    m.feature = 0;
    m.slot = u.slot;
    m.eased = true;
    const VolcanicCold eased = volcanic_cold(11, g, {m}, static_cast<int32_t>(std::floor(u.years)) + 1);
    CHECK(eased.north_c == 0.0);
}

TEST_CASE("Part 2 lives on the frozen plates: volcanic ground, the calendar, easing it, saved and replayed the same") {
    Simulation a;
    committed(a, 4);  // a homeland with a fault about 110 km away (seeds 1 to 8 scanned)
    const GroundMap *g = a.ground();
    REQUIRE(g != nullptr);
    MESSAGE("volcanoes " << g->volcanoes.size() << ", faults " << g->faults.size());
    REQUIRE_FALSE(g->volcanoes.empty());
    REQUIRE(g->soil.size() == static_cast<size_t>(a.grid().cell_count()));
    CHECK(*std::max_element(g->soil.begin(), g->soil.end()) > 0.5f);
    for (const Volcano &v : g->volcanoes) CHECK(g->soil[v.cell] > 0.3f);
    run_years(a, 20.0);

    // The ease tool: out of reach far from the known land, and its preview changes nothing.
    const uint64_t hash = a.state_hash();
    const Vec3 far = -a.species().origin;
    const EasePlan away = a.plan_ease(far);
    CHECK_FALSE(away.valid);
    CHECK_FALSE(away.reason.empty());
    // Aimed at the nearest volcano or fault to the people (if one is in reach).
    double best = 1e9;
    Vec3 target = a.species().origin;
    for (const Volcano &v : g->volcanoes) {
        const double km = angle_between(v.at, a.species().origin) * g->radius_km;
        if (km < best) {
            best = km;
            target = v.at;
        }
    }
    for (const Fault &f : g->faults)
        for (const Vec3 &p : f.points) {
            const double km = angle_between(p, a.species().origin) * g->radius_km;
            if (km + 25.0 < best) {
                best = km;
                target = p;
            }
        }
    const EasePlan plan = a.plan_ease(target);
    CHECK(a.state_hash() == hash);
    MESSAGE("nearest restless ground " << best << " km; mana " << a.society().mana << "; plan: " << plan.reason
                                       << plan.summary << " cost " << plan.cost);
    REQUIRE(plan.valid);
    {
        CHECK(plan.cost > 0.0);
        CHECK(plan.next_years >= a.society().season_start_years);
        CHECK_FALSE(plan.summary.empty());
        if (plan.affordable) {
            const double mana = a.society().mana;
            a.apply(Command::ease_ground(target));
            CHECK(a.society().mana == doctest::Approx(mana - plan.cost));
            CHECK(std::any_of(a.society().ground_marks.begin(), a.society().ground_marks.end(),
                              [&](const GroundMark &m) { return m.eased && m.feature == plan.feature; }));
            const EasePlan again = a.plan_ease(target);
            CHECK((!again.valid || again.next_years > plan.next_years));
        }
    }

    // Saved and reopened, the ground and its marks go on the same.
    run_years(a, 30.0);
    const std::vector<uint8_t> bytes = a.save();
    Simulation b;
    std::string error;
    REQUIRE(b.load(bytes.data(), bytes.size(), error));
    CHECK(b.state_hash() == a.state_hash());
    CHECK(b.society().ground_marks.size() == a.society().ground_marks.size());
    run_years(a, 40.0);
    run_years(b, 40.0);
    CHECK(b.state_hash() == a.state_hash());
}
