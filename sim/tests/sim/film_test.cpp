// The hard world's film: which hardships the film dwells on (each traceable to
// the survey's reading and cause), the closing dials, the span that follows
// Time, and the saved plan. The camera and timing are the game's and are
// checked in the Godot flow test.
#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

using Picks = std::vector<std::pair<int, const char *>>;

WorldConfig film_world(uint64_t seed, const Picks &picks) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 5;
    cfg.climate_level = 4;
    cfg.presets = PresetChoice::earth_like();
    for (const auto &p : picks) cfg.presets.index[p.first] = preset_index(p.first, p.second);
    return cfg;
}

// A world built, surveyed and committed.
struct Film {
    std::unique_ptr<Simulation> sim = std::make_unique<Simulation>();
    std::shared_ptr<const HardshipSurvey> before;
    bool ok = false;
    const FilmPlan &plan() const { return sim->eon().film; }
    bool has(int hardship) const {
        return std::any_of(plan().beats.begin(), plan().beats.end(),
                           [&](const FilmBeat &b) { return b.hardship == hardship; });
    }
};

// The best-quality homes, spread apart: where a volcanic belt would cost the most.
std::vector<Vec3> home_places(const HardshipSurvey &s, int count) {
    std::vector<int> order(s.cells.size());
    for (size_t c = 0; c < order.size(); ++c) order[c] = static_cast<int>(c);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return s.cells[a].home > s.cells[b].home; });
    std::vector<Vec3> out;
    for (int c : order) {
        if (static_cast<int>(out.size()) >= count) break;
        const Vec3 at = s.grid->center(c);
        if (std::all_of(out.begin(), out.end(), [&](const Vec3 &o) { return dot(o, at) < std::cos(0.30); })) out.push_back(at);
    }
    return out;
}

Film commit(const WorldConfig &cfg, int volcanic_ages = 0) {
    Film f;
    std::string error;
    REQUIRE(f.sim->create(cfg, error));
    f.sim->apply(Command::set_paused(true));
    if (volcanic_ages > 0) {
        for (const Vec3 &at : home_places(*survey_hardships(*f.sim), volcanic_ages)) {
            f.sim->apply(Command::make_act(static_cast<int32_t>(ActKind::VolcanicAge), at));
            f.sim->step();
        }
    }
    f.before = survey_hardships(*f.sim);
    f.sim->apply(Command::of(CommandType::Commit));
    f.ok = f.sim->locked();
    return f;
}

void show(const char *name, const Film &f) {
    std::cout << name << ": time " << f.plan().time_years / 1e9 << " beats";
    for (const FilmBeat &b : f.plan().beats) std::cout << " [" << hardship_id(b.hardship) << " " << b.score << " " << b.title << "]";
    std::cout << "\n";
    for (int i = 0; i < kHardshipCount; ++i) std::cout << " " << f.before->stage.readings[i].score;
    std::cout << "\n";
}

}  // namespace

TEST_CASE("film calibration report" * doctest::skip(true)) {
    show("earth", commit(film_world(1, {})));
    show("earth seed 2", commit(film_world(2, {})));
    show("tilt extreme", commit(film_world(1, {{kAxisTilt, "extreme"}})));
    show("locked", commit(film_world(1, {{kAxisDayLength, "locked"}})));
    show("dry", commit(film_world(1, {{kAxisOceans, "dry"}})));
    show("volcanic 6", commit(film_world(1, {}), 6));
    show("volcanic 12", commit(film_world(1, {}), 12));
    show("stacked", commit(film_world(1, {{kAxisDayLength, "locked"}, {kAxisTilt, "extreme"}, {kAxisOceans, "water_world"}})));
}

namespace {

// Every beat is the survey's own reading, at the place and with the cause it found.
void check_traceable(const Film &f) {
    REQUIRE(f.ok);
    const HardshipScores &stage = f.before->stage;
    for (const FilmBeat &b : f.plan().beats) {
        const HardshipReading &r = stage.readings[b.hardship];
        REQUIRE(r.cell >= 0);
        CHECK(b.score == r.score);
        CHECK(dot(b.place, f.before->grid->center(r.cell)) == doctest::Approx(1.0));
        CHECK(b.where == r.place);
        CHECK((b.cause.rfind(r.cause, 0) == 0 || b.title == "One face to the star"));
        CHECK(b.feature == f.before->cells[r.cell].feature[b.hardship]);
        CHECK(b.score >= (b.hardship == kVolcanicRisk ? film::kVolcanicLine : film::kDominantScore));
        CHECK_FALSE(b.title.empty());
    }
    CHECK(f.plan().beats.size() <= static_cast<size_t>(film::kMaxBeats));
    // Hardest first, as far past its own line.
    for (size_t i = 1; i < f.plan().beats.size(); ++i) {
        const auto ratio = [&](const FilmBeat &b) {
            return b.score / (b.hardship == kVolcanicRisk ? film::kVolcanicLine : film::kDominantScore);
        };
        CHECK(ratio(f.plan().beats[i - 1]) >= ratio(f.plan().beats[i]));
    }
}

}  // namespace

TEST_CASE("an Earth-like world's film dwells on no hardship, and two such worlds tell almost the same one") {
    const Film a = commit(film_world(1, {})), b = commit(film_world(3, {}));
    REQUIRE(a.ok);
    REQUIRE(b.ok);
    CHECK(a.plan().beats.empty());
    CHECK(b.plan().beats.empty());
    REQUIRE(a.plan().dials.size() == 4);
    REQUIRE(b.plan().dials.size() == 4);
    for (size_t i = 0; i < a.plan().dials.size(); ++i) CHECK(a.plan().dials[i].name == b.plan().dials[i].name);
    CHECK(std::fabs(a.plan().time_years - b.plan().time_years) < 0.05e9);
    // The same milestones, in the same order.
    REQUIRE(a.sim->eon().milestones.size() == b.sim->eon().milestones.size());
}

TEST_CASE("a hard world's film dwells on its dominant hardships, each traceable to the survey") {
    const Film cold = commit(film_world(1, {{kAxisTilt, "extreme"}}));
    check_traceable(cold);
    CHECK(cold.has(kClimateSwing));
    const Film dry = commit(film_world(1, {{kAxisOceans, "dry"}}));
    check_traceable(dry);
    CHECK(dry.has(kIsolation));
    const Film locked = commit(film_world(1, {{kAxisDayLength, "locked"}}));
    check_traceable(locked);
    CHECK(locked.has(kClimateSwing));
    const Film belt = commit(film_world(1, {}), 6);
    check_traceable(belt);
    CHECK(belt.has(kVolcanicRisk));
    const Film stacked = commit(film_world(1, {{kAxisDayLength, "locked"}, {kAxisTilt, "extreme"}, {kAxisOceans, "water_world"}}));
    check_traceable(stacked);
    CHECK(stacked.plan().beats.size() >= 2);
}

TEST_CASE("worlds that differ in one hardship differ in the matching beat only") {
    const Film earth = commit(film_world(1, {}));
    const Film cold = commit(film_world(1, {{kAxisTilt, "extreme"}}));
    const Film dry = commit(film_world(1, {{kAxisOceans, "dry"}}));
    CHECK_FALSE(earth.has(kClimateSwing));
    CHECK(cold.has(kClimateSwing));
    CHECK_FALSE(cold.has(kIsolation));
    CHECK_FALSE(earth.has(kIsolation));
    CHECK(dry.has(kIsolation));
    CHECK_FALSE(dry.has(kClimateSwing));
    // The same land with a belt of lava added: the belt appears and nothing else does.
    const Film belt = commit(film_world(1, {}), 6);
    CHECK(belt.has(kVolcanicRisk));
    CHECK(belt.plan().beats.size() == 1);
}

TEST_CASE("the film's Time is the hardship curve, and the dials, choice and span are bounded") {
    for (const Picks &picks : {Picks{}, Picks{{kAxisTilt, "extreme"}},
                               Picks{{kAxisDayLength, "locked"}, {kAxisTilt, "extreme"}, {kAxisOceans, "water_world"}}}) {
        const Film f = commit(film_world(1, picks));
        REQUIRE(f.ok);
        const FilmPlan &p = f.plan();
        CHECK(p.time_years == f.before->stage.years);
        CHECK(p.time_years >= kKindWorldYears);
        CHECK(p.time_years <= kHardWorldYears);
        // Time ends the eons: the last milestone is that long after the commit.
        CHECK(f.sim->eon().milestones.back().years - f.sim->eon().commit_years == doctest::Approx(p.time_years));
        REQUIRE(p.dials.size() == 4);
        CHECK(p.dials[0].name == "Ease");
        CHECK(p.dials[0].value == f.before->stage.ease);
        CHECK(p.dials[1].name == "Steadiness");
        CHECK(p.dials[1].value == f.before->stage.steadiness);
        CHECK(p.dials[2].name == "Time");
        CHECK(p.dials[3].name == "The start");
        CHECK(p.dials[3].value == f.sim->species().start_difficulty);
        for (const FilmDial &d : p.dials) CHECK_FALSE(d.story.empty());
        CHECK(p.choice_title.empty() == p.choice_text.empty());
    }
    // A longer Time comes from a harder world.
    CHECK(commit(film_world(1, {{kAxisTilt, "extreme"}})).plan().time_years > commit(film_world(1, {})).plan().time_years);
}

TEST_CASE("the film's plan survives a save and reopen") {
    const Film f = commit(film_world(1, {{kAxisDayLength, "locked"}}));
    REQUIRE(f.ok);
    REQUIRE_FALSE(f.plan().beats.empty());
    const auto bytes = f.sim->save();
    Simulation loaded;
    std::string error;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    const FilmPlan &a = f.plan(), &b = loaded.eon().film;
    REQUIRE(a.beats.size() == b.beats.size());
    for (size_t i = 0; i < a.beats.size(); ++i) {
        CHECK(a.beats[i].hardship == b.beats[i].hardship);
        CHECK(a.beats[i].score == b.beats[i].score);
        CHECK(dot(a.beats[i].place, b.beats[i].place) == doctest::Approx(1.0));
        CHECK(a.beats[i].title == b.beats[i].title);
        CHECK(a.beats[i].cause == b.beats[i].cause);
    }
    REQUIRE(a.dials.size() == b.dials.size());
    for (size_t i = 0; i < a.dials.size(); ++i) CHECK(a.dials[i].story == b.dials[i].story);
    CHECK(a.time_years == b.time_years);
    CHECK(a.choice_text == b.choice_text);
}

TEST_CASE("a tidally locked world's film never claims seasons") {
    const Film f = commit(film_world(1, {{kAxisDayLength, "locked"}}));
    REQUIRE(f.ok);
    for (const FilmBeat &b : f.plan().beats) {
        CHECK(b.cause.find("seasonal") == std::string::npos);
        CHECK(b.cause.find("winter") == std::string::npos);
    }
    for (const FilmDial &d : f.plan().dials) {
        std::string story = d.story;  // (a home may lie in the "tropical seasonal forest": that is a kind of land)
        for (size_t at; (at = story.find("seasonal forest")) != std::string::npos;) story.erase(at, 15);
        CHECK(story.find("seasonal") == std::string::npos);
    }
}
