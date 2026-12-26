#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/sim/fine_relief.h"
#include "societas/util/vec3.h"

namespace societas {

// The shapes the worldbuilding tools leave (Reimagine Part One): craters,
// volcanoes, and what the terrain tools carve and build. Each is a function of
// position and a seed, given to apply_relief, which hands the cells their mean
// and the fine relief the rest.

// --- Sculpting ------------------------------------------------------------------

// One dab of the sculpting hand. The first five are the brush of old.
enum class SculptMode : int32_t { Raise = 0, Lower = 1, Smooth = 2, Roughen = 3, Flatten = 4 };
constexpr int32_t kLastSculptMode = 4;
// Shaping along a drawn path.
enum class PathTool : int32_t { Valley = 0, Ridge = 1, River = 2, Strait = 3, LandBridge = 4 };
constexpr int32_t kLastPathTool = 4;
// Shaping an area at a place.
enum class AreaTool : int32_t { Basin = 0, Plateau = 1, Delta = 2, Weather = 3 };
constexpr int32_t kLastAreaTool = 3;

namespace shaping {
constexpr double kMinRadiusKm = 8.0, kMaxRadiusKm = 4000.0;
constexpr double kFineSculptKm = 160.0;   // a broader dab has nothing the cells cannot hold
constexpr double kMinPathHalfKm = 4.0, kMaxPathHalfKm = 200.0;
constexpr size_t kMaxPathPoints = 64;
constexpr double kMaxStepM = 6000.0;
}  // namespace shaping

struct SculptDab {
    SculptMode mode = SculptMode::Raise;
    Vec3 center{0.0, 0.0, 1.0};
    double radius_km = 100.0;
    double strength = 100.0;  // metres (Raise, Lower, Roughen), or a share of the way, 0 to 1 (Smooth, Flatten)
    double hardness = 0.0;    // 0: a soft hill, 1: a flat top with steep edges
    double level_m = 0.0;     // Flatten: the elevation asked for
};
// How strongly a brush of this hardness works at t (0 the centre, 1 its edge).
double brush_weight(double t, double hardness);

ReliefEdit sculpt(const HexGrid &grid, double planet_radius_km, std::vector<float> &elevation, FineRelief &fine,
                  const SculptDab &dab, const ReliefLimits &limits);

struct PathOrder {
    PathTool tool = PathTool::Valley;
    std::vector<Vec3> points;
    double half_km = 15.0;
    double amount_m = 400.0;  // a valley's, river's or strait's depth, a ridge's height; a land bridge's height over the sea
    uint64_t seed = 0;
};
// The cells a drawn path runs through once its corners are smoothed, each next to the last.
std::vector<int32_t> path_cells(const HexGrid &grid, const std::vector<Vec3> &points);
// A river's path also gives the course it cut (`course`): cell by cell, down to the sea.
ReliefEdit shape_path(const HexGrid &grid, double planet_radius_km, std::vector<float> &elevation, FineRelief &fine,
                      const PathOrder &order, double sea_m, const ReliefLimits &limits,
                      std::vector<std::pair<int32_t, int32_t>> *course = nullptr);

struct AreaOrder {
    AreaTool tool = AreaTool::Basin;
    Vec3 center{0.0, 0.0, 1.0};
    double radius_km = 120.0;
    double amount_m = 600.0;  // a basin's depth, a plateau's height, a delta's reach is its radius
    double hardness = 0.5;
    uint64_t seed = 0;
};
ReliefEdit shape_area(const HexGrid &grid, double planet_radius_km, std::vector<float> &elevation, FineRelief &fine,
                      const AreaOrder &order, double sea_m, const ReliefLimits &limits);

// The seed an order draws its unevenness from: one for the order and for its preview.
uint64_t shape_seed(uint64_t world_seed, uint64_t next_id);
// Bounds an order to what the tools allow; false when there is no line to speak of.
bool canonical_path(PathOrder &order, double planet_radius_km);
void canonical_area(AreaOrder &order);

// --- Impacts --------------------------------------------------------------------

enum class ImpactorKind : int32_t { Stone = 0, Iron = 1, Ice = 2 };
constexpr int32_t kLastImpactorKind = 2;

struct Impactor {
    ImpactorKind kind = ImpactorKind::Stone;
    double diameter_km = 10.0;
    double speed_kms = 20.0;
    double angle_deg = 45.0;   // from the horizontal
    double heading_rad = 0.0;  // the way it travels over the ground, from east toward north
};
namespace impact {
constexpr double kMinDiameterKm = 0.8, kMaxDiameterKm = 250.0;
constexpr double kMinSpeedKms = 5.0, kMaxSpeedKms = 72.0;
constexpr double kMinAngleDeg = 8.0, kMaxAngleDeg = 90.0;
}  // namespace impact

// What an impact does, from its size (preview and act read the same plan).
// Scaling: Collins, Melosh and Marcus (2005), "Earth Impact Effects Program".
struct ImpactPlan {
    double energy_mt = 0.0;     // megatons of TNT
    double transient_km = 0.0;
    double crater_km = 0.0;     // final rim-to-rim diameter
    double depth_m = 0.0;       // rim crest to floor
    double rim_m = 0.0;         // the rim's height over the land around
    double ejecta_km = 0.0;     // how far the thick ejecta reach
    double stretch = 1.0;       // length over width (only grazing impacts leave long craters)
    double uplift_m = 0.0;      // the central peak or peak ring
    bool complex = false, peak_ring = false;
    double dust_wm2 = 0.0;      // sunlight lost at first to dust and soot
    double heat_wm2 = 0.0;      // the longer warm pulse from steam and baked rock
    double water_m = 0.0;       // brought by an icy body (global layer)
    double co2_bar = 0.0;       // baked out of the rock
    int severity = 0;           // 0 local, 1 regional, 2 continental, 3 global, 4 world-changing
};
ImpactPlan plan_impact(const Impactor &body, double planet_radius_km, double gravity_ms2, bool in_sea);
const char *severity_name(int severity);

ReliefEdit make_crater(const HexGrid &grid, double planet_radius_km, std::vector<float> &elevation, FineRelief &fine,
                       const Vec3 &at, const ImpactPlan &plan, double heading_rad, uint64_t seed,
                       const ReliefLimits &limits);
// How thickly the bright ejecta and their rays lie at a direction, 0 to 1.
double ejecta_share(const Vec3 &dir, const Vec3 &at, double planet_radius_km, const ImpactPlan &plan,
                    double heading_rad, uint64_t seed);

// --- Volcanoes ------------------------------------------------------------------

enum class VolcanoForm : int32_t { Shield = 0, Cone = 1, Caldera = 2, LavaField = 3 };
constexpr int32_t kLastVolcanoForm = 3;

struct VolcanoShape {
    VolcanoForm form = VolcanoForm::Shield;
    Vec3 at{0.0, 0.0, 1.0};
    double radius_km = 60.0;
    double height_m = 2500.0;
    uint64_t seed = 0;
};
namespace volcano {
constexpr double kMinRadiusKm = 12.0, kMaxRadiusKm = 400.0;
constexpr double kMinHeightM = 200.0, kMaxHeightM = 9000.0;
constexpr double kSheetRadiusKm = 450.0;  // wider floods are laid on the cells alone
}  // namespace volcano
// The mountain's height at a direction with a share `built` (0 to 1) of its lava out.
double volcano_height_m(const VolcanoShape &v, double planet_radius_km, const Vec3 &dir, double built);
double volcano_reach_km(const VolcanoShape &v);
// Adds what erupted between two shares.
ReliefEdit grow_volcano(const HexGrid &grid, double planet_radius_km, std::vector<float> &elevation, FineRelief &fine,
                        const VolcanoShape &v, double from, double to, const ReliefLimits &limits);

}  // namespace societas
