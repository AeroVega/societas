#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

// Tectonics and volcanism ("Restless Ground"). The planet's crust is a few
// rigid plates that move over the mantle; where they meet, the ground is
// built up, torn apart or ground sideways, and that is where its volcanoes
// and earthquakes are. In Part 1 the player edits the plates (pushes one in a
// new direction, splits one, welds two together, sets a mantle plume beneath
// the crust), and while time runs the boundaries rework the terrain. At the
// commit the plates freeze with the rest of the planet, and in Part 2 their
// volcanoes and faults are the people's ground: rich ash soils, rare
// eruptions and earthquakes, and the great eruptions behind volcanic winters.
//
// Facts first (the decision log has each number and its bend):
// - Earth has seven large and about a dozen small plates, moving at 20 to
//   100 mm a year (a plate's motion is a rotation about a pole: at the
//   surface, velocity = spin x position).
// - Where an ocean plate dives under a continent, a trench forms offshore
//   (6 to 8 km deep) and a range of volcanoes rises about 100 to 200 km
//   inland (the Andes, the Cascades). Ocean under ocean makes an island arc
//   (Japan, the Aleutians, the Lesser Antilles). Continent against continent
//   raises the highest ranges and has few volcanoes (the Himalaya, the Alps).
// - Plates pulling apart make a mid-ocean ridge (2 to 3 km below the sea)
//   or, in a continent, a rift valley with volcanoes and lakes that can
//   become a narrow sea (East Africa, the Red Sea). Plates sliding past each
//   other make transform faults: earthquakes, no volcanoes (the San Andreas).
// - A mantle plume feeds a hotspot that stays put while the plate rides
//   over it, leaving a chain of ever older, lower volcanoes (Hawaii).
// - Mountain building raises ranges at about 1 to 10 mm a year; with erosion
//   the net is about 0.5 to 1 mm a year (0.5 to 1 km a million years).
// - Volcanic soils (andisols) are among the most fertile: Java, Naples and
//   the Ethiopian highlands carry dense farming under active volcanoes.
namespace tectonics {
constexpr int kPlateLevel = 6;           // about 110 km between cells on an Earth-sized planet
constexpr int kMinPlates = 2;
constexpr int kMaxPlates = 24;
constexpr int kMaxHotspots = 6;
constexpr double kMinRateMm = 10.0;      // a plate's speed: at least (mm a year)
constexpr double kMaxRateMm = 100.0;     // and at most
constexpr double kRefRateMm = 50.0;      // the closing rate the uplift and quake rules are set for
constexpr double kContinentalM = -1500.0;  // crust higher than this, from the sea, is continental (shelves included)
constexpr double kTransformRatio = 1.5;  // sliding this many times faster than closing: a transform fault
constexpr double kQuietRateMm = 5.0;     // slower relative motion: no active boundary
constexpr double kUpliftMPerMyr = 600.0; // net uplift at the reference rate (a range grows over about 10 million years)
constexpr double kStepYears = 5.0e4;     // the boundaries rework the land in steps of at least this
constexpr double kCrustYears = 1.0e7;    // the crust (continental or oceanic) is read again this often
// The shapes the boundaries build (height of the target above the sea, m;
// its centre and width from the boundary, km).
constexpr double kCollisionM = 4800.0, kCollisionWidthKm = 260.0;
constexpr double kMarginRangeM = 3400.0, kMarginRangeAtKm = 150.0, kMarginRangeWidthKm = 110.0;
constexpr double kArcM = 700.0, kArcAtKm = 150.0, kArcWidthKm = 55.0;
constexpr double kTrenchM = -7000.0, kTrenchAtKm = 40.0, kTrenchWidthKm = 60.0;
constexpr double kRidgeM = -2600.0, kRidgeWidthKm = 220.0;
constexpr double kRiftM = -250.0, kRiftWidthKm = 70.0;
constexpr double kHotspotM = 2200.0, kHotspotWidthKm = 110.0;
constexpr int kHotspotChain = 4;         // older volcanoes left downstream of a plume
constexpr double kHotspotChainMyr = 3.0; // a million years apart
constexpr double kHotspotFade = 0.55;    // each older one this share of the one before
// Volcanoes and faults.
constexpr double kArcVolcanoFromKm = 90.0, kArcVolcanoToKm = 200.0;
constexpr double kArcSpacingKm = 260.0;
constexpr double kRiftVolcanoKm = 70.0, kRiftSpacingKm = 380.0;
constexpr double kSegmentKm = 450.0;     // a fault is cut into segments about this long
constexpr double kQuakeFalloffKm = 90.0; // earthquake hazard falls off over this from the fault
constexpr double kVolcanoReachKm = 150.0;
constexpr double kSoilReachKm = 130.0;   // volcanic soil reaches this far from a volcano
// Part 1's volcanic and seismic risk reading takes these shares of the hazards:
// ordinary plate edges tint the map; a lava province the player began (up to
// 1) still stands out, and an Earth-like world's film dwells on no volcanic beat.
constexpr double kHazardVolcanic = 0.25, kHazardQuake = 0.18;
}  // namespace tectonics

enum class Boundary : uint8_t {
    None = 0,
    Ridge = 1,      // ocean pulling apart
    Rift = 2,       // continent pulling apart
    IslandArc = 3,  // ocean diving under ocean
    Margin = 4,     // ocean diving under a continent
    Collision = 5,  // continent against continent
    Transform = 6,  // sliding past
};
constexpr int kBoundaryKinds = 7;
const char *boundary_name(Boundary b);  // "a mid-ocean ridge", ...
bool converging(Boundary b);

enum class VolcanoKind : uint8_t { Arc = 0, Rift = 1, Hotspot = 2 };
const char *volcano_kind_name(VolcanoKind k);  // "an arc volcano", ...

struct Plate {
    Vec3 spin{0.0, 0.0, 0.0};  // rotation about the planet's centre, radians a million years
};

struct Hotspot {
    Vec3 at{0.0, 0.0, 1.0};
};

// Saved state. Only the plates, their crust and the plumes: everything else
// is derived from it.
struct TectonicState {
    int32_t level = -1;                 // the plate grid's level (-1 before the first plates)
    std::vector<uint8_t> plate;         // each plate-grid cell's plate
    std::vector<uint8_t> continental;   // 1 where the crust is continental (read from the heights)
    std::vector<Plate> plates;
    std::vector<Hotspot> hotspots;
    double crust_years = 0.0;           // when the crust was last read
    double uplift_years = 0.0;          // when the boundaries last reworked the land
    bool valid() const;
    bool operator==(const TectonicState &o) const;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// A plate's surface velocity at `dir` (mm a year, a tangent vector).
Vec3 plate_velocity(const Plate &p, const Vec3 &dir, double radius_km);
// The spin that moves the surface at `dir` along `toward` at `rate_mm` mm a year.
Vec3 spin_toward(const Vec3 &dir, const Vec3 &toward, double rate_mm, double radius_km);

struct Volcano {
    int32_t id = 0;
    Vec3 at{0.0, 0.0, 1.0};
    int32_t cell = -1;                  // plate-grid cell
    VolcanoKind kind = VolcanoKind::Arc;
    // A damaging eruption once in each slot of this many years (Part 2's
    // calendar), and the share of those that are great (a volcanic winter).
    double interval_years = 2000.0;
    double great_share = 0.0;
    double reach_km = 40.0;             // the ground a large eruption buries or burns
    double ash_km = 120.0;              // and where its ash falls thick enough to ruin a harvest
};

struct Fault {
    int32_t id = 0;
    Vec3 at{0.0, 0.0, 1.0};             // the segment's middle
    std::vector<int32_t> cells;         // its plate-grid cells (one side)
    std::vector<Vec3> points;           // their centres
    Boundary kind = Boundary::Transform;
    double rate_mm = 0.0;               // relative motion across it
    double length_km = 0.0;
    double interval_years = 600.0;      // a damaging earthquake once in each slot of this many years
    double reach_km = 100.0;            // the ground it shakes hard enough to bring down walls
};

// Derived from the state (and the planet's size): the boundaries and their
// kinds, distances to them, hazards, the shapes the land is pulled toward,
// and the volcanoes and faults. Cheap enough to rebuild after every edit.
struct TectonicField {
    std::shared_ptr<const HexGrid> grid;   // the plate grid
    double radius_km = 6371.0;
    std::vector<uint8_t> boundary;         // the boundary at a plate-grid cell (None inside a plate)
    std::vector<float> closing_mm;         // + converging, - pulling apart (boundary cells)
    std::vector<float> sliding_mm;         // along the boundary (boundary cells)
    std::vector<uint8_t> upper;            // 1 on the overriding side of a subduction boundary
    std::vector<int32_t> across;           // the plate on the far side (boundary cells; -1 elsewhere)
    std::vector<float> near_km;            // to the nearest boundary on the cell's own plate
    std::vector<int32_t> near_cell;        // that boundary cell (-1: none)
    std::vector<float> quake, volcanic, soil;  // hazards and volcanic soil, 0 to 1
    // The land's targets: where the ground is pulled up (weight, height above
    // the sea) and down, and how fast (m a million years).
    std::vector<float> up_w, up_h, down_w, down_h, speed;
    std::vector<Volcano> volcanoes;
    std::vector<Fault> faults;
    bool ready() const { return grid != nullptr; }
    int cell_at(const Vec3 &dir) const { return grid->cell_at(dir); }
};

// The plate grid for a display grid: the plate level, or the display's own
// level when it is coarser (small test worlds).
int plate_level_for(int display_level);

// New plates for a world: seeded, and fitted to its terrain so that ranges
// already standing lie on converging boundaries and deep ocean on ridges.
TectonicState seed_plates(const HexGrid &display, const std::vector<float> &elevation, double sea_m, uint64_t seed,
                          double radius_km);
// Reads the crust again from the heights (each plate cell: the mean of its display cells).
void read_crust(TectonicState &s, const HexGrid &display, const std::vector<float> &elevation, double sea_m);
// The same plates on another plate grid (the planet's size changed).
void resample_plates(TectonicState &s, int level);

TectonicField derive_field(const TectonicState &s, double radius_km, uint64_t seed);

// --- Edits (Part 1) -------------------------------------------------------------------
// Each returns false, changing nothing, when the edit can't be made; `why` says why.
// Push: the plate under `at` moves so the surface there heads toward `toward` at `rate_mm`.
bool push_plate(TectonicState &s, const Vec3 &at, const Vec3 &toward, double rate_mm, double radius_km,
                std::string &why);
// Split: the plate under `a` is cut along the great circle through `a` and
// `b`; the part on the left of a->b becomes a new plate, moving apart.
bool split_plate(TectonicState &s, const Vec3 &a, const Vec3 &b, double radius_km, std::string &why);
// Weld: the plate under `at` and its neighbour across the nearest boundary become one.
bool weld_plates(TectonicState &s, const Vec3 &at, std::string &why);
// A mantle plume at `at`, or none if one is already near (toggles).
bool toggle_hotspot(TectonicState &s, const Vec3 &at, double radius_km, std::string &why);

// --- The land, while time runs (Part 1) ------------------------------------------------
// Per display cell: the heights the boundaries pull the land toward and how fast.
struct UpliftMap {
    std::vector<float> up_h, down_h, speed;  // up_h -1e9 / down_h 1e9 where nothing pulls
    bool ready() const { return !speed.empty(); }
};
// Advect plate ownership and relief together, keeping plumes fixed in the mantle.
void drift_plates(TectonicState &s, const HexGrid &display, std::vector<float> &height, double radius_km,
                  double sea_m, double myr);
UpliftMap build_uplift(const TectonicField &f, const HexGrid &display, uint64_t seed);
// Moves the land `years` toward its targets (heights relative to `sea_m`),
// within [min_m, max_m]. Returns the number of cells changed.
int apply_uplift(const UpliftMap &u, std::vector<float> &elevation, double sea_m, double years, double min_m,
                 double max_m);

// --- Reading the ground ------------------------------------------------------------------
// What the ground is at a place, for the inspector and the start picker.
struct GroundReading {
    int32_t plate = -1;
    Boundary boundary = Boundary::None;  // the nearest boundary on this plate
    double boundary_km = -1.0;
    double closing_mm = 0.0, sliding_mm = 0.0;
    double speed_mm = 0.0;               // the plate's own speed here
    double quake = 0.0, volcanic = 0.0, soil = 0.0;
    int32_t volcano = -1;                // the nearest volcano within reach
    double volcano_km = -1.0;
    bool hotspot = false;
    std::string text;                    // in words
};
GroundReading read_ground(const TectonicState &s, const TectonicField &f, const Vec3 &at);

// An equirectangular picture of the plates for the view, four bytes a pixel:
// the plate, the boundary (its kind, on the plate edges only), marks (1 a
// volcano, 2 a hotspot) and the earthquake hazard (0 to 255).
std::vector<uint8_t> plate_map(const TectonicState &s, const TectonicField &f, int width, int height);

}  // namespace societas
