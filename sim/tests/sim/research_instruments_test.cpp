// The research runner's measurements (sim/research/instruments.h): they change nothing, and on worlds whose
// answers are known by construction they say so.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "../../research/instruments.h"

using namespace societas;
using namespace societas::research;

namespace {

void island(Land &l, double x, double y, double r) {
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (std::hypot(l.x(c) - x, l.y(c) - y) < r && dot(l.grid->center(c), l.home) > 0.0) l.elev[c] = 200.0f;
}

// The made-up continent (1,700 km round), and off it: an island across a strait, one that only a stop there
// brings within a strait's width, one 250 km off, and one no shore bird tells of.
struct Sea : Land {
    Sea() : Land(7) {
        island(*this, 1950.0, 0.0, 180.0);    // ~70 km
        island(*this, 2370.0, 0.0, 170.0);    // ~70 km past it, ~500 km from the continent
        island(*this, 0.0, 2150.0, 200.0);    // ~250 km
        island(*this, -3000.0, 0.0, 300.0);   // ~1,000 km
    }
};

Reach reach_at(const Survey &s, const SocietyWorld &w, int cell) {
    return s.landmasses[static_cast<size_t>(w.landmass(cell))].reach;
}

bool has(const std::string &json, const std::string &part) { return json.find(part) != std::string::npos; }

}  // namespace

TEST_CASE("research: measuring a history leaves it as it was, to the last bit") {
    const auto run = [](bool measured) {
        Simulation sim;
        WorldConfig config;
        config.seed = 7;
        config.use_presets = true;
        config.grid_level = 5;
        config.climate_level = 5 - kClimateLevelOffset;
        std::string error;
        REQUIRE(sim.create(config, error));
        sim.apply(Command::of(CommandType::Commit));
        sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        sim.apply(Command::set_speed(society::kLastSpeedIndex));
        sim.apply(Command::set_paused(false));
        const double first = sim.era_years();
        std::vector<uint64_t> hashes;
        std::unique_ptr<Instruments> tools;
        if (measured) tools = std::make_unique<Instruments>(sim.society(), sim.society_world());
        size_t said = 0;
        for (int year = 1; year <= 200; ++year) {
            sim.apply(Command::set_paused(false));
            sim.step();
            if (tools) {
                const double at = sim.era_years() - first;
                tools->observe(sim.society(), sim.society_world(), at);
                if (year % 20 == 0)
                    said += tools->exploration(sim.society(), sim.society_world(), at).size() +
                            tools->subsistence(sim.society(), sim.society_world(), at).size() +
                            tools->cultures(sim.society(), sim.society_world(), at).size() +
                            tools->supply(sim.society(), sim.society_world()).size() +
                            tools->health(sim.society(), sim.society_world()).size() +
                            tools->history(sim.society(), sim.society_world()).size();
            }
            if (year % 50 == 0) hashes.push_back(sim.state_hash());
        }
        CHECK((said > 0) == measured);
        return hashes;
    };
    CHECK(run(false) == run(true));
}

TEST_CASE("research: land is reachable by the water before it, whoever has been there") {
    Sea l;
    SocietyWorld w;
    l.world(w);
    const Survey s = survey_land(w, l.at(0.0, 0.0));
    CHECK(reach_at(s, w, l.at(0.0, 0.0)) == Reach::Home);
    CHECK(reach_at(s, w, l.at(1950.0, 0.0)) == Reach::Strait);
    CHECK(reach_at(s, w, l.at(2370.0, 0.0)) == Reach::Strait);
    CHECK(reach_at(s, w, l.at(0.0, 2150.0)) == Reach::NearShore);
    CHECK(reach_at(s, w, l.at(-3000.0, 0.0)) == Reach::Ocean);
    const Landmass &home = s.landmasses[static_cast<size_t>(w.landmass(l.at(0.0, 0.0)))];
    CHECK(home.habitable_km2 > 0.9 * 3.14159 * 1700.0 * 1700.0);  // flat, watered and temperate
    CHECK(home.habitable_km2 < 1.1 * 3.14159 * 1700.0 * 1700.0);
    CHECK(home.first_year == -1.0);
    const auto regions = std::count_if(s.regions.begin(), s.regions.end(), [](const Region &r) { return r.counts && r.reach == Reach::Home; });
    CHECK(regions > 150);  // about 9 million km2 in regions of about 50,000
    CHECK(regions < 230);

    SUBCASE("ice is no one's to live on, and no stepping stone") {
        for (int c = 0; c < l.grid->cell_count(); ++c)
            if (l.on_land(c) && l.x(c) > 1750.0 && l.x(c) < 2150.0 && std::fabs(l.y(c)) < 300.0) l.temp[c] = -20.0f;
        SocietyWorld cold;
        l.world(cold);
        const Survey t = survey_land(cold, l.at(0.0, 0.0));
        CHECK(t.landmasses[static_cast<size_t>(cold.landmass(l.at(1950.0, 0.0)))].habitable_km2 == 0.0);
        CHECK(reach_at(t, cold, l.at(2370.0, 0.0)) == Reach::Ocean);
    }
}

TEST_CASE("research: foundings, crossings, camps and ways of life are counted as they happen") {
    Sea l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    if (s.peoples.empty()) add_people(s, l.home, "Far");
    s.peoples[0].sail_since = -1.0;
    s.groups.reserve(16);
    Group &band = add_group(s, w, l.at(1600.0, 0.0), 100.0, 1.0);
    band.way = Way::Foraging;
    band.survival.home = Home::Band;
    Instruments t(s, w);
    CHECK(t.counts().daughters + t.counts().pioneers == 0);
    CHECK(t.milestone("village") == -1.0);

    s.groups[0].survival.home = Home::Camp;
    s.groups[0].cell = l.at(1550.0, 0.0);
    t.observe(s, w, 1.0);
    CHECK(t.counts().moves == 1);
    CHECK(t.milestone("camp") == 1.0);
    s.groups[0].survival.home = Home::Village;
    s.groups[0].way = Way::Farming;
    t.observe(s, w, 2.0);
    CHECK(t.counts().settled == 1);
    CHECK(t.counts().to_farming == 1);
    CHECK(t.milestone("half_farm") == 2.0);

    const int32_t parent = s.groups[0].id;
    add_group(s, w, l.at(1450.0, 0.0), 50.0, 1.0).parent = parent;   // next door
    add_group(s, w, l.at(0.0, 0.0), 50.0, 1.0).parent = parent;      // far
    t.observe(s, w, 3.0);
    CHECK(t.counts().daughters == 1);
    CHECK(t.counts().pioneers == 1);
    CHECK(t.counts().crossings == std::array<int, 3>{0, 0, 0});
    add_group(s, w, l.at(1950.0, 0.0), 50.0, 1.0).parent = parent;   // over the strait, without ships
    t.observe(s, w, 4.0);
    s.peoples[0].sail_since = 4.0;
    add_group(s, w, l.at(0.0, 2150.0), 50.0, 1.0).parent = parent;   // 250 km of water, under sail
    add_group(s, w, l.at(-3000.0, 0.0), 50.0, 1.0).parent = parent;
    t.observe(s, w, 5.0);
    CHECK(t.counts().crossings == std::array<int, 3>{1, 1, 1});
    CHECK(t.counts().crossings_before_sail == 1);
    CHECK(t.milestone("strait_crossing") == 4.0);
    CHECK(t.land().landmasses[static_cast<size_t>(w.landmass(l.at(1950.0, 0.0)))].first_year == 4.0);
    s.groups.erase(s.groups.begin() + 1);
    t.observe(s, w, 6.0);
    CHECK(t.counts().ended == 1);

    // Everyone stands in one box of the table, and in the right one.
    for (Group &g : s.groups) {
        g.survival.home = Home::Village;
        g.way = Way::Farming;
    }
    s.groups[1].survival.home = Home::Band;
    s.groups[1].way = Way::Foraging;
    s.groups[2].survival.home = Home::Camp;
    s.groups[2].way = Way::Herding;
    REQUIRE(s.groups.size() == 5);
    const std::string how = t.subsistence(s, w, 6.0);
    const std::string none = "{\"groups\":0,\"people\":0}", one = "{\"groups\":1,\"people\":50}";
    CHECK(has(how, "\"band\":{\"foraging\":" + one + ",\"farming\":" + none + ",\"herding\":" + none + "}"));
    CHECK(has(how, "\"camp\":{\"foraging\":" + none + ",\"farming\":" + none + ",\"herding\":" + one + "}"));
    CHECK(has(how, "\"village\":{\"foraging\":" + none + ",\"farming\":{\"groups\":3,\"people\":200},\"herding\":" + none + "}"));
    CHECK(has(t.exploration(s, w, 6.0), "\"strait\":{\"reachable\":2,\"lived_on\":1}"));
}

TEST_CASE("research: a craft's chain is cut where it is cut") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    if (s.peoples.empty()) add_people(s, l.home, "Far");
    const int cell = l.at(0.0, 0.0);
    add_group(s, w, cell, 1000.0, 1.0);
    Group &g = s.groups[0];
    const Metal &iron = kMetals[1];
    REQUIRE(iron.good == economy::kIron);
    const auto lay = [&](int mineral) {  // a bed here (or none, whatever the seed laid), and none beside it
        std::vector<std::pair<int32_t, SourceEdit>> beds;
        SourceEdit none, bed;
        none.mineral = -2;
        bed.mineral = mineral;
        beds.emplace_back(cell, bed);
        for (int e = w.grid().neighbor_begin(cell); e < w.grid().neighbor_end(cell); ++e) beds.emplace_back(w.grid().neighbor(e), none);
        std::sort(beds.begin(), beds.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        w.set_sources(beds);
    };
    Instruments t(s, w);
    const auto stop = [&](bool linked = false) { return std::string(broken_name(t.broken_link(s, w, g, iron, linked))); };
    const size_t k = economy::kIron, p = culture::kIronWork;

    lay(-2);
    CHECK(stop() == "no_bed");
    CHECK(stop(true) == "no_shipment");
    lay(economy::kIron);
    CHECK(stop() == "unfound");
    s.finds.push_back({g.people, cell, economy::kIron});
    CHECK(stop() == "undug");
    s.ore_drawn.push_back({cell, economy::kIron, 1e9f, 0});
    CHECK(stop() == "spent");
    s.ore_drawn.clear();
    g.econ.last.made[k] = 5.0;
    CHECK(stop() == "trickle");
    g.econ.last.used[k] = 0.5 * g.population * economy::need_of(economy::kIron);
    CHECK(stop() == "no_knowledge");
    g.culture.known.set(p);
    g.culture.against[p] = static_cast<uint8_t>(culture::Against::Hands);
    CHECK(stop() == "against_hands");
    g.culture.against[p] = static_cast<uint8_t>(culture::Against::Rests);
    CHECK(stop() == "against_rests");
    g.culture.use[p] = 1.0f;
    CHECK(stop() == "in_use");
    // Coal is burned as it comes: there is no craft to know, and the figures say so rather than say none.
    const std::string all = t.supply(s, w);
    CHECK(has(all, "\"iron\":{\"stops\":{\"in_use\":1}"));
    CHECK(has(all, "\"knows\":null,\"uses\":null"));
}
