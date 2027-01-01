#include <cstdio>
#include <fstream>
#include <set>
#include <tuple>

#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/start.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::economy;

TEST_CASE("geology: a worked ridge, its trade and memory survive burial and reopening") {
    Land l;
    l.band(0, 140, [&](int c) { l.elev[c] = 1760; });
    SocietyWorld world;
    l.world(world);
    Species sp = species_at(l);
    Society s = farming_society(world, sp);
    s.challenges = {};
    s.known_km = 1500;
    int site = -1;
    for (int c : world.rings(l.at(0, 0), 10)) {
        auto rock = world.outcrop(c);
        if (rock.good == kCopper && rock.sign == kCopper && world.land(c).settle) {
            site = c;
            break;
        }
    }
    REQUIRE(site >= 0);
    auto &g = add_group(s, world, site, 500, 1);
    g.culture.known.reset().set(culture::kGranaries);
    g.culture.stone = g.culture.known;
    detail::Ctx x{s, world, sp, {}};
    CHECK(s.finds.empty());
    CHECK(g.econ.stock[kCopper] == 0);
    auto found = [&] {
        for (auto f : s.finds)
            if (f.cell == site && f.good == kCopper) return true;
        return false;
    };
    for (; !found() && s.season < 1000; ++s.season) {
        x.now = s.season * 0.25;
        detail::econ_crafts(x, g);
    }
    REQUIRE(found());
    CHECK(g.econ.year->used[kCopper] > 0);
    CHECK(std::any_of(s.record.begin(), s.record.end(), [](auto &e) {
        return e.title.find("Copper near") == 0 && e.effect.find("cutting tools") != std::string::npos;
    }));
    CHECK(std::any_of(s.voices.begin(), s.voices.end(), [](auto &v) {
        return v.text.find("copper") != std::string::npos;
    }));
    for (int i = 0; i < 5; ++i) detail::econ_crafts(x, g);
    const int other = l.grid->neighbor(l.grid->neighbor_begin(site));
    add_group(s, world, other, 350, 1);
    detail::seasonal_trade(x);
    CHECK(s.groups.back().econ.year->in[kCopper] > 0);
    CHECK(s.groups.front().econ.year->out[kCopper] > 0);
    ByteWriter w;
    s.save(w);
    ByteReader r(w.bytes().data(), w.bytes().size());
    Society copy;
    REQUIRE(copy.load(r, l.grid->cell_count()));
    REQUIRE(copy.finds.size() == s.finds.size());
    CHECK(r.at_end());
    ByteWriter again;
    copy.save(again);
    CHECK(w.bytes() == again.bytes());

    LandEdit ed;
    ed.cells = {site};
    ed.delta_m = {200};
    s.land_edits.push_back(ed);
    l.elev[site] += 200;
    l.world(world);
    world.set_overburden(s);
    CHECK(world.outcrop(site).good == kCopper);
    CHECK(world.outcrop(site).sign == -1);
    CHECK(found());
    ed.delta_m = {-200};
    s.land_edits.push_back(ed);
    l.elev[site] -= 200;
    l.world(world);
    world.set_overburden(s);
    CHECK(world.outcrop(site).sign == kCopper);
}

TEST_CASE("geology: save round-trips goods and keeps wild food separate") {
    WorldConfig cfg;
    cfg.seed = 2;  // (the first people of seed 1 live beside copper)
    cfg.grid_level = 4;
    cfg.climate_level = 3;
    cfg.use_presets = true;
    Simulation sim;
    std::string error;
    REQUIRE_MESSAGE(sim.create(cfg, error), error);
    sim.apply(Command::of(CommandType::Commit));
    sim.apply(Command::set_attention(0));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
    for (int i = 0; i < 60; ++i) sim.step();
    REQUIRE(!sim.society().groups.empty());
    for (const Group &g : sim.society().groups) {
        CHECK(g.econ.stock[kCopper] == 0);
        CHECK(g.econ.stock[kWild] + g.econ.stock[kFish] + g.econ.stock[kLivestock] +
              g.econ.stock[kGrain] == doctest::Approx(g.stores));
    }
    const auto bytes = sim.save();
    Simulation copy;
    REQUIRE_MESSAGE(copy.load(bytes.data(), bytes.size(), error), error);
    CHECK(copy.state_hash() == sim.state_hash());
}

TEST_CASE("geology: signs across generated planets" * doctest::skip(true)) {
    int signs[kKinds]{}, beds[kKinds]{}, hits[kKinds]{};
    int exposed = 0, buried = 0, barren = 0;
    for (int seed : {1, 7, 29}) {
        WorldConfig cfg;
        cfg.seed = seed;
        cfg.use_presets = true;
        Simulation sim;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::of(CommandType::Commit));
        auto &world = sim.society_world_mut();
        REQUIRE(world.ready());
        for (int c = 0; c < world.grid().cell_count(); ++c) {
            auto rock = world.outcrop(c);
            if (world.drainage().river(c)) {
                auto high = world.outcrop(c, 2.5);
                auto low = world.outcrop(c, 0.2);
                if (high.good != low.good) FAIL("water changed the bed");
                if (high.good >= kCopper && high.sign >= 0 && low.sign < 0) ++exposed;
                if (high.good >= kCopper && high.sign < 0 && low.sign >= 0) ++buried;
            }
            if (rock.good < 0 && rock.sign < 0 && world.elevation()[c] > world.sea() + 1000) ++barren;
            if (rock.sign >= 0) ++signs[rock.sign];
            if (rock.good >= 0) ++beds[rock.good];
            if (rock.good >= 0 && rock.sign == rock.good) ++hits[rock.good];
        }
    }
    CHECK(exposed > 0);
    CHECK(buried > 0);
    CHECK(barren > 0);
    for (int k = kCopper; k < kWild; ++k) {
        std::printf("%s signs %d beds %d both %d\n", good_name(k), signs[k], beds[k], hits[k]);
        CHECK(hits[k] > signs[k] / 2);
        CHECK(hits[k] < signs[k]);
        CHECK(hits[k] < beds[k]);
    }
}

TEST_CASE("phase 4: geological ore provinces have no 155 km cube blocks and rare materials stay truly scarce") {
    WorldConfig cfg;
    cfg.seed = 7;
    cfg.grid_level = 7;
    cfg.climate_level = 5;
    cfg.use_presets = true;
    Simulation sim;
    std::string err;
    REQUIRE_MESSAGE(sim.create(cfg, err), err);
    sim.apply(Command::of(CommandType::Commit));
    auto &world = sim.society_world_mut();
    REQUIRE(world.ready());
    REQUIRE(world.ore_rule() == 2);

    const HexGrid &grid = world.grid();
    const int n = grid.cell_count();
    auto cube_key = [&](int c) {
        const Vec3 &p = grid.center(c);
        auto bin = [&](double v) { return static_cast<int64_t>((v + 1.0) * world.radius_km() / 155.0); };
        return std::tuple<int64_t, int64_t, int64_t>{bin(p.x), bin(p.y), bin(p.z)};
    };

    std::array<std::set<int32_t>, kKinds> roots;
    std::vector<int> good_at(static_cast<size_t>(n), -1);
    for (int c = 0; c < n; ++c) {
        if (!world.drainage().land[c]) continue;
        const auto rock = world.outcrop(c);
        good_at[static_cast<size_t>(c)] = rock.good;
        if (is_mineral(rock.good) && !rock.bog && rock.root >= 0)
            roots[static_cast<size_t>(rock.good)].insert(rock.root);
    }

    // Measure copper/iron neighbor differences inside vs across 155 km cube faces:
    // before phase 4, cross-cube diff was 46-49% vs 0.2-0.4% inside a cube.
    int same_pairs = 0, same_diff = 0, cross_pairs = 0, cross_diff = 0;
    for (int c = 0; c < n; ++c) {
        const int g1 = good_at[static_cast<size_t>(c)];
        if (g1 != kCopper && g1 != kIron) continue;
        const auto k1 = cube_key(c);
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int nb = grid.neighbor(e);
            if (nb <= c) continue;
            const int g2 = good_at[static_cast<size_t>(nb)];
            if (g2 != kCopper && g2 != kIron) continue;
            if (cube_key(nb) == k1) {
                ++same_pairs;
                if (g1 != g2) ++same_diff;
            } else {
                ++cross_pairs;
                if (g1 != g2) ++cross_diff;
            }
        }
    }
    const double same_rate = same_pairs > 0 ? static_cast<double>(same_diff) / same_pairs : 0.0;
    const double cross_rate = cross_pairs > 0 ? static_cast<double>(cross_diff) / cross_pairs : 0.0;
    MESSAGE("cube-face test: same_cube diff=" << same_rate << " (" << same_diff << "/" << same_pairs
            << ") cross_cube diff=" << cross_rate << " (" << cross_diff << "/" << cross_pairs << ")");
    CHECK(std::abs(cross_rate - same_rate) < 0.08);

    // Rare materials: truly scarce (0 to 3 distinct deposit clusters on a whole planet).
    for (const int k : {kTin, kGold, kObsidian, kLodestone}) {
        MESSAGE("rare " << good_name(k) << " deposit clusters: " << roots[static_cast<size_t>(k)].size());
        CHECK(roots[static_cast<size_t>(k)].size() <= 3u);
    }
    CHECK(roots[kGold].size() >= 1u);
    CHECK(roots[kCopper].size() >= 3u);
    CHECK(roots[kIron].size() >= 3u);

    // Start picker reports stone and ore honestly.
    StartAssessor assessor(world, sim.start_assessor()->survey_ptr());
    const StartReading rd = assessor.read(sim.species().origin);
    bool has_ore_row = false;
    for (const auto &row : rd.begins)
        if (row.first == "Stone and ore" && !row.second.empty()) has_ore_row = true;
    CHECK(has_ore_row);
}

TEST_CASE("phase 4: deposits age, require digging shafts, run dry, and v60 saves round-trip") {
    Land l;
    l.band(0, 140, [&](int c) { l.elev[c] = 1760; });
    SocietyWorld world;
    l.world(world);
    Species sp = species_at(l);
    Society s = farming_society(world, sp);
    s.challenges = {};
    s.known_km = 1500;
    const int site = l.at(0, 0);
    SocietyWorld::Outcrop bed{kTin, kTin, -10.0, 400.0, site, false};
    Group &g = add_group(s, world, site, 600, 1);
    detail::Ctx x{s, world, sp, {}, 10.0};

    CHECK(detail::ore_yield_factor(s, g, bed) == doctest::Approx(1.0));
    // Surface extraction past 45%: shafts deepen and output drops without digging/masonry.
    detail::draw_ore(x, g, site, kTin, 220.0, 400.0);
    CHECK(std::any_of(s.record.begin(), s.record.end(), [](const RecordEntry &e) {
        return e.title.find("tin shafts deepen") != std::string::npos;
    }));
    const double no_shaft = detail::ore_yield_factor(s, g, bed);
    CHECK(no_shaft < 0.30);
    g.culture.known.set(culture::kMasonry);
    g.culture.use[culture::kMasonry] = 1.0f;
    const double with_shaft = detail::ore_yield_factor(s, g, bed);
    CHECK(with_shaft > no_shaft * 2.0);

    // Extraction to exhaustion: vein runs dry and output drops to 0.
    x.now = 25.0;
    detail::draw_ore(x, g, site, kTin, 190.0, 400.0);
    CHECK(detail::ore_yield_factor(s, g, bed) == doctest::Approx(0.0));
    CHECK(std::any_of(s.record.begin(), s.record.end(), [](const RecordEntry &e) {
        return e.title.find("tin vein") != std::string::npos && e.title.find("runs dry") != std::string::npos;
    }));

    // Rare goods, transit, and depletion round-trip identically at save v60.
    g.econ.stock[kTin] = 12.5;
    g.econ.stock[kObsidian] = 7.25;
    g.econ.stock[kLodestone] = 3.5;
    g.econ.transit = 42.0;
    ByteWriter w;
    s.save(w);
    ByteReader r(w.bytes().data(), w.bytes().size());
    Society copy;
    REQUIRE(copy.load(r, l.grid->cell_count()));
    CHECK(r.at_end());
    CHECK(copy.ore_rule == s.ore_rule);
    REQUIRE(copy.ore_drawn.size() == s.ore_drawn.size());
    CHECK(copy.ore_drawn[0].drawn == doctest::Approx(s.ore_drawn[0].drawn));
    CHECK(copy.ore_drawn[0].stage == 2);
    CHECK(copy.groups[0].econ.stock[kTin] == doctest::Approx(12.5));
    CHECK(copy.groups[0].econ.stock[kObsidian] == doctest::Approx(7.25));
    CHECK(copy.groups[0].econ.stock[kLodestone] == doctest::Approx(3.5));
    CHECK(copy.groups[0].econ.transit == doctest::Approx(42.0));
}
