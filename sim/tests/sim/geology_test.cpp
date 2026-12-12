#include <cstdio>
#include <fstream>

#include "doctest/doctest.h"
#include "made_up_land.h"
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
    g.culture.known = g.culture.stone = 1u << culture::kGranaries;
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
    CHECK(g.econ.year.used[kCopper] > 0);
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
    CHECK(s.groups.back().econ.year.in[kCopper] > 0);
    CHECK(s.groups.front().econ.year.out[kCopper] > 0);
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

TEST_CASE("geology: save 28 reads old goods and keeps wild food separate") {
    CHECK(Simulation::kSaveVersion >= 28);  // planetwide: 29 adds its own section after the goods
    std::ifstream in("docs/sprints/peoples-you-can-tell-apart/peoples_apart_y1100.societas", std::ios::binary);
    REQUIRE(in.good());
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    Simulation sim;
    std::string error;
    REQUIRE_MESSAGE(sim.load(bytes.data(), bytes.size(), error), error);
    CHECK(sim.society().finds.empty());
    REQUIRE(!sim.society().groups.empty());
    for (const Group &g : sim.society().groups) {
        CHECK(g.econ.stock[kCopper] == 0);
        CHECK(g.econ.stock[kWild] + g.econ.stock[kFish] + g.econ.stock[kLivestock] +
              g.econ.stock[kGrain] == doctest::Approx(g.stores));
    }
    bytes = sim.save();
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
