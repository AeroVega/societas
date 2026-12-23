#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "societas/tectonics/tectonics.h"
#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

class HexGrid;
class SocietyWorld;
struct NameBook;
struct Society;
struct Species;

// Restless Ground in Part 2: the people live on the ground the plates made.
//
// - Volcanic soil: fields, pasture and wild food are richer near volcanoes.
// - Eruptions and earthquakes: each volcano and each fault segment has its
//   own calendar, worked out from the seed (one damaging event in each slot
//   of its interval, somewhere inside the slot), so the same world always
//   has the same history unless the player eases the ground. They are rare
//   by design: a people near an active edge meets one every few centuries.
// - Signs before: a volcano stirs (steam, tremors, warm springs) for a
//   couple of decades before it erupts, and a fault shakes with small
//   tremors for a few years before it breaks. Not a date, a warning.
// - A great eruption anywhere on the planet veils a hemisphere (both, from
//   the tropics) in haze for a year or two: a cold summer, the volcanic
//   winters the weather once drew at random now come from real volcanoes.
// - Ease the ground (the player's tool, paid in mana): a vent opened on a
//   restless volcano's flank or a fault let creep, so the strain bleeds away
//   in small harmless events and the coming eruption or earthquake does not
//   happen. The people feel only small tremors; they never learn why.
//
// Facts first: Vesuvius (79, 1631), Tambora (1815: the year without a summer,
// 1816) and Pinatubo (1991: the planet 0.5 C cooler for a year) erupted after
// months to decades of unrest; great earthquakes recur on a fault segment
// every few centuries (the Cascadia margin about 500 years, the San Andreas'
// southern segment about 150 to 300) with little warning. Volcanic soils feed
// dense farming under active volcanoes (Java, Campania).
namespace upheaval {
constexpr double kSightMarginKm = 300.0;      // the ground's signs are seen and felt this far beyond the known land
constexpr double kQuietOpeningYears = 60.0;  // no upheaval before the people's first lifetimes are under way
constexpr double kStirYears = 20.0;          // a volcano shows unrest this long before it erupts
constexpr double kTremorYears = 6.0;         // small tremors this long before a fault's large earthquake
constexpr double kGapYears = 150.0;          // a people struck hard is spared another this long: the ground holds
constexpr double kSoilYield = 0.35;          // the richest volcanic soil adds this share to fields and pasture
constexpr double kSoilWild = 0.15;           // and this share to wild food
constexpr double kEaseVolcanoCost = 24.0;
constexpr double kEaseFaultCost = 16.0;
constexpr double kEaseReachKm = 120.0;       // the tool finds restless ground this near the pointer
constexpr double kColdMinC = 1.2, kColdMaxC = 2.8;  // a great eruption's cold summer (Tambora: about 0.4 to 0.7 C globally, 1 to 3 C regionally)
constexpr double kTropicsDeg = 20.0;         // from closer to the equator, its haze reaches both hemispheres
constexpr int kEaseToolIndex = 5;            // the view arms the tools by index
constexpr size_t kMaxMarks = 256;
constexpr size_t kMaxRecent = 16;
}  // namespace upheaval

enum class UpheavalKind : int32_t { Eruption = 0, Quake = 1 };

// The ground in Part 2, derived from the plates frozen at the commit.
struct GroundMap {
    double radius_km = 6371.0;
    std::vector<float> volcanic;
    std::vector<float> soil, quake;      // per display cell, 0 to 1
    std::vector<Volcano> volcanoes;      // `cell` is a display cell here
    std::vector<Fault> faults;           // `cells` are display cells here
    double distance_km(UpheavalKind kind, int32_t feature, const Vec3 &at) const;
    const Vec3 &where(UpheavalKind kind, int32_t feature) const;
};
std::shared_ptr<const GroundMap> build_ground_map(const TectonicField &field, const HexGrid &display,
                                                  const struct Craft *craft = nullptr);

// One eruption or earthquake.
struct Upheaval {
    UpheavalKind kind = UpheavalKind::Eruption;
    int32_t feature = -1;   // the volcano or fault
    int64_t slot = 0;
    double years = 0.0;     // when (Part 2's era years)
    int32_t size = 1;       // 1 large, 2 great (an eruption that veils the sun; an earthquake felt far away)
};

// What the player and the ground's own history did to a feature's calendar
// (saved): an event eased away, or held back by the gap after another.
struct GroundMark {
    UpheavalKind kind = UpheavalKind::Eruption;
    int32_t feature = -1;
    int64_t slot = 0;
    bool eased = false;      // the player eased it: it never comes
    double hold_years = 0.0; // it comes this much later than its calendar said
    int32_t told = 0;        // bits: 1 its signs were told, 2 it happened
    int32_t record = -1;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// The event in one slot of a feature's calendar, before any mark.
Upheaval upheaval_in_slot(uint64_t seed, const GroundMap &g, UpheavalKind kind, int32_t feature, int64_t slot);
// Events of a feature falling in [from, to), with the marks applied (eased ones left out).
std::vector<Upheaval> upheavals_between(uint64_t seed, const GroundMap &g, const std::vector<GroundMark> &marks,
                                        UpheavalKind kind, int32_t feature, double from, double to);
// The next event of a feature at or after `from` (feature -1 if none within the next two slots).
Upheaval next_upheaval(uint64_t seed, const GroundMap &g, const std::vector<GroundMark> &marks, UpheavalKind kind,
                       int32_t feature, double from);
// A year's cold summer from the great eruptions anywhere on the planet (C, north and south).
struct VolcanicCold {
    double north_c = 0.0, south_c = 0.0;
    int32_t volcano = -1;    // the one that did most
    double years = 0.0;      // when it erupted
};
VolcanicCold volcanic_cold(uint64_t seed, const GroundMap &g, const std::vector<GroundMark> &marks, int32_t year);

// Ease the ground: what it would do here, now.
struct EasePlan {
    bool valid = false;
    std::string reason;          // why it can't be done here
    UpheavalKind kind = UpheavalKind::Eruption;
    int32_t feature = -1;
    Vec3 at{0.0, 0.0, 1.0};      // the volcano, or the fault's middle
    double km = 0.0;             // from the pointer
    double next_years = 0.0;     // when its next damaging event would come
    int32_t size = 1;
    double cost = 0.0;
    bool affordable = false;
    int32_t groups_near = 0;     // villages and bands its next event would reach
    double people_near = 0.0;
    std::string name;            // "the volcano in the Tavi hills"
    std::string summary;
};
EasePlan plan_ease(const Society &s, SocietyWorld &world, const Vec3 &where, double now_years);
// Pays and records a supported plan.
bool ease_ground(Society &s, SocietyWorld &world, const Species &species, const EasePlan &plan, double now_years);

// In words, for the record and the view.
// The player's name for it, if they gave one (NameBook), else the world's: "the fire mountain of Tavi".
std::string feature_name(const GroundMap &g, uint64_t seed, UpheavalKind kind, int32_t feature, const NameBook *book = nullptr);

// What the view shows of the ground in the known land.
struct GroundSight {
    UpheavalKind kind = UpheavalKind::Eruption;
    int32_t feature = -1;
    Vec3 at{0.0, 0.0, 1.0};
    int32_t volcano_kind = 0;    // VolcanoKind, for a volcano
    bool stirring = false;       // its signs are showing
    double since_years = -1.0;   // since its last event (-1: none in the record)
    int32_t last_size = 0;
    std::string name;            // the player's, or "the fire mountain of Tavi"
};
std::vector<GroundSight> ground_sights(const Society &s, const SocietyWorld &world, double now_years, double reach_km);

}  // namespace societas
