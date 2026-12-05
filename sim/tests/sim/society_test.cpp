// Part 2's first slice (sprint 5): mana, paid rain, the harvest on the dry
// plain and the one award for the society's first harvest.
#include <algorithm>
#include <cmath>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

constexpr int kSpeedYear = 4;     // 1 year per second: 30 ticks a year
constexpr int kSpeedDecade = 5;   // 10 years per second

void committed(Simulation &sim, uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
}

void run_years(Simulation &sim, int speed, double years) {
    sim.apply(Command::set_speed(speed));
    sim.apply(Command::set_paused(false));
    const double end = sim.time_years() + years;
    while (sim.time_years() < end) sim.step();
}

int count(const Society &s, ChronicleKind kind) {
    return static_cast<int>(std::count_if(s.chronicle.begin(), s.chronicle.end(),
                                          [&](const ChronicleEntry &e) { return e.kind == kind; }));
}

}  // namespace

TEST_CASE("paid rain falls off smoothly from its centre to its edge") {
    const double R = 6371.0;
    const Vec3 c = normalize(Vec3{1.0, 0.2, 0.3});
    auto at_km = [&](double km) {
        Vec3 east = normalize(cross(Vec3{0.0, 0.0, 1.0}, c));
        const double a = km / R;
        return normalize(c * std::cos(a) + east * std::sin(a));
    };
    CHECK(rain_total_mm(c, c, R) == doctest::Approx(society::kRainPeakMm));
    CHECK(rain_total_mm(c, at_km(125.0), R) == doctest::Approx(society::kRainPeakMm * 0.5625).epsilon(1e-3));
    CHECK(rain_total_mm(c, at_km(249.0), R) < 5.0);
    CHECK(rain_total_mm(c, at_km(260.0), R) == 0.0);
    double last = 1e9;
    for (double km = 0.0; km < 260.0; km += 10.0) {
        const double v = rain_total_mm(c, at_km(km), R);
        CHECK(v <= last);
        last = v;
    }
}

TEST_CASE("a rain's clouds last its year; its wet ground fades after") {
    RainEvent r;
    r.start_years = 10.0;
    r.end_years = 11.0;
    CHECK(rain_clouds_shown(r, 9.9) == 0.0);
    CHECK(rain_clouds_shown(r, 10.5) == doctest::Approx(1.0));
    CHECK(rain_clouds_shown(r, 11.2) == 0.0);
    CHECK(rain_wet_shown(r, 10.5) == doctest::Approx(1.0));
    CHECK(rain_wet_shown(r, 11.25) > 0.2);
    CHECK(rain_wet_shown(r, 11.0 + society::kWetLingerYears + 0.01) == 0.0);
    CHECK(rain_share_between(r, 10.0, 11.0) == doctest::Approx(1.0));
    CHECK(rain_share_between(r, 10.5, 11.5) == doctest::Approx(0.5));
    CHECK(rain_share_between(r, 11.0, 12.0) == 0.0);
}

TEST_CASE("the plain's weather is seeded: ordinary years, and a wet one about every twelve") {
    int wet = 0;
    const int years = 2400;
    for (int y = 0; y < years; ++y) {
        const double w = weather_factor(42, y);
        CHECK(w >= 0.8);
        CHECK(w <= 1.7);
        if (w >= 1.45) ++wet;
        CHECK(weather_factor(42, y) == w);
    }
    const double share = static_cast<double>(wet) / years;
    MESSAGE("wet years: ", share);
    CHECK(share > 0.06);
    CHECK(share < 0.11);
    CHECK(weather_factor(42, 3) != weather_factor(43, 3));
}

TEST_CASE("rain costs mana, and is refused without it or before the commit") {
    WorldConfig cfg;
    cfg.use_presets = true;
    cfg.grid_level = 5;
    cfg.climate_level = 3;
    Simulation before;
    std::string error;
    REQUIRE(before.create(cfg, error));
    before.apply(Command::rain(Vec3{1.0, 0.0, 0.0}));
    CHECK(before.society().rains.empty());

    Simulation sim;
    committed(sim);
    CHECK(sim.society().mana == society::kStartMana);
    sim.apply(Command::rain(sim.species().plain));
    REQUIRE(sim.society().rains.size() == 1);
    CHECK(sim.society().mana == society::kStartMana - society::kRainCost);
    CHECK(sim.society().rains[0].end_years - sim.society().rains[0].start_years == society::kRainYears);
    CHECK(count(sim.society(), ChronicleKind::Rain) == 1);
    sim.apply(Command::rain(sim.species().plain));  // no mana left
    CHECK(sim.society().rains.size() == 1);
    CHECK(sim.society().mana == society::kStartMana - society::kRainCost);
}

TEST_CASE("rain over the dry plain brings the first harvest, which earns mana once") {
    Simulation sim;
    committed(sim);
    const Species &sp = sim.species();
    MESSAGE("plain: ", sp.plain_where, ", ", sp.plain_rain_mm, " mm of ", sp.grain_need_mm, " mm");
    REQUIRE(sp.plain_rain_mm < sp.grain_need_mm);
    sim.apply(Command::rain(sp.plain));
    run_years(sim, kSpeedYear, 1.05);
    REQUIRE(sim.society().harvests.size() == 1);
    const Harvest &h = sim.society().harvests[0];
    CHECK(h.player_mm == doctest::Approx(society::kRainPeakMm));
    CHECK(h.need_mm == sp.grain_need_mm);
    REQUIRE(h.bountiful());
    CHECK(sim.society().first_harvest_years == doctest::Approx(sp.emerged_years + 1.0));
    CHECK(sim.society().mana == society::kStartMana - society::kRainCost + society::kFirstHarvestMana);
    CHECK(count(sim.society(), ChronicleKind::Mana) == 1);
    // Later good harvests are history too, but earn nothing more.
    run_years(sim, kSpeedDecade, 60.0);
    CHECK(sim.society().mana == society::kStartMana - society::kRainCost + society::kFirstHarvestMana);
    CHECK(count(sim.society(), ChronicleKind::Mana) == 1);
    // The rain has long dried.
    CHECK(sim.society().rains.empty());
}

TEST_CASE("a rain spanning two harvest years counts in both, even at 10 years a second") {
    Simulation sim;
    committed(sim);
    // Half a year in, then rain: half of it falls in each harvest year.
    run_years(sim, kSpeedYear, 0.5);
    sim.apply(Command::rain(sim.species().plain));
    run_years(sim, kSpeedDecade, 4.0);  // ticks of a third of a year pass the rain's end and both harvests
    const auto &hs = sim.society().harvests;
    REQUIRE(hs.size() >= 2);
    const double total = hs[0].player_mm + hs[1].player_mm;
    CHECK(hs[0].player_mm > 100.0);
    CHECK(hs[1].player_mm > 100.0);
    CHECK(total == doctest::Approx(society::kRainPeakMm).epsilon(0.01));
    CHECK(sim.society().rains.empty());
}

TEST_CASE("rain far from the plain does not water it") {
    Simulation sim;
    committed(sim);
    const Vec3 far = -sim.species().plain;
    sim.apply(Command::rain(far));
    run_years(sim, kSpeedYear, 1.05);
    REQUIRE(sim.society().harvests.size() == 1);
    CHECK(sim.society().harvests[0].player_mm == 0.0);
}

TEST_CASE("watching alone, a wet year brings the first harvest") {
    Simulation sim;
    committed(sim);
    const Species &sp = sim.species();
    // Every wet year (1.45 to 1.7 times the normal rain) is enough on the
    // plain, and no normal year (at most 1.15 times).
    REQUIRE(sp.plain_rain_mm * 1.45 >= sp.grain_need_mm - 1e-9);
    REQUIRE(sp.plain_rain_mm * 1.15 < sp.grain_need_mm);
    run_years(sim, kSpeedDecade, 120.0);
    const Society &s = sim.society();
    CHECK(s.year_index >= 119);
    REQUIRE(s.first_harvest_years > 0.0);
    MESSAGE("first harvest after ", s.first_harvest_years - sp.emerged_years, " years");
    CHECK(s.mana == society::kStartMana + society::kFirstHarvestMana);
    CHECK(count(s, ChronicleKind::Mana) == 1);
    // Normal years leave the plain short: harvests are the exception.
    CHECK(s.bountiful < s.year_index / 4);
}

TEST_CASE("rain, harvests and mana survive a save") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::name_species("Riverfolk"));
    sim.apply(Command::rain(sim.species().plain));
    run_years(sim, kSpeedYear, 0.5);
    const auto bytes = sim.save();
    Simulation loaded;
    std::string error;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    CHECK(loaded.state_hash() == sim.state_hash());
    REQUIRE(loaded.society().rains.size() == 1);
    CHECK(loaded.society().mana == sim.society().mana);
    // Both run on to the same first harvest.
    run_years(sim, kSpeedYear, 0.6);
    run_years(loaded, kSpeedYear, 0.6);
    CHECK(loaded.state_hash() == sim.state_hash());
    CHECK(loaded.society().first_harvest_years == sim.society().first_harvest_years);
}

TEST_CASE("Part 2 runs no faster than 10 years a second") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::set_speed(kSpeedDecade));
    CHECK(sim.speed_index() == kSpeedDecade);
    sim.apply(Command::set_speed(kSpeedDecade + 1));
    CHECK(sim.speed_index() == kSpeedDecade);
    CHECK(sim.max_speed_index() == society::kLastSpeedIndex);
}
