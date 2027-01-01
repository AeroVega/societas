#include <array>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/culture.h"
#include "societas/sim/ledger.h"
#include "societas/sim/news.h"
#include "societas/sim/simulation.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

bool load_file(Simulation &sim, const std::string &path, std::string &err) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        err = "cannot open " + path;
        return false;
    }
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return sim.load(bytes.data(), bytes.size(), err);
}

void committed_world(Simulation &sim) {
    std::string err;
    REQUIRE(load_file(sim, "sim/tests/data/near_life_level4.societas", err));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
}

const char *kind_name(int k) {
    static const char *names[16] = {
        "Warning", "Crisis", "Move", "Mana", "Settled", "Harvest",
        "People", "Contact", "Myth", "RaidWarn", "Raid", "War",
        "Peace", "Culture", "Upheaval", "Stirring"
    };
    return (k >= 0 && k < 16) ? names[k] : "?";
}

}  // namespace

TEST_CASE("news weights reflect share of world people, firsts, severity and rarity") {
    news::Event small_warn;
    small_warn.kind = kInterruptWarning;
    small_warn.people = 3000.0;

    news::Event province_famine;
    province_famine.kind = kInterruptCrisis;
    province_famine.people = 750000.0;  // 10% of 7.5M

    const auto s_small = news::score(small_warn, 7500000.0, 5, 1.0);
    const auto s_prov = news::score(province_famine, 7500000.0, 1, 20.0);
    CHECK(s_prov.share > s_small.share);
    CHECK(s_prov.severity > s_small.severity);
    CHECK(s_prov.rarity > s_small.rarity);
    CHECK(s_prov.total > s_small.total);

    // First-of-its-kind ordering: World > Landmass > People > None.
    news::Event ev;
    ev.kind = kInterruptSettled;
    ev.people = 1000.0;
    ev.first = news::FirstScope::None;
    const double w_none = news::score(ev, 5000000.0, 10, 1.0).total;
    ev.first = news::FirstScope::People;
    const double w_people = news::score(ev, 5000000.0, 10, 1.0).total;
    ev.first = news::FirstScope::Landmass;
    const double w_landmass = news::score(ev, 5000000.0, 10, 1.0).total;
    ev.first = news::FirstScope::World;
    const double w_world = news::score(ev, 5000000.0, 10, 1.0).total;
    CHECK(w_none < w_people);
    CHECK(w_people < w_landmass);
    CHECK(w_landmass < w_world);

    // Rarity dampens routine bursts (<3y), but never dampens a World or Landmass first.
    news::Event burst;
    burst.kind = kInterruptSettled;
    burst.people = 500.0;
    const double r_burst = news::score(burst, 1000000.0, 10, 1.0).rarity;
    const double r_quiet = news::score(burst, 1000000.0, 10, 35.0).rarity;
    CHECK(r_burst < 0.0);
    CHECK(r_quiet > 0.0);
    burst.first = news::FirstScope::Landmass;
    CHECK(news::score(burst, 1000000.0, 10, 1.0).rarity > 0.0);
}

TEST_CASE("news threshold rises with the world so early warnings interrupt and planetwide village warnings go to feed") {
    const double bar_early = news::threshold(300.0, 3);
    const double bar_mid = news::threshold(200000.0, 200);
    const double bar_global = news::threshold(7500000.0, 2200);
    CHECK(bar_early < bar_mid);
    CHECK(bar_mid < bar_global);

    // One-village warning: crosses bar early, stays well below on a global world.
    news::Event one_village;
    one_village.kind = kInterruptWarning;
    one_village.people = 120.0;
    CHECK(news::score(one_village, 300.0, 0, 100.0).total >= bar_early);

    one_village.people = 3500.0;
    CHECK(news::score(one_village, 7500000.0, 10, 1.0).total < bar_global);

    // Province-wide famine (10% of world pop) still crosses the global bar.
    news::Event famine;
    famine.kind = kInterruptCrisis;
    famine.people = 750000.0;
    CHECK(news::score(famine, 7500000.0, 1, 35.0).total >= bar_global);
}

TEST_CASE("trouble at a followed place, or one an act is waiting on, always reports, and per-kind overrides take precedence") {
    Simulation sim;
    committed_world(sim);
    Society s = sim.society();
    Species sp = sim.species();
    REQUIRE(!s.groups.empty());
    // Inflate population to global scale so a single-village warning falls far below the bar.
    s.groups.front().population = 5000.0;
    Group giant = s.groups.front();
    giant.id = s.next_group++;
    giant.population = 7500000.0;
    s.groups.push_back(giant);  // may reallocate: take the reference afterwards
    Group &g = s.groups.front();
    s.attention = Attention::Problems;
    s.news.kind_counts[kInterruptWarning] = 10;
    s.news.last_kind_years[kInterruptWarning] = 9.0;

    // Unfollowed single-village warning on a 7.5M world: goes to feed, does not interrupt.
    {
        detail::Ctx ctx{s, sim.society_world_mut(), sp, {}, 10.0};
        news::Event ev;
        ev.kind = kInterruptWarning;
        ev.text = "Drought at " + g.place;
        ev.has_place = true;
        ev.place = sim.society_world().grid().center(g.cell);
        ev.group_id = g.id;
        ev.people_id = g.people;
        ev.people = g.population;
        ev.subkind = static_cast<int32_t>(ProblemKind::Drought);
        ev.place_name = g.place;
        detail::notify_event(ctx, ev);
        CHECK_FALSE(ctx.req.pause);
        CHECK_FALSE(ctx.req.slow);
        REQUIRE(!s.news.feed.empty());
        CHECK(s.news.feed.back().tier == news::Tier::Feed);
    }

    // Follow that village: the same warning now interrupts (pauses) and flags followed.
    REQUIRE(ledger::follow(s, ledger::FollowKind::Place, g.id, true));
    {
        detail::Ctx ctx{s, sim.society_world_mut(), sp, {}, 11.0};
        news::Event ev;
        ev.kind = kInterruptWarning;
        ev.text = "Drought at " + g.place;
        ev.has_place = true;
        ev.place = sim.society_world().grid().center(g.cell);
        ev.group_id = g.id;
        ev.people_id = g.people;
        ev.people = g.population;
        ev.subkind = static_cast<int32_t>(ProblemKind::Drought);
        ev.place_name = g.place;
        detail::notify_event(ctx, ev);
        CHECK(ctx.req.pause);
        CHECK(s.interrupt.followed);
        CHECK(s.news.feed.back().tier == news::Tier::Headline);
        CHECK(s.news.feed.back().followed);
    }

    // Override Warning to Never: even a followed village warning is suppressed to Feed.
    s.news.set_override(kInterruptWarning, news::Override::Never);
    {
        detail::Ctx ctx{s, sim.society_world_mut(), sp, {}, 12.0};
        news::Event ev;
        ev.kind = kInterruptWarning;
        ev.text = "Drought at " + g.place;
        ev.has_place = true;
        ev.place = sim.society_world().grid().center(g.cell);
        ev.group_id = g.id;
        ev.people = g.population;
        detail::notify_event(ctx, ev);
        CHECK_FALSE(ctx.req.pause);
        CHECK_FALSE(ctx.req.slow);
        CHECK(s.news.feed.back().tier == news::Tier::Feed);
    }

    // Unfollow, reset override, add a recent player WeatherEvent at g's place: being near an old act
    // is marked, but does not stop time. An act there still waiting for its result does.
    ledger::follow(s, ledger::FollowKind::Place, g.id, false);
    s.news.set_override(-1, news::Override::Auto);
    WeatherEvent we;
    we.id = s.next_event++;
    we.center = sim.society_world().grid().center(g.cell);
    we.radius_km = 250.0;
    we.start_years = 10.0;
    we.end_years = 12.0;
    we.parent = -1;
    s.events.push_back(we);
    for (const bool waiting : {false, true}) {
        if (waiting) {
            Watch w;
            w.group = g.id;
            s.play.watches.push_back(w);
        }
        detail::Ctx ctx{s, sim.society_world_mut(), sp, {}, 15.0};
        news::Event ev;
        ev.kind = kInterruptWarning;
        ev.text = "Drought at " + g.place;
        ev.has_place = true;
        ev.place = we.center;
        ev.group_id = g.id;
        ev.people = g.population;
        detail::notify_event(ctx, ev);
        CHECK(ctx.req.pause == waiting);
        if (waiting) CHECK(s.interrupt.acted);
        ev.kind = kInterruptSettled;  // a milestone waits in the feed even there
        detail::Ctx later{s, sim.society_world_mut(), sp, {}, 30.0};
        detail::notify_event(later, ev);
        CHECK_FALSE(later.req.pause);
    }
}

TEST_CASE("sub-threshold feed events gather into regional and decade summaries") {
    Simulation sim;
    committed_world(sim);
    Society s = sim.society();
    Species sp = sim.species();
    REQUIRE(!s.groups.empty());
    Group giant = s.groups.front();
    giant.id = s.next_group++;
    giant.population = 7500000.0;
    s.groups.push_back(giant);
    s.attention = Attention::Problems;
    s.news.kind_counts[kInterruptWarning] = 10;
    s.news.last_kind_years[kInterruptWarning] = 19.5;

    const Vec3 at = sim.society_world().grid().center(s.groups.front().cell);
    for (int i = 0; i < 5; ++i) {
        detail::Ctx ctx{s, sim.society_world_mut(), sp, {}, 20.0 + 0.5 * i};
        news::Event ev;
        ev.kind = kInterruptWarning;
        ev.text = "Drought at eastern hills";
        ev.has_place = true;
        ev.place = at;
        ev.people = 2000.0;
        ev.subkind = static_cast<int32_t>(ProblemKind::Drought);
        ev.place_name = "the eastern hills";
        detail::notify_event(ctx, ev);
        CHECK_FALSE(ctx.req.pause);
    }
    REQUIRE(s.news.feed.size() == 1);
    CHECK(s.news.feed.front().summary);
    CHECK(s.news.feed.front().count == 5);
    CHECK(s.news.feed.front().title.find("5 villages short of food") != std::string::npos);

    // Village-level capability adoptions from first_uses gather into a decade summary.
    for (int i = 0; i < 12; ++i) {
        Society::FirstUse fu;
        fu.cell = s.groups.front().cell;
        fu.people = s.groups.front().people;
        fu.practice = culture::kGranaries;
        fu.years = 22.0f;
        s.first_uses.push_back(fu);
    }
    news::summarize_capabilities(s, sim.society_world_mut(), 22.0);
    REQUIRE(s.news.feed.size() == 2);
    CHECK(s.news.feed.back().summary);
    CHECK(s.news.feed.back().count == 12);
    CHECK(s.news.feed.back().title == "Twelve villages took up granaries this decade");
}

TEST_CASE("news overrides and feed survive saving and loading") {
    Simulation sim;
    committed_world(sim);
    sim.apply(Command::news_override(kInterruptCulture, static_cast<int32_t>(news::Override::Always)));
    sim.apply(Command::news_override(kInterruptMyth, static_cast<int32_t>(news::Override::Never)));
    CHECK(sim.society().news.override_of(kInterruptCulture) == news::Override::Always);
    CHECK(sim.society().news.override_of(kInterruptMyth) == news::Override::Never);

    const std::vector<uint8_t> bytes = sim.save();
    Simulation loaded;
    std::string err;
    REQUIRE(loaded.load(bytes.data(), bytes.size(), err));
    CHECK(loaded.society().news.override_of(kInterruptCulture) == news::Override::Always);
    CHECK(loaded.society().news.override_of(kInterruptMyth) == news::Override::Never);
    CHECK(loaded.society().news.feed.size() == sim.society().news.feed.size());
}

TEST_CASE("duration and stock words avoid redundant food phrasing") {
    CHECK(detail::duration_words(0.0) == "less than a month");
    CHECK(detail::duration_words(1.0 / 12.0) == "1 month");
    CHECK(detail::duration_words(3.0 / 12.0) == "3 months");
    CHECK(detail::duration_words(1.0) == "a year");
    CHECK(detail::duration_words(3.0) == "3 years");
    CHECK(detail::months_words(3.0 / 12.0) == "3 months of food");

    Simulation sim;
    committed_world(sim);
    Society s = sim.society();
    REQUIRE(!s.groups.empty());
    Group &g = s.groups.front();
    g.econ.stock[economy::kSalt] = 15.0;
    g.econ.last.write().used[economy::kSalt] = 60.0;
    g.econ.stock[economy::kGrain] = 30.0;
    g.econ.last.write().used[economy::kGrain] = 120.0;

    const Vec3 where = sim.society_world().grid().center(g.cell);
    const ResourceSite site = resource_site(s, sim.society_world_mut(), where, 0, sim.era_years());
    REQUIRE(site.valid);
    bool saw_salt = false, saw_grain = false;
    for (const ResourceRow &row : site.rows) {
        if (row.kind != ResourceKind::Stock) continue;
        CHECK(row.state.find("of food of") == std::string::npos);
        if (row.good == economy::kSalt) {
            saw_salt = true;
            CHECK(row.state.find("3 months of what they use") != std::string::npos);
        } else if (row.good == economy::kGrain) {
            saw_grain = true;
            CHECK(row.state.find("3 months of what they use") != std::string::npos);
        }
    }
    CHECK(saw_salt);
    CHECK(saw_grain);

    // Zero stock should not append "no food of what they use".
    g.econ.stock[economy::kSalt] = 0.0;
    const ResourceSite empty_site = resource_site(s, sim.society_world_mut(), where, 0, sim.era_years());
    for (const ResourceRow &row : empty_site.rows) {
        if (row.kind == ResourceKind::Stock && row.good == economy::kSalt)
            CHECK(row.state.find("of what they use") == std::string::npos);
    }
}

TEST_CASE("problem feed summaries keep the valley name when the problem title uses the town name") {
    Simulation sim;
    committed_world(sim);
    Society s = sim.society();
    Species sp = sim.species();
    REQUIRE(!s.groups.empty());
    Group &g = s.groups.front();
    const std::string valley = "the river valley of Libam";
    g.name = "Paika";
    g.place = valley;
    g.population = 5000.0;
    Group giant = g;
    giant.id = s.next_group++;
    giant.population = 7500000.0;
    s.groups.push_back(giant);
    Group &lead = s.groups.front();

    Problem p;
    p.id = s.next_problem++;
    p.kind = ProblemKind::Drought;
    p.stage = ProblemStage::Warning;
    p.place = lead.name;
    p.groups = {lead.id};
    p.center = sim.society_world().grid().center(lead.cell);
    p.people = 0.0;  // let notify_event infer people and valley name from p->groups
    s.problems.push_back(p);
    s.attention = Attention::Problems;
    s.news.kind_counts[kInterruptWarning] = 10;
    s.news.last_kind_years[kInterruptWarning] = 19.5;

    detail::Ctx ctx{s, sim.society_world_mut(), sp, {}, 20.0};
    news::Event ev;
    ev.kind = kInterruptWarning;
    ev.text = "A dry year at Paika: test";
    ev.has_place = true;
    ev.place = p.center;
    ev.problem = p.id;
    detail::notify_event(ctx, std::move(ev));

    REQUIRE(!s.news.feed.empty());
    CHECK(s.news.feed.back().place_name == valley);
    CHECK(s.news.feed.back().title == "A dry year at Paika: test");
    // When merged into a decade summary, it uses the valley name rather than the town name.
    news::Event ev2;
    ev2.kind = kInterruptWarning;
    ev2.text = "A dry year at Paika: test 2";
    ev2.has_place = true;
    ev2.place = p.center;
    ev2.problem = p.id;
    detail::Ctx ctx2{s, sim.society_world_mut(), sp, {}, 20.5};
    detail::notify_event(ctx2, std::move(ev2));
    REQUIRE(s.news.feed.size() == 1);
    CHECK(s.news.feed.back().summary);
    CHECK(s.news.feed.back().title.find("in " + valley) != std::string::npos);
}

TEST_CASE("measure news scaled results and followed village on three saves" * doctest::skip(true)) {
    const std::string root = "C:/Users/conno/projects/societas/build/";
    auto run_century = [&](const char *label, Simulation &sim, bool follow_hungry = false) {
        const double start_y = sim.era_years();
        const double pop0 = sim.society().population();
        const size_t groups0 = sim.society().groups.size();
        const size_t peoples0 = sim.society().peoples.size();
        const int32_t rec0 = sim.society().next_record;

        int32_t followed_gid = -1;
        std::string followed_place;
        if (follow_hungry && !sim.society().groups.empty()) {
            // Pick a small village with low food_year so it is likely to see trouble in the century.
            const Group *best = nullptr;
            for (const Group &g : sim.society().groups) {
                if (g.population > 500.0 && g.population < 5000.0 &&
                    (!best || g.food_year < best->food_year)) {
                    best = &g;
                }
            }
            if (best) {
                followed_gid = best->id;
                followed_place = best->place;
                sim.apply(Command::follow(static_cast<int32_t>(ledger::FollowKind::Place), followed_gid, true));
            }
        }

        sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Problems)));
        sim.apply(Command::set_speed(society::kLastSpeedIndex));
        sim.apply(Command::set_paused(false));

        int pauses = 0, slows = 0, followed_reports = 0;
        std::array<int, 16> by_kind{};
        double last_it = sim.society().interrupt.years;
        std::vector<std::string> headlines;

        const double end_y = start_y + 100.0;
        int guard = 0;
        while (sim.era_years() < end_y && guard++ < 50000) {
            sim.step();
            const Society &s = sim.society();
            if (s.interrupt.years != last_it && s.interrupt.years >= 0.0) {
                last_it = s.interrupt.years;
                if (s.interrupt.paused) ++pauses; else ++slows;
                if (s.interrupt.followed) ++followed_reports;
                if (s.interrupt.kind >= 0 && s.interrupt.kind < 16) ++by_kind[s.interrupt.kind];
                if (headlines.size() < 40) {
                    char buf[280];
                    std::snprintf(buf, sizeof(buf), "y%.1f [%s%s w=%.1f%s] %s",
                                  s.interrupt.years, kind_name(s.interrupt.kind),
                                  s.interrupt.paused ? " PAUSE" : " slow",
                                  s.interrupt.weight,
                                  s.interrupt.followed ? " FOLLOWED" : "",
                                  s.interrupt.text.c_str());
                    headlines.push_back(buf);
                }
            }
            if (sim.paused()) sim.apply(Command::set_paused(false));
        }

        const auto &feed = sim.society().news.feed;
        int summaries = 0;
        for (const auto &it : feed) summaries += it.summary ? 1 : 0;
        std::printf("\n=== %s ===\n", label);
        std::printf("  start: y%.0f, pop=%.0f, places=%zu, peoples=%zu -> end: y%.0f, pop=%.0f, places=%zu, record+%d\n",
                    start_y, pop0, groups0, peoples0, sim.era_years(), sim.society().population(),
                    sim.society().groups.size(), sim.society().next_record - rec0);
        if (followed_gid >= 0) {
            std::printf("  followed village: id=%d (%s), followed reports=%d\n",
                        followed_gid, followed_place.c_str(), followed_reports);
        }
        std::printf("  interrupts/century: %d pauses, %d slows (total %d), feed=%zu (%d summaries)\n  by kind:",
                    pauses, slows, pauses + slows, feed.size(), summaries);
        for (int k = 0; k < 16; ++k) if (by_kind[k] > 0) std::printf(" %s=%d", kind_name(k), by_kind[k]);
        std::printf("\n");
        for (const std::string &h : headlines) std::printf("    %s\n", h.c_str());
        std::printf("  sample feed summaries (newest up to 6):\n");
        int shown = 0;
        for (auto it = feed.rbegin(); it != feed.rend() && shown < 6; ++it) {
            if (it->summary) {
                std::printf("    y%.1f [x%d] %s\n", it->years, it->count, it->title.c_str());
                ++shown;
            }
        }
        std::fflush(stdout);
    };

    {
        Simulation s;
        committed_world(s);
        run_century("Early (near_life y0->y100)", s);
    }
    {
        Simulation s;
        std::string err;
        REQUIRE(load_file(s, root + "peoples_apart_y600.societas", err));
        run_century("Middle (peoples_apart_y600)", s);
    }
    {
        Simulation s;
        std::string err;
        REQUIRE(load_file(s, root + "planetwide_seed1_y1300.societas", err));
        run_century("Planetwide (planetwide_seed1_y1300)", s);
    }
    {
        Simulation s;
        std::string err;
        REQUIRE(load_file(s, root + "planetwide_seed1_y1300.societas", err));
        run_century("Planetwide + Followed Village", s, true);
    }
}
