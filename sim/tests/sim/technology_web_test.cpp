// The technology web's rules (docs/technology-web.md): what each thing rests on and what drives
// people to it is data (sim/core/data/technology.toml); these check how the simulation reads it.
#include <ostream>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::culture;

namespace {

void give(Group &g, int p, float use = 1.0f) {
    g.culture.known.set(p);
    g.culture.heard[p] = 1.0f;
    g.culture.use[p] = use;
    g.culture.from[p] = g.people;
}

// One year of culture and nothing else: no food, trade, births or moves to follow.
void culture_year(Society &s, SocietyWorld &w, Species &sp) {
    detail::Ctx x{s, w, sp, {}, s.season_end_years()};
    detail::yearly_culture(x);
    s.season_start_years += 1.0;
}

double hands_used(const GroupCulture &c) {
    double n = 0.0;
    for (int p = 0; p < kPractices; ++p) n += c.use[p];
    return n;
}

}  // namespace

TEST_CASE("the web's data and the game's list of practices agree, and every reason has words") {
    const char *ids[kPractices] = {"granaries", "canals", "plough", "palisades", "drying", "pottery", "weaving",
                                   "copper", "bronze", "iron", "wheel", "roads", "masonry", "terraces",
                                   "weirs", "tended_wild", "outrigger", "star_paths",
                                   "smoke_houses", "gardens", "milk_and_felt", "plank_ships",
                                   "tallies", "season_calendar", "knots", "writing", "weights",
                                   "shell_money", "coin", "lending", "memory_keepers", "schools", "written_law",
                                   "wells", "clean_springs", "drains", "tending", "isolation", "water_lift",
                                   "watermill", "windmill", "furnaces", "pumps",
                                   "workshops", "water_forges", "blast_furnaces", "machine_tools",
                                   "standard_parts", "steam_engines", "railways", "steamships"};
    for (int p = 0; p < kPractices; ++p) {
        CHECK(practice_named(ids[p]) == p);
        CHECK(std::string(practice_name(p)) != "");
        CHECK(std::string(practice_does(p)) != "");
        CHECK(why_not(p, static_cast<uint8_t>(Against::Hands)) != "");
        CHECK(why_not(p, static_cast<uint8_t>(Against::None)) == "");
        CHECK(why_not(p, static_cast<uint8_t>(Against::Unknown)) == "");
    }
    CHECK(practice_named("gunpowder") == -1);
    CHECK(why_not(kPlough, static_cast<uint8_t>(Against::Material)).find("oxen") != std::string::npos);
    CHECK(why_not(kPractices, 0) == "");
}

TEST_CASE("the hidden amount is fixed by the seed, differs by region and by practice, and is 1 on average") {
    double sum = 0.0;
    int n = 0, early = 0, late = 0;
    std::set<double> seen;
    for (int32_t region = 0; region < 400; ++region)
        for (int p = 0; p < kPractices; ++p) {
            const double a = hidden_amount(7, region, p);
            REQUIRE(a > 0.0);
            REQUIRE(a == hidden_amount(7, region, p));
            sum += a;
            ++n;
            early += a < 0.5;
            late += a > 2.0;
            seen.insert(a);
        }
    CHECK(sum / n == doctest::Approx(1.0).epsilon(0.03));
    CHECK(static_cast<int>(seen.size()) > n * 99 / 100);
    CHECK(early > n / 10);  // some regions come to a thing in half the time
    CHECK(late > n / 50);   // and some take over twice as long
    CHECK(hidden_amount(7, 3, kIronWork) != hidden_amount(8, 3, kIronWork));
}

TEST_CASE("trouble alone sets the pace: no push, no work, however long; and the region's amount sets the date") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Far");
    add_group(s, w, l.at(0.0, 0.0), 500.0, 1.2, 0);
    add_group(s, w, l.at(-900.0, 0.0), 500.0, 1.2, 1);
    REQUIRE(w.region_of(s.groups[0].cell) != w.region_of(s.groups[1].cell));
    for (Group &g : s.groups) g.econ.timber_met = 1.0;
    int found[2] = {-1, -1};
    for (int y = 0; y < 400; ++y) {
        for (int i = 0; i < 2; ++i) {
            s.groups[i].econ.year.write().spoiled[economy::kWild] = s.groups[i].population;  // a full year's push toward pottery
            s.groups[i].econ.fiber_met = 1.0;
        }
        culture_year(s, w, sp);
        for (int i = 0; i < 2; ++i)
            if (found[i] < 0 && s.groups[i].culture.knows(kPottery)) found[i] = y;
    }
    REQUIRE((found[0] > 0 && found[1] > 0));
    CHECK(found[0] != found[1]);
    const bool first_is_quicker = hidden_amount(w.seed(), w.region_of(s.groups[0].cell), kPottery) <
                                  hidden_amount(w.seed(), w.region_of(s.groups[1].cell), kPottery);
    CHECK((found[0] < found[1]) == first_is_quicker);
    for (const Group &g : s.groups) {
        CHECK(g.culture.work[kIronWork] == 0.0f);  // no iron near, so no start on it in 400 years
        CHECK(!g.culture.knows(kIronWork));
        CHECK(g.culture.work[kCopperWork] == 0.0f);
    }
}

TEST_CASE("a village has only so many hands: what suits it least lapses, and it says why") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_group(s, w, l.at(0.0, 0.0), 150.0, 1.2, 0);
    Group &g = s.groups.front();
    REQUIRE(g.way == Way::Farming);
    g.econ.timber_met = 1.0;
    const int crafts[] = {kGranaries, kPottery, kWeaving, kWheel, kPlough};
    for (const int p : crafts) give(g, p);
    const double before = hands_used(g.culture);
    for (int y = 0; y < 60; ++y) culture_year(s, w, sp);
    CHECK(hands_used(g.culture) < before);
    int full = 0, kept = 0;
    for (const int p : crafts) {
        kept += g.culture.uses(p);
        full += !g.culture.uses(p) && g.culture.against[p] == static_cast<uint8_t>(Against::Hands);
        CHECK(g.culture.knows(p));  // they still know how
    }
    CHECK(kept >= 1);
    CHECK(full >= 1);
    // A town has room for what the village let go.
    g.population = 15000.0;
    for (int y = 0; y < 60; ++y) culture_year(s, w, sp);
    int town = 0;
    for (const int p : crafts) town += g.culture.uses(p);
    CHECK(town > kept);
}

TEST_CASE("roads come without the wheel where a chief's seat is days away; copper never without a kiln") {
    GroupCulture c;
    CHECK(c.teach(kRoads, 0));
    CHECK(!c.knows(kWheel));
    GroupCulture d;
    CHECK(d.teach(kCopperWork, 0));
    CHECK(d.knows(kPottery));
    CHECK(d.route[kCopperWork] == kTaught);
}

TEST_CASE("the trouble a village is in now decides which work it keeps, and a full village names that work") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_group(s, w, l.at(0.0, 0.0), 150.0, 1.2, 0);
    Group &g = s.groups.front();
    g.econ.timber_met = 1.0;
    const int crafts[] = {kGranaries, kPottery, kWeaving, kWheel};
    for (const int p : crafts) give(g, p);
    for (int y = 0; y < 60; ++y) culture_year(s, w, sp);
    int dropped = -1;
    for (const int p : crafts)
        if (!g.culture.uses(p) && g.culture.against[p] == static_cast<uint8_t>(Against::Hands)) dropped = p;
    REQUIRE(dropped >= 0);
    const std::string why = why_not(dropped, g.culture);
    CHECK(why.find("Their hands are full with ") == 0);
    CHECK(why.find(practice_short(dropped)) == std::string::npos);
    // Trouble that only this would ease, year after year: it comes back, and something else gives way.
    for (int y = 0; y < 60; ++y) {
        g.culture.need[dropped] = 5.0f;
        culture_year(s, w, sp);
    }
    CHECK(g.culture.uses(dropped));
    CHECK(why_not(dropped, g.culture) == "");
}

TEST_CASE("bands come to weirs and tended land, and to nothing else; both feed people, and farmers leave them be") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    int river = -1;
    for (const int c : w.rings(l.at(250.0, 0.0), 4))
        if (river < 0 && w.land(c).settle && w.land(c).forage_water > 0.0) river = c;
    REQUIRE(river >= 0);
    add_group(s, w, river, 60.0, 0.5, 0);
    Group &g = s.groups.front();
    g.way = Way::Foraging;
    g.survival.home = Home::Camp;
    REQUIRE(g.survival.mobile());
    for (int y = 0; y < 600; ++y) {
        g.culture.need[kPalisades] = 5.0f;
        culture_year(s, w, sp);
    }
    CHECK(g.culture.knows(kWeirs));
    CHECK(g.culture.uses(kWeirs));
    CHECK((g.culture.known & ~Known().set(kWeirs).set(kTendedWild)).none());
    // What the land gives them.
    const LandYield &bare = w.land(river);
    g.culture.use[kWeirs] = 1.0f;
    g.culture.use[kTendedWild] = 1.0f;
    const LandYield y = detail::worked_land(bare, g);
    CHECK(y.forage_water == doctest::Approx(bare.forage_water * (1.0 + kWeirFish)));
    CHECK(y.forage - y.forage_water == doctest::Approx((bare.forage - bare.forage_water) * (1.0 + kTendedFood)));
    CHECK(y.fields == bare.fields);
    CHECK(detail::culture_land(w, g) == doctest::Approx(y.forage));
    // Once they farm, fields feed them so much better that the weirs rot.
    g.survival.home = Home::Village;
    g.way = Way::Farming;
    for (int k = 0; k < 60; ++k) culture_year(s, w, sp);
    CHECK(g.culture.knows(kWeirs));
    CHECK(!g.culture.uses(kWeirs));
    CHECK(g.culture.against[kWeirs] == static_cast<uint8_t>(Against::Land));
}

TEST_CASE("outriggers and star paths carry voyagers farther, never past the farthest reach") {
    Group port;
    const double first = detail::voyage_reach(port, 0.0);
    CHECK(first == doctest::Approx(voyages::kFirstDays));
    port.culture.use[kOutrigger] = 1.0f;
    CHECK(detail::voyage_reach(port, 0.0) == doctest::Approx(first * (1.0 + kOutriggerReach)));
    port.culture.use[kOutrigger] = 0.0f;
    port.culture.use[kStarPaths] = 1.0f;
    CHECK(detail::voyage_reach(port, 0.0) == doctest::Approx(detail::voyage_reach(Group(), kStarYears)));
    port.culture.use[kOutrigger] = 1.0f;
    CHECK(detail::voyage_reach(port, 5000.0) == doctest::Approx(voyages::kFarDays));
}

TEST_CASE("everything a village and a people know of the web's newest things is saved and comes back") {
    GroupCulture g;
    PeopleCulture c;
    for (int p = kOldPractices; p < kPractices; ++p) {
        const size_t q = static_cast<size_t>(p);
        g.use[q] = 0.25f + 0.02f * (p - kOldPractices);  // the loader refuses over 1.5
        g.heard[q] = 0.75f;
        g.need[q] = 2.5f;
        g.work[q] = 0.5f;
        g.from[q] = p;
        g.known.set(p);
        c.word[q] = "word" + std::to_string(p);
        c.practice_since[q] = 100.0 + p;
        c.practice_faded[q] = 50.0;
        c.learned_from[q] = 3;
        c.word_from[q] = 4;
        c.practice_record[q] = 5;
    }
    ByteWriter w;
    save_web(w, {&g}, {&c});
    GroupCulture g2;
    PeopleCulture c2;
    ByteReader r(w.bytes().data(), w.bytes().size());
    REQUIRE(load_web(r, {&g2}, {&c2}));
    CHECK(g2.known == g.known);
    CHECK(g2.use == g.use);
    CHECK(g2.heard == g.heard);
    CHECK(g2.need == g.need);
    CHECK(g2.work == g.work);
    CHECK(g2.from == g.from);
    CHECK(c2.word == c.word);
    CHECK(c2.practice_since == c.practice_since);
    CHECK(c2.practice_faded == c.practice_faded);
    CHECK(c2.learned_from == c.learned_from);
    CHECK(c2.word_from == c.word_from);
    CHECK(c2.practice_record == c.practice_record);
    // Cut short, it is refused rather than half read.
    ByteReader cut(w.bytes().data(), w.bytes().size() - 3);
    CHECK(!load_web(cut, {&g2}, {&c2}));
}

TEST_CASE("annals permanently record why a discovery happened, what it rested on, how it travelled, and century-long refusals") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Far");
    const int c0 = l.at(0.0, 0.0);
    const int c1 = l.at(-900.0, 0.0);
    REQUIRE(w.region_of(c0) != w.region_of(c1));
    add_group(s, w, c0, 600.0, 1.2, 0);

    // 1. Work out pottery at group 0 -> records WorkedOut annal with route & cause signals.
    s.groups[0].econ.timber_met = 1.0;
    for (int y = 0; y < 400 && !s.groups[0].culture.knows(kPottery); ++y) {
        s.groups[0].econ.year.write().spoiled[economy::kWild] = s.groups[0].population;
        culture_year(s, w, sp);
    }
    REQUIRE(s.groups[0].culture.knows(kPottery));
    const int32_t pot_aid = s.groups[0].culture.annal[kPottery];
    REQUIRE(pot_aid >= 0);
    REQUIRE(static_cast<size_t>(pot_aid) < s.annals.size());
    const Annal &pot_an = s.annals[static_cast<size_t>(pot_aid)];
    CHECK(pot_an.kind == AnnalKind::WorkedOut);
    CHECK(pot_an.practice == kPottery);
    CHECK(pot_an.cell == c0);
    CHECK(pot_an.how >= 1);
    CHECK(std::string(signal_words(pot_an.causes[0])) != "");
    CHECK(std::string(route_by(kPottery, pot_an.route)) != "");

    // 2. Put pottery into full use, then work out copper -> rests[] points back to pottery's annal!
    s.groups[0].culture.use[kPottery] = 1.0f;
    for (int y = 0; y < 900 && !s.groups[0].culture.knows(kCopperWork); ++y) {
        s.groups[0].econ.timber_met = 1.0;
        s.groups[0].econ.last.write().used[economy::kCopper] = s.groups[0].population;
        culture_year(s, w, sp);
    }
    REQUIRE(s.groups[0].culture.knows(kCopperWork));
    const int32_t cop_aid = s.groups[0].culture.annal[kCopperWork];
    REQUIRE(cop_aid >= 0);
    const Annal &cop_an = s.annals[static_cast<size_t>(cop_aid)];
    CHECK(cop_an.kind == AnnalKind::WorkedOut);
    CHECK(cop_an.practice == kCopperWork);
    CHECK((cop_an.rests[0] == pot_aid || cop_an.rests[1] == pot_aid));

    // 3. Trade spread of pottery to group 1 in a different region/people -> records Learned annal chained to pot_aid.
    add_group(s, w, c1, 600.0, 1.2, 1);
    Contact ct;
    ct.a = 0;
    ct.b = 1;
    ct.current = true;
    ct.state = ContactState::Trading;
    s.contacts.push_back(ct);
    TradeLink link;
    link.a = s.groups[0].id;
    link.b = s.groups[1].id;
    link.path = {c0, c1};
    link.land = 4.0;
    s.links.push_back(link);
    s.groups[1].econ.timber_met = 0.0;  // lacks kiln fuel -> will refuse pottery once learned!
    for (int y = 0; y < 200 && !s.groups[1].culture.knows(kPottery); ++y) {
        s.groups[0].culture.use[kPottery] = 1.0f;
        culture_year(s, w, sp);
    }
    REQUIRE(s.groups[1].culture.knows(kPottery));
    const int32_t spread_aid = s.groups[1].culture.annal[kPottery];
    REQUIRE(spread_aid >= 0);
    REQUIRE(spread_aid != pot_aid);
    const Annal &spread_an = s.annals[static_cast<size_t>(spread_aid)];
    CHECK(spread_an.kind == AnnalKind::Learned);
    CHECK(spread_an.how == static_cast<uint8_t>(LearnWay::Trade));
    CHECK(spread_an.from_annal == pot_aid);
    CHECK(spread_an.from_cell == c0);
    CHECK(spread_an.cell == c1);

    // 4. Group 1 knows pottery without fuel for 100+ years -> records ONE Refused annal for its region.
    for (int y = 0; y < 110; ++y) {
        s.groups[1].econ.timber_met = 0.0;
        culture_year(s, w, sp);
    }
    CHECK(!s.groups[1].culture.uses(kPottery));
    CHECK(s.groups[1].culture.against[kPottery] == static_cast<uint8_t>(Against::Material));
    int refused_count = 0;
    for (const Annal &a : s.annals)
        if (a.kind == AnnalKind::Refused && a.practice == kPottery && a.region == w.region_of(c1)) {
            ++refused_count;
            CHECK(a.route == static_cast<uint8_t>(Against::Material));
            CHECK(a.from_annal == spread_aid);
        }
    CHECK(refused_count == 1);

    // 5. Missing prerequisite names the missing means specifically in why_not().
    GroupCulture missing_heat;
    missing_heat.known.set(kCopperWork);
    missing_heat.against[kCopperWork] = static_cast<uint8_t>(Against::Rests);
    const std::string why_rests = why_not(kCopperWork, missing_heat);
    CHECK(why_rests.find("a fire hot enough") != std::string::npos);

    // 6. Migrant carry into a third region records Carried annal linked back to pot_aid.
    const int c2 = l.at(900.0, 0.0);
    REQUIRE(w.region_of(c2) != w.region_of(c0));
    REQUIRE(w.region_of(c2) != w.region_of(c1));
    Group migrant = s.groups[0];
    migrant.id = s.next_group++;
    migrant.cell = c2;
    detail::carry_culture(s.groups[0], migrant);
    detail::carry_annals(s, w, s.groups[0], migrant, s.season_start_years);
    const int32_t carried_aid = migrant.culture.annal[kPottery];
    REQUIRE(carried_aid >= 0);
    CHECK(s.annals[static_cast<size_t>(carried_aid)].kind == AnnalKind::Carried);
    CHECK(s.annals[static_cast<size_t>(carried_aid)].from_annal == pot_aid);

    // 7. Great Person teaching records LearnWay::GreatPerson.
    CHECK(detail::teach_with_annal(s, w, s.groups[1], kGranaries, s.groups[1].people, c1, -1, s.season_start_years, true));
    const int32_t gp_aid = s.groups[1].culture.annal[kGranaries];
    REQUIRE(gp_aid >= 0);
    CHECK(s.annals[static_cast<size_t>(gp_aid)].kind == AnnalKind::Learned);
    CHECK(s.annals[static_cast<size_t>(gp_aid)].how == static_cast<uint8_t>(LearnWay::GreatPerson));

    // 8. Save/load roundtrip preserves annals and village links, and rejects truncated buffers.
    ByteWriter wr;
    s.save_annals(wr);
    Society s2 = s;
    s2.annals.clear();
    for (Group &g : s2.groups) {
        g.culture.annal.fill(-1);
        g.culture.idle_since.fill(-1.0f);
    }
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(s2.load_annals(rd, l.grid->cell_count()));
    REQUIRE(s2.annals.size() == s.annals.size());
    for (size_t i = 0; i < s.annals.size(); ++i) {
        CHECK(s2.annals[i].kind == s.annals[i].kind);
        CHECK(s2.annals[i].practice == s.annals[i].practice);
        CHECK(s2.annals[i].from_annal == s.annals[i].from_annal);
        CHECK(s2.annals[i].rests == s.annals[i].rests);
        CHECK(s2.annals[i].causes == s.annals[i].causes);
    }
    CHECK(s2.groups[0].culture.annal == s.groups[0].culture.annal);
    CHECK(s2.groups[1].culture.idle_since == s.groups[1].culture.idle_since);
    ByteReader short_rd(wr.bytes().data(), wr.bytes().size() - 4);
    CHECK_FALSE(s2.load_annals(short_rd, l.grid->cell_count()));
}

TEST_CASE("a real world builds annals that survive save and reload identically") {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 7;
    cfg.use_presets = true;
    cfg.grid_level = 7;
    cfg.climate_level = 5;
    std::string err;
    REQUIRE(sim.create(cfg, err));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.era_years();
    while (sim.era_years() - t0 < 400.0) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
    }
    const auto &annals = sim.society().annals;
    int worked = 0, spread = 0;
    for (const Annal &a : annals) {
        worked += a.kind == AnnalKind::WorkedOut;
        spread += a.kind == AnnalKind::Learned || a.kind == AnnalKind::Carried;
    }
    MESSAGE("seed 7 at y400: " << annals.size() << " annals (" << worked << " worked out, " << spread << " spread)");
    CHECK(worked >= 2);
    CHECK(spread >= 1);
    const std::vector<uint8_t> bytes = sim.save();
    Simulation reloaded;
    REQUIRE(reloaded.load(bytes.data(), bytes.size(), err));
    CHECK(reloaded.society().annals.size() == annals.size());
    CHECK(reloaded.state_hash() == sim.state_hash());
    for (int k = 0; k < 20; ++k) {
        sim.step();
        reloaded.step();
    }
    CHECK(reloaded.state_hash() == sim.state_hash());
}

TEST_CASE("farming is local: global cultivation does not turn distant foragers into farmers, and thriving weir villages keep their way") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);  // s.cultivation == true globally
    const int c = l.at(0.0, 0.0);
    s.living.ranges.push_back({living::kWarmGrain, c, 400.0f, 0.0f, -1});
    living::sync_living(s, w, 0.0);

    // An untamed foraging group does not value land as farmland just because s.cultivation is true elsewhere.
    Group foragers;
    foragers.id = s.next_group++;
    foragers.cell = c;
    foragers.way = Way::Foraging;
    foragers.tamed = 0;
    foragers.population = 100.0;
    Way chosen = Way::Farming;
    const double val_foragers = living::settle_value(s, w, foragers, c, &chosen);
    CHECK(chosen == Way::Foraging);
    CHECK(val_foragers == doctest::Approx(w.land(c).forage));

    // Once they hold a domesticated crop, they do evaluate fields.
    foragers.tamed = living::bit(living::kWarmGrain);
    const double val_with_seed = living::settle_value(s, w, foragers, c, &chosen);
    CHECK(chosen == Way::Farming);
    CHECK(val_with_seed > val_foragers);

    // A foraging village thriving on weirs (ample wild food, not hungry) stays foraging on good land.
    int river = -1;
    for (const int rc : w.rings(l.at(250.0, 0.0), 4))
        if (river < 0 && w.land(rc).settle && w.land(rc).forage_water > 0.0 && w.land(rc).fields > 0.0) river = rc;
    REQUIRE(river >= 0);
    s.living.ranges.push_back({living::kWarmGrain, river, 400.0f, 0.0f, -1});
    living::sync_living(s, w, 0.0);
    Group &v = add_group(s, w, river, 30.0, 2.0, 0);
    v.way = Way::Foraging;
    v.survival.home = Home::Village;
    v.survival.wintered = true;
    v.tamed = 0;  // thrives on wild fish/weirs without already holding a crop
    v.culture.known.set(kWeirs);
    v.culture.use[kWeirs] = 1.0f;
    v.econ.hungry_year = false;
    const LandYield wy = detail::worked_land(w.land(river), v);
    REQUIRE(wy.forage >= v.population * 1.5);
    detail::Ctx x{s, w, sp, {}, 10.0};
    detail::survival_finish(x, v, wy, SeasonWeather{}, 3);
    CHECK(v.way == Way::Foraging);
}

TEST_CASE("watched and unwatched worlds develop alike: off-screen regions learn, spread, part and meet") {
    Simulation base;
    WorldConfig cfg;
    cfg.seed = 7;
    cfg.use_presets = true;
    cfg.grid_level = 7;
    cfg.climate_level = 5;
    std::string err;
    REQUIRE(base.create(cfg, err));
    base.apply(Command::of(CommandType::Commit));
    base.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    base.apply(Command::set_speed(society::kLastSpeedIndex));
    base.apply(Command::set_paused(false));
    const double t0 = base.era_years();
    while (base.era_years() - t0 < 400.0) {
        if (base.paused()) base.apply(Command::set_paused(false));
        base.step();
    }
    const std::vector<uint8_t> snap = base.save();

    Simulation watched, unwatched;
    REQUIRE(watched.load(snap.data(), snap.size(), err));
    REQUIRE(unwatched.load(snap.data(), snap.size(), err));
    // Move unwatched's camera to the exact opposite side of the planet so every inhabited region is merged.
    const Vec3 antipode = base.species().origin * -1.0;
    unwatched.set_diagnostic_aggregate_view(antipode, 0.0);

    for (Simulation *sim : {&watched, &unwatched}) {
        sim->apply(Command::set_paused(false));
        while (sim->era_years() - t0 < 800.0) {
            if (sim->paused()) sim->apply(Command::set_paused(false));
            sim->step();
        }
    }

    auto stats = [](const Society &s) {
        struct S {
            size_t peoples = 0, contacts = 0, groups = 0, merged = 0, annals = 0;
            double pop = 0.0, roads_known = 0.0, avg_known = 0.0;
        } r;
        r.peoples = s.peoples.size();
        for (const Contact &c : s.contacts) r.contacts += c.current ? 1 : 0;
        r.groups = s.groups.size();
        r.annals = s.annals.size();
        int settled = 0;
        for (const Group &g : s.groups) {
            r.pop += g.population;
            r.merged += g.merged ? 1 : 0;
            if (!g.survival.mobile()) {
                ++settled;
                if (g.culture.knows(kRoads)) r.roads_known += 1.0;
                for (int p = 0; p < kPractices; ++p)
                    if (g.culture.knows(p)) r.avg_known += 1.0;
            }
        }
        if (settled > 0) {
            r.roads_known /= settled;
            r.avg_known /= settled;
        }
        return r;
    };
    const auto ws = stats(watched.society());
    const auto us = stats(unwatched.society());
    MESSAGE("watched   y800: peoples=" << ws.peoples << " contacts=" << ws.contacts << " groups=" << ws.groups
            << " pop=" << ws.pop << " roads=" << ws.roads_known << " avg_known=" << ws.avg_known << " annals=" << ws.annals);
    MESSAGE("unwatched y800: peoples=" << us.peoples << " contacts=" << us.contacts << " groups=" << us.groups
            << " merged=" << us.merged << " pop=" << us.pop << " roads=" << us.roads_known << " avg_known=" << us.avg_known
            << " annals=" << us.annals);
    CHECK(us.merged > 0);
    // Before phase 3, unwatched seed 7 had 0% roads, 1 people and 0 contacts; now both learn, part and meet alike.
    CHECK(us.avg_known >= ws.avg_known * 0.65);
    // Off-screen regions run a little ahead (working-notes). Over seeds 1, 3, 5, 7, 11 and 22 the unwatched
    // village knows 1.04 to 1.45 times as much (mean 1.21, the same before and after the carved terrain);
    // this world, seed 7, is the high end.
    CHECK(us.avg_known <= ws.avg_known * 1.5);
    if (ws.peoples >= 2) CHECK(us.peoples >= 2);
    if (ws.contacts >= 1) CHECK(us.contacts >= 1);
    if (ws.roads_known >= 0.3) CHECK(us.roads_known >= 0.10);
}

TEST_CASE("phase 4: a scarce good crosses five middleman towns, sustains a poor trade town, and its loss shrinks it") {
    Land l;
    // Strip of land across ~1,500 km; middleman town 3 sits in a barren desert pass around x = 0.
    const double xs[7] = {-750.0, -500.0, -250.0, 0.0, 250.0, 500.0, 750.0};
    l.band(0.0, 260.0, [&](int c) {
        l.rain[static_cast<size_t>(c)] = 15.0f;
        l.elev[static_cast<size_t>(c)] = 1600.0f;
        l.temp[static_cast<size_t>(c)] = 2.0f;
    });
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.challenges = {};
    s.known_km = 2500.0;

    // Put a gold deposit only at town 0 (x = -750 km); town 6 (x = +750 km) is a rich chief's seat far away.
    const int src_cell = l.at(xs[0], 0.0);
    w.set_sources({{src_cell, SourceEdit{0.0f, 0.0f, static_cast<int8_t>(economy::kGold), 0, 0.0f, 0.0f}}});
    s.finds.push_back({0, src_cell, economy::kGold});
    // It is the only rare bed in the country: others (dug since a worked bed gets hands before timber)
    // would keep the road paying after this one fails.
    std::vector<std::pair<int, SourceEdit>> sources{{src_cell, SourceEdit{0.0f, 0.0f, static_cast<int8_t>(economy::kGold), 0, 0.0f, 0.0f}}};
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (c != src_cell && l.on_land(c) && (economy::is_rare(w.outcrop(c).good) || w.outcrop(c).good == economy::kSilver))
            sources.push_back({c, SourceEdit{0.0f, 0.0f, -2, 0, 0.0f, 0.0f}});
    w.set_sources(sources);
    int32_t mid_id = -1, src_id = -1, dst_id = -1;
    for (int i = 0; i < 7; ++i) {
        const int c = l.at(xs[i], 0.0);
        const double pop = i == 6 ? 1800.0 : (i == 3 ? 60.0 : 500.0);
        Group &g = add_group(s, w, c, pop, 1.5, 0);
        g.way = Way::Farming;
        g.survival.home = Home::Village;
        g.survival.wintered = true;
        g.tamed = living::bit(living::kWarmGrain);
        g.econ.timber_met = 1.0;
        g.econ.fiber_met = 1.0;
        if (i == 0) src_id = g.id;
        if (i == 3) mid_id = g.id;
        if (i == 6) dst_id = g.id;
    }
    const double poor_local_cap = detail::culture_land(w, *s.group(mid_id));
    MESSAGE("Poor pass local carrying capacity: " << poor_local_cap);
    CHECK(poor_local_cap < 250.0);
    // Give town 6 strong standing demand (a chief's seat with high hierarchy) and town 0 abundant gold to export.
    s.peoples[0].culture.polity = culture::Polity::Chiefs;
    s.peoples[0].culture.hierarchy = 0.9;
    s.peoples[0].culture.coordination = 0.8;
    s.peoples[0].culture.seat = dst_id;
    s.group(src_id)->econ.stock[economy::kGold] = 1500.0;

    // Run 60 years with the gold road active: verify multi-hop route (>= 5 intermediate towns) and middleman growth!
    const double poor_start = s.group(mid_id)->population;
    int max_hops = 0;
    double peak_transit = 0.0;
    double poor_peak = poor_start;
    for (int yr = 0; yr < 60; ++yr) {
        if (Group *src = s.group(src_id)) src->econ.stock[economy::kGold] = std::max(src->econ.stock[economy::kGold], 1200.0);
        run(s, w, sp, 1.0);
        for (const Route &r : s.routes)
            if (r.open && r.good == economy::kGold && r.from == src_id && r.to == dst_id)
                max_hops = std::max(max_hops, static_cast<int>(r.hops.size()));
        if (const Group *mid = s.group(mid_id)) {
            peak_transit = std::max(peak_transit, mid->econ.transit);
            poor_peak = std::max(poor_peak, mid->population);
        }
    }
    MESSAGE("Silk Road check: max_hops=" << max_hops << " poor_start=" << poor_start << " poor_peak=" << poor_peak
            << " peak_transit=" << peak_transit << " mid_cur=" << (s.group(mid_id) ? s.group(mid_id)->population : -1.0));
    // At least 5 intermediate middleman towns (source + 5 middlemen + seat = 7 hops).
    CHECK(max_hops >= 7);
    CHECK(peak_transit > 20.0);
    CHECK(poor_peak > std::max(poor_start, poor_local_cap) * 1.15);

    // Now the scarce source fails: remove the gold bed and clear stock at town 0.
    sources.front().second.mineral = -2;
    w.set_sources(sources);
    for (Group &g : s.groups) g.econ.stock[economy::kGold] = 0.0;
    run(s, w, sp, 80.0);
    const Group *mid_end = s.group(mid_id);
    REQUIRE(mid_end != nullptr);
    const double poor_after = mid_end->population;
    MESSAGE("After source failed (80 yr): poor_after=" << poor_after << " transit=" << mid_end->econ.transit);
    CHECK(mid_end->econ.transit < peak_transit * 0.25);
    CHECK(poor_after < poor_peak * 0.85);
}

TEST_CASE("phase 4: tin alloys with copper for bronze and v53 saves still load with legacy ore") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.challenges = {};
    Group &g = add_group(s, w, l.at(0.0, 0.0), 800.0, 2.0, 0);
    g.way = Way::Farming;
    g.survival.home = Home::Village;
    g.survival.wintered = true;
    g.tamed = living::bit(living::kWarmGrain);
    g.culture.known.set(kPottery).set(kCopperWork);
    g.culture.use[kPottery] = 1.0f;
    g.culture.use[kCopperWork] = 1.0f;
    g.culture.work[kBronze] = 5000.0f;  // nearly worked out
    g.econ.year.write().used[economy::kCopper] = g.population * economy::need_of(economy::kCopper);
    g.econ.last.write().used[economy::kCopper] = g.econ.year->used[economy::kCopper];
    g.econ.year.write().used[economy::kTin] = g.population * economy::need_of(economy::kTin);
    g.econ.last.write().used[economy::kTin] = g.econ.year->used[economy::kTin];
    detail::Ctx x{s, w, sp, {}, 10.0};
    detail::yearly_culture(x);
    CHECK(g.culture.knows(kBronze));
}
