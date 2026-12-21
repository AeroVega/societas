#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

class SocietyWorld;
struct Society;
struct Species;

// Sprint 10, "a bigger hand": two local powers over the land in Part 2.
//
// Shape the land: raise or lower the ground of one district and, by half as
// much, the districts around it, never past the centre's new height (a cut
// doesn't dig the plain at a ridge's foot; a mound doesn't wall its top). A notch cut through a ridge and higher
// ground beside a floodplain are two uses of the one brush. The brush only
// changes heights; what follows (how slow the land is to cross, where the
// water runs, what the land feeds) comes from the systems already there,
// and the people decide whether to use it. It is local by rule, whatever
// mana the player has: one district and its ring a stroke, never more than
// kMaxChangeM from the height Part 1 left, never land into sea or sea into
// land, only in the land the people know, and kMaxCells districts in all.
// It costs mana by the ground moved: area times height, summed over the
// districts, so a change split into many strokes costs the same, and
// raising and cutting back are each paid for.
//
// Reveal salt: lay bare salt the planet already holds. Salt gathers where
// water reaches a closed hollow in dry country and leaves only into the air
// (a salt pan or playa), so a district is eligible when Part 1's land and
// climate make it one: a hollow the water can't drain from, rain under
// 500 mm a year (the rule that already makes a lake in dry country salt)
// and less than the air could take back. Revealing makes it a source of
// salt like a salt lake's shore: near villages may use it, trade may carry
// it; nothing gives it to anyone. Anywhere else it is refused, free.
//
// Facts first: a pass is a low point in a ridge; people cross mountains
// there, and a lower, smoother crossing is quicker (the travel rule already
// charges height above 600 m and rough ground). Settlements on raised
// mounds above floodplains (terps, tells, house platforms) kept people dry
// while they farmed the plain. Salt pans form in closed basins of arid
// lands (the Great Salt Lake desert, the Danakil, the Chott el Djerid).
namespace ground {
constexpr int kShapeToolIndex = 3;      // the view arms the tools by index (0 rain, 1 clear skies, 2 river)
constexpr int kRevealToolIndex = 4;
constexpr double kMinStepM = 25.0;      // a stroke's change at its centre: at least
constexpr double kMaxStepM = 200.0;     // and at most
constexpr double kDefaultStepM = 100.0;
constexpr double kRingShare = 0.5;      // the ring of districts around the centre moves by this share
constexpr double kMaxChangeM = 500.0;   // no district ends more than this above or below Part 1's height
constexpr double kShoreM = 5.0;         // land lowered stays at least this far above the sea
constexpr int kMaxCells = 80;           // districts changed in all (about 62,000 km2 on an Earth-sized planet)
constexpr size_t kMaxEdits = 400;       // strokes kept (the record of each)
constexpr double kKm2MPerMana = 40000.0;  // ground moved (km2 times m) a mana buys
constexpr double kLapseCPerM = 0.0065;  // a district's normal warmth follows its height (6.5 C a km)
constexpr double kTraceYears = 300.0;   // a route through, or a village on, changed ground this long after is traced back
// Sandbox's broad brush (sim/modes.h, ModeRules::broad_land): geological scale. Its
// reach is set apart from its height: up to 30 rings beyond the centre (2,791
// districts, about 1,700 km across on an Earth-sized planet at the usual grid),
// two kilometres a stroke, six from the land Part 1 left, never above the
// height gravity lets rock stand (planet.h, ReliefLimits) and with no cap on
// the districts changed in all. The shore still holds: land stays land and the
// sea floor stays sea.
constexpr int kBroadRings = 30;
constexpr double kBroadMaxStepM = 2000.0;
constexpr double kBroadMaxChangeM = 6000.0;
constexpr size_t kMaxEditCells = 2800;  // districts one stroke can hold (the broad brush's 31 rings: 2,791)
constexpr size_t kBroadMaxEdits = 2000; // Sandbox: strokes kept (Chronicles keeps kMaxEdits)
// Reveal.
constexpr double kRevealCost = 15.0;
constexpr double kHollowM = 1.0;        // the hollow's depth below its rim, at least
constexpr double kDryMm = 500.0;        // rain a year below this (and below what the air takes back)
}  // namespace ground

// What a stroke would do, worked out before it is paid for.
struct ShapePlan {
    bool valid = false;
    std::string reason;                 // why it can't be done here
    bool raise = true;
    double step_m = ground::kDefaultStepM;
    int32_t center = -1;
    std::vector<int32_t> cells;
    std::vector<float> before_m, after_m;  // heights above the sea
    double moved_km2m = 0.0;           // ground moved: sum of area times the change
    double cost = 0.0;
    bool affordable = false;
    bool limited = false;              // a bound (Part 1's height +-kMaxChangeM, or the shore) cut the change
    int cells_used = 0, cells_after = 0;  // districts changed in all, now and after
    // The direct physical effect the game can predict: how slow the centre
    // district is to cross (days on easy ground), before and after.
    double days_before = 0.0, days_after = 0.0;
    bool river = false;                // a river runs through the centre: the water will find its way again
    std::string place;                 // the centre in words ("the sea floor off ..." when it is under the sea)
    std::string summary;
};

// A stroke made.
struct LandEdit {
    int32_t id = 0;
    double years = 0.0;
    int32_t record = -1;
    int32_t center = -1;
    bool raise = true;
    double step_m = 0.0;
    double cost = 0.0;
    std::vector<int32_t> cells;
    std::vector<float> delta_m;
    double days_before = 0.0, days_after = 0.0;
    // What came of it (the record's later entries), -1 until it happens.
    int32_t route_record = -1;          // a route between peoples through the changed ground
    int32_t settle_record = -1;         // a village founded on it
    bool route_before = false;          // a route between peoples already crossed it when it was made
    // The districts whose river the stroke turned: less water, or more
    // (a river's flow changed by a quarter or more), so later trouble there traces back to it.
    std::vector<int32_t> water_lost, water_gained;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

// Why a place can or can't hold salt, from Part 1's land and climate.
struct RevealPlan {
    bool valid = false;
    std::string reason;                 // supported: why salt is there; refused: why not
    int32_t cell = -1;
    double hollow_m = 0.0, rain_mm = 0.0, pet_mm = 0.0;
    bool already = false;               // salt is already at hand there (a coast, a salt lake, revealed)
    double cost = ground::kRevealCost;
    bool affordable = false;
    double nearest_km = -1.0;           // the nearest village
    std::string summary;
};

struct Deposit {
    int32_t id = 0;
    int32_t cell = -1;
    double years = 0.0;
    int32_t record = -1;
    double hollow_m = 0.0, rain_mm = 0.0, pet_mm = 0.0;
    int32_t use_record = -1;            // the first village to use it, told
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

// Each district's change from Part 1's height, from the strokes made.
std::vector<std::pair<int32_t, double>> land_changes(const Society &s);

// `rings`: Sandbox's broad brush reaches this many rings beyond the first (ignored in the other modes).
ShapePlan plan_shape(const Society &s, SocietyWorld &world, const Vec3 &where, bool raise, double step_m, int rings = 0);
// Pays and records the stroke and changes `elevation` (and the normal
// warmth, half floats). The world must then be rebuilt and `land_shaped` called.
bool shape_land(Society &s, SocietyWorld &world, const Species &species, const ShapePlan &plan,
                std::vector<float> &elevation, std::vector<uint16_t> &normal_temp, double now_years);

RevealPlan plan_reveal(const Society &s, SocietyWorld &world, const Vec3 &where);
bool holds_salt(double hollow_m, double rain_mm, double pet_mm);
// Sprint 11 (playtest): every district within `reach_km` of the homeland
// where plan_reveal would lay bare salt (the same rule, cell by cell; a
// quick test of the land and the hollow only skips districts it would refuse).
std::vector<int32_t> reveal_candidates(const Society &s, SocietyWorld &world, double reach_km);
// Pays and records a supported reveal. The world must then be rebuilt (it
// reads the deposits) and `land_shaped` called.
bool reveal_salt(Society &s, SocietyWorld &world, const Species &species, const RevealPlan &plan, double now_years);

// After a rebuild: the people's outlooks on the changed land. With the
// river flow from before the stroke, the districts whose river it turned
// are kept with the stroke (for tracing trouble back to it).
void land_shaped(Society &s, SocietyWorld &world, const Species &species, double now_years,
                 const std::vector<float> *flow_before = nullptr);

// The cells revealed as salt (for the world's build).
std::vector<int32_t> revealed_cells(const Society &s);

}  // namespace societas
