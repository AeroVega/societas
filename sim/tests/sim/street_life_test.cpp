#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"
#include "societas/sim/street_life.h"

using namespace societas;

namespace {

const char *kNames[] = {"ordinary", "thriving", "lean", "struck", "mending"};
const char *kCauses[] = {"-", "drought", "flood", "cold", "crowding", "storm", "raid", "hunger"};

std::vector<uint8_t> file_of(const char *path) {
    std::vector<uint8_t> bytes;
    if (FILE *f = std::fopen(path, "rb")) {
        uint8_t buf[1 << 16];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), f)) > 0;) bytes.insert(bytes.end(), buf, buf + n);
        std::fclose(f);
    }
    return bytes;
}

}  // namespace

// How often each condition holds in a grown world, season by season, and which places to look at:
// STREET_SAVE=<world>, STREET_SEASONS=<n>.
TEST_CASE("street life: survey a saved world (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("STREET_SAVE");
    REQUIRE(path);
    const std::vector<uint8_t> bytes = file_of(path);
    Simulation sim;
    std::string error;
    REQUIRE_MESSAGE(sim.load(bytes.data(), bytes.size(), error), error);
    const int seasons = std::getenv("STREET_SEASONS") ? std::atoi(std::getenv("STREET_SEASONS")) : 24;
    std::map<std::pair<int, int>, int> seen;
    std::map<int, std::string> path_of;
    std::vector<double> food, rivers, trade, craft, met, stores;
    long all = 0;
    int64_t season = -1;
    sim.apply(Command::set_speed(5));  // a season a second
    for (int k = 0; k < seasons;) {
        const Society &s = sim.society();
        if (s.season != season) {
            season = s.season;
            ++k;
            for (const Group &g : s.groups) {
                if (g.survival.mobile()) continue;
                const bool on_river = sim.society_world().drainage().river(g.cell);
                const street::Reading r = street::read(s, g, on_river, sim.era_years());
                ++seen[{static_cast<int>(r.condition), static_cast<int>(r.cause)}];
                ++all;
                food.push_back(g.food_year);
                trade.push_back(g.trade_avg / g.population);
                craft.push_back(g.econ.craft);
                met.push_back(std::min({g.econ.salt_met, g.econ.timber_met, g.econ.fiber_met}));
                stores.push_back(g.stores / g.population);
                if (on_river) rivers.push_back(g.season_river);
                path_of[g.id] += "OTLSM"[static_cast<int>(r.condition)];
                if (r.condition == street::Condition::Struck || (k == seasons && r.condition != street::Condition::Ordinary))
                    std::printf("%8.2f %5d %-14s pop %5.0f %s %s %.2f river %.2f rain %.2f food %.2f stores %.2f\n", sim.era_years(), g.id,
                                g.name.c_str(), g.population, kNames[static_cast<int>(r.condition)], kCauses[static_cast<int>(r.cause)],
                                r.strength, g.season_river, g.season_rain, g.food_year, g.stores / g.population);
            }
        }
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
    }
    for (const auto &[key, n] : seen)
        std::printf("%-9s %-9s %6d  %5.1f%%\n", kNames[key.first], kCauses[key.second], n, 100.0 * n / all);
    const std::pair<const char *, std::vector<double> *> figures[] = {
        {"food_year", &food}, {"river", &rivers}, {"trade a head", &trade}, {"craft", &craft}, {"needs met", &met}, {"stores", &stores}};
    for (const auto &[name, v] : figures) {
        std::sort(v->begin(), v->end());
        std::printf("quantiles %-13s", name);
        for (const double q : {0.05, 0.25, 0.5, 0.75, 0.9, 0.97}) std::printf(" %6.2f", v->empty() ? 0.0 : (*v)[size_t(q * (v->size() - 1))]);
        std::printf("\n");
    }
    for (const auto &[id, text] : path_of) std::printf("path %d %s\n", id, text.c_str());
}
