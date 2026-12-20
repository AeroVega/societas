#pragma once
#include <cstdint>
#include <vector>

#include "societas/grid/hex_grid.h"

namespace societas {

// Rivers and lakes (sprint 6): where the rain goes once it has fallen.
//
// Rules of thumb, not hydrology (design notes, "Simulation model"): water
// runs to the lowest neighbour; a hollow fills to the height of its lowest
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
constexpr double kFuOmega = 2.6;           // the Budyko curve's shape (Fu's parameter; 2.6 is a common global fit)
constexpr double kFillStepM = 0.01;        // the slope given to filled hollows, so they drain to their rim
constexpr double kFloodplainMin = 0.03, kFloodplainMax = 0.25;  // share of a river cell that is floodplain
}  // namespace drainage

// Classification of connected standing-water bodies and dry salt pans.
// Size + salinity determine the kind; size alone (area_km2 >= kLargeLakeKm2)
// determines waves and full harbors.
enum class WaterBodyKind : uint8_t {
    None = 0,
    Lake,       // small, fresh
    SaltLake,   // small, salty
    GreatLake,  // large, fresh
    InlandSea,  // large, salty
    SaltPan,    // closed arid hollow too shallow to hold standing water
};

struct WaterBody {
    int32_t id = -1;
    WaterBodyKind kind = WaterBodyKind::None;
    bool closed = false;          // endorheic: equilibrium sits below the spill rim
    double surface_m = 0.0;       // equilibrium water surface elevation (m)
    double floor_m = 0.0;         // lowest cell elevation inside the body (m)
    double rim_m = 0.0;           // lowest spill rim elevation of the depression (m)
    double area_km2 = 0.0;        // total submerged surface area (km2)
    double volume_km3 = 0.0;      // submerged water volume (km3)
    double max_depth_m = 0.0;     // surface_m - floor_m
    double mean_depth_m = 0.0;    // area-weighted mean depth (m)
    double salinity = 0.0;        // 0.0 (fresh) .. 1.0 (hypersaline / salt pan)
    double inflow_km3 = 0.0;      // annual land inflow into the body (km3/yr)
    double evap_km3 = 0.0;        // annual net evaporation loss (km3/yr)
    double outflow_km3 = 0.0;     // annual outflow spilling past the rim (km3/yr; 0 if closed)
    int32_t outlet_cell = -1;     // rim cell where water spills (or lowest cell if closed)
    std::vector<int32_t> cells;   // submerged cells (or pan floor cells for SaltPan)

    bool standing_water() const { return kind != WaterBodyKind::None && kind != WaterBodyKind::SaltPan; }
    bool large() const { return standing_water() && area_km2 >= drainage::kLargeLakeKm2; }
    bool salty() const { return kind == WaterBodyKind::SaltLake || kind == WaterBodyKind::InlandSea || kind == WaterBodyKind::SaltPan; }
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
};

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
    std::vector<uint8_t> salt_pan;  // 1 where a dry closed arid hollow holds a salt pan
    std::vector<uint8_t> land;  // 1 above the sea
    std::vector<int32_t> lake_id;  // index into water_bodies, or -1 outside standing water / salt pan
    std::vector<float> lake_surface_m;  // water surface elevation for submerged lake cells (m)
    std::vector<WaterBody> water_bodies;  // connected lakes, inland seas, and salt pans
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
