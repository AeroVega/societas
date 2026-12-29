// Knowledge travels: practices, language, belief and political organization
// (sim/culture.h), on the made-up land and on the default world.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/settlements.h"
#include "societas/sim/simulation.h"
#include "societas/util/half.h"
#include "made_up_land.h"

using namespace societas;
using namespace societas::culture;

namespace {

std::string practices_of(const Group &g) {
    std::string out;
    for (int p = 0; p < kPractices; ++p)
        if (g.culture.use[p] > 0.01f) {
            char buf[64];
            std::snprintf(buf, sizeof buf, "%s%s %.2f%s", out.empty() ? "" : ", ", practice_short(p), g.culture.use[p],
                          (g.culture.stone >> p) & 1u ? " (stone)" : "");
            out += buf;
        }
    return out.empty() ? "-" : out;
}

void print_people(const Society &s, const Species &sp, double now) {
    for (const People &p : s.peoples) {
        const PeopleCulture &c = p.culture;
        std::printf("    %-12s %-20s %7.0f people %3d groups | %s coord %.2f hier %.2f tension %.2f seat %d | beliefs",
                    people_label(s, sp, p.id).c_str(), life_way_name(p.way), p.population, p.groups,
                    polity_name(c.polity), c.coordination, c.hierarchy, c.tension, c.seat);
        for (int b = 0; b < kBeliefs; ++b) std::printf(" %.2f", c.belief[b]);
        std::printf(" | uses");
        for (int k = 0; k < kPractices; ++k) {
            int n = 0;
            for (const Group &g : s.groups) n += g.people == p.id && g.culture.uses(k);
            if (n) std::printf(" %s x%d (%s)", practice_short(k), n, c.word[k].c_str());
        }
        std::printf("\n");
    }
    for (const Contact &c : s.contacts)
        std::printf("    speech %d-%d apart %.2f familiar %.2f understanding %.2f grudges %.2f/%.2f\n", c.a, c.b,
                    speech_apart(s, c.a, c.b, now), c.culture.familiar, understanding(s, c.a, c.b, now), c.culture.grudge_a,
                    c.culture.grudge_b);
}

}  // namespace

// A diagnostic, not a check (run with --no-skip): the default world from the
// start of Part 2, watching, with every culture entry and each people's
// practices, beliefs, speech and organization every century.
TEST_CASE("culture timeline on the default world (diagnostic)" * doctest::skip()) {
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
    int32_t seen = 0;
    double next_print = 0.0;
    const double years = 2000.0;
    while (sim.time_years() - t0 < years) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
        const Society &s = sim.society();
        for (const RecordEntry &e : s.record)
            if (e.id >= seen) {
                seen = e.id + 1;
                if (e.kind != RecordKind::Culture && e.kind != RecordKind::People && e.kind != RecordKind::War) continue;
                std::printf("  y%6.1f  %-8s %s\n", e.years - s.record.front().years, e.kind == RecordKind::Culture ? "CULTURE" : e.kind == RecordKind::War ? "WAR" : "PEOPLE",
                            e.title.c_str());
                if (e.kind == RecordKind::Culture) std::printf("             %s | %s | %s\n", e.text.c_str(), e.cause.c_str(), e.effect.c_str());
            }
        const double age = sim.time_years() - t0;
        if (age >= next_print) {
            next_print += 100.0;
            std::printf("year %5.0f: %8.0f people, %3zu groups, peoples %zu\n", age, s.population(), s.groups.size(), s.peoples.size());
            print_people(s, sim.species(), s.season_start_years);
        }
    }
}

// The walkthrough's saves (game/scripts/culture_shots.gd captures them): the
// default world (seed 1) from the start of Part 2, watching, saved paused at
// years 400, 900 and 1500. Written to build/knowledge_travels_y<year>.societas.
//   build/sim_tests -tc="knowledge travels: write the walkthrough's saves*" --no-skip
TEST_CASE("knowledge travels: write the walkthrough's saves (tool)" * doctest::skip()) {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    const double at[] = {400.0, 900.0, 1500.0};
    size_t next = 0;
    while (next < 3) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
        if (sim.time_years() - t0 < at[next]) continue;
        sim.apply(Command::set_paused(true));
        const std::vector<uint8_t> bytes = sim.save();
        sim.apply(Command::set_paused(false));
        char path[96];
        std::snprintf(path, sizeof path, "build/knowledge_travels_y%d.societas", static_cast<int>(at[next]));
        FILE *fp = std::fopen(path, "wb");
        REQUIRE(fp != nullptr);
        std::fwrite(bytes.data(), 1, bytes.size(), fp);
        std::fclose(fp);
        std::printf("y%.1f SAVED %s\n", sim.time_years() - t0, path);
        print_people(sim.society(), sim.species(), sim.society().season_start_years);
        ++next;
    }
}

// --- Scenarios on the made-up land ---------------------------------------------------------------

namespace {

bool titled_with(const Society &s, const std::string &part, int32_t people = -2) {
    for (const RecordEntry &e : s.record)
        if (e.kind == RecordKind::Culture && e.title.find(part) != std::string::npos && (people == -2 || e.people == people)) return true;
    return false;
}

const RecordEntry *culture_entry(const Society &s, const std::string &part) {
    for (auto it = s.record.rbegin(); it != s.record.rend(); ++it)
        if (it->kind == RecordKind::Culture && it->title.find(part) != std::string::npos) return &*it;
    return nullptr;
}

// The settleable land cell nearest a point that is not on a river or a lake.
int dry_cell(const Land &l, SocietyWorld &w, double x, double y) {
    int best = -1;
    double best_d = 1e18;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (!l.on_land(c) || w.drainage().river(c) || w.drainage().lake[c] || !w.land(c).settle || w.land(c).coast) continue;
        const double d = std::hypot(l.x(c) - x, l.y(c) - y);
        if (d < best_d) {
            best_d = d;
            best = c;
        }
    }
    return best;
}

int uses_of(const Society &s, int32_t people, int p) {
    int n = 0;
    for (const Group &g : s.groups) n += g.people == people && g.culture.uses(p);
    return n;
}

bool knows_of(const Society &s, int32_t people, int p) {
    for (const Group &g : s.groups)
        if (g.people == people && g.culture.knows(p)) return true;
    return false;
}

void give(Group &g, int p, int32_t people, float use = 1.0f) {
    g.culture.known |= 1u << p;
    g.culture.heard[p] = 1.0f;
    g.culture.use[p] = use;
    g.culture.from[p] = people;
}

// A village some years short of working a thing out: generations of trying are behind it.
void nearly(Group &g, SocietyWorld &w, int p) {
    g.culture.work[p] = static_cast<float>(std::max(0.0, hidden_amount(w.seed(), w.region_of(g.cell), p) - 0.02));
}

void run_years(Society &s, SocietyWorld &w, Species &sp, int years) {
    for (int y = 0; y < years; ++y) run(s, w, sp, 1.0);
}

}  // namespace

TEST_CASE("a raided village works out palisades for itself; the raiders, never raided, build none") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int a = l.at(0.0, 0.0), b = l.at(330.0, 0.0);
    add_people(s, w.grid().center(b), "Kesh");
    add_group(s, w, a, 6.0 * w.land(a).farm() / people::kFarmLabour, 0.0, 0);
    const int32_t target = add_group(s, w, b, 400.0, 1.5, 1).id;
    for (int season = 0; season < 16 && s.marks.empty(); ++season) advance_society(s, w, sp, s.season_end_years());
    REQUIRE(!s.marks.empty());  // they were raided
    // Their own trouble teaches them; a few years on, the stakes stand.
    for (int k = 0; k < 40 && !(s.group(target) && s.group(target)->culture.uses(kPalisades)); ++k) {
        for (Group &g : s.groups)
            if (g.people == 0) g.stores = std::max(g.stores, 1.2 * g.population);  // the raiders are fed: no more raids
        advance_society(s, w, sp, s.season_end_years());
    }
    const Group *t = s.group(target);
    REQUIRE(t != nullptr);
    CHECK(t->culture.uses(kPalisades));
    CHECK(t->culture.from[kPalisades] == 1);  // their own: worked out, not taught
    CHECK(uses_of(s, 0, kPalisades) == 0);
    CHECK(!knows_of(s, 0, kPalisades));
    const RecordEntry *e = culture_entry(s, "raise palisades");
    REQUIRE(e != nullptr);
    CHECK(e->people == 1);
    CHECK(e->cause.find("Raiders") != std::string::npos);
}

TEST_CASE("unused, palisades rot once no raid or war has come for generations; they still know how") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int a = dry_cell(l, w, 0.0, 0.0);
    Group &g = add_group(s, w, a, 600.0, 1.2, 0);
    give(g, kPalisades, 0);
    const int32_t id = g.id;
    run_years(s, w, sp, 1);
    REQUIRE(culture_entry(s, "raise palisades") != nullptr);  // the record tells of them first
    run_years(s, w, sp, 70);
    const Group *v = s.group(id);
    REQUIRE(v != nullptr);
    CHECK(!v->culture.uses(kPalisades));
    CHECK(v->culture.knows(kPalisades));
    const RecordEntry *e = culture_entry(s, "palisades of");
    REQUIRE(e != nullptr);
    CHECK(e->cause.find("No raid or war") != std::string::npos);
}

TEST_CASE("farmers beside herders work out the plough; farmers with no herds near never do") {
    Land l;
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (l.on_land(c) && l.x(c) > 470.0) l.rain[c] = 300.0f;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Far");
    const int near = dry_cell(l, w, 300.0, 0.0), far = dry_cell(l, w, -1300.0, 0.0);
    const int herd = herding_cell(l, w, 560.0, 0.0);
    REQUIRE((near >= 0 && far >= 0 && herd >= 0));
    Group &n = add_group(s, w, near, 500.0, 1.0, 0);
    nearly(n, w, kPlough);
    const int32_t farmers = n.id;
    add_group(s, w, herd, 300.0, 0.4, 0);
    Group &f = add_group(s, w, far, 500.0, 1.0, 1);
    nearly(f, w, kPlough);
    const int32_t lone = f.id;
    REQUIRE(s.group(farmers)->way == Way::Farming);
    REQUIRE(s.group(lone)->way == Way::Farming);
    run_years(s, w, sp, 40);
    CHECK(uses_of(s, 0, kPlough) >= 1);
    // The lone farmers never work it out themselves: no oxen near. Since wool became its own
    // good, the herders sell them wool over the farmers' link, and they may hear of it that way.
    const Group *lg = s.group(lone);
    REQUIRE(lg != nullptr);
    CHECK((!lg->culture.knows(kPlough) || lg->culture.from[kPlough] == 0));
    const RecordEntry *e = culture_entry(s, "take up the plough");
    REQUIRE(e != nullptr);
    CHECK(e->people == 0);
    CHECK(e->cause.find("oxen") != std::string::npos);
}

TEST_CASE("contact carries several practices; each people takes up only what fits its land") {
    Land l;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (!l.on_land(c)) continue;
        if (l.x(c) > 470.0) l.rain[c] = 300.0f;                                 // dry grass: herders
        else if (l.x(c) > 300.0 && l.y(c) > 150.0) l.rain[c] = 450.0f;          // a dry farming plain
    }
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    People &kin = add_people(s, l.home, "Kin");   // herders, of the givers' own line
    kin.parent = 0;
    People &dry = add_people(s, l.home, "Dry");   // farmers of the same line, two centuries apart
    dry.parent = 0;
    dry.founded_years = s.season_start_years - 200.0;
    const int a = l.at(250.0, 0.0);
    int giver_cell = -1;  // a river cell near a: the givers farm a river
    for (const int c : w.rings(a, 3))
        if (w.drainage().river(c) && w.land(c).settle && (giver_cell < 0 || w.distance_km(c, a) < w.distance_km(giver_cell, a))) giver_cell = c;
    REQUIRE(giver_cell >= 0);
    const int herd = herding_cell(l, w, 560.0, 0.0);
    const int plain = dry_cell(l, w, 440.0, 250.0);
    REQUIRE((herd >= 0 && plain >= 0));
    Group &giver = add_group(s, w, giver_cell, 1500.0, 1.2, 0);
    REQUIRE(giver.way == Way::Farming);
    for (const int p : {kGranaries, kPlough, kCanals}) give(giver, p, 0);
    const int32_t giver_id = giver.id;
    add_group(s, w, giver_cell == a ? l.at(250.0, 120.0) : a, 900.0, 1.2, 0);  // a second village: a council can dig
    s.peoples[0].culture.coordination = 0.6;
    const int32_t herders = add_group(s, w, herd, 400.0, 0.5, 1).id;
    const int32_t farmers = add_group(s, w, plain, 700.0, 1.0, 2).id;
    REQUIRE(s.group(herders)->way == Way::Herding);
    REQUIRE(s.group(farmers)->way == Way::Farming);
    // At peace throughout: this is about what trade teaches, and a war would drive a village off its land.
    std::string told;  // why the Dry took up granaries, noted when the record tells it (it keeps only the newest entries)
    auto peaceful_years = [&](int years) {
        for (int y = 0; y < years; ++y) {
            for (int q = 0; q < people::kSeasons; ++q) {  // (a year of pressing is enough for a war: war::kPressSeasons)
                for (Contact &c : s.contacts) c.pressed_a = c.pressed_b = 0;
                run(s, w, sp, 1.0 / people::kSeasons);
                for (const Contact &c : s.contacts) REQUIRE(!c.war);
            }
            if (const RecordEntry *e = culture_entry(s, "Dry build raised granaries")) told = e->cause;
        }
    };
    peaceful_years(founding::kPioneerYears);
    CHECK(s.group(herders)->way == Way::Herding);
    CHECK(uses_of(s, 1, kCanals) == 0);
    peaceful_years(90 - founding::kPioneerYears);
    INFO("giver uses " << practices_of(*s.group(giver_id)));
    // The herders hear of the plough and of granaries, and take up neither: no fields to plough, little grain to keep.
    CHECK(knows_of(s, 1, kPlough));
    for (const Group &g : s.groups)
        if (g.people == 1 && g.way == Way::Herding) CHECK(!g.culture.uses(kPlough));
    // Nor do any who herd dig canals. Those of them who have settled a river's land to farm it since may.
    for (const Group &g : s.groups) {
        if (g.people != 1 || g.culture.use[kCanals] <= 0.0f) continue;
        CHECK(g.way == Way::Farming);
        CHECK(w.land(g.cell).river);
    }
    // The dry-plain farmers take up the plough and granaries, but dig no canals: no river runs through their fields.
    const Group *fg = s.group(farmers);
    REQUIRE(fg != nullptr);
    INFO("dry-plain farmers use " << practices_of(*fg));
    CHECK(fg->culture.uses(kPlough));
    CHECK(fg->culture.uses(kGranaries));
    CHECK(fg->culture.knows(kCanals));
    CHECK(!fg->culture.uses(kCanals));
    // Wherever anyone digs canals, a river runs; no herder ploughs.
    for (const Group &g : s.groups) {
        if (g.culture.uses(kCanals)) CHECK(w.land(g.cell).river);
        if (g.way == Way::Herding) CHECK(!g.culture.uses(kPlough));
    }
    const People *pd = s.people_of(2);
    REQUIRE(pd != nullptr);
    // Granaries they learned from the givers (no hunger taught them); the plough
    // they may have worked out beside the herders themselves, or learned.
    CHECK(pd->culture.learned_from[kGranaries] == 0);
    // Their word for it: the givers' where they understood them, else their own.
    const People *pg = s.people_of(0);
    CHECK(!pd->culture.word[kPlough].empty());
    CHECK((pd->culture.word_from[kPlough] == 0) == (pd->culture.word[kPlough] == pg->culture.word[kPlough]));
    CHECK(told.find("They saw it among") != std::string::npos);
}

TEST_CASE("a closed way carries nothing new; what a village already uses stays") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Kesh");
    const int a = dry_cell(l, w, 0.0, 0.0), b = dry_cell(l, w, 280.0, 0.0);
    Group &ga = add_group(s, w, a, 900.0, 1.2, 0);
    give(ga, kGranaries, 0);
    give(ga, kDrying, 0);  // (it fades on this land: no fish to speak of; it travels while it lasts)
    const int32_t taker = add_group(s, w, b, 900.0, 1.2, 1).id;
    run_years(s, w, sp, 1);
    REQUIRE(!s.contacts.empty());
    const float heard = s.group(taker)->culture.heard[kGranaries];  // (the year they met)
    // Raids between them close the way: nothing passes for years.
    auto close = [&]() { s.contacts.front().last_raid_years = s.season_start_years; };
    for (int y = 0; y < 30; ++y) {
        close();
        run_years(s, w, sp, 1);
    }
    CHECK(s.group(taker)->culture.heard[kGranaries] == heard);
    CHECK(!s.group(taker)->culture.knows(kGranaries));
    // Open again: they hear of granaries, and take them up (their dry land suits them).
    // Few goods pass between them, so it takes generations.
    s.contacts.front().last_raid_years = -1e9;
    for (int y = 0; y < 250 && !s.group(taker)->culture.uses(kGranaries); ++y) run_years(s, w, sp, 1);
    REQUIRE(s.group(taker)->culture.uses(kGranaries));
    const float used = s.group(taker)->culture.use[kGranaries];
    // Closed again: they keep what they use.
    for (int y = 0; y < 30; ++y) {
        close();
        run_years(s, w, sp, 1);
    }
    CHECK(s.group(taker)->culture.use[kGranaries] >= used - 0.01f);
    CHECK(s.group(taker)->culture.knows(kGranaries));
}

TEST_CASE("speech drifts apart with the generations since peoples parted; trade breeds go-betweens") {
    Society s;
    People root, child, grandchild, stranger;
    root.id = 0;
    child.id = 1;
    child.parent = 0;
    child.founded_years = 500.0;
    grandchild.id = 2;
    grandchild.parent = 1;
    grandchild.founded_years = 900.0;
    stranger.id = 3;
    s.peoples = {root, child, grandchild, stranger};
    CHECK(speech_apart(s, 0, 0, 1000.0) == 0.0);
    // Parted a century before the child became a people: 400 + 100 years at year 900.
    CHECK(speech_apart(s, 0, 1, 900.0) == doctest::Approx(500.0 / kTongueYears));
    CHECK(speech_apart(s, 0, 1, 1000.0) > speech_apart(s, 0, 1, 900.0));
    // A grandchild is as far from the root as the line that left first.
    CHECK(speech_apart(s, 0, 2, 1000.0) == doctest::Approx(speech_apart(s, 0, 1, 1000.0)));
    CHECK(speech_apart(s, 1, 2, 1000.0) < speech_apart(s, 0, 2, 1000.0));
    CHECK(speech_apart(s, 0, 3, 1000.0) == 1.0);  // no shared line
    CHECK(speech_apart(s, 0, 1, 5000.0) == 1.0);
    // Go-betweens: understanding without becoming one speech.
    Contact c;
    c.a = 0;
    c.b = 3;
    s.contacts.push_back(c);
    CHECK(understanding(s, 0, 3, 1000.0) == 0.0);
    s.contacts.back().culture.familiar = 1.0;
    CHECK(understanding(s, 0, 3, 1000.0) == doctest::Approx(0.6));
    CHECK(speech_apart(s, 0, 3, 1000.0) == 1.0);
}

TEST_CASE("a belief grows from what a people lives through, shapes what they do, and fades when nothing renews it") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_group(s, w, dry_cell(l, w, 0.0, 0.0), 1000.0, 1.2, 0);
    // A bloody year: a twentieth of them dead in raids and war.
    s.peoples[0].culture.dead_year = 0.05 * 1000.0;
    run_years(s, w, sp, 1);
    CHECK(s.peoples[0].culture.belief[kWarDead] >= kBeliefHeld);
    CHECK(titled_with(s, "The dead of the war are owed", 0));
    // Check before the 240-entry history rolls the forgetting record out.
    run_years(s, w, sp, 80);
    CHECK(s.peoples[0].culture.belief[kWarDead] < 0.15f);
    CHECK(titled_with(s, "forget", 0));
}

namespace {
bool adjacent(const HexGrid &g, int a, int b) {
    for (int e = g.neighbor_begin(a); e < g.neighbor_end(a); ++e)
        if (g.neighbor(e) == b) return true;
    return false;
}
int two_away(const Land &l, int a) {
    const HexGrid &g = *l.grid;
    int best = -1, best_shared = 0;
    for (int e = g.neighbor_begin(a); e < g.neighbor_end(a); ++e) {
        const int k = g.neighbor(e);
        for (int f = g.neighbor_begin(k); f < g.neighbor_end(k); ++f) {
            const int j = g.neighbor(f);
            if (j == a || adjacent(g, a, j) || !l.on_land(j)) continue;
            int shared = 0;
            for (int h = g.neighbor_begin(j); h < g.neighbor_end(j); ++h) shared += adjacent(g, a, g.neighbor(h)) ? 1 : 0;
            if (shared > best_shared) {
                best_shared = shared;
                best = j;
            }
        }
    }
    return best;
}
// Two peoples on land both work, the Kesh pressed season after season (motion_test's neighbours).
struct Front {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    Front() {
        l.world(w);
        sp = species_at(l);
        s = farming_society(w, sp);
        const int a = l.at(0.0, 0.0);
        const int b = two_away(l, a);
        add_people(s, w.grid().center(b), "Kesh");
        add_group(s, w, a, 3000.0, 1.5, 0);
        add_group(s, w, b, 2000.0, 1.0, 1);
        run(s, w, sp, 1.0);
    }
    void hungry_season() {
        for (Group &g : s.groups) {
            if (g.people == 1) {
                g.stores = 0.05 * g.population;
                g.food_year = 0.35;
            } else {
                g.stores = std::max(g.stores, 1.5 * g.population);
            }
        }
        advance_society(s, w, sp, s.season_end_years());
    }
    const Contact *contact() const { return s.contacts.empty() ? nullptr : &s.contacts.front(); }
};
}  // namespace

TEST_CASE("war takes hands from the fields on both sides, and changes how both decide; victory teaches nothing") {
    Front f;
    REQUIRE(f.contact() != nullptr);
    const double h0[2] = {f.s.peoples[0].culture.hierarchy, f.s.peoples[1].culture.hierarchy};
    for (int season = 0; season < 12 && !f.contact()->war; ++season) f.hungry_season();
    REQUIRE(f.contact()->war);
    f.hungry_season();
    // Both fronts have hands at war: the fields they would work feed fewer.
    bool at_war[2] = {false, false};
    for (const Group &g : f.s.groups) at_war[g.people] = at_war[g.people] || g.culture.war_hands > 0.0;
    CHECK(at_war[0]);
    CHECK(at_war[1]);
    CHECK(f.contact()->culture.lost_a > 0.0);
    CHECK(f.contact()->culture.lost_b > 0.0);
    int seasons = 0;
    while (f.contact()->war && seasons < 2 * war::kMaxSeasons) {
        f.hungry_season();
        ++seasons;
    }
    REQUIRE(!f.contact()->war);
    const RecordEntry *e = culture_entry(f.s, "After the war");
    REQUIRE(e != nullptr);
    CHECK(e->effect.find("did not work the fields") != std::string::npos);
    CHECK(f.s.peoples[0].culture.hierarchy != doctest::Approx(h0[0]));
    CHECK(f.s.peoples[1].culture.hierarchy != doctest::Approx(h0[1]));
    CHECK(f.contact()->culture.grudge_a > 0.0);
    CHECK(f.contact()->culture.grudge_b > 0.0);
    // Peace: no one is at war, and no practice passed to either side but what they saw on the front.
    f.hungry_season();
    for (const Group &g : f.s.groups) {
        CHECK(g.culture.war_hands == 0.0);
        for (int p = 0; p < kPractices; ++p)
            if (p != kPalisades && g.culture.knows(p)) CHECK(g.culture.from[p] == g.people);
    }
}

TEST_CASE("a peace council charges once and ends only the named war between weary peoples") {
    Front f;
    REQUIRE(f.contact() != nullptr);
    for (int season = 0; season < 12 && !f.contact()->war; ++season) f.hungry_season();
    REQUIRE(f.contact()->war);
    Contact &c = f.s.contacts.front();
    const int record = c.war_record;
    REQUIRE(f.s.entry(record) != nullptr);
    const double now = f.s.season_end_years() + 8.0;
    f.s.acumen = Society::peace_council_cost;
    auto convene = [&](int id) { return f.s.hold_peace_council(id, f.w, f.sp, now); };
    CHECK_FALSE(convene(record));
    CHECK(f.s.acumen == Society::peace_council_cost);
    // Set a late-war front directly so the fixture can exercise each side's threshold.
    c.war_seasons = 2 * war::kMaxSeasons / 3;
    c.war_strength_a = c.war_strength_b = 1000.0;
    c.war_deaths_a = 100.0;
    c.war_deaths_b = 99.0;
    CHECK_FALSE(convene(record));
    std::swap(c.war_deaths_a, c.war_deaths_b);
    CHECK_FALSE(convene(record));
    c.war_deaths_a = 100.0;
    c.current = false;
    CHECK_FALSE(convene(record));
    c.current = true;
    CHECK_FALSE(convene(record + 1));
    --f.s.acumen;
    CHECK_FALSE(convene(record));
    ++f.s.acumen;
    CHECK(c.war);
    CHECK(f.s.entry(record)->open);
    REQUIRE(convene(record));
    CHECK_FALSE(c.war);
    CHECK(c.war_ended_years == now);
    CHECK(c.last_raid_years == now);
    CHECK(c.culture.grudge_a > 0.0);
    CHECK(c.culture.grudge_b > 0.0);
    CHECK(f.s.acumen == 0);
    CHECK_FALSE(f.s.entry(record)->open);
    REQUIRE(f.s.record.back().kind == RecordKind::War);
    CHECK(f.s.record.back().cause_record == record);
    CHECK(f.s.record.back().text.find("council") != std::string::npos);
    f.s.acumen = Society::peace_council_cost;
    CHECK_FALSE(convene(record));
    CHECK(f.s.acumen == Society::peace_council_cost);
}

TEST_CASE("migrants carry their habits, not their works") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int a = dry_cell(l, w, 0.0, 0.0);
    // Crowded: they will split at the harvest.
    Group &g = add_group(s, w, a, 1.3 * w.land(a).farm() / people::kFarmLabour, 1.2, 0);
    give(g, kGranaries, 0);
    give(g, kPlough, 0);
    give(g, kPalisades, 0);
    const int32_t home = g.id;
    const size_t before = s.groups.size();
    for (int k = 0; k < 8 && s.groups.size() == before; ++k) advance_society(s, w, sp, s.season_end_years());
    REQUIRE(s.groups.size() > before);
    const Group &n = s.groups.back();
    CHECK(n.parent == home);
    CHECK(n.culture.knows(kPalisades));
    CHECK(n.culture.use[kPalisades] == 0.0f);  // the stakes stay where they were raised
    CHECK(n.culture.use[kPlough] > 0.0f);      // the oxen and the know-how go with them
    CHECK(n.culture.use[kPlough] < s.group(home)->culture.use[kPlough]);
}

TEST_CASE("culture saves and loads exactly, and a loaded society goes on the same") {
    Front f;
    for (Group &g : f.s.groups) give(g, kGranaries, g.people, 0.6f);
    f.s.peoples[1].culture.belief[kLeanYears] = 0.5f;
    f.s.peoples[1].culture.word[kGranaries] = "lilei";
    for (int season = 0; season < 10; ++season) f.hungry_season();
    ByteWriter wr;
    f.s.save(wr);
    Front g2;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(g2.s.load(rd, f.l.grid->cell_count()));
    ByteWriter again;
    g2.s.save(again);
    CHECK(again.bytes() == wr.bytes());
    for (int season = 0; season < 40; ++season) {
        f.hungry_season();
        g2.hungry_season();
    }
    ByteWriter a, b;
    f.s.save(a);
    g2.s.save(b);
    CHECK(a.bytes() == b.bytes());
}

TEST_CASE("a village's need past any bound (as a band at war once piled it) loads, capped") {
    GroupCulture g;
    g.need[kPalisades] = 120.9f;
    ByteWriter w;
    g.save(w);
    GroupCulture back;
    ByteReader r(w.bytes().data(), w.bytes().size());
    REQUIRE(back.load(r));
    CHECK(back.need[kPalisades] == kMostNeed);
}
