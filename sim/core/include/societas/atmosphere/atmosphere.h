#pragma once
#include <string>
#include <vector>

namespace societas {

// The atmosphere layer (technical design 3.7). State is a partial pressure per
// gas in bar. The gas list is data: adding a gas means adding a row to
// gas_table(), not changing the layer.
struct GasSpec {
    std::string name;
    double molar_mass_g;
    double start_fraction;          // share of the starting total pressure
    double forcing_wm2_per_ln;      // greenhouse forcing per e-fold of partial pressure
    double reference_bar;           // partial pressure at which its forcing is zero
    double floor_bar;               // keeps the logarithm finite near zero
    double outgassing_bar_per_myr;  // geological source (fixed stand-in in the slice)
    double weathering_bar_per_myr;  // sink scale at the reference climate
};

const std::vector<GasSpec> &gas_table();
int gas_index(const std::string &name);  // -1 if absent

// Total starting pressure: linear in radius, 0.6 bar (Mars-sized) to 1.6 bar (2.5x Earth). Decided.
double starting_pressure_bar(double radius_km);

struct AtmosphereState {
    std::vector<double> partial_bar;  // one per gas_table() row
    double total_bar() const;
};

AtmosphereState starting_atmosphere(double radius_km);

// Inputs from other layers, read with a one-step lag (3.7).
struct AtmosphereInputs {
    double escape_velocity_kms = 11.2;
    double relative_sunlight = 1.0;     // orbit-mean sunlight / Earth's
    double mean_temperature_c = 15.0;   // previous climate step
    double volcanism = 1.0;             // geology stand-in, 1 = Earth-like
    double biology = 0.0;               // no life in milestone 1
};

// Advances sources and sinks. Rates are geological (bar per million years),
// so nothing visible happens at the slice's time speeds; the structure is in
// place for later milestones.
void step_atmosphere(AtmosphereState &state, const AtmosphereInputs &in, double dt_years);

// What the climate layer receives.
struct Greenhouse {
    double total_bar = 0.0;
    double gas_forcing_wm2 = 0.0;       // sum of the per-gas log forcings
    double pressure_forcing_wm2 = 0.0;  // pressure broadening, relative to 1 bar
    double forcing_wm2 = 0.0;           // total: gas + pressure
    double heat_transport_factor = 1.0; // thicker air carries more heat
    std::vector<double> per_gas_wm2;
};

// Reference atmosphere for the forcing scale: 1 bar total with 280 ppm CO2,
// the pre-industrial Earth the climate model is calibrated against.
Greenhouse compute_greenhouse(const AtmosphereState &state);

}  // namespace societas
