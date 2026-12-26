// Storms (climate/storms.h): the same planet always makes the same ones, they turn, move and end as their
// planet has them do, and planets that cannot feed a kind have none.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/climate/storms.h"
#include "societas/sim/simulation.h"

using namespace societas;
using storms::Kind;

namespace {

std::shared_ptr<const storms::Regime> regime_of(uint64_t seed, const PlanetParams *params = nullptr) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    cfg.presets = PresetChoice::earth_like();
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    if (params) {
        sim.apply(Command::of(CommandType::SetDeveloperMode));
        sim.apply(Command::set_params(*params, kParamDayLength | kParamTilt | kParamTidallyLocked));
        sim.settle();
    }
    return sim.storm_job().run();
}

double ms_since(std::chrono::steady_clock::time_point t) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}

}  // namespace

TEST_CASE("storms: the same planet makes the same storms, in any order") {
    const auto a = regime_of(1), b = regime_of(1);
    REQUIRE(static_cast<bool>(a));
    REQUIRE(static_cast<bool>(b));
    CHECK(a->key() == b->key());
    const auto late = b->season(9);
    const auto x = a->season(3), y = b->season(3);
    REQUIRE(x->storms.size() == y->storms.size());
    for (size_t i = 0; i < x->storms.size(); ++i) {
        CHECK(x->storms[i].id == y->storms[i].id);
        CHECK(x->storms[i].track.size() == y->storms[i].track.size());
        CHECK(angle_between(x->storms[i].track.back().at, y->storms[i].track.back().at) == 0.0);
        const auto found = a->find(x->storms[i].id);
        REQUIRE(static_cast<bool>(found));
        CHECK(found->start_years == x->storms[i].start_years);
    }
}

TEST_CASE("storms: what a planet makes in ten years (diagnostic)" * doctest::skip()) {
    for (const uint64_t seed : {1, 2, 3, 22}) {
        auto t = std::chrono::steady_clock::now();
        const auto r = regime_of(seed);
        std::printf("seed %llu: made in %.0f ms (with the planet)\n", static_cast<unsigned long long>(seed), ms_since(t));
        int born[4] = {}, land = 0, severe = 0, n = 0;
        double lat = 0, life = 0, peak = 0;
        t = std::chrono::steady_clock::now();
        for (int64_t k = 0; k < 40; ++k)
            for (const storms::Storm &s : r->season(k)->storms) {
                ++born[k & 3], ++n;
                land += s.landfall >= 0;
                severe += s.peak_ms >= storms::kSevereMs;
                lat += std::fabs(std::asin(s.track[0].at.z)) * 180 / kPi;
                life += static_cast<double>(s.track.size()) / 4;
                peak = std::max(peak, static_cast<double>(s.peak_ms));
            }
        const double season_ms = ms_since(t) / 40;
        std::vector<storms::Now> now;
        int most = 0, kinds[storms::kKinds] = {};
        t = std::chrono::steady_clock::now();
        for (int i = 0; i < 200; ++i) {
            r->now(i * 0.013, now);
            most = std::max(most, static_cast<int>(now.size()));
            for (const auto &w : now) ++kinds[static_cast<int>(w.kind)];
        }
        const double now_ms = ms_since(t) / 200;
        t = std::chrono::steady_clock::now();
        for (int64_t k = 100; k < 110; ++k) (void)r->storm_rain(k);
        const double rain_ms = ms_since(t) / 10;
        t = std::chrono::steady_clock::now();
        const auto &norm = r->normals();
        const double norm_ms = ms_since(t);
        std::printf("  cyclones a year %.1f (by season %d %d %d %d), landfalls %.0f%%, severe %.0f%%, born at %.0f deg, live %.1f days, strongest %.0f m/s\n",
                    n / 10.0, born[0], born[1], born[2], born[3], 100.0 * land / std::max(n, 1), 100.0 * severe / std::max(n, 1),
                    lat / std::max(n, 1), life / std::max(n, 1), peak);
        std::printf("  at once: cyclones %.1f fronts %.1f thunder %.1f monsoon %.1f dust %.1f (most %d)\n", kinds[0] / 200.0, kinds[1] / 200.0,
                    kinds[2] / 200.0, kinds[3] / 200.0, kinds[4] / 200.0, most);
        std::printf("  ms: a season %.2f, now %.3f, rain %.2f, normals %.0f; most storm rain in a season's normal %.0f mm\n", season_ms, now_ms,
                    rain_ms, norm_ms, *std::max_element(norm.storm_rain_mm.begin(), norm.storm_rain_mm.end()));
        float hot = -99, warm = 0;
        for (size_t i = 0; i < r->sea_c.size(); ++i) hot = std::max(hot, r->sea_c[i]), warm = std::max(warm, r->warmth[i]);
        std::printf("  warmest sea %.1f C, best cyclone ground %.2f, most shear %.0f, most contrast %.1f, most humid %.0f\n", hot, warm,
                    *std::max_element(r->shear_ms.begin(), r->shear_ms.end()), *std::max_element(r->contrast.begin(), r->contrast.end()),
                    *std::max_element(r->humid.begin(), r->humid.end()));
    }
}

// A whole world to look at, at the game's own size, saved paused: STORM_WORLD (the path to write), STORM_SEED,
// STORM_YEARS (years of history). For the capture tools.
TEST_CASE("storms: write a world to look at (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("STORM_WORLD"), *seed = std::getenv("STORM_SEED"), *years = std::getenv("STORM_YEARS");
    if (!path) return;
    WorldConfig cfg;
    cfg.seed = seed ? std::strtoull(seed, nullptr, 10) : 1;
    cfg.use_presets = true;
    cfg.presets = PresetChoice::earth_like();
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    const double until = years ? std::atof(years) : 0.0;
    sim.apply(Command::playtest(PlaytestAid::Uncapped, true));
    sim.apply(Command::playtest(PlaytestAid::NoStops, true));
    for (int guard = 0; sim.era_years() < until && guard < 2000000; ++guard) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        if (sim.speed_index() != society::kLastSpeedIndex) sim.apply(Command::set_speed(society::kLastSpeedIndex));
        sim.step();
    }
    if (!sim.paused()) sim.apply(Command::set_paused(true));
    const std::vector<uint8_t> bytes = sim.save();
    std::FILE *f = std::fopen(path, "wb");
    REQUIRE(static_cast<bool>(f));
    CHECK(std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size());
    std::fclose(f);
    std::printf("wrote %s: seed %llu, year %.1f, %zu places\n", path, static_cast<unsigned long long>(cfg.seed), sim.era_years(),
                sim.society().groups.size());
}
