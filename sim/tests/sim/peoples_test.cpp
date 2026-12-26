// Peoples that geography sets apart (sprint 7): travel cost, peoples apart,
// ways of life from the land, contact, trade and raids.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "societas/util/half.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;


// A diagnostic, not a check (run with --no-skip): the default world from the
// start of Part 2, watching, with the peoples, contacts, trade and raids.
TEST_CASE("peoples timeline on the default world (diagnostic)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    int32_t seen = 0, seen_voice = 0;
    int printed_voices = 0, misleading = 0;
    std::map<int, int> voice_topics;
    double next_print = 0.0;
    const double years = 2000.0;
    while (sim.time_years() - t0 < years) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
        const Society &s = sim.society();
        for (const RecordEntry &e : s.record)
            if (e.id >= seen) {
                seen = e.id + 1;
                if (e.kind == RecordKind::Problem || e.kind == RecordKind::Mana) continue;
                std::printf("  y%6.1f  %-8s %s\n", e.years, kind_tag(e.kind), e.title.c_str());
                if (e.kind == RecordKind::People || e.kind == RecordKind::Contact || e.kind == RecordKind::Raid || e.kind == RecordKind::War ||
                    e.kind == RecordKind::Trade)
                    std::printf("             %s | %s | %s\n", e.text.c_str(), e.cause.c_str(), e.effect.c_str());
            }
        for (const Voice &v : s.voices)
            if (v.id >= seen_voice) {
                seen_voice = v.id + 1;
                ++voice_topics[static_cast<int>(v.topic)];
                misleading += v.misleading ? 1 : 0;
                if (printed_voices++ < 140)
                    std::printf("      voice y%6.1f %-14s %s%s, %s of %s at %s: \"%s\"%s%s\n", v.years,
                                voice_topic_name(v.topic), v.misleading ? "[WRONG] " : "", v.speaker.c_str(),
                                voice_role_name(v.role), people_label(s, sim.species(), v.people).c_str(), v.where.c_str(),
                                v.text.c_str(), v.misleading ? " | truth: " : "", v.misleading ? v.truth.c_str() : "");
            }
        const double age = sim.time_years() - t0;
        if (age >= next_print) {
            next_print += 50.0;
            std::map<int32_t, int> ways;
            for (const Group &g : s.groups) ways[static_cast<int>(g.way)]++;
            std::printf("year %5.0f: %8.0f people, %3zu groups (forage %d farm %d herd %d), known %4.0f km, peoples %zu, contacts %zu, marks %zu\n",
                        age, s.population(), s.groups.size(), ways[0], ways[1], ways[2], s.known_km, s.peoples.size(),
                        s.contacts.size(), s.marks.size());
            for (const People &p : s.peoples) {
                int apart = 0;
                for (const Group &g : s.groups) apart += g.people == p.id && g.apart_since >= 0.0;
                std::printf("    %-12s %-22s %7.0f people %3d groups (%d apart) salt %d/%d\n",
                            people_label(s, sim.species(), p.id).c_str(), life_way_name(p.way), p.population, p.groups,
                            apart, p.salt ? 1 : 0, p.salt_traded ? 1 : 0);
            }
            for (const Contact &c : s.contacts)
                std::printf("    contact %d-%d cost %.1f state %d current %d food %.0f/%.0f total %.0f raids %d threats %d/%d\n",
                            c.a, c.b, c.cost, static_cast<int>(c.state), c.current ? 1 : 0, c.food_ab, c.food_ba,
                            c.food_total, c.raids, c.threat_ab, c.threat_ba);
            std::fflush(stdout);
        }
    }
    std::printf("--- voices: %d (%d misleading) ---\n", seen_voice, misleading);
    for (const auto &[t, n] : voice_topics) std::printf("  %-16s %d\n", voice_topic_name(static_cast<VoiceTopic>(t)), n);
    std::printf("--- contact entries at the end ---\n");
    for (const RecordEntry &e : sim.society().record)
        if (e.kind == RecordKind::Raid || e.kind == RecordKind::Trade || e.kind == RecordKind::Contact)
            std::printf("  y%6.1f %s\n     %s\n     cause: %s\n     effect: %s\n     next: %s\n", e.years, e.title.c_str(),
                        e.text.c_str(), e.cause.c_str(), e.effect.c_str(), e.next.c_str());
}


TEST_CASE("travel follows the land: mountains, desert and open sea are slow to cross; rivers are quick") {
    Land l;
    const int high = l.at(400.0, 0.0), sea = l.at(0.0, 2300.0);
    l.elev[high] = 3500.0f;
    for (int e = l.grid->neighbor_begin(high); e < l.grid->neighbor_end(high); ++e) l.elev[l.grid->neighbor(e)] = 1800.0f;
    l.band(-500.0, 300.0, [&](int c) { l.rain[c] = 60.0f; });
    SocietyWorld w;
    l.world(w);
    // Flat open land, off the rivers, and a dry cell off them too.
    int flat = -1, dry = -1, river = -1;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (!l.on_land(c) || l.elev[c] != 200.0f || w.drainage().lake[c]) continue;
        bool coast = false;
        for (int e = l.grid->neighbor_begin(c); e < l.grid->neighbor_end(c); ++e) coast = coast || !l.on_land(l.grid->neighbor(e));
        if (coast) continue;
        if (w.drainage().river(c)) {
            if (l.rain[c] > 500.0f && river < 0) river = c;
            continue;
        }
        if (l.rain[c] > 500.0f && flat < 0) flat = c;
        if (l.rain[c] < 100.0f && dry < 0) dry = c;
    }
    REQUIRE((flat >= 0 && dry >= 0 && river >= 0));
    CHECK(w.travel(flat) == doctest::Approx(1.0));
    CHECK(w.travel(river) < w.travel(flat));
    CHECK(w.travel(high) > 4.0);
    CHECK(w.travel_parts(high).height > 3.0);
    CHECK(w.travel(dry) > 3.0);
    CHECK(w.travel_parts(dry).desert > 2.0);
    CHECK(w.travel(sea) >= 6.0);  // open sea, far from any shore
    // The search finds the cheap way around, not the straight way over.
    const auto &reached = w.search({flat}, 30.0);
    CHECK(std::find(reached.begin(), reached.end(), high) != reached.end());
    CHECK(w.searched_cost(high) > w.searched_cost(l.at(300.0, 200.0)));
}

TEST_CASE("groups behind a mountain range become a people of their own; across open plain they stay one") {
    for (const bool ridge : {false, true}) {
        Land l;
        if (ridge) l.band(330.0, 280.0, [&](int c) { l.elev[c] = 3500.0f; });
        // Sprint 9: apart alone isn't enough; beyond the ridge, dry grass: they herd there, and farm at home.
        for (int c = 0; c < l.grid->cell_count(); ++c)
            if (l.on_land(c) && l.x(c) > 470.0) l.rain[c] = 300.0f;
        SocietyWorld w;
        l.world(w);
        Species sp = species_at(l);
        Society s = farming_society(w, sp);
        add_group(s, w, l.at(0.0, 0.0), 1500.0, 1.0);
        const int far_cell = herding_cell(l, w, 660.0, 0.0);
        REQUIRE(far_cell >= 0);
        add_group(s, w, far_cell, 800.0, 1.0);
        run(s, w, sp, 170.0);
        INFO("ridge " << ridge << ": " << s.peoples.size() << " peoples, " << s.groups.size() << " groups");
        if (!ridge) {
            CHECK(s.peoples.size() == 1);
            CHECK(count(s, RecordKind::People) == 0);
            continue;
        }
        REQUIRE(s.peoples.size() >= 2);
        const People &np = s.peoples[1];
        CHECK(np.parent == 0);
        CHECK(!np.name.empty());
        CHECK(np.barrier == "the mountains");
        const RecordEntry *e = last_of(s, RecordKind::People);
        REQUIRE(e != nullptr);
        CHECK(e->cause.find("mountains") != std::string::npos);
        // Everyone beyond the ridge belongs to the new people, everyone on the home side to the first.
        for (const Group &g : s.groups) {
            const double gx = l.x(g.cell);
            if (gx > 520.0) CHECK(g.people != 0);
            if (gx < 140.0) CHECK(g.people == 0);
        }
        // They meet across the ridge, the hard way.
        bool met = false;
        for (const Contact &c : s.contacts) met = met || (c.a == 0 && c.b == np.id);
        // The record keeps only its last kMaxRecord entries, so a long history may have let the meeting go.
        if (s.record.size() < society::kMaxRecord) CHECK(met == (count(s, RecordKind::Contact) > 0));
        else CHECK((met || count(s, RecordKind::Contact) == 0));
    }
}

TEST_CASE("peoples differ because their land differs: herders on dry grass, farmers on wet land, fishers on a poor coast") {
    Land l;
    const int wet = l.at(0.0, 0.0);
    l.band(-600.0, 600.0, [&](int c) { l.rain[c] = 300.0f; });
    SocietyWorld w;
    l.world(w);
    int dry = -1;  // dry grassland, off the rivers
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (l.on_land(c) && l.rain[c] < 400.0f && !w.drainage().river(c) && !w.drainage().lake[c] && w.land(c).settle &&
            !w.land(c).coast && dry < 0)
            dry = c;
    REQUIRE(dry >= 0);
    CHECK(w.land(dry).herding() > w.land(dry).farm());
    CHECK(w.land(wet).farm() > w.land(wet).herding());
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int32_t farmers = add_group(s, w, wet, 800.0, 1.0).id;
    const int32_t herders = add_group(s, w, dry, 300.0, 0.4).id;
    run(s, w, sp, 2.0);
    REQUIRE((s.group(farmers) && s.group(herders)));
    CHECK(s.group(farmers)->way == Way::Farming);
    CHECK(s.group(herders)->way == Way::Herding);
    // Fishers: the sea's food doesn't fail in a dry year; the land's does.
    LandYield inland, coast;
    inland.land = coast.land = inland.settle = coast.settle = true;
    inland.forage = coast.forage = 100.0;
    coast.forage_water = 60.0;
    coast.coast = true;
    SeasonWeather dry_season;
    dry_season.rain = dry_season.rain_natural = 0.4;
    CHECK(season_food(coast, Way::Foraging, dry_season).total > season_food(inland, Way::Foraging, dry_season).total + 0.2);
}

TEST_CASE("food goes from plenty to hunger along an easy way, and not across a wide desert") {
    for (const bool desert : {false, true}) {
        Land l;
        // A dry plateau: no river crosses it (a river across a desert would be an easy way over it).
        if (desert)
            l.band(600.0, 1000.0, [&](int c) {
                l.rain[c] = 40.0f;
                l.elev[c] = 600.0f;
            });
        SocietyWorld w;
        l.world(w);
        if (desert) {
            int rivers = 0;
            l.band(600.0, 960.0, [&](int c) { rivers += w.drainage().river(c) ? 1 : 0; });
            REQUIRE(rivers == 0);
        }
        Species sp = species_at(l);
        Society s = farming_society(w, sp);
        const int a = l.at(0.0, 0.0), b = l.at(desert ? 1210.0 : 330.0, 0.0);
        add_people(s, w.grid().center(b), "Kesh");
        const int32_t rich = add_group(s, w, a, 2000.0, 1.5, 0).id;
        const int32_t hungry = add_group(s, w, b, 2000.0, 1.0, 1).id;
        run(s, w, sp, 1.0);  // a year: their ranges are counted, and they meet (or don't)
        // A bad year for the second people: little stored, a thin year ahead.
        for (Group &g : s.groups) {
            if (g.id == hungry) {
                g.stores = 0.1 * g.population;
                g.food_year = 0.4;
            }
            if (g.id == rich) g.stores = 1.5 * g.population;
        }
        const double before = s.group(hungry)->stores;
        advance_society(s, w, sp, s.season_end_years());
        REQUIRE(s.group(hungry) != nullptr);
        double carried = 0.0;
        for (const Contact &c : s.contacts) carried += c.food_total;
        INFO("desert " << desert << ": contacts " << s.contacts.size() << ", carried " << carried);
        if (desert) {
            CHECK(s.contacts.empty());
            CHECK(carried == 0.0);
        } else {
            REQUIRE(s.contacts.size() == 1);
            CHECK(carried > 50.0);
            CHECK(s.group(hungry)->stores > before);
            CHECK(count(s, RecordKind::Trade) >= 1);
            CHECK(s.contacts[0].state == ContactState::Trading);
        }
    }
}

TEST_CASE("hunger beside full stores on an open way: a warning, then a raid that burns the place") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int a = l.at(0.0, 0.0), b = l.at(330.0, 0.0);
    add_people(s, w.grid().center(b), "Kesh");
    // The raiders: far too many for their land, nothing stored. Their neighbours: full stores, few mouths.
    add_group(s, w, a, 6.0 * w.land(a).farm() / people::kFarmLabour, 0.0, 0);
    add_group(s, w, b, 400.0, 1.5, 1);
    int warned = -1;
    for (int season = 0; season < 16 && s.marks.empty(); ++season) {
        advance_society(s, w, sp, s.season_end_years());
        if (warned < 0)
            for (const RecordEntry &e : s.record)
                if (e.kind == RecordKind::Raid && e.open) warned = season;
    }
    CHECK(warned >= 0);
    REQUIRE(!s.marks.empty());
    CHECK(s.marks.front().kind == MarkKind::Burned);
    CHECK(s.marks.front().people == 1);
    const RecordEntry *e = last_of(s, RecordKind::Raid);
    REQUIRE(e != nullptr);
    CHECK(!e->open);
    CHECK(e->title.find("raid") != std::string::npos);
    CHECK(e->cause.find("Hunger beside full stores") != std::string::npos);
    REQUIRE(!s.contacts.empty());
    CHECK(s.contacts[0].raids == 1);
    CHECK(s.contacts[0].state == ContactState::Raiding);
}

TEST_CASE("salt from the coast reaches an inland people by trade") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    // A coast cell (the continent's edge) and a cell inland within reach.
    int coast = -1;
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (w.land(c).coast && w.land(c).settle && (coast < 0 || l.x(c) > l.x(coast))) coast = c;
    REQUIRE(coast >= 0);
    const int inland = l.at(l.x(coast) - 450.0, l.y(coast));
    REQUIRE(!w.land(inland).salt);
    add_people(s, w.grid().center(inland), "Kesh");
    add_group(s, w, coast, 800.0, 1.0, 0);
    add_group(s, w, inland, 800.0, 1.0, 1);
    run(s, w, sp, 3.0);  // sprint 11: the coast makes salt to spare once the inland people want it
    const People *p0 = s.people_of(0), *p1 = s.people_of(1);
    REQUIRE((p0 && p1));
    CHECK(p0->salt);
    CHECK(!p1->salt);
    CHECK(p1->salt_traded);
    REQUIRE(!s.contacts.empty());
    CHECK(s.contacts[0].salt_ab);
    CHECK(count(s, RecordKind::Trade) >= 1);
}

TEST_CASE("peoples' names come from the world's seed, the same every time") {
    const Society s;
    CHECK(choose_people_name(s, 1, 3) == choose_people_name(s, 1, 3));
    CHECK(choose_people_name(s, 1, 3) != choose_people_name(s, 1, 4));
    CHECK(choose_people_name(s, 1, 3) != choose_people_name(s, 2, 3));
    for (int i = 0; i < 20; ++i) {
        const std::string n = choose_people_name(s, 42, i);
        CHECK(n.size() >= 4);
        CHECK(n[0] >= 'A');
        CHECK(n[0] <= 'Z');
    }
}

TEST_CASE("the default world spreads the same way from its seed and a save continues exactly") {
    auto start = [](Simulation &sim) {
        WorldConfig cfg;
        cfg.seed = 1;
        cfg.use_presets = true;  // the default world at its own grid level (sprint 12: Part 2 is fast enough now)
        std::string error;
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::of(CommandType::Commit));
        sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        sim.apply(Command::set_speed(society::kLastSpeedIndex));
        sim.apply(Command::set_paused(false));
    };
    auto run_to = [](Simulation &sim, double years) {
        // Sprint 12: the society's times count the era's planet years.
        const double end = sim.society().season_start_years + years;
        while (sim.era_years() < end) {
            if (sim.paused()) sim.apply(Command::set_paused(false));
            sim.step();
        }
    };
    Simulation a, b;
    start(a);
    start(b);
    run_to(a, 300.0);
    run_to(b, 300.0);
    CHECK(a.state_hash() == b.state_hash());
    const std::vector<uint8_t> bytes = a.save();
    Simulation c;
    std::string error;
    REQUIRE(c.load(bytes.data(), bytes.size(), error));
    run_to(a, 300.0);
    run_to(c, 300.0);
    CHECK(c.state_hash() == a.state_hash());
    MESSAGE("after 600 years: " << a.society().peoples.size() << " peoples, " << a.society().contacts.size()
                                << " contacts, " << a.society().groups.size() << " groups");
    // The mountain-barrier scenario checks when connectivity produces a
    // separate people. Here, check that the new opening still grows into
    // a populated trade network and that its resulting history replays.
    CHECK(a.society().groups.size() > static_cast<size_t>(people::kStartBands));
    CHECK_FALSE(a.society().links.empty());
    CHECK(c.society().peoples.size() == a.society().peoples.size());
}

namespace {

// A river big enough to move, and land beside it to move it through.
RiverPlan find_move(const Society &s, SocietyWorld &w, bool needs_floodplain_below = false) {
    const Drainage &d = w.drainage();
    for (const int32_t c : d.order) {
        if (d.flow_km3[c] < rivers::kMinFlowKm3 || d.lake[c]) continue;
        if (needs_floodplain_below && (d.receiver[c] < 0 || w.land(d.receiver[c]).floodplain < 200.0)) continue;
        for (const int t : w.rings(c, 2)) {
            if (!d.land[t] || d.flow_km3[t] >= drainage::kRiverKm3 || w.land(t).coast) continue;
            RiverPlan p = plan_river(s, w, w.grid().center(t));
            if (p.valid && p.from == c && p.old_course.size() >= 2) return p;
        }
    }
    return RiverPlan{};
}

}  // namespace

TEST_CASE("moving a river: the preview says what it will do, the old bed dries, the new course carries the water") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.mana = 100.0;
    const RiverPlan plan = find_move(s, w);
    REQUIRE(plan.valid);
    CHECK(plan.cost == doctest::Approx(rivers::kCost));
    CHECK(plan.cost > 3.0 * tool_rules(WeatherTool::Rain).cost);
    CHECK(plan.affordable);
    CHECK(!plan.summary.empty());
    CHECK(!plan.channel.empty());
    CHECK(static_cast<int>(plan.channel.size()) <= rivers::kReachCells);
    const int32_t old0 = plan.old_course.front();
    const double flow = plan.flow_km3, old_before = w.drainage().flow_km3[old0];
    REQUIRE(move_river(s, w, sp, plan, s.season_start_years));
    l.world(w, s.diversions);
    river_moved(s, w, sp, s.season_start_years);
    CHECK(w.drainage().flow_km3[old0] < old_before - 0.9 * flow);
    CHECK(w.drainage().flow_km3[plan.target] >= 0.9 * flow);
    CHECK(s.mana == doctest::Approx(100.0 - rivers::kCost));
    CHECK(count(s, RecordKind::River) == 1);
    REQUIRE(s.river_moves.size() == 1);
    CHECK(s.river_moves[0].dried == plan.old_course);
    // Without the mana, nothing moves.
    s.mana = 10.0;
    const RiverPlan again = find_move(s, w);
    REQUIRE(again.valid);
    CHECK(!again.affordable);
    CHECK(!move_river(s, w, sp, again, s.season_start_years));
}

TEST_CASE("a river can't be moved into the sea, far from its bed, or over a ridge") {
    Land l;
    SocietyWorld w0;
    l.world(w0);
    Species sp = species_at(l);
    Society s = farming_society(w0, sp);
    s.mana = 100.0;
    const RiverPlan ok = find_move(s, w0);
    REQUIRE(ok.valid);
    // The sea.
    const RiverPlan sea = plan_river(s, w0, normalize(l.home * -1.0));
    CHECK(!sea.valid);
    CHECK(!sea.reason.empty());
    // A ridge between the river and the land pointed at.
    for (const int32_t c : ok.channel) l.elev[c] = 1500.0f;
    SocietyWorld w;
    l.world(w);
    const RiverPlan over = plan_river(s, w, w.grid().center(ok.target));
    CHECK(!over.valid);
    INFO(over.reason);
    CHECK((over.reason.find("rises") != std::string::npos || over.reason.find("No river") != std::string::npos ||
           over.reason.find("already") != std::string::npos));
}

TEST_CASE("consequences come due: those who farmed the old bed go hungry, and the record traces it to the move") {
    // Wet uplands in the west feed rivers across a dry plain: a village there lives off a river's floods.
    Land l;
    for (int c = 0; c < l.grid->cell_count(); ++c) l.rain[c] = l.x(c) < -200.0 ? 1400.0f : 260.0f;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.mana = 100.0;
    s.known_km = people::kMaxKnownKm;  // sprint 12: the river tool reaches the known land; the rivers here are in it
    RiverPlan plan;
    for (const int32_t c : w.drainage().order) {
        const int32_t below = w.drainage().receiver[c];
        if (w.drainage().flow_km3[c] < rivers::kMinFlowKm3 || below < 0 || !w.land(below).land) continue;
        if (w.land(below).floodplain < 0.6 * w.land(below).farm()) continue;
        for (const int t : w.rings(c, 2)) {
            if (!w.drainage().land[t] || w.drainage().flow_km3[t] >= drainage::kRiverKm3 || w.land(t).coast) continue;
            const RiverPlan p = plan_river(s, w, w.grid().center(t));
            if (p.valid && p.from == c && p.old_course.size() >= 2 && p.old_course.front() == below) {
                plan = p;
                break;
            }
        }
        if (plan.valid) break;
    }
    REQUIRE(plan.valid);
    // A village on the old bed, living off its floods, as many as the land feeds.
    const int32_t cell = plan.old_course.front();
    const double feeds = w.land(cell).farm();
    const int32_t village = add_group(s, w, cell, feeds / 1.2, 1.0).id;
    REQUIRE(s.group(village)->way == Way::Farming);
    const RiverPlan with_village = plan_river(s, w, w.grid().center(plan.target));
    REQUIRE(with_village.valid);
    CHECK(!with_village.effects.empty());
    REQUIRE(move_river(s, w, sp, with_village, s.season_start_years));
    l.world(w, s.diversions);
    river_moved(s, w, sp, s.season_start_years);
    CHECK(w.land(cell).farm() < 0.9 * feeds);
    const int32_t move_record = s.river_moves.back().record;
    const RecordEntry *traced = nullptr;
    for (int season = 0; season < 160 && !traced; ++season) {
        advance_society(s, w, sp, s.season_end_years());
        for (const RecordEntry &e : s.record)
            if (e.kind == RecordKind::Problem && e.cause_record == move_record) traced = &e;
    }
    REQUIRE(traced != nullptr);
    CHECK(traced->cause.find("moved") != std::string::npos);
    const RecordEntry *act = s.entry(move_record);
    REQUIRE(act != nullptr);
    CHECK(act->next.find("year later: ") != std::string::npos);
}

TEST_CASE("a moved river becomes a story the people it came to tell; nobody in it learns who moved it") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.mana = 100.0;
    const RiverPlan bare = find_move(s, w);
    REQUIRE(bare.valid);
    // A village on the land the river will come to.
    add_group(s, w, bare.target, 300.0, 1.0);
    const RiverPlan plan = plan_river(s, w, w.grid().center(bare.target));
    REQUIRE(plan.valid);
    REQUIRE(move_river(s, w, sp, plan, s.season_start_years));
    l.world(w, s.diversions);
    river_moved(s, w, sp, s.season_start_years);
    REQUIRE(s.myths.size() == 1);
    const Myth &m = s.myths.front();
    CHECK(m.kind == MythKind::RiverCame);
    CHECK(m.blessed);
    CHECK(m.people == 0);
    const RecordEntry *e = last_of(s, RecordKind::Myth);
    REQUIRE(e != nullptr);
    CHECK(e->cause_record == s.river_moves.back().record);
    CHECK((s.earned & kEarnedMyth) != 0u);
    for (const std::string &t : {m.title, m.story, m.effect})
        for (const char *w2 : {"you", "You", "god", "God", "pray", "worship"}) CHECK_MESSAGE(t.find(w2) == std::string::npos, t);
}

TEST_CASE("a story changes where a people settles: a blessed place draws them, a cursed one keeps them away") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    // Where would a crowded village's first offshoot settle, with no stories?
    auto first_offshoot = [&](Society s) {
        const size_t before = s.groups.size();
        for (int season = 0; season < 12 && s.groups.size() == before; ++season) advance_society(s, w, sp, s.season_end_years());
        return s;
    };
    Society base = farming_society(w, sp);
    const int home = l.at(0.0, 0.0);
    add_group(base, w, home, w.land(home).farm() / 1.05, 1.5);
    const Society plain = first_offshoot(base);
    REQUIRE(plain.groups.size() >= 2);
    const int natural = plain.groups[1].cell;
    // A cursed place right there: they settle elsewhere, and the record says why.
    {
        Society s = base;
        Myth m;
        m.id = s.next_myth++;
        m.people = 0;
        m.blessed = false;
        m.place = w.grid().center(natural);
        m.radius_km = 60.0;
        m.title = "The valley where the river rose";
        s.myths.push_back(m);
        const Society after = first_offshoot(s);
        REQUIRE(after.groups.size() >= 2);
        CHECK(after.groups[1].cell != natural);
        bool told = false;
        for (const RecordEntry &e : after.record) told = told || e.title.rfind("Kept away by a story", 0) == 0;
        CHECK(told);
    }
    // A blessed place off to one side: they go there instead.
    {
        Society s = base;
        int other = -1;
        for (const int c : w.rings(home, people::kSplitReach))
            if (c != natural && w.distance_km(c, natural) > 200.0 && w.land(c).settle && w.distance_km(c, home) > 150.0) {
                other = c;
                break;
            }
        REQUIRE(other >= 0);
        Myth m;
        m.id = s.next_myth++;
        m.people = 0;
        m.blessed = true;
        m.place = w.grid().center(other);
        m.radius_km = 60.0;
        m.title = "The rain that came to the far field";
        s.myths.push_back(m);
        const Society after = first_offshoot(s);
        REQUIRE(after.groups.size() >= 2);
        CHECK(after.groups[1].cell == other);
        bool told = false;
        for (const RecordEntry &e : after.record) told = told || e.title.rfind("Drawn by a story", 0) == 0;
        CHECK(told);
    }
}

TEST_CASE("on a real world, a moved river takes its new channel, though the land beside a river drains back into it") {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    cfg.grid_level = 7;
    cfg.climate_level = 5;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    const SocietyWorld &w = sim.society_world();
    const Drainage &d = w.drainage();
    // A plan whose channel starts on a cell that drains straight back into the river.
    // (Sprint 12: the tool reaches only the known land; this test is about the
    // drainage, so it plans as if the whole planet were known.)
    Society wide = sim.society();
    wide.known_km = 1e9;
    RiverPlan plan;
    for (const int32_t c : d.order) {
        if (d.flow_km3[c] < rivers::kMinFlowKm3 || d.lake[c]) continue;
        for (int e = w.grid().neighbor_begin(c); e < w.grid().neighbor_end(c) && !plan.valid; ++e) {
            const int k = w.grid().neighbor(e);
            if (!d.land[k] || d.receiver[k] != c) continue;
            for (int e2 = w.grid().neighbor_begin(k); e2 < w.grid().neighbor_end(k); ++e2) {
                const int t = w.grid().neighbor(e2);
                if (!d.land[t] || d.flow_km3[t] >= drainage::kRiverKm3) continue;
                const RiverPlan p = plan_river(wide, sim.society_world_mut(), w.grid().center(t));
                // (and that leaves some of the old bed dry: a move round a single cell leaves none)
                if (p.valid && p.from == c && !p.channel.empty() && !p.old_course.empty() && d.receiver[p.channel.front()] == c &&
                    d.flow_km3[p.old_course.front()] >= 0.5 * p.flow_km3) {
                    plan = p;
                    break;
                }
            }
        }
        if (plan.valid) break;
    }
    REQUIRE(plan.valid);
    REQUIRE(!plan.old_course.empty());
    const double flow = plan.flow_km3;
    // The drainage with the plan's channel in place (the move itself needs mana this young world lacks).
    const int n = w.grid().cell_count();
    std::vector<float> temp(n), rain(n);
    for (int c = 0; c < n; ++c) {
        temp[c] = static_cast<float>(w.normal_temp(c));
        rain[c] = static_cast<float>(w.normal_rain(c));
    }
    const Drainage after = build_drainage(w.grid(), w.elevation(), w.sea(), temp, rain, w.radius_km(), plan.diversions);
    CHECK(after.diversions.size() == plan.diversions.size());
    CHECK(after.receiver[plan.from] == plan.channel.front());
    CHECK(after.flow_km3[plan.target] >= 0.9 * flow);
    CHECK(after.flow_km3[plan.old_course.front()] < d.flow_km3[plan.old_course.front()] - 0.5 * flow);
}

// A diagnostic (run with --no-skip): the sprint's test, scripted. The
// default world from the start of Part 2, 1,500 years (about 25 minutes at
// a year a second, more with stops), at the default attention. Once a
// player who answers every warning with the advised weather, answers raid
// warnings with rain on the hungry, and moves one river beside a people
// once mana allows; once a player who only watches. Prints what each saw.
namespace {
void hour_of_play(bool answer) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::rain(sim.species().plain));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    int pauses = 0, answered = 0, raid_warnings = 0, raid_answers = 0;
    int32_t moved_record = -1;
    double moved_years = -1.0;
    std::set<int32_t> seen;
    const char *tag = answer ? "answering" : "watching";
    while (sim.time_years() - t0 < 1500.0) {
        sim.step();
        const Society &s = sim.society();
        for (const RecordEntry &e : s.record)
            if (seen.insert(e.id).second &&
                (e.kind == RecordKind::People || e.kind == RecordKind::Contact || e.kind == RecordKind::Raid ||
                 e.kind == RecordKind::Myth || e.kind == RecordKind::River ||
                 (e.kind == RecordKind::Trade && e.title.find("food") != std::string::npos) ||
                 (e.kind == RecordKind::Problem && e.cause_record >= 0) ||
                 (e.kind == RecordKind::Settled && e.title.find("story") != std::string::npos)))
                std::printf("%s y%6.1f (%4.1f min) %s | %s\n", tag, e.years, (e.years) / 60.0, e.title.c_str(),
                            e.kind == RecordKind::Problem || e.kind == RecordKind::People ? e.cause.c_str() : "");
        // Once mana allows and peoples have parted: move a river beside a people.
        if (answer && moved_record < 0 && s.mana >= rivers::kCost && s.peoples.size() >= 2) {
            // The move that takes the most food from a village whose land then feeds fewer than live there.
            int best_t = -1;
            double best_loss = 0.0;
            std::string best_summary;
            for (const Group &g : s.groups) {
                if (g.way != Way::Farming) continue;
                for (const int t : sim.society_world().rings(g.cell, 2)) {
                    const RiverPlan p = sim.plan_river(sim.grid().center(t));
                    if (!p.valid) continue;
                    for (const auto &fx : p.effects)
                        if (fx.after < fx.people && fx.before - fx.after > best_loss) {
                            best_loss = fx.before - fx.after;
                            best_t = t;
                            best_summary = p.summary;
                        }
                }
            }
            if (best_t >= 0) {
                sim.apply(Command::move_river(sim.grid().center(best_t)));
                if (!sim.society().river_moves.empty()) {
                    moved_record = sim.society().river_moves.back().record;
                    moved_years = sim.time_years() - t0;
                    std::printf("%s moved a river at y%.0f: %s\n", tag, moved_years, best_summary.c_str());
                }
            }
        }
        if (!sim.paused()) continue;
        ++pauses;
        const Interrupt &it = s.interrupt;
        if (answer) {
            if (it.kind == kInterruptRaidWarning && s.mana >= tool_rules(WeatherTool::Rain).cost) {
                ++raid_warnings;
                ++raid_answers;
                sim.apply(Command::rain(it.place));
            } else if (it.kind == kInterruptRaidWarning) {
                ++raid_warnings;
            } else {
                for (const Problem &p : s.problems)
                    if (p.id == it.problem && (p.stage == ProblemStage::Warning || p.stage == ProblemStage::Crisis)) {
                        const WeatherTool tool = p.kind == ProblemKind::Flood || p.kind == ProblemKind::Cold ? WeatherTool::ClearSkies
                                                                                                         : WeatherTool::Rain;
                        if (s.mana >= tool_rules(tool).cost) {
                            sim.apply(tool == WeatherTool::Rain ? Command::rain(p.target) : Command::clear_skies(p.target));
                            ++answered;
                        }
                        break;
                    }
            }
        } else if (it.kind == kInterruptRaidWarning) {
            ++raid_warnings;
        }
        sim.apply(Command::set_speed(society::kLastSpeedIndex));
        sim.apply(Command::set_paused(false));
    }
    const Society &s = sim.society();
    int raids = 0, threats_closed = 0, food_trades = 0, salt = 0, misleading = 0;
    for (const Contact &c : s.contacts) {
        raids += c.raids;
        food_trades += c.food_total >= 1.0 ? 1 : 0;
        salt += (c.salt_ab || c.salt_ba) ? 1 : 0;
    }
    for (const RecordEntry &e : s.record)
        threats_closed += e.kind == RecordKind::Raid && e.next == "No raid this time." ? 1 : 0;
    for (const Voice &v : s.voices) misleading += v.misleading;
    int traced = 0;
    for (const RecordEntry &e : s.record) traced += e.kind == RecordKind::Problem && e.cause_record == moved_record && moved_record >= 0;
    std::printf("%s: %d stops, %d problems answered, %d raid warnings (%d answered with rain), %d raids, %d threats that passed; "
                "%zu peoples, %zu contacts (%d with food carried, %d with salt), %zu stories, voices kept %zu (%d wrong of the kept), "
                "river moved at y%.0f with %d later troubles traced to it; %.0f people, mana %.0f\n",
                tag, pauses, answered, raid_warnings, raid_answers, raids, threats_closed, s.peoples.size(), s.contacts.size(),
                food_trades, salt, s.myths.size(), s.voices.size(), misleading, moved_years, traced, s.population(), s.mana);
}
}  // namespace

TEST_CASE("an hour of play with peoples, answering and watching (diagnostic)" * doctest::skip()) {
    hour_of_play(true);
    hour_of_play(false);
}

// Sprint 11 (playtest): regions have names from the world's seed; a place is
// named for its region, the same every time and after a save and reopen.
TEST_CASE("regions have names from the seed, the same every time and after a save") {
    const Vec3 p = normalize(Vec3{0.3, 0.2, 0.93});
    CHECK(region_name(7, p) == region_name(7, p));
    CHECK(!region_name(7, p).empty());
    int differ = 0;
    for (uint64_t seed = 1; seed <= 8; ++seed) differ += region_name(seed, p) != region_name(seed + 100, p) ? 1 : 0;
    CHECK(differ >= 6);  // another world, another name (almost always)
    // Neighbouring regions are named apart.
    const auto grid = HexGrid::get(kRegionLevel);
    const int c = grid->cell_at(p);
    int apart = 0;
    for (int e = grid->neighbor_begin(c); e < grid->neighbor_end(c); ++e) apart += region_name(7, grid->center(grid->neighbor(e))) != region_name(7, p);
    CHECK(apart >= grid->neighbor_count(c) - 1);
    // Through the simulation: the places are words, not distances, and a reopened game keeps them.
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    for (const Group &g : sim.society().groups) {
        CHECK(g.place.find(" km ") == std::string::npos);
        CHECK(g.place == sim.society_world_mut().place_of(g.cell));
    }
    const auto bytes = sim.save();
    Simulation loaded;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), error));
    REQUIRE(loaded.society().groups.size() == sim.society().groups.size());
    for (size_t i = 0; i < sim.society().groups.size(); ++i) {
        CHECK(loaded.society().groups[i].place == sim.society().groups[i].place);
        CHECK(loaded.society_world_mut().place_of(loaded.society().groups[i].cell) == sim.society().groups[i].place);
    }
}


TEST_CASE("a moved river ends a landing voice on the old course") {
    Land land;
    SocietyWorld world;
    land.world(world);
    Species species = species_at(land);
    Society s = farming_society(world, species);
    s.mana = 100.0;
    const RiverPlan plan = find_move(s, world);
    REQUIRE(plan.valid);
    REQUIRE(plan.old_course.size() >= 2);
    const int32_t first_cell = plan.old_course[0];
    const int32_t next_cell = plan.old_course[1];
    const int32_t first = add_group(s, world, first_cell, 800.0, 1.0).id;
    const int32_t second = add_group(s, world, next_cell, 800.0, 1.0).id;
    Group &g = *std::find_if(s.groups.begin(), s.groups.end(), [first](const Group &v) { return v.id == first; });
    g.problem = 0;
    g.season_river = 2.0;
    Problem problem;
    problem.id = 0;
    problem.kind = ProblemKind::Flood;
    problem.stage = ProblemStage::Warning;
    problem.cause = "High water.";
    s.problems.push_back(problem);
    Route route;
    route.from = first;
    route.to = second;
    route.path = {first_cell, next_cell};
    route.modes = {TravelMode::River};
    route.river = 1.0;
    s.routes.push_back(route);
    detail::Ctx before{s, world, species, {}, 0.0};
    detail::seasonal_voices(before);
    const RecurringVoiceKey key{first_cell, RecurringRole::RiverLanding};
    auto voice = std::find_if(s.recurring_voices.begin(), s.recurring_voices.end(),
                              [&](const RecurringVoice &v) { return v.key == key; });
    REQUIRE(voice != s.recurring_voices.end());
    REQUIRE(move_river(s, world, species, plan, 1.0));
    land.world(world, s.diversions);
    river_moved(s, world, species, 1.0);
    refresh_trade_geography(s, world, species, 1.0);
    detail::Ctx after{s, world, species, {}, 1.0};
    detail::seasonal_voices(after);
    CHECK_FALSE(voice->active);
    CHECK(std::any_of(s.record.begin(), s.record.end(), [&](const RecordEntry &e) {
        return e.title == voice->label + " falls quiet";
    }));
}
