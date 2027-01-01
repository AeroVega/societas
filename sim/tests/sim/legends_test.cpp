// Legendary beasts (sim/legends.h): that they are rare, that they keep to their homes, that they live and
// end without anyone's help, and that people know only what people could.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../../core/src/sim/society_internal.h"
#include "doctest/doctest.h"
#include "made_up_land.h"
#include "societas/sim/sim_runner.h"
#include "societas/sim/simulation.h"
#include "societas/util/rng.h"

using namespace societas;
using legends::Habitats;
using legends::Population;

namespace {

using World = std::unique_ptr<Simulation>;

World made(uint64_t seed, int level, bool varied) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = level;
    cfg.climate_level = level < 0 ? -1 : std::min(level, 4);  // (-1: the game's own, for its default planet)
    cfg.presets = PresetChoice::earth_like();
    if (varied) {
        // One to three of the player's own choices, any of them.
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

double number(const char *name, double fallback) {
    const char *v = std::getenv(name);
    return v ? std::atof(v) : fallback;
}

}  // namespace

// How many worlds hold what: LEGENDS_FROM, LEGENDS_COUNT, LEGENDS_LEVEL, LEGENDS_VARIED (run several at once).
TEST_CASE("legends: survey of many worlds (diagnostic)" * doctest::skip()) {
    const int from = static_cast<int>(number("LEGENDS_FROM", 1)), count = static_cast<int>(number("LEGENDS_COUNT", 4));
    const int level = static_cast<int>(number("LEGENDS_LEVEL", 6));
    const bool varied = number("LEGENDS_VARIED", 0) > 0.0;
    for (int i = from; i < from + count; ++i) {
        const World s = made(static_cast<uint64_t>(i), level, varied);
        if (!s) {
            std::printf("WORLD %d none\n", i);
            continue;
        }
        SocietyWorld world = s->society_world();
        const auto &st = s->society().legends;
        std::printf("WORLD %d at_myr %.0f g %.2f air %.2f homes", i, s->time_years() * 1e-6, st.gravity_g, st.air);
        for (int k = 0; k < legends::kKinds; ++k) {
            const auto homes = world.habitats().patches(world, k, legends::rules(k).least_km2 * 0.1);
            std::printf(" |");
            for (size_t h = 0; h < homes.size() && h < 6; ++h) std::printf(" %.0f", homes[h].km2 / 1000.0);
        }
        std::printf(" | lost");
        for (const auto &l : st.lineages) std::printf(" %s:%.0f-%.0f", legends::rules(l.kind).id, l.began_myr, l.ended_myr);
        std::printf(" | living");
        for (const auto &p : st.populations) std::printf(" %s:%zu:%.0f", legends::rules(p.kind).id, p.beasts.size(), p.age_myr);
        // The odds themselves: many rolls of this planet's dice.
        const int rolls = static_cast<int>(number("LEGENDS_ROLLS", 60));
        std::array<int, legends::kKinds> alive{}, ever{};
        int any_alive = 0, any_ever = 0;
        const auto homes = world.habitats().homes(world);
        for (int roll = 1; roll <= rolls; ++roll) {
            legends::State r;
            legends::live_through_the_ages(r, world, homes, s->eon(), s->climate().coarse(), s->time_years(), st.gravity_g, st.air,
                                           hash64(static_cast<uint64_t>(roll)));
            std::set<int> a, e;
            for (const auto &p : r.populations) a.insert(p.kind);
            for (const auto &l : r.lineages) e.insert(l.kind);
            e.insert(a.begin(), a.end());
            any_alive += !a.empty();
            any_ever += !e.empty();
            for (const int k : a) ++alive[static_cast<size_t>(k)];
            for (const int k : e) ++ever[static_cast<size_t>(k)];
        }
        std::printf(" | odds %d %d %d", rolls, any_alive, any_ever);
        for (int k = 0; k < legends::kKinds; ++k) std::printf(" %d/%d", alive[static_cast<size_t>(k)], ever[static_cast<size_t>(k)]);
        std::printf("\n");
        std::fflush(stdout);
    }
}

namespace {

Society &mut(Simulation &sim) { return const_cast<Society &>(sim.society()); }

void run_years(Simulation &sim, double years) {
    const double end = sim.era_years() + years;
    while (sim.era_years() < end) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
    }
}

// The best ground for a kind nearest a place (-1: the planet has none for it).
int32_t nearest_home(const Simulation &sim, int kind, const Vec3 &to) {
    SocietyWorld world = sim.society_world();
    int32_t best = -1;
    double km = 1e30;
    for (const auto &p : world.habitats().patches(world, kind, legends::rules(kind).least_km2 * 0.5))
        for (const int32_t c : p.cells) {
            const double d = world.distance_km(world.grid().center(c), to);
            if (d < km && world.habitats().fit(world, kind, c) > 0.6) {
                km = d;
                best = c;
            }
        }
    return best;
}

}  // namespace

// One kind beside a people: LEGENDS_KIND, LEGENDS_SEED, LEGENDS_LEVEL, LEGENDS_YEARS. Prints what each side comes to.
TEST_CASE("legends: one kind beside a people (diagnostic)" * doctest::skip()) {
    const int kind = static_cast<int>(number("LEGENDS_KIND", 0));
    const World s = made(static_cast<uint64_t>(number("LEGENDS_SEED", 3)), static_cast<int>(number("LEGENDS_LEVEL", 7)), false);
    REQUIRE(s);
    mut(*s).legends = legends::State{};
    s->apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    s->apply(Command::playtest(PlaytestAid::Uncapped, true));
    const int32_t at = nearest_home(*s, kind, s->species().origin);
    if (at < 0) {
        std::printf("no home for %s\n", legends::rules(kind).id);
        return;
    }
    s->apply(Command::place_beast(kind, s->society_world().grid().center(at)));
    s->apply(Command::set_speed(society::kLastSpeedIndex));
    const auto &st = s->society().legends;
    std::printf("%s placed %zu, %.0f km from the first people\n", legends::rules(kind).id, st.populations.size(),
                s->society_world().distance_km(at, s->species().origin_cell));
    int32_t told = 0;
    const double years = number("LEGENDS_YEARS", 1200);
    for (double y = 0; y < years; y += 50.0) {
        run_years(*s, 50.0);
        for (const auto &e : s->society().record)
            if (e.id >= told && (e.kind == RecordKind::Beast || (e.kind == RecordKind::Myth && e.cause.find("Seen") != std::string::npos)))
                std::printf("  %.0f %s\n      %s | %s | %s | %s\n", e.years, e.title.c_str(), e.text.c_str(), e.cause.c_str(), e.effect.c_str(), e.next.c_str());
        told = s->society().next_record;
        if (static_cast<int>(y) % 200 == 0)
            for (const auto &p : st.populations)
                std::printf("year %.0f: %zu living (born %d died %d hunted %d lost %d) range %zu cells now/home %.2f strain %.2f shunned %zu groups %zu people %.0f\n",
                            s->era_years(), p.beasts.size(), p.born, p.died, p.hunted, p.lost, p.range.size(), p.now_km2 / p.home_km2, p.strain,
                            st.shunned.size(), s->society().groups.size(), s->society().population());
    }
    for (const auto &l : st.lore)
        std::printf("lore people %d stage %d signs %d sightings %d harms %d dead %.0f careful %d %s\n", l.people, static_cast<int>(l.stage), l.signs,
                    l.sightings, l.harms, l.dead, l.careful, l.name.c_str());
    for (const auto &m : s->society().myths)
        if (m.kind == MythKind::Beast) std::printf("myth %s: %s | %s followers %d\n", m.title.c_str(), m.story.c_str(), m.effect.c_str(), m.followers);
    for (const auto &v : s->society().voices)
        if (v.topic == VoiceTopic::Beast) std::printf("voice %.0f %s: %s [%s]\n", v.years, v.where.c_str(), v.text.c_str(), v.truth.c_str());
}

// What really lives in a saved world, and what its people make of it: LEGENDS_SAVE.
namespace {

std::vector<uint8_t> named_save() {
    const char *path = std::getenv("LEGENDS_SAVE");
    REQUIRE(path);
    std::vector<uint8_t> bytes;
    if (FILE *f = std::fopen(path, "rb")) {
        uint8_t buf[1 << 16];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), f)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
        std::fclose(f);
    }
    return bytes;
}

}  // namespace

// What they cost a world with people in it: LEGENDS_SAVE run on without any, and with one of every kind it has a home for.
TEST_CASE("legends: what they cost a season (diagnostic)" * doctest::skip()) {
    const std::vector<uint8_t> bytes = named_save();
    const double years = number("LEGENDS_YEARS", 10);
    std::array<double, 2> best{1e9, 1e9};
    size_t beasts = 0, settlements = 0;
    for (int round = 0; round < 6; ++round) {
        const bool with = (round + round / 2) % 2 == 1;  // without, with, with, without, without, with
        Simulation sim;
        std::string error;
        REQUIRE_MESSAGE(sim.load(bytes.data(), bytes.size(), error), error);
        Society &s = mut(sim);
        s.legends = legends::State();
        s.legends.lived = true;
        SocietyWorld world = sim.society_world();
        std::string why;
        for (int kind = 0; with && kind < legends::kKinds; ++kind)
            legends::place(s, world, kind, world.grid().center(s.groups.front().cell), sim.era_years(), why);
        run_years(sim, 1.0);  // the first season works out what later ones keep
        const auto start = std::chrono::steady_clock::now();
        run_years(sim, years);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / (years * 4.0);
        best[with ? 1 : 0] = std::min(best[with ? 1 : 0], ms);
        std::printf("%s %.2f ms a season\n", with ? "with   " : "without", ms);
        settlements = s.groups.size();
        if (with) {
            beasts = 0;
            for (const Population &p : s.legends.populations) beasts += p.beasts.size();
        }
    }
    std::printf("COST %zu settlements, %zu animals: %.2f ms a season without, %.2f with\n", settlements, beasts, best[0], best[1]);
}

TEST_CASE("legends: what a save holds (diagnostic)" * doctest::skip()) {
    const std::vector<uint8_t> bytes = named_save();
    Simulation sim;
    std::string error;
    REQUIRE_MESSAGE(sim.load(bytes.data(), bytes.size(), error), error);
    const Society &s = sim.society();
    const auto &st = s.legends;
    std::printf("year %.0f, %.0f people in %zu settlements, %zu cells shunned\n", sim.era_years(), s.population(), s.groups.size(), st.shunned.size());
    for (const auto &p : st.populations) {
        double near_km = 1e9;
        for (const Group &g : s.groups)
            for (const auto &b : p.beasts) near_km = std::min(near_km, sim.society_world().distance_km(g.cell, b.cell));
        std::printf("%s: %zu living, peak %d, born %d died %d hunted %d lost %d, home now/first %.2f, lineage %.1f million years, ended %.0f (%s), nearest village %.0f km\n",
                    legends::rules(p.kind).id, p.beasts.size(), p.peak, p.born, p.died, p.hunted, p.lost, p.now_km2 / p.home_km2, p.age_myr, p.ended_years,
                    legends::end_name(p.end), near_km);
    }
    for (const auto &l : st.lineages) std::printf("before anyone: %s, %.0f to %.0f million years, %s\n", legends::rules(l.kind).id, l.began_myr, l.ended_myr, legends::end_name(l.end));
    for (const auto &r : st.remains) std::printf("bones: %s, %.1f million years, found by people %d\n", legends::rules(r.kind).id, r.ago_myr, r.found_by);
    for (const auto &l : st.lore)
        std::printf("lore people %d population %d stage %d signs %d sightings %d harms %d dead %.0f careful %d since %.0f \"%s\"\n", l.people, l.population,
                    static_cast<int>(l.stage), l.signs, l.sightings, l.harms, l.dead, l.careful, l.first_years, l.name.c_str());
    for (const auto &e : s.record)
        if (e.kind == RecordKind::Beast) std::printf("record %.0f %s\n   %s | %s | %s | %s\n", e.years, e.title.c_str(), e.text.c_str(), e.cause.c_str(), e.effect.c_str(), e.next.c_str());
    for (const auto &m : s.myths)
        if (m.kind == MythKind::Beast) std::printf("myth %s: %s | %s followers %d\n", m.title.c_str(), m.story.c_str(), m.effect.c_str(), m.followers);
    for (const auto &v : s.voices)
        if (v.topic == VoiceTopic::Beast) std::printf("voice %.0f %s: %s [%s]\n", v.years, v.where.c_str(), v.text.c_str(), v.truth.c_str());
}

// --- Their homes ------------------------------------------------------------------------------------

namespace {

// The flat, mild continent of the peoples' tests, with a desert down its east side.
Land with_desert(double from_km = 100.0) {
    Land l;
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (l.on_land(c) && l.x(c) > from_km) {
            l.temp[static_cast<size_t>(c)] = 26.0f;
            l.rain[static_cast<size_t>(c)] = 40.0f;
        }
    return l;
}

// A season for the beasts alone: nothing else of the society moves.
void beast_years(Society &s, SocietyWorld &w, Species &sp, int years) {
    for (int i = 0; i < years * people::kSeasons; ++i) {
        detail::Ctx x{s, w, sp, {}};
        x.now = s.season_end_years();
        detail::seasonal_beasts(x, s.season_of_year() == people::kHarvestSeason);
        ++s.season;
        s.season_start_years = x.now;
    }
}

int heads(const Society &s) {
    int n = 0;
    for (const auto &p : s.legends.populations) n += p.living() ? static_cast<int>(p.beasts.size()) : 0;
    return n;
}

}  // namespace

TEST_CASE("legends: a home is a climate, a relief and a depth, never a place on the map") {
    const World s = made(5, 6, false);
    REQUIRE(s);
    SocietyWorld w = s->society_world();
    const Habitats &hab = w.habitats();
    std::array<int, legends::kKinds> cells{};
    for (int k = 0; k < legends::kKinds; ++k)
        for (int c = 0; c < w.grid().cell_count(); ++c) {
            const double f = hab.fit(w, k, c);
            CHECK_UNARY(f >= 0.0 && f <= 1.0);
            if (f < legends::kFit) continue;
            ++cells[static_cast<size_t>(k)];
            const double t = w.normal_temp(c), rain = w.normal_rain(c), h = w.height_m(c);
            bool right = (h <= 0.0) == legends::rules(k).sea;
            switch (k) {
                case legends::kGonda: right = right && rain < 210.0 && t > 13.0; break;
                case legends::kIngalomber: right = right && h < -2300.0; break;
                case legends::kLacereon: right = right && t > 22.0 && t < 34.0 && h > -260.0; break;  // warm and shallow, never cold
                case legends::kScrimador: right = right && t > 20.5 && rain > 1700.0; break;
                case legends::kMirewallow: right = right && rain > 1000.0 && h < 700.0; break;
                case legends::kOrnadon: right = right && t > -3.0 && t < 3.0 && rain >= 250.0; break;
                case legends::kArchnid: right = right && h > 60.0 && rain > 500.0; break;
                case legends::kBeyunga: right = right && t < 19.0; break;
                case legends::kRimbore: right = right && t > -10.0 && t < 4.5 && h < -20.0; break;  // where the sea freezes and thaws
                default: break;
            }
            CHECK_MESSAGE(right, legends::rules(k).id, " at cell ", c, " t ", t, " rain ", rain, " h ", h);
        }
    // Each kind keeps to a small part of the planet, and this planet has something for several.
    int kinds = 0;
    for (int k = 0; k < legends::kKinds; ++k) {
        kinds += cells[static_cast<size_t>(k)] > 0;
        if (k != legends::kIngalomber) CHECK(cells[static_cast<size_t>(k)] < w.grid().cell_count() / 10);
    }
    CHECK(kinds >= 6);
}

TEST_CASE("legends: a mild flat land with no desert, forest or ice has no home for any land kind") {
    Land l;
    SocietyWorld w;
    l.world(w);
    const auto homes = w.habitats().homes(w);
    for (const int k : {legends::kGonda, legends::kScrimador, legends::kMirewallow, legends::kOrnadon, legends::kArchnid})
        CHECK_MESSAGE(homes[static_cast<size_t>(k)].empty(), legends::rules(k).id);
    CHECK(homes[legends::kLacereon].empty());  // (a sea at 15 C)
    CHECK(homes[legends::kRimbore].empty());     // (and too warm to freeze)
    Society s;
    std::string why;
    CHECK_FALSE(legends::place(s, w, legends::kGonda, l.home, 0.0, why));
    CHECK(why.find("no home") != std::string::npos);
    CHECK_FALSE(legends::place(s, w, 99, l.home, 0.0, why));
    CHECK(s.legends.populations.empty());
}

TEST_CASE("legends: weight costs length under strong gravity, and thick air holds up a wing") {
    CHECK(legends::body_scale(legends::kOrnadon, 1.0, 1.0) == doctest::Approx(1.0));
    CHECK(legends::body_scale(legends::kOrnadon, 1.5, 1.0) < 0.7);
    CHECK(legends::body_scale(legends::kBeyunga, 1.5, 1.0) == doctest::Approx(1.0));  // the water carries it
    CHECK(legends::body_scale(legends::kScrimador, 1.0, 2.0) > 1.2);
    CHECK(legends::body_scale(legends::kScrimador, 1.6, 0.4) < legends::kMinBodyScale);
}

// --- How rare they are --------------------------------------------------------------------------------

TEST_CASE("legends: a planet with homes for them has two or three kinds, and few of any") {
    // Fourteen planets, and each one's dice rolled many times over: the odds, not one planet's luck.
    int rolls = 0, two = 0, three = 0, suited = 0, suited_empty = 0, natural = 0, worlds = 0;
    std::array<int, legends::kKinds> alive{};
    for (uint64_t seed = 21; seed < 35; ++seed) {
        const World s = made(seed, 6, seed % 2 == 0);
        if (!s) continue;
        SocietyWorld w = s->society_world();
        const auto homes = w.habitats().homes(w);
        int offered = 0;
        for (const auto &h : homes) offered += !h.empty();
        if (offered < 4) continue;
        ++worlds;
        std::set<int> here;
        for (const Population &p : s->society().legends.populations) here.insert(p.kind);
        natural += here.size() == 2 || here.size() == 3;
        for (uint64_t roll = 1; roll <= 40; ++roll) {
            legends::State r;
            legends::live_through_the_ages(r, w, homes, s->eon(), s->climate().coarse(), s->time_years(), 1.0, 1.0, hash64(roll));
            std::set<int> kinds;
            for (const Population &p : r.populations) {
                kinds.insert(p.kind);
                CHECK_UNARY(p.beasts.size() > static_cast<size_t>(legends::kLeastBreeders) && p.beasts.size() <= static_cast<size_t>(legends::rules(p.kind).most));
                CHECK_UNARY(!homes[static_cast<size_t>(p.kind)].empty());
                CHECK_UNARY(p.age_myr >= 0.0 && p.age_myr < 700.0);
                CHECK_UNARY(w.habitats().fit(w, p.kind, p.heart) >= legends::kFit);
            }
            ++rolls;
            two += kinds.size() == 2;
            three += kinds.size() == 3;
            for (int k = 0; k < legends::kKinds; ++k) {
                const bool has = kinds.count(k) > 0;
                alive[static_cast<size_t>(k)] += has;
                suited += !homes[static_cast<size_t>(k)].empty();
                suited_empty += !homes[static_cast<size_t>(k)].empty() && !has;
            }
            CHECK(r.lore.empty());
        }
    }
    REQUIRE(worlds >= 8);
    CHECK(two + three == rolls);  // never one, never four
    CHECK(two > rolls / 4);
    CHECK(three > rolls / 4);
    CHECK(natural == worlds);
    MESSAGE("two ", two, ", three ", three, " of ", rolls, "; kinds with a home but none living: ", suited_empty, " of ", suited);
    CHECK(suited_empty > suited / 2);  // most of what could live on a planet never came about there
    for (int k = 0; k < legends::kKinds; ++k) CHECK_MESSAGE(alive[static_cast<size_t>(k)] < rolls * 7 / 10, legends::rules(k).id);
}

TEST_CASE("legends: a planet short of homes has fewer kinds, or none") {
    const World s = made(5, 6, false);
    REQUIRE(s);
    SocietyWorld w = s->society_world();
    Land l;  // mild, flat and green: no home for any of them but, perhaps, the open sea
    SocietyWorld plain;
    l.world(plain);
    legends::State r;
    legends::live_through_the_ages(r, plain, plain.habitats().homes(plain), s->eon(), s->climate().coarse(), s->time_years(), 1.0, 1.0, 9);
    std::set<int> kinds;
    for (const Population &p : r.populations) {
        kinds.insert(p.kind);
        CHECK(legends::rules(p.kind).sea);
        CHECK(plain.habitats().fit(plain, p.kind, p.heart) >= legends::kFit);
    }
    CHECK(kinds.size() <= 2);
}

TEST_CASE("legends: where life came too late, or never, nothing arose") {
    const World s = made(5, 6, false);
    REQUIRE(s);
    SocietyWorld w = s->society_world();
    const auto homes = w.habitats().homes(w);
    EonHistory late = s->eon();
    late.arrival_myr.assign(late.arrival_myr.size(), static_cast<float>(s->time_years() * 1e-6 - 20.0));
    for (Milestone &m : late.milestones)
        if (m.kind == MilestoneKind::LifeAshore) m.years = s->time_years() - 2.0e7;
    EonHistory never = late;
    never.arrival_myr.assign(never.arrival_myr.size(), static_cast<float>(eon::kNeverMyr));
    never.milestones.clear();
    for (uint64_t roll = 0; roll < 60; ++roll) {
        legends::State r;
        legends::live_through_the_ages(r, w, homes, late, s->climate().coarse(), s->time_years(), 1.0, 1.0, roll);
        for (const Population &p : r.populations) CHECK(legends::rules(p.kind).sea);  // (the sea was alive longer)
        legends::live_through_the_ages(r, w, homes, never, s->climate().coarse(), s->time_years(), 1.0, 1.0, roll);
        CHECK(r.lived);
        CHECK(r.quiet());
        CHECK(r.lineages.empty());
    }
}

TEST_CASE("legends: some lineages ended before anyone was there, and nobody knows it") {
    const World s = made(5, 6, false);
    REQUIRE(s);
    SocietyWorld w = s->society_world();
    const auto homes = w.habitats().homes(w);
    int gone = 0, bones = 0;
    for (uint64_t roll = 1; roll <= 200; ++roll) {
        legends::State r;
        legends::live_through_the_ages(r, w, homes, s->eon(), s->climate().coarse(), s->time_years(), 1.0, 1.0, hash64(roll));
        for (const auto &l : r.lineages) {
            ++gone;
            CHECK(l.began_myr < l.ended_myr);
            CHECK(l.ended_myr <= s->time_years() * 1e-6);
            CHECK(l.end != legends::End::Living);
        }
        for (const auto &m : r.remains) {
            ++bones;
            CHECK(w.height_m(m.cell) > 0.0);
            CHECK(m.found_by < 0);
        }
        CHECK(r.remains.size() <= r.lineages.size());
        CHECK(r.lore.empty());
    }
    CHECK(gone > 5);
    CHECK(bones > 0);
    CHECK(bones < gone);  // most leave nothing
}

// --- Their lives --------------------------------------------------------------------------------------

TEST_CASE("legends: they keep to their ground, move no faster than they can, and live by themselves for ages") {
    Land l = with_desert();
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    std::string why;
    REQUIRE_MESSAGE(legends::place(s, w, legends::kGonda, w.grid().center(l.at(800.0, 0.0)), 0.0, why), why);
    const auto &r = legends::rules(legends::kGonda);
    std::set<int32_t> visited;
    for (int year = 0; year < 1500; ++year) {
        beast_years(s, w, sp, 1);
        const Population &p = s.legends.populations.front();
        REQUIRE(p.living());
        for (const auto &b : p.beasts) {
            visited.insert(b.cell);
            CHECK_UNARY(w.habitats().fit(w, legends::kGonda, b.cell) >= legends::kFit);
            CHECK_UNARY(w.distance_km(b.from, b.cell) <= r.roam_km + w.habitats().cell_km() * 1.3);
        }
        CHECK_UNARY(p.beasts.size() <= static_cast<size_t>(r.most));
    }
    const Population &p = s.legends.populations.front();
    CHECK(p.born > 30);
    CHECK(p.died > 30);
    CHECK(visited.size() > p.range.size() / 3);
    // Nobody lives there: not a word of it anywhere.
    CHECK(s.legends.lore.empty());
    CHECK(s.legends.sightings.empty());
    CHECK(count(s, RecordKind::Beast) == 0);
}

TEST_CASE("legends: when their ground is lost they dwindle and end, and nothing brings them back") {
    Land l = with_desert();
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    std::string why;
    REQUIRE(legends::place(s, w, legends::kGonda, w.grid().center(l.at(800.0, 0.0)), 0.0, why));
    beast_years(s, w, sp, 50);
    REQUIRE(heads(s) > 5);
    // The rains come to most of the desert: a strip is left, too small for them.
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (l.on_land(c) && l.x(c) < 1550.0) l.rain[static_cast<size_t>(c)] = 500.0f;
    l.world(w);
    legends::sync(s, w);
    const int before = heads(s);
    beast_years(s, w, sp, 40);
    CHECK(heads(s) < before);
    beast_years(s, w, sp, 1500);
    const Population &p = s.legends.populations.front();
    CHECK_FALSE(p.living());
    CHECK(p.beasts.empty());
    CHECK(p.end == legends::End::Habitat);
    CHECK(p.ended_years > 50.0);
    // The desert comes back; they do not.
    l = with_desert();
    l.world(w);
    beast_years(s, w, sp, 500);
    CHECK(heads(s) == 0);
    CHECK(s.legends.populations.size() == 1);
    CHECK(count(s, RecordKind::Beast) == 0);  // it ended as it lived: unknown
}

TEST_CASE("legends: a developer's animals still need a country of their own") {
    Land l = with_desert(300.0);
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    std::string why;
    // From the far side of the world: the nearest country that can hold them, and all of them in it.
    REQUIRE(legends::place(s, w, legends::kGonda, w.grid().center(l.at(-1200.0, 0.0)), 0.0, why));
    REQUIRE(s.legends.populations.size() == 1);
    const Population &p = s.legends.populations.front();
    CHECK(p.placed);
    CHECK(p.beasts.size() >= static_cast<size_t>(legends::kLeastBreeders));
    for (const auto &b : p.beasts) CHECK(l.x(b.cell) > 300.0);
    CHECK_FALSE(legends::place(s, w, legends::kScrimador, w.grid().center(l.at(0.0, 0.0)), 0.0, why));
    CHECK(why.find("no home") != std::string::npos);
    CHECK(s.legends.populations.size() == 1);
}

TEST_CASE("legends: towns on their ground take it from them") {
    Land l = with_desert(900.0);
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    std::string why;
    REQUIRE(legends::place(s, w, legends::kGonda, w.grid().center(l.at(1250.0, 0.0)), 0.0, why));
    const double wild = s.legends.populations.front().now_km2;
    for (double x = 1000.0; x <= 1500.0; x += 250.0)
        for (double y = -500.0; y <= 500.0; y += 250.0) {
            Group &g = add_group(s, w, l.at(x, y), 3000.0, 1.0);
            g.rank = static_cast<int32_t>(SettlementLevel::Town);
            g.survival.home = Home::Village;
        }
    beast_years(s, w, sp, 6);
    CHECK(s.legends.populations.front().now_km2 < 0.75 * wild);
}

// --- What people come to know ----------------------------------------------------------------------------

TEST_CASE("legends: signs come first, then a story, then a sight of it; and trouble keeps people off that ground") {
    Land l = with_desert(900.0);
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    std::string why;
    REQUIRE(legends::place(s, w, legends::kGonda, w.grid().center(l.at(1250.0, 0.0)), 0.0, why));
    // Four villages along the desert's edge.
    for (const double y : {-600.0, -200.0, 200.0, 600.0}) add_group(s, w, l.at(930.0, y), 500.0, 1.0).name = "Edge";
    std::vector<legends::Knowing> stages{legends::Knowing::Nothing};
    double first_sign = -1.0, first_sight = -1.0;
    for (int year = 0; year < 1500; ++year) {
        beast_years(s, w, sp, 1);
        if (s.legends.lore.empty()) continue;
        const auto &lore = s.legends.lore.front();
        if (lore.stage != stages.back()) stages.push_back(lore.stage);
        if (first_sign < 0.0 && lore.signs > 0) first_sign = s.season_start_years;
        if (first_sight < 0.0 && lore.stage >= legends::Knowing::Seen) first_sight = s.season_start_years;
        if (lore.harms > 0 && first_sight >= 0.0) break;
    }
    CHECK(stages.size() >= 3);
    CHECK(first_sign >= 0.0);
    CHECK(first_sight > first_sign);
    REQUIRE(!s.legends.lore.empty());
    const legends::Lore &lore = s.legends.lore.front();
    REQUIRE(lore.harms > 0);
    CHECK_FALSE(lore.name.empty());
    CHECK(count(s, RecordKind::Beast) >= 1);
    // Local, and in proportion: a few dead, a circle of ground gone round, the villages all still there.
    CHECK(lore.dead <= 12.0f);
    CHECK(s.groups.size() == 4);
    CHECK(s.population() > 1900.0);
    REQUIRE(!s.legends.shunned.empty());
    CHECK(s.legends.shunned.size() < 12);
    CHECK(w.shunned() == s.legends.shunned);
    const int32_t feared = s.legends.shunned.front().first;
    CHECK(w.distance_km(feared, lore.harm_cell) <= legends::kShunKm);
    SocietyWorld calm;
    l.world(calm);
    CHECK(w.travel(feared) > 1.3 * calm.travel(feared));
    // For a season the animal is to be looked for on its own ground, on the village's side of it; then where it went.
    const auto met = std::find_if(s.legends.sightings.rbegin(), s.legends.sightings.rend(), [](const legends::Sighting &e) {
        return e.what == legends::Happening::Sign || e.what == legends::Happening::Sighting || e.what == legends::Happening::Harm;
    });
    REQUIRE(met != s.legends.sightings.rend());
    const Population *pop = s.legends.population(met->population);
    REQUIRE(pop);
    const double km = w.radius_km();
    const auto away = [&](const Vec3 &a, const Vec3 &b) { return std::acos(std::clamp(dot(a, b), -1.0, 1.0)) * km; };
    legends::Beast b;
    b.id = met->beast;
    b.cell = met->cell;
    const legends::Whereabouts soon = legends::whereabouts(s, w.grid(), km, *pop, b, met->years);
    const legends::Whereabouts late = legends::whereabouts(s, w.grid(), km, *pop, b, met->years + 2.0);
    const Vec3 village = w.grid().center(s.group(met->group)->cell);
    CHECK(soon.met);
    CHECK_FALSE(late.met);
    CHECK(away(soon.at, village) <= away(late.at, village) + 1.0);
    CHECK(w.grid().cell_at(late.at) == met->cell);
    // They tell it as a place to keep away from.
    CHECK(std::any_of(s.myths.begin(), s.myths.end(), [](const Myth &m) { return m.kind == MythKind::Beast && !m.blessed; }));
    // Nothing they say names what it is.
    for (const RecordEntry &e : s.record)
        if (e.kind == RecordKind::Beast)
            for (const std::string *t : {&e.title, &e.text, &e.cause, &e.effect, &e.next}) {
                CHECK(t->find("urrowback") == std::string::npos);
                CHECK(t->find("{at}") == std::string::npos);
            }
    // In time, with nobody hurt, they stop going round.
    s.legends.populations.clear();
    beast_years(s, w, sp, 70);
    CHECK(s.legends.shunned.empty());
    CHECK(w.travel(feared) == doctest::Approx(calm.travel(feared)));
    // And what nobody has met for generations is only a story.
    beast_years(s, w, sp, 80);
    REQUIRE(!s.legends.lore.empty());
    CHECK(s.legends.lore.front().stage == legends::Knowing::Story);
}

TEST_CASE("legends: ways by sea and by land go round what is feared, and come back") {
    Land l;
    SocietyWorld w;
    l.world(w);
    const int from = l.at(-500.0, 0.0), to = l.at(500.0, 0.0);
    w.trade_search({from}, {1}, 1e9, to);
    const double days = w.searched_cost(to);
    std::vector<std::pair<int32_t, float>> feared;
    for (const int32_t c : w.path_back(to))
        if (c != from && c != to) feared.emplace_back(c, 1.6f);
    std::sort(feared.begin(), feared.end());
    REQUIRE(feared.size() > 3);
    const uint64_t serial = w.pass_serial();
    w.set_shunned(feared);
    CHECK(w.pass_serial() != serial);  // the trade links are worked out again
    w.trade_search({from}, {1}, 1e9, to);
    CHECK(w.searched_cost(to) > days);
    CHECK(w.searched_cost(to) < 1.6 * days);
    const auto round = w.path_back(to);
    int through = 0;
    for (const int32_t c : round) through += std::any_of(feared.begin(), feared.end(), [&](const auto &f) { return f.first == c; });
    CHECK(through < static_cast<int>(feared.size()));
    w.set_shunned({});
    w.trade_search({from}, {1}, 1e9, to);
    CHECK(w.searched_cost(to) == doctest::Approx(days));
}

TEST_CASE("legends: a peaceful giant becomes a blessing, and a story reaches those who never saw it") {
    Land l;
    for (int c = 0; c < l.grid->cell_count(); ++c)
        if (l.on_land(c) && l.x(c) > 0.0) {
            l.temp[static_cast<size_t>(c)] = 0.0f;
            l.rain[static_cast<size_t>(c)] = 700.0f;
        }
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    std::string why;
    REQUIRE_MESSAGE(legends::place(s, w, legends::kOrnadon, w.grid().center(l.at(600.0, 0.0)), 0.0, why), why);
    add_people(s, w.grid().center(l.at(-900.0, 0.0)), "Kesh");
    for (const double y : {-500.0, 0.0, 500.0}) add_group(s, w, l.at(400.0, y), 400.0, 1.0).name = "Glade";
    add_group(s, w, l.at(-900.0, 0.0), 400.0, 1.0, s.peoples.back().id).name = "Far";
    Contact c;
    c.a = s.peoples.front().id;
    c.b = s.peoples.back().id;
    c.group_a = s.groups.front().id;
    c.group_b = s.groups.back().id;
    s.contacts.push_back(c);
    beast_years(s, w, sp, 900);
    const auto of = [&](int32_t people) -> const legends::Lore * {
        for (const auto &k : s.legends.lore)
            if (k.people == people) return &k;
        return nullptr;
    };
    const legends::Lore *near = of(c.a), *far = of(c.b);
    REQUIRE(near);
    REQUIRE(far);
    CHECK(near->sightings > 0);
    CHECK(near->harms == 0);
    CHECK(far->sightings == 0);
    CHECK(far->stage == legends::Knowing::Story);
    CHECK(far->heard_from == c.a);
    CHECK(far->name == near->name);
    CHECK(std::any_of(s.myths.begin(), s.myths.end(), [&](const Myth &m) { return m.kind == MythKind::Beast && m.blessed && m.people == c.a; }));
    CHECK(s.legends.shunned.empty());
}

TEST_CASE("legends: a beyunga runs boats down by accident, and is not feared for it") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    // One animal lying off a shore with two villages on it: only the larger one keeps boats.
    const double reach = legends::rules(legends::kBeyunga).notice_km;
    int sea = -1;
    std::vector<int> shore;
    for (int c = 0; c < l.grid->cell_count() && shore.size() < 2; ++c) {
        if (l.on_land(c) || angle_between(l.grid->center(c), l.home) * Land::R > 1900.0) continue;
        sea = c;
        shore.clear();
        for (int d = 0; d < l.grid->cell_count(); ++d)
            if (l.on_land(d) && w.land(d).coast && w.distance_km(c, d) < reach) shore.push_back(d);
    }
    REQUIRE(shore.size() >= 2);
    Population p;
    p.kind = legends::kBeyunga;
    legends::Beast b;
    b.id = 0;
    b.cell = b.from = sea;
    b.born_years = -100.0f;
    p.beasts = {b};
    s.legends.populations = {p};
    s.legends.next_population = 1;
    add_group(s, w, shore[0], 1000.0, 1.0).survival.home = Home::Village;
    add_group(s, w, shore[1], 100.0, 1.0).survival.home = Home::Village;
    const int32_t boats = s.groups[0].id, none = s.groups[1].id;
    double worst = 0.0;
    for (int season = 0; season < 20000 * people::kSeasons; ++season) {
        s.groups[0].population = 1000.0;
        detail::Ctx x{s, w, sp, {}};
        x.now = s.season_end_years();
        b.born_years = static_cast<float>(x.now - 100.0);
        s.legends.populations[0].beasts = {b};  // held off this shore: they wander
        detail::seasonal_beasts(x, false);
        worst = std::max(worst, 1000.0 - s.groups[0].population);
        CHECK(s.groups[1].population == 100.0);
        ++s.season;
        s.season_start_years = x.now;
    }
    REQUIRE(!s.legends.lore.empty());
    const legends::Lore &lore = s.legends.lore.front();
    CHECK(lore.harms > 1);
    CHECK(worst >= 1.0);
    CHECK(worst <= legends::rules(legends::kBeyunga).harm_most);
    for (const legends::Sighting &e : s.legends.sightings)
        if (e.what == legends::Happening::Harm) CHECK(e.group == boats);
    CHECK(none != boats);
    CHECK(s.legends.shunned.empty());
    CHECK_FALSE(std::any_of(s.myths.begin(), s.myths.end(), [](const Myth &m) { return m.kind == MythKind::Beast && !m.blessed; }));
    CHECK(std::any_of(s.record.begin(), s.record.end(), [](const RecordEntry &e) { return e.kind == RecordKind::Beast && e.title.find("run down") != std::string::npos; }));
}

TEST_CASE("legends: a rimbore ignores people, and turns on those who hunt it") {
    Land l;
    SocietyWorld w;
    l.world(w);
    Species sp = species_at(l);
    Society s = farming_society(w, sp);
    // One animal held off a shore with a large village that keeps boats and has seen it.
    const double reach = 0.6 * legends::rules(legends::kRimbore).notice_km;  // as far as hunters go
    int sea = -1, shore = -1;
    for (int c = 0; c < l.grid->cell_count() && shore < 0; ++c) {
        if (l.on_land(c) || angle_between(l.grid->center(c), l.home) * Land::R > 1900.0) continue;
        for (int d = 0; d < l.grid->cell_count(); ++d)
            if (l.on_land(d) && w.land(d).coast && w.distance_km(c, d) < reach) {
                sea = c;
                shore = d;
                break;
            }
    }
    REQUIRE(shore >= 0);
    add_group(s, w, shore, 4000.0, 1.0).survival.home = Home::Village;
    Population p;
    p.kind = legends::kRimbore;
    p.range = {sea};
    legends::Beast b;
    b.id = 0;
    b.cell = b.from = sea;
    s.legends.next_population = 1;
    legends::Lore seen;
    seen.people = s.groups[0].people;
    seen.population = 0;
    seen.kind = legends::kRimbore;
    seen.stage = legends::Knowing::Seen;
    seen.name = "Takrun";
    int turned = 0, killed = 0;
    int32_t last = -1;
    const auto run = [&](int years, bool careful) {
        turned = killed = 0;
        for (int i = 0; i < years; ++i) {
            s.groups[0].population = 4000.0;
            detail::Ctx x{s, w, sp, {}};
            x.now = s.season_end_years();
            seen.last_years = static_cast<float>(x.now);
            seen.careful = careful;
            b.born_years = static_cast<float>(x.now - 100.0);
            p.beasts = {b};
            s.legends.populations = {p};
            s.legends.lore = {seen};
            detail::seasonal_beasts(x, true);
            for (auto e = s.record.rbegin(); e != s.record.rend() && e->id > last; ++e)
                turned += e->title.find("turns on the hunters") != std::string::npos;
            if (!s.record.empty()) last = std::max(last, s.record.back().id);
            killed += s.legends.populations[0].hunted;
            ++s.season;
            s.season_start_years = x.now;
        }
    };
    run(40000, false);
    CHECK(killed > 0);             // it can be done
    CHECK(turned > 3 * killed);    // and mostly is not
    CHECK(std::any_of(s.record.begin(), s.record.end(), [](const RecordEntry &e) { return e.title.find("overturned") != std::string::npos; }));
    CHECK(s.legends.shunned.empty());
    run(20000, true);              // those who know its ways leave it be
    CHECK(killed == 0);
    CHECK(turned == 0);
}

// --- The archnid's hunts ------------------------------------------------------------------------------

namespace {

// Archnids held on a cell of the made-up land, beside whatever people the test puts there.
struct Hunt {
    Land l;
    SocietyWorld w;
    Species sp;
    Society s;
    int den = -1;

    explicit Hunt(Land land = Land(), int beasts = 1) : l(std::move(land)) {
        l.world(w);
        sp = species_at(l);
        s = farming_society(w, sp);
        den = l.at(0.0, 0.0);
        Population p;
        p.kind = legends::kArchnid;
        p.range = {den};
        p.heart = den;
        for (int i = 0; i < beasts; ++i) {
            legends::Beast b;
            b.id = p.next_beast++;
            b.cell = b.from = den;
            p.beasts.push_back(b);
        }
        s.legends.populations = {p};
        s.legends.next_population = 1;
    }
    Group &people_at(double x_km, double n, bool fire) {
        Group &g = add_group(s, w, l.at(x_km, 0.0), n, 1.0);
        g.survival.home = Home::Band;
        g.survival.fire = fire;
        return g;
    }
    void season() {
        detail::Ctx x{s, w, sp, {}};
        x.now = s.season_end_years();
        detail::seasonal_beasts(x, false);  // (no year's end: nothing is born or dies but by the hunt)
        ++s.season;
        s.season_start_years = x.now;
    }
    bool alive() const { return !s.legends.populations[0].beasts.empty(); }
    const legends::Beast &beast() const { return s.legends.populations[0].beasts[0]; }
    bool until_found() {
        for (int i = 0; i < 4000 && beast().prey < 0; ++i) season();
        return beast().prey >= 0;
    }
    bool told(const char *words) const {
        return std::any_of(s.record.begin(), s.record.end(), [&](const RecordEntry &e) { return e.title.find(words) != std::string::npos; });
    }
};

}  // namespace

TEST_CASE("legends: an archnid follows the band it finds, and a band with fire kills it") {
    Hunt h;
    h.people_at(0.0, 120.0, true);
    REQUIRE(h.until_found());
    CHECK(h.beast().prey == h.s.groups[0].id);
    CHECK(h.s.groups[0].population == 120.0);  // finding them costs nothing yet
    // They move on; it comes after them.
    h.s.groups[0].cell = h.l.at(700.0, 0.0);
    for (int i = 0; i < 3 && h.alive() && h.beast().nights == 0; ++i) h.season();
    REQUIRE(h.alive());
    CHECK(h.beast().nights == 1);
    CHECK(h.w.distance_km(h.beast().cell, h.s.groups[0].cell) <= 1.5 * h.w.habitats().cell_km());
    CHECK(h.s.groups[0].population < 120.0);
    float wounds = 0.0f;
    int seasons = 0;
    while (h.alive() && h.beast().prey >= 0 && seasons++ < 60) {
        CHECK(h.beast().wounds >= wounds);  // no rest while it hunts
        wounds = h.beast().wounds;
        h.season();
    }
    CHECK_FALSE(h.alive());
    CHECK(seasons > 1);  // it takes more than a night
    CHECK(h.s.legends.populations[0].hunted == 1);
    CHECK_FALSE(h.s.legends.populations[0].living());
    CHECK(h.s.groups[0].population > 50.0);
    CHECK(h.told("taken in the night"));
    CHECK(h.told("hunts the people"));
    CHECK(h.told("kills"));
    for (const RecordEntry &e : h.s.record)
        for (const std::string *t : {&e.title, &e.text, &e.cause, &e.effect, &e.next}) CHECK(t->find("loamstrider") == std::string::npos);
}

TEST_CASE("legends: an archnid eats a band too few and too cold to stop it, to the last one") {
    Hunt h;
    const int32_t band = h.people_at(0.0, 32.0, false).id;
    h.people_at(1500.0, 200.0, true);  // others, far off: these are not the last people there are
    REQUIRE(h.until_found());
    REQUIRE(h.beast().prey == band);
    for (int i = 0; i < 80 && h.s.group(band); ++i) h.season();
    REQUIRE(h.alive());
    CHECK_FALSE(h.s.group(band));  // gone, not left standing empty
    CHECK(h.s.groups.size() == 1);
    CHECK(h.s.groups[0].population == 200.0);
    CHECK(h.beast().prey < 0);
    CHECK(h.told("Nobody is left at"));
    CHECK(h.beast().wounds > 0.0f);
    const float wounds = h.beast().wounds;
    h.season();
    CHECK(h.beast().wounds < wounds);  // and it mends
}

TEST_CASE("legends: an archnid does not take the last people on the planet") {
    Hunt h;
    h.people_at(0.0, 32.0, false);
    REQUIRE(h.until_found());
    for (int i = 0; i < 80 && h.beast().prey >= 0; ++i) h.season();
    REQUIRE(h.alive());
    CHECK(h.beast().prey < 0);
    REQUIRE(h.s.groups.size() == 1);
    CHECK(h.s.groups[0].population == people::kMinGroup);
    CHECK(h.told("The few left"));
    CHECK_FALSE(h.told("Nobody is left at"));
    for (int i = 0; i < 400; ++i) h.season();
    CHECK(h.beast().prey < 0);  // there is nobody it may take
    CHECK(h.s.groups[0].population == people::kMinGroup);
}

TEST_CASE("legends: an archnid cannot follow people over the sea") {
    Land land;
    for (int c = 0; c < land.grid->cell_count(); ++c) {
        const double km = angle_between(land.grid->center(c), land.home) * Land::R;
        if (km > 2300.0 && km < 2900.0 && land.x(c) > 1900.0) land.elev[static_cast<size_t>(c)] = 200.0f;  // an island
    }
    Hunt h(std::move(land));
    h.people_at(0.0, 120.0, true);
    REQUIRE(h.until_found());
    const int island = h.l.at(2600.0, 0.0);
    REQUIRE(h.l.on_land(island));
    h.s.groups[0].cell = island;
    for (int i = 0; i < legends::kLostSeasons; ++i) {
        CHECK(h.beast().prey >= 0);
        h.season();
        CHECK(h.w.height_m(h.beast().cell) > 0.0);
    }
    CHECK(h.beast().prey < 0);
    CHECK(h.beast().nights == 0);
    CHECK(h.s.groups[0].population == 120.0);
    CHECK_FALSE(h.told("taken in the night"));  // they never knew it was after them
    CHECK_FALSE(h.told("comes no more"));
}

TEST_CASE("legends: one archnid to a band, and none to a town or to more than it can take on") {
    Hunt two(Land(), 2);
    two.people_at(0.0, 300.0, true);
    const auto hunters = [&] {
        int n = 0;
        for (const auto &b : two.s.legends.populations[0].beasts) n += b.prey >= 0;
        return n;
    };
    const auto left_alone = [&](double n, int32_t rank) {
        two.s.groups[0].population = n;
        two.s.groups[0].rank = rank;
        for (int i = 0; i < 2000; ++i) {
            two.season();
            if (hunters() > 0) return false;
        }
        return true;
    };
    CHECK(left_alone(legends::kMostPrey + 1.0, 0));
    CHECK(left_alone(300.0, static_cast<int32_t>(SettlementLevel::Town)));
    two.s.groups[0].rank = 0;
    for (int i = 0; i < 4000 && hunters() == 0; ++i) two.season();
    REQUIRE(hunters() == 1);
    // Grown too many for it while it hunts them: it goes.
    two.s.groups[0].population = legends::kMostPrey + 100.0;
    two.season();
    CHECK(hunters() == 0);
    two.s.groups[0].population = 300.0;
    for (int i = 0; i < 4000 && two.alive(); ++i) {
        two.season();
        if (two.s.groups.empty()) break;
        two.s.groups[0].population = 300.0;
        REQUIRE(hunters() <= 1);
    }
    CHECK(two.told("kills"));
}

// --- Keeping it --------------------------------------------------------------------------------------------

TEST_CASE("legends: a save goes on exactly as the world it was made from") {
    World a = made(3, 6, false);
    REQUIRE(a);
    a->apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    a->apply(Command::playtest(PlaytestAid::Uncapped, true));
    a->apply(Command::set_speed(society::kLastSpeedIndex));
    int placed = 0;
    for (const int kind : {legends::kLacereon, legends::kMirewallow, legends::kBeyunga, legends::kArchnid}) {
        const int32_t at = nearest_home(*a, kind, a->species().origin);
        if (at < 0) continue;
        a->apply(Command::place_beast(kind, a->society_world().grid().center(at)));
        ++placed;
    }
    REQUIRE(placed >= 2);
    CHECK(heads(a->society()) > 8);
    run_years(*a, 60.0);
    const auto bytes = a->save();
    World b = std::make_unique<Simulation>();
    std::string error;
    REQUIRE_MESSAGE(b->load(bytes.data(), bytes.size(), error), error);
    CHECK(heads(b->society()) == heads(a->society()));
    CHECK(b->state_hash() == a->state_hash());
    a->apply(Command::set_paused(false));
    b->apply(Command::set_paused(false));
    for (int i = 0; i < 40; ++i) {
        a->step();
        b->step();
    }
    CHECK(b->era_years() == a->era_years());
    CHECK(b->state_hash() == a->state_hash());
    ByteWriter wa, wb;
    a->society().legends.save(wa);
    b->society().legends.save(wb);
    CHECK(wa.bytes() == wb.bytes());
}

TEST_CASE("legends: beasts saved before there were hunts still load") {
    legends::State st;
    st.lived = true;
    st.next_population = 1;
    Population p;
    p.kind = legends::kArchnid;
    p.heart = 4;
    p.next_beast = 1;
    p.beasts = {{0, 4, 4, -20.0f}};
    st.populations.push_back(p);
    ByteWriter w;
    st.save(w);
    // Version 62 wrote an animal as far as the year of its birth: cut the five fields that follow it.
    auto old = w.bytes();
    const float born = -20.0f;
    const auto *mark = reinterpret_cast<const uint8_t *>(&born);
    const auto at = std::search(old.begin(), old.end(), mark, mark + sizeof(born));
    REQUIRE(at != old.end());
    old.erase(at + 4, at + 24);
    ByteReader r(old.data(), old.size());
    legends::State t;
    REQUIRE(t.load(r, 100, false));
    CHECK(r.remaining() == 0);
    REQUIRE(t.populations.size() == 1);
    CHECK(t.populations[0].beasts[0].born_years == born);
    CHECK(t.populations[0].beasts[0].prey == -1);
}

TEST_CASE("legends: damaged data is refused") {
    legends::State st;
    st.lived = true;
    st.next_population = 1;
    Population p;
    p.kind = legends::kScrimador;
    p.heart = 4;
    p.next_beast = 2;
    p.beasts = {{0, 4, 4, -20.0f}, {1, 5, 4, -30.0f, 7, 0.4f, 3, 9, 1}};
    p.range = {4, 5, 6};
    st.populations.push_back(p);
    st.shunned = {{2, 1.5f}, {3, 1.5f}};
    ByteWriter w;
    st.save(w);
    const auto good = w.bytes();
    const auto loads = [](const std::vector<uint8_t> &bytes) {
        ByteReader r(bytes.data(), bytes.size());
        legends::State t;
        return t.load(r, 100);
    };
    const auto broken = [&](auto change) {
        legends::State t = st;
        change(t);
        ByteWriter v;
        t.save(v);
        return !loads(v.bytes());
    };
    CHECK(loads(good));
    {
        ByteReader r(good.data(), good.size());
        legends::State t;
        REQUIRE(t.load(r, 100));
        const legends::Beast &b = t.populations[0].beasts[1];
        CHECK(b.prey == 7);
        CHECK(b.wounds == 0.4f);
        CHECK(b.nights == 3);
        CHECK(b.taken == 9);
        CHECK(b.lost == 1);
    }
    CHECK(broken([](legends::State &t) { t.populations[0].beasts[0].prey = -2; }));
    CHECK(broken([](legends::State &t) { t.populations[0].beasts[0].wounds = 2.0f; }));
    CHECK(broken([](legends::State &t) { t.populations[0].beasts[0].nights = -1; }));
    for (size_t n = 0; n < good.size(); ++n) CHECK_FALSE(loads({good.begin(), good.begin() + static_cast<std::ptrdiff_t>(n)}));
    CHECK(broken([](legends::State &t) { t.populations[0].kind = legends::kKinds; }));
    CHECK(broken([](legends::State &t) { t.populations[0].beasts[0].cell = 100; }));
    CHECK(broken([](legends::State &t) { t.populations[0].beasts[1].id = 7; }));
    CHECK(broken([](legends::State &t) { t.populations[0].beasts.clear(); }));  // living, with nobody left
    CHECK(broken([](legends::State &t) { t.populations[0].range = {6, 5}; }));
    CHECK(broken([](legends::State &t) { t.shunned = {{3, 1.5f}, {2, 1.5f}}; }));
    CHECK(broken([](legends::State &t) { t.shunned[0].second = 0.0f; }));
    CHECK(broken([](legends::State &t) { t.gravity_g = std::nan(""); }));
}
