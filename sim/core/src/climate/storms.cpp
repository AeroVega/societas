#include "societas/climate/storms.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "societas/climate/climate.h"
#include "societas/climate/weather.h"
#include "societas/orbit/orbit.h"
#include "societas/planet/planet.h"
#include "societas/sim/region.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"
#include "storm_shape.h"

namespace societas::storms {

namespace {

constexpr double kDayS = 86400.0;

uint64_t mix(uint64_t a, uint64_t b) { return hash64(hash64(a) ^ (b * 0x9E3779B97F4A7C15ull)); }
double uniform(uint64_t key) {
    uint64_t s = hash64(key);
    return static_cast<double>(splitmix64(s) >> 11) * (1.0 / 9007199254740992.0);
}
double smooth(double a, double b, double x) {
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}
// A whole number of events about a mean: the mean's whole part, and its rest by chance; `spread` widens it.
int count_about(double mean, uint64_t key, double spread) {
    const double m = std::max(0.0, mean * (1.0 + spread * (2.0 * uniform(key) - 1.0)));
    const double whole = std::floor(m);
    return static_cast<int>(whole) + (uniform(mix(key, 5)) < m - whole ? 1 : 0);
}
Vec3 moved(const Vec3 &at, double east_km, double north_km, double radius_km) {
    const Vec3 e = std::fabs(at.z) > 0.999999 ? Vec3{0.0, 1.0, 0.0} : normalize(Vec3{-at.y, at.x, 0.0});
    const Vec3 n = cross(at, e);
    const double far = std::hypot(east_km, north_km) / radius_km;
    if (far < 1e-12) return at;
    const Vec3 way = normalize(e * east_km + n * north_km);
    return normalize(at * std::cos(far) + way * std::sin(far));
}
double cell_area(int cell) {  // share of the sphere
    const double lat0 = (cell / kLon) * kPi / kLat - kPi / 2, lat1 = lat0 + kPi / kLat;
    return (std::sin(lat1) - std::sin(lat0)) / (2.0 * kLon);
}
double row_lat(int row) { return (row + 0.5) * kPi / kLat - kPi / 2; }
const std::vector<Vec3> &cell_dirs() {
    static const std::vector<Vec3> dirs = [] {
        std::vector<Vec3> d(kCells);
        for (int c = 0; c < kCells; ++c) d[c] = cell_dir(c);
        return d;
    }();
    return dirs;
}
int cell_of(const Vec3 &dir) {
    const int y = std::clamp(static_cast<int>((std::asin(std::clamp(dir.z, -1.0, 1.0)) + kPi / 2) * kLat / kPi), 0, kLat - 1);
    const int x = std::clamp(static_cast<int>((std::atan2(dir.y, dir.x) + kPi) * kLon / kTwoPi), 0, kLon - 1);
    return y * kLon + x;
}
// Calls fn(cell, dot) for every cell whose middle lies within `reach` radians of `at`.
template <class Fn>
void disc(const Vec3 &at, double reach, const Fn &fn) {
    const std::vector<Vec3> &dirs = cell_dirs();
    const double step = kPi / kLat, least = std::cos(reach);
    const double lat = std::asin(std::clamp(at.z, -1.0, 1.0)), lon = std::atan2(at.y, at.x);
    const int y0 = std::max(0, static_cast<int>((lat - reach + kPi / 2) / step)),
              y1 = std::min(kLat - 1, static_cast<int>((lat + reach + kPi / 2) / step));
    const int x0 = static_cast<int>(std::floor((lon + kPi) / step));
    for (int y = y0; y <= y1; ++y) {
        const double cl = std::max(0.05, std::cos(row_lat(y)));
        const int half = static_cast<int>(reach / cl / step) + 1;
        const int from = half >= kLon / 2 ? 0 : -half, to = half >= kLon / 2 ? kLon - 1 : half;
        for (int dx = from; dx <= to; ++dx) {
            const int c = y * kLon + ((x0 + dx) % kLon + kLon) % kLon;
            const double d = dot(at, dirs[c]);
            if (d >= least) fn(c, d);
        }
    }
}
// A running mean about `half` cells each way, on the sphere: as many kilometres east as north.
void smooth_cells(float *f, int half, int passes) {
    if (half <= 0) return;
    std::vector<float> tmp(kCells);
    std::vector<double> run;
    for (int p = 0; p < passes; ++p) {
        for (int y = 0; y < kLat; ++y) {
            const int w = std::min(kLon / 2 - 1, static_cast<int>(half / std::max(0.04, std::cos(row_lat(y))) + 0.5));
            const float *row = f + y * kLon;
            double sum = 0.0;
            for (int x = -w; x <= w; ++x) sum += row[(x + kLon) % kLon];
            for (int x = 0; x < kLon; ++x) {
                tmp[y * kLon + x] = static_cast<float>(sum / (2 * w + 1));
                sum += row[(x + w + 1) % kLon] - row[(x - w + kLon) % kLon];
            }
        }
        for (int x = 0; x < kLon; ++x)
            for (int y = 0; y < kLat; ++y) {
                double sum = 0.0;
                for (int k = -half; k <= half; ++k) sum += tmp[std::clamp(y + k, 0, kLat - 1) * kLon + x];
                f[y * kLon + x] = static_cast<float>(sum / (2 * half + 1));
            }
    }
}
// The clock year's number for weather_year, which counts in 32 bits: Part 1's clocks and the normals' years lie
// beyond that, and fold into a range no lived year reaches.
int32_t year_number(int64_t year) {
    constexpr int64_t kEdge = 1'000'000'000;
    if (year > -kEdge && year < kEdge) return static_cast<int32_t>(year);
    return static_cast<int32_t>(kEdge + ((year % kEdge) + kEdge) % kEdge);
}
// Years of their own for the normals, far from any a world lives: they never give away a storm to come.
constexpr int64_t kAwayYear = 1ll << 34;

// How strong a cyclone's wind is at a share r of its radius, against its strongest; and how far (in radii) a wind
// of `least` reaches.
double wind_shape(double r) { return (r < 0.08 ? r / 0.08 : std::pow(0.08 / r, 0.55)) * (1.0 - smooth(0.8, 1.15, r)); }
double wind_reach(double wind, double least) { return wind < least ? 0.0 : std::min(0.9, 0.08 * std::pow(wind / least, 1.0 / 0.55)); }

}  // namespace

const char *kind_name(Kind k) {
    static const char *names[kKinds] = {"cyclone", "front", "thunder", "monsoon", "dust"};
    return names[std::clamp(static_cast<int>(k), 0, kKinds - 1)];
}

Spot spot(const Vec3 &dir) {
    const double y = (std::asin(std::clamp(dir.z, -1.0, 1.0)) + kPi / 2) * kLat / kPi - 0.5;
    const double x = (std::atan2(dir.y, dir.x) + kPi) * kLon / kTwoPi - 0.5;
    const double fy = std::floor(y), fx = std::floor(x);
    const float ty = static_cast<float>(y - fy), tx = static_cast<float>(x - fx);
    const int y0 = std::clamp(static_cast<int>(fy), 0, kLat - 1), y1 = std::clamp(static_cast<int>(fy) + 1, 0, kLat - 1);
    const int x0 = (static_cast<int>(fx) + kLon) % kLon, x1 = (x0 + 1) % kLon;
    return {{y0 * kLon + x0, y0 * kLon + x1, y1 * kLon + x0, y1 * kLon + x1},
            {(1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty}};
}

Vec3 cell_dir(int cell) {
    const double lat = ((cell / kLon) + 0.5) * kPi / kLat - kPi / 2, lon = ((cell % kLon) + 0.5) * kTwoPi / kLon - kPi;
    return {std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)};
}

std::shared_ptr<const Regime> Regime::make(const Climate &year, const Orbit &orbit, const PlanetParams &params, uint64_t seed,
                                           double phase0) {
    using F = Climate::YearField;
    if (!year.frozen()) return nullptr;
    auto r = std::make_shared<Regime>();
    r->seed_ = seed;
    r->radius_km_ = params.radius_km;
    r->phase0_ = phase0 - std::floor(phase0);
    r->year_days_ = orbit.year_days();
    r->day_hours_ = orbit.sidereal_day_years() * constants::kHoursPerYear;
    r->locked_ = orbit.tidally_locked();
    r->spin_rad_s_ = kTwoPi / (r->day_hours_ * 3600.0);
    const size_t all = static_cast<size_t>(kMonths) * kCells;
    for (std::vector<float> *f : {&r->sea_c, &r->air_c, &r->humid, &r->wind_east, &r->wind_north, &r->rising, &r->rain_mm_day,
                                  &r->ice, &r->contrast, &r->shear_ms, &r->jet_east, &r->warmth})
        f->assign(all, 0.0f);
    r->land.assign(kCells, 0.0f);
    r->height_m.assign(kCells, 0.0f);

    const HexGrid &g = year.coarse();
    std::vector<int32_t> cells(3 * kCells);
    std::vector<double> weights(3 * kCells);
    parallel_for(kCells, 512, [&](int a, int b) {
        for (int i = a; i < b; ++i) cell_weights(g, cell_dir(i), &cells[3 * i], &weights[3 * i]);
    });
    const auto lay = [&](const float *from, float *to) {
        for (int i = 0; i < kCells; ++i) {
            double v = 0.0;
            for (int k = 0; k < 3; ++k) v += weights[3 * i + k] * from[cells[3 * i + k]];
            to[i] = static_cast<float>(v);
        }
    };
    lay(year.land_share().data(), r->land.data());
    lay(year.surface_height().data(), r->height_m.data());

    // How far apart the grid's rows lie, and so how many cells make a stretch of the ground.
    const double km_row = kPi / kLat * r->radius_km_;
    const int broad = std::clamp(static_cast<int>(450.0 / km_row + 0.5), 1, 12);
    std::vector<float> land_broad = r->land;
    smooth_cells(land_broad.data(), broad, 2);
    r->land_east_.assign(kCells, 0.0f);
    r->land_north_.assign(kCells, 0.0f);
    for (int c = 0; c < kCells; ++c) {
        const int row = c / kLon, col = c % kLon;
        const double east = land_broad[row * kLon + (col + 2) % kLon] - land_broad[row * kLon + (col + kLon - 2) % kLon];
        const double north = land_broad[std::min(row + 2, kLat - 1) * kLon + col] - land_broad[std::max(row - 2, 0) * kLon + col];
        const double e = east / std::max(0.15, std::cos(row_lat(row))), l = std::hypot(e, north);
        const double scale = l > 1e-9 ? std::min(1.0, l * 4.0) / l : 0.0;
        r->land_east_[c] = static_cast<float>(e * scale);
        r->land_north_[c] = static_cast<float>(north * scale);
    }

    std::vector<float> land_c(all);
    std::array<double, kMonths> belt{};
    for (int m = 0; m < kMonths; ++m) {
        const int s = m * Climate::kFrozenSamples / kMonths;
        const size_t base = static_cast<size_t>(m) * kCells;
        lay(year.year_sample(F::SeaTemperature, s), &r->sea_c[base]);
        lay(year.year_sample(F::LandTemperature, s), &land_c[base]);
        lay(year.year_sample(F::Moisture, s), &r->humid[base]);
        lay(year.year_sample(F::Rain, s), &r->rain_mm_day[base]);
        lay(year.year_sample(F::SeaIce, s), &r->ice[base]);
        lay(year.year_sample(F::WindEast, s), &r->wind_east[base]);
        lay(year.year_sample(F::WindNorth, s), &r->wind_north[base]);
        lay(year.year_sample(F::Rising, s), &r->rising[base]);
        for (int c = 0; c < kCells; ++c)
            r->air_c[base + c] = r->sea_c[base + c] + r->land[c] * (land_c[base + c] - r->sea_c[base + c]);
        // The rising belt: where the air goes up, weighed over the zones of the tropics and their edges.
        double sum = 0.0, weight = 0.0;
        for (int y = 0; y < kLat; ++y) {
            if (std::fabs(row_lat(y)) > 0.79) continue;
            double up = 0.0;
            for (int x = 0; x < kLon; ++x) up += r->rising[base + y * kLon + x];
            const double w = std::pow(std::max(0.0, up / kLon), 2.0) * std::cos(row_lat(y));
            sum += w * row_lat(y);
            weight += w;
        }
        belt[m] = weight > 0.0 && !r->locked_ ? sum / weight : 0.0;
    }
    for (int m = 0; m < kMonths; ++m) {
        // As the seas lag the sun, a month and a half.
        double te = 0.5 * (belt[(m + kMonths - 1) % kMonths] + belt[(m + kMonths - 2) % kMonths]);
        // On a steeply tilted world the summer's warmest sea lies far beyond that belt, and the storms go with it.
        double best = -1e9, at_lat = te;
        for (int y = 0; y < kLat; ++y) {
            double sum = 0.0;
            int wet = 0;
            for (int x = 0; x < kLon; ++x)
                if (r->land[y * kLon + x] < 0.3f) sum += r->sea_c[static_cast<size_t>(m) * kCells + y * kLon + x], ++wet;
            if (wet >= kLon / 6 && sum / wet > best) best = sum / wet, at_lat = row_lat(y);
        }
        if (!r->locked_) te += smooth(0.42, 0.75, std::fabs(at_lat)) * (0.85 * at_lat - te);
        r->thermal_equator[m] = te;
    }

    // The sea a cyclone needs: warm against the planet's own tropical seas, and never cool water.
    double tropic = 0.0, tropic_area = 0.0;
    std::vector<float> rain_year(kCells, 0.0f);
    for (int c = 0; c < kCells; ++c) {
        for (int m = 0; m < kMonths; ++m) rain_year[c] += r->rain_mm_day[static_cast<size_t>(m) * kCells + c] / kMonths;
        if (std::fabs(row_lat(c / kLon)) > 0.44 || r->land[c] > 0.1f) continue;
        for (int m = 0; m < kMonths; ++m) tropic += r->sea_c[static_cast<size_t>(m) * kCells + c] * cell_area(c) / kMonths;
        tropic_area += cell_area(c);
    }
    r->cyclone_sea_c_ = std::max(24.5, tropic_area > 0.0 ? tropic / tropic_area - 1.3 : 25.5);

    // The large-scale air: its contrasts, the wind they drive aloft, and what each place can give birth to.
    r->env_.assign(all, Env{});
    r->births_.assign(static_cast<size_t>(kBirths) * all, 0.0f);
    const double mkm2 = 4.0 * kPi * r->radius_km_ * r->radius_km_ * 1e-6;
    // How the spin shapes the weather: none of the great whirls on a world that hardly turns, more on a fast one.
    const double turns = smooth(1.2e-5, 3.5e-5, r->spin_rad_s_);
    const double fast = std::clamp(std::sqrt(r->spin_rad_s_ / 7.29e-5), 0.3, 1.8);
    const double cold_edge = r->cyclone_sea_c_;
    const bool locked = r->locked_;
    parallel_for(kMonths, kMonths, [&](int m0, int m1) {
        std::vector<float> broad_air(kCells), broad_sea(kCells);
        for (int m = m0; m < m1; ++m) {
            const size_t base = static_cast<size_t>(m) * kCells;
            std::copy(&r->air_c[base], &r->air_c[base] + kCells, broad_air.begin());
            smooth_cells(broad_air.data(), broad, 2);
            std::array<double, kBirths> total{};
            const double te = r->thermal_equator[m] * kRadToDeg;
            for (int c = 0; c < kCells; ++c) {
                const int row = c / kLon, col = c % kLon;
                const double lat = row_lat(row), lat_deg = lat * kRadToDeg, side = lat >= 0.0 ? 1.0 : -1.0;
                const double km_lon = std::max(0.15, std::cos(lat)) * kTwoPi / kLon * r->radius_km_;
                const auto t = [&](int y, int x) { return broad_air[std::clamp(y, 0, kLat - 1) * kLon + (x + kLon) % kLon]; };
                const double gy = (t(row + 2, col) - t(row - 2, col)) / (4.0 * km_row) * 1000.0;  // K per 1,000 km
                const double gx = (t(row, col + 2) - t(row, col - 2)) / (4.0 * km_lon) * 1000.0;
                const double contrast = std::hypot(gx, gy);
                // The thermal wind: the contrast over the spin, through 9 km of air (bounded near the equator).
                const double f = r->coriolis(cell_dirs()[c]);
                const double aloft = 9.81 * 9000.0 / (std::max(std::fabs(f), 6.0e-5) * std::max(200.0, 273.15 + broad_air[c])) * 1e-6;
                const double jet = std::clamp(-side * gy * aloft, -60.0, 60.0);
                const double shear = std::min(70.0, contrast * aloft);
                r->contrast[base + c] = static_cast<float>(contrast);
                r->jet_east[base + c] = static_cast<float>(jet);
                r->shear_ms[base + c] = static_cast<float>(shear);

                const double land = r->land[c], sea = 1.0 - land, air = r->air_c[base + c], rain = r->rain_mm_day[base + c],
                             up = r->rising[base + c], humid = r->humid[base + c], we = r->wind_east[base + c],
                             wn = r->wind_north[base + c], sst = r->sea_c[base + c];
                r->env_[base + c] = Env{static_cast<float>(sst), static_cast<float>(shear), static_cast<float>(we),
                                        static_cast<float>(wn), static_cast<float>(jet), static_cast<float>(humid)};

                std::array<double, kBirths> w{};
                // Which hemisphere the rising belt is in: its storm season. A world without tilt has none.
                const double summer = smooth(-7.0, 7.0, side * te);
                if (!locked) {
                    const double off = std::fabs(lat_deg - te);
                    const double warm = smooth(0.55, 0.95, sea) * smooth(cold_edge - 0.4, cold_edge + 2.8, sst) *
                                        smooth(0.9e-5, 3.0e-5, std::fabs(f)) * (1.0 - smooth(12.0, 30.0, shear)) *
                                        (0.35 + 0.65 * smooth(-0.6, 0.5, up)) * (1.0 - r->ice[base + c]);
                    r->warmth[base + c] = static_cast<float>(warm);
                    w[kCycloneBirth] = warm * (0.04 + 0.96 * summer * summer) * smooth(1.0, 7.0, off) * (1.0 - smooth(19.0, 33.0, off));
                    // The storm tracks, by latitude, so that a slow world keeps a few broad lows.
                    const double track = smooth(3.0e-5, 8.0e-5, 1.4584e-4 * std::fabs(std::sin(lat))) * (1.0 - smooth(62.0, 80.0, std::fabs(lat_deg)));
                    const double feed = track * (0.25 + 0.75 * smooth(2.0, 12.0, humid));
                    w[kFrontBirth] = feed * smooth(2.0, 9.0, contrast) * (1.0 + 0.5 * sea) * (1.0 - 0.3 * summer);
                    w[kGreatFrontBirth] = feed * smooth(3.5, 10.0, contrast) * smooth(0.15, 0.7, 1.0 - land_broad[c]) *
                                          (0.08 + 0.92 * std::pow(1.0 - summer, 2.0));
                }
                // Under a locked sun the storms stand where the air rises, round the point below it.
                const double under = locked ? smooth(0.0, 0.6, up) : 1.0;
                w[kThunderBirth] = smooth(18.0, 27.0, air) * smooth(1.5, 7.0, rain) * (0.35 + 0.65 * smooth(-0.3, 0.6, up)) *
                                   (0.6 + 0.8 * land) * under;
                if (locked) {
                    w[kMonsoonBirth] = smooth(0.35, 0.8, up) * smooth(1.5, 6.0, rain);
                } else {
                    // Warm land beside warm sea, in its wet season, the moist wind blowing on shore.
                    const double shore = smooth(0.15, 0.4, land_broad[c]) * (1.0 - smooth(0.75, 0.97, land_broad[c]));
                    const double onshore = we * r->land_east_[c] + wn * r->land_north_[c];
                    w[kMonsoonBirth] = smooth(0.3, 0.7, land) * shore * smooth(19.0, 26.0, air) * smooth(2.5, 7.0, rain) *
                                       (0.15 + 0.85 * smooth(1.0, 1.4, rain / std::max(0.1f, rain_year[c]))) *
                                       (0.2 + 0.8 * smooth(-0.5, 2.0, onshore)) * smooth(8.0, 22.0, humid);
                }
                w[kDustBirth] = smooth(0.7, 0.97, land) * (1.0 - smooth(0.3, 1.0, rain)) * smooth(10.0, 24.0, air) *
                                (0.2 + 0.8 * smooth(2.0, 8.0, std::hypot(we, wn)));
                for (int b = 0; b < kBirths; ++b) {
                    total[b] += w[b] * cell_area(c) * mkm2;
                    r->births_[(static_cast<size_t>(b) * kMonths + m) * kCells + c] = static_cast<float>(total[b]);
                }
            }
            // Births a day from the whole planet's share of good ground (million km2): a little less than in
            // step with it, so that one world's wide seas do not fill its sky.
            const auto day = [&](int b, double coef, double power, double most) {
                r->births_a_day_[b][m] = total[b] > 0.0 ? std::min(most, coef * std::pow(total[b], power)) : 0.0;
            };
            day(kCycloneBirth, 0.035 * turns * std::sqrt(fast), 0.75, 1.2);
            day(kGreatFrontBirth, 0.008 * fast, 0.55, 0.16);
            day(kFrontBirth, 0.115 * fast, 0.62, 4.5);
            day(kThunderBirth, 0.55, 0.70, 24.0);
            day(kMonsoonBirth, 0.10, 0.60, 0.75);
            day(kDustBirth, 0.14, 0.70, 1.7);
        }
    }, 1);

    uint64_t key = 0xcbf29ce484222325ull;
    const auto eat = [&](const void *p, size_t n) {
        const auto *b = static_cast<const unsigned char *>(p);
        for (size_t i = 0; i < n; i += 4) {
            uint32_t word;
            std::memcpy(&word, b + i, 4);
            key = (key ^ word) * 0x100000001b3ull;
        }
    };
    for (const std::vector<float> *f : {&r->sea_c, &r->air_c, &r->humid, &r->wind_east, &r->wind_north, &r->rain_mm_day, &r->land})
        eat(f->data(), f->size() * sizeof(float));
    eat(&r->seed_, sizeof(r->seed_));
    eat(&r->phase0_, sizeof(r->phase0_));
    eat(&r->day_hours_, sizeof(r->day_hours_));
    eat(&r->radius_km_, sizeof(r->radius_km_));
    eat(&r->year_days_, sizeof(r->year_days_));
    const uint64_t under_sun = r->locked_ ? 1 : 0;
    eat(&under_sun, sizeof(under_sun));
    r->key_ = key | 1u;
    return r;
}

double Regime::coriolis(const Vec3 &dir) const { return 2.0 * spin_rad_s_ * dir.z; }

float Regime::at(const std::vector<float> &field, const Spot &s, double years) const {
    double phase = years + phase0_;
    phase = (phase - std::floor(phase)) * kMonths;
    const int m0 = static_cast<int>(phase) % kMonths, m1 = (m0 + 1) % kMonths;
    const float w = static_cast<float>(phase - std::floor(phase));
    return s.of(field, static_cast<size_t>(m0) * kCells) * (1.0f - w) + s.of(field, static_cast<size_t>(m1) * kCells) * w;
}

Regime::Env Regime::env(const Spot &s, double years) const {
    double phase = years + phase0_;
    phase = (phase - std::floor(phase)) * kMonths;
    const int m0 = static_cast<int>(phase) % kMonths, m1 = (m0 + 1) % kMonths;
    const float late = static_cast<float>(phase - std::floor(phase));
    Env out{};
    for (int k = 0; k < 4; ++k) {
        const float a = s.weight[k] * (1.0f - late), b = s.weight[k] * late;
        const Env &p = env_[static_cast<size_t>(m0) * kCells + s.cell[k]], &q = env_[static_cast<size_t>(m1) * kCells + s.cell[k]];
        out.sea_c += a * p.sea_c + b * q.sea_c;
        out.shear_ms += a * p.shear_ms + b * q.shear_ms;
        out.wind_east += a * p.wind_east + b * q.wind_east;
        out.wind_north += a * p.wind_north + b * q.wind_north;
        out.jet_east += a * p.jet_east + b * q.jet_east;
        out.humid += a * p.humid + b * q.humid;
    }
    return out;
}

int Regime::draw_cell(int birth, int month, double u) const {
    const float *sum = &births_[(static_cast<size_t>(birth) * kMonths + month) * kCells];
    const float total = sum[kCells - 1];
    if (!(total > 0.0f)) return -1;
    const int c = static_cast<int>(std::upper_bound(sum, sum + kCells, static_cast<float>(u) * total) - sum);
    return std::min(c, kCells - 1);
}

std::shared_ptr<const WeatherYear> Regime::anomalies(int64_t year) const {
    std::lock_guard<std::mutex> lock(years_mu_);
    const auto it = years_.find(year);
    if (it != years_.end()) return it->second;
    if (years_.size() > 16) years_.clear();
    return years_.emplace(year, std::make_shared<const WeatherYear>(weather_year(seed_, year_number(year)))).first->second;
}

bool Regime::grow(Storm &s, const Vec3 &birth, uint64_t key, bool great) const {
    const double step_years = kStepHours / 24.0 / year_days_, dt = kStepHours * 3600.0;
    const double f0 = std::fabs(coriolis(birth));
    Vec3 at = birth;
    const bool cyclone = s.kind == Kind::Cyclone;
    const double wander_e = 1.8 * (2.0 * uniform(mix(key, 21)) - 1.0), wander_n = 1.2 * (2.0 * uniform(mix(key, 22)) - 1.0);
    // And a slow weave, so that no track is ruled.
    const double weave = 1.6 * uniform(mix(key, 27)), weave_h = 48.0 + 96.0 * uniform(mix(key, 28)), weave_at = kTwoPi * uniform(mix(key, 29));
    const double size = 0.75 + 0.5 * uniform(mix(key, 23));
    const double curve = 0.4 + 1.4 * uniform(mix(key, 26));  // how soon a cyclone swings poleward
    const double vigour = uniform(mix(key, 25)), span = uniform(mix(key, 24));
    // The size a spinning planet lets a storm be: smaller where it turns fast.
    const double turn = std::clamp(std::sqrt(7.0e-5 / std::max(f0, 1.0e-5)), 0.45, 2.2);
    double radius = 0.0, life_h = 0.0;
    switch (s.kind) {
        case Kind::Cyclone: radius = 600.0 * size * turn; life_h = 24.0 * (7.0 + 7.0 * span); break;
        case Kind::Front: radius = (great ? 1750.0 : 1400.0) * size * turn; life_h = 24.0 * (4.0 + (great ? 3.0 : 3.5) * span); break;
        case Kind::Thunder: radius = 260.0 * size; life_h = 14.0 + 22.0 * span; break;
        case Kind::Monsoon: radius = 850.0 * size; life_h = 24.0 * (4.0 + 4.0 * span); break;
        case Kind::Dust: radius = 500.0 * size; life_h = 24.0 * (1.0 + 1.5 * span); break;
    }
    radius = std::min(radius, 0.30 * radius_km_);
    const Spot first = spot(at);
    // The contrast a front is born on says how hard it can blow.
    const double fed = s.kind == Kind::Front ? smooth(3.0, 11.0, this->at(contrast, first, s.start_years)) : 0.0;
    double wind = cyclone ? 12.0 : 0.0, dying = 1.0;
    const int most = static_cast<int>(life_h / kStepHours) + 1;
    s.track.reserve(static_cast<size_t>(most) + 1);
    bool was_sea = false;
    for (int i = 0; i <= most; ++i) {
        const double years = s.start_years + i * step_years;
        const Spot sp = i == 0 ? first : spot(at);
        const Env e = env(sp, years);
        const double land_ = sp.of(land), age = static_cast<double>(i) / most;
        Node n;
        n.at = at;
        n.land = static_cast<float>(land_);
        n.radius_km = static_cast<float>(radius);
        const double hump = smooth(0.0, 0.28, age) * (1.0 - smooth(0.68, 1.0, age));
        if (cyclone) {
            // The strongest wind this sea can hold up, less what the winds aloft tear away and dry air starves.
            const double best = std::clamp((e.sea_c - (cyclone_sea_c_ - 1.5)) * 17.0, 0.0, 84.0) * (1.0 - smooth(12.0, 34.0, e.shear_ms)) *
                                (0.75 + 0.25 * smooth(12.0, 26.0, e.humid)) * (0.30 + 0.72 * vigour);
            const double over_land = smooth(0.3, 0.75, land_);
            const double target = best * (1.0 - over_land);
            const double hours = target > wind ? 40.0 : (over_land > 0.5 ? 14.0 : 36.0);
            wind += (target - wind) * (1.0 - std::exp(-kStepHours / hours));
            if (age > 0.78) dying *= 0.90;
            const double w = wind * dying;
            if (i >= 16 && w < 13.0) break;  // four days old and blown out
            n.wind_ms = static_cast<float>(w);
            n.strength = static_cast<float>(smooth(6.0, 48.0, w) * smooth(0.0, 5.0, i));
            n.radius_km = static_cast<float>(radius * (0.75 + 0.35 * smooth(17.0, 60.0, w)));
            n.rain_mm_h = static_cast<float>(6.0 + 0.55 * w);
            n.top = static_cast<float>(0.7 + 0.3 * n.strength);
            n.lightning = static_cast<float>(0.55 * n.strength);
        } else {
            const double wet = std::clamp(e.humid / 25.0, 0.0, 1.0);
            const double much = 0.55 + 0.45 * vigour;
            n.strength = static_cast<float>(hump * much);
            switch (s.kind) {
                case Kind::Front:
                    // A great front blows from 29 m/s; an ordinary one never reaches it.
                    n.strength = static_cast<float>(hump * (great ? 0.85 + 0.15 * vigour : much));
                    n.wind_ms = static_cast<float>(hump * (great ? 29.0 + 15.0 * vigour * vigour * (0.4 + 0.6 * fed)
                                                                 : 12.0 + 14.0 * vigour * (0.4 + 0.6 * fed)));
                    n.rain_mm_h = static_cast<float>(1.0 + 5.0 * wet);
                    n.top = 0.75f;
                    n.lightning = static_cast<float>(0.35 * hump * wet);
                    break;
                case Kind::Thunder:
                    n.wind_ms = static_cast<float>(hump * much * 21.0);
                    n.rain_mm_h = static_cast<float>(8.0 + 22.0 * wet);
                    n.top = 1.0f;
                    n.lightning = static_cast<float>(hump * much);
                    break;
                case Kind::Monsoon:
                    n.wind_ms = static_cast<float>(hump * much * 13.0);
                    n.rain_mm_h = static_cast<float>(4.0 + 10.0 * wet);
                    n.top = 0.85f;
                    n.lightning = static_cast<float>(0.5 * hump * much);
                    break;
                default:
                    n.wind_ms = static_cast<float>(hump * much * 22.0);
                    n.top = 0.3f;
            }
        }
        const bool sea = land_ < 0.5;
        if (!sea && was_sea && s.landfall < 0) s.landfall = i;
        was_sea = sea;
        s.track.push_back(n);

        // The way it goes: with the wind over its own depth, a cyclone also poleward and west by its turning.
        const double pole = birth.z >= 0.0 ? 1.0 : -1.0;
        const double high = std::fabs(std::asin(std::clamp(at.z, -1.0, 1.0))) * kRadToDeg;
        const double sway = weave * std::sin(kTwoPi * i * kStepHours / weave_h + weave_at);
        double u = e.wind_east + wander_e, v = 0.35 * e.wind_north + wander_n + sway;
        if (cyclone) {
            const double aloft = smooth(26.0 - 9.0 * curve, 40.0 - 8.0 * curve, high);  // where it has come far enough for the westerlies to take it
            u = 0.85 * e.wind_east * (1.0 - 0.6 * aloft) + 0.45 * std::max(-6.0f, e.jet_east) * aloft + 4.0 * aloft - 1.0 + wander_e;
            v = 0.25 * e.wind_north + wander_n + sway + pole * curve * (1.3 + 3.2 * smooth(9.0, 28.0, high));
        } else if (s.kind == Kind::Front) {
            u = 0.4 * e.wind_east + std::clamp(4.0 + 0.3 * e.jet_east, 1.0, 15.0) + wander_e;
            v = 0.2 * e.wind_north + 0.6 * wander_n + sway + pole * (0.6 + 3.0 * age);
        } else if (s.kind == Kind::Monsoon) {
            const int c = sp.cell[0];
            u = 0.4 * e.wind_east + 2.5 * land_east_[c] + wander_e;
            v = 0.4 * e.wind_north + 2.5 * land_north_[c] + wander_n;
        }
        // Near the pole it is eased round, never turned on the spot.
        v += smooth(0.90, 0.97, std::fabs(at.z)) * (-pole * std::fabs(v) - v);
        at = moved(at, u * dt * 1e-3, v * dt * 1e-3, radius_km_);
        // A whirl does not cross the equator: its turning would have to reverse.
        if (at.z * pole < 0.002 && birth.z * pole > 0.002) at = normalize(Vec3{at.x, at.y, 0.002 * pole});
    }
    const int size_ = static_cast<int>(s.track.size());
    if (size_ < 3) return false;
    // It comes from nothing and goes to nothing: no pop at either end.
    const int fade = cyclone ? std::max(2, std::min(8, size_ / 2)) : 1;
    for (int k = 0; k < size_; ++k) {
        const float f = static_cast<float>(smooth(0.0, fade, size_ - 1 - k) * (cyclone ? smooth(0.0, 3.0, k) : 1.0));
        Node &n = s.track[k];
        n.strength *= f, n.wind_ms *= f, n.lightning *= f;
        s.peak_ms = std::max(s.peak_ms, n.wind_ms);
    }
    s.end_years = s.start_years + (static_cast<double>(size_) - 1.0) * step_years;
    return !cyclone || s.peak_ms >= kGaleMs;
}

Season Regime::make_season(int64_t index) const {
    Season out;
    out.index = index;
    const double from = index * 0.25, days = year_days_ * 0.25;
    const uint64_t key = mix(mix(seed_, 401), static_cast<uint64_t>(index));
    // Great storms come from the planet alone: the year's wet and dry do not count them.
    const auto add = [&](Kind kind, int birth, int most, int first_id, uint64_t channel) {
        constexpr int kParts = 6;
        std::array<double, kParts> sum{};
        std::array<int, kParts> month{};
        double total = 0.0;
        for (int p = 0; p < kParts; ++p) {
            double phase = from + 0.25 * (p + 0.5) / kParts + phase0_;
            phase -= std::floor(phase);
            month[p] = static_cast<int>(phase * kMonths + 0.5) % kMonths;
            sum[p] = total += births_a_day_[birth][month[p]] * days / kParts;
        }
        if (total <= 0.0) return;
        const int n = std::min(most, count_about(total, mix(key, channel), 0.3));
        for (int i = 0; i < n; ++i) {
            const uint64_t k = mix(mix(key, channel + 1), static_cast<uint64_t>(i));
            const double when = uniform(mix(k, 3)) * total;
            int p = 0;
            while (p < kParts - 1 && when >= sum[p]) ++p;
            const int c = draw_cell(birth, month[p], uniform(mix(k, 1)));
            if (c < 0) continue;
            Storm s;
            s.id = storm_id(index, first_id + i);
            s.kind = kind;
            s.shape = static_cast<float>(uniform(mix(k, 2)));
            s.start_years = from + 0.25 * (p + uniform(mix(k, 7))) / kParts;
            const double scatter = kind == Kind::Cyclone ? 600.0 : 200.0;
            const Vec3 dir = moved(cell_dirs()[c], (uniform(mix(k, 4)) - 0.5) * scatter, (uniform(mix(k, 5)) - 0.5) * scatter, radius_km_);
            s.spin = dir.z >= 0.0 ? 1 : -1;
            if (grow(s, dir, k, kind == Kind::Front)) out.storms.push_back(std::move(s));
        }
    };
    add(Kind::Cyclone, kCycloneBirth, 900, 0, 10);
    add(Kind::Front, kGreatFrontBirth, 120, 900, 60);
    return out;
}

Season Regime::make_batch(int64_t index, unsigned kinds) const {
    Season out;
    out.index = index;
    const double from = index * kBatchDays / year_days_, length = kBatchDays / year_days_;
    const uint64_t key = mix(mix(seed_, 402), static_cast<uint64_t>(index));
    const int64_t year = static_cast<int64_t>(std::floor(from + 0.5 * length));
    const std::shared_ptr<const WeatherYear> weather = anomalies(year);
    double phase = from + 0.5 * length + phase0_;
    phase -= std::floor(phase);
    const int month = static_cast<int>(phase * kMonths + 0.5) % kMonths;
    // Ordinary weather is how a season's rain arrives: twice as many are drawn as a normal year wants, and each
    // is kept by how wet the year is where it would be born (dust: by how dry).
    const auto add = [&](Kind kind, int birth, int most, int first_id, uint64_t channel) {
        if (!(kinds & (1u << static_cast<int>(kind)))) return;
        const int n = std::min(most, count_about(2.0 * births_a_day_[birth][month] * kBatchDays, mix(key, channel), 0.25));
        for (int i = 0; i < n; ++i) {
            const uint64_t k = mix(mix(key, channel + 1), static_cast<uint64_t>(i));
            const int c = draw_cell(birth, month, uniform(mix(k, 1)));
            if (c < 0) continue;
            const Vec3 dir = moved(cell_dirs()[c], (uniform(mix(k, 4)) - 0.5) * 200.0, (uniform(mix(k, 5)) - 0.5) * 200.0, radius_km_);
            const double z = anomaly_at(weather->rain_z, weather_point(dir)) * (kind == Kind::Dust ? -1.0 : 1.0);
            if (2.0 * uniform(mix(k, 8)) >= std::min(2.0, std::exp(0.55 * z - 0.15))) continue;
            Storm s;
            s.id = ordinary_id(index, first_id + i);
            s.kind = kind;
            s.shape = static_cast<float>(uniform(mix(k, 2)));
            s.start_years = from + uniform(mix(k, 3)) * length;
            s.spin = kind == Kind::Thunder || kind == Kind::Dust ? 0 : dir.z >= 0.0 ? 1 : -1;
            if (grow(s, dir, k, false)) out.storms.push_back(std::move(s));
        }
    };
    add(Kind::Front, kFrontBirth, 100, 0, 20);
    add(Kind::Thunder, kThunderBirth, 260, 100, 30);
    add(Kind::Monsoon, kMonsoonBirth, 40, 360, 40);
    add(Kind::Dust, kDustBirth, 100, 400, 50);
    return out;
}

// Keeps what was asked for most lately: what lies farthest from it goes first.
template <class Map>
static void make_room(Map &map, int64_t index, size_t most) {
    while (map.size() >= most) {
        auto far = map.begin();
        for (auto it = map.begin(); it != map.end(); ++it)
            if (std::llabs(it->first - index) > std::llabs(far->first - index)) far = it;
        map.erase(far);
    }
}

SeasonRef Regime::season(int64_t index) const {
    {
        std::lock_guard<std::mutex> lock(mu_);
        const auto it = seasons_.find(index);
        if (it != seasons_.end()) return it->second;
    }
    auto made = std::make_shared<const Season>(make_season(index));
    std::lock_guard<std::mutex> lock(mu_);
    make_room(seasons_, index, 24);
    return seasons_.emplace(index, std::move(made)).first->second;
}

SeasonRef Regime::batch(int64_t index) const {
    {
        std::lock_guard<std::mutex> lock(mu_);
        const auto it = batches_.find(index);
        if (it != batches_.end()) return it->second;
    }
    auto made = std::make_shared<const Season>(make_batch(index, ~0u));
    std::lock_guard<std::mutex> lock(mu_);
    make_room(batches_, index, 24);
    return batches_.emplace(index, std::move(made)).first->second;
}

std::shared_ptr<const Storm> Regime::find(uint64_t id) const {
    const bool small = ordinary(id);
    const uint64_t bare = id & ~kOrdinaryBit;
    const auto lot = small ? batch(static_cast<int64_t>(bare / 512)) : season(static_cast<int64_t>(bare / 1024));
    for (const Storm &s : lot->storms)
        if (s.id == id) return std::shared_ptr<const Storm>(lot.shared(), &s);
    return nullptr;
}

void Regime::now(double years, std::vector<Now> &out) const {
    out.clear();
    Now n;
    const auto take = [&](const SeasonRef &lot) {
        for (const Storm &s : lot->storms)
            if (storms::at(s, years, year_days_, radius_km_, n) && n.strength > 0.004f) out.push_back(n);
    };
    // A great storm lives kCycloneDays at most: on a short year that reaches back over more than one season.
    const int64_t k = static_cast<int64_t>(std::floor(years * 4.0));
    const int64_t back = std::min<int64_t>(16, static_cast<int64_t>(std::ceil(kCycloneDays / (year_days_ * 0.25))));
    for (int64_t i = k - back; i <= k; ++i) take(season(i));
    const int64_t b = static_cast<int64_t>(std::floor(years * year_days_ / kBatchDays));
    for (int64_t i = b - 2; i <= b; ++i) take(batch(i));
}

bool at(const Storm &s, double years, double year_days, double radius_km, Now &out) {
    if (years < s.start_years || years >= s.end_years || s.track.size() < 2) return false;
    const double hours = (years - s.start_years) * year_days * 24.0;
    const double x = std::min(hours / kStepHours, static_cast<double>(s.track.size()) - 1.000001);
    const size_t i = static_cast<size_t>(x);
    const float w = static_cast<float>(x - static_cast<double>(i));
    const Node &a = s.track[i], &b = s.track[i + 1];
    const auto mid = [w](float p, float q) { return p + (q - p) * w; };
    out.id = s.id;
    out.kind = s.kind;
    out.spin = s.spin;
    out.at = normalize(a.at * (1.0 - w) + b.at * static_cast<double>(w));
    // The way it goes, turned smoothly from one step's to the next.
    const Vec3 &before = s.track[i > 0 ? i - 1 : 0].at, &after = s.track[std::min(i + 2, s.track.size() - 1)].at;
    const Vec3 way = (b.at - before) * (1.0 - w) + (after - a.at) * static_cast<double>(w);
    const Vec3 flat = way - out.at * dot(way, out.at);
    out.heading = length(flat) > 1e-9 ? normalize(flat) : normalize(Vec3{-out.at.y, out.at.x, 1e-12});
    out.speed_ms = static_cast<float>(angle_between(a.at, b.at) * radius_km * 1000.0 / (kStepHours * 3600.0));
    out.shape = s.shape;
    out.age = static_cast<float>((years - s.start_years) / (s.end_years - s.start_years));
    out.strength = mid(a.strength, b.strength);
    out.radius_km = mid(a.radius_km, b.radius_km);
    out.wind_ms = mid(a.wind_ms, b.wind_ms);
    out.rain_mm_h = mid(a.rain_mm_h, b.rain_mm_h);
    out.top = mid(a.top, b.top);
    out.lightning = mid(a.lightning, b.lightning);
    out.land = mid(a.land, b.land);
    // Its bands come round about once in two days.
    out.turned = static_cast<float>(s.spin == 0 ? 0.0 : hours / 48.0 * kTwoPi);
    return true;
}

Local local(const std::vector<Now> &storms, const Vec3 &dir, double radius_km) {
    Local out;
    double most = 0.0;
    float held = 0.0f;  // a sky the player holds clear opens the storms over it too, as the picture does
    for (const Now &n : storms) {
        const double far = angle_between(n.at, dir) * radius_km;
        if (far >= n.radius_km * 1.15) continue;
        const Vec3 east = std::fabs(n.at.z) > 0.999999 ? Vec3{0.0, 1.0, 0.0} : normalize(Vec3{-n.at.y, n.at.x, 0.0});
        const Vec3 north = cross(n.at, east);
        Vec3 off = dir - n.at * dot(dir, n.at);
        const double l = length(off);
        if (l > 1e-12) off = off / l;
        double e = dot(off, east) * far / n.radius_km, o = dot(off, north) * far / n.radius_km;
        if (n.kind == Kind::Dust) {  // its frame faces the way it goes
            const double he = dot(n.heading, east), hn = dot(n.heading, north), ex = e * he + o * hn;
            o = -e * hn + o * he;
            e = ex;
        }
        const float pole = n.kind == Kind::Dust || n.at.z >= 0.0 ? 1.0f : -1.0f;
        const shape::vec2 p = shape::storm_frame(static_cast<float>(e), static_cast<float>(o), static_cast<float>(n.spin), pole);
        const shape::vec4 v = shape::storm_shape(static_cast<int>(n.kind), p, n.turned, n.shape, n.strength);
        out.clear = std::max(out.clear, shape::storm_clears(static_cast<int>(n.kind), p, n.strength));
        const double r = far / n.radius_km;
        // Round the middle, strongest just outside the eye, and turned inward.
        double wind = 0.0;
        if (n.kind == Kind::Cyclone) wind = n.wind_ms * wind_shape(r);
        else wind = n.wind_ms * smooth(0.0, 0.25, r) * (1.0 - smooth(0.55, 1.1, r));
        if (l > 1e-12 && n.spin != 0) {
            const Vec3 out_ward = normalize(off - dir * dot(off, dir));
            const Vec3 round = cross(dir, out_ward) * static_cast<double>(n.spin);
            const Vec3 blow = round * (wind * 0.93) - out_ward * (wind * 0.36);
            const Vec3 le = std::fabs(dir.z) > 0.999999 ? Vec3{0.0, 1.0, 0.0} : normalize(Vec3{-dir.y, dir.x, 0.0});
            out.wind_east += static_cast<float>(dot(blow, le));
            out.wind_north += static_cast<float>(dot(blow, cross(dir, le)));
        } else if (n.spin == 0) {
            out.wind_east += static_cast<float>(wind * dot(n.heading, east));
            out.wind_north += static_cast<float>(wind * dot(n.heading, north));
        }
        if (static_cast<int>(n.kind) == kCleared) {
            held = std::max(held, shape::storm_clears(kCleared, p, n.strength));
            continue;
        }
        if (n.kind == Kind::Dust) {
            out.dust = std::max(out.dust, v.x * n.strength);
        } else {
            out.cloud = std::max(out.cloud, v.x * n.strength);
            out.rain_mm_h = std::max(out.rain_mm_h, v.y * n.strength * n.rain_mm_h);
            out.top = std::max(out.top, v.z * n.strength * n.top);
            out.lightning = std::max(out.lightning, v.w * n.lightning);
        }
        const double weight = n.strength * (1.0 - r / 1.15) * (n.kind == Kind::Cyclone ? 2.0 : 1.0);
        if (weight > most) {
            most = weight;
            out.id = n.id;
            out.kind = static_cast<int32_t>(n.kind);
            out.inside = static_cast<float>(std::clamp(1.0 - r, 0.0, 1.0));
        }
    }
    for (float *v : {&out.cloud, &out.rain_mm_h, &out.lightning, &out.dust}) *v *= 1.0f - held;
    return out;
}

void Regime::add_rain(const Storm &s, double from, double to, float *rain) const {
    if (s.kind != Kind::Cyclone || s.end_years <= from || s.start_years >= to) return;
    for (size_t i = 0; i < s.track.size(); ++i) {
        const double t = s.start_years + static_cast<double>(i) * kStepHours / 24.0 / year_days_;
        if (t < from || t >= to) continue;
        const Node &n = s.track[i];
        if (n.strength <= 0.01f) continue;
        const double reach = 0.75 * n.radius_km / radius_km_;
        // Round its middle the bands average out: a smooth fall-off from the wall.
        disc(n.at, reach, [&](int c, double d) {
            const double r = std::sqrt(std::max(0.0, 2.0 - 2.0 * d)) / reach;
            if (r < 1.0) rain[c] += static_cast<float>(n.rain_mm_h * n.strength * 0.30 * std::exp(-3.2 * r) * (1.0 - r) * kStepHours);
        });
    }
}

std::shared_ptr<const std::vector<float>> Regime::storm_rain(int64_t index) const {
    {
        std::lock_guard<std::mutex> lock(mu_);
        const auto it = rains_.find(index);
        if (it != rains_.end()) return it->second;
    }
    auto rain = std::make_shared<std::vector<float>>();
    const double from = index * 0.25, to = from + 0.25;
    const int64_t back = std::min<int64_t>(16, static_cast<int64_t>(std::ceil(kCycloneDays / (year_days_ * 0.25))));
    for (int64_t k = index - back; k <= index; ++k) {
        const auto lot = season(k);
        for (const Storm &s : lot->storms) {
            if (s.kind != Kind::Cyclone || s.end_years <= from || s.start_years >= to) continue;
            if (rain->empty()) rain->assign(kCells, 0.0f);
            add_rain(s, from, to, rain->data());
        }
    }
    std::lock_guard<std::mutex> lock(mu_);
    make_room(rains_, index, 24);
    return rains_.emplace(index, std::move(rain)).first->second;
}

const Normals &Regime::normals() const {
    std::call_once(normals_once_, [this] { normals_ = make_normals(); });
    return normals_;
}

Normals Regime::make_normals() const {
    Normals n;
    // A hundred years of cyclones, fewer where a year is long and holds that many the sooner.
    n.years = std::clamp(static_cast<int>(96.0 * 365.25 / year_days_), 24, 96);
    const size_t all = static_cast<size_t>(kSeasons) * kCells;
    for (std::vector<float> *f : {&n.storm_rain_mm, &n.storm_rain_var, &n.births, &n.passes, &n.severe, &n.fronts, &n.thunder}) f->assign(all, 0.0f);
    constexpr int kChunks = 8;
    struct Part {
        std::vector<float> mm, mm2, births, passes, severe, fronts, thunder;
        std::array<double, kKinds> born{};
        bool used = false;
    };
    const int64_t back = std::min<int64_t>(16, static_cast<int64_t>(std::ceil(kCycloneDays / (year_days_ * 0.25))));
    // The days a storm's cloud stands over each cell, one node in `every`.
    const auto shade = [&](const Storm &s, int every, std::vector<float> &to) {
        for (size_t i = every / 2; i < s.track.size(); i += every) {
            const Node &node = s.track[i];
            if (node.strength <= 0.1f) continue;
            const double t = s.start_years + static_cast<double>(i) * kStepHours / 24.0 / year_days_;
            const size_t base = static_cast<size_t>(std::floor((t - std::floor(t)) * kSeasons)) % kSeasons * kCells;
            const float days = static_cast<float>(every * kStepHours / 24.0);
            disc(node.at, (s.kind == Kind::Thunder ? 1.0 : 0.6) * node.radius_km / radius_km_, [&](int c, double) { to[base + c] += days; });
        }
    };
    std::array<Part, kChunks> parts;
    parallel_for(kChunks, kChunks, [&](int a, int b) {
        for (int chunk = a; chunk < b; ++chunk) {
            Part &part = parts[chunk];
            const int y0 = n.years * chunk / kChunks, y1 = n.years * (chunk + 1) / kChunks;
            if (y0 == y1) continue;
            part.used = true;
            for (std::vector<float> *f : {&part.mm, &part.mm2, &part.births, &part.passes, &part.severe, &part.fronts, &part.thunder})
                f->assign(all, 0.0f);
            const int64_t first = 4 * (kAwayYear + y0) - back, last = 4 * (kAwayYear + y1);
            std::vector<Season> lots;
            lots.reserve(static_cast<size_t>(last - first));
            for (int64_t k = first; k < last; ++k) lots.push_back(make_season(k));
            std::vector<float> rain(kCells);
            std::vector<uint8_t> hit(kCells);
            for (int64_t k = first + back; k < last; ++k) {
                const size_t base = static_cast<size_t>(((k % 4) + 4) % 4) * kCells;
                const double from = k * 0.25, to = from + 0.25;
                std::fill(rain.begin(), rain.end(), 0.0f);
                std::fill(hit.begin(), hit.end(), 0);
                for (int64_t i = k - back; i <= k; ++i)
                    for (const Storm &s : lots[static_cast<size_t>(i - first)].storms) {
                        if (i == k) {
                            part.born[static_cast<int>(s.kind)] += 1.0;
                            if (s.kind == Kind::Cyclone) part.births[base + cell_of(s.track[0].at)] += 1.0f;
                            else shade(s, 4, part.fronts);
                        }
                        if (s.kind != Kind::Cyclone || s.end_years <= from || s.start_years >= to) continue;
                        add_rain(s, from, to, rain.data());
                        // Where its gales reach, at each node and half way to the next.
                        for (size_t h = 0; h + 1 < 2 * s.track.size(); ++h) {
                            const double t = s.start_years + 0.5 * static_cast<double>(h) * kStepHours / 24.0 / year_days_;
                            if (t < from || t >= to) continue;
                            const Node &p = s.track[h / 2], &q = s.track[std::min(h / 2 + (h & 1), s.track.size() - 1)];
                            const double wind = 0.5 * (p.wind_ms + q.wind_ms);
                            if (wind < kGaleMs) continue;
                            const double radius = 0.5 * (p.radius_km + q.radius_km) / radius_km_;
                            const Vec3 at = (h & 1) ? normalize(p.at + q.at) : p.at;
                            const double gale = wind_reach(wind, kGaleMs) * radius;
                            const double severe = std::cos(wind_reach(wind, kSevereMs) * radius);
                            disc(at, gale, [&](int c, double d) { hit[c] |= wind >= kSevereMs && d >= severe ? 3 : 1; });
                        }
                    }
                for (int c = 0; c < kCells; ++c) {
                    part.mm[base + c] += rain[c];
                    part.mm2[base + c] += rain[c] * rain[c];
                    part.passes[base + c] += hit[c] & 1;
                    part.severe[base + c] += (hit[c] >> 1) & 1;
                }
            }
        }
    }, 1);
    for (const Part &p : parts) {
        if (!p.used) continue;
        for (size_t i = 0; i < all; ++i) {
            n.storm_rain_mm[i] += p.mm[i];
            n.storm_rain_var[i] += p.mm2[i];
            n.births[i] += p.births[i];
            n.passes[i] += p.passes[i];
            n.severe[i] += p.severe[i];
            n.fronts[i] += p.fronts[i];
        }
        for (int k = 0; k < kKinds; ++k) n.a_year[k] += p.born[k] / n.years;
    }
    for (size_t i = 0; i < all; ++i) {
        const float mean = n.storm_rain_mm[i] / n.years;
        n.storm_rain_var[i] = std::max(0.0f, n.storm_rain_var[i] / n.years - mean * mean);
        n.storm_rain_mm[i] = mean;
        n.passes[i] /= n.years;
        n.severe[i] /= n.years;
        n.fronts[i] /= n.years;
    }

    // The ordinary weather: batches spread evenly through four years of their own.
    const int64_t first = static_cast<int64_t>(std::floor(static_cast<double>(kAwayYear) * year_days_ / kBatchDays));
    const int64_t spread = static_cast<int64_t>(4.0 * year_days_ / kBatchDays) + 1;
    const int sampled = static_cast<int>(std::min<int64_t>(spread, 320));
    std::array<Part, kChunks> small;
    parallel_for(kChunks, kChunks, [&](int a, int b) {
        for (int chunk = a; chunk < b; ++chunk) {
            Part &part = small[chunk];
            part.fronts.assign(all, 0.0f);
            part.thunder.assign(all, 0.0f);
            for (int i = sampled * chunk / kChunks; i < sampled * (chunk + 1) / kChunks; ++i) {
                const int64_t index = first + spread * i / sampled;
                for (const Storm &s : make_batch(index, ~0u).storms) {
                    part.born[static_cast<int>(s.kind)] += 1.0;
                    if (s.kind == Kind::Front) shade(s, 4, part.fronts);
                    if (s.kind == Kind::Thunder) shade(s, 2, part.thunder);
                }
            }
        }
    }, 1);
    const double scale = static_cast<double>(spread) / sampled / 4.0;  // to one year
    for (const Part &p : small) {
        for (size_t i = 0; i < all; ++i) {
            n.fronts[i] += static_cast<float>(p.fronts[i] * scale);
            n.thunder[i] += static_cast<float>(p.thunder[i] * scale);
        }
        for (int k = 0; k < kKinds; ++k) n.a_year[k] += p.born[k] * scale;
    }

    const float season_days = static_cast<float>(year_days_ / kSeasons);
    for (int s = 0; s < kSeasons; ++s) {
        const size_t base = static_cast<size_t>(s) * kCells;
        // Smooth enough to read as corridors; the yearly chance is kept, only spread.
        for (std::vector<float> *f : {&n.storm_rain_mm, &n.storm_rain_var, &n.passes, &n.severe}) smooth_cells(&(*f)[base], 1, 1);
        for (std::vector<float> *f : {&n.fronts, &n.thunder}) smooth_cells(&(*f)[base], 1, 2);
        smooth_cells(&n.births[base], 2, 2);
        for (int c = 0; c < kCells; ++c) {
            // The running sums of the smoothing can end a hair below nothing.
            for (std::vector<float> *f : {&n.storm_rain_mm, &n.storm_rain_var, &n.passes, &n.severe, &n.births, &n.fronts, &n.thunder})
                (*f)[base + c] = std::max(0.0f, (*f)[base + c]);
            const double mkm2 = cell_area(c) * 4.0 * kPi * radius_km_ * radius_km_ * 1e-6;
            n.births[base + c] = static_cast<float>(n.births[base + c] / (n.years * 0.25 * mkm2));
            n.fronts[base + c] = std::min(n.fronts[base + c], season_days);
            n.thunder[base + c] = std::min(n.thunder[base + c], season_days);
        }
    }
    return n;
}

// --- The view's clock ---------------------------------------------------------------

void ViewClock::jump(double world_years) {
    years_ = leaving_ = world_years;
    fade_ = 1.0;
    sample_s_ = 0.0;
    live_ = set_ = true;
}

void ViewClock::advance(double delta_s, double world_years, double rate, double year_days) {
    if (!set_) {
        jump(world_years);
        return;
    }
    const double watch = kWatchDays / year_days, dt = std::clamp(delta_s, 0.0, 0.25);
    const bool fast = rate > watch * 1.05;
    const double sample_rate = kSampleDays / year_days;
    if (fade_ < 1.0) {
        fade_ = std::min(1.0, fade_ + dt / kFadeS);
        leaving_ += dt * (fast ? sample_rate : std::min(rate, watch));
    }
    if (!fast) {
        // The world's own time. A step back to it from a sample is a cross-fade, unless it is close by.
        if (!live_ && std::fabs(world_years - years_) * year_days > 0.25) {
            if (fade_ < 1.0) return;  // one change at a time
            leaving_ = years_;
            fade_ = 0.0;
        }
        live_ = true;
        // Between two snapshots it goes on at the world's pace, and leans toward where the world is.
        years_ += dt * rate;
        const double behind = world_years - years_;
        years_ += rate <= 0.0 || std::fabs(behind) > std::max(0.5 * rate, 1e-9) ? behind : behind * std::min(1.0, 6.0 * dt);
        return;
    }
    if (live_) {
        live_ = false;
        sample_s_ = 0.0;
    }
    years_ += dt * sample_rate;
    sample_s_ += dt;
    if (sample_s_ >= kSampleS) resample(world_years);
}

bool ViewClock::resample(double world_years) {
    if (fade_ < 1.0) return false;
    leaving_ = years_;
    fade_ = 0.0;
    if (!live_) years_ = world_years;
    sample_s_ = 0.0;
    return true;
}

void ViewClock::storms(const Regime &regime, const Regime *before, std::vector<Now> &out) const {
    regime.now(years_, out);
    if (fade_ >= 1.0) return;
    const float in = static_cast<float>(smooth(0.0, 1.0, fade_));
    for (Now &n : out) n.strength *= in, n.lightning *= in;
    std::vector<Now> old;
    (before ? *before : regime).now(leaving_, old);
    for (Now &n : old) {
        n.strength *= 1.0f - in;
        n.lightning *= 1.0f - in;
        if (n.strength > 0.004f) out.push_back(n);
    }
}

}  // namespace societas::storms
