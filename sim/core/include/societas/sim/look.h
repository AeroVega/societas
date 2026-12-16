#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "societas/sim/culture.h"
#include "societas/sim/society.h"

namespace societas {

// How a people's places look (sprint "Peoples You Can Tell Apart"): the
// shape of its roofs, what its walls and roofs are made of, the colours of
// its wash, trim and banners, and whose style its borrowed works carry.
// People who meet a neighbour can tell them from themselves at a glance, and
// can tell where a thing was learned. The look is derived: worked out from
// saved state whenever it is asked for, never saved, so a reopened game
// looks the same. Nothing here knows the player.
//
// Each trait has its own inputs, so a change in one thing changes only what
// it should:
// - the land (the people's villages' rain and temperature, weighted by how
//   many live there) sets the wall material (stone where timber is short
//   and the rain is steady or any village builds in stone; mudbrick in dry
//   country; timber in cold forest; daub otherwise), the roof material
//   (turf in the wet cold, shingle in cold forest, earth in dry country,
//   thatch otherwise) and a roof form of its own (steep in the cold, flat in
//   warm dry country, round in the heat or for herders and foragers, gable
//   otherwise);
// - lineage sets the colours (wash, trim lightness and hue). The first
//   people's come from the world's seed; a daughter starts from its parent's
//   and moves away by how long ago it parted (`drift`: 0 when it parted, 1
//   after kLookYears), in a direction its own number gives. A daughter
//   keeps its parent's roof form until it has drifted kKeepForm of the way;
//   after that the form is its own land's;
// - contacts set the accent: the colour of the trading partner it knows best
//   (familiar at or above culture::kBorrowWord), else its own hue turned half
//   way round the wheel;
// - a practice learned from another people carries that people's style on
//   the works it shows (practice_from);
// - peoples in contact that are not close kin are never left matching in both
//   hue and trim: the later one is pushed apart.
// Differences always show in lightness or form as well as hue, so they read
// without colour vision.
namespace look {
enum Roof : int32_t { kGable = 0, kSteep = 1, kFlat = 2, kRound = 3 };          // silhouette
enum Wall : int32_t { kDaub = 0, kTimber = 1, kMudbrick = 2, kStone = 3 };     // wall material
enum Roofing : int32_t { kThatch = 0, kShingle = 1, kTurf = 2, kEarth = 3, kTile = 4 };   // roof material
// Capabilities You Can See: a people builds in dressed stone (and roofs with
// fired tiles, where it also has kilns) once this share of it lives in
// villages that use masonry (and pottery).
constexpr double kBuiltShare = 0.3;

constexpr double kKeepForm = 0.35;     // a daughter keeps its parent's roof form until it has drifted this far
constexpr double kLookYears = 600.0;   // years for a daughter's look to drift all the way (speech takes 800)
// How far lineage moves each colour at full drift.
constexpr double kHueSpan = 0.30;      // turns
constexpr double kWashSpan = 0.55;
constexpr double kTrimSpan = 0.55;
// Strangers in contact: closer than this in both hue and trim lightness is a match.
constexpr double kHueApart = 0.08;
constexpr double kTrimApart = 0.20;
constexpr double kHueStep = 0.10;      // the push that parts a match
constexpr double kTrimStep = 0.25;     // the push when hue cannot be parted
}  // namespace look

struct PeopleLook {
    int32_t people = -1;
    look::Roof roof = look::kGable;
    int32_t roof_from = -1;            // the people whose roof form it keeps (its own id once its own)
    look::Wall wall = look::kDaub;
    look::Roofing roofing = look::kThatch;
    float wash = 0.5f;                 // wall wash lightness, 0 dark to 1 lime-white (lineage)
    float hue = 0.0f;                  // trim and banner hue, 0..1 turns (lineage)
    float trim_light = 0.5f;           // trim lightness, 0..1 (lineage)
    float accent_hue = 0.0f;
    int32_t accent_from = -1;          // the trading partner it borrowed the accent from (-1: its own)
    float drift = 0.0f;                // how far its look has drifted from its parent's, 0..1
    std::array<int32_t, culture::kPractices> practice_from{};  // the people whose style a practice's works show (-1: own)
    int32_t faith = -1;                // reserved for faith markers (a shrine form, a trim motif); always -1 for now
    PeopleLook() { practice_from.fill(-1); }
};

// Every people's look, in the society's order of peoples, at `now_years`.
// Cheap (a dozen peoples, a few hundred villages); looks up the land of the
// villages through `world`.
std::vector<PeopleLook> people_looks(const Society &s, SocietyWorld &world, double now_years);

}  // namespace societas
