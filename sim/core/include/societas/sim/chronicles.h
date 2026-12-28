#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

// Living chronicles (sprint 7): the voices of individual people, the game's
// hint system. Each season the core picks a few voices from the people's
// lives: a farmer whose river runs low, a herder whose meat spoils, a trader
// whose way is cut by a flood, an elder who remembers better years. Every
// voice has a cause on the land. A real trouble is told by several voices
// from different places; now and then a voice misreads the cause, or wants
// something that would harm them, and the record keeps what was really
// going on, to show once the trouble is over. They speak to nobody in
// particular: no prayers, no one addressed. Templates filled from the
// simulation's state, chosen by the world's seed: deterministic and fast.
namespace chronicles {
constexpr int kPerSeason = 2;           // new voices a season, at most
constexpr double kRepeatYears = 1.0;    // a place speaks of the same warning or hunger at most once a year
constexpr double kSignsRepeatYears = 6.0;  // and of mere signs of a thin year, once in six
constexpr size_t kKept = 120;           // voices kept (the oldest go first)
constexpr double kMisleadShare = 0.5;   // half the troubles already told truly get one wrong voice
constexpr double kMisleadEveryYears = 4.0;  // at most one wrong voice a trouble in this many years
constexpr double kResolveYears = 3.0;   // a misleading voice with no trouble behind it is explained after this
constexpr double kRecurringEvery = 6.0; // a role speaks at most once in six years
constexpr double kQuietEvery = 6.0;     // in calm times, an elder's memory or a story now and then (years)
}  // namespace chronicles

enum class VoiceTopic : int32_t {
    Dry = 0, LowRiver = 1, Flood = 2, Wet = 3, Cold = 4, Crowded = 5, Hunger = 6, Salt = 7, Trade = 8,
    RouteFlood = 9, RaidFear = 10, Raided = 11, Myth = 12, River = 13, Plenty = 14, Beast = 15
};
constexpr int32_t kLastVoiceTopic = 15;
enum class VoiceRole : int32_t { Farmer = 0, Herder = 1, Fisher = 2, Hunter = 3, Elder = 4, Trader = 5, Mother = 6, Landing = 7, Granary = 8 };
constexpr int32_t kLastVoiceRole = 8;
const char *voice_role_name(VoiceRole r);    // "a farmer"
const char *voice_topic_name(VoiceTopic t);  // "the rain", "the river" (what they speak of)

// A role belongs to a cell, not a person or a moving group. These keys are
// derived from the current economy and culture; they need no save data.
enum class RecurringRole : int32_t { RiverLanding, Granary };
struct RecurringVoiceKey {
    int32_t cell = -1;
    RecurringRole role = RecurringRole::RiverLanding;
    bool operator==(const RecurringVoiceKey &other) const { return cell == other.cell && role == other.role; }
    bool operator<(const RecurringVoiceKey &other) const {
        return cell != other.cell ? cell < other.cell : role < other.role;
    }
};
struct Society;
std::vector<RecurringVoiceKey> recurring_voice_roles(const Society &society);
// Whether a line can be said by someone of this group: no fields without farming, no herds without animals,
// no village from a band on the move, and nothing remembered from before it could have happened.
struct Group;
bool voice_fits(VoiceTopic topic, std::string_view line, const Group &group, double now_years);

struct Voice {
    int32_t id = 0;
    double years = 0.0;
    int32_t people = -1;
    int32_t group = -1;
    Vec3 place{0.0, 0.0, 1.0};
    std::string where;              // the group's place
    VoiceRole role = VoiceRole::Farmer;
    VoiceTopic topic = VoiceTopic::Dry;
    std::string speaker;            // a name in the world's sound
    std::string text;               // what they say
    std::string truth;              // what is really going on (for a misleading voice, why it was wrong)
    bool misleading = false;
    int32_t problem = -1;           // the trouble it speaks of
    bool resolved = false;          // the trouble is over: a misleading voice can be explained
    double resolved_years = -1.0;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

struct RecurringVoiceChange {
    double years = 0.0;
    std::string text;
};

// A place's role and the words selected for it over time.
struct RecurringVoice {
    RecurringVoiceKey key;
    std::string label;
    bool active = true;
    std::vector<Voice> history;
    std::vector<RecurringVoiceChange> changes;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

}  // namespace societas
