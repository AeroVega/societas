// A bigger hand (sprint 10): shaping the land and laying bare salt.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

// The made-up land's normals as the simulation keeps them (half floats).
struct Normals {
    std::vector<uint16_t> temp, rain;
    explicit Normals(const Land &l) {
        for (float t : l.temp) temp.push_back(float_to_half(t));
        for (float r : l.rain) rain.push_back(float_to_half(r));
    }
};

void rebuild(const Land &l, const Normals &n, const Society &s, SocietyWorld &w) {
    w.build(l.grid, l.elev, 0.0, Land::R, 7, n.temp, n.rain, l.home, s.diversions, revealed_cells(s));
}

// One stroke, as the simulation makes it: plan, pay, change the land, rebuild.
bool stroke(Land &l, Normals &n, Society &s, SocietyWorld &w, const Species &sp, int cell, bool raise, double step,
            ShapePlan *out = nullptr) {
    const ShapePlan plan = plan_shape(s, w, l.grid->center(cell), raise, step);
    if (out) *out = plan;
    const std::vector<float> flow_before = w.drainage().flow_km3;
    if (!shape_land(s, w, sp, plan, l.elev, n.temp, s.season_start_years)) return false;
    rebuild(l, n, s, w);
    land_shaped(s, w, sp, s.season_start_years, &flow_before);
    return true;
}

double area_km2(const Land &l, int c) { return l.grid->area(c) * Land::R * Land::R; }

}  // namespace

TEST_CASE("the land brush: one district and its ring, charged by the ground moved, once") {
    Land l;
    Normals n(l);
    SocietyWorld w;
    rebuild(l, n, Society{}, w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.mana = 10000.0;
    const int c0 = l.at(0.0, 0.0);
    ShapePlan plan;
    REQUIRE(stroke(l, n, s, w, sp, c0, true, 100.0, &plan));
    CHECK(plan.cells.size() == 7);
    CHECK(plan.cells.front() == c0);
    CHECK(l.elev[c0] == doctest::Approx(300.0));
    double expected = area_km2(l, c0) * 100.0;
    for (size_t i = 1; i < plan.cells.size(); ++i) {
        CHECK(l.elev[plan.cells[i]] == doctest::Approx(250.0));
        expected += area_km2(l, plan.cells[i]) * 50.0;
    }
    CHECK(plan.moved_km2m == doctest::Approx(expected));
    CHECK(plan.cost == doctest::Approx(expected / ground::kKm2MPerMana));
    CHECK(s.mana == doctest::Approx(10000.0 - plan.cost));
    REQUIRE(s.land_edits.size() == 1);
    CHECK(count(s, RecordKind::Ground) == 1);
    const RecordEntry *e = last_of(s, RecordKind::Ground);
    REQUIRE(e != nullptr);
    CHECK(e->title.rfind("Ground raised at", 0) == 0);
    CHECK(s.land_edits[0].record == e->id);
    // A higher district is cooler (6.5 C a km).
    CHECK(half_to_float(n.temp[c0]) == doctest::Approx(15.0 - 0.65).epsilon(0.01));
}

TEST_CASE("the same change in smaller strokes costs the same; raising and cutting back are each paid for") {
    auto fresh = [](Land &l, Normals &n, SocietyWorld &w, Society &s, Species &sp) {
        n = Normals(l);
        rebuild(l, n, Society{}, w);
        sp = species_at(l);
        s = farming_society(w, sp);
        s.mana = 10000.0;
    };
    Land a, b;
    Normals na(a), nb(b);
    SocietyWorld wa, wb;
    Society sa, sb;
    Species spa, spb;
    fresh(a, na, wa, sa, spa);
    fresh(b, nb, wb, sb, spb);
    const int c0 = a.at(100.0, 50.0);
    REQUIRE(stroke(a, na, sa, wa, spa, c0, true, 100.0));
    REQUIRE(stroke(b, nb, sb, wb, spb, c0, true, 50.0));
    REQUIRE(stroke(b, nb, sb, wb, spb, c0, true, 50.0));
    CHECK(a.elev == b.elev);
    CHECK(10000.0 - sa.mana == doctest::Approx(10000.0 - sb.mana).epsilon(1e-9));
    // Four strokes of 25 m: still the same.
    Land c;
    Normals nc(c);
    SocietyWorld wc;
    Society sc;
    Species spc;
    fresh(c, nc, wc, sc, spc);
    for (int i = 0; i < 4; ++i) REQUIRE(stroke(c, nc, sc, wc, spc, c0, true, 25.0));
    CHECK(10000.0 - sc.mana == doctest::Approx(10000.0 - sa.mana).epsilon(1e-9));
    // Cutting it back costs as much again: the land is as it was, the mana isn't.
    const double one = 10000.0 - sa.mana;
    REQUIRE(stroke(a, na, sa, wa, spa, c0, false, 100.0));
    CHECK(10000.0 - sa.mana == doctest::Approx(2.0 * one));
    Land untouched;
    CHECK(a.elev == untouched.elev);
    CHECK(land_changes(sa).empty());
    CHECK(sa.land_edits.size() == 2);
}

TEST_CASE("a stroke refused changes nothing: not enough mana, the sea, beyond the known land") {
    Land l;
    Normals n(l);
    SocietyWorld w;
    rebuild(l, n, Society{}, w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    const std::vector<float> before = l.elev;
    const auto temps = n.temp;
    // Not enough mana.
    s.mana = 1.0;
    ShapePlan plan;
    CHECK_FALSE(stroke(l, n, s, w, sp, l.at(0.0, 0.0), true, 100.0, &plan));
    CHECK(plan.valid);
    CHECK_FALSE(plan.affordable);
    CHECK(s.mana == 1.0);
    // The sea, and land the people don't know.
    s.mana = 10000.0;
    CHECK_FALSE(stroke(l, n, s, w, sp, l.at(2100.0, 0.0), true, 100.0, &plan));
    CHECK_FALSE(plan.valid);
    CHECK(plan.reason.find("sea") != std::string::npos);
    CHECK_FALSE(stroke(l, n, s, w, sp, l.at(900.0, 0.0), false, 100.0, &plan));
    CHECK_FALSE(plan.valid);
    CHECK(plan.reason.find("know") != std::string::npos);
    CHECK(l.elev == before);
    CHECK(n.temp == temps);
    CHECK(s.mana == 10000.0);
    CHECK(s.land_edits.empty());
    CHECK(count(s, RecordKind::Ground) == 0);
    // A preview alone (the plan) changes nothing either.
    ByteWriter w1, w2;
    s.save(w1);
    (void)plan_shape(s, w, l.grid->center(l.at(0.0, 0.0)), true, 200.0);
    s.save(w2);
    CHECK(w1.bytes() == w2.bytes());
}

TEST_CASE("the land brush stays local: a height bound, the shore, and a cap on the districts changed") {
    Land l;
    Normals n(l);
    SocietyWorld w;
    rebuild(l, n, Society{}, w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.mana = 1e9;
    const int c0 = l.at(0.0, 0.0);
    // Raised again and again, it stops kMaxChangeM above Part 1's height.
    ShapePlan plan;
    int strokes = 0;
    while (stroke(l, n, s, w, sp, c0, true, 200.0, &plan) && strokes < 20) ++strokes;
    CHECK(strokes == 3);  // 200 + 200 + 100
    CHECK(l.elev[c0] == doctest::Approx(200.0 + ground::kMaxChangeM));
    CHECK_FALSE(plan.valid);
    CHECK(plan.reason.find("as high") != std::string::npos);
    // Cut down, it stops at the shore: land is never cut into the sea.
    Land low;
    for (int c = 0; c < low.grid->cell_count(); ++c)
        if (low.on_land(c)) low.elev[c] = 60.0f;
    Normals nl(low);
    SocietyWorld wl;
    rebuild(low, nl, Society{}, wl);
    Society sl = farming_society(wl, sp);
    sl.mana = 1e9;
    REQUIRE(stroke(low, nl, sl, wl, sp, c0, false, 200.0, &plan));
    CHECK(plan.limited);
    CHECK(low.elev[c0] == doctest::Approx(ground::kShoreM));
    for (int c = 0; c < low.grid->cell_count(); ++c) CHECK((low.elev[c] > 0.0f) == (Land().elev[c] > 0.0f));
    // Strokes all over the known land: never more than kMaxCells districts changed.
    s = farming_society(w, sp);
    s.mana = 1e9;
    s.known_km = 1600.0;
    Land fresh_land;
    l = fresh_land;
    n = Normals(l);
    rebuild(l, n, s, w);
    int refused = 0;
    for (double x = -1400.0; x <= 1400.0; x += 330.0)
        for (double y = -1400.0; y <= 1400.0; y += 330.0) {
            const int c = l.at(x, y);
            if (!l.on_land(c)) continue;
            if (!stroke(l, n, s, w, sp, c, true, 50.0, &plan)) {
                if (plan.valid || plan.reason.find("at most") != std::string::npos) ++refused;
            }
            CHECK(static_cast<int>(land_changes(s).size()) <= ground::kMaxCells);
        }
    CHECK(refused > 0);
    CHECK(static_cast<int>(land_changes(s).size()) <= ground::kMaxCells);
    // Changed ground can still be changed again (or put back).
    REQUIRE(!s.land_edits.empty());
    CHECK(stroke(l, n, s, w, sp, s.land_edits.front().center, false, 50.0, &plan));
}

TEST_CASE("shaped land rebuilds what follows from it: crossing, drainage, warmth") {
    Land l;
    // A ridge 1,600 m high across the land.
    l.band(330.0, 280.0, [&](int c) { l.elev[c] = 1600.0f; });
    Normals n(l);
    SocietyWorld w;
    rebuild(l, n, Society{}, w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.known_km = 800.0;
    s.mana = 1e9;
    const int ridge = l.at(330.0, 0.0);
    REQUIRE(l.elev[ridge] == 1600.0f);
    const double before = w.travel(ridge);
    ShapePlan plan;
    REQUIRE(stroke(l, n, s, w, sp, ridge, false, 200.0, &plan));
    REQUIRE(stroke(l, n, s, w, sp, ridge, false, 200.0, &plan));
    CHECK(w.travel(ridge) < before);
    CHECK(plan.days_after == doctest::Approx(w.travel(ridge)).epsilon(1e-6));  // the preview's crossing is what the land gives
    // The drainage is rebuilt from the new land.
    std::vector<float> temps;
    for (uint16_t t : n.temp) temps.push_back(half_to_float(t));
    std::vector<float> rains;
    for (uint16_t r : n.rain) rains.push_back(half_to_float(r));
    const Drainage fresh = build_drainage(*l.grid, l.elev, 0.0, temps, rains, Land::R);
    CHECK(w.drainage().fingerprint() == fresh.fingerprint());
    CHECK(half_to_float(n.temp[ridge]) == doctest::Approx(15.0 + 0.0065 * 400.0).epsilon(0.01));
}

TEST_CASE("the land brush through the simulation: charged once, saved, reopened and replayed the same") {
    auto committed = [](Simulation &sim) {
        WorldConfig cfg;
        cfg.seed = 3;
        cfg.use_presets = true;
        cfg.grid_level = 7;
        cfg.climate_level = 5;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::of(CommandType::Commit));
        REQUIRE(sim.locked());
        sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
        sim.apply(Command::set_speed(society::kLastSpeedIndex));
        sim.apply(Command::set_paused(false));
    };
    auto run_years = [](Simulation &sim, double years) {
        const double end = sim.time_years() + years;
        while (sim.time_years() < end) {
            if (sim.paused()) sim.apply(Command::set_paused(false));
            sim.step();
        }
    };
    Simulation a;
    committed(a);
    run_years(a, 30.0);
    const Vec3 at = a.species().origin;
    const int c0 = a.grid().cell_at(at);
    const ShapePlan plan = a.plan_shape(at, true, ground::kMinStepM);
    REQUIRE(plan.valid);
    INFO("mana " << a.society().mana << ", cost " << plan.cost);
    REQUIRE(plan.affordable);
    const uint64_t before_hash = a.state_hash();
    (void)a.plan_shape(at, false, 200.0);  // previews change nothing
    (void)a.plan_reveal(at);
    CHECK(a.state_hash() == before_hash);
    const double mana = a.society().mana;
    const float h = a.elevation()[c0];
    const uint64_t view_key = a.society_view().key;
    a.apply(Command::shape_land(at, true, ground::kMinStepM));
    // The view (rivers, Texture G) is drawn again from the new ground at once,
    // without waiting for a season to pass.
    CHECK(a.society_view().key != view_key);
    CHECK(a.elevation()[c0] == doctest::Approx(h + ground::kMinStepM));
    CHECK(a.society().mana == doctest::Approx(mana - plan.cost));
    CHECK(a.society().land_edits.size() == 1);
    CHECK(a.land_serial() == 1);
    // The world the people live on follows the land.
    CHECK(a.society_world().elevation()[c0] == a.elevation()[c0]);
    // Saved and reopened, it goes on exactly as the original.
    const std::vector<uint8_t> bytes = a.save();
    Simulation b;
    std::string error;
    REQUIRE(b.load(bytes.data(), bytes.size(), error));
    CHECK(b.state_hash() == a.state_hash());
    // Another simulation's grid and world are never taken for this one's.
    CHECK(b.grid_generation() != a.grid_generation());
    CHECK(b.society_world().generation() != a.society_world().generation());
    CHECK(b.society().land_edits.size() == 1);
    CHECK(b.elevation()[c0] == a.elevation()[c0]);
    run_years(a, 25.0);
    run_years(b, 25.0);
    CHECK(b.state_hash() == a.state_hash());
    // Replayed from the same seed and commands, the same.
    Simulation c;
    committed(c);
    run_years(c, 30.0);
    c.apply(Command::shape_land(at, true, ground::kMinStepM));
    run_years(c, 25.0);
    CHECK(c.state_hash() == a.state_hash());
}

namespace {

// A dry tableland (beyond x = 470 km: 150 mm of rain, hot) with a closed
// hollow at (700, 0), and a wet one at (-600, 0).
struct SaltLand {
    Land l;
    int dry_hollow = -1, wet_hollow = -1, dry_flat = -1;
    SaltLand() {
        for (int c = 0; c < l.grid->cell_count(); ++c)
            if (l.on_land(c)) {
                l.elev[c] = static_cast<float>(300.0 + 0.05 * std::fabs(l.y(c)));
                if (l.x(c) > 470.0) {
                    // A dry tableland a step above the rest, so the wet land's rivers don't run into it.
                    l.elev[c] = static_cast<float>(700.0 + 0.05 * std::fabs(l.y(c)));
                    l.rain[c] = 150.0f;
                    l.temp[c] = 24.0f;
                }
            }
        dry_hollow = l.at(700.0, 0.0);
        wet_hollow = l.at(-600.0, 0.0);
        dry_flat = l.at(700.0, 450.0);
        l.elev[dry_hollow] = 640.0f;
        l.elev[wet_hollow] = 240.0f;
        l.rain[wet_hollow] = 900.0f;
        for (int e = l.grid->neighbor_begin(wet_hollow); e < l.grid->neighbor_end(wet_hollow); ++e)
            l.rain[l.grid->neighbor(e)] = 900.0f;
    }
};

}  // namespace

TEST_CASE("salt laid bare only where the planet holds it: a dry closed hollow, not a wet one or open ground") {
    SaltLand sl;
    Land &l = sl.l;
    Normals n(l);
    SocietyWorld w;
    rebuild(l, n, Society{}, w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.mana = 100.0;
    s.known_km = people::kMaxKnownKm;  // sprint 12: the tools reach the known land; these places are in it
    REQUIRE(w.drainage().filled_m[sl.dry_hollow] - l.elev[sl.dry_hollow] >= ground::kHollowM);
    REQUIRE_FALSE(w.land(sl.dry_hollow).salt);
    // Unsupported: refused, free, nothing made.
    for (const int c : {sl.wet_hollow, sl.dry_flat}) {
        const RevealPlan p = plan_reveal(s, w, l.grid->center(c));
        INFO(p.reason);
        CHECK_FALSE(p.valid);
        CHECK_FALSE(reveal_salt(s, w, sp, p, 0.0));
    }
    {
        // Wet: a fresh lake stands in it, or rain washes the salt away.
        const std::string why = plan_reveal(s, w, l.grid->center(sl.wet_hollow)).reason;
        CHECK((why.find("too wet") != std::string::npos || why.find("fresh") != std::string::npos));
    }
    CHECK(plan_reveal(s, w, l.grid->center(sl.dry_flat)).reason.find("drains away") != std::string::npos);
    CHECK(plan_reveal(s, w, l.grid->center(l.at(2100.0, 0.0))).reason.find("sea") != std::string::npos);
    CHECK(s.mana == 100.0);
    CHECK(s.deposits.empty());
    // Supported: the reason names the hollow and the dry climate.
    const RevealPlan p = plan_reveal(s, w, l.grid->center(sl.dry_hollow));
    INFO(p.reason);
    REQUIRE(p.valid);
    CHECK(p.reason.find("closed hollow") != std::string::npos);
    CHECK(p.rain_mm < p.pet_mm);
    REQUIRE(reveal_salt(s, w, sp, p, 0.0));
    rebuild(l, n, s, w);
    CHECK(s.mana == doctest::Approx(100.0 - ground::kRevealCost));
    CHECK(w.land(sl.dry_hollow).salt);
    CHECK(count(s, RecordKind::Deposit) == 1);
    // Twice: refused, free.
    const RevealPlan again = plan_reveal(s, w, l.grid->center(sl.dry_hollow));
    CHECK_FALSE(again.valid);
    CHECK(again.already);
    // Saved and loaded, it is still there.
    ByteWriter wr;
    s.save(wr);
    Society copy;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(copy.load(rd, l.grid->cell_count()));
    REQUIRE(copy.deposits.size() == 1);
    CHECK(copy.deposits[0].cell == sl.dry_hollow);
    SocietyWorld w2;
    rebuild(l, n, copy, w2);
    CHECK(w2.land(sl.dry_hollow).salt);
}

TEST_CASE("salt readings distinguish local access, empty stores and trade from a change to the land") {
    SaltLand sl;
    Land &l = sl.l;
    Normals n(l);
    SocietyWorld w;
    rebuild(l, n, Society{}, w);
    Society s = farming_society(w, species_at(l));
    s.mana = 1000.0;
    s.known_km = people::kMaxKnownKm;
    const int c = sl.dry_hollow;
    int beside = -1;
    for (int e = l.grid->neighbor_begin(c); e < l.grid->neighbor_end(c); ++e)
        if (w.land(l.grid->neighbor(e)).settle) beside = l.grid->neighbor(e);
    REQUIRE(beside >= 0);
    add_group(s, w, beside, 600.0, 0.5);
    const int yard = s.groups.back().id;
    add_group(s, w, l.at(0.0, 0.0), 1000.0, 1.0);
    const int buyer = s.groups.back().id;
    Group &supplier = *s.group(yard);
    s.group(buyer)->extent.push_back(c);  // territory alone brings no salt to their home
    CHECK_FALSE(read_salt(s, w, -1).valid);
    CHECK(read_salt(s, w, yard).source == -1);
    CHECK(read_salt(s, w, buyer).source == -1);
    const ResourcePlan add = plan_resource(s, w, ResourceKind::Salt, -1, true, l.grid->center(c), 0, 0, yard, 0);
    REQUIRE(add.valid);
    REQUIRE(add.salt_access.size() == 1);
    CHECK(add.salt_access[0].group == yard);
    CHECK_FALSE(add.salt_access[0].before);
    CHECK(add.salt_access[0].after);
    CHECK(read_salt(s, w, yard).source == -1);  // preview did not change geography
    REQUIRE(edit_resource(s, w, add, 0));
    CHECK(s.record.back().effect.find("gains a local source of salt") != std::string::npos);
    w.swap_sources(source_edits(s), add.cells);
    const SaltReading first = read_salt(s, w, yard);
    CHECK_FALSE(first.here);
    CHECK(first.source == c);
    CHECK(first.stock == 0.0);
    CHECK(first.made == 0.0);
    CHECK_FALSE(plan_resource(s, w, ResourceKind::Salt, -1, true, l.grid->center(c), 0, 0, yard, 0).valid);
    constexpr int salt = economy::kSalt;
    supplier.econ.stock[salt] = 4.0;
    supplier.econ.flow.write().season_made[salt] = 10.0;
    supplier.econ.flow.write().season_river_out[salt] = 2.0;
    supplier.econ.flow.write().season_used[salt] = 3.0;
    Route trail;
    trail.from = yard;
    trail.to = buyer;
    trail.good = salt;
    trail.arrived_last = trail.total = 1.5;
    s.routes.push_back(trail);
    const ResourcePlan remove = plan_resource(s, w, ResourceKind::Salt, -1, false, l.grid->center(c), 0, 0, yard, 0);
    REQUIRE(remove.valid);
    CHECK(std::any_of(remove.salt_access.begin(), remove.salt_access.end(), [yard](const auto &a) {
        return a.group == yard && a.before && !a.after;
    }));
    REQUIRE(remove.affected.size() == 1);
    CHECK(remove.affected[0].group == buyer);
    CHECK(remove.affected[0].maybe);
    REQUIRE(edit_resource(s, w, remove, 0));
    CHECK(s.record.back().effect.find("loses local access to salt") != std::string::npos);
    w.swap_sources(source_edits(s), remove.cells);
    const auto gone = read_salt(s, w, yard);
    CHECK(gone.source == -1);
    CHECK(gone.stock == 4.0);
    CHECK(gone.made == 10.0);
    CHECK(gone.sent == 2.0);
    CHECK(gone.used == 3.0);
    CHECK_FALSE(plan_resource(s, w, ResourceKind::Salt, -1, false, l.grid->center(c), 0, 0, yard, 0).valid);
    s.routes.front().open = false;
    s.routes.front().closed_why = "The way is closed by war.";
    const auto blocked = read_salt(s, w, buyer);
    CHECK(blocked.source == -1);
    CHECK(blocked.closed_why == "The way is closed by war.");
}

// Sprint 12 (review A3): laying bare salt no longer rebuilds the planet's
// drainage; the world it leaves is the one a full rebuild gives.
TEST_CASE("salt laid bare keeps the drainage and gives the world a full rebuild would") {
    SaltLand sl;
    Land &l = sl.l;
    Normals n(l);
    SocietyWorld full, kept;
    const std::vector<int32_t> salt = {sl.dry_hollow};
    Society none;
    rebuild(l, n, none, kept);
    const uint64_t before = kept.generation();
    const std::vector<float> flow = kept.drainage().flow_km3;
    kept.set_salt(salt);
    full.build(l.grid, l.elev, 0.0, Land::R, 7, n.temp, n.rain, l.home, {}, salt);
    CHECK(kept.generation() != before);
    CHECK(kept.drainage().flow_km3 == flow);
    CHECK(kept.land(sl.dry_hollow).salt);
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        const LandYield &a = kept.land(c), &b = full.land(c);
        if (a.salt != b.salt || a.forage != b.forage || a.fields != b.fields || a.herd != b.herd) {
            FAIL_CHECK("cell " << c << " differs");
            break;
        }
    }
}

TEST_CASE("salt laid bare beside a village is used, and the record traces it back; far away it lies unused") {
    SaltLand sl;
    Land &l = sl.l;
    Normals n(l);
    SocietyWorld w;
    rebuild(l, n, Society{}, w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.mana = 100.0;
    add_group(s, w, l.at(0.0, 0.0), 1500.0, 1.0);
    // A village next to the hollow.
    int beside = -1;
    for (int e = l.grid->neighbor_begin(sl.dry_hollow); e < l.grid->neighbor_end(sl.dry_hollow); ++e) {
        const int k = l.grid->neighbor(e);
        if (w.land(k).settle && !w.land(k).salt) beside = k;
    }
    REQUIRE(beside >= 0);
    add_group(s, w, beside, 600.0, 0.5);
    run(s, w, sp, 3.0);
    REQUIRE_FALSE(s.peoples.empty());
    CHECK_FALSE(s.peoples[0].salt);
    const RevealPlan p = plan_reveal(s, w, l.grid->center(sl.dry_hollow));
    REQUIRE(p.valid);
    REQUIRE(reveal_salt(s, w, sp, p, s.season_start_years));
    rebuild(l, n, s, w);
    land_shaped(s, w, sp, s.season_start_years);
    run(s, w, sp, 2.0);
    REQUIRE(s.deposits.size() == 1);
    REQUIRE(s.deposits[0].use_record >= 0);
    const RecordEntry *used = nullptr;
    for (const RecordEntry &e : s.record)
        if (e.id == s.deposits[0].use_record) used = &e;
    REQUIRE(used != nullptr);
    CHECK(used->cause_record == s.deposits[0].record);
    CHECK(used->title.rfind("Salt from", 0) == 0);

    // The same salt with no village within reach: it lies unused, and nothing says otherwise.
    SaltLand far;
    Normals nf(far.l);
    SocietyWorld wf;
    rebuild(far.l, nf, Society{}, wf);
    Society sf = farming_society(wf, sp);
    sf.mana = 100.0;
    add_group(sf, wf, far.l.at(-300.0, 0.0), 1500.0, 1.0);
    const RevealPlan pf = plan_reveal(sf, wf, far.l.grid->center(far.dry_hollow));
    REQUIRE(pf.valid);
    REQUIRE(reveal_salt(sf, wf, sp, pf, 0.0));
    rebuild(far.l, nf, sf, wf);
    run(sf, wf, sp, 30.0);
    REQUIRE(sf.deposits.size() == 1);
    bool near = false;
    for (const Group &g : sf.groups) near = near || wf.distance_km(g.cell, far.dry_hollow) < 150.0;
    if (!near) CHECK(sf.deposits[0].use_record < 0);
}

TEST_CASE("neither tool bypasses the other: salt isn't revealed in ground the player reshaped") {
    SaltLand sl;
    Land &l = sl.l;
    Normals n(l);
    SocietyWorld w;
    rebuild(l, n, Society{}, w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.known_km = 1600.0;
    s.mana = 1e6;
    // Dig a hollow in dry ground: it is the player's, not the planet's.
    REQUIRE(stroke(l, n, s, w, sp, sl.dry_flat, false, 200.0));
    const RevealPlan p = plan_reveal(s, w, l.grid->center(sl.dry_flat));
    CHECK_FALSE(p.valid);
    CHECK(p.reason.find("reshaped") != std::string::npos);
    // Ground beside the real hollow reshaped: its salt is no longer plain to see either.
    int beside = l.grid->neighbor(l.grid->neighbor_begin(sl.dry_hollow));
    REQUIRE(stroke(l, n, s, w, sp, beside, true, 25.0));
    CHECK_FALSE(plan_reveal(s, w, l.grid->center(sl.dry_hollow)).valid);
}

TEST_CASE("a notch through a ridge brings two peoples within reach: the route through it is told and traced back") {
    Land l;
    // A ridge two districts thick across the whole land, 1,900 m high,
    // between two peoples 2,900 km apart (a district here is a day's walk).
    l.band(0.0, 200.0, [&](int c) { l.elev[c] = 1900.0f; });
    Normals n(l);
    SocietyWorld w;
    rebuild(l, n, Society{}, w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.known_km = 1600.0;
    s.mana = 1e6;
    add_people(s, l.home, "Folk");
    const int a = l.at(-1380.0, 0.0), b = l.at(1380.0, 0.0);
    add_people(s, l.grid->center(b), "Beyond");
    add_group(s, w, a, 1500.0, 1.0, 0);
    add_group(s, w, b, 1500.0, 1.0, 1);
    w.search({a}, 80.0);
    const double before = w.searched_cost(b);
    std::printf("notch test: route before %.1f days\n", before);
    REQUIRE(before > peoples::kContactCost);
    run(s, w, sp, 3.0);
    CHECK(s.contacts.empty());
    // The notch: the ridge district on the way between them, cut as deep as the brush allows.
    std::vector<int> ridge;
    w.search({a}, 80.0);
    for (int c : w.path_back(b))
        if (l.elev[c] > 1000.0f) ridge.push_back(c);
    REQUIRE(!ridge.empty());
    for (int c : ridge)
        for (int i = 0; i < 3; ++i) stroke(l, n, s, w, sp, c, false, 200.0);
    for (int c : ridge) CHECK(l.elev[c] <= 1900.0f - ground::kMaxChangeM + 1.0f);
    w.search({a}, 80.0);
    const double after = w.searched_cost(b);
    std::printf("notch test: route after %.1f days (%zu ridge districts cut)\n", after, ridge.size());
    CHECK(after < before);
    REQUIRE(after <= peoples::kContactCost);
    run(s, w, sp, 3.0);
    REQUIRE(s.contacts.size() == 1);
    const Contact &k = s.contacts[0];
    bool through = false;
    for (int c : ridge) through = through || std::find(k.path.begin(), k.path.end(), c) != k.path.end();
    CHECK(through);
    const LandEdit &first = s.land_edits.front();
    bool told = false;
    for (const LandEdit &e : s.land_edits) told = told || e.route_record >= 0;
    REQUIRE(told);
    const RecordEntry *way = nullptr;
    for (const RecordEntry &e : s.record)
        if (e.title == "A way through the cut") way = &e;
    REQUIRE(way != nullptr);
    bool traced = false;
    for (const LandEdit &e : s.land_edits) traced = traced || way->cause_record == e.record;
    CHECK(traced);
    (void)first;
    // Without the notch, the same peoples never meet.
    Land l2;
    l2.band(0.0, 200.0, [&](int c) { l2.elev[c] = 1900.0f; });
    Normals n2(l2);
    SocietyWorld w2;
    rebuild(l2, n2, Society{}, w2);
    Society s2 = farming_society(w2, sp);
    add_people(s2, l2.home, "Folk");
    add_people(s2, l2.grid->center(b), "Beyond");
    add_group(s2, w2, a, 1500.0, 1.0, 0);
    add_group(s2, w2, b, 1500.0, 1.0, 1);
    run(s2, w2, sp, 6.0);
    CHECK(s2.contacts.empty());
}

TEST_CASE("ground raised in a river's way turns the water, and the stroke remembers where") {
    Land l;
    // A broad, shallow valley along the x axis, falling east to the sea: a river runs its length.
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (l.on_land(c)) {
            l.elev[c] = static_cast<float>(60.0 + 0.35 * (1650.0 - l.x(c)) + 0.2 * std::fabs(l.y(c)));
            l.rain[c] = 900.0f;
        }
    Normals n(l);
    SocietyWorld w;
    rebuild(l, n, Society{}, w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.mana = 1e6;
    const int c0 = l.at(110.0, 0.0);
    REQUIRE(w.drainage().river(c0));
    const double flow = w.drainage().flow_km3[c0];
    for (int i = 0; i < 3; ++i) REQUIRE(stroke(l, n, s, w, sp, c0, true, 200.0));
    // The river goes around the raised district (only its own rain runs off it now);
    // the stroke knows which districts' water it turned.
    INFO("flow " << flow << " -> " << w.drainage().flow_km3[c0]);
    CHECK(w.drainage().flow_km3[c0] < 0.5 * flow);
    bool lost = false;
    for (const LandEdit &e : s.land_edits) lost = lost || std::find(e.water_lost.begin(), e.water_lost.end(), c0) != e.water_lost.end();
    CHECK(lost);
    // Saved and loaded with it.
    ByteWriter wr;
    s.save(wr);
    Society copy;
    ByteReader rd(wr.bytes().data(), wr.bytes().size());
    REQUIRE(copy.load(rd, l.grid->cell_count()));
    CHECK(copy.land_edits.size() == s.land_edits.size());
    CHECK(copy.land_edits.front().water_lost == s.land_edits.front().water_lost);
}

// Sprint 11 (playtest): the hint shows where salt can be laid bare before
// the player picks a place: exactly the districts the rule itself accepts.
TEST_CASE("the salt hint marks exactly the districts where salt can be laid bare, and no others") {
    SaltLand sl;
    Land &l = sl.l;
    Normals n(l);
    SocietyWorld w;
    rebuild(l, n, Society{}, w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    s.mana = 100.0;
    // Sprint 12: the salt tool reaches the known land, so the hint looks as far.
    s.known_km = people::kMaxKnownKm;
    const double reach = s.known_km;
    const std::vector<int32_t> hint = reveal_candidates(s, w, reach);
    std::set<int32_t> marked(hint.begin(), hint.end());
    int accepted = 0, checked = 0;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (w.distance_km(w.home(), l.grid->center(c)) > reach) continue;
        ++checked;
        const bool valid = plan_reveal(s, w, l.grid->center(c)).valid;
        accepted += valid ? 1 : 0;
        INFO("cell " << c);
        CHECK(valid == (marked.count(c) == 1));
    }
    MESSAGE(hint.size() << " districts marked of " << checked << " within reach");
    CHECK(marked.count(sl.dry_hollow) == 1);
    CHECK(marked.count(sl.wet_hollow) == 0);
    CHECK(marked.count(sl.dry_flat) == 0);
    CHECK(accepted == static_cast<int>(hint.size()));
    // Laid bare, it is no longer offered.
    REQUIRE(reveal_salt(s, w, sp, plan_reveal(s, w, l.grid->center(sl.dry_hollow)), 0.0));
    rebuild(l, n, s, w);
    const std::vector<int32_t> after = reveal_candidates(s, w, reach);
    CHECK(std::find(after.begin(), after.end(), sl.dry_hollow) == after.end());
}

// Sprint 12 (owner's decision 2): ground raised across the wind wrings rain
// from the air on its windward side and leaves its lee drier, downwind too.
TEST_CASE("a ridge raised across the wind dries the lee side") {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 3;
    cfg.use_presets = true;
    cfg.grid_level = 7;
    cfg.climate_level = 5;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    const double end = sim.time_years() + 120.0;
    while (sim.time_years() < end) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
    }
    const HexGrid &g = sim.grid();
    const Vec3 at = sim.species().origin;
    const int c0 = g.cell_at(at);
    double east = 0.0, north = 0.0;
    sim.wind_at(at, east, north);
    REQUIRE(std::hypot(east, north) > 0.3);
    // Cells along the wind through the centre: upwind (k < 0) and downwind.
    auto step = [&](int c, double sign) {
        int best = -1;
        double most = 0.0;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const double along = sign * (g.neighbor_dir_east(e) * east + g.neighbor_dir_north(e) * north);
            if (along > most) {
                most = along;
                best = g.neighbor(e);
            }
        }
        return best;
    };
    std::vector<int> lee, windward;
    for (int c = c0, k = 0; k < 4 && c >= 0; ++k) lee.push_back(c = step(c, 1.0));
    windward.push_back(step(c0, -1.0));
    const auto rain = [&](int c) { return static_cast<double>(half_to_float(sim.normal_rain()[c])); };
    double lee_before = 0.0, wind_before = rain(windward[0]);
    for (int c : lee) lee_before += rain(c);
    // The tallest stroke the people's mana allows.
    double step_m = 0.0;
    for (double s : {ground::kMaxStepM, 100.0, 50.0, ground::kMinStepM}) {
        const ShapePlan p = sim.plan_shape(at, true, s);
        if (p.valid && p.affordable) {
            step_m = s;
            break;
        }
    }
    REQUIRE(step_m > 0.0);
    sim.apply(Command::shape_land(at, true, step_m));
    double lee_after = 0.0;
    for (int c : lee) lee_after += rain(c);
    MESSAGE("raised " << step_m << " m: windward " << wind_before << " -> " << rain(windward[0]) << " mm, lee (4 districts) "
                      << lee_before << " -> " << lee_after << " mm");
    CHECK(rain(windward[0]) > wind_before);
    CHECK(lee_after < lee_before);
    // A save carries the new rain, and a replay makes the same.
    const std::vector<uint8_t> bytes = sim.save();
    Simulation copy;
    REQUIRE(copy.load(bytes.data(), bytes.size(), error));
    CHECK(copy.normal_rain() == sim.normal_rain());
}

// Sprint 12 (owner's decision 3): every current tool reaches the known land,
// each by its own declared reach, and says why when pointed beyond it.
TEST_CASE("each tool reaches the known land and refuses beyond it with a reason") {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 3;
    cfg.use_presets = true;
    cfg.grid_level = 7;
    cfg.climate_level = 5;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    for (PlayerTool t : {PlayerTool::Rain, PlayerTool::ClearSkies, PlayerTool::MoveRiver, PlayerTool::ShapeLand,
                         PlayerTool::RevealSalt})
        CHECK(tool_reach(t) == ToolReach::KnownLand);
    // A land cell well beyond the known land.
    const Society &s = sim.society();
    const Vec3 home = sim.species().origin;
    int far = -1;
    for (int c = 0; c < sim.grid().cell_count() && far < 0; ++c) {
        const double km = angle_between(sim.grid().center(c), home) * sim.params().radius_km;
        if (km > s.known_km + 400.0 && km < s.known_km + 1500.0 && sim.elevation()[c] > s.sea_level_m) far = c;
    }
    REQUIRE(far >= 0);
    const Vec3 at = sim.grid().center(far);
    const ToolPreview rain = sim.preview_weather(WeatherTool::Rain, at);
    CHECK_FALSE(rain.valid);
    CHECK(rain.reason.find("Beyond the land the people know") != std::string::npos);
    CHECK(sim.plan_river(at).reason.find("Beyond the land the people know") != std::string::npos);
    CHECK(sim.plan_shape(at, true, ground::kDefaultStepM).reason.find("Beyond the land the people know") != std::string::npos);
    CHECK(sim.plan_reveal(at).reason.find("Beyond the land the people know") != std::string::npos);
    // Cast anyway: nothing happens, no mana is spent.
    const double mana = s.mana;
    const size_t events = s.events.size();
    sim.apply(Command::rain(at));
    sim.apply(Command::clear_skies(at));
    CHECK(s.mana == mana);
    CHECK(s.events.size() == events);
    // Within the known land the weather is cast as before.
    CHECK(sim.preview_weather(WeatherTool::Rain, home).valid);
}
