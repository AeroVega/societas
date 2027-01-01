// Where the story begins (the start sprint): the floor, the nearest place that
// passes it, the reach measured from the start, the reward scaling and the
// no-farming rule, the founding story, extreme starts running their opening,
// and saves and determinism around the picker and the commit.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/start.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

// A made-up continent read by the start floor.
struct Probe {
    Land land;
    SocietyWorld world;
    std::unique_ptr<StartAssessor> assessor;
    Probe(float temp, float rain, float elevation = 200.0f) {
        for (int c = 0; c < land.grid->cell_count(); ++c) {
            land.temp[c] = temp;
            land.rain[c] = rain;
            if (land.on_land(c)) land.elev[c] = elevation;
        }
    }
    void build() {
        land.world(world);
        const int n = land.grid->cell_count();
        auto survey = std::make_shared<HardshipSurvey>(
            assess_hardships(world, land.grid, std::vector<float>(n, 60.0f), std::vector<float>(n, 0.0f), 1.0, 0.0));
        assessor = std::make_unique<StartAssessor>(world, survey);
    }
    std::vector<int> land_cells() {
        std::vector<int> out;
        for (int c = 0; c < land.grid->cell_count(); ++c)
            if (land.on_land(c) && angle_between(land.grid->center(c), land.home) * Land::R < 1500.0) out.push_back(c);
        return out;
    }
};

struct Seen {
    int pass = 0, water_only = 0, food_only = 0, both = 0, unsettleable = 0;
    int first_pass = -1, first_water = -1, first_food = -1, first_both = -1;
};

Seen survey_floor(Probe &p) {
    Seen s;
    for (const int c : p.land_cells()) {
        const StartAssessor::Floor f = p.assessor->floor_of(c);
        if (!f.settle) {
            ++s.unsettleable;
        } else if (f.water_ok && f.food_ok) {
            if (s.pass++ == 0) s.first_pass = c;
        } else if (f.food_ok) {
            if (s.water_only++ == 0) s.first_water = c;  // fails on water only
        } else if (f.water_ok) {
            if (s.food_only++ == 0) s.first_food = c;    // fails on food only
        } else {
            if (s.both++ == 0) s.first_both = c;
        }
    }
    return s;
}

void world_at_picker(Simulation &sim, uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::set_paused(true));
}

void run_years(Simulation &sim, double years) {
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double end = sim.era_years() + years;
    int guard = 0;
    while (sim.era_years() < end && guard++ < 400000) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
    }
}

}  // namespace

TEST_CASE("the start floor tells a place that passes from one that fails on water, on food or on ice") {
    Seen total;
    struct Variant {
        const char *name;
        float temp, rain;
    };
    // Each climate's failures, found by sweeping the made-up continent's temperature and rain:
    // hot and wet land has food but its rain does not gather into rivers (water only fails),
    // cold thin land has snow to melt but little to eat (food only fails), dry land fails both.
    const Variant variants[] = {{"lush", 14.0f, 1000.0f},      {"steppe", 14.0f, 500.0f},      {"cold and thin", -3.0f, 150.0f},
                                {"hot and wet", 26.0f, 800.0f}, {"desert", 26.0f, 60.0f},      {"ice cap", -15.0f, 200.0f},
                                {"rainforest", 26.0f, 2800.0f}};
    for (const Variant &v : variants) {
        Probe p(v.temp, v.rain);
        p.build();
        const Seen s = survey_floor(p);
        MESSAGE(v.name << ": pass " << s.pass << ", fails water only " << s.water_only << ", food only " << s.food_only
                       << ", both " << s.both << ", no ground to camp on " << s.unsettleable);
        total.pass += s.pass;
        total.water_only += s.water_only;
        total.food_only += s.food_only;
        total.both += s.both;
        total.unsettleable += s.unsettleable;
        if (std::string(v.name) == "ice cap") {
            CHECK(s.pass == 0);
            REQUIRE(!p.land_cells().empty());
            const StartReading r = p.assessor->read(p.land.grid->center(p.land_cells()[0]));
            CHECK_FALSE(r.passes);
            CHECK(r.failure.find("Ice") != std::string::npos);
        }
        if (s.first_pass >= 0) {
            const StartReading r = p.assessor->read(p.land.grid->center(s.first_pass));
            CHECK(r.passes);
            CHECK(r.water_ok);
            CHECK(r.food_ok);
            CHECK(r.food_share >= start::kFoodFloor);
            CHECK(r.water_km <= start::kWaterWalkKm);
            CHECK(r.failure.empty());
            CHECK_FALSE(r.begins.empty());
            CHECK(r.area.difficulty >= 0.0);
            CHECK(r.area.difficulty <= 1.0);
        }
        if (s.first_water >= 0) {
            const StartReading r = p.assessor->read(p.land.grid->center(s.first_water));
            CHECK_FALSE(r.passes);
            CHECK(r.failure.find("Fails on water") == 0);
            CHECK(r.water_text.find("km away") != std::string::npos);
        }
        if (s.first_food >= 0) {
            const StartReading r = p.assessor->read(p.land.grid->center(s.first_food));
            CHECK_FALSE(r.passes);
            CHECK(r.failure.find("Fails on food") == 0);
            CHECK(r.food_share < start::kFoodFloor);
        }
        if (s.first_both >= 0) {
            const StartReading r = p.assessor->read(p.land.grid->center(s.first_both));
            CHECK_FALSE(r.passes);
            CHECK(r.failure.find("Fails on water and food") == 0);
        }
    }
    CHECK(total.pass > 0);
    CHECK(total.water_only > 0);
    CHECK(total.food_only > 0);
    CHECK(total.both > 0);
}

TEST_CASE("the sea cannot be a start, and a place that fails offers the nearest one that passes") {
    // A watered, fertile east and a desert west: a start in the desert is offered the green east.
    Probe p(14.0f, 1000.0f);
    for (int c = 0; c < p.land.grid->cell_count(); ++c)
        if (p.land.on_land(c) && p.land.x(c) < -100.0) {
            p.land.temp[c] = 26.0f;
            p.land.rain[c] = 60.0f;
        }
    p.build();
    const int sea = p.land.grid->cell_at(Vec3{-p.land.home.x, -p.land.home.y, -p.land.home.z});
    const StartReading in_sea = p.assessor->read(p.land.grid->center(sea));
    CHECK_FALSE(in_sea.land);
    CHECK_FALSE(in_sea.passes);
    CHECK(in_sea.failure.find("sea") != std::string::npos);
    CHECK(in_sea.kind == "sea");

    // Desert cells near the line: each one's nearest passing cell is the true nearest.
    int tried = 0;
    for (const int c : p.land_cells()) {
        if (p.land.x(c) >= -100.0 || p.land.x(c) < -500.0 || p.assessor->passes(c) || tried >= 6) continue;
        ++tried;
        double km = 0.0;
        const int near = p.assessor->nearest_valid(c, &km);
        REQUIRE(near >= 0);
        CHECK(p.assessor->passes(near));
        double brute = 1e18;
        for (const int k : p.land_cells())
            if (p.assessor->passes(k)) brute = std::min(brute, p.world.distance_km(c, k));
        CHECK(km <= brute + 1e-6);
        CHECK(km >= brute - 1e-6);
        const StartReading r = p.assessor->read(p.land.grid->center(c));
        CHECK_FALSE(r.passes);
        CHECK(r.has_nearest);
        CHECK(r.nearest_cell == near);
        CHECK(r.nearest_text.find("km") != std::string::npos);
    }
    CHECK(tried > 0);

    // A world with nothing that passes offers nothing.
    Probe dry(26.0f, 60.0f);
    dry.build();
    const StartReading none = dry.assessor->read(dry.land.grid->center(dry.land_cells()[0]));
    CHECK_FALSE(none.has_nearest);
    CHECK(none.nearest_text.find("No place") == 0);
}

TEST_CASE("the known land is centred on the start the player chose, not the eons' pick") {
    Simulation sim;
    world_at_picker(sim);
    const auto assessor = sim.start_assessor();
    const EonPlan picked = plan_eons(sim, true);
    REQUIRE(picked.valid);
    CHECK_FALSE(picked.species.start_chosen);
    // The passing place farthest from the suggestion, among a sample of land.
    const HexGrid &g = sim.grid();
    int far = -1;
    double far_km = 0.0;
    for (int c = 0; c < g.cell_count(); c += 5) {
        if (!assessor->passes(c)) continue;
        const double km = angle_between(g.center(c), picked.species.origin) * sim.params().radius_km;
        if (km > far_km) {
            far_km = km;
            far = c;
        }
    }
    REQUIRE(far >= 0);
    REQUIRE(far_km > 3000.0);
    const Vec3 start = g.center(far);
    CHECK_FALSE(sim.has_chosen_start());
    sim.apply(Command::choose_start(start));
    REQUIRE(sim.has_chosen_start());
    CHECK(angle_between(sim.chosen_start(), start) < 1e-9);
    CHECK(preview_commit(sim).ready);
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    const Species &sp = sim.species();
    CHECK(sp.start_chosen);
    CHECK(angle_between(sp.origin, start) * sim.params().radius_km < 120.0);
    CHECK(angle_between(sp.origin, picked.species.origin) * sim.params().radius_km > 3000.0);
    const SocietyWorld &w = sim.society_world();
    CHECK(angle_between(w.home(), start) * sim.params().radius_km < 120.0);
    // Every group is inside the reach measured from the start; fifty years on, on land its people know (the disc round
    // the start, and what lies round every place a group has lived).
    for (const Group &grp : sim.society().groups)
        CHECK(w.distance_km(w.home(), w.grid().center(grp.cell)) <= people::kMaxKnownKm + 1.0);
    run_years(sim, 50.0);
    for (const Group &grp : sim.society().groups) CHECK(knows_cell(sim.society(), w, grp.cell));
    CHECK(sim.society().known_km <= people::kMaxKnownKm);
    // The weather tools reach what is near the start and refuse what is not.
    int near = -1, beyond = -1;
    for (int c = 0; c < w.grid().cell_count(); ++c) {
        const double km = w.distance_km(w.home(), w.grid().center(c));
        if (near < 0 && km > 100.0 && km < 300.0) near = c;
        if (beyond < 0 && km > people::kMaxKnownKm + 200.0 && km < people::kMaxKnownKm + 400.0) beyond = c;
    }
    REQUIRE((near >= 0 && beyond >= 0));
    CHECK(out_of_reach(sim.society(), w, PlayerTool::Rain, w.grid().center(near)).empty());
    CHECK_FALSE(out_of_reach(sim.society(), w, PlayerTool::Rain, w.grid().center(beyond)).empty());
    // The choice is locked: another start is ignored and nothing is logged.
    const size_t logged = sim.command_log().size();
    sim.apply(Command::choose_start(picked.species.origin));
    CHECK(sim.command_log().size() == logged);
    CHECK(angle_between(sim.species().origin, sp.origin) < 1e-12);
}

TEST_CASE("a start that fails the floor cannot be confirmed, and an unchosen commit begins at a place that passes") {
    Simulation sim;
    world_at_picker(sim);
    const auto assessor = sim.start_assessor();
    const HexGrid &g = sim.grid();
    int bad = -1;
    for (int c = 0; c < g.cell_count() && bad < 0; ++c)
        if (!assessor->passes(c) && assessor->floor_of(c).land) bad = c;
    REQUIRE(bad >= 0);
    sim.apply(Command::choose_start(g.center(bad)));
    const CommitPreview pre = preview_commit(sim);
    CHECK_FALSE(pre.ready);
    CHECK(pre.reason.find("cannot begin the story") != std::string::npos);
    sim.apply(Command::of(CommandType::Commit));
    CHECK_FALSE(sim.locked());
    // No choice at all: the eons' pick, moved to a place that passes.
    Simulation unchosen;
    world_at_picker(unchosen);
    unchosen.apply(Command::of(CommandType::Commit));
    REQUIRE(unchosen.locked());
    CHECK_FALSE(unchosen.species().start_chosen);
    StartAssessor real(unchosen.society_world_mut(), unchosen.start_assessor()->survey_ptr());
    CHECK(real.passes(unchosen.species().origin_cell));
}

TEST_CASE("mana scales with the start's difficulty, only for starts the player chose, and a hard start earns nothing by itself") {
    CHECK(start_mana_scale(0.0) == doctest::Approx(1.0));
    CHECK(start_mana_scale(start::kEasyDifficulty) == doctest::Approx(1.0));
    CHECK(start_mana_scale(start::kHardDifficulty) == doctest::Approx(start::kManaScaleMax));
    CHECK(start_mana_scale(1.0) == doctest::Approx(start::kManaScaleMax));
    double last = 0.0;
    for (double d = 0.0; d <= 1.0; d += 0.05) {
        CHECK(start_mana_scale(d) >= last);
        CHECK(start_opening_mana(d) >= society::kStartMana);
        last = start_mana_scale(d);
    }
    CHECK(start_opening_mana(0.0) == doctest::Approx(society::kStartMana));
    CHECK(start_opening_mana(1.0) == doctest::Approx(society::kStartMana + start::kOpeningManaMax));

    Probe p(14.0f, 1000.0f);
    p.build();
    auto begin = [&](bool chosen, double difficulty, Society &s, Species &sp) {
        sp = species_at(p.land);
        sp.start_chosen = chosen;
        sp.start_difficulty = difficulty;
        sp.start_kind = "river valley";
        begin_society(s, p.world, sp, 0.0, 1.0, 0.0);
        s.attention = Attention::Never;
    };
    Society hard, easy, eons;
    Species hp, ep, np;
    begin(true, 0.9, hard, hp);
    begin(true, 0.1, easy, ep);
    begin(false, 0.9, eons, np);
    CHECK(hard.mana_scale == doctest::Approx(start::kManaScaleMax));
    CHECK(hard.mana == doctest::Approx(start_opening_mana(0.9)));
    CHECK(hard.mana > easy.mana);
    CHECK(easy.mana_scale == 1.0);
    CHECK(easy.mana == society::kStartMana);
    CHECK(eons.mana_scale == 1.0);  // the eons' pick keeps the base amounts
    CHECK(eons.mana == society::kStartMana);
    // Nothing is earned by starting hard: no milestone is marked reached.
    CHECK(hard.earned == 0u);
    // A milestone reached pays the base amount times the scale, once.
    detail::Ctx x{hard, p.world, hp, {}, 1.0};
    const double before = hard.mana;
    detail::award(x, kEarnedFirstHarvest, "the first crop", nullptr);
    CHECK(hard.mana == doctest::Approx(before + society::kFirstHarvestMana * start::kManaScaleMax));
    detail::award(x, kEarnedFirstHarvest, "again", nullptr);
    CHECK(hard.mana == doctest::Approx(before + society::kFirstHarvestMana * start::kManaScaleMax));
    detail::Ctx y{easy, p.world, ep, {}, 1.0};
    const double easy_before = easy.mana;
    detail::award(y, kEarnedFirstHarvest, "the first crop", nullptr);
    CHECK(easy.mana == doctest::Approx(easy_before + society::kFirstHarvestMana));
    // The record names a hard start; an easy one has no mark.
    CHECK(hard.start_record >= 0);
    CHECK(easy.start_record < 0);
    const RecordEntry *mark = hard.entry(hard.start_record);
    REQUIRE(mark);
    CHECK(mark->title.find("A hard start") == 0);
    CHECK(mark->open);
    // And the arrival says why they are there.
    CHECK(hard.record.front().kind == RecordKind::Arrival);
}

TEST_CASE("re-choosing the start before the commit cannot farm mana: only the last choice counts, and it locks") {
    Simulation sim;
    world_at_picker(sim);
    const auto assessor = sim.start_assessor();
    const HexGrid &g = sim.grid();
    std::vector<int> passing;
    for (int c = 0; c < g.cell_count(); c += 7)
        if (assessor->passes(c)) passing.push_back(c);
    REQUIRE(passing.size() >= 2);
    // The hardest and the easiest of a sample.
    int hardest = passing[0], easiest = passing[0];
    double hi = -1.0, lo = 2.0;
    for (const int c : passing) {
        const double d = assessor->survey().area(g.center(c)).difficulty;
        if (d > hi) { hi = d; hardest = c; }
        if (d < lo) { lo = d; easiest = c; }
    }
    MESSAGE("easiest " << lo << ", hardest " << hi << " of " << passing.size() << " starts sampled");
    sim.apply(Command::choose_start(g.center(hardest)));
    sim.apply(Command::choose_start(g.center(easiest)));
    sim.apply(Command::choose_start(g.center(hardest)));
    sim.apply(Command::choose_start(g.center(easiest)));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    CHECK(sim.species().start_chosen);
    CHECK(angle_between(sim.species().origin, g.center(easiest)) * sim.params().radius_km < 120.0);
    CHECK(sim.society().mana == doctest::Approx(start_opening_mana(sim.species().start_difficulty)));
    CHECK(sim.society().mana_scale == doctest::Approx(start_mana_scale(sim.species().start_difficulty)));
}

TEST_CASE("a hard start's first generation is told, and the founding story comes only after a lean time they came through") {
    Probe p(14.0f, 1000.0f);
    p.build();
    auto hard_start = [&](Society &s, Species &sp) {
        sp = species_at(p.land);
        sp.start_chosen = true;
        sp.start_difficulty = 0.8;
        sp.start_kind = "high desert";
        begin_society(s, p.world, sp, 0.0, 1.0, 0.0);
        s.attention = Attention::Never;
    };
    auto myths_of = [](const Society &s, MythKind k) {
        return static_cast<int>(std::count_if(s.myths.begin(), s.myths.end(), [k](const Myth &m) { return m.kind == k; }));
    };
    // Lean, and they came through: the record says so and the people tell a founding story.
    {
        Society s;
        Species sp;
        hard_start(s, sp);
        REQUIRE(s.start_record >= 0);
        s.last_hunger_years = 6.0;
        detail::Ctx x{s, p.world, sp, {}, 20.0};
        detail::start_report(x);
        CHECK_FALSE(s.start_reported);  // not before the generation is over
        x.now = start::kGenerationYears + 1.0;
        detail::start_report(x);
        CHECK(s.start_reported);
        const RecordEntry *mark = s.entry(s.start_record);
        REQUIRE(mark);
        CHECK(mark->effect.find("lean") != std::string::npos);
        CHECK_FALSE(mark->open);
        CHECK(myths_of(s, MythKind::Founding) == 1);
        const RecordEntry *story = last_of(s, RecordKind::Myth);
        REQUIRE(story);
        CHECK(story->cause_record == s.start_record);
        // Told once.
        detail::start_report(x);
        CHECK(myths_of(s, MythKind::Founding) == 1);
    }
    // They never went hungry: told, and no story.
    {
        Society s;
        Species sp;
        hard_start(s, sp);
        detail::Ctx x{s, p.world, sp, {}, start::kGenerationYears + 1.0};
        detail::start_report(x);
        CHECK(s.start_reported);
        CHECK(s.entry(s.start_record)->effect.find("every season") != std::string::npos);
        CHECK(myths_of(s, MythKind::Founding) == 0);
    }
    // The first generation did not hold: told as it was, and no story.
    {
        Society s;
        Species sp;
        hard_start(s, sp);
        s.last_hunger_years = 8.0;
        for (Group &g : s.groups) g.population *= 0.3;
        detail::Ctx x{s, p.world, sp, {}, start::kGenerationYears + 1.0};
        detail::start_report(x);
        CHECK(s.entry(s.start_record)->effect.find("did not hold") != std::string::npos);
        CHECK(myths_of(s, MythKind::Founding) == 0);
    }
    // An easy start has no mark and tells nothing.
    {
        Society s;
        Species sp = species_at(p.land);
        sp.start_chosen = true;
        sp.start_difficulty = 0.1;
        begin_society(s, p.world, sp, 0.0, 1.0, 0.0);
        s.last_hunger_years = 6.0;
        detail::Ctx x{s, p.world, sp, {}, start::kGenerationYears + 1.0};
        detail::start_report(x);
        CHECK_FALSE(s.start_reported);
        CHECK(myths_of(s, MythKind::Founding) == 0);
    }
}

TEST_CASE("starts in extreme places run the opening for fifty years, and differ for reasons the record can trace") {
    struct Site {
        const char *name;
        float temp, rain, elevation;
    };
    const Site sites[] = {{"river valley", 15.0f, 1000.0f, 200.0f}, {"forest", 11.0f, 1700.0f, 300.0f},
                          {"rainforest", 26.0f, 3000.0f, 100.0f},    {"mountain valley", 5.0f, 900.0f, 1900.0f},
                          {"high desert", 7.0f, 160.0f, 2100.0f},     {"polar tundra", -3.0f, 450.0f, 100.0f},
                          {"warm steppe", 20.0f, 420.0f, 200.0f}};
    int ran = 0;
    for (const Site &site : sites) {
        Probe p(site.temp, site.rain, site.elevation);
        p.build();
        const std::vector<int> cells = p.land_cells();
        int pick = -1;
        double best = 1e18;
        for (const int c : cells)
            if (p.assessor->passes(c)) {
                const double d = p.world.distance_km(p.land.grid->cell_at(p.land.home), c);
                if (d < best) {
                    best = d;
                    pick = c;
                }
            }
        if (pick < 0) {
            MESSAGE(site.name << ": no place passes the floor, so no start (the picker offers none)");
            continue;
        }
        Species sp = species_at(p.land);
        sp.origin = p.land.grid->center(pick);
        sp.origin_cell = pick;
        const StartReading r = p.assessor->read(sp.origin);
        sp.start_chosen = true;
        sp.start_difficulty = r.area.difficulty;
        sp.start_kind = r.kind;
        Society s;
        begin_society(s, p.world, sp, 0.0, 1.0, 0.0);
        s.attention = Attention::Never;
        REQUIRE(!s.groups.empty());
        const double start_people = s.population();
        double stores = 0.0;
        for (const Group &g : s.groups) stores += g.stores;
        const double months = 12.0 * stores / start_people;
        run(s, p.world, sp, 50.0);
        int moves = 0, settled = 0;
        for (const RecordEntry &e : s.record) {
            moves += e.kind == RecordKind::Moved;
            settled += e.kind == RecordKind::Settled;
        }
        int village = 0, camp = 0, band = 0;
        for (const Group &g : s.groups) {
            village += g.survival.home == Home::Village;
            camp += g.survival.home == Home::Camp;
            band += g.survival.home == Home::Band;
        }
        char line[512];
        std::snprintf(line, sizeof(line),
                      "%s (%s, difficulty %.2f): start %.0f people with %.1f months of food; after 50 years %.0f people in %zu groups "
                      "(bands/camps/villages %d/%d/%d), %d moves, %d settlements, mana %.1f, hungry until year %.1f",
                      site.name, r.kind.c_str(), r.area.difficulty, start_people, months, s.population(),
                      s.groups.size(), band, camp, village, moves, settled, s.mana, s.last_hunger_years);
        MESSAGE(line);
        ++ran;
        CHECK(std::isfinite(s.population()));
        CHECK(s.population() >= people::kMinGroup);
        CHECK(std::isfinite(s.mana));
        CHECK(s.mana >= 0.0);
        for (const Group &g : s.groups) {
            CHECK(p.world.land(g.cell).land);
            CHECK(p.world.land(g.cell).settle);
            CHECK(knows_cell(s, p.world, g.cell));  // planetwide: no edge, but where they live is known land
        }
    }
    CHECK(ran >= 5);
}

TEST_CASE("the start is saved at the picker and after the commit, replays the same, and an old save is refused") {
    Simulation a;
    world_at_picker(a);
    const auto assessor = a.start_assessor();
    const EonPlan picked = plan_eons(a, true);
    REQUIRE(picked.valid);
    a.apply(Command::choose_start(picked.species.origin));
    // Reopened at the picker: the choice is still there.
    std::vector<uint8_t> bytes = a.save();
    Simulation b;
    std::string error;
    REQUIRE(b.load(bytes.data(), bytes.size(), error));
    CHECK_FALSE(b.locked());
    REQUIRE(b.has_chosen_start());
    CHECK(angle_between(b.chosen_start(), picked.species.origin) < 1e-9);
    CHECK(b.state_hash() == a.state_hash());
    // Both begin the same story.
    a.apply(Command::of(CommandType::Commit));
    b.apply(Command::of(CommandType::Commit));
    REQUIRE((a.locked() && b.locked()));
    CHECK(a.state_hash() == b.state_hash());
    CHECK(a.species().start_chosen);
    CHECK(a.society().start_chosen);
    // Mid-opening: save, load, and both continue exactly.
    run_years(a, 5.0);
    run_years(b, 5.0);
    bytes = a.save();
    Simulation c;
    REQUIRE(c.load(bytes.data(), bytes.size(), error));
    CHECK(c.species().start_chosen);
    CHECK(c.species().start_kind == a.species().start_kind);
    CHECK(c.society().mana_scale == a.society().mana_scale);
    CHECK(c.state_hash() == a.state_hash());
    run_years(a, 30.0);
    run_years(c, 30.0);
    CHECK(c.state_hash() == a.state_hash());
    // A save from the last unsupported version before this sprint is refused, with a message.
    std::vector<uint8_t> old = bytes;
    old[8] = static_cast<uint8_t>(19);
    Simulation refused;
    CHECK_FALSE(refused.load(old.data(), old.size(), error));
    CHECK(error.find("older version") != std::string::npos);
}

namespace {

// The place near `want` of each kind a start can be read as: a passing cell
// whose reading names the kind, found by sampling the planet.
struct Candidate {
    int cell = -1;
    Vec3 where{0.0, 0.0, 1.0};
    std::string kind;
    double difficulty = 0.0;
};

std::vector<Candidate> contrasting_starts(Simulation &sim, size_t wanted) {
    const auto assessor = sim.start_assessor();
    const HexGrid &g = sim.grid();
    const char *kinds[] = {"river valley", "desert", "polar coast", "forest", "mountain valley", "tundra", "savanna", "coast"};
    std::vector<Candidate> out;
    for (const char *kind : kinds) {
        for (int c = 3; c < g.cell_count(); c += 17) {
            if (!assessor->passes(c)) continue;
            const StartReading r = assessor->read(g.center(c));
            if (r.kind.find(kind) == std::string::npos) continue;
            out.push_back({c, g.center(c), r.kind, r.area.difficulty});
            break;
        }
        if (out.size() >= wanted) break;
    }
    return out;
}

}  // namespace

TEST_CASE("no start leaves a trouble the weather tools cannot reach inside the known land") {
    Simulation probe;
    world_at_picker(probe);
    const std::vector<Candidate> starts = contrasting_starts(probe, 4);
    REQUIRE(starts.size() >= 3);
    for (const Candidate &s : starts) {
        Simulation sim;
        world_at_picker(sim);
        sim.apply(Command::choose_start(s.where));
        sim.apply(Command::of(CommandType::Commit));
        REQUIRE(sim.locked());
        sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        const SocietyWorld &w = sim.society_world();
        int checked = 0, unreachable = 0;
        for (int year = 0; year < 80; year += 2) {
            run_years(sim, 2.0);
            for (const Problem &p : sim.society().problems) {
                ++checked;
                if (!out_of_reach(sim.society(), w, PlayerTool::Rain, p.center).empty() ||
                    !out_of_reach(sim.society(), w, PlayerTool::Rain, p.target).empty())
                    ++unreachable;
            }
        }
        MESSAGE(s.kind << ": " << checked << " trouble checks over 80 years, " << unreachable << " beyond the weather's reach");
        CHECK(unreachable == 0);
    }
}

TEST_CASE("five contrasting starts, the same world, the first fifty years" * doctest::skip(true)) {
    Simulation probe;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(probe.create(cfg, error));
    probe.apply(Command::set_paused(true));
    const std::vector<Candidate> starts = contrasting_starts(probe, 8);
    for (const Candidate &s : starts) {
        Simulation sim;
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::set_paused(true));
        const StartReading r = sim.start_assessor()->read(s.where);
        sim.apply(Command::choose_start(s.where));
        sim.apply(Command::of(CommandType::Commit));
        REQUIRE(sim.locked());
        sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        const SocietyWorld &w = sim.society_world();
        std::string hardest;
        for (int i = 0; i < kHardshipCount; ++i)
            if (r.area.readings[i].score > 0.5) hardest += std::string(hardship_short_name(i)) + " " + std::to_string(static_cast<int>(100 * r.area.readings[i].score)) + "%; ";
        std::printf("\n== %s at %s: difficulty %.0f%% (mana x%.2f, opening %.1f), food in a bad year %.0f%%, water %s; hardest: %s\n",
                    s.kind.c_str(), place_text(s.where).c_str(), 100.0 * r.area.difficulty, r.mana_scale, r.opening_mana,
                    100.0 * r.food_share, r.water_text.c_str(), hardest.c_str());
        const double start_people = sim.society().population();
        double stores0 = 0.0;
        for (const Group &g : sim.society().groups) stores0 += g.stores;
        int first_camp = -1, first_village = -1, first_move = -1;
        int troubles = 0, last_problem_id = -1;
        std::string kinds;
        double max_km = 0.0;
        for (int year = 1; year <= 50; ++year) {
            run_years(sim, 1.0);
            const Society &so = sim.society();
            for (const Group &g : so.groups) {
                max_km = std::max(max_km, w.distance_km(w.home(), w.grid().center(g.cell)));
                if (first_camp < 0 && g.survival.home == Home::Camp) first_camp = year;
                if (first_village < 0 && g.survival.home == Home::Village) first_village = year;
            }
            if (first_move < 0)
                for (const RecordEntry &e : so.record)
                    if (e.kind == RecordKind::Moved) first_move = year;
            for (const Problem &p : so.problems)
                if (p.id > last_problem_id) {
                    last_problem_id = p.id;
                    ++troubles;
                    kinds += p.kind == ProblemKind::Drought ? "drought " : p.kind == ProblemKind::Flood ? "flood " : p.kind == ProblemKind::Cold ? "cold " : "crowding ";
                }
        }
        const Society &so = sim.society();
        double stores = 0.0;
        int moves = 0;
        for (const Group &g : so.groups) stores += g.stores;
        for (const RecordEntry &e : so.record) moves += e.kind == RecordKind::Moved;
        std::printf("   people %.0f -> %.0f in %zu groups; stores %.2f -> %.2f person-years each; first camp y%d, first village y%d, first move y%d (%d moves); "
                    "range %.0f km; troubles %d (%s); mana %.1f; hunger last y%.1f; first harvest %s\n",
                    start_people, so.population(), so.groups.size(), stores0 / start_people, stores / std::max(1.0, so.population()),
                    first_camp, first_village, first_move, moves, max_km, troubles, kinds.c_str(), so.mana, so.last_hunger_years,
                    so.cultivation ? ("y" + std::to_string(static_cast<int>(so.first_harvest_years))).c_str() : "none");
        for (const RecordEntry &e : so.record)
            if (e.years < 1.0 || e.kind == RecordKind::Milestone || e.kind == RecordKind::Myth)
                std::printf("   record y%.0f: %s | %s\n", e.years, e.title.c_str(), (e.cause.empty() ? e.text : e.cause).c_str());
    }
}

TEST_CASE("a place the picker passes still passes in the people's own world after the commit" * doctest::skip(true)) {
    for (const int level : {6, 7}) {
        Simulation sim;
        WorldConfig cfg;
        cfg.seed = 1;
        cfg.use_presets = true;
        cfg.grid_level = level;
        cfg.climate_level = level - 2;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::set_paused(true));
        const auto before = sim.start_assessor();
        std::vector<int> cells;
        for (int c = 0; c < sim.grid().cell_count(); c += 7)
            if (before->passes(c)) cells.push_back(c);
        std::vector<double> bt(sim.grid().cell_count(), 0.0), br(sim.grid().cell_count(), 0.0);
        for (int c : cells) {
            bt[c] = before->world().land(c).temp_c;
            br[c] = before->world().land(c).rain_mm;
        }
        std::vector<int8_t> was(sim.grid().cell_count(), 0);
        for (int c : cells) was[c] = 1;
        sim.apply(Command::choose_start(sim.grid().center(cells.front())));
        sim.apply(Command::of(CommandType::Commit));
        REQUIRE(sim.locked());
        StartAssessor after(const_cast<SocietyWorld &>(sim.society_world()), sim.start_assessor()->survey_ptr());
        double dt = 0.0, dr = 0.0, mt = 0.0, mr = 0.0;
        for (int c : cells) {
            const LandYield &y = const_cast<SocietyWorld &>(sim.society_world()).land(c);
            dt += y.temp_c - bt[c];
            dr += y.rain_mm - br[c];
            mt = std::max(mt, std::fabs(y.temp_c - bt[c]));
            mr = std::max(mr, std::fabs(y.rain_mm - br[c]));
        }
        MESSAGE("mean change after: temp " << dt / cells.size() << " C (max " << mt << "), rain " << dr / cells.size() << " mm (max " << mr << ")");
        int still = 0, water = 0, food = 0;
        for (int c : cells) {
            const auto f = after.floor_of(c);
            still += after.passes(c);
            water += !f.water_ok;
            food += !f.food_ok;
        }
        MESSAGE("level " << level << ": " << cells.size() << " passing cells sampled; " << still << " still pass after; failing water " << water << ", food " << food);
    }
}
