// Legendary biomes (sim/wonders.h): where they can be, that a planet that can hold two or three has them and
// one that cannot is not made to, and that they live and end by their ground.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <vector>

#include "../../core/src/sim/society_internal.h"
#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/eon.h"
#include "societas/sim/simulation.h"
#include "societas/util/rng.h"

using namespace societas;
using wonders::Region;

namespace {

using World = std::unique_ptr<Simulation>;

double number(const char *name, double fallback) {
    const char *v = std::getenv(name);
    return v ? std::atof(v) : fallback;
}

// `varied`: one to three of the player's own choices, any of them.
World made(uint64_t seed, int level, bool varied) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = level;
    cfg.climate_level = level < 0 ? -1 : std::min(level, 4);
    cfg.presets = PresetChoice::earth_like();
    if (varied) {
        uint64_t st = hash64(seed ^ 0x77A21Eull);
        const int changes = 1 + static_cast<int>(splitmix64(st) % 3);
        for (int i = 0; i < changes; ++i) {
            const int axis = static_cast<int>(splitmix64(st) % kAxisCount);
            cfg.presets.index[axis] = static_cast<int>(splitmix64(st) % static_cast<uint64_t>(preset_options(axis).size()));
        }
    }
    World s = std::make_unique<Simulation>();
    std::string error;
    if (!s->create(cfg, error)) return nullptr;
    s->apply(Command::of(CommandType::Commit));
    return s->locked() ? std::move(s) : nullptr;
}

Society &mut(Simulation &sim) { return const_cast<Society &>(sim.society()); }

void run_years(Simulation &sim, double years) {
    const double end = sim.era_years() + years;
    while (sim.era_years() < end) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
    }
}

World fast(World s) {
    s->apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    s->apply(Command::playtest(PlaytestAid::Uncapped, true));
    s->apply(Command::set_speed(society::kLastSpeedIndex));
    return s;
}

const Region *of_kind(const wonders::State &st, int kind) {
    for (const Region &r : st.regions)
        if (r.kind == kind) return &r;
    return nullptr;
}

// A planet that has both of the built kinds, at a size a test can afford.
World with_both() {
    for (uint64_t seed = 1; seed < 40; ++seed) {
        World s = made(seed, 7, false);
        if (s && of_kind(s->society().wonders, wonders::kGlasswood) && of_kind(s->society().wonders, wonders::kMirrorBasin)) return fast(std::move(s));
    }
    return nullptr;
}

}  // namespace

// What each planet offers, and what its history made: WONDERS_FROM, WONDERS_COUNT, WONDERS_LEVEL, WONDERS_VARIED.
TEST_CASE("wonders: survey of many worlds (diagnostic)" * doctest::skip()) {
    const int from = static_cast<int>(number("WONDERS_FROM", 1)), count = static_cast<int>(number("WONDERS_COUNT", 4));
    for (int i = from; i < from + count; ++i) {
        const World s = made(static_cast<uint64_t>(i), static_cast<int>(number("WONDERS_LEVEL", -1)), number("WONDERS_VARIED", 0) > 0.0);
        if (!s) {
            std::printf("WORLD %d none\n", i);
            continue;
        }
        SocietyWorld world = s->society_world();
        double land = 0.0;
        for (int c = 0; c < world.grid().cell_count(); ++c)
            if (world.height_m(c) > 0.0) land += world.grid().area(c) * world.radius_km() * world.radius_km();
        const auto t0 = std::chrono::steady_clock::now();
        const wonders::Lands &lands = world.wonder_lands();
        std::printf("WORLD %d land %.0f homes", i, land / 1000.0);
        for (int k = 0; k < wonders::kKinds; ++k) {
            const auto p = lands.patches(world, k, wonders::rules(k).least_km2 * wonders::kRelict);
            std::printf(" | %zu", p.size());
            for (size_t h = 0; h < p.size() && h < 3; ++h) std::printf(" %.1f", p[h].km2 / 1000.0);
        }
        const auto t1 = std::chrono::steady_clock::now();
        for (const bool all : {true, false}) {
            wonders::State st;
            wonders::arise(st, world, s->eon(), s->time_years(), {all, 0});
            std::printf(" | %s", all ? "NINE" : "BUILT");
            for (const auto &r : st.regions)
                std::printf(" %s%s:%.0f:%zu:%.0f", wonders::rules(r.kind).id, r.relict ? "*" : "", r.now_km2 / 1000.0, r.cells.size(),
                            world.distance_km(r.heart, s->species().origin_cell));
        }
        // The nine, over many rolls of this planet's dice.
        std::array<int, wonders::kKinds> had{};
        std::array<int, 5> many{};
        const int rolls = static_cast<int>(number("WONDERS_ROLLS", 12));
        for (int roll = 1; roll <= rolls; ++roll) {
            wonders::State st;
            wonders::arise(st, world, s->eon(), s->time_years(), {true, hash64(static_cast<uint64_t>(roll))});
            ++many[st.regions.size()];
            for (const auto &r : st.regions) ++had[static_cast<size_t>(r.kind)];
        }
        std::printf(" | ROLLS %d count %d/%d/%d/%d kinds", rolls, many[0], many[1], many[2], many[3]);
        for (const int h : had) std::printf(" %d", h);
        // How near the first people the beasts live (km), and how the biomes' own animals stand.
        std::printf(" | BEASTS");
        for (const auto &p : s->society().legends.populations) {
            double km = 1e9;
            for (const auto &b : p.beasts) km = std::min(km, world.distance_km(b.cell, s->species().origin_cell));
            std::printf(" %s:%.0f", legends::rules(p.kind).id, km);
        }
        std::printf(" | NATIVE");
        for (int k = 0; k < wildlife::kSpecies; ++k)
            if (wildlife::species(k).native >= 0) std::printf(" %s:%.0f", wildlife::species(k).id, s->society().wildlife.total(k));
        std::printf(" | ms %.0f\n", std::chrono::duration<double, std::milli>(t1 - t0).count());
        std::fflush(stdout);
    }
}

TEST_CASE("wonders: a home is a rock, a climate and a water, never a place on the map") {
    const World s = made(2, 7, false);
    REQUIRE(s);
    SocietyWorld w = s->society_world();
    const wonders::Lands &lands = w.wonder_lands();
    const GroundMap *ground = w.ground();
    REQUIRE(ground);
    int suited[wonders::kKinds] = {}, land = 0;
    for (int c = 0; c < w.grid().cell_count(); ++c) {
        land += w.height_m(c) > 0.0;
        for (int k = 0; k < wonders::kKinds; ++k) {
            const double f = lands.fit(w, k, c);
            CHECK_UNARY(f >= 0.0 && f <= 1.0);
            if (f < wonders::kFit) continue;
            ++suited[k];
            const double t = w.normal_temp(c), rain = w.normal_rain(c), h = w.height_m(c);
            const Drainage &d = w.drainage();
            bool right = (h <= 0.0) == wonders::rules(k).sea;
            switch (k) {
                case wonders::kGlasswood: right = right && ground->volcanic[c] > 0.03 && rain > 900.0 && t > 6.0 && w.land(c).forest > 0.25; break;
                case wonders::kLanternMarsh: right = right && rain > 1100.0 && t > 17.0 && h < 550.0 && !(d.lake[c] && d.salt_lake(c)); break;
                case wonders::kCrimsonExpanse: right = right && rain < 260.0; break;
                case wonders::kPrismReefs: right = right && h > -180.0 && t > 22.0; break;
                case wonders::kSkyrootForest: right = right && rain > 2100.0 && t > 21.0; break;
                case wonders::kSingingHollows: right = right && rain < 460.0 && w.slope_m_per_km(c) > 8.0; break;
                case wonders::kFrozenBloom: right = right && t < -4.5 && rain > 90.0; break;
                case wonders::kEmeraldCaldera: right = right && rain > 700.0 && t > 7.0; break;
                case wonders::kMirrorBasin: right = right && rain < 520.0 && w.slope_m_per_km(c) < 7.0 && (!d.lake[c] || d.salt_lake(c)); break;
                default: break;
            }
            CHECK_MESSAGE(right, wonders::rules(k).id, " at cell ", c, " t ", t, " rain ", rain, " h ", h);
        }
    }
    int kinds = 0;
    for (int k = 0; k < wonders::kKinds; ++k) {
        kinds += suited[k] > 0;
        CHECK_MESSAGE(suited[k] < land / 8, wonders::rules(k).id);  // ordinary country is what a planet is made of
    }
    CHECK(kinds >= 5);
}

TEST_CASE("wonders: a planet with homes for them has two or three, all different and far apart") {
    int two = 0, three = 0, worlds = 0;
    std::array<int, wonders::kKinds> drawn{};
    for (const uint64_t seed : {1, 2, 5, 11}) {
        const World s = made(seed, 7, seed == 5);
        if (!s) continue;
        SocietyWorld w = s->society_world();
        const wonders::Lands &lands = w.wonder_lands();
        int offered = 0;
        for (int k = 0; k < wonders::kKinds; ++k) offered += !lands.patches(w, k, wonders::rules(k).least_km2).empty();
        if (offered < 5) continue;
        ++worlds;
        for (uint64_t roll = 1; roll <= 20; ++roll) {
            wonders::State st;
            wonders::arise(st, w, s->eon(), s->time_years(), {true, hash64(roll)});
            std::set<int> kinds;
            for (const Region &r : st.regions) {
                kinds.insert(r.kind);
                ++drawn[static_cast<size_t>(r.kind)];
                CHECK(r.living());
                CHECK_FALSE(r.relict);  // (this planet has full homes enough)
                CHECK(r.now_km2 <= wonders::rules(r.kind).most_km2 * 1.3);
                for (const int32_t c : r.cells) CHECK_UNARY(lands.fit(w, r.kind, c) >= wonders::kFit);
                for (const Region &o : st.regions)
                    if (o.id != r.id) CHECK(w.distance_km(r.heart, o.heart) >= wonders::kApartKm);
            }
            CHECK(kinds.size() == st.regions.size());
            CHECK_UNARY(st.regions.size() == 2 || st.regions.size() == 3);
            (st.regions.size() == 2 ? two : three)++;
        }
        // The game itself makes only what it can show, by the same rules, the same way each time.
        wonders::State a, b;
        wonders::arise(a, w, s->eon(), s->time_years());
        wonders::arise(b, w, s->eon(), s->time_years());
        ByteWriter wa, wb;
        a.save(wa);
        b.save(wb);
        CHECK(wa.bytes() == wb.bytes());
        for (const Region &r : a.regions) CHECK(wonders::rules(r.kind).built);
    }
    REQUIRE(worlds >= 2);
    CHECK(two > 0);
    CHECK(three > 0);
    int kinds = 0;
    for (const int d : drawn) {
        kinds += d > 0;
        CHECK(d < (2 * two + 3 * three) / 2);  // no one kind is on every planet
    }
    CHECK(kinds >= 6);
}

TEST_CASE("wonders: nothing is forced on a planet that cannot hold one") {
    // A mild, flat, green land, and no volcano, desert, closed lake or ice.
    Land l;
    SocietyWorld w;
    l.world(w);
    EonHistory old;
    old.milestones.push_back({});
    old.milestones.back().kind = MilestoneKind::LifeAshore;
    old.milestones.back().years = 4.0e9;
    wonders::State st;
    wonders::arise(st, w, old, 4.5e9, {true, 0});
    CHECK(st.arose);
    CHECK(st.regions.empty());
    // And where nothing ever lived on land, only salt and bare rock can be strange.
    const World s = made(2, 7, false);
    REQUIRE(s);
    SocietyWorld full = s->society_world();
    EonHistory never = s->eon();
    never.milestones.clear();
    for (uint64_t roll = 0; roll < 20; ++roll) {
        wonders::arise(st, full, never, s->time_years(), {true, roll});
        for (const Region &r : st.regions) CHECK_UNARY(r.kind == wonders::kCrimsonExpanse || r.kind == wonders::kSingingHollows || r.kind == wonders::kMirrorBasin);
    }
}

TEST_CASE("wonders: left alone they last, cleared they end, and nothing brings them back") {
    const World s = with_both();
    REQUIRE(s);
    SocietyWorld w = s->society_world();
    wonders::State st = s->society().wonders;
    const size_t many = st.regions.size();
    int year = 0;
    for (; year < 3000; ++year) wonders::step(st, w, year, year, {});
    for (const Region &r : st.regions) {
        CHECK(r.living());
        CHECK(r.now_km2 > 0.8 * r.first_km2);
        CHECK(r.now_km2 <= wonders::rules(r.kind).most_km2 * 1.3);
    }
    // Every cell of the glass forest under the axe, and those beside it.
    const auto forest = static_cast<size_t>(of_kind(st, wonders::kGlasswood) - st.regions.data());
    std::vector<std::pair<int32_t, float>> taken;
    for (int c = 0; c < w.grid().cell_count(); ++c)
        if (w.distance_km(c, st.regions[forest].heart) < 2500.0) taken.push_back({c, 0.98f});
    double before = st.regions[forest].now_km2;
    for (const int stop = year + 400; year < stop && st.regions[forest].living(); ++year) {
        wonders::step(st, w, year, year, taken);
        CHECK(st.regions[forest].now_km2 <= before);
        before = st.regions[forest].now_km2;
    }
    CHECK_FALSE(st.regions[forest].living());
    CHECK(st.regions[forest].end == wonders::End::People);
    CHECK(st.regions[forest].cells.empty());
    for (const int stop = year + 2000; year < stop; ++year) wonders::step(st, w, year, year, {});
    CHECK(st.regions.size() == many);  // nobody keeps the number up
    CHECK_FALSE(st.regions[forest].living());
}

TEST_CASE("wonders: their animals live there and nowhere else, ordinary ones keep to the edges, and they go with their country") {
    World s = with_both();
    REQUIRE(s);
    SocietyWorld w = s->society_world();
    const Society &soc = s->society();
    int kinds = 0, cores = 0;
    for (int k = 0; k < wildlife::kSpecies; ++k) {
        const int native = wildlife::species(k).native;
        if (native < 0) continue;
        ++kinds;
        CHECK_MESSAGE(soc.wildlife.total(k) > (wildlife::species(k).diet == wildlife::Diet::Meat ? 20.0 : 1000.0), wildlife::species(k).id);
        for (int c = 0; c < w.grid().cell_count(); ++c)
            if (w.wonder_kind(c) != native) CHECK_UNARY(wildlife::density_at(soc.wildlife, k, c, true) == 0.0);
    }
    CHECK(kinds == 6);
    for (const Region &r : soc.wonders.regions)
        for (size_t i = 0; i < r.cells.size(); ++i) {
            if (r.hold[i] < 180) continue;
            ++cores;
            for (int k = 0; k < wildlife::kSpecies; ++k)
                if (wildlife::species(k).native < 0) CHECK_UNARY(wildlife::density_at(soc.wildlife, k, r.cells[i], true) == 0.0);
        }
    CHECK(cores >= 3);
    // The forest is gone: so, within a lifetime or two, are those that could live nowhere else.
    Society &m = mut(*s);
    for (Region &r : m.wonders.regions)
        if (r.kind == wonders::kGlasswood) {
            r.ended_years = 0.0;
            r.end = wonders::End::Ground;
            r.cells.clear();
            r.hold.clear();
        }
    m.wonders.serial = ~uint64_t{0};  // (changed by hand, so not the ground the world was told of)
    w.set_wonders(m.wonders);
    wildlife::State animals = m.wildlife;
    for (int y = 0; y < 160; ++y) wildlife::step(animals, w, y, 1.0, {});
    for (int k = 0; k < wildlife::kSpecies; ++k) {
        const int native = wildlife::species(k).native;
        if (native == wonders::kGlasswood) CHECK_MESSAGE(animals.total(k) == 0.0, wildlife::species(k).id);
        if (native == wonders::kMirrorBasin) CHECK_MESSAGE(animals.total(k) > 0.0, wildlife::species(k).id);
    }
}

TEST_CASE("wonders: a people beside one comes to its own way with it, and lives by it or leaves it") {
    int worked = 0, spared = 0, salt = 0;
    double cut = 0.0;
    const World base = with_both();
    REQUIRE(base);
    const auto bytes = base->save();
    for (const int kind : {wonders::kGlasswood, wonders::kMirrorBasin})
        for (const auto stance : {wonders::Stance::Worked, wonders::Stance::Kept}) {
            World s = std::make_unique<Simulation>();
            std::string error;
            REQUIRE_MESSAGE(s->load(bytes.data(), bytes.size(), error), error);
            s = fast(std::move(s));
            Society &m = mut(*s);
            const Region *r = of_kind(m.wonders, kind);
            Group &g = m.groups.front();
            g.cell = r->heart;
            g.population = 260.0;
            g.stores = 3.0 * g.population;
            g.econ.stock[economy::kGrain] = g.stores;
            m.wonders.ties.push_back({g.people, r->id, stance, 30.0f, 0.0f, -1, "Oru", false});
            const int32_t id = g.id;
            double made_glass = 0.0, made_salt = 0.0, wet = 0.0, dry = 0.0;
            for (int season = 0; season < 24; ++season) {
                run_years(*s, 0.25);
                Group *now = m.group(id);
                if (!now) break;
                now->cell = r->heart;  // (a band would move on; this test asks what the land gives those who stay)
                now->population = 260.0;
                made_glass += now->econ.flow->season_made[economy::kGlasswood];
                const double q = now->econ.flow->season_made[economy::kSalt];
                made_salt += q;
                (wonders::flood(s->society_world(), r->heart, 0.25 * ((m.season_of_year() + 3) % 4) + 0.125) > 0.5 ? wet : dry) += q;
            }
            if (kind == wonders::kGlasswood) {
                (stance == wonders::Stance::Worked ? worked : spared) += stance == wonders::Stance::Worked ? made_glass > 0.0 : made_glass == 0.0;
                cut += made_glass;
            } else {
                salt += made_salt > 0.0;
            }
        }
    CHECK(worked == 1);
    CHECK(spared == 1);
    CHECK(salt >= 1);
    MESSAGE("glasswood cut: ", cut);
}

TEST_CASE("wonders: a people that meets one gives it a name, once") {
    World s = with_both();
    REQUIRE(s);
    Society &m = mut(*s);
    const Region r = *of_kind(m.wonders, wonders::kMirrorBasin);
    REQUIRE(m.wonders.ties.empty());  // nobody knows of it before they have been there
    const size_t told = m.record.size();
    const int32_t id = m.groups.front().id;
    for (int i = 0; i < 60; ++i) {
        run_years(*s, 1.0);
        Group *g = m.group(id);
        if (!g) break;
        g->cell = r.heart;
        g->population = std::max(g->population, 120.0);
        g->stores = 2.0 * g->population;
        g->econ.stock[economy::kGrain] = g->stores;
    }
    REQUIRE(!m.wonders.ties.empty());
    const wonders::Tie &t = m.wonders.ties.front();
    CHECK(t.region == r.id);
    CHECK(t.stance != wonders::Stance::None);
    CHECK_FALSE(t.name.empty());
    int records = 0;
    for (size_t i = std::min(told, m.record.size()); i < m.record.size(); ++i) records += m.record[i].title.find(t.name) != std::string::npos;
    CHECK(records == 1);
    // It is in the save, and the world goes on the same from there.
    const auto bytes = s->save();
    World b = std::make_unique<Simulation>();
    std::string error;
    REQUIRE_MESSAGE(b->load(bytes.data(), bytes.size(), error), error);
    CHECK(b->state_hash() == s->state_hash());
    s->apply(Command::set_paused(false));
    b->apply(Command::set_paused(false));
    for (int i = 0; i < 60; ++i) {
        s->step();
        b->step();
    }
    CHECK(b->era_years() == s->era_years());
    CHECK(b->state_hash() == s->state_hash());
    ByteWriter wa, wb;
    s->society().wonders.save(wa);
    b->society().wonders.save(wb);
    CHECK(wa.bytes() == wb.bytes());
}

TEST_CASE("wonders: the pan floods after its rains and is dry by the end of the drought") {
    Land l;
    SocietyWorld w;
    l.world(w);
    const int cell = l.at(0.0, 0.0);
    double most = 0.0, least = 1.0;
    for (double f = 0.0; f < 1.0; f += 0.01) {
        const double v = wonders::flood(w, cell, f);
        CHECK_UNARY(v >= 0.0 && v <= 1.0);
        CHECK(v == doctest::Approx(wonders::flood(w, cell, f + 1.0)));
        most = std::max(most, v);
        least = std::min(least, v);
    }
    CHECK(most == doctest::Approx(1.0));
    CHECK(least == doctest::Approx(0.0));
}

TEST_CASE("wonders: nobody builds on the bed of the pan, and they may beside it") {
    const World s = with_both();
    REQUIRE(s);
    SocietyWorld w = s->society_world();
    const Region *pan = of_kind(s->society().wonders, wonders::kMirrorBasin);
    REQUIRE(pan);
    const detail::TakenLand nobody;
    int bed = 0, shore = 0;
    for (size_t i = 0; i < pan->cells.size(); ++i) {
        if (pan->hold[i] / 255.0 <= wonders::kPanBed) continue;
        ++bed;
        CHECK_FALSE(detail::open_to_settlers(w, nobody, pan->cells[i]));
        for (const int32_t c : w.rings(pan->cells[i], 2)) shore += w.land(c).settle && w.wonder_kind(c) < 0 && detail::open_to_settlers(w, nobody, c);
    }
    CHECK(bed > 0);
    CHECK(shore > 0);
}

TEST_CASE("wonders: damaged data is refused") {
    wonders::State st;
    st.arose = true;
    st.next_region = 2;
    Region r;
    r.id = 1;
    r.kind = wonders::kMirrorBasin;
    r.heart = 5;
    r.cells = {4, 5, 9};
    r.hold = {90, 255, 40};
    st.regions.push_back(r);
    st.ties.push_back({0, 1, wonders::Stance::Kept, 40.0f, 12.0f, 3, "Oru", false});
    const auto loads = [](const wonders::State &t) {
        ByteWriter w;
        t.save(w);
        ByteReader in(w.bytes().data(), w.bytes().size());
        wonders::State u;
        return u.load(in, 100, 2) && in.remaining() == 0;
    };
    const auto broken = [&](auto change) {
        wonders::State t = st;
        change(t);
        return !loads(t);
    };
    CHECK(loads(st));
    CHECK(broken([](auto &t) { t.regions[0].kind = 9; }));
    CHECK(broken([](auto &t) { t.regions[0].heart = 100; }));
    CHECK(broken([](auto &t) { t.regions[0].cells = {5, 4, 9}; }));
    CHECK(broken([](auto &t) { t.regions[0].cells = {4, 5, 100}; }));
    CHECK(broken([](auto &t) { t.regions[0].hold.pop_back(); }));
    CHECK(broken([](auto &t) { t.regions[0].now_km2 = std::nan(""); }));
    CHECK(broken([](auto &t) { t.regions[0].id = 2; }));
    CHECK(broken([](auto &t) { t.ties[0].people = 2; }));
    CHECK(broken([](auto &t) { t.ties[0].region = 5; }));
    CHECK(broken([](auto &t) { t.ties.push_back(t.ties[0]); }));
    ByteWriter w;
    st.save(w);
    for (size_t cut = 0; cut < w.bytes().size(); cut += 3) {
        ByteReader in(w.bytes().data(), cut);
        wonders::State u;
        CHECK_FALSE(u.load(in, 100, 2));
    }
}

// A save to look at: WONDERS_SEED, WONDERS_YEARS, WONDERS_OUT (a path), WONDERS_VARIED.
TEST_CASE("wonders: write a save to look at" * doctest::skip()) {
    const char *path = std::getenv("WONDERS_OUT");
    REQUIRE(path);
    const World s = made(static_cast<uint64_t>(number("WONDERS_SEED", 1)), -1, number("WONDERS_VARIED", 0) > 0.0);
    REQUIRE(s);
    run_years(*s, number("WONDERS_YEARS", 12));
    if (number("WONDERS_CHARTED", 0) > 0.0)  // the country round each of them known, so that it is drawn close to
        for (const Region &r : s->society().wonders.regions)
            for (const int32_t c : r.cells) know_land(mut(*s), s->society_world_mut(), c);
    run_years(*s, 1.0);
    for (const Region &r : s->society().wonders.regions) {
        const Vec3 at = s->society_world().grid().center(r.heart);
        std::printf("REGION %s cell %d lat %.1f lon %.1f, %.0f km2 of %.0f, %s\n", wonders::rules(r.kind).id, r.heart, std::asin(at.z) * 57.29578,
                    std::atan2(at.y, at.x) * 57.29578, r.now_km2, r.first_km2, r.relict ? "relict" : "full");
    }
    SaveInfo info;
    info.name = "Legendary biomes";
    info.saved_at = "2026-12-28 12:00";
    const auto bytes = s->save(info);
    FILE *f = std::fopen(path, "wb");
    REQUIRE(f != nullptr);
    std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
}

// A planet's history as it goes by itself: when its peoples come upon the biomes and what they make of them.
// WONDERS_SEED, WONDERS_YEARS, WONDERS_EVERY, WONDERS_VARIED, and WONDERS_OUT to keep the world as it is when a people first has a word for one.
TEST_CASE("wonders: a history left to itself (diagnostic)" * doctest::skip()) {
    static const char *const kStances[] = {"none", "passed", "worked", "kept", "shunned"};
    const int seed = static_cast<int>(number("WONDERS_SEED", 1));
    const World s = made(static_cast<uint64_t>(seed), -1, number("WONDERS_VARIED", 0) > 0.0);
    REQUIRE(s);
    const Society &soc = s->society();
    const double years = number("WONDERS_YEARS", 1000), every = number("WONDERS_EVERY", 100);
    bool kept = false;
    for (double y = 0.0; y < years; y += every) {
        run_years(*s, every);
        double people = 0.0;
        for (const auto &g : soc.groups) people += g.population;
        std::printf("SEED %d year %.0f groups %zu peoples %zu population %.0f |", seed, s->era_years(), soc.groups.size(), soc.peoples.size(), people);
        for (const Region &r : soc.wonders.regions) {
            int known = 0;
            for (const int32_t c : r.cells) known += knows_cell(soc, s->society_world(), c) ? 1 : 0;
            std::printf(" %s %.0f%% known %.0f%%", wonders::rules(r.kind).id, 100.0 * r.now_km2 / r.first_km2, r.cells.empty() ? 0.0 : 100.0 * known / static_cast<double>(r.cells.size()));
        }
        bool named = false;
        for (const wonders::Tie &t : soc.wonders.ties) {
            std::printf(" [%d->%d %s %s %.0f y]", t.people, t.region, kStances[static_cast<int>(t.stance)], t.name.c_str(), t.met);
            named = named || !t.name.empty();
        }
        double glass = 0.0;
        for (const auto &g : soc.groups) glass += g.econ.last->made[economy::kGlasswood];
        std::printf(" glass %.2f | beasts", glass);
        for (const auto &p : soc.legends.populations) std::printf(" %s:%zu", legends::rules(p.kind).id, p.beasts.size());
        std::printf("\n");
        std::fflush(stdout);
        if (const char *path = std::getenv("WONDERS_OUT"); path && named && !kept) {
            kept = true;
            SaveInfo info;
            info.name = "Legendary biomes: a people beside one";
            info.saved_at = "2026-12-28 12:00";
            const auto bytes = s->save(info);
            if (FILE *f = std::fopen(path, "wb")) {
                std::fwrite(bytes.data(), 1, bytes.size(), f);
                std::fclose(f);
            }
        }
    }
}
