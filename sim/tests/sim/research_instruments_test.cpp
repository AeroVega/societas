// The research runner's measurements (sim/research/instruments.h): they change nothing, and on worlds whose
// answers are known by construction they say so.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "../../research/instruments.h"
#include "../../core/src/sim/society_internal.h"
#include "societas/sim/living.h"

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

// The number a figure holds in a JSON block: figure_of(json, "now", "footholds").
double figure_of(const std::string &json, const char *block, const char *name) {
    const size_t at = json.find(std::string("\"") + block + "\":{");
    REQUIRE(at != std::string::npos);
    const size_t key = json.find(std::string("\"") + name + "\":", at);
    REQUIRE(key != std::string::npos);
    return std::stod(json.substr(key + std::string(name).size() + 3));
}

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

TEST_CASE("research: a foothold opens its own land and the straits beyond it, and moves nothing else") {
    // The made-up sea, with a second island a strait past the far ocean one.
    struct FarSea : Sea {
        FarSea() { island(*this, -3000.0, 500.0, 170.0); }  // a strait from the ocean island, far from all else
    } l;
    SocietyWorld w;
    l.world(w);
    const int home = l.at(0.0, 0.0), far = l.at(-3000.0, 0.0), beyond = l.at(-3000.0, 500.0);
    REQUIRE(w.landmass(far) != w.landmass(home));
    REQUIRE(w.landmass(beyond) != w.landmass(far));
    const Survey land = survey_land(w, home);
    const auto &of = [&](int cell) -> const Landmass & { return land.landmasses[static_cast<size_t>(w.landmass(cell))]; };
    REQUIRE(of(far).reach == Reach::Ocean);
    REQUIRE(of(beyond).reach == Reach::Ocean);
    CHECK(of(far).cluster != of(home).cluster);
    CHECK(of(beyond).cluster == of(far).cluster);                            // a strait joins them
    CHECK(of(l.at(1950.0, 0.0)).cluster == of(home).cluster);                // and the home's strait islands to home
    CHECK(of(l.at(2370.0, 0.0)).cluster == of(home).cluster);
    CHECK(of(l.at(0.0, 2150.0)).cluster != of(home).cluster);                // 250 km is no strait

    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    if (s.peoples.empty()) add_people(s, l.home, "Far");
    s.groups.reserve(4);
    add_group(s, w, home, 100.0, 1.0);
    Instruments t(s, w);
    const auto figure = [&](const std::string &json, const char *block, const char *name) {
        const size_t at = json.find(std::string("\"") + block + "\":{");
        const size_t key = json.find(std::string("\"") + name + "\":", at);
        REQUIRE(at != std::string::npos);
        REQUIRE(key != std::string::npos);
        return std::stod(json.substr(key + std::string(name).size() + 3));
    };
    const std::string before = t.expansion(s, w), reach_before = t.exploration(s, w, 0.0);
    const double fixed = figure(before, "fixed", "habitable_km2");
    CHECK(figure(before, "current", "footholds") == 1);
    CHECK(figure(before, "current", "habitable_km2") == fixed);
    CHECK(figure(before, "current", "regions") == figure(before, "fixed", "regions"));
    CHECK(figure(before, "global", "habitable_km2") > fixed);

    // A daughter settlement across the ocean: its island and the one a strait beyond it open; home reach is as it was.
    add_group(s, w, far, 50.0, 1.0).parent = s.groups[0].id;
    t.observe(s, w, 40.0);
    const std::string after = t.expansion(s, w);
    CHECK(figure(after, "fixed", "habitable_km2") == fixed);
    CHECK(figure(after, "fixed", "regions") == figure(before, "fixed", "regions"));
    CHECK(figure(after, "current", "footholds") == 2);
    CHECK(figure(after, "current", "habitable_km2") == doctest::Approx(fixed + of(far).habitable_km2 + of(beyond).habitable_km2));
    CHECK(figure(after, "current", "regions") > figure(before, "current", "regions"));
    CHECK(figure(after, "inhabited", "landmasses_now") == 2);
    CHECK(t.counts().crossings == std::array<int, 3>{0, 0, 1});  // the move was what it always was
    CHECK(has(t.screening(w), "40"));                             // the regions there opened in year 40
    // The static reach figures are the old ones: nothing about them moved.
    CHECK(has(t.exploration(s, w, 40.0), "\"strait\":{\"reachable\":2"));
    CHECK(has(reach_before, "\"strait\":{\"reachable\":2"));

    // The daughter gone: what is held today closes again, what was ever opened does not.
    s.groups.pop_back();
    t.observe(s, w, 41.0);
    const std::string gone = t.expansion(s, w);
    CHECK(figure(gone, "current", "footholds") == 1);
    CHECK(figure(gone, "current", "habitable_km2") == fixed);
    CHECK(figure(gone, "historical", "footholds") == 2);
    CHECK(figure(gone, "historical", "habitable_km2") == figure(after, "current", "habitable_km2"));
}

TEST_CASE("research: a band that visits a landmass is present and has lived there, but opens none of it") {
    struct FarSea : Sea {
        FarSea() { island(*this, -3000.0, 500.0, 170.0); }
    } l;
    SocietyWorld w;
    l.world(w);
    const int home = l.at(0.0, 0.0), far = l.at(-3000.0, 0.0);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    if (s.peoples.empty()) add_people(s, l.home, "Far");
    s.groups.reserve(4);
    add_group(s, w, home, 100.0, 1.0);  // a village at home
    Instruments t(s, w);
    t.observe(s, w, 0.0);
    const std::string only_home = t.established(s, w);
    CHECK(figure_of(only_home, "now", "footholds") == 1);
    CHECK(figure_of(only_home, "ever", "footholds") == 1);

    // A band walks over the water to the far island and stays a while: presence and habitation, not a settlement.
    add_group(s, w, far, 30.0, 1.0).survival.home = Home::Band;
    t.observe(s, w, 40.0);
    const std::string visit = t.expansion(s, w);
    CHECK(figure_of(visit, "current", "footholds") == 2);      // present now
    CHECK(figure_of(visit, "historical", "footholds") == 2);   // and lived on
    CHECK(figure_of(visit, "current", "regions") > figure_of(visit, "fixed", "regions"));
    CHECK(t.established(s, w) == only_home);                   // but no settled place stands there, so nothing opens

    // The band moves on: presence and habitation close or stay as they were; the established figures never move.
    s.groups.pop_back();
    t.observe(s, w, 41.0);
    CHECK(t.established(s, w) == only_home);
    CHECK(figure_of(t.expansion(s, w), "historical", "footholds") == 2);

    // A daughter village across the ocean: now an established foothold, and it opens the land beyond the water.
    add_group(s, w, far, 50.0, 1.0).parent = s.groups[0].id;
    t.observe(s, w, 42.0);
    const std::string daughter = t.established(s, w);
    CHECK(figure_of(daughter, "now", "footholds") == 2);
    CHECK(figure_of(daughter, "ever", "footholds") == 2);
    CHECK(figure_of(daughter, "now", "regions") > figure_of(only_home, "now", "regions"));
    CHECK(figure_of(daughter, "ever", "regions") >= figure_of(daughter, "now", "regions"));
    CHECK(figure_of(daughter, "now", "habitable_km2") > figure_of(only_home, "now", "habitable_km2"));
    // With no band left, the presence frontier and the established one agree.
    CHECK(figure_of(daughter, "now", "regions") == figure_of(t.expansion(s, w), "current", "regions"));
    CHECK(figure_of(daughter, "now", "lived_in") == figure_of(t.expansion(s, w), "current", "lived_in"));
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
    g.econ.last.write().made[k] = 5.0;
    CHECK(stop() == "trickle");
    g.econ.last.write().used[k] = 0.5 * g.population * economy::need_of(economy::kIron);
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

// --- The two research rules (people::ResearchRules) --------------------------------------------------

TEST_CASE("research: a world's rules are the game's own unless a research run sets them, and only as far as studied") {
    const auto game = [](const SocietyWorld &w) {
        return w.research_rules().plots == 0 && w.research_rules().sow_people == people::kSowPeople && w.research_rules().split_crowding == people::kSplitCrowding;
    };
    CHECK(people::kSowPeople == 1.45);  // the game's balance: a research campaign's control
    CHECK(people::kSplitCrowding == 1.0);

    WorldConfig config;
    config.seed = 7;
    config.use_presets = true;
    config.grid_level = 5;
    config.climate_level = 5 - kClimateLevelOffset;
    std::string error;
    Simulation sim;
    REQUIRE(sim.create(config, error));
    CHECK(game(sim.society_world()));
    SocietyWorld &w = sim.society_world_mut();
    for (const auto &[sow, split] : {std::pair<double, double>{1.0, 1.0}, {13.0, 1.0}, {3.0, 0.05}, {3.0, 2.0},
                                     {std::nan(""), 1.0}, {1.45, std::nan("")}}) {
        CHECK_FALSE(w.set_research_rules({sow, split}));
        CHECK(game(w));
    }
    CHECK(w.set_research_rules({6.0, 0.25}));
    sim.apply(Command::of(CommandType::Commit));  // the world is built for its people: the rules stay
    CHECK(sim.society_world().research_rules().sow_people == 6.0);

    SUBCASE("another simulation beside it is untouched") {
        Simulation other;
        REQUIRE(other.create(config, error));
        CHECK(game(other.society_world()));
    }
    SUBCASE("a save carries none of it, and loading or making a world starts again from the game's own") {
        REQUIRE(w.set_research_rules({1.45, 1, 0.005}));
        w.measure_food = true;
        sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        sim.apply(Command::set_speed(society::kLastSpeedIndex));
        for (int i = 0; i < 8; ++i) {
            sim.apply(Command::set_paused(false));
            sim.step();
        }
        const auto planted = [](const Group &g) { return g.plots.share > 0; };
        REQUIRE(std::any_of(sim.society().groups.begin(), sim.society().groups.end(), planted));
        REQUIRE(w.receipts.grain > 0);
        std::vector<uint8_t> saved = sim.save();
        REQUIRE(sim.load(saved.data(), saved.size(), error));
        CHECK(game(sim.society_world()));
        CHECK_FALSE(sim.society_world().measure_food);
        CHECK(sim.society_world().receipts.grain == 0);
        CHECK_FALSE(std::any_of(sim.society().groups.begin(), sim.society().groups.end(), planted));
        REQUIRE(sim.society_world_mut().set_research_rules({1.45, 1, 0.02}));
        REQUIRE(sim.create(config, error));
        CHECK(game(sim.society_world()));
    }
}

TEST_CASE("research: the sowing rule asks the fields to feed the run's number of times the people") {
    Land l;
    const int cell = l.at(0.0, 0.0);
    for (const double bar : {1.45, 3.0, 6.0, 12.0}) {
        CAPTURE(bar);
        SocietyWorld w;
        l.world(w);
        REQUIRE(w.set_research_rules({bar, 1.0}));
        Species sp = species_at(l);
        Society s = farming_society(w, sp);
        if (s.peoples.empty()) add_people(s, l.home, "Far");
        add_group(s, w, cell, 100.0, 1.0);
        Group &g = s.groups[0];
        g.way = Way::Foraging;
        g.survival.home = Home::Village;
        g.survival.wintered = true;
        const LandYield &y = w.land(cell);
        const double fields = y.fields * living::field_factor(w, g, cell) + y.floodplain * living::flood_factor(w, g, cell);
        g.population = fields / 5.0;  // their fields would feed them five times over
        g.stores = g.population;
        REQUIRE(fields > 0.7 * y.forage);  // (the other bar, against wild food, is not the one in question)
        detail::Ctx x{s, w, sp, {}, 100.0};
        detail::survival_finish(x, g, y, SeasonWeather{}, 3);
        CHECK((g.way == Way::Farming) == (bar < 5.0));
    }
}

TEST_CASE("research: the split bar moves when a village sends settlers out, and not when it takes a field") {
    Land l;
    const int cell = l.at(0.0, 0.0);
    for (const double bar : {1.0, 0.25}) {
        CAPTURE(bar);
        SocietyWorld w;
        l.world(w);
        REQUIRE(w.set_research_rules({1.45, bar}));
        Species sp = species_at(l);
        Society s = farming_society(w, sp);
        if (s.peoples.empty()) add_people(s, l.home, "Far");
        add_group(s, w, cell, 100.0, 2.0);
        Group &g = s.groups[0];
        g.way = Way::Farming;
        g.survival.home = Home::Village;
        while (detail::crowding(w, g) < 0.5) g.population *= 1.05;  // half full
        g.stores = 2.0 * g.population;
        detail::Ctx x{s, w, sp, {}, 100.0};
        detail::yearly_settlements(x);  // a half-full place takes no field, whatever the split bar
        CHECK(s.groups[0].extent.empty());
        run(s, w, sp, 2.0);
        CHECK((s.groups.size() > 1) == (bar < 0.5));
    }
}

TEST_CASE("research: plots partition hands and land, cost stores and can fail") {
    Land l;
    SocietyWorld w;
    l.world(w);
    REQUIRE_FALSE(w.set_research_rules({1.45, 0.25, 0.005}));
    REQUIRE(w.set_research_rules({1.45, 1, 0.02}));
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    if (s.peoples.empty()) add_people(s, l.home, "Far");
    add_group(s, w, l.at(0, 0), 100, 1);
    Group &g = s.groups.front();
    g.way = Way::Foraging;
    g.survival.home = Home::Village;
    g.survival.wintered = true;
    g.stores = g.population;
    detail::econ_follow(g);
    const LandYield &y = w.land(g.cell);
    detail::Ctx x{s, w, sp, {}, 100};
    const double gathered = detail::survival_gather(g, y, {}, 0);
    const double land = detail::culture_land(w, g);
    detail::survival_finish(x, g, y, {}, 3);
    REQUIRE(g.plots.share == 0.02);
    CHECK(g.way == Way::Foraging);
    CHECK(g.stores == doctest::Approx(g.population * 0.993));
    CHECK(detail::survival_gather(g, y, {}, 0) == doctest::Approx(0.98 * gathered));
    CHECK(detail::culture_land(w, g) <= 0.98 * land + 0.02 * 1.5 * g.population + 1e-6);
    g.last_harvest = 1.2 * g.population * g.plots.share;
    const double paid = g.stores;
    g.stores = 0;
    detail::survival_finish(x, g, y, {}, 3);
    CHECK(g.plots.share == 0.02);
    g.stores = paid;
    detail::survival_finish(x, g, y, {}, 3);
    CHECK(g.plots.share > 0.02);
    CHECK(g.plots.share <= 0.04);
    g.last_harvest = 0;
    detail::survival_finish(x, g, y, {}, 3);
    CHECK(g.plots.share < 0.02);
    detail::survival_finish(x, g, y, {}, 3);
    CHECK(g.plots.share == 0);
    CHECK(detail::survival_gather(g, y, {}, 0) == gathered);
    detail::survival_finish(x, g, y, {}, 3);
    CHECK(g.plots.share == 0.02);  // seed survived, but preparing the land costs food again
    CHECK(g.stores < paid);
}

TEST_CASE("research: a stay between two yearly looks is counted apart, and the kinds of stay add up to the land lived in") {
    Sea l;
    SocietyWorld w;
    l.world(w);
    w.mobility.on = true;
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int home = l.at(0.0, 0.0), crossed = l.at(700.0, 0.0), visited = l.at(-700.0, 0.0);
    REQUIRE(w.region_of(home) != w.region_of(crossed));
    REQUIRE(w.region_of(home) != w.region_of(visited));
    add_group(s, w, home, 100.0, 1.0);
    Instruments tools(s, w);
    tools.observe(s, w, 0.0);
    const auto year = [&](double y, int second_season, int last_season) {
        for (const int cell : {home, second_season, home, last_season}) {
            s.groups[0].cell = cell;
            detail::watch_season(s, w);
        }
        tools.observe(s, w, y);
    };
    const auto kinds = [&](double lasting, double recurring, double passing, double between) {
        const std::string json = tools.mobility(s, w);
        CHECK(figure_of(json, "regions", "lasting") == lasting);
        CHECK(figure_of(json, "regions", "recurring") == recurring);
        CHECK(figure_of(json, "regions", "passing") == passing);
        CHECK(figure_of(json, "regions", "between") == between);
        CHECK(figure_of(tools.expansion(s, w), "inhabited", "regions_ever") == lasting + recurring + passing);
    };
    year(1.0, crossed, home);     // one season away, home again by the yearly look
    kinds(0, 0, 1, 1);
    year(2.0, home, visited);     // away at the yearly look
    kinds(0, 0, 2, 1);            // (home has been come to twice)
    year(3.0, home, crossed);     // the first one again, and this time it is seen
    kinds(0, 1, 2, 0);            // and home for the third time
    for (int y = 4; y < 24; ++y) year(y, home, home);
    kinds(1, 0, 2, 0);
}
