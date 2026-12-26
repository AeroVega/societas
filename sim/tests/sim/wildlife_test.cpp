// The planet's animals (sim/wildlife.h): which live where, how their numbers move, what people do
// to them and they to people. Scenarios on the made-up land and on real worlds.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "societas/sim/wildlife.h"
#include "made_up_land.h"
#include "../../core/src/sim/society_internal.h"

using namespace societas;
using namespace societas::detail;
namespace wl = societas::wildlife;

namespace {

const int kDiagnosticYears = std::getenv("SOCIETAS_YEARS") ? std::atoi(std::getenv("SOCIETAS_YEARS")) : 300;

double ms_since(std::chrono::steady_clock::time_point t) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}

}  // namespace

// What each world has and how it holds, for tuning: build/sim_tests.exe -tc="diagnostic: wildlife*" --no-skip
TEST_CASE("diagnostic: wildlife on real worlds" * doctest::skip()) {
    const char *seeds = std::getenv("SOCIETAS_SEEDS");
    std::string list = seeds && *seeds ? seeds : "1,7,22";
    for (size_t at = 0; at < list.size();) {
        const size_t end = std::min(list.find(',', at), list.size());
        const uint64_t seed = std::strtoull(list.substr(at, end - at).c_str(), nullptr, 10);
        at = end + 1;
        Simulation sim;
        WorldConfig cfg;
        cfg.seed = seed;
        cfg.use_presets = true;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        sim.apply(Command::of(CommandType::Commit));
        SocietyWorld &w = sim.society_world_mut();
        wl::State st;
        wl::History h;
        auto t0 = std::chrono::steady_clock::now();
        wl::assemble(st, w, h);
        std::printf("\nseed %llu: assembled in %.0f ms, %zu entries, %zu districts\n", static_cast<unsigned long long>(seed), ms_since(t0), st.n.size(),
                    st.table->district.size());
        std::array<double, wl::kSpecies> start{}, low{}, high{};
        for (int s = 0; s < wl::kSpecies; ++s) start[s] = low[s] = high[s] = st.total(s);
        t0 = std::chrono::steady_clock::now();
        for (int y = 0; y < kDiagnosticYears; ++y) {
            wl::step(st, w, y, 1.0, {});
            for (int s = 0; s < wl::kSpecies; ++s) {
                const double n = st.total(s);
                low[s] = std::min(low[s], n);
                high[s] = std::max(high[s], n);
            }
        }
        std::printf("%d years in %.0f ms\n", kDiagnosticYears, ms_since(t0));
        for (int s = 0; s < wl::kSpecies; ++s) {
            double cap = 0.0;
            int places = 0, could = 0;
            for (size_t e = 0; e < st.n.size(); ++e)
                if (st.table->who[e] == s) {
                    cap += st.table->cap[e];
                    places += st.n[e] > 0.0f;
                    could += st.table->cap[e] > 0.0f;
                }
            std::printf("%-13s %d start %.3g now %.3g low %.2f high %.2f  of room %.2f  districts %d/%d\n", wl::species(s).id, st.arose[s], start[s], st.total(s),
                        low[s] / std::max(start[s], 1.0), high[s] / std::max(start[s], 1.0), st.total(s) / std::max(cap, 1.0), places, could);
        }
        // How the refs sit against what stands.
        std::vector<double> game, fish;
        const wl::Table &t = *st.table;
        for (int c = 0; c < static_cast<int>(t.parent.size()); ++c) {
            if (!(t.ground[c].kind & wl::Ground::kLand) || w.land(c).forage <= 0.0) continue;
            game.push_back(wl::game_worth(st, c));
            if (t.ground[c].kind & (wl::Ground::kRiver | wl::Ground::kLake | wl::Ground::kCoast)) fish.push_back(wl::fish_worth(st, c));
        }
        for (auto *v : {&game, &fish}) {
            std::sort(v->begin(), v->end());
            std::printf("%s worth: ", v == &game ? "game" : "fish");
            for (const double q : {0.02, 0.1, 0.25, 0.5, 0.75, 0.9, 0.98}) std::printf(" %.2f", v->empty() ? 0.0 : (*v)[static_cast<size_t>(q * (v->size() - 1))]);
            std::printf("\n");
        }
        for (int warm = 0; warm < 5; ++warm) {
            std::printf("kg/km2 by plants, %d C:", warm * 9 - 9);
            for (int bin = 0; bin < 8; ++bin) {
                std::vector<double> kg;
                for (int c = 0; c < static_cast<int>(t.parent.size()); c += 3) {
                    const wl::Ground &g = t.ground[c];
                    const double plants = std::min(1.0 / (1.0 + std::exp(1.315 - 0.119 * g.temp_c)), 1.0 - std::exp(-0.000664 * g.rain_mm));
                    if ((g.kind & wl::Ground::kLand) && static_cast<int>(plants * 10) == bin && static_cast<int>(std::floor((g.temp_c + 13.5) / 9.0)) == warm)
                        kg.push_back(wl::game_kg_km2(st, c));
                }
                std::sort(kg.begin(), kg.end());
                if (kg.size() < 60) std::printf("       -     ");
                else std::printf(" %4.0f/%4.0f/%4.0f", kg[kg.size() / 5], kg[kg.size() / 2], kg[kg.size() * 4 / 5]);
            }
            std::printf("\n");
        }
        for (const wl::Loss &l : st.losses) std::printf("lost: %s year %.0f cause %d\n", wl::species(l.species).id, l.years, l.cause);
    }
}

// A whole history, for reading: what is hunted out, kept, named and told. SOCIETAS_SEEDS, SOCIETAS_YEARS.
TEST_CASE("diagnostic: wildlife through a history" * doctest::skip()) {
    const char *seeds = std::getenv("SOCIETAS_SEEDS");
    const uint64_t seed = seeds && *seeds ? std::strtoull(seeds, nullptr, 10) : 1;
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    auto t0 = std::chrono::steady_clock::now();
    sim.apply(Command::of(CommandType::Commit));
    std::printf("seed %llu committed in %.0f ms\n", static_cast<unsigned long long>(seed), ms_since(t0));
    Society s = sim.society();
    Species sp = sim.species();
    SocietyWorld &w = sim.society_world_mut();
    if (std::getenv("SOCIETAS_NO_WILDLIFE")) s.wildlife = wl::State{};
    int32_t last_record = 0;
    t0 = std::chrono::steady_clock::now();
    double years = 0.0;
    for (int y = 0; y < kDiagnosticYears; ++y) {
        years += 1.0;
        advance_society(s, w, sp, years);
        for (const RecordEntry &e : s.record) {
            if (e.id <= last_record) continue;
            last_record = e.id;
            bool animal = e.title.find("tame") != std::string::npos || e.title.find("keep") != std::string::npos || e.title.find("Tame") != std::string::npos ||
                          e.title.find("kept") != std::string::npos || e.title.find("No more") != std::string::npos || e.title.find("last ") != std::string::npos ||
                          e.title.find("call it") != std::string::npos || e.title.find(" and the ") != std::string::npos || e.title.find("come back") != std::string::npos || e.title.find("line of") != std::string::npos;
            if (animal) std::printf("  %4.0f %s | %s\n", e.years, e.title.c_str(), e.text.c_str());
        }
        if ((y + 1) % std::max(1, kDiagnosticYears / 6) == 0) {
            double pop = 0.0, game = 0.0, fish = 0.0, pasture = 0.0, fields = 0.0;
            int farming = 0, herding = 0;
            for (const Group &g : s.groups) {
                pop += g.population;
                game += g.population * g.animals.game;
                fish += g.population * g.animals.fishery;
                pasture += g.population * g.animals.pasture;
                fields += g.population * g.animals.fields;
                farming += g.way == Way::Farming;
                herding += g.way == Way::Herding;
            }
            std::array<int, wl::kSpecies> kept{}, tame{};
            for (const wl::Folk &f : s.wildlife.folk)
                for (const wl::Keep &k : f.keeps) (k.bond >= 1.0f ? kept : tame)[k.species] += k.bond >= wl::kTamed;
            std::printf("year %d: %.0f people, %zu places (%d farm, %d herd), %zu peoples; game %.2f fish %.2f pasture %.2f fields %.2f; %.1f s\n   kept/tame:", y + 1, pop, s.groups.size(),
                        farming, herding, s.peoples.size(), game / pop, fish / pop, pasture / pop, fields / pop, ms_since(t0) / 1000.0);
            for (int k = 0; k < wl::kSpecies; ++k)
                if (kept[k] || tame[k]) std::printf(" %s %d/%d", wl::species(k).id, kept[k], tame[k]);
            std::printf("\n");
        }
    }
    for (const wl::Loss &l : s.wildlife.losses) std::printf("lost: %s year %.0f cause %d\n", wl::species(l.species).id, l.years, l.cause);
    std::printf("lore %zu lines %zu\n", s.wildlife.lore.size(), s.wildlife.lines.size());
}

// --- The made-up continent, with a climate from pole-side cold to equator-side heat and from a wet west to a dry east ---

namespace {

struct Wild {
    Land land;
    SocietyWorld world;
    wl::State st;

    explicit Wild(uint64_t seed = 7, double warmer = 0.0) {
        shape(warmer);
        std::vector<uint16_t> th(land.temp.size()), rh(land.rain.size());
        for (size_t i = 0; i < land.temp.size(); ++i) {
            th[i] = float_to_half(land.temp[i]);
            rh[i] = float_to_half(land.rain[i]);
        }
        world.build(land.grid, land.elev, 0.0, Land::R, seed, th, rh, land.home, {}, {}, drainage::kLowest);
        wl::assemble(st, world, {});
    }
    void shape(double warmer) {
        for (int c = 0; c < land.grid->cell_count(); ++c) {
            land.temp[c] = static_cast<float>(9.0 - 0.011 * land.y(c) + warmer);
            land.rain[c] = static_cast<float>(std::clamp(900.0 - 0.45 * land.x(c), 60.0, 1800.0));
        }
    }
    // Another climate over the same land, as the world changes in play: the animals stay where they are.
    void climate(double warmer) {
        shape(warmer);
        land.world(world);
        wl::sync(st, world);
    }
    double n(const char *id) const { return st.total(wl::species_by_id(id)); }
    std::vector<wl::Pressure> everywhere(const wl::Pressure &p) const { return std::vector<wl::Pressure>(st.table->district.size(), p); }
    void years(int from, int count, const std::vector<wl::Pressure> &p = {}) {
        for (int y = 0; y < count; ++y) wl::step(st, world, from + y, 1.0, p);
    }
    // Everything of these kinds gone, by hand.
    void take(std::initializer_list<const char *> ids) {
        for (const char *id : ids)
            for (size_t e = 0; e < st.n.size(); ++e)
                if (st.table->who[e] == wl::species_by_id(id)) st.n[e] = 0.0f;
    }
    // Enough of them everywhere they could live, whatever this world's own history gave it.
    void bring(std::initializer_list<const char *> ids) {
        for (const char *id : ids)
            for (size_t e = 0; e < st.n.size(); ++e)
                if (st.table->who[e] == wl::species_by_id(id)) {
                    st.n[e] = 0.5f * st.table->cap[e];
                    st.arose[st.table->who[e]] = 1;
                }
    }
    template <class F> double where(const char *id, F f) const {  // the mean of f over its animals
        double sum = 0.0, all = 0.0;
        const int s = wl::species_by_id(id);
        for (int c = 0; c < land.grid->cell_count(); ++c) {
            const double d = wl::density_at(st, s, c);
            sum += d * f(c);
            all += d;
        }
        return all > 0.0 ? sum / all : 0.0;
    }
};

}  // namespace

TEST_CASE("wildlife: the species table is sound, and most kinds can never be bred by people") {
    CHECK(std::string(wl::species(22).id) == "cliffwing");
    CHECK(std::string(wl::species(34).id) == "arcback");
    CHECK(std::string(wl::species(35).id) == "shorecrab");
    int breeds = 0;
    for (int s = 0; s < wl::kSpecies; ++s) {
        const wl::Species &sp = wl::species(s);
        CAPTURE(std::string(sp.id));
        CHECK(wl::species_by_id(sp.id) == s);
        CHECK(sp.t0 < sp.t1);
        CHECK(sp.t1 < sp.t2);
        CHECK(sp.t2 < sp.t3);
        CHECK(sp.kg > 0.0);
        CHECK(sp.growth > 0.0);
        CHECK(sp.band_lo >= 1);
        CHECK(sp.band_hi >= sp.band_lo);
        if (sp.docile > 0.0f) {
            ++breeds;
            CHECK(sp.tameable);
            CHECK(sp.services != 0);
        }
    }
    CHECK(breeds >= 6);
    CHECK(breeds <= wl::kSpecies / 3);
}

TEST_CASE("wildlife: every country has its own animals, and no planet has them all") {
    Wild a(7), b(8), c(9);
    std::array<std::vector<uint8_t>, 3> sets{a.st.arose, b.st.arose, c.st.arose};
    CHECK(sets[0] != sets[1]);
    CHECK(sets[1] != sets[2]);
    for (const auto &arose : sets) {
        const int kinds = static_cast<int>(std::count(arose.begin(), arose.end(), 1));
        CHECK(kinds >= 15);
        CHECK(kinds < wl::kSpecies);
    }
    // Cold country and hot, wet and dry.
    a.bring({"snowdeer", "woolback", "lyrehorn", "duneback", "tuskbearer", "woodhart"});
    a.years(0, 60);
    const auto temp = [&](int k) { return static_cast<double>(a.land.temp[k]); };
    const auto rain = [&](int k) { return static_cast<double>(a.land.rain[k]); };
    CHECK(a.where("snowdeer", temp) < 4.0);
    CHECK(a.where("woolback", temp) < 0.0);
    CHECK(a.where("lyrehorn", temp) > 16.0);
    CHECK(a.where("duneback", rain) < 420.0);
    CHECK(a.where("woodhart", rain) > 600.0);
    // Nothing of the land in the sea, and no fish on dry ground.
    for (int k = 0; k < a.land.grid->cell_count(); ++k)
        for (int s = 0; s < wl::kSpecies; ++s) {
            if (wl::density_at(a.st, s, k) <= 0.0) continue;
            const uint8_t kind = a.st.table->ground[k].kind;
            const wl::Medium m = wl::species(s).medium;
            const bool fits = m == wl::Medium::Sea ? (kind & (wl::Ground::kShelf | wl::Ground::kDeep | wl::Ground::kCoast)) != 0
                              : m == wl::Medium::Fresh ? (kind & (wl::Ground::kRiver | wl::Ground::kLake | wl::Ground::kCoast)) != 0
                                                       : (kind & wl::Ground::kLand) != 0;
            CHECK(fits);
        }
}

TEST_CASE("wildlife: a world without people keeps its animals for a thousand years") {
    Wild w;
    std::array<double, wl::kSpecies> start{};
    w.years(0, 100);
    for (int s = 0; s < wl::kSpecies; ++s) start[s] = w.st.total(s);
    std::array<double, wl::kSpecies> low = start, high = start;
    for (int y = 100; y < 1000; ++y) {
        wl::step(w.st, w.world, y, 1.0, {});
        for (int s = 0; s < wl::kSpecies; ++s) {
            const double n = w.st.total(s);
            low[s] = std::min(low[s], n);
            high[s] = std::max(high[s], n);
        }
    }
    std::array<double, wl::kSpecies> room{};
    for (size_t e = 0; e < w.st.n.size(); ++e) room[w.st.table->who[e]] += w.st.table->cap[e];
    int moved = 0;
    for (int s = 0; s < wl::kSpecies; ++s) {
        CAPTURE(std::string(wl::species(s).id));
        CHECK(high[s] <= 1.3 * room[s]);  // (one that drifts over to a new shore may grow many times over, up to what the land holds)
        if (start[s] <= 0.0) continue;
        CHECK(low[s] > 0.2 * start[s]);
        moved += high[s] > 1.05 * low[s];
    }
    CHECK(moved > 5);  // alive, not a fixed number
    CHECK(w.st.losses.empty());
}

TEST_CASE("wildlife: migrants follow the seasons, and none are made or lost on the way") {
    Wild w;
    w.bring({"snowdeer"});
    w.years(0, 40);
    const auto cold = [&](int k) { return static_cast<double>(w.land.temp[k]); };
    const int s = wl::species_by_id("snowdeer");
    std::array<double, 4> stands{}, all{};
    for (int sy = 0; sy < 4; ++sy) {
        wl::season(w.st, w.world, sy);
        stands[sy] = w.where("snowdeer", cold);
        for (size_t e = 0; e < w.st.n.size(); ++e)
            if (w.st.table->who[e] == s) all[sy] += static_cast<double>(w.st.n[e]) * w.st.shift[e];
    }
    MESSAGE("mean warmth where they stand: spring ", stands[0], " summer ", stands[1], " autumn ", stands[2], " winter ", stands[3]);
    CHECK(stands[1] < stands[3] - 0.5);  // toward the cold in summer, back in winter
    for (int sy = 0; sy < 4; ++sy) CHECK(all[sy] == doctest::Approx(w.st.total(s)).epsilon(0.002));
}

TEST_CASE("wildlife: hunters follow their prey down and up again, and prey grows where they are gone") {
    Wild w, no_prey, no_hunters;
    for (Wild *k : {&w, &no_prey, &no_hunters}) {
        k->bring({"greycourser", "dapplecat", "woodhart", "steppecolt", "lyrehorn", "longear"});
        k->years(0, 80);
    }
    const double cats = w.n("dapplecat"), harts = w.n("woodhart") + w.n("lyrehorn") + w.n("steppecolt");
    no_prey.take({"cragbuck", "greatox", "snowdeer", "steppecolt", "lyrehorn", "duneback", "woodhart", "mastswine", "woolback", "longstrider", "browndelver", "leafhanger", "domeback"});
    no_prey.years(80, 40);
    CHECK(no_prey.n("dapplecat") < 0.3 * cats);
    no_hunters.take({"greycourser", "dapplecat", "redslink", "logjaw", "browndelver"});
    w.years(80, 60);
    no_hunters.years(80, 60);
    CHECK(no_hunters.n("woodhart") + no_hunters.n("lyrehorn") + no_hunters.n("steppecolt") > 1.08 * harts);
    // The prey comes back, and the hunters after it.
    const double thin = no_prey.n("dapplecat");
    no_prey.bring({"woodhart", "steppecolt", "lyrehorn"});
    no_prey.years(120, 80);
    if (thin > 0.0) CHECK(no_prey.n("dapplecat") > 2.0 * thin);
}

TEST_CASE("wildlife: a long drought thins the herds of dry country, and good years bring them back") {
    Wild w;
    w.bring({"lyrehorn", "steppecolt", "mudcarp"});
    w.years(0, 80);
    const double before = w.n("lyrehorn") + w.n("steppecolt"), fish = w.n("mudcarp");
    wl::Pressure dry;
    dry.rain = 0.35f;
    w.years(80, 12, w.everywhere(dry));
    const double after = w.n("lyrehorn") + w.n("steppecolt");
    MESSAGE("grazers ", before, " -> ", after, "; fish ", fish, " -> ", w.n("mudcarp"));
    CHECK(after < 0.75 * before);
    CHECK(after > 0.0);
    CHECK(w.n("mudcarp") < 0.85 * fish);
    w.years(92, 70);
    CHECK(w.n("lyrehorn") + w.n("steppecolt") > 0.8 * before);
}

TEST_CASE("wildlife: a kind wiped out of a region comes back from next door; gone everywhere, it is gone") {
    Wild w;
    w.bring({"woodhart", "domeback"});
    w.years(0, 60);
    const int s = wl::species_by_id("woodhart");
    // A wide ring of country loses all it had.
    const wl::Table &t = *w.st.table;
    int heart = -1;
    for (size_t e = 0; e < w.st.n.size(); ++e)
        if (t.who[e] == s && (heart < 0 || w.st.n[e] > w.st.n[heart])) heart = static_cast<int>(e);
    REQUIRE(heart >= 0);
    std::vector<size_t> emptied;
    double had = 0.0;
    for (size_t e = 0; e < w.st.n.size(); ++e)
        if (t.who[e] == s && angle_between(t.grid->center(t.home[e]), t.grid->center(t.home[heart])) * Land::R < 260.0) {
            had += w.st.n[e];
            w.st.n[e] = 0.0f;
            emptied.push_back(e);
        }
    REQUIRE(emptied.size() >= 7);
    const auto here = [&] {
        double n = 0.0;
        for (const size_t e : emptied) n += w.st.n[e];
        return n;
    };
    w.years(60, 5);
    CHECK(here() < 0.5 * had);
    w.years(65, 150);
    CHECK(here() > 0.7 * had);
    // Everywhere: a loss is written, once, and nothing brings it back by itself.
    wl::Pressure blow;
    blow.blow = 1.0f;
    wl::step(w.st, w.world, 215, 1.0, w.everywhere(blow));
    CHECK(w.st.total(s) == 0.0);
    const auto lost = [&] { return std::count_if(w.st.losses.begin(), w.st.losses.end(), [&](const wl::Loss &l) { return l.species == s; }); };
    CHECK(lost() == 1);
    w.years(216, 100);
    CHECK(w.st.total(s) == 0.0);
    CHECK(lost() == 1);
    // Carried there again, it takes hold and spreads.
    int cell = -1;
    double best = 0.0;
    for (int c = 0; c < w.land.grid->cell_count(); ++c)
        if (const double v = w.world.land(c).land ? wl::suits(s, w.st.table->ground[c]) : 0.0; v > best) {
            best = v;
            cell = c;
        }
    REQUIRE(cell >= 0);
    CHECK(wl::introduce(w.st, w.world, s, cell, 400.0) > 0.0);
    CHECK(lost() == 0);
    w.years(316, 120);
    int districts = 0;
    for (size_t e = 0; e < w.st.n.size(); ++e) districts += w.st.table->who[e] == s && w.st.n[e] > 0.0f;
    CHECK(w.st.total(s) > 4000.0);
    CHECK(districts >= 10);
}

TEST_CASE("wildlife: a warming climate moves the cold's animals off and lets the warm's in") {
    Wild w;
    w.bring({"snowdeer", "lyrehorn"});
    w.years(0, 60);
    const double deer = w.n("snowdeer"), horn = w.n("lyrehorn");
    w.climate(9.0);
    CHECK(w.n("snowdeer") == doctest::Approx(deer).epsilon(1e-6));  // the day after, they are still there
    w.years(60, 120);
    MESSAGE("snow deer ", deer, " -> ", w.n("snowdeer"), "; lyrehorns ", horn, " -> ", w.n("lyrehorn"));
    CHECK(w.n("snowdeer") < 0.5 * deer);
    CHECK(w.n("lyrehorn") > 1.2 * horn);
}

TEST_CASE("wildlife: hunting empties the slow breeders first, and spares what is sacred") {
    Wild w, held;
    for (Wild *k : {&w, &held}) {
        k->bring({"tuskbearer", "longear", "lyrehorn"});
        k->years(0, 60);
    }
    const double great = w.n("tuskbearer"), small = w.n("longear");
    wl::Pressure hunt;
    hunt.hunters = 0.25f;
    wl::Pressure awe = hunt;
    awe.spare[0] = static_cast<uint8_t>(wl::species_by_id("tuskbearer") + 1);
    w.years(60, 80, w.everywhere(hunt));
    held.years(60, 80, held.everywhere(awe));
    MESSAGE("tuskbearers ", great, " -> ", w.n("tuskbearer"), " (sacred ", held.n("tuskbearer"), "); leapers ", small, " -> ", w.n("longear"));
    CHECK(w.n("tuskbearer") < 0.35 * great);
    CHECK(w.n("longear") > 0.6 * small);
    CHECK(held.n("tuskbearer") > 0.6 * great);
}

TEST_CASE("wildlife: saved and opened again, the animals go on exactly as they would have") {
    Wild w;
    w.years(0, 30);
    wl::season(w.st, w.world, 2);
    ByteWriter out;
    w.st.save(out);
    wl::State back;
    ByteReader in(out.bytes().data(), out.bytes().size());
    REQUIRE(back.load(in, w.world.grid().cell_count(), 4, 4));
    wl::sync(back, w.world);
    for (int s = 0; s < wl::kSpecies; ++s) CHECK(back.total(s) == w.st.total(s));
    for (int y = 30; y < 90; ++y) {
        wl::step(w.st, w.world, y, 1.0, {});
        wl::step(back, w.world, y, 1.0, {});
    }
    for (int s = 0; s < wl::kSpecies; ++s) CHECK(back.total(s) == w.st.total(s));
    CHECK(back.cover == w.st.cover);
    // Bytes that make no sense are refused, not read.
    std::vector<uint8_t> bad = out.bytes();
    bad[0] = 99;
    ByteReader r1(bad.data(), bad.size());
    CHECK_FALSE(back.load(r1, w.world.grid().cell_count(), 4, 4));
    ByteReader r2(out.bytes().data(), out.bytes().size() / 2);
    CHECK_FALSE(back.load(r2, w.world.grid().cell_count(), 4, 4));
}

// --- People and animals -----------------------------------------------------------------------------------

namespace {

// Two peoples of settled villages in the temperate middle, 500 km apart, with these animals and no other tame kinds.
struct Village {
    Wild w;
    Society s;
    Species sp;
    explicit Village(std::initializer_list<const char *> ids) : sp(species_at(w.land)) {
        s = farming_society(w.world, sp);
        w.take({"cragbuck", "greatox", "snowdeer", "steppecolt", "duneback", "mastswine", "greycourser", "scrubfowl", "greygoose", "tuskbearer", "lyrehorn"});
        w.bring(ids);
        s.wildlife = w.st;
        add_people(s, w.land.home, "Near");
        add_people(s, w.land.home, "Far");
        for (int i = 0; i < 6; ++i) {
            Group &g = add_group(s, w.world, w.land.at(i < 3 ? 0.0 : 450.0, -400.0 + 130.0 * (i % 3)), 400.0, 1.0, i < 3 ? 0 : 1);
            g.tamed = living::kFood;
        }
    }
    double most(const char *id) const {
        double b = 0.0;
        for (const wl::Folk &f : s.wildlife.folk)
            if (const wl::Keep *k = f.keep(wl::species_by_id(id))) b = std::max(b, static_cast<double>(k->bond));
        return b;
    }
};

}  // namespace

TEST_CASE("wildlife: a line of kept animals takes generations, and some kinds never breed in care") {
    Village v({"mastswine", "scrubfowl", "greycourser", "lyrehorn", "tuskbearer"});
    double first_tame = -1.0, first_line = -1.0;
    for (int y = 0; y < 400; ++y) {
        run(v.s, v.w.world, v.sp, 1.0);
        const double b = std::max({v.most("mastswine"), v.most("scrubfowl"), v.most("greycourser")});
        if (first_tame < 0.0 && b >= wl::kTamed) first_tame = y;
        if (first_line < 0.0 && b >= 1.0) first_line = y;
        for (const wl::Folk &f : v.s.wildlife.folk)
            for (const wl::Keep &k : f.keeps) {
                if (wl::species(k.species).docile <= 0.0f) REQUIRE(k.bond < 1.0f);
                if (k.bond >= 1.0f) REQUIRE(k.line >= 0);
            }
    }
    MESSAGE("tame after ", first_tame, " years, bred after ", first_line);
    CHECK(first_tame >= 10.0);
    REQUIRE(first_line > 0.0);
    CHECK(first_line >= first_tame + 20.0);
    // Two populations from here on: the wild ones are still counted, and the line is a people's own.
    REQUIRE_FALSE(v.s.wildlife.lines.empty());
    const wl::Lineage &line = v.s.wildlife.lines.front();
    CHECK(line.parent == -1);
    CHECK_FALSE(line.name.empty());
    CHECK(v.s.wildlife.total(line.species) > 0.0);
    // A people has one line of a kind, however many of its villages came to it on their own.
    for (const wl::Lineage &l : v.s.wildlife.lines)
        for (const wl::Lineage &o : v.s.wildlife.lines) CHECK((&l == &o || l.species != o.species || l.people != o.people || l.ended >= 0.0f || o.ended >= 0.0f));
    // What a place keeps works for it, by the services its own kinds have (the technology web asks this).
    bool any = false;
    for (const Group &g : v.s.groups)
        if (const wl::Folk *f = v.s.wildlife.of(g.id))
            for (const wl::Keep &k : f->keeps)
                if (k.bond >= 1.0f && k.stock > 0.1f) {
                    any = true;
                    CHECK((wl::services(v.s.wildlife, g) & wl::species(k.species).services) == wl::species(k.species).services);
                }
    CHECK(any);
}

TEST_CASE("wildlife: without the wild ones, or in country that cannot feed them, no one comes to keep them") {
    Village v({"lyrehorn", "tuskbearer"});
    run(v.s, v.w.world, v.sp, 250.0);
    for (const char *id : {"mastswine", "scrubfowl", "greycourser", "steppecolt", "duneback"}) {
        CAPTURE(id);
        CHECK(v.most(id) == 0.0);
    }
    CHECK(v.most("lyrehorn") < 1.0);
    CHECK(v.most("tuskbearer") < 1.0);
}

TEST_CASE("wildlife: a kept kind spreads to neighbours, who breed a line of their own; where it cannot live it dies out") {
    Village v({"longear"});
    const int swine = wl::species_by_id("mastswine");
    wl::Lineage line;
    line.species = swine;
    line.people = 0;
    line.group = v.s.groups[0].id;
    line.cell = v.s.groups[0].cell;
    line.name = "tolu";
    v.s.wildlife.lines.push_back(line);
    wl::Folk f;
    f.group = v.s.groups[0].id;
    f.keeps.push_back(wl::Keep{static_cast<uint8_t>(swine), 0, 1.0f, 0.8f, 0.0f});
    v.s.wildlife.folk.push_back(f);
    const auto keepers = [&] {
        int n = 0;
        for (const wl::Folk &q : v.s.wildlife.folk)
            if (const wl::Keep *k = q.keep(swine)) n += k->bond >= 1.0f;
        return n;
    };
    run(v.s, v.w.world, v.sp, 1.0);
    CHECK(keepers() == 1);
    run(v.s, v.w.world, v.sp, 220.0);
    CHECK(keepers() >= 3);
    bool other = false;
    for (const wl::Lineage &l : v.s.wildlife.lines) other = other || (l.species == swine && l.parent >= 0 && l.people != 0);
    MESSAGE(keepers(), " places keep them, in ", v.s.wildlife.lines.size(), " lines; another people's own: ", other);
    // The land turns bitterly cold: in a generation they are gone from every place that cannot feed them.
    const int before = keepers();
    v.w.climate(-24.0);
    run(v.s, v.w.world, v.sp, 60.0);
    CHECK(keepers() < before / 2);
    for (const Group &g : v.s.groups) {
        const wl::Folk *q = v.s.wildlife.of(g.id);
        const wl::Keep *k = q ? q->keep(swine) : nullptr;
        if (k && k->bond >= 1.0f) CHECK((wl::keeps_well(swine, v.w.world.land(g.cell)) >= 0.05 || k->lean <= 15.0f));
    }
}

TEST_CASE("wildlife: each people names what it lives among in its own words, and species stay the same underneath") {
    Village v({"woodhart", "greycourser", "mastswine", "dapplecat", "longear"});
    run(v.s, v.w.world, v.sp, 5.0);
    const int hart = wl::species_by_id("woodhart");
    const wl::Lore *early = v.s.wildlife.know(0, hart);
    REQUIRE(early);
    CHECK(early->heed != wl::Heed::Named);
    CHECK(wl::called(v.s.wildlife, 0, hart) == wl::species(hart).plural);  // plain words, until they have one
    run(v.s, v.w.world, v.sp, 90.0);
    const wl::Lore *a = v.s.wildlife.know(0, hart), *b = v.s.wildlife.know(1, hart);
    REQUIRE(a);
    REQUIRE(b);
    CHECK(a->heed == wl::Heed::Named);
    CHECK(b->heed == wl::Heed::Named);
    CHECK(a->species == b->species);
    if (a->from < 0 && b->from < 0) CHECK(a->name != b->name);
    CHECK(wl::called(v.s.wildlife, 0, hart) == a->name);
    // Known only where they live, or by word from others who do.
    for (const wl::Lore &l : v.s.wildlife.lore) CHECK(v.s.wildlife.arose[l.species] == 1);
    CHECK(v.s.wildlife.know(0, wl::species_by_id("lyrehorn")) == nullptr);
}

TEST_CASE("wildlife: rich hunting feeds more people than an emptied country") {
    Village v({"woodhart", "longear", "greatox"});
    Village bare({"longear"});
    bare.w.take({"longear", "woodhart", "domeback", "longstrider", "whistler", "leafhanger", "seedflock", "greygoose", "browndelver", "crownbrowser", "woolback"});
    bare.s.wildlife.n = bare.w.st.n;
    for (Village *k : {&v, &bare})
        for (Group &g : k->s.groups) {
            g.way = Way::Foraging;
            g.population = 90.0;
        }
    const auto food = [](Village &k) {
        double sum = 0.0;
        for (Group &g : k.s.groups) sum += wl::wild_food(g, k.w.world.land(g.cell)) / std::max(1.0, k.w.world.land(g.cell).forage);
        return sum / static_cast<double>(k.s.groups.size());
    };
    run(v.s, v.w.world, v.sp, 12.0);
    run(bare.s, bare.w.world, bare.sp, 12.0);
    MESSAGE("food of the wild country: ", food(v), " of the land's plain worth, against ", food(bare));
    CHECK(food(v) > food(bare) + 0.12);
}

TEST_CASE("wildlife: one long jump and many small ones reach the same animals") {
    Village a({"mastswine", "woodhart", "greycourser"}), b({"mastswine", "woodhart", "greycourser"});
    const double from = a.s.season_start_years;
    advance_society(a.s, a.w.world, a.sp, from + 60.0);
    for (int i = 1; i <= 240; ++i) advance_society(b.s, b.w.world, b.sp, from + 0.25 * i);
    CHECK(a.s.wildlife.n == b.s.wildlife.n);
    CHECK(a.s.wildlife.lore.size() == b.s.wildlife.lore.size());
    CHECK(a.s.wildlife.folk.size() == b.s.wildlife.folk.size());
}

TEST_CASE("wildlife: a real planet's history, saved in the middle, goes on the same") {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 22;
    cfg.use_presets = true;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    // It has animals before it has people, and different ones on different lands.
    CHECK(sim.society().wildlife.born);
    CHECK(sim.society().wildlife.natural);
    Society s = sim.society();
    Species sp = sim.species();
    SocietyWorld &w = sim.society_world_mut();
    advance_society(s, w, sp, 80.0);
    ByteWriter out;
    s.wildlife.save(out);
    Society t = s;
    ByteReader in(out.bytes().data(), out.bytes().size());
    REQUIRE(t.wildlife.load(in, w.grid().cell_count(), s.next_people, s.next_group));
    advance_society(s, w, sp, 140.0);
    advance_society(t, w, sp, 140.0);
    for (int k = 0; k < wl::kSpecies; ++k) CHECK(t.wildlife.total(k) == s.wildlife.total(k));
    CHECK(t.wildlife.lore.size() == s.wildlife.lore.size());
    double people = 0.0, others = 0.0;
    for (const Group &g : s.groups) people += g.population;
    for (const Group &g : t.groups) others += g.population;
    CHECK(people == others);
    // Hungry years or good ones, no kind explodes and few are lost in so short a time.
    CHECK(s.wildlife.losses.size() <= 2);
}
