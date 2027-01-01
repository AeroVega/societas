#include <algorithm>
#include <cstdio>
#include <vector>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

bool told(const Society &s, const char *title) {
    return std::any_of(s.record.begin(), s.record.end(),
                       [title](const RecordEntry &e) { return e.title.find(title) == 0 && !e.cause.empty(); });
}

int homes(const Society &s, Home home) {
    return static_cast<int>(std::count_if(s.groups.begin(), s.groups.end(),
                                         [home](const Group &g) { return g.survival.home == home; }));
}

void run(Society &s, SocietyWorld &w, Species &sp, int seasons) {
    for (int i = 0; i < seasons; ++i) advance_society(s, w, sp, s.season_end_years());
}

Land opening_land(float temp, float rain) {
    Land l;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (!l.on_land(c)) continue;
        const double x = l.x(c), y = l.y(c);
        l.elev[c] = x < -140.0 ? -45.0f : static_cast<float>(35.0 + 0.08 * (x + 140.0) + 0.46 * std::fabs(y));
        l.temp[c] = temp;
        l.rain[c] = rain;
    }
    return l;
}

Society start(const Land &l, SocietyWorld &w, Species &sp) {
    l.world(w);  // seed 7, shared with the peoples' scenarios
    sp = species_at(l);
    Society s;
    begin_society(s, w, sp, 0.0, 1.0, 0.0);
    s.attention = Attention::Never;
    return s;
}

void checkpoint(const char *scenario, const Society &s) {
    int herding = 0, fishing = 0, hearths = 0, caches = 0;
    for (const Group &g : s.groups) {
        herding += g.way == Way::Herding;
        fishing += g.survival.provision == Provision::Fished;
        hearths += g.survival.fire;
        caches += g.survival.cache_cell >= 0;
    }
    MESSAGE(std::string(scenario) << " y" << s.season_start_years << " population " << s.population() <<
            " band/camp/village " << homes(s, Home::Band) << "/" << homes(s, Home::Camp) << "/" << homes(s, Home::Village) <<
            " hearths " << hearths << " caches " << caches << " fish/herd " << fishing << "/" << herding <<
            " first crop " << s.first_harvest_years);
}

}  // namespace

TEST_CASE("opening survival follows local subsistence and a change in valley rainfall") {
    const Land valley = opening_land(16.0f, 890.0f);
    const Land tundra = opening_land(-3.0f, 890.0f);
    const Land drier = opening_land(16.0f, 95.0f);
    SocietyWorld vw, tw, dw;
    Species vp, tp, dp;
    Society v = start(valley, vw, vp), t = start(tundra, tw, tp), d = start(drier, dw, dp);
    CHECK(homes(v, Home::Band) == static_cast<int>(v.groups.size()));
    CHECK(homes(t, Home::Band) == static_cast<int>(t.groups.size()));
    CHECK_FALSE(v.cultivation);
    const int seasons[] = {0, 4, 12, 24, 48};
    int prev = 0;
    for (const int season : seasons) {
        run(v, vw, vp, season - prev);
        run(t, tw, tp, season - prev);
        run(d, dw, dp, season - prev);
        checkpoint("valley", v);
        checkpoint("tundra", t);
        checkpoint("drier valley", d);
        if (season == 4) {
            CHECK(told(v, "A hearth"));
            CHECK(homes(v, Home::Village) == 0);
            CHECK(v.links.empty());
        }
        // With land-hand gathering (people::kLandHandShare) the tundra band settles as early as the valley does.
        if (season == 12 || season == 24) CHECK(homes(v, Home::Village) >= homes(t, Home::Village));
        prev = season;
    }
    CHECK(homes(v, Home::Village) > 0);
    CHECK(told(v, "The camp weathers the lean season"));
    CHECK(v.cultivation);
    CHECK_FALSE(v.links.empty());
    CHECK_FALSE(t.cultivation);
    CHECK(told(t, "Shelters banked against the cold"));
    CHECK(std::all_of(t.groups.begin(), t.groups.end(),
                      [](const Group &g) { return g.survival.provision == Provision::Fished; }));
    CHECK(v.population() > d.population() * 1.10);
    CHECK(std::any_of(d.groups.begin(), d.groups.end(),
                      [](const Group &g) { return g.survival.provision == Provision::Fished; }));
}

TEST_CASE("a band can leave a real cache, keep it, and settle elsewhere when conditions change") {
    const Land l = opening_land(12.0f, 750.0f);
    SocietyWorld world;
    Species sp;
    Society s = start(l, world, sp);
    s.groups.resize(1);
    s.groups.reserve(256);
    Group &g = s.groups.front();
    const int home = g.cell;
    g.population = 40.0;
    g.survival.home = Home::Camp;
    g.survival.work = 0.15;
    g.survival.fire = true;
    g.survival.preserve = true;
    g.stores = g.population * 0.21;
    // A sudden late frost makes a dry, prepared camp worth leaving. It can
    // still hold the cached supplies after the band takes its portable food.
    WeatherEvent dry;
    dry.id = 812;
    dry.parent = 811;
    dry.center = world.grid().center(home);
    dry.radius_km = 26.0;
    dry.start_years = s.season_end_years();
    dry.end_years = dry.start_years + s.season_years;
    dry.warm_c = -32.0;
    s.events.push_back(dry);
    run(s, world, sp, 1);
    CHECK(g.cell != home);
    CHECK(g.survival.cache_cell == home);
    CHECK(g.survival.cached_food() > 0.0);
    CHECK(g.stores <= g.population * 0.16 + 0.01);
    CHECK(told(s, "A cache left"));

    ByteWriter writer;
    s.save(writer);
    ByteReader reader(writer.bytes().data(), writer.bytes().size());
    Society loaded;
    REQUIRE(loaded.load(reader, world.grid().cell_count()));
    CHECK(loaded.groups.front().survival.cached_food() == g.survival.cached_food());
    Species replay = sp;
    run(s, world, sp, 8);
    run(loaded, world, replay, 8);
    // With land-hand gathering the new site feeds the band, so it moves on rather than returning; the cache is kept.
    CHECK(told(s, "The band moves camp"));
    CHECK(s.groups.front().survival.cached_food() > 0.0);
    CHECK(loaded.groups.front().survival.cache_cell == s.groups.front().survival.cache_cell);
    CHECK(loaded.groups.front().stores == s.groups.front().stores);
}

TEST_CASE("opening survival can support a herding village on dry grass") {
    const Land steppe = opening_land(16.0f, 270.0f);
    SocietyWorld world;
    steppe.world(world);
    Species sp = species_at(steppe);
    int pasture = -1;
    for (int cell : world.rings(sp.origin_cell, 6)) {
        const LandYield &y = world.land(cell);
        if (y.settle && !y.river && !y.coast && !y.lake_shore &&
            y.herd > 1.5 * y.forage && y.herd > y.fields && y.forage > 180.0) {
            pasture = cell;
            break;
        }
    }
    REQUIRE(pasture >= 0);
    sp.origin_cell = pasture;
    sp.origin = world.grid().center(pasture);
    Society s;
    begin_society(s, world, sp, 0.0, 1.0, 0.0);
    // Living Resources: wild flocks graze this grass (a band herds only animals it finds or holds).
    living::Range flocks;
    flocks.kind = living::kHillFlock;
    flocks.cell = pasture;
    flocks.radius_km = 400.0f;
    s.living.ranges.push_back(flocks);
    living::sync_living(s, world, 0.0);
    s.attention = Attention::Never;
    run(s, world, sp, 24);
    const Group &g = s.groups.front();
    CHECK(g.way == Way::Herding);
    CHECK(g.population > 150.0);
    CHECK(g.survival.home == Home::Village);
    CHECK(told(s, "The band keeps herds"));
}

TEST_CASE("opening survival: write normal-game checkpoint saves" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    const auto save = [&](const char *stage) {
        const std::string path = std::string("build/opening_") + stage + ".societas";
        const auto bytes = sim.save();
        std::FILE *file = std::fopen(path.c_str(), "wb");
        REQUIRE(file != nullptr);
        CHECK(std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size());
        std::fclose(file);
        checkpoint(stage, sim.society());
    };
    save("band");
    bool camp = false;
    bool village = false;
    Simulation reopened;
    for (int step = 0; step < 4000 && !village; ++step) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
        if (camp) {
            if (reopened.paused()) reopened.apply(Command::set_paused(false));
            reopened.step();
        }
        const Home h = sim.society().groups.front().survival.home;
        if (h == Home::Camp && !camp) {
            save("camp");
            const auto bytes = sim.save();
            REQUIRE(reopened.load(bytes.data(), bytes.size(), error));
            CHECK(reopened.state_hash() == sim.state_hash());
            camp = true;
        }
        if (h == Home::Village) {
            save("village");
            CHECK(reopened.state_hash() == sim.state_hash());
            village = true;
        }
    }
    CHECK(camp);
    CHECK(village);
}

TEST_CASE("a people whose bands become villages learns its first practice no earlier than its first village") {
    const Land valley = opening_land(16.0f, 890.0f);
    SocietyWorld world;
    Species sp;
    Society s = start(valley, world, sp);
    REQUIRE(homes(s, Home::Band) == static_cast<int>(s.groups.size()));
    double first_village = -1.0, first_practice = -1.0;
    std::vector<int32_t> villages;  // groups that have been villages
    for (int season = 0; season < 320 && first_practice < 0.0; ++season) {
        run(s, world, sp, 1);
        for (const Group &g : s.groups) {
            const bool village = g.survival.home == Home::Village;
            if (village && std::find(villages.begin(), villages.end(), g.id) == villages.end()) villages.push_back(g.id);
            if (first_village < 0.0 && village) first_village = s.season_start_years;
            // A group that has never been a village knows no practice.
            if (std::find(villages.begin(), villages.end(), g.id) == villages.end()) CHECK(g.culture.known.none());
            if (first_practice < 0.0 && g.culture.known.any()) first_practice = s.season_start_years;
        }
    }
    MESSAGE("first village y" << first_village << ", first practice y" << first_practice);
    REQUIRE(first_village >= 0.0);
    REQUIRE(first_practice >= 0.0);
    CHECK(first_practice > first_village);
}

TEST_CASE("a band with every reason to raise palisades learns nothing until it is a village") {
    const Land valley = opening_land(16.0f, 890.0f);
    SocietyWorld world;
    Species sp;
    Society s = start(valley, world, sp);
    REQUIRE(!s.groups.empty());
    Group &g = s.groups.front();
    REQUIRE(g.survival.mobile());
    auto year = [&]() {
        Group &band = s.groups.front();
        band.culture.need[culture::kPalisades] = 5.0f;  // raided again and again
        band.culture.war_hands = 1.0;                   // at war: the threat is now
        detail::Ctx ctx{s, world, sp, {}, s.season_end_years()};
        detail::yearly_culture(ctx);
        s.season_start_years += 1.0;
    };
    for (int y = 0; y < 5; ++y) year();
    CHECK(s.groups.front().culture.known.none());
    CHECK(s.groups.front().culture.use[culture::kPalisades] == 0.0f);
    CHECK(s.groups.front().culture.work[culture::kPalisades] == 0.0f);
    s.groups.front().survival.home = Home::Village;
    for (int y = 0; y < 10 && !s.groups.front().culture.knows(culture::kPalisades); ++y) year();  // a few years of raids
    CHECK(s.groups.front().culture.knows(culture::kPalisades));
}
