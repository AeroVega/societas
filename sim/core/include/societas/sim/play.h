#pragma once
// Sandbox and Chronicles (sim/modes.h): the resource editor, the
// interventions the game follows, and the generation's jump.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "societas/sim/society.h"

namespace societas {

// "6 mana" in a game that pays, "free in Sandbox" in one that doesn't.
std::string paid_words(const Society &s, double cost);

// --- The resource editor -----------------------------------------------------------------

// What an edit would do, worked out before anything is paid or changed.
struct ResourcePlan {
    bool valid = false;
    std::string reason;          // why not, in words
    ResourceKind kind = ResourceKind::Forest;
    int32_t good = -1;           // the mineral, the living kind or the good
    bool add = true;
    int32_t cell = -1;
    Vec3 center{0.0, 0.0, 1.0};
    int32_t rings = 0;
    double amount = 0.0;
    int32_t group = -1;          // the village it touches most (Stock: the village edited)
    std::vector<int32_t> cells;
    double cost = 0.0;           // Mana (0 in Sandbox)
    bool affordable = false;
    std::string name;            // "Plant forest at the hills of Tavi"
    std::string before, after;   // the place's state, in words
    std::string summary;         // what follows from it, and what doesn't
    std::string goal, caveat;    // what it would be judged by, and what may stand in the way (goal_of)
    struct Affected {
        int32_t group = -1;
        std::string place;
        double people = 0.0;
        std::string how;         // in words: what changes for them
        bool loses = false;
        bool maybe = false;      // it may come to them, by their own choices
    };
    std::vector<Affected> affected;
};

// One row of the editor at a place: what is there now, and the two edits.
struct ResourceRow {
    ResourceKind kind = ResourceKind::Forest;
    int32_t good = -1;
    std::string label;           // "Forest", "Copper", "Salt", "Grain in store"
    std::string state;           // "deep forest (82%)", "none", "41 units, 0.6 years of use"
    bool present = false;
    ResourcePlan add, remove;
};

struct ResourceSite {
    bool valid = false;
    std::string reason;
    int32_t cell = -1;
    Vec3 center{0.0, 0.0, 1.0};
    std::string place;
    int32_t group = -1;          // the village here or beside it (-1: none)
    std::string group_name;
    std::vector<ResourceRow> rows;
};

// What lies at a place, natural sources first, then what the village there holds.
ResourceSite resource_site(const Society &s, SocietyWorld &world, const Vec3 &where, int rings, double now_years);
ResourcePlan plan_resource(const Society &s, SocietyWorld &world, ResourceKind kind, int32_t good, bool add,
                           const Vec3 &where, int rings, double amount, int32_t group, double now_years);
// Pays (by the mode) and makes a supported edit, and records it. The world's
// sources must then be set again (source_edits) and the wild kinds synced.
bool edit_resource(Society &s, SocietyWorld &world, const ResourcePlan &plan, double now_years);
// The natural sources as the edits leave them, by cell.
std::vector<std::pair<int32_t, SourceEdit>> source_edits(const Society &s);
// Living Resources' wild mask with the editor's wild kinds added and taken away (sync_living).
void apply_wild_edits(const Society &s, SocietyWorld &world, std::vector<living::Bits> &wild);

// --- A route, from both ends ----------------------------------------------------------------

// What a trade route between two villages means to each of them, read from
// their ledgers: what goes each way, how much of the taker's use it covers,
// who else could supply it, and what the people at either end said lately.
struct RouteEnd {
    int32_t group = -1;
    std::string place;
    double people = 0.0;
    int32_t level = 0;            // SettlementLevel (or rank, for towns and cities)
    Vec3 where{0.0, 0.0, 1.0};
    std::vector<std::string> lines;   // what this route is to them, in words
    struct Said {
        std::string text, speaker;
        double years = 0.0;
        bool own = true;              // said here; false: by their own people nearby (an end no one here spoke from)
        std::string where;            // where it was said
    };
    std::vector<Said> said;           // their recent voices (at most three), or their people's nearest (at most two)
    // Their trader on this route's main cargo, as it stands now: every word from the route's own
    // numbers (what arrives, what share of their use or make it is, who else sells, what is lost,
    // how long it has run). Empty when nothing moves between them.
    Said trader;
};
struct RouteStory {
    bool valid = false;
    std::string title;                // "Tavi and Mimimis"
    RouteEnd a, b;
    std::vector<Vec3> path;           // the way the goods travel, from a's end to b's
    double land_days = 0.0, river_days = 0.0, sea_days = 0.0;
    // The cargo to follow: the biggest open route between them.
    int32_t route = -1, from = -1, to = -1, good = -1;
    double amount = 0.0;              // arrived over the last full year
    double delivered = 1.0;
    double cargo_years = -1.0;        // the last season it carried
    std::string cargo;                // "timber from Tavi to Mimimis"
    // How the way stands: goods came in the last year or this one; it is open and nothing came; it is
    // closed (when and why); or no goods have gone between them.
    enum class Status : uint8_t { Active, Quiet, Closed, None };
    Status status = Status::None;
    double closed_years = -1.0;
    std::string closed_why;
    // The last season's load that went between them, by whichever route carried last.
    struct Load {
        int32_t route = -1, from = -1, to = -1, good = -1;
        double years = -1.0, sent = 0.0, arrived = 0.0;
        double land_days = 0.0, river_days = 0.0, sea_days = 0.0;
        std::vector<int32_t> hops;    // the villages it went through, ends included
    } load;
};
RouteStory route_story(const Society &s, SocietyWorld &world, int32_t a, int32_t b, double now_years);

// --- Interventions followed ----------------------------------------------------------------

// What an act would be judged by, worked out from the world as it stands before the act: the goal and
// its numbers in words (Watch::goal, empty where the act can't be made or isn't followed), and what may
// stand in its way (Watch::caveat). Previews show it, and the act is then followed by it.
Watch goal_of(const Society &s, SocietyWorld &world, const ToolPreview &plan, double now_years);
Watch goal_of(const Society &s, SocietyWorld &world, const RiverPlan &plan, double now_years);
Watch goal_of(const Society &s, SocietyWorld &world, const ShapePlan &plan, double now_years);
Watch goal_of(const Society &s, SocietyWorld &world, const EasePlan &plan, double now_years);
Watch goal_of(const Society &s, SocietyWorld &world, const RevealPlan &plan, double now_years);
Watch goal_of(const Society &s, SocietyWorld &world, const PowerPlan &plan, double now_years);
Watch goal_of(const Society &s, SocietyWorld &world, const ResourcePlan &plan, double now_years);
Watch goal_of_inspiration(const Society &s, SocietyWorld &world, int32_t group, int choice, double now_years);
Watch goal_of_council(const Society &s, SocietyWorld &world, int32_t war_record, double now_years);
// The player's act told in `record` (with a place) is followed until it shows how it came out.
void follow_intervention(Society &s, int32_t record, Watch goal);
// "met its goal", "helped, but fell short of its goal", ... after the act's name.
const char *verdict_words(const Watch &w);
// The good a source or a stock is about (timber for a forest, the mineral for a deposit, ...).
int resource_good(ResourceKind kind, int good);

// --- The generation's jump -----------------------------------------------------------------

// Whether a jump can begin now, and if not, why (in words).
bool can_jump(const Society &s, std::string *why = nullptr);
// What a Chronicles player must do for the next jump, in words (empty when it is ready or free).
std::string jump_qualification(const Society &s);
// Starts a jump of `years` from now: the world as it stands is kept for the report.
void begin_jump(Society &s, SocietyWorld &world, double now_years, double years);
// Ends it (at its end, or early): the report of what changed.
void end_jump(Society &s, SocietyWorld &world, double now_years);

}  // namespace societas
