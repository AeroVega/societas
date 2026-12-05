#include "societas/atmosphere/aerosol.h"

#include <algorithm>
#include <cmath>

namespace societas {

namespace {
constexpr double kKmPerDayPerMs = 86.4;
constexpr double kDaysPerYear = 365.25;
constexpr float kNegligible = 1e-4f;

// Share of a source's haze at latitude `lat` (radians) for a source at
// `src_lat`: its band, plus a spread over the hemispheres that crosses the
// equator freely from the tropics and partly from high latitudes. 1 at the
// band's centre.
double haze_pattern(double lat, double src_lat) {
    using namespace aerosol;
    const double d = (lat - src_lat) * kRadToDeg / kHazeBandWidthDeg;
    const double band = std::exp(-d * d);
    const double t = std::clamp(src_lat * kRadToDeg / 20.0, -1.0, 1.0);
    const double north = 0.5 + 0.5 * t * (1.0 - 2.0 * kHazeCrossShare);
    const double side = lat >= 0.0 ? north : 1.0 - north;
    const double peak = kHazeBandShare + (1.0 - kHazeBandShare) * (src_lat >= 0.0 ? north : 1.0 - north);
    return (kHazeBandShare * band + (1.0 - kHazeBandShare) * side) / peak;
}
}  // namespace

void Aerosols::clear() {
    std::fill(ash_.begin(), ash_.end(), 0.0f);
    std::fill(haze_.begin(), haze_.end(), 0.0f);
    std::fill(ash_steady_.begin(), ash_steady_.end(), 0.0f);
    mean_ash_ = mean_haze_ = 0.0;
    active_ = false;
}

void Aerosols::prepare(const HexGrid &grid) {
    if (grid_ == &grid && static_cast<int>(ash_.size()) == grid.cell_count()) return;
    grid_ = &grid;
    const int n = grid.cell_count();
    ash_.assign(n, 0.0f);
    haze_.assign(n, 0.0f);
    ash_steady_.assign(n, 0.0f);
    source_.assign(n, 0.0f);
    out_total_.assign(n, 0.0f);
    out_rate_.assign(grid.total_neighbor_entries(), 0.0f);
    rev_.assign(grid.total_neighbor_entries(), -1);
    for (int c = 0; c < n; ++c)
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int j = grid.neighbor(e);
            for (int k = grid.neighbor_begin(j); k < grid.neighbor_end(j); ++k)
                if (grid.neighbor(k) == c) rev_[e] = k;
        }
    mean_ash_ = mean_haze_ = 0.0;
    active_ = false;
}

void Aerosols::step(const HexGrid &grid, double radius_km, const std::vector<float> &wind_east,
                    const std::vector<float> &wind_north, const std::vector<AerosolSource> &sources, double dt_years,
                    int sweeps) {
    using namespace aerosol;
    prepare(grid);
    const int n = grid.cell_count();
    bool any_source = false;
    for (const AerosolSource &s : sources)
        if (s.ash_depth > 0.0 || s.haze_depth > 0.0) any_source = true;
    if (!any_source && !active_) return;
    if (dt_years <= 0.0) return;

    // Ash: a steady plume carried downwind, with a source term over each
    // province and a loss at the ash's lifetime, solved by Gauss-Seidel
    // sweeps warm-started from the last tick (as the climate's moisture is).
    const double loss = 1.0 / kAshLifetimeDays;  // per day
    std::fill(source_.begin(), source_.end(), 0.0f);
    for (const AerosolSource &s : sources) {
        if (s.ash_depth <= 0.0) continue;
        const Vec3 at = normalize(s.center);
        const double reach = std::cos(std::min(kPi, 3.0 * s.radius_km / radius_km));
        for (int c = 0; c < n; ++c) {
            const double cs = dot(grid.center(c), at);
            if (cs < reach) continue;
            const double d = std::acos(std::clamp(cs, -1.0, 1.0)) * radius_km / s.radius_km;
            source_[c] += static_cast<float>(s.ash_depth * loss * std::exp(-d * d));
        }
    }
    const double r2 = radius_km * radius_km;
    for (int c = 0; c < n; ++c) {
        double total = 0.0;
        const double area_km2 = grid.area(c) * r2;
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const double along = wind_east[c] * grid.neighbor_dir_east(e) + wind_north[c] * grid.neighbor_dir_north(e);
            const double r = along > 0.0 ? along * kKmPerDayPerMs * grid.edge_length(e) * radius_km / area_km2 : 0.0;
            out_rate_[e] = static_cast<float>(r);
            total += r;
        }
        out_total_[c] = static_cast<float>(total);
    }
    for (int it = 0; it < sweeps; ++it) {
        for (int c = 0; c < n; ++c) {
            double in = 0.0, mixed = 0.0;
            const double area_c = grid.area(c);
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                const int j = grid.neighbor(e);
                in += ash_steady_[j] * out_rate_[rev_[e]] * grid.area(j) / area_c;
                mixed += ash_steady_[j];
            }
            const double a = (source_[c] + in + kAshMixPerDay * mixed) /
                             (loss + out_total_[c] + kAshMixPerDay * grid.neighbor_count(c));
            ash_steady_[c] = static_cast<float>(a < kNegligible * 0.01 ? 0.0 : a);
        }
    }

    // Relax toward the steady fields at the real lifetimes; a tick longer
    // than them reaches them.
    const double keep_ash = std::exp(-dt_years * kDaysPerYear / kAshLifetimeDays);
    const double keep_haze = std::exp(-dt_years / kHazeLifetimeYears);
    std::vector<double> lat_src;
    lat_src.reserve(sources.size());
    for (const AerosolSource &s : sources) {
        const Vec3 at = normalize(s.center);
        lat_src.push_back(std::asin(std::clamp(at.z, -1.0, 1.0)));
    }
    double sum_a = 0.0, sum_h = 0.0, area = 0.0;
    bool active = false;
    for (int c = 0; c < n; ++c) {
        double haze = kHazeFromAsh * ash_steady_[c];
        const double lat = grid.latitude(c);
        for (size_t k = 0; k < sources.size(); ++k)
            if (sources[k].haze_depth > 0.0) haze += sources[k].haze_depth * haze_pattern(lat, lat_src[k]);
        double a = ash_steady_[c] + (ash_[c] - ash_steady_[c]) * keep_ash;
        double h = haze + (haze_[c] - haze) * keep_haze;
        if (a < kNegligible) a = 0.0;
        if (h < kNegligible) h = 0.0;
        ash_[c] = static_cast<float>(a);
        haze_[c] = static_cast<float>(h);
        active = active || a > 0.0 || h > 0.0 || ash_steady_[c] > 0.0f;
        const double w = grid.area(c);
        sum_a += w * a;
        sum_h += w * h;
        area += w;
    }
    mean_ash_ = sum_a / area;
    mean_haze_ = sum_h / area;
    active_ = active;
}

}  // namespace societas
