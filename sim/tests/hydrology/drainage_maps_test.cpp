// A diagnostic, not a check: fresh planets' land and drainage written out for tools/drainage-maps.py
// to draw and measure. Run it with
//   DRAINAGE_SEEDS=1,2,3 DRAINAGE_OUT=build/drainage build/sim_tests.exe -tc="write drainage maps" --no-skip
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/climate/climate.h"
#include "societas/hydrology/drainage.h"
#include "societas/sim/simulation.h"
#include "societas/terrain/terrain.h"

using namespace societas;

namespace {

std::vector<uint64_t> seeds_wanted() {
    std::vector<uint64_t> out;
    const char *env = std::getenv("DRAINAGE_SEEDS");
    std::string s = env ? env : "1,7,22";
    for (size_t at = 0; at < s.size();) {
        const size_t comma = s.find(',', at);
        out.push_back(std::strtoull(s.substr(at, comma - at).c_str(), nullptr, 10));
        if (comma == std::string::npos) break;
        at = comma + 1;
    }
    return out;
}

template <class T>
void put(std::FILE *f, const std::vector<T> &v) {
    std::fwrite(v.data(), sizeof(T), v.size(), f);
}

}  // namespace

TEST_CASE("write drainage maps" * doctest::skip()) {
    const char *dir = std::getenv("DRAINAGE_OUT");
    REQUIRE(dir != nullptr);
    for (const uint64_t seed : seeds_wanted()) {
        const auto t0 = std::chrono::steady_clock::now();
        Simulation sim;
        WorldConfig cfg;
        cfg.seed = seed;
        cfg.use_presets = true;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        const auto t1 = std::chrono::steady_clock::now();
        FineClimate fine;
        sim.climate().downscale(sim.elevation(), sim.params().ocean_level_m, fine);
        const auto t2 = std::chrono::steady_clock::now();
        const HexGrid &g = sim.grid();
        const Drainage d = build_drainage(g, sim.elevation(), sim.params().ocean_level_m, fine.annual_temperature_c,
                                          fine.annual_precipitation_mm, sim.params().radius_km);
        const auto t3 = std::chrono::steady_clock::now();
        auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
        std::printf("DRAINAGE seed %llu level %d create %.0f ms climate %.0f ms drainage %.0f ms\n",
                    static_cast<unsigned long long>(seed), g.level(), ms(t0, t1), ms(t1, t2), ms(t2, t3));

        // How high the land stands, as the generator drew it and as its rivers left it.
        const TerrainGenerator plain(seed);
        std::vector<float> was, is;
        for (int c = 0; c < g.cell_count(); ++c) {
            const float h = static_cast<float>(plain.elevation_at(g.center(c)));
            if (h > 0.0f) was.push_back(h);
            if (sim.elevation()[c] > sim.params().ocean_level_m)
                is.push_back(sim.elevation()[c] - static_cast<float>(sim.params().ocean_level_m));
        }
        for (std::vector<float> *v : {&was, &is}) {
            std::sort(v->begin(), v->end());
            std::printf("DRAINAGE land %s cells %zu p10 %.0f p50 %.0f p90 %.0f p99 %.0f max %.0f\n", v == &was ? "plain " : "carved",
                        v->size(), (*v)[v->size() / 10], (*v)[v->size() / 2], (*v)[v->size() * 9 / 10], (*v)[v->size() * 99 / 100],
                        v->back());
        }

        const std::string path = std::string(dir) + "/seed" + std::to_string(seed) + ".bin";
        std::FILE *f = std::fopen(path.c_str(), "wb");
        REQUIRE(f != nullptr);
        const int32_t n = g.cell_count();
        const double sea = sim.params().ocean_level_m, radius = sim.params().radius_km;
        std::fwrite(&n, 4, 1, f);
        std::fwrite(&sea, 8, 1, f);
        std::fwrite(&radius, 8, 1, f);
        std::vector<float> lat(n), lon(n), area(n);
        std::vector<int32_t> nbr(static_cast<size_t>(n) * 6, -1);
        for (int c = 0; c < n; ++c) {
            lat[c] = g.latitude(c);
            lon[c] = g.longitude(c);
            area[c] = static_cast<float>(g.area(c) * radius * radius);
            for (int e = g.neighbor_begin(c), k = 0; e < g.neighbor_end(c); ++e, ++k) nbr[c * 6 + k] = g.neighbor(e);
        }
        put(f, lat);
        put(f, lon);
        put(f, area);
        put(f, nbr);
        put(f, sim.elevation());
        put(f, d.filled_m);
        put(f, d.receiver);
        put(f, d.flow_km3);
        put(f, d.lake);
        put(f, d.land);
        std::fclose(f);
    }
}
