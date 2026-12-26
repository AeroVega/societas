#pragma once
#include <cstdint>
#include <string>

#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

// Myths: the invisible god's fingerprints (sprint 7). When something the
// player did (or chose not to stop) turns a people's fortunes, that people
// may remember it as a story about the place and what happened there: the
// rain that came, the river that came or left, the valley where the river
// rose. A myth changes one thing they do: where they settle. A blessed
// place draws their new settlements; a cursed one keeps them away. Myths
// travel with a people that splits off. Nobody learns the player exists:
// every myth is about the rain, the river or the valley.
//
// Facts first: peoples everywhere tell of floods and droughts that shaped
// them (flood myths, rain-makers, sacred and forbidden places), and such
// stories steer where people live for generations: shrines at springs and
// river sources, valleys left empty after a disaster.
namespace myths {
constexpr double kBlessedKm = 250.0;    // a blessed place draws settlers this far around it
constexpr double kCursedKm = 120.0;     // a cursed place keeps them away this far
constexpr double kBlessedPull = 1.6;    // the weight of land near a blessed place, when choosing where to settle
constexpr double kCursedPull = 0.25;    // and near a cursed one
constexpr int kMaxPerPeople = 6;
constexpr double kMinFood = 50.0;       // an act must have fed (or cost) at least this many people for a year
constexpr double kMinShare = 0.2;       // and a fifth of the people it touched, or more
constexpr double kFloodDeaths = 20.0;   // an unanswered flood that killed this many becomes a story
constexpr double kRiverFood = 100.0;    // a moved river that waters (or dries) land for this many people
constexpr double kNearKm = 150.0;       // a new story this near an old one of the same people retells it
}  // namespace myths

enum class MythKind : int32_t { Rain = 0, ClearSkies = 1, RiverCame = 2, RiverLeft = 3, Flood = 4, Founding = 5, Beast = 6, Storm = 7 };
constexpr int32_t kLastMythKind = 7;

struct Myth {
    int32_t id = 0;
    int32_t people = -1;          // the people who tell it
    double years = 0.0;           // when it was first told
    MythKind kind = MythKind::Rain;
    bool blessed = true;          // a place they seek (or one they shun)
    Vec3 place{0.0, 0.0, 1.0};
    double radius_km = 0.0;
    std::string title;            // "The rain that came to the dry plain"
    std::string story;            // the story as they tell it
    std::string effect;           // what it changes: "They settle near ..., which they think blessed."
    int32_t record = -1;          // the entry that tells of the myth
    int32_t act_record = -1;      // the entry of the act it grew from
    int32_t followers = 0;        // places settled (or not settled) because of it
    double told_years = -1e9;     // the last time a voice told it
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

}  // namespace societas
