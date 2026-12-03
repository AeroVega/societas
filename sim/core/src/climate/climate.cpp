#include "societas/climate/climate.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <thread>

#include "societas/util/check.h"

namespace societas {

using namespace constants;

namespace {

constexpr double kSigma = kStefanBoltzmann;
constexpr double kRefTempK = 288.15;
constexpr double kRefOlr = kSigma * kRefTempK * kRefTempK * kRefTempK * kRefTempK;  // ~390 W/m^2
constexpr double kKmPerDayPerMs = 86.4;
constexpr double kWindSpeed = 7.0;         // m/s, peak zonal surface wind
constexpr double kMeridionalSpeed = 2.5;   // m/s, peak meridional surface wind
constexpr double kDayNightSpeed = 9.0;     // m/s, tidally locked day-night flow
constexpr double kIceTimeYears = 0.15;
constexpr double kSnowTimeYears = 0.05;
constexpr double kAnnualTimeYears = 1.0;

double smoothstep(double e0, double e1, double x) {
    const double t = std::clamp((x - e0) / (e1 - e0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

Vec3 east_at(const Vec3 &d) {
    const Vec3 e = cross(Vec3{0.0, 0.0, 1.0}, d);
    const double l = length(e);
    return l < 1e-12 ? Vec3{0.0, 1.0, 0.0} : e / l;
}

// Air temperature at which moisture saturates, as a cap on carried water (mm).
double saturation_mm(double t_c) { return 24.0 * std::exp(0.065 * std::clamp(t_c - 15.0, -60.0, 35.0)); }

// Runs fn(begin, end) over [0, n) in `threads` contiguous chunks. Each chunk
// writes only its own range, so results never depend on scheduling.
void parallel_for(int n, int threads, const std::function<void(int, int)> &fn) {
    threads = std::max(1, std::min(threads, n / 4096 + 1));
    if (threads == 1) {
        fn(0, n);
        return;
    }
    std::vector<std::thread> pool;
    const int chunk = (n + threads - 1) / threads;
    for (int t = 0; t < threads; ++t) {
        const int b = t * chunk, e = std::min(n, b + chunk);
        if (b < e) pool.emplace_back(fn, b, e);
    }
    for (auto &th : pool) th.join();
}

// Year-round means of max(c - cos(phase), 0) and of cos(phase) times it,
// for a uniform phase.
void hinge_moments(double c, double &m0, double &m1) {
    if (c <= -1.0) {
        m0 = m1 = 0.0;
        return;
    }
    if (c >= 1.0) {
        m0 = c;
        m1 = -0.5;
        return;
    }
    const double th = std::acos(c), s = std::sin(th);
    m0 = (c * (kPi - th) + s) / kPi;
    m1 = -(0.5 * c * s + 0.5 * (kPi - th)) / kPi;
}

double mean_hinge(double c) {
    double m0, m1;
    hinge_moments(c, m0, m1);
    return m0;
}

constexpr int kAnnualSamples = 24;  // points in the year for annual-mean sunlight

}  // namespace

double seasonal_mean_ramp(double t0, double width, double mean, double amplitude) {
    const double a = (t0 - mean) / width;
    const double b = std::fabs(amplitude) / width;
    if (b < 1e-9) return std::clamp(a, 0.0, 1.0);
    // clamp(y, 0, 1) = max(y, 0) - max(y - 1, 0), with y = a - b cos(phase).
    return std::clamp(b * (mean_hinge(a / b) - mean_hinge((a - 1.0) / b)), 0.0, 1.0);
}

SeasonalCover seasonal_cover(double t0, double width, double mean, double amplitude, double sun_weight) {
    const double a = (t0 - mean) / width;
    const double b = std::fabs(amplitude) / width;
    if (b < 1e-9) {
        const double v = std::clamp(a, 0.0, 1.0);
        return {v, v};
    }
    double h0a, h1a, h0b, h1b;
    hinge_moments(a / b, h0a, h1a);
    hinge_moments((a - 1.0) / b, h0b, h1b);
    SeasonalCover c;
    c.mean = std::clamp(b * (h0a - h0b), 0.0, 1.0);
    // The cover peaks in the cold season, when the sun is low: weighting by
    // sunlight lowers it by the cover's correlation with the season.
    c.sunlit = std::clamp(c.mean + sun_weight * b * (h1a - h1b), 0.0, 1.0);
    return c;
}

// --- Winds -----------------------------------------------------------------

WindModel WindModel::from(const Orbit &orbit, const SunState &sun) {
    WindModel w;
    w.day_night_flow = orbit.tidally_locked();
    const double rot_hours = orbit.sidereal_day_years() * kHoursPerYear;
    // Earth's 24 h day gives three cells per hemisphere (Hadley, Ferrel,
    // polar); faster spin gives more and narrower bands, slower spin fewer.
    w.cells_per_hemisphere = std::clamp(3.0 * std::sqrt(24.0 / rot_hours), 1.0, 6.0);
    w.thermal_equator = std::clamp(0.45 * sun.declination, -0.42, 0.42);
    w.substellar = sun.sun_dir_body;
    return w;
}

void WindModel::at(double latitude, const Vec3 &dir, double &u_east, double &v_north, double &rising) const {
    if (day_night_flow) {
        // Surface air flows from the night side toward the substellar point,
        // rises there and sinks on the night side.
        const double c = std::clamp(dot(dir, substellar), -1.0, 1.0);
        const Vec3 toward = substellar - dir * c;
        const double l = length(toward);
        const double speed = kDayNightSpeed * std::sqrt(std::max(0.0, 1.0 - c * c));
        if (l > 1e-9) {
            const Vec3 t = toward / l;
            const Vec3 e = east_at(dir);
            const Vec3 n = cross(dir, e);
            u_east = speed * dot(t, e);
            v_north = speed * dot(t, n);
        } else {
            u_east = v_north = 0.0;
        }
        rising = c;
        return;
    }
    const double te = thermal_equator;
    double s, hemi;
    if (latitude >= te) {
        s = (latitude - te) / (kPi / 2 - te);
        hemi = 1.0;
    } else {
        s = (te - latitude) / (kPi / 2 + te);
        hemi = -1.0;
    }
    s = std::clamp(s, 0.0, 1.0);
    const double phase = s * cells_per_hemisphere;
    const double sp = std::sin(kPi * phase);
    const double taper = 1.0 - 0.5 * s * s;
    u_east = -kWindSpeed * sp * taper;                   // trades from the east, westerlies, polar easterlies
    v_north = hemi * -kMeridionalSpeed * sp * taper;     // equatorward in Hadley cells, poleward in Ferrel cells
    rising = std::cos(kPi * phase);
    rising += (-1.0 - rising) * smoothstep(0.85, 1.0, s);  // air always sinks over the poles
}

// --- Biomes ------------------------------------------------------------------

const char *biome_name(int biome) {
    static const char *names[kBiomeCount] = {
        "Ocean", "Sea ice", "Ice sheet", "Tundra", "Boreal forest", "Cold desert", "Temperate desert",
        "Grassland", "Temperate forest", "Temperate rainforest", "Hot desert", "Shrubland", "Savanna",
        "Tropical seasonal forest", "Tropical rainforest"};
    return biome >= 0 && biome < kBiomeCount ? names[biome] : "Unknown";
}

int classify_biome(bool land, double t, double p, double ice) {
    if (!land) return (ice > 0.5 || t < -2.0) ? kBiomeSeaIce : kBiomeOcean;
    if (t < -10.0 || ice > 0.95) return kBiomeIceSheet;
    if (t < -2.0) return kBiomeTundra;
    if (t < 3.0) return p < 250.0 ? kBiomeColdDesert : kBiomeBorealForest;
    if (t < 18.0) {
        if (p < 250.0) return kBiomeTemperateDesert;
        if (p < 700.0) return kBiomeGrassland;
        if (p < 2000.0) return kBiomeTemperateForest;
        return kBiomeTemperateRainforest;
    }
    if (p < 300.0) return kBiomeHotDesert;
    if (p < 700.0) return kBiomeShrubland;
    if (p < 1500.0) return kBiomeSavanna;
    if (p < 2500.0) return kBiomeSeasonalForest;
    return kBiomeTropicalRainforest;
}

// --- Construction ----------------------------------------------------------

namespace {
std::vector<int> reverse_entries(const HexGrid &g) {
    std::vector<int> rev(g.total_neighbor_entries(), -1);
    for (int c = 0; c < g.cell_count(); ++c) {
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const int j = g.neighbor(e);
            for (int k = g.neighbor_begin(j); k < g.neighbor_end(j); ++k)
                if (g.neighbor(k) == c) rev[e] = k;
        }
    }
    return rev;
}
}  // namespace

Climate::Climate(std::shared_ptr<const HexGrid> fine, int climate_level, ClimateTuning tuning)
    : tuning_(tuning), mapping_(fine, HexGrid::get(std::min(climate_level, fine->level()))) {
    const int n = coarse().cell_count();
    auto zeros = [n](std::vector<float> &v, float value = 0.0f) { v.assign(n, value); };
    for (auto *v : {&land_frac_, &surface_height_m_, &grad_e_, &grad_n_, &maritime_, &current_wm2_, &insol_,
                    &wind_u_, &wind_v_, &rising_, &upslope_, &ice_ocean_, &snow_land_, &precip_, &rain_base_,
                    &rain_rising_, &rain_uplift_, &rain_cold_, &annual_precip_, &albedo_o_, &albedo_l_,
                    &swing_ocean_, &swing_land_})
        zeros(*v);
    for (auto *v : {&t_ocean_, &t_land_, &annual_t_ocean_, &annual_t_land_, &teq_ocean_, &teq_land_}) zeros(*v, 15.0f);
    zeros(moisture_, 10.0f);
    coarse_area_km2_.assign(n, 0.0);
    rev_ = reverse_entries(coarse());
}

// --- Terrain-derived inputs -------------------------------------------------

void Climate::update_terrain(const std::vector<float> &elev, const PlanetParams &params, const Orbit &orbit) {
    const HexGrid &cg = coarse();
    const HexGrid &fg = fine();
    SOCIETAS_CHECK(static_cast<int>(elev.size()) == fg.cell_count(), "elevation size mismatch");
    radius_km_ = params.radius_km;
    locked_ = params.tidally_locked;
    const double ocean = params.ocean_level_m;
    const int n = cg.cell_count();
    for (int c = 0; c < n; ++c) coarse_area_km2_[c] = cg.area(c) * radius_km_ * radius_km_;

    // Land share and mean surface height (sea surface over water).
    for (int c = 0; c < n; ++c) {
        double total = 0.0, land = 0.0, height = 0.0;
        for (int e = mapping_.child_begin(c); e < mapping_.child_end(c); ++e) {
            const int f = mapping_.child(e);
            const double a = fg.area(f);
            total += a;
            const double h = elev[f] - ocean;
            if (h > 0.0) {
                land += a;
                height += a * h;
            }
        }
        land_frac_[c] = total > 0 ? static_cast<float>(land / total) : 0.0f;
        surface_height_m_[c] = total > 0 ? static_cast<float>(height / total) : 0.0f;
    }

    // Least-squares surface gradient (m per km) in the local east/north frame.
    auto gradient = [&](const HexGrid &g, const float *h, int c, double scale_km, double clamp_floor,
                        float &ge, float &gn) {
        double a11 = 0, a12 = 0, a22 = 0, b1 = 0, b2 = 0;
        const double hc = std::max(static_cast<double>(h[c]), clamp_floor);
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const double s = g.neighbor_distance(e) * scale_km;
            const double de = g.neighbor_dir_east(e) * s, dn = g.neighbor_dir_north(e) * s;
            const double dh = std::max(static_cast<double>(h[g.neighbor(e)]), clamp_floor) - hc;
            a11 += de * de; a12 += de * dn; a22 += dn * dn;
            b1 += de * dh; b2 += dn * dh;
        }
        const double det = a11 * a22 - a12 * a12;
        if (std::fabs(det) < 1e-12) { ge = gn = 0.0f; return; }
        ge = static_cast<float>((a22 * b1 - a12 * b2) / det);
        gn = static_cast<float>((a11 * b2 - a12 * b1) / det);
    };
    for (int c = 0; c < n; ++c) gradient(cg, surface_height_m_.data(), c, radius_km_, 0.0, grad_e_[c], grad_n_[c]);
    fine_grad_e_.resize(fg.cell_count());
    fine_grad_n_.resize(fg.cell_count());
    std::vector<float> fine_h(fg.cell_count());
    for (int f = 0; f < fg.cell_count(); ++f) fine_h[f] = static_cast<float>(std::max(0.0, elev[f] - ocean));
    parallel_for(fg.cell_count(), 8, [&](int b, int e) {
        for (int f = b; f < e; ++f) gradient(fg, fine_h.data(), f, radius_km_, 0.0, fine_grad_e_[f], fine_grad_n_[f]);
    });

    // Distance to the sea (km) by Dijkstra over the coarse grid.
    std::vector<double> dist(n, 1e30);
    using Item = std::pair<double, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
    for (int c = 0; c < n; ++c)
        if (land_frac_[c] < 0.7f) { dist[c] = 0.0; pq.push({0.0, c}); }
    while (!pq.empty()) {
        const auto [d, c] = pq.top();
        pq.pop();
        if (d > dist[c]) continue;
        for (int e = cg.neighbor_begin(c); e < cg.neighbor_end(c); ++e) {
            const int j = cg.neighbor(e);
            const double nd = d + cg.neighbor_distance(e) * radius_km_;
            if (nd < dist[j]) { dist[j] = nd; pq.push({nd, j}); }
        }
    }

    // March along a latitude circle (east or west) until a cell passes a test.
    auto march = [&](int start, bool east, double max_km, const std::function<bool(int)> &stop) {
        int c = start;
        double travelled = 0.0;
        while (travelled < max_km) {
            int best = -1;
            float best_dir = east ? -2.0f : 2.0f;
            for (int e = cg.neighbor_begin(c); e < cg.neighbor_end(c); ++e) {
                const float d = cg.neighbor_dir_east(e);
                if (east ? d > best_dir : d < best_dir) { best_dir = d; best = e; }
            }
            if (best < 0) break;
            travelled += cg.neighbor_distance(best) * radius_km_;
            c = cg.neighbor(best);
            if (stop(c)) return travelled;
        }
        return 1e30;
    };

    // Maritime influence on land: near any coast, and farther inland when the
    // prevailing wind blows in from the sea.
    const SunState equinox = orbit.at(0.25 * orbit.year_years());
    WindModel annual = WindModel::from(orbit, equinox);
    annual.thermal_equator = 0.0;
    auto is_sea = [&](int j) { return land_frac_[j] < 0.5f; };
    for (int c = 0; c < n; ++c) {
        if (land_frac_[c] <= 0.0f) { maritime_[c] = 1.0f; continue; }
        double m = std::exp(-dist[c] / 250.0);
        if (!annual.day_night_flow) {
            double u, v, r;
            annual.at(cg.latitude(c), cg.center(c), u, v, r);
            if (std::fabs(u) > 0.5) {
                const double up = march(c, u < 0.0, 2500.0, is_sea);  // upwind is east when wind blows west
                m = std::max(m, std::exp(-up / 900.0));
            }
        }
        maritime_[c] = static_cast<float>(m);
    }

    // Ocean gyres: warm currents run poleward along a basin's western edge
    // (east coasts of continents) and cold ones equatorward along its eastern
    // edge (west coasts), with the pattern flipping in subpolar waters.
    const double rotation_strength = std::clamp(annual.cells_per_hemisphere - 1.0, 0.0, 1.0);
    for (int c = 0; c < n; ++c) {
        current_wm2_[c] = 0.0f;
        if (locked_ || !tuning_.ocean_currents || land_frac_[c] > 0.7f) continue;
        const double lat = std::fabs(cg.latitude(c)) * kRadToDeg;
        if (lat < 8.0 || lat > 72.0) continue;
        auto is_land = [&](int j) { return land_frac_[j] > 0.5f; };
        const double d_west = march(c, false, 3000.0, is_land);
        const double d_east = march(c, true, 3000.0, is_land);
        const double p_w = std::exp(-d_west / 700.0), p_e = std::exp(-d_east / 700.0);
        const double subtropical = smoothstep(8.0, 20.0, lat) * (1.0 - smoothstep(38.0, 48.0, lat));
        const double subpolar = smoothstep(42.0, 52.0, lat) * (1.0 - smoothstep(62.0, 72.0, lat));
        const double west_edge = subtropical - 0.6 * subpolar;  // land to the west: warm, then cold
        const double east_edge = -subtropical + 0.8 * subpolar; // land to the east: cold, then warm drift
        current_wm2_[c] = static_cast<float>(tuning_.current_wm2 * rotation_strength * (p_w * west_edge + p_e * east_edge));
    }
}

// --- Insolation and winds --------------------------------------------------------

void Climate::compute_insolation(double t, double dt, const Orbit &orbit) {
    const HexGrid &g = coarse();
    const int n = g.cell_count();
    std::fill(insol_.begin(), insol_.end(), 0.0f);
    const double solar_day = orbit.solar_day_years();
    const bool instantaneous = orbit.tidally_locked() || solar_day >= 2.0 * std::max(dt, 1e-9);
    if (instantaneous) {
        // Resolve the day: enough samples to follow the sun across the step.
        int k = orbit.tidally_locked() ? static_cast<int>(std::ceil(dt / (orbit.year_years() / 24.0)))
                                       : static_cast<int>(std::ceil(dt / (solar_day / 12.0)));
        k = std::clamp(k, 1, 16);
        for (int s = 0; s < k; ++s) {
            const SunState sun = orbit.at(t + (s + 0.5) * dt / k);
            const float w = static_cast<float>(sun.flux_wm2 / k);
            for (int c = 0; c < n; ++c) {
                const double cz = dot(g.center(c), sun.sun_dir_body);
                if (cz > 0.0) insol_[c] += static_cast<float>(w * cz);
            }
        }
        return;
    }
    // Daily means: sample the season across the step through a latitude table.
    const int k = std::clamp(static_cast<int>(std::ceil(dt / (orbit.year_years() / 48.0))), 1, 24);
    constexpr int kBins = 721;
    std::vector<double> table(kBins, 0.0);
    for (int s = 0; s < k; ++s) {
        const SunState sun = orbit.at(t + (s + 0.5) * dt / k);
        for (int b = 0; b < kBins; ++b) {
            const double lat = -kPi / 2 + kPi * b / (kBins - 1);
            table[b] += daily_mean_insolation(sun.flux_wm2, lat, sun.declination) / k;
        }
    }
    for (int c = 0; c < n; ++c) {
        const double x = (g.latitude(c) + kPi / 2) / kPi * (kBins - 1);
        const int b = std::clamp(static_cast<int>(x), 0, kBins - 2);
        const double f = x - b;
        insol_[c] = static_cast<float>(table[b] * (1 - f) + table[b + 1] * f);
    }
}

void Climate::ensure_annual_insolation(const Orbit &orbit) {
    const AnnualKey key{orbit.orbit_mean_flux(), orbit.semi_major_axis_au(), orbit.eccentricity(), orbit.tilt_rad(),
                        orbit.year_years(), orbit.sidereal_day_years(), orbit.tidally_locked()};
    if (key == annual_key_ && !annual_insol_.empty()) return;
    annual_key_ = key;
    const HexGrid &g = coarse();
    const int n = g.cell_count();
    const double year = orbit.year_years();
    // Sunlight at kAnnualSamples points of the year: its mean, and the
    // amplitude of its yearly cycle (first harmonic), which sets the size of
    // the seasons in the annual mode.
    std::vector<double> mean(n, 0.0), ca(n, 0.0), sa(n, 0.0);
    Vec3 dir_sum{0.0, 0.0, 0.0};
    constexpr int kBins = 721;
    std::vector<double> tm, tc, ts;
    if (!orbit.tidally_locked()) {
        tm.assign(kBins, 0.0);
        tc.assign(kBins, 0.0);
        ts.assign(kBins, 0.0);
    }
    for (int k = 0; k < kAnnualSamples; ++k) {
        const double phase = kTwoPi * (k + 0.5) / kAnnualSamples;
        const double wc = 2.0 * std::cos(phase) / kAnnualSamples, ws = 2.0 * std::sin(phase) / kAnnualSamples;
        const SunState sun = orbit.at((k + 0.5) / kAnnualSamples * year);
        dir_sum = dir_sum + sun.sun_dir_body;
        if (orbit.tidally_locked()) {
            // The star hangs in the sky: instantaneous sunlight, per cell.
            for (int c = 0; c < n; ++c) {
                const double s = instant_insolation(sun.flux_wm2, g.center(c), sun.sun_dir_body);
                mean[c] += s / kAnnualSamples;
                ca[c] += s * wc;
                sa[c] += s * ws;
            }
        } else {
            for (int b = 0; b < kBins; ++b) {
                const double lat = -kPi / 2 + kPi * b / (kBins - 1);
                const double s = daily_mean_insolation(sun.flux_wm2, lat, sun.declination);
                tm[b] += s / kAnnualSamples;
                tc[b] += s * wc;
                ts[b] += s * ws;
            }
        }
    }
    if (!orbit.tidally_locked()) {
        for (int c = 0; c < n; ++c) {
            const double x = (g.latitude(c) + kPi / 2) / kPi * (kBins - 1);
            const int b = std::clamp(static_cast<int>(x), 0, kBins - 2);
            const double f = x - b;
            mean[c] = tm[b] * (1 - f) + tm[b + 1] * f;
            ca[c] = tc[b] * (1 - f) + tc[b + 1] * f;
            sa[c] = ts[b] * (1 - f) + ts[b + 1] * f;
        }
    }
    annual_insol_.resize(n);
    annual_swing_.resize(n);
    for (int c = 0; c < n; ++c) {
        annual_insol_[c] = static_cast<float>(mean[c]);
        annual_swing_[c] = static_cast<float>(std::sqrt(ca[c] * ca[c] + sa[c] * sa[c]));
    }
    // The annual winds: no seasonal shift of the thermal equator, and for a
    // locked planet the mean direction of its star.
    annual_sun_ = orbit.at(0.0);
    annual_sun_.declination = 0.0;
    const double l = length(dir_sum);
    annual_sun_.sun_dir_body = l > 1e-9 ? dir_sum / l : Vec3{1.0, 0.0, 0.0};
}

const std::vector<float> &Climate::annual_insolation(const Orbit &orbit) {
    ensure_annual_insolation(orbit);
    return annual_insol_;
}

const std::vector<float> &Climate::annual_insolation_swing(const Orbit &orbit) {
    ensure_annual_insolation(orbit);
    return annual_swing_;
}

void Climate::compute_winds(const Orbit &orbit, const SunState &mid) {
    const HexGrid &g = coarse();
    const WindModel wm = WindModel::from(orbit, mid);
    for (int c = 0; c < g.cell_count(); ++c) {
        double u, v, r;
        wm.at(g.latitude(c), g.center(c), u, v, r);
        wind_u_[c] = static_cast<float>(u);
        wind_v_[c] = static_cast<float>(v);
        rising_[c] = static_cast<float>(r);
        // Forced vertical motion (m/s) where wind meets a slope.
        upslope_[c] = static_cast<float>((u * grad_e_[c] + v * grad_n_[c]) * 1e-3);
    }
}

// --- Energy balance --------------------------------------------------------------

// Emissivity with greenhouse: the reference atmosphere, minus the forcing from
// the atmosphere layer, minus water vapour that rises with temperature.
static double emissivity(const ClimateTuning &tu, double forcing, double t_c, bool water_vapor) {
    double e = tu.emissivity_ref - forcing / kRefOlr;
    if (water_vapor) e -= tu.water_vapor_per_k * (t_c - 15.0);
    return std::clamp(e, 0.25, 1.0);
}

double Climate::equilibrium(double absorbed, double forcing, double k, double t_bar, double m, double t_m,
                            double flux, double guess, double swing) const {
    // Solves eps(T) sigma <T^4> + k (T - Tbar) + m (T - Tm) = absorbed + flux,
    // where <T^4> = T^4 + 3 T^2 A^2 + 3 A^4 / 8 is the year's mean of T^4 when
    // T swings by amplitude A around its mean (A = 0 outside the annual mode):
    // a planet with strong seasons radiates more than a steady one.
    // forcing < 0 is the "no atmosphere" sentinel (black body, no water vapour).
    const bool bare = forcing < -1e8;
    const double a2 = swing * swing;
    double t = std::clamp(guess, -140.0, 160.0);
    for (int i = 0; i < 40; ++i) {
        const double tk = t + kZeroCelsius;
        const double eps = bare ? 1.0 : emissivity(tuning_, forcing, t, true);
        const double t4 = tk * tk * tk * tk + 3.0 * tk * tk * a2 + 0.375 * a2 * a2;
        const double olr = eps * kSigma * t4;
        const double f = olr + k * (t - t_bar) + m * (t - t_m) - absorbed - flux;
        double slope = eps * kSigma * (4.0 * tk * tk * tk + 6.0 * tk * a2) + k + m;
        if (!bare && eps > 0.25 && eps < 1.0) slope -= tuning_.water_vapor_per_k * kSigma * t4;
        slope = std::max(slope, 0.05);
        const double dt = f / slope;
        t = std::clamp(t - dt, -200.0, 250.0);
        if (std::fabs(dt) < 1e-6) break;
    }
    return t;
}

void Climate::step_temperature(double dt_years, const ClimateDrivers &drv, bool annual) {
    const HexGrid &g = coarse();
    const int n = g.cell_count();
    const double dt_s = dt_years * kSecondsPerYear;
    // Annual mode: the yearly cycle of sunlight drives a seasonal swing of
    // amplitude S1 (1 - albedo) / sqrt(lambda^2 + (C omega)^2) for a surface
    // with heat capacity C and feedback lambda, at the year's angular
    // frequency omega. Oceans swing a few kelvin, continental interiors tens.
    const double omega = kTwoPi / (drv.orbit->year_years() * kSecondsPerYear);
    const double rot_hours = drv.orbit->sidereal_day_years() * kHoursPerYear;
    // Slow spin lets air carry heat farther (weaker Coriolis turning).
    const double rot_factor = drv.orbit->tidally_locked() ? tuning_.locked_transport_factor
                                                          : std::clamp(std::pow(rot_hours / 24.0, 0.25), 0.75, 2.2);
    transport_k_ = tuning_.transport_wm2k * drv.greenhouse.heat_transport_factor * rot_factor;
    forcing_ = drv.greenhouse.forcing_wm2;
    const double t_bar = global_mean_t_;
    const double ice_rate = 1.0 - std::exp(-dt_years / kIceTimeYears);
    const double snow_rate = 1.0 - std::exp(-dt_years / kSnowTimeYears);
    const double annual_rate = 1.0 - std::exp(-dt_years / kAnnualTimeYears);

    // Restoring strength (W/m^2/K) of a surface at temperature t.
    auto feedback = [&](double t, double extra_k) {
        const double tk = t + kZeroCelsius;
        const double eps = emissivity(tuning_, forcing_, t, true);
        const double slope = 4.0 * eps * kSigma * tk * tk * tk - tuning_.water_vapor_per_k * kSigma * tk * tk * tk * tk;
        return std::max(slope, 0.3) + transport_k_ + extra_k;
    };
    auto relax = [&](double t, double teq, double capacity, double extra_k) {
        const double tau = capacity / feedback(t, extra_k);
        return teq + (t - teq) * std::exp(-dt_s / tau);
    };

    // Pass 1: surface temperatures. In annual mode, also how much each
    // surface's equilibrium moves per kelvin of the global mean that the
    // heat transport pulls it toward.
    std::vector<float> sens_o, sens_l;
    if (annual) {
        sens_o.resize(n);
        sens_l.resize(n);
    }
    for (int c = 0; c < n; ++c) {
        const double s = insol_[c];
        // Ocean surface. In annual mode the albedo is the one the last annual
        // step left: its sunlight-weighted cover, not the year-round mean.
        const double ice = tuning_.ice_albedo_feedback ? ice_ocean_[c] : 0.0;
        const double a_o = !tuning_.ice_albedo_feedback ? tuning_.albedo_ocean
                           : annual ? static_cast<double>(albedo_o_[c])
                                    : (1.0 - ice) * tuning_.albedo_ocean + ice * tuning_.albedo_sea_ice;
        albedo_o_[c] = static_cast<float>(a_o);
        const double sw_o = annual ? static_cast<double>(swing_ocean_[c]) : 0.0;
        const double teq_o = equilibrium(s * (1.0 - a_o), forcing_, transport_k_, t_bar, 0.0, 0.0, current_wm2_[c],
                                         t_ocean_[c], sw_o);
        teq_ocean_[c] = static_cast<float>(teq_o);
        t_ocean_[c] = static_cast<float>(relax(t_ocean_[c], teq_o, tuning_.heat_capacity_ocean, 0.0));

        // Land surface, exchanging heat with sea air near coasts.
        const double snow = tuning_.ice_albedo_feedback ? snow_land_[c] : 0.0;
        const double a_l = !tuning_.ice_albedo_feedback ? tuning_.albedo_land
                           : annual ? static_cast<double>(albedo_l_[c])
                                    : (1.0 - snow) * tuning_.albedo_land + snow * tuning_.albedo_snow;
        albedo_l_[c] = static_cast<float>(a_l);
        const double m = tuning_.maritime_wm2k * maritime_[c];
        const double sw_l = annual ? static_cast<double>(swing_land_[c]) : 0.0;
        const double teq_l = equilibrium(s * (1.0 - a_l), forcing_, transport_k_, t_bar, m, t_ocean_[c], 0.0,
                                         t_land_[c], sw_l);
        teq_land_[c] = static_cast<float>(teq_l);
        t_land_[c] = static_cast<float>(relax(t_land_[c], teq_l, tuning_.heat_capacity_land, m));
        if (annual) {
            const double so = transport_k_ / feedback(t_ocean_[c], 0.0);
            sens_o[c] = static_cast<float>(so);
            sens_l[c] = static_cast<float>((transport_k_ + m * so) / feedback(t_land_[c], m));
        }
    }

    // Annual mode: every surface reaches equilibrium within the step, so the
    // global mean it is pulled toward must be the one it ends with. One
    // Newton step on that mean (linear in it) replaces the tick-to-tick lag
    // that would otherwise take dozens of ticks to settle after a change.
    if (annual) {
        double mean = 0.0, sens = 0.0, area = 0.0;
        for (int c = 0; c < n; ++c) {
            const double lf = land_frac_[c], a = g.area(c);
            mean += a * (lf * t_land_[c] + (1.0 - lf) * t_ocean_[c]);
            sens += a * (lf * sens_l[c] + (1.0 - lf) * sens_o[c]);
            area += a;
        }
        mean /= area;
        sens /= area;
        if (sens < 0.95) {
            const double shift = (mean - t_bar) / (1.0 - sens);
            for (int c = 0; c < n; ++c) {
                t_ocean_[c] += static_cast<float>(sens_o[c] * shift);
                teq_ocean_[c] += static_cast<float>(sens_o[c] * shift);
                t_land_[c] += static_cast<float>(sens_l[c] * shift);
                teq_land_[c] += static_cast<float>(sens_l[c] * shift);
            }
        }
    }

    // Annual mode, local ice-albedo balance: a surface's cover and its
    // temperature must agree at the end of the step. The cover follows the
    // annual mean and the seasonal swing; the albedo follows its sunlit share
    // e, and the temperature moves with e by d = -S (albedo_cover - albedo_bare)
    // / lambda. Iterating e -> t -> e climbs monotonically to the nearest
    // stable state. Returns the temperature shift; sets the mean cover and
    // the new albedo.
    const double omega_years = omega * kSecondsPerYear;
    auto settle = [&](double t, double lambda, double capacity, double s, double s1, double a_now, double a_bare,
                      double a_cover, double t0, double width, double scale, double cover_time_years, double &cover,
                      double &albedo, double &swing_out) {
        const double cw = capacity * omega;
        const double root = std::sqrt(lambda * lambda + cw * cw);
        swing_out = s1 * (1.0 - a_now) / root;
        // How much of the cover's seasonal cycle meets the sun: the
        // temperature lags the sunlight by atan(C omega / lambda), and the
        // cover lags the temperature by atan(omega tau) for its formation
        // time tau, which also damps its cycle. Ice that lingers into spring
        // weighs more than its mean; snow gone by spring weighs less.
        const double wt = omega_years * cover_time_years;
        const double lag = std::atan2(cw, lambda) + std::atan(wt);
        const double weight =
            s > 1e-6 ? std::min(1.0, s1 / s) * std::cos(lag) / std::sqrt(1.0 + wt * wt) : 0.0;
        const double d = -s * (a_cover - a_bare) / lambda;
        const double e_old = (a_now - a_bare) / (a_cover - a_bare);
        double e = e_old, shift = 0.0;
        SeasonalCover sc{};
        for (int it = 0; it < 24; ++it) {
            shift = tuning_.ice_albedo_feedback ? d * (e - e_old) : 0.0;
            sc = seasonal_cover(t0, width, t + shift, swing_out, weight);
            const double next = scale * sc.sunlit;
            if (std::fabs(next - e) < 1e-4) {
                e = next;
                break;
            }
            e = next;
        }
        shift = tuning_.ice_albedo_feedback ? d * (e - e_old) : 0.0;
        cover = scale * sc.mean;
        albedo = tuning_.ice_albedo_feedback ? a_bare + e * (a_cover - a_bare) : a_bare;
        return shift;
    };

    // Pass 2: ice, snow and the running annual means.
    double sum = 0.0, wsum = 0.0;
    for (int c = 0; c < n; ++c) {
        const double m = tuning_.maritime_wm2k * maritime_[c];
        const double wet = std::clamp(0.25 + annual_precip_[c] / 1.2, 0.0, 1.0);
        // Sea ice and snow follow temperature with some inertia. In annual
        // mode the target is the year-round mean cover the seasons would give.
        double sw_o = 0.0, sw_l = 0.0;
        if (annual) {
            const double s = insol_[c], s1 = annual_swing_[c];
            // Ocean: sea ice.
            double ice = 0.0, a_o = 0.0;
            const double shift_o = settle(t_ocean_[c], feedback(t_ocean_[c], 0.0), tuning_.heat_capacity_ocean, s, s1,
                                          albedo_o_[c], tuning_.albedo_ocean, tuning_.albedo_sea_ice, -1.0, 8.0, 1.0,
                                          kIceTimeYears, ice, a_o, sw_o);
            t_ocean_[c] += static_cast<float>(shift_o);
            teq_ocean_[c] += static_cast<float>(shift_o);
            ice_ocean_[c] = static_cast<float>(ice);
            albedo_o_[c] = static_cast<float>(a_o);
            // Land: snow, with the sea air's change carried inland.
            const double lam_l = feedback(t_land_[c], m);
            const double carried = m * shift_o / lam_l;
            double snow = 0.0, a_l = 0.0;
            const double shift_l = carried + settle(t_land_[c] + carried, lam_l, tuning_.heat_capacity_land, s, s1,
                                                    albedo_l_[c], tuning_.albedo_land, tuning_.albedo_snow, 0.5, 6.0,
                                                    wet, kSnowTimeYears, snow, a_l, sw_l);
            t_land_[c] += static_cast<float>(shift_l);
            teq_land_[c] += static_cast<float>(shift_l);
            snow_land_[c] = static_cast<float>(snow);
            albedo_l_[c] = static_cast<float>(a_l);
        } else {
            const double ice_target = seasonal_mean_ramp(-1.0, 8.0, t_ocean_[c], 0.0);
            ice_ocean_[c] = static_cast<float>(ice_ocean_[c] + (ice_target - ice_ocean_[c]) * ice_rate);
            const double snow_target = seasonal_mean_ramp(0.5, 6.0, t_land_[c], 0.0) * wet;
            snow_land_[c] = static_cast<float>(snow_land_[c] + (snow_target - snow_land_[c]) * snow_rate);
        }
        swing_ocean_[c] = static_cast<float>(sw_o);
        swing_land_[c] = static_cast<float>(sw_l);

        annual_t_ocean_[c] += static_cast<float>((t_ocean_[c] - annual_t_ocean_[c]) * annual_rate);
        annual_t_land_[c] += static_cast<float>((t_land_[c] - annual_t_land_[c]) * annual_rate);

        const double lf = land_frac_[c];
        sum += g.area(c) * (lf * t_land_[c] + (1.0 - lf) * t_ocean_[c]);
        wsum += g.area(c);
    }
    global_mean_t_ = sum / wsum;
}

// --- Moisture and precipitation ------------------------------------------------------

void Climate::step_moisture(double dt_years, int sweeps) {
    const HexGrid &g = coarse();
    const int n = g.cell_count();
    const ClimateTuning &tu = tuning_;
    const std::vector<int> &rev = rev_;

    // Outflow rate (1/day) through each cell edge, from the cell's wind.
    std::vector<float> out_rate(g.total_neighbor_entries());
    std::vector<float> out_total(n), evap(n), rate(n), dry(n), cap(n);
    for (int c = 0; c < n; ++c) {
        double total = 0.0;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const double along = wind_u_[c] * g.neighbor_dir_east(e) + wind_v_[c] * g.neighbor_dir_north(e);
            const double r = along > 0.0 ? along * kKmPerDayPerMs * g.edge_length(e) * radius_km_ / coarse_area_km2_[c] : 0.0;
            out_rate[e] = static_cast<float>(r);
            total += r;
        }
        out_total[c] = static_cast<float>(total);

        // Evaporation (mm/day): warm open water in wind, plus a little from wet land.
        const double lf = land_frac_[c];
        const double speed = std::sqrt(wind_u_[c] * wind_u_[c] + wind_v_[c] * wind_v_[c]);
        const double wind_factor = 0.6 + 0.4 * std::min(2.0, speed / 6.0);
        const double sea = (1.0 - lf) * (1.0 - ice_ocean_[c]) * tu.evaporation_mm_day *
                           std::exp(0.04 * std::clamp(t_ocean_[c] - 15.0, -40.0, 25.0)) * wind_factor;
        const double ground = lf * (1.0 - snow_land_[c]) * 0.25 * precip_[c];
        evap[c] = static_cast<float>(std::max(0.0, sea + ground));

        // Rain rate (1/day): a base rate, more where air rises, less where it
        // sinks, more where wind is forced up a slope, less on lee slopes.
        const double r0 = tu.rain_rate_per_day;
        const double rise = rising_[c] > 0.0f ? tu.rising_air_gain * rising_[c] : -tu.sinking_air_cut * -rising_[c];
        const double up = upslope_[c];
        dry[c] = static_cast<float>(std::exp(-tu.downslope_cut * std::max(0.0, -up) * 10.0));
        rate[c] = static_cast<float>(r0 * std::max(0.1, 1.0 + rise) * dry[c] + tu.uplift_per_ms * std::max(0.0, up));
        // Air lifted over high ground cools and holds less water.
        const double t_air = lf * t_land_[c] + (1.0 - lf) * t_ocean_[c] -
                             tu.lapse_rate_k_per_km * 1e-3 * surface_height_m_[c];
        cap[c] = static_cast<float>(saturation_mm(t_air));
    }

    // Steady state of carried moisture by Gauss-Seidel sweeps (warm-started
    // from the previous step). Fixed sweep order keeps it deterministic.
    for (int it = 0; it < sweeps; ++it) {
        for (int c = 0; c < n; ++c) {
            double in = 0.0, mixed = 0.0;
            for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
                const int j = g.neighbor(e);
                in += moisture_[j] * out_rate[rev[e]] * coarse_area_km2_[j] / coarse_area_km2_[c];
                mixed += moisture_[j];
            }
            // Eddies also mix moisture with every neighbor, which keeps
            // convergence lines from piling water into single cells.
            const double mix = tu.eddy_mixing_per_day;
            const int count = g.neighbor_count(c);
            const double supply = evap[c] + in + mix * mixed;
            const double loss = rate[c] + out_total[c] + mix * count;
            double w = supply / std::max(loss, 1e-6);
            if (w > cap[c]) w = (supply + cap[c]) / (loss + 1.0);  // cold air rains the excess out
            moisture_[c] = static_cast<float>(w);
        }
    }

    const double annual_rate = 1.0 - std::exp(-dt_years / kAnnualTimeYears);
    for (int c = 0; c < n; ++c) {
        const double w = moisture_[c];
        const double r0 = tu.rain_rate_per_day;
        const double rise = rising_[c] > 0.0f ? tu.rising_air_gain * rising_[c] : -tu.sinking_air_cut * -rising_[c];
        const double banded = r0 * std::max(0.1, 1.0 + rise);
        rain_base_[c] = static_cast<float>(w * r0);
        rain_rising_[c] = static_cast<float>(w * (banded - r0));
        // Lee-side drying counts against the mountain term, so uplift is the net terrain effect.
        rain_uplift_[c] = static_cast<float>(w * (banded * (dry[c] - 1.0) + tu.uplift_per_ms * std::max(0.0f, upslope_[c])));
        rain_cold_[c] = static_cast<float>(std::max(0.0, w - cap[c]));
        precip_[c] = rain_base_[c] + rain_rising_[c] + rain_uplift_[c] + rain_cold_[c];
        annual_precip_[c] += static_cast<float>((precip_[c] - annual_precip_[c]) * annual_rate);
    }
}

// --- Stepping ------------------------------------------------------------------------

void Climate::step(double t, double dt, const ClimateDrivers &drivers, bool annual) {
    SOCIETAS_CHECK(drivers.orbit != nullptr, "climate step needs an orbit");
    annual_ = annual;
    if (annual) {
        // A whole year per step or more: the cached annual-mean sunlight
        // replaces per-tick orbit sampling, and the winds take their
        // annual-mean pattern.
        ensure_annual_insolation(*drivers.orbit);
        insol_ = annual_insol_;
        compute_winds(*drivers.orbit, annual_sun_);
    } else {
        compute_insolation(t, dt, *drivers.orbit);
        compute_winds(*drivers.orbit, drivers.orbit->at(t + 0.5 * dt));
    }
    step_temperature(dt, drivers, annual);
    step_moisture(dt, tuning_.moisture_sweeps);
}

void Climate::spin_up(double start_time, double years, const ClimateDrivers &drivers) {
    std::fill(t_ocean_.begin(), t_ocean_.end(), 15.0f);
    std::fill(t_land_.begin(), t_land_.end(), 15.0f);
    std::fill(ice_ocean_.begin(), ice_ocean_.end(), 0.0f);
    std::fill(snow_land_.begin(), snow_land_.end(), 0.0f);
    std::fill(moisture_.begin(), moisture_.end(), 10.0f);
    std::fill(precip_.begin(), precip_.end(), 1.0f);
    std::fill(annual_precip_.begin(), annual_precip_.end(), 1.0f);
    global_mean_t_ = 15.0;
    const double year = drivers.orbit->year_years();
    // Steps of a twenty-fourth of a year (or shorter for very long years, so
    // every season is resolved), with extra moisture sweeps to converge.
    const int steps_per_year = 24;
    const int total = std::clamp(static_cast<int>(std::ceil(years / year * steps_per_year)), 96, 240);
    const double dt = years / total;
    for (int i = 0; i < total; ++i) {
        const double t = start_time - years + i * dt;
        compute_insolation(t, dt, *drivers.orbit);
        compute_winds(*drivers.orbit, drivers.orbit->at(t + 0.5 * dt));
        step_temperature(dt, drivers, false);
        step_moisture(dt, i < 6 ? 60 : 2 * tuning_.moisture_sweeps);
    }
    // The running annual means start from the spun-up values.
    annual_t_ocean_ = t_ocean_;
    annual_t_land_ = t_land_;
    // Average precipitation over a final year for the annual mean.
    std::vector<double> acc(precip_.size(), 0.0);
    std::vector<double> acc_to(precip_.size(), 0.0), acc_tl(precip_.size(), 0.0);
    const int final_steps = steps_per_year;
    const double fdt = year / final_steps;
    for (int i = 0; i < final_steps; ++i) {
        const double t = start_time - year + i * fdt;
        compute_insolation(t, fdt, *drivers.orbit);
        compute_winds(*drivers.orbit, drivers.orbit->at(t + 0.5 * fdt));
        step_temperature(fdt, drivers, false);
        step_moisture(fdt, 2 * tuning_.moisture_sweeps);
        for (size_t c = 0; c < acc.size(); ++c) {
            acc[c] += precip_[c] / final_steps;
            acc_to[c] += t_ocean_[c] / final_steps;
            acc_tl[c] += t_land_[c] / final_steps;
        }
    }
    for (size_t c = 0; c < acc.size(); ++c) {
        annual_precip_[c] = static_cast<float>(acc[c]);
        annual_t_ocean_[c] = static_cast<float>(acc_to[c]);
        annual_t_land_[c] = static_cast<float>(acc_tl[c]);
    }
}

// --- Downscaling and explanations -------------------------------------------------

namespace {
struct FineValues {
    bool land;
    double t, ta, p, pa, ice, u, v;
    double oro;  // orographic factor applied to precipitation
};
}  // namespace

void Climate::downscale(const std::vector<float> &elev, double ocean_level, FineClimate &out, int threads) const {
    const HexGrid &fg = fine();
    const int nf = fg.cell_count();
    out.temperature_c.resize(nf);
    out.precipitation_mm_yr.resize(nf);
    out.annual_temperature_c.resize(nf);
    out.annual_precipitation_mm.resize(nf);
    out.ice.resize(nf);
    out.wind_east.resize(nf);
    out.wind_north.resize(nf);
    out.biome.resize(nf);
    const double lapse = tuning_.lapse_rate_k_per_km * 1e-3;
    parallel_for(nf, threads, [&](int b, int e) {
        for (int f = b; f < e; ++f) {
            const double h = elev[f] - ocean_level;
            const bool land = h > 0.0;
            double t = 0, ta = 0, p = 0, pa = 0, ice = 0, u = 0, v = 0, up_c = 0, sw = 0;
            for (int k = 0; k < 3; ++k) {
                const int c = mapping_.interp_cell(f, k);
                const double w = mapping_.interp_weight(f, k);
                t += w * (land ? t_land_[c] : t_ocean_[c]);
                ta += w * (land ? annual_t_land_[c] : annual_t_ocean_[c]);
                p += w * precip_[c];
                pa += w * annual_precip_[c];
                ice += w * ice_ocean_[c];
                u += w * wind_u_[c];
                v += w * wind_v_[c];
                up_c += w * upslope_[c];
                sw += w * swing_land_[c];
            }
            double oro = 1.0;
            if (land) {
                t -= lapse * h;
                ta -= lapse * h;
                const double up_f = (u * fine_grad_e_[f] + v * fine_grad_n_[f]) * 1e-3;
                oro = std::clamp(1.0 + 6.0 * (up_f - up_c), 0.35, 2.5);
                const double wet = std::clamp(0.25 + pa / 1.2, 0.0, 1.0);
                ice = seasonal_mean_ramp(0.5, 6.0, t, sw) * wet;
                if (ta < -10.0) ice = 1.0;
            }
            p *= oro * kDaysPerYear;
            pa *= oro * kDaysPerYear;
            out.temperature_c[f] = static_cast<float>(t);
            out.annual_temperature_c[f] = static_cast<float>(ta);
            out.precipitation_mm_yr[f] = static_cast<float>(p);
            out.annual_precipitation_mm[f] = static_cast<float>(pa);
            out.ice[f] = static_cast<float>(ice);
            out.wind_east[f] = static_cast<float>(u);
            out.wind_north[f] = static_cast<float>(v);
            out.biome[f] = static_cast<uint8_t>(classify_biome(land, ta, pa, land ? (ta < -10.0 ? 1.0 : 0.0) : ice));
        }
    });
}

Explanation Climate::explain(int f, const std::vector<float> &elev, double ocean_level) const {
    Explanation x;
    const HexGrid &fg = fine();
    if (f < 0 || f >= fg.cell_count()) return x;
    x.cell = f;
    x.elevation_m = elev[f];
    const double h = elev[f] - ocean_level;
    x.land = h > 0.0;
    const double lapse = tuning_.lapse_rate_k_per_km * 1e-3;

    // Temperature: sequential attribution at each coarse cell, then the same
    // linear interpolation the downscale uses, so the parts sum exactly.
    const char *names[] = {"Sunlight", "Reflection (albedo, ice, snow)", "Atmosphere (reference greenhouse)",
                           "Carbon dioxide and air pressure", "Water vapour (vs. air at 15 C)", "Heat carried by winds",
                           x.land ? "Sea air (maritime)" : "Ocean currents", "Heat storage (seasonal lag)"};
    double parts[8] = {0};
    double t_total = 0.0;
    double u = 0, v = 0, up_c = 0, pa = 0;
    double rain[4] = {0};
    double moisture = 0.0, cap_sum = 0.0;
    for (int k = 0; k < 3; ++k) {
        const int c = mapping_.interp_cell(f, k);
        const double w = mapping_.interp_weight(f, k);
        const double s = insol_[c];
        const double alpha = x.land ? albedo_l_[c] : albedo_o_[c];
        const double t_now = x.land ? t_land_[c] : t_ocean_[c];
        const double guess = t_now;
        const double bare = -1e9;
        // Each stage adds one rule to the one before.
        const double t1 = equilibrium(s, bare, 0, 0, 0, 0, 0, guess);
        const double t2 = equilibrium(s * (1 - alpha), bare, 0, 0, 0, 0, 0, guess);
        // Reference greenhouse, without the forcing or water vapour feedback.
        auto eq_eps = [&](double eps) {
            double t = guess;
            for (int i = 0; i < 60; ++i) {
                const double tk = t + kZeroCelsius;
                const double fval = eps * kSigma * tk * tk * tk * tk - s * (1 - alpha);
                const double slope = std::max(4 * eps * kSigma * tk * tk * tk, 0.05);
                const double d = fval / slope;
                t = std::clamp(t - d, -200.0, 250.0);
                if (std::fabs(d) < 1e-7) break;
            }
            return t;
        };
        const double t3 = eq_eps(tuning_.emissivity_ref);
        const double t4 = eq_eps(std::clamp(tuning_.emissivity_ref - forcing_ / kRefOlr, 0.25, 1.0));
        const double t5 = equilibrium(s * (1 - alpha), forcing_, 0, 0, 0, 0, 0, guess);
        // Transport uses the global mean the step used; it is close to the current one.
        const double t6 = equilibrium(s * (1 - alpha), forcing_, transport_k_, global_mean_t_, 0, 0, 0, guess);
        const double teq = x.land ? teq_land_[c] : teq_ocean_[c];
        const double stage[8] = {t1, t2 - t1, t3 - t2, t4 - t3, t5 - t4, t6 - t5, teq - t6, t_now - teq};
        for (int i = 0; i < 8; ++i) parts[i] += w * stage[i];
        t_total += w * t_now;
        u += w * wind_u_[c];
        v += w * wind_v_[c];
        up_c += w * upslope_[c];
        pa += w * annual_precip_[c];
        rain[0] += w * rain_base_[c];
        rain[1] += w * rain_rising_[c];
        rain[2] += w * rain_uplift_[c];
        rain[3] += w * rain_cold_[c];
        moisture += w * moisture_[c];
        const double lf = land_frac_[c];
        cap_sum += w * saturation_mm(lf * t_land_[c] + (1 - lf) * t_ocean_[c] -
                                     tuning_.lapse_rate_k_per_km * 1e-3 * surface_height_m_[c]);
    }
    for (int i = 0; i < 8; ++i) x.temperature.push_back({names[i], parts[i]});
    double t = t_total;
    if (x.land) {
        x.temperature.push_back({"Elevation (thinner, colder air)", -lapse * h});
        t -= lapse * h;
    }
    // Make the sum exact against rounding in the stages.
    double sum = 0.0;
    for (const auto &c : x.temperature) sum += c.value;
    x.temperature.back().value += t - sum;
    x.temperature_c = t;

    double oro = 1.0;
    if (x.land) {
        const double up_f = (u * fine_grad_e_[f] + v * fine_grad_n_[f]) * 1e-3;
        oro = std::clamp(1.0 + 6.0 * (up_f - up_c), 0.35, 2.5);
    }
    const double scale = kDaysPerYear;
    x.precipitation.push_back({"Moist air raining out", rain[0] * scale});
    x.precipitation.push_back({"Rising or sinking air (latitude bands)", rain[1] * scale});
    x.precipitation.push_back({"Mountains (uplift, lee-side drying)", rain[2] * scale});
    x.precipitation.push_back({"Cold air (condensation)", rain[3] * scale});
    const double coarse_p = (rain[0] + rain[1] + rain[2] + rain[3]) * scale;
    x.precipitation.push_back({"Local slopes", coarse_p * (oro - 1.0)});
    x.precipitation_mm_yr = coarse_p * oro;
    x.moisture_mm = moisture;
    x.moisture_vs_ocean = cap_sum > 0 ? moisture / cap_sum : 0.0;
    x.annual_precipitation_mm = pa * oro * scale;
    x.wind_east_ms = u;
    x.wind_north_ms = v;

    // Annual temperature, ice and biome follow the downscale rules for this cell.
    double ta = 0, ice = 0, sw = 0;
    for (int k = 0; k < 3; ++k) {
        const int c = mapping_.interp_cell(f, k);
        const double w = mapping_.interp_weight(f, k);
        ta += w * (x.land ? annual_t_land_[c] : annual_t_ocean_[c]);
        ice += w * ice_ocean_[c];
        sw += w * swing_land_[c];
    }
    if (x.land) {
        ta -= lapse * h;
        const double wet = std::clamp(0.25 + pa / 1.2, 0.0, 1.0);
        ice = seasonal_mean_ramp(0.5, 6.0, t, sw) * wet;
        if (ta < -10.0) ice = 1.0;
    }
    x.annual_temperature_c = ta;
    x.ice_fraction = ice;
    x.biome = classify_biome(x.land, ta, x.annual_precipitation_mm, x.land ? (ta < -10.0 ? 1.0 : 0.0) : ice);
    return x;
}

// --- Summaries and persistence -------------------------------------------------

double Climate::ocean_area_share() const {
    const HexGrid &g = coarse();
    double sea = 0.0;
    for (int c = 0; c < g.cell_count(); ++c) sea += g.area(c) * (1.0 - land_frac_[c]);
    return sea / (4.0 * kPi);
}

double Climate::liquid_ocean_share() const {
    const HexGrid &g = coarse();
    double sea = 0.0, liquid = 0.0;
    for (int c = 0; c < g.cell_count(); ++c) {
        const double a = g.area(c) * (1.0 - land_frac_[c]);
        sea += a;
        if (annual_t_ocean_[c] > -1.8f) liquid += a;
    }
    return sea > 0.0 ? liquid / sea : 0.0;
}

#define SOCIETAS_CLIMATE_STATE(X)                                                                          \
    X(t_ocean_) X(t_land_) X(ice_ocean_) X(snow_land_) X(moisture_) X(precip_) X(rain_base_) X(rain_rising_) \
    X(rain_uplift_) X(rain_cold_) X(annual_t_ocean_) X(annual_t_land_) X(annual_precip_) X(albedo_o_)      \
    X(albedo_l_) X(teq_ocean_) X(teq_land_) X(insol_) X(wind_u_) X(wind_v_) X(rising_) X(upslope_)

double Climate::global_annual_mean_temperature() const {
    const HexGrid &g = coarse();
    double sum = 0.0, wsum = 0.0;
    for (int c = 0; c < g.cell_count(); ++c) {
        const double lf = land_frac_[c];
        sum += g.area(c) * (lf * annual_t_land_[c] + (1.0 - lf) * annual_t_ocean_[c]);
        wsum += g.area(c);
    }
    return wsum > 0.0 ? sum / wsum : 0.0;
}

// Fields added in save version 2: the seasonal swing of the annual mode.
#define SOCIETAS_CLIMATE_STATE_V2(X) X(swing_ocean_) X(swing_land_)

void Climate::hash(uint64_t &h) const {
#define X(a) fnv1a(h, a.data(), a.size() * sizeof(float));
    SOCIETAS_CLIMATE_STATE(X)
    SOCIETAS_CLIMATE_STATE_V2(X)
#undef X
    fnv1a(h, &global_mean_t_, sizeof(global_mean_t_));
    fnv1a(h, &transport_k_, sizeof(transport_k_));
    fnv1a(h, &forcing_, sizeof(forcing_));
}

void Climate::save(ByteWriter &w) const {
    w.put<int32_t>(coarse().level());
#define X(a) w.put_array(a);
    SOCIETAS_CLIMATE_STATE(X)
#undef X
    w.put(global_mean_t_);
    w.put(transport_k_);
    w.put(forcing_);
#define X(a) w.put_array(a);
    SOCIETAS_CLIMATE_STATE_V2(X)
#undef X
}

bool Climate::load(ByteReader &r, uint32_t save_version) {
    int32_t level = -1;
    if (!r.get(level) || level != coarse().level()) return false;
    const size_t n = static_cast<size_t>(coarse().cell_count());
#define X(a)                                                     \
    {                                                            \
        std::vector<float> tmp;                                  \
        if (!r.get_array(tmp, n) || tmp.size() != n) return false; \
        a = std::move(tmp);                                      \
    }
    SOCIETAS_CLIMATE_STATE(X)
    r.get(global_mean_t_);
    r.get(transport_k_);
    r.get(forcing_);
    if (save_version >= 2) {
        SOCIETAS_CLIMATE_STATE_V2(X)
    } else {
        swing_ocean_.assign(n, 0.0f);
        swing_land_.assign(n, 0.0f);
    }
#undef X
    return r.ok() && std::isfinite(global_mean_t_) && std::isfinite(transport_k_) && std::isfinite(forcing_);
}

}  // namespace societas
