// Rivers and lakes (sprint 6): rain runs downhill and gathers into rivers;
// hollows fill and hold lakes; a river's course can be changed.
#include <algorithm>
#include <cmath>
#include <numeric>
#include <string>

#include "doctest/doctest.h"
#include "societas/climate/climate.h"
#include "societas/hydrology/drainage.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

constexpr double kR = 6371.0;

// A tilted land: high in the north, sinking into a sea in the far south.
std::vector<float> slope_world(const HexGrid &g) {
    std::vector<float> e(g.cell_count());
    for (int c = 0; c < g.cell_count(); ++c) {
        const double z = g.center(c).z;
        e[c] = z > -0.7 ? static_cast<float>(100.0 + 2000.0 * (z + 0.7)) : -2000.0f;
    }
    return e;
}

double total_runoff_km3(const HexGrid &g, const Drainage &d) {
    double sum = 0.0;
    for (const int c : d.order) sum += d.runoff_mm[c] * g.area(c) * kR * kR * 1e-6;
    return sum;
}

double mouths_km3(const Drainage &d) {
    double sum = 0.0;
    for (const int c : d.order)
        if (d.receiver[c] < 0 || !d.land[d.receiver[c]]) sum += d.flow_km3[c];
    return sum;
}

}  // namespace

TEST_CASE("runoff follows the Budyko curve: most rain runs off a wet land, little off a dry one") {
    CHECK(potential_evaporation_mm(0.0) == doctest::Approx(300.0));
    CHECK(potential_evaporation_mm(25.0) == doctest::Approx(1550.0));
    CHECK(potential_evaporation_mm(-10.0) == 0.0);
    // Humid: 2,000 mm of rain, 1,200 mm of potential evaporation sheds about 1,000 mm.
    CHECK(runoff_mm(2000.0, 1200.0) == doctest::Approx(990.0).epsilon(0.03));
    // Semi-arid: 450 mm against 1,100 mm sheds a few tens of mm.
    const double dry = runoff_mm(450.0, 1100.0);
    CHECK(dry > 20.0);
    CHECK(dry < 60.0);
    // No evaporation, everything runs off; no rain, nothing does.
    CHECK(runoff_mm(800.0, 0.0) == doctest::Approx(800.0));
    CHECK(runoff_mm(0.0, 900.0) == 0.0);
    // More rain, more runoff; and runoff answers the rain more strongly where it is dry.
    CHECK(runoff_mm(600.0, 1100.0) > dry);
    CHECK(runoff_elasticity(450.0, 1100.0) > runoff_elasticity(2000.0, 1200.0) + 0.5);
    CHECK(runoff_elasticity(2000.0, 1200.0) >= 1.0);
}

TEST_CASE("rain runs downhill and gathers into rivers that reach the sea") {
    const auto g = HexGrid::get(6);
    const auto elev = slope_world(*g);
    std::vector<float> temp(g->cell_count(), 15.0f), rain(g->cell_count(), 900.0f);
    const Drainage d = build_drainage(*g, elev, 0.0, temp, rain, kR);
    REQUIRE(d.built());
    int land = 0, rivers = 0;
    for (int c = 0; c < g->cell_count(); ++c) {
        if (!d.land[c]) continue;
        ++land;
        const int r = d.receiver[c];
        REQUIRE(r >= 0);
        // Water never runs uphill on the water surface.
        CHECK(d.filled_m[r] <= d.filled_m[c]);
        // Flow only grows downstream (no lakes on this slope).
        if (d.land[r]) CHECK(d.flow_km3[r] >= d.flow_km3[c] - 1e-4f);
        if (d.river(c)) ++rivers;
    }
    CHECK(static_cast<int>(d.order.size()) == land);
    CHECK(rivers > 0);
    // Every drop reaches the sea: what leaves at the mouths is what ran off.
    CHECK(mouths_km3(d) == doctest::Approx(total_runoff_km3(*g, d)).epsilon(1e-4));
    // A cell's order comes before its receiver's.
    std::vector<int> pos(g->cell_count(), -1);
    for (size_t i = 0; i < d.order.size(); ++i) pos[d.order[i]] = static_cast<int>(i);
    for (const int c : d.order)
        if (d.land[d.receiver[c]]) CHECK(pos[c] < pos[d.receiver[c]]);
    // Rivers on a floodplain; none off a river.
    for (int c = 0; c < g->cell_count(); ++c) {
        if (!d.land[c]) continue;
        if (d.river(c)) {
            CHECK(d.floodplain_share(c) >= drainage::kFloodplainMin);
            CHECK(d.floodplain_share(c) <= drainage::kFloodplainMax);
        } else {
            CHECK(d.floodplain_share(c) == 0.0);
        }
    }
}

TEST_CASE("a hollow fills to its rim and holds a lake; in a dry land the lake ends the river") {
    const auto g = HexGrid::get(6);
    auto elev = slope_world(*g);
    // A deep hollow on the slope, 400 km across.
    const Vec3 at = normalize(Vec3{0.3, 0.2, 0.4});
    for (int c = 0; c < g->cell_count(); ++c) {
        const double km = angle_between(g->center(c), at) * kR;
        if (km < 200.0) elev[c] -= static_cast<float>(1500.0 * (1.0 - km / 200.0));
    }
    const int bottom = g->cell_at(at);
    std::vector<float> temp(g->cell_count(), 12.0f), wet(g->cell_count(), 1400.0f);
    const Drainage d = build_drainage(*g, elev, 0.0, temp, wet, kR);
    CHECK(d.filled_m[bottom] > elev[bottom] + 100.0f);
    CHECK(d.lake[bottom] == 1);
    // The wet lake overflows: water leaves it.
    CHECK(d.flow_km3[bottom] > 0.0f);
    CHECK(mouths_km3(d) == doctest::Approx(total_runoff_km3(*g, d)).epsilon(1e-3));
    // The same hollow in a hot, dry land: the lake loses more than it gets.
    std::vector<float> hot(g->cell_count(), 28.0f), dry(g->cell_count(), 300.0f);
    const Drainage arid = build_drainage(*g, elev, 0.0, hot, dry, kR);
    // Find the hollow's outlet path: some cell in the hollow ends with no outflow.
    bool ended = false;
    for (int c = 0; c < g->cell_count(); ++c)
        if (arid.land[c] && angle_between(g->center(c), at) * kR < 200.0 && arid.filled_m[c] - elev[c] > 2.0f &&
            arid.flow_km3[c] == 0.0f)
            ended = true;
    CHECK(ended);
    CHECK(mouths_km3(arid) < total_runoff_km3(*g, arid));
}

TEST_CASE("a changed course moves the river, and a course in a circle is refused") {
    const auto g = HexGrid::get(6);
    const auto elev = slope_world(*g);
    std::vector<float> temp(g->cell_count(), 15.0f), rain(g->cell_count(), 900.0f);
    const Drainage before = build_drainage(*g, elev, 0.0, temp, rain, kR);
    // The biggest river cell far from the sea, sent to another neighbour.
    int best = -1;
    for (int c = 0; c < g->cell_count(); ++c)
        if (before.land[c] && g->center(c).z > 0.0 && (best < 0 || before.flow_km3[c] > before.flow_km3[best])) best = c;
    REQUIRE(best >= 0);
    const int old_to = before.receiver[best];
    int new_to = -1;
    for (int e = g->neighbor_begin(best); e < g->neighbor_end(best); ++e) {
        const int k = g->neighbor(e);
        if (k != old_to && before.land[k] && before.receiver[k] != best && before.filled_m[k] <= before.filled_m[best] + 300.0f) {
            new_to = k;
            break;
        }
    }
    REQUIRE(new_to >= 0);
    const Drainage after = build_drainage(*g, elev, 0.0, temp, rain, kR, {{best, new_to}});
    CHECK(after.receiver[best] == new_to);
    CHECK(after.diversions.size() == 1);
    // The new course carries the river; the old one loses it.
    CHECK(after.flow_km3[new_to] >= before.flow_km3[new_to] + 0.9f * before.flow_km3[best]);
    CHECK(after.flow_km3[old_to] <= before.flow_km3[old_to] - 0.9f * before.flow_km3[best]);
    CHECK(mouths_km3(after) == doctest::Approx(total_runoff_km3(*g, after)).epsilon(1e-4));
    // Sending a cell into one of its own donors would make water run in a circle.
    const int donor = before.donors[before.donor_offsets[best]];
    const Drainage circle = build_drainage(*g, elev, 0.0, temp, rain, kR, {{best, donor}});
    CHECK(circle.diversions.empty());
    CHECK(circle.receiver[best] == old_to);
    // A course to a cell that isn't a neighbour is refused too.
    const Drainage far = build_drainage(*g, elev, 0.0, temp, rain, kR, {{best, (best + 5000) % g->cell_count()}});
    CHECK(far.diversions.empty());
}

TEST_CASE("extra runoff upstream raises the river all the way down") {
    const auto g = HexGrid::get(6);
    const auto elev = slope_world(*g);
    std::vector<float> temp(g->cell_count(), 15.0f), rain(g->cell_count(), 900.0f);
    const Drainage d = build_drainage(*g, elev, 0.0, temp, rain, kR);
    int source = -1;
    for (int c = 0; c < g->cell_count(); ++c)
        if (d.land[c] && g->center(c).z > 0.8) {
            source = c;
            break;
        }
    REQUIRE(source >= 0);
    const FlowChange f = route_extra(d, {{source, 2.0}});
    CHECK(f.at(source) == doctest::Approx(2.0));
    int at = source, steps = 0;
    while (d.land[at]) {
        CHECK(f.at(at) == doctest::Approx(2.0));
        at = d.receiver[at];
        ++steps;
    }
    CHECK(steps > 5);
    CHECK(f.at(at) == 0.0);  // the sea
    // Up the catchment, the source is among the cells that feed its mouth.
    int mouth = source;
    while (d.land[d.receiver[mouth]]) mouth = d.receiver[mouth];
    const auto up = catchment(d, mouth);
    CHECK(std::find(up.begin(), up.end(), source) != up.end());
}

TEST_CASE("rivers on a real planet: they gather from the climate's rain, the same every time") {
    Simulation sim;
    WorldConfig cfg;
    cfg.seed = 1;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    FineClimate f;
    sim.climate().downscale(sim.elevation(), sim.params().ocean_level_m, f);
    const Drainage a = build_drainage(sim.grid(), sim.elevation(), sim.params().ocean_level_m, f.annual_temperature_c,
                                      f.annual_precipitation_mm, sim.params().radius_km);
    const Drainage b = build_drainage(sim.grid(), sim.elevation(), sim.params().ocean_level_m, f.annual_temperature_c,
                                      f.annual_precipitation_mm, sim.params().radius_km);
    CHECK(a.fingerprint() == b.fingerprint());
    int rivers = 0, great = 0;
    double total = 0.0, rain = 0.0;
    for (const int c : a.order) {
        rivers += a.river(c);
        great += a.flow_km3[c] >= drainage::kGreatRiverKm3;
        const double km2 = sim.grid().area(c) * sim.params().radius_km * sim.params().radius_km;
        total += a.runoff_mm[c] * km2;
        rain += a.rain_mm[c] * km2;
    }
    MESSAGE("river cells " << rivers << ", great river cells " << great << ", runoff share " << total / rain);
    CHECK(rivers > 50);
    CHECK(great > 0);
    // Earth: about 35% of the rain on land runs off.
    CHECK(total / rain > 0.15);
    CHECK(total / rain < 0.6);
}

TEST_CASE("water bodies classify by size and salinity, stabilize below rim when arid, shift with climate, and keep islands") {
    const auto g = HexGrid::get(6);
    auto elev = slope_world(*g);
    const Vec3 at = normalize(Vec3{0.3, 0.2, 0.4});
    // Carve a wide, deep basin (radius ~380 km) with a high central island cell.
    for (int c = 0; c < g->cell_count(); ++c) {
        const double km = angle_between(g->center(c), at) * kR;
        if (km < 380.0) elev[c] -= static_cast<float>(1200.0 * (1.0 - km / 380.0));
    }
    const int island = g->cell_at(at);
    const float island_h = elev[island] + 1500.0f;
    elev[island] = island_h;

    // Wet climate: overflows rim -> open freshwater GreatLake with an island sticking out.
    std::vector<float> temp_wet(g->cell_count(), 12.0f), rain_wet(g->cell_count(), 1500.0f);
    const Drainage wet = build_drainage(*g, elev, 0.0, temp_wet, rain_wet, kR);
    REQUIRE(!wet.water_bodies.empty());
    // Find the basin's standing-water body.
    const WaterBody *wet_wb = nullptr;
    for (const WaterBody &wb : wet.water_bodies) {
        if (wb.standing_water() && wb.area_km2 >= drainage::kLargeLakeKm2 &&
            (!wet_wb || wb.area_km2 > wet_wb->area_km2))
            wet_wb = &wb;
    }
    REQUIRE(wet_wb != nullptr);
    CHECK(wet_wb->kind == WaterBodyKind::GreatLake);
    CHECK(!wet_wb->closed);
    CHECK(wet_wb->large());
    CHECK(wet_wb->salinity == 0.0);
    CHECK(wet_wb->outflow_km3 > 0.0);
    // The raised center cell stays dry as an island inside the lake.
    CHECK(wet.lake[island] == 0);
    CHECK(wet.lake_id[island] == -1);
    CHECK(elev[island] > wet_wb->surface_m);

    // Semi-arid climate with moderate rain: stabilizes strictly below rim -> closed salty lake / InlandSea.
    std::vector<float> temp_dry(g->cell_count(), 20.0f), rain_dry(g->cell_count(), 480.0f);
    const Drainage dry = build_drainage(*g, elev, 0.0, temp_dry, rain_dry, kR);
    const WaterBody *dry_wb = nullptr;
    for (const WaterBody &wb : dry.water_bodies) {
        if (wb.standing_water() && (!dry_wb || wb.area_km2 > dry_wb->area_km2))
            dry_wb = &wb;
    }
    REQUIRE(dry_wb != nullptr);
    CHECK(dry_wb->closed);
    CHECK(dry_wb->surface_m < dry_wb->rim_m);
    CHECK(dry_wb->outflow_km3 == 0.0);
    CHECK(dry_wb->salinity >= drainage::kSalinityThreshold);
    if (dry_wb->area_km2 >= drainage::kLargeLakeKm2) {
        CHECK(dry_wb->kind == WaterBodyKind::InlandSea);
        CHECK(dry_wb->large());
    } else {
        CHECK(dry_wb->kind == WaterBodyKind::SaltLake);
        CHECK(!dry_wb->large());
    }
    // Climate shift: wetter climate raises equilibrium level and grows area.
    CHECK(wet_wb->surface_m > dry_wb->surface_m);
    CHECK(wet_wb->area_km2 > dry_wb->area_km2);
    CHECK(wet.fingerprint() != dry.fingerprint());

    // Hyper-arid scorching desert: basin dries into a SaltPan (no standing water).
    std::vector<float> temp_pan(g->cell_count(), 26.0f), rain_pan(g->cell_count(), 220.0f);
    const Drainage arid_pan = build_drainage(*g, elev, 0.0, temp_pan, rain_pan, kR);
    bool has_pan = false;
    for (const WaterBody &wb : arid_pan.water_bodies)
        if (wb.kind == WaterBodyKind::SaltPan) has_pan = true;
    CHECK(has_pan);
}
