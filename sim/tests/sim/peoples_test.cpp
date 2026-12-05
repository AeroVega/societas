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

using namespace societas;

namespace {

const char *kind_tag(RecordKind k) {
    switch (k) {
        case RecordKind::Problem: return "PROBLEM";
        case RecordKind::Mana: return "mana";
        case RecordKind::People: return "PEOPLE";
        case RecordKind::Contact: return "CONTACT";
        case RecordKind::Trade: return "TRADE";
        case RecordKind::Raid: return "RAID";
        case RecordKind::Myth: return "MYTH";
        case RecordKind::River: return "RIVER";
        case RecordKind::Settled: return "settled";
        default: return "";
    }
}

// A small made-up continent (level 6: cells about 110 km apart), flat,
// temperate and well watered, with whatever the test adds: a mountain ridge,
// a desert band, a dry corner.
struct Land {
    std::shared_ptr<const HexGrid> grid = HexGrid::get(6);
    std::vector<float> elev;
    std::vector<float> temp, rain;
    Vec3 home = normalize(Vec3{0.3, 0.2, 0.93});
    Vec3 east, north;
    static constexpr double R = 6371.0;

    Land() {
        const int n = grid->cell_count();
        east = normalize(cross(Vec3{0.0, 0.0, 1.0}, home));
        north = cross(home, east);
        elev.assign(n, -3000.0f);
        temp.assign(n, 15.0f);
        rain.assign(n, 600.0f);
        for (int c = 0; c < n; ++c)
            if (angle_between(grid->center(c), home) * R < 1700.0) elev[c] = 200.0f;
    }
    double x(int c) const { return dot(grid->center(c), east) * R; }
    double y(int c) const { return dot(grid->center(c), north) * R; }
    int at(double x_km, double y_km) const {
        const double d = std::sqrt(x_km * x_km + y_km * y_km) / R;
        Vec3 dir = home;
        if (d > 1e-12) dir = normalize(home * std::cos(d) + normalize(east * x_km + north * y_km) * std::sin(d));
        return grid->cell_at(dir);
    }
    bool on_land(int c) const { return elev[c] > 0.0f; }
    // A band across the whole continent, x0 - w/2 < x < x0 + w/2.
    template <class F> void band(double x0, double w, F f) {
        for (int c = 0; c < grid->cell_count(); ++c)
            if (on_land(c) && std::fabs(x(c) - x0) < 0.5 * w && angle_between(grid->center(c), home) * R < 1650.0) f(c);
    }
    void world(SocietyWorld &w) const {
        std::vector<uint16_t> th(temp.size()), rh(rain.size());
        for (size_t i = 0; i < temp.size(); ++i) {
            th[i] = float_to_half(temp[i]);
            rh[i] = float_to_half(rain[i]);
        }
        w.build(grid, elev, 0.0, R, 7, th, rh, home);
    }
};

Species species_at(const Land &l) {
    Species sp;
    sp.emerged_years = 0.0;
    sp.origin = l.home;
    sp.origin_cell = l.grid->cell_at(l.home);
    sp.name = "Folk";
    sp.region_km = 400.0;
    return sp;
}

// A society that already farms, with no groups yet.
Society farming_society(SocietyWorld &world, const Species &sp) {
    Society s;
    begin_society(s, world, sp, 0.0, 1.0, 0.0);
    s.groups.clear();
    s.cultivation = true;
    s.attention = Attention::Never;
    return s;
}

Group &add_group(Society &s, SocietyWorld &world, int cell, double people, double stores_years, int32_t people_id = 0) {
    Group g;
    g.id = s.next_group++;
    g.cell = cell;
    g.people = people_id;
    const LandYield &y = world.land(cell);
    g.way = y.farm() > 1.2 * y.forage && y.farm() >= y.herding() ? Way::Farming
            : y.herding() > 1.2 * y.forage                        ? Way::Herding
                                                                  : Way::Foraging;
    g.population = people;
    g.stores = people * stores_years;
    g.place = world.place_of(cell);
    g.well_seasons = 20;
    s.groups.push_back(g);
    return s.groups.back();
}

People &add_people(Society &s, const Vec3 &home, const char *name) {
    People p;
    p.id = s.next_people++;
    p.name = name;
    p.home = home;
    s.peoples.push_back(p);
    return s.peoples.back();
}

void run(Society &s, SocietyWorld &world, Species &sp, double years) {
    const double end = s.season_start_years + years;
    while (s.season_start_years < end) advance_society(s, world, sp, std::min(end, s.season_start_years + 10.0));
}

int count(const Society &s, RecordKind k) {
    return static_cast<int>(std::count_if(s.record.begin(), s.record.end(), [&](const RecordEntry &e) { return e.kind == k; }));
}

const RecordEntry *last_of(const Society &s, RecordKind k) {
    for (auto it = s.record.rbegin(); it != s.record.rend(); ++it)
        if (it->kind == k) return &*it;
    return nullptr;
}

}  // namespace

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
                std::printf("  y%6.1f  %-8s %s\n", e.years - t0, kind_tag(e.kind), e.title.c_str());
                if (e.kind == RecordKind::People || e.kind == RecordKind::Contact || e.kind == RecordKind::Raid ||
                    e.kind == RecordKind::Trade)
                    std::printf("             %s | %s | %s\n", e.text.c_str(), e.cause.c_str(), e.effect.c_str());
            }
        for (const Voice &v : s.voices)
            if (v.id >= seen_voice) {
                seen_voice = v.id + 1;
                ++voice_topics[static_cast<int>(v.topic)];
                misleading += v.misleading ? 1 : 0;
                if (printed_voices++ < 140)
                    std::printf("      voice y%6.1f %-14s %s%s, %s of %s at %s: \"%s\"%s%s\n", v.years - t0,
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
            std::printf("  y%6.1f %s\n     %s\n     cause: %s\n     effect: %s\n     next: %s\n", e.years - t0, e.title.c_str(),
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
        SocietyWorld w;
        l.world(w);
        Species sp = species_at(l);
        Society s = farming_society(w, sp);
        add_group(s, w, l.at(0.0, 0.0), 1500.0, 1.0);
        add_group(s, w, l.at(660.0, 0.0), 800.0, 1.0);
        run(s, w, sp, 130.0);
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
        CHECK(met == (count(s, RecordKind::Contact) > 0));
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
    run(s, w, sp, 1.5);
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
    CHECK(people_name(1, 3) == people_name(1, 3));
    CHECK(people_name(1, 3) != people_name(1, 4));
    CHECK(people_name(1, 3) != people_name(2, 3));
    for (int i = 0; i < 20; ++i) {
        const std::string n = people_name(42, i);
        CHECK(n.size() >= 2);
        CHECK(n[0] >= 'A');
        CHECK(n[0] <= 'Z');
    }
}

TEST_CASE("the default world splits into peoples who meet, the same every time, and a save continues exactly") {
    auto start = [](Simulation &sim) {
        WorldConfig cfg;
        cfg.seed = 1;
        cfg.use_presets = true;
        cfg.grid_level = 7;
        cfg.climate_level = 5;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::of(CommandType::Commit));
        sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        sim.apply(Command::set_speed(society::kLastSpeedIndex));
        sim.apply(Command::set_paused(false));
    };
    auto run_to = [](Simulation &sim, double years) {
        const double end = sim.society().season_start_years + years;
        while (sim.time_years() < end) {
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
    CHECK(a.society().peoples.size() >= 2);
    CHECK(!a.society().contacts.empty());
    CHECK(c.society().peoples.size() == a.society().peoples.size());
}
