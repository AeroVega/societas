#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

struct Society;
class SocietyWorld;
struct Species;

// News That Scales: scores every society event against a threshold that rises
// with the world, sorts it into three tiers (headline, feed, record), and
// gathers routine events into regional or decade summaries.
//
// Purely observational: never changes simulation outcomes and stays
// deterministic from the saved state.
namespace news {

constexpr int kKinds = 16;          // matches InterruptKind 0..15 in society.h
constexpr size_t kMaxFeed = 60;     // newest items kept in the live feed
constexpr double kActedYears = 25.0;  // news is marked as near an act for this long

enum class FirstScope : int32_t {
    None = 0,
    People = 1,    // first of its kind for a people
    Landmass = 2,  // first of its kind on a continent / landmass
    World = 3,     // first of its kind in the world
};

enum class Override : int32_t {
    Auto = 0,    // scaled against the world's threshold
    Always = 1,  // always interrupts as a headline (pauses)
    Never = 2,   // never interrupts (goes to feed / record only)
};
constexpr int32_t kLastOverride = 2;

enum class Tier : int32_t {
    Record = 0,    // kept in the record only
    Feed = 1,      // shown in the live feed (or gathered into a summary)
    Headline = 2,  // interrupts the player (pauses or slows time)
};

// Bucket categories for gathering sub-threshold events into summaries.
enum class Bucket : int32_t {
    None = 0,
    Trouble = 1,     // food warnings/crises by (decade, region, problem kind)
    Settled = 2,     // new permanent villages / settlements by (decade, region)
    Moved = 3,       // migrations after hunger by (decade, region)
    Culture = 4,     // capabilities & practices by (decade, practice or general)
    Raid = 5,        // raids and raid warnings by (decade, kind)
    Contact = 6,     // new contacts / trade by (decade)
    Myth = 7,        // new stories by (decade)
    Upheaval = 8,    // tremors / eruptions by (decade, kind)
};

struct Event {
    int32_t kind = 0;               // InterruptKind
    std::string text;
    bool has_place = false;
    Vec3 place{0.0, 0.0, 1.0};
    int32_t problem = -1;
    double people = 0.0;            // people affected (0 -> inferred from problem/group/people_id)
    int32_t group_id = -1;          // group directly involved, if any
    int32_t people_id = -1;         // people directly involved, if any
    int32_t other_people_id = -1;   // second people (contact, raid, war, peace)
    FirstScope first = FirstScope::None;
    int32_t subkind = -1;           // ProblemKind for trouble, practice index for culture
    std::string place_name;         // optional place or region label for summaries
    bool own = false;               // the outcome of an act the player made: it always matters
};

struct ScoreParts {
    double share = 0.0;     // share of the world's people touched
    double first = 0.0;     // first of its kind (world, landmass, people)
    double severity = 0.0;  // base severity of the event kind
    double rarity = 0.0;    // rarer kinds score higher; bursts dampen
    double total = 0.0;     // sum of the above
};

struct FeedItem {
    int32_t id = 0;
    double years = 0.0;          // most recent event year
    double first_years = 0.0;    // first event year in a summary
    int32_t kind = 0;            // InterruptKind
    Tier tier = Tier::Feed;
    double weight = 0.0;
    double threshold = 0.0;
    bool followed = false;       // touches a followed place or people
    bool acted = false;          // touches a place the player recently acted on
    bool paused = false;
    bool slowed = false;
    bool summary = false;        // gathered summary of multiple events
    int32_t count = 1;           // events gathered
    double people = 0.0;         // people touched (sum for summaries)
    int32_t bucket_decade = -1;
    Bucket bucket = Bucket::None;
    int32_t bucket_scope = -1;   // region id, practice id, or problem kind
    int32_t bucket_subkind = -1;
    std::string place_name;      // representative place / region name
    std::string title;           // display line
    bool has_place = false;
    Vec3 place{0.0, 0.0, 1.0};
    int32_t problem = -1;
    int32_t group_id = -1;
    int32_t people_id = -1;

    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// Saved on Society (save version 35). Keeps overrides, rarity history and the live feed.
struct State {
    uint32_t always_mask = 0;
    uint32_t never_mask = 0;
    std::array<int32_t, kKinds> kind_counts{};
    std::array<double, kKinds> last_kind_years{};
    int32_t next_id = 1;
    int32_t feed_key = 0;
    size_t first_uses_seen = 0;  // index into Society::first_uses already summarized
    std::vector<FeedItem> feed;

    State() { last_kind_years.fill(-1e9); }
    void clear();
    Override override_of(int32_t kind) const;
    bool set_override(int32_t kind, Override mode);  // kind == -1 resets all to Auto
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// The bar that rises with the world's population and settlement count.
double threshold(double world_population, size_t place_count);

// Base severity for each InterruptKind.
double kind_severity(int32_t kind);

// Pure weighting formula (testable without a full Simulation).
ScoreParts score(const Event &ev, double world_population, int32_t kind_count, double years_since_last);

// Whether an event touches a followed place or people.
bool touches_followed(const Society &s, const Event &ev);

// Whether an event touches a place the player recently acted on (weather,
// river move, land edit, spring, pass, outbreak, or a problem caused by one).
bool touches_acted(const Society &s, const SocietyWorld &world, const Event &ev, double now_years);

// Formats a gathered summary line ("12 villages took up granaries this decade",
// "A dry decade near ...: 40 villages short of food", etc.).
std::string summary_title(const FeedItem &item);

// Summarizes village-level capability adoptions recorded in Society::first_uses
// since the last check into the decade's feed summaries.
void summarize_capabilities(Society &s, SocietyWorld &world, double now_years);

}  // namespace news
}  // namespace societas
