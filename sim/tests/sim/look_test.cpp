// Peoples You Can Tell Apart: how a people's places look, derived from state
// (sim/look.h). Each trait answers only to its own inputs; a daughter starts
// as her parent looks and drifts; strangers in contact never match.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/look.h"
#include "societas/sim/simulation.h"
#include "made_up_land.h"

using namespace societas;
using namespace societas::culture;

namespace {

// A made-up land with three kinds of ground: temperate, dry and hot, and cold.
struct LookWorld {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    int temperate = -1, dry = -1, cold = -1;
    LookWorld() {
        temperate = l.at(0.0, 0.0);
        dry = l.at(400.0, 0.0);
        cold = l.at(-400.0, 0.0);
        l.rain[temperate] = 1200.0f;  // woodland: daub walls, thatch
        l.temp[temperate] = 12.0f;
        l.rain[dry] = 200.0f;
        l.temp[dry] = 22.0f;
        l.rain[cold] = 600.0f;
        l.temp[cold] = -5.0f;
        l.world(w);
        sp = species_at(l);
        s = farming_society(w, sp);
        s.peoples[0].way = LifeWay::Farmers;
    }
    People &daughter(int32_t parent, double founded) {
        People &p = add_people(s, w.grid().center(temperate), "Daughter");
        p.parent = parent;
        p.founded_years = founded;
        p.way = LifeWay::Farmers;
        return s.peoples.back();
    }
    Group &village(int32_t people, int cell) { return add_group(s, w, cell, 200.0, 1.0, people); }
    std::vector<PeopleLook> looks(double now) { return people_looks(s, w, now); }
};

bool same_colours(const PeopleLook &a, const PeopleLook &b) {
    return a.wash == b.wash && a.hue == b.hue && a.trim_light == b.trim_light && a.drift == b.drift;
}
bool same_accent(const PeopleLook &a, const PeopleLook &b) { return a.accent_hue == b.accent_hue && a.accent_from == b.accent_from; }
bool same_forms(const PeopleLook &a, const PeopleLook &b) {
    return a.roof == b.roof && a.roof_from == b.roof_from && a.wall == b.wall && a.roofing == b.roofing;
}
bool same_all(const PeopleLook &a, const PeopleLook &b) {
    return a.people == b.people && same_forms(a, b) && same_colours(a, b) && same_accent(a, b) && a.practice_from == b.practice_from &&
           a.faith == b.faith;
}

double hue_gap(double a, double b) {
    const double d = std::fabs(a - b);
    return std::min(d, 1.0 - d);
}

Contact &meet(Society &s, int32_t a, int32_t b, double familiar = 0.0) {
    Contact c;
    c.a = std::min(a, b);
    c.b = std::max(a, b);
    c.state = ContactState::Trading;
    c.culture.familiar = familiar;
    s.contacts.push_back(c);
    return s.contacts.back();
}

}  // namespace

TEST_CASE("peoples you can tell apart: identical inputs give identical looks") {
    LookWorld t;
    const double founded = 1000.0;
    t.daughter(0, founded);
    t.daughter(0, founded);
    t.village(0, t.temperate);
    t.village(1, t.dry);
    t.village(2, t.dry);
    REQUIRE(t.s.peoples.size() == 3);
    // Just parted: the sisters have the same land, parent and founding year, so the same look, genes included.
    const auto fresh = t.looks(founded);
    CHECK(same_all(fresh[1], fresh[2]) == false);  // their ids differ
    PeopleLook a = fresh[1], b = fresh[2];
    a.people = b.people = -1;
    CHECK(same_all(a, b));
    CHECK(fresh[1].drift == 0.0f);
    // Later they have drifted, each its own way: the genes part, everything else stays the same.
    const auto later = t.looks(founded + 300.0);
    CHECK(later[1].drift > 0.4f);
    CHECK(later[1].roof == later[2].roof);
    CHECK(later[1].wall == later[2].wall);
    CHECK(later[1].roofing == later[2].roofing);
    CHECK(later[1].accent_from == later[2].accent_from);
    CHECK(later[1].practice_from == later[2].practice_from);
    CHECK((later[1].hue != later[2].hue || later[1].wash != later[2].wash || later[1].trim_light != later[2].trim_light));
}

TEST_CASE("peoples you can tell apart: one input changes only the traits its row names") {
    const double now = 2000.0;
    {
        // Land: rain and temperature move the forms and materials, never the colours or the accent.
        LookWorld t;
        t.village(0, t.temperate);
        const PeopleLook base = t.looks(now)[0];
        for (int cell : {t.dry, t.cold}) {
            t.s.groups[0].cell = cell;
            const PeopleLook moved = t.looks(now)[0];
            CHECK(same_colours(base, moved));
            CHECK(same_accent(base, moved));
            CHECK(base.practice_from == moved.practice_from);
            CHECK(moved.roof_from == base.roof_from);
            CHECK((moved.roof != base.roof));
            CHECK((moved.wall != base.wall || moved.roofing != base.roofing));
        }
        t.s.groups[0].cell = t.dry;
        const PeopleLook dry = t.looks(now)[0];
        CHECK(dry.roof == look::kFlat);
        CHECK(dry.wall == look::kMudbrick);
        CHECK(dry.roofing == look::kEarth);
        t.s.groups[0].cell = t.cold;
        const PeopleLook cold = t.looks(now)[0];
        CHECK(cold.roof == look::kSteep);
        CHECK(cold.roofing == look::kTurf);
    }
    {
        // A village built of stone changes the wall and nothing else.
        LookWorld t;
        t.village(0, t.temperate);
        const PeopleLook base = t.looks(now)[0];
        t.s.groups[0].culture.stone = 1u << kGranaries;
        const PeopleLook stone = t.looks(now)[0];
        CHECK(stone.wall == look::kStone);
        CHECK(stone.wall != base.wall);
        CHECK(stone.roof == base.roof);
        CHECK(stone.roofing == base.roofing);
        CHECK(same_colours(base, stone));
        CHECK(same_accent(base, stone));
        CHECK(base.practice_from == stone.practice_from);
    }
    {
        // A practice learned from another people changes practice_from and nothing else.
        LookWorld t;
        t.daughter(0, 0.0);
        t.village(0, t.temperate);
        t.village(1, t.temperate);
        const auto base = t.looks(now);
        t.s.peoples[1].culture.practice_since[kPlough] = 1500.0;
        t.s.peoples[1].culture.learned_from[kPlough] = 0;
        const auto taught = t.looks(now);
        CHECK(taught[1].practice_from[kPlough] == 0);
        CHECK(base[1].practice_from[kPlough] == -1);
        CHECK(same_forms(base[1], taught[1]));
        CHECK(same_colours(base[1], taught[1]));
        CHECK(same_accent(base[1], taught[1]));
        CHECK(same_all(base[0], taught[0]));
        // Worked out by itself, or no longer used, it is its own.
        t.s.peoples[1].culture.learned_from[kPlough] = 1;
        CHECK(t.looks(now)[1].practice_from[kPlough] == -1);
        t.s.peoples[1].culture.learned_from[kPlough] = 0;
        t.s.peoples[1].culture.practice_since[kPlough] = -1.0;
        CHECK(t.looks(now)[1].practice_from[kPlough] == -1);
    }
    {
        // A trading partner it knows well lends its accent; below kBorrowWord it keeps its own.
        LookWorld t;
        t.daughter(0, 0.0);
        t.village(0, t.temperate);
        t.village(1, t.temperate);
        Contact &c = meet(t.s, 0, 1, 0.3);
        const auto base = t.looks(now);
        CHECK(base[0].accent_from == -1);
        CHECK(hue_gap(base[0].accent_hue, base[0].hue) == doctest::Approx(0.5));
        c.culture.familiar = 0.5;
        const auto friends = t.looks(now);
        for (int i = 0; i < 2; ++i) {
            CHECK(friends[i].accent_from == 1 - i);
            CHECK(friends[i].accent_hue == friends[1 - i].hue);
            CHECK(same_forms(base[i], friends[i]));
            CHECK(same_colours(base[i], friends[i]));
            CHECK(base[i].practice_from == friends[i].practice_from);
        }
    }
}

TEST_CASE("peoples you can tell apart: a daughter keeps her parent's roof form, then drifts") {
    LookWorld t;
    const double founded = 1000.0;
    t.s.peoples[0].way = LifeWay::Farmers;
    t.daughter(0, founded);
    t.village(0, t.cold);   // steep roofs
    t.village(1, t.dry);    // her own land would make them flat
    const PeopleLook parent = t.looks(founded)[0];
    REQUIRE(parent.roof == look::kSteep);
    const auto fresh = t.looks(founded);
    CHECK(fresh[1].roof == look::kSteep);
    CHECK(fresh[1].roof_from == 0);
    CHECK(fresh[1].wall == look::kMudbrick);  // materials are her own land's from the start
    CHECK(fresh[1].hue == fresh[0].hue);
    CHECK(fresh[1].wash == fresh[0].wash);
    CHECK(fresh[1].trim_light == fresh[0].trim_light);
    const double keep_years = look::kKeepForm * look::kLookYears;
    const auto early = t.looks(founded + keep_years - 10.0);
    CHECK(early[1].roof == look::kSteep);
    CHECK(early[1].roof_from == 0);
    CHECK(early[1].drift > 0.3f);
    CHECK((early[1].hue != early[0].hue || early[1].wash != early[0].wash || early[1].trim_light != early[0].trim_light));
    const auto later = t.looks(founded + keep_years + 10.0);
    CHECK(later[1].roof == look::kFlat);
    CHECK(later[1].roof_from == 1);
    // The parent, which has no parent, never drifts and its colours never move.
    CHECK(same_all(fresh[0], later[0]));
    // A parent that is no longer in the society leaves her the root of her own colours and form.
    t.s.peoples.erase(t.s.peoples.begin());
    const auto orphan = t.looks(founded);
    REQUIRE(orphan.size() == 1);
    CHECK(orphan[0].roof_from == 1);
    CHECK(orphan[0].roof == look::kFlat);
}

TEST_CASE("peoples you can tell apart: strangers in contact are never left matching") {
    LookWorld t;
    const int n = 12;
    for (int i = 1; i < n; ++i) {
        People &p = add_people(t.s, t.w.grid().center(t.temperate), "Stranger");
        p.way = LifeWay::Farmers;
    }
    for (int i = 0; i < n; ++i) t.village(i, t.temperate);
    for (int a = 0; a < n; ++a)
        for (int b = a + 1; b < n; ++b) meet(t.s, a, b);
    const auto looks = t.looks(3000.0);
    REQUIRE(looks.size() == static_cast<size_t>(n));
    for (int a = 0; a < n; ++a)
        for (int b = a + 1; b < n; ++b) {
            const bool matching = hue_gap(looks[a].hue, looks[b].hue) < look::kHueApart &&
                                  std::fabs(looks[a].trim_light - looks[b].trim_light) < look::kTrimApart;
            INFO("peoples " << a << " and " << b << " hue " << looks[a].hue << "/" << looks[b].hue << " trim "
                            << looks[a].trim_light << "/" << looks[b].trim_light);
            CHECK(!matching);
        }
    // Kin are not pushed: two daughters just parted from one parent, in contact, keep the same colours.
    LookWorld u;
    u.daughter(0, 1000.0);
    u.daughter(0, 1000.0);
    for (int i = 0; i < 3; ++i) u.village(i, u.temperate);
    meet(u.s, 1, 2);
    const auto kin = u.looks(1000.0);
    CHECK(kin[1].hue == kin[2].hue);
    CHECK(kin[1].trim_light == kin[2].trim_light);
}

TEST_CASE("peoples you can tell apart: the same state gives the same looks every time") {
    LookWorld t;
    t.daughter(0, 500.0);
    t.daughter(1, 900.0);
    t.village(0, t.temperate);
    t.village(1, t.dry);
    t.village(2, t.cold);
    meet(t.s, 0, 1, 0.6);
    meet(t.s, 0, 2, 0.1);
    meet(t.s, 1, 2);
    t.s.peoples[2].culture.practice_since[kCanals] = 900.0;
    t.s.peoples[2].culture.learned_from[kCanals] = 1;
    const auto first = t.looks(1500.0);
    const auto second = t.looks(1500.0);
    REQUIRE(first.size() == second.size());
    for (size_t i = 0; i < first.size(); ++i) CHECK(same_all(first[i], second[i]));
    for (const PeopleLook &k : first) CHECK(k.faith == -1);
    // A people with no settled village still has a look (all its groups, else its home).
    t.s.groups.clear();
    const auto landless = t.looks(1500.0);
    REQUIRE(landless.size() == 3);
}

// The scripted history's save (docs/sprints/peoples-you-can-tell-apart): the looks are not saved, so a
// reopened save must give the same looks as the world that wrote it. Runs from the repository root.
TEST_CASE("peoples you can tell apart: a reopened save looks the same") {
    std::FILE *f = std::fopen("docs/sprints/peoples-you-can-tell-apart/peoples_apart_y1100.societas", "rb");
    REQUIRE_MESSAGE(f != nullptr, "run from the repository root, with Git LFS files present");
    std::vector<uint8_t> bytes;
    uint8_t buf[65536];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
    std::fclose(f);
    std::string error;
    Simulation a;
    REQUIRE_MESSAGE(a.load(bytes.data(), bytes.size(), error), error);
    const auto before = a.people_looks();
    REQUIRE(before.size() >= 4);
    const std::vector<uint8_t> again = a.save();
    Simulation b;
    REQUIRE_MESSAGE(b.load(again.data(), again.size(), error), error);
    const auto after = b.people_looks();
    REQUIRE(after.size() == before.size());
    for (size_t i = 0; i < before.size(); ++i) CHECK(same_all(before[i], after[i]));
}

// The scripted history's looks, for the report:
//   build/sim_tests -tc="peoples you can tell apart: print*" --no-skip
TEST_CASE("peoples you can tell apart: print the scripted history's looks (diagnostic)" * doctest::skip()) {
    std::FILE *f = std::fopen("docs/sprints/peoples-you-can-tell-apart/peoples_apart_y1100.societas", "rb");
    REQUIRE(f != nullptr);
    std::vector<uint8_t> bytes;
    uint8_t buf[65536];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
    std::fclose(f);
    std::string error;
    Simulation a;
    REQUIRE_MESSAGE(a.load(bytes.data(), bytes.size(), error), error);
    std::printf("people roof roof_from wall roofing wash hue trim_light accent_hue accent_from drift practice_from\n");
    for (const PeopleLook &k : a.people_looks())
        std::printf("%d %d %d %d %d %.2f %.2f %.2f %.2f %d %.2f %d,%d,%d,%d,%d\n", k.people, k.roof, k.roof_from, k.wall, k.roofing,
                    k.wash, k.hue, k.trim_light, k.accent_hue, k.accent_from, k.drift, k.practice_from[0], k.practice_from[1],
                    k.practice_from[2], k.practice_from[3], k.practice_from[4]);
}
