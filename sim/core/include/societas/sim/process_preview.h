#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "societas/grid/hex_grid.h"
#include "societas/hydrology/drainage.h"
#include "societas/sim/fine_relief.h"
#include "societas/sim/landforms.h"

namespace societas {

// Natural Processes Preview: what a natural process does on the land as it is, and what it would do after a
// change the player has not made yet. Each process reads the same picture of the world (ProcessWorld) and
// answers with lines, spots and plain words (ProcessLayer), so the view draws them all alike. Drainage is the
// first; winds, rain, ground movement or habitats can join as further NaturalProcess implementations.
//
// Nothing here touches the simulation: a proposed change is made on copies, with the functions the real order
// uses, so a preview costs the player nothing and can run beside the simulation.

struct ProcessWorld {
    std::shared_ptr<const HexGrid> grid;
    std::vector<float> elevation, temp_c, rain_mm;  // per cell; the climate's yearly means
    std::shared_ptr<const FineRelief> fine;
    std::vector<Diversion> guides;                  // the courses cut into the land (Craft::guides)
    double radius_km = 6371.0, sea_m = 0.0;
    uint64_t seed = 0, next_id = 1;                 // what the next order draws its unevenness from
};

// The world a path or an area order would leave (one of the two is given). `course` gets the cells a river's
// path cuts, each with the next. False when the order is none.
bool propose(const ProcessWorld &now, const PathOrder *path, const AreaOrder *area, ProcessWorld &then,
             std::vector<std::pair<int32_t, int32_t>> *course = nullptr);

enum class PreviewLineKind : uint8_t {
    Stream = 0,  // the way water would drain, too little of it to make a river
    River = 1,
    Divide = 2,  // where the water parts to two sides
    Gained = 3,  // a forecast: a course that would be new
    Lost = 4,    // a forecast: a course that would go
};
struct PreviewLine {
    PreviewLineKind kind;
    int width = 0;             // 0 (the smallest in view) to 3 (the largest)
    std::vector<Vec3> points;  // downstream along a course
};
enum class PreviewSpotKind : uint8_t {
    Mouth = 0,        // a river's end in the sea; value: m3 a second
    LakeOutlet = 1,   // where a lake spills over; value: m3 a second
    ClosedBasin = 2,  // water that goes no further; value: km2 of lake
    Cut = 3,          // a forecast: where a drawn river must cut deepest; value: metres
};
struct PreviewSpot {
    PreviewSpotKind kind;
    Vec3 at;
    double value = 0.0;
};
struct ProcessLayer {
    bool forecast = false;  // drawn from a change not yet made
    std::vector<PreviewLine> lines;
    std::vector<PreviewSpot> spots;
    std::vector<std::string> notes;  // for the player, the most telling first
};

class NaturalProcess {
public:
    virtual ~NaturalProcess() = default;
    // Within `reach_km` of `centre`: the world as it is, and, when `then` is given, what would change.
    virtual ProcessLayer show(const ProcessWorld &now, const ProcessWorld *then,
                              const std::vector<std::pair<int32_t, int32_t>> &course, const Vec3 &centre,
                              double reach_km) const = 0;
};

// Where the water drains, where it parts, the rivers it feeds, and the lakes and seas it ends in. It works
// out the drainage as the planet's own rivers are (sim/planet_water.h), from today's rain.
class DrainageProcess : public NaturalProcess {
public:
    ProcessLayer show(const ProcessWorld &now, const ProcessWorld *then, const std::vector<std::pair<int32_t, int32_t>> &course,
                      const Vec3 &centre, double reach_km) const override;
};

}  // namespace societas
