// Capabilities You Can See: the capabilities after the first five practices
// (sim/culture.h): what each rests on, what it does, roads, the log of where
// each came first, and saves. Scenarios on the made-up land.
#include <ostream>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <array>
#include <chrono>
#include <cstdlib>
#include <map>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/knowledge.h"
#include "societas/sim/simulation.h"
#include "societas/util/half.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::culture;

namespace {

const RecordEntry *culture_entry(const Society &s, const std::string &part) {
    for (auto it = s.record.rbegin(); it != s.record.rend(); ++it)
        if (it->kind == RecordKind::Culture && it->title.find(part) != std::string::npos) return &*it;
    return nullptr;
}

// The settleable land cell nearest a point that is not on a river, a lake or a coast.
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

void give(Group &g, int p, int32_t people, float use = 1.0f) {
    g.culture.known.set(p);
    g.culture.heard[p] = 1.0f;
    g.culture.use[p] = use;
    g.culture.from[p] = people;
}

// A village some years short of working a thing out: generations of trying are behind it.
void nearly(Group &g, SocietyWorld &w, int p) {
    g.culture.work[p] = static_cast<float>(std::max(0.0, hidden_amount(w.seed(), w.region_of(g.cell), p) - 0.02));
}

// A year's metal to hand: stock for this year, and last year's use, which
// equips this year's workers (economy.cpp's mineral_share).
void stock(Group &g, int k, double share = 1.0) {
    const double need = std::max(1.0, g.population) * economy::need_of(k) * share;
    g.econ.stock[k] = std::max(g.econ.stock[k], need);
    g.econ.last.write().used[k] = std::max(g.econ.last->used[k], need);
}

// Runs a year a season at a time, keeping the given metals to hand.
void year_with(Society &s, SocietyWorld &w, Species &sp, int32_t id, std::initializer_list<int> metals) {
    for (int q = 0; q < people::kSeasons; ++q) {
        if (Group *g = s.group(id))
            for (const int k : metals) stock(*g, k);
        advance_society(s, w, sp, s.season_end_years());
    }
}

}  // namespace

TEST_CASE("copper working rests on a kiln's heat: no village knows it before it knows pottery") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Kiln");
    Group &b = add_group(s, w, dry_cell(l, w, 0.0, 0.0), 600.0, 1.2, 0);
    nearly(b, w, kCopperWork);
    const int32_t bare = b.id;
    Group &k = add_group(s, w, dry_cell(l, w, -900.0, 0.0), 600.0, 1.2, 1);
    give(k, kPottery, 1);
    nearly(k, w, kCopperWork);
    const int32_t potters = k.id;
    bool potters_first = false, ever_without = true;
    for (int y = 0; y < 40; ++y) {
        if (Group *g = s.group(bare)) stock(*g, economy::kCopper);
        year_with(s, w, sp, potters, {economy::kCopper});
        for (const Group &g : s.groups)
            if (g.culture.knows(kCopperWork) && !g.culture.knows(kPottery)) ever_without = false;
        if (!potters_first && s.group(potters) && s.group(potters)->culture.knows(kCopperWork))
            potters_first = !s.group(bare) || !s.group(bare)->culture.knows(kCopperWork);
    }
    REQUIRE(s.group(potters) != nullptr);
    CHECK(ever_without);
    CHECK(potters_first);  // the village with a kiln came to it first
    CHECK(s.group(potters)->culture.uses(kCopperWork));
    CHECK(s.group(potters)->culture.from[kCopperWork] == 1);  // worked out at home
    const RecordEntry *e = nullptr;
    for (const RecordEntry &r : s.record)
        if (r.kind == RecordKind::Culture && r.title.find("work copper") != std::string::npos && r.people == 1) e = &r;
    REQUIRE(e != nullptr);
    CHECK(e->cause.find("kiln") != std::string::npos);
    // First of its kind: a voice from the place.
    CHECK(e->next.find("an elder at") != std::string::npos);
    bool voiced = false;
    for (const Voice &v : s.voices) voiced = voiced || (v.years == e->years && v.group == potters);
    CHECK(voiced);
    // It takes one of the season's few new voices, never one more (chronicles::kPerSeason).
    std::map<double, int> per_season;
    for (const Voice &v : s.voices) ++per_season[v.years];
    for (const auto &[years, n] : per_season) CHECK(n <= chronicles::kPerSeason);
}

TEST_CASE("bronze needs a second ore; iron comes without bronze") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    add_people(s, l.home, "Alloy");
    add_people(s, l.home, "Iron");
    Group &a = add_group(s, w, dry_cell(l, w, 0.0, 0.0), 600.0, 1.2, 0);
    give(a, kPottery, 0);
    give(a, kCopperWork, 0);
    nearly(a, w, kBronze);
    const int32_t copper_only = a.id;
    Group &b = add_group(s, w, dry_cell(l, w, -900.0, 0.0), 600.0, 1.2, 1);
    give(b, kPottery, 1);
    give(b, kCopperWork, 1);
    nearly(b, w, kBronze);
    const int32_t alloy = b.id;
    Group &c = add_group(s, w, dry_cell(l, w, 0.0, 900.0), 600.0, 1.2, 2);
    give(c, kPottery, 2);
    give(c, kPlough, 2);  // they know digging
    nearly(c, w, kIronWork);
    const int32_t iron = c.id;
    for (int y = 0; y < 50; ++y) {
        if (Group *g = s.group(copper_only)) stock(*g, economy::kCopper);
        if (Group *g = s.group(iron)) {
            stock(*g, economy::kIron);
            stock(*g, economy::kCoal);
        }
        year_with(s, w, sp, alloy, {economy::kCopper, economy::kLead});
    }
    REQUIRE((s.group(copper_only) && s.group(alloy) && s.group(iron)));
    CHECK(!s.group(copper_only)->culture.knows(kBronze));
    CHECK(s.group(alloy)->culture.uses(kBronze));
    CHECK(s.group(iron)->culture.uses(kIronWork));
    CHECK(!s.group(iron)->culture.knows(kBronze));
    CHECK(!s.group(iron)->culture.knows(kCopperWork));
}

TEST_CASE("each capability's effect is small and follows its use") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    Group &g = add_group(s, w, dry_cell(l, w, 0.0, 0.0), 600.0, 1.2, 0);
    const double land0 = detail::culture_land(w, g);
    const double labour0 = detail::culture_labour(g);
    CHECK(detail::pottery_spoil(g) == doctest::Approx(1.0));
    CHECK(detail::needs_fiber(g) == doctest::Approx(1.0));
    CHECK(detail::needs_timber(g) == doctest::Approx(1.0));
    CHECK(detail::timber_tools(g) == doctest::Approx(1.0));
    give(g, kPottery, 0);
    give(g, kWeaving, 0);
    give(g, kMasonry, 0);
    CHECK(detail::pottery_spoil(g) == doctest::Approx(1.0 - kPotterySpoil));
    CHECK(detail::needs_fiber(g) == doctest::Approx(1.0 - kWeavingFiber));
    CHECK(detail::needs_timber(g) == doctest::Approx(1.0 - kMasonryTimber));
    // Metal working pays only with the metal to hand.
    give(g, kCopperWork, 0);
    give(g, kBronze, 0);
    CHECK(detail::timber_tools(g) == doctest::Approx(1.0));
    CHECK(detail::culture_labour(g) == doctest::Approx(labour0));
    stock(g, economy::kCopper);
    CHECK(detail::timber_tools(g) == doctest::Approx(1.0 + kCopperTimber));
    CHECK(detail::culture_labour(g) == doctest::Approx(labour0 + kCopperLabour + kBronzeLabour));
    // Masonry makes the palisade hold better; without a palisade it is no wall.
    const double raid0 = detail::raid_take_shield(g);
    CHECK(raid0 == doctest::Approx(1.0));
    give(g, kPalisades, 0);
    CHECK(detail::raid_take_shield(g) == doctest::Approx(1.0 - kPalisadeRaid - kMasonryWall));
    // Terraces pay nothing on the low plain.
    give(g, kTerraces, 0);
    CHECK(detail::culture_land(w, g) == doctest::Approx(land0));
}

TEST_CASE("terraces open more fields on high ground, and only there") {
    Land l;
    const int hill = l.at(0.0, 0.0);
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (l.on_land(c) && angle_between(l.grid->center(c), l.grid->center(hill)) * l.R < 260.0) l.elev[c] = 1300.0f;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int up = dry_cell(l, w, 0.0, 0.0);
    REQUIRE(w.height_m(up) > kUplandFrom);
    Group &g = add_group(s, w, up, 600.0, 1.2, 0);
    REQUIRE(g.way == Way::Farming);
    const double before = detail::culture_land(w, g);
    give(g, kTerraces, 0);
    CHECK(detail::culture_land(w, g) > before * 1.05);
}

TEST_CASE("villages of one people that build roads lay them along their busy way; roads speed travel and are saved") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const int a = dry_cell(l, w, 0.0, 0.0), b = dry_cell(l, w, 120.0, 0.0);
    add_group(s, w, a, 900.0, 1.2, 0);
    add_group(s, w, b, 900.0, 1.2, 0);
    advance_society(s, w, sp, s.season_end_years());  // the network is worked out
    REQUIRE(!s.links.empty());
    const TradeLink way = s.links.front();
    REQUIRE(way.land > 0.0);
    // Goods pass along the way every season (as if one sold the other grain).
    Route r;
    r.id = s.next_route++;
    r.from = way.a;
    r.to = way.b;
    r.hops = {way.a, way.b};
    r.path = way.path;
    r.modes = way.modes;
    s.routes.push_back(r);
    for (int q = 0; q < 24 && s.roads.empty(); ++q) {
        for (Group &g : s.groups) {
            give(g, kWheel, 0);
            give(g, kRoads, 0);
            give(g, kPlough, 0);
        }
        s.peoples[0].culture.coordination = 0.7;
        for (Route &k : s.routes)
            if (k.from == way.a && k.to == way.b) {
                k.open = true;
                k.arrived += 10.0;
            }
        advance_society(s, w, sp, s.season_end_years());
    }
    REQUIRE(!s.roads.empty());
    const int road = s.roads.front().cell;
    CHECK(s.roads.front().people == 0);
    CHECK(w.road(road));
    // The road is faster than the same ground was.
    SocietyWorld bare;
    l.world(bare);
    CHECK(w.travel(road) == doctest::Approx(bare.travel(road) * kRoadTravel).epsilon(0.01));
    // Carts on the link between them.
    bool carts = false;
    for (const TradeLink &k : s.links) carts = carts || k.carts > 0.5f;
    CHECK(carts);
    // Saved and loaded exactly.
    ByteWriter wr;
    s.save(wr);
    Society t;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(t.load(rd, l.grid->cell_count()));
    REQUIRE(t.roads.size() == s.roads.size());
    CHECK(t.roads.front().cell == road);
    ByteWriter again;
    t.save(again);
    CHECK(again.bytes() == wr.bytes());
}

TEST_CASE("the first use of each capability at each place is logged once, with its year") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    Group &g = add_group(s, w, dry_cell(l, w, 0.0, 0.0), 600.0, 1.2, 0);
    give(g, kPottery, 0);
    give(g, kWeaving, 0);
    const int cell = g.cell;
    run(s, w, sp, 1.0);
    const double first = s.season_start_years;
    run(s, w, sp, 3.0);
    int pottery = 0, weaving = 0;
    for (const Society::FirstUse &f : s.first_uses) {
        CHECK(f.cell == cell);
        CHECK(f.years <= first + 0.01);
        pottery += f.practice == kPottery;
        weaving += f.practice == kWeaving;
    }
    CHECK(pottery == 1);
    CHECK(weaving == 1);
    // Old saves have none of the new capabilities: the body keeps the first five only.
    // The run can add villages and move the list, so `g` may no longer point at anything.
    ByteWriter body;
    s.groups.front().culture.save(body);
    GroupCulture back;
    ByteReader rd(body.bytes().data(), body.bytes().size());
    REQUIRE(back.load(rd));
    CHECK(!back.knows(kPottery));
    CHECK(back.use[kPottery] == 0.0f);
}

TEST_CASE("the knowledge view: each place's year reaches a few cells round it, the earliest kept") {
    const HexGrid grid(4);
    Society s;
    const int a = grid.cell_at({1.0, 0.0, 0.0});
    const int b = grid.neighbor(grid.neighbor_begin(a));  // a neighbour, which had it later
    s.first_uses.push_back({b, 1, static_cast<int16_t>(kPottery), 120.0f});
    s.first_uses.push_back({a, 1, static_cast<int16_t>(kPottery), 100.0f});
    s.first_uses.push_back({a, 1, static_cast<int16_t>(kWheel), 300.0f});
    const std::vector<float> r = knowledge::reach(s, grid, kPottery);
    REQUIRE(r.size() == static_cast<size_t>(grid.cell_count()));
    CHECK(r[static_cast<size_t>(a)] == 100.0f);
    CHECK(r[static_cast<size_t>(b)] == 100.0f);  // the earlier year wins where both reach
    const int far = grid.cell_at({-1.0, 0.0, 0.0});
    CHECK(r[static_cast<size_t>(far)] == -1.0f);
    // Reached cells lie within a few steps of a place that had it.
    int reached = 0;
    for (const float y : r) reached += y >= 0.0f ? 1 : 0;
    CHECK(reached > 2 * (1 + 6 + 12));  // both places' rings, overlapping
    CHECK(reached < 2 * (1 + 6 + 12 + 18));
    CHECK(knowledge::reach(s, grid, kRoads)[static_cast<size_t>(a)] == -1.0f);
    // The picture: the year as 16 bits, the places marked.
    const auto px = knowledge::map(r, knowledge::origins(s, kPottery), grid, 64, 32);
    REQUIRE(px.size() == 64u * 32u * 4u);
    // (1, 0, 0) is longitude 0, latitude 0: the middle of the picture.
    const size_t mid = (static_cast<size_t>(16) * 64 + 32) * 4;
    CHECK((px[mid] << 8 | px[mid + 1]) == 101);
    CHECK(knowledge::origins(s, knowledge::kBridges).empty());
    CHECK(std::string(knowledge::name(knowledge::kSailing)) == "sailing out of sight of land");
}

// The proof the brief asks for, run with --no-skip: a world (SOCIETAS_SEED,
// default 22) to SOCIETAS_YEARS (default 1500) hands-off, with how many
// villages use each capability every SOCIETAS_EVERY years, the order the world
// first had them, and at the end the largest peoples side by side: their land,
// what each uses and when it came to them. SOCIETAS_SAVE (a path prefix) and
// SOCIETAS_SAVE_AT (years, comma separated) write paused saves for captures.
TEST_CASE("capabilities timeline (diagnostic)" * doctest::skip()) {
    auto env_or = [](const char *name, double fallback) {
        const char *v = std::getenv(name);
        return v && *v ? std::atof(v) : fallback;
    };
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = static_cast<uint64_t>(env_or("SOCIETAS_SEED", 22.0));
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double years = env_or("SOCIETAS_YEARS", 1500.0);
    const double every = env_or("SOCIETAS_EVERY", 250.0);
    std::vector<double> save_at;
    if (const char *list = std::getenv("SOCIETAS_SAVE_AT"))
        for (const char *p = list; *p;) {
            save_at.push_back(std::atof(p));
            while (*p && *p != ',') ++p;
            if (*p == ',') ++p;
        }
    const char *save_path = std::getenv("SOCIETAS_SAVE");
    double next_print = every;
    while (sim.era_years() < years) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
        const double age = sim.era_years();  // the society's own years, as the game counts them
        if (save_path && *save_path && !save_at.empty() && age >= save_at.front()) {
            sim.apply(Command::set_paused(true));
            const std::vector<uint8_t> bytes = sim.save();
            const std::string file = std::string(save_path) + "_y" + std::to_string(static_cast<int>(save_at.front())) + ".societas";
            if (FILE *fp = std::fopen(file.c_str(), "wb")) {
                std::fwrite(bytes.data(), 1, bytes.size(), fp);
                std::fclose(fp);
                std::printf("year %.0f: SAVED %s (%zu bytes)\n", age, file.c_str(), bytes.size());
            }
            save_at.erase(save_at.begin());
            sim.apply(Command::set_paused(false));
        }
        if (age < next_print) continue;
        next_print += every;
        const Society &s = sim.society();
        std::printf("year %5.0f: %zu villages, %zu peoples, %zu road cells, %zu bridges; using:", age, s.groups.size(),
                    s.peoples.size(), s.roads.size(), s.bridges.size());
        for (int p = 0; p < kPractices; ++p) {
            int n = 0;
            for (const Group &g : s.groups) n += g.culture.uses(p) ? 1 : 0;
            std::printf(" %s %d,", practice_short(p), n);
        }
        std::printf("\n");
        std::fflush(stdout);
    }
    const Society &s = sim.society();
    SocietyWorld &w = sim.society_world_mut();
    // How steady each village's metal supply is (culture's metal_fit reads these shares).
    for (const auto &[label, k] : {std::pair<const char *, int>{"copper", economy::kCopper}, {"lead", economy::kLead},
                                   {"iron", economy::kIron}}) {
        int bucket[4] = {0, 0, 0, 0};
        for (const Group &g : s.groups) {
            const double v = detail::mineral_share(g, k);
            ++bucket[v <= 0.0 ? 0 : v < kMetalFrom ? 1 : v < kMetalFull ? 2 : 3];
        }
        std::printf("%s supply: none %d, a little %d, some %d, steady %d villages\n", label, bucket[0], bucket[1], bucket[2], bucket[3]);
    }
    // The order the world first had each.
    std::printf("\nfirst in the world:\n");
    std::vector<std::pair<float, int>> firsts;
    for (int k = 0; k < knowledge::kCount; ++k) {
        const auto at = knowledge::origins(s, k);
        if (at.empty()) continue;
        const auto f = std::min_element(at.begin(), at.end(), [](const auto &a, const auto &b) { return a.years < b.years; });
        firsts.push_back({f->years, k});
    }
    std::sort(firsts.begin(), firsts.end());
    for (const auto &[y, k] : firsts)
        std::printf("  year %6.0f  %-30s (%zu places since)\n", y, knowledge::name(k), knowledge::origins(s, k).size());
    // The largest peoples, side by side.
    std::vector<const People *> big;
    for (const People &p : s.peoples) big.push_back(&p);
    std::sort(big.begin(), big.end(), [](const People *a, const People *b) { return a->population > b->population; });
    big.resize(std::min<size_t>(big.size(), 6));
    std::printf("\nthe largest peoples at year %.0f:\n", years);
    for (const People *p : big) {
        int n = 0;
        double height = 0.0, rain = 0.0, temp = 0.0;
        std::array<int, kPractices> using_n{};
        for (const Group &g : s.groups) {
            if (g.people != p->id) continue;
            ++n;
            height += w.height_m(g.cell);
            rain += w.land(g.cell).rain_mm;
            temp += w.land(g.cell).temp_c;
            for (int q = 0; q < kPractices; ++q) using_n[static_cast<size_t>(q)] += g.culture.uses(q) ? 1 : 0;
        }
        if (n == 0) continue;
        std::printf("%s (%d villages, %.0f people): %.0f m up, %.0f mm rain, %.1f C\n", people_label(s, sim.species(), p->id).c_str(),
                    n, p->population, height / n, rain / n, temp / n);
        for (int q = 0; q < kPractices; ++q) {
            float first = -1.0f;
            for (const Society::FirstUse &f : s.first_uses)
                if (f.people == p->id && f.practice == q && (first < 0.0f || f.years < first)) first = f.years;
            if (using_n[static_cast<size_t>(q)] == 0 && first < 0.0f) continue;
            std::printf("   %-28s %3d%% of villages%s", practice_name(q), 100 * using_n[static_cast<size_t>(q)] / n,
                        first >= 0.0f ? "" : "\n");
            if (first >= 0.0f) std::printf(", theirs since year %.0f\n", first);
        }
        if (p->sail_since >= 0.0) std::printf("   sails out of sight of land since year %.0f\n", p->sail_since);
    }
}

TEST_CASE("a teacher's lesson brings what a capability rests on (the callings' hook)") {
    GroupCulture c;
    CHECK(c.teach(kBronze, 7));
    CHECK(c.knows(kBronze));
    CHECK(c.knows(kCopperWork));           // bronze rests on copper working, which rests on pottery
    CHECK(c.knows(kPottery));
    CHECK(c.from[kPottery] == 7);
    CHECK(c.from[kBronze] == 7);
    CHECK(c.heard[kBronze] == 1.0f);
    GroupCulture d;
    CHECK(d.teach(kRoads, 3));
    CHECK(!d.knows(kWheel));               // a road for feet rests on nothing: one of its two routes needs no wheel
    CHECK(d.from[kRoads] == 3);
    CHECK_FALSE(d.teach(kRoads, 4));       // known already: not new
    CHECK(d.from[kRoads] == 3);
    GroupCulture e;
    CHECK(e.teach(kGranaries, 1));
    CHECK(e.known == culture::Known(1u << kGranaries));    // the first five rest on nothing
    CHECK_FALSE(e.teach(kPractices, 1));
}

// Loads SOCIETAS_LOAD (a save path) and says whether it loads, and why not (run with --no-skip).
TEST_CASE("load a save (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("SOCIETAS_LOAD");
    REQUIRE(path);
    std::vector<uint8_t> bytes;
    if (FILE *fp = std::fopen(path, "rb")) {
        uint8_t buf[1 << 16];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), fp)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
        std::fclose(fp);
    }
    Simulation sim;
    std::string error;
    const bool ok = sim.load(bytes.data(), bytes.size(), error);
    std::printf("%s: %zu bytes, %s %s\n", path, bytes.size(), ok ? "loads" : "refused:", error.c_str());
    CHECK(ok);
}

// Times SOCIETAS_YEARS (default 20) years from the save SOCIETAS_LOAD at the fastest speed (run with --no-skip).
TEST_CASE("years from a save, timed (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("SOCIETAS_LOAD");
    REQUIRE(path);
    std::vector<uint8_t> bytes;
    if (FILE *fp = std::fopen(path, "rb")) {
        uint8_t buf[1 << 16];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), fp)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
        std::fclose(fp);
    }
    Simulation sim;
    std::string error;
    REQUIRE(sim.load(bytes.data(), bytes.size(), error));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const char *y = std::getenv("SOCIETAS_YEARS");
    const double years = y && *y ? std::atof(y) : 20.0;
    const double t0 = sim.era_years();
    const auto start = std::chrono::steady_clock::now();
    while (sim.era_years() - t0 < years) {
        sim.step();
        if (sim.paused()) sim.apply(Command::set_paused(false));
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("%.0f years from %s: %.1f ms a year, %zu villages at the end\n", years, path, ms / years, sim.society().groups.size());
}
