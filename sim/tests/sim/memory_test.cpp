// A world that remembers (sprint 8): a flood that killed and that nobody
// answered becomes a story; the people who tell it move their villages on
// that flood ground above the flood line, leaving the old village site on
// the riverbank; the next flood finds their granaries dry. Nobody tells them
// to. Not enough cause, no story, no move, no trace.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/ruins.h"
#include "societas/sim/simulation.h"
#include "societas/util/half.h"

using namespace societas;

namespace {

// A made-up continent (level 6: cells about 110 km apart), temperate: wet
// uplands in the west feed rivers that cross a dry plain sloping down to the
// east, so the villages on those rivers live off their floods, and each
// river cell has a higher side.
struct Land {
    std::shared_ptr<const HexGrid> grid;
    std::vector<float> elev, temp, rain;
    Vec3 home = normalize(Vec3{0.3, 0.2, 0.93});
    Vec3 east, north;
    static constexpr double R = 6371.0;

    explicit Land(int level = 6) : grid(HexGrid::get(level)) {
        const int n = grid->cell_count();
        east = normalize(cross(Vec3{0.0, 0.0, 1.0}, home));
        north = cross(home, east);
        elev.assign(n, -3000.0f);
        temp.assign(n, 15.0f);
        rain.assign(n, 260.0f);
        for (int c = 0; c < n; ++c) {
            if (angle_between(grid->center(c), home) * R >= 1700.0) continue;
            const double x = dot(grid->center(c), east) * R;
            elev[c] = static_cast<float>(200.0 + 0.3 * (1700.0 - x));
            if (x < -200.0) rain[c] = 1400.0f;
        }
    }
    uint64_t seed = 7;
    void world(SocietyWorld &w) const {
        std::vector<uint16_t> th(temp.size()), rh(rain.size());
        for (size_t i = 0; i < temp.size(); ++i) {
            th[i] = float_to_half(temp[i]);
            rh[i] = float_to_half(rain[i]);
        }
        w.build(grid, elev, 0.0, R, seed, th, rh, home);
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
    g.way = Way::Farming;
    g.tamed = living::kFoodAndHerds;
    g.population = people;
    g.stores = people * stores_years;
    g.place = world.place_of(cell);
    g.well_seasons = 20;
    s.groups.push_back(g);
    return s.groups.back();
}

// The biggest river cell on the dry plain whose food is most of all its floodplain.
int flood_ground_cell(SocietyWorld &w) {
    const Drainage &d = w.drainage();
    int best = -1;
    for (const int32_t c : d.order) {
        if (!d.river(c) || d.lake[c]) continue;
        const LandYield &y = w.land(c);
        if (!y.settle || y.coast || y.floodplain <= 0.0 || y.floodplain < 0.6 * y.farm()) continue;
        if (best < 0 || d.basin_km2[c] > d.basin_km2[best]) best = c;
    }
    return best;
}

// A great rain over a river's basin: the river floods for a season or two.
void flood_rain(Society &s, SocietyWorld &w, int cell, double from_years, double rain_mm = 1500.0) {
    WeatherEvent e;
    e.id = s.next_event++;
    e.tool = WeatherTool::Rain;
    e.center = w.drainage().basin_dir(cell);
    e.radius_km = 400.0;
    e.start_years = from_years;
    e.end_years = from_years + 0.75;
    e.rain_mm = rain_mm;
    s.events.push_back(e);
}

// Runs season by season until a flood is over (or `seasons` pass). These
// villages keep no granaries: hungry years would otherwise teach them to (the
// culture model's granaries, culture_test.cpp), and stores kept against the
// lean years save the very lives these stories are about.
void run_through_flood(Society &s, SocietyWorld &w, Species &sp, int seasons = 60) {
    for (int i = 0; i < seasons; ++i) {
        for (Group &g : s.groups) g.culture.use[culture::kGranaries] = g.culture.need[culture::kGranaries] = 0.0f;
        advance_society(s, w, sp, s.season_end_years());
        for (const Problem &p : s.problems)
            if (p.kind == ProblemKind::Flood && p.stage == ProblemStage::Over) return;
    }
}

void run_seasons(Society &s, SocietyWorld &w, Species &sp, int seasons) {
    for (int i = 0; i < seasons; ++i) advance_society(s, w, sp, s.season_end_years());
}


const RecordEntry *find_title(const Society &s, const std::string &prefix) {
    for (const RecordEntry &e : s.record)
        if (e.title.rfind(prefix, 0) == 0) return &e;
    return nullptr;
}

const Mark *old_village(const Society &s) {
    for (const Mark &m : s.marks)
        if (m.kind == MarkKind::OldVillage) return &m;
    return nullptr;
}

struct Flooded {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    int cell = -1;
};

// A village on flood ground, as many as its land feeds (or `share` of it),
// then a flood nobody answers.
void flood_a_village(Flooded &f, double stores_years, double share = 1.0 / 1.1, double rain_mm = 1500.0) {
    f.l.world(f.w);
    f.cell = flood_ground_cell(f.w);
    REQUIRE(f.cell >= 0);
    // The village lies 1,500 km out, where the known land's edge once kept its
    // hungry from leaving. Planetwide they could go, and the flood these
    // stories are about would find no one: the land beyond is frozen here.
    for (int c = 0; c < f.l.grid->cell_count(); ++c)
        if (c != f.cell && angle_between(f.l.grid->center(c), f.l.home) * Land::R > people::kMaxKnownKm) f.l.temp[c] = -25.0f;
    f.l.world(f.w);
    REQUIRE(flood_ground_cell(f.w) == f.cell);
    f.sp = species_at(f.l);
    f.s = farming_society(f.w, f.sp);
    add_group(f.s, f.w, f.cell, f.w.land(f.cell).farm() * share, stores_years);
    flood_rain(f.s, f.w, f.cell, f.s.season_start_years, rain_mm);
    run_through_flood(f.s, f.w, f.sp);
}

bool on_flood_ground(SocietyWorld &w, int cell) { return w.land(cell).river && w.land(cell).floodplain > 0.0; }

const Mark *site_at(const Society &s, int cell) {
    for (const Mark &m : s.marks)
        if (m.kind == MarkKind::OldVillage && m.cell == cell) return &m;
    return nullptr;
}

const Myth *flood_myth(const Society &s) {
    for (const Myth &m : s.myths)
        if (m.kind == MythKind::Flood) return &m;
    return nullptr;
}

std::vector<int32_t> above(const Society &s) {
    std::vector<int32_t> ids;
    for (const Group &g : s.groups)
        if (g.above_flood()) ids.push_back(g.id);
    return ids;
}

}  // namespace

TEST_CASE("a deadly flood nobody answered is remembered: villages on its flood ground move above the flood line and leave their old sites") {
    Flooded f;
    flood_a_village(f, 0.8, 0.1, 5000.0);
    Society &s = f.s;
    SocietyWorld &w = f.w;
    // The story, named for its place, grown from the flood's entry.
    const Myth *m = flood_myth(s);
    REQUIRE(m != nullptr);
    CHECK(!m->blessed);
    CHECK(m->title.rfind("The year the river rose at ", 0) == 0);
    const RecordEntry *flood = s.entry(m->act_record);
    REQUIRE(flood != nullptr);
    CHECK(flood->kind == RecordKind::Problem);
    CHECK(flood->title.find("floods") != std::string::npos);
    const RecordEntry *story = s.entry(m->record);
    REQUIRE(story != nullptr);
    CHECK(story->cause_record == flood->id);
    // The move, told once and traced to the story.
    const RecordEntry *moved = find_title(s, "Above the flood line");
    REQUIRE(moved != nullptr);
    CHECK(moved->cause_record == m->record);
    CHECK(moved->cause.find("died of hunger") != std::string::npos);
    // The villages the flood reached, of the people who tell it, on its flood ground, moved; no other did.
    // Each stays in its district and builds toward its higher side.
    const Problem *p = nullptr;
    for (const Problem &q : s.problems)
        if (q.record == flood->id) p = &q;
    REQUIRE(p != nullptr);
    REQUIRE(!above(s).empty());
    for (const Group &g : s.groups) {
        const bool reached = std::find(p->groups.begin(), p->groups.end(), g.id) != p->groups.end();
        const bool covered = g.people == m->people && on_flood_ground(w, g.cell) &&
                             w.distance_km(m->place, w.grid().center(g.cell)) <= m->radius_km;
        if (g.founded_years <= m->years) CHECK(g.above_flood() == (reached && covered));
        if (!g.above_flood()) continue;
        CHECK(covered);
        CHECK(g.flood_myth == m->id);
        REQUIRE(g.uphill >= 0);
        CHECK(w.elevation()[g.uphill] > w.elevation()[g.cell]);
        // Its old site on the riverbank, toward the village above, with its clue.
        const Mark *site = site_at(s, g.cell);
        if (g.founded_years > m->years) {
            CHECK(site == nullptr);  // founded since: above the flood line from the start, no old village
            continue;
        }
        REQUIRE(site != nullptr);
        CHECK(site->toward == g.uphill);
        CHECK(site->group == g.id);
        CHECK(site->record == moved->id);
        CHECK(site->myth == m->id);
        CHECK(site->clue.find("old village") != std::string::npos);
        CHECK(site->clue.find("died of hunger") != std::string::npos);
        CHECK(site->clue.find(m->title) != std::string::npos);
    }
    // Nobody is told anything, and nobody knows of anyone who did anything.
    std::vector<std::string> texts{m->title, m->story, m->effect, moved->title, moved->text, moved->cause, moved->effect, moved->next};
    for (const Mark &mk : s.marks) texts.push_back(mk.clue);
    for (const std::string &t : texts)
        for (const char *w2 : {"you", "You", "god", "God", "pray", "player"}) CHECK_MESSAGE(t.find(w2) == std::string::npos, t);
}

TEST_CASE("an old village site is a ruin of the flood: it keeps what the village was, its record and a clue") {
    Flooded f;
    flood_a_village(f, 0.8, 0.1, 5000.0);
    const Society &s = f.s;
    const Mark *site = old_village(s);
    REQUIRE(site != nullptr);
    const RecordEntry *moved = find_title(s, "Above the flood line");
    REQUIRE(moved != nullptr);
    CHECK(site->cause == RuinCause::Flood);
    CHECK(!site->burned);
    CHECK(site->record == moved->id);
    CHECK(!site->clue.empty());
    CHECK((site->material >= 0 && site->material <= 3));
    CHECK(site->homes >= 1);
    const Group *village = s.group(site->group);
    REQUIRE(village != nullptr);
    INFO("the village farms: " << (village->way == Way::Farming) << ", works " << site->works);
    CHECK(((site->works & ruins::kFields) != 0u) == (village->way == Way::Farming));  // farmers on the flood ground keep their fields
    CHECK(site->myth >= 0);
    // Every mark has the entry that tells it and a clue.
    for (const Mark &m : s.marks) {
        CHECK(m.record >= 0);
        CHECK(!m.clue.empty());
    }
    // A village that was there before its people moved is not a later layer on its own old site.
    CHECK(site->later_years < 0.0);
    // The old site outlasts the 40 years the burned and abandoned places used to show.
    Flooded g;
    flood_a_village(g, 0.8, 0.1, 5000.0);
    run_seasons(g.s, g.w, g.sp, 4 * 60);
    CHECK(old_village(g.s) != nullptr);
}

TEST_CASE("not enough cause, no memory: a flood that kills only a few leaves no story, no move and no trace") {
    Flooded f;
    flood_a_village(f, 0.5, 0.002, 5000.0);  // a hamlet: a flood it meets with too few deaths for a story
    const Society &s = f.s;
    bool flooded = false;
    double deaths = 0.0;
    for (const Problem &p : s.problems)
        if (p.kind == ProblemKind::Flood) {
            flooded = true;
            deaths = std::max(deaths, p.deaths);
        }
    CHECK(flooded);  // the river did flood, and a few died
    CHECK(deaths < myths::kFloodDeaths);
    CHECK(flood_myth(s) == nullptr);
    CHECK(above(s).empty());
    CHECK(old_village(s) == nullptr);
    CHECK(find_title(s, "Above the flood line") == nullptr);
}

TEST_CASE("the next flood finds the granaries above the flood line dry, and the record says why") {
    Flooded f;
    flood_a_village(f, 0.8, 0.1, 5000.0);
    REQUIRE(!above(f.s).empty());
    const int32_t id = above(f.s).front();
    run_seasons(f.s, f.w, f.sp, 4 * 15);  // past the years in which the old flood's story would go on
    // Years later, the same flood with and without the memory.
    auto told_dry = [](const Society &s) {
        for (const RecordEntry &e : s.record)
            if (e.kind == RecordKind::Problem && e.effect.find("stayed dry") != std::string::npos) return &e;
        return static_cast<const RecordEntry *>(nullptr);
    };
    auto second = [&](bool remembered) {
        Society s = f.s;
        if (!remembered) {
            // Had they not remembered: no story, and every village where it was.
            s.myths.clear();
            for (Group &g : s.groups) {
                g.above_flood_years = -1.0;
                g.uphill = g.flood_myth = -1;
            }
        }
        Group *g = nullptr;
        for (Group &gg : s.groups)
            if (gg.id == id) g = &gg;
        REQUIRE(g != nullptr);
        g->stores = g->population * 0.8;
        flood_rain(s, f.w, g->cell, s.season_start_years);
        double low = 1e18;
        for (int i = 0; i < 8; ++i) {
            advance_society(s, f.w, f.sp, s.season_end_years());
            if (const Group *now = s.group(id)) low = std::min(low, now->stores / std::max(1.0, now->population));
        }
        // Until the flood's story is told to its end.
        for (int i = 0; i < 200 && !told_dry(s); ++i) advance_society(s, f.w, f.sp, s.season_end_years());
        return std::make_pair(s, low);
    };
    const auto kept = second(true);
    const auto soaked = second(false);
    MESSAGE("lowest stores in the flood (years of food): " << kept.second << " above the flood line, " << soaked.second
                                                           << " on the flood ground");
    CHECK(kept.second > soaked.second * 1.05);
    const RecordEntry *told = told_dry(kept.first);
    REQUIRE(told != nullptr);
    CHECK(told->effect.find("stood above the flood line") != std::string::npos);
    CHECK(told->effect.find("since year") != std::string::npos);
}

TEST_CASE("the memory, the village above the flood line and the old site are saved and replay the same") {
    Flooded f;
    flood_a_village(f, 0.8, 0.1, 5000.0);
    REQUIRE(old_village(f.s) != nullptr);
    ByteWriter wr;
    f.s.save(wr);
    Society loaded;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(loaded.load(rd, f.w.grid().cell_count()));
    ByteWriter again;
    loaded.save(again);
    CHECK(again.bytes() == wr.bytes());
    REQUIRE(old_village(loaded) != nullptr);
    CHECK(old_village(loaded)->clue == old_village(f.s)->clue);
    CHECK(above(loaded) == above(f.s));
    // The same commands give the same history.
    Flooded g;
    flood_a_village(g, 0.8, 0.1, 5000.0);
    ByteWriter wg;
    g.s.save(wg);
    CHECK(wg.bytes() == wr.bytes());
    // The loaded copy continues exactly, past the forty years burned and abandoned places last.
    run_seasons(f.s, f.w, f.sp, 4 * 60);
    run_seasons(loaded, f.w, f.sp, 4 * 60);
    ByteWriter a, b;
    f.s.save(a);
    loaded.save(b);
    CHECK(a.bytes() == b.bytes());
    CHECK(old_village(f.s) != nullptr);
}

TEST_CASE("the record keeps what an old village site traces back to") {
    Flooded f;
    flood_a_village(f, 0.8, 0.1, 5000.0);
    const Mark *site = old_village(f.s);
    REQUIRE(site != nullptr);
    const int32_t moved = site->record;
    // Fill the record far past what it keeps.
    for (int i = 0; i < static_cast<int>(society::kMaxRecord) * 2; ++i) {
        RecordEntry e;
        e.years = f.s.season_start_years;
        e.kind = RecordKind::Mana;
        e.title = "filler";
        f.s.add(e);
    }
    CHECK(f.s.record.size() <= society::kMaxRecord);
    const RecordEntry *e = f.s.entry(moved);
    REQUIRE(e != nullptr);
    const RecordEntry *story = f.s.entry(e->cause_record);
    REQUIRE(story != nullptr);
    CHECK(story->kind == RecordKind::Myth);
    CHECK(f.s.entry(story->cause_record) != nullptr);  // the flood itself
}



namespace {

// The default world (seed 1) from the commit, as Sprint 7's scripted hour
// plays it: the first harvest's rain, then time at the top speed; until
// `answer_until` years, every warning answered through the weather and,
// once mana allows and peoples have parted, a river moved (the move that
// takes the most food from a village whose land then feeds fewer than live
// there); after that, only watching. Prints the chain: floods, their
// stories, villages above the flood line, old village sites, and later
// floods with dry granaries. With `save_at` > 0, writes a save at that year
// to `save_path`.
struct WalkRoute {
    double answer_until = 0.0;
    int32_t move_at_save = -1;  // the cell to move a river toward right after the save (the walkthrough's act)
    double late_save_at = -1.0;  // a second save, later (the benchmark's late game, with old village sites)
    std::string late_save_path;
    double years = 1500.0;
    double save_at = -1.0;
    std::string save_path;
    const char *tag = "route";
};

void remembers_route(const WalkRoute &r) {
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
    const double emerged = sim.species().emerged_years;
    const char *tag = r.tag;
    bool moved = false, saved = false;
    size_t marks_seen = 0;
    std::set<int32_t> seen, closed;
    while (sim.time_years() - t0 < r.years) {
        sim.step();
        const Society &s = sim.society();
        const bool answering = sim.time_years() - t0 < r.answer_until;
        if (answering && !moved && s.mana >= rivers::kCost && s.peoples.size() >= 2) {
            int best_t = -1;
            double best_loss = 0.0;
            for (const Group &g : s.groups) {
                if (g.way != Way::Farming) continue;
                for (const int t : sim.society_world().rings(g.cell, 2)) {
                    const RiverPlan p = sim.plan_river(sim.grid().center(t));
                    if (!p.valid) continue;
                    for (const auto &fx : p.effects)
                        if (fx.after < fx.people && fx.before - fx.after > best_loss) {
                            best_loss = fx.before - fx.after;
                            best_t = t;
                        }
                }
            }
            if (best_t >= 0) {
                const Vec3 at = sim.grid().center(best_t);
                sim.apply(Command::move_river(at));
                moved = true;
                std::printf("%s y%.2f MOVED a river at cell %d (%.6f, %.6f, %.6f)\n", tag, sim.time_years() - emerged, best_t, at.x,
                            at.y, at.z);
            }
        }
        if (r.save_at > 0.0 && !saved && sim.time_years() - t0 >= r.save_at) {
            saved = true;
            // Saved paused, so the game opens it where it is (time stopped) and the player acts first.
            sim.apply(Command::set_paused(true));
            const std::vector<uint8_t> bytes = sim.save();
            sim.apply(Command::set_paused(false));
            if (FILE *fp = std::fopen(r.save_path.c_str(), "wb")) {
                std::fwrite(bytes.data(), 1, bytes.size(), fp);
                std::fclose(fp);
                std::printf("%s y%.2f SAVED %s (%zu bytes)\n", tag, sim.time_years() - emerged, r.save_path.c_str(), bytes.size());
            }
            if (r.move_at_save >= 0) {
                const Vec3 at = sim.grid().center(r.move_at_save);
                const RiverPlan p = sim.plan_river(at);
                sim.apply(Command::move_river(at));
                moved = true;
                std::printf("%s y%.2f MOVED a river at cell %d (%.6f, %.6f, %.6f): %s\n", tag, sim.time_years() - emerged,
                            r.move_at_save, at.x, at.y, at.z, p.summary.c_str());
            }
        }
        if (r.late_save_at > 0.0 && sim.time_years() - t0 >= r.late_save_at && !r.late_save_path.empty()) {
            sim.apply(Command::set_paused(true));
            const std::vector<uint8_t> bytes = sim.save();
            sim.apply(Command::set_paused(false));
            if (FILE *fp = std::fopen(r.late_save_path.c_str(), "wb")) {
                std::fwrite(bytes.data(), 1, bytes.size(), fp);
                std::fclose(fp);
                std::printf("%s y%.2f SAVED %s (%zu bytes)\n", tag, sim.time_years() - emerged, r.late_save_path.c_str(), bytes.size());
            }
            break;
        }
        for (const RecordEntry &e : s.record) {
            const bool flood = e.kind == RecordKind::Problem && e.title.find("floods") != std::string::npos;
            if (flood) {
                if (e.open || !closed.insert(e.id).second) continue;
            } else if (!seen.insert(e.id).second) {
                continue;
            }
            if (e.kind == RecordKind::Myth || e.kind == RecordKind::River || e.title.rfind("Above the flood line", 0) == 0 ||
                e.title.rfind("Kept away", 0) == 0 || flood)
                std::printf("%s y%7.2f [%d<-%d] %s | %s | %s\n", tag, e.years - emerged, e.id, e.cause_record, e.title.c_str(),
                            e.cause.c_str(), e.effect.c_str());
        }
        if (s.marks.size() != marks_seen) {
            marks_seen = s.marks.size();
            for (const Mark &m : s.marks)
                if (m.kind == MarkKind::OldVillage && m.years > sim.era_years() - 1.0)
                    std::printf("%s y%.2f OLD VILLAGE cell %d toward %d: %s\n", tag, sim.time_years() - emerged, m.cell, m.toward,
                                m.clue.c_str());
        }
        if (!sim.paused()) continue;
        // Answering: each warning through the weather, as sprint 7's scripted hour does.
        if (answering) {
            const Interrupt &it = s.interrupt;
            if (it.kind == kInterruptRaidWarning && s.mana >= tool_rules(WeatherTool::Rain).cost) {
                sim.apply(Command::rain(it.place));
            } else if (it.kind != kInterruptRaidWarning) {
                for (const Problem &p : s.problems)
                    if (p.id == it.problem && (p.stage == ProblemStage::Warning || p.stage == ProblemStage::Crisis)) {
                        const WeatherTool tool = p.kind == ProblemKind::Flood || p.kind == ProblemKind::Cold ? WeatherTool::ClearSkies
                                                                                                         : WeatherTool::Rain;
                        if (s.mana >= tool_rules(tool).cost)
                            sim.apply(tool == WeatherTool::Rain ? Command::rain(p.target) : Command::clear_skies(p.target));
                        break;
                    }
            }
        }
        sim.apply(Command::set_speed(society::kLastSpeedIndex));
        sim.apply(Command::set_paused(false));
    }
    const Society &s = sim.society();
    int above = 0, from_start = 0, sites = 0;
    for (const Group &g : s.groups) {
        above += g.above_flood();
        from_start += g.above_flood() && std::fabs(g.founded_years - g.above_flood_years) < 1e-6;
    }
    for (const Mark &m : s.marks) sites += m.kind == MarkKind::OldVillage;
    std::printf("%s: after %.0f years, %zu stories (%d of floods), %d villages above the flood line (%d built there from the start), "
                "%d old village sites, %.0f people\n",
                tag, r.years, s.myths.size(),
                static_cast<int>(std::count_if(s.myths.begin(), s.myths.end(), [](const Myth &m) { return m.kind == MythKind::Flood; })),
                above, from_start, sites, s.population());
}

}  // namespace

// The walkthrough's starting save (tools/world-remembers.ps1 runs this): the
// default world at year 350, as sprint 7's scripted hour plays it, just
// before the river is moved. Written to build/world_remembers_y350.societas.
TEST_CASE("the world remembers: write the walkthrough's starting save (tool)" * doctest::skip()) {
    WalkRoute r;
    r.answer_until = 350.0;
    r.save_at = 350.0;
    r.save_path = "build/world_remembers_y350.societas";
    r.years = 350.0;
    r.tag = "save";
    remembers_route(r);
}

// The benchmark's late game (tools/benchmark.ps1 -Part2Save): the walkthrough played on to year 620,
// with its old village sites. Written to build/world_remembers_y620.societas.
TEST_CASE("the world remembers: write the late save (tool)" * doctest::skip()) {
    WalkRoute r;
    r.answer_until = 350.0;
    r.save_at = 350.0;
    r.save_path = "build/world_remembers_y350.societas";
    r.move_at_save = 71239;
    r.late_save_at = 620.0;
    r.late_save_path = "build/world_remembers_y620.societas";
    r.years = 700.0;
    r.tag = "late";
    remembers_route(r);
}

TEST_CASE("the world remembers: the walkthrough from its save (diagnostic)" * doctest::skip()) {
    WalkRoute r;
    r.answer_until = 350.0;
    r.save_at = 350.0;
    r.save_path = "build/world_remembers_y350.societas";
    r.move_at_save = 71239;
    r.years = 1100.0;
    r.tag = "walkthrough";
    remembers_route(r);
}

TEST_CASE("the world remembers on the default world (diagnostic)" * doctest::skip()) {
    WalkRoute answering;
    answering.answer_until = 1500.0;
    answering.tag = "answering";
    remembers_route(answering);
    WalkRoute watching;
    watching.tag = "watching";
    remembers_route(watching);
}

TEST_CASE("the walkthrough's history doesn't depend on the speed it is watched at (diagnostic)" * doctest::skip()) {
    // Needs the save the walkthrough diagnostic writes.
    FILE *fp = std::fopen("build/world_remembers_y350.societas", "rb");
    REQUIRE(fp != nullptr);
    std::vector<uint8_t> bytes;
    uint8_t buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, fp)) > 0) bytes.insert(bytes.end(), buf, buf + n);
    std::fclose(fp);
    auto play = [&](int speed, int second_speed) {
        Simulation sim;
        std::string error;
        REQUIRE(sim.load(bytes.data(), bytes.size(), error));
        sim.apply(Command::move_river(sim.grid().center(71239)));
        sim.apply(Command::set_speed(speed));
        sim.apply(Command::set_paused(false));
        const double t0 = sim.time_years();
        while (sim.time_years() - t0 < 120.0) {
            if (sim.paused()) sim.apply(Command::set_paused(false));
            if (sim.time_years() - t0 > 40.0) sim.apply(Command::set_speed(second_speed));
            sim.step();
        }
        // To the same season.
        const double end = sim.society().season_start_years;
        ByteWriter w;
        sim.society().save(w);
        return std::make_pair(end, w.bytes());
    };
    const auto a = play(society::kLastSpeedIndex, society::kLastSpeedIndex);
    const auto b = play(2, society::kLastSpeedIndex);
    MESSAGE("seasons end at " << a.first << " and " << b.first);
    CHECK(a.first == b.first);
    CHECK(a.second == b.second);
}

TEST_CASE("the opening remembers a moved river's flood, villages rise above the flood line, and the next floods find them ready") {
    // Sprint 7's scripted hour to year 350 (every warning answered through the weather),
    // then the walkthrough's act: the river moved through the open land 190 km north-east
    // of the homeland. Then only watching.
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    cfg.circulation = Climate::kLatitudeBands;  // pinned to a history on the first circulation
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    // Without great storms: this follows one history to a flood that finds granaries dry. With them the history
    // parts early and no village that tells a flood story is flooded again (checked to year 1300). What storms do
    // is tested in storm_lore_test.cpp.
    auto no_storms = [&] { const_cast<SocietyWorld &>(sim.society_world()).set_storms(nullptr); };
    no_storms();
    // Give the opening's groups enough history to test remembered flood ground.
    Society &opening = const_cast<Society &>(sim.society());
    for (Group &g : opening.groups) g.well_seasons = 20;
    sim.apply(Command::rain(sim.species().plain));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double t0 = sim.time_years();
    auto run_to = [&](double years, bool answer) {
        while (sim.time_years() - t0 < years) {
            sim.step();
            if (!sim.paused()) continue;
            const Society &s = sim.society();
            const Interrupt &it = s.interrupt;
            if (answer && it.kind == kInterruptRaidWarning && s.mana >= tool_rules(WeatherTool::Rain).cost) {
                sim.apply(Command::rain(it.place));
            } else if (answer && it.kind != kInterruptRaidWarning) {
                for (const Problem &p : s.problems)
                    if (p.id == it.problem && (p.stage == ProblemStage::Warning || p.stage == ProblemStage::Crisis)) {
                        const WeatherTool tool = p.kind == ProblemKind::Flood || p.kind == ProblemKind::Cold ? WeatherTool::ClearSkies
                                                                                                         : WeatherTool::Rain;
                        if (s.mana >= tool_rules(tool).cost)
                            sim.apply(tool == WeatherTool::Rain ? Command::rain(p.target) : Command::clear_skies(p.target));
                        break;
                    }
            }
            sim.apply(Command::set_speed(society::kLastSpeedIndex));
            sim.apply(Command::set_paused(false));
        }
    };
    run_to(350.0, true);
    const Society &s = sim.society();
    // Sprint 12: with food by biome another flood may already be a story by
    // year 350 (the history changed); the story traced to the move must be a new one.
    std::vector<int32_t> told_before;
    for (const Myth &m : s.myths)
        if (m.kind == MythKind::Flood) told_before.push_back(m.id);
    // Any old village site already standing belongs to one of those earlier stories.
    int sites_before = 0;
    for (const Mark &m : s.marks) {
        if (m.kind != MarkKind::OldVillage) continue;
        ++sites_before;
        bool earlier = false;
        for (const Myth &my : s.myths) earlier = earlier || (my.id == m.myth && std::find(told_before.begin(), told_before.end(), my.id) != told_before.end());
        CHECK(earlier);
    }
    MESSAGE(told_before.size() << " flood stories and " << sites_before << " old sites before the move");
    REQUIRE(s.mana >= rivers::kCost);
    // The river tool's offer nearest a point 190 km north-east of the homeland that waters land people could use.
    const Vec3 home = normalize(sim.species().plain);
    const Vec3 north = normalize(Vec3{0.0, 0.0, 1.0} - home * home.z), east = normalize(cross(north, home));
    const Vec3 aim = normalize(home + (north + east) * (190.0 / std::sqrt(2.0) / sim.params().radius_km));
    std::vector<std::pair<double, int>> near;
    for (int c = 0; c < sim.grid().cell_count(); ++c) {
        const double km = angle_between(sim.grid().center(c), aim) * sim.params().radius_km;
        if (km < 400.0) near.push_back({km, c});
    }
    std::sort(near.begin(), near.end());
    int pointed = -1;
    for (const auto &[km, c] : near) {
        const RiverPlan plan = sim.plan_river(sim.grid().center(c));
        if (plan.valid && plan.watered > plan.dried) {
            pointed = c;
            break;
        }
    }
    REQUIRE(pointed >= 0);
    MESSAGE("river moved to cell " << pointed);
    sim.apply(Command::move_river(sim.grid().center(pointed)));
    no_storms();  // (the new course builds the world again)
    REQUIRE(s.river_moves.size() == 1);
    const int32_t moved = s.river_moves.back().record;
    // Sprint 11: with goods and trade the deadly flood comes later (year 446, not before 430). Knowledge
    // travels: villages that learned granaries and canals hold out longer; the flood traced to the move
    // still kills, and is over by about year 550.
    run_to(580.0, false);
    // The flood on the river's new course, traced to the move; the story it became; the villages that rose.
    // (Sprint 11: other floods may become stories first; this is the one traced to the move.)
    const Myth *story = nullptr;
    for (const Myth &m : s.myths)
        if (m.kind == MythKind::Flood && !story)
            for (const RecordEntry &e : s.record)
                if (e.id == m.act_record && e.cause_record == moved) story = &m;
    REQUIRE(story != nullptr);
    CHECK(std::find(told_before.begin(), told_before.end(), story->id) == told_before.end());
    const RecordEntry *flood = nullptr;
    for (const RecordEntry &e : s.record)
        if (e.id == story->act_record) flood = &e;
    REQUIRE(flood != nullptr);
    // Copied: INFO is evaluated lazily, and the record and myths grow below.
    const std::string told = "the story: " + story->title + " (year " + std::to_string(story->years) + "), from: " +
                             flood->title + " | " + flood->cause;
    INFO(told);
    CHECK(flood->cause_record == moved);  // its "because of" (the cause's words follow whichever villages are hit each season)
    // The villages that rose above the flood line, for the flood stories told (sprint 11: in this
    // history the traced story's hardest-hit village stands on a coast, not on flood ground, so by
    // sprint 8's rule nobody moves for that one; other floods' stories move villages).
    auto flood_sites = [&]() {
        size_t n = 0;
        for (const Mark &m : s.marks) {
            if (m.kind != MarkKind::OldVillage) continue;
            bool flood_story = false;
            for (const Myth &my : s.myths) flood_story = flood_story || (my.id == m.myth && my.kind == MythKind::Flood);
            n += flood_story ? 1 : 0;
        }
        return n;
    };
    const size_t sites = flood_sites();
    // River crossings: a river now costs days to cross, so the opening's trade and history differ again,
    // and a village that rose may have died out by year 580. Each that lives stands above the flood line.
    size_t living = 0;
    for (const Mark &m : s.marks) {
        if (m.kind != MarkKind::OldVillage) continue;
        const Group *g = s.group(m.group);
        if (!g) continue;
        ++living;
        CHECK(g->cell == m.cell);
        CHECK(g->above_flood());
    }
    REQUIRE(sites > 0);
    REQUIRE(living > 0);
    // Generations later: the old sites are still there, the villages still above the flood line,
    // and floods since have found their granaries dry. (With rivers as trade routes, granaries
    // above the flood line keep food dry from about year 620, and the first flood the record tells
    // of comes by about year 720; with the planet's animals counted, by about year 820.)
    auto told_dry = [&]() {
        for (const RecordEntry &e : s.record)
            if (e.kind == RecordKind::Problem && e.effect.find("stayed dry") != std::string::npos) return true;
        return false;
    };
    run_to(680.0, false);
    for (double years = 700.0; years <= 860.0 && !told_dry(); years += 20.0) run_to(years, false);
    const size_t still = flood_sites();
    INFO("sites then " << sites << ", now " << still);
    CHECK(still >= sites);  // more may come from later floods
    CHECK(told_dry());
}
