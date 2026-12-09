#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "societas/util/half.h"

using namespace societas;

namespace {

WorldConfig hardship_world() {
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    cfg.grid_level = 5;
    cfg.climate_level = 4;
    return cfg;
}

enum class Landform { Island, Bridge, Strait, InlandSea };

HardshipSurvey island(float rain, float temperature, float height, float swing, float volcano,
                      Landform shape = Landform::Island) {
    auto grid = HexGrid::get(4);
    const int n = grid->cell_count();
    std::vector<float> elevation(n, -60.0f);
    std::vector<uint16_t> t(n, float_to_half(temperature)), p(n, float_to_half(rain));
    for (int c = 0; c < n; ++c) {
        const Vec3 &at = grid->center(c);
        const double edge = shape == Landform::Bridge || shape == Landform::Strait ? 0.974 : 0.90;
        if (at.x <= edge || (shape == Landform::Strait && std::fabs(at.y) < 0.06) ||
            (shape == Landform::InlandSea && at.x > 0.994)) continue;
        elevation[c] = height + 10.0f * static_cast<float>(at.z);
    }
    SocietyWorld world;
    world.build(grid, elevation, 0.0, 6371.0, 1, t, p, {1, 0, 0});
    return assess_hardships(world, grid, std::vector<float>(n, swing), std::vector<float>(n, volcano), 1.0, 0.0);
}

TEST_CASE("hardship maps read a new strait and an inland sea through the shared travel and salt rules") {
    const auto bridge = island(1000, 18, 500, 60, 0, Landform::Bridge);
    const auto strait = island(1000, 18, 500, 60, 0, Landform::Strait);
    const int shore = bridge.grid->cell_at({0.991, 0.13, 0});
    CHECK(strait.cells[shore].score[kIsolation] > bridge.cells[shore].score[kIsolation]);
    CHECK(strait.stage.readings[kIsolation].score > bridge.stage.readings[kIsolation].score);
    const auto land = island(1000, 18, 500, 60, 0);
    const auto sea = island(1000, 18, 500, 60, 0, Landform::InlandSea);
    const int near_sea = land.grid->cell_at({0.989, 0.147, 0});
    CHECK(sea.cells[near_sea].score[kSaltAccess] >= 0.0f);
    CHECK(sea.cells[near_sea].score[kSaltAccess] < land.cells[near_sea].score[kSaltAccess]);
}

void print_scores(const char *name, const HardshipScores &s) {
    std::cout << name << " " << s.ease << " " << s.steadiness << " " << s.difficulty << " " << s.years / 1e9;
    for (const auto &r : s.readings) std::cout << " " << r.score;
    std::cout << '\n';
}

}  // namespace

TEST_CASE("hardships combine by cubic means and the time curve is monotone, quadratic and capped") {
    HardshipScores s;
    combine_hardships(s);
    CHECK(s.ease == 1.0);
    CHECK(s.steadiness == 1.0);
    CHECK(s.years == kKindWorldYears);
    s.readings[kIsolation].score = 1.0;
    combine_hardships(s);
    CHECK(s.ease == doctest::Approx(1.0 - std::cbrt(0.2)));
    CHECK(s.steadiness == 1.0);
    CHECK(s.difficulty == doctest::Approx(std::cbrt(0.1)));
    s.readings[kFloods].score = 1.0;
    combine_hardships(s);
    CHECK(s.steadiness == doctest::Approx(1.0 - std::cbrt(0.25)));
    CHECK(s.difficulty == doctest::Approx(std::cbrt(0.225)));
    double previous = intelligence_years(0.0);
    for (int i = 1; i <= 100; ++i) {
        const double now = intelligence_years(i / 100.0);
        CHECK(now > previous);
        CHECK(now <= kHardWorldYears);
        previous = now;
    }
    CHECK(intelligence_years(0.5) == kKindWorldYears + (kHardWorldYears - kKindWorldYears) / 4.0);
    CHECK(intelligence_years(-1.0) == kKindWorldYears);
    CHECK(intelligence_years(2.0) == kHardWorldYears);
}

TEST_CASE("hardship district maps respond to food, water, soils, access, climate and volcanic exposure") {
    const auto mild = island(1000, 18, 500, 60, 0);
    const auto dry = island(210, 24, 500, 60, 0);
    const auto wet = island(3500, 18, 500, 60, 0);
    const auto mountains = island(1000, 18, 4000, 60, 0);
    const auto cold_and_steep = island(1000, -18, 500, 220, 0.8f);
    const int c = mild.grid->cell_at({1, 0, 0});
    CHECK(dry.cells[c].score[kFertileLand] > mild.cells[c].score[kFertileLand]);
    CHECK(cold_and_steep.cells[c].score[kClimateSwing] > mild.cells[c].score[kClimateSwing]);
    CHECK(mountains.cells[c].score[kIsolation] > mild.cells[c].score[kIsolation]);
    CHECK(mountains.cells[c].score[kPoorSoil] > mild.cells[c].score[kPoorSoil]);
    CHECK(wet.cells[c].score[kPoorSoil] > mild.cells[c].score[kPoorSoil]);
    CHECK(mild.cells[c].score[kSaltAccess] > 0.0f);
    float salt_at_shore = 1.0f;
    for (const auto &cell : mild.cells)
        if (cell.score[kSaltAccess] >= 0.0f) salt_at_shore = std::min(salt_at_shore, cell.score[kSaltAccess]);
    CHECK(salt_at_shore == 0.0f);
    // A dry catchment's runoff responds more sharply to an unusually wet
    // year. The flood score reads that swing as well as the river's size.
    CHECK(dry.cells[c].score[kFloods] > wet.cells[c].score[kFloods]);
    CHECK(dry.cells[c].score[kDroughts] > mild.cells[c].score[kDroughts]);
    CHECK(cold_and_steep.cells[c].score[kVolcanicRisk] == doctest::Approx(0.8));
    CHECK(dry.cells[c].score[kFirstHomes] > mild.cells[c].score[kFirstHomes]);
    const auto inland = mild.area({1, 0, 0});
    const auto coastal = mild.area({0.91, 0.41, 0.0});
    const auto at_sea = mild.area({-1, 0, 0});
    CHECK(inland.readings[kSaltAccess].score > coastal.readings[kSaltAccess].score);
    CHECK(at_sea.difficulty == 1.0);
    CHECK(mild.stage.readings[kVolcanicRisk].score == 0.0);
    for (int h = 0; h < kHardshipCount; ++h) {
        CHECK(mild.stage.readings[h].cell >= 0);
        CHECK_FALSE(mild.stage.readings[h].place.empty());
        CHECK_FALSE(mild.stage.readings[h].cause.empty());
    }
}

TEST_CASE("hardships and planned Time rederive from a saved survey and the committed history stores Time") {
    Simulation made, loaded;
    std::string error;
    REQUIRE(made.create(hardship_world(), error));
    made.apply(Command::set_paused(true));
    auto initial = survey_hardships(made);
    const int at = initial->stage.readings[kFirstHomes].cell;
    REQUIRE(at >= 0);
    const Vec3 where = initial->grid->center(at);
    made.apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), where));
    made.step();
    const auto before = survey_hardships(made);
    CHECK(before->cells[at].score[kVolcanicRisk] > 0.9f);
    auto bytes = made.save();
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    const auto after = survey_hardships(loaded);
    REQUIRE(before->cells.size() == after->cells.size());
    for (size_t c = 0; c < before->cells.size(); ++c) CHECK(before->cells[c].score == after->cells[c].score);
    CHECK(before->stage.years == after->stage.years);
    CHECK(before->area(where).difficulty == after->area(where).difficulty);
    const double age = loaded.time_years();
    const EonPlan plan = plan_eons(loaded);
    REQUIRE(plan.valid);
    CHECK(plan.end_years == age + after->stage.years);
    loaded.apply(Command::of(CommandType::Commit));
    REQUIRE(loaded.locked());
    CHECK(loaded.eon().milestones.back().years == plan.end_years);
    CHECK(loaded.time_years() >= plan.end_years);
    CHECK(loaded.time_years() - plan.end_years <= loaded.year_earth_years());
    bytes = loaded.save();
    REQUIRE(made.load(bytes.data(), bytes.size(), error));
    CHECK(made.eon().milestones.back().years == plan.end_years);
}

TEST_CASE("hardship preset calibration report" * doctest::skip(true)) {
    Simulation sim;
    std::string error;
    WorldConfig cfg = hardship_world();
    cfg.grid_level = -1;
    cfg.climate_level = -1;
    auto report = [&](const char *label) {
        REQUIRE(sim.create(cfg, error));
        print_scores(label, survey_hardships(sim)->stage);
    };
    report("earth_like");
    for (int a = 0; a < kAxisCount; ++a) {
        for (int p = 0; p < static_cast<int>(preset_options(a).size()); ++p) {
            if (p == earth_like_index(a)) continue;
            cfg.presets = PresetChoice::earth_like();
            cfg.presets.index[a] = p;
            const auto &option = cfg.presets.option(a);
            report((std::string(axis_id(a)) + ":" + option.id).c_str());
        }
    }
    cfg.presets = PresetChoice::earth_like();
    cfg.presets.index[kAxisSize] = preset_index(kAxisSize, "small");
    cfg.presets.index[kAxisOceans] = preset_index(kAxisOceans, "dry");
    report("small_dry");
    cfg.presets = PresetChoice::earth_like();
    cfg.presets.index[kAxisDayLength] = preset_index(kAxisDayLength, "locked");
    cfg.presets.index[kAxisTilt] = preset_index(kAxisTilt, "extreme");
    cfg.presets.index[kAxisOrbit] = preset_index(kAxisOrbit, "eccentric");
    cfg.presets.index[kAxisYearLength] = preset_index(kAxisYearLength, "very_long");
    cfg.presets.index[kAxisOceans] = preset_index(kAxisOceans, "water_world");
    report("stacked_hard");
}
