#pragma once
#include <cstdint>
#include <utility>
#include <vector>

#include "societas/grid/hex_grid.h"

namespace societas {

// Rivers and lakes (sprint 6): where the rain goes once it has fallen.
//
// Rules of thumb, not hydrology (design notes, "Simulation model"): water
// runs downhill to a neighbour; a hollow fills to the height of its lowest
// rim and spills over it, so every drop on land finds the sea through its
// lakes. How much of the rain runs off follows the Budyko curve (Fu's form):
// in a wet, cool land most rain runs off; in a hot, dry one nearly all of it
// evaporates. Rivers are where enough runoff has gathered. A lake in a hot,
// dry hollow loses its water to the air, and its river ends there.
//
// Facts first: on Earth about 35% of the rain on land runs off (40,000 km3
// of 110,000 km3 a year); a humid land with 2,000 mm of rain sheds about
// 1,000 mm, a semi-arid one with 450 mm about 20 to 50 mm. Potential
// evaporation runs from about 250 mm a year in cold lands to 1,500 mm and
// more in hot ones.
//
// The layer works on the display grid (about 28 km cells for an Earth-sized
// planet) from the climate's normals, so a river's course follows the land
// the player built. A cell's flow direction can be overridden (a diversion),
// and the flow is then recomputed from the directions: sprint 7's river tool
// sets diversions.
namespace drainage {
constexpr double kRiverKm3 = 1.5;          // normal flow that makes a river (about 50 m3/s)
constexpr double kGreatRiverKm3 = 40.0;
constexpr double kLakeDepthM = 2.0;        // a hollow filled at least this deep can hold a lake
constexpr double kLargeLakeKm2 = 25000.0;  // size threshold for Great Lakes, Inland Seas, waves, and full harbors
constexpr double kSalinityThreshold = 0.5; // salinity >= 0.5 classifies a water body as salty (SaltLake / InlandSea)
constexpr double kSaltLakeRainMm = 500.0;  // a lake in country drier than this turns salt, and its shore gives salt
constexpr double kFuOmega = 2.6;           // the Budyko curve's shape (Fu's parameter; 2.6 is a common global fit)
// Which lower neighbour takes a cell's water (hydrology/flood.h, wander): how unevenly the ground below a
// cell's size draws its neighbours' water, and the draw of that unevenness.
constexpr double kWander = 1.0;
constexpr uint64_t kWanderSeed = 0;
constexpr double kFloodplainMin = 0.03, kFloodplainMax = 0.25;  // share of a river cell that is floodplain
}  // namespace drainage

// A water body: connected lake cells (Drainage::lake), classified for the view
// and for boats. Size + salinity determine the kind; size alone
// (area_km2 >= kLargeLakeKm2) determines waves and full harbors.
enum class WaterBodyKind : uint8_t {
    None = 0,
    Lake,       // small, fresh
    SaltLake,   // small, salty
    GreatLake,  // large, fresh
    InlandSea,  // large, salty
};

struct WaterBody {
    int32_t id = -1;
    WaterBodyKind kind = WaterBodyKind::None;
    bool closed = false;          // endorheic: the air takes all that flows in
    double surface_m = 0.0;       // water surface elevation (m): the hollow's spill level
    double floor_m = 0.0;         // lowest cell elevation inside the body (m)
    double rim_m = 0.0;           // lowest spill rim elevation of the depression (m)
    double area_km2 = 0.0;        // total submerged surface area (km2)
    double volume_km3 = 0.0;      // submerged water volume (km3)
    double max_depth_m = 0.0;     // surface_m - floor_m
    double mean_depth_m = 0.0;    // area-weighted mean depth (m)
    double salinity = 0.0;        // 0.0 (fresh), 0.5 (salty) .. 1.0 (hypersaline)
    double inflow_km3 = 0.0;      // annual land inflow into the body (km3/yr)
    double evap_km3 = 0.0;        // annual net evaporation loss (km3/yr)
    double outflow_km3 = 0.0;     // annual outflow leaving the body (km3/yr; 0 if closed)
    int32_t outlet_cell = -1;     // the cell whose water leaves the body
    std::vector<int32_t> cells;   // the lake cells

    bool large() const { return kind != WaterBodyKind::None && area_km2 >= drainage::kLargeLakeKm2; }
    bool salty() const { return kind == WaterBodyKind::SaltLake || kind == WaterBodyKind::InlandSea; }
};

// Potential evaporation, mm a year, from the annual mean temperature: a
// rule of thumb, about 300 mm at 0 C, 800 mm at 10 C and 1,550 mm at 25 C,
// none below -6 C (real: 300 to 400 mm in boreal lands, 600 to 800 in
// temperate ones, 1,400 to 1,700 in the tropics, more in hot deserts).
double potential_evaporation_mm(double annual_c);
// Runoff, mm a year, from rain and potential evaporation (Fu's form of the
// Budyko curve): rain times ((1 + phi^w)^(1/w) - phi), phi = PET / rain.
double runoff_mm(double rain_mm, double pet_mm);
// How strongly runoff follows the rain: d ln(runoff) / d ln(rain). About
// 1.3 in a humid land, 3 and more in a dry one.
double runoff_elasticity(double rain_mm, double pet_mm);

// A changed course: `cell` drains to `to` (one of its neighbours) instead of
// its lowest neighbour.
struct Diversion {
    int32_t cell = -1;
    int32_t to = -1;
    bool operator==(const Diversion &o) const { return cell == o.cell && to == o.to; }
    bool operator!=(const Diversion &o) const { return !(*this == o); }
};

// The diversions drainage is built with: those of the courses the player cut (`guides`) that still run
// downhill on this land, then `also`, which wins where both name a cell. Water follows a cut course only
// while it can: raise ground across it and it finds its own way again.
std::vector<Diversion> with_guides(const std::vector<Diversion> &guides, const std::vector<float> &elevation,
                                   const std::vector<Diversion> &also = {});

// Puts a newly cut course, cell by cell, among the guides: it replaces what they said of its cells.
void follow_course(std::vector<Diversion> &guides, const std::vector<std::pair<int32_t, int32_t>> &course);

struct Drainage {
    int cells = 0;
    // Where each cell's water goes: a neighbour, or -1 for the sea (and for
    // sea cells themselves).
    std::vector<int32_t> receiver;
    // The water surface: the land with its hollows filled to their rims.
    std::vector<float> filled_m;
    // Land cells, every cell before the cell it drains to.
    std::vector<int32_t> order;
    // Per cell in a normal year: rain, potential evaporation and runoff (mm),
    // and the flow leaving the cell (km3 a year, after a lake's evaporation).
    std::vector<float> rain_mm, pet_mm, runoff_mm, flow_km3;
    std::vector<uint8_t> lake;  // 1 where water stands in a hollow
    std::vector<uint8_t> land;  // 1 above the sea
    std::vector<int32_t> lake_id;  // index into water_bodies, or -1 off the lakes
    std::vector<WaterBody> water_bodies;  // connected lakes and inland seas
    // Each cell's catchment (itself and all it gathers from): its area, its
    // mean rain and potential evaporation, and where its runoff comes from
    // (the runoff-weighted mean direction), so a river's year can follow the
    // weather over its whole catchment.
    std::vector<float> basin_km2, basin_rain_mm, basin_pet_mm;
    std::vector<float> basin_x, basin_y, basin_z;
    Vec3 basin_dir(int c) const { return normalize(Vec3{basin_x[c], basin_y[c], basin_z[c]}); }
    // The cells draining into each cell (compressed rows).
    std::vector<int32_t> donor_offsets, donors;
    std::vector<Diversion> diversions;  // as applied

    bool built() const { return cells > 0; }
    bool river(int c) const { return flow_km3[c] >= drainage::kRiverKm3; }
    const WaterBody *water_body_at(int c) const {
        if (c < 0 || c >= static_cast<int>(lake_id.size())) return nullptr;
        const int32_t id = lake_id[c];
        return (id >= 0 && id < static_cast<int32_t>(water_bodies.size())) ? &water_bodies[id] : nullptr;
    }
    bool large_lake(int c) const {
        const WaterBody *wb = water_body_at(c);
        return wb && wb->large();
    }
    bool salt_lake(int c) const {
        const WaterBody *wb = water_body_at(c);
        return wb && wb->salty();
    }
    // The share of a cell that is floodplain: none off a river, more on a big one.
    double floodplain_share(int c) const;
    // Larger catchments average away more of a local rain anomaly.
    double weather_scale(int c) const;
    // Flow relative to a normal year under the catchment's rain factor.
    double relative_flow(int c, double rain_factor) const;
    uint64_t fingerprint() const;
    mutable uint64_t cached_fingerprint_ = 0;
};

// A reach is the directed receiver edge of a district. Radii and elevations
// are real-scale even when the visual ribbon is widened for the diorama.
enum class RiverPassage : uint8_t { Dry, Shallow, Rapids, Open, Lake, Mouth };
struct RiverReach {
    RiverPassage passage = RiverPassage::Dry;
    double depth_m = 0.0;
    double slope_m_per_km = 0.0;
    bool navigable() const { return passage == RiverPassage::Open || passage == RiverPassage::Lake; }
};
RiverReach river_reach(const Drainage &d, const std::vector<float> &elevation, int cell, double length_km,
                       double flow_ratio);

// The share of a cell that is floodplain with a river of this flow through it.
double floodplain_share_for(double flow_km3);

// Builds the drainage from the land, the sea level and the climate's normals
// (annual mean temperature and rain per cell). Diversions that are not to a
// neighbour, or that would make water run in a circle, are skipped.
Drainage build_drainage(const HexGrid &grid, const std::vector<float> &elevation, double ocean_level_m,
                        const std::vector<float> &normal_temp_c, const std::vector<float> &normal_rain_mm,
                        double radius_km, const std::vector<Diversion> &diversions = {});

// One erosion pulse. Transport sediment by volume along the existing rivers.
void erode_land(const HexGrid &grid, const Drainage &d, const std::vector<float> &temperature,
                std::vector<float> &height, double sea_m, double max_height_m);

// Every cell upstream of `cell` (itself included), in no particular order.
std::vector<int32_t> catchment(const Drainage &d, int cell, size_t limit = 400000);

// Extra flow down the rivers from extra runoff: `extra_km3[c]` more water
// leaving cell c's land in a year, carried down to the sea. Returns the
// cells it passes and the extra flow out of each.
struct FlowChange {
    std::vector<int32_t> cells;
    std::vector<float> km3;
    double at(int cell) const;  // 0 where it doesn't pass
};
FlowChange route_extra(const Drainage &d, const std::vector<std::pair<int32_t, double>> &extra_km3);

}  // namespace societas
