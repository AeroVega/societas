// When the rain stops: prosperity and dependence, local memory, responsive time,
// and paused physical onset. Controlled scenario tests following the plan in
// docs/sprints/when-the-rain-stops.md.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/myths.h"
#include "societas/sim/play.h"
#include "societas/sim/ruins.h"
#include "societas/sim/simulation.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;

namespace {

// A controlled dry valley at the origin (rain 320 mm, rain-limited farming),
// a downwind neighbor ~750 km east (exact center of Rain's echo: 3 * 250 km),
// a well-watered valley ~900 km north where withdrawal is harmless, and
// refuge land ~450 km south (within kMoveReach = 6 cells) for departing families.
struct RainValley {
    Land land{6};
    SocietyWorld world;
    Species sp;
    int valley_cell = -1;
    int downwind_cell = -1;
    int safe_cell = -1;
    int refuge_cell = -1;

    RainValley() {
        const int n = land.grid->cell_count();
        for (int c = 0; c < n; ++c) {
            if (!land.on_land(c)) continue;
            land.rain[c] = 160.0f;  // surrounding desert: dry and mostly empty
        }
        valley_cell = land.at(0.0, 0.0);
        downwind_cell = land.at(750.0, 0.0);
        safe_cell = land.at(0.0, 900.0);
        refuge_cell = land.at(0.0, -450.0);
        land.rain[valley_cell] = 320.0f;
        land.rain[downwind_cell] = 360.0f;
        land.rain[safe_cell] = 650.0f;
        land.rain[refuge_cell] = 560.0f;
        land.world(world);
        sp = species_at(land);
        sp.region_km = 1400.0;
    }

    Society start(int32_t &v_id, int32_t &d_id, int32_t &s_id) {
        Society s = farming_society(world, sp);
        s.mana = 500.0;
        s.known_km = 1400.0;
        const auto &yv = world.land(valley_cell);
        const auto &yd = world.land(downwind_cell);
        const auto &ys = world.land(safe_cell);
        People &p2 = add_people(s, land.grid->center(downwind_cell), "the Eastfolk");
        Group &v = add_group(s, world, valley_cell, std::max(100.0, yv.farm() * 0.85), 1.2, 0);
        v.name = "Dryvale";
        v.way = Way::Farming;
        v_id = v.id;
        Group &d = add_group(s, world, downwind_cell, std::max(100.0, yd.farm() * 0.85), 1.2, p2.id);
        d.name = "Leeward";
        d.way = Way::Farming;
        d_id = d.id;
        // Some twenty thousand on 360 mm of rain and no river live by wells (Phase 7). Without them
        // thirst and flux, not the rain, would decide what follows.
        d.culture.known.set(culture::kWells);
        d.culture.use[culture::kWells] = d.culture.heard[culture::kWells] = 1.0f;
        d.culture.from[culture::kWells] = d.people;
        Group &sf = add_group(s, world, safe_cell, std::max(100.0, ys.farm() * 0.45), 1.2, 0);
        sf.name = "Greenreach";
        sf.way = Way::Farming;
        s_id = sf.id;
        // Towns on a few hundred millimetres of rain and no river live by wells (Phase 7). Without
        // them thirst and flux, not the rain, would decide what follows.
        for (Group &g : s.groups) {
            g.culture.known.set(culture::kWells);
            g.culture.use[culture::kWells] = g.culture.heard[culture::kWells] = 1.0f;
            g.culture.from[culture::kWells] = g.people;
        }
        detail::Ctx x{s, world, sp, {}, 0.0};
        detail::refresh_outlooks(x);
        return s;
    }
};

void cast_rain_at(Society &s, SocietyWorld &w, const Species &sp, int cell, int turn = 0) {
    s.mana = std::max(s.mana, 200.0);
    // Eastward wind pushes Rain's dry echo 750 km east onto Leeward.
    REQUIRE(cast_weather(s, w, sp, WeatherTool::Rain, w.grid().center(cell), s.season_start_years, 1.0, 0.0, turn));
}

std::vector<uint8_t> save_society(const Society &s) {
    ByteWriter w;
    s.save(w);
    return w.bytes();
}

Society load_society(const std::vector<uint8_t> &bytes, int cells) {
    Society s;
    ByteReader r(bytes.data(), bytes.size());
    REQUIRE(s.load(r, cells));
    return s;
}

bool contains_player_word(const std::string &text) {
    std::string low = text;
    for (char &ch : low)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return low.find("player") != std::string::npos || low.find("god") != std::string::npos;
}

}  // namespace

TEST_CASE("when the rain stops: prosperity, exposure, wind turn, withdrawal and reload determinism") {
    RainValley rv;
    int32_t v_id = -1, d_id = -1, s_id = -1;
    Society base = rv.start(v_id, d_id, s_id);
    const std::vector<uint8_t> before_cast_save = save_society(base);

    // 1. Hands-off history from the saved start.
    Society hands_off = load_society(before_cast_save, rv.land.grid->cell_count());
    run(hands_off, rv.world, rv.sp, 30.0);

    // 2. Repeated-rain history from the same save.
    Society supported = load_society(before_cast_save, rv.land.grid->cell_count());
    for (int yr = 0; yr < 30; ++yr) {
        cast_rain_at(supported, rv.world, rv.sp, rv.valley_cell, 0);
        run(supported, rv.world, rv.sp, 0.5);
        cast_rain_at(supported, rv.world, rv.sp, rv.valley_cell, 0);
        run(supported, rv.world, rv.sp, 0.5);
    }

    const Group *gv = supported.group(v_id);
    const Group *gd = supported.group(d_id);
    const Group *gs = supported.group(s_id);
    REQUIRE(gv != nullptr);
    REQUIRE(gd != nullptr);
    REQUIRE(gs != nullptr);

    // Sustained surplus lets more people live in the valley than ordinary production can feed.
    const FoodExposure exp_v = food_exposure(supported, rv.world, *gv, supported.season_start_years);
    const FoodExposure exp_d = food_exposure(supported, rv.world, *gd, supported.season_start_years);
    const FoodExposure exp_s = food_exposure(supported, rv.world, *gs, supported.season_start_years);
    CHECK(gv->population > hands_off.group(v_id)->population * 2.0);
    CHECK(gv->population > exp_v.ordinary_food);
    CHECK(exp_v.rain_supported);
    CHECK(exp_v.exposed);
    CHECK(exp_v.stores_years > 0.75);  // stores still look healthy before renewal
    CHECK(exp_v.cushion_years > 0.5);
    CHECK(exp_v.downwind_harmed == d_id);
    CHECK(exp_v.downwind_loss_months < -1000.0);
    CHECK(exp_d.weather_downwind_months < -1000.0);
    CHECK(gd->population < hands_off.group(d_id)->population);  // downwind paid a real cost
    CHECK_FALSE(exp_s.exposed);                                 // safe valley is not exposed

    // Village speech reveals risk in the valley and dry air downwind, without awareness of the player.
    bool valley_spoke = false, downwind_spoke = false;
    for (const Voice &v : supported.voices) {
        CHECK_FALSE(contains_player_word(v.text));
        if (v.group == v_id && v.topic == VoiceTopic::Crowded) valley_spoke = true;
        if (v.group == d_id && v.topic == VoiceTopic::Dry) downwind_spoke = true;
    }
    CHECK(valley_spoke);
    CHECK(downwind_spoke);

    // 3. Save at the decision point just before renewal, then compare Renew, Turn wind, and Stop.
    const std::vector<uint8_t> decision_save = save_society(supported);

    const auto run_renew = [&]() {
        Society s = load_society(decision_save, rv.land.grid->cell_count());
        for (int yr = 0; yr < 5; ++yr) {
            cast_rain_at(s, rv.world, rv.sp, rv.valley_cell, 0);
            run(s, rv.world, rv.sp, 0.5);
            cast_rain_at(s, rv.world, rv.sp, rv.valley_cell, 0);
            run(s, rv.world, rv.sp, 0.5);
        }
        return s;
    };
    const auto run_turn = [&]() {
        Society s = load_society(decision_save, rv.land.grid->cell_count());
        for (int yr = 0; yr < 5; ++yr) {
            cast_rain_at(s, rv.world, rv.sp, rv.valley_cell, -1);
            run(s, rv.world, rv.sp, 0.5);
            cast_rain_at(s, rv.world, rv.sp, rv.valley_cell, -1);
            run(s, rv.world, rv.sp, 0.5);
        }
        return s;
    };
    const auto run_stop = [&]() {
        Society s = load_society(decision_save, rv.land.grid->cell_count());
        run(s, rv.world, rv.sp, 5.0);
        return s;
    };

    const Society renew = run_renew();
    const Society turned = run_turn();
    Society stopped_5 = run_stop();

    // Renew keeps the valley fed but hurts downwind further; turning the wind spares downwind.
    CHECK(renew.group(v_id)->hunger < 0.02);
    CHECK(turned.group(v_id)->hunger < 0.02);
    CHECK(turned.group(d_id)->population > renew.group(d_id)->population);
    CHECK(turned.group(d_id)->stores / turned.group(d_id)->population >
          renew.group(d_id)->stores / renew.group(d_id)->population);
    // (With water from wells, neither history leaves them hungry; the stores above tell them apart.)
    CHECK(turned.group(d_id)->hunger <= renew.group(d_id)->hunger);

    // Stopping drains reserves, tightens rations, drives departing families to new settlements,
    // and lets the downwind community recover over a generation.
    CHECK(stopped_5.group(v_id)->stores / stopped_5.group(v_id)->population < exp_v.stores_years);
    CHECK(stopped_5.group(v_id)->population < renew.group(v_id)->population);
    CHECK(stopped_5.groups.size() >= supported.groups.size());  // who leaves is in the moves, below
    CHECK(count(stopped_5, RecordKind::Moved) > count(supported, RecordKind::Moved));

    Society stopped_gen = stopped_5;
    run(stopped_gen, rv.world, rv.sp, 25.0);
    CHECK(stopped_gen.group(d_id)->population > supported.group(d_id)->population);
    CHECK(stopped_gen.group(d_id)->stores / stopped_gen.group(d_id)->population > exp_d.stores_years);

    // 4. Harmless withdrawal at Greenreach (ample ordinary yield): rain then stop causes no shortage.
    {
        Society safe_run = load_society(before_cast_save, rv.land.grid->cell_count());
        for (int yr = 0; yr < 4; ++yr) {
            cast_rain_at(safe_run, rv.world, rv.sp, rv.safe_cell, 0);
            run(safe_run, rv.world, rv.sp, 1.0);
        }
        const FoodExposure exp_before_stop = food_exposure(safe_run, rv.world, *safe_run.group(s_id), safe_run.season_start_years);
        CHECK_FALSE(exp_before_stop.exposed);
        run(safe_run, rv.world, rv.sp, 5.0);
        CHECK(safe_run.group(s_id)->hunger < 0.02);
        CHECK(safe_run.group(s_id)->population > base.group(s_id)->population);
    }

    // 5. Reload determinism: reloading the decision save reproduces the exact same outcomes.
    const Society renew_again = run_renew();
    const Society turn_again = run_turn();
    const Society stop_again = run_stop();
    CHECK(renew_again.group(v_id)->population == doctest::Approx(renew.group(v_id)->population));
    CHECK(renew_again.group(d_id)->population == doctest::Approx(renew.group(d_id)->population));
    CHECK(turn_again.group(d_id)->population == doctest::Approx(turned.group(d_id)->population));
    CHECK(stop_again.group(v_id)->population == doctest::Approx(stopped_5.group(v_id)->population));
    CHECK(stop_again.groups.size() == stopped_5.groups.size());
}

TEST_CASE("local memory: repeated rescues become stories of wet years, and downwind losses breed traced grievances") {
    RainValley rv;
    int32_t v_id = -1, d_id = -1, s_id = -1;
    Society s = rv.start(v_id, d_id, s_id);

    // Ensure the two peoples are in open contact across the valley and leeward ridge.
    Contact ct;
    ct.a = 0;
    ct.b = 1;
    ct.group_a = v_id;
    ct.group_b = d_id;
    ct.current = true;
    ct.cost = 4.0;
    ct.state = ContactState::Trading;
    s.contacts.push_back(ct);

    // Repeated rain casts over the dry valley -> wet-years story + downwind grievance.
    for (int yr = 0; yr < 4; ++yr) {
        cast_rain_at(s, rv.world, rv.sp, rv.valley_cell, 0);
        run(s, rv.world, rv.sp, 1.0);
    }

    bool wet_years_myth = false;
    for (const Myth &m : s.myths) {
        CHECK_FALSE(contains_player_word(m.story));
        if (m.people == 0 && m.kind == MythKind::Rain && m.title.find("wet years") != std::string::npos)
            wet_years_myth = true;
    }
    CHECK(wet_years_myth);
    CHECK(s.group(v_id)->culture.need[culture::kGranaries] > 0.0f);

    // Contact between Eastfolk (1, downwind loser) and Folk (0, upwind gainer) records a traced grievance.
    double leeward_grudge = 0.0;
    for (const Contact &c : s.contacts) {
        if ((c.a == 0 && c.b == 1) || (c.a == 1 && c.b == 0))
            leeward_grudge = (c.a == 1) ? c.culture.grudge_a : c.culture.grudge_b;
    }
    CHECK(leeward_grudge > 0.1);
    bool grievance_record = false;
    for (const RecordEntry &e : s.record) {
        if (e.kind == RecordKind::Contact && e.title.rfind("Bitter words", 0) == 0 && e.cause_record >= 0) {
            grievance_record = true;
            break;
        }
    }
    CHECK(grievance_record);
}

TEST_CASE("local memory: repeated floods teach survivors to rebuild above the flood line") {
    // A sloped continent with wet uplands feeding a floodplain river (same layout as memory_test).
    Land l{6};
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (!l.on_land(c)) continue;
        const double x = l.x(c);
        l.elev[c] = static_cast<float>(200.0 + 0.3 * (1700.0 - x));
        l.rain[c] = x < -200.0 ? 1400.0f : 260.0f;
    }
    SocietyWorld world;
    l.world(world);
    Species sp = species_at(l);
    Society s = farming_society(world, sp);

    // Pick a floodplain river cell.
    int river_cell = -1;
    const Drainage &d = world.drainage();
    for (const int32_t c : d.order) {
        if (!d.river(c) || d.lake[c]) continue;
        const LandYield &y = world.land(c);
        if (y.settle && !y.coast && y.floodplain > 0.0 && y.floodplain >= 0.6 * y.farm()) {
            if (river_cell < 0 || d.basin_km2[c] > d.basin_km2[river_cell]) river_cell = c;
        }
    }
    REQUIRE(river_cell >= 0);
    Group &g = add_group(s, world, river_cell, 500.0, 1.0, 0);
    g.way = Way::Farming;
    const int32_t gid = g.id;

    // First mild flood (deaths < kFloodDeaths = 20): should NOT form a myth on its own.
    Problem p1;
    p1.id = s.next_problem++;
    p1.kind = ProblemKind::Flood;
    p1.stage = ProblemStage::Over;
    p1.began_years = 1.0;
    p1.crisis_years = 1.5;
    p1.deaths = 5.0;
    p1.groups = {gid};
    p1.place = g.place;
    p1.center = world.grid().center(river_cell);
    RecordEntry r1;
    r1.years = 1.0;
    r1.kind = RecordKind::Problem;
    r1.title = "The river floods at " + g.place;
    r1.has_place = true;
    r1.place = p1.center;
    p1.record = s.add(r1).id;
    {
        detail::Ctx x{s, world, sp, {}, 2.0};
        detail::flood_story(x, p1);
    }
    CHECK(s.myths.empty());
    CHECK_FALSE(s.group(gid)->above_flood());

    // Second mild flood within 30 years: repeated floods form a flood story, move survivors uphill,
    // leave an old village site, and build canal need.
    Problem p2 = p1;
    p2.id = s.next_problem++;
    p2.began_years = 6.0;
    p2.crisis_years = 6.5;
    p2.deaths = 4.0;
    RecordEntry r2 = r1;
    r2.years = 6.0;
    p2.record = s.add(r2).id;
    {
        detail::Ctx x{s, world, sp, {}, 7.0};
        detail::flood_story(x, p2);
    }
    CHECK(s.myths.size() == 1);
    CHECK(s.myths.back().kind == MythKind::Flood);
    CHECK(s.group(gid)->above_flood());
    CHECK(s.group(gid)->culture.need[culture::kCanals] > 0.0f);
    CHECK_FALSE(s.marks.empty());
}

TEST_CASE("responsive time: downwind warnings and migration at watched valleys draw attention while respecting overrides") {
    RainValley rv;
    int32_t v_id = -1, d_id = -1, s_id = -1;
    Society s = rv.start(v_id, d_id, s_id);
    s.attention = Attention::Problems;
    // Scale world population high so a small warning does not pass the global bar on its own.
    s.group(s_id)->population = 5000000.0;
    s.news.kind_counts[kInterruptWarning] = 10;
    s.news.last_kind_years[kInterruptWarning] = 1.0;
    s.news.kind_counts[kInterruptMove] = 10;
    s.news.last_kind_years[kInterruptMove] = 1.0;

    // Open a weather watch on Dryvale with a trace showing downwind food loss at Leeward.
    Watch w;
    w.record = 42;
    w.group = v_id;
    w.aim = Aim::Weather;
    w.state = 0;
    s.play.watches.push_back(w);
    WeatherTrace tr;
    tr.record = 42;
    tr.changes.push_back({v_id, rv.valley_cell, 2000.0, "Dryvale", 120.0, 0.0});
    tr.changes.push_back({d_id, rv.downwind_cell, 2000.0, "Leeward", 0.0, -80.0});
    s.weather_traces.push_back(tr);

    // 1. Warning at the downwind community draws attention back while the cast is open.
    {
        detail::Ctx ctx{s, rv.world, rv.sp, {}, 10.0};
        news::Event ev;
        ev.kind = kInterruptWarning;
        ev.text = "A dry year at Leeward";
        ev.group_id = d_id;
        ev.people = 2000.0;
        ev.has_place = true;
        ev.place = rv.world.grid().center(rv.downwind_cell);
        detail::notify_event(ctx, ev);
        CHECK(ctx.req.pause);
    }

    // 2. Respects Override::Never and Attention::Never.
    s.news.set_override(kInterruptWarning, news::Override::Never);
    {
        detail::Ctx ctx{s, rv.world, rv.sp, {}, 12.0};
        news::Event ev;
        ev.kind = kInterruptWarning;
        ev.text = "A dry year at Leeward";
        ev.group_id = d_id;
        ev.people = 2000.0;
        detail::notify_event(ctx, ev);
        CHECK_FALSE(ctx.req.pause);
    }
    s.news.set_override(kInterruptWarning, news::Override::Auto);

    // 3. Families departing from a watched community (child.parent == v_id) draw attention back.
    Group &migrant = add_group(s, rv.world, rv.refuge_cell, 500.0, 0.5, 0);
    migrant.parent = v_id;
    {
        detail::Ctx ctx{s, rv.world, rv.sp, {}, 15.0};
        news::Event ev;
        ev.kind = kInterruptMove;
        ev.text = "Some leave Dryvale after hunger";
        ev.group_id = migrant.id;
        ev.people = migrant.population;
        detail::notify_event(ctx, ev);
        CHECK(ctx.req.pause);
    }

    // 4. Paused physical onset: both Rain and Clear skies show immediately while paused,
    // while wet ground still waits for time to advance.
    WeatherEvent rain_ev;
    rain_ev.tool = WeatherTool::Rain;
    rain_ev.start_years = 10.0;
    rain_ev.end_years = 10.5;
    WeatherEvent clear_ev = rain_ev;
    clear_ev.tool = WeatherTool::ClearSkies;
    CHECK(event_shown(rain_ev, 10.0, 0.0) >= 0.4);
    CHECK(event_shown(clear_ev, 10.0, 0.0) >= 0.4);
    CHECK(event_ground_shown(rain_ev, 10.0, 0.0) == 0.0);
    CHECK(event_ground_shown(clear_ev, 10.0, 0.0) == 0.0);
}
