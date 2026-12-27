// The climate and weather preview (climate/forecast.h): what it says of a changed planet, and that asking
// changes nothing.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "doctest/doctest.h"
#include "societas/climate/forecast.h"
#include "societas/sim/simulation.h"

using namespace societas;
using namespace societas::forecast;

namespace {

// A planet of one land column by latitude: land west of longitude 0, sea east of it, the wind from the east.
Summary plain() {
    Summary s;
    s.key = 1;
    s.seed = 7;
    s.day_hours = 24.0;
    const size_t all = static_cast<size_t>(kPeriods) * storms::kCells;
    for (std::vector<float> *f : {&s.wind_east, &s.wind_north, &s.air_c, &s.sea_c, &s.rain_mm, &s.passes, &s.severe, &s.births, &s.fronts,
                                  &s.thunder})
        f->assign(all, 0.0f);
    s.land.assign(storms::kCells, 0.0f);
    s.height_m.assign(storms::kCells, 0.0f);
    for (int c = 0; c < storms::kCells; ++c) {
        const Vec3 d = storms::cell_dir(c);
        const bool land = std::atan2(d.y, d.x) < 0.0;
        s.land[c] = land ? 1.0f : 0.0f;
        for (int p = 0; p < kPeriods; ++p) {
            const size_t i = static_cast<size_t>(p) * storms::kCells + c;
            s.wind_east[i] = -6.0f;  // from the east
            s.air_c[i] = 15.0f;
            s.sea_c[i] = land ? 0.0f : 25.0f;
            s.rain_mm[i] = p == kYear ? 1000.0f : 250.0f;
        }
    }
    s.cyclones_year = 60.0;
    s.tropical_sea_c = 27.0;
    s.land_air_c = 15.0;
    s.land_rain_mm = 1000.0;
    s.sea_share = 0.5;
    return s;
}

bool says(const std::vector<std::string> &notes, const char *words) {
    for (const std::string &n : notes)
        if (n.find(words) != std::string::npos) return true;
    return false;
}

std::string all_of(const std::vector<std::string> &notes) {
    std::string out;
    for (const std::string &n : notes) out += n + " | ";
    return out;
}

}  // namespace

TEST_CASE("forecast: nothing changed, nothing to tell") {
    const Summary a = plain();
    CHECK(notes(a, a).empty());
    CHECK(change(a, a) == 0.0);
}

TEST_CASE("forecast: a warmer sea makes more cyclones, and says why") {
    const Summary before = plain();
    Summary after = plain();
    after.key = 2;
    after.cyclones_year = 80.0;
    after.tropical_sea_c = 28.8;
    const auto n = notes(before, after);
    INFO(all_of(n));
    CHECK(says(n, "Tropical cyclones a year: 80, was 60."));
    CHECK(says(n, "The tropical seas are 1.8 \xC2\xB0""C warmer."));
    CHECK(change(before, after) > 1.0);
}

TEST_CASE("forecast: too slow a spin for cyclones is told as a fact") {
    const Summary before = plain();
    Summary after = plain();
    after.key = 2;
    after.day_hours = 60.0;
    after.cyclones_year = 0.0;
    const auto n = notes(before, after);
    INFO(all_of(n));
    CHECK(says(n, "Too slow a spin for cyclones"));
    CHECK(says(n, "There were 60 a year."));
    CHECK(says(n, "The day lasts 60 hours, was 24."));
    for (const std::string &line : n) CHECK(line.find("wrong") == std::string::npos);
}

TEST_CASE("forecast: a new range keeps the rain from the land beyond it") {
    const Summary before = plain();
    Summary after = plain();
    after.key = 2;
    // A range along 20 W, between 10 S and 40 N, with the wind from the east off the sea; dry to its west.
    for (int c = 0; c < storms::kCells; ++c) {
        const Vec3 d = storms::cell_dir(c);
        const double lat = std::asin(d.z) * 180.0 / kPi, lon = std::atan2(d.y, d.x) * 180.0 / kPi;
        if (lat < -10.0 || lat > 40.0) continue;
        if (lon > -24.0 && lon < -16.0) after.height_m[c] = 3000.0f;
        if (lon > -60.0 && lon <= -24.0)
            for (int p = 0; p < kPeriods; ++p) after.rain_mm[static_cast<size_t>(p) * storms::kCells + c] *= 0.4f;
    }
    const auto n = notes(before, after);
    INFO(all_of(n));
    CHECK(says(n, "now keeps rain from the land west of it"));
    // At the pointer, behind the range.
    const double lat = 15.0 * kPi / 180.0, lon = -30.0 * kPi / 180.0;
    const Vec3 at{std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)};
    const std::string here = words_at(after, View::Rain, kYear, at, nullptr);
    INFO(here);
    CHECK(here.find("High ground") != std::string::npos);
    CHECK(words_at(after, View::Rain, kYear, at, &before).find("less than before") != std::string::npos);
}

TEST_CASE("forecast: empty storm normals read as none") {
    const Summary s = plain();
    const Vec3 at{1.0, 0.0, 0.0};
    CHECK(words_at(s, View::Cyclones, kYear, at, nullptr) == "No cyclone passes are counted on this planet.");
    Summary still = s;
    still.cyclones_year = 0.0;
    still.locked = true;
    CHECK(words_at(still, View::Cyclones, kYear, at, nullptr).find("keeps one face to its star") != std::string::npos);
    CHECK(why_no_cyclones(s).empty());
    CHECK(words_at(s, View::Fronts, kYear, at, nullptr) == "No front days are counted.");
    CHECK(words_at(s, View::Thunder, kYear, at, nullptr) == "No thunderstorm days are counted.");
}

TEST_CASE("forecast: the words for cyclones give the odds and the season") {
    Summary s = plain();
    s.has_passes = true;
    const Vec3 at{std::cos(0.3), 0.0, std::sin(0.3)};
    const storms::Spot sp = storms::spot(at);
    for (int k = 0; k < 4; ++k) {
        s.passes[static_cast<size_t>(2) * storms::kCells + sp.cell[k]] = 0.16f;
        s.passes[static_cast<size_t>(kYear) * storms::kCells + sp.cell[k]] = 0.17f;
    }
    const std::string out = words_at(s, View::Cyclones, kYear, at, nullptr);
    INFO(out);
    CHECK(out.find("about once in 6 years, mostly in summer.") != std::string::npos);
}

TEST_CASE("forecast: asking changes nothing, and a slower spin shows") {
    WorldConfig cfg;
    cfg.seed = 3;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    cfg.presets = PresetChoice::earth_like();
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    const uint64_t hash = sim.state_hash();
    const auto regime = sim.storm_job().run();
    REQUIRE(static_cast<bool>(regime));
    const Summary a = summarize(*regime);
    for (int v = 0; v < kViews; ++v) {
        Legend legend;
        const auto cells = picture(a, static_cast<View>(v), kYear, nullptr, legend);
        CHECK(cells.size() == static_cast<size_t>(storms::kCells) * 2);
        bool values = true, marks = true;
        for (size_t i = 0; i + 1 < cells.size(); i += 2) {
            values = values && cells[i] >= 0.0f && cells[i] <= 1.0f;
            marks = marks && cells[i + 1] >= -1.0f && cells[i + 1] <= 1.0f;
        }
        CHECK(values);
        CHECK(marks);
        CHECK(!words_at(a, static_cast<View>(v), 2, storms::cell_dir(9000), nullptr).empty());
    }
    CHECK(!streams(a, kYear).empty());
    const Cone c = cone(*regime, storms::cell_dir(9000), Vec3{0.0, 0.0, 1.0}, storms::Kind::Cyclone, 0.3);
    REQUIRE(c.mid.size() == c.half_km.size());
    CHECK(c.half_km.back() > c.half_km.front() * 3.0f);
    CHECK(sim.state_hash() == hash);

    sim.apply(Command::set_developer_mode(true));
    PlanetParams params = sim.effective_params();
    params.day_length_hours = 60.0;
    sim.apply(Command::set_params(params, kParamDayLength));
    sim.settle();
    const Summary b = summarize(*sim.storm_job().run());
    const auto n = notes(a, b);
    INFO(all_of(n));
    std::printf("forecast notes, 24 h to 60 h: %s\n", all_of(n).c_str());
    CHECK(b.day_hours > a.day_hours * 2.0);
    CHECK(says(n, "was 24"));
}

TEST_CASE("forecast: what the fields hold (diagnostic)" * doctest::skip()) {
    for (const uint64_t seed : {1, 22}) {
        WorldConfig cfg;
        cfg.seed = seed;
        cfg.use_presets = true;
        cfg.grid_level = 6;
        cfg.climate_level = 4;
        cfg.presets = PresetChoice::earth_like();
        Simulation sim;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        const Summary s = summarize(*sim.storm_job().run());
        const auto spread = [&](const char *name, const std::vector<float> &f, int period) {
            std::vector<float> v(f.begin() + period * storms::kCells, f.begin() + (period + 1) * storms::kCells);
            std::sort(v.begin(), v.end());
            std::printf("  %s p%d: 50%% %.3f 90%% %.3f 99%% %.3f max %.3f\n", name, period, v[v.size() / 2], v[v.size() * 9 / 10], v[v.size() * 99 / 100], v.back());
        };
        std::printf("seed %llu cyclones %.1f births %d passes %d fronts %d thunder %d\n", static_cast<unsigned long long>(seed), s.cyclones_year,
                    s.has_births, s.has_passes, s.has_fronts, s.has_thunder);
        for (const int p : {0, 4}) {
            spread("passes", s.passes, p);
            spread("births", s.births, p);
            spread("fronts", s.fronts, p);
            spread("thunder", s.thunder, p);
        }
    }
}
