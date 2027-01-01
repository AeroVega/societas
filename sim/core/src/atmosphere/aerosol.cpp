#include "societas/atmosphere/aerosol.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "societas/util/parallel.h"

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
    std::fill(ash_next_.begin(), ash_next_.end(), 0.0f);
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
    ash_next_.assign(n, 0.0f);
    source_.assign(n, 0.0f);
    out_total_.assign(n, 0.0f);
    inv_denom_.assign(n, 0.0f);
    out_rate_.assign(grid.total_neighbor_entries(), 0.0f);
    in_coeff6_.assign(6 * static_cast<size_t>(n), 0.0f);
    nb6_.assign(6 * static_cast<size_t>(n), -1);
    deg_.assign(n, 0);
    rev_.assign(grid.total_neighbor_entries(), -1);
    for (int c = 0; c < n; ++c) {
        const int eb = grid.neighbor_begin(c), ee = grid.neighbor_end(c);
        deg_[c] = static_cast<uint8_t>(ee - eb);
        for (int e = eb; e < ee; ++e) {
            const int j = grid.neighbor(e);
            nb6_[6 * static_cast<size_t>(c) + (e - eb)] = j;
            for (int k = grid.neighbor_begin(j); k < grid.neighbor_end(j); ++k)
                if (grid.neighbor(k) == c) rev_[e] = k;
        }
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
    bool any_ash_source = false;
    for (const AerosolSource &s : sources) {
        if (s.ash_depth > 0.0 || s.haze_depth > 0.0) any_source = true;
        if (s.ash_depth > 0.0) any_ash_source = true;
    }
    if (!any_source && !active_) return;
    if (dt_years <= 0.0) return;

    // Ash: a steady plume carried downwind, with a source term over each
    // province and a loss at the ash's lifetime, solved by double-buffered
    // Jacobi sweeps (lock-free parallel, deterministic) warm-started from the last tick.
    const double loss = 1.0 / kAshLifetimeDays;  // per day
    const double r2 = radius_km * radius_km;
    const int threads = parallel_threads();
    std::vector<std::pair<Vec3, double>> ash_src;
    if (any_ash_source) {
        ash_src.reserve(sources.size());
        for (const AerosolSource &s : sources)
            if (s.ash_depth > 0.0) ash_src.emplace_back(normalize(s.center), std::cos(std::min(kPi, 3.0 * s.radius_km / radius_km)));
    }
    if (any_ash_source) {
        parallel_for(n, threads, [&](int b, int end) {
            for (int c = b; c < end; ++c) {
                float src = 0.0f;
                const Vec3 &gc = grid.center(c);
                size_t ai = 0;
                for (const AerosolSource &s : sources) {
                    if (s.ash_depth <= 0.0) continue;
                    const auto &[at, reach] = ash_src[ai++];
                    const double cs = dot(gc, at);
                    if (cs < reach) continue;
                    const double d = std::acos(std::clamp(cs, -1.0, 1.0)) * radius_km / s.radius_km;
                    src += static_cast<float>(s.ash_depth * loss * std::exp(-d * d));
                }
                source_[c] = src;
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
        }, 512);
        parallel_for(n, threads, [&](int b, int end) {
            for (int c = b; c < end; ++c) {
                const double inv_area_c = 1.0 / grid.area(c);
                const int eb = grid.neighbor_begin(c), ee = grid.neighbor_end(c);
                float *ic = in_coeff6_.data() + 6 * static_cast<size_t>(c);
                for (int e = eb; e < ee; ++e) {
                    const int j = grid.neighbor(e);
                    ic[e - eb] = static_cast<float>(out_rate_[rev_[e]] * grid.area(j) * inv_area_c);
                }
                inv_denom_[c] = static_cast<float>(1.0 / (loss + out_total_[c] + kAshMixPerDay * (ee - eb)));
            }
        }, 512);
        const float mix_f = static_cast<float>(kAshMixPerDay);
        const float tiny = kNegligible * 0.01f;
        const int *nb6 = nb6_.data();
        const uint8_t *deg = deg_.data();
        const float *in_c6 = in_coeff6_.data();
        for (int it = 0; it < sweeps; ++it) {
            const float *src_ash = ash_steady_.data();
            float *dst_ash = ash_next_.data();
            parallel_for(n, threads, [&](int b, int end) {
                for (int c = b; c < end; ++c) {
                    const int *nb = nb6 + 6 * static_cast<size_t>(c);
                    const float *ic = in_c6 + 6 * static_cast<size_t>(c);
                    float in = 0.0f, mixed = 0.0f;
                    if (deg[c] == 6) {
                        const float a0 = src_ash[nb[0]], a1 = src_ash[nb[1]], a2 = src_ash[nb[2]];
                        const float a3 = src_ash[nb[3]], a4 = src_ash[nb[4]], a5 = src_ash[nb[5]];
                        in = a0 * ic[0] + a1 * ic[1] + a2 * ic[2] + a3 * ic[3] + a4 * ic[4] + a5 * ic[5];
                        mixed = a0 + a1 + a2 + a3 + a4 + a5;
                    } else {
                        const int d = deg[c];
                        for (int k = 0; k < d; ++k) {
                            const float aj = src_ash[nb[k]];
                            in += aj * ic[k];
                            mixed += aj;
                        }
                    }
                    const float a = (source_[c] + in + mix_f * mixed) * inv_denom_[c];
                    dst_ash[c] = a < tiny ? 0.0f : a;
                }
            }, 512);
            ash_steady_.swap(ash_next_);
        }
    } else {
        std::fill(ash_steady_.begin(), ash_steady_.end(), 0.0f);
    }

    // Relax toward the steady fields at the real lifetimes; a tick longer
    // than them reaches them.
    const double keep_ash = std::exp(-dt_years * kDaysPerYear / kAshLifetimeDays);
    const double keep_haze = std::exp(-dt_years / kHazeLifetimeYears);
    lat_src_.clear();
    lat_src_.reserve(sources.size());
    for (const AerosolSource &s : sources) {
        const Vec3 at = normalize(s.center);
        lat_src_.push_back(std::asin(std::clamp(at.z, -1.0, 1.0)));
    }
    const int chunks = std::max(1, std::min({threads, n / 512 + 1, 64}));
    std::array<double, 64> c_sum_a{}, c_sum_h{}, c_area{};
    std::array<uint8_t, 64> c_active{};
    const int chunk_sz = (n + chunks - 1) / chunks;
    parallel_for(chunks, chunks, [&](int cb, int ce) {
        for (int ci = cb; ci < ce; ++ci) {
            const int b = ci * chunk_sz;
            const int end = std::min(n, b + chunk_sz);
            double sum_a = 0.0, sum_h = 0.0, area = 0.0;
            bool act = false;
            for (int c = b; c < end; ++c) {
                double haze = kHazeFromAsh * ash_steady_[c];
                const double lat = grid.latitude(c);
                for (size_t k = 0; k < sources.size(); ++k)
                    if (sources[k].haze_depth > 0.0) haze += sources[k].haze_depth * haze_pattern(lat, lat_src_[k]);
                double a = ash_steady_[c] + (ash_[c] - ash_steady_[c]) * keep_ash;
                double h = haze + (haze_[c] - haze) * keep_haze;
                if (a < kNegligible) a = 0.0;
                if (h < kNegligible) h = 0.0;
                ash_[c] = static_cast<float>(a);
                haze_[c] = static_cast<float>(h);
                act = act || a > 0.0 || h > 0.0 || ash_steady_[c] > 0.0f;
                const double w = grid.area(c);
                sum_a += w * a;
                sum_h += w * h;
                area += w;
            }
            c_sum_a[ci] = sum_a;
            c_sum_h[ci] = sum_h;
            c_area[ci] = area;
            c_active[ci] = act ? 1 : 0;
        }
    }, 1);
    double sum_a = 0.0, sum_h = 0.0, area = 0.0;
    bool active = false;
    for (int ci = 0; ci < chunks; ++ci) {
        sum_a += c_sum_a[ci];
        sum_h += c_sum_h[ci];
        area += c_area[ci];
        active = active || c_active[ci] != 0;
    }
    mean_ash_ = area > 0.0 ? sum_a / area : 0.0;
    mean_haze_ = area > 0.0 ? sum_h / area : 0.0;
    active_ = active;
}

}  // namespace societas
