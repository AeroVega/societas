#include "societas/sim/society.h"

#include "society_internal.h"
#include "societas/sim/planet_water.h"
#include "societas/sim/play.h"
#include "societas/sim/settlements.h"
#include "societas/sim/simulation.h"  // the save version
#include "societas/sim/start.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <limits>
#include <queue>

#include "societas/util/check.h"
#include "societas/util/half.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"
#include "societas/util/thread_scratch.h"

namespace societas {

namespace detail {

void put_vec(ByteWriter &w, const Vec3 &v) {
    w.put(v.x);
    w.put(v.y);
    w.put(v.z);
}

bool get_vec(ByteReader &r, Vec3 &v) {
    return r.get(v.x) && r.get(v.y) && r.get(v.z) && std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool get_finite(ByteReader &r, double &v) { return r.get(v) && std::isfinite(v); }

bool get_bool(ByteReader &r, bool &v) {
    uint8_t b = 0;
    if (!r.get(b)) return false;
    v = b != 0;
    return true;
}

void put_ids(ByteWriter &w, const std::vector<int32_t> &v) {
    w.put<uint32_t>(static_cast<uint32_t>(v.size()));
    for (int32_t x : v) w.put(x);
}

bool get_ids(ByteReader &r, std::vector<int32_t> &v) {
    uint32_t n = 0;
    if (!r.get(n) || n > 4096) return false;
    v.resize(n);
    for (int32_t &x : v)
        if (!r.get(x)) return false;
    return true;
}

std::string pct(double share) { return thousands(std::max(0.0, share) * 100.0) + "%"; }

std::string sentence(std::string s) {
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A');
    return s;
}

// Adds a sentence to a record entry's story, once. A problem that keeps
// coming back tells its returns without growing its entry without end: the
// story stays well inside what a save reads back (16 KiB).
constexpr size_t kMaxStoryBytes = 4000;
void tell(std::string &story, const std::string &more) {
    if (story.find(more) != std::string::npos || story.size() + more.size() > kMaxStoryBytes) return;
    story += more;
}

std::string people_words(double n) {
    if (n < 1.5) return "one person";
    if (n >= 10000.0) return thousands(std::round(n / 100.0) * 100.0) + " people";
    if (n >= 1000.0) return thousands(std::round(n / 10.0) * 10.0) + " people";
    return thousands(n) + " people";
}

std::string town(const Group &g) { return g.name.empty() ? g.place : g.name; }

std::string town_in(const Group &g) {
    if (g.name.empty()) return g.place;
    const bool on = g.place.rfind("the coast", 0) == 0 || g.place.rfind("the lake shore", 0) == 0 || g.place.find(" plain of ") != std::string::npos;
    return g.name + (on ? " on " : " in ") + g.place;
}

std::string months_words(double food_year) {
    const double m = std::max(0.0, food_year) * 12.0;
    if (m < 0.5) return "no food";
    if (m >= 11.5) return m >= 23.5 ? thousands(m / 12.0) + " years of food" : "a year of food";
    return thousands(m) + (std::lround(m) == 1 ? " month of food" : " months of food");
}

std::string duration_words(double years) {
    const double m = std::max(0.0, years) * 12.0;
    if (m < 0.5) return "less than a month";
    if (m >= 11.5) return m >= 23.5 ? thousands(m / 12.0) + " years" : "a year";
    return thousands(m) + (std::lround(m) == 1 ? " month" : " months");
}

uint64_t key_of(uint64_t seed, uint64_t a, uint64_t b, uint64_t c) {
    uint64_t k = hash64(seed ^ 0xA0761D6478BD642Full);
    k = hash64(k ^ a * 0x9E3779B97F4A7C15ull);
    k = hash64(k ^ b * 0xBF58476D1CE4E5B9ull);
    return hash64(k ^ c * 0x94D049BB133111EBull);
}

double unit(uint64_t key) {
    uint64_t s = key;
    return static_cast<double>(splitmix64(s) >> 11) * (1.0 / 9007199254740992.0);
}

// Moves a direction `km` along the surface toward a bearing given by an
// east and a north component.
Vec3 travel(const Vec3 &from, double east_c, double north_c, double km, double radius_km) {
    const Vec3 a = normalize(from);
    Vec3 east = cross(Vec3{0.0, 0.0, 1.0}, a);
    if (length(east) < 1e-9) east = Vec3{1.0, 0.0, 0.0};
    east = normalize(east);
    const Vec3 north = cross(a, east);
    double l = std::sqrt(east_c * east_c + north_c * north_c);
    if (l < 1e-9) {
        east_c = 1.0;
        north_c = 0.0;
        l = 1.0;
    }
    const Vec3 dir = normalize(east * (east_c / l) + north * (north_c / l));
    const double ang = km / radius_km;
    return normalize(a * std::cos(ang) + dir * std::sin(ang));
}

}  // namespace detail

using namespace detail;

// --- The player's weather ---------------------------------------------------------------

const ToolRules &tool_rules(WeatherTool tool) {
    // Rain: half a year, up to 240 mm more at the centre, 250 km; the air
    // downwind is left drier (20% less rain at the echo's centre). Clear
    // skies: half a year, 70% of the rain held back at
    // the centre and a sunnier, warmer season (+1.5 C); half the water held
    // back falls downwind.
    static const ToolRules rain{"Rain", 10.0, 250.0, 0.5, 240.0, 0.0, 0.0, 0.2};
    static const ToolRules clear{"Clear skies", 8.0, 250.0, 0.5, 0.0, 0.7, 1.5, 0.5};
    static const ToolRules thaw{"Early thaw", 7.0, 165.0, 0.25, 0.0, 0.15, 5.0, 0.65};
    static const ToolRules mist{"Sea mist", 6.0, 120.0, 0.25, 55.0, 0.0, -2.5, 0.08};
    static const ToolRules monsoon{"Monsoon", 22.0, 420.0, 0.75, 480.0, 0.0, -0.5, 0.35};
    // Powers That Grow: weather over years, over a province. A wet decade
    // brings a third more rain for ten years (the air downwind left drier by a
    // quarter of what fell); a dry decade holds back a third and warms the land
    // a little, the water falling downwind; a warm or cold decade shifts the
    // warmth by 1.2 C. Facts first: decade-long rain anomalies of 20 to 40%
    // (the Sahel's wet 1950s and dry 1970s and 80s, the Dust Bowl) and runs of
    // years 1 to 1.5 C warmer or colder (the Medieval warm spell, the cold
    // decades after great eruptions) changed harvests for a generation.
    static const ToolRules wet{"A wet decade", 40.0, 600.0, 10.0, 0.0, -0.33, 0.0, 0.25};
    static const ToolRules dry{"A dry decade", 40.0, 600.0, 10.0, 0.0, 0.33, 0.3, 0.25};
    static const ToolRules warm{"A warm decade", 35.0, 700.0, 10.0, 0.0, 0.0, 1.2, 0.0};
    static const ToolRules cold{"A cold decade", 35.0, 700.0, 10.0, 0.0, 0.0, -1.2, 0.0};
    switch (tool) {
        case WeatherTool::WetDecade: return wet;
        case WeatherTool::DryDecade: return dry;
        case WeatherTool::WarmDecade: return warm;
        case WeatherTool::ColdDecade: return cold;
        case WeatherTool::Thaw: return thaw;
        case WeatherTool::Mist: return mist;
        case WeatherTool::Monsoon: return monsoon;
        case WeatherTool::ClearSkies: return clear;
        default: return rain;
    }
}

double event_falloff(const WeatherEvent &e, const Vec3 &at, double planet_radius_km) {
    const double e2 = dot(e.center, e.center), a2 = dot(at, at);
    if (e2 <= 0.0 || a2 <= 0.0) return 0.0;
    const double r_rad = e.radius_km / planet_radius_km;
    double cos_ang = dot(e.center, at);
    if (std::fabs(e2 - 1.0) > 1e-12 || std::fabs(a2 - 1.0) > 1e-12) cos_ang /= std::sqrt(e2 * a2);
    // cos(r) >= 1 - r^2/2 for all r >= 0: reject out-of-range cells with zero trig calls.
    if (r_rad < kPi && cos_ang <= 1.0 - 0.5 * r_rad * r_rad) return 0.0;
    const double d = std::acos(std::clamp(cos_ang, -1.0, 1.0)) * planet_radius_km;
    if (d >= e.radius_km) return 0.0;
    const double q = 1.0 - (d / e.radius_km) * (d / e.radius_km);
    return q * q;
}

double event_share(const WeatherEvent &e, double from, double to) {
    const double span = e.end_years - e.start_years;
    if (span <= 0.0 || to <= from) return 0.0;
    const double overlap = std::min(to, e.end_years) - std::max(from, e.start_years);
    return std::clamp(overlap / span, 0.0, 1.0);
}

double event_shown(const WeatherEvent &e, double now, double speed_years_per_s) {
    const double ramp = std::min(0.04, kEventRampSeconds * std::max(speed_years_per_s, 0.0));
    if (ramp <= 0.0) return now >= e.start_years && now <= e.end_years ? 1.0 : 0.0;
    if (now < e.start_years || now > e.end_years + ramp) return 0.0;
    // Pinning a forecast pauses the world. Let the first shower or clearing
    // and its downwind shift show even then. Wet ground and food still need time to pass.
    const double onset = (e.tool == WeatherTool::Rain || e.tool == WeatherTool::ClearSkies) ? 0.4 : 0.0;
    return std::min(std::max(onset, smooth01((now - e.start_years) / ramp)), 1.0 - smooth01((now - e.end_years) / ramp));
}

double event_ground_shown(const WeatherEvent &e, double now, double speed_years_per_s) {
    const double yps = std::max(speed_years_per_s, 0.0);
    const double ramp = std::max(std::min(0.12, kGroundRampSeconds * yps), 1e-12);
    const double linger = std::max(std::min(0.5, kGroundLingerSeconds * yps), 1e-12);
    if (now < e.start_years) return 0.0;
    const double in = smooth01((now - e.start_years) / ramp);
    if (now <= e.end_years) return in;
    return in * (1.0 - smooth01((now - e.end_years) / linger));
}

void WeatherEvent::save(ByteWriter &w) const {
    w.put(id);
    w.put(static_cast<int32_t>(tool));
    put_vec(w, center);
    w.put(radius_km);
    w.put(start_years);
    w.put(end_years);
    w.put(rain_mm);
    w.put(hold_share);
    w.put(warm_c);
    w.put(parent);
    w.put(record);
    w.put(helped);
    w.put(harmed);
    w.put(people_helped);
    w.put(people_harmed);
    w.put<uint8_t>(flooded ? 1 : 0);
    w.put<uint8_t>(settled ? 1 : 0);
    put_ids(w, helped_groups);
    put_ids(w, harmed_groups);
}

bool WeatherEvent::load(ByteReader &r) {
    int32_t t = 0;
    uint8_t f = 0, s = 0;
    if (!r.get(id) || !r.get(t) || t < 0 || t > kLastWeatherTool || !get_vec(r, center) || !get_finite(r, radius_km) ||
        !get_finite(r, start_years) || !get_finite(r, end_years) || !get_finite(r, rain_mm) ||
        !get_finite(r, hold_share) || !get_finite(r, warm_c) || !r.get(parent) || !r.get(record) ||
        !get_finite(r, helped) || !get_finite(r, harmed) || !get_finite(r, people_helped) ||
        !get_finite(r, people_harmed) || !r.get(f) || !r.get(s) || !get_ids(r, helped_groups) ||
        !get_ids(r, harmed_groups))
        return false;
    tool = static_cast<WeatherTool>(t);
    flooded = f != 0;
    settled = s != 0;
    return radius_km > 0.0;
}

// --- Problems, the record, interrupts ---------------------------------------------------

const char *problem_kind_name(ProblemKind k) {
    switch (k) {
        case ProblemKind::Drought: return "drought";
        case ProblemKind::Flood: return "flood";
        case ProblemKind::Cold: return "cold";
        case ProblemKind::Crowding: return "crowding";
    }
    return "drought";
}

void Problem::save(ByteWriter &w) const {
    w.put(id);
    w.put(static_cast<int32_t>(kind));
    w.put(static_cast<int32_t>(stage));
    w.put(began_years);
    w.put(warned_years);
    w.put(crisis_years);
    w.put(ended_years);
    put_vec(w, center);
    w.put(radius_km);
    put_ids(w, groups);
    w.put_string(place);
    put_vec(w, target);
    w.put(people);
    w.put(food_year);
    w.put(harvest_outlook);
    w.put(before_people);
    w.put(before_food_year);
    w.put(deaths);
    w.put(left);
    w.put(quiet);
    w.put<uint8_t>(averted ? 1 : 0);
    w.put(returns);
    w.put<uint8_t>(alerted ? 1 : 0);
    w.put(record);
    w.put(move_record);
    w.put_string(cause);
    w.put_string(advice);
    w.put(cause_record);
    w.put(kept_dry);
}

bool Problem::load(ByteReader &r) {
    int32_t k = 0, st = 0;
    uint8_t a = 0;
    if (!r.get(id) || !r.get(k) || k < 0 || k > kLastProblemKind || !r.get(st) || st < 0 || st > 3 ||
        !get_finite(r, began_years) || !get_finite(r, warned_years) || !get_finite(r, crisis_years) ||
        !get_finite(r, ended_years) || !get_vec(r, center) || !get_finite(r, radius_km) || !get_ids(r, groups) ||
        !r.get_string(place, 4096) || !get_vec(r, target) || !get_finite(r, people) || !get_finite(r, food_year) ||
        !get_finite(r, harvest_outlook) || !get_finite(r, before_people) || !get_finite(r, before_food_year) ||
        !get_finite(r, deaths) || !get_finite(r, left) || !r.get(quiet) || !r.get(a) || !r.get(returns) || !get_bool(r, alerted) || !r.get(record) ||
        !r.get(move_record) || !r.get_string(cause, 4096) || !r.get_string(advice, 4096) || !r.get(cause_record) ||
        !get_finite(r, kept_dry) || kept_dry < 0.0)
        return false;
    kind = static_cast<ProblemKind>(k);
    stage = static_cast<ProblemStage>(st);
    averted = a != 0;
    return true;
}

void RecordEntry::save(ByteWriter &w) const {
    w.put(id);
    w.put(years);
    w.put(updated_years);
    w.put(static_cast<int32_t>(kind));
    w.put_string(title);
    w.put_string(text);
    w.put_string(cause);
    w.put_string(effect);
    w.put_string(next);
    w.put<uint8_t>(has_place ? 1 : 0);
    put_vec(w, place);
    w.put<uint8_t>(has_before ? 1 : 0);
    w.put<uint8_t>(has_after ? 1 : 0);
    w.put(before_people);
    w.put(before_food_year);
    w.put(before_harvest);
    w.put(after_people);
    w.put(after_food_year);
    w.put(after_harvest);
    w.put(problem);
    w.put<uint8_t>(open ? 1 : 0);
    w.put(people);
    w.put(cause_record);
}

bool RecordEntry::load(ByteReader &r) {
    int32_t k = 0;
    uint8_t hp = 0, hb = 0, ha = 0, o = 0;
    if (!r.get(id) || !get_finite(r, years) || !get_finite(r, updated_years) || !r.get(k) || k < 0 ||
        k > kLastRecordKind || !r.get_string(title, 4096) || !r.get_string(text, 1 << 14) ||
        !r.get_string(cause, 1 << 14) || !r.get_string(effect, 1 << 14) || !r.get_string(next, 1 << 14) ||
        !r.get(hp) || !get_vec(r, place) || !r.get(hb) || !r.get(ha) || !get_finite(r, before_people) ||
        !get_finite(r, before_food_year) || !get_finite(r, before_harvest) || !get_finite(r, after_people) ||
        !get_finite(r, after_food_year) || !get_finite(r, after_harvest) || !r.get(problem) || !r.get(o) ||
        !r.get(people) || !r.get(cause_record))
        return false;
    kind = static_cast<RecordKind>(k);
    has_place = hp != 0;
    has_before = hb != 0;
    has_after = ha != 0;
    open = o != 0;
    return true;
}

void Interrupt::save(ByteWriter &w) const {
    w.put(years);
    w.put(kind);
    w.put<uint8_t>(paused ? 1 : 0);
    w.put_string(text);
    w.put<uint8_t>(has_place ? 1 : 0);
    put_vec(w, place);
    w.put(problem);
    w.put(voice);
}

bool Interrupt::load(ByteReader &r) {
    uint8_t p = 0, h = 0;
    if (!get_finite(r, years) || !r.get(kind) || !r.get(p) || !r.get_string(text, 4096) || !r.get(h) ||
        !get_vec(r, place) || !r.get(problem) || !r.get(voice))
        return false;
    paused = p != 0;
    has_place = h != 0;
    return true;
}

const std::vector<ManaTrigger> &mana_triggers() {
    static const std::vector<ManaTrigger> t = {
        {kEarnedFirstHarvest, society::kFirstHarvestMana, "The first harvest"},
        {kEarnedRiver, 10.0, "The first village by a river"},
        {kEarnedBeyond, 15.0, "Beyond the homeland"},
        {kEarnedPop1k, 10.0, "A thousand people"},
        {kEarnedPop10k, 15.0, "Ten thousand people"},
        {kEarnedPop100k, 25.0, "A hundred thousand people"},
        {kEarnedPop1M, 40.0, "A million people"},
        {kEarnedHardTimes, 10.0, "They lived through hard times"},
        // Sprint 7 (in bit order: the view reads them by index).
        {kEarnedPeople, 15.0, "A people of their own"},
        {kEarnedTrade, 10.0, "The first trade between peoples"},
        {kEarnedMyth, 10.0, "A story is told"},
        // Powers That Grow: history that runs on with the world.
        {kEarnedPop10M, 60.0, "Ten million people"},
        {kEarnedPop100M, 90.0, "A hundred million people"},
        {kEarnedTown, 15.0, "The first town"},
        {kEarnedCity, 25.0, "The first city"},
        {kEarnedGreatCity, 40.0, "The first great city"},
    };
    return t;
}

// --- The society's state --------------------------------------------------------------------

double Society::population() const {
    double n = 0.0;
    for (const Group &g : groups) n += g.population;
    return n;
}

// Groups are kept in founding order (new ones are appended with the next id,
// gone ones are removed in place, and a save keeps the order), so their ids
// increase and a binary search finds one.
const Group *Society::group(int32_t id) const {
    // Ids rise along `groups` with few gaps, so guessing by interpolation finds
    // most in a step or two (a group is large: each probe is a cache miss);
    // a plain binary search finishes any that resist.
    size_t lo = 0, hi = groups.size();  // the answer lies in [lo, hi)
    for (int tries = 0; tries < 4 && lo < hi; ++tries) {
        const int64_t first = groups[lo].id, last = groups[hi - 1].id;
        if (id < first || id > last) return nullptr;
        const size_t at = last == first ? lo
            : lo + static_cast<size_t>((static_cast<int64_t>(id) - first) * static_cast<int64_t>(hi - 1 - lo) / (last - first));
        const int32_t found = groups[at].id;
        if (found == id) return &groups[at];
        if (found < id) lo = at + 1;
        else hi = at;
    }
    const auto it = std::lower_bound(groups.begin() + static_cast<std::ptrdiff_t>(lo), groups.begin() + static_cast<std::ptrdiff_t>(hi), id,
                                     [](const Group &g, int32_t v) { return g.id < v; });
    return it != groups.begin() + static_cast<std::ptrdiff_t>(hi) && it->id == id ? &*it : nullptr;
}

Group *Society::group(int32_t id) { return const_cast<Group *>(static_cast<const Society *>(this)->group(id)); }

const Problem *Society::problem(int32_t id) const {
    for (const Problem &p : problems)
        if (p.id == id) return &p;
    return nullptr;
}

RecordEntry *Society::entry(int32_t id) {
    for (RecordEntry &e : record)
        if (e.id == id) return &e;
    return nullptr;
}

RecordEntry &Society::add(RecordEntry e) {
    e.id = next_record++;
    // Simulation Pace: an event wakes the region it lands in (aggregates::update).
    if (aggregates.view_set && e.has_place && aggregates::wakes(static_cast<int32_t>(e.kind)))
        aggregates.events.push_back(e.place);
    if (e.updated_years == 0.0) e.updated_years = e.years;
    if (record.size() >= society::kMaxRecord) {
        // Sprint 8: the entries an old village site traces back to stay (a
        // few hops along their causes), so the place can still be read. Every
        // other ruin keeps the entry that tells its ending (Ruins That Remain).
        std::vector<int32_t> kept;
        for (const auto &trace : weather_traces) kept.push_back(trace.record);
        // Powers That Grow: what the springs, passes and outbreaks trace.
        for (const Spring &sp : springs) kept.push_back(sp.record);
        for (const Pass &p : passes) kept.push_back(p.record);
        for (const Outbreak &o : outbreaks) kept.push_back(o.record);
        for (const living::Range &r : living.ranges)  // Living Resources: the kinds the player let spread
            if (!r.native()) kept.push_back(r.record);
        if (promises.active() || promises.current == 0) kept.push_back(promises.origin);
        if (challenges.origin >= 0) kept.push_back(challenges.origin);
        for (const auto &charter : reserve_charters) kept.push_back(charter.record);
        for (const auto &project : projects) {
            kept.push_back(project.record);
            if (project.kind == NamesOfDead) kept.push_back(project.b);
        }
        if (!flame.branches.empty()) kept.push_back(flame.origin);
        if (flame.verdict >= 0) kept.push_back(flame.verdict);
        if (flame.trial.record >= 0) kept.push_back(flame.trial.record);
        if (auto *origin = entry(shared_fire.source)) {
            kept.push_back(origin->id);
            kept.push_back(origin->cause_record);
        }
        if (shared_fire.record >= 0) kept.push_back(shared_fire.record);
        // Sandbox and Chronicles: the interventions followed, the jump earned and the one under way.
        for (const Watch &w : play.watches) kept.push_back(w.record);
        if (play.ready_record >= 0) kept.push_back(play.ready_record);
        if (play.jump.record >= 0) kept.push_back(play.jump.record);
        // The resource edits of the last 40 years, and what came of them and of the interventions
        // followed (a bed found, a new route, a shortage, held or not): the news a busy world
        // would otherwise push out before the player reads it.
        {
            std::vector<int32_t> causes;
            for (const ResourceEdit &ed : play.edits)
                if (ed.record >= 0 && e.years - ed.years <= 40.0) causes.push_back(ed.record);
            for (const Watch &w : play.watches) causes.push_back(w.record);
            kept.insert(kept.end(), causes.begin(), causes.end());
            std::sort(causes.begin(), causes.end());
            for (const RecordEntry &at : record)
                if (at.cause_record >= 0 && std::binary_search(causes.begin(), causes.end(), at.cause_record)) kept.push_back(at.id);
        }
        for (const Mark &m : marks) {
            int32_t id = m.record;
            for (int hop = 0; hop < (m.kind == MarkKind::OldVillage ? 6 : 1) && id >= 0; ++hop) {
                const RecordEntry *at = entry(id);
                if (!at) break;
                kept.push_back(id);
                id = at->cause_record;
            }
        }
        // New finds and cargoes should not erase how a people came to live apart.
        for (const RecordEntry &at : record)
            if (at.kind == RecordKind::People) {
                const People *p = people_of(at.people);
                if (p && p->founded_years == at.years) kept.push_back(at.id);
            }
        // Legendary beasts: the last few dozen entries, so a story told over centuries can be read back.
        for (size_t i = record.size(), told = 0; i-- > 0 && told < legends::kKeptEntries;)
            if (record[i].kind == RecordKind::Beast) {
                kept.push_back(record[i].id);
                ++told;
            }
        // The arrival stays; then the oldest finished entry goes.
        for (size_t i = 1; i < record.size(); ++i)
            if (!record[i].open && std::find(kept.begin(), kept.end(), record[i].id) == kept.end()) {
                record.erase(record.begin() + static_cast<long>(i));
                break;
            }
        if (record.size() >= society::kMaxRecord) {
            // Even in a record full of protected sites, a retained trace
            // needs its source for both the map and the save reader.
            const auto discard = std::find_if(record.begin() + 1, record.end(), [&](const RecordEntry &r) {
                if (r.id == flame.origin || r.id == flame.verdict || r.id == flame.trial.record ||
                    r.id == shared_fire.source || r.id == shared_fire.record) return false;
                if (std::any_of(springs.begin(), springs.end(), [&](const Spring &x) { return x.record == r.id; }) ||
                    std::any_of(passes.begin(), passes.end(), [&](const Pass &x) { return x.record == r.id; }) ||
                    std::any_of(outbreaks.begin(), outbreaks.end(), [&](const Outbreak &x) { return x.record == r.id; }))
                    return false;
                return std::none_of(weather_traces.begin(), weather_traces.end(),
                                    [&](const WeatherTrace &trace) { return trace.record == r.id; });
            });
            record.erase(discard);
        }
    }
    record.push_back(std::move(e));
    return record.back();
}

double first_food_count(const Society &s, const HexGrid &grid, double planet_radius_km, int32_t record) {
    const double L = s.season_years;
    if (L <= 0.0) return -1.0;
    double first = -1.0;
    for (const WeatherEvent &e : s.events) {
        if (e.record != record) continue;
        // The season it was cast in, counted back from the one in progress.
        const int64_t back = std::max<int64_t>(0, static_cast<int64_t>(std::ceil((s.season_start_years - e.start_years) / L - 1e-9)));
        const int sy = static_cast<int>(((s.season - back) % people::kSeasons + people::kSeasons) % people::kSeasons);
        const double end = s.season_start_years + (1 - back) * L;
        for (const Group &g : s.groups) {
            if (g.population <= 0.0 || event_falloff(e, grid.center(g.cell), planet_radius_km) <= 0.0) continue;
            const bool waits = g.way == Way::Farming && !g.first_crop && sy > people::kHarvestSeason;
            const double at = waits ? end + L : end;
            if (at - L >= e.end_years) continue;   // over before that season began
            if (first < 0.0 || at < first) first = at;
        }
    }
    return first;
}

void WeatherTrace::credit(const Group &g, bool echo, double months) {
    auto it = std::find_if(changes.begin(), changes.end(), [&](const Change &c) { return c.group == g.id; });
    if (it == changes.end()) {
        changes.push_back({g.id, g.cell, g.population, g.place});
        it = changes.end() - 1;
    }
    (echo ? it->downwind : it->local) += months;
}

FoodExposure food_exposure(const Society &s, const Group &g, double ordinary_food, double now_years) {
    FoodExposure out;
    out.ordinary_food = std::max(0.0, ordinary_food);
    out.trade_food = std::max(0.0, g.econ.food_in + g.econ.transit);
    out.ordinary_total = out.ordinary_food + out.trade_food;
    out.stores_years = g.population > 0.0 ? g.stores / g.population : 0.0;
    std::vector<std::pair<int32_t, double>> downwind_by_group;
    for (const WeatherTrace &t : s.weather_traces) {
        double local_here = 0.0;
        for (const auto &c : t.changes) {
            if (c.group != g.id) continue;
            out.weather_local_months += c.local;
            out.weather_downwind_months += c.downwind;
            local_here += c.local;
        }
        if (local_here > 0.5) {
            for (const auto &c : t.changes)
                if (c.group != g.id && c.downwind < -0.5) downwind_by_group.emplace_back(c.group, c.downwind);
        }
    }
    std::sort(downwind_by_group.begin(), downwind_by_group.end(), [](const auto &a, const auto &b) {
        return a.first < b.first;
    });
    for (size_t i = 0; i < downwind_by_group.size();) {
        const int32_t gid = downwind_by_group[i].first;
        double loss = 0.0;
        while (i < downwind_by_group.size() && downwind_by_group[i].first == gid) {
            loss += downwind_by_group[i].second;
            ++i;
        }
        if (!s.group(gid)) continue;
        if (out.downwind_harmed < 0 || loss < out.downwind_loss_months) {
            out.downwind_harmed = gid;
            out.downwind_loss_months = loss;
        }
    }
    for (const WeatherEvent &e : s.events) {
        if (!e.player() || e.settled || e.end_years <= now_years) continue;
        if (e.rain_mm <= 0.0 && e.hold_share >= 0.0) continue;
        if (std::find(e.helped_groups.begin(), e.helped_groups.end(), g.id) != e.helped_groups.end())
            out.rain_ends_years = std::max(out.rain_ends_years, e.end_years);
    }
    out.rain_supported = out.weather_local_months >= std::max(1.0, 0.25 * g.population);
    out.ordinary_gap = std::max(0.0, g.population - out.ordinary_total);
    out.exposed = out.rain_supported && out.ordinary_gap > std::max(1.0, 0.01 * g.population);
    if (out.ordinary_gap > 0.0 && g.population > 0.0) {
        const double annual_drain = out.ordinary_gap / g.population;
        out.cushion_years = std::max(0.0, (out.stores_years - 0.75) / annual_drain);
    }
    return out;
}

double ordinary_food(SocietyWorld &world, const Group &g) { return detail::normal_food(world, g); }

FoodExposure food_exposure(const Society &s, SocietyWorld &world, const Group &g, double now_years) {
    return food_exposure(s, g, detail::normal_food(world, g), now_years);
}

void Society::save_traces(ByteWriter &w) const {
    w.put<uint32_t>(static_cast<uint32_t>(weather_traces.size()));
    for (const auto &t : weather_traces) {
        w.put(t.record);
        w.put(t.turn);
        w.put(static_cast<int32_t>(t.tool));
        put_vec(w, t.downwind);
        w.put<uint32_t>(static_cast<uint32_t>(t.changes.size()));
        for (const auto &c : t.changes) {
            w.put(c.group);
            w.put(c.cell);
            w.put(c.population);
            w.put_string(c.place);
            w.put(c.local);
            w.put(c.downwind);
        }
    }
}

bool Society::load_traces(ByteReader &r, int cells) {
    uint32_t n = 0;
    if (!r.get(n) || n > WeatherTrace::limit) return false;
    weather_traces.resize(n);
    int32_t previous = -1;
    for (auto &t : weather_traces) {
        int32_t tool = 0;
        if (!r.get(t.record) || t.record <= previous || !r.get(t.turn) || !valid_turn(t.turn) ||
            !r.get(tool) || tool < 0 || tool > kLastWeatherTool || !get_vec(r, t.downwind) ||
            !(std::abs(length(t.downwind) - 1.0) < 1e-5) || !r.get(n) || n > 2 * static_cast<uint32_t>(std::max(cells, 0))) return false;
        const auto *e = entry(t.record);
        if (!e || e->kind != RecordKind::Intervention || !e->has_place) return false;
        previous = t.record;
        t.tool = static_cast<WeatherTool>(tool);
        t.changes.resize(n);
        std::vector<int32_t> seen;
        seen.reserve(n);
        for (auto &c : t.changes) {
            if (!r.get(c.group) || c.group < 0 || c.group >= next_group ||
                !r.get(c.cell) || c.cell < 0 || c.cell >= cells || !get_finite(r, c.population) ||
                c.population < 0.0 || !r.get_string(c.place, 4096) || !get_finite(r, c.local) ||
                !get_finite(r, c.downwind) || !std::isfinite(c.local + c.downwind)) return false;
            seen.push_back(c.group);
        }
        std::sort(seen.begin(), seen.end());
        if (std::adjacent_find(seen.begin(), seen.end()) != seen.end()) return false;
    }
    return true;
}

int Promises::hits(int i) const {
    int n = 0;
    for (uint32_t bits = seasons[i]; bits; bits &= bits - 1) ++n;
    return n;
}

void Promises::save(ByteWriter &w) const {
    w.put(current);
    w.put(elapsed);
    w.put(tried);
    w.put(kept);
    for (auto bits : seasons) w.put(bits);
    w.put(target);
    w.put(first_event);
    for (double value : food) w.put(value);
    w.put(origin);
}

bool Promises::load(ByteReader &r, int32_t next_record) {
    if (!r.get(current) || current < -1 || current > 2 || !r.get(elapsed) || elapsed < 0 || elapsed > duration ||
        !r.get(tried) || tried < 0 || tried > 7 || !r.get(kept) || (kept & ~tried)) return false;
    for (int i = 0; i < 3; ++i) {
        const int count = !(tried & (1 << i)) ? 0 : i == current ? elapsed : duration;
        if (!r.get(seasons[i]) || (seasons[i] >> count)) return false;
        if ((kept & (1 << i)) && (count != duration || hits(i) < goals[i])) return false;
    }
    if (!get_finite(r, target) || !r.get(first_event) || first_event < 0) return false;
    for (int i = 0; i < 3; ++i)
        if (!get_finite(r, food[i]) || (!(tried & (1 << i)) && food[i] != 0.0)) return false;
    if (!r.get(origin)) return false;
    if (current < 0) return !tried && !elapsed && target == 0 && origin == -1;
    return (tried & (1 << current)) && target > 0 && origin >= 0 && origin < next_record;
}

void Society::begin_promise(int i, double now) {
    auto &p = promises;
    if (!p.available(i) || groups.empty()) return;
    p.current = i;
    p.tried |= 1 << i;
    p.elapsed = 0;
    p.first_event = next_event;
    p.target = std::ceil(population() * 1.02);
    mana += Promises::gift;
    RecordEntry e;
    e.years = now;
    e.kind = RecordKind::Mana;
    e.title = std::string("Promise made: ") + Promises::names[i];
    e.text = "You drew " + thousands(Promises::gift) + " mana. Over the next twenty seasons, " +
             (i == 0 ? std::string("keep every group at or above nine tenths rations for eighteen.") :
              i == 1 ? std::string("sustain at least one village for four.") :
                       "reach " + thousands(p.target) + " people for eight.");
    if (i == 0)
        e.text += " For Acumen, also meet a weather goal for a community facing a food warning or crisis before the promise ends.";
    p.origin = add(e).id;
}

// Bread starts without a place. Its protected record links to the first rescue
// even after the cast has left both the recent traces and the watch list.
const RecordEntry *Society::bread_rescue() const {
    if (promises.current == 0)
        for (const auto &e : record)
            if (e.id == promises.origin && e.has_place) return &e;
    return nullptr;
}

void Society::judge_season(bool hungry, double now) {
    auto &p = promises;
    if (!p.active()) return;
    const int i = p.current;
    const bool met = i == 0 ? !hungry && !groups.empty() :
                     i == 1 ? std::any_of(groups.begin(), groups.end(), [](const Group &g) {
                         return g.survival.home == Home::Village;
                     }) : population() >= p.target;
    if (met) p.seasons[i] |= 1u << p.elapsed;
    if (++p.elapsed != Promises::duration) return;
    const bool kept = p.hits(i) >= Promises::goals[i] && !groups.empty();
    RecordEntry e;
    e.years = now;
    if (kept) p.kept |= 1 << i;
    e.kind = p.earned_bonus(i) ? RecordKind::Mana : RecordKind::Milestone;
    e.cause_record = p.origin;
    e.title = std::string(kept ? "Promise kept: " : "Promise broken: ") + Promises::names[i];
    e.text = counted(p.hits(i), "season") + " met the promise. You needed " +
             std::to_string(Promises::goals[i]) + " and a surviving population.";
    char balance[160];
    std::snprintf(balance, sizeof(balance), " Your weather changed food production by %+.2f person-months, including losses downwind.", p.food[i]);
    e.text += balance;
    if (kept && i == 0 && !bread_rescue()) {
        e.text += " No Acumen earned. No weather goal was met for a community facing a food warning or crisis during the promise.";
    } else if (kept) {
        acumen += reward;
        e.text += " You earned " + std::to_string(reward) + " Acumen.";
    }
    if (p.earned_bonus(i)) {
        mana += Promises::gift;
        e.text += " You gained " + thousands(Promises::gift) + " mana.";
    }
    add(e);
}

// Appended after the command log, in order of save version (21 onwards).
void Society::save_appendix(ByteWriter &w) const {
    promises.save(w);
    save_traces(w);
    flame.save(w);
    shared_fire.save(w);
    flame.trial.save(w);
    save_lives(w);
    save_finds(w);
    save_reach(w);
    save_towns(w);
    save_bridges(w);
    save_capabilities(w);
    save_follows(w);
    save_powers(w);
    save_news(w);
    living.save(w, groups);
    challenges.save(w);
    save_acumen_works(w);
    save_projects(w);
    save_atlas(w);
    for (const Group &g : groups) w.put(g.town);
    save_play(w);    // version 50: Sandbox or Chronicles, the interventions followed, the jump, the resource edits
    save_charts(w);  // version 55: Sprint 7 detailed annual chart series and per-entity history
    std::vector<const GroupCulture *> villages;  // version 58: the technology web: what they are working out, and why not
    std::vector<const PeopleCulture *> nations;
    for (const Group &g : groups) villages.push_back(&g.culture);
    for (const People &p : peoples) nations.push_back(&p.culture);
    save_web(w, villages, nations);
    save_annals(w);  // version 59: permanent annals of discovery, spread, lapse and refusal
    save_phase4(w);  // version 60: ore rule, deposit depletion, rare goods and transit livelihood
    wildlife.save(w);  // version 61: Living ecology
    for (const Group &g : groups) {
        w.put(g.animals.game);
        w.put(g.animals.fishery);
        w.put(g.animals.pasture);
        w.put(g.animals.fields);
    }
    legends.save(w);  // version 62: legendary beasts, and what people hold about them
    save_storms(w);   // version 65: great storms, what they did and what people know of them
    for (const Contact &c : contacts) {  // version 66: meetings over the sea, and reunions
        w.put<uint8_t>(c.sea ? 1 : 0);
        w.put(c.seen_years);
        w.put(c.reunions);
    }
    wonders.save(w);  // version 67: legendary biomes
    // Version 68: the technology web's Phase 6. Loans, and each village's name for repaying them.
    accounts.save(w);
    w.put(static_cast<uint32_t>(groups.size()));
    for (const Group &g : groups) {
        w.put(g.culture.standing);
        w.put(g.culture.keepers);
        culture::put_known(w, g.culture.lost);
    }
    w.put(static_cast<uint32_t>(peoples.size()));
    for (const People &p : peoples) w.put(p.culture.legitimacy);
    // Version 69: Phase 7. Each village's water, works and sickness, and the courses of outbreaks.
    civics.save(w);
    w.put(static_cast<uint32_t>(groups.size()));
    for (const Group &g : groups) g.civics.save(w);
    // Version 70: Phase 8. Each village's workshops, engines and ships, and the lines between villages.
    industry.save(w);
    for (const Group &g : groups) g.works.save(w);
}

void Society::save_charts(ByteWriter &w) const {
    w.put(year_births);
    w.put(year_deaths);
    w.put(year_food_made);
    w.put(year_food_eaten);
    for (const Group &g : groups) {
        w.put(g.chart_food_made);
        w.put(g.chart_food_eaten);
    }
    w.put<uint32_t>(static_cast<uint32_t>(scores.size()));
    for (const ScoreSample &s : scores) {
        w.put<uint8_t>(s.detailed ? 1 : 0);
        if (!s.detailed) continue;
        w.put(s.poorest_group);
        w.put_string(s.poorest_name);
        w.put(s.births);
        w.put(s.deaths);
        w.put(s.food_made);
        w.put(s.food_eaten);
        w.put(s.reserves_avg);
        w.put(s.bands);
        w.put(s.villages);
        w.put(s.towns);
        w.put(s.cities);
        w.put(s.trade);
        w.put(s.practices_world);
        w.put(s.practices_avg);
        w.put(s.farmed_cells);
        w.put(s.forest_left);
    }
    w.put<uint32_t>(static_cast<uint32_t>(chart_slices.size()));
    auto put_entity = [&](const ChartEntity &e) {
        w.put(e.id);
        w.put(e.population);
        w.put(e.food_year);
        w.put(e.food_made);
        w.put(e.food_eaten);
        w.put(e.trade);
        w.put(e.practices);
    };
    for (const ChartSlice &sl : chart_slices) {
        w.put(sl.years);
        w.put<uint32_t>(static_cast<uint32_t>(sl.peoples.size()));
        for (const ChartEntity &e : sl.peoples) put_entity(e);
        w.put<uint32_t>(static_cast<uint32_t>(sl.places.size()));
        for (const ChartEntity &e : sl.places) put_entity(e);
    }
}

bool Society::load_charts(ByteReader &r) {
    if (!get_finite(r, year_births) || !get_finite(r, year_deaths) ||
        !get_finite(r, year_food_made) || !get_finite(r, year_food_eaten))
        return false;
    for (Group &g : groups) {
        if (!get_finite(r, g.chart_food_made) || !get_finite(r, g.chart_food_eaten)) return false;
    }
    uint32_t n = 0;
    if (!r.get(n) || n != scores.size()) return false;
    for (ScoreSample &s : scores) {
        uint8_t det = 0;
        if (!r.get(det) || det > 1) return false;
        s.detailed = det != 0;
        if (!s.detailed) continue;
        if (!r.get(s.poorest_group) || !r.get_string(s.poorest_name, 512) ||
            !get_finite(r, s.births) || !get_finite(r, s.deaths) ||
            !get_finite(r, s.food_made) || !get_finite(r, s.food_eaten) ||
            !get_finite(r, s.reserves_avg) ||
            !r.get(s.bands) || !r.get(s.villages) || !r.get(s.towns) || !r.get(s.cities) ||
            !get_finite(r, s.trade) || !r.get(s.practices_world) || !get_finite(r, s.practices_avg) ||
            !get_finite(r, s.farmed_cells) || !get_finite(r, s.forest_left))
            return false;
    }
    if (!r.get(n) || n > society::kMaxScores + 64) return false;
    chart_slices.resize(n);
    auto get_finite_f = [&](float &v) { return r.get(v) && std::isfinite(v); };
    auto get_entity = [&](ChartEntity &e) {
        return r.get(e.id) && get_finite_f(e.population) && get_finite_f(e.food_year) &&
               get_finite_f(e.food_made) && get_finite_f(e.food_eaten) &&
               get_finite_f(e.trade) && get_finite_f(e.practices);
    };
    for (ChartSlice &sl : chart_slices) {
        uint32_t np = 0, ng = 0;
        if (!get_finite(r, sl.years) || !r.get(np) || np > 4096) return false;
        sl.peoples.resize(np);
        for (ChartEntity &e : sl.peoples)
            if (!get_entity(e)) return false;
        if (!r.get(ng) || ng > 4096) return false;
        sl.places.resize(ng);
        for (ChartEntity &e : sl.places)
            if (!get_entity(e)) return false;
    }
    return true;
}

// News That Scales (save version 35): overrides, rarity history and the live feed.
void Society::save_news(ByteWriter &w) const { news.save(w); }
bool Society::load_news(ByteReader &r) { return news.load(r); }

// A Ledger for a Growing World (save version 33): the places and peoples the player follows.
void Society::save_follows(ByteWriter &w) const {
    w.put(static_cast<uint32_t>(follows.size()));
    for (const ledger::Follow &f : follows) {
        w.put(static_cast<int32_t>(f.kind));
        w.put(f.id);
    }
}

bool Society::load_follows(ByteReader &r) {
    uint32_t n = 0;
    if (!r.get(n) || n > ledger::kMaxFollows) return false;
    follows.assign(n, ledger::Follow{});
    for (ledger::Follow &f : follows) {
        int32_t kind = 0;
        if (!r.get(kind) || kind < 0 || kind > ledger::kLastFollowKind || !r.get(f.id)) return false;
        f.kind = static_cast<ledger::FollowKind>(kind);
    }
    return true;
}

// Capabilities You Can See (save version 32): each village's and people's
// capabilities after the first five, the roads, and where each capability came first.
void Society::save_capabilities(ByteWriter &w) const {
    w.put(static_cast<uint32_t>(groups.size()));
    for (const Group &g : groups) g.culture.save_more(w);
    w.put(static_cast<uint32_t>(peoples.size()));
    for (const People &p : peoples) p.culture.save_more(w);
    w.put(static_cast<uint32_t>(roads.size()));
    for (const Road &road : roads) {
        w.put(road.cell);
        w.put(road.people);
        w.put(road.years);
    }
    w.put(static_cast<uint32_t>(first_uses.size()));
    for (const FirstUse &f : first_uses) {
        w.put(f.cell);
        w.put(f.people);
        w.put(f.practice);
        w.put(f.years);
    }
}

bool Society::load_capabilities(ByteReader &r, int cells) {
    uint32_t n = 0;
    if (!r.get(n) || n != groups.size()) return false;
    for (Group &g : groups)
        if (!g.culture.load_more(r)) return false;
    if (!r.get(n) || n != peoples.size()) return false;
    for (People &p : peoples)
        if (!p.culture.load_more(r)) return false;
    if (!r.get(n) || n > static_cast<uint32_t>(std::max(cells, 0))) return false;
    roads.assign(n, Road{});
    for (Road &road : roads.mut())
        if (!r.get(road.cell) || road.cell < 0 || road.cell >= cells || !r.get(road.people) || !r.get(road.years) ||
            !std::isfinite(road.years))
            return false;
    if (!r.get(n) || n > kMaxFirstUses) return false;
    first_uses.assign(n, FirstUse{});
    for (FirstUse &f : first_uses.mut())
        if (!r.get(f.cell) || f.cell < 0 || f.cell >= cells || !r.get(f.people) || !r.get(f.practice) ||
            f.practice < 0 || f.practice >= culture::kPractices || !r.get(f.years) || !std::isfinite(f.years))
            return false;
    derived.first_use_bits_count = derived.road_at_count = static_cast<size_t>(-1);  // rebuilt when next asked
    return true;
}

void Society::save_bridges(ByteWriter &w) const {
    w.put(static_cast<uint32_t>(bridges.size()));
    for (const Bridge &b : bridges) b.save(w);
}

bool Society::load_bridges(ByteReader &r, int cells) {
    uint32_t count = 0;
    if (!r.get(count) || count > static_cast<uint32_t>(std::max(cells, 0))) return false;
    bridges.assign(count, Bridge{});
    for (Bridge &b : bridges)
        if (!b.load(r, cells)) return false;
    return true;
}

void Society::save_towns(ByteWriter &w) const {
    w.put(static_cast<uint32_t>(groups.size()));
    for (const Group &g : groups) {
        w.put_string(g.name);
        w.put(g.rank);
        w.put(g.best_rank);
        w.put(g.roles);
        w.put(g.rank_since);
        w.put(g.released_years);
        w.put(g.rank_wane);
        w.put(g.trade_avg);
        w.put(static_cast<uint8_t>(g.renamed ? 1 : 0));
        put_ids(w, g.extent);
        w.put(g.site_rule);
        w.put(g.toward);
        w.put(g.peak);
    }
    for (const Mark &m : marks) {
        w.put(m.site_rule);
        w.put(m.market);
        w.put(m.uphill);
    }
    names.save(w);
}

bool Society::load_towns(ByteReader &r, int cells, uint32_t version) {
    uint32_t count = 0;
    if (!r.get(count) || count != groups.size()) return false;
    auto rank_ok = [](int32_t k) { return k == 0 || (k >= static_cast<int32_t>(SettlementLevel::Town) && k <= kLastSettlementLevel); };
    for (Group &g : groups) {
        uint8_t renamed = 0;
        if (!r.get_string(g.name, 256) || !r.get(g.rank) || !rank_ok(g.rank) || !r.get(g.best_rank) || !rank_ok(g.best_rank) ||
            !r.get(g.roles) || g.roles >= (1u << towns::kRoleCount) || !get_finite(r, g.rank_since) ||
            !get_finite(r, g.released_years) || !get_finite(r, g.rank_wane) || !get_finite(r, g.trade_avg) || g.trade_avg < 0.0 || !r.get(renamed) ||
            renamed > 1 || !get_ids(r, g.extent) || static_cast<int>(g.extent.size()) >= towns::kMaxFootprint)
            return false;
        g.renamed = renamed != 0;
        for (const int32_t c : g.extent)
            if (c < 0 || c >= cells || c == g.cell) return false;
        if (version < 52) {
            // Founded under the old rules: it stays where it stands, and what it once was goes by its rank.
            g.site_rule = 0;
            g.toward = -1;
            g.peak = std::max(g.population, g.best_rank > 0 ? towns::kKeepShare * rank_people(g.best_rank) : 0.0);
        } else if (!r.get(g.site_rule) || g.site_rule < 0 || g.site_rule > towns::kSiteRule || !r.get(g.toward) ||
                   g.toward < -1 || g.toward >= cells || !get_finite(r, g.peak) || g.peak < 0.0) {
            return false;
        }
    }
    if (version >= 52)
        for (Mark &m : marks)
            if (!r.get(m.site_rule) || m.site_rule < 0 || m.site_rule > towns::kSiteRule || !r.get(m.market) || m.market < -1 ||
                m.market >= cells || !r.get(m.uphill) || m.uphill < -1 || m.uphill >= cells)
                return false;
    if (!names.load(r, version)) return false;
    for (const auto &[k, v] : names.lives) {
        if (k >= static_cast<int32_t>(lives.size())) return false;
        lives[static_cast<size_t>(k)].name = v;
    }
    return true;
}

void Society::save_reach(ByteWriter &w) const {
    // The marks run-length coded: long runs of unknown land, and of known.
    w.put(static_cast<uint32_t>(known.size()));
    std::vector<std::pair<uint8_t, uint32_t>> runs;
    for (const uint8_t k : known) {
        if (runs.empty() || runs.back().first != k) runs.push_back({k, 0});
        ++runs.back().second;
    }
    w.put(static_cast<uint32_t>(runs.size()));
    for (const auto &[k, n] : runs) {
        w.put(k);
        w.put(n);
    }
    w.put(static_cast<uint32_t>(groups.size()));
    for (const Group &g : groups) {
        w.put(g.split_look_years);
        w.put(g.pioneer_look_years);
        w.put(g.voyage_look_years);
    }
    w.put(static_cast<uint32_t>(peoples.size()));
    for (const People &p : peoples) {
        w.put(p.voyages);
        w.put(p.last_voyage_years);
    }
}

bool Society::load_reach(ByteReader &r, int cells) {
    uint32_t n = 0, runs = 0;
    if (!r.get(n) || (n != 0 && n != static_cast<uint32_t>(std::max(cells, 0))) || !r.get(runs) || runs > n) return false;
    known.assign(n, 0);
    std::vector<uint8_t> &known_mut = known.mut();
    uint32_t at = 0;
    for (uint32_t i = 0; i < runs; ++i) {
        uint8_t k = 0;
        uint32_t len = 0;
        if (!r.get(k) || !r.get(len) || k > (kKnown | kLived) || ((k & kLived) && !(k & kKnown)) || len == 0 ||
            len > n - at)
            return false;
        std::fill(known_mut.begin() + at, known_mut.begin() + at + len, k);
        at += len;
    }
    if (at != n) return false;
    uint32_t count = 0;
    if (!r.get(count) || count != groups.size()) return false;
    for (Group &g : groups)
        if (!get_finite(r, g.split_look_years) || !get_finite(r, g.pioneer_look_years) || !get_finite(r, g.voyage_look_years))
            return false;
    if (!r.get(count) || count != peoples.size()) return false;
    for (People &p : peoples)
        if (!r.get(p.voyages) || p.voyages < 0 || !get_finite(r, p.last_voyage_years)) return false;
    return true;
}

void Society::save(ByteWriter &w) const {
    save_body(w);
    save_appendix(w);
}

void Society::save_body(ByteWriter &w) const {
    w.put(mana);
    w.put(season);
    w.put(season_start_years);
    w.put(season_years);
    w.put<uint8_t>(cultivation ? 1 : 0);
    w.put(first_harvest_years);
    w.put<uint32_t>(static_cast<uint32_t>(groups.size()));
    for (const Group &g : groups) g.save(w);
    w.put(next_group);
    w.put(known_km);
    w.put<uint32_t>(static_cast<uint32_t>(events.size()));
    for (const WeatherEvent &e : events) e.save(w);
    w.put(next_event);
    w.put<uint32_t>(static_cast<uint32_t>(problems.size()));
    for (const Problem &p : problems) p.save(w);
    w.put(next_problem);
    w.put<uint32_t>(static_cast<uint32_t>(record.size()));
    for (const RecordEntry &e : record) e.save(w);
    w.put(next_record);
    w.put(earned);
    w.put(hard_times_survived);
    w.put(last_hunger_years);
    w.put(last_plenty_years);
    w.put(last_again_years);
    w.put<uint32_t>(static_cast<uint32_t>(scores.size()));
    for (const ScoreSample &s : scores) {
        w.put(s.years);
        w.put(s.population);
        w.put(s.poorest);
        w.put(s.happiness);
    }
    w.put(static_cast<int32_t>(attention));
    w.put(static_cast<uint8_t>(run_until));
    interrupt.save(w);
    w.put(sea_level_m);
    w.put<uint32_t>(static_cast<uint32_t>(diversions.size()));
    for (const Diversion &d : diversions) {
        w.put(d.cell);
        w.put(d.to);
    }
    // Sprint 7.
    w.put<uint32_t>(static_cast<uint32_t>(peoples.size()));
    for (const People &p : peoples) p.save(w);
    w.put(next_people);
    w.put<uint32_t>(static_cast<uint32_t>(contacts.size()));
    for (const Contact &c : contacts) c.save(w);
    w.put<uint32_t>(static_cast<uint32_t>(marks.size()));
    for (const Mark &m : marks) m.save(w);
    w.put(route_years);
    w.put<uint32_t>(static_cast<uint32_t>(myths.size()));
    for (const Myth &m : myths) m.save(w);
    w.put(next_myth);
    w.put<uint32_t>(static_cast<uint32_t>(voices.size()));
    for (const Voice &v : voices) v.save(w);
    w.put(next_voice);
    w.put<uint32_t>(static_cast<uint32_t>(river_moves.size()));
    for (const RiverMove &m : river_moves) m.save(w);
    w.put(next_river_move);
    // Sprint 10.
    w.put<uint32_t>(static_cast<uint32_t>(land_edits.size()));
    for (const LandEdit &e : land_edits) e.save(w);
    w.put(next_land_edit);
    w.put<uint32_t>(static_cast<uint32_t>(deposits.size()));
    for (const Deposit &d : deposits) d.save(w);
    w.put(next_deposit);
    // Sprint 11.
    w.put<uint32_t>(static_cast<uint32_t>(links.size()));
    for (const TradeLink &l : links) l.save(w);
    w.put<uint32_t>(static_cast<uint32_t>(routes.size()));
    for (const Route &r : routes) r.save(w);
    w.put(next_route);
    w.put(storm_until);
    w.put(links_years);
    w.put(gauge_cell);
    w.put(gauge_first_season);
    w.put<uint8_t>(gauge_improved ? 1 : 0);
    w.put<uint8_t>(gauge_active ? 1 : 0);
    w.put(gauge_last_flow);
    w.put(gauge_expected_flow);
    w.put<uint32_t>(static_cast<uint32_t>(recurring_voices.size()));
    for (const RecurringVoice &voice : recurring_voices) voice.save(w);
    // Where the story begins.
    w.put<uint8_t>(start_chosen ? 1 : 0);
    w.put(start_difficulty);
    w.put(mana_scale);
    w.put(start_people);
    w.put(start_record);
    w.put<uint8_t>(start_reported ? 1 : 0);
    // Restless Ground.
    w.put<uint32_t>(static_cast<uint32_t>(ground_marks.size()));
    for (const GroundMark &m : ground_marks) m.save(w);
    w.put<uint32_t>(static_cast<uint32_t>(upheaval_hits.size()));
    for (const auto &[p, y] : upheaval_hits) {
        w.put(p);
        w.put(y);
    }
    w.put<uint32_t>(static_cast<uint32_t>(recent_upheavals.size()));
    for (const Upheaval &u : recent_upheavals) {
        w.put(static_cast<int32_t>(u.kind));
        w.put(u.feature);
        w.put(u.slot);
        w.put(u.years);
        w.put(u.size);
    }
}

bool Society::load(ByteReader &r, int cells) {
    std::string error;
    return load_body(r, cells) && load_appendix(r, cells, false, Simulation::kSaveVersion, error);
}

bool Society::load_appendix(ByteReader &r, int cells, bool before_people, uint32_t version, std::string &error) {
    if (!promises.load(r, next_record) || promises.first_event > next_event || (before_people && promises.tried)) {
        error = "corrupt promises";
        return false;
    }
    if (!load_traces(r, cells) || (before_people && !weather_traces.empty())) {
        error = "corrupt weather history";
        return false;
    }
    if (!flame.load(r, cells, *this) || (before_people && !flame.branches.empty())) {
        error = "corrupt flame";
        return false;
    }
    if (!shared_fire.load(r, cells, *this) || (before_people && !shared_fire.homes.empty())) {
        error = "corrupt shared fire";
        return false;
    }
    if (!flame.trial.load(r, *this)) {
        error = "corrupt third path";
        return false;
    }
    if (!load_lives(r, cells) || (before_people && (acumen || !lives.empty()))) {
        error = "corrupt Acumen or Great People";
        return false;
    }
    if (!load_finds(r, cells) || (before_people && !finds.empty())) {
        error = "corrupt mineral discoveries";
        return false;
    }
    if (!load_reach(r, cells)) {
        error = "corrupt known land";
        return false;
    }
    if (!load_towns(r, cells, version)) {
        error = "corrupt towns";
        return false;
    }
    if (!load_bridges(r, cells)) {
        error = "corrupt bridges";
        return false;
    }
    if (!load_capabilities(r, cells)) {
        error = "corrupt capabilities";
        return false;
    }
    follows.clear();
    past.clear();
    if (!load_follows(r)) {
        error = "corrupt follows";
        return false;
    }
    if (!load_powers(r, cells, version)) {
        error = "corrupt powers";
        return false;
    }
    news.clear();
    if (!load_news(r)) {
        error = "corrupt news";
        return false;
    }
    living = living::State{};
    if (!living.load(r, cells, groups)) {
        error = "corrupt living resources";
        return false;
    }
    challenges = {};
    if (!challenges.load(r, *this, cells) || (before_people && challenges.next_id != 0)) {
        error = "corrupt challenges";
        return false;
    }
    trade_lens = false;
    reserve_charters.clear();
    if (!load_acumen_works(r, before_people)) {
        error = "corrupt Acumen projects";
        return false;
    }
    projects.clear();
    census.clear();
    census_season = -1;
    if (!load_projects(r, cells, before_people)) {
        error = "corrupt Acumen projects and census";
        return false;
    }
    atlas.clear();
    atlas_season = -1;
    if (!load_atlas(r, cells)) {
        error = "corrupt settlement atlas";
        return false;
    }
    for (Group &g : groups) {
        if (!r.get(g.town) || g.town < -1 || g.town >= next_group || g.town == g.id) {
            error = "corrupt town districts";
            return false;
        }
    }
    for (const Group &g : groups) {
        if (const Group *town = group(g.town); g.town >= 0 && (!town || town->town >= 0)) {
            error = "corrupt town centre";
            return false;
        }
    }
    if (!load_play(r, cells, version)) {
        error = "corrupt play mode";
        return false;
    }
    chart_slices.clear();
    year_births = year_deaths = year_food_made = year_food_eaten = 0.0;
    if (version >= 55 && !load_charts(r)) {
        error = "corrupt chart history";
        return false;
    }
    if (version >= 58) {
        std::vector<GroupCulture *> villages;
        std::vector<PeopleCulture *> nations;
        for (Group &g : groups) villages.push_back(&g.culture);
        for (People &p : peoples) nations.push_back(&p.culture);
        std::vector<int> ids;
        if (!load_web(r, villages, nations, &ids)) {
            error = "corrupt technology web";
            return false;
        }
        // The first uses were read before the web's names: put them under this build's numbers.
        std::vector<FirstUse> &fu = first_uses.mut();
        for (FirstUse &f : fu)
            if (static_cast<size_t>(f.practice) < ids.size()) f.practice = static_cast<int16_t>(ids[static_cast<size_t>(f.practice)]);
        fu.erase(std::remove_if(fu.begin(), fu.end(), [](const FirstUse &f) { return f.practice < 0; }), fu.end());
    }
    annals.clear();
    derived.annal_region_bits.clear();
    derived.annal_refused_bits.clear();
    derived.annal_people_bits.clear();
    derived.annals_indexed = 0;
    if (version >= 59 && !load_annals(r, cells)) {
        error = "corrupt annals";
        return false;
    }
    ore_drawn.clear();
    ore_rule = version >= 70 ? 2 : version >= 60 ? 1 : 0;
    for (Group &g : groups) {
        g.econ.transit = g.econ.transit_year = 0.0;
        for (int k = economy::kOldKinds; k < economy::kKinds; ++k) {
            g.econ.stock[k] = g.econ.grown[k] = 0.0;
            g.econ.year.write().made[k] = g.econ.year.write().used[k] = g.econ.year.write().spoiled[k] = 0.0;
            g.econ.year.write().in[k] = g.econ.year.write().out[k] = g.econ.year.write().other[k] = g.econ.year.write().asked[k] = 0.0;
            g.econ.last.write().made[k] = g.econ.last.write().used[k] = g.econ.last.write().spoiled[k] = 0.0;
            g.econ.last.write().in[k] = g.econ.last.write().out[k] = g.econ.last.write().other[k] = g.econ.last.write().asked[k] = 0.0;
        }
    }
    if (version >= 60 && !load_phase4(r, cells, version)) {
        error = "corrupt ore and long trade";
        return false;
    }
    wildlife = wildlife::State{};
    if (version >= 61) {
        const auto fine = [](float v) { return std::isfinite(v) && v >= 0.0f && v <= 4.0f; };
        bool good = wildlife.load(r, cells, next_people, next_group);
        for (Group &g : groups)
            good = good && r.get(g.animals.game) && fine(g.animals.game) && r.get(g.animals.fishery) && fine(g.animals.fishery) &&
                   r.get(g.animals.pasture) && fine(g.animals.pasture) && r.get(g.animals.fields) && fine(g.animals.fields);
        if (!good) {
            error = "corrupt wildlife";
            return false;
        }
    }
    legends = legends::State{};  // (a world from before version 62 has none: its past is told already)
    if (version >= 62 && !legends.load(r, cells, version >= 63)) {  // 63: the archnid's hunts
        error = "corrupt legends";
        return false;
    }
    stormlore = storm_lore::State{};  // (a world from before version 65 remembers none)
    if (version >= 65 && !stormlore.load(r, cells)) {
        error = "corrupt storm memory";
        return false;
    }
    // Version 66: how each two peoples reach each other. Older worlds knew only land ways, seen as long as they held.
    for (Contact &c : contacts) {
        c.sea = false;
        c.seen_years = c.current ? season_start_years : c.met_years;
        c.reunions = 0;
        uint8_t sea = 0;
        if (version >= 66 && (!r.get(sea) || sea > 1 || !get_finite(r, c.seen_years) || !r.get(c.reunions) || c.reunions < 0)) {
            error = "corrupt meetings";
            return false;
        }
        c.sea = sea != 0;
    }
    wonders = wonders::State{};  // (a world from before version 67 has none: its past is told already)
    if (version >= 67 && !wonders.load(r, cells, next_people)) {
        error = "corrupt wonders";
        return false;
    }
    civics = civic::State{};  // (before version 69 every village starts watered, clean and never sick)
    for (Group &g : groups) g.civics = civic::Place{};
    accounts = counting::Accounts{};  // (none before version 68, and every village's name is as good as new)
    for (People &p : peoples) p.culture.legitimacy = culture::kLegitimacyStart;
    for (Group &g : groups) {
        g.culture.standing = counting::kStandingNew;
        g.culture.keepers = 0.0f;
        g.culture.lost.reset();
    }
    if (version >= 68) {
        uint32_t villages = 0;
        if (!accounts.load(r) || !r.get(villages) || villages != groups.size()) {
            error = "corrupt accounts";
            return false;
        }
        for (Group &g : groups)
            if (!r.get(g.culture.standing) || !(g.culture.standing >= 0.0f && g.culture.standing <= 1.0f) || !r.get(g.culture.keepers) ||
                !(g.culture.keepers >= 0.0f && std::isfinite(g.culture.keepers)) || !culture::get_known(r, g.culture.lost)) {
                error = "corrupt accounts";
                return false;
            }
        uint32_t ruled = 0;
        if (!r.get(ruled) || ruled != peoples.size()) {
            error = "corrupt accounts";
            return false;
        }
        for (People &p : peoples)
            if (!r.get(p.culture.legitimacy) || !(p.culture.legitimacy >= 0.0 && p.culture.legitimacy <= 1.0)) {
                error = "corrupt accounts";
                return false;
            }
    }
    if (version >= 69) {
        uint32_t villages = 0;
        if (!civics.load(r, cells) || !r.get(villages) || villages != groups.size()) {
            error = "corrupt civics";
            return false;
        }
        for (Group &g : groups)
            if (!g.civics.load(r, civics.outbreaks.size())) {
                error = "corrupt civics";
                return false;
            }
    }
    industry = industry::State{};  // (before version 70 no village has a workshop, an engine or a line)
    for (Group &g : groups) g.works = industry::Works{};
    if (version >= 70) {
        bool good = industry.load(r);
        for (Group &g : groups) good = good && g.works.load(r, version);
        if (!good) {
            error = "corrupt industry";
            return false;
        }
    }
    derived.first_use_bits_count = derived.road_at_count = static_cast<size_t>(-1);
    return true;
}

bool Society::load_body(ByteReader &r, int cells) {
    uint32_t n = 0;
    uint8_t cult = 0, run = 0;
    int32_t att = 0;
    if (!get_finite(r, mana) || mana < 0.0 || !r.get(season) || season < 0 || !get_finite(r, season_start_years) ||
        !get_finite(r, season_years) || !(season_years > 0.0) || !r.get(cult) || !get_finite(r, first_harvest_years))
        return false;
    cultivation = cult != 0;
    // Planetwide: no cap on the groups, but never more than the planet has cells.
    if (!r.get(n) || n > static_cast<uint32_t>(std::max(cells, 0))) return false;
    groups.resize(n);
    for (size_t i = 0; i < groups.size(); ++i)
        if (!groups[i].load(r, cells) || (i > 0 && groups[i].id <= groups[i - 1].id)) return false;
    finds.clear();
    if (!r.get(next_group) || !get_finite(r, known_km) || known_km < 0.0 || (!groups.empty() && groups.back().id >= next_group))
        return false;
    if (!r.get(n) || n > 4096) return false;
    events.resize(n);
    for (WeatherEvent &e : events)
        if (!e.load(r)) return false;
    if (!r.get(next_event)) return false;
    if (!r.get(n) || n > 4096) return false;
    problems.resize(n);
    for (Problem &p : problems)
        if (!p.load(r)) return false;
    if (!r.get(next_problem)) return false;
    if (!r.get(n) || n > 4096) return false;
    record.resize(n);
    for (RecordEntry &e : record)
        if (!e.load(r)) return false;
    if (!r.get(next_record) || !r.get(earned) || !r.get(hard_times_survived) || !get_finite(r, last_hunger_years) ||
        !get_finite(r, last_plenty_years) || !get_finite(r, last_again_years))
        return false;
    if (!r.get(n) || n > 100000) return false;
    scores.resize(n);
    for (ScoreSample &s : scores)
        if (!get_finite(r, s.years) || !get_finite(r, s.population) || !get_finite(r, s.poorest) ||
            !get_finite(r, s.happiness))
            return false;
    if (!r.get(att) || !valid_attention(att) || !r.get(run) || run > kLastRunUntil || !interrupt.load(r) || !get_finite(r, sea_level_m))
        return false;
    attention = static_cast<Attention>(att);
    run_until = static_cast<RunUntil>(run);
    if (!r.get(n) || n > 100000) return false;
    diversions.resize(n);
    for (Diversion &d : diversions)
        if (!r.get(d.cell) || !r.get(d.to) || d.cell < 0 || d.cell >= cells || d.to < 0 || d.to >= cells) return false;
    // Sprint 7.
    if (!r.get(n) || n > static_cast<uint32_t>(peoples::kMaxPeoples) * 4) return false;
    peoples.resize(n);
    for (People &p : peoples)
        if (!p.load(r)) return false;
    if (!r.get(next_people)) return false;
    if (!r.get(n) || n > 4096) return false;
    contacts.resize(n);
    for (Contact &c : contacts)
        if (!c.load(r, cells)) return false;
    if (!r.get(n) || n > 4096) return false;
    marks.resize(n);
    for (Mark &m : marks)
        if (!m.load(r, cells)) return false;
    if (!get_finite(r, route_years)) return false;
    if (!r.get(n) || n > 4096) return false;
    myths.resize(n);
    for (Myth &m : myths)
        if (!m.load(r)) return false;
    if (!r.get(next_myth)) return false;
    if (!r.get(n) || n > 4096) return false;
    voices.resize(n);
    for (Voice &v : voices)
        if (!v.load(r)) return false;
    if (!r.get(next_voice)) return false;
    if (!r.get(n) || n > 4096) return false;
    river_moves.resize(n);
    for (RiverMove &m : river_moves)
        if (!m.load(r, cells)) return false;
    if (!r.get(next_river_move)) return false;
    // Sprint 10.
    if (!r.get(n) || n > ground::kBroadMaxEdits) return false;
    land_edits.resize(n);
    for (LandEdit &e : land_edits)
        if (!e.load(r, cells)) return false;
    if (!r.get(next_land_edit)) return false;
    if (!r.get(n) || n > 4096) return false;
    deposits.resize(n);
    for (Deposit &d : deposits)
        if (!d.load(r, cells)) return false;
    if (!r.get(next_deposit)) return false;
    // Sprint 11.
    if (!r.get(n) || n > 65536) return false;
    links.resize(n);
    for (TradeLink &l : links)
        if (!l.load(r, cells)) return false;
    if (!r.get(n) || n > 65536) return false;
    routes.resize(n);
    for (Route &rt : routes)
        if (!rt.load(r, cells)) return false;
    if (!r.get(next_route) || !get_finite(r, storm_until) || !get_finite(r, links_years)) return false;
    {
        uint8_t improved = 0, active = 0;
        if (!r.get(gauge_cell) || gauge_cell < -1 || gauge_cell >= cells || !r.get(gauge_first_season) ||
            gauge_first_season < 0 || !r.get(improved) || improved > 1 || !r.get(active) || active > 1 ||
            !get_finite(r, gauge_last_flow) || gauge_last_flow < 0.0 ||
            !get_finite(r, gauge_expected_flow) || gauge_expected_flow < 0.0) return false;
        gauge_improved = improved != 0;
        gauge_active = active != 0;
    }
    if (!r.get(n) || n > 4096) return false;
    recurring_voices.resize(n);
    for (RecurringVoice &voice : recurring_voices)
        if (!voice.load(r, cells)) return false;
    {
        uint8_t chosen = 0, reported = 0;
        if (!r.get(chosen) || chosen > 1 || !get_finite(r, start_difficulty) || start_difficulty < 0.0 ||
            start_difficulty > 1.0 || !get_finite(r, mana_scale) || mana_scale < 1.0 || mana_scale > 4.0 ||
            !get_finite(r, start_people) || start_people < 0.0 || !r.get(start_record) || start_record < -1 ||
            !r.get(reported) || reported > 1)
            return false;
        start_chosen = chosen != 0;
        start_reported = reported != 0;
    }
    // Restless Ground.
    if (!r.get(n) || n > upheaval::kMaxMarks) return false;
    ground_marks.resize(n);
    for (GroundMark &m : ground_marks)
        if (!m.load(r)) return false;
    if (!r.get(n) || n > 4096) return false;
    upheaval_hits.resize(n);
    for (auto &[p, y] : upheaval_hits)
        if (!r.get(p) || !get_finite(r, y)) return false;
    if (!r.get(n) || n > upheaval::kMaxRecent) return false;
    recent_upheavals.resize(n);
    for (Upheaval &u : recent_upheavals) {
        int32_t k = 0;
        if (!r.get(k) || k < 0 || k > 1 || !r.get(u.feature) || u.feature < 0 || !r.get(u.slot) ||
            !get_finite(r, u.years) || !r.get(u.size) || u.size < 1 || u.size > 2)
            return false;
        u.kind = static_cast<UpheavalKind>(k);
    }
    for (const Group &g : groups)
        if (!people_of(g.people)) return false;
    return true;
}

const People *Society::people_of(int32_t id) const {
    for (const People &p : peoples)
        if (p.id == id) return &p;
    return nullptr;
}

People *Society::people_of(int32_t id) {
    for (People &p : peoples)
        if (p.id == id) return &p;
    return nullptr;
}

// --- The world the society lives on ------------------------------------------------------

namespace {
uint64_t next_world_generation() {
    static std::atomic<uint64_t> next_generation{0};
    return ++next_generation;
}
}  // namespace

void SocietyWorld::build(std::shared_ptr<const HexGrid> grid, const std::vector<float> &elevation, double sea,
                         double radius_km, uint64_t seed, const std::vector<uint16_t> &normal_temp,
                         const std::vector<uint16_t> &normal_rain, const Vec3 &home,
                         const std::vector<Diversion> &diversions, const std::vector<int32_t> &salt_cells) {
    generation_ = next_world_generation();
    grid_ = std::move(grid);
    salt_cells_ = salt_cells;
    std::sort(salt_cells_.begin(), salt_cells_.end());
    overburden_.clear();
    ore_cache_.clear();
    elevation_ = elevation;
    sea_ = sea;
    radius_km_ = radius_km;
    seed_ = seed;
    home_ = normalize(home);
    const int n = grid_->cell_count();
    temp_.assign(n, 0.0f);
    rain_.assign(n, 0.0f);
    for (int c = 0; c < n && c < static_cast<int>(normal_temp.size()) && c < static_cast<int>(normal_rain.size()); ++c) {
        temp_[c] = half_to_float(normal_temp[c]);
        rain_[c] = std::max(0.0f, half_to_float(normal_rain[c]));
    }
    drainage_ = build_drainage(*grid_, elevation_, sea_, temp_, rain_, radius_km_, diversions);
    springs_.clear();     // Powers That Grow: set again after the build (sync_powers)
    pass_.clear();
    pass_list_.clear();
    shun_.clear();        // Legendary beasts: set again after the build (legends::sync)
    shun_list_.clear();
    landmass_km2_.clear();
    land_.reset(n);
    point_.reset(n);
    basin_point_.reset(n);
    spot_.reset(n);
    basin_spot_.reset(n);
    clear_years();
    event_flow_->by_id.clear();
    travel_.reset(n);
    road_.assign(n, 0);
    road_count_ = 0;
    ++road_revision_;
    ++pass_serial_;
    added_roads_.clear();
    link_cache_[0].valid = false;
    link_cache_[1].valid = false;
    scratch_.fit(n);
    crossing_days_.reset(n);
    // Hexagons of this area sit about 1.075 times its square root apart.
    cell_km_ = 1.0746 * std::sqrt(4.0 * kPi / n) * radius_km_;
    // Planetwide: each cell's region, worked out once (a few ms at level 8, in parallel).
    regions_ = HexGrid::get(std::min(kRegionLevel, grid_->level()));
    region_.assign(n, 0);
    parallel_for(n, 16, [&](int begin, int end) {
        for (int c = begin; c < end; ++c) region_[c] = regions_->cell_at(grid_->center(c));
    });
    landmass_.clear();
    shore_across_.clear();
    // Worked out now, so the parallel passes only ever read them.
    landmass(0);
    landmass_km2(0);
}

void SocietyWorld::set_salt(const std::vector<int32_t> &salt_cells) {
    if (!grid_) return;
    generation_ = next_world_generation();
    salt_cells_ = salt_cells;
    std::sort(salt_cells_.begin(), salt_cells_.end());
    // What build() derives after the drainage, which the salt doesn't touch.
    const int n = grid_->cell_count();
    land_.reset(n);
    point_.reset(n);
    basin_point_.reset(n);
    spot_.reset(n);
    basin_spot_.reset(n);
    clear_years();
    event_flow_->by_id.clear();
    travel_.reset(n);
    scratch_.fit(n);
}

namespace {
// The world and scratch space this thread's searches use (SocietyWorld::ThreadSearch).
thread_local const SocietyWorld *t_search_world = nullptr;
thread_local void *t_search_scratch = nullptr;
}  // namespace

void SocietyWorld::SearchScratch::fit(size_t n) {
    dist.assign(n, std::numeric_limits<double>::infinity());
    owner.assign(n, -1);
    from.assign(n, -1);
    reached.clear();
}

SocietyWorld::SearchScratch &SocietyWorld::scratch() const {
    return t_search_world == this ? *static_cast<SearchScratch *>(t_search_scratch) : scratch_;
}

SocietyWorld::ThreadSearch::ThreadSearch(const SocietyWorld &world) : was_world_(t_search_world), was_scratch_(t_search_scratch) {
    // One scratch space per thread, kept between uses: only the cells the
    // last search reached are ever other than clear, so it needs clearing
    // only when the grid's size changes. (Nested, the inner one shares it.)
    static const ThreadScratch<SearchScratch> mine_scratch;
    SearchScratch &mine = mine_scratch.get();
    const size_t n = world.grid_ ? static_cast<size_t>(world.grid_->cell_count()) : 0;
    if (mine.dist.size() != n) mine.fit(n);
    t_search_world = &world;
    t_search_scratch = &mine;
}

SocietyWorld::ThreadSearch::~ThreadSearch() {
    t_search_world = was_world_;
    t_search_scratch = was_scratch_;
}

double SocietyWorld::distance_km(int a, int b) const {
    return angle_between(grid_->center(a), grid_->center(b)) * radius_km_;
}

double SocietyWorld::distance_km(const Vec3 &a, const Vec3 &b) const {
    return angle_between(normalize(a), normalize(b)) * radius_km_;
}

const LandYield &SocietyWorld::land(int c) {
    return land_.get(static_cast<size_t>(c), [&] { return yield_with_flow(c, drainage_.flow_km3[c]); });
}

LandYield SocietyWorld::yield_with_flow(int c, double flow_km3) const {
    LandYield y;
    const HexGrid &g = *grid_;
    y.land = elevation_[c] > sea_;
    if (!y.land) return y;
    y.area_km2 = g.area(c) * radius_km_ * radius_km_;
    y.rain_mm = rain_[c];
    y.temp_c = temp_[c];
    y.biome = land_biome(y.temp_c, y.rain_mm);
    y.flow_km3 = flow_km3;
    y.river = flow_km3 >= drainage::kRiverKm3;
    const bool lake = drainage_.lake[c] != 0;
    for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
        const int k = g.neighbor(e);
        if (elevation_[k] <= sea_) y.coast = true;
        else if (drainage_.lake[k]) {
            y.lake_shore = true;
            if (drainage_.large_lake(k)) y.large_lake_shore = true;
        }
    }
    y.settle = !lake && y.temp_c > -4.0 && y.biome != kBiomeIceSheet;
    // Sandbox and Chronicles: the resource editor's forest, fishing grounds and salt (sim/modes.h).
    const SourceEdit *edit = source(c);
    y.forest = std::clamp(economy::forest_index(y.rain_mm, y.temp_c) + (edit ? edit->forest : 0.0), 0.0, 1.0);
    if (lake) {
        y.salt = y.rain_mm < drainage::kSaltLakeRainMm;
        if (edit && edit->salt != 0) y.salt = edit->salt > 0;
        return y;
    }
    const double fp = floodplain_share_for(flow_km3);
    const double warm = crop_warmth(y.temp_c);
    const double need = people::kGrainNeedMm;
    // Leached soils under very heavy rain, and thin ones high up.
    const double high = std::clamp(1.0 - (elevation_[c] - sea_ - 1500.0) / 2500.0, 0.3, 1.0);
    // Powers That Grow: a great spring near by draws down the wells of the dry fields.
    const double water = std::pow(std::min(1.0, y.rain_mm / need), 1.3) * dry_farming(y.rain_mm) * (1.0 - spring_draw(c));
    // Sprint 12 (decision 5): each food as the land's biome allows it.
    const BiomeFood &food = biome_food(y.biome);
    y.fields = y.area_km2 * (1.0 - fp) * people::kFieldDensity * warm * water *
               soil_retention(y.rain_mm, elevation_[c] - sea_) * food.grain;
    y.floodplain = y.area_km2 * fp * people::kFloodplainDensity * warm * food.floodplain;
    y.herd = y.area_km2 * (1.0 - fp) * people::kHerdDensity * grass_index(y.rain_mm, y.temp_c) * high * food.livestock;
    y.forage_water = (y.river || y.lake_shore || y.coast) ? y.area_km2 * people::kWaterDensity * food.fish : 0.0;
    y.forage = y.area_km2 * people::kForageDensity * food_index(y.temp_c, y.rain_mm) * food.wild + y.forage_water;
    if (edit && edit->fish != 0.0f && y.forage_water > 0.0) {
        const double fish = std::clamp(1.0 + edit->fish, 0.0, resources::kMaxFish);
        y.forage += y.forage_water * (fish - 1.0);
        y.forage_water *= fish;
    }
    // The editor's soil (fields, floodplain, pasture) and game (gathering on the land, not the water's catch).
    if (edit && edit->soil != 0.0f) {
        const double soil = std::max(0.0, 1.0 + edit->soil);
        y.fields *= soil;
        y.floodplain *= soil;
        y.herd *= soil;
    }
    if (edit && edit->game != 0.0f)
        y.forage = (y.forage - y.forage_water) * std::max(0.0, 1.0 + edit->game) + y.forage_water;
    // Restless Ground: ash weathers into rich soil near volcanoes (andisols).
    if (ground_ && c < static_cast<int>(ground_->soil.size()) && ground_->soil[c] > 0.0f) {
        const double soil = ground_->soil[c];
        y.fields *= 1.0 + upheaval::kSoilYield * soil;
        y.herd *= 1.0 + upheaval::kSoilYield * soil;
        y.floodplain *= 1.0 + 0.5 * upheaval::kSoilYield * soil;
        y.forage = (y.forage - y.forage_water) * (1.0 + upheaval::kSoilWild * soil) + y.forage_water;
    }
    // Salt: boiled or dried from the sea on any coast, or scraped from a salt
    // lake's shore in dry country (a lake with no outlet turns salt).
    y.salt = y.coast || ((y.lake_shore || lake) && y.rain_mm < drainage::kSaltLakeRainMm);
    // Sprint 10: salt laid bare in a dry hollow.
    if (std::binary_search(salt_cells_.begin(), salt_cells_.end(), c)) y.salt = true;
    if (edit && edit->salt != 0) y.salt = edit->salt > 0;
    return y;
}

void SocietyWorld::set_sources(std::vector<std::pair<int32_t, SourceEdit>> sources) {
    std::sort(sources.begin(), sources.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    sources_ = std::move(sources);
    if (!grid_) return;
    // The yields read the sources; the drainage and the travel don't.
    generation_ = next_world_generation();
    land_.reset(static_cast<size_t>(grid_->cell_count()));
}

std::vector<std::pair<int32_t, SourceEdit>> SocietyWorld::swap_sources(std::vector<std::pair<int32_t, SourceEdit>> sources,
                                                                      const std::vector<int32_t> &cells) {
    sources_.swap(sources);
    for (const int32_t c : cells) land_.forget(static_cast<size_t>(c));
    return sources;
}

const SourceEdit *SocietyWorld::source(int cell) const {
    if (sources_.empty()) return nullptr;
    const auto it = std::lower_bound(sources_.begin(), sources_.end(), cell,
                                     [](const std::pair<int32_t, SourceEdit> &e, int c) { return e.first < c; });
    return it != sources_.end() && it->first == cell ? &it->second : nullptr;
}

std::string SocietyWorld::place_of(int c) {
    const LandYield &y = land(c);
    const double km = angle_between(home_, grid_->center(c)) * radius_km_;
    return place_words(y, elevation_[c] - sea_, km, region_name(seed_, grid_->center(c), &names_), drainage::kGreatRiverKm3);
}

const WeatherYear &SocietyWorld::year(int32_t index) {
    // Nearly every call asks for the season's own year: no lock for that.
    if (const WeatherYear *last = years_->last.load(std::memory_order_acquire); last && last->year == index) return *last;
    std::lock_guard<std::mutex> lock(years_->mu);
    std::unique_ptr<WeatherYear> &slot = years_->by_index[index];
    if (!slot) {
        auto y = std::make_unique<WeatherYear>(weather_year(seed_, index));
        // Restless Ground: the cold summers come from the planet's own great eruptions.
        if (ground_) {
            y->cold_c = 0.0;
            const VolcanicCold cold = volcanic_cold(seed_, *ground_, ground_marks_, index);
            y->cold_north_c = cold.north_c;
            y->cold_south_c = cold.south_c;
            y->cold_volcano = cold.volcano;
            y->cold_years = cold.years;
        }
        slot = std::move(y);
    }
    years_->last.store(slot.get(), std::memory_order_release);
    return *slot;
}

void SocietyWorld::clear_years() {
    years_->last.store(nullptr, std::memory_order_relaxed);
    years_->by_index.clear();
}

void SocietyWorld::set_storms(std::shared_ptr<const storms::Regime> regime) {
    storms_ = std::move(regime);
    rains_->last.store(nullptr, std::memory_order_relaxed);
    rains_->by_index.clear();
    // The normals take a fifth of a second, once a regime: now, at the commit or the load, not in a tick.
    if (storms_) storms_->normals();
}

const SocietyWorld::StormRain &SocietyWorld::storm_rain(int64_t index) {
    if (const StormRain *last = rains_->last.load(std::memory_order_acquire); last && last->index == index) return *last;
    std::lock_guard<std::mutex> lock(rains_->mu);
    std::unique_ptr<StormRain> &slot = rains_->by_index[index];
    if (!slot) {
        if (rains_->ahead.valid() && rains_->ahead_index == index) rains_->ahead.get();
        slot = std::make_unique<StormRain>(StormRain{index, storms_->storm_rain(index)});
        // A season's storms and their rain are a millisecond or two of pure work: have the next ready, so
        // that running time does not wait for it.
        rains_->ahead_index = index + 1;
        rains_->ahead = std::async(std::launch::async, [regime = storms_, next = index + 1] { regime->storm_rain(next); });
    }
    rains_->last.store(slot.get(), std::memory_order_release);
    return *slot;
}

double SocietyWorld::storm_departure(const storms::Spot &at, int64_t index, double normal_season_mm, double &cv) {
    const storms::Normals &n = storms_->normals();
    const size_t base = static_cast<size_t>(((index % storms::kSeasons) + storms::kSeasons) % storms::kSeasons) * storms::kCells;
    const double usual = at.of(n.storm_rain_mm, base), var = at.of(n.storm_rain_var, base);
    const std::vector<float> *now = storm_rain(index).mm.get();
    const double came = now && !now->empty() ? at.of(*now) : 0.0;
    // (The normals' averaging can leave a millionth of a millimetre, of either sign, where no cyclone goes.)
    if (usual < storm_lore::kTraceRainMm && came < storm_lore::kTraceRainMm) return 0.0;
    const double cv_storm = std::sqrt(std::max(0.0, var)) / normal_season_mm;
    cv = std::sqrt(std::max(0.25 * cv * cv, cv * cv - cv_storm * cv_storm));
    return (came - usual) / normal_season_mm;
}

void SocietyWorld::trim_years() {
    if (rains_->by_index.size() > 6) {
        rains_->last.store(nullptr, std::memory_order_relaxed);
        rains_->by_index.clear();
    }
    if (years_->by_index.size() <= 4) return;
    const WeatherYear *last = years_->last.load(std::memory_order_relaxed);
    for (auto it = years_->by_index.begin(); it != years_->by_index.end() && years_->by_index.size() > 1;) {
        if (it->second.get() == last) ++it;
        else it = years_->by_index.erase(it);
    }
}

void SocietyWorld::set_ground(std::shared_ptr<const GroundMap> ground, const std::vector<GroundMark> &marks) {
    ground_ = std::move(ground);
    ground_marks_ = marks;
    ore_cache_.clear();
    generation_ = next_world_generation();
    // The yields read the volcanic soil; the drainage doesn't.
    if (grid_) land_.reset(static_cast<size_t>(grid_->cell_count()));
    clear_years();
}

void SocietyWorld::sync_ground(const std::vector<GroundMark> &marks) {
    ground_marks_ = marks;
    clear_years();
}

const WeatherPoint &SocietyWorld::point(int c) {
    return point_.get(static_cast<size_t>(c), [&] { return weather_point(grid_->center(c)); });
}

const WeatherPoint &SocietyWorld::basin_point(int c) {
    return basin_point_.get(static_cast<size_t>(c), [&] { return weather_point(drainage_.basin_dir(c)); });
}

SeasonWeather SocietyWorld::season_weather(int c, int32_t year_index, int64_t season, double from, double to,
                                           const std::vector<WeatherEvent> &events, bool normal,
                                           const SeasonWeather *expect) {
    SeasonWeather w;
    const LandYield &y = land(c);
    const double q_normal = drainage_.flow_km3[c];
    if (normal && expect) {
        w.rain_natural = expect->rain_natural;
        w.river_natural = drainage_.river(c) ? expect->river_natural : 1.0;
        w.warm_natural_c = expect->warm_natural_c;
    }
    if (!normal) {
    const WeatherYear &yr = year(year_index);
    // Rain: the year's field and the season's own swing, by the place's spread; and where cyclones go, this
    // season's against what they usually bring (the clock's season, from its midpoint).
    double cv = rain_variability(y.rain_mm);
    const int64_t storm_season = static_cast<int64_t>(std::floor((from + to) * 2.0));
    double departure = 0.0;
    if (storms_)
        departure = storm_departure(spot_.get(static_cast<size_t>(c), [&] { return storms::spot(grid_->center(c)); }), storm_season,
                                    std::max(1.0, y.rain_mm * 0.25), cv);
    const double z = anomaly_at(yr.rain_z, point(c));
    w.rain_natural = rain_factor(z, cv) * rain_factor(season_z(seed_, c, season), cv * weather::kSeasonSpread);
    if (departure != 0.0) w.rain_natural = std::max(0.0, w.rain_natural + departure);
    w.warm_natural_c = anomaly_at(yr.warm_z, point(c)) * warmth_spread_c(grid_->latitude(c)) - yr.cold_c -
                       (grid_->center(c).z >= 0.0 ? yr.cold_north_c : yr.cold_south_c);
    // The river follows its whole catchment's rain, amplified by runoff.
    if (drainage_.river(c)) {
        double basin_cv = rain_variability(drainage_.basin_rain_mm[c]);
        const double shrink = drainage_.weather_scale(c);
        double basin_departure = 0.0;
        if (storms_)
            basin_departure = storm_departure(basin_spot_.get(static_cast<size_t>(c), [&] { return storms::spot(drainage_.basin_dir(c)); }),
                                              storm_season, std::max(1.0, drainage_.basin_rain_mm[c] * 0.25), basin_cv);
        const double zb = anomaly_at(yr.rain_z, basin_point(c)) * shrink;
        const double zs = season_z(seed_, c + 0x40000000, season) * shrink;
        double fb = rain_factor(zb, basin_cv) * rain_factor(zs, basin_cv * weather::kSeasonSpread);
        if (basin_departure != 0.0) fb = std::max(0.0, fb + basin_departure * shrink);
        w.river_natural = drainage_.relative_flow(c, fb);
    }
    }
    w.rain = w.rain_natural;
    w.river = w.river_natural;
    w.warm_c = w.warm_natural_c;
    // The player's weather and its echoes.
    const double season_len = std::max(1e-9, to - from);
    const double normal_season_mm = std::max(1.0, y.rain_mm * 0.25);
    const Vec3 &at = grid_->center(c);
    double held = 0.0, extra_mm = 0.0, warm = 0.0, flow = 0.0;
    for (const WeatherEvent &e : events) {
        if (e.end_years <= from || e.start_years >= to) continue;
        const double overlap = (std::min(to, e.end_years) - std::max(from, e.start_years)) / season_len;
        const double fall = event_falloff(e, at, radius_km_);
        if (fall > 0.0) {
            extra_mm += e.rain_mm * fall * event_share(e, from, to);
            held += e.hold_share * fall * overlap;
            warm += e.warm_c * fall * overlap;
        }
        if (q_normal > 0.0 && drainage_.river(c)) flow += event_flow(e).at(c) * overlap;
    }
    w.rain = std::max(0.0, w.rain_natural * (1.0 - std::min(0.95, held)) + extra_mm / normal_season_mm);
    w.warm_c = w.warm_natural_c + warm;
    if (drainage_.river(c)) w.river = std::max(0.0, w.river_natural + flow / q_normal);
    return w;
}

void SocietyWorld::forget_event(int32_t id) {
    std::unique_lock<std::shared_mutex> lock(event_flow_->mu);
    event_flow_->by_id.erase(id);
}

const FlowChange &SocietyWorld::event_flow(const WeatherEvent &e) {
    {
        std::shared_lock<std::shared_mutex> lock(event_flow_->mu);
        auto it = event_flow_->by_id.find(e.id);
        if (it != event_flow_->by_id.end()) return it->second;
    }
    std::vector<std::pair<int32_t, double>> sources;
    const int center = grid_->cell_at(e.center);
    const double cell_km = std::sqrt(4.0 * kPi / grid_->cell_count()) * radius_km_;
    const int reach = static_cast<int>(std::ceil(e.radius_km / (0.85 * cell_km))) + 1;
    const double years = std::max(1e-6, e.end_years - e.start_years);
    for (const int c : rings(center, reach)) {
        if (!drainage_.land[c]) continue;
        const double fall = event_falloff(e, grid_->center(c), radius_km_);
        if (fall <= 0.0) continue;
        const double p = drainage_.rain_mm[c], pet = drainage_.pet_mm[c];
        // The event's rate while it runs, in mm a year.
        const double p_now = std::max(0.0, p * (1.0 - std::min(0.95, e.hold_share * fall)) + e.rain_mm * fall / years);
        const double delta_mm = runoff_mm(p_now, pet) - runoff_mm(p, pet);
        const double km2 = grid_->area(c) * radius_km_ * radius_km_;
        if (delta_mm != 0.0) sources.emplace_back(c, delta_mm * km2 * 1e-6);
    }
    FlowChange flow = route_extra(drainage_, sources);
    std::unique_lock<std::shared_mutex> lock(event_flow_->mu);
    return event_flow_->by_id.emplace(e.id, std::move(flow)).first->second;  // (another thread's equal answer may be there first)
}

void SocietyWorld::rings_into(int cell, int reach, std::vector<int32_t> &out) const {
    // Planetwide: a stamp per cell marks the cells this call has seen, so
    // each call costs only the cells it reaches (no set, nothing to clear).
    // Each thread keeps its own stamps, so calls may run side by side.
    struct SeenScratch {
        std::vector<uint32_t> seen;
        uint32_t stamp = 0;
    };
    static const ThreadScratch<SeenScratch> seen_scratch;
    SeenScratch &st = seen_scratch.get();
    std::vector<uint32_t> &seen_ = st.seen;
    uint32_t &seen_stamp_ = st.stamp;
    const int n_cells = grid_->cell_count();
    if (static_cast<int>(seen_.size()) != n_cells) {
        seen_.assign(static_cast<size_t>(n_cells), 0);
        seen_stamp_ = 0;
    }
    if (++seen_stamp_ == 0) {
        std::fill(seen_.begin(), seen_.end(), 0);
        seen_stamp_ = 1;
    }
    out.clear();
    const size_t cap = static_cast<size_t>(1 + 3 * std::max(0, reach) * (std::max(0, reach) + 1));
    if (out.capacity() < cap) out.reserve(cap);
    out.push_back(cell);
    seen_[static_cast<size_t>(cell)] = seen_stamp_;
    size_t ring_begin = 0;
    for (int r = 0; r < reach; ++r) {
        const size_t ring_end = out.size();
        for (size_t i = ring_begin; i < ring_end; ++i)
            for (int e = grid_->neighbor_begin(out[i]); e < grid_->neighbor_end(out[i]); ++e) {
                const int k = grid_->neighbor(e);
                if (seen_[static_cast<size_t>(k)] != seen_stamp_) {
                    seen_[static_cast<size_t>(k)] = seen_stamp_;
                    out.push_back(k);
                }
            }
        ring_begin = ring_end;
    }
}

std::vector<int32_t> SocietyWorld::rings(int cell, int reach) const {
    std::vector<int32_t> out;
    rings_into(cell, reach, out);
    return out;
}

// Sprint 7: how slow a cell is to cross. Rules of thumb for travel on foot
// and by canoe, in days across an easy cell: height and rough ground,
// desert and cold slow it; a river (a road and a boat way, and water in
// dry country) speeds it; a coast's shallow water is a short paddle, open
// sea a crossing few dared.
TravelCost SocietyWorld::travel_parts(int c) {
    TravelCost t;
    const HexGrid &g = *grid_;
    if (elevation_[c] <= sea_) {
        bool coastal = false;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) coastal = coastal || elevation_[g.neighbor(e)] > sea_;
        t.sea = coastal ? 1.5 : 5.0;
        return t;
    }
    if (drainage_.lake[c]) {
        t.base = 1.2;  // across the water by canoe, or around it
        return t;
    }
    double rough = 0.0;
    for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
        const int k = g.neighbor(e);
        if (elevation_[k] > sea_) rough = std::max(rough, std::fabs(static_cast<double>(elevation_[k] - elevation_[c])));
    }
    const double h = elevation_[c] - sea_;
    t.height = std::min(6.0, std::max(0.0, h - 600.0) / 800.0 + std::max(0.0, rough - 300.0) / 600.0);
    t.desert = std::clamp((300.0 - rain_[c]) / 100.0, 0.0, 3.0);
    t.cold = std::clamp(-static_cast<double>(temp_[c]) / 2.0, 0.0, 6.0);
    if (drainage_.river(c)) {
        t.desert *= 0.2;  // water and green banks across the dry land
        t.river = -0.4;
    }
    return t;
}

double SocietyWorld::travel(int c) {
    return travel_.get(static_cast<size_t>(c), [&] {
        double days = std::max(0.5, travel_parts(c).total());
        if (road(c)) days *= culture::kRoadTravel;
        if (!pass_.empty()) days = std::max(0.25, days * pass_[static_cast<size_t>(c)]);  // Powers That Grow: a pass
        if (!shun_.empty()) days *= shun_[static_cast<size_t>(c)];                        // Legendary beasts: ground they keep off
        return static_cast<float>(days);
    });
}

double SocietyWorld::slope_m_per_km(int c) const {
    const double h = elevation_[static_cast<size_t>(c)];
    double relief = 0.0;
    for (int e = grid_->neighbor_begin(c); e < grid_->neighbor_end(c); ++e)
        relief = std::max(relief, std::abs(std::max(static_cast<double>(elevation_[static_cast<size_t>(grid_->neighbor(e))]), sea_) - h));
    return relief / cell_km_;
}

void SocietyWorld::set_roads(const std::vector<int32_t> &cells) {
    if (!grid_) return;
    const size_t n = static_cast<size_t>(grid_->cell_count());
    if (road_.size() != n) road_.assign(n, 0);
    std::vector<uint8_t> now(n, 0);
    for (const int32_t c : cells)
        if (c >= 0 && static_cast<size_t>(c) < n) now[static_cast<size_t>(c)] = 1;
    size_t count = 0;
    bool changed = false;
    bool removed = false;
    for (size_t c = 0; c < n; ++c) {
        count += now[c];
        if (now[c] != road_[c]) {
            travel_.forget(c);
            changed = true;
            if (now[c] != 0)
                added_roads_.push_back(static_cast<int32_t>(c));
            else
                removed = true;
        }
    }
    road_ = std::move(now);
    road_count_ = count;
    if (removed) {
        ++road_revision_;
        added_roads_.clear();
    }
}

double SocietyWorld::step_cost(int from, int e) {
    const int to = grid_->neighbor(e);
    return 0.5 * (travel(from) + travel(to)) * grid_->neighbor_distance(e) * radius_km_ / cell_km_;
}

const std::vector<int32_t> &SocietyWorld::search(const std::vector<int32_t> &sources, double max_cost) {
    SearchScratch &sc = scratch();
    for (const int32_t c : sc.reached) {
        sc.dist[c] = std::numeric_limits<double>::infinity();
        sc.owner[c] = -1;
        sc.from[c] = -1;
    }
    sc.reached.clear();
    using Item = std::pair<double, int32_t>;
    static const ThreadScratch<std::vector<Item>> heap_scratch;
    std::vector<Item> &heap_buf = heap_scratch.get();
    heap_buf.clear();
    auto cmp = std::greater<Item>{};
    const int n_cells = grid_->cell_count();
    for (size_t i = 0; i < sources.size(); ++i) {
        const int32_t c = sources[i];
        if (c < 0 || c >= n_cells || sc.dist[c] == 0.0) continue;
        if (sc.owner[c] < 0) sc.reached.push_back(c);
        sc.dist[c] = 0.0;
        sc.owner[c] = static_cast<int32_t>(i);
        sc.from[c] = -1;
        heap_buf.emplace_back(0.0, c);
        std::push_heap(heap_buf.begin(), heap_buf.end(), cmp);
    }
    while (!heap_buf.empty()) {
        const auto [d, c] = heap_buf.front();
        std::pop_heap(heap_buf.begin(), heap_buf.end(), cmp);
        heap_buf.pop_back();
        if (d > sc.dist[c]) continue;
        const double tc = travel(c);
        const int32_t oc = sc.owner[c];
        for (int e = grid_->neighbor_begin(c); e < grid_->neighbor_end(c); ++e) {
            const int k = grid_->neighbor(e);
            const double nd = d + 0.5 * (tc + travel(k)) * grid_->neighbor_distance(e) * radius_km_ / cell_km_;
            if (nd > max_cost || nd >= sc.dist[k]) continue;
            if (sc.owner[k] < 0) sc.reached.push_back(k);
            sc.dist[k] = nd;
            sc.owner[k] = oc;
            sc.from[k] = c;
            heap_buf.emplace_back(nd, k);
            std::push_heap(heap_buf.begin(), heap_buf.end(), cmp);
        }
    }
    return sc.reached;
}

void SocietyWorld::ensure_edge_cross_mask() const {
    const int n = grid_ ? grid_->cell_count() : 0;
    if (edge_cross_gen_ == generation_ && static_cast<int>(edge_cross_mask_.size()) == n) return;
    edge_cross_mask_.assign(static_cast<size_t>(n), 0);
    if (!grid_ || n == 0) {
        edge_cross_gen_ = generation_;
        return;
    }
    const HexGrid &grid = *grid_;
    const Drainage &d = drainage_;
    // Collect bank-2 neighbor bitmask for each river cell once.
    // Pass 1: mark (r -> v) with code 1; Pass 2: mark (v -> r) with code 2 (matching river_crossing_cell precedence).
    struct RiverBank2 {
        int32_t cell;
        uint8_t mask;
    };
    std::vector<RiverBank2> banks;
    banks.reserve(static_cast<size_t>(n) / 16 + 64);
    for (int r = 0; r < n; ++r) {
        if (!d.land[r] || d.lake[r] || !d.river(r)) continue;
        const int to = d.receiver[r];
        if (to < 0) continue;
        int main_donor = -1;
        for (int i = d.donor_offsets[r]; i < d.donor_offsets[r + 1]; ++i) {
            const int from = d.donors[i];
            if (!d.river(from)) continue;
            if (main_donor < 0 || d.flow_km3[from] > d.flow_km3[main_donor] ||
                (d.flow_km3[from] == d.flow_km3[main_donor] && from < main_donor))
                main_donor = from;
        }
        if (main_donor < 0) continue;
        const int nc = grid.neighbor_count(r), begin = grid.neighbor_begin(r);
        int at_main = -1, at_to = -1;
        for (int i = 0; i < nc; ++i) {
            const int k = grid.neighbor(begin + i);
            if (k == main_donor) at_main = i;
            if (k == to) at_to = i;
        }
        if (at_main < 0 || at_to < 0) continue;
        const int span = (at_to - at_main + nc) % nc;
        uint8_t b2 = 0;
        for (int i = 0; i < nc; ++i) {
            if (i == at_main || i == at_to) continue;
            if ((i - at_main + nc) % nc >= span) {
                const int nb = grid.neighbor(begin + i);
                if (nb >= 0 && nb < d.cells && d.land[nb]) b2 |= static_cast<uint8_t>(1u << i);
            }
        }
        if (b2 != 0) {
            banks.push_back({r, b2});
            uint16_t m = edge_cross_mask_[static_cast<size_t>(r)];
            for (int i = 0; i < nc; ++i)
                if (b2 & (1u << i)) m = static_cast<uint16_t>((m & ~(3u << (2 * i))) | (1u << (2 * i)));
            edge_cross_mask_[static_cast<size_t>(r)] = m;
        }
    }
    for (const RiverBank2 &rb : banks) {
        const int r = rb.cell;
        const int nc = grid.neighbor_count(r), begin = grid.neighbor_begin(r);
        for (int i = 0; i < nc; ++i) {
            if (!(rb.mask & (1u << i))) continue;
            const int u = grid.neighbor(begin + i);
            const int u_begin = grid.neighbor_begin(u), u_nc = grid.neighbor_count(u);
            for (int j = 0; j < u_nc; ++j) {
                if (grid.neighbor(u_begin + j) == r) {
                    uint16_t m = edge_cross_mask_[static_cast<size_t>(u)];
                    m = static_cast<uint16_t>((m & ~(3u << (2 * j))) | (2u << (2 * j)));
                    edge_cross_mask_[static_cast<size_t>(u)] = m;
                    break;
                }
            }
        }
    }
    edge_cross_gen_ = generation_;
}

// Sprint 11: the same search for goods: the sea closed to sources that don't
// sail, a short run under sail to those that do.
double SocietyWorld::trade_step(int from, int e, bool sail) {
    ensure_edge_cross_mask();
    const int to = grid_->neighbor(e);
    auto days = [&](int c) {
        if (drainage_.lake[c])
            return (sail && drainage_.large_lake(c)) ? sail_days(c) : std::numeric_limits<double>::infinity();
        if (elevation_[c] > sea_) return travel(c);
        return sail ? sail_days(c) : std::numeric_limits<double>::infinity();
    };
    const int slot = e - grid_->neighbor_begin(from);
    return 0.5 * (days(from) + days(to)) * grid_->neighbor_distance(e) * radius_km_ / cell_km_ +
           crossing_extra_edge(from, slot, to);
}

// River crossings: a ford where the river is shallow and narrow enough to wade, a bridge or a ferry
// where a people built or keeps one, and a makeshift raft crossing where neither is (sim/crossings.h).
CrossingKind SocietyWorld::crossing_kind(int cell, const CrossingServices *services) const {
    if (services) {
        const auto it = services->find(cell);
        if (it != services->end() && it->second == CrossingKind::Bridge) return CrossingKind::Bridge;
    }
    const int to = drainage_.receiver[cell];
    if (to >= 0 && drainage_.flow_km3[cell] < crossings::kFordMaxKm3) {
        const RiverReach reach = river_reach(drainage_, elevation_, cell, std::max(1.0, distance_km(cell, to)), 1.0);
        if (reach.depth_m > 0.0 && reach.depth_m < crossings::kFordDepthM) return CrossingKind::Ford;
    }
    if (services) {
        const auto it = services->find(cell);
        if (it != services->end()) return it->second;
    }
    return CrossingKind::Raft;
}

double SocietyWorld::crossing_days(int cell, CrossingKind kind) const {
    switch (kind) {
        case CrossingKind::Ford: return crossings::kFordDays;
        case CrossingKind::Bridge: return crossings::kBridgeDays;
        case CrossingKind::Ferry: return crossings::kFerryDays;
        default: break;
    }
    const double flow = std::max(static_cast<double>(drainage_.flow_km3[cell]), crossings::kRaftRefKm3);
    double days = crossings::kRaftDays + crossings::kRaftPerDecade * std::log10(flow / crossings::kRaftRefKm3);
    const int to = drainage_.receiver[cell];
    if (to >= 0 && river_reach(drainage_, elevation_, cell, std::max(1.0, distance_km(cell, to)), 1.0).passage == RiverPassage::Rapids)
        days += crossings::kRaftRapidsDays;
    return days;
}

double SocietyWorld::crossing_extra(int from, int to) const {
    if (!drainage_.river(from) && !drainage_.river(to)) return 0.0;
    const int cell = river_crossing_cell(drainage_, *grid_, from, to);
    if (cell < 0) return 0.0;
    return crossing_days_.get(static_cast<size_t>(cell), [&] { return crossing_days(cell, crossing_kind(cell, services_)); });
}

std::vector<RiverCrossing> SocietyWorld::crossings_along(const std::vector<int32_t> &path, const std::vector<TravelMode> &modes,
                                                         const CrossingServices *services) const {
    ensure_edge_cross_mask();
    std::vector<RiverCrossing> out;
    const HexGrid &grid = *grid_;
    const int n_cells = grid.cell_count();
    for (size_t i = 0; i + 1 < path.size(); ++i) {
        if (i >= modes.size() || modes[i] != TravelMode::Land) continue;
        const int u = path[i], v = path[i + 1];
        int cell = -1;
        if (u >= 0 && u < n_cells) {
            const uint16_t cmask = edge_cross_mask_[static_cast<size_t>(u)];
            if (cmask == 0u) continue;
            const int eb = grid.neighbor_begin(u), ee = grid.neighbor_end(u);
            bool found_edge = false;
            for (int e = eb; e < ee; ++e) {
                if (grid.neighbor(e) == v) {
                    found_edge = true;
                    const uint32_t code = (cmask >> (2 * (e - eb))) & 3u;
                    if (code == 1u) cell = u;
                    else if (code == 2u) cell = v;
                    break;
                }
            }
            if (!found_edge) cell = river_crossing_cell(drainage_, grid, u, v);
        } else {
            cell = river_crossing_cell(drainage_, grid, u, v);
        }
        if (cell < 0 || (!out.empty() && out.back().cell == cell)) continue;
        RiverCrossing c;
        c.at = static_cast<int32_t>(cell == u ? i : i + 1);
        c.cell = cell;
        c.kind = crossing_kind(cell, services);
        c.days = crossing_days(cell, c.kind);
        out.push_back(c);
    }
    return out;
}

const std::vector<int32_t> &SocietyWorld::trade_search(const std::vector<int32_t> &sources, const std::vector<uint8_t> &sails,
                                                       double max_cost, int stop_at) {
    ensure_edge_cross_mask();
    SearchScratch &sc = scratch();
    for (const int32_t c : sc.reached) {
        sc.dist[c] = std::numeric_limits<double>::infinity();
        sc.owner[c] = -1;
        sc.from[c] = -1;
    }
    sc.reached.clear();
    using Item = std::pair<double, int32_t>;
    static const ThreadScratch<std::vector<Item>> heap_scratch;
    std::vector<Item> &heap_buf = heap_scratch.get();
    heap_buf.clear();
    auto cmp = std::greater<Item>{};
    for (size_t i = 0; i < sources.size(); ++i) {
        const int32_t c = sources[i];
        if (c < 0 || c >= grid_->cell_count() || sc.dist[c] == 0.0) continue;
        if (sc.owner[c] < 0) sc.reached.push_back(c);
        sc.dist[c] = 0.0;
        sc.owner[c] = static_cast<int32_t>(i);
        sc.from[c] = -1;
        heap_buf.emplace_back(0.0, c);
        std::push_heap(heap_buf.begin(), heap_buf.end(), cmp);
    }
    const double inv_scale = 0.5 * radius_km_ / cell_km_;
    auto cell_days = [&](int c, bool sail) -> double {
        if (drainage_.lake[c])
            return (sail && drainage_.large_lake(c)) ? sail_days(c) : std::numeric_limits<double>::infinity();
        if (elevation_[c] > sea_) return travel(c);
        return sail ? sail_days(c) : std::numeric_limits<double>::infinity();
    };
    while (!heap_buf.empty()) {
        const auto [d, c] = heap_buf.front();
        std::pop_heap(heap_buf.begin(), heap_buf.end(), cmp);
        heap_buf.pop_back();
        if (d > sc.dist[c]) continue;
        if (c == stop_at) break;  // its days are final once it leaves the queue
        const bool sail = sc.owner[c] >= 0 && sc.owner[c] < static_cast<int32_t>(sails.size()) && sails[sc.owner[c]] != 0;
        const double dc = cell_days(c, sail);
        if (!std::isfinite(dc)) continue;
        const int eb = grid_->neighbor_begin(c), ee = grid_->neighbor_end(c);
        const uint16_t cmask = edge_cross_mask_[static_cast<size_t>(c)];
        for (int e = eb; e < ee; ++e) {
            const int k = grid_->neighbor(e);
            const double dk = cell_days(k, sail);
            if (!std::isfinite(dk)) continue;
            double step = (dc + dk) * grid_->neighbor_distance(e) * inv_scale;
            if (cmask != 0u) step += crossing_extra_edge(c, e - eb, k);
            const double nd = d + step;
            if (!(nd <= max_cost) || nd >= sc.dist[k]) continue;
            if (sc.owner[k] < 0) sc.reached.push_back(k);
            sc.dist[k] = nd;
            sc.owner[k] = sc.owner[c];
            sc.from[k] = c;
            heap_buf.emplace_back(nd, k);
            std::push_heap(heap_buf.begin(), heap_buf.end(), cmp);
        }
    }
    return sc.reached;
}

void SocietyWorld::trade_search_into(TradeLinkCache &cache, const std::vector<int32_t> &sources,
                                     const std::vector<uint8_t> &sails, double max_cost) {
    ensure_edge_cross_mask();
    const int n = grid_->cell_count();
    if (cache.dist.size() != static_cast<size_t>(n)) {
        cache.dist.assign(static_cast<size_t>(n), std::numeric_limits<double>::infinity());
        cache.owner.assign(static_cast<size_t>(n), -1);
        cache.from.assign(static_cast<size_t>(n), -1);
    } else {
        for (const int32_t c : cache.reached) {
            cache.dist[static_cast<size_t>(c)] = std::numeric_limits<double>::infinity();
            cache.owner[static_cast<size_t>(c)] = -1;
            cache.from[static_cast<size_t>(c)] = -1;
        }
    }
    cache.reached.clear();
    using Item = std::pair<double, int32_t>;
    static const ThreadScratch<std::vector<Item>> heap_scratch;
    std::vector<Item> &heap_buf = heap_scratch.get();
    heap_buf.clear();
    auto cmp = std::greater<Item>{};
    for (size_t i = 0; i < sources.size(); ++i) {
        const int32_t c = sources[i];
        if (c < 0 || c >= n || cache.dist[static_cast<size_t>(c)] == 0.0) continue;
        if (cache.owner[static_cast<size_t>(c)] < 0) cache.reached.push_back(c);
        cache.dist[static_cast<size_t>(c)] = 0.0;
        cache.owner[static_cast<size_t>(c)] = static_cast<int32_t>(i);
        cache.from[static_cast<size_t>(c)] = -1;
        heap_buf.emplace_back(0.0, c);
        std::push_heap(heap_buf.begin(), heap_buf.end(), cmp);
    }
    const double inv_scale = 0.5 * radius_km_ / cell_km_;
    auto cell_days = [&](int c, bool sail) -> double {
        if (drainage_.lake[c])
            return (sail && drainage_.large_lake(c)) ? sail_days(c) : std::numeric_limits<double>::infinity();
        if (elevation_[c] > sea_) return travel(c);
        return sail ? sail_days(c) : std::numeric_limits<double>::infinity();
    };
    while (!heap_buf.empty()) {
        const auto [d, c] = heap_buf.front();
        std::pop_heap(heap_buf.begin(), heap_buf.end(), cmp);
        heap_buf.pop_back();
        if (d > cache.dist[static_cast<size_t>(c)]) continue;
        const int32_t oc = cache.owner[static_cast<size_t>(c)];
        const bool sail = oc >= 0 && static_cast<size_t>(oc) < sails.size() && sails[static_cast<size_t>(oc)] != 0;
        const double dc = cell_days(c, sail);
        if (!std::isfinite(dc)) continue;
        const int eb = grid_->neighbor_begin(c), ee = grid_->neighbor_end(c);
        const uint16_t cmask = edge_cross_mask_[static_cast<size_t>(c)];
        for (int e = eb; e < ee; ++e) {
            const int k = grid_->neighbor(e);
            const double dk = cell_days(k, sail);
            if (!std::isfinite(dk)) continue;
            double step = (dc + dk) * grid_->neighbor_distance(e) * inv_scale;
            if (cmask != 0u) step += crossing_extra_edge(c, e - eb, k);
            const double nd = d + step;
            if (!(nd <= max_cost) || nd >= cache.dist[static_cast<size_t>(k)]) continue;
            if (cache.owner[static_cast<size_t>(k)] < 0) cache.reached.push_back(k);
            cache.dist[static_cast<size_t>(k)] = nd;
            cache.owner[static_cast<size_t>(k)] = oc;
            cache.from[static_cast<size_t>(k)] = c;
            heap_buf.emplace_back(nd, k);
            std::push_heap(heap_buf.begin(), heap_buf.end(), cmp);
        }
    }
}

void SocietyWorld::trade_search_incremental(TradeLinkCache &cache, const std::vector<int32_t> &new_indices,
                                            const std::vector<int32_t> &cheaper_cells,
                                            const std::vector<int32_t> &sources, const std::vector<uint8_t> &sails,
                                            double max_cost, std::vector<int32_t> &dirty_cells,
                                            std::vector<uint8_t> &affected_owners) {
    ensure_edge_cross_mask();
    using Item = std::pair<double, int32_t>;
    static const ThreadScratch<std::vector<Item>> heap_scratch;
    std::vector<Item> &heap_buf = heap_scratch.get();
    heap_buf.clear();
    auto cmp = std::greater<Item>{};
    const int n = grid_->cell_count();
    for (const int32_t i : new_indices) {
        const int32_t c = sources[static_cast<size_t>(i)];
        if (c < 0 || c >= n || cache.dist[static_cast<size_t>(c)] == 0.0) continue;
        const int32_t prev_owner = cache.owner[static_cast<size_t>(c)];
        if (prev_owner >= 0 && static_cast<size_t>(prev_owner) < affected_owners.size())
            affected_owners[static_cast<size_t>(prev_owner)] = 1;
        if (static_cast<size_t>(i) < affected_owners.size()) affected_owners[static_cast<size_t>(i)] = 1;
        if (prev_owner < 0) cache.reached.push_back(c);
        cache.dist[static_cast<size_t>(c)] = 0.0;
        cache.owner[static_cast<size_t>(c)] = i;
        cache.from[static_cast<size_t>(c)] = -1;
        dirty_cells.push_back(c);
        heap_buf.emplace_back(0.0, c);
        std::push_heap(heap_buf.begin(), heap_buf.end(), cmp);
    }
    auto seed_reached = [&](int32_t c) {
        if (c < 0 || c >= n) return;
        const int32_t oc = cache.owner[static_cast<size_t>(c)];
        if (oc < 0) return;
        if (static_cast<size_t>(oc) < affected_owners.size()) affected_owners[static_cast<size_t>(oc)] = 1;
        heap_buf.emplace_back(cache.dist[static_cast<size_t>(c)], c);
        std::push_heap(heap_buf.begin(), heap_buf.end(), cmp);
    };
    for (const int32_t c : cheaper_cells) {
        if (c < 0 || c >= n) continue;
        seed_reached(c);
        for (int e = grid_->neighbor_begin(c); e < grid_->neighbor_end(c); ++e) seed_reached(grid_->neighbor(e));
    }
    const double inv_scale = 0.5 * radius_km_ / cell_km_;
    auto cell_days = [&](int c, bool sail) -> double {
        if (drainage_.lake[c])
            return (sail && drainage_.large_lake(c)) ? sail_days(c) : std::numeric_limits<double>::infinity();
        if (elevation_[c] > sea_) return travel(c);
        return sail ? sail_days(c) : std::numeric_limits<double>::infinity();
    };
    while (!heap_buf.empty()) {
        const auto [d, c] = heap_buf.front();
        std::pop_heap(heap_buf.begin(), heap_buf.end(), cmp);
        heap_buf.pop_back();
        if (d > cache.dist[static_cast<size_t>(c)]) continue;
        const int32_t oc = cache.owner[static_cast<size_t>(c)];
        const bool sail = oc >= 0 && static_cast<size_t>(oc) < sails.size() && sails[static_cast<size_t>(oc)] != 0;
        const double dc = cell_days(c, sail);
        if (!std::isfinite(dc)) continue;
        const int eb = grid_->neighbor_begin(c), ee = grid_->neighbor_end(c);
        const uint16_t cmask = edge_cross_mask_[static_cast<size_t>(c)];
        for (int e = eb; e < ee; ++e) {
            const int k = grid_->neighbor(e);
            const double dk = cell_days(k, sail);
            if (!std::isfinite(dk)) continue;
            double step = (dc + dk) * grid_->neighbor_distance(e) * inv_scale;
            if (cmask != 0u) step += crossing_extra_edge(c, e - eb, k);
            const double nd = d + step;
            if (!(nd <= max_cost) || nd >= cache.dist[static_cast<size_t>(k)]) continue;
            const int32_t prev_owner = cache.owner[static_cast<size_t>(k)];
            if (prev_owner < 0) {
                cache.reached.push_back(k);
            } else if (static_cast<size_t>(prev_owner) < affected_owners.size()) {
                affected_owners[static_cast<size_t>(prev_owner)] = 1;
            }
            if (oc >= 0 && static_cast<size_t>(oc) < affected_owners.size())
                affected_owners[static_cast<size_t>(oc)] = 1;
            cache.dist[static_cast<size_t>(k)] = nd;
            cache.owner[static_cast<size_t>(k)] = oc;
            cache.from[static_cast<size_t>(k)] = c;
            dirty_cells.push_back(k);
            heap_buf.emplace_back(nd, k);
            std::push_heap(heap_buf.begin(), heap_buf.end(), cmp);
        }
    }
}

SocietyWorld::LandWay SocietyWorld::land_way(int from, int to) {
    SearchScratch &sc = scratch();
    LandWay w;
    if (from < 0 || to < 0) return w;
    trade_search({from}, {0}, 80.0, to);
    if (std::isfinite(sc.dist[to])) w.days = sc.dist[to];
    return w;
}

int32_t SocietyWorld::region_of(int cell) const {
    return cell >= 0 && static_cast<size_t>(cell) < region_.size() ? region_[cell] : -1;
}

const HexGrid &SocietyWorld::regions() const { return *regions_; }

bool SocietyWorld::shore_across(int cell) const {
    const int n = grid_->cell_count();
    if (cell < 0 || cell >= n) return false;
    if (shore_across_.size() != static_cast<size_t>(n)) shore_across_.assign(n, -1);
    int8_t &known = shore_across_[cell];
    if (known < 0) {
        const int32_t home = landmass(cell);
        known = 0;
        const int reach = static_cast<int>(std::ceil(culture::kNearShoreKm / (std::sqrt(4.0 * kPi / n) * radius_km_)));
        for (const int32_t c : rings(cell, reach))
            if (landmass(c) >= 0 && landmass(c) != home && distance_km(cell, c) <= culture::kNearShoreKm) {
                known = 1;
                break;
            }
    }
    return known == 1;
}

int32_t SocietyWorld::landmass(int cell) const {
    const int n = grid_->cell_count();
    if (landmass_.size() != static_cast<size_t>(n)) {
        // Flood the dry land (lakes included) once; labels in cell order.
        landmass_.assign(n, -1);
        int32_t next = 0;
        std::vector<int32_t> open;
        for (int c = 0; c < n; ++c) {
            if (landmass_[c] >= 0 || elevation_[c] <= sea_) continue;
            landmass_[c] = next;
            open.assign(1, c);
            while (!open.empty()) {
                const int a = open.back();
                open.pop_back();
                for (int e = grid_->neighbor_begin(a); e < grid_->neighbor_end(a); ++e) {
                    const int k = grid_->neighbor(e);
                    if (landmass_[k] < 0 && elevation_[k] > sea_) {
                        landmass_[k] = next;
                        open.push_back(k);
                    }
                }
            }
            ++next;
        }
    }
    return cell >= 0 && cell < n ? landmass_[cell] : -1;
}

double SocietyWorld::landmass_km2(int32_t id) const {
    if (id < 0 || !grid_) return 0.0;
    if (landmass_km2_.empty()) {
        landmass(0);  // the labels, if not yet worked out
        int32_t most = -1;
        for (const int32_t l : landmass_) most = std::max(most, l);
        landmass_km2_.assign(static_cast<size_t>(most + 1), 0.0);
        for (int c = 0; c < grid_->cell_count(); ++c)
            if (landmass_[c] >= 0) landmass_km2_[static_cast<size_t>(landmass_[c])] += grid_->area(c) * radius_km_ * radius_km_;
    }
    return static_cast<size_t>(id) < landmass_km2_.size() ? landmass_km2_[static_cast<size_t>(id)] : 0.0;
}

const std::vector<float> &SocietyWorld::forest_cover() const {
    if (!grid_) return forest_cover_;
    const int n = grid_->cell_count();
    if (forest_cover_gen_ != generation_ || static_cast<int>(forest_cover_.size()) != n) {
        forest_cover_.assign(static_cast<size_t>(n), 0.0f);
        parallel_for(n, parallel_threads(), [&](int begin, int end) {
            for (int c = begin; c < end; ++c) {
                if (!drainage_.land[static_cast<size_t>(c)]) continue;
                const double f0 = economy::forest_index(rain_[static_cast<size_t>(c)], temp_[static_cast<size_t>(c)]);
                if (f0 > 1e-4) forest_cover_[static_cast<size_t>(c)] = static_cast<float>(f0);
            }
        }, 4096);
        forest_cover_gen_ = generation_;
    }
    return forest_cover_;
}

// Powers That Grow: great springs. Their water joins the drainage as extra
// flow carried down to the sea (route_extra), so a spring in dry country runs
// as a river; the yields are worked out again with it.
void SocietyWorld::set_springs(const std::vector<std::pair<int32_t, double>> &springs) {
    if (!grid_ || springs == springs_) return;
    // Their water is added to the drainage once: a longer list adds only the
    // new springs; any other change needs the world built again first.
    const bool grows = springs.size() > springs_.size() && std::equal(springs_.begin(), springs_.end(), springs.begin());
    SOCIETAS_CHECK(springs_.empty() || grows, "springs changed without building the world again");
    const size_t from = springs_.size();
    for (size_t k = from; k < springs.size(); ++k) {
        const auto &[cell, km3] = springs[k];
        springs_.emplace_back(cell, km3);  // kept as given, so the next list can be compared
        if (cell < 0 || cell >= grid_->cell_count() || !(km3 > 0.0)) continue;
        const FlowChange fc = route_extra(drainage_, {{cell, km3}});
        for (size_t i = 0; i < fc.cells.size(); ++i) drainage_.flow_km3[static_cast<size_t>(fc.cells[i])] += fc.km3[i];
    }
    generation_ = next_world_generation();
    const int n = grid_->cell_count();
    land_.reset(n);
    event_flow_->by_id.clear();
    travel_.reset(n);  // a river speeds the crossing
}

double SocietyWorld::spring_draw_with(int c, int extra) const {
    if (springs_.empty() && extra < 0) return 0.0;
    double draw = 0.0;
    auto one = [&](int at) {
        if (at < 0 || at >= grid_->cell_count()) return;
        const double km = distance_km(c, at);
        if (km >= powers::kSpringDrawKm) return;
        const double q = 1.0 - km / powers::kSpringDrawKm;
        draw += powers::kSpringDraw * q * q;
    };
    for (const auto &sp : springs_) one(sp.first);
    if (extra >= 0) one(extra);
    return std::min(draw, 2.0 * powers::kSpringDraw);
}

double SocietyWorld::spring_draw(int c) const { return spring_draw_with(c, -1); }

void SocietyWorld::set_passes(const std::vector<std::pair<int32_t, float>> &factors) {
    if (!grid_ || factors == pass_list_) return;
    const size_t n = static_cast<size_t>(grid_->cell_count());
    std::vector<float> now(n, 1.0f);
    for (const auto &[cell, f] : factors)
        if (cell >= 0 && static_cast<size_t>(cell) < n && f > 0.0f) now[static_cast<size_t>(cell)] = f;
    if (pass_.size() != n) pass_.assign(n, 1.0f);
    bool changed = false;
    for (size_t c = 0; c < n; ++c)
        if (now[c] != pass_[c]) {
            travel_.forget(c);
            changed = true;
        }
    pass_ = factors.empty() ? std::vector<float>{} : std::move(now);
    pass_list_ = factors;
    if (changed) ++pass_serial_;
}

void SocietyWorld::set_shunned(const std::vector<std::pair<int32_t, float>> &factors) {
    if (!grid_ || factors == shun_list_) return;
    const size_t n = static_cast<size_t>(grid_->cell_count());
    // Only the cells named before or now can differ.
    for (const auto &list : {shun_list_, factors})
        for (const auto &[cell, f] : list)
            if (cell >= 0 && static_cast<size_t>(cell) < n) travel_.forget(static_cast<size_t>(cell));
    shun_.clear();
    if (!factors.empty()) {
        shun_.assign(n, 1.0f);
        for (const auto &[cell, f] : factors)
            if (cell >= 0 && static_cast<size_t>(cell) < n && f > 0.0f) shun_[static_cast<size_t>(cell)] = f;
    }
    shun_list_ = factors;
    ++pass_serial_;
}

double SocietyWorld::sail_days(int c) const {
    return shun_.empty() ? economy::kSailDays : economy::kSailDays * shun_[static_cast<size_t>(c)];
}

const wonders::Lands &SocietyWorld::wonder_lands() {
    if (!wonder_lands_ || wonder_lands_->generation() != generation_) wonder_lands_ = std::make_shared<const wonders::Lands>(*this);
    return *wonder_lands_;
}

const legends::Habitats &SocietyWorld::habitats() {
    if (!habitats_ || habitats_->generation() != generation_) habitats_ = std::make_shared<const legends::Habitats>(*this);
    return *habitats_;
}

// Planetwide: out from a port over the open sea, as trade_search() sails it,
// to every shore within `max_days`.
std::vector<SocietyWorld::Landfall> SocietyWorld::sea_reach(int from, double max_days) {
    SearchScratch &sc = scratch();
    std::vector<Landfall> out;
    for (const int32_t c : sc.reached) {
        sc.dist[c] = std::numeric_limits<double>::infinity();
        sc.owner[c] = -1;
        sc.from[c] = -1;
    }
    sc.reached.clear();
    if (from < 0 || from >= grid_->cell_count()) return out;
    using Item = std::pair<double, int32_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    sc.reached.push_back(from);
    sc.dist[from] = 0.0;
    sc.owner[from] = 0;
    open.emplace(0.0, from);
    while (!open.empty()) {
        const auto [d, c] = open.top();
        open.pop();
        if (d > sc.dist[c]) continue;
        for (int e = grid_->neighbor_begin(c); e < grid_->neighbor_end(c); ++e) {
            const int k = grid_->neighbor(e);
            const bool sea = elevation_[k] <= sea_;
            if (!sea && c == from) continue;  // the port's own coast is not a landfall
            const double step = (sea ? 1.0 : 0.5) * grid_->neighbor_distance(e) * radius_km_ / voyages::kSailKmPerDay *
                                (sea && !shun_.empty() ? static_cast<double>(shun_[static_cast<size_t>(k)]) : 1.0);
            const double nd = d + step;
            if (!(nd <= max_days) || nd >= sc.dist[k]) continue;
            if (sc.owner[k] < 0) sc.reached.push_back(k);
            sc.dist[k] = nd;
            sc.owner[k] = 0;
            sc.from[k] = c;
            if (sea) open.emplace(nd, k);  // ashore: the voyage ends here
        }
    }
    for (const int32_t c : sc.reached)
        if (c != from && elevation_[c] > sea_ && !drainage_.lake[c]) out.push_back({c, sc.from[c], sc.dist[c]});
    return out;
}

std::vector<int32_t> SocietyWorld::path_back(int cell) const {
    SearchScratch &sc = scratch();
    std::vector<int32_t> out;
    int guard = 0;
    for (int c = cell; c >= 0 && guard++ < 100000; c = sc.from[c]) out.push_back(c);
    return out;
}

// --- Running the society ------------------------------------------------------------------

namespace detail {

// Sprint 11: short of timber, granaries are smaller.
double store_cap(const Group &g) {
    // Before the first village: a band's or camp's capacity is what it carries and caches
    // (survival_capacity); knowledge travels: granaries add room (granary_room is 1 for them).
    const double timber = g.survival.mobile() ? 1.0 : timber_store_factor(g);
    return g.population * survival_capacity(g) * timber * granary_room(g) * larder_room(g);
}

// What a group's people can raise in a normal year: their labour or their
// land, whichever is less (sprint 11: less the hands given to their specialty).
double plot_food(SocietyWorld &world, const Group &g) {
    // (In an experimental world the gardeners' hands are divided, not the ground: sim/dawn.h.)
    double land = plot_land(world, g, g.cell);
    for (int cell : g.extent) land += plot_land(world, g, cell);
    const double hands = people::kFarmLabour * culture_labour(g) * farm_saving(g) * g.population * hands_free(g);
    if (g.life->on) return g.plots.efficiency() * std::min(land, g.plots.share * hands);
    return g.plots.share * g.plots.efficiency() * std::min(land, hands);
}

double food_labour(const Group &g) {
    return g.plots.share > 0 ? g.plots.mix(way_labour(g.plots.alternative), people::kFarmLabour) : way_labour(g.way);
}

double normal_food(SocietyWorld &world, const Group &g) {
    if (g.plots.share > 0 && g.life->on)
        return plot_food(world, g) + std::min(dawn_wild(world, g), (1 - g.plots.share) * way_labour(g.plots.alternative) * g.population * hands_free(g));
    if (g.plots.share > 0) {
        double land = plot_land(world, g, g.cell);
        for (int cell : g.extent) land += plot_land(world, g, cell);
        return plot_food(world, g) + std::min(culture_land(world, g) - g.plots.share * land,
            (1 - g.plots.share) * way_labour(g.plots.alternative) * g.population * hands_free(g));
    }
    // Knowledge travels: practices change the land they can work and what a
    // worker grows; hands at war don't work it.
    const double saved = g.way == Way::Farming ? farm_saving(g) : 1.0;
    return std::min(way_labour(g.way) * culture_labour(g) * saved * g.population * hands_free(g), culture_land(world, g));
}

// What the land has actually been yielding when sustained wet years keep
// harvests above ordinary capacity and granaries full: lets families grow into
// a sustained weather surplus without disturbing hands-off natural histories
// or inventing a separate dependency meter.
double realized_land(const Society &s, SocietyWorld &world, const Group &g) {
    const double land = culture_land(world, g);
    if (s.weather_traces.empty() || g.way != Way::Farming || g.last_harvest <= land ||
        g.fed_at_harvest < 0.85 || g.well_seasons < people::kSeasons)
        return land;
    double local_months = 0.0;
    for (const WeatherTrace &t : s.weather_traces)
        for (const auto &c : t.changes)
            if (c.group == g.id) local_months += c.local;
    if (local_months < std::max(1.0, 0.25 * g.population)) return land;
    return std::min(g.last_harvest, 1.45 * land);
}

// The share of their land a group works: past about 0.85 it is crowded.
double crowding(SocietyWorld &world, const Group &g) {
    const double k = culture_land(world, g);
    if (k <= 0.0) return 9.0;
    return food_labour(g) * culture_labour(g) * g.population / k;
}

double crowding(const Society &s, SocietyWorld &world, const Group &g) {
    const double k = realized_land(s, world, g);
    if (k <= 0.0) return 9.0;
    return food_labour(g) * culture_labour(g) * g.population / k;
}

bool stay_and_grow(SocietyWorld &world, const Group &g, double now) {
    // Established markets (and middleman villages on active trade roads) can sustain a denser
    // population when trade reliably covers part of what their fields would otherwise supply.
    if (g.well_seasons < people::kSeasons || (g.econ.food_in <= 0.0 && g.econ.transit <= 0.0)) return false;
    if (g.econ.transit <= 0.0 && settlement_level(g, world.land(g.cell), now) < SettlementLevel::Town) return false;
    const double local = culture_land(world, g);
    const double trade_room = g.econ.food_in + g.econ.transit;
    return local + trade_room > people::kPrudentSurplus * g.population &&
           way_labour(g.way) * culture_labour(g) * g.population < local + trade_room;
}

constexpr double kForageSeason[people::kSeasons] = {0.275, 0.275, 0.275, 0.175};

// Seasons after this one until the next harvest arrives (farming).
int seasons_to_harvest(int sy) { return sy < people::kHarvestSeason ? people::kHarvestSeason - sy : 4 - (sy - people::kHarvestSeason); }

// The weather a coming season will bring, as far as anyone can tell: normal
// natural weather, and the player's events already called.
SeasonWeather expected_weather(SocietyWorld &world, int cell, double from, double to,
                               const std::vector<WeatherEvent> &events, const SeasonWeather *trend = nullptr) {
    return world.season_weather(cell, 0, 0, from, to, events, true, trend);
}

// What the rest of a growing year will likely bring, from what it has
// brought so far: a dry (or wet, or cold) spell mostly carries on.
constexpr double kPersistence = 0.6;
SeasonWeather year_trend(const Group &g) {
    SeasonWeather t;
    if (g.year_seasons <= 0) return t;
    const double n = g.year_seasons;
    t.rain_natural = 1.0 + kPersistence * (g.year_rain_natural / n - 1.0);
    t.river_natural = 1.0 + kPersistence * (g.year_river_natural / n - 1.0);
    t.warm_natural_c = kPersistence * g.year_warm_natural / n;
    return t;
}

// The outlook for a group, as of the start of the season in progress: food
// for the year ahead and the coming harvest.
void update_outlook_with(const Society &s, SocietyWorld &world, const std::vector<WeatherEvent> &events, Group &g) {
    const int sy = s.season_of_year();       // the season in progress
    const double start = s.season_start_years;
    const double L = s.season_years;
    const double n = std::max(g.population, 1.0);
    LandYield y = worked_land(world.land(g.cell), g);
    if (g.life->on) dawn::narrow(y, g, g.life->season);
    const double herd = living::herd_factor(world, g, g.cell);  // Living Resources
    if (g.way == Way::Farming) {
        // The growing seasons still ahead before the harvest, this one included;
        // in the lean season, next year's.
        const bool lean = sy > people::kHarvestSeason;
        const int first = lean ? 0 : sy;
        const double first_start = lean ? start + L : start;
        double expected = 0.0, dry = 0.0, flood = 0.0, cold = 0.0;
        const double cap = normal_food(world, g);
        const SeasonWeather trend = year_trend(g);
        for (int k = first; k <= people::kHarvestSeason; ++k) {
            const double from = first_start + (k - first) * L, to = from + L;
            const SeasonWeather w = expected_weather(world, g.cell, from, to, events, lean ? nullptr : &trend);
            SeasonFood f = season_food(y, g.way, w);
            culture_shield(g, f);
            expected += cap / 3.0 * f.total * (1.0 - blight_loss(s, g, s.season + (lean ? k + people::kSeasons - sy : k - sy)));
            dry += f.dry / 3.0;
            flood += f.flood / 3.0;
            cold += f.cold / 3.0;
        }
        const double grown = lean ? 0.0 : g.grown;
        const double harvest = grown + expected;
        g.harvest_outlook = cap > 0.0 ? harvest / cap : 1.0;
        g.outlook_dry = (lean ? 0.0 : g.year_dry) + dry;
        g.outlook_flood = (lean ? 0.0 : g.year_flood) + flood;
        g.outlook_cold = (lean ? 0.0 : g.year_cold) + cold;
        // Seasons of eating before the harvest comes in.
        const int eating = lean ? 4 : people::kHarvestSeason - sy + 1;
        // Newly farming, they still gather until their first crop is in.
        double gathering = 0.0;
        if (g.first_crop) {
            for (int i = 0; i < eating; ++i) {
                const double from = start + i * L;
                gathering += survival_gather(g, y, expected_weather(world, g.cell, from, from + L, events), (sy + i) % 4, nullptr, herd);
            }
        }
        const double before = g.stores + gathering;
        g.food_year = (before - n * 0.25 * eating + harvest) / n;
        // Hunger before the harvest counts against the year too.
        if (before < n * 0.25 * eating) g.food_year = std::min(g.food_year, before / (n * 0.25 * eating));
        // This season's ration, as they will eat it: stores spread until the
        // harvest (new farmers still gathering live season to season).
        const SeasonWeather next = expected_weather(world, g.cell, start, start + L, events);
        const double wild_now = g.first_crop ? survival_gather(g, y, next, sy, nullptr, herd) : 0.0;
        const double horizon = g.first_crop ? 1.15 : (sy == people::kHarvestSeason ? 1 : seasons_to_harvest(sy) + 1);
        g.ration_ahead = std::clamp((g.stores + wild_now) / (n * 0.25 * horizon * survival_need(g, y, next, sy)), 0.0, 1.0);
    } else {
        // Foragers gather all year: the next four seasons, this one somewhat
        // like the last.
        const double cap = normal_food(world, g);
        double gathered = 0.0, now = 0.0, need = 1.0;
        for (int i = 0; i < 4; ++i) {
            const double from = start + i * L, to = from + L;
            const SeasonWeather w = expected_weather(world, g.cell, from, to, events);
            const double amount = survival_gather(g, y, w, (sy + i) % 4, nullptr, herd);
            gathered += amount;
            if (i == 0) {
                now = amount;
                need = survival_need(g, y, w, sy);
            }
        }
        // This season's ration: what they gather now and hold, over two seasons' need.
        g.ration_ahead = std::clamp((g.stores + now) / (n * 0.25 * need * 1.15), 0.0, 1.0);
        g.harvest_outlook = cap > 0.0 ? gathered / cap : 1.0;
        g.outlook_dry = g.last_food.dry;
        g.outlook_flood = g.last_food.flood;
        g.outlook_cold = g.last_food.cold;
        g.food_year = (g.stores + gathered) / n;
    }
    g.ration_ahead = std::min(1.0, g.ration_ahead / s.flame.need_for(g.id));
    g.outlook_crowd = std::max(0.0, 1.0 - normal_food(world, g) / n);
}

void update_outlook(Ctx &x, Group &g) { update_outlook_with(x.s, x.world, x.s.events, g); }

void refresh_outlooks(Ctx &x) {
    const int ng = static_cast<int>(x.s.groups.size());
    if (ng >= 64) {
        parallel_for(ng, parallel_threads(), [&](int begin, int end) {
            for (int i = begin; i < end; ++i) {
                Group &g = x.s.groups[static_cast<size_t>(i)];
                if (!g.merged) update_outlook_with(x.s, x.world, x.s.events, g);
            }
        }, 32);
    } else {
        for (Group &g : x.s.groups)
            if (!g.merged) update_outlook_with(x.s, x.world, x.s.events, g);  // an aggregate's villages look ahead to no weather
    }
    Society &s = x.s;
    if (s.gauge_cell < 0 && x.world.ready()) {
        const int home = x.world.grid().cell_at(x.world.home());
        double nearest = s.known_km;
        for (int c : x.world.drainage().order) {
            if (!x.world.drainage().river(c)) continue;
            const double distance = x.world.distance_km(home, c);
            if (distance <= nearest) {
                nearest = distance;
                s.gauge_cell = c;
                s.gauge_first_season = s.season + 1;
            }
        }
    }
    const bool was_active = s.gauge_active;
    s.gauge_active = s.gauge_cell >= 0 && x.world.drainage().river(s.gauge_cell);
    if (!s.gauge_active || !was_active) s.gauge_last_flow = 1.0;
    if (s.gauge_active && !was_active) s.gauge_first_season = s.season + 1;
    if (s.gauge_active) {
        s.gauge_expected_flow = expected_weather(x.world, s.gauge_cell, s.season_start_years,
                                                s.season_end_years(), s.events).river;
    } else {
        s.gauge_expected_flow = 1.0;
    }
}

// `notify` and `notify_event` live in news.cpp (News That Scales).

// Mana in words: whole numbers as before, one decimal when a hard start's scale gives one.
std::string mana_text(double mana) {
    if (std::fabs(mana - std::round(mana)) < 0.05) return thousands(mana);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f", mana);
    return buf;
}

// The mark a hard start leaves on what history pays (empty at an ordinary start).
std::string scale_note(const Society &s) {
    if (s.mana_scale <= 1.005) return "";
    return " Your hard start raises it to " + thousands(std::round(s.mana_scale * 100.0) / 100.0) + " times the usual.";
}

void award(Ctx &x, uint32_t bit, const std::string &why, const Vec3 *place) {
    Society &s = x.s;
    if (s.earned & bit) return;
    for (const ManaTrigger &t : mana_triggers()) {
        if (t.bit != bit) continue;
        s.earned |= bit;
        const double got = std::round(t.mana * s.mana_scale * 10.0) / 10.0;
        s.mana += got;
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Mana;
        e.title = "Mana +" + mana_text(got) + ": " + t.title;
        e.text = why;
        e.cause = "History gives you mana: moments the people will remember and retell." + scale_note(s);
        if (place) {
            e.has_place = true;
            e.place = *place;
        }
        s.add(e);
        news::Event ev;
        ev.kind = kInterruptMana;
        ev.text = e.title;
        ev.has_place = place != nullptr;
        ev.place = place ? *place : Vec3{};
        ev.people = s.population();
        ev.first = news::FirstScope::World;
        notify_event(x, std::move(ev));
        return;
    }
}

void award_again(Ctx &x, double mana, const std::string &title, const std::string &why) {
    Society &s = x.s;
    mana = std::round(mana * s.mana_scale * 10.0) / 10.0;
    s.mana += mana;
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Mana;
    e.title = "Mana +" + mana_text(mana) + ": " + title;
    e.text = why;
    s.add(e);
    news::Event ev;
    ev.kind = kInterruptMana;
    ev.text = e.title;
    ev.people = s.population() * 0.1;
    notify_event(x, std::move(ev));
}

// A hard start's first generation, told when it is over: how it went, set on
// the mark the commit left. A founding story follows only if they came through
// a lean time (hunger in the first generation, and their numbers held).
void start_report(Ctx &x) {
    Society &s = x.s;
    if (s.start_reported || s.start_record < 0 || x.now < start::kGenerationYears) return;
    s.start_reported = true;
    const double pop = s.population();
    const bool hungry = s.last_hunger_years > 0.5 || s.hard_times_survived > 0;
    const bool through = pop >= 0.9 * s.start_people;
    RecordEntry *mark = s.entry(s.start_record);
    if (!mark) return;
    std::string how;
    if (!through)
        how = "The first generation did not hold: " + people_words(pop) + " now, from " + people_words(s.start_people) + ".";
    else if (hungry)
        how = "The first generation was lean (hunger as late as year " + thousands(year_number(x, s.last_hunger_years)) + ") and they came through: " +
              people_words(pop) + " now, from " + people_words(s.start_people) + ".";
    else
        how = "The first generation ate every season: " + people_words(pop) + " now, from " + people_words(s.start_people) +
              ". The place asked less of them than it seemed.";
    mark->effect = how;
    mark->open = false;
    mark->updated_years = x.now;
    if (through && hungry) founding_story(x);
}

std::string who(const Species &sp) { return sp.name.empty() ? std::string("the people") : "the " + sp.name; }

std::string who(const Ctx &x, int32_t people) { return people_label(x.s, x.species, people); }

int count_kind(const Society &s, RecordKind kind) {
    return static_cast<int>(std::count_if(s.record.begin(), s.record.end(), [&](const RecordEntry &e) { return e.kind == kind; }));
}

double look_again(uint64_t seed, const Group &g, double now, double since, uint64_t salt) {
    const uint64_t when = static_cast<uint64_t>(std::llround(now * 4.0));
    const double wait = std::clamp(0.25 * (now - since), people::kLookAgainYears, people::kLookAgainMaxYears);
    return now + wait + unit(key_of(seed, 0x100CA6A1ull ^ salt, static_cast<uint64_t>(g.id), when));
}

// Once they know how to sow (and to keep animals), each group lives by what
// its land gives most: fields, herds on the grass, or gathering.
Way way_for(const Society &s, const LandYield &y) {
    if (!s.cultivation) return Way::Foraging;
    if (y.farm() > 1.2 * y.forage && y.farm() >= y.herding()) return Way::Farming;
    if (y.herding() > 1.2 * y.forage) return Way::Herding;
    return Way::Foraging;
}

// The best free land within reach for a way of life, scored by what it
// feeds; -1 if none feeds at least `min_people`.
int best_land(Ctx &x, const Group &from, const TakenLand &taken, int reach, double min_people, bool now_weather,
              uint64_t salt) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    int best = -1, plain_best = -1;
    double best_score = 0.0, plain_score = 0.0;
    x.story_chosen = x.story_shunned = -1;
    const std::vector<int32_t> cells = world.rings(from.cell, reach);
    // Overland founders consider connected ground before scoring its yield.
    const bool clustered = !now_weather && settlement_level(from, world.land(from.cell), x.now) >= SettlementLevel::Town;
    if (clustered) world.trade_search({from.cell}, {0}, (reach + 1) * 3.0);
    for (size_t i = 1; i < cells.size(); ++i) {
        const int c = cells[i];
        if (clustered && world.searched_owner(c) < 0) continue;
        const LandYield &y = world.land(c);
        if (!y.land || !y.settle) continue;
        // Living Resources: the land as the crops and herds they hold, or find wild there, would make it
        // (never more than the land's own best, so land short of that is passed over first).
        if (std::max({y.forage, y.farm(), y.herding()}) < min_people) continue;
        if (!open_to_settlers(world, taken, c)) continue;
        Way w = Way::Foraging;
        double k = living::settle_value(s, world, from, c, &w);
        if (k < min_people) continue;
        if (now_weather) {
            const SeasonWeather sw = world.season_weather(c, s.year_index(), s.season, s.season_start_years,
                                                          s.season_end_years(), s.events);
            k *= season_food(y, w, sw).total;
        }
        const double jitter = 0.9 + 0.2 * unit(key_of(world.seed(), salt, static_cast<uint64_t>(from.id), c));
        // Their stories draw them to blessed places and keep them from cursed ones (sprint 7).
        const double distance = world.distance_km(from.cell, c);
        const double travel = clustered ? 1.0 / (1.0 + 0.16 * world.searched_cost(c))
                                        : 1.0 - 0.04 * distance / 28.0;
        const double plain = k * travel * founding_draw(world, taken, c) * wildlife::draw(s.wildlife, c) * jitter;
        const double score = plain * story_pull(s, world, from.people, c);
        if (score > best_score) {
            best_score = score;
            best = c;
        }
        if (plain > plain_score) {
            plain_score = plain;
            plain_best = c;
        }
    }
    if (plain_best >= 0 && best >= 0 && plain_best != best) {
        if (story_pull(s, world, from.people, best) > 1.0) x.story_chosen = best;
        if (story_pull(s, world, from.people, plain_best) < 1.0) x.story_shunned = plain_best;
    }
    return best;
}

// A new group from part of an old one; both keep at least the smallest group.
bool can_found(const Group &from, double share) {
    return from.population * share >= people::kMinGroup && from.population * (1.0 - share) >= people::kMinGroup;
}

// Simulation Pace, path 3: a village founded inside an aggregate region has
// no seasons of weather and shelter to settle through, so it starts out as
// its parent lives: the same home, way of life, crop and herd, ready to sow.
// (In a region in full it starts as a band, as every new group does.)
void settle_in_aggregate(const Society &s, SocietyWorld &world, const Group &from, Group &n) {
    const int32_t r = world.region_of(n.cell);
    if (!s.aggregates.any || r < 0 || static_cast<size_t>(r) >= s.aggregates.merged.size() ||
        !s.aggregates.merged[static_cast<size_t>(r)])
        return;
    n.merged = true;
    n.survival.home = from.survival.home;
    n.survival.fire = from.survival.fire;
    n.survival.insulated = from.survival.insulated;
    n.survival.preserve = from.survival.preserve;
    n.survival.wintered = true;
    Way chosen = from.way;
    living::settle_value(s, world, from, n.cell, &chosen);
    n.way = chosen;
    n.first_crop = chosen == Way::Farming;
    n.crop = from.crop;
    n.herd = from.herd;
    // Pay the camp/village building reserve and pioneer-settling delay that watched bands go through.
    if (n.survival.home == Home::Village) {
        econ_take(n, n.stores * 0.25, false);
        n.last_split_years = n.founded_years + 10.0;
    }
}

Group &found_group(Ctx &x, Group &from, int cell, double share, double now) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    Group g;
    g.id = s.next_group++;
    g.cell = cell;
    g.parent = from.id;
    g.people = from.people;
    g.apart_since = from.apart_since;
    g.way = way_for(s, world.land(cell));
    g.survival.home = Home::Band;
    g.way = Way::Foraging;  // newcomers put up shelter and rely on what is available this season
    g.first_crop = g.way == Way::Farming;
    g.population = from.population * share;
    econ_follow(from);
    econ_split(from, g, share);  // sprint 11: its share of the goods
    g.stores = from.stores * share;
    from.population -= g.population;
    from.stores -= g.stores;
    g.founded_years = now;
    g.last_split_years = now;
    g.place = world.place_of(cell);
    g.name = choose_place_name(s, world, g, &from);  // Towns and Cities: named by the people who found it
    s.names.keep(g.name);
    g.toward = market_next_door(s, world.grid(), cell);
    g.peak = g.population;
    g.well_seasons = from.well_seasons;
    g.ate_recent = from.ate_recent;
    g.problem = from.problem;
    g.hungry_seasons = from.hungry_seasons;
    carry_culture(from, g);   // knowledge travels: habits go with them, works stay behind
    carry_annals(s, world, from, g, now);
    g.tamed = from.tamed;     // Living Resources: seed and animals go with them
    g.ills = from.ills;       // and the herd sicknesses they have come through
    g.among = from.among;     // their years among keepers
    g.civics.immune = from.civics.immune;  // and the fevers they have had
    g.civics.struck = from.civics.struck;
    g.ill_ago = from.ill_ago; // and how long since each sickness went round
    g.adapt = from.adapt;     // and their kinds as bred for their land
    dawn_arrived(x, g, &from);
    build_above_flood(x, g);  // sprint 8: where their people remember a flood, above the flood line from the start
    if (s.flame.active() && s.flame.index(from.id) >= 0)
        s.flame.include(g, from.id, s.flame.elapsed + 1);
    s.challenges.note_new_home(from.id, g.id);
    s.groups.push_back(g);
    return s.groups.back();
}

void firsts_for(Ctx &x, const Group &g) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const LandYield &y = world.land(g.cell);
    const Vec3 at = world.grid().center(g.cell);
    if (y.river && g.way == Way::Farming && !(s.earned & kEarnedRiver)) {
        award(x, kEarnedRiver,
              sentence(who(x.species)) + " farm beside a river at " + town_in(g) +
                  ": its floods water their fields whatever the rain does, and sometimes drown them.",
              &at);
    }
    if (world.distance_km(world.home(), at) > eon::kHomelandRadiusKm && !(s.earned & kEarnedBeyond)) {
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Settled;
        e.title = "Beyond the homeland";
        e.text = "A group reaches " + town_in(g) + ", farther than " + who(x.species) + " have ever lived.";
        e.has_place = true;
        e.place = at;
        s.add(e);
        news::Event ev;
        ev.kind = kInterruptSettled;
        ev.text = e.title;
        ev.has_place = true;
        ev.place = at;
        ev.first = news::FirstScope::World;
        notify_event(x, std::move(ev));
        award(x, kEarnedBeyond, "The known land grows: new land, new weather, new troubles.", &at);
    }
}

void lose_people(Society &s, Group &g, double dead, double left) {
    if (g.life->on) s.dawn.counts.dead += dead;
    if (g.problem < 0) return;
    for (Problem &p : s.problems)
        if (p.id == g.problem) {
            p.deaths += dead;
            p.left += left;
        }
}

// --- Problems ---

}  // namespace detail

ProblemStage group_trouble_stage(const Group &g) {
    // While a failing crop still grows, the outlook may be too hopeful: warn
    // with a margin that shrinks as the harvest nears, so the player hears in
    // time to answer it.
    const int ahead = g.way == Way::Farming && g.year_seasons > 0 ? people::kHarvestSeason + 1 - g.year_seasons : 0;
    const double margin = ahead > 0 && g.harvest_outlook < 0.85 ? society::kWarningMargin * ahead : 0.0;
    if (g.hunger > society::kCrisisHunger)
        return ProblemStage::Crisis;
    if (g.food_year < society::kWarningFoodYear + margin || g.ration_ahead < society::kWarningRation)
        return ProblemStage::Warning;
    if (g.food_year < society::kSignsFoodYear || g.ration_ahead < society::kSignsRation)
        return ProblemStage::Signs;
    return ProblemStage::Over;  // no current food trouble
}

namespace detail {

struct Issue {
    bool any = false;
    ProblemStage stage = ProblemStage::Signs;
    ProblemKind kind = ProblemKind::Drought;
};

Issue issue_of(SocietyWorld &world, const Society &s, const Group &g) {
    Issue is;
    is.stage = group_trouble_stage(g);
    if (is.stage == ProblemStage::Over) return {};
    is.any = true;
    // The cause: the weather's biggest bite this year, or a people its land
    // can't feed. Before the new year's crops show anything, and once hunger
    // has begun, it is the last harvest's.
    const bool after_harvest = g.way == Way::Farming && (g.hunger > society::kCrisisHunger || g.year_seasons == 0);
    const double dry = after_harvest ? g.harvest_dry : g.outlook_dry;
    const double flood = after_harvest ? g.harvest_flood : g.outlook_flood;
    const double cold = after_harvest ? g.harvest_cold : g.outlook_cold;
    const double biggest = std::max({dry, flood, cold});
    const bool crowded = normal_food(world, g) < 1.05 * g.population;
    const Problem *open = s.problem(g.problem);
    if (biggest >= 0.08) {
        is.kind = dry >= flood && dry >= cold ? ProblemKind::Drought
                  : flood >= cold             ? ProblemKind::Flood
                                              : ProblemKind::Cold;
    } else if (crowded) {
        is.kind = ProblemKind::Crowding;
    } else if (open && open->stage != ProblemStage::Over) {
        // Thin stores after hard times: the same trouble, still being paid for.
        is.kind = open->kind;
    } else {
        // Thin stores alone, the land and the weather fine: a sign, not a warning.
        is.kind = ProblemKind::Drought;
        is.stage = std::min(is.stage, ProblemStage::Signs);
    }
    return is;
}

std::string problem_title(ProblemKind k, const std::string &place) {
    switch (k) {
        case ProblemKind::Drought: return "A dry year at " + place;
        case ProblemKind::Flood: return "The river floods at " + place;
        case ProblemKind::Cold: return "A cold year at " + place;
        case ProblemKind::Crowding: return "Too many for their land at " + place;
    }
    return place;
}

// The upstream reach of a river cell: follow the biggest tributary up for about `km`.
Vec3 upstream_of(SocietyWorld &world, int cell, double km) {
    const Drainage &d = world.drainage();
    int at = cell;
    double gone = 0.0;
    while (gone < km) {
        int best = -1;
        for (int k = d.donor_offsets[at]; k < d.donor_offsets[at + 1]; ++k) {
            const int c = d.donors[k];
            if (best < 0 || d.flow_km3[c] > d.flow_km3[best]) best = c;
        }
        if (best < 0) break;
        gone += world.distance_km(at, best);
        at = best;
    }
    return world.grid().center(at);
}

void describe(Ctx &x, Problem &p) {
    SocietyWorld &world = x.world;
    double rain = 0.0, river = 0.0, warm = 0.0, w = 0.0, river_w = 0.0;
    int lead = -1;
    // The growing year so far, or the last harvest's year before the next one starts.
    for (const int32_t id : p.groups)
        if (const Group *found = x.s.group(id)) {
            const Group &g = *found;
            const double g_rain = g.way != Way::Farming ? g.season_rain
                                  : g.year_seasons > 0  ? g.year_rain / g.year_seasons
                                                        : g.harvest_rain;
            const double g_river = g.way != Way::Farming ? g.season_river
                                   : g.year_seasons > 0  ? g.year_river / g.year_seasons
                                                         : g.harvest_river;
            rain += g_rain * g.population;
            warm += g.season_warm_c * g.population;
            w += g.population;
            if (world.land(g.cell).river) {
                river += g_river * g.population;
                river_w += g.population;
            }
            if (lead < 0 || g.population > x.s.group(lead)->population) lead = g.id;
        }
    if (w <= 0.0) return;
    rain /= w;
    warm /= w;
    const Group *g = x.s.group(lead);
    switch (p.kind) {
        case ProblemKind::Drought:
            if (river_w > 0.0 && river / river_w < 0.85 && river / river_w < rain) {
                p.cause = "The river is running low, at " + pct(river / river_w) +
                          " of its usual flow: the rains have failed upstream, and the floodplain fields are drying.";
                p.advice = "Rain over the river's upper reaches before the harvest would raise it; rain over their own fields helps only the fields the rain waters. After the harvest, rain only helps next year.";
                p.target = g ? upstream_of(world, g->cell, 250.0) : p.center;
            } else {
                p.cause = rain < 0.95 ? "The rains have failed: the land there has had " + pct(rain) +
                                            " of its usual rain this year, and the grain is withering."
                                      : "A dry spell cut their last harvest short, and their stores are running down.";
                p.advice = "Rain over their fields before the harvest would save most of the crop. Called later, it saves less; after the harvest, rain only helps next year.";
                p.target = g ? world.grid().center(g->cell) : p.center;
            }
            break;
        case ProblemKind::Flood:
            if (river_w > 0.0 && river / river_w > 1.4) {
                p.cause = "The river is running high, at " + pct(river / river_w) +
                          " of its usual flow, and the fields on its floodplain are under water.";
                p.advice = "Clear skies over the river's upper reaches would bring it down. Rain anywhere upstream would make it worse.";
                p.target = g ? upstream_of(world, g->cell, 250.0) : p.center;
            } else if (rain > 1.05) {
                p.cause = "A wet year: the land has had " + pct(rain) +
                          " of its usual rain, and the fields are waterlogged.";
                p.advice = "Clear skies over the fields would let them drain and dry.";
                p.target = g ? world.grid().center(g->cell) : p.center;
            } else {
                // The water has gone down since (the year's average, after the harvest): sprint 8, it read
                // "a wet year" at 70% of the usual rain.
                p.cause = "The water rose over their fields this year, and the crop drowned.";
                p.advice = "Clear skies over the river's upper reaches would bring a river down; over the fields, they let them drain and dry.";
                p.target = g ? world.grid().center(g->cell) : p.center;
            }
            break;
        case ProblemKind::Cold: {
            char buf[64];
            std::snprintf(buf, sizeof buf, "%.1f", std::fabs(std::min(0.0, warm)));
            p.cause = std::string("A cold year: the summer is ") + buf +
                      " C colder than usual, too short for the grain to ripen well.";
            p.advice = "Clear skies over the fields would let more sun through and warm the season a little, but they also hold back the rain.";
            p.target = g ? world.grid().center(g->cell) : p.center;
            break;
        }
        case ProblemKind::Crowding: {
            const FoodExposure exp = g ? food_exposure(x.s, world, *g, x.now) : FoodExposure{};
            if (g && exp.rain_supported) {
                p.cause = "Recent wet harvests fed more people than ordinary years will: ordinary fields and trade feed about " +
                          people_words(exp.ordinary_total) + " of their " + people_words(g->population) + ".";
                if (const Group *dw = exp.downwind_harmed >= 0 ? x.s.group(exp.downwind_harmed) : nullptr) {
                    p.cause += " Downwind, " + town(*dw) + " has already lost food from the drier air.";
                }
                p.advice = "Renewing rain buys another harvest at a cost downwind; turning the wind may spare that neighbour. Stopping lets stores, trade and departure adjust the valley.";
            } else {
                p.cause = "There are more people than their land can feed: the fields around them are all worked, and the stores no longer fill.";
                p.advice = "Rain over drier land around them grows more food for a while. In the end, some of them will leave for new land.";
            }
            p.target = g ? world.grid().center(g->cell) : p.center;
            break;
        }
    }
    // Sprint 12 (decision 3): the weather reaches only the known land, so the
    // place it could answer from is drawn back along the river until it is in reach.
    if (g && !knows_place(x.s, world, p.target)) {
        for (double km = 200.0; km > 0.0 && !knows_place(x.s, world, p.target); km -= 50.0)
            p.target = upstream_of(world, g->cell, km);
        if (!knows_place(x.s, world, p.target)) p.target = world.grid().center(g->cell);
    }
    if (g) p.place = town(*g);
    p.cause_record = -1;
    trace_river(x, p);  // sprint 7: a moved river's consequences
    if (p.cause_record < 0) trace_land(x, p);  // sprint 10: water the reshaped ground turned
}

void open_record(Ctx &x, Problem &p, bool hungry) {
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Problem;
    e.title = problem_title(p.kind, p.place);
    // A harvest just in, or one still growing.
    double got = 0.0, w = 0.0, ration = 1.0;
    bool in = true;
    for (const Group &g : x.s.groups) {
        if (g.problem != p.id) continue;
        ration = std::min(ration, g.ration_ahead);
        if (g.way == Way::Farming) {
            got += g.last_harvest_ratio * g.population;
            w += g.population;
            in = in && g.year_seasons == 0;
        }
    }
    const std::string crop = w <= 0.0 ? "the year's gathering looks like " + pct(p.harvest_outlook) + " of a normal one"
                             : in     ? "the harvest came in at " + pct(got / w) + " of a normal one"
                                      : "the coming harvest looks like " + pct(p.harvest_outlook) + " of a normal one";
    // Hunger comes season by season: say so when this season is the danger.
    const std::string season =
        ration < society::kWarningRation ? ", but this season's rations will be short, about " + pct(ration) : "";
    e.text = hungry ? "Hunger came with little warning: " + people_words(p.people) + " there have " +
                          months_words(p.food_year) + " for the year ahead."
                    : "Warning: " + crop + ", and " + people_words(p.people) + " there have " +
                          months_words(p.food_year) + " for the year ahead" + season + ".";
    e.cause = p.cause;
    e.next = p.advice;
    e.has_place = true;
    e.place = p.center;
    e.has_before = true;
    e.before_people = p.people;
    e.before_food_year = p.food_year;
    e.before_harvest = p.harvest_outlook;
    e.problem = p.id;
    e.open = true;
    e.cause_record = p.cause_record;
    p.record = x.s.add(e).id;
    // The act it traces back to hears of it.
    if (RecordEntry *act = x.s.entry(p.cause_record)) {
        tell(act->next, " " + counted(std::max(1.0, std::round(x.now - act->years)), "year") + " later: " +
                            problem_title(p.kind, p.place) + ".");
        act->updated_years = x.now;
    }
}

void update_problems(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const double now = x.now;
    std::vector<std::pair<int32_t, size_t>> prob_by_id;
    prob_by_id.reserve(s.problems.size() + 8);
    std::vector<size_t> open_probs, reopenable_probs;
    open_probs.reserve(64);
    reopenable_probs.reserve(64);
    for (size_t pi = 0; pi < s.problems.size(); ++pi) {
        const Problem &p = s.problems[pi];
        prob_by_id.emplace_back(p.id, pi);
        if (p.stage != ProblemStage::Over)
            open_probs.push_back(pi);
        else if (now - p.ended_years <= society::kReopenYears)
            reopenable_probs.push_back(pi);
    }
    std::sort(prob_by_id.begin(), prob_by_id.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    auto find_prob_idx = [&](int32_t pid) -> size_t {
        const auto it = std::lower_bound(prob_by_id.begin(), prob_by_id.end(), pid,
                                         [](const auto &e, int32_t id) { return e.first < id; });
        return (it != prob_by_id.end() && it->first == pid) ? it->second : SIZE_MAX;
    };
    bool open_unsorted = false;
    // Each group's issue, attached to an open problem of its kind nearby.
    std::vector<Issue> issues(s.groups.size());
    for (size_t i = 0; i < s.groups.size(); ++i) {
        Group &g = s.groups[i];
        issues[i] = issue_of(world, s, g);
        if (!issues[i].any) continue;
        const Vec3 at = world.grid().center(g.cell);
        size_t home_idx = SIZE_MAX;
        // Keep its problem while the kind holds; a crisis keeps it whatever the kind.
        if (g.problem >= 0) {
            if (const size_t pit = find_prob_idx(g.problem); pit != SIZE_MAX) {
                const Problem &p = s.problems[pit];
                if (p.stage != ProblemStage::Over &&
                    (p.kind == issues[i].kind || issues[i].stage == ProblemStage::Crisis)) {
                    home_idx = pit;
                }
            }
        }
        if (home_idx == SIZE_MAX) {
            double best = society::kProblemReachKm;
            for (const size_t pi : open_probs) {
                const Problem &p = s.problems[pi];
                if (p.stage == ProblemStage::Over || p.kind != issues[i].kind) continue;
                const double d = world.distance_km(p.center, at);
                if (d <= best) {
                    best = d;
                    home_idx = pi;
                }
            }
        }
        if (home_idx == SIZE_MAX) {
            // The same trouble back at the same place soon after: the old story goes on.
            double best = society::kProblemReachKm;
            for (const size_t pi : reopenable_probs) {
                const Problem &p = s.problems[pi];
                if (p.stage != ProblemStage::Over || p.kind != issues[i].kind ||
                    now - p.ended_years > society::kReopenYears)
                    continue;
                const double d = world.distance_km(p.center, at);
                if (d <= best) {
                    best = d;
                    home_idx = pi;
                }
            }
            if (home_idx != SIZE_MAX) {
                Problem &re = s.problems[home_idx];
                re.stage = re.record >= 0 ? ProblemStage::Warning : ProblemStage::Signs;
                re.ended_years = -1.0;
                re.quiet = 0;
                re.crisis_years = -1.0;  // hunger, if it comes, is counted again; the last time already was
                ++re.returns;
                open_probs.push_back(home_idx);
                open_unsorted = true;
                if (RecordEntry *e = s.entry(re.record)) {
                    e->open = true;
                    e->has_after = false;
                    tell(e->text,
                         " It came back " + std::string(re.returns == 1 ? "once" : "again") + " a few years later.");
                    e->updated_years = now;
                }
            }
        }
        if (home_idx == SIZE_MAX) {
            Problem p;
            p.id = s.next_problem++;
            p.kind = issues[i].kind;
            p.began_years = now;
            p.center = at;
            home_idx = s.problems.size();
            s.problems.push_back(p);
            prob_by_id.emplace_back(p.id, home_idx);
            open_probs.push_back(home_idx);
        }
        Problem &home = s.problems[home_idx];
        if (std::find(home.groups.begin(), home.groups.end(), g.id) == home.groups.end()) home.groups.push_back(g.id);
        g.problem = home.id;
    }
    if (open_unsorted) std::sort(open_probs.begin(), open_probs.end());

    // Sprint 8: stores kept dry above the flood line count toward the flood they belong to.
    for (Group &g : s.groups) {
        if (g.kept_dry <= 0.0) continue;
        Problem *flood = nullptr;
        if (g.problem >= 0) {
            if (const size_t pit = find_prob_idx(g.problem); pit != SIZE_MAX) {
                Problem &cand = s.problems[pit];
                if (cand.kind == ProblemKind::Flood && cand.stage != ProblemStage::Over) flood = &cand;
            }
        }
        if (flood) {
            flood->kept_dry += g.kept_dry;
        } else if (g.kept_dry >= 1.0 && g.flood_myth >= 0) {
            // Better stores and trade can avert a warning altogether. Add the
            // first such outcome to the original flood instead of raising a new alarm.
            for (const Myth &m : s.myths) {
                if (m.id != g.flood_myth) continue;
                RecordEntry *origin = s.entry(m.act_record);
                if (origin && !origin->open && origin->kind == RecordKind::Problem && origin->updated_years <= m.years) {
                    tell(origin->effect, " Granaries at " + town_in(g) + " have stood above the flood line since year " +
                         thousands(year_number(x, g.above_flood_years)) + ". When the river rose again in year " +
                         thousands(year_number(x, now)) + ", food for " + people_words(g.kept_dry) +
                         " for a year stayed dry.");
                    origin->updated_years = now;
                }
                break;
            }
        }
        g.kept_dry = 0.0;
    }
    // Pre-group s.groups by open problem slot in ascending order for O(1) membership lookups.
    std::vector<int32_t> open_slot(s.problems.size(), -1);
    for (size_t oi = 0; oi < open_probs.size(); ++oi) open_slot[open_probs[oi]] = static_cast<int32_t>(oi);
    std::vector<std::vector<size_t>> groups_by_open(open_probs.size());
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const int32_t pid = s.groups[i].problem;
        if (pid < 0) continue;
        const size_t pit = find_prob_idx(pid);
        if (pit != SIZE_MAX && open_slot[pit] >= 0) groups_by_open[static_cast<size_t>(open_slot[pit])].push_back(i);
    }
    // Each open problem: its groups now, its stage, its story. Only a
    // problem that puts enough people at risk warns; smaller ones show on the
    // land alone.
    const double total = s.population();
    const double significant = std::max(society::kWarnPeople, society::kWarnShare * total);
    for (size_t oi = 0; oi < open_probs.size(); ++oi) {
        const size_t pi = open_probs[oi];
        Problem &p = s.problems[pi];
        if (p.stage == ProblemStage::Over) continue;
        std::vector<int32_t> alive;
        ProblemStage worst = ProblemStage::Signs;
        bool any = false;
        double people_n = 0.0, food = 9.0, outlook = 9.0;
        Vec3 sum{0.0, 0.0, 0.0};
        const std::vector<size_t> &p_groups = groups_by_open[oi];
        alive.reserve(p_groups.size());
        for (const size_t i : p_groups) {
            const Group &g = s.groups[i];
            alive.push_back(g.id);
            if (!issues[i].any) continue;
            any = true;
            worst = std::max(worst, issues[i].stage);
            people_n += g.population;
            food = std::min(food, g.food_year);
            outlook = std::min(outlook, g.harvest_outlook);
            sum += world.grid().center(g.cell) * g.population;
        }
        p.groups = alive;
        if (any) {
            p.quiet = 0;
            p.people = people_n;
            p.food_year = food;
            p.harvest_outlook = outlook;
            p.center = normalize(sum);
            double r = 0.0;
            for (const size_t i : p_groups)
                r = std::max(r, world.distance_km(p.center, world.grid().center(s.groups[i].cell)));
            p.radius_km = r + 60.0;
            describe(x, p);
        } else {
            ++p.quiet;
        }
        // Small troubles show on the land alone, unless they trace back to something the player did
        // (a moved river, sprint 7): the consequences of their own acts are always told.
        // News That Scales: sub-threshold troubles still report into the feed (or interrupt if followed/acted),
        // without changing the problem's stage in the simulation.
        const auto valley_name = [&]() -> std::string {
            const Group *lead = nullptr;
            for (const size_t i : p_groups)
                if (!lead || s.groups[i].population > lead->population) lead = &s.groups[i];
            if (lead && !lead->place.empty()) return lead->place;
            if (world.ready()) return world.place_of(world.grid().cell_at(p.center));
            return p.place;
        };
        if (any && p.people < significant && p.cause_record < 0) {
            if (worst >= ProblemStage::Warning && !p.alerted) {
                news::Event ev;
                ev.kind = worst == ProblemStage::Crisis ? kInterruptCrisis : kInterruptWarning;
                ev.text = (worst == ProblemStage::Crisis ? "Hunger at " + p.place : problem_title(p.kind, p.place)) +
                          ": " + p.cause;
                ev.has_place = true;
                ev.place = p.center;
                ev.problem = p.id;
                ev.people = p.people;
                ev.subkind = static_cast<int32_t>(p.kind);
                ev.place_name = valley_name();
                if (!p.groups.empty()) ev.group_id = p.groups.front();
                notify_event(x, std::move(ev));
                p.alerted = true;
            }
            worst = std::min(worst, ProblemStage::Signs);
        }
        if (any && worst == ProblemStage::Warning && p.stage < ProblemStage::Warning) {
            p.stage = ProblemStage::Warning;
            p.warned_years = now;
            p.before_people = p.people;
            p.before_food_year = p.food_year;
            open_record(x, p, false);
            if (worst < ProblemStage::Crisis) {
                news::Event ev;
                ev.kind = kInterruptWarning;
                ev.text = problem_title(p.kind, p.place) + ": " + p.cause;
                ev.has_place = true;
                ev.place = p.center;
                ev.problem = p.id;
                ev.people = p.people;
                ev.subkind = static_cast<int32_t>(p.kind);
                ev.place_name = valley_name();
                if (!p.groups.empty()) ev.group_id = p.groups.front();
                notify_event(x, std::move(ev));
            }
        }
        if (any && worst == ProblemStage::Crisis && p.stage < ProblemStage::Crisis) {
            const bool fresh = p.record < 0;
            if (fresh) {
                p.before_people = p.people;
                p.before_food_year = p.food_year;
                open_record(x, p, true);
            }
            p.stage = ProblemStage::Crisis;
            p.crisis_years = now;
            // The harvest that came in, for the groups that farm.
            double got = 0.0, w = 0.0;
            for (const size_t i : p_groups) {
                const Group &g = s.groups[i];
                if (g.way == Way::Farming) {
                    got += g.last_harvest_ratio * g.population;
                    w += g.population;
                }
            }
            if (RecordEntry *e = s.entry(p.record)) {
                if (p.kind == ProblemKind::Crowding)
                    tell(e->text, " The harvest was ordinary, but there were too many to feed: hunger began.");
                else if (w > 0.0 && e->text.find("The harvest came in") == std::string::npos)
                    tell(e->text, " The harvest came in at " + pct(got / w) + " of a normal one, and hunger began.");
                else if (w > 0.0)
                    tell(e->text, " Then hunger began.");
                else
                    tell(e->text, " The land gave too little, and hunger began.");
                e->updated_years = now;
            }
            news::Event ev;
            ev.kind = kInterruptCrisis;
            ev.text = "Hunger at " + p.place + ": " + p.cause;
            ev.has_place = true;
            ev.place = p.center;
            ev.problem = p.id;
            ev.people = p.people;
            ev.subkind = static_cast<int32_t>(p.kind);
            ev.place_name = valley_name();
            if (!p.groups.empty()) ev.group_id = p.groups.front();
            notify_event(x, std::move(ev));
        }
        if (any && p.stage >= ProblemStage::Warning) {
            if (RecordEntry *e = s.entry(p.record)) {
                e->cause = p.cause;
                if (p.cause_record >= 0) e->cause_record = p.cause_record;
                e->updated_years = now;
            }
        }
        // The end: quiet for a while, or no one left in it.
        if (p.quiet >= society::kQuietSeasonsToEnd || p.groups.empty()) {
            p.stage = ProblemStage::Over;
            p.ended_years = now;
            p.averted = p.crisis_years < 0.0;
            for (const size_t i : p_groups) s.groups[i].problem = -1;
            // Sprint 8: a flood too small to be warned of, that killed enough to be remembered, goes into
            // the record now, so the story it becomes (and any old village site) has a beginning to trace back to.
            if (p.record < 0 && p.kind == ProblemKind::Flood && p.deaths >= myths::kFloodDeaths) {
                open_record(x, p, true);
                if (RecordEntry *e = s.entry(p.record)) {
                    e->years = p.began_years;
                    e->text = "The water rose over the fields at " + p.place + ", where few lived: it showed only as signs on the land.";
                    e->has_before = false;
                }
            }
            if (RecordEntry *e = s.entry(p.record)) {
                double after_people = 0.0, after_food = 0.0, after_harvest = 0.0, w = 0.0;
                for (const int32_t id : p.groups)
                    if (const Group *g = s.group(id)) {
                        after_people += g->population;
                        after_food += g->food_year * g->population;
                        after_harvest += g->last_harvest_ratio * g->population;
                        w += g->population;
                    }
                e->has_after = true;
                e->after_people = after_people;
                e->after_food_year = w > 0.0 ? after_food / w : 0.0;
                e->after_harvest = w > 0.0 ? after_harvest / w : 0.0;
                e->open = false;
                e->updated_years = now;
                // Sprint 8: a trouble that came back after people had died in it isn't told as one nobody suffered.
                if (p.averted && p.deaths < 1.0 && p.left < 1.0) {
                    e->effect = p.returns > 0 ? "This time the harvest held, and no one went hungry."
                                              : "Averted: the harvest held, and no one went hungry.";
                    e->next = "Their stores are filling again.";
                } else {
                    std::string lost;
                    if (p.deaths >= 1.0) lost = people_words(p.deaths) + " died of hunger";
                    if (p.left >= 1.0) lost += (lost.empty() ? "" : ", and ") + people_words(p.left) + " left for new land";
                    if (lost.empty()) lost = "Rations were short, but no one died";
                    e->effect = sentence(lost) + ".";
                    e->next = "They lived through it, and are rebuilding their stores.";
                }
                // Sprint 8: a village that remembers an earlier flood here kept its granaries dry.
                if (p.kind == ProblemKind::Flood && p.kept_dry >= 1.0) {
                    double since = 1e18;
                    const Group *kept = nullptr;
                    for (const int32_t id : p.groups)
                        if (const Group *g = s.group(id))
                            if (g->above_flood() && g->above_flood_years < since) {
                                since = g->above_flood_years;
                                kept = g;
                            }
                    if (kept) {
                        std::string why = "Granaries stood above the flood line, where " + who(x, kept->people) +
                                          " have built since year " + thousands(year_number(x, since));
                        for (const Myth &m : s.myths)
                            if (m.id == kept->flood_myth) why += ", when they began to tell of " + m.title;
                        tell(e->effect, " " + why + ": food for " + people_words(p.kept_dry) +
                                            " for a year stayed dry that the river would have soaked.");
                    }
                }
            }
            flood_story(x, p);  // sprint 7: a flood that killed, unanswered, is remembered
            if (!p.averted) {
                ++s.hard_times_survived;
                if (!(s.earned & kEarnedHardTimes)) {
                    award(x, kEarnedHardTimes,
                          sentence(who(x.species)) + " lived through hunger at " + p.place +
                              ". The story of how they came through will be told for generations.",
                          &p.center);
                } else if (now - s.last_again_years >= society::kAgainYears) {
                    s.last_again_years = now;
                    award_again(x, kHardTimesAgainMana, "They came through again",
                                sentence(who(x.species)) + " lived through hunger at " + p.place + ".");
                }
            }
        }
    }
    // Forget ended problems whose story is told, and signs that never became warnings.
    s.problems.erase(std::remove_if(s.problems.begin(), s.problems.end(),
                                    [&](const Problem &p) {
                                        if (p.stage == ProblemStage::Over) return now - p.ended_years > society::kReopenYears;
                                        return p.stage == ProblemStage::Signs && p.quiet >= society::kQuietSeasonsToEnd;
                                    }),
                     s.problems.end());
}

// --- Interventions' effects in the record ---

void settle_events(Ctx &x, bool harvest) {
    Society &s = x.s;
    const double now = x.now;
    for (WeatherEvent &e : s.events) {
        if (!e.player() || e.settled || e.end_years > now + 1e-9) continue;
        // Wait for the harvest after it, where it fell on fields.
        if (!harvest && !e.helped_groups.empty()) {
            bool farmers = false;
            for (const int32_t id : e.helped_groups)
                if (const Group *g = s.group(id)) farmers = farmers || g->way == Way::Farming;
            if (farmers && now - e.end_years < 1.0) {
                // season_of_year() already names the coming season.
                const int left = (people::kHarvestSeason - s.season_of_year() + people::kSeasons) % people::kSeasons + 1;
                for (Watch &w : s.play.watches)
                    if (w.record == e.record && w.state == kFollowed)
                        w.span = static_cast<int32_t>(s.season - w.season) + left;
                continue;
            }
        }
        e.settled = true;
        double echo_harm = 0.0, echo_help = 0.0;
        bool flooded = e.flooded;
        for (WeatherEvent &o : s.events)
            if (o.parent == e.id) {
                echo_harm += o.harmed;
                echo_help += o.helped;
                flooded = flooded || o.flooded;
                o.settled = true;
            }
        RecordEntry *r = s.entry(e.record);
        if (!r) continue;
        r->open = false;
        r->updated_years = now;
        std::string effect;
        if (e.helped >= 1.0)
            effect = "It grew food for about " + people_words(e.helped) + " for a year that they would not otherwise have had";
        if (e.harmed >= 1.0)
            effect += (effect.empty() ? "It cost " : "; it also cost ") + people_words(e.harmed) + "'s food for a year";
        if (effect.empty()) effect = "It reached no one's fields or rivers that mattered: no group's food changed";
        r->effect = effect + ".";
        std::string next;
        if (echo_harm >= 1.0) next = "Downwind, the drier air cost " + people_words(echo_harm) + "'s food for a year.";
        if (echo_help >= 1.0) next += (next.empty() ? "" : " ") + std::string("Downwind, the moisture it held back fell as rain, and fed ") + people_words(echo_help) + " for a year.";
        if (flooded) next += (next.empty() ? "" : " ") + std::string("The extra water swelled a river into flood downstream.");
        if (next.empty()) next = "Its water has run its course.";
        r->next = next;
        // Trace grievances to real downwind losses and active contact between communities.
        if (echo_harm >= 1.0 && e.helped >= 1.0) {
            const Group *gainer = nullptr;
            for (const int32_t id : e.helped_groups)
                if (const Group *g = s.group(id); g && (!gainer || g->population > gainer->population)) gainer = g;
            const Group *loser = nullptr;
            for (const WeatherEvent &o : s.events) {
                if (o.parent != e.id) continue;
                for (const int32_t id : o.harmed_groups)
                    if (const Group *g = s.group(id); g && (!gainer || g->people != gainer->people) &&
                        (!loser || g->population > loser->population))
                        loser = g;
            }
            if (gainer && loser && gainer->people != loser->people) {
                for (Contact &ct : s.contacts) {
                    if (!ct.current) continue;
                    const bool ab = ct.a == loser->people && ct.b == gainer->people;
                    const bool ba = ct.b == loser->people && ct.a == gainer->people;
                    if (!ab && !ba) continue;
                    const double share = std::clamp(echo_harm / std::max(1.0, loser->population), 0.0, 1.0);
                    if (share < 0.02) break;
                    double &grudge = ab ? ct.culture.grudge_a : ct.culture.grudge_b;
                    const double prev = grudge;
                    grudge = std::min(1.0, grudge + std::clamp(0.08 + 0.45 * share, 0.08, 0.28));
                    bool told_lately = false;
                    for (auto it = s.record.rbegin(); it != s.record.rend() && now - it->years < 10.0; ++it)
                        if (it->kind == RecordKind::Contact && it->people == loser->people &&
                            it->title.rfind("Bitter words", 0) == 0) {
                            told_lately = true;
                            break;
                        }
                    if (!told_lately && prev < 0.95) {
                        RecordEntry ge;
                        ge.years = now;
                        ge.kind = RecordKind::Contact;
                        ge.title = "Bitter words between " + who(x, loser->people) + " and " + who(x, gainer->people);
                        ge.text = sentence(who(x, loser->people)) + " at " + town(*loser) +
                                  " lost food to dry winds while " + town(*gainer) + "'s granaries stood full across the way.";
                        ge.cause = "Real losses on one side and plenty on the other across an open route bred a lasting grievance.";
                        ge.cause_record = e.record;
                        ge.effect = sentence(who(x, loser->people)) + " grow cooler toward " + who(x, gainer->people) +
                                    " and quicker to raid if lean years return.";
                        ge.has_place = true;
                        ge.place = x.world.grid().center(loser->cell);
                        ge.people = loser->people;
                        s.add(ge);
                    }
                    break;
                }
            }
        }
        // s.add(ge) and weather_story() can both reallocate s.record, invalidating r.
        if (RecordEntry *cur = s.entry(e.record)) weather_story(x, e, *cur);  // sprint 7: it may be remembered
        r = s.entry(e.record);
        if (!r) continue;
        double people_n = 0.0, food = 0.0, w = 0.0;
        for (const int32_t id : e.helped_groups)
            if (const Group *g = s.group(id)) {
                people_n += g->population;
                food += g->food_year * g->population;
                w += g->population;
            }
        for (const int32_t id : e.harmed_groups)
            if (std::find(e.helped_groups.begin(), e.helped_groups.end(), id) == e.helped_groups.end())
                if (const Group *g = s.group(id)) {
                    people_n += g->population;
                    food += g->food_year * g->population;
                    w += g->population;
                }
        r->has_after = w > 0.0;
        r->after_people = people_n;
        r->after_food_year = w > 0.0 ? food / w : 0.0;
    }
}

void retire_events(Ctx &x) {
    Society &s = x.s;
    const double now = x.now;
    // A delayed harvest can settle a cast and retire it on the same turn.
    // Keep both halves available until the watch has read their totals.
    const size_t before = s.events.size();
    std::vector<int32_t> gone;
    s.events.erase(std::remove_if(s.events.begin(), s.events.end(),
                                  [&](const WeatherEvent &e) {
                                      const bool done = e.settled && now > e.end_years + 0.6;
                                      if (done) gone.push_back(e.id);
                                      return done;
                                  }),
                   s.events.end());
    for (const int32_t id : gone) x.world.forget_event(id);
    (void)before;
}

void credit_events(Ctx &x, Group &g, const SeasonWeather &w, double food_with, double food_natural, double from,
                   double to) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const double delta = food_with - food_natural;
    if (std::fabs(delta) < 1e-6) return;
    // Each event's part: the season with that event alone.
    std::vector<std::pair<WeatherEvent *, double>> parts;
    double total = 0.0;
    const LandYield &y = world.land(g.cell);
    for (WeatherEvent &e : s.events) {
        if (e.end_years <= from || e.start_years >= to) continue;
        std::vector<WeatherEvent> one{e};
        SeasonWeather we = world.season_weather(g.cell, s.year_index(), s.season, from, to, one);
        const SeasonFood f1 = season_food(y, g.way, we);
        const SeasonFood f0 = season_food(y, g.way, we, true);
        const double d = f1.total - f0.total;
        if (std::fabs(d) < 1e-9) continue;
        parts.emplace_back(&e, d);
        total += std::fabs(d);
        if (we.river > 1.5 && we.river_natural <= 1.5 && d < 0.0) e.flooded = true;
    }
    (void)w;
    if (total <= 0.0) return;
    for (auto &[e, d] : parts) {
        const double share = delta * std::fabs(d) / total;
        // The watch can outlive the six most recent traces.
        for (Watch &watch : s.play.watches)
            if (watch.aim == Aim::Weather && watch.state == kFollowed && watch.record == e->record && watch.group == g.id)
                watch.credit += share * 12.0;
        for (auto &trace : s.weather_traces) {
            if (trace.record != e->record) continue;
            trace.credit(g, !e->player(), share * 12.0);
            break;
        }
        auto &p = s.promises;
        if (p.active() && e->id >= p.first_event) p.food[p.current] += share * 12.0;
        // The echo's effect counts on its own; the player's event keeps its own.
        if (share > 0.0) {
            e->helped += share;
            if (std::find(e->helped_groups.begin(), e->helped_groups.end(), g.id) == e->helped_groups.end())
                e->helped_groups.push_back(g.id);
        } else {
            e->harmed += -share;
            if (std::find(e->harmed_groups.begin(), e->harmed_groups.end(), g.id) == e->harmed_groups.end())
                e->harmed_groups.push_back(g.id);
        }
    }
}

// --- One season ---

// What a great storm this season took from what a village grows, and from what it gathers.
double storm_crop(const Society &s, const Group &g) {
    if (s.stormlore.hits.empty()) return 0.0;
    const storm_lore::Hit *h = s.stormlore.hit_of(g.id);
    return h ? h->crop : 0.0;
}

double storm_catch(const Society &s, const Group &g, std::array<double, economy::kKinds> &parts, double gained) {
    if (s.stormlore.hits.empty()) return gained;
    const storm_lore::Hit *h = s.stormlore.hit_of(g.id);
    if (!h || h->catch_ <= 0.0f || parts[economy::kFish] <= 0.0) return gained;
    const double lost = h->catch_ * parts[economy::kFish];
    parts[economy::kFish] *= 1.0 - h->catch_;
    const double left = 1.0 - lost;
    if (left > 1e-9)
        for (double &p : parts) p /= left;
    return gained * std::max(0.0, left);
}

// Simulation Pace, path 3 (sim/aggregates.h): a season of a village whose
// region is an aggregate. It lives on what its land gives in a normal season,
// as the full season reckons it, with no weather, crafts or moves; it eats,
// keeps its stores, grows or goes hungry, as a village in full does. Returns
// its hunger.
double aggregate_season(Ctx &x, Group &g, int sy, bool harvest, const SeasonWeather &reg_w) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    econ_follow(g);
    econ_begin_season(g);
    const LandYield y = worked_land(world.land(g.cell), g);
    if (g.survival.mobile()) survival_prepare(x, g, y, reg_w, sy);
    const double cap = normal_food(world, g);
    SeasonFood rf = season_food(y, g.way, reg_w);
    culture_shield(g, rf);
    if (g.way != Way::Farming || g.first_crop) {
        std::array<double, economy::kKinds> parts{};
        double gained = survival_gather(g, y, reg_w, sy, &parts, living::herd_factor(world, g, g.cell));
        gained = storm_catch(s, g, parts, gained);
        econ_store(g, parts, gained);
    }
    if (g.way == Way::Farming && sy <= people::kHarvestSeason) {
        // Region-level weather drives both real harvest variance and flood/low-river signals
        // so off-screen regions grow and learn canals like watched ones.
        const double planted = cap / 3.0 * (g.first_crop ? 0.65 : 1.0) * (1.0 - blight_loss(s, g, s.season)) * (1.0 - storm_crop(s, g)) * rf.total;
        g.grown += planted;
        econ_grow(g, food_parts(y, g.way, false), planted);
        g.year_dry += rf.dry / 3.0;
        g.year_flood += rf.flood / 3.0;
        g.year_cold += rf.cold / 3.0;
    }
    if (reg_w.river > 1.5 && (y.floodplain > 0.0 || y.river) && !g.above_flood()) {
        const double soaked = g.stores * 0.4 * std::clamp((reg_w.river - 1.5) / 1.5, 0.0, 1.0);
        econ_take(g, soaked, false);
    }
    if (g.econ.transit > 0.0) {
        std::array<double, economy::kKinds> parts{};
        parts[economy::kGrain] = 1.0;
        econ_store(g, parts, 0.25 * std::min(g.econ.transit, g.population * 1.45));
    }
    const double n = std::max(g.population, 1.0);
    const double need = n * 0.25 * survival_need(g, y, reg_w, sy);
    const bool seasonal = g.way != Way::Farming || g.first_crop;
    const double horizon = seasonal ? 1.15 : (sy == people::kHarvestSeason ? 1 : seasons_to_harvest(sy) + 1);
    const double ration = std::clamp(g.stores / (need * horizon), 0.0, 1.0);
    econ_take(g, need * ration, true);
    g.hunger = 1.0 - ration;
    econ_spoil(g, 0.25);
    if (g.way == Way::Farming && harvest) {
        g.last_harvest = g.grown;
        g.last_harvest_ratio = cap > 0.0 ? g.grown / cap : 1.0;
        g.harvest_dry = g.year_dry;
        g.harvest_flood = g.year_flood;
        g.harvest_cold = g.year_cold;
        const double grain = g.econ.grown[economy::kGrain];
        econ_harvest(g);
        if (grain > 0.0) survival_harvest(x, g, grain);
        g.grown = g.grown_natural = 0.0;
        g.first_crop = false;
    }
    if (harvest) g.year_dry = g.year_flood = g.year_cold = 0.0;
    if (g.survival.mobile() || (sy == 3 && g.way != Way::Farming)) survival_finish(x, g, y, reg_w, sy);
    econ_cap(g, store_cap(g));
    if (harvest || g.way != Way::Farming) g.fed_at_harvest = g.stores / n;
    // Births and deaths, as in full.
    if (g.hunger > people::kRationMargin) {
        double dead = g.population * people::kHungerDeath * (g.hunger - people::kRationMargin) / (1.0 - people::kRationMargin);
        dead = std::min(dead, std::max(0.0, g.population - people::kMinGroup));
        g.population -= dead;
        lose_people(s, g, dead, 0.0);
        const int32_t r = world.region_of(g.cell);
        if (r >= 0 && static_cast<size_t>(r) < s.aggregates.year_dead.size()) s.aggregates.year_dead[static_cast<size_t>(r)] += dead;
    } else if (g.hunger < 0.02) {
        const double ratio = g.way == Way::Farming ? (g.last_harvest > 0.0 ? (g.last_harvest + g.econ.transit) / n : (cap + g.econ.transit) / n)
                                                   : (cap * rf.total + g.econ.transit) / n;
        const double room = (realized_land(s, world, g) + g.econ.food_in + g.econ.transit) / n;
        g.population += g.population * way_growth(g.way) * 0.25 * timber_growth_factor(g) * thirst_factor(g) * std::clamp((ratio - 1.0) / 0.3, 0.0, 1.0) *
                        std::clamp((room - people::kPrudentSurplus) / 0.3, 0.0, 1.0);
    }
    if (g.hunger > society::kCrisisHunger) {
        g.econ.hungry_year = true;
        ++g.hungry_seasons;
        g.well_seasons = 0;
    } else {
        g.hungry_seasons = 0;
        g.well_seasons = std::min(g.well_seasons + 1, 20);
    }
    g.ate_recent = 0.75 * g.ate_recent + 0.25 * ration;
    return g.hunger;
}

// At the harvest, each aggregate region as one economy: food moves between
// its villages, toward the same stores a person, and from regions with food
// to spare to hungry neighbouring ones; famine there enters the record.
void aggregate_harvest(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    Aggregates &a = s.aggregates;
    if (!a.any) return;
    const HexGrid &regions = world.regions();
    const size_t nr = a.merged.size();
    // Each region's villages, people and stores.
    std::vector<std::vector<int32_t>> members(nr);
    std::vector<double> people(nr, 0.0), stores(nr, 0.0);
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const Group &g = s.groups[i];
        if (!g.merged || g.population <= 0.0) continue;
        const size_t r = static_cast<size_t>(world.region_of(g.cell));
        members[r].push_back(static_cast<int32_t>(i));
        people[r] += g.population;
        stores[r] += g.stores;
    }
    // Hungry regions draw on their neighbours' spare stores (in region order).
    std::vector<double> in(nr, 0.0), out(nr, 0.0);
    for (size_t r = 0; r < nr; ++r) {
        if (members[r].empty() || stores[r] >= aggregates::kLeanYears * people[r]) continue;
        double want = aggregates::kLeanYears * people[r] - stores[r];
        for (int e = regions.neighbor_begin(static_cast<int>(r)); e < regions.neighbor_end(static_cast<int>(r)) && want > 0.0; ++e) {
            const size_t o = static_cast<size_t>(regions.neighbor(e));
            if (members[o].empty()) continue;
            const double spare = stores[o] - out[o] - aggregates::kSpareYears * people[o];
            if (spare <= 0.0) continue;
            const double sent = std::min(spare * aggregates::kNeighbourShare, want / (1.0 - aggregates::kNeighbourLoss));
            out[o] += sent;
            in[r] += sent * (1.0 - aggregates::kNeighbourLoss);
            want -= sent * (1.0 - aggregates::kNeighbourLoss);
        }
    }
    for (size_t r = 0; r < nr; ++r) {
        if (members[r].empty()) {
            a.year_dead[r] = 0.0;  // a region back in full starts its count again
            continue;
        }
        // What leaves: taken from each village in proportion to its stores.
        if (out[r] > 0.0 && stores[r] > 0.0)
            for (const int32_t i : members[r]) econ_take(s.groups[i], s.groups[i].stores * out[r] / stores[r], false);
        // Trade within the region: part of each village's gap to the region's stores a person.
        double total = 0.0;
        for (const int32_t i : members[r]) total += s.groups[i].stores;
        const double per = total / people[r];
        double given = 0.0;
        std::vector<double> gap(members[r].size(), 0.0);
        for (size_t k = 0; k < members[r].size(); ++k) {
            Group &g = s.groups[members[r][k]];
            gap[k] = aggregates::kPoolShare * (per * g.population - g.stores);
            if (gap[k] < 0.0) {
                econ_take(g, -gap[k], false);
                given -= gap[k];
            }
        }
        // What arrives, from within and from neighbours, to the villages short of their share.
        double short_total = 0.0;
        for (const double d : gap) short_total += std::max(0.0, d);
        const double arriving = given + in[r];
        for (size_t k = 0; k < members[r].size() && arriving > 0.0; ++k) {
            Group &g = s.groups[members[r][k]];
            const double share = short_total > 0.0 ? std::max(0.0, gap[k]) / short_total : g.population / people[r];
            if (share <= 0.0) continue;
            econ_store(g, food_parts(world.land(g.cell), g.way, false), arriving * share);
            econ_cap(g, store_cap(g));
        }
        // Famine.
        const double dead = a.year_dead[r];
        a.year_dead[r] = 0.0;
        if (dead < aggregates::kFamineDeaths * (people[r] + dead) || x.now - a.famine_told[r] < aggregates::kFamineGapYears) continue;
        a.famine_told[r] = x.now;
        const Group *biggest = &s.groups[members[r].front()];
        for (const int32_t i : members[r])
            if (s.groups[i].population > biggest->population) biggest = &s.groups[i];
        RecordEntry e;
        e.kind = RecordKind::Survival;
        e.years = x.now;
        e.title = "Famine in the lands around " + town(*biggest);
        e.text = sentence(people_words(dead)) + " died of hunger this year in the " + thousands(static_cast<double>(members[r].size())) +
                 (members[r].size() == 1 ? " place" : " places") + " around " + town_in(*biggest) + ".";
        e.cause = "Their stores ran out before the land could feed them again, and their neighbours had little to spare.";
        e.has_place = true;
        e.place = world.grid().center(biggest->cell);
        e.people = biggest->people;
        s.add(e);
    }
    for (size_t r = 0; r < nr; ++r)
        if (members[r].empty()) a.year_dead[r] = 0.0;
}

void step_season(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    world.trim_years();  // between seasons no one holds a year's weather
    const double from = s.season_start_years, to = s.season_end_years();
    x.now = to;
    const int sy = s.season_of_year();
    const int32_t yi = s.year_index();
    aggregates::update(s, world, to);  // Simulation Pace, path 3: which regions are aggregates this season
    if (s.gauge_cell >= 0 && s.season >= s.gauge_first_season && world.drainage().river(s.gauge_cell)) {
        s.gauge_last_flow = world.season_weather(s.gauge_cell, yi, s.season, from, to, s.events).river;
        if (s.gauge_last_flow > 1.5) s.gauge_improved = true;
    }
    const bool harvest = sy == people::kHarvestSeason;
    if (world.measure_food && sy == 0) world.receipts = {};
    std::vector<int32_t> first_weather;
    for (const auto &t : s.weather_traces)
        if (t.changes.empty()) first_weather.push_back(t.record);
    bool anyone_hungry = false, family_hungry = false;
    const size_t before = s.flame.branches.size();
    // New groups are appended while groups are being read: no reallocation.
    // A season founds at most one group from each (a split or a move) and a
    // few pioneers and voyagers.
    s.groups.reserve(2 * s.groups.size() + 16);

    const size_t count = s.groups.size();
    // Simulation Pace: what the pass below reads of the ground and the
    // season's weather (nothing in it changes them), worked out side by side
    // first: each group's own weather, and the rock beside each group.
    std::vector<int32_t> weather_cell(count);
    std::vector<SeasonWeather> weather(count);
    std::vector<std::pair<int32_t, SocietyWorld::Outcrop>> near_rock;
    std::vector<int32_t> near_rock_idx(static_cast<size_t>(world.grid().cell_count()), -1);
    {
        const HexGrid &grid = world.grid();
        near_rock.reserve(count * 3);
        for (size_t i = 0; i < count; ++i) {
            const int c = weather_cell[i] = s.groups[i].cell;
            if (s.groups[i].merged) continue;  // an aggregate's village reads neither
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                const int nb = grid.neighbor(e);
                int32_t &slot = near_rock_idx[static_cast<size_t>(nb)];
                if (slot < 0) {
                    slot = static_cast<int32_t>(near_rock.size());
                    near_rock.emplace_back(nb, SocietyWorld::Outcrop{});
                }
            }
        }
        parallel_for(static_cast<int>(count), 64, [&](int begin, int end) {
            for (int i = begin; i < end; ++i)
                if (!s.groups[i].merged) weather[i] = world.season_weather(weather_cell[i], yi, s.season, from, to, s.events);
        }, 32);
        if (!near_rock.empty()) {
            const auto read_rock = world.outcrop_reader();
            parallel_for(static_cast<int>(near_rock.size()), 64, [&](int begin, int end) {
                for (int j = begin; j < end; ++j) {
                    const int c = near_rock[j].first;
                    const double flow = world.drainage().river(c) ? world.season_weather(c, yi, s.season, from, to, s.events).river : 1.0;
                    near_rock[j].second = read_rock(c, flow);
                }
            }, 64);
        }
    }
    // Phase 3: one weather sample per occupied merged region (instead of per village) so off-screen
    // villages experience the same seasonal winters, floods and droughts without per-village overhead.
    std::vector<SeasonWeather> reg_weather;
    if (s.aggregates.any) {
        const HexGrid &regions = world.regions();
        const size_t nr = static_cast<size_t>(regions.cell_count());
        reg_weather.resize(nr);
        std::vector<int32_t> reg_cell(nr, -1);
        for (size_t i = 0; i < count; ++i) {
            if (!s.groups[i].merged) continue;
            const int32_t r = world.region_of(s.groups[i].cell);
            if (r >= 0 && static_cast<size_t>(r) < nr && reg_cell[static_cast<size_t>(r)] < 0)
                reg_cell[static_cast<size_t>(r)] = s.groups[i].cell;
        }
        for (size_t r = 0; r < nr; ++r)
            if (reg_cell[r] >= 0) reg_weather[r] = world.season_weather(reg_cell[r], yi, s.season, from, to, s.events);
    }
    x.near_rock = &near_rock;
    x.near_rock_idx = &near_rock_idx;
    dawn_season(x, sy);
    for (size_t i = 0; i < count; ++i) {
        Group &g = s.groups[i];
        if (g.merged) {
            const int32_t r = world.region_of(g.cell);
            const SeasonWeather rw = (!reg_weather.empty() && r >= 0 && static_cast<size_t>(r) < reg_weather.size())
                                         ? reg_weather[static_cast<size_t>(r)]
                                         : SeasonWeather{};
            if (aggregate_season(x, g, sy, harvest, rw) > society::kCrisisHunger) anyone_hungry = true;
            continue;
        }
        econ_follow(g);  // sprint 11: the food kinds follow whatever changed the store since last season
        econ_begin_season(g);
        const LandYield y = worked_land(world.land(g.cell), g);
        const SeasonWeather w = g.cell == weather_cell[i] ? weather[i] : world.season_weather(g.cell, yi, s.season, from, to, s.events);
        survival_prepare(x, g, y, w, sy);
        const bool mixed = g.plots.share > 0;
        const bool fields = mixed || g.way == Way::Farming;
        const bool gather = mixed || !fields || g.first_crop;
        LandYield crop = y;
        if (mixed) crop.forage = crop.forage_water = 0;  // wild food enters storage separately
        const Way way = fields ? Way::Farming : g.way;
        SeasonFood f = season_food(crop, way, w), fn = season_food(crop, way, w, true);
        culture_shield(g, f);  // knowledge travels: canals
        culture_shield(g, fn);
        g.season_rain = w.rain;
        g.season_river = w.river;
        g.season_warm_c = w.warm_c;
        g.last_food = f;
        if (sy <= people::kHarvestSeason) {
            g.year_rain += w.rain;
            g.year_river += w.river;
            g.year_rain_natural += w.rain_natural;
            g.year_river_natural += w.river_natural;
            g.year_warm_natural += w.warm_natural_c;
            ++g.year_seasons;
        }
        const double cap = mixed ? plot_food(world, g) : normal_food(world, g);
        if (world.measure_food) {
            // Control's first crop and gathering overlap. Count both assignments.
            if (fields) world.receipts.fields += g.population * hands_free(g) *
                (mixed ? g.plots.share : g.first_crop ? 0.65 : 1.0);
            if (gather) world.receipts.other += g.population * (1 - g.plots.share) *
                (mixed ? hands_free(g) : 1 - g.econ.craft);
        }
        double gained = 0.0, gained_natural = 0.0;
        if (gather) {
            std::array<double, economy::kKinds> parts{};
            const SeasonWeather natural{w.rain_natural, w.rain_natural, w.river_natural, w.river_natural,
                                        w.warm_natural_c, w.warm_natural_c};
            const double herd = living::herd_factor(world, g, g.cell);  // Living Resources: what its herds make of the grass
            LandYield reached;
            if (g.life->on) dawn::narrow(reached = y, g, g.life->season);  // the ground they work, as it stands
            const LandYield &ground = g.life->on ? reached : y;
            gained = survival_gather(g, ground, w, sy, &parts, herd);
            dawn_gathered(x, g, ground, w, sy, herd, gained);
            gained = storm_catch(s, g, parts, gained);  // boats and nets a great storm broke
            gained_natural = survival_gather(g, ground, natural, sy, nullptr, herd);
            const double nets = 1 + 0.15 * parts[economy::kFish] * mineral_share(g, economy::kLead);
            gained *= nets;
            gained_natural *= nets;
            if (mixed) g.plots.gathered += gained;
            if (world.measure_food) {
                world.receipts.wild += gained * parts[economy::kWild];
                world.receipts.fish += gained * parts[economy::kFish];
                world.receipts.herd += gained * parts[economy::kLivestock];
            }
            econ_store(g, parts, gained);
            if (gained > 0.0)
                g.survival.provision = parts[economy::kLivestock] > 0.5 ? Provision::Herded :
                                       parts[economy::kFish] > 0.5 ? Provision::Fished : Provision::Gathered;
        }
        if (fields) {
            if (sy <= people::kHarvestSeason) {
                // Powers That Grow: a blight takes its share of the crop.
                const double planted = cap / 3.0 * (!mixed && g.first_crop ? 0.65 : 1.0) *
                                       (1 + 0.08 * mineral_share(g, economy::kGuano)) * (1.0 - blight_loss(s, g, s.season)) *
                                       (1.0 - storm_crop(s, g));
                gained += planted * f.total;
                gained_natural += planted * fn.total;
                g.grown += planted * f.total;
                econ_grow(g, food_parts(crop, way, false), planted * f.total);
                g.grown_natural += planted * fn.total;
                g.year_dry += f.dry / 3.0;
                g.year_flood += f.flood / 3.0;
                g.year_cold += f.cold / 3.0;
            }
        }
        credit_events(x, g, w, gained, gained_natural, from, to);
        // A flood soaks the granaries too, unless they stand above the flood line (sprint 8).
        if (w.river > 1.5 && (y.floodplain > 0.0 || y.river)) {
            const double share = 1.0;
            const double soaked = g.stores * 0.4 * std::clamp((w.river - 1.5) / 1.5, 0.0, 1.0) * share;
            if (g.above_flood()) {
                g.kept_dry += soaked;
                if (soaked > 0.0) s.challenges.witness_event(challenges::Board::Flood, g.id, g.cell, world);
            } else {
                econ_take(g, soaked, false);
            }
        }
        if (g.econ.transit > 0.0) {
            std::array<double, economy::kKinds> parts{};
            parts[economy::kGrain] = 1.0;
            econ_store(g, parts, 0.25 * std::min(g.econ.transit, g.population * 1.45));
        }
        // Eating: stores spread over the seasons until food comes again.
        const double n = std::max(g.population, 1.0);
        const double need = n * 0.25 * survival_need(g, y, w, sy) * s.flame.need_for(g.id);
        // Farmers spread their stores until the harvest; foragers, and new
        // farmers still gathering while their first crop grows, live from
        // season to season.
        const bool seasonal = g.way != Way::Farming || g.first_crop;  // herders too
        const double wait = sy == people::kHarvestSeason ? 1 : seasons_to_harvest(sy) + 1;
        const double horizon = mixed ? g.plots.mix(1.15, wait) : seasonal ? 1.15 : wait;
        const double ration = std::clamp(g.stores / (need * horizon), 0.0, 1.0);
        const double eaten = need * ration;
        econ_take(g, eaten, true);
        s.year_food_made += gained;
        s.year_food_eaten += eaten;
        g.chart_food_made += gained;
        g.chart_food_eaten += eaten;
        g.hunger = 1.0 - ration;
        if (s.flame.active()) {
            const int idx = s.flame.index(g.id);
            if (idx >= 0) {
                auto &branch = s.flame.branches[idx];
                if (s.flame.bearer == g.id) ++branch.carried;
                if (g.hunger > society::kCrisisHunger) {
                    ++branch.hungry;
                    family_hungry = true;
                }
            }
        }
        econ_spoil(g, 0.25);  // sprint 11: each kind at its own rate, slower with salt
        econ_crafts(x, g);    // sprint 11: timber, fiber and salt made, used and spoiled
        // The harvest comes in at the end of its season.
        if (fields && harvest) {
            g.last_harvest = g.grown;
            g.last_harvest_ratio = cap > 0.0 ? g.grown / cap : 1.0;
            g.harvest_dry = g.year_dry;
            g.harvest_flood = g.year_flood;
            g.harvest_cold = g.year_cold;
            if (g.year_seasons > 0) {
                g.harvest_rain = g.year_rain / g.year_seasons;
                g.harvest_river = g.year_river / g.year_seasons;
            }
            const double grain = g.econ.grown[economy::kGrain];
            if (world.measure_food) {
                world.receipts.grain += grain;
                world.receipts.wild += g.econ.grown[economy::kWild];
                world.receipts.fish += g.econ.grown[economy::kFish];
            }
            econ_harvest(g);  // the crop, by kind, into the store
            if (grain > 0.0) {
                g.survival.provision = Provision::Stored;
                survival_harvest(x, g, grain);
            }
            g.grown = g.grown_natural = 0.0;
            g.first_crop = false;
        }
        if (harvest) {
            g.year_rain = g.year_river = 0.0;
            g.year_rain_natural = g.year_river_natural = g.year_warm_natural = 0.0;
            g.year_seasons = 0;
            g.year_dry = g.year_flood = g.year_cold = 0.0;
        }
        survival_finish(x, g, y, w, sy);
        econ_cap(g, store_cap(g));
        if (harvest || g.way != Way::Farming) g.fed_at_harvest = g.stores / n;
        // Births and deaths.
        double dead = 0.0;
        if (g.hunger > people::kRationMargin) {
            dead = g.population * people::kHungerDeath * (g.hunger - people::kRationMargin) / (1.0 - people::kRationMargin);
            dead = std::min(dead, std::max(0.0, g.population - (s.dawn.rules.branch ? 0.0 : people::kMinGroup)));
            g.population -= dead;
            s.year_deaths += dead;
            if (g.life->on) s.dawn.counts.died += dead;
            lose_people(s, g, dead, 0.0);
        } else if (g.hunger < 0.02) {
            const double ratio = g.plots.share > 0 ? (g.plots.last_food + g.econ.transit) / n :
                                 g.way == Way::Farming ? (g.last_harvest > 0.0 ? (g.last_harvest + g.econ.transit) / n : (cap + g.econ.transit) / n)
                                                       : (cap * f.total + g.econ.transit) / n;
            double r = g.plots.share > 0 ? g.plots.mix(way_growth(g.plots.alternative), people::kGrowthFarming)
                                         : way_growth(g.way);
            // They keep a margin (the preventive check): growth slows as what
            // their land could feed per person falls toward it, and stops there.
            // Sprint 11: food that comes by trade counts as land they have, and
            // short of timber they build, and grow, more slowly.
            const double room = (realized_land(s, world, g) + g.econ.food_in + g.econ.transit) / n;
            if (g.life->on) r += dawn_growth(g, room);
            const double born = g.population * r * 0.25 * timber_growth_factor(g) * thirst_factor(g) * std::clamp((ratio - 1.0) / 0.3, 0.0, 1.0) *
                                std::clamp((room - people::kPrudentSurplus) / 0.3, 0.0, 1.0);
            g.population += born;
            s.year_births += born;
            if (g.life->on) s.dawn.counts.born += born;
        }
        if (g.hunger > society::kCrisisHunger) {
            g.econ.hungry_year = true;
            ++g.hungry_seasons;
            g.well_seasons = 0;
            anyone_hungry = true;
        } else {
            g.hungry_seasons = 0;
            g.well_seasons = std::min(g.well_seasons + 1, 20);
        }
        g.ate_recent = 0.75 * g.ate_recent + 0.25 * ration;
    }
    x.near_rock = nullptr;
    x.near_rock_idx = nullptr;
    if (harvest) aggregate_harvest(x);
    if (anyone_hungry) s.last_hunger_years = to;
    seasonal_outbreaks(x);  // Powers That Grow: plague and blight take their toll and spread

    const CrossingServices movement_services = services_of(s, world);
    world.set_crossing_services(&movement_services);
    dawn_parting(x, harvest);
    if (harvest && s.dawn.rules.branch) {
        send_voyagers(x);
    } else if (harvest) {
        // Crowded groups send some of their people to free land near by.
        // Planetwide: no cap on the groups; the land they can reach and feed on decides.
        // (Simulation Pace, path 3: an aggregate's villages too, by the same rule.)
        const size_t n_groups = s.groups.size();
        TakenLand taken = taken_land(s);  // kept as groups are founded
        for (size_t i = 0; i < n_groups; ++i) {
            Group &g = s.groups[i];
            if (g.survival.mobile() || to < g.split_look_years || crowding(s, world, g) < world.research_rules().split_crowding ||
                to - g.last_split_years < people::kSplitCooldownYears || !can_found(g, people::kSplitShare) || stay_and_grow(world, g, to))
                continue;
            if (can_work_more_land(x, g, taken.cells)) continue;
            const int target = best_land(x, g, taken, people::kSplitReach, g.population * people::kSplitShare * 1.5, false,
                                         static_cast<uint64_t>(s.season));
            if (target < 0) {
                g.split_look_years = look_again(world.seed(), g, to, std::max(g.last_split_years, g.founded_years), 1);  // planetwide: the near land rarely frees up soon
                continue;
            }
            g.last_split_years = to;
            taken.take(target);
            Group &n = found_group(x, s.groups[i], target, people::kSplitShare, to);
            settle_in_aggregate(s, world, s.groups[i], n);
            const Group copy = n;
            story_turned(x, copy);
            firsts_for(x, copy);
        }
        // Where the near land is full, pioneers go farther (sprint 7).
        send_pioneers(x);
        // Planetwide: where a seafaring people's ports are crowded, across the sea.
        send_voyagers(x);
        if (world.research_rules().fission) part_bands(x);  // research only: bands and camps, not villages
    }
    survival_moves(x);
    // The hungry leave for better land, if they can find it. (dawn_parting has weighed it, where that is on.)
    if (!s.dawn.rules.branch) {
        const size_t n_groups = s.groups.size();
        TakenLand taken = taken_land(s);  // after the bands' moves; kept as groups are founded
        for (size_t i = 0; i < n_groups; ++i) {
            Group &g = s.groups[i];
            if (g.survival.mobile() || g.hungry_seasons < people::kHungerSeasonsToMove || !can_found(g, people::kMoveShare)) continue;
            const LandYield here = worked_land(world.land(g.cell), g);
            // (An aggregate's villages weigh it as they live: by a normal season.)
            const SeasonWeather w_here = g.merged ? SeasonWeather{} : world.season_weather(g.cell, yi, s.season, from, to, s.events);
            // Living Resources: their land as they live on it now, with the kinds they hold.
            const double gather = people::kGatherAlongside * here.forage;
            const double land_here = g.plots.share > 0 ? culture_land(world, g) : g.way == Way::Farming ? here.fields * living::field_factor(world, g, g.cell) +
                                                                 here.floodplain * living::flood_factor(world, g, g.cell) + gather
                                     : g.way == Way::Herding ? here.herd * living::herd_factor(world, g, g.cell) + gather
                                                             : here.forage;
            const double now_here = land_here * season_food(here, g.way, w_here).total;
            const int target = best_land(x, g, taken, people::kMoveReach, people::kMinGroup * 2.0, !g.merged,
                                         static_cast<uint64_t>(s.season) ^ 0x55u);
            if (target < 0) continue;
            const LandYield &there = world.land(target);
            Way w = Way::Foraging;
            const double feeds = living::settle_value(s, world, g, target, &w);
            const SeasonWeather w_there = g.merged ? SeasonWeather{} : world.season_weather(target, yi, s.season, from, to, s.events);
            if (feeds * season_food(there, w, w_there).total < 1.3 * now_here * people::kMoveShare) continue;
            // Towns and Cities: no more leave than the land there feeds (a city's hungry go to many places, not one).
            const double share = std::min(people::kMoveShare, std::max(feeds, people::kMinGroup * 2.0) / g.population);
            if (!can_found(g, share)) continue;
            taken.take(target);
            const double leaving = g.population * share;
            lose_people(s, g, 0.0, leaving);
            const int32_t problem = g.problem;
            const std::string from_place = g.place;
            const double staying = g.population - leaving;
            g.hungry_seasons = 0;
            Group &m = found_group(x, s.groups[i], target, share, to);
            settle_in_aggregate(s, world, s.groups[i], m);
            m.hungry_seasons = 0;
            story_turned(x, m);
            const Vec3 at = world.grid().center(m.cell);
            // One entry per problem tells of everyone who left; the first
            // move of all is told even without one.
            Problem *pr = nullptr;
            for (Problem &p : s.problems)
                if (p.id == problem && p.record >= 0) pr = &p;
            RecordEntry *told = pr ? s.entry(pr->move_record) : nullptr;
            if (told) {
                told->after_people += m.population;
                told->text = "Hunger has driven " + people_words(told->after_people) +
                             " from their land to new places, the last to " + m.place + ".";
                told->updated_years = to;
            } else if (pr || count_kind(s, RecordKind::Moved) == 0) {
                RecordEntry e;
                e.years = to;
                e.kind = RecordKind::Moved;
                e.title = "Some leave " + from_place + " after hunger";
                e.text = people_words(m.population) + " leave " + from_place + " for " + m.place + ". " +
                         thousands(staying) + " remain in " + from_place + ".";
                e.cause = "They had gone hungry for " + thousands(people::kHungerSeasonsToMove) +
                          " seasons, and the land there promised more.";
                e.next = "The known land grows with them; the place they left has fewer mouths to feed.";
                e.has_place = true;
                e.place = at;
                e.problem = problem;
                e.after_people = m.population;
                const int32_t id = s.add(e).id;
                if (pr) pr->move_record = id;
                news::Event ev;
                ev.kind = kInterruptMove;
                ev.text = e.title;
                ev.has_place = true;
                ev.place = at;
                ev.problem = problem;
                ev.group_id = m.id;
                ev.people_id = m.people;
                ev.people = m.population;
                ev.place_name = from_place;
                notify_event(x, std::move(ev));
            }
            const Group copy = m;
            firsts_for(x, copy);
        }
    }
    world.set_crossing_services(nullptr);
    // Sprint 7: once a year the routes, the peoples and their contacts; every
    // season, what passes between peoples.
    if (harvest) yearly_peoples(x);
    if (harvest) yearly_civic(x);    // towns: water, filth, mills and the sicknesses of people
    if (harvest) yearly_industry(x);  // Phase 8: workshops, engines, lines and ships
    if (harvest) yearly_culture(x);  // knowledge travels: before the accounts close the year
    if (harvest) yearly_trade(x);  // sprint 11: accounts, specialization, seafaring, the network
    if (harvest) yearly_land(x);  // sprint 10: what came of the reshaped ground and the salt laid bare
    if (harvest) yearly_settlements(x);  // Towns and Cities: ranks, and footprints that grow and shrink
    if (harvest) yearly_keepers(x);      // those fed to remember and teach
    if (harvest) yearly_wonders(x);      // Legendary biomes: the ground they gain and lose, and what people make of them
    if (harvest) yearly_wildlife(x);     // Living ecology: the animals' year, hunting, names, and herds in the making
    if (harvest) yearly_living(x);       // Living Resources: wild kinds tamed, and crops and herds carried along trade
    if (harvest) yearly_storms(x);       // Great storms: what is remembered, what spreads, and the good rains
    if (harvest) news::summarize_capabilities(s, world, to);  // News That Scales: gather village capability spreads
    seasonal_contact(x);
    seasonal_culture(x);  // knowledge travels: the chief's stores to the hungry
    seasonal_credit(x);   // food lent against the harvest, and paid back or not
    seasonal_ground(x);  // Restless Ground: eruptions, earthquakes and their signs
    seasonal_beasts(x, harvest);  // Legendary beasts, in the few worlds that have any
    if (world.mobility.on) watch_season(s, world);  // research only
    // The next season begins: the outlook is as of its start.
    s.stormlore.hits.clear();  // (this season's)
    if (s.flame.active()) {
        const bool decision = s.finish_flame_season(family_hungry, to, world.grid().center(s.flame.branches.front().cell));
        const bool born = s.flame.branches.size() != before;
        const bool again = s.run_until == RunUntil::Decision && s.flame.elapsed == s.flame.ready &&
                           std::any_of(s.flame.branches.begin(), s.flame.branches.end(),
                                       [&](const Flame::Branch &b) { return s.can_light(b.id, true); });
        // A run to a result passes over new bands; so does the end of a watch whose goal is met.
        const bool passes_over = s.run_until == RunUntil::Result ||
                                 (s.run_until == RunUntil::Decision && s.flame.fed >= Flame::goal);
        if (decision || (!passes_over && (born || again))) {
            x.req.pause = true;
            x.req.why = !s.flame.active() ? "The flame's watch has ended"
                        : decision        ? "The Third Path is settled"
                        : born            ? "A new band has left the family that carries the flame"
                                          : "The flame can be passed on again";
            if (s.run_until == RunUntil::Event) s.run_until = RunUntil::None;
        }
    }
    if (s.run_until == RunUntil::Decision && !s.flame.active()) s.run_until = RunUntil::None;
    ++s.season;
    s.reserve_charters.erase(std::remove_if(s.reserve_charters.begin(), s.reserve_charters.end(), [&](const auto &charter) {
        return charter.until <= s.season;
    }), s.reserve_charters.end());
    s.remember(world, to);
    s.season_start_years = to;
    wildlife::season(s.wildlife, world, s.season_of_year());  // the herds that move with the seasons
    refresh_outlooks(x);
    update_problems(x);
    settle_events(x, harvest);
    seasonal_voices(x, first_weather);
    start_report(x);     // the start sprint: how a hard start's first generation went

    // Population marks.
    const double pop = s.population();
    const struct {
        uint32_t bit;
        double mark;
    } marks[] = {{kEarnedPop1k, 1000.0}, {kEarnedPop10k, 1e4}, {kEarnedPop100k, 1e5},
                 {kEarnedPop1M, 1e6},    {kEarnedPop10M, 1e7}, {kEarnedPop100M, 1e8}};
    for (const auto &m : marks)
        if (pop >= m.mark && !(s.earned & m.bit))
            award(x, m.bit,
                  sentence(who(x.species)) + " now number " + people_words(pop) +
                      ": more people means more hands, more history, and more mouths to feed.",
                  nullptr);
    // A generation without hunger anywhere.
    if (to - std::max(s.last_hunger_years, s.last_plenty_years) >= society::kPlentyYears && pop > 0.0) {
        s.last_plenty_years = to;
        award_again(x, kPlentyMana, "A generation of plenty",
                    thousands(society::kPlentyYears) + " years without hunger anywhere: a time they will remember as good.");
    }
    season_powers(x, harvest);  // Powers That Grow: towns, cities and new lands; the year's income; what the powers did
    s.season_projects(world, to, harvest, &x.species);
    s.challenges.season(s, world, to);
    season_play(x);  // Sandbox and Chronicles: the interventions followed, the resource edits' news
    s.judge_season(anyone_hungry, to);  // include weather that settled on the last season
    retire_events(x);
    if (s.run_until == RunUntil::Season) {
        x.req.step = !x.req.pause;  // (what else stopped time here gives its own reason)
        x.req.pause = true;
        s.run_until = RunUntil::None;
    }
    // The known land: the disc round the homeland grows to the opening's
    // reach; beyond it, the land round every place a group has lived.
    double far = 0.0;
    for (const Group &g : s.groups) {
        far = std::max(far, world.distance_km(world.home(), world.grid().center(g.cell)));
        know_land(s, world, g.cell);
    }
    s.known_km = std::clamp(std::max(s.known_km, far + people::kKnownMarginKm), eon::kHomelandRadiusKm, people::kMaxKnownKm);
    x.species.region_km = s.known_km;
    // The year's scores.
    if (sy == people::kSeasons - 1) {
        s.scores.push_back(score_now(s, &world, to));
        if (s.scores.size() > society::kMaxScores) s.scores.erase(s.scores.begin());
        s.chart_slices.push_back(chart_slice_now(s, to));
        if (s.chart_slices.size() > society::kMaxScores) s.chart_slices.erase(s.chart_slices.begin());
        s.year_births = s.year_deaths = s.year_food_made = s.year_food_eaten = 0.0;
        for (Group &g : s.groups) g.chart_food_made = g.chart_food_eaten = 0.0;
        ledger::remember_year(s, to);
    }
}

}  // namespace detail

void build_society_view(SocietyView &v, const Society &s, SocietyWorld &world, double now) {
    (void)now;
    // The key: the season shown, the player's weather and the people.
    uint64_t key = hash64(static_cast<uint64_t>(s.season) * 0x9E3779B97F4A7C15ull ^ static_cast<uint64_t>(s.next_event));
    key = hash64(key ^ static_cast<uint64_t>(s.next_group) << 20 ^ static_cast<uint64_t>(s.groups.size()) << 40);
    key = hash64(key ^ static_cast<uint64_t>(std::llround(s.known_km)));
    key = hash64(key ^ static_cast<uint64_t>(s.known_count) * 0x9E3779B97F4A7C15ull);
    key = hash64(key ^ static_cast<uint64_t>(s.next_river_move) * 0xD1B54A32D192ED03ull);
    // The world it was drawn from: shaped land, salt laid bare, a moved river
    // or another planet rebuild it, between seasons too.
    key = hash64(key ^ world.generation() * 0x94D049BB133111EBull);
    key = hash64(key ^ static_cast<uint64_t>(s.bridges.size()) * 0xBF58476D1CE4E5B9ull ^ static_cast<uint64_t>(s.routes.size()) << 8);
    for (const Group &g : s.groups) key = hash64(key ^ static_cast<uint64_t>(g.cell) * 31u ^ static_cast<uint64_t>(g.way));
    key |= 1u;  // never 0, the empty view's key
    if (key == v.key && !v.cells.empty()) return;
    v.key = key;
    const HexGrid &grid = world.grid();
    const Drainage &d = world.drainage();
    if (v.known_km != s.known_km || v.known_count != s.known_count || v.cells.empty()) {
        v.known_km = s.known_km;
        v.known_count = s.known_count;
        const int n = grid.cell_count();
        const double r_km = std::max(world.radius_km(), 1.0);
        const double cos_known = std::cos(std::clamp(s.known_km / r_km, 0.0, kPi));
        const Vec3 home_dir = normalize(world.home());
        v.cells.clear();
        for (int c = 0; c < n; ++c) {
            const bool in_known = c < static_cast<int>(s.known.size()) && (s.known[c] & Society::kKnown);
            if (in_known || (dot(home_dir, grid.center(c)) >= cos_known - 1e-9 && knows_cell(s, world, c)))
                v.cells.push_back(c);
        }
        v.signs.clear();
    }
    const bool new_ground = v.signs.empty();
    v.signs.resize(v.cells.size());
    // The last full season.
    const int64_t season = std::max<int64_t>(0, s.season - 1);
    const int32_t year = static_cast<int32_t>(season / people::kSeasons);
    const double from = s.season_start_years - s.season_years, to = s.season_start_years;
    v.rgba.assign(v.cells.size() * 4, 0);
    v.rivers.clear();
    // Trace occupied river cells in each direction separately. Downstream
    // towns belong to the main stem, so follow its largest incoming reach.
    const int n_cells = grid.cell_count();
    struct ViewMarkScratch {
        std::vector<uint8_t> downstream, upstream;
    };
    static const ThreadScratch<ViewMarkScratch> mark_scratch;
    ViewMarkScratch &ms = mark_scratch.get();
    ms.downstream.assign(static_cast<size_t>(n_cells), 0);
    ms.upstream.assign(static_cast<size_t>(n_cells), 0);
    std::vector<uint8_t> &downstream = ms.downstream;
    std::vector<uint8_t> &upstream = ms.upstream;
    for (const Group &g : s.groups) {
        if (g.population <= 0.0 || !d.river(g.cell)) continue;
        for (int c = g.cell; c >= 0 && d.river(c) && !downstream[static_cast<size_t>(c)]; c = d.receiver[c]) {
            downstream[static_cast<size_t>(c)] = 1;
        }
        int c = g.cell;
        while (c >= 0 && !upstream[static_cast<size_t>(c)]) {
            upstream[static_cast<size_t>(c)] = 1;
            int main = -1;
            for (int j = d.donor_offsets[c]; j < d.donor_offsets[c + 1]; ++j) {
                const int k = d.donors[j];
                if (d.river(k) && (main < 0 || d.flow_km3[k] > d.flow_km3[main])) main = k;
            }
            c = main;
        }
    }
    auto byte = [](double x) { return static_cast<uint8_t>(std::lround(std::clamp(x, 0.0, 1.0) * 255.0)); };
    const int n_view = static_cast<int>(v.cells.size());
    const int n_threads = std::max(1, parallel_threads());
    const int chunk = std::max(512, (n_view + n_threads - 1) / n_threads);
    const int n_chunks = (n_view + chunk - 1) / chunk;
    if (n_view >= 2048 && n_threads > 1) {
        std::vector<std::vector<SocietyView::River>> chunk_rivers(static_cast<size_t>(n_chunks));
        parallel_for(n_chunks, n_threads, [&](int cb, int ce) {
            for (int ci = cb; ci < ce; ++ci) {
                auto &out_r = chunk_rivers[static_cast<size_t>(ci)];
                const int b = ci * chunk;
                const int e = std::min(n_view, b + chunk);
                for (int i = b; i < e; ++i) {
                    const int c = v.cells[static_cast<size_t>(i)];
                    uint8_t *px = &v.rgba[4 * static_cast<size_t>(i)];
                    px[0] = 128;
                    px[2] = 128;
                    if (!d.land[c]) continue;
                    const SeasonWeather w = world.season_weather(c, year, season, from, to, s.events);
                    if (new_ground || d.river(c)) {
                        const int sign = world.outcrop(c, w.river).sign;
                        v.signs[static_cast<size_t>(i)] = sign < 0 ? 0 : sign == economy::kSalt ? 1 : sign - economy::kCopper + 2;
                    }
                    px[0] = byte(w.rain / 2.0);
                    if (d.river(c) || d.lake[c]) {
                        px[3] = byte((w.river - 1.5) / 1.0);
                        const int r = d.receiver[c];
                        if (r < 0) continue;
                        if (d.lake[c] && d.lake[r] && d.lake_id[c] >= 0 && d.lake_id[c] == d.lake_id[r]) continue;
                        SocietyView::River rv;
                        rv.cell = c;
                        rv.to = r;
                        rv.flow_km3 = d.flow_km3[c];
                        rv.populated = downstream[static_cast<size_t>(c)] != 0 || upstream[static_cast<size_t>(c)] != 0;
                        rv.ratio = static_cast<float>(w.river);
                        rv.passage = river_reach(d, world.elevation(), c, world.distance_km(c, r), w.river).passage;
                        out_r.push_back(rv);
                    }
                }
            }
        }, 1);
        for (auto &tr : chunk_rivers)
            v.rivers.insert(v.rivers.end(), tr.begin(), tr.end());
    } else {
        for (int i = 0; i < n_view; ++i) {
            const int c = v.cells[static_cast<size_t>(i)];
            uint8_t *px = &v.rgba[4 * static_cast<size_t>(i)];
            px[0] = 128;
            px[2] = 128;
            if (!d.land[c]) continue;
            const SeasonWeather w = world.season_weather(c, year, season, from, to, s.events);
            if (new_ground || d.river(c)) {
                const int sign = world.outcrop(c, w.river).sign;
                v.signs[static_cast<size_t>(i)] = sign < 0 ? 0 : sign == economy::kSalt ? 1 : sign - economy::kCopper + 2;
            }
            px[0] = byte(w.rain / 2.0);
            if (d.river(c) || d.lake[c]) {
                px[3] = byte((w.river - 1.5) / 1.0);
                const int r = d.receiver[c];
                if (r < 0) continue;
                // Skip interior lake-to-lake edges so river ribbons don't draw across flat lake sheets.
                if (d.lake[c] && d.lake[r] && d.lake_id[c] >= 0 && d.lake_id[c] == d.lake_id[r]) continue;
                SocietyView::River rv;
                rv.cell = c;
                rv.to = r;
                rv.flow_km3 = d.flow_km3[c];
                rv.populated = downstream[static_cast<size_t>(c)] != 0 || upstream[static_cast<size_t>(c)] != 0;
                rv.ratio = static_cast<float>(w.river);
                rv.passage = river_reach(d, world.elevation(), c, world.distance_km(c, r), w.river).passage;
                v.rivers.push_back(rv);
            }
        }
    }
    v.crossings = route_crossings(s, world);
    // The land beyond what the people know still has its rivers, at a normal flow: the player may go and see.
    if (v.natural_generation != static_cast<int64_t>(world.generation())) {
        v.natural_generation = static_cast<int64_t>(world.generation());
        v.natural = natural_rivers(grid, world.elevation(), d, world.radius_km());
    }
    std::vector<int32_t> cell_to_view(static_cast<size_t>(n_cells), -1);
    for (size_t i = 0; i < v.cells.size(); ++i) cell_to_view[static_cast<size_t>(v.cells[i])] = static_cast<int32_t>(i);
    for (const SocietyView::River &rv : v.natural) {
        if (rv.cell >= 0 && rv.cell < n_cells && cell_to_view[static_cast<size_t>(rv.cell)] < 0)
            v.rivers.push_back(rv);
    }
    // By cell, so the planet's rivers keep one order (and the view one geometry key, and no rebuild of every
    // course) while the known land grows and rivers pass from natural to known.
    std::sort(v.rivers.begin(), v.rivers.end(),
              [](const SocietyView::River &a, const SocietyView::River &b) { return a.cell < b.cell; });
    for (const Group &g : s.groups) {
        const int32_t vi = (g.cell >= 0 && g.cell < n_cells) ? cell_to_view[static_cast<size_t>(g.cell)] : -1;
        if (vi < 0) continue;
        uint8_t *px = &v.rgba[4 * static_cast<size_t>(vi)];
        const LandYield &y = world.land(g.cell);
        // Sprint 10: green below 0.75 is the share of the land a farming
        // village works; from 0.76 up, a herding camp and how fully its
        // pasture is stocked (the view draws fields and herds from it).
        if (g.way == Way::Farming && y.farm() > 0.0)
            px[1] = byte(0.75 * std::clamp(people::kFarmLabour * g.population / y.farm(), 0.3, 1.0));
        else if (g.way == Way::Herding && y.herding() > 0.0)
            px[1] = byte(0.76 + 0.24 * std::clamp(people::kHerdLabour * g.population / y.herding(), 0.3, 1.0));
        px[2] = byte(g.last_food.total / 2.0);
    }
}

ScoreSample score_now(const Society &s, double now) { return score_now(s, nullptr, now); }

ScoreSample score_now(const Society &s, const SocietyWorld *world, double now) {
    ScoreSample sc;
    sc.years = now;
    sc.population = s.population();
    sc.detailed = true;
    sc.births = s.year_births;
    sc.deaths = s.year_deaths;
    sc.food_made = s.year_food_made;
    sc.food_eaten = s.year_food_eaten;
    double poorest = 9.0, happy = 0.0, n = 0.0, res_sum = 0.0;
    culture::Known world_prac_mask;
    double prac_sum = 0.0;
    int32_t settled = 0;
    const Group *worst = nullptr;
    for (const Group &g : s.groups) {
        if (g.food_year < poorest) {
            poorest = g.food_year;
            worst = &g;
        }
        happy += g.population * std::min(g.well_seasons, 20) / 20.0;
        res_sum += g.population * std::clamp(g.food_year, 0.0, 4.0);
        n += g.population;
        if (g.survival.mobile()) {
            ++sc.bands;
        } else if (g.rank >= static_cast<int32_t>(SettlementLevel::City)) {
            ++sc.cities;
        } else if (g.rank == static_cast<int32_t>(SettlementLevel::Town)) {
            ++sc.towns;
        } else {
            ++sc.villages;
        }
        int32_t gp = 0;
        for (int p = 0; p < culture::kPractices; ++p)
            if (g.culture.uses(p)) {
                world_prac_mask.set(static_cast<size_t>(p));
                ++gp;
            }
        if (!g.survival.mobile()) {
            prac_sum += gp;
            ++settled;
        }
    }
    sc.poorest = s.groups.empty() ? 1.0 : std::clamp(poorest, 0.0, 1.5);
    sc.poorest_group = worst ? worst->id : -1;
    if (worst) sc.poorest_name = !worst->name.empty() ? worst->name : worst->place;
    sc.happiness = n > 0.0 ? happy / n : 1.0;
    sc.reserves_avg = n > 0.0 ? res_sum / n : 1.0;
    int32_t pw = 0;
    for (int p = 0; p < culture::kPractices; ++p)
        if (world_prac_mask[static_cast<size_t>(p)]) ++pw;
    sc.practices_world = pw;
    sc.practices_avg = settled > 0 ? prac_sum / settled : 0.0;
    for (const Route &r : s.routes)
        if (r.open) sc.trade += std::max(r.arrived_last, r.arrived);
    if (world && world->ready()) {
        const auto &drain = world->drainage();
        double farmed = 0.0;
        const int n_cells = world->grid().cell_count();
        struct ClearanceScratch {
            std::vector<double> acc;
            std::vector<uint8_t> seen;
            std::vector<int32_t> touched;
        };
        static const ThreadScratch<ClearanceScratch> clearance_scratch;
        ClearanceScratch &cs = clearance_scratch.get();
        if (static_cast<int>(cs.acc.size()) != n_cells) {
            cs.acc.assign(static_cast<size_t>(std::max(n_cells, 0)), 0.0);
            cs.seen.assign(static_cast<size_t>(std::max(n_cells, 0)), 0);
            cs.touched.clear();
        } else {
            for (const int32_t c : cs.touched) {
                cs.acc[static_cast<size_t>(c)] = 0.0;
                cs.seen[static_cast<size_t>(c)] = 0;
            }
            cs.touched.clear();
        }
        auto mark_clearance = [&](int32_t c, double val) {
            if (c < 0 || c >= n_cells) return;
            const size_t ci = static_cast<size_t>(c);
            if (!cs.seen[ci]) {
                cs.seen[ci] = 1;
                cs.acc[ci] = val;
                cs.touched.push_back(c);
            } else {
                cs.acc[ci] = std::max(cs.acc[ci], val);
            }
        };
        for (const Group &g : s.groups) {
            if (g.cell < 0 || g.cell >= n_cells) continue;
            const LandYield y = world->yield_with_flow(g.cell, drain.flow_km3[static_cast<size_t>(g.cell)]);
            double fields = 0.0;
            if (g.way == Way::Farming && y.farm() > 0.0)
                fields = std::clamp(people::kFarmLabour * g.population / y.farm(), 0.3, 1.0);
            farmed += fields * g.footprint();
            const double built = std::clamp((std::log1p(g.population) / std::log1p(50000.0) - 0.62) / 0.33, 0.0, 1.0);
            const double clr = std::clamp(fields * 0.88 + built * 0.44, 0.0, 0.94);
            if (clr > 0.0) {
                mark_clearance(g.cell, clr);
                for (int32_t ec : g.extent) mark_clearance(ec, clr * 0.85);
            }
        }
        sc.farmed_cells = farmed;
        const std::vector<float> &fcover = world->forest_cover();
        double forest_orig = 0.0, forest_cleared = 0.0;
        const int lim = std::min(n_cells, static_cast<int>(s.known.size()));
        const uint8_t *known_ptr = s.known.data();
        const float *f_ptr = fcover.data();
        for (int c = 0; c < lim; ++c) {
            if (known_ptr[c]) forest_orig += static_cast<double>(f_ptr[c]);
        }
        for (const int32_t c : cs.touched) {
            if (c >= 0 && c < lim && known_ptr[c]) forest_cleared += static_cast<double>(f_ptr[c]) * cs.acc[static_cast<size_t>(c)];
        }
        sc.forest_left = forest_orig > 1e-4 ? std::clamp((forest_orig - forest_cleared) / forest_orig, 0.0, 1.0) : 1.0;
    }
    return sc;
}

ChartSlice chart_slice_now(const Society &s, double now) {
    ChartSlice sl;
    sl.years = now;
    auto find_group_idx = [&](int32_t gid) -> size_t {
        const auto it = std::lower_bound(s.groups.begin(), s.groups.end(), gid,
                                         [](const Group &g, int32_t id) { return g.id < id; });
        return (it != s.groups.end() && it->id == gid) ? static_cast<size_t>(it - s.groups.begin()) : SIZE_MAX;
    };
    std::vector<double> place_trade(s.groups.size(), 0.0);
    for (const Route &r : s.routes) {
        if (!r.open) continue;
        const double amt = std::max(r.arrived_last, r.arrived);
        if (const size_t fi = find_group_idx(r.from); fi != SIZE_MAX) place_trade[fi] += amt;
        if (const size_t ti = find_group_idx(r.to); ti != SIZE_MAX) place_trade[ti] += amt;
    }
    std::vector<int32_t> pids;
    pids.reserve(s.groups.size());
    for (const Group &g : s.groups) pids.push_back(g.people);
    std::sort(pids.begin(), pids.end());
    pids.erase(std::unique(pids.begin(), pids.end()), pids.end());
    std::vector<ChartEntity> by_people(pids.size());
    std::vector<double> people_food_w(pids.size(), 0.0);
    std::vector<culture::Known> people_prac(pids.size());
    for (size_t i = 0; i < pids.size(); ++i) by_people[i].id = pids[i];
    std::vector<ChartEntity> all_places;
    all_places.reserve(s.groups.size());
    int32_t poorest_id = -1;
    double poorest_val = 9.0;
    for (size_t gi = 0; gi < s.groups.size(); ++gi) {
        const Group &g = s.groups[gi];
        if (g.food_year < poorest_val) {
            poorest_val = g.food_year;
            poorest_id = g.id;
        }
        int32_t gp = 0;
        culture::Known pmask;
        for (int p = 0; p < culture::kPractices; ++p)
            if (g.culture.uses(p)) {
                ++gp;
                pmask.set(static_cast<size_t>(p));
            }
        const double tr = place_trade[gi];
        ChartEntity pe;
        pe.id = g.id;
        pe.population = static_cast<float>(g.population);
        pe.food_year = static_cast<float>(g.food_year);
        pe.food_made = static_cast<float>(g.chart_food_made);
        pe.food_eaten = static_cast<float>(g.chart_food_eaten);
        pe.trade = static_cast<float>(tr);
        pe.practices = static_cast<float>(gp);
        all_places.push_back(pe);

        const size_t pi = static_cast<size_t>(std::lower_bound(pids.begin(), pids.end(), g.people) - pids.begin());
        ChartEntity &pp = by_people[pi];
        pp.population += static_cast<float>(g.population);
        people_food_w[pi] += g.population * std::clamp(g.food_year, 0.0, 4.0);
        pp.food_made += static_cast<float>(g.chart_food_made);
        pp.food_eaten += static_cast<float>(g.chart_food_eaten);
        pp.trade += static_cast<float>(tr);
        people_prac[pi] |= pmask;
    }
    sl.peoples.reserve(by_people.size());
    for (size_t pi = 0; pi < by_people.size(); ++pi) {
        ChartEntity pp = by_people[pi];
        pp.food_year = pp.population > 0.0f ? static_cast<float>(people_food_w[pi] / pp.population) : 1.0f;
        int32_t pc = 0;
        const culture::Known m = people_prac[pi];
        for (int p = 0; p < culture::kPractices; ++p)
            if (m[static_cast<size_t>(p)]) ++pc;
        pp.practices = static_cast<float>(pc);
        sl.peoples.push_back(pp);
    }
    // Keep up to 160 largest places plus any followed places and the lowest-reserve place.
    constexpr size_t kMaxSlicePlaces = 160;
    if (all_places.size() > kMaxSlicePlaces) {
        std::stable_sort(all_places.begin(), all_places.end(), [&](const ChartEntity &a, const ChartEntity &b) {
            const bool a_keep = a.id == poorest_id || ledger::follows(s, ledger::FollowKind::Place, a.id);
            const bool b_keep = b.id == poorest_id || ledger::follows(s, ledger::FollowKind::Place, b.id);
            if (a_keep != b_keep) return a_keep;
            return a.population > b.population;
        });
        all_places.resize(kMaxSlicePlaces);
    }
    std::sort(all_places.begin(), all_places.end(), [](const ChartEntity &a, const ChartEntity &b) { return a.id < b.id; });
    sl.places = std::move(all_places);
    return sl;
}

std::string people_label(const Society &s, const Species &species, int32_t people) {
    const People *p = s.people_of(people);
    if (p && !p->name.empty()) return "the " + p->name;
    return species.name.empty() ? std::string("the people") : "the " + species.name;
}

void begin_society(Society &s, SocietyWorld &world, const Species &species, double now, double year_years,
                   double spring_years) {
    const std::vector<Diversion> diversions = s.diversions;
    const double sea = s.sea_level_m;
    const Attention attention = s.attention;
    // What the player gave the planet before anyone lived on it (sim/craft.h).
    std::vector<ResourceEdit> endowment = std::move(s.play.edits);
    const int32_t next_edit = s.play.next_edit;
    wildlife::State animals = std::move(s.wildlife);  // the planet had them before it had people
    s = Society{};
    s.wildlife = std::move(animals);
    s.play.edits = std::move(endowment);
    s.play.next_edit = next_edit;
    s.diversions = diversions;
    s.sea_level_m = sea;
    s.stormlore.done_years = now;  // no storm that has passed already
    s.mana = society::kStartMana;
    // Where the story begins: a start the player chose scales what history
    // pays by its difficulty and opens with a larger store of mana.
    s.start_chosen = species.start_chosen;
    s.start_difficulty = species.start_difficulty;
    if (species.start_chosen) {
        s.mana_scale = start_mana_scale(species.start_difficulty);
        s.mana = start_opening_mana(species.start_difficulty);
    }
    s.season_years = std::max(1e-3, year_years) / people::kSeasons;
    // The calendar runs from the homeland's spring: the season we are in now.
    const double into = std::max(0.0, now - spring_years);
    const int64_t k = static_cast<int64_t>(std::floor(into / s.season_years));
    s.season = k % people::kSeasons;
    s.season_start_years = spring_years + static_cast<double>(k) * s.season_years;
    s.known_km = species.region_km;
    // Sprint 12 (decision 3): the tools reach the known land, and the people
    // know the plain the eons put within their reach (up to 450 km out), where
    // the first paid rain can bring the first harvest.
    if (species.plain_cell >= 0 && world.ready())
        s.known_km = std::clamp(std::max(s.known_km, world.distance_km(world.home(), species.plain) + people::kKnownMarginKm),
                                eon::kHomelandRadiusKm, people::kMaxKnownKm);
    s.attention = attention;
    s.last_hunger_years = now;
    s.last_plenty_years = now;
    // The homeland's bands: the origin and the best gathering land near it,
    // with the survival state their land asks for (sim/start.h).
    Ctx x{s, world, const_cast<Species &>(species), {}, now};
    const std::vector<OpeningBand> bands = opening_bands(world, species.origin_cell, species.start_chosen);
    // One people, for now: the first tool users (sprint 7).
    {
        People first;
        first.id = s.next_people++;
        first.founded_years = now;
        first.home = species.origin;
        s.peoples.push_back(first);
    }
    for (const OpeningBand &band : bands) {
        Group g;
        g.id = s.next_group++;
        g.cell = band.cell;
        g.way = Way::Foraging;
        g.survival = band.survival;
        g.population = band.population;
        g.stores = band.stores;
        g.founded_years = now;
        g.last_split_years = now;
        g.place = world.place_of(g.cell);
        g.name = choose_place_name(s, world, g, nullptr);
        s.names.keep(g.name);
        s.groups.push_back(g);
    }
    s.start_people = s.population();
    // Living Resources: where the wild ancestors of crops and herds live, the
    // homeland's own plant around the opening's bands.
    Vec3 middle{};
    std::vector<int32_t> band_cells;
    for (const Group &g : s.groups) {
        middle = middle + world.grid().center(g.cell) * g.population;
        band_cells.push_back(g.cell);
    }
    const int start = length(middle) > 1e-9 ? world.grid().cell_at(normalize(middle))
                                            : (species.plain_cell >= 0 ? species.plain_cell : species.origin_cell);
    living::place_ranges(s.living, world, now, start, band_cells);
    living::sync_living(s, world, now);
    // What the choice asks of them, in the record's words.
    std::string asks;
    for (const Circumstance &c : species.circumstances)
        if (c.id == "start") asks = c.text;
    RecordEntry e;
    e.years = now;
    e.kind = RecordKind::Arrival;
    e.title = "The first tool users";
    e.text = "They appear at " + place_text(species.origin) + ", " + thousands(static_cast<double>(s.groups.size())) +
             " bands of foragers, " + people_words(s.population()) + " in all, and know the land within " +
             thousands(species.region_km) + " km.";
    e.cause = species.start_chosen && !asks.empty()
                  ? asks
                  : "Rich land, forest beside open land, and water near: the world you built put them here.";
    e.next = "They carry shelter and gather food. The next season will show whether this ground can support a camp.";
    e.has_place = true;
    e.place = species.origin;
    s.add(e);
    if (species.start_chosen && species.start_difficulty >= start::kHardStart) {
        // The hard start, named on the record: what it risks and what it pays.
        RecordEntry mark;
        mark.years = now;
        mark.kind = RecordKind::Milestone;
        mark.title = "A hard start: the " + species.start_kind;
        mark.text = "You chose a place that asks a great deal of them. The record will say how the first generation went.";
        mark.cause = "Your choice at the commit. History pays " + std::to_string(static_cast<int>(std::lround(100.0 * s.mana_scale))) +
                     "% of the usual mana for what they reach, and you begin with " + detail::mana_text(s.mana) + " mana.";
        mark.next = "Only what they reach counts: the start itself earns nothing more.";
        mark.has_place = true;
        mark.place = species.origin;
        mark.open = true;
        s.start_record = s.add(mark).id;
    }
    s.known.clear();
    settle_known_land(s, world);  // planetwide: the land round the first bands
    refresh_outlooks(x);
    s.scores.push_back(score_now(s, &world, now));
    s.chart_slices.push_back(chart_slice_now(s, now));
    s.challenges.refresh(s, world);
}

ClockRequest advance_society(Society &s, SocietyWorld &world, Species &species, double now) {
    Ctx x{s, world, species, {}, now};
    if (!world.ready()) return x.req;
    world.set_wonders(s.wonders);  // (nothing, unless this world was last told of another society's)
    int guard = 0;
    for (;;) {
        // Great storms strike in their own hour, between the season's steps.
        apply_strikes(x, std::min(now, s.season_end_years()));
        if (now < s.season_end_years() || guard++ >= 512) break;
        x.now = now;
        step_season(x);
        // Stop on the season that asked for a pause; the rest follow when time runs again.
        if (x.req.pause) break;
    }
    return x.req;
}

void refresh_outlooks(Society &s, SocietyWorld &world, const Species &species, double now) {
    Ctx x{s, world, const_cast<Species &>(species), {}, now};
    refresh_outlooks(x);
}

FoodOutlook food_outlook(const Society &s, SocietyWorld &world, const Group &g) {
    Group look = g;
    update_outlook_with(s, world, s.events, look);
    return {look.food_year, culture_land(world, look)};
}

std::string food_when(const Society &s, const Group &g) {
    if (g.way != Way::Farming) return "from this season";
    const int sy = s.season_of_year();
    if (sy == people::kHarvestSeason) return "from this harvest";
    return "from the next harvest, in " + counted(seasons_to_harvest(sy), "season");
}

ToolReach tool_reach(PlayerTool tool) {
    switch (tool) {
        case PlayerTool::Rain:
        case PlayerTool::ClearSkies:
        case PlayerTool::MoveRiver:
        case PlayerTool::ShapeLand:
        case PlayerTool::RevealSalt:
        case PlayerTool::EaseGround:
        case PlayerTool::Spring:
        case PlayerTool::Pass:
        case PlayerTool::Plague:
        case PlayerTool::Blight:
        case PlayerTool::Spread:
        case PlayerTool::Resources:
            return ToolReach::KnownLand;
    }
    return ToolReach::KnownLand;
}

// --- Planetwide: the known land -------------------------------------------------------------

void know_land(Society &s, const SocietyWorld &world, int cell) {
    const int n = world.grid().cell_count();
    if (cell < 0 || cell >= n) return;
    if (s.known.size() != static_cast<size_t>(n)) settle_known_land(s, world);
    if (s.known[cell] & Society::kLived) return;
    std::vector<uint8_t> &known_mut = s.known.mut();
    std::vector<int32_t> &kr_mut = s.known_regions.mut();
    known_mut[cell] |= Society::kLived;
    const double cell_km = std::sqrt(4.0 * kPi / n) * world.radius_km();
    const int reach = static_cast<int>(std::ceil(people::kKnownMarginKm / (0.85 * cell_km))) + 1;
    for (const int c : world.rings(cell, reach)) {
        if ((known_mut[c] & Society::kKnown) || world.distance_km(cell, c) > people::kKnownMarginKm) continue;
        known_mut[c] |= Society::kKnown;
        ++s.known_count;
        const int32_t r = world.region_of(c);
        if (r >= 0 && static_cast<size_t>(r) < kr_mut.size() && kr_mut[r]++ == 0)
            s.known_region_list.push_back(r);
    }
}

void settle_known_land(Society &s, const SocietyWorld &world) {
    if (!world.ready()) return;
    const int n = world.grid().cell_count();
    if (s.known.size() != static_cast<size_t>(n)) s.known.assign(n, 0);
    s.known_count = 0;
    s.known_regions.assign(world.regions().cell_count(), 0);
    std::vector<int32_t> &kr_mut = s.known_regions.mut();
    s.known_region_list.clear();
    for (int c = 0; c < n; ++c) {
        if (!(s.known[c] & Society::kKnown)) continue;
        ++s.known_count;
        const int32_t r = world.region_of(c);
        if (r >= 0 && static_cast<size_t>(r) < kr_mut.size() && kr_mut[r]++ == 0)
            s.known_region_list.push_back(r);
    }
    for (const Group &g : s.groups) know_land(s, world, g.cell);
}

bool knows_cell(const Society &s, const SocietyWorld &world, int cell) {
    if (cell >= 0 && static_cast<size_t>(cell) < s.known.size() && (s.known[cell] & Society::kKnown)) return true;
    return world.distance_km(world.home(), world.grid().center(cell)) <= s.known_km;
}

bool knows_place(const Society &s, const SocietyWorld &world, const Vec3 &where) {
    if (world.distance_km(world.home(), normalize(where)) <= s.known_km) return true;
    if (!world.ready() || s.known_count == 0) return false;
    const int c = world.grid().cell_at(normalize(where));
    return c >= 0 && static_cast<size_t>(c) < s.known.size() && (s.known[c] & Society::kKnown);
}

bool near_known(const Society &s, const SocietyWorld &world, const Vec3 &where, double km) {
    if (world.distance_km(world.home(), normalize(where)) <= s.known_km + km) return true;
    if (!world.ready() || s.known_count == 0) return false;
    // A region with known land counts when any of it can lie within `km`:
    // its centre within `km` and a region's reach.
    const HexGrid &regions = world.regions();
    const double region_km = 0.75 * std::sqrt(4.0 * kPi / regions.cell_count()) * world.radius_km();
    const Vec3 at = normalize(where);
    // A dot product settles all but the regions right at the edge, which take
    // the exact distance (so the answer matches the distance test exactly).
    const double reach = (km + region_km) / world.radius_km();
    const double sure_in = reach > 1e-6 ? std::cos(reach - 1e-6) : 2.0;
    const double sure_out = reach + 1e-6 < kPi ? std::cos(reach + 1e-6) : -2.0;
    for (const int32_t r : s.known_region_list) {
        const Vec3 centre = normalize(regions.center(r));
        const double d = dot(at, centre);
        if (d >= sure_in) return true;
        if (d < sure_out) continue;
        if (world.distance_km(at, regions.center(r)) <= km + region_km) return true;
    }
    return false;
}

std::string out_of_reach(const Society &s, const SocietyWorld &world, PlayerTool tool, const Vec3 &where) {
    if (tool_reach(tool) == ToolReach::Planet) return "";
    // Simulation Pace: a region far from the view lives as an aggregate; bring
    // the camera near it to use a tool there (its villages are then in full).
    if (aggregates::merged_at(s, world, where))
        return "Too far from the view: bring the camera nearer to use a tool here.";
    if (s.free_play() || knows_place(s, world, where)) return "";  // Sandbox: anywhere on the planet
    switch (tool) {
        case PlayerTool::Rain:
        case PlayerTool::ClearSkies:
            return "Beyond the land the people know: the weather can be changed only where they live or travel.";
        case PlayerTool::MoveRiver:
            return "Beyond the land the people know: move a river where they live or travel.";
        case PlayerTool::ShapeLand:
            return "Beyond the land the people know: shape the ground where they live or travel.";
        case PlayerTool::RevealSalt:
            return "Beyond the land the people know: lay bare salt where they live or travel.";
        case PlayerTool::EaseGround:
            return "Beyond the land the people know: ease the ground where they live or travel.";
        case PlayerTool::Spring:
            return "Beyond the land the people know: raise a spring where they live or travel.";
        case PlayerTool::Pass:
            return "Beyond the land the people know: open or close a pass where they live or travel.";
        case PlayerTool::Plague:
        case PlayerTool::Blight:
            return "Beyond the land the people know.";
        case PlayerTool::Spread:
            return "Beyond the land the people know: let wild life spread where they live or travel.";
        case PlayerTool::Resources:
            return "Beyond the land the people know: change what the land holds where they live or travel.";
    }
    return "Beyond the land the people know.";
}

double weather_cost(const Society &s, SocietyWorld &world, WeatherTool tool, const Vec3 &where, int turn, double *people) {
    const ToolRules &r = tool_rules(tool);
    const double n = world.ready() ? people_within(s, world, normalize(where), r.radius_km) : 0.0;
    if (people) *people = n;
    return scaled_cost(r.cost, n) + (turn ? kTurnCost : 0.0);
}

bool cast_weather(Society &s, SocietyWorld &world, const Species &species, WeatherTool tool, const Vec3 &where,
                  double now, double wind_east, double wind_north, int turn) {
    const ToolRules &r = tool_rules(tool);
    if (!valid_turn(turn) || !world.ready()) return false;
    const double cost = weather_cost(s, world, tool, where, turn);
    if (!s.can_pay(cost)) return false;
    if (!out_of_reach(s, world, r.rain_mm > 0.0 ? PlayerTool::Rain : PlayerTool::ClearSkies, where).empty())
        return false;
    const double taken = s.pay(cost);
    WeatherEvent e;
    e.id = s.next_event++;
    e.tool = tool;
    e.center = normalize(where);
    e.radius_km = r.radius_km;
    e.start_years = now;
    e.end_years = now + r.years * (s.season_years * people::kSeasons);
    e.rain_mm = r.rain_mm;
    e.hold_share = r.hold_share;
    e.warm_c = r.warm_c;
    // Its echo downwind: the moisture it moved.
    WeatherEvent echo = e;
    echo.id = s.next_event++;
    echo.parent = e.id;
    if (turn) {
        // Positive is clockwise on a north-up map. Calm air uses travel's easterly fallback.
        if (std::hypot(wind_east, wind_north) < 1e-9) wind_east = 1.0;
        const double angle = turn * kTurnDegrees * kPi / 180.0;
        const double east = wind_east;
        wind_east = east * std::cos(angle) + wind_north * std::sin(angle);
        wind_north = wind_north * std::cos(angle) - east * std::sin(angle);
    }
    echo.center = travel(e.center, wind_east, wind_north, kEchoDistance * r.radius_km, world.radius_km());
    echo.hold_share = 0.0;
    echo.warm_c = 0.0;
    const int center_cell = world.grid().cell_at(e.center);
    if (r.rain_mm > 0.0 || r.hold_share < 0.0) {
        // Air that gave up its water holds less for the land downwind: a
        // share of whatever rain falls there, not a fixed amount (a wet
        // decade's echo too: its extra rain was drawn from the same air).
        echo.rain_mm = 0.0;
        echo.hold_share = r.downwind_share;
    } else {
        const double held_mm = r.hold_share * world.normal_rain(center_cell) * r.years;
        echo.rain_mm = r.downwind_share * held_mm;
    }
    // The record: what the player did, and what it answers.
    const int cell = center_cell;
    RecordEntry rec;
    rec.years = now;
    rec.kind = RecordKind::Intervention;
    const std::string place = world.land(cell).land ? world.place_of(cell) : "the sea near " + place_text(e.center);
    rec.title = std::string(r.name) + " over " + place;
    const double months = r.years * 12.0;
    const std::string paid = paid_words(s, taken);
    rec.text = r.rain_mm > 0.0
                   ? "You called " + thousands(months) + " months of rain over " + place + " (" + paid + ")."
                   : "You held back the rain over " + place + " for " + thousands(months) + " months (" + paid + ").";
    if (tool >= WeatherTool::Thaw)
        rec.text = "You called " + std::string(r.name) + " for " + thousands(months) +
                   " months over " + place + " (" + paid + ").";
    // Powers That Grow: weather over years, in words.
    if (tool == WeatherTool::WetDecade)
        rec.text = "You brought a wet decade over " + place + " (" + paid + "): a third more rain for ten years, out to " +
                   thousands(r.radius_km) + " km.";
    else if (tool == WeatherTool::DryDecade)
        rec.text = "You brought a dry decade over " + place + " (" + paid + "): a third of the rain held back for ten years, out to " +
                   thousands(r.radius_km) + " km.";
    else if (tool == WeatherTool::WarmDecade || tool == WeatherTool::ColdDecade)
        rec.text = "You brought a " + std::string(tool == WeatherTool::WarmDecade ? "warm" : "cold") + " decade over " + place + " (" +
                   paid + "): every season " + (tool == WeatherTool::WarmDecade ? "warmer" : "colder") + " by up to " +
                   "1.2 C for ten years, out to " + thousands(r.radius_km) + " km.";
    if (turn) rec.text += turn < 0 ? " You turned the wind left." : " You turned the wind right.";
    std::string answers;
    for (const Problem &p : s.problems)
        if (p.stage == ProblemStage::Warning || p.stage == ProblemStage::Crisis)
            if (world.distance_km(p.target, e.center) < r.radius_km || world.distance_km(p.center, e.center) < r.radius_km) {
                answers = problem_title(p.kind, p.place);
                rec.problem = p.id;
                break;
            }
    rec.cause = answers.empty() ? "Your choice: no warning stood there." : "To answer: " + answers + ".";
    rec.next = r.rain_mm > 0.0 || r.hold_share < 0.0
                   ? "Downwind, " + place_text(echo.center) + " will get less rain: the air has given its water here."
                   : "Downwind, " + place_text(echo.center) + " will get more rain: the water held back falls there.";
    if (r.rain_mm == 0.0 && r.hold_share == 0.0)
        rec.next = "Crops near their limit feel a degree most: cold lands gain from warmth and lose to cold; hot lands the reverse.";
    rec.has_place = true;
    rec.place = e.center;
    // Before: the people it answers (the problem's groups), or those under it.
    double people_n = 0.0, food = 0.0, outlook = 0.0, w = 0.0;
    for (const Group &g : s.groups)
        if (rec.problem >= 0 ? g.problem == rec.problem
                             : event_falloff(e, world.grid().center(g.cell), world.radius_km()) > 0.0) {
            people_n += g.population;
            food += g.food_year * g.population;
            outlook += g.harvest_outlook * g.population;
            w += g.population;
        }
    rec.has_before = w > 0.0;
    rec.before_people = people_n;
    rec.before_food_year = w > 0.0 ? food / w : 0.0;
    rec.before_harvest = w > 0.0 ? outlook / w : 0.0;
    rec.open = true;
    e.record = s.add(rec).id;
    echo.record = e.record;
    if (s.weather_traces.size() == WeatherTrace::limit) s.weather_traces.erase(s.weather_traces.begin());
    s.weather_traces.push_back({e.record, turn, tool, echo.center, {}});
    s.events.push_back(e);
    s.events.push_back(echo);
    Ctx x{s, world, const_cast<Species &>(species), {}, now};
    refresh_outlooks(x);
    return true;
}

ToolPreview preview_weather(const Society &s0, SocietyWorld &world, const Species &species, WeatherTool tool,
                            const Vec3 &where, double now, double wind_east, double wind_north, int turn) {
    ToolPreview pv;
    if (!world.ready()) return pv;
    const ToolRules &r = tool_rules(tool);
    pv.valid = true;
    pv.tool = tool;
    pv.center = normalize(where);
    if (!valid_turn(turn)) return ToolPreview{};
    pv.turn = turn;
    pv.base_cost = r.cost + (turn ? kTurnCost : 0.0);
    pv.cost = weather_cost(s0, world, tool, where, turn, &pv.people);
    pv.radius_km = r.radius_km;
    pv.years = r.years;
    pv.affordable = s0.can_pay(pv.cost);
    pv.reason = out_of_reach(s0, world, r.rain_mm > 0.0 ? PlayerTool::Rain : PlayerTool::ClearSkies, where);
    if (!pv.reason.empty()) {
        pv.valid = false;
        return pv;
    }
    // Build the event and its downwind echo without deep-copying Society, then evaluate outlooks only on affected groups.
    WeatherEvent e;
    e.id = s0.next_event;
    e.tool = tool;
    e.center = normalize(where);
    e.radius_km = r.radius_km;
    e.start_years = now;
    e.end_years = now + r.years * (s0.season_years * people::kSeasons);
    e.rain_mm = r.rain_mm;
    e.hold_share = r.hold_share;
    e.warm_c = r.warm_c;
    WeatherEvent echo = e;
    echo.id = s0.next_event + 1;
    echo.parent = e.id;
    double we = wind_east, wn = wind_north;
    if (turn) {
        if (std::hypot(we, wn) < 1e-9) we = 1.0;
        const double angle = turn * kTurnDegrees * kPi / 180.0;
        const double east = we;
        we = east * std::cos(angle) + wn * std::sin(angle);
        wn = wn * std::cos(angle) - east * std::sin(angle);
    }
    echo.center = travel(e.center, we, wn, kEchoDistance * r.radius_km, world.radius_km());
    echo.hold_share = 0.0;
    echo.warm_c = 0.0;
    const int center_cell = world.grid().cell_at(e.center);
    if (r.rain_mm > 0.0 || r.hold_share < 0.0) {
        echo.rain_mm = 0.0;
        echo.hold_share = r.downwind_share;
    } else {
        const double held_mm = r.hold_share * world.normal_rain(center_cell) * r.years;
        echo.rain_mm = r.downwind_share * held_mm;
    }
    std::vector<WeatherEvent> evs = s0.events;
    evs.push_back(e);
    evs.push_back(echo);
    const FlowChange &ef_e = world.event_flow(e);
    const FlowChange &ef_echo = world.event_flow(echo);
    const bool echoes = echo.rain_mm != 0.0 || echo.hold_share != 0.0 || echo.warm_c != 0.0;
    const auto &d = world.drainage();
    const auto &grid = world.grid();
    const double r_km = world.radius_km();
    pv.downwind = echo.center;
    double exposed = 0.0;
    for (size_t i = 0; i < s0.groups.size(); ++i) {
        const Group &a = s0.groups[i];
        const bool on_river = d.river(a.cell);
        double echo_flow = 0.0;
        if (on_river && d.flow_km3[a.cell] > 0.0) {
            echo_flow = ef_echo.at(a.cell);
            if (a.population > exposed) {
                const double change = echo_flow / d.flow_km3[a.cell];
                if (std::abs(change) >= 0.001) {
                    pv.river_group = a.id;
                    pv.river_change = change;
                    exposed = a.population;
                }
            }
        }
        const Vec3 &at = grid.center(a.cell);
        const bool here = event_falloff(e, at, r_km) > 0.0;
        const bool there = echoes && event_falloff(echo, at, r_km) > 0.0;
        const bool river_hit = on_river && (echo_flow != 0.0 || ef_e.at(a.cell) != 0.0);
        if (!here && !there && !river_hit) continue;
        Group b = a;
        if (!b.merged) update_outlook_with(s0, world, evs, b);
        const bool changed = std::fabs(b.harvest_outlook - a.harvest_outlook) > 0.005 ||
                             std::fabs(b.food_year - a.food_year) > 0.005;
        if (!here && !there && !changed) continue;
        ToolPreview::Effect fx;
        fx.group = a.id;
        fx.place = a.place;
        fx.people = a.population;
        fx.before = a.harvest_outlook;
        fx.after = b.harvest_outlook;
        fx.food_before = a.food_year;
        fx.food_after = b.food_year;
        fx.downwind = there && !here;
        fx.floods = b.outlook_flood > a.outlook_flood + 0.02;
        pv.effects.push_back(fx);
    }
    // In words: the biggest changes first.
    std::sort(pv.effects.begin(), pv.effects.end(), [](const ToolPreview::Effect &a, const ToolPreview::Effect &b) {
        return std::fabs(a.food_after - a.food_before) * a.people > std::fabs(b.food_after - b.food_before) * b.people;
    });
    double gain = 0.0, loss = 0.0;
    for (const auto &fx : pv.effects) {
        const double d_food = (fx.food_after - fx.food_before) * fx.people;
        if (d_food > 0.0) gain += d_food;
        else loss -= d_food;
    }
    if (pv.effects.empty())
        pv.summary = "No group lives under it or downwind: it would change no one's food.";
    else {
        pv.summary = gain >= 1.0 ? "About " + people_words(gain) + "'s food for a year more" : "";
        if (loss >= 1.0) pv.summary += (pv.summary.empty() ? "About " : "; about ") + people_words(loss) + "'s food for a year less";
        if (pv.summary.empty()) pv.summary = "Little change to anyone's food";
        pv.summary += ".";
    }
    world.forget_event(e.id);
    world.forget_event(echo.id);
    return pv;
}

}  // namespace societas
