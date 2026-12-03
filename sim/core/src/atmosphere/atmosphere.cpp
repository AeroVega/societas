#include "societas/atmosphere/atmosphere.h"

#include <algorithm>
#include <cmath>

#include "societas/planet/planet.h"

namespace societas {

namespace {
constexpr double kPressureForcingPerLn = 8.0;  // W/m^2 per e-fold of total pressure
}

const std::vector<GasSpec> &gas_table() {
    // Starting composition is Earth-like: 0.04% carbon dioxide (Earth's share
    // today), the rest nitrogen, no oxygen (3.7). CO2 forcing uses the
    // standard 5.35 ln(C/C0) fit with C0 = 280 ppm of 1 bar.
    static const std::vector<GasSpec> table = {
        {"nitrogen", 28.014, 0.9996, 0.0, 0.78, 1e-6, 0.0, 0.0},
        {"carbon_dioxide", 44.01, 0.0004, 5.35, 280e-6, 1e-6, 0.04, 0.12},
        {"oxygen", 31.998, 0.0, 0.0, 0.21, 1e-6, 0.0, 0.0},
    };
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

void step_atmosphere(AtmosphereState &state, const AtmosphereInputs &in, double dt_years) {
    const auto &table = gas_table();
    const double dt_myr = dt_years * 1e-6;
    // Thermal escape: stronger with more sunlight and lower escape velocity.
    // Negligible for an Earth-sized planet; meaningful only for small, hot ones.
    const double escape = 1e-3 * in.relative_sunlight * std::exp(-std::pow(in.escape_velocity_kms / 5.0, 2.0));
    for (size_t i = 0; i < table.size(); ++i) {
        const GasSpec &g = table[i];
        double &p = state.partial_bar[i];
        const double source = g.outgassing_bar_per_myr * in.volcanism;
        // Silicate weathering: faster when warmer (carbonate-silicate thermostat).
        const double weathering = g.weathering_bar_per_myr * std::sqrt(std::max(p, 0.0) / 0.025) *
                                  std::exp((in.mean_temperature_c - 15.0) / 13.7);
        const double loss = escape * p;
        p = std::max(0.0, p + (source - weathering - loss) * dt_myr);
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
