// The first society loop (sprint 6): a people that lives on the land, the
// weather that tests them, warnings before trouble lands, the player's two
// weather tools, the record, mana from history and the scoreboard.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

constexpr int kTop = society::kLastSpeedIndex;  // 30 years a second

void committed(Simulation &sim, uint64_t seed = 1, int level = 6) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = level;
    cfg.climate_level = level - 2;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
}

// Runs until `years` more have passed, carrying on through the pauses the
// society asks for.
void run_years(Simulation &sim, double years, int speed = kTop) {
    sim.apply(Command::set_speed(speed));
    sim.apply(Command::set_paused(false));
    const double end = sim.time_years() + years;
    int guard = 0;
    while (sim.time_years() < end && guard++ < 200000) {
        if (sim.paused()) {
            sim.apply(Command::set_speed(speed));
            sim.apply(Command::set_paused(false));
        }
        sim.step();
    }
}

int count(const Society &s, RecordKind kind) {
    return static_cast<int>(std::count_if(s.record.begin(), s.record.end(), [&](const RecordEntry &e) { return e.kind == kind; }));
}

LandYield dry_land() {
    LandYield y;
    y.land = y.settle = true;
    y.area_km2 = 780.0;
    y.rain_mm = 380.0;
    y.temp_c = 18.0;
    y.fields = 780.0 * people::kFieldDensity * std::pow(380.0 / people::kGrainNeedMm, 1.3);
    y.forage = 50.0;
    return y;
}

LandYield river_land() {
    LandYield y = dry_land();
    y.river = true;
    y.flow_km3 = 20.0;
    y.floodplain = 780.0 * 0.12 * people::kFloodplainDensity;
    y.fields *= 0.88;
    return y;
}

}  // namespace

TEST_CASE("a dry year lowers a dry-land village's harvest more than a river village's") {
    const LandYield dry = dry_land(), river = river_land();
    SeasonWeather normal;
    SeasonWeather drought;
    drought.rain = drought.rain_natural = 0.55;
    // The river's catchment is wetter and bigger: it drops less.
    drought.river = drought.river_natural = 0.85;
    const double dry_normal = season_food(dry, Way::Farming, normal).total;
    const double river_normal = season_food(river, Way::Farming, normal).total;
    CHECK(dry_normal == doctest::Approx(1.0));
    CHECK(river_normal == doctest::Approx(1.0));
    const SeasonFood dry_bad = season_food(dry, Way::Farming, drought);
    const SeasonFood river_bad = season_food(river, Way::Farming, drought);
    CHECK(dry_bad.total < 0.7);
    CHECK(river_bad.total > dry_bad.total + 0.15);
    CHECK(dry_bad.dry > 0.25);
    // Wet land shrugs off a dry spell that would wither a dry plain.
    LandYield wet = dry;
    wet.rain_mm = 1400.0;
    wet.fields = 780.0 * people::kFieldDensity;
    CHECK(season_food(wet, Way::Farming, drought).total > 0.95);
    // A flood drowns the floodplain; a cold year shortens a cool land's season.
    SeasonWeather flood;
    flood.river = flood.river_natural = 2.3;
    CHECK(season_food(river, Way::Farming, flood).flood > 0.15);
    LandYield cool = wet;
    cool.temp_c = 8.0;
    SeasonWeather cold;
    cold.warm_c = cold.warm_natural_c = -2.5;
    CHECK(season_food(cool, Way::Farming, cold).total < 0.75);
    CHECK(season_food(wet, Way::Farming, cold).total > season_food(cool, Way::Farming, cold).total);
    // Foragers feel the weather, but less than fields on a dry plain.
    CHECK(season_food(dry, Way::Foraging, drought).total > dry_bad.total);
}

TEST_CASE("the commit starts the society: bands in the homeland, the calendar, mana and the climate's normals") {
    Simulation sim;
    committed(sim);
    const Society &s = sim.society();
    CHECK(s.mana == society::kStartMana);
    REQUIRE(s.groups.size() >= 1);
    CHECK(s.groups.size() <= static_cast<size_t>(people::kStartBands));
    for (const Group &g : s.groups) {
        CHECK(g.way == Way::Foraging);
        CHECK(g.population >= people::kMinGroup);
        CHECK_FALSE(g.place.empty());
        CHECK(angle_between(sim.grid().center(g.cell), sim.species().origin) * sim.params().radius_km < 600.0);
    }
    CHECK(s.population() > 50.0);
    CHECK_FALSE(s.cultivation);
    CHECK(s.attention == Attention::Problems);
    // Sprint 12 (decision 4): a season is a quarter of the planet's year, in its own years.
    CHECK(s.season_years == doctest::Approx(0.25));
    CHECK(s.season_start_years <= sim.era_years());
    CHECK(s.season_end_years() > sim.era_years());
    CHECK(sim.normal_rain().size() == static_cast<size_t>(sim.grid().cell_count()));
    REQUIRE(sim.society_world().ready());
    CHECK(sim.society_world().drainage().built());
    REQUIRE_FALSE(s.record.empty());
    CHECK(s.record.front().kind == RecordKind::Arrival);
}

TEST_CASE("rain called upstream raises the river downstream; clear skies lower it") {
    Simulation sim;
    committed(sim);
    SocietyWorld &world = sim.society_world_mut();
    const Drainage &d = world.drainage();
    // A big river cell with a long reach above it.
    int mouthward = -1;
    for (const int c : d.order)
        if (d.river(c) && d.basin_km2[c] > 400000.0 && (mouthward < 0 || d.flow_km3[c] < d.flow_km3[mouthward]))
            mouthward = c;
    REQUIRE(mouthward >= 0);
    // Upstream: follow the biggest tributary up a few cells.
    int up = mouthward;
    for (int i = 0; i < 4; ++i) {
        int best = -1;
        for (int k = d.donor_offsets[up]; k < d.donor_offsets[up + 1]; ++k)
            if (best < 0 || d.flow_km3[d.donors[k]] > d.flow_km3[d.donors[best]]) best = k;
        if (best < 0) break;
        up = d.donors[best];
    }
    REQUIRE(up != mouthward);
    const double t = sim.time_years();
    WeatherEvent rain;
    rain.id = 9001;
    rain.center = sim.grid().center(up);
    rain.radius_km = 600.0;
    rain.start_years = t;
    rain.end_years = t + 0.5;
    rain.rain_mm = 300.0;
    WeatherEvent clear = rain;
    clear.id = 9002;
    clear.rain_mm = 0.0;
    clear.hold_share = 0.7;
    const SeasonWeather none = world.season_weather(mouthward, 0, 0, t, t + 0.25, {});
    const SeasonWeather wet = world.season_weather(mouthward, 0, 0, t, t + 0.25, {rain});
    const SeasonWeather dry = world.season_weather(mouthward, 0, 0, t, t + 0.25, {clear});
    CHECK(wet.river > none.river + 0.01);
    CHECK(dry.river < none.river - 0.01);
    CHECK(wet.river_natural == doctest::Approx(none.river_natural));
}

TEST_CASE("watching alone: the people grow, learn to sow, spread, and meet trouble that is warned of first") {
    Simulation sim;
    committed(sim);
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    const double start = sim.society().population();
    run_years(sim, 400.0);
    const Society &s = sim.society();
    MESSAGE("after 400 years: " << s.population() << " people in " << s.groups.size() << " groups, known land "
                                << s.known_km << " km, mana " << s.mana << ", record " << s.record.size()
                                << ", problems warned " << count(s, RecordKind::Problem));
    CHECK(s.population() > 3.0 * start);
    CHECK(s.groups.size() > 4);
    CHECK_FALSE(s.links.empty());
    CHECK(s.cultivation);
    CHECK(s.first_harvest_years > 0.0);
    CHECK(std::any_of(s.groups.begin(), s.groups.end(), [](const Group &g) { return g.way == Way::Farming; }));
    CHECK(count(s, RecordKind::Problem) >= 2);
    CHECK(s.mana > society::kStartMana);
    CHECK(s.known_km >= eon::kHomelandRadiusKm);
    CHECK(sim.species().region_km == s.known_km);
    // Remembered floods can also have first entered the record after the water rose.
    for (const RecordEntry &e : s.record)
        if (e.kind == RecordKind::Problem) {
            CHECK((e.has_before || e.text.find("showed only as signs on the land") != std::string::npos));
            CHECK_FALSE(e.cause.empty());
            CHECK_FALSE(e.next.empty());
        }
    // The dials stay in range.
    const ScoreSample sc = score_now(s, sim.time_years());
    CHECK(sc.population == doctest::Approx(s.population()));
    CHECK(sc.poorest >= 0.0);
    CHECK(sc.poorest <= 1.5);
    CHECK(sc.happiness >= 0.0);
    CHECK(sc.happiness <= 1.0);
    for (const Group &g : s.groups) CHECK(g.population >= people::kMinGroup - 1e-9);
}

TEST_CASE("the same seed and the same commands give the same history; a save continues exactly") {
    Simulation a, b;
    committed(a);
    committed(b);
    for (Simulation *sim : {&a, &b}) {
        sim->apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        run_years(*sim, 60.0);
        sim->apply(Command::rain(sim->species().plain));
        run_years(*sim, 60.0);
    }
    CHECK(a.state_hash() == b.state_hash());
    CHECK(a.society().population() == b.society().population());
    const std::vector<uint8_t> bytes = a.save();
    Simulation c;
    std::string error;
    REQUIRE(c.load(bytes.data(), bytes.size(), error));
    CHECK(c.state_hash() == a.state_hash());
    run_years(a, 80.0);
    run_years(c, 80.0);
    CHECK(c.state_hash() == a.state_hash());
    CHECK(c.society().record.size() == a.society().record.size());
}

TEST_CASE("rain costs mana and is refused without it; clear skies too") {
    Simulation sim;
    committed(sim);
    const double mana = sim.society().mana;
    sim.apply(Command::rain(sim.species().plain));
    CHECK(sim.society().mana == doctest::Approx(mana - tool_rules(WeatherTool::Rain).cost));
    // Each paid event has its echo downwind.
    REQUIRE(sim.society().events.size() == 2);
    CHECK(sim.society().events[0].player());
    CHECK_FALSE(sim.society().events[1].player());
    // Rain leaves the air downwind drier: a share of its rain held back.
    CHECK(sim.society().events[1].rain_mm == 0.0);
    CHECK(sim.society().events[1].hold_share == doctest::Approx(tool_rules(WeatherTool::Rain).downwind_share));
    sim.apply(Command::clear_skies(sim.species().plain));  // not enough left
    CHECK(sim.society().events.size() == 2);
    CHECK(count(sim.society(), RecordKind::Intervention) == 1);
}

// A diagnostic, not a check: the default world's first centuries, watched
// without acting, printed as a timeline (run with --no-skip).
TEST_CASE("society timeline on the default world (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    const double t0 = sim.time_years();
    size_t seen = 0;
    int next_print = 0;
    std::printf("plain: %.0f mm normal, need %.0f mm, %s\n", sim.species().plain_rain_mm, sim.species().grain_need_mm,
                sim.species().plain_where.c_str());
    {
        const LandYield &py = sim.society_world_mut().land(sim.species().plain_cell);
        std::printf("plain land: %.1f C, %.0f mm, fields %.0f, floodplain %.0f, forage %.0f, river %d\n", py.temp_c,
                    py.rain_mm, py.fields, py.floodplain, py.forage, py.river ? 1 : 0);
    }
    for (const Group &g : sim.society().groups)
        std::printf("band %d: %.0f people at %s (forage %.0f, farm %.0f)\n", g.id, g.population, g.place.c_str(),
                    sim.society_world_mut().land(g.cell).forage, sim.society_world_mut().land(g.cell).farm());
    sim.apply(Command::set_speed(society::kDefaultSpeed));
    sim.apply(Command::set_paused(false));
    const double years = 1800.0;
    while (sim.time_years() - t0 < years) {
        if (sim.time_years() - t0 > 200.0) sim.apply(Command::set_speed(kTop));
        sim.step();
        const Society &s = sim.society();
        const std::vector<RecordEntry> &rec = s.record;
        for (size_t i = 0; i < rec.size(); ++i)
            if (rec[i].id >= static_cast<int32_t>(seen)) {
                std::printf("  y%6.1f  %-12s %s\n", rec[i].years,
                            rec[i].kind == RecordKind::Problem ? "PROBLEM" : rec[i].kind == RecordKind::Mana ? "mana" : "",
                            rec[i].title.c_str());
                if (rec[i].kind == RecordKind::Problem && rec[i].id < 60)
                    std::printf("            %s | %s\n", rec[i].text.c_str(), rec[i].cause.c_str());
                seen = static_cast<size_t>(rec[i].id) + 1;
            }
        const double age = sim.time_years() - t0;
        static int64_t last_season = -1;
        if (age > 19.0 && age < 23.0 && s.season != last_season) {
            last_season = s.season;
            for (const Group &g : s.groups)
                if (g.cell == sim.species().plain_cell)
                    std::printf("    plain village s%d: n %.0f stores %.1f grown %.1f food_year %.2f outlook %.2f hunger %.2f rain %.2f first %d\n",
                                s.season_of_year(), g.population, g.stores, g.grown, g.food_year, g.harvest_outlook,
                                g.hunger, g.season_rain, g.first_crop ? 1 : 0);
        }
        if (age >= next_print) {
            next_print += 25;
            int farm = 0, open = 0;
            double worst = 9.0;
            for (const Group &g : s.groups) {
                farm += g.way == Way::Farming;
                worst = std::min(worst, g.food_year);
            }
            for (const Problem &p : s.problems) open += p.stage != ProblemStage::Over;
            const ScoreSample sc = score_now(s, sim.time_years());
            std::printf("year %5.0f: %8.0f people, %3zu groups (%d farm), mana %5.0f, known %4.0f km, open %d, worst %.2f, happy %.2f\n",
                        age, s.population(), s.groups.size(), farm, s.mana, s.known_km, open, worst, sc.happiness);
        }
    }
}

// A diagnostic, not a check: the screenshot run's world (the default planet
// after 3 million years), rain on the plain, then years at a year a second.
TEST_CASE("society after geological time (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_speed(9));
    while (sim.time_years() < 3e6) sim.step();
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::rain(sim.species().plain));
    sim.apply(Command::set_speed(society::kDefaultSpeed));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    int64_t last = -1;
    while (sim.time_years() - t0 < 60.0) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        if (sim.society().season != last) {
            last = sim.society().season;
            if (sim.time_years() - t0 > 18.0)
                std::printf("y %.2f season %lld groups %zu events %zu problems %zu\n", sim.time_years() - t0,
                            static_cast<long long>(last), sim.society().groups.size(), sim.society().events.size(),
                            sim.society().problems.size());
            std::fflush(stdout);
        }
        sim.step();
        (void)sim.society_view();
    }
    std::printf("done at %.1f years\n", sim.time_years() - t0);
}
