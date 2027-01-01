#include "societas/climate/climate.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <queue>
#include <thread>

#include "societas/util/check.h"
#include "societas/util/half.h"
#include "societas/util/parallel.h"
#include "societas/util/thread_scratch.h"

namespace societas {

using namespace constants;

namespace {

uint64_t next_shown_serial() {
    static std::atomic<uint64_t> serial{0};
    return ++serial;
}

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

// How much faster carried moisture rains out where air rises (the tropical
// rain belt, the polar front) and slower where it sinks (the subtropics), for
// vertical motion r from -1 (sinking) to +1 (rising).
double rain_factor(const ClimateTuning &tu, double r) {
    const double rise = r > 0.0 ? tu.rising_air_gain * r : -tu.sinking_air_cut * -r;
    return std::max(0.1, 1.0 + rise);
}

// Air temperature at which moisture saturates, as a cap on carried water (mm).
double saturation_mm(double t_c) { return 24.0 * std::exp(0.065 * std::clamp(t_c - 15.0, -60.0, 35.0)); }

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
    if (a - b >= 1.0) return 1.0;
    if (a + b <= 0.0) return 0.0;
    if (b < 1e-9) return std::clamp(a, 0.0, 1.0);
    // clamp(y, 0, 1) = max(y, 0) - max(y - 1, 0), with y = a - b cos(phase).
    return std::clamp(b * (mean_hinge(a / b) - mean_hinge((a - 1.0) / b)), 0.0, 1.0);
}

SeasonalCover seasonal_cover(double t0, double width, double mean, double amplitude, double sun_weight) {
    const double a = (t0 - mean) / width;
    const double b = std::fabs(amplitude) / width;
    if (a - b >= 1.0) return {1.0, 1.0};
    if (a + b <= 0.0) return {0.0, 0.0};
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

// --- Steam ---------------------------------------------------------------------

double steam_from_sea(double sea_c) {
    // Saturation vapour pressure relative to a 32 C sea, just above today's
    // warmest (about 31 C): about 7% more per kelvin. Mist starts above it
    // and is full near 52 C.
    if (!(sea_c > 32.0)) return 0.0;
    const double ratio = std::exp(0.0637 * (std::min(sea_c, 120.0) - 32.0));
    return std::clamp((ratio - 1.0) / 2.6, 0.0, 1.0);
}

// --- Biomes ------------------------------------------------------------------

const char *biome_name(int biome) {
    static const char *names[kBiomeCount] = {
        "Ocean", "Sea ice", "Ice sheet", "Tundra", "Boreal forest", "Cold desert", "Temperate desert",
        "Grassland", "Temperate forest", "Temperate rainforest", "Hot desert", "Shrubland", "Savanna",
        "Tropical seasonal forest", "Tropical rainforest"};
    return biome >= 0 && biome < kBiomeCount ? names[biome] : "Unknown";
}

bool forest_biome(int biome) {
    return biome == kBiomeBorealForest || biome == kBiomeTemperateForest || biome == kBiomeTemperateRainforest ||
           biome == kBiomeSeasonalForest || biome == kBiomeTropicalRainforest;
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
    for (auto *v : {&land_frac_, &surface_height_m_, &grad_e_, &grad_n_, &maritime_, &current_wm2_, &current_u_, &current_v_, &insol_,
                    &wind_u_, &wind_v_, &rising_, &upslope_, &ice_ocean_, &snow_land_, &precip_, &rain_base_,
                    &rain_rising_, &rain_uplift_, &rain_cold_, &annual_precip_, &albedo_o_, &albedo_l_,
                    &swing_ocean_, &swing_land_})
        zeros(*v);
    for (auto *v : {&t_ocean_, &t_land_, &annual_t_ocean_, &annual_t_land_, &teq_ocean_, &teq_land_}) zeros(*v, 15.0f);
    zeros(moisture_, 10.0f);
    coarse_area_km2_.assign(n, 0.0);
    rev_ = reverse_entries(coarse());
    const HexGrid &cg = coarse();
    east_nb_.assign(n, -1);
    west_nb_.assign(n, -1);
    east_dist_.assign(n, 0.0);
    west_dist_.assign(n, 0.0);
    nb6_.assign(6 * static_cast<size_t>(n), -1);
    deg_.assign(n, 0);
    for (int c = 0; c < n; ++c) {
        const int eb = cg.neighbor_begin(c), ee = cg.neighbor_end(c);
        const int cnt = ee - eb;
        SOCIETAS_CHECK(cnt >= 0 && cnt <= 6, "coarse hex degree out of range");
        deg_[c] = static_cast<uint8_t>(cnt);
        int best_e = -1, best_w = -1;
        float best_ed = -2.0f, best_wd = 2.0f;
        for (int e = eb; e < ee; ++e) {
            nb6_[6 * static_cast<size_t>(c) + (e - eb)] = cg.neighbor(e);
            const float d = cg.neighbor_dir_east(e);
            if (d > best_ed) { best_ed = d; best_e = e; }
            if (d < best_wd) { best_wd = d; best_w = e; }
        }
        if (best_e >= 0) {
            east_nb_[c] = cg.neighbor(best_e);
            east_dist_[c] = cg.neighbor_distance(best_e);
        }
        if (best_w >= 0) {
            west_nb_[c] = cg.neighbor(best_w);
            west_dist_[c] = cg.neighbor_distance(best_w);
        }
    }
    // Deterministic greedy coloring of the coarse grid so no two neighbors share
    // a color, allowing lock-free parallel Gauss-Seidel sweeps per color.
    std::vector<int> color(n, -1);
    int num_colors = 0;
    for (int c = 0; c < n; ++c) {
        uint64_t used = 0;
        const int d = deg_[c];
        const int *nb = nb6_.data() + 6 * static_cast<size_t>(c);
        for (int k = 0; k < d; ++k) {
            const int j = nb[k];
            if (j >= 0 && color[j] >= 0 && color[j] < 64) used |= (1ull << color[j]);
        }
        int col = 0;
        while (col < 64 && (used & (1ull << col))) ++col;
        SOCIETAS_CHECK(col < 64, "coarse grid coloring exceeded 64 colors");
        color[c] = col;
        num_colors = std::max(num_colors, col + 1);
    }
    ms_color_off_.assign(static_cast<size_t>(num_colors) + 1, 0);
    for (int c = 0; c < n; ++c) ++ms_color_off_[static_cast<size_t>(color[c]) + 1];
    for (int col = 0; col < num_colors; ++col)
        ms_color_off_[static_cast<size_t>(col) + 1] += ms_color_off_[static_cast<size_t>(col)];
    std::vector<int> cursor = ms_color_off_;
    ms_color_order_.resize(static_cast<size_t>(n));
    for (int c = 0; c < n; ++c)
        ms_color_order_[static_cast<size_t>(cursor[static_cast<size_t>(color[c])]++)] = c;
}

// --- Terrain-derived inputs -------------------------------------------------

void Climate::update_terrain(const std::vector<float> &elev, const PlanetParams &params, const Orbit &orbit, bool circulate) {
    const HexGrid &cg = coarse();
    const HexGrid &fg = fine();
    SOCIETAS_CHECK(static_cast<int>(elev.size()) == fg.cell_count(), "elevation size mismatch");
    shown_serial_ = next_shown_serial();
    annual_serial_ = shown_serial_;
    radius_km_ = params.radius_km;
    locked_ = params.tidally_locked;
    // The year's mean winds, for the annual rain's slopes (cached on the orbit).
    if (!params.tidally_locked) ensure_annual_insolation(orbit);
    const double ocean = params.ocean_level_m;
    const int n = cg.cell_count();
    const double r2 = radius_km_ * radius_km_;

    // Land share and mean surface height (sea surface over water).
    parallel_for(n, parallel_threads(), [&](int b, int e) {
        for (int c = b; c < e; ++c) {
            coarse_area_km2_[c] = cg.area(c) * r2;
            double total = 0.0, land = 0.0, height = 0.0;
            for (int ei = mapping_.child_begin(c); ei < mapping_.child_end(c); ++ei) {
                const int f = mapping_.child(ei);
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
    }, 256);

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
    parallel_for(n, parallel_threads(), [&](int b, int e) {
        for (int c = b; c < e; ++c) gradient(cg, surface_height_m_.data(), c, radius_km_, 0.0, grad_e_[c], grad_n_[c]);
    }, 256);
    fine_grad_e_.resize(fg.cell_count());
    fine_grad_n_.resize(fg.cell_count());
    std::vector<float> fine_h(fg.cell_count());
    parallel_for(fg.cell_count(), parallel_threads(), [&](int b, int e) {
        for (int f = b; f < e; ++f) fine_h[f] = static_cast<float>(std::max(0.0, elev[f] - ocean));
    }, 1024);
    parallel_for(fg.cell_count(), parallel_threads(), [&](int b, int e) {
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
    const int *enb = east_nb_.data();
    const int *wnb = west_nb_.data();
    const double *edist = east_dist_.data();
    const double *wdist = west_dist_.data();
    const double r_km = radius_km_;
    auto march = [&](int start, bool east, double max_km, auto &&stop) -> double {
        int c = start;
        double travelled = 0.0;
        const int *next_arr = east ? enb : wnb;
        const double *dist_arr = east ? edist : wdist;
        while (travelled < max_km) {
            const int nxt = next_arr[c];
            if (nxt < 0) break;
            travelled += dist_arr[c] * r_km;
            c = nxt;
            if (stop(c)) return travelled;
        }
        return 1e30;
    };

    // Maritime influence on land: near any coast, and farther inland when the
    // prevailing wind blows in from the sea.
    const SunState equinox = orbit.at(0.25 * orbit.year_years());
    WindModel annual = WindModel::from(orbit, equinox);
    annual.thermal_equator = 0.0;
    parallel_for(n, parallel_threads(), [&](int b, int e) {
        auto is_sea = [&](int j) { return land_frac_[j] < 0.5f; };
        for (int c = b; c < e; ++c) {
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
    }, 256);

    if (circulation_ == kFlowing) {
        if (circulation_loaded_) {
            circulation_loaded_ = false;
            refresh_year_winds();
            update_ocean(elev, params, orbit, false);
        } else if (circulate || static_cast<int>(bend_ee_.size()) != n) {
            update_wind_shape(orbit);
            refresh_year_winds();
            update_ocean(elev, params, orbit);
            circulation_stale_ = false;
        } else {
            refresh_year_winds();
            circulation_stale_ = true;
        }
        return;
    }
    circulation_stale_ = false;
    ocean_flow_ = {};
    year_wind_u_.clear();
    year_wind_v_.clear();

    // Ocean gyres (circulation 0): warm currents run poleward along a basin's western edge
    // (east coasts of continents) and cold ones equatorward along its eastern
    // edge (west coasts), with the pattern flipping in subpolar waters.
    const double rotation_strength = std::clamp(annual.cells_per_hemisphere - 1.0, 0.0, 1.0);
    parallel_for(n, parallel_threads(), [&](int b, int e) {
        auto is_land = [&](int j) { return land_frac_[j] > 0.5f; };
        for (int c = b; c < e; ++c) {
            current_wm2_[c] = 0.0f;
            if (locked_ || !tuning_.ocean_currents || land_frac_[c] > 0.7f) continue;
            const double lat = std::fabs(cg.latitude(c)) * kRadToDeg;
            if (lat < 8.0 || lat > 72.0) continue;
            const double d_west = march(c, false, 3000.0, is_land);
            const double d_east = march(c, true, 3000.0, is_land);
            const double p_w = std::exp(-d_west / 700.0), p_e = std::exp(-d_east / 700.0);
            const double subtropical = smoothstep(8.0, 20.0, lat) * (1.0 - smoothstep(38.0, 48.0, lat));
            const double subpolar = smoothstep(42.0, 52.0, lat) * (1.0 - smoothstep(62.0, 72.0, lat));
            const double west_edge = subtropical - 0.6 * subpolar;  // land to the west: warm, then cold
            const double east_edge = -subtropical + 0.8 * subpolar; // land to the east: cold, then warm drift
            current_wm2_[c] = static_cast<float>(tuning_.current_wm2 * rotation_strength * (p_w * west_edge + p_e * east_edge));
        }
    }, 256);

    // Surface currents, for the view: the year's mean wind drags the sea at
    // a few percent of its speed, turned by the spin (Ekman: to the right in
    // the north, to the left in the south), and the boundary currents above
    // run poleward where they carry warm water and equatorward where cold.
    // Flow into a coast turns along it. None on a locked planet, as above.
    constexpr double kDriftShare = 0.025;    // of the wind speed (real: about 3%)
    constexpr double kEkmanTurn = 0.52;      // radians (real surface value: 45 degrees)
    constexpr double kBoundaryMs = 0.9;      // a full-strength boundary current (the Gulf Stream: 1 to 2 m/s)
    const double ca = std::cos(kEkmanTurn), sa_base = std::sin(kEkmanTurn);
    parallel_for(n, parallel_threads(), [&](int b, int e) {
        for (int c = b; c < e; ++c) {
            current_u_[c] = current_v_[c] = 0.0f;
            if (locked_ || !tuning_.ocean_currents || land_frac_[c] > 0.7f) continue;
            const double lat = cg.latitude(c);
            const double hemi = lat >= 0.0 ? 1.0 : -1.0;
            double u = 0.0, v = 0.0, r = 0.0;
            annual.at(lat, cg.center(c), u, v, r);
            const double sa = sa_base * hemi;
            double cu = kDriftShare * rotation_strength * (u * ca + v * sa);
            double cv = kDriftShare * rotation_strength * (-u * sa + v * ca);
            if (tuning_.current_wm2 > 0.0) cv += hemi * kBoundaryMs * current_wm2_[c] / tuning_.current_wm2;
            double nx = 0.0, ny = 0.0;  // toward the land around this cell
            for (int ei = cg.neighbor_begin(c); ei < cg.neighbor_end(c); ++ei) {
                const double dl = land_frac_[cg.neighbor(ei)] - land_frac_[c];
                nx += dl * cg.neighbor_dir_east(ei);
                ny += dl * cg.neighbor_dir_north(ei);
            }
            const double nl = std::hypot(nx, ny);
            if (nl > 1e-3) {
                nx /= nl;
                ny /= nl;
                const double into = cu * nx + cv * ny;
                if (into > 0.0) {
                    cu -= into * nx;
                    cv -= into * ny;
                }
            }
            current_u_[c] = static_cast<float>(cu);
            current_v_[c] = static_cast<float>(cv);
        }
    }, 256);
}

// --- Circulation 1: winds shaped by the ground, and the sea they drive ----------------

// High ground stands in the lowest few kilometres of the air, where the
// surface wind blows, so the wind parts and goes round it, faster at the ends
// of a range and slack behind it. The air's layer is thinner over high ground
// (D below), and the wind that keeps the bands' own flow of air is the bands'
// wind plus the gradient of a potential solving div(D grad x) = -div((D-1) U).
// Solved once for an east wind and once for a north wind; every season's wind
// is a sum of the two. Then the breeze: land warms faster than the sea, so a
// summer continent draws air in, turned by the spin, and a winter one sheds it.
void Climate::update_wind_shape(const Orbit &orbit) {
    const HexGrid &g = coarse();
    const int n = g.cell_count();
    const double radius_m = radius_km_ * 1000.0;
    bend_ee_.assign(n, 1.0f);
    bend_en_.assign(n, 0.0f);
    bend_ne_.assign(n, 0.0f);
    bend_nn_.assign(n, 1.0f);
    breeze_e_.assign(n, 0.0f);
    breeze_n_.assign(n, 0.0f);
    std::vector<float> layer(n);
    bool high = false;
    for (int c = 0; c < n; ++c) {
        layer[c] = static_cast<float>(1.0 - 0.75 * smoothstep(800.0, 4200.0, surface_height_m_[c]));
        high = high || layer[c] < 0.97f;
    }
    if (high) {
        SparseMatrix a;
        a.rows = n;
        a.offsets.assign(n + 1, 0);
        std::vector<int32_t> cells(n);
        for (int c = 0; c < n; ++c) {
            cells[c] = c;
            a.offsets[c + 1] = a.offsets[c] + g.neighbor_count(c) + 1;
        }
        a.cols.resize(a.offsets[n]);
        a.vals.assign(a.offsets[n], 0.0);
        std::vector<double> be(n, 0.0), bn(n, 0.0);
        parallel_for(n, parallel_threads(), [&](int b, int e) {
            for (int c = b; c < e; ++c) {
                const int nb = g.neighbor_begin(c), cnt = g.neighbor_count(c), row = a.offsets[c];
                a.cols[row] = c;
                for (int k = 0; k < cnt; ++k) a.cols[row + 1 + k] = g.neighbor(nb + k);
                for (int k = 0; k < cnt; ++k) {
                    const int k1 = (k + 1) % cnt;
                    const int p = g.neighbor(nb + k), q = g.neighbor(nb + k1);
                    const Vec3 &pc = g.center(c), &pp = g.center(p), &pq = g.center(q);
                    const Vec3 ec = pq - pp, ep = pc - pq, eq = pp - pc;
                    const Vec3 normal = cross(eq, pq - pc);
                    const double twice = length(normal);
                    const double d = (layer[c] + layer[p] + layer[q]) / 3.0, w = d / (2.0 * twice);
                    a.vals[row] += w * dot(ec, ec);
                    a.vals[row + 1 + k] += w * dot(ec, ep);
                    a.vals[row + 1 + k1] += w * dot(ec, eq);
                    // -(D - 1) U . grad(tent), the tent's gradient being (normal x ec) / twice.
                    const Vec3 slope = cross(normal / twice, ec) * 0.5;
                    const Vec3 mid = normalize(pc + pp + pq), east = east_at(mid);
                    be[c] -= (d - 1.0) * dot(east, slope);
                    bn[c] -= (d - 1.0) * dot(cross(mid, east), slope);
                }
            }
        }, 512);
        std::vector<double> xe, xn;
        parallel_for(2, 2, [&](int b, int e) {
            for (int i = b; i < e; ++i) solve_sparse(a, i ? bn : be, i ? xn : xe, g.level(), cells, 1e-2, 20);
        }, 1);
        parallel_for(n, parallel_threads(), [&](int b, int e) {
            for (int c = b; c < e; ++c) {
                double a11 = 0, a12 = 0, a22 = 0, e1 = 0, e2 = 0, n1 = 0, n2 = 0;
                for (int k = g.neighbor_begin(c); k < g.neighbor_end(c); ++k) {
                    const double s = g.neighbor_distance(k);
                    const double de = g.neighbor_dir_east(k) * s, dn = g.neighbor_dir_north(k) * s;
                    const double fe = xe[g.neighbor(k)] - xe[c], fn = xn[g.neighbor(k)] - xn[c];
                    a11 += de * de; a12 += de * dn; a22 += dn * dn;
                    e1 += de * fe; e2 += dn * fe;
                    n1 += de * fn; n2 += dn * fn;
                }
                const double det = a11 * a22 - a12 * a12;
                if (std::fabs(det) < 1e-18) continue;
                auto limit = [](double v) { return static_cast<float>(std::clamp(v, -0.9, 0.9)); };
                bend_ee_[c] += limit((a22 * e1 - a12 * e2) / det);
                bend_en_[c] += limit((a11 * e2 - a12 * e1) / det);
                bend_ne_[c] += limit((a22 * n1 - a12 * n2) / det);
                bend_nn_[c] += limit((a11 * n2 - a12 * n1) / det);
            }
        }, 512);
    }
    if (!orbit.tidally_locked()) {
        // The continents, seen as broadly as a season's low pressure is.
        const double cell_km = std::sqrt(4.0 * kPi / n) * radius_km_;
        const int passes = std::clamp(static_cast<int>(std::lround(4.0 * (650.0 / cell_km) * (650.0 / cell_km))), 1, 160);
        std::vector<float> s(land_frac_), next(n);
        for (int p = 0; p < passes; ++p) {
            parallel_for(n, parallel_threads(), [&](int b, int e) {
                for (int c = b; c < e; ++c) {
                    float sum = s[c];
                    for (int k = g.neighbor_begin(c); k < g.neighbor_end(c); ++k) sum += s[g.neighbor(k)];
                    next[c] = sum / static_cast<float>(g.neighbor_count(c) + 1);
                }
            }, 4096);
            s.swap(next);
        }
        const double rot_hours = orbit.sidereal_day_years() * kHoursPerYear;
        const double spin = std::clamp(24.0 / rot_hours, 0.0, 2.0);
        parallel_for(n, parallel_threads(), [&](int b, int e) {
            for (int c = b; c < e; ++c) {
                double a11 = 0, a12 = 0, a22 = 0, e1 = 0, e2 = 0;
                for (int k = g.neighbor_begin(c); k < g.neighbor_end(c); ++k) {
                    const double d = g.neighbor_distance(k);
                    const double de = g.neighbor_dir_east(k) * d, dn = g.neighbor_dir_north(k) * d;
                    const double f = s[g.neighbor(k)] - s[c];
                    a11 += de * de; a12 += de * dn; a22 += dn * dn;
                    e1 += de * f; e2 += dn * f;
                }
                const double det = a11 * a22 - a12 * a12;
                if (std::fabs(det) < 1e-18) continue;
                const double scale = 5.5 * 1.6e6 / radius_m;  // m/s where the land share climbs by 1 in 1,600 km
                const double ge = scale * (a22 * e1 - a12 * e2) / det, gn = scale * (a11 * e2 - a12 * e1) / det;
                const double sl = std::sin(g.latitude(c));
                const double t = -1.05 * std::tanh(4.0 * sl * spin);  // to the right in the north
                // Strongest where the sun's seasons are strong but the winds are not the storms of the high latitudes.
                const double lat = std::fabs(g.latitude(c)) * kRadToDeg;
                const double share = 0.45 + 0.55 * smoothstep(4.0, 22.0, lat) * (1.0 - smoothstep(45.0, 70.0, lat));
                breeze_e_[c] = static_cast<float>(share * (ge * std::cos(t) - gn * std::sin(t)));
                breeze_n_[c] = static_cast<float>(share * (ge * std::sin(t) + gn * std::cos(t)));
            }
        }, 512);
    }
    // Kept as saved, so a loaded world blows exactly as it did.
    for (auto *v : {&bend_ee_, &bend_en_, &bend_ne_, &bend_nn_, &breeze_e_, &breeze_n_})
        for (float &x : *v) x = half_to_float(float_to_half(x));
}

// The year's mean winds as the ground leaves them.
void Climate::refresh_year_winds() {
    const int n = coarse().cell_count();
    if (annual_wind_u_.empty()) {
        year_wind_u_.clear();
        year_wind_v_.clear();
        return;
    }
    year_wind_u_.resize(n);
    year_wind_v_.resize(n);
    for (int c = 0; c < n; ++c) {
        double u = annual_wind_u_[c], v = annual_wind_v_[c];
        double au, av;
        shape_wind(c, 0.0, u, v, au, av);
        year_wind_u_[c] = static_cast<float>(u);
        year_wind_v_[c] = static_cast<float>(v);
    }
}

void Climate::shape_wind(int c, double declination, double &u, double &v, double &aloft_u, double &aloft_v) const {
    // Over a year land is a little warmer than the sea at the same latitude
    // where the sun is strong; the season swings it either way.
    const double hemisphere = std::clamp(coarse().latitude(c) * kRadToDeg / 12.0, -1.0, 1.0);
    const double season = 0.3 + hemisphere * std::clamp(declination / 0.41, -1.6, 1.6);
    const double u1 = bend_ee_[c] * u + bend_ne_[c] * v + season * breeze_e_[c];
    const double v1 = bend_en_[c] * u + bend_nn_[c] * v + season * breeze_n_[c];
    // The surface wind turns round high ground. The air a mountain's height up, which
    // carries the moisture, goes over it and drops its rain on the way.
    aloft_u = u + season * breeze_e_[c];
    aloft_v = v + season * breeze_n_[c];
    u = u1;
    v = v1;
}

void Climate::update_ocean(const std::vector<float> &elev, const PlanetParams &params, const Orbit &orbit, bool solve) {
    const int n = coarse().cell_count();
    std::fill(current_wm2_.begin(), current_wm2_.end(), 0.0f);
    std::fill(current_u_.begin(), current_u_.end(), 0.0f);
    std::fill(current_v_.begin(), current_v_.end(), 0.0f);
    // A locked planet's wind blows straight at its substellar point and stirs
    // no gyres; its ocean's heat is in locked_transport_factor.
    if (locked_ || !tuning_.ocean_currents || static_cast<int>(year_wind_u_.size()) != n) {
        ocean_flow_ = {};
        return;
    }
    OceanInput in;
    in.elevation = &elev;
    in.sea_level_m = params.ocean_level_m;
    in.radius_km = params.radius_km;
    in.rotation_hours = orbit.sidereal_day_years() * kHoursPerYear;
    in.wind_east = &year_wind_u_;
    in.wind_north = &year_wind_v_;
    in.annual_sun = &annual_insol_;
    if (solve) {
        solve_and_show_ocean(mapping_, in, land_frac_, ocean_flow_, true);
    } else {
        show_ocean(mapping_, in, land_frac_, ocean_flow_);
    }
    for (int c = 0; c < n; ++c) {
        current_wm2_[c] = ocean_flow_.heat[c];
        current_u_[c] = ocean_flow_.east[c];
        current_v_[c] = ocean_flow_.north[c];
    }
}

void Climate::save_circulation(ByteWriter &w) const {
    w.put<int32_t>(circulation_);
    if (circulation_ == kLatitudeBands) return;
    w.put<uint8_t>(circulation_stale_ ? 1 : 0);
    for (const auto *v : {&bend_ee_, &bend_en_, &bend_ne_, &bend_nn_, &breeze_e_, &breeze_n_, &ocean_flow_.heat}) {
        std::vector<uint16_t> half(v->size());
        for (size_t i = 0; i < v->size(); ++i) half[i] = float_to_half((*v)[i]);
        w.put_array(half);
    }
    w.put_array(ocean_flow_.stream);
}

bool Climate::load_circulation(ByteReader &r) {
    int32_t model = 0;
    uint8_t stale = 0;
    if (!r.get(model) || model < 0 || model > kLatestCirculation) return false;
    circulation_ = model;
    ocean_flow_ = {};
    if (model == kLatitudeBands) return true;
    const size_t n = static_cast<size_t>(coarse().cell_count());
    if (!r.get(stale)) return false;
    for (auto *v : {&bend_ee_, &bend_en_, &bend_ne_, &bend_nn_, &breeze_e_, &breeze_n_, &ocean_flow_.heat}) {
        std::vector<uint16_t> half;
        if (!r.get_array(half, n) || (half.size() != n && !(v == &ocean_flow_.heat && half.empty()))) return false;
        v->resize(half.size());
        for (size_t i = 0; i < half.size(); ++i) {
            (*v)[i] = half_to_float(half[i]);
            if (!std::isfinite((*v)[i])) return false;
        }
    }
    if (!r.get_array(ocean_flow_.stream, n) || ocean_flow_.stream.size() != ocean_flow_.heat.size()) return false;
    for (const float v : ocean_flow_.stream)
        if (!std::isfinite(v)) return false;
    circulation_stale_ = stale != 0;
    circulation_loaded_ = true;  // the next update_terrain shows it and solves nothing
    return true;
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
        std::array<Vec3, 16> sun_dirs{};
        std::array<float, 16> sun_weights{};
        for (int s = 0; s < k; ++s) {
            const SunState sun = orbit.at(t + (s + 0.5) * dt / k);
            sun_dirs[s] = sun.sun_dir_body;
            sun_weights[s] = static_cast<float>(sun.flux_wm2 / k);
        }
        parallel_for(
            n, parallel_threads(),
            [&](int b, int e) {
                for (int c = b; c < e; ++c) {
                    const Vec3 &center = g.center(c);
                    float acc = 0.0f;
                    for (int s = 0; s < k; ++s) {
                        const double cz = dot(center, sun_dirs[s]);
                        if (cz > 0.0) acc += static_cast<float>(sun_weights[s] * cz);
                    }
                    insol_[c] = acc;
                }
            },
            256);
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
    parallel_for(
        n, parallel_threads(),
        [&](int b, int e) {
            for (int c = b; c < e; ++c) {
                const double x = (g.latitude(c) + kPi / 2) / kPi * (kBins - 1);
                const int bin = std::clamp(static_cast<int>(x), 0, kBins - 2);
                const double f = x - bin;
                insol_[c] = static_cast<float>(table[bin] * (1 - f) + table[bin + 1] * f);
            }
        },
        256);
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
    // The samples themselves drive the land's model year (step_temperature).
    std::vector<double> mean(n, 0.0), ca(n, 0.0), sa(n, 0.0);
    annual_samples_.assign(static_cast<size_t>(n) * kAnnualSamples, 0.0f);
    Vec3 dir_sum{0.0, 0.0, 0.0};
    constexpr int kBins = 721;
    std::vector<double> table;
    if (!orbit.tidally_locked()) table.assign(kBins, 0.0);
    for (int k = 0; k < kAnnualSamples; ++k) {
        const double phase = kTwoPi * (k + 0.5) / kAnnualSamples;
        const double wc = 2.0 * std::cos(phase) / kAnnualSamples, ws = 2.0 * std::sin(phase) / kAnnualSamples;
        const SunState sun = orbit.at((k + 0.5) / kAnnualSamples * year);
        dir_sum = dir_sum + sun.sun_dir_body;
        if (!orbit.tidally_locked()) {
            for (int b = 0; b < kBins; ++b) {
                const double lat = -kPi / 2 + kPi * b / (kBins - 1);
                table[b] = daily_mean_insolation(sun.flux_wm2, lat, sun.declination);
            }
        }
        for (int c = 0; c < n; ++c) {
            double s;
            if (orbit.tidally_locked()) {
                // The star hangs in the sky: instantaneous sunlight, per cell.
                s = instant_insolation(sun.flux_wm2, g.center(c), sun.sun_dir_body);
            } else {
                const double x = (g.latitude(c) + kPi / 2) / kPi * (kBins - 1);
                const int b = std::clamp(static_cast<int>(x), 0, kBins - 2);
                const double f = x - b;
                s = table[b] * (1 - f) + table[b + 1] * f;
            }
            annual_samples_[static_cast<size_t>(c) * kAnnualSamples + k] = static_cast<float>(s);
            mean[c] += s / kAnnualSamples;
            ca[c] += s * wc;
            sa[c] += s * ws;
        }
    }
    annual_insol_.resize(n);
    annual_swing_.resize(n);
    annual_phase_c_.resize(n);
    annual_phase_s_.resize(n);
    for (int c = 0; c < n; ++c) {
        const double s1 = std::sqrt(ca[c] * ca[c] + sa[c] * sa[c]);
        annual_insol_[c] = static_cast<float>(mean[c]);
        annual_swing_[c] = static_cast<float>(s1);
        annual_phase_c_[c] = static_cast<float>(s1 > 1e-9 ? ca[c] / s1 : 1.0);
        annual_phase_s_[c] = static_cast<float>(s1 > 1e-9 ? sa[c] / s1 : 0.0);
    }
    // The annual winds. A locked planet's day-night flow follows the mean
    // direction of its star. Otherwise the circulation bands follow the sun
    // through the year (the rain belt reaches about 0.45 of the sun's
    // declination), so the annual winds are the year's mean of the seasonal
    // ones, sample by sample. Rain answers rising air nonlinearly, so the
    // year's mean rain factor is kept (as the rising motion that gives it),
    // not the mean rising motion: a band under the rain belt in summer and
    // sinking air in winter is wetter than one that never sees either.
    annual_sun_ = orbit.at(0.0);
    annual_sun_.declination = 0.0;
    const double l = length(dir_sum);
    annual_sun_.sun_dir_body = l > 1e-9 ? dir_sum / l : Vec3{1.0, 0.0, 0.0};
    annual_wind_u_.clear();
    annual_wind_v_.clear();
    annual_rising_.clear();
    if (!orbit.tidally_locked()) {
        std::vector<double> wu(kBins, 0.0), wv(kBins, 0.0), wf(kBins, 0.0);
        for (int k = 0; k < kAnnualSamples; ++k) {
            const WindModel wm = WindModel::from(orbit, orbit.at((k + 0.5) / kAnnualSamples * year));
            for (int b = 0; b < kBins; ++b) {
                const double lat = -kPi / 2 + kPi * b / (kBins - 1);
                double u, v, r;
                wm.at(lat, Vec3{1.0, 0.0, 0.0}, u, v, r);
                wu[b] += u / kAnnualSamples;
                wv[b] += v / kAnnualSamples;
                wf[b] += rain_factor(tuning_, r) / kAnnualSamples;
            }
        }
        annual_wind_u_.resize(n);
        annual_wind_v_.resize(n);
        annual_rising_.resize(n);
        for (int c = 0; c < n; ++c) {
            const double x = (g.latitude(c) + kPi / 2) / kPi * (kBins - 1);
            const int b = std::clamp(static_cast<int>(x), 0, kBins - 2);
            const double f = x - b;
            annual_wind_u_[c] = static_cast<float>(wu[b] * (1 - f) + wu[b + 1] * f);
            annual_wind_v_[c] = static_cast<float>(wv[b] * (1 - f) + wv[b + 1] * f);
            const double factor = wf[b] * (1 - f) + wf[b + 1] * f;
            annual_rising_[c] = static_cast<float>(factor >= 1.0 ? (factor - 1.0) / tuning_.rising_air_gain
                                                                 : -(1.0 - factor) / tuning_.sinking_air_cut);
        }
    }
}

void Climate::compute_annual_winds(const Orbit &orbit) {
    if (annual_wind_u_.empty()) {
        compute_winds(orbit, annual_sun_);
        return;
    }
    const int nc = coarse().cell_count();
    const bool shaped = circulation_ == kFlowing && static_cast<int>(bend_ee_.size()) == nc;
    ms_wind_u_.resize(nc);
    ms_wind_v_.resize(nc);
    parallel_for(
        nc, parallel_threads(),
        [&](int b, int e) {
            for (int c = b; c < e; ++c) {
                double u = annual_wind_u_[c], v = annual_wind_v_[c];
                double au = u, av = v;
                if (shaped) shape_wind(c, 0.0, u, v, au, av);
                wind_u_[c] = static_cast<float>(u);
                wind_v_[c] = static_cast<float>(v);
                rising_[c] = annual_rising_[c];
                ms_wind_u_[c] = static_cast<float>(au);
                ms_wind_v_[c] = static_cast<float>(av);
                upslope_[c] = static_cast<float>((au * grad_e_[c] + av * grad_n_[c]) * 1e-3);
            }
        },
        256);
    if (shaped) {
        year_wind_u_ = wind_u_;
        year_wind_v_ = wind_v_;
    }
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
    const bool shaped = circulation_ == kFlowing && static_cast<int>(bend_ee_.size()) == g.cell_count();
    ms_wind_u_.resize(g.cell_count());
    ms_wind_v_.resize(g.cell_count());
    parallel_for(
        g.cell_count(), parallel_threads(),
        [&](int b, int e) {
            for (int c = b; c < e; ++c) {
                double u, v, r;
                wm.at(g.latitude(c), g.center(c), u, v, r);
                double au = u, av = v;
                if (shaped) shape_wind(c, wm.day_night_flow ? 0.0 : mid.declination, u, v, au, av);
                wind_u_[c] = static_cast<float>(u);
                wind_v_[c] = static_cast<float>(v);
                rising_[c] = static_cast<float>(r);
                // Forced vertical motion (m/s) where wind meets a slope.
                ms_wind_u_[c] = static_cast<float>(au);
                ms_wind_v_[c] = static_cast<float>(av);
                upslope_[c] = static_cast<float>((au * grad_e_[c] + av * grad_n_[c]) * 1e-3);
            }
        },
        256);
}

// --- Energy balance --------------------------------------------------------------

// Emissivity with greenhouse: the reference atmosphere, minus the forcing from
// the atmosphere layer, minus water vapour that rises with temperature.
static double emissivity(const ClimateTuning &tu, double forcing, double t_c, bool water_vapor) {
    double e = tu.emissivity_ref - forcing / kRefOlr;
    if (water_vapor) e -= tu.water_vapor_per_k * (t_c - 15.0);
    return std::clamp(e, 0.25, 1.0);
}

// The year's mean outgoing longwave flux (W/m^2), and its slope per kelvin,
// of a surface whose temperature swings as T + A cos(phase) through the year
// (A = 0: the flux at T). The emissivity falls by w per kelvin of warming
// (water vapour), so the mean is eps(T) <(T + d)^4> - w <d (T + d)^4>, with
//   <(T + d)^4>   = T^4 + 3 T^2 A^2 + 3 A^4 / 8
//   <d (T + d)^4> = 2 T^3 A^2 + 3 T A^4 / 2.
// A planet with strong seasons radiates more than a steady one, but less
// than T^4 alone suggests: its warm season is also its most humid.
// forcing < -1e8 is the "no atmosphere" sentinel (black body, no water vapour).
static double mean_olr(const ClimateTuning &tu, double forcing, double t_c, double swing, double *slope = nullptr) {
    const bool bare = forcing < -1e8;
    const double tk = t_c + kZeroCelsius, a2 = swing * swing;
    const double eps = bare ? 1.0 : emissivity(tu, forcing, t_c, true);
    const double w = (!bare && eps > 0.25 && eps < 1.0) ? tu.water_vapor_per_k : 0.0;
    const double m4 = tk * tk * tk * tk + 3.0 * tk * tk * a2 + 0.375 * a2 * a2;
    const double m5 = 2.0 * tk * tk * tk * a2 + 1.5 * tk * a2 * a2;
    if (slope) {
        const double dm4 = 4.0 * tk * tk * tk + 6.0 * tk * a2;
        const double dm5 = 6.0 * tk * tk * a2 + 1.5 * a2 * a2;
        *slope = kSigma * (eps * dm4 - w * m4 - w * dm5);
    }
    return kSigma * (eps * m4 - w * m5);
}

double Climate::equilibrium(double absorbed, double forcing, double k, double t_bar, double m, double t_m,
                            double flux, double guess, double swing) const {
    // Solves <OLR>(T, A) + k (T - Tbar) + m (T - Tm) = absorbed + flux, with
    // the year's mean outgoing flux for a swing of amplitude A (A = 0 outside
    // the annual mode).
    double t = std::clamp(guess, -140.0, 160.0);
    for (int i = 0; i < 40; ++i) {
        double olr_slope = 0.0;
        const double olr = mean_olr(tuning_, forcing, t, swing, &olr_slope);
        const double f = olr + k * (t - t_bar) + m * (t - t_m) - absorbed - flux;
        const double slope = std::max(olr_slope + k + m, 0.05);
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
    // Moves a surface toward its equilibrium over the step. The rate is the
    // secant slope of the outgoing flux between the two temperatures, not its
    // tangent at t: with a convex outgoing flux the tangent understates the
    // energy flowing when the equilibrium is far away (a polar ocean in the
    // dark half of a strongly tilted year), which ran the seasons cold.
    // olr_teq is the outgoing flux at the equilibrium, which its energy
    // balance already gives (absorbed and carried heat, less transport).
    auto relax = [&](double t, double teq, double olr_teq, double capacity, double extra_k, double swing) {
        const double gap = teq - t;
        const double lambda = std::fabs(gap) > 1e-3
                                  ? std::max((olr_teq - mean_olr(tuning_, forcing_, t, swing)) / gap, 0.3) +
                                        transport_k_ + extra_k
                                  : feedback(t, extra_k);
        const double tau = capacity / lambda;
        return teq + (t - teq) * std::exp(-dt_s / tau);
    };

    // Pass 1: surface temperatures. In annual mode, also how much each
    // surface's equilibrium moves per kelvin of the global mean that the
    // heat transport pulls it toward.
    const bool regional = !regional_.land_wm2.empty();
    if (annual) {
        st_sens_o_.resize(n);
        st_sens_l_.resize(n);
    }
    std::vector<float> &sens_o = st_sens_o_;
    std::vector<float> &sens_l = st_sens_l_;
    parallel_for(
        n, parallel_threads(),
        [&](int b, int e) {
            for (int c = b; c < e; ++c) {
                const double s = insol_[c];
                const double sea_extra = current_wm2_[c] + (regional ? regional_.sea_wm2[c] : 0.0f);
                const double land_extra = regional ? regional_.land_wm2[c] : 0.0f;
                // Ocean surface. In annual mode the albedo is the one the last annual
                // step left: its sunlight-weighted cover, not the year-round mean.
                const double ice = tuning_.ice_albedo_feedback ? ice_ocean_[c] : 0.0;
                const double a_o = !tuning_.ice_albedo_feedback ? tuning_.albedo_ocean
                                   : annual ? static_cast<double>(albedo_o_[c])
                                            : (1.0 - ice) * tuning_.albedo_ocean + ice * tuning_.albedo_sea_ice;
                albedo_o_[c] = static_cast<float>(a_o);
                const double sw_o = annual ? static_cast<double>(swing_ocean_[c]) : 0.0;
                const double teq_o = equilibrium(s * (1.0 - a_o), forcing_, transport_k_, t_bar, 0.0, 0.0, sea_extra,
                                                 t_ocean_[c], sw_o);
                teq_ocean_[c] = static_cast<float>(teq_o);
                const double olr_o = s * (1.0 - a_o) + sea_extra - transport_k_ * (teq_o - t_bar);
                t_ocean_[c] = static_cast<float>(relax(t_ocean_[c], teq_o, olr_o, tuning_.heat_capacity_ocean, 0.0, sw_o));

                // Land surface, exchanging heat with sea air near coasts.
                const double snow = tuning_.ice_albedo_feedback ? snow_land_[c] : 0.0;
                const double a_l = !tuning_.ice_albedo_feedback ? tuning_.albedo_land
                                   : annual ? static_cast<double>(albedo_l_[c])
                                            : (1.0 - snow) * tuning_.albedo_land + snow * tuning_.albedo_snow;
                albedo_l_[c] = static_cast<float>(a_l);
                const double m = tuning_.maritime_wm2k * maritime_[c];
                const double sw_l = annual ? static_cast<double>(swing_land_[c]) : 0.0;
                const double teq_l = equilibrium(s * (1.0 - a_l), forcing_, transport_k_, t_bar, m, t_ocean_[c], land_extra,
                                                 t_land_[c], sw_l);
                teq_land_[c] = static_cast<float>(teq_l);
                const double olr_l = s * (1.0 - a_l) + land_extra - transport_k_ * (teq_l - t_bar) - m * (teq_l - t_ocean_[c]);
                t_land_[c] = static_cast<float>(relax(t_land_[c], teq_l, olr_l, tuning_.heat_capacity_land, m, sw_l));
                if (annual) {
                    const double so = transport_k_ / feedback(t_ocean_[c], 0.0);
                    sens_o[c] = static_cast<float>(so);
                    sens_l[c] = static_cast<float>((transport_k_ + m * so) / feedback(t_land_[c], m));
                }
            }
        },
        256);

    // Annual mode: every surface reaches equilibrium within the step, so the
    // global mean it is pulled toward must be the one it ends with. One
    // Newton step on that mean (linear in it) replaces the tick-to-tick lag
    // that would otherwise take dozens of ticks to settle after a change.
    double year_t_bar = t_bar;  // the global mean the land's model year sees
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
        year_t_bar = mean;
        if (sens < 0.95) {
            const double shift = (mean - t_bar) / (1.0 - sens);
            year_t_bar = t_bar + shift;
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

    // Annual mode, snow on land: a model year. Snow that lingers into spring
    // keeps the ground white while the sun climbs, which holds back the
    // spring warm-up and keeps the snow longer still; the closed form above,
    // with one albedo for the whole year, misses that and ran snowy land
    // warm (2 to 4 C at 60 degrees of tilt). So land that sees snow runs the
    // seasonal mode's own equations through a year, at the kAnnualSamples
    // sunlight samples, with the ocean beside it and the global mean held at
    // their annual values: the temperature relaxes toward the moment's
    // equilibrium (the sunlight absorbed under the moment's snow), and the
    // snow follows the temperature. From the land's current state, the first
    // year settles the cycle and the second is measured.
    struct LandYear {
        double t = 0.0, swing = 0.0, cover = 0.0, sunlit = 0.0;
    };
    // A surface's yearly cycle A cos(phase - p) is kept as the complex
    // amplitude A e^(i p): the sunlight's phase vector turned by the lag
    // atan(C omega / lambda), whose vector is (lambda + i C omega) / root.
    auto cycle = [&](int c, double amplitude, double lambda, double capacity, double &re, double &im) {
        const double cw = capacity * omega, root = std::sqrt(lambda * lambda + cw * cw);
        const double pc = annual_phase_c_[c], ps = annual_phase_s_[c];
        re = amplitude * (pc * lambda - ps * cw) / root;
        im = amplitude * (ps * lambda + pc * cw) / root;
    };
    // The global mean has seasons too, when one hemisphere holds more land:
    // its yearly cycle, summed from each surface's (as of the last step).
    double g_re = 0.0, g_im = 0.0;
    if (annual) {
        double area = 0.0;
        for (int c = 0; c < n; ++c) {
            const double a = g.area(c), lf = land_frac_[c];
            const double m = tuning_.maritime_wm2k * maritime_[c];
            double o_re, o_im, l_re, l_im;
            cycle(c, swing_ocean_[c], feedback(t_ocean_[c], 0.0), tuning_.heat_capacity_ocean, o_re, o_im);
            cycle(c, swing_land_[c], feedback(t_land_[c], m), tuning_.heat_capacity_land, l_re, l_im);
            g_re += a * ((1.0 - lf) * o_re + lf * l_re);
            g_im += a * ((1.0 - lf) * o_im + lf * l_im);
            area += a;
        }
        g_re /= area;
        g_im /= area;
    }
    const int kYear = kAnnualSamples;
    std::array<double, kAnnualSamples> year_cos{}, year_sin{};
    for (int i = 0; i < kYear; ++i) {
        year_cos[i] = std::cos(kTwoPi * (i + 0.5) / kYear);
        year_sin[i] = std::sin(kTwoPi * (i + 0.5) / kYear);
    }
    const double year_years = drv.orbit->year_years();
    const double sample_s = year_years * kSecondsPerYear / kYear;
    const double snow_step = 1.0 - std::exp(-year_years / kYear / kSnowTimeYears);
    const double snow_da = tuning_.albedo_snow - tuning_.albedo_land;
    auto land_year = [&](int c, double t_start, double snow_start, double wet) {
        const float *sk = &annual_samples_[static_cast<size_t>(c) * kYear];
        const double land_extra = regional ? regional_.land_wm2[c] : 0.0f;
        const double m = tuning_.maritime_wm2k * maritime_[c];
        const double k = transport_k_ + m;
        // Heat transport pulls toward the global mean, and sea air toward the
        // sea beside the land, each with its own seasons; the sea's come
        // nearly three months after the sun's, so a cold spring sea keeps the
        // coast cold while the sun climbs.
        double sea_re, sea_im;
        cycle(c, swing_ocean_[c], feedback(t_ocean_[c], 0.0), tuning_.heat_capacity_ocean, sea_re, sea_im);
        const double pull_mean = transport_k_ * year_t_bar + m * t_ocean_[c];
        const double pull_cos = transport_k_ * g_re + m * sea_re, pull_sin = transport_k_ * g_im + m * sea_im;
        double pull = 0.0;  // their pull at this moment
        // Net outgoing flux at t (absorbed sunlight balances it at equilibrium).
        auto net_out = [&](double t, double &slope) {
            double olr_slope = 0.0;
            const double v = mean_olr(tuning_, forcing_, t, 0.0, &olr_slope) + k * t - pull;
            slope = std::max(olr_slope, 0.3) + k;
            return v;
        };
        double t = t_start, snow = snow_start, t_eq = t_start;
        double s_sum = 0.0, sn_sum = 0.0, ssn_sum = 0.0, t_sum = 0.0, t2_sum = 0.0;
        for (int year = 0; year < 2; ++year) {
            for (int i = 0; i < kYear; ++i) {
                const double s_now = sk[i];
                const double q = s_now * (1.0 - tuning_.albedo_land - snow * snow_da) + land_extra;
                pull = pull_mean + pull_cos * year_cos[i] + pull_sin * year_sin[i];
                for (int it = 0; it < 2; ++it) {  // Newton from the last sample's equilibrium
                    double slope = 0.0;
                    t_eq -= (net_out(t_eq, slope) - q) / slope;
                }
                // The secant rate, as in relax(): the flux at t is exact.
                double slope = 0.0;
                const double out = net_out(t, slope);
                const double gap = t_eq - t;
                const double lambda = std::fabs(gap) > 1e-3 ? std::max((q - out) / gap, 0.3 + k) : slope;
                const double t_new = t_eq + (t - t_eq) * std::exp(-lambda * sample_s / tuning_.heat_capacity_land);
                const double target = std::clamp((0.5 - t_new) / 6.0, 0.0, 1.0) * wet;
                const double snow_new = snow + (target - snow) * snow_step;
                if (year == 1) {
                    const double sn = 0.5 * (snow + snow_new), tm = 0.5 * (t + t_new);
                    s_sum += s_now;
                    sn_sum += sn;
                    ssn_sum += s_now * sn;
                    t_sum += tm;
                    t2_sum += tm * tm;
                }
                t = t_new;
                snow = snow_new;
            }
        }
        LandYear y;
        y.t = t_sum / kYear;
        y.swing = std::sqrt(std::max(0.0, 2.0 * (t2_sum / kYear - y.t * y.t)));
        y.cover = sn_sum / kYear;
        y.sunlit = s_sum > 1e-9 ? ssn_sum / s_sum : y.cover;
        return y;
    };

    // Pass 2: ice, snow and the running annual means.
    st_need_year_.resize(n);
    st_year_wet_.resize(n);
    parallel_for(
        n, parallel_threads(),
        [&](int b, int e) {
            for (int c = b; c < e; ++c) {
                st_need_year_[c] = 0;
                const double m = tuning_.maritime_wm2k * maritime_[c];
                const double wet = std::clamp(0.25 + annual_precip_[c] / 1.2, 0.0, 1.0);
                // Sea ice and snow follow temperature with some inertia. In annual
                // mode the target is the year-round mean cover the seasons would give.
                double sw_o = 0.0, sw_l = 0.0;
                if (annual) {
                    const double s = insol_[c], s1 = annual_swing_[c];
                    // Ocean: sea ice.
                    double ice = 0.0, a_o = 0.0;
                    const double shift_o = settle(t_ocean_[c], feedback(t_ocean_[c], 0.0), tuning_.heat_capacity_ocean,
                                                  s, s1, albedo_o_[c], tuning_.albedo_ocean, tuning_.albedo_sea_ice,
                                                  -1.0, 8.0, 1.0, kIceTimeYears, ice, a_o, sw_o);
                    t_ocean_[c] += static_cast<float>(shift_o);
                    teq_ocean_[c] += static_cast<float>(shift_o);
                    ice_ocean_[c] = static_cast<float>(ice);
                    albedo_o_[c] = static_cast<float>(a_o);
                    // Land: snow, with the sea air's change carried inland. Land whose
                    // year may reach the snow line runs its model year below.
                    const double lam_l = feedback(t_land_[c], m);
                    const double carried = m * shift_o / lam_l;
                    const double reach = 1.6 * std::max(static_cast<double>(swing_land_[c]),
                                                        s1 * (1.0 - albedo_l_[c]) / std::max(lam_l, 0.3));
                    const double t_l = t_land_[c] + carried;
                    if (tuning_.ice_albedo_feedback && land_frac_[c] > 0.0f && wet > 0.0 && t_l - reach < 3.0) {
                        t_land_[c] = static_cast<float>(t_l);
                        teq_land_[c] += static_cast<float>(carried);
                        st_need_year_[c] = 1;
                        st_year_wet_[c] = static_cast<float>(wet);
                        sw_l = swing_land_[c];
                    } else {
                        double snow = 0.0, a_l = 0.0;
                        const double shift_l = carried + settle(t_l, lam_l, tuning_.heat_capacity_land, s, s1,
                                                                albedo_l_[c], tuning_.albedo_land, tuning_.albedo_snow,
                                                                0.5, 6.0, wet, kSnowTimeYears, snow, a_l, sw_l);
                        t_land_[c] += static_cast<float>(shift_l);
                        teq_land_[c] += static_cast<float>(shift_l);
                        snow_land_[c] = static_cast<float>(snow);
                        albedo_l_[c] = static_cast<float>(a_l);
                    }
                } else {
                    const double ice_target = seasonal_mean_ramp(-1.0, 8.0, t_ocean_[c], 0.0);
                    ice_ocean_[c] = static_cast<float>(ice_ocean_[c] + (ice_target - ice_ocean_[c]) * ice_rate);
                    const double snow_target = seasonal_mean_ramp(0.5, 6.0, t_land_[c], 0.0) * wet;
                    snow_land_[c] = static_cast<float>(snow_land_[c] + (snow_target - snow_land_[c]) * snow_rate);
                }
                swing_ocean_[c] = static_cast<float>(sw_o);
                swing_land_[c] = static_cast<float>(sw_l);
            }
        },
        256);
    st_year_cells_.clear();
    st_year_wet_compact_.clear();
    if (annual) {
        st_year_cells_.reserve(n);
        st_year_wet_compact_.reserve(n);
        for (int c = 0; c < n; ++c) {
            if (st_need_year_[c]) {
                st_year_cells_.push_back(c);
                st_year_wet_compact_.push_back(st_year_wet_[c]);
            }
        }
    }
    const std::vector<int> &year_cells = st_year_cells_;
    const std::vector<float> &year_wet = st_year_wet_compact_;
    if (!year_cells.empty()) {
        // Each model year reads only its own cell and the step's shared
        // drivers, so the result never depends on the thread split.
        static const ThreadScratch<std::vector<LandYear>> years_scratch;
        std::vector<LandYear> &years = years_scratch.get();
        years.resize(year_cells.size());
        parallel_for(
            static_cast<int>(year_cells.size()), parallel_threads(),
            [&](int b, int e) {
                for (int i = b; i < e; ++i) {
                    const int c = year_cells[i];
                    years[i] = land_year(c, t_land_[c], snow_land_[c], year_wet[i]);
                }
            },
            256);
        for (size_t i = 0; i < year_cells.size(); ++i) {
            const int c = year_cells[i];
            const LandYear &y = years[i];
            teq_land_[c] += static_cast<float>(y.t - t_land_[c]);
            t_land_[c] = static_cast<float>(y.t);
            swing_land_[c] = static_cast<float>(y.swing);
            snow_land_[c] = static_cast<float>(y.cover);
            albedo_l_[c] = static_cast<float>(tuning_.albedo_land + y.sunlit * snow_da);
        }
    }

    double sum = 0.0, wsum = 0.0;
    for (int c = 0; c < n; ++c) {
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
    const int n_edges = g.total_neighbor_entries();
    ms_out_rate_.resize(n_edges);
    ms_out_total_.resize(n);
    ms_evap_.resize(n);
    ms_rate_.resize(n);
    ms_dry_.resize(n);
    ms_cap_.resize(n);
    ms_in_coeff6_.resize(6 * static_cast<size_t>(n));
    ms_inv_loss_.resize(n);
    ms_inv_loss_cap_.resize(n);
    float *out_rate = ms_out_rate_.data();
    float *out_total = ms_out_total_.data();
    float *evap = ms_evap_.data();
    float *rate = ms_rate_.data();
    float *dry = ms_dry_.data();
    float *cap = ms_cap_.data();
    double *in_coeff6 = ms_in_coeff6_.data();
    double *inv_loss = ms_inv_loss_.data();
    double *inv_loss_cap = ms_inv_loss_cap_.data();

    const bool regional = !regional_.land_wm2.empty();
    parallel_for(
        n, parallel_threads(),
        [&](int b, int end) {
            for (int c = b; c < end; ++c) {
                double total = 0.0;
                for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
                    const double along = ms_wind_u_[c] * g.neighbor_dir_east(e) + ms_wind_v_[c] * g.neighbor_dir_north(e);
                    const double r =
                        along > 0.0 ? along * kKmPerDayPerMs * g.edge_length(e) * radius_km_ / coarse_area_km2_[c] : 0.0;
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
                evap[c] = static_cast<float>(std::max(0.0, sea + ground + (regional ? regional_.moisture_mm_day[c] : 0.0f)));

                // Rain rate (1/day): a base rate, more where air rises, less where it
                // sinks, more where wind is forced up a slope, less on lee slopes.
                const double r0 = tu.rain_rate_per_day;
                const double up = upslope_[c];
                dry[c] = static_cast<float>(std::exp(-tu.downslope_cut * std::max(0.0, -up) * 10.0));
                rate[c] =
                    static_cast<float>(r0 * rain_factor(tu, rising_[c]) * dry[c] + tu.uplift_per_ms * std::max(0.0, up));
                if (regional) rate[c] *= regional_.rain_gain[c];
                // Air lifted over high ground cools and holds less water.
                const double t_air = lf * t_land_[c] + (1.0 - lf) * t_ocean_[c] -
                                     tu.lapse_rate_k_per_km * 1e-3 * surface_height_m_[c];
                cap[c] = static_cast<float>(saturation_mm(t_air));
            }
        },
        256);

    const double mix = tu.eddy_mixing_per_day;
    parallel_for(
        n, parallel_threads(),
        [&](int b, int end) {
            for (int c = b; c < end; ++c) {
                const double inv_area_c = 1.0 / coarse_area_km2_[c];
                const int eb = g.neighbor_begin(c), ee = g.neighbor_end(c);
                double *ic6 = in_coeff6 + 6 * static_cast<size_t>(c);
                for (int e = eb; e < ee; ++e) {
                    const int j = g.neighbor(e);
                    const double coeff = static_cast<double>(out_rate[rev[e]]) * coarse_area_km2_[j] * inv_area_c;
                    ic6[e - eb] = coeff;
                }
                const int count = ee - eb;
                const double loss = rate[c] + out_total[c] + mix * count;
                inv_loss[c] = 1.0 / std::max(loss, 1e-6);
                inv_loss_cap[c] = 1.0 / (loss + 1.0);
            }
        },
        256);

    // Steady state of carried moisture by deterministic graph-colored
    // Gauss-Seidel sweeps (warm-started from the previous step). No two
    // neighbors share a color, so each color sweeps safely in parallel.
    float *moist = moisture_.data();
    const int *nb6 = nb6_.data();
    const uint8_t *deg = deg_.data();
    const int num_colors = static_cast<int>(ms_color_off_.size()) - 1;
    const int threads = parallel_threads();
    const bool par = threads > 1 && n >= 8192;
    for (int it = 0; it < sweeps; ++it) {
        for (int col = 0; col < num_colors; ++col) {
            const int cb = ms_color_off_[static_cast<size_t>(col)];
            const int ce = ms_color_off_[static_cast<size_t>(col) + 1];
            const int count = ce - cb;
            const int *order = ms_color_order_.data() + cb;
            auto sweep_range = [&](int begin, int end) {
                for (int i = begin; i < end; ++i) {
                    const int c = order[i];
                    const int *nb = nb6 + 6 * static_cast<size_t>(c);
                    const double *ic = in_coeff6 + 6 * static_cast<size_t>(c);
                    double in = 0.0, mixed = 0.0;
                    if (deg[c] == 6) {
                        const double m0 = moist[nb[0]], m1 = moist[nb[1]], m2 = moist[nb[2]];
                        const double m3 = moist[nb[3]], m4 = moist[nb[4]], m5 = moist[nb[5]];
                        in = (((((m0 * ic[0] + m1 * ic[1]) + m2 * ic[2]) + m3 * ic[3]) + m4 * ic[4]) + m5 * ic[5]);
                        mixed = (((((m0 + m1) + m2) + m3) + m4) + m5);
                    } else {
                        const int d = deg[c];
                        for (int k = 0; k < d; ++k) {
                            const double mj = moist[nb[k]];
                            in += mj * ic[k];
                            mixed += mj;
                        }
                    }
                    // Eddies also mix moisture with every neighbor, which keeps
                    // convergence lines from piling water into single cells.
                    const double supply = evap[c] + in + mix * mixed;
                    double w = supply * inv_loss[c];
                    if (w > cap[c]) w = (supply + cap[c]) * inv_loss_cap[c];  // cold air rains the excess out
                    moist[c] = static_cast<float>(w);
                }
            };
            if (par && count >= 2048) parallel_for(count, threads, sweep_range, 1024);
            else sweep_range(0, count);
        }
    }

    const double annual_rate = 1.0 - std::exp(-dt_years / kAnnualTimeYears);
    parallel_for(
        n, parallel_threads(),
        [&](int b, int end) {
            for (int c = b; c < end; ++c) {
                const double w = moist[c];
                const double r0 = tu.rain_rate_per_day;
                const double banded = r0 * rain_factor(tu, rising_[c]);
                rain_base_[c] = static_cast<float>(w * r0);
                rain_rising_[c] = static_cast<float>(w * (banded - r0));
                // Lee-side drying counts against the mountain term, so uplift is the net terrain effect.
                rain_uplift_[c] = static_cast<float>(
                    w * (banded * (dry[c] - 1.0) + tu.uplift_per_ms * std::max(0.0f, upslope_[c])));
                rain_cold_[c] = static_cast<float>(std::max(0.0, w - cap[c]));
                precip_[c] = rain_base_[c] + rain_rising_[c] + rain_uplift_[c] + rain_cold_[c];
                annual_precip_[c] += static_cast<float>((precip_[c] - annual_precip_[c]) * annual_rate);
            }
        },
        256);
}

// --- Stepping ------------------------------------------------------------------------

void Climate::step(double t, double dt, const ClimateDrivers &drivers, bool annual) {
    SOCIETAS_CHECK(drivers.orbit != nullptr, "climate step needs an orbit");
    shown_serial_ = next_shown_serial();
    annual_serial_ = shown_serial_;
    annual_ = annual;
    if (annual) {
        // A whole year per step or more: the cached annual-mean sunlight
        // replaces per-tick orbit sampling, and the winds take their
        // annual-mean pattern.
        ensure_annual_insolation(*drivers.orbit);
        insol_ = annual_insol_;
        compute_annual_winds(*drivers.orbit);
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
    // Start the seasons from the annual mode's equilibrium. From a uniform
    // start the ocean takes years to settle (about 3.4 years for the whole
    // planet with a 70 m mixed layer), longer than the seasons below run,
    // and a new planet then drifted by a degree or more in its first years.
    // The annual mode settles in a few steps.
    for (int i = 0; i < 6; ++i) step(start_time - years, 3.0 * year, drivers, true);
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

// Clouds where real clouds sit (sprint 4). Facts: about 67% of Earth is
// cloudy (72% of the ocean, 55% of the land; MODIS). The cloudiest places
// are the equatorial rain belt (deep convection where air rises), the
// mid-latitude storm tracks (cyclones grow where temperature falls steeply
// with latitude under the westerlies; the Southern Ocean is among the
// cloudiest places on Earth), and the low stratocumulus decks over seas
// colder than the air above them, mostly the cold eastern-boundary seas
// under subsiding air (low cloud grows by about 6% per kelvin of
// lower-tropospheric stability; Klein and Hartmann 1993). The subtropical
// deserts, under sinking dry air, are among the clearest. Each is a
// chance of cloud; together they combine as independent chances.
std::vector<float> Climate::cloud_cover() const {
    std::vector<float> cloud;
    fill_cloud_cover(cloud);
    return cloud;
}

void Climate::fill_cloud_cover(std::vector<float> &cloud) const {
    const HexGrid &g = coarse();
    const int n = g.cell_count();
    // Zonal means in 5-degree bands: the air's temperature and the sea's.
    constexpr int kBands = 36;
    std::array<double, kBands> t_sum{}, t_w{}, s_sum{}, s_w{};
    auto band_of = [&](int c) {
        return std::clamp(static_cast<int>((g.latitude(c) * kRadToDeg + 90.0) / 5.0), 0, kBands - 1);
    };
    static const ThreadScratch<std::vector<float>> t_air_scratch;
    std::vector<float> &t_air = t_air_scratch.get();
    t_air.resize(n);
    for (int c = 0; c < n; ++c) {
        const double lf = land_frac_[c];
        t_air[c] = static_cast<float>(lf * t_land_[c] + (1.0 - lf) * t_ocean_[c]);
        const int b = band_of(c);
        const double a = g.area(c);
        t_sum[b] += a * t_air[c];
        t_w[b] += a;
        s_sum[b] += a * (1.0 - lf) * t_ocean_[c];
        s_w[b] += a * (1.0 - lf);
    }
    std::array<double, kBands> t_band{}, s_band{}, grad{};
    for (int b = 0; b < kBands; ++b) {
        t_band[b] = t_w[b] > 0.0 ? t_sum[b] / t_w[b] : 0.0;
        s_band[b] = s_w[b] > 0.0 ? s_sum[b] / s_w[b] : t_band[b];
    }
    // How steeply the air cools toward the pole (K per degree of latitude).
    for (int b = 0; b < kBands; ++b) {
        const int lo = std::max(0, b - 1), hi = std::min(kBands - 1, b + 1);
        grad[b] = std::fabs(t_band[hi] - t_band[lo]) / (5.0 * (hi - lo));
    }
    cloud.resize(n);
    parallel_for(
        n, parallel_threads(),
        [&](int b, int e) {
            for (int c = b; c < e; ++c) {
                const double lf = land_frac_[c];
                const double humid = std::clamp(moisture_[c] / saturation_mm(t_air[c]), 0.0, 1.0);
                const double rain = std::clamp(precip_[c] / 6.0, 0.0, 1.0);
                const double rising = rising_[c];
                const int band = band_of(c);
                // Deep convection: rain where the air rises (the equatorial belt).
                const double convective = 0.62 * std::sqrt(rain) * smoothstep(-0.1, 0.5, rising);
                // Storms of the westerlies: a steep fall of temperature with latitude
                // under westerly winds, fed by moist air.
                const double westerly = smoothstep(0.0, 3.0, wind_u_[c]);
                const double storms = 0.72 * smoothstep(0.3, 0.8, grad[band]) * westerly * (0.45 + 0.55 * humid) *
                                      (1.0 - 0.35 * lf);
                // Low decks over seas colder than their latitude's, under sinking air.
                const double cold_sea = s_band[band] - t_ocean_[c];
                const double decks = 0.75 * (1.0 - lf) * (1.0 - ice_ocean_[c]) * smoothstep(0.1, 1.6, cold_sea) *
                                     smoothstep(0.0, 0.5, -rising) * smoothstep(-2.0, 8.0, t_ocean_[c]);
                // Frontal and orographic rain elsewhere, and a haze of cloud in humid air.
                const double rainy = 0.35 * std::sqrt(rain);
                const double base = 0.1 + 0.25 * humid * humid;
                double clear = (1.0 - base) * (1.0 - convective) * (1.0 - storms) * (1.0 - decks) * (1.0 - rainy);
                double cover = 1.0 - clear;
                // Sinking dry air over land clears the sky (the subtropical deserts).
                cover *= 1.0 - 0.75 * lf * smoothstep(0.0, 0.6, -rising) * (1.0 - humid) * (1.0 - rain);
                cloud[c] = static_cast<float>(std::clamp(cover, 0.0, 1.0));
            }
        },
        256);
}

void Climate::downscale(const std::vector<float> &elev, double ocean_level, FineClimate &out, int threads) const {
    const HexGrid &fg = fine();
    const int nf = fg.cell_count();
    const bool reuse_static = frozen() && !annual_ && annual_serial_ != 0 &&
                              out.static_annual_serial == annual_serial_ &&
                              out.static_ocean_level == ocean_level &&
                              out.annual_temperature_c.size() == static_cast<size_t>(nf) &&
                              out.annual_precipitation_mm.size() == static_cast<size_t>(nf) &&
                              out.current_east.size() == static_cast<size_t>(nf) &&
                              out.current_north.size() == static_cast<size_t>(nf) &&
                              out.current_heat.size() == static_cast<size_t>(nf) &&
                              out.ice_season.size() == static_cast<size_t>(nf) &&
                              out.biome.size() == static_cast<size_t>(nf);
    out.temperature_c.resize(nf);
    out.precipitation_mm_yr.resize(nf);
    out.ice.resize(nf);
    out.wind_east.resize(nf);
    out.wind_north.resize(nf);
    out.cloud.resize(nf);
    out.steam.resize(nf);
    if (!reuse_static) {
        out.annual_temperature_c.resize(nf);
        out.annual_precipitation_mm.resize(nf);
        out.biome.resize(nf);
        out.current_east.resize(nf);
        out.current_north.resize(nf);
        out.ice_season.resize(nf);
        out.current_heat.resize(nf);
    }
    const double lapse = tuning_.lapse_rate_k_per_km * 1e-3;
    static const ThreadScratch<std::vector<float>> cloud_scratch;
    std::vector<float> &cloud = cloud_scratch.get();
    fill_cloud_cover(cloud);
    // The year's rain falls on the year's winds: the annual rain and the biome
    // take their slopes' factor from the annual-mean circulation (the frozen
    // one in Part 2), not from the season's winds, which swing it each season.
    const std::vector<float> &year_u = year_wind(true);
    const std::vector<float> &year_v = year_wind(false);
    const int nc = coarse().cell_count();
    out.has_steam = false;
    std::atomic<bool> any_steam{false};
    if (reuse_static) {
        // Frozen seasonal step: annual temperature/precip, currents, and land biomes are unchanged.
        struct CoarseStaticCell {
            float t_land, t_ocean, precip, annual_precip, ice_ocean, wind_u, wind_v, upslope, swing_land, cloud;
        };
        static const ThreadScratch<std::vector<CoarseStaticCell>> cs_scratch;
        std::vector<CoarseStaticCell> &cs = cs_scratch.get();
        if (static_cast<int>(cs.size()) != nc) cs.resize(nc);
        for (int c = 0; c < nc; ++c) {
            cs[c] = {t_land_[c],  t_ocean_[c], precip_[c],  annual_precip_[c], ice_ocean_[c],
                     wind_u_[c],  wind_v_[c],  upslope_[c], swing_land_[c],    cloud[c]};
        }
        const CoarseStaticCell *const cs_data = cs.data();
        parallel_for(nf, threads, [&](int b, int e) {
            bool chunk_steam = false;
            constexpr int kTile = 512;
            int32_t land_ids[kTile], ocean_ids[kTile];
            for (int base = b; base < e; base += kTile) {
                const int stop = std::min(e, base + kTile);
                int nl = 0, no = 0;
                for (int f = base; f < stop; ++f) {
                    if (elev[f] - ocean_level > 0.0) land_ids[nl++] = f;
                    else ocean_ids[no++] = f;
                }
                for (int li = 0; li < nl; ++li) {
                    const int f = land_ids[li];
                    const double h = elev[f] - ocean_level;
                    const int c0 = mapping_.interp_cell(f, 0);
                    const int c1 = mapping_.interp_cell(f, 1);
                    const int c2 = mapping_.interp_cell(f, 2);
                    const double w0 = mapping_.interp_weight(f, 0);
                    const double w1 = mapping_.interp_weight(f, 1);
                    const double w2 = mapping_.interp_weight(f, 2);
                    const CoarseStaticCell &s0 = cs_data[c0], &s1 = cs_data[c1], &s2 = cs_data[c2];
                    const double t = (w0 * s0.t_land + w1 * s1.t_land + w2 * s2.t_land) - lapse * h;
                    const double p = w0 * s0.precip + w1 * s1.precip + w2 * s2.precip;
                    const double pa_c = w0 * s0.annual_precip + w1 * s1.annual_precip + w2 * s2.annual_precip;
                    const double u = w0 * s0.wind_u + w1 * s1.wind_u + w2 * s2.wind_u;
                    const double v = w0 * s0.wind_v + w1 * s1.wind_v + w2 * s2.wind_v;
                    const double up_c = w0 * s0.upslope + w1 * s1.upslope + w2 * s2.upslope;
                    const double sw = w0 * s0.swing_land + w1 * s1.swing_land + w2 * s2.swing_land;
                    const double cl = w0 * s0.cloud + w1 * s1.cloud + w2 * s2.cloud;
                    const double up_f = (u * fine_grad_e_[f] + v * fine_grad_n_[f]) * 1e-3;
                    const double oro = std::clamp(1.0 + 6.0 * (up_f - up_c), 0.35, 2.5);
                    const double wet = std::clamp(0.25 + pa_c / 1.2, 0.0, 1.0);
                    double ice = 1.0;
                    if (out.annual_temperature_c[f] >= -10.0f) {
                        const double asw = std::fabs(sw);
                        if (t - asw >= 0.5)
                            ice = 0.0;
                        else if (t + asw <= -5.5)
                            ice = wet;
                        else
                            ice = seasonal_mean_ramp(0.5, 6.0, t, sw) * wet;
                    }
                    out.cloud[f] = static_cast<float>(cl);
                    out.steam[f] = 0.0f;
                    out.temperature_c[f] = static_cast<float>(t);
                    out.precipitation_mm_yr[f] = static_cast<float>(p * oro * kDaysPerYear);
                    out.ice[f] = static_cast<float>(ice);
                    out.wind_east[f] = static_cast<float>(u);
                    out.wind_north[f] = static_cast<float>(v);
                }
                for (int oi = 0; oi < no; ++oi) {
                    const int f = ocean_ids[oi];
                    const int c0 = mapping_.interp_cell(f, 0);
                    const int c1 = mapping_.interp_cell(f, 1);
                    const int c2 = mapping_.interp_cell(f, 2);
                    const double w0 = mapping_.interp_weight(f, 0);
                    const double w1 = mapping_.interp_weight(f, 1);
                    const double w2 = mapping_.interp_weight(f, 2);
                    const CoarseStaticCell &s0 = cs_data[c0], &s1 = cs_data[c1], &s2 = cs_data[c2];
                    const double t = w0 * s0.t_ocean + w1 * s1.t_ocean + w2 * s2.t_ocean;
                    const double p = w0 * s0.precip + w1 * s1.precip + w2 * s2.precip;
                    const double ice = w0 * s0.ice_ocean + w1 * s1.ice_ocean + w2 * s2.ice_ocean;
                    const double u = w0 * s0.wind_u + w1 * s1.wind_u + w2 * s2.wind_u;
                    const double v = w0 * s0.wind_v + w1 * s1.wind_v + w2 * s2.wind_v;
                    const double cl = w0 * s0.cloud + w1 * s1.cloud + w2 * s2.cloud;
                    out.biome[f] = static_cast<uint8_t>(
                        classify_biome(false, out.annual_temperature_c[f], out.annual_precipitation_mm[f], ice));
                    out.cloud[f] = static_cast<float>(cl);
                    const float steam_val =
                        t > 32.0 ? static_cast<float>(steam_from_sea(t) * (1.0 - std::clamp(ice, 0.0, 1.0))) : 0.0f;
                    out.steam[f] = steam_val;
                    if (steam_val >= 0.5f / 255.0f) chunk_steam = true;
                    out.temperature_c[f] = static_cast<float>(t);
                    out.precipitation_mm_yr[f] = static_cast<float>(p * kDaysPerYear);
                    out.ice[f] = static_cast<float>(ice);
                    out.wind_east[f] = static_cast<float>(u);
                    out.wind_north[f] = static_cast<float>(v);
                }
            }
            if (chunk_steam) any_steam.store(true, std::memory_order_relaxed);
        });
        out.has_steam = any_steam.load(std::memory_order_relaxed);
        return;
    }
    struct CoarseFullCell {
        float t_land, t_ocean, annual_t_land, annual_t_ocean, precip, annual_precip, ice_ocean;
        float wind_u, wind_v, upslope, swing_land, swing_ocean, cloud;
        float current_u, current_v, current_wm2, year_u, year_v;
        float year_upslope;
    };
    static const ThreadScratch<std::vector<CoarseFullCell>> cf_scratch;
    std::vector<CoarseFullCell> &cf = cf_scratch.get();
    if (static_cast<int>(cf.size()) != nc) cf.resize(nc);
    for (int c = 0; c < nc; ++c) {
        const float yu = year_u[c], yv = year_v[c];
        cf[c] = {t_land_[c],
                 t_ocean_[c],
                 annual_t_land_[c],
                 annual_t_ocean_[c],
                 precip_[c],
                 annual_precip_[c],
                 ice_ocean_[c],
                 wind_u_[c],
                 wind_v_[c],
                 upslope_[c],
                 swing_land_[c],
                 swing_ocean_[c],
                 cloud[c],
                 current_u_[c],
                 current_v_[c],
                 current_wm2_[c],
                 yu,
                 yv,
                 (yu * grad_e_[c] + yv * grad_n_[c]) * 1e-3f};
    }
    const float lapse_f = static_cast<float>(lapse);
    const float ocean_f = static_cast<float>(ocean_level);
    const float days_f = static_cast<float>(kDaysPerYear);
    const CoarseFullCell *cf_data = cf.data();
    // Circulation 1 follows the fine coast itself (climate/ocean.h).
    const bool flowing = circulation_ == kFlowing && static_cast<int>(ocean_flow_.fine_east.size()) == nf;
    parallel_for(nf, threads, [&](int b, int e) {
        bool chunk_steam = false;
        constexpr int kTile = 512;
        int32_t land_ids[kTile], ocean_ids[kTile];
        for (int base = b; base < e; base += kTile) {
            const int stop = std::min(e, base + kTile);
            int nl = 0, no = 0;
            for (int f = base; f < stop; ++f) {
                if (elev[f] - ocean_f > 0.0f) land_ids[nl++] = f;
                else ocean_ids[no++] = f;
            }
            for (int li = 0; li < nl; ++li) {
                const int f = land_ids[li];
                const float h = elev[f] - ocean_f;
                const int c0 = mapping_.interp_cell(f, 0);
                const int c1 = mapping_.interp_cell(f, 1);
                const int c2 = mapping_.interp_cell(f, 2);
                const float w0 = mapping_.interp_weight(f, 0);
                const float w1 = mapping_.interp_weight(f, 1);
                const float w2 = mapping_.interp_weight(f, 2);
                const CoarseFullCell &s0 = cf_data[c0], &s1 = cf_data[c1], &s2 = cf_data[c2];
                const float t = (w0 * s0.t_land + w1 * s1.t_land + w2 * s2.t_land) - lapse_f * h;
                const float ta = (w0 * s0.annual_t_land + w1 * s1.annual_t_land + w2 * s2.annual_t_land) - lapse_f * h;
                float p = w0 * s0.precip + w1 * s1.precip + w2 * s2.precip;
                float pa = w0 * s0.annual_precip + w1 * s1.annual_precip + w2 * s2.annual_precip;
                const float u = w0 * s0.wind_u + w1 * s1.wind_u + w2 * s2.wind_u;
                const float v = w0 * s0.wind_v + w1 * s1.wind_v + w2 * s2.wind_v;
                const float up_c = w0 * s0.upslope + w1 * s1.upslope + w2 * s2.upslope;
                const float sw = w0 * s0.swing_land + w1 * s1.swing_land + w2 * s2.swing_land;
                const float cl = w0 * s0.cloud + w1 * s1.cloud + w2 * s2.cloud;
                const float yu = w0 * s0.year_u + w1 * s1.year_u + w2 * s2.year_u;
                const float yv = w0 * s0.year_v + w1 * s1.year_v + w2 * s2.year_v;
                const float yup_c = w0 * s0.year_upslope + w1 * s1.year_upslope + w2 * s2.year_upslope;
                const float up_f = (u * fine_grad_e_[f] + v * fine_grad_n_[f]) * 1e-3f;
                const float oro = std::clamp(1.0f + 6.0f * (up_f - up_c), 0.35f, 2.5f);
                const float yup_f = (yu * fine_grad_e_[f] + yv * fine_grad_n_[f]) * 1e-3f;
                const float oro_year = std::clamp(1.0f + 6.0f * (yup_f - yup_c), 0.35f, 2.5f);
                const float wet = std::clamp(0.25f + pa / 1.2f, 0.0f, 1.0f);
                float ice = 1.0f;
                float season = 0.0f;
                if (ta >= -10.0f) {
                    const float asw = std::fabs(sw);
                    if (t - asw >= 0.5f)
                        ice = 0.0f;
                    else if (t + asw <= -5.5f)
                        ice = wet;
                    else
                        ice = static_cast<float>(seasonal_mean_ramp(0.5, 6.0, t, sw)) * wet;
                    if (annual_) {
                        const float winter = std::clamp((0.5f - (t - asw)) / 6.0f, 0.0f, 1.0f) * wet;
                        const float summer = std::clamp((0.5f - (t + asw)) / 6.0f, 0.0f, 1.0f) * wet;
                        season = 0.5f * (winter - summer);
                    }
                }
                out.cloud[f] = cl;
                out.current_east[f] = 0.0f;
                out.current_north[f] = 0.0f;
                out.ice_season[f] = season;
                out.steam[f] = 0.0f;
                out.current_heat[f] = 0.0f;
                p *= oro * days_f;
                pa *= oro_year * days_f;
                out.temperature_c[f] = t;
                out.annual_temperature_c[f] = ta;
                out.precipitation_mm_yr[f] = p;
                out.annual_precipitation_mm[f] = pa;
                out.ice[f] = ice;
                out.wind_east[f] = u;
                out.wind_north[f] = v;
                out.biome[f] = static_cast<uint8_t>(classify_biome(true, ta, pa, ta < -10.0f ? 1.0 : 0.0));
            }
            for (int oi = 0; oi < no; ++oi) {
                const int f = ocean_ids[oi];
                const int c0 = mapping_.interp_cell(f, 0);
                const int c1 = mapping_.interp_cell(f, 1);
                const int c2 = mapping_.interp_cell(f, 2);
                const float w0 = mapping_.interp_weight(f, 0);
                const float w1 = mapping_.interp_weight(f, 1);
                const float w2 = mapping_.interp_weight(f, 2);
                const CoarseFullCell &s0 = cf_data[c0], &s1 = cf_data[c1], &s2 = cf_data[c2];
                const float t = w0 * s0.t_ocean + w1 * s1.t_ocean + w2 * s2.t_ocean;
                const float ta = w0 * s0.annual_t_ocean + w1 * s1.annual_t_ocean + w2 * s2.annual_t_ocean;
                float p = w0 * s0.precip + w1 * s1.precip + w2 * s2.precip;
                float pa = w0 * s0.annual_precip + w1 * s1.annual_precip + w2 * s2.annual_precip;
                const float ice = w0 * s0.ice_ocean + w1 * s1.ice_ocean + w2 * s2.ice_ocean;
                const float u = w0 * s0.wind_u + w1 * s1.wind_u + w2 * s2.wind_u;
                const float v = w0 * s0.wind_v + w1 * s1.wind_v + w2 * s2.wind_v;
                const float cl = w0 * s0.cloud + w1 * s1.cloud + w2 * s2.cloud;
                const float cu = w0 * s0.current_u + w1 * s1.current_u + w2 * s2.current_u;
                const float cv = w0 * s0.current_v + w1 * s1.current_v + w2 * s2.current_v;
                const float heat = w0 * s0.current_wm2 + w1 * s1.current_wm2 + w2 * s2.current_wm2;
                float season = 0.0f;
                if (annual_) {
                    const float asw = std::fabs(w0 * s0.swing_ocean + w1 * s1.swing_ocean + w2 * s2.swing_ocean);
                    const float winter = std::clamp((-1.0f - (t - asw)) / 8.0f, 0.0f, 1.0f);
                    const float summer = std::clamp((-1.0f - (t + asw)) / 8.0f, 0.0f, 1.0f);
                    season = 0.5f * (winter - summer);
                }
                out.cloud[f] = cl;
                out.current_east[f] = flowing ? ocean_flow_.fine_east[f] : cu;
                out.current_north[f] = flowing ? ocean_flow_.fine_north[f] : cv;
                out.ice_season[f] = season;
                const float steam_val =
                    t > 32.0f ? static_cast<float>(steam_from_sea(t) * (1.0 - std::clamp<double>(ice, 0.0, 1.0))) : 0.0f;
                out.steam[f] = steam_val;
                if (steam_val >= 0.5f / 255.0f) chunk_steam = true;
                out.current_heat[f] = heat;
                p *= days_f;
                pa *= days_f;
                out.temperature_c[f] = t;
                out.annual_temperature_c[f] = ta;
                out.precipitation_mm_yr[f] = p;
                out.annual_precipitation_mm[f] = pa;
                out.ice[f] = ice;
                out.wind_east[f] = u;
                out.wind_north[f] = v;
                out.biome[f] = static_cast<uint8_t>(classify_biome(false, ta, pa, ice));
            }
        }
        if (chunk_steam) any_steam.store(true, std::memory_order_relaxed);
    });
    out.has_steam = any_steam.load(std::memory_order_relaxed);
    out.static_annual_serial = (frozen() && !annual_) ? annual_serial_ : 0;
    out.static_ocean_level = ocean_level;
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
    {
        const std::vector<float> &yu_v = year_wind(true);
        const std::vector<float> &yv_v = year_wind(false);
        double yu = 0.0, yv = 0.0;
        for (int k = 0; k < 3; ++k) {
            yu += mapping_.interp_weight(f, k) * yu_v[mapping_.interp_cell(f, k)];
            yv += mapping_.interp_weight(f, k) * yv_v[mapping_.interp_cell(f, k)];
        }
        const double oro_year = x.land ? orographic_factor(f, yu, yv, coarse_uplift(f, yu_v, yv_v)) : 1.0;
        x.annual_precipitation_mm = pa * oro_year * scale;
    }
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

// The state as saved and hashed: the frozen base once the climate is frozen
// (what plays back is derived from it), the live state before.
#define SOCIETAS_CLIMATE_SAVED(a) (frozen() ? base_[i_++] : (++i_, a))

void Climate::hash(uint64_t &h) const {
    size_t i_ = 0;
#define X(a) { const std::vector<float> &v = SOCIETAS_CLIMATE_SAVED(a); fnv1a(h, v.data(), v.size() * sizeof(float)); }
    SOCIETAS_CLIMATE_STATE(X)
    SOCIETAS_CLIMATE_STATE_V2(X)
#undef X
    const double gt = frozen() ? base_global_t_ : global_mean_t_;
    const uint8_t annual = (frozen() ? base_annual_ : annual_) ? 1 : 0;
    fnv1a(h, &gt, sizeof(gt));
    fnv1a(h, &transport_k_, sizeof(transport_k_));
    fnv1a(h, &forcing_, sizeof(forcing_));
    fnv1a(h, &annual, sizeof(annual));
    if (circulation_ != kLatitudeBands) {
        fnv1a(h, ocean_flow_.stream.data(), ocean_flow_.stream.size() * sizeof(float));
        for (const auto *v : {&bend_ee_, &bend_en_, &breeze_e_, &breeze_n_, &ocean_flow_.heat})
            fnv1a(h, v->data(), v->size() * sizeof(float));
    }
}

void Climate::save(ByteWriter &w) const {
    size_t i_ = 0;
    w.put<int32_t>(coarse().level());
#define X(a) w.put_array(SOCIETAS_CLIMATE_SAVED(a));
    SOCIETAS_CLIMATE_STATE(X)
#undef X
    w.put(frozen() ? base_global_t_ : global_mean_t_);
    w.put(transport_k_);
    w.put(forcing_);
#define X(a) w.put_array(SOCIETAS_CLIMATE_SAVED(a));
    SOCIETAS_CLIMATE_STATE_V2(X)
#undef X
    // Version 13: whether the state is an annual-mode step's (the view's ice).
    w.put<uint8_t>((frozen() ? base_annual_ : annual_) ? 1 : 0);
}
#undef SOCIETAS_CLIMATE_SAVED

bool Climate::load(ByteReader &r) {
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
    SOCIETAS_CLIMATE_STATE_V2(X)
#undef X
    uint8_t annual = 0;
    if (!r.get(annual)) return false;
    annual_ = annual != 0;
    base_.clear();
    season_.clear();
    shown_key_ = -2;
    shown_serial_ = next_shown_serial();
    annual_serial_ = shown_serial_;
    // Every value must be a number: a NaN would pass every clamp downstream.
    bool finite = true;
#define X(a) for (float v : a) finite = finite && std::isfinite(v);
    SOCIETAS_CLIMATE_STATE(X)
    SOCIETAS_CLIMATE_STATE_V2(X)
#undef X
    return r.ok() && finite && std::isfinite(global_mean_t_) && std::isfinite(transport_k_) && std::isfinite(forcing_);
}

// --- Part 2: the frozen climate -------------------------------------------------------

namespace {
// The fields that move with the seasons (the state less its annual means).
#define SOCIETAS_CLIMATE_SEASONAL(X)                                                                         \
    X(t_ocean_) X(t_land_) X(ice_ocean_) X(snow_land_) X(moisture_) X(precip_) X(rain_base_) X(rain_rising_) \
    X(rain_uplift_) X(rain_cold_) X(albedo_o_) X(albedo_l_) X(teq_ocean_) X(teq_land_) X(insol_) X(wind_u_) \
    X(wind_v_) X(rising_) X(upslope_) X(swing_ocean_) X(swing_land_)
#define X(a) +1
constexpr int kSeasonalFields = 0 SOCIETAS_CLIMATE_SEASONAL(X);
#undef X
// Steps of the frozen climate's year shown: a week each, interpolated between samples.
constexpr int kShownSteps = 48;
}  // namespace

const float *Climate::year_sample(YearField field, int k) const {
    if (season_.empty()) return nullptr;
    const size_t n = static_cast<size_t>(coarse().cell_count());
    // The enum names places in SOCIETAS_CLIMATE_SEASONAL.
    return &season_[(static_cast<size_t>(k) * kSeasonalFields + static_cast<size_t>(field)) * n];
}

const std::vector<float> &Climate::year_wind(bool east) const {
    if (frozen()) return east ? base_wind_u_ : base_wind_v_;
    const std::vector<float> &shaped = east ? year_wind_u_ : year_wind_v_;
    const std::vector<float> &annual = !shaped.empty() ? shaped : east ? annual_wind_u_ : annual_wind_v_;
    const std::vector<float> &live = east ? wind_u_ : wind_v_;
    return annual.size() == live.size() ? annual : live;
}

double Climate::coarse_uplift(int f, const std::vector<float> &we, const std::vector<float> &wn) const {
    double up = 0.0;
    for (int k = 0; k < 3; ++k) {
        const int c = mapping_.interp_cell(f, k);
        up += mapping_.interp_weight(f, k) * (we[c] * grad_e_[c] + wn[c] * grad_n_[c]) * 1e-3;
    }
    return up;
}

void Climate::year_wind_at(int f, double &east, double &north) const {
    const std::vector<float> &u = year_wind(true), &v = year_wind(false);
    east = north = 0.0;
    for (int k = 0; k < 3; ++k) {
        east += mapping_.interp_weight(f, k) * u[mapping_.interp_cell(f, k)];
        north += mapping_.interp_weight(f, k) * v[mapping_.interp_cell(f, k)];
    }
}

double Climate::year_orographic_factor(int f) const {
    double e = 0.0, n = 0.0;
    year_wind_at(f, e, n);
    return orographic_factor(f, e, n, coarse_uplift(f, year_wind(true), year_wind(false)));
}

void Climate::annual_land_at(int f, double height_m, double &temp_c, double &rain_mm) const {
    temp_c = 0.0;
    rain_mm = 0.0;
    for (int k = 0; k < 3; ++k) {
        const int c = mapping_.interp_cell(f, k);
        const double w = mapping_.interp_weight(f, k);
        temp_c += w * annual_t_land_[c];
        rain_mm += w * annual_precip_[c];
    }
    temp_c -= tuning_.lapse_rate_k_per_km * 1e-3 * height_m;
    rain_mm *= constants::kDaysPerYear * year_orographic_factor(f);
}

double Climate::orographic_factor(int f, double we, double wn, double coarse_up) const {
    const double up_f = (we * fine_grad_e_[f] + wn * fine_grad_n_[f]) * 1e-3;
    return std::clamp(1.0 + 6.0 * (up_f - coarse_up), 0.35, 2.5);
}

void Climate::restore_base() {
    size_t i = 0;
#define X(a) a = base_[i++];
    SOCIETAS_CLIMATE_STATE(X)
    SOCIETAS_CLIMATE_STATE_V2(X)
#undef X
    global_mean_t_ = base_global_t_;
    annual_ = base_annual_;
}

void Climate::freeze(double t, const ClimateDrivers &drv) {
    SOCIETAS_CHECK(drv.orbit != nullptr, "freezing the climate needs an orbit");
    const Orbit &orbit = *drv.orbit;
    if (frozen()) restore_base();  // freezing again starts from the base, not the season shown
    base_.clear();
#define X(a) base_.push_back(a);
    SOCIETAS_CLIMATE_STATE(X)
    SOCIETAS_CLIMATE_STATE_V2(X)
#undef X
    base_global_t_ = global_mean_t_;
    base_annual_ = annual_;
    // The climatological winds: the annual-mean circulation of the frozen year.
    ensure_annual_insolation(orbit);
    compute_annual_winds(orbit);
    base_wind_u_ = wind_u_;
    base_wind_v_ = wind_v_;
    // A year of seasons from the frozen state, from the start of the next
    // orbital year: one year to let the seasons settle, one year recorded,
    // two steps a sample. The same state and time give the same seasons, so a
    // load records exactly what the commit did.
    const int n = coarse().cell_count();
    const double year = orbit.year_years();
    double into = std::fmod(t, year);
    if (into < 0.0) into += year;
    const double t0 = t - into + year;
    constexpr int kSteps = 2 * kFrozenSamples;
    const double dt = year / kSteps;
    season_.assign(static_cast<size_t>(kFrozenSamples) * kSeasonalFields * n, 0.0f);
    season_global_t_.assign(kFrozenSamples, base_global_t_);
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < kSteps; ++i) {
            const double ti = t0 + (pass * kSteps + i) * dt;
            annual_ = false;
            compute_insolation(ti, dt, orbit);
            compute_winds(orbit, orbit.at(ti + 0.5 * dt));
            step_temperature(dt, drv, false);
            step_moisture(dt, 2 * tuning_.moisture_sweeps);
            if (pass == 0 || i % 2 == 0) continue;
            // The state at the step's end: phase (i + 1) / kSteps of the year.
            const int k = ((i + 1) / 2) % kFrozenSamples;
            float *out = &season_[static_cast<size_t>(k) * kSeasonalFields * n];
            int field = 0;
#define X(a) std::copy(a.begin(), a.end(), out + static_cast<size_t>(field++) * n);
            SOCIETAS_CLIMATE_SEASONAL(X)
#undef X
            season_global_t_[k] = global_mean_t_;
        }
    }
    restore_base();
    shown_key_ = -2;
    shown_serial_ = next_shown_serial();
    annual_serial_ = shown_serial_;
}

void Climate::show_frozen(double phase, bool annual) {
    if (!frozen()) return;
    phase -= std::floor(phase);
    const int key = annual ? -1 : std::clamp(static_cast<int>(phase * kShownSteps), 0, kShownSteps - 1);
    if (key == shown_key_) return;
    shown_key_ = key;
    shown_serial_ = next_shown_serial();
    if (annual) {
        restore_base();
        return;
    }
    const int n = coarse().cell_count();
    const double x = static_cast<double>(key) * kFrozenSamples / kShownSteps;
    const int k0 = static_cast<int>(std::floor(x)) % kFrozenSamples, k1 = (k0 + 1) % kFrozenSamples;
    const float w = static_cast<float>(x - std::floor(x));
    const float *s0 = &season_[static_cast<size_t>(k0) * kSeasonalFields * n];
    const float *s1 = &season_[static_cast<size_t>(k1) * kSeasonalFields * n];
    int field = 0;
#define X(a)                                                                   \
    {                                                                          \
        const size_t off = static_cast<size_t>(field++) * n;                   \
        for (int c = 0; c < n; ++c) a[c] = s0[off + c] + w * (s1[off + c] - s0[off + c]); \
    }
    SOCIETAS_CLIMATE_SEASONAL(X)
#undef X
    global_mean_t_ = season_global_t_[k0] + w * (season_global_t_[k1] - season_global_t_[k0]);
    annual_ = false;
}

}  // namespace societas
