#pragma once
// The chronicle as someone watching reads it: the record and its archive, repeats gathered and
// ordered by how much they mattered. It reads the society and changes nothing, and it is told
// nothing about the camera.
//
// Entries are gathered only by what the simulation itself says they share: one problem, one cause
// (`RecordEntry::cause_record`), or one kind at one district or about one people within
// digest::kRepeatYears. No entry's words are rewritten: a gathering is told by its weightiest
// entry and a count.
#include <array>
#include <cstdint>
#include <limits>
#include <vector>

#include "societas/sim/society.h"

namespace societas {

class HexGrid;

namespace digest {

constexpr double kRepeatYears = 10.0;
constexpr double kFollowedWeight = 3.0;
constexpr double kFirstWeight = 3.0;  // the first of its kind in this world
constexpr double kConsequential = 4.0;  // a moment of this weight or more is worth showing unasked

struct Query {
    double from_years = -std::numeric_limits<double>::infinity();  // latest entry at or after
    double to_years = std::numeric_limits<double>::infinity();     // and at or before
    double min_weight = 0.0;
    bool followed_only = false;
    bool by_weight = false;  // the weightiest first; otherwise the newest first
    int offset = 0, limit = 40;
};

struct Moment {
    const RecordEntry *lead = nullptr;  // the weightiest entry: it points into the society asked
    int count = 1;                      // entries gathered
    double first_years = 0.0, last_years = 0.0;
    double weight = 0.0;
    bool followed = false;
};

struct Chronicle {
    std::vector<Moment> moments;  // the page asked for
    int total_moments = 0, total_entries = 0;  // matching the query, before paging
    std::array<int, kLastRecordKind + 1> by_kind{};  // matching entries
    int held = 0;  // every entry kept, record and archive
    uint64_t dropped = 0;  // let go for good by a full archive
    uint64_t dropped_lasting = 0;  // of those, turning points
    // Entries written that are neither held nor counted as dropped: a world from before save version 72
    // let them go with no archive to take them.
    uint64_t unrecorded = 0;
    int span_entries = 0;  // entries told between the query's years, whatever their weight
    double earliest_years = 0.0;
};

// How much an entry of this kind tells about the course of a world; 0 for none.
double kind_weight(RecordKind kind);
// Accounts of Mana written into the record for the retired management layer are not history.
bool tells(const RecordEntry &e);

Chronicle chronicle(const Society &s, const HexGrid &grid, const Query &q);
// An entry wherever it is kept, or nullptr.
const RecordEntry *find(const Society &s, int32_t id);
// What `id` grew from, nearest first, and what grew from it, oldest first. `missing` is set when the chain
// names a cause that is no longer kept, which is not the same as naming none.
std::vector<const RecordEntry *> grew_from(const Society &s, int32_t id, int most, bool *missing = nullptr);
std::vector<const RecordEntry *> led_to(const Society &s, int32_t id, int most);

}  // namespace digest
}  // namespace societas
