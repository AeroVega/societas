#include "societas/climate/weather.h"

#include <algorithm>
#include <cmath>

#include "societas/grid/hex_grid.h"
#include "societas/sim/region.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"

namespace societas {

namespace {

// A standard normal value from a hashed key (Box-Muller on two uniforms).
double gaussian(uint64_t key) {
    uint64_t s = hash64(key);
    const double u1 = (static_cast<double>(splitmix64(s) >> 11) + 0.5) * (1.0 / 9007199254740992.0);
    const double u2 = static_cast<double>(splitmix64(s) >> 11) * (1.0 / 9007199254740992.0);
    return std::sqrt(-2.0 * std::log(u1)) * std::cos(kTwoPi * u2);
}

double uniform(uint64_t key) {
    uint64_t s = hash64(key);
    return static_cast<double>(splitmix64(s) >> 11) * (1.0 / 9007199254740992.0);
}

uint64_t key_of(uint64_t seed, uint64_t channel, int64_t a, int64_t b = 0) {
    uint64_t k = hash64(seed ^ (channel * 0x9E3779B97F4A7C15ull));
    k = hash64(k ^ static_cast<uint64_t>(a) * 0xBF58476D1CE4E5B9ull);
    return hash64(k ^ static_cast<uint64_t>(b) * 0x94D049BB133111EBull);
}

}  // namespace

double rain_variability(double normal_mm) {
    const double p = std::max(normal_mm, 1.0);
    return std::clamp(5.3 * std::pow(p, -0.49), weather::kCvMin, weather::kCvMax);
}

double warmth_spread_c(double latitude_rad) { return 0.4 + 0.8 * std::fabs(std::sin(latitude_rad)); }

double rain_factor(double z, double cv) {
    const double s = std::sqrt(std::log(1.0 + cv * cv));
    return std::exp(s * z - 0.5 * s * s);
}

WeatherYear weather_year(uint64_t seed, int32_t year) {
    WeatherYear w;
    w.year = year;
    const int n = HexGrid::cell_count_for_level(weather::kGridLevel);
    w.rain_z.assign(n, 0.0f);
    w.warm_z.assign(n, 0.0f);
    // Each year's fresh anomaly plus a fading share of the years before,
    // scaled so the sum has unit variance.
    double a[weather::kMemoryYears], norm = 0.0;
    for (int j = 0; j < weather::kMemoryYears; ++j) {
        a[j] = std::pow(weather::kPersistence, j);
        norm += a[j] * a[j];
    }
    norm = std::sqrt(norm);
    parallel_for(n, parallel_threads(), [&](int b, int e) {
        for (int c = b; c < e; ++c) {
            double r = 0.0, t = 0.0;
            for (int j = 0; j < weather::kMemoryYears; ++j) {
                r += a[j] * gaussian(key_of(seed, 11, year - j, c));
                t += a[j] * gaussian(key_of(seed, 12, year - j, c));
            }
            w.rain_z[c] = static_cast<float>(r / norm);
            w.warm_z[c] = static_cast<float>(t / norm);
        }
    }, 512);
    if (uniform(key_of(seed, 13, year)) < weather::kColdYearChance)
        w.cold_c = weather::kColdYearMinC +
                   (weather::kColdYearMaxC - weather::kColdYearMinC) * uniform(key_of(seed, 14, year));
    return w;
}

WeatherPoint weather_point(const Vec3 &dir) {
    const auto grid = HexGrid::get(weather::kGridLevel);
    int cells[3];
    double w[3];
    cell_weights(*grid, dir, cells, w);
    double s = 0.0;
    for (double v : w) s += v * v;
    s = std::sqrt(std::max(s, 1e-12));
    WeatherPoint p;
    for (int i = 0; i < 3; ++i) {
        p.cells[i] = cells[i];
        p.weights[i] = static_cast<float>(w[i] / s);
    }
    return p;
}

double anomaly_at(const std::vector<float> &z, const WeatherPoint &p) {
    if (z.empty()) return 0.0;
    return p.weights[0] * z[p.cells[0]] + p.weights[1] * z[p.cells[1]] + p.weights[2] * z[p.cells[2]];
}

double season_z(uint64_t seed, int32_t cell, int64_t season_index) { return gaussian(key_of(seed, 15, season_index, cell)); }

}  // namespace societas
