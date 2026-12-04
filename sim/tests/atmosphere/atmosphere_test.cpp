#include <cmath>

#include "doctest/doctest.h"
#include "societas/atmosphere/atmosphere.h"
#include "societas/planet/planet.h"

using namespace societas;
using namespace societas::constants;

TEST_CASE("starting pressure follows radius linearly (3.7, Decided)") {
    CHECK(starting_pressure_bar(kMinRadiusKm) == doctest::Approx(0.6));
    CHECK(starting_pressure_bar(kMaxRadiusKm) == doctest::Approx(1.6));
    CHECK(starting_pressure_bar(kEarthRadiusKm) == doctest::Approx(0.84).epsilon(0.005));
    CHECK(starting_pressure_bar(1.0) == doctest::Approx(0.6));  // clamped
}

TEST_CASE("starting composition is Earth-like: 0.04% carbon dioxide, the rest nitrogen, no oxygen") {
    const AtmosphereState s = starting_atmosphere(kEarthRadiusKm);
    const int n2 = gas_index("nitrogen"), co2 = gas_index("carbon_dioxide"), o2 = gas_index("oxygen");
    REQUIRE(n2 >= 0);
    REQUIRE(co2 >= 0);
    REQUIRE(o2 >= 0);
    CHECK(gas_table().size() == 3);
    CHECK(s.partial_bar[n2] == doctest::Approx(0.837).epsilon(0.01));
    CHECK(s.partial_bar[co2] == doctest::Approx(0.000335).epsilon(0.01));
    CHECK(s.partial_bar[o2] == 0.0);
    CHECK(s.total_bar() == doctest::Approx(starting_pressure_bar(kEarthRadiusKm)));
}

TEST_CASE("greenhouse forcing is computed from the state") {
    AtmosphereState ref;
    ref.partial_bar = {0.78, 280e-6, 0.21};
    const Greenhouse g0 = compute_greenhouse(ref);
    CHECK(g0.gas_forcing_wm2 == doctest::Approx(0.0).epsilon(1e-6));
    CHECK(std::fabs(g0.pressure_forcing_wm2) < 0.2);

    // Doubling CO2 adds about 3.7 W/m^2.
    AtmosphereState doubled = ref;
    doubled.partial_bar[1] *= 2.0;
    CHECK(compute_greenhouse(doubled).gas_forcing_wm2 == doctest::Approx(3.7).epsilon(0.01));

    // The default start is close to the reference (thinner air, a little more CO2),
    // and more pressure adds warming.
    const Greenhouse start = compute_greenhouse(starting_atmosphere(kEarthRadiusKm));
    CHECK(std::fabs(start.forcing_wm2) < 2.0);
    const Greenhouse big = compute_greenhouse(starting_atmosphere(kMaxRadiusKm));
    CHECK(big.forcing_wm2 > start.forcing_wm2);
    CHECK(big.heat_transport_factor > start.heat_transport_factor);

    // No carbon dioxide stays finite.
    AtmosphereState none = ref;
    none.partial_bar[1] = 0.0;
    CHECK(std::isfinite(compute_greenhouse(none).forcing_wm2));
}

TEST_CASE("sources and sinks act on geological time only") {
    AtmosphereState s = starting_atmosphere(kEarthRadiusKm);
    const AtmosphereState start = s;
    AtmosphereInputs in;
    in.mean_temperature_c = 25.0;  // a warm planet: weathering outpaces volcanoes
    step_atmosphere(s, in, 100.0);  // a century
    CHECK(s.total_bar() == doctest::Approx(start.total_bar()).epsilon(1e-4));
    for (int i = 0; i < 100; ++i) step_atmosphere(s, in, 1e5);  // ten million years
    const int co2 = gas_index("carbon_dioxide");
    CHECK(s.partial_bar[co2] < 0.8 * start.partial_bar[co2]);
    CHECK(s.partial_bar[co2] >= 0.0);
}
