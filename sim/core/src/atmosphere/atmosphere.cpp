#include "societas/atmosphere/atmosphere.h"

#include <algorithm>
#include <cmath>

#include "societas/planet/planet.h"

namespace societas {

namespace {
constexpr double kPressureForcingPerLn = 8.0;  // W/m^2 per e-fold of total pressure
constexpr double kStartCo2Fraction = 0.0004;   // Earth's share today (3.7, Decided)

// Carbonate-silicate balance (3.7). Facts first: Earth's volcanoes and
// ridges outgas about 0.26 Gt of CO2 a year (Gerlach 2011; estimates run
// from 0.13 to 0.44), and one ppm of CO2 is about 7.8 Gt, so the source is
// about 0.04 bar per million years. In steady state silicate weathering
// removes the same amount. The weathering law is calibrated so that the
// default planet's start is that steady state: at its CO2 and its global
// annual mean temperature, the sink equals the source.
constexpr double kVolcanicCo2BarPerMyr = 0.04;
constexpr double kWeatheringRefC = 15.45;  // the default planet's global annual mean in the annual mode
// The ocean holds most of the carbon the air exchanges with it. On these
// timescales, after the sea floor's carbonate has dissolved back, only about
// 7 to 10% of added CO2 stays airborne (Archer 2005), so a change in the air
// needs about 12 times as much carbon. That buffer gives the thermostat its
// real e-folding time of a few hundred thousand years (about 240,000 years
// in Earth-system models, Colbourn et al. 2015); the model measures about
// 250,000 years on the default planet.
constexpr double kCo2OceanBuffer = 12.0;
}  // namespace

const std::vector<GasSpec> &gas_table() {
    // Starting composition is Earth-like: 0.04% carbon dioxide (Earth's share
    // today), the rest nitrogen, no oxygen (3.7). CO2 forcing uses the
    // standard 5.35 ln(C/C0) fit with C0 = 280 ppm of 1 bar.
    static const std::vector<GasSpec> table = [] {
        const double co2_ref = kStartCo2Fraction * starting_pressure_bar(constants::kEarthRadiusKm);
        return std::vector<GasSpec>{
            {"nitrogen", 28.014, 1.0 - kStartCo2Fraction, 0.0, 0.78, 1e-6, 0.0, 0.0, 1.0, 15.0, 1.0},
            {"carbon_dioxide", 44.01, kStartCo2Fraction, 5.35, 280e-6, 1e-6, kVolcanicCo2BarPerMyr,
             kVolcanicCo2BarPerMyr, co2_ref, kWeatheringRefC, kCo2OceanBuffer},
            {"oxygen", 31.998, 0.0, 0.0, 0.21, 1e-6, 0.0, 0.0, 1.0, 15.0, 1.0},
        };
    }();
    return table;
}

int gas_index(const std::string &name) {
    const auto &t = gas_table();
    for (size_t i = 0; i < t.size(); ++i)
        if (t[i].name == name) return static_cast<int>(i);
    return -1;
}

double starting_pressure_bar(double radius_km) {
    using namespace constants;
    const double r = std::clamp(radius_km, kMinRadiusKm, kMaxRadiusKm);
    return 0.6 + (r - kMinRadiusKm) / (kMaxRadiusKm - kMinRadiusKm) * (1.6 - 0.6);
}

double AtmosphereState::total_bar() const {
    double s = 0.0;
    for (double p : partial_bar) s += p;
    return s;
}

AtmosphereState starting_atmosphere(double radius_km) {
    AtmosphereState s;
    const double total = starting_pressure_bar(radius_km);
    for (const auto &g : gas_table()) s.partial_bar.push_back(total * g.start_fraction);
    return s;
}

namespace {
// Weathering coefficient k at temperature t_c, so that the sink is k sqrt(p).
double weathering_coefficient(const GasSpec &g, double t_c) {
    if (g.weathering_bar_per_myr <= 0.0) return 0.0;
    const double t = std::isfinite(t_c) ? std::clamp(t_c, -150.0, 250.0) : g.weathering_ref_c;
    return g.weathering_bar_per_myr / std::sqrt(g.weathering_ref_bar) *
           std::exp((t - g.weathering_ref_c) / kWeatheringTempScaleK);
}
}  // namespace

double weathering_rate(const GasSpec &gas, double p_bar, double t_c) {
    return weathering_coefficient(gas, t_c) * std::sqrt(std::max(p_bar, 0.0));
}

void step_atmosphere(AtmosphereState &state, const AtmosphereInputs &in, double dt_years) {
    if (!(dt_years > 0.0)) return;
    const auto &table = gas_table();
    const double dt_myr = dt_years * 1e-6;
    // Thermal escape: stronger with more sunlight and lower escape velocity.
    // Negligible for an Earth-sized planet; meaningful only for small, hot ones.
    const double escape = 1e-3 * in.relative_sunlight * std::exp(-std::pow(in.escape_velocity_kms / 5.0, 2.0));
    for (size_t i = 0; i < table.size(); ++i) {
        const GasSpec &g = table[i];
        double &p = state.partial_bar[i];
        if (!std::isfinite(p) || p < 0.0) p = 0.0;
        const double source = g.outgassing_bar_per_myr * std::max(in.volcanism, 0.0);
        const double k = weathering_coefficient(g, in.mean_temperature_c) * std::clamp(in.weathering, 0.0, 1.0);
        // Backward Euler on dp/dt = (source - k sqrt(p) - escape p) / buffer,
        // solved for u = sqrt(p_next):  (1 + h escape) u^2 + h k u - (p + h source) = 0.
        // The positive root always exists, so the step never overshoots below zero.
        const double h = dt_myr / std::max(g.ocean_buffer, 1.0);
        const double a = 1.0 + h * escape, b = h * k, c = p + h * source;
        const double u = c > 0.0 ? 2.0 * c / (b + std::sqrt(b * b + 4.0 * a * c)) : 0.0;
        double next = u * u;
        // The temperature lags by one step; cap the change so a huge step far
        // from balance cannot swing past it.
        next = std::clamp(next, p * std::exp(-kMaxLogChangePerStep),
                          std::max(p, g.floor_bar) * std::exp(kMaxLogChangePerStep));
        p = next;
    }
}

Greenhouse compute_greenhouse(const AtmosphereState &state) {
    Greenhouse g;
    const auto &table = gas_table();
    g.total_bar = state.total_bar();
    g.per_gas_wm2.resize(table.size(), 0.0);
    for (size_t i = 0; i < table.size(); ++i) {
        const GasSpec &spec = table[i];
        if (spec.forcing_wm2_per_ln == 0.0) continue;
        const double p = state.partial_bar[i];
        g.per_gas_wm2[i] = spec.forcing_wm2_per_ln * std::log((p + spec.floor_bar) / (spec.reference_bar + spec.floor_bar));
        g.gas_forcing_wm2 += g.per_gas_wm2[i];
    }
    g.pressure_forcing_wm2 = kPressureForcingPerLn * std::log(std::max(g.total_bar, 1e-3) / 1.0);
    g.forcing_wm2 = g.gas_forcing_wm2 + g.pressure_forcing_wm2;
    g.heat_transport_factor = std::sqrt(std::max(g.total_bar, 1e-3));
    return g;
}

}  // namespace societas
