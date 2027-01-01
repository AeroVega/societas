#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "societas/atmosphere/atmosphere.h"
#include "societas/climate/ocean.h"
#include "societas/grid/grid_mapping.h"
#include "societas/grid/hex_grid.h"
#include "societas/orbit/orbit.h"
#include "societas/planet/planet.h"
#include "societas/util/binary_io.h"

namespace societas {

// Rules-based climate (technical design 3.1, 3.4; design notes "Simulation
// model"). Not fluid dynamics: every value is built from named, explainable
// contributions.
//
// The climate runs on a coarse grid (the display level minus two, about
// 110 km cells on an Earth-sized planet) so large-scale transport converges
// in a few iterations, and is downscaled to the display grid with the fine
// elevation: lapse rate, snow line, coastlines and windward rain.
//
// Each coarse cell carries two surfaces, land and ocean, each with its own
// temperature. A fine cell reads the surface it actually is.

// Tunable rules. Defaults are the tuned values; tests flip switches to show
// what a rule does.
struct ClimateTuning {
    // Energy balance
    double albedo_ocean = 0.26;
    double albedo_land = 0.31;
    double albedo_sea_ice = 0.60;
    double albedo_snow = 0.66;
    double emissivity_ref = 0.607;        // effective emissivity at 15 C, reference atmosphere
    double water_vapor_per_k = 0.0022;    // emissivity drop per kelvin of warming (water vapour)
    double heat_capacity_ocean = 2.9e8;   // J/m^2/K, ~70 m mixed layer
    double heat_capacity_land = 1.2e7;    // J/m^2/K
    double transport_wm2k = 2.9;          // heat transport toward the global mean
    // Tidally locked planets: heat transport times this. The model has no
    // ocean currents on a locked planet, so this also stands in for the
    // ocean's day-to-night heat transport (a logged distortion; see the
    // technical design's decision log).
    double locked_transport_factor = 5.5;
    double maritime_wm2k = 9.0;           // land-ocean air exchange at the coast
    double current_wm2 = 34.0;            // strength of gyre boundary currents (sprint 2: was 22; see the decision log)
    double lapse_rate_k_per_km = 6.5;
    bool ice_albedo_feedback = true;
    bool ocean_currents = true;

    // Water
    double evaporation_mm_day = 3.4;      // open ocean at 15 C and moderate wind
    double rain_rate_per_day = 0.11;      // base rate at which carried moisture rains out
    double rising_air_gain = 1.6;         // extra rain where air rises (ITCZ, polar front)
    double sinking_air_cut = 0.75;        // less rain where air sinks (subtropics)
    double uplift_per_ms = 12.0;           // rain rate per m/s of forced uplift over terrain
    double downslope_cut = 2.5;           // drying of air descending a lee slope
    double eddy_mixing_per_day = 0.35;    // moisture exchange with each neighbor
    int moisture_sweeps = 10;             // Gauss-Seidel sweeps per step
};

// Large-scale wind from rotation rate (3.6): circulation bands whose number
// and width follow the day length, or a day-to-night flow when tidally locked.
struct WindModel {
    bool day_night_flow = false;
    double cells_per_hemisphere = 3.0;
    double thermal_equator = 0.0;  // radians, follows the sun with the seasons
    Vec3 substellar{1.0, 0.0, 0.0};

    static WindModel from(const Orbit &orbit, const SunState &sun);
    // Surface wind (m/s, east and north) and vertical motion (+1 rising, -1 sinking).
    void at(double latitude, const Vec3 &dir, double &u_east, double &v_north, double &rising) const;
};

// Year-round average of clamp((t0 - T) / width, 0, 1) when T swings through
// a year as mean + amplitude cos(phase). It turns an annual-mean temperature
// into the annual-mean ice or snow cover the seasons would give. With
// amplitude 0 it is the plain clamp.
double seasonal_mean_ramp(double t0, double width, double mean, double amplitude);

// The same cover, and its sunlight-weighted mean when the sunlight swings
// as S0 (1 + r cos(phase + lag)) ahead of the temperature, with
// sun_weight = r cos(lag). Ice that lies only in the dark season reflects
// little sunlight, so its effect on the year's albedo is the sunlit mean.
struct SeasonalCover {
    double mean = 0.0;    // year-round mean cover
    double sunlit = 0.0;  // weighted by sunlight: what sets the albedo
};
SeasonalCover seasonal_cover(double t0, double width, double mean, double amplitude, double sun_weight);

// Biomes from annual temperature and rainfall (Whittaker-style). On a lifeless
// planet these are the potential biomes the climate would support.
enum Biome : int32_t {
    kBiomeOcean = 0,
    kBiomeSeaIce,
    kBiomeIceSheet,
    kBiomeTundra,
    kBiomeBorealForest,
    kBiomeColdDesert,
    kBiomeTemperateDesert,
    kBiomeGrassland,
    kBiomeTemperateForest,
    kBiomeTemperateRainforest,
    kBiomeHotDesert,
    kBiomeShrubland,
    kBiomeSavanna,
    kBiomeSeasonalForest,
    kBiomeTropicalRainforest,
    kBiomeCount
};
const char *biome_name(int biome);
// The one biome rule (sprint 12, review F3): the globe's biome map, the
// people's land (sim/people.h), their ways of life, the trade goods and the
// eons' forests all classify land with it.
int classify_biome(bool land, double annual_temp_c, double annual_precip_mm, double ice_fraction);
// Land from its annual temperature and rain alone (an ice sheet below -10 C).
inline int land_biome(double annual_temp_c, double annual_precip_mm) {
    return classify_biome(true, annual_temp_c, annual_precip_mm, annual_temp_c < -10.0 ? 1.0 : 0.0);
}
// Closed forest: boreal, temperate, temperate rain, tropical seasonal and rain forest.
bool forest_biome(int biome);

// Named contributions that sum exactly to a value (3.4).
struct Contribution {
    std::string name;
    double value;
};
struct Explanation {
    int cell = -1;
    bool land = false;
    double elevation_m = 0.0;
    double temperature_c = 0.0;
    std::vector<Contribution> temperature;  // sums to temperature_c
    double precipitation_mm_yr = 0.0;
    std::vector<Contribution> precipitation;  // sums to precipitation_mm_yr
    double moisture_mm = 0.0;                 // water carried in the air
    double moisture_vs_ocean = 0.0;           // relative to open ocean nearby
    double annual_temperature_c = 0.0;
    double annual_precipitation_mm = 0.0;
    double ice_fraction = 0.0;
    double wind_east_ms = 0.0, wind_north_ms = 0.0;
    int biome = 0;
};

// Per-step drivers from the other layers.
struct ClimateDrivers {
    const Orbit *orbit = nullptr;
    Greenhouse greenhouse;
    double rotation_hours = 24.0;  // sidereal day, for the transport factor
};

// Fine-grid fields produced by downscaling, for snapshots and queries.
struct FineClimate {
    std::vector<float> temperature_c;
    std::vector<float> precipitation_mm_yr;
    std::vector<float> annual_temperature_c;
    std::vector<float> annual_precipitation_mm;
    std::vector<float> ice;
    std::vector<float> wind_east, wind_north;
    std::vector<uint8_t> biome;
    // For the view (art direction: every visual comes from the simulation).
    // Cloud cover 0 to 1, from the rain, rising air and humidity.
    std::vector<float> cloud;
    // Surface ocean current (m/s, east and north); zero on land.
    std::vector<float> current_east, current_north;
    // Half the gap between the year's most and least ice or snow cover, so
    // the view can sweep the seasons: cover = ice +- range. Zero in the
    // seasonal mode, where `ice` already moves with the seasons.
    std::vector<float> ice_season;
    // Steam over warm seas, 0 to 1 (sprint 4): evaporation grows about 7%
    // per kelvin (Clausius-Clapeyron), and the view draws it as a mist where
    // the sea is warmer than today's warmest seas, above 32 C (a logged distortion: real
    // warm seas steam visibly only under much colder air). Zero on land and ice.
    std::vector<float> steam;
    // Heat the surface current brings (W/m2): the gyre boundary currents the
    // climate warms and cools coasts with; positive where they run warm.
    std::vector<float> current_heat;
    bool has_steam = false;
    // Cache tag for static annual/ocean-current fields across weekly frozen steps.
    uint64_t static_annual_serial = 0;
    double static_ocean_level = 0.0;
};

// Steam (0 to 1) over open sea at this surface temperature.
double steam_from_sea(double sea_c);

class Climate {
public:
    Climate(std::shared_ptr<const HexGrid> fine, int climate_level, ClimateTuning tuning = {});

    const HexGrid &coarse() const { return mapping_.coarse(); }
    const HexGrid &fine() const { return mapping_.fine(); }
    const GridMapping &mapping() const { return mapping_; }
    const ClimateTuning &tuning() const { return tuning_; }

    // Which rules move the sea and bend the winds. Saved with the world: an
    // older world keeps the rules it was made with until its player asks for
    // the new ones (Command kRenewClimate). Call update_terrain after a change.
    //   kLatitudeBands (saves before version 53): currents by latitude and the
    //     distance to a coast; winds by latitude alone.
    //   kFlowing: the wind-driven ocean (climate/ocean.h), and winds that turn
    //     round high ground and with the continents.
    enum Circulation : int32_t { kLatitudeBands = 0, kFlowing = 1, kLatestCirculation = kFlowing };
    int circulation() const { return circulation_; }
    void set_circulation(int model) { circulation_ = std::clamp(model, 0, static_cast<int>(kLatestCirculation)); }
    // What the player's regional tools and the colour of the ground add to a
    // coarse cell (sim/craft.h): heat (W/m2) on its land and its sea, moisture
    // put into the air (mm a day) and a factor on how readily it rains. Set
    // before each step by the simulation; empty when there is none.
    struct Regional {
        std::vector<float> land_wm2, sea_wm2, moisture_mm_day, rain_gain;
    };
    void set_regional(Regional r) { regional_ = std::move(r); }
    const Regional &regional() const { return regional_; }
    // The sea's solution (circulation 1; empty otherwise and on a locked planet).
    const OceanFlow &ocean_flow() const { return ocean_flow_; }

    // Recomputes terrain-derived inputs (land share, relief, maritime
    // influence, currents) from the fine elevation and the ocean level.
    // With `circulate` false the winds' shape and the sea keep the last
    // solution (circulation 1), and circulation_stale() says so: a stroke in
    // progress, or ground that moves a little every tick, need not solve the
    // sea thirty times a second.
    void update_terrain(const std::vector<float> &fine_elevation, const PlanetParams &params, const Orbit &orbit,
                        bool circulate = true);
    bool circulation_stale() const { return circulation_stale_; }
    // The solution, saved with the world (version 53): a load goes on exactly
    // where it stopped, whenever the sea was last solved.
    void save_circulation(ByteWriter &w) const;
    bool load_circulation(ByteReader &r);

    // Starts from a uniform state and runs years_of_spin_up years so the
    // seasons at time `start_time` are already settled.
    void spin_up(double start_time, double years, const ClimateDrivers &drivers);

    // Advances from time t by dt (years). With `annual`, the step sees the
    // climate of a whole year instead of one season (for steps much longer
    // than a year, at geological speeds): annual-mean sunlight, annual-mean
    // winds, temperatures at their annual-mean equilibrium, and ice and snow
    // from the annual mean plus an estimate of the seasonal swing.
    void step(double t, double dt, const ClimateDrivers &drivers, bool annual = false);
    bool last_step_annual() const { return annual_; }

    // Downscales to the fine grid (all of it, or one cell).
    void downscale(const std::vector<float> &fine_elevation, double ocean_level_m, FineClimate &out,
                   int threads = 4) const;
    Explanation explain(int fine_cell, const std::vector<float> &fine_elevation, double ocean_level_m) const;

    // Global summaries.
    double global_mean_temperature() const { return global_mean_t_; }
    // Area-weighted mean of the annual-mean surface temperatures: what the
    // atmosphere's weathering and the history graph read.
    double global_annual_mean_temperature() const;
    double ocean_area_share() const;
    double liquid_ocean_share() const;  // share of the ocean surface free of ice (annual)

    // Coarse state, for tests and the inspector.
    const std::vector<float> &ocean_temperature() const { return t_ocean_; }
    const std::vector<float> &land_temperature() const { return t_land_; }
    const std::vector<float> &annual_ocean_temperature() const { return annual_t_ocean_; }
    const std::vector<float> &annual_land_temperature() const { return annual_t_land_; }
    const std::vector<float> &precipitation() const { return precip_; }  // mm/day
    const std::vector<float> &annual_precipitation() const { return annual_precip_; }  // mm/day, annual mean
    const std::vector<float> &land_share() const { return land_frac_; }
    const std::vector<float> &sea_ice() const { return ice_ocean_; }
    const std::vector<float> &snow() const { return snow_land_; }
    const std::vector<float> &wind_east() const { return wind_u_; }
    const std::vector<float> &wind_north() const { return wind_v_; }
    // Surface ocean currents per coarse cell (m/s): the wind's drift turned by
    // the spin, plus the boundary currents, poleward where they run warm.
    const std::vector<float> &current_east() const { return current_u_; }
    const std::vector<float> &current_north() const { return current_v_; }
    const std::vector<float> &current_heat() const { return current_wm2_; }
    const std::vector<float> &albedo_ocean() const { return albedo_o_; }
    const std::vector<float> &albedo_land() const { return albedo_l_; }
    const std::vector<float> &insolation() const { return insol_; }
    // Cloud cover per coarse cell, 0 to 1, for the view (sprint 4: clouds
    // where real clouds sit). A picture of the climate, not part of it:
    // clouds don't change the energy balance yet (milestone 2).
    std::vector<float> cloud_cover() const;
    // Slope of the visible surface (land, or the flat sea) on the fine grid,
    // m per km toward the east and the north.
    const std::vector<float> &fine_slope_east() const { return fine_grad_e_; }
    const std::vector<float> &fine_slope_north() const { return fine_grad_n_; }

    void hash(uint64_t &h) const;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);

    // Annual-mean sunlight (W/m^2) and the amplitude of its yearly cycle, per
    // coarse cell, for the current orbit (cached; recomputed when it changes).
    const std::vector<float> &annual_insolation(const Orbit &orbit);
    const std::vector<float> &annual_insolation_swing(const Orbit &orbit);
    // Estimated seasonal swing (amplitude, K) of each surface's temperature
    // in the last annual step; zero after a seasonal step.
    const std::vector<float> &ocean_swing() const { return swing_ocean_; }
    const std::vector<float> &land_swing() const { return swing_land_; }

    // --- Part 2: the climate frozen at the commit (owner's decision 1, Dec 6, 2026) ---
    // The planet stays as Part 1 left it: after the commit nothing here steps.
    // freeze() keeps the state as it stands as the frozen base (what saves and
    // the hash hold from then on) and records one year of seasons from it at
    // kFrozenSamples points, which show_frozen() plays back over the frozen
    // climate. A later tool or society that changes the climate would edit the
    // base and call freeze() again: that is the one place such a change goes.
    static constexpr int kFrozenSamples = 12;
    void freeze(double t, const ClimateDrivers &drivers);
    bool frozen() const { return !base_.empty(); }
    // The recorded year itself, for the storms (climate/storms.h): one field at sample k of kFrozenSamples
    // (phase k / kFrozenSamples of the orbit), a value for each coarse cell. Null before freeze().
    enum class YearField : int32_t {
        SeaTemperature = 0, LandTemperature = 1, SeaIce = 2, Snow = 3, Moisture = 4, Rain = 5,
        WindEast = 15, WindNorth = 16, Rising = 17
    };
    const float *year_sample(YearField field, int k) const;
    const std::vector<float> &surface_height() const { return surface_height_m_; }
    // Shows the frozen climate at `year_phase` (0 to 1 of the orbit, from
    // perihelion), or its annual state. Does nothing when the fields shown
    // would not change.
    void show_frozen(double year_phase, bool annual);
    // Changes whenever the fields a downscale reads change (a step, a frozen
    // season shown, new terrain); unique across climates.
    uint64_t shown_serial() const { return shown_serial_; }
    // Changes whenever annual-mean climate or terrain slopes change (stays
    // constant across weekly show_frozen() updates in Part 2).
    uint64_t annual_serial() const { return annual_serial_; }
    // The prevailing winds of the frozen year (its annual-mean circulation),
    // or the live winds before the freeze.
    const std::vector<float> &climatological_wind_east() const { return frozen() ? base_wind_u_ : wind_u_; }
    const std::vector<float> &climatological_wind_north() const { return frozen() ? base_wind_v_ : wind_v_; }
    // The year's annual-mean winds when known (empty before the first annual
    // step and on a tidally locked planet).
    const std::vector<float> &annual_wind_east() const { return annual_wind_u_; }
    const std::vector<float> &annual_wind_north() const { return annual_wind_v_; }
    // The orographic factor the downscale applies to a fine cell's rain for
    // winds (east, north) in m/s at that cell: windward slopes wetter, lee
    // slopes drier, relative to the coarse cell's own uplift `coarse_uplift`.
    double orographic_factor(int fine_cell, double wind_east, double wind_north, double coarse_uplift) const;
    // The coarse uplift (m/s) under winds (east, north) at a fine cell, as the
    // downscale interpolates it.
    double coarse_uplift(int fine_cell, const std::vector<float> &wind_east, const std::vector<float> &wind_north) const;
    // The year's prevailing wind at a fine cell (m/s), and the factor its
    // slopes give the year's rain there: what the annual rain and the normals use.
    void year_wind_at(int fine_cell, double &east, double &north) const;
    double year_orographic_factor(int fine_cell) const;
    // The annual temperature and rain at one fine cell, with the same lapse
    // rate and windward/lee adjustment as the Part 2 normals.
    void annual_land_at(int fine_cell, double height_m, double &temp_c, double &rain_mm) const;

private:
    void restore_base();
    // The year's winds for the annual rain: the frozen ones, the annual means, or the live ones.
    const std::vector<float> &year_wind(bool east) const;
    void compute_insolation(double t, double dt, const Orbit &orbit);
    void compute_winds(const Orbit &orbit, const SunState &mid);
    void compute_annual_winds(const Orbit &orbit);  // the year's mean circulation (cached with the sunlight)
    void step_temperature(double dt, const ClimateDrivers &drivers, bool annual);
    void ensure_annual_insolation(const Orbit &orbit);
    void step_moisture(double dt, int sweeps);
    double equilibrium(double absorbed, double forcing, double transport_k, double global_t, double extra_k,
                       double extra_target, double extra_flux, double guess, double swing = 0.0) const;

    ClimateTuning tuning_;
    GridMapping mapping_;
    std::vector<double> coarse_area_km2_;
    std::vector<int> rev_;  // for each neighbor entry c->j, the entry j->c
    std::vector<int> east_nb_, west_nb_;
    std::vector<double> east_dist_, west_dist_;
    std::vector<int> nb6_;
    std::vector<uint8_t> deg_;
    double radius_km_ = 6371.0;

    int circulation_ = kFlowing;
    OceanFlow ocean_flow_;
    // How the ground bends the wind (circulation 1), per coarse cell: what a
    // unit of east and of north wind become, and the breeze the continents add
    // in a summer hemisphere (m/s, before the season's share).
    std::vector<float> bend_ee_, bend_en_, bend_ne_, bend_nn_;  // bend_en_: north wind from an east wind
    std::vector<float> breeze_e_, breeze_n_;
    void update_wind_shape(const Orbit &orbit);
    void refresh_year_winds();
    bool circulation_stale_ = false, circulation_loaded_ = false;
    // The bands' wind at cell c as the ground and the season's breeze leave it.
    void shape_wind(int c, double declination, double &u, double &v, double &aloft_u, double &aloft_v) const;
    std::vector<float> year_wind_u_, year_wind_v_;  // the year's mean winds, shaped
    void update_ocean(const std::vector<float> &elevation, const PlanetParams &params, const Orbit &orbit, bool solve = true);

    // Terrain-derived (recomputed by update_terrain).
    std::vector<float> land_frac_, surface_height_m_, grad_e_, grad_n_, maritime_, current_wm2_;
    std::vector<float> current_u_, current_v_;
    std::vector<float> fine_grad_e_, fine_grad_n_;
    bool locked_ = false;

    // Drivers of the current step.
    Regional regional_;
    std::vector<float> ms_wind_u_, ms_wind_v_;  // the wind that carries the moisture (set with the winds, each step)
    std::vector<float> insol_, wind_u_, wind_v_, rising_, upslope_;
    double transport_k_ = 0.0, forcing_ = 0.0;

    // State.
    std::vector<float> t_ocean_, t_land_, ice_ocean_, snow_land_, moisture_;
    std::vector<float> precip_, rain_base_, rain_rising_, rain_uplift_, rain_cold_;
    std::vector<float> annual_t_ocean_, annual_t_land_, annual_precip_;
    std::vector<float> albedo_o_, albedo_l_, teq_ocean_, teq_land_;
    std::vector<float> swing_ocean_, swing_land_;
    double global_mean_t_ = 15.0;
    bool annual_ = false;

    // Cache of the annual-mean sunlight, keyed on the orbit it came from.
    struct AnnualKey {
        double flux = -1, a = 0, e = 0, tilt = 0, year = 0, sidereal = 0;
        bool locked = false;
        bool operator==(const AnnualKey &o) const {
            return flux == o.flux && a == o.a && e == o.e && tilt == o.tilt && year == o.year &&
                   sidereal == o.sidereal && locked == o.locked;
        }
    };
    AnnualKey annual_key_;
    std::vector<float> annual_insol_, annual_swing_;
    std::vector<float> annual_samples_;  // sunlight at the year's sample points, kAnnualSamples per cell
    // Phase of the yearly cycle of sunlight, as cos and sin: the sunlight
    // runs mean + swing cos(phase - p), phase = 2 pi t / year.
    std::vector<float> annual_phase_c_, annual_phase_s_;
    // The year's mean winds and the rising motion giving its mean rain
    // factor; empty for a locked planet.
    std::vector<float> annual_wind_u_, annual_wind_v_, annual_rising_;
    SunState annual_sun_;  // declination 0; the mean substellar direction when locked

    // The frozen climate (Part 2): the base state's arrays in the order of
    // the state macros, its scalars, the climatological winds, and the
    // recorded seasons (kFrozenSamples x the seasonal fields x the cells).
    std::vector<std::vector<float>> base_;
    double base_global_t_ = 15.0;
    bool base_annual_ = false;
    std::vector<float> base_wind_u_, base_wind_v_;
    std::vector<float> season_;
    std::vector<double> season_global_t_;
    int shown_key_ = -2;
    uint64_t shown_serial_ = 0;
    uint64_t annual_serial_ = 0;

    // Persistent scratch buffers reused across climate ticks.
    std::vector<float> ms_out_rate_, ms_out_total_, ms_evap_, ms_rate_, ms_dry_, ms_cap_;
    std::vector<double> ms_in_coeff6_, ms_inv_loss_, ms_inv_loss_cap_;
    std::vector<int> ms_color_off_, ms_color_order_;
    std::vector<uint8_t> st_need_year_;
    std::vector<float> st_year_wet_;
    std::vector<float> st_sens_o_, st_sens_l_;
    std::vector<int> st_year_cells_;
    std::vector<float> st_year_wet_compact_;
    void fill_cloud_cover(std::vector<float> &cloud) const;
};

}  // namespace societas
