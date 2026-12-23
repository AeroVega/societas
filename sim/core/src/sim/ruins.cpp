// Ruins That Remain: see sim/ruins.h for the rules.
#include "societas/sim/ruins.h"

#include <algorithm>
#include <cmath>

#include "societas/sim/look.h"
#include "societas/sim/people.h"
#include "societas/sim/society.h"
#include "society_internal.h"

namespace societas {

namespace ruins {

namespace {

// How a material wears. `speed` is effective years per year, from dry
// (reclaim 0) to wet (reclaim 1); `end[i]` is the effective age at which stage
// i ends, so the stages are Fresh, Weathered, Overgrown, Mound and a Trace
// that ends in nothing. Daub, timber, mud brick, stone, then works.
struct Row {
    double dry, wet;
    double end[5];
};
constexpr Row kRows[5] = {
    {0.25, 1.6, {6.0, 40.0, 240.0, 420.0, 800.0}},      // daub
    {0.30, 2.5, {6.0, 30.0, 160.0, 300.0, 600.0}},      // timber: the fastest to rot
    {0.08, 3.0, {6.0, 40.0, 150.0, 300.0, 600.0}},      // mud brick: slumps fast in rain, keeps in the dry
    {0.25, 2.0, {15.0, 100.0, 400.0, 900.0, 1800.0}},   // stone: lasts longest
    {0.06, 0.5, {30.0, 200.0, 800.0, 1800.0, 3600.0}},  // works: roads, banks, terraces, beds, landings
};
constexpr int kWorksRow = 4;

double speed_of(const Row &r, double reclaim) {
    return r.dry * std::pow(r.wet / r.dry, std::clamp(reclaim, 0.0, 1.0));
}

StageAt stage_in(const Row &r, double years_since, double reclaim) {
    StageAt out;
    const double eff = std::max(0.0, years_since) * speed_of(r, reclaim);
    double from = 0.0;
    for (int i = 0; i < 5; ++i) {
        if (eff < r.end[i]) {
            out.stage = static_cast<Stage>(i);
            out.t = static_cast<float>((eff - from) / (r.end[i] - from));
            return out;
        }
        from = r.end[i];
    }
    out.stage = kTrace;
    out.t = 1.0f;
    out.gone = true;
    return out;
}

int row_of(int material) { return std::clamp(material, 0, 3); }

double starts_in(const Row &r, double reclaim, Stage stage) {
    return stage == kFresh ? 0.0 : r.end[static_cast<int>(stage) - 1] / speed_of(r, reclaim);
}

}  // namespace

StageAt ruin_stage(double years_since, int material, double reclaim) {
    return stage_in(kRows[row_of(material)], years_since, reclaim);
}

StageAt works_stage(double years_since, double reclaim) { return stage_in(kRows[kWorksRow], years_since, reclaim); }

double stage_starts(int material, double reclaim, Stage stage) { return starts_in(kRows[row_of(material)], reclaim, stage); }

double works_stage_starts(double reclaim, Stage stage) { return starts_in(kRows[kWorksRow], reclaim, stage); }

double reclaim_of(double rain_mm, double temp_c) {
    const double wet = std::clamp((rain_mm - 200.0) / 1300.0, 0.0, 1.0);
    const double warm = std::clamp((temp_c + 5.0) / 30.0, 0.0, 1.0);
    return std::clamp(wet * (0.5 + 0.5 * warm), 0.0, 1.0);
}

bool ruin_gone(const Mark &m, double now) {
    const double years = now - m.years;
    if (!ruin_stage(years, m.material, m.reclaim).gone) return false;
    return m.works == 0u || works_stage(years, m.reclaim).gone;
}

const char *material_name(int material) {
    switch (material) {
        case look::kTimber: return "timber";
        case look::kMudbrick: return "mud brick";
        case look::kStone: return "stone";
        default: return "daub";
    }
}

int homes_for(int level, double population, bool foragers) {
    static const int kBase[4] = {1, 4, 7, 11};
    const int pop_tier = population >= 900.0 ? 3 : population >= 380.0 ? 2 : population >= 160.0 ? 1 : 0;
    const int tier = std::clamp(std::max(level, pop_tier), 0, 3);
    const double p = std::max(population, 950.0);
    const int extra = std::min(15, static_cast<int>(std::floor(std::log(p / 950.0) * 5.5)));
    return std::max(1, kBase[tier] + extra - (foragers ? 1 : 0));
}

namespace {

std::string works_list(const Mark &m) {
    std::string out;
    auto add = [&](const char *w) { out += (out.empty() ? "" : ", ") + std::string(w); };
    if (m.works & kRoad) add("a road bed");
    if (m.works & kFields) add("field banks");
    if (m.works & kTerraces) add("terraces");
    if (m.works & kCanal) add("a canal bed");
    if (m.works & kLanding) add("a landing");
    if (m.works & kPalisade) add(m.material == look::kStone ? "a stone wall line" : "a palisade line");
    const size_t at = out.rfind(", ");
    if (at != std::string::npos) out.replace(at, 2, " and ");
    return out;
}

}  // namespace

std::string ruin_left(const Mark &m, double now) {
    const double years = now - m.years;
    const Stage houses = ruin_stage(years, m.material, m.reclaim).stage;
    const bool gone = ruin_stage(years, m.material, m.reclaim).gone;
    const char *mat = material_name(m.material);
    std::string out;
    switch (houses) {
        case kFresh:
            out = m.burned ? std::string("Scorched ") + mat + " walls and burned roof beams"
                           : std::string("Empty ") + mat + " houses, their roofs just beginning to fall";
            break;
        case kWeathered:
            out = m.material == look::kTimber    ? "Rotting timber frames and fallen roofs"
                  : m.material == look::kMudbrick ? "Slumping mud-brick walls, their roofs gone"
                  : m.material == look::kStone    ? "Standing stone walls, their roofs gone"
                                                  : "Cracked daub walls, their roofs fallen in";
            break;
        case kOvergrown:
            out = m.material == look::kTimber    ? "Rotted posts and hollows under growth"
                  : m.material == look::kMudbrick ? "Melted mud-brick stumps under growth"
                  : m.material == look::kStone    ? "Stone walls half-buried in growth"
                                                  : "Low daub footings under growth";
            break;
        case kMound: out = "Low mounds where the houses stood"; break;
        case kTrace: out = gone ? "Nothing of the houses" : "A faint rise in the ground where the houses stood"; break;
    }
    if (m.works != 0u) {
        const Stage w = works_stage(years, m.reclaim).stage;
        const std::string list = works_list(m);
        out += w <= kWeathered   ? "; still plain: " + list
               : w == kOvergrown ? "; grown over: " + list
               : w == kMound     ? "; low ridges of " + list
                                 : "; faint traces of " + list;
    }
    return out;
}

int importance(const Mark &m) { return m.myth >= 0 ? 2 : m.cause == RuinCause::Flood ? 1 : 0; }

namespace {

// The least important mark, the oldest of them (the first of equals).
size_t weakest(const std::vector<Mark> &marks) {
    size_t at = 0;
    for (size_t i = 1; i < marks.size(); ++i) {
        const int a = importance(marks[i]), b = importance(marks[at]);
        if (a < b || (a == b && marks[i].years < marks[at].years)) at = i;
    }
    return at;
}

void hold_cap(std::vector<Mark> &marks) {
    while (static_cast<int>(marks.size()) > kMaxRuins) marks.erase(marks.begin() + static_cast<long>(weakest(marks)));
}

}  // namespace

void add_mark(Society &s, Mark m) {
    s.marks.push_back(std::move(m));
    hold_cap(s.marks);
}

void age_marks(Society &s, const HexGrid &grid, double now) {
    s.marks.erase(std::remove_if(s.marks.begin(), s.marks.end(), [&](const Mark &m) { return ruin_gone(m, now); }),
                  s.marks.end());
    hold_cap(s.marks);
    // A later village on the cell, or beside it: the first one is kept on the ruin.
    for (Mark &m : s.marks) {
        if (m.later_years >= 0.0) continue;
        for (const Group &g : s.groups) {
            if (g.id == m.group || g.population <= 0.0 || g.founded_years <= m.years || g.cell < 0) continue;
            bool near = g.cell == m.cell;
            for (int e = grid.neighbor_begin(m.cell); e < grid.neighbor_end(m.cell) && !near; ++e) near = grid.neighbor(e) == g.cell;
            if (!near) continue;
            if (m.later_years < 0.0 || g.founded_years < m.later_years) {
                m.later_years = g.founded_years;
                m.later_people = g.people;
            }
        }
    }
}

}  // namespace ruins

namespace detail {

Mark ruin_mark(Ctx &x, const Group &g, RuinCause cause, bool burned, MarkKind kind) {
    Mark m;
    m.cell = g.cell;
    m.years = x.now;
    m.kind = kind;
    m.people = g.people;
    m.group = g.id;
    m.cause = cause;
    m.burned = burned;
    m.site_rule = g.site_rule;
    m.market = g.toward;
    m.uphill = g.above_flood() && cause != RuinCause::Flood ? g.uphill : -1;  // a flood's mark is the village below
    SocietyWorld &world = x.world;
    const LandYield &y = world.land(g.cell);
    m.reclaim = static_cast<float>(ruins::reclaim_of(y.rain_mm, y.temp_c));
    for (const PeopleLook &k : people_looks(x.s, world, x.now))
        if (k.people == g.people) m.material = static_cast<int32_t>(k.wall);
    m.level = static_cast<int32_t>(settlement_level(g, y, x.now));
    m.homes = ruins::homes_for(m.level, g.population, g.way == Way::Foraging);
    uint32_t works = 0;
    if (g.way == Way::Farming) {
        works |= ruins::kFields;
        // Capabilities You Can See: terraces are a capability, cut where a village took it up.
        if (g.culture.uses(culture::kTerraces)) works |= ruins::kTerraces;
    }
    if (g.culture.uses(culture::kCanals)) works |= ruins::kCanal;
    if (g.culture.uses(culture::kPalisades)) works |= ruins::kPalisade;
    for (const TradeLink &l : x.s.links) {
        if (l.a != g.id && l.b != g.id) continue;
        if (l.land > 0.0 && l.path.size() > 1) works |= ruins::kRoad;
        if (l.river > 0.0 || l.sea > 0.0) works |= ruins::kLanding;
    }
    m.works = works;
    return m;
}

}  // namespace detail

}  // namespace societas
