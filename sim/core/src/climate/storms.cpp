#include "societas/climate/storms.h"

#include <algorithm>
#include <cmath>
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
// Draws a cell from weights laid end to end.
int draw(const std::vector<double> &sum, double u) {
    if (sum.empty() || sum.back() <= 0.0) return -1;
    return static_cast<int>(std::upper_bound(sum.begin(), sum.end(), u * sum.back()) - sum.begin());
}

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
                                  &r->ice, &r->contrast, &r->shear_ms, &r->warmth})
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
    std::vector<float> land_c(kCells);
    for (int m = 0; m < kMonths; ++m) {
        const int s = m * Climate::kFrozenSamples / kMonths;
        const size_t base = static_cast<size_t>(m) * kCells;
        lay(year.year_sample(F::SeaTemperature, s), &r->sea_c[base]);
        lay(year.year_sample(F::LandTemperature, s), land_c.data());
        lay(year.year_sample(F::Moisture, s), &r->humid[base]);
        lay(year.year_sample(F::Rain, s), &r->rain_mm_day[base]);
        lay(year.year_sample(F::SeaIce, s), &r->ice[base]);
        lay(year.year_sample(F::WindEast, s), &r->wind_east[base]);
        lay(year.year_sample(F::WindNorth, s), &r->wind_north[base]);
        lay(year.year_sample(F::Rising, s), &r->rising[base]);
        for (int c = 0; c < kCells; ++c)
            r->air_c[base + c] = r->sea_c[base + c] + r->land[c] * (land_c[c] - r->sea_c[base + c]);
        const double km_lat = kPi / kLat * r->radius_km_;
        for (int c = 0; c < kCells; ++c) {
            const int row = c / kLon, col = c % kLon;
            const Vec3 dir = cell_dir(c);
            const double km_lon = std::max(0.15, std::hypot(dir.x, dir.y)) * kTwoPi / kLon * r->radius_km_;
            const auto t = [&](int y, int x) { return r->air_c[base + std::clamp(y, 0, kLat - 1) * kLon + (x + kLon) % kLon]; };
            // Over three cells each way: a front is broad, a coast's own step is not one.
            const double gy = (t(row + 3, col) - t(row - 3, col)) / (6.0 * km_lat) * 1000.0;
            const double gx = (t(row, col + 3) - t(row, col - 3)) / (6.0 * km_lon) * 1000.0;
            const double contrast = std::hypot(0.5 * gx, gy);
            r->contrast[base + c] = static_cast<float>(contrast);
            // The thermal wind: the contrast over the spin, through 10 km of air (bounded near the equator).
            const double f = std::max(std::fabs(r->coriolis(dir)), 2.5e-5);
            r->shear_ms[base + c] = static_cast<float>(std::min(70.0, 9.81 / (f * 288.0) * contrast * 1e-6 * 1.0e4 * 0.55));
            const double sea = 1.0 - r->land[c];
            r->warmth[base + c] = static_cast<float>(
                smooth(0.55, 0.95, sea) * smooth(25.8, 29.0, r->sea_c[base + c]) * smooth(0.9e-5, 3.0e-5, std::fabs(r->coriolis(dir))) *
                (1.0 - smooth(9.0, 24.0, r->shear_ms[base + c])) * (0.35 + 0.65 * smooth(-0.3, 0.6, r->rising[base + c])) *
                (1.0 - r->ice[base + c]));
        }
    }
    uint64_t key = 0xcbf29ce484222325ull;
    const auto eat = [&](const void *p, size_t n) {
        const auto *b = static_cast<const unsigned char *>(p);
        for (size_t i = 0; i < n; ++i) key = (key ^ b[i]) * 0x100000001b3ull;
    };
    for (const std::vector<float> *f : {&r->sea_c, &r->air_c, &r->humid, &r->wind_east, &r->wind_north, &r->rain_mm_day, &r->land})
        eat(f->data(), f->size() * sizeof(float));
    eat(&r->seed_, sizeof(r->seed_));
    eat(&r->phase0_, sizeof(r->phase0_));
    eat(&r->day_hours_, sizeof(r->day_hours_));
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

bool Regime::grow(Storm &s, const Vec3 &birth, uint64_t key, double strength) const {
    const double step_years = kStepHours / 24.0 / year_days_, dt = kStepHours * 3600.0;
    const double f0 = std::fabs(coriolis(birth));
    Vec3 at = birth;
    const bool cyclone = s.kind == Kind::Cyclone;
    const double wander_e = 2.5 * (2.0 * uniform(mix(key, 21)) - 1.0), wander_n = 2.0 * (2.0 * uniform(mix(key, 22)) - 1.0);
    const double size = 0.75 + 0.5 * uniform(mix(key, 23));
    // The size a spinning planet lets a storm be: smaller where it turns fast.
    const double turn = std::clamp(std::sqrt(7.0e-5 / std::max(f0, 1.0e-5)), 0.45, 2.2);
    double radius = 0.0, life_h = 0.0;
    switch (s.kind) {
        case Kind::Cyclone: radius = 620.0 * size * turn; life_h = 24.0 * 18.0; break;
        case Kind::Front: radius = 1500.0 * size * turn; life_h = 24.0 * (4.0 + 3.0 * uniform(mix(key, 24))); break;
        case Kind::Thunder: radius = 260.0 * size; life_h = 14.0 + 22.0 * uniform(mix(key, 24)); break;
        case Kind::Monsoon: radius = 900.0 * size; life_h = 24.0 * (4.0 + 4.0 * uniform(mix(key, 24))); break;
        case Kind::Dust: radius = 520.0 * size; life_h = 24.0 * (1.0 + 1.5 * uniform(mix(key, 24))); break;
    }
    radius = std::min(radius, 0.30 * radius_km_);
    double wind = cyclone ? 11.0 : 0.0, dying = 1.0;
    const int most = static_cast<int>(life_h / kStepHours) + 1;
    s.track.reserve(static_cast<size_t>(most) + 1);
    bool was_sea = false;
    for (int i = 0; i <= most; ++i) {
        const double years = s.start_years + i * step_years;
        const Spot sp = spot(at);
        const double sea_c_ = this->at(sea_c, sp, years), shear = this->at(shear_ms, sp, years), land_ = sp.of(land);
        const double age = static_cast<double>(i) / most;
        Node n;
        n.at = at;
        n.land = static_cast<float>(land_);
        n.radius_km = static_cast<float>(radius);
        const double hump = smooth(0.0, 0.28, age) * (1.0 - smooth(0.68, 1.0, age));
        if (cyclone) {
            // The strongest wind this sea can hold up, less what the winds aloft tear away.
            const double best = std::clamp((sea_c_ - 24.5) * 14.0, 0.0, 88.0) * (1.0 - smooth(8.0, 30.0, shear)) * strength;
            const double over_land = smooth(0.35, 0.8, land_);
            const double target = best * (1.0 - over_land);
            const double hours = target > wind ? 52.0 : (over_land > 0.5 ? 13.0 : 34.0);
            wind += (target - wind) * (1.0 - std::exp(-kStepHours / hours));
            if (age > 0.75) dying *= 0.86;
            const double w = wind * dying;
            if (i > 6 && w < 9.0) break;
            n.wind_ms = static_cast<float>(w);
            n.strength = static_cast<float>(smooth(6.0, 48.0, w) * smooth(0.0, 5.0, i));
            n.rain_mm_h = static_cast<float>(6.0 + 0.55 * w);
            n.top = static_cast<float>(0.7 + 0.3 * n.strength);
            n.lightning = static_cast<float>(0.55 * n.strength);
            s.peak_ms = std::max(s.peak_ms, n.wind_ms);
        } else {
            const double wet = std::clamp(this->at(humid, sp, years) / 25.0, 0.0, 1.0);
            n.strength = static_cast<float>(hump * strength);
            switch (s.kind) {
                case Kind::Front:
                    n.wind_ms = static_cast<float>(hump * strength * 27.0);
                    n.rain_mm_h = static_cast<float>(1.0 + 5.0 * wet);
                    n.top = 0.75f;
                    n.lightning = static_cast<float>(0.35 * hump * wet);
                    break;
                case Kind::Thunder:
                    n.wind_ms = static_cast<float>(hump * strength * 21.0);
                    n.rain_mm_h = static_cast<float>(8.0 + 22.0 * wet);
                    n.top = 1.0f;
                    n.lightning = static_cast<float>(hump * strength);
                    break;
                case Kind::Monsoon:
                    n.wind_ms = static_cast<float>(hump * strength * 13.0);
                    n.rain_mm_h = static_cast<float>(4.0 + 10.0 * wet);
                    n.top = 0.85f;
                    n.lightning = static_cast<float>(0.5 * hump * strength);
                    break;
                default:
                    n.wind_ms = static_cast<float>(hump * strength * 22.0);
                    n.top = 0.3f;
            }
            s.peak_ms = std::max(s.peak_ms, n.wind_ms);
        }
        const bool sea = land_ < 0.5;
        if (!sea && was_sea && s.landfall < 0) s.landfall = i;
        was_sea = sea;
        s.track.push_back(n);
        // The way it goes: with the wind over the depth of the storm, a cyclone also poleward by its own turning.
        const double we = this->at(wind_east, sp, years), wn = this->at(wind_north, sp, years);
        const double pole = at.z >= 0.0 ? 1.0 : -1.0;
        double u = we + wander_e, v = 0.35 * wn + wander_n;
        if (cyclone) {
            u = 0.85 * we + 0.16 * shear + wander_e;
            v = 0.25 * wn + wander_n + pole * (1.4 + 0.05 * shear);
        } else if (s.kind == Kind::Front) {
            u = 0.6 * we + std::min(14.0, 4.0 + 0.30 * shear) + wander_e;
            v = 0.25 * wn + 0.6 * wander_n + pole * 1.8;
        }
        if (std::fabs(at.z) > 0.96) v = -pole * std::fabs(v);
        at = moved(at, u * dt * 1e-3, v * dt * 1e-3, radius_km_);
    }
    if (s.track.size() < 3) return false;
    // It is gone by its last node.
    s.track.back().strength = 0.0f;
    s.end_years = s.start_years + (static_cast<double>(s.track.size()) - 1.0) * step_years;
    return !cyclone || s.peak_ms >= kGaleMs;
}

Season Regime::make_season(int64_t index) const {
    Season out;
    out.index = index;
    const double from = index * 0.25, mid = from + 0.125, days = year_days_ * 0.25;
    const double phase = mid + phase0_;
    const size_t base = static_cast<size_t>((phase - std::floor(phase)) * kMonths) % kMonths * kCells;
    const double mkm2 = 4.0 * kPi * radius_km_ * radius_km_ * 1e-6;
    const uint64_t key = mix(mix(seed_, 401), static_cast<uint64_t>(index));
    std::vector<double> sum(kCells);
    const auto add = [&](Kind kind, double most, uint64_t channel, const auto &weight) {
        double total = 0.0;
        for (int c = 0; c < kCells; ++c) sum[c] = total += weight(base + c, c) * cell_area(c) * mkm2;
        const int n = std::min(static_cast<int>(most), count_about(total * days, mix(key, channel), 0.45));
        for (int i = 0; i < n; ++i) {
            const uint64_t k = mix(mix(key, channel + 1), static_cast<uint64_t>(i));
            const int c = draw(sum, uniform(mix(k, 1)));
            if (c < 0 || c >= kCells) continue;
            Storm s;
            s.id = storm_id(index, static_cast<int>(out.storms.size()));
            s.kind = kind;
            s.shape = static_cast<float>(uniform(mix(k, 2)));
            s.start_years = from + 0.25 * uniform(mix(k, 3));
            const Vec3 dir = moved(cell_dir(c), (uniform(mix(k, 4)) - 0.5) * 200.0, (uniform(mix(k, 5)) - 0.5) * 200.0, radius_km_);
            s.spin = dir.z >= 0.0 ? 1 : -1;
            if (grow(s, dir, k, 0.55 + 0.5 * uniform(mix(k, 6)))) out.storms.push_back(std::move(s));
        }
    };
    add(Kind::Cyclone, 60, 10, [&](size_t i, int) { return 0.0125 * warmth[i]; });
    return out;
}

Season Regime::make_batch(int64_t index) const {
    Season out;
    out.index = index;
    const double from = index * kBatchDays / year_days_, mid = from + 0.5 * kBatchDays / year_days_;
    const double phase = mid + phase0_;
    const size_t base = static_cast<size_t>((phase - std::floor(phase)) * kMonths) % kMonths * kCells;
    const double mkm2 = 4.0 * kPi * radius_km_ * radius_km_ * 1e-6;
    const uint64_t key = mix(mix(seed_, 402), static_cast<uint64_t>(index));
    std::vector<double> sum(kCells);
    const auto add = [&](Kind kind, int most, uint64_t channel, const auto &weight) {
        double total = 0.0;
        for (int c = 0; c < kCells; ++c) sum[c] = total += weight(base + c, c) * cell_area(c) * mkm2;
        const int n = std::min(most, count_about(total * kBatchDays, mix(key, channel), 0.35));
        for (int i = 0; i < n; ++i) {
            const uint64_t k = mix(mix(key, channel + 1), static_cast<uint64_t>(i));
            const int c = draw(sum, uniform(mix(k, 1)));
            if (c < 0 || c >= kCells) continue;
            Storm s;
            s.id = ordinary_id(index, static_cast<int>(out.storms.size()));
            s.kind = kind;
            s.shape = static_cast<float>(uniform(mix(k, 2)));
            s.start_years = from + uniform(mix(k, 3)) * kBatchDays / year_days_;
            const Vec3 dir = moved(cell_dir(c), (uniform(mix(k, 4)) - 0.5) * 200.0, (uniform(mix(k, 5)) - 0.5) * 200.0, radius_km_);
            s.spin = kind == Kind::Thunder || kind == Kind::Dust ? 0 : dir.z >= 0.0 ? 1 : -1;
            if (grow(s, dir, k, 0.5 + 0.5 * uniform(mix(k, 6)))) out.storms.push_back(std::move(s));
        }
    };
    add(Kind::Front, 40, 20, [&](size_t i, int c) {
        return 0.012 * smooth(4.0, 11.0, contrast[i]) * smooth(3.0e-5, 8.0e-5, std::fabs(coriolis(cell_dir(c)))) *
               smooth(2.0, 12.0, humid[i]);
    });
    add(Kind::Thunder, 60, 30, [&](size_t i, int) {
        return 0.030 * smooth(18.0, 27.0, air_c[i]) * smooth(1.5, 7.0, rain_mm_day[i]);
    });
    add(Kind::Monsoon, 16, 40, [&](size_t i, int c) {
        return 0.010 * smooth(0.25, 0.6, land[c]) * smooth(22.0, 28.0, air_c[i]) * smooth(5.0, 10.0, rain_mm_day[i]);
    });
    add(Kind::Dust, 12, 50, [&](size_t i, int c) {
        return 0.006 * smooth(0.8, 1.0, land[c]) * (1.0 - smooth(0.2, 0.7, rain_mm_day[i])) * smooth(12.0, 24.0, air_c[i]);
    });
    return out;
}

std::shared_ptr<const Season> Regime::season(int64_t index) const {
    {
        std::lock_guard<std::mutex> lock(mu_);
        const auto it = seasons_.find(index);
        if (it != seasons_.end()) return it->second;
    }
    auto made = std::make_shared<const Season>(make_season(index));
    std::lock_guard<std::mutex> lock(mu_);
    if (seasons_.size() > 24) seasons_.clear();
    return seasons_.emplace(index, std::move(made)).first->second;
}

std::shared_ptr<const Season> Regime::batch(int64_t index) const {
    {
        std::lock_guard<std::mutex> lock(mu_);
        const auto it = batches_.find(index);
        if (it != batches_.end()) return it->second;
    }
    auto made = std::make_shared<const Season>(make_batch(index));
    std::lock_guard<std::mutex> lock(mu_);
    if (batches_.size() > 24) batches_.clear();
    return batches_.emplace(index, std::move(made)).first->second;
}

std::shared_ptr<const Storm> Regime::find(uint64_t id) const {
    const bool small = ordinary(id);
    const uint64_t bare = id & ~kOrdinaryBit;
    const auto lot = small ? batch(static_cast<int64_t>(bare / 512)) : season(static_cast<int64_t>(bare / 1024));
    for (const Storm &s : lot->storms)
        if (s.id == id) return std::shared_ptr<const Storm>(lot, &s);
    return nullptr;
}

void Regime::now(double years, std::vector<Now> &out) const {
    out.clear();
    Now n;
    const auto take = [&](const Season &lot) {
        for (const Storm &s : lot.storms)
            if (storms::at(s, years, year_days_, radius_km_, n) && n.strength > 0.004f) out.push_back(n);
    };
    // A cyclone lives up to 18 days: on a short year that reaches back over more than one season.
    const int64_t k = static_cast<int64_t>(std::floor(years * 4.0));
    const int64_t back = static_cast<int64_t>(std::ceil(18.0 / (year_days_ * 0.25)));
    for (int64_t i = k - std::min<int64_t>(back, 8); i <= k; ++i) take(*season(i));
    const int64_t b = static_cast<int64_t>(std::floor(years * year_days_ / kBatchDays));
    for (int64_t i = b - 2; i <= b; ++i) take(*batch(i));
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
        if (n.kind == Kind::Cyclone) wind = n.wind_ms * (r < 0.08 ? r / 0.08 : std::pow(0.08 / std::max(r, 0.08), 0.55)) * (1.0 - smooth(0.8, 1.15, r));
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
        if (static_cast<int>(n.kind) == kCleared) continue;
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
    return out;
}

std::shared_ptr<const std::vector<float>> Regime::storm_rain(int64_t index) const {
    {
        std::lock_guard<std::mutex> lock(mu_);
        const auto it = rains_.find(index);
        if (it != rains_.end()) return it->second;
    }
    auto rain = std::make_shared<std::vector<float>>();
    const double from = index * 0.25, to = from + 0.25;
    const int64_t back = std::min<int64_t>(8, static_cast<int64_t>(std::ceil(18.0 / (year_days_ * 0.25))));
    const double rad_per_cell = kPi / kLat;
    for (int64_t k = index - back; k <= index; ++k) {
        const auto lot = season(k);
        for (const Storm &s : lot->storms) {
            if (s.kind != Kind::Cyclone || s.end_years <= from || s.start_years >= to) continue;
            for (size_t i = 0; i < s.track.size(); ++i) {
                const double t = s.start_years + static_cast<double>(i) * kStepHours / 24.0 / year_days_;
                if (t < from || t >= to) continue;
                const Node &n = s.track[i];
                if (n.strength <= 0.01f) continue;
                if (rain->empty()) rain->assign(kCells, 0.0f);
                const double reach = 0.75 * n.radius_km / radius_km_;
                const double lat = std::asin(std::clamp(n.at.z, -1.0, 1.0));
                const int y0 = std::max(0, static_cast<int>((lat - reach + kPi / 2) / rad_per_cell)),
                          y1 = std::min(kLat - 1, static_cast<int>((lat + reach + kPi / 2) / rad_per_cell));
                const double lon = std::atan2(n.at.y, n.at.x);
                for (int y = y0; y <= y1; ++y) {
                    const double cl = std::max(0.05, std::cos((y + 0.5) * rad_per_cell - kPi / 2));
                    const int half = std::min(kLon / 2 - 1, static_cast<int>(reach / cl / rad_per_cell) + 1);
                    const int x0 = static_cast<int>(std::floor((lon + kPi) / rad_per_cell));
                    for (int dx = -half; dx <= half; ++dx) {
                        const int c = y * kLon + ((x0 + dx) % kLon + kLon) % kLon;
                        const double r = angle_between(n.at, cell_dir(c)) / reach;
                        if (r >= 1.0) continue;
                        // Round its middle the bands average out: a smooth fall-off from the wall.
                        (*rain)[c] += static_cast<float>(n.rain_mm_h * n.strength * 0.30 * std::exp(-3.2 * r) * (1.0 - r) * kStepHours);
                    }
                }
            }
        }
    }
    std::lock_guard<std::mutex> lock(mu_);
    if (rains_.size() > 24) rains_.clear();
    return rains_.emplace(index, std::move(rain)).first->second;
}

const Normals &Regime::normals() const {
    std::call_once(normals_once_, [this] { normals_ = make_normals(); });
    return normals_;
}

Normals Regime::make_normals() const {
    // Years of their own, far from any the world will live through: the normals never give away a storm to come.
    constexpr int kYears = 24;
    constexpr int64_t kAway = 1ll << 40;
    Normals n;
    n.years = kYears;
    const size_t all = static_cast<size_t>(kSeasons) * kCells;
    for (std::vector<float> *f : {&n.storm_rain_mm, &n.storm_rain_var, &n.births, &n.passes, &n.severe, &n.fronts, &n.thunder}) f->assign(all, 0.0f);
    for (int y = 0; y < kYears; ++y)
        for (int s = 0; s < kSeasons; ++s) {
            const int64_t index = kAway + 4 * y + s;
            const size_t base = static_cast<size_t>(s) * kCells;
            const auto rain = storm_rain(index);
            if (!rain->empty())
                for (int c = 0; c < kCells; ++c) {
                    n.storm_rain_mm[base + c] += (*rain)[c] / kYears;
                    n.storm_rain_var[base + c] += (*rain)[c] * (*rain)[c] / kYears;
                }
            const auto lot = season(index);
            n.a_year[0] += static_cast<double>(lot->storms.size()) / kYears;
        }
    for (size_t i = 0; i < all; ++i) n.storm_rain_var[i] = std::max(0.0f, n.storm_rain_var[i] - n.storm_rain_mm[i] * n.storm_rain_mm[i]);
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
    if (fade_ < 1.0) {
        fade_ = std::min(1.0, fade_ + dt / kFadeS);
        leaving_ += dt * std::min(rate, watch);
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
    years_ += dt * watch;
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
