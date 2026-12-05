// Weather that varies (sprint 6): dry and wet years whose odds and size
// follow the local climate, droughts that cover regions, and cold years.
#include <cmath>
#include <vector>

#include "doctest/doctest.h"
#include "societas/climate/weather.h"
#include "societas/grid/hex_grid.h"

using namespace societas;

namespace {

double correlation(const std::vector<double> &a, const std::vector<double> &b) {
    double ma = 0, mb = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        ma += a[i];
        mb += b[i];
    }
    ma /= a.size();
    mb /= b.size();
    double sab = 0, saa = 0, sbb = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        sab += (a[i] - ma) * (b[i] - mb);
        saa += (a[i] - ma) * (a[i] - ma);
        sbb += (b[i] - mb) * (b[i] - mb);
    }
    return sab / std::sqrt(saa * sbb);
}

}  // namespace

TEST_CASE("rain varies more from year to year where it is drier") {
    CHECK(rain_variability(200.0) == doctest::Approx(0.4).epsilon(0.05));
    CHECK(rain_variability(600.0) == doctest::Approx(0.24).epsilon(0.06));
    CHECK(rain_variability(1500.0) == doctest::Approx(0.15).epsilon(0.06));
    CHECK(rain_variability(5000.0) >= weather::kCvMin);
    CHECK(rain_variability(20.0) <= weather::kCvMax);
    // Warm summers swing more toward the poles.
    CHECK(warmth_spread_c(0.0) == doctest::Approx(0.4));
    CHECK(warmth_spread_c(60.0 * kDegToRad) > 1.0);
}

TEST_CASE("a place's years: mean normal, dry years about one in five in a semi-arid land, fewer where it is wet") {
    const Vec3 place = normalize(Vec3{0.5, 0.4, 0.6});
    const WeatherPoint p = weather_point(place);
    const int years = 3000;
    double sum = 0.0;
    int dry_semi = 0, dry_wet = 0;
    for (int y = 0; y < years; ++y) {
        const WeatherYear w = weather_year(7, y);
        const double z = anomaly_at(w.rain_z, p);
        const double semi = rain_factor(z, rain_variability(450.0));
        const double wet = rain_factor(z, rain_variability(2000.0));
        sum += semi;
        dry_semi += semi < 0.75;
        dry_wet += wet < 0.75;
    }
    MESSAGE("dry years: semi-arid " << dry_semi << ", wet land " << dry_wet << " of " << years);
    CHECK(sum / years == doctest::Approx(1.0).epsilon(0.03));
    CHECK(dry_semi > years / 8);
    CHECK(dry_semi < years / 3);
    CHECK(dry_wet < dry_semi / 3);
}

TEST_CASE("droughts cover regions: near places share their years, far ones don't; dry years cluster") {
    const auto g = HexGrid::get(6);
    const Vec3 a = normalize(Vec3{0.2, 0.7, 0.3});
    // 100 km and 6,000 km away.
    const Vec3 east = normalize(cross(Vec3{0, 0, 1}, a));
    const Vec3 near = normalize(a * std::cos(100.0 / 6371.0) + east * std::sin(100.0 / 6371.0));
    const Vec3 far = normalize(a * std::cos(6000.0 / 6371.0) + east * std::sin(6000.0 / 6371.0));
    const WeatherPoint pa = weather_point(a), pn = weather_point(near), pf = weather_point(far);
    std::vector<double> za, zn, zf, prev, next;
    for (int y = 0; y < 2000; ++y) {
        const WeatherYear w = weather_year(3, y);
        za.push_back(anomaly_at(w.rain_z, pa));
        zn.push_back(anomaly_at(w.rain_z, pn));
        zf.push_back(anomaly_at(w.rain_z, pf));
    }
    for (size_t i = 1; i < za.size(); ++i) {
        prev.push_back(za[i - 1]);
        next.push_back(za[i]);
    }
    const double c_near = correlation(za, zn), c_far = correlation(za, zf), c_years = correlation(prev, next);
    MESSAGE("correlation: 100 km " << c_near << ", 6,000 km " << c_far << ", year to year " << c_years);
    CHECK(c_near > 0.85);
    CHECK(std::fabs(c_far) < 0.1);
    CHECK(c_years > 0.2);
    CHECK(c_years < 0.5);
    // Unit variance at a point, whatever its place in the weather grid.
    double var = 0.0;
    for (double z : za) var += z * z;
    CHECK(var / za.size() == doctest::Approx(1.0).epsilon(0.1));
}

TEST_CASE("cold years come once or twice a century, and the weather is the seed's own") {
    int cold = 0;
    for (int y = 0; y < 6000; ++y) {
        const WeatherYear w = weather_year(5, y);
        if (w.cold_c > 0.0) {
            ++cold;
            CHECK(w.cold_c >= weather::kColdYearMinC);
            CHECK(w.cold_c <= weather::kColdYearMaxC);
        }
    }
    CHECK(cold > 60);
    CHECK(cold < 150);
    const WeatherYear a = weather_year(5, 42), b = weather_year(5, 42), c = weather_year(6, 42);
    CHECK(a.rain_z == b.rain_z);
    CHECK(a.warm_z == b.warm_z);
    CHECK(a.rain_z != c.rain_z);
    CHECK(season_z(5, 100, 9) == season_z(5, 100, 9));
    CHECK(season_z(5, 100, 9) != season_z(5, 101, 9));
}
