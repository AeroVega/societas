// Ruins That Remain: how a place the simulation ended is kept and how it
// wears (sim/ruins.h). The ageing rule is pure; every ruin is a mark with the
// record entry that tells its ending and a clue; storage is capped.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "doctest/doctest.h"
#include "../../bindings/atlas_ruin_key.h"
#include "societas/sim/ruins.h"
#include "societas/sim/settlements.h"
#include "societas/sim/simulation.h"
#include "made_up_land.h"

using namespace societas;

namespace {

constexpr int kDaub = 0, kTimber = 1, kMudbrick = 2, kStone = 3;

// The wear of a ruin at each year, 0 to `to`.
ruins::StageAt at(double years, int material, double reclaim) { return ruins::ruin_stage(years, material, reclaim); }

// Hungry raiders beside a full neighbour, 330 km away (the sprint 7 raid).
struct Raid {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    int a = -1, b = -1;
    Raid() {
        l.world(w);
        sp = species_at(l);
        s = farming_society(w, sp);
        a = l.at(0.0, 0.0);
        b = l.at(330.0, 0.0);
        add_people(s, w.grid().center(b), "Kesh");
        add_group(s, w, a, 6.0 * w.land(a).farm() / people::kFarmLabour, 0.0, 0);
        add_group(s, w, b, 400.0, 1.5, 1);
        for (int season = 0; season < 16 && s.marks.empty(); ++season) advance_society(s, w, sp, s.season_end_years());
    }
};

bool adjacent(const HexGrid &g, int a, int b) {
    for (int e = g.neighbor_begin(a); e < g.neighbor_end(a); ++e)
        if (g.neighbor(e) == b) return true;
    return false;
}

// Two peoples that share land, one pressed into a war (sprint 9).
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

struct War {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    War() {
        l.world(w);
        sp = species_at(l);
        s = farming_society(w, sp);
        const int a = l.at(0.0, 0.0), b = two_away(l, a);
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
};

std::vector<uint8_t> saved(const Society &s) {
    ByteWriter w;
    s.save(w);
    return w.bytes();
}

Mark sample(int cause_years, ruins::Works works = ruins::kFields) {
    Mark m;
    m.cell = 3;
    m.years = cause_years;
    m.kind = MarkKind::Abandoned;
    m.people = 0;
    m.record = 5;
    m.clue = "A village, left.";
    m.material = kTimber;
    m.reclaim = 0.5f;
    m.works = works;
    return m;
}

}  // namespace

TEST_CASE("a ruin's stage only advances with the years, in every material and on every land") {
    for (int material : {kDaub, kTimber, kMudbrick, kStone})
        for (double reclaim : {0.0, 0.25, 0.5, 0.75, 1.0}) {
            int last = 0;
            float last_t = 0.0f;
            bool gone = false;
            for (double years = 0.0; years <= 12000.0; years += 0.5) {
                const ruins::StageAt st = at(years, material, reclaim);
                REQUIRE(static_cast<int>(st.stage) >= last);
                REQUIRE((st.t >= 0.0f && st.t <= 1.0f));
                if (static_cast<int>(st.stage) == last) REQUIRE(st.t >= last_t - 1e-6f);
                REQUIRE((!gone || st.gone));  // nothing comes back
                last = static_cast<int>(st.stage);
                last_t = st.t;
                gone = st.gone;
            }
            CHECK(gone);  // every ruin ends in nothing, given time
            CHECK(at(0.0, material, reclaim).stage == ruins::kFresh);
        }
    // A negative age is a ruin that has not happened yet: fresh.
    CHECK(at(-5.0, kStone, 0.5).stage == ruins::kFresh);
}

TEST_CASE("timber rots first, stone lasts, mud brick slumps in the wet and keeps in the dry") {
    for (double reclaim : {0.0, 0.5, 1.0})
        for (int s = ruins::kWeathered; s <= ruins::kTrace; ++s) {
            const auto stage = static_cast<ruins::Stage>(s);
            INFO("reclaim " << reclaim << ", stage " << s);
            CHECK(ruins::stage_starts(kTimber, reclaim, stage) <= ruins::stage_starts(kDaub, reclaim, stage));
            CHECK(ruins::stage_starts(kDaub, reclaim, stage) < ruins::stage_starts(kStone, reclaim, stage));
        }
    // The wetter, warmer land takes every material back sooner.
    for (int material : {kDaub, kTimber, kMudbrick, kStone})
        for (int s = ruins::kWeathered; s <= ruins::kTrace; ++s) {
            const auto stage = static_cast<ruins::Stage>(s);
            double last = 1e18;
            for (double reclaim : {0.0, 0.25, 0.5, 0.75, 1.0}) {
                const double start = ruins::stage_starts(material, reclaim, stage);
                CHECK(start < last);
                last = start;
            }
        }
    // Mud brick: among the first to go when wet, and out-lasts timber by centuries when dry.
    CHECK(ruins::stage_starts(kMudbrick, 1.0, ruins::kOvergrown) < ruins::stage_starts(kStone, 1.0, ruins::kOvergrown));
    CHECK(ruins::stage_starts(kMudbrick, 0.0, ruins::kOvergrown) > 4.0 * ruins::stage_starts(kTimber, 0.0, ruins::kOvergrown));
    CHECK(ruins::stage_starts(kMudbrick, 0.0, ruins::kOvergrown) / ruins::stage_starts(kMudbrick, 1.0, ruins::kOvergrown) >
          ruins::stage_starts(kStone, 0.0, ruins::kOvergrown) / ruins::stage_starts(kStone, 1.0, ruins::kOvergrown));
    // Works outlast the houses of any material on the same land.
    for (double reclaim : {0.0, 0.5, 1.0})
        for (int s = ruins::kWeathered; s <= ruins::kTrace; ++s)
            for (int material : {kDaub, kTimber, kMudbrick, kStone})
                CHECK(ruins::works_stage_starts(reclaim, static_cast<ruins::Stage>(s)) >
                      ruins::stage_starts(material, reclaim, static_cast<ruins::Stage>(s)));
}

TEST_CASE("the worked examples: timber in a wet forest, stone in a dry basin") {
    const double forest = ruins::reclaim_of(1400.0, 18.0), basin = ruins::reclaim_of(150.0, 22.0);
    const double cold_low = ruins::reclaim_of(250.0, -8.0);
    CHECK(forest > 0.8);
    CHECK(basin == doctest::Approx(0.0));
    CHECK(cold_low < 0.1);
    CHECK(ruins::reclaim_of(1400.0, 3.0) < forest);  // cold forest is slower
    // Timber in a wet forest: overgrown within about 30 years, a mound in about 100.
    CHECK(at(30.0, kTimber, forest).stage >= ruins::kOvergrown);
    CHECK(at(10.0, kTimber, forest).stage < ruins::kOvergrown);
    CHECK(at(100.0, kTimber, forest).stage >= ruins::kMound);
    CHECK(at(80.0, kTimber, forest).stage < ruins::kMound);
    // Stone in a dry basin keeps its walls for centuries.
    CHECK(at(300.0, kStone, basin).stage == ruins::kWeathered);
    CHECK(at(1000.0, kStone, basin).stage < ruins::kMound);
    // Mud brick: wet slumps, dry keeps.
    CHECK(at(100.0, kMudbrick, forest).stage >= ruins::kOvergrown);
    CHECK(at(300.0, kMudbrick, basin).stage == ruins::kWeathered);
    // The rule is pure.
    for (int m = 0; m < 4; ++m) {
        const auto a = at(123.4, m, 0.37), b = at(123.4, m, 0.37);
        CHECK(a.stage == b.stage);
        CHECK(a.t == b.t);
    }
}

TEST_CASE("a ruin is gone when its houses and its works are gone") {
    Mark m = sample(0, static_cast<ruins::Works>(0));
    m.material = kTimber;
    m.reclaim = 1.0f;
    CHECK(!ruins::ruin_gone(m, 100.0));
    CHECK(ruins::ruin_gone(m, 2000.0));
    m.works = ruins::kRoad | ruins::kCanal;
    CHECK(!ruins::ruin_gone(m, 2000.0));  // the road bed and canal bed are still there
    CHECK(ruins::ruin_gone(m, 20000.0));
    // What is left is told in words that change with the wear.
    m.burned = true;
    const std::string fresh = ruins::ruin_left(m, 1.0), old = ruins::ruin_left(m, 400.0);
    CHECK(!fresh.empty());
    CHECK(fresh != old);
    CHECK(fresh.find("road bed") != std::string::npos);
    CHECK(fresh.find("Scorched timber") == 0);
}

TEST_CASE("homes follow the settlement's level and size as the map draws them") {
    CHECK(ruins::homes_for(0, 120.0, true) == 1);
    CHECK(ruins::homes_for(1, 200.0, false) == 4);
    CHECK(ruins::homes_for(2, 400.0, false) == 7);
    CHECK(ruins::homes_for(3, 950.0, false) == 11);
    CHECK(ruins::homes_for(1, 6000.0, false) > ruins::homes_for(1, 950.0, false));
}

TEST_CASE("a raid that burns a place leaves one ruin with the record that tells it and a clue") {
    Raid r;
    REQUIRE(!r.s.marks.empty());
    REQUIRE(r.s.contacts.size() == 1);
    CHECK(r.s.marks.size() == 1);  // the burning and the leaving are one mark, never a pair
    const Mark &m = r.s.marks.front();
    CHECK(m.kind == MarkKind::Burned);  // they stayed: a scorched place their people still live in
    CHECK(m.cause == RuinCause::Raid);
    CHECK(m.burned);
    CHECK(m.people == 1);
    CHECK(m.cell == r.b);
    CHECK(m.record == r.s.contacts[0].raid_record);
    const RecordEntry *e = r.s.entry(m.record);
    REQUIRE(e != nullptr);
    CHECK(e->kind == RecordKind::Raid);
    CHECK(!m.clue.empty());
    CHECK(m.clue.find("raided in year") != std::string::npos);
    CHECK((m.material >= 0 && m.material <= 3));
    CHECK((m.reclaim >= 0.0f && m.reclaim <= 1.0f));
    CHECK(m.homes >= 1);
    CHECK((m.level >= 0 && m.level <= 3));
    CHECK((m.works & ruins::kFields) != 0u);  // they farmed
    CHECK(m.later_years < 0.0);
    // A ruin is evidence only: the raided village is still there, as the raid left it.
    bool lives = false;
    for (const Group &g : r.s.groups) lives = lives || (g.people == 1 && g.cell == r.b);
    CHECK(lives);
}

TEST_CASE("the same raid makes the same ruin, and it is saved and reopened as it was") {
    Raid a, b;
    REQUIRE(!a.s.marks.empty());
    CHECK(saved(a.s) == saved(b.s));
    const std::vector<uint8_t> bytes = saved(a.s);
    ByteReader reader(bytes.data(), bytes.size());
    Society loaded;
    REQUIRE(loaded.load(reader, a.l.grid->cell_count()));
    REQUIRE(loaded.marks.size() == a.s.marks.size());
    const Mark &x = a.s.marks[0], &y = loaded.marks[0];
    CHECK(x.site_rule == towns::kSiteRule);  // it remembers where in its district the village stood
    CHECK((x.site_rule == y.site_rule && x.market == y.market && x.uphill == y.uphill));
    CHECK(y.cause == x.cause);
    CHECK(y.burned == x.burned);
    CHECK(y.material == x.material);
    CHECK(y.reclaim == x.reclaim);
    CHECK(y.works == x.works);
    CHECK(y.homes == x.homes);
    CHECK(y.level == x.level);
    CHECK(y.record == x.record);
    CHECK(y.clue == x.clue);
    CHECK(saved(loaded) == bytes);
}

TEST_CASE("a mark with every field set round-trips, and a corrupt one is refused") {
    Mark m = sample(40, static_cast<ruins::Works>(ruins::kRoad | ruins::kTerraces | ruins::kLanding | ruins::kPalisade));
    m.cause = RuinCause::Flood;
    m.burned = false;
    m.kind = MarkKind::OldVillage;
    m.material = kMudbrick;
    m.reclaim = 0.25f;
    m.homes = 9;
    m.level = 2;
    m.later_years = 77.5;
    m.later_people = 2;
    ByteWriter w;
    m.save(w);
    Mark back;
    ByteReader r(w.bytes().data(), w.bytes().size());
    REQUIRE(back.load(r, 10));
    ByteWriter again;
    back.save(again);
    CHECK(again.bytes() == w.bytes());
    CHECK(back.later_years == 77.5);
    CHECK(back.later_people == 2);
    CHECK(back.works == m.works);
    // A great city's ruin keeps its level (Towns and Cities' levels run to 5; a save with one was refused).
    Mark city = m;
    city.level = static_cast<int32_t>(SettlementLevel::GreatCity);
    ByteWriter cityw;
    city.save(cityw);
    Mark city_back;
    ByteReader cityr(cityw.bytes().data(), cityw.bytes().size());
    REQUIRE(city_back.load(cityr, 10));
    CHECK(city_back.level == 5);
    for (int bad = 0; bad < 4; ++bad) {
        Mark corrupt = m;
        if (bad == 0) corrupt.material = 9;
        if (bad == 1) corrupt.works = 1000u;
        if (bad == 2) corrupt.reclaim = 4.0f;
        if (bad == 3) corrupt.level = kLastSettlementLevel + 1;
        ByteWriter cw;
        corrupt.save(cw);
        Mark refused;
        ByteReader cr(cw.bytes().data(), cw.bytes().size());
        CHECK(!refused.load(cr, 10));
    }
}

TEST_CASE("a war that pushes a village off the front leaves a ruin of the war, traced to its entry") {
    War n;
    int season = 0;
    bool left = false;
    for (; season < 4 * war::kMaxSeasons && !left; ++season) {
        n.hungry_season();
        for (const Contact &c : n.s.contacts) left = left || c.war_left_a + c.war_left_b > 0;
    }
    INFO("war seasons " << season);
    REQUIRE(!n.s.contacts.empty());
    REQUIRE(n.s.contacts[0].war_seasons > 0);
    int wars = 0;
    for (const Mark &m : n.s.marks) {
        if (m.cause != RuinCause::War) continue;
        ++wars;
        CHECK(m.burned);
        CHECK(m.record >= 0);
        const RecordEntry *e = n.s.entry(m.record);
        REQUIRE(e != nullptr);
        CHECK(e->kind == RecordKind::War);
        CHECK(!m.clue.empty());
        CHECK(m.clue.find("war between") != std::string::npos);
    }
    CHECK(wars >= 1);
    if (left) {
        int abandoned = 0;
        for (const Mark &m : n.s.marks) abandoned += m.cause == RuinCause::War && m.kind == MarkKind::Abandoned ? 1 : 0;
        CHECK(abandoned == n.s.contacts[0].war_left_a + n.s.contacts[0].war_left_b);  // one mark per village left, no pairs
    }
}

TEST_CASE("a later village on or beside a ruin is kept on it") {
    Raid r;
    REQUIRE(!r.s.marks.empty());
    const int ruin_cell = r.s.marks[0].cell, ruin_year = static_cast<int>(r.s.marks[0].years);
    (void)ruin_year;
    // A village of the raiders' people comes to settle beside the burned place, years later.
    int beside = -1;
    const HexGrid &g = r.w.grid();
    for (int e = g.neighbor_begin(ruin_cell); e < g.neighbor_end(ruin_cell) && beside < 0; ++e) {
        const int k = g.neighbor(e);
        if (r.l.on_land(k) && r.w.land(k).settle && k != r.a) beside = k;
    }
    REQUIRE(beside >= 0);
    run(r.s, r.w, r.sp, 3.0);
    CHECK(r.s.marks[0].later_years < 0.0);
    Group &g2 = add_group(r.s, r.w, beside, 300.0, 1.0, 0);
    g2.founded_years = r.s.season_start_years;
    const double settled = g2.founded_years;
    run(r.s, r.w, r.sp, 1.0);
    const Mark *m = nullptr;
    for (const Mark &k : r.s.marks)
        if (k.cell == ruin_cell && k.cause == RuinCause::Raid) m = &k;
    REQUIRE(m != nullptr);
    CHECK(m->later_years == doctest::Approx(settled));
    CHECK(m->later_people == 0);
    // The village that left (or stayed) is not a later layer on its own place.
    Mark own = sample(0);
    own.cell = ruin_cell;
    own.group = r.s.groups.back().id;
    Society s2;
    ruins::add_mark(s2, own);
    s2.groups.push_back(r.s.groups.back());
    s2.groups.back().founded_years = 5.0;
    s2.groups.back().cell = ruin_cell;
    ruins::age_marks(s2, g, 6.0);
    CHECK(s2.marks[0].later_years < 0.0);
}

TEST_CASE("over the cap the least important and oldest ruins go first; a story's site goes last") {
    Society s;
    auto mk = [](RuinCause cause, double years, int myth) {
        Mark m;
        m.cell = 0;
        m.years = years;
        m.kind = cause == RuinCause::Flood ? MarkKind::OldVillage : MarkKind::Abandoned;
        m.cause = cause;
        m.myth = myth;
        m.record = 1;
        m.clue = "x";
        return m;
    };
    // 100 sites of stories, 150 flood sites, then raid and war ruins, each older to newer.
    for (int i = 0; i < 100; ++i) ruins::add_mark(s, mk(RuinCause::Flood, 1000.0 + i, 7));
    for (int i = 0; i < 150; ++i) ruins::add_mark(s, mk(RuinCause::Flood, 2000.0 + i, -1));
    for (int i = 0; i < 134; ++i) ruins::add_mark(s, mk(i % 2 ? RuinCause::War : RuinCause::Raid, 3000.0 + i, -1));
    REQUIRE(s.marks.size() == static_cast<size_t>(ruins::kMaxRuins));
    // One more raid ruin: the oldest raid or war ruin goes.
    ruins::add_mark(s, mk(RuinCause::Raid, 4000.0, -1));
    REQUIRE(s.marks.size() == static_cast<size_t>(ruins::kMaxRuins));
    double oldest_raid = 1e18;
    int stories = 0, floods = 0, raids = 0;
    for (const Mark &m : s.marks) {
        stories += m.myth >= 0 ? 1 : 0;
        floods += m.myth < 0 && m.cause == RuinCause::Flood ? 1 : 0;
        if (m.cause != RuinCause::Flood) {
            ++raids;
            oldest_raid = std::min(oldest_raid, m.years);
        }
    }
    CHECK(stories == 100);
    CHECK(floods == 150);
    CHECK(raids == 134);
    CHECK(oldest_raid == doctest::Approx(3001.0));  // the oldest (3000) went
    // Fill with more raids: the flood sites stay until there are no raid or war ruins left to give.
    for (int i = 0; i < 400; ++i) ruins::add_mark(s, mk(RuinCause::War, 5000.0 + i, -1));
    CHECK(s.marks.size() == static_cast<size_t>(ruins::kMaxRuins));
    stories = floods = 0;
    for (const Mark &m : s.marks) {
        stories += m.myth >= 0 ? 1 : 0;
        floods += m.myth < 0 && m.cause == RuinCause::Flood ? 1 : 0;
    }
    CHECK(stories == 100);
    CHECK(floods == 150);
    // Only now, with nothing less important left to lose, a plain flood site goes: the oldest first.
    for (int i = 0; i < 200; ++i) ruins::add_mark(s, mk(RuinCause::Flood, 6000.0 + i, 7));
    CHECK(s.marks.size() == static_cast<size_t>(ruins::kMaxRuins));
    double oldest_plain_flood = 1e18;
    for (const Mark &m : s.marks)
        if (m.cause == RuinCause::Flood && m.myth < 0) oldest_plain_flood = std::min(oldest_plain_flood, m.years);
    CHECK(oldest_plain_flood > 2000.0);  // the oldest plain flood sites went first
}

TEST_CASE("the years wear marks away, and the yearly count drops only what is gone") {
    War n;  // a society with a grid
    Society s;
    Mark timber = sample(0, static_cast<ruins::Works>(0));
    timber.reclaim = 1.0f;
    Mark stone = sample(0, static_cast<ruins::Works>(0));
    stone.material = kStone;
    stone.reclaim = 0.0f;
    ruins::add_mark(s, timber);
    ruins::add_mark(s, stone);
    ruins::age_marks(s, n.w.grid(), 50.0);
    CHECK(s.marks.size() == 2);
    ruins::age_marks(s, n.w.grid(), 1500.0);
    REQUIRE(s.marks.size() == 1);  // the timber is gone, the stone is still a trace
    CHECK(s.marks[0].material == kStone);
    ruins::age_marks(s, n.w.grid(), 30000.0);
    CHECK(s.marks.empty());
}

TEST_CASE("what a mark costs to keep") {
    Raid r;
    REQUIRE(!r.s.marks.empty());
    ByteWriter w;
    r.s.marks[0].save(w);
    const size_t bytes = w.bytes().size();
    const size_t memory = sizeof(Mark) + r.s.marks[0].clue.capacity();
    std::printf("a raid ruin: %zu bytes saved, about %zu in memory; at the cap of %d: %zu KB saved\n", bytes, memory,
                ruins::kMaxRuins, bytes * ruins::kMaxRuins / 1024);
    CHECK(bytes < 400);
    CHECK(memory < 600);
    // Marks are kept evidence, not records: the marks' share of a save at the cap stays small.
    CHECK(bytes * ruins::kMaxRuins < 150u * 1024u);
}

TEST_CASE("Atlas ruin identity stays stable across shifts, aging, save/load, and rejects ambiguity") {
    using societas_bindings::atlas_resolve_ruin_index;
    using societas_bindings::atlas_ruin_key;

    War n;  // provides a valid HexGrid
    Society s;

    Mark earlier = sample(0, static_cast<ruins::Works>(0));
    earlier.cell = n.l.at(0.0, 0.0);
    earlier.years = 10.0;
    earlier.material = kTimber;
    earlier.reclaim = 1.0f;
    earlier.group = 1;
    earlier.record = 11;
    earlier.clue = "Timber hall burned in a raid.";

    Mark target = sample(1, static_cast<ruins::Works>(ruins::kRoad));
    target.cell = n.l.at(330.0, 0.0);
    target.years = 25.0;
    target.material = kStone;
    target.reclaim = 0.0f;
    target.group = 2;
    target.record = 22;
    target.cause = RuinCause::Flood;
    target.kind = MarkKind::OldVillage;
    target.clue = "Stone riverbank site left after a flood.";

    Mark trailing = sample(2, static_cast<ruins::Works>(0));
    trailing.cell = n.l.at(660.0, 0.0);
    trailing.years = 40.0;
    trailing.material = kStone;
    trailing.reclaim = 0.0f;
    trailing.group = 3;
    trailing.record = 33;
    trailing.clue = "Later abandoned outpost.";

    ruins::add_mark(s, earlier);
    ruins::add_mark(s, target);
    ruins::add_mark(s, trailing);
    REQUIRE(s.marks.size() == 3);

    const std::string key_earlier = atlas_ruin_key(s.marks[0]);
    const std::string key_target = atlas_ruin_key(s.marks[1]);
    const std::string key_trailing = atlas_ruin_key(s.marks[2]);
    CHECK(key_earlier != key_target);
    CHECK(key_target != key_trailing);
    CHECK(atlas_resolve_ruin_index(s.marks, "") == s.marks.size());

    // Positive path: every real mark resolves to its exact index and record.
    REQUIRE(atlas_resolve_ruin_index(s.marks, key_earlier) == 0);
    REQUIRE(atlas_resolve_ruin_index(s.marks, key_target) == 1);
    REQUIRE(atlas_resolve_ruin_index(s.marks, key_trailing) == 2);

    // Aging: later village settling on/beside the target populates mutable fields
    // (later_years, later_people) without changing key_target; expiring the earlier
    // timber mark shifts target to index 0, and resolution still returns target.
    Group later_home;
    later_home.id = 99;
    later_home.people = 0;
    later_home.population = 100.0;
    later_home.cell = target.cell;
    later_home.founded_years = 100.0;
    s.groups.push_back(later_home);

    ruins::age_marks(s, n.w.grid(), 1500.0);
    REQUIRE(s.marks.size() == 2);  // earlier timber mark wore away; target shifted to index 0
    const size_t resolved_after_age = atlas_resolve_ruin_index(s.marks, key_target);
    REQUIRE(resolved_after_age == 0);
    CHECK(s.marks[resolved_after_age].group == target.group);
    CHECK(s.marks[resolved_after_age].record == target.record);
    CHECK(s.marks[resolved_after_age].later_years == doctest::Approx(100.0));
    CHECK(atlas_ruin_key(s.marks[resolved_after_age]) == key_target);
    CHECK(atlas_resolve_ruin_index(s.marks, key_earlier) == s.marks.size());  // gone -> unavailable

    // Save/load round trip: keys stay identical after Mark serialization.
    ByteWriter bw;
    bw.put<uint32_t>(static_cast<uint32_t>(s.marks.size()));
    for (const Mark &m : s.marks) m.save(bw);
    ByteReader br(bw.bytes().data(), bw.bytes().size());
    uint32_t count = 0;
    REQUIRE(br.get(count));
    std::vector<Mark> reloaded(count);
    for (Mark &m : reloaded) REQUIRE(m.load(br, n.w.grid().cell_count()));
    REQUIRE(atlas_resolve_ruin_index(reloaded, key_target) == 0);
    REQUIRE(atlas_resolve_ruin_index(reloaded, key_trailing) == 1);

    // Direct deletion of an earlier mark leaves the selected ruin's identity unchanged.
    reloaded.insert(reloaded.begin(), earlier);
    REQUIRE(atlas_resolve_ruin_index(reloaded, key_target) == 1);
    reloaded.erase(reloaded.begin());
    const size_t after_shift = atlas_resolve_ruin_index(reloaded, key_target);
    REQUIRE(after_shift == 0);
    CHECK(reloaded[after_shift].record == target.record);

    // Deleting the selected mark returns unavailable rather than substituting trailing.
    reloaded.erase(reloaded.begin() + static_cast<long>(after_shift));
    CHECK(reloaded.size() == 1);
    CHECK(atlas_resolve_ruin_index(reloaded, key_target) == reloaded.size());

    // Ambiguous duplicate keys must be rejected rather than selecting the first match.
    std::vector<Mark> dupes = {target, trailing, target};
    CHECK(atlas_resolve_ruin_index(dupes, key_target) == dupes.size());
    CHECK(atlas_resolve_ruin_index(dupes, key_trailing) == 1);
}
