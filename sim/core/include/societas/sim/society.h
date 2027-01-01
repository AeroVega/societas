#pragma once
#include "societas/sim/challenges.h"
#include "societas/sim/counting.h"
#include <array>
#include <cstdint>
#include <deque>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "societas/climate/weather.h"
#include "societas/hydrology/drainage.h"
#include "societas/sim/eon.h"
#include "societas/sim/land_tools.h"
#include "societas/sim/legends.h"
#include "societas/sim/wonders.h"
#include "societas/climate/storms.h"
#include "societas/sim/living.h"
#include "societas/sim/ledger.h"
#include "societas/sim/news.h"
#include "societas/sim/people.h"
#include "societas/sim/chronicles.h"
#include "societas/sim/crossings.h"
#include "societas/sim/modes.h"
#include "societas/sim/myths.h"
#include "societas/sim/peoples.h"
#include "societas/sim/powers.h"
#include "societas/sim/aggregates.h"
#include "societas/sim/river_tool.h"
#include "societas/sim/storm_lore.h"
#include "societas/sim/upheaval.h"
#include "societas/util/binary_io.h"
#include "societas/util/cell_once.h"
#include "societas/util/vec3.h"

namespace societas {

// Part 2 (sprints 5 and 6): the first society loop. The land feeds a people
// (sim/people.h); the weather tests them (climate/weather.h, rivers from
// hydrology/drainage.h); the game warns of trouble before it lands; the
// player answers only through the weather, with mana earned from the
// people's history; and a record keeps each crisis and each intervention as
// a chain from cause to consequence. The people never learn the player exists.
namespace society {
constexpr double kStartMana = 10.0;
constexpr double kFirstHarvestMana = 20.0;
// Part 2's speeds, years a second: from real time (a second a second, to
// watch the people and their boats at their own pace) to three decades.
// Sprint 11 (playtest) added the five below a season a second.
constexpr double kSecondYears = 1.0 / (365.25 * 86400.0);
constexpr int kSpeedCount = 10;
constexpr std::array<double, kSpeedCount> kSpeeds = {kSecondYears,          60.0 * kSecondYears,     3600.0 * kSecondYears,
                                                     86400.0 * kSecondYears, 604800.0 * kSecondYears, 0.25,
                                                     1.0,                   3.0,                     10.0,
                                                     30.0};
constexpr std::array<const char *, kSpeedCount> kSpeedNames = {"1 second/s", "1 minute/s", "1 hour/s",  "1 day/s",    "1 week/s",
                                                               "1 season/s", "1 year/s",   "3 years/s", "10 years/s", "30 years/s"};
constexpr int kSeasonSpeed = 5;   // a season a second (sprint 6's slowest)
constexpr int kDefaultSpeed = 6;  // a year a second
constexpr int kLastSpeedIndex = kSpeedCount - 1;
// Problems near each other of one kind are one problem.
constexpr double kProblemReachKm = 400.0;
// The outlook's thresholds: food for the year ahead (1 = a year's need).
constexpr double kSignsFoodYear = 1.05;   // a thin year ahead: shows on the land
constexpr double kWarningFoodYear = 0.95; // hunger ahead: rations will fall toward the crisis line
constexpr double kWarningMargin = 0.1;    // per growing season still ahead, while the crop is failing
// Hunger comes season by season (foragers live season to season; farmers
// ration their stores to the harvest), so the season under way warns too.
constexpr double kSignsRation = 0.99;     // its expected ration: a thin season
constexpr double kWarningRation = 0.95;   // hunger this season is likely
constexpr double kCrisisHunger = 0.1;   // rations below 90%: hunger has begun
constexpr int kQuietSeasonsToEnd = 4;   // a year without an issue ends a problem
constexpr double kWarnPeople = 25.0;    // fewer at risk than this, and than kWarnShare of everyone: signs only
constexpr double kWarnShare = 0.02;
constexpr double kAgainYears = 20.0;    // living through hard times again earns mana at most this often
constexpr double kReopenYears = 12.0;   // trouble of the same kind at the same place this soon continues the old story
constexpr double kQuietYears = 3.0;     // time stops at most once in this many years (the first harvest excepted)
constexpr double kPlentyYears = 25.0;   // a generation without hunger anywhere
constexpr size_t kMaxRecord = 240;
constexpr size_t kMaxScores = 400;
}  // namespace society

// --- The player's weather --------------------------------------------------------

// Powers That Grow: weather over years (a wet or dry decade, a warm or cold
// decade) on the same machinery, at dock slots 9 to 12.
enum class WeatherTool : int32_t { Rain = 0, ClearSkies = 1, Thaw = 2, Mist = 3, Monsoon = 4,
                                   WetDecade = 5, DryDecade = 6, WarmDecade = 7, ColdDecade = 8 };
constexpr int32_t kLastWeatherTool = 8;
constexpr bool long_weather(WeatherTool t) { return t >= WeatherTool::WetDecade; }
// Dock slots 2..5 are the permanent geography tools; 13 and up the powers of sim/powers.h.
constexpr int kWeatherOffset = 4;
constexpr int weather_index(int dock) { return dock > 5 ? dock - kWeatherOffset : dock; }
constexpr bool weather_dock(int dock) { return dock == 0 || dock == 1 || (dock >= 6 && dock <= kLastWeatherTool + kWeatherOffset); }
constexpr double kTurnCost = 2.0;
constexpr int kTurnDegrees = 60;
constexpr bool valid_turn(int turn) { return turn >= -1 && turn <= 1; }

struct ToolRules {
    const char *name;       // "Rain", "Clear skies"
    double cost;            // mana
    double radius_km;
    double years;           // how long it lasts
    double rain_mm;         // rain: extra rain at the centre over the whole event
    double hold_share;      // clear skies: the share of the rain held back at the centre
    double warm_c;          // clear skies: sunnier days at the centre
    double downwind_share;  // the moisture moved: rain leaves this share less rain downwind;
                            // clear skies' water held back falls downwind at this share
};
// Sprint 12 (owner's decision 3, Dec 6, 2026): each of the player's Part 2
// tools declares how far it reaches. Every current tool reaches the known land
// (the homeland and as far as the people have gone); a later tool can declare
// a wider reach without unpicking a rule shared by all.
enum class PlayerTool : int32_t { Rain = 0, ClearSkies = 1, MoveRiver = 2, ShapeLand = 3, RevealSalt = 4, EaseGround = 5,
                                  // Powers That Grow.
                                  Spring = 6, Pass = 7, Plague = 8, Blight = 9,
                                  // Living Resources.
                                  Spread = 10,
                                  // Sandbox and Chronicles: the resource editor (sim/play.h).
                                  Resources = 11 };
enum class ToolReach : int32_t { KnownLand = 0, Planet = 1 };
ToolReach tool_reach(PlayerTool tool);
class SocietyWorld;
struct Society;
// Empty when `where` is within the tool's reach; otherwise why not, for the player.
std::string out_of_reach(const Society &s, const SocietyWorld &world, PlayerTool tool, const Vec3 &where);
// Planetwide: the known land. A group lives at `cell`: the land within
// people::kKnownMarginKm of it becomes known. Whether a place is known (the
// disc or the marked cells), and whether known land lies within about `km`
// of it (by regions: coarse and cheap).
void know_land(Society &s, const SocietyWorld &world, int cell);
bool knows_place(const Society &s, const SocietyWorld &world, const Vec3 &where);
bool knows_cell(const Society &s, const SocietyWorld &world, int cell);
bool near_known(const Society &s, const SocietyWorld &world, const Vec3 &where, double km);
// Sizes the marks to the world, works out their counts and marks the land
// round every group not yet marked (a save from before the marks).
void settle_known_land(Society &s, const SocietyWorld &world);

// How far downwind a tool's echo falls, in radii of the tool.
constexpr double kEchoDistance = 3.0;
const ToolRules &tool_rules(WeatherTool tool);
// Powers That Grow: what a weather tool costs cast at `where` now: its rules'
// price scaled by the people under it (sim/powers.h), and the wind's turn.
// `people` (optional): the people it touches.
double weather_cost(const Society &s, SocietyWorld &world, WeatherTool tool, const Vec3 &where, int turn,
                    double *people = nullptr);

// A change to the weather: one the player paid for, or its echo downwind
// (the moisture it moved). Rain adds water; clear skies hold back a share of
// the rain and let the sun through.
struct WeatherEvent {
    int32_t id = 0;
    WeatherTool tool = WeatherTool::Rain;
    Vec3 center{0.0, 0.0, 1.0};
    double radius_km = 250.0;
    double start_years = 0.0, end_years = 0.0;
    double rain_mm = 0.0;      // extra rain at the centre over the event (negative: drier)
    double hold_share = 0.0;   // share of the natural rain held back at the centre
    double warm_c = 0.0;
    int32_t parent = -1;       // the player's event this one echoes downwind (-1: the player's own)
    int32_t record = -1;       // the record entry that tells its story
    // What it did so far: food gained and lost (person-years), the people it
    // reached, and whether it swelled a river into flood.
    double helped = 0.0, harmed = 0.0;
    double people_helped = 0.0, people_harmed = 0.0;
    bool flooded = false;
    bool settled = false;      // its effects are written into the record
    std::vector<int32_t> helped_groups, harmed_groups;
    bool player() const { return parent < 0; }
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// How strongly an event falls off from its centre: 1 there, 0 at its edge.
double event_falloff(const WeatherEvent &e, const Vec3 &at, double planet_radius_km);
// The share of an event that falls between two times.
double event_share(const WeatherEvent &e, double from_years, double to_years);
// How strongly an event shows now, 0 to 1: its clouds (or clear sky) while
// it lasts, and the wet (or parched) ground after.
// How much of a weather event the view shows (its clouds, and its rain on the
// ground) at era time `now_years`, with the clock running at
// `speed_years_per_s` planet years a second. The fades are 0.04, 0.12 and 0.5
// planet years, but never longer than a few seconds of play, so at the slow
// speeds (a second to a day a second) the weather still comes and goes on
// screen instead of standing still (owner decision, Dec 7, 2026: nothing the
// view animates may freeze at a slow speed). From a week a second up the fades
// are the years above.
constexpr double kEventRampSeconds = 5.0, kGroundRampSeconds = 8.0, kGroundLingerSeconds = 30.0;
double event_shown(const WeatherEvent &e, double now_years, double speed_years_per_s = 1e9);
double event_ground_shown(const WeatherEvent &e, double now_years, double speed_years_per_s = 1e9);

// --- Problems ---------------------------------------------------------------------

enum class ProblemKind : int32_t { Drought = 0, Flood = 1, Cold = 2, Crowding = 3 };
enum class ProblemStage : int32_t { Signs = 0, Warning = 1, Crisis = 2, Over = 3 };

ProblemStage group_trouble_stage(const Group &g);
constexpr int32_t kLastProblemKind = 3;
const char *problem_kind_name(ProblemKind k);  // "drought", "flood", "cold", "crowding"

struct Problem {
    int32_t id = 0;
    ProblemKind kind = ProblemKind::Drought;
    ProblemStage stage = ProblemStage::Signs;
    double began_years = 0.0, warned_years = -1.0, crisis_years = -1.0, ended_years = -1.0;
    Vec3 center{0.0, 0.0, 1.0};
    double radius_km = 0.0;
    std::vector<int32_t> groups;
    std::string place;           // the main group's place
    Vec3 target{0.0, 0.0, 1.0};  // where the weather could answer it (for floods, upstream)
    double people = 0.0;         // in its groups now
    double food_year = 1.0;      // the worst outlook among them
    double harvest_outlook = 1.0;
    double before_people = 0.0, before_food_year = 1.0;  // when the warning came
    double deaths = 0.0, left = 0.0;  // people lost to hunger, and people who left
    int32_t quiet = 0;           // checks in a row without an issue
    bool averted = false;        // it ended before hunger began
    int32_t returns = 0;         // times it came back after it seemed over
    bool alerted = false;        // it has stopped time once already
    int32_t record = -1;
    int32_t move_record = -1;    // the entry that tells of the people who left
    std::string cause;           // the physical cause, in words
    std::string advice;          // what the player could do
    int32_t cause_record = -1;   // an earlier entry it traces back to (a river moved: sprint 7)
    double kept_dry = 0.0;       // a flood: stores kept dry above the flood line (person-years, sprint 8)
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// --- The record -------------------------------------------------------------------

enum class RecordKind : int32_t {
    Arrival = 0, Named = 1, Intervention = 2, Problem = 3, Harvest = 4, Mana = 5, Settled = 6, Moved = 7, Milestone = 8,
    // Sprint 7.
    People = 9,    // a people of their own
    Contact = 10,  // two peoples meet
    Trade = 11,    // food or salt carried between peoples
    Raid = 12,     // a raid, or the warning of one
    Myth = 13,     // a story a people tells
    River = 14,    // a river moved (an intervention)
    // Sprint 9.
    War = 15,      // a war begins, goes on, ends
    // Sprint 10.
    Ground = 16,   // the player raised or lowered the ground (an intervention)
    Deposit = 17,  // salt laid bare, and its first use
    Survival = 18, // shelters, hearths, caches and seasonal survival
    // Knowledge travels.
    Culture = 19,  // a practice taken up or let go, a belief, a chief, speech parting
    // Restless Ground.
    Upheaval = 20, // a volcano stirs or erupts, the ground shakes, a summer without warmth
    // Towns and Cities.
    Settlement = 21, // a place becomes a town or a city, takes in a village, or shrinks
    // Legendary beasts (sim/legends.h).
    Beast = 22,      // what people saw, suffered or told of an animal nobody can account for
    // Great storms (sim/storm_lore.h).
    Storm = 23       // a storm that struck, what a people learned of storms, and the rains that filled their stores
};
constexpr int32_t kLastRecordKind = 23;

// One entry of the record: what happened, where, when and why, what it did
// to the people, and what it leads to, with the people before and after.
struct RecordEntry {
    int32_t id = 0;
    double years = 0.0;
    double updated_years = 0.0;
    RecordKind kind = RecordKind::Arrival;
    std::string title;
    std::string text;      // what happened
    std::string cause;     // why
    std::string effect;    // what it did to the people
    std::string next;      // what it leads to
    bool has_place = false;
    Vec3 place{0.0, 0.0, 1.0};
    bool has_before = false, has_after = false;
    double before_people = 0.0, before_food_year = 0.0, before_harvest = 0.0;
    double after_people = 0.0, after_food_year = 0.0, after_harvest = 0.0;
    int32_t problem = -1;
    bool open = false;     // still being written
    int32_t people = -1;        // the people it is about (sprint 7; -1: everyone)
    int32_t cause_record = -1;  // an earlier entry this one traces back to (a river moved decades ago)
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// --- Attention ----------------------------------------------------------------------

// How often the game stops the player (sprint 6): never, on crises, on every
// problem (the default: warnings and crises), or on every event.
enum class Attention : int32_t { Never = 0, Crises = 1, Problems = 2, Everything = 3 };
constexpr int32_t kLastAttention = 3;
constexpr bool valid_attention(int32_t value) { return value >= 0 && value <= kLastAttention; }
// What stopped (or slowed) time last.
struct Interrupt {
    double years = -1.0;
    int32_t kind = 0;      // 0 warning, 1 crisis, 2 move, 3 mana, 4 settled, 5 first harvest
    bool paused = false;   // paused (or only slowed)
    std::string text;
    bool has_place = false;
    Vec3 place{0.0, 0.0, 1.0};
    int32_t problem = -1;
    int32_t voice = -1;    // a voice from the place it is about (sprint 7)
    // News That Scales (derived, not in Interrupt::save so old saves stay compatible).
    double weight = 0.0;
    bool followed = false;
    bool acted = false;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};
enum InterruptKind : int32_t { kInterruptWarning = 0, kInterruptCrisis = 1, kInterruptMove = 2, kInterruptMana = 3,
                               kInterruptSettled = 4, kInterruptHarvest = 5,
                               // Sprint 7.
                               kInterruptPeople = 6, kInterruptContact = 7, kInterruptMyth = 8,
                               kInterruptRaidWarning = 9,  // stops time as a warning does
                               kInterruptRaid = 10,        // and as a crisis does
                               // Sprint 9.
                               kInterruptWar = 11,         // a war begins: stops time as a crisis does
                               kInterruptPeace = 12,       // and ends: as a warning does
                               // Knowledge travels.
                               kInterruptCulture = 13,     // a people takes up a practice, or a new way of deciding: stops time only for "everything"
                               // Restless Ground.
                               kInterruptUpheaval = 14,    // an eruption or an earthquake reached people: stops time as a crisis does
                               kInterruptStirring = 15 };  // a volcano stirs, a fault trembles: as a warning does

// --- The scoreboard ------------------------------------------------------------------

struct ScoreSample {
    double years = 0.0;
    double population = 0.0;
    double poorest = 1.0;    // food per person in the worst-fed group at its last harvest (1 = a year's need)
    double happiness = 1.0;  // how secure food has been: the share of the last five years people ate fully
    // Sprint 7 (Read the World): richer annual chart series (saved in appendix from save version 55).
    bool detailed = false;
    int32_t poorest_group = -1;
    std::string poorest_name;
    double births = 0.0;
    double deaths = 0.0;
    double food_made = 0.0;
    double food_eaten = 0.0;
    double reserves_avg = 1.0;  // population-weighted mean food_year (1 = 12 months)
    int32_t bands = 0, villages = 0, towns = 0, cities = 0;
    double trade = 0.0;         // total goods arrived along open routes that year
    int32_t practices_world = 0;
    double practices_avg = 0.0;
    double farmed_cells = 0.0;
    double forest_left = 1.0;   // remaining share (0..1) of natural forest across known land
};

// Per-people and per-place annual snapshot for comparing one entity against the world.
struct ChartEntity {
    int32_t id = -1;
    float population = 0.0f;
    float food_year = 1.0f;
    float food_made = 0.0f;
    float food_eaten = 0.0f;
    float trade = 0.0f;
    float practices = 0.0f;
};

struct ChartSlice {
    double years = 0.0;
    std::vector<ChartEntity> peoples;
    std::vector<ChartEntity> places;
};

// --- The world the society lives on (derived, never saved) --------------------------

// Everything worked out from saved state: the climate's normals as floats,
// the drainage, the land's yields, the year's weather and the rivers'
// answer to the player's weather. Rebuilt at the commit and on load.
class SocietyWorld {
public:
    void build(std::shared_ptr<const HexGrid> grid, const std::vector<float> &elevation, double ocean_level_m,
               double radius_km, uint64_t seed, const std::vector<uint16_t> &normal_temp,
               const std::vector<uint16_t> &normal_rain, const Vec3 &home,
               const std::vector<Diversion> &diversions = {}, const std::vector<int32_t> &salt_cells = {});
    // Sprint 12 (review A3): new salt laid bare, on the same ground: the yields
    // start again, the drainage (a whole planet's, about 60 ms at level 8) stays.
    // The same world as build() with these salt cells.
    void set_salt(const std::vector<int32_t> &salt_cells);
    bool ready() const { return grid_ != nullptr; }
    // Harvest receipts and labour assignments in the four seasons of the runner's year.
    struct FoodLedger {
        double grain = 0, wild = 0, fish = 0, herd = 0, fields = 0, other = 0;
    } receipts;
    bool measure_food = false;
    mobility::Ledger mobility;  // research only (sim/mobility.h)
    // Research only (people::ResearchRules): false, and nothing changes, for values outside the studied range.
    bool set_research_rules(const people::ResearchRules &rules) {
        if (!rules.valid()) return false;
        rules_ = rules;
        return true;
    }
    const people::ResearchRules &research_rules() const { return rules_; }
    // Unique to each build, across every simulation in the process: views
    // derived from this world key on it, so a rebuilt or different world is
    // never mistaken for the one they were made from.
    uint64_t generation() const { return generation_; }
    uint64_t road_revision() const { return road_revision_; }
    uint64_t pass_serial() const { return pass_serial_; }
    const std::vector<int32_t> &added_roads() const { return added_roads_; }
    const HexGrid &grid() const { return *grid_; }
    const Drainage &drainage() const { return drainage_; }
    // The year's prevailing wind over each cell of a coarser grid (m/s); without it, a middling breeze everywhere.
    void set_winds(std::shared_ptr<const HexGrid> coarse, std::vector<float> speed) {
        wind_grid_ = std::move(coarse);
        wind_speed_ = std::move(speed);
    }
    double wind_ms(int c) const {
        if (!wind_grid_ || wind_speed_.empty()) return 4.0;
        return wind_speed_[static_cast<size_t>(wind_grid_->cell_at(grid_->center(c)))];
    }
    const std::vector<float> &elevation() const { return elevation_; }
    // Capabilities You Can See: a cell's height above the sea, and its
    // steepest drop or rise to a neighbour in metres a kilometre.
    double height_m(int cell) const { return elevation_[static_cast<size_t>(cell)] - sea_; }
    double slope_m_per_km(int cell) const;
    double sea() const { return sea_; }
    double radius_km() const { return radius_km_; }
    uint64_t seed() const { return seed_; }
    const Vec3 &home() const { return home_; }
    double normal_temp(int c) const { return temp_[c]; }
    double normal_rain(int c) const { return rain_[c]; }
    const LandYield &land(int cell);
    struct Outcrop {
        int good = -1;       // workable material, including buried beds
        int sign = -1;       // surface evidence can disagree
        double cover = 0.0;
        double reserve = 0.0; // finite deposit reserve in mineral units (0 = unlimited/legacy)
        int32_t root = -1;    // deposit root cell (cells of one ore body share a reserve)
        bool bog = false;     // shallow low-grade bog iron
    };
    void set_ore_rule(int rule);
    int ore_rule() const { return ore_rule_; }
    void set_overburden(const Society &s);
    Outcrop outcrop(int cell, double river_ratio = 1.0);
    // Hold one immutable ore map for the parallel pass, between edits.
    // Only the river cover varies with this season's flow.
    auto outcrop_reader() {
        return [this, map = ore_rule_ >= 1 ? ore_map() : nullptr](int cell, double flow) {
            return read_outcrop(cell, flow, map.get());
        };
    }
    // What a cell would give with a river of `flow_km3` through it (sprint 7's river tool; not cached).
    LandYield yield_with_flow(int cell, double flow_km3) const;
    double distance_km(int a, int b) const;
    double distance_km(const Vec3 &a, const Vec3 &b) const;
    std::string place_of(int cell);
    // The names the player gave (a copy of the society's, kept in step by the simulation).
    void set_names(const NameBook &names) { names_ = names; }
    const NameBook &names() const { return names_; }
    // The year's weather field (cached per year); with the ground, its cold
    // summers come from the planet's great eruptions (sim/upheaval.h).
    // The storms the planet's climate makes (climate/storms.h), on the era clock; null before they are set.
    void set_storms(std::shared_ptr<const storms::Regime> regime);
    const storms::Regime *storms() const { return storms_.get(); }
    const WeatherYear &year(int32_t year_index);
    // Between seasons (one thread, no readers): keep only the latest years' fields.
    void trim_years();
    // Restless Ground: the ground the plates made, and the marks on its calendar.
    void set_ground(std::shared_ptr<const GroundMap> ground, const std::vector<GroundMark> &marks);
    void sync_ground(const std::vector<GroundMark> &marks);
    const GroundMap *ground() const { return ground_.get(); }
    // A season's weather at a cell, natural and with the player's events.
    // With `normal`, the natural part is a normal season (the outlook: what
    // anyone could expect), or `expect`'s natural part when given, and the
    // year and season don't matter.
    SeasonWeather season_weather(int cell, int32_t year_index, int64_t season, double from_years, double to_years,
                                 const std::vector<WeatherEvent> &events, bool normal = false,
                                 const SeasonWeather *expect = nullptr);
    // The river's answer to one event (annualised extra flow, km3 a year), cached.
    const FlowChange &event_flow(const WeatherEvent &e);
    void forget_event(int32_t id);
    // Cells within reach of a cell, nearest rings first.
    std::vector<int32_t> rings(int cell, int reach) const;
    void rings_into(int cell, int reach, std::vector<int32_t> &out) const;
    // Sprint 7: how slow a cell is to cross, in days on easy ground (cached),
    // and what makes it so.
    double travel(int cell);
    TravelCost travel_parts(int cell);
    // Capabilities You Can See: the roads peoples built (a road cell takes
    // culture::kRoadTravel of its days). Set from the society's roads.
    void set_roads(const std::vector<int32_t> &cells);
    size_t road_count() const { return road_count_; }
    bool road(int cell) const { return cell >= 0 && static_cast<size_t>(cell) < road_.size() && road_[cell]; }
    // The cheapest routes from many cells at once, out to `max_cost`: every
    // cell reached, its cost, the source that reaches it first (an index into
    // `sources`) and the cell it was reached from. Returns the cells reached.
    // The results stay until the next search.
    const std::vector<int32_t> &search(const std::vector<int32_t> &sources, double max_cost);
    // Serial Dawn phase only. Same scratch results as search({home}, limit).
    const std::vector<int32_t> &scout_search(int32_t home, double limit);
    double searched_cost(int cell) const { return scratch().dist[cell]; }
    int32_t searched_owner(int cell) const { return scratch().owner[cell]; }
    // Simulation Pace: searches on a worker thread. While one of these lives,
    // this thread's searches (and the results read back) use the thread's own
    // scratch space, so many threads can search the world at once; others
    // keep the shared one. Make one inside each parallel_for chunk.
    class ThreadSearch {
    public:
        explicit ThreadSearch(const SocietyWorld &world);
        ~ThreadSearch();
        ThreadSearch(const ThreadSearch &) = delete;
        ThreadSearch &operator=(const ThreadSearch &) = delete;

    private:
        const SocietyWorld *was_world_;
        void *was_scratch_;
    };
    // The cost of stepping from a cell to its neighbour (neighbour entry `e`).
    double step_cost(int from, int e);
    // From a reached cell back to its source, the source last.
    std::vector<int32_t> path_back(int cell) const;
    // Sprint 11: the same search for goods. Sea cells are closed to a source
    // that doesn't sail (`sails`, per source), and a short run under sail to
    // one that does; the results stay as for search(). With `stop_at`, the
    // search ends once that cell's days are final (the rest are left partial).
    const std::vector<int32_t> &trade_search(const std::vector<int32_t> &sources, const std::vector<uint8_t> &sails,
                                             double max_cost, int stop_at = -1);
    // A step by trade from a cell to its neighbour (entry `e`), under sail where it is sea.
    double trade_step(int from, int e, bool sail);
    // Incremental cache for build_links() (layer 0 = land, layer 1 = sea): stores the Voronoi
    // multi-source Dijkstra state and extracted surface links so quiet years are O(1) hits and
    // newly founded groups update only their local Voronoi neighborhood.
    struct TradeLinkCache {
        uint64_t world_gen = 0;
        uint64_t road_revision = 0;
        uint64_t pass_serial = 0;
        size_t road_cursor = 0;
        uint64_t services_hash = 0;
        CrossingServices services;
        std::vector<int32_t> source_cells;
        std::vector<int32_t> source_ids;
        std::vector<int32_t> source_peoples;
        std::vector<uint8_t> sails;
        std::vector<double> dist;
        std::vector<int32_t> owner;
        std::vector<int32_t> from;
        std::vector<int32_t> reached;
        std::vector<std::vector<int32_t>> owner_cells;
        struct Meet {
            double cost = 0.0;
            int32_t u = -1, v = -1;
        };
        std::unordered_map<uint64_t, Meet> best;
        std::vector<uint64_t> link_keys;
        std::vector<TradeLink> links;
        bool valid = false;
    };
    TradeLinkCache &trade_link_cache(int layer) const { return link_cache_[static_cast<size_t>(layer)]; }
    // Runs a full multi-source Voronoi trade search directly into `cache` without extra copies.
    void trade_search_into(TradeLinkCache &cache, const std::vector<int32_t> &sources,
                           const std::vector<uint8_t> &sails, double max_cost);
    // Propagates newly added sources and monotone cost reductions (new roads, bridges, ferries)
    // into an existing Voronoi cache, returning cells whose distance improved and owners affected.
    void trade_search_incremental(TradeLinkCache &cache, const std::vector<int32_t> &new_indices,
                                  const std::vector<int32_t> &cheaper_cells,
                                  const std::vector<int32_t> &sources, const std::vector<uint8_t> &sails,
                                  double max_cost, std::vector<int32_t> &dirty_cells,
                                  std::vector<uint8_t> &affected_owners);
    // The way between two cells over land only, in days (-1: none within 80 days).
    struct LandWay {
        double days = -1.0;
    };
    LandWay land_way(int from, int to);
    // River crossings (sim/crossings.h). The search for goods charges a crossing where a path
    // goes in from one bank of a river and out to the other. `services` holds the ferries and
    // bridges of the network being searched (none: fords and raft crossings only).
    void set_crossing_services(const CrossingServices *services) {
        services_ = services;
        crossing_days_.reset(grid_ ? static_cast<size_t>(grid_->cell_count()) : 0);
    }
    void warm_edge_cross_mask() const { ensure_edge_cross_mask(); }
    // How a river can be crossed at a river cell, and the days it takes.
    CrossingKind crossing_kind(int cell, const CrossingServices *services) const;
    double crossing_days(int cell, CrossingKind kind) const;
    // Days added to a step between two neighbouring cells that crosses a river (0 where it does not).
    double crossing_extra(int from, int to) const;
    // The crossings along a path's land edges, in path order.
    std::vector<RiverCrossing> crossings_along(const std::vector<int32_t> &path, const std::vector<TravelMode> &modes,
                                               const CrossingServices *services) const;
    // Planetwide: the region (a cell of the level-kRegionLevel grid, about
    // 220 km across on an Earth-sized planet) a cell lies in (cached).
    int32_t region_of(int cell) const;
    const HexGrid &regions() const;
    // Planetwide: the landmass a land cell belongs to (cells joined over
    // land, lakes included; -1 for the sea), worked out once per world.
    int32_t landmass(int cell) const;
    bool shore_across(int cell) const;  // a coast with another landmass near (culture::kNearShoreKm)
    // Planetwide: the sea between a port and new land. From `from` (a land
    // cell on a coast) out over open water to `max_days` under sail: every
    // land cell where a boat can come ashore (a dry cell beside water the
    // search reached), its days at sea, and the sea cell it was reached from.
    // The results stay until the next search (shared with search()).
    struct Landfall {
        int32_t cell = -1, from = -1;
        double days = 0.0;
    };
    std::vector<Landfall> sea_reach(int from, double max_days);
    // Planetwide: a landmass's area in km2 (worked out with the landmasses).
    double landmass_km2(int32_t id) const;
    // Precomputed natural forest cover per cell (0 for ocean or <= 1e-4), built lazily per generation.
    const std::vector<float> &forest_cover() const;
    // Powers That Grow (sim/powers.h). Great springs: extra flow at a cell,
    // carried down to the sea, set once after build() (sync_powers); and the
    // share of a dry district's field water their drawn-down wells take.
    void set_springs(const std::vector<std::pair<int32_t, double>> &springs);
    double spring_draw(int cell) const;
    double spring_draw_with(int cell, int extra_spring) const;  // as if a spring rose at `extra_spring` too
    const std::vector<std::pair<int32_t, double>> &springs() const { return springs_; }
    // Passes: a factor on a district's days to cross (1: none).
    void set_passes(const std::vector<std::pair<int32_t, float>> &factors);
    const std::vector<std::pair<int32_t, float>> &passes() const { return pass_list_; }
    // Legendary beasts: where people keep away, as a factor on the days to cross, land or sea (sorted by
    // cell; more than 1), and how good each cell is for each kind (worked out once for this ground).
    void set_shunned(const std::vector<std::pair<int32_t, float>> &factors);
    const std::vector<std::pair<int32_t, float>> &shunned() const { return shun_list_; }
    const legends::Habitats &habitats();
    // Legendary biomes: what each cell offers each kind (worked out once for this ground).
    const wonders::Lands &wonder_lands();
    // And the ground each region holds now, for whatever reads the land: set when it is made, loaded or changes.
    void set_wonders(const wonders::State &st);
    uint64_t wonder_serial() const { return wonder_serial_; }  // changes with it
    int wonder_kind(int cell) const { return wonder_of_.empty() ? -1 : wonder_of_[static_cast<size_t>(cell)] - 1; }  // -1: none
    double wonder_hold(int cell) const { return wonder_of_.empty() ? 0.0 : wonder_hold_[static_cast<size_t>(cell)] / 255.0; }
    double wonder_near(int cell, int kind) const;  // the most of a kind on the cell or beside it, 0 to 1
    // Sandbox and Chronicles: the resource editor's changes to natural sources
    // (sim/modes.h), by cell, sorted. The yields start again; the drainage stays.
    void set_sources(std::vector<std::pair<int32_t, SourceEdit>> sources);
    const SourceEdit *source(int cell) const;
    const std::vector<std::pair<int32_t, SourceEdit>> &sources() const { return sources_; }
    // Puts other sources under `cells` for a look ahead, and returns those that were there. Whoever
    // looks puts them back: nothing else may read the land meanwhile, and no cache is told.
    std::vector<std::pair<int32_t, SourceEdit>> swap_sources(std::vector<std::pair<int32_t, SourceEdit>> sources,
                                                             const std::vector<int32_t> &cells);

private:
    people::ResearchRules rules_;  // the game's own, unless a research run says otherwise
    std::shared_ptr<const HexGrid> wind_grid_;
    std::vector<float> wind_speed_;
    std::vector<std::pair<int32_t, SourceEdit>> sources_;
    std::vector<std::pair<int32_t, double>> springs_;
    std::vector<float> pass_;                          // per cell, empty: none
    std::vector<std::pair<int32_t, float>> pass_list_;
    std::vector<float> shun_;                          // per cell, empty: none
    std::vector<std::pair<int32_t, float>> shun_list_;
    std::shared_ptr<const storms::Regime> storms_;
    // The cyclone rain of the seasons lately asked for (mm a cell; storms::Regime::storm_rain), kept so that
    // the many threads of a season's pass need no lock. A copied world starts with none.
    struct StormRain {
        int64_t index = 0;
        std::shared_ptr<const std::vector<float>> mm;
    };
    struct RainCache {
        std::mutex mu;
        std::map<int64_t, std::unique_ptr<StormRain>> by_index;
        std::atomic<const StormRain *> last{nullptr};
        std::future<void> ahead;  // the next season's storms and rain, being worked out on another thread
        int64_t ahead_index = 0;
    };
    struct RainCacheHolder {
        std::unique_ptr<RainCache> p = std::make_unique<RainCache>();
        RainCacheHolder() = default;
        RainCacheHolder(RainCacheHolder &&) noexcept = default;
        RainCacheHolder &operator=(RainCacheHolder &&) noexcept = default;
        RainCacheHolder(const RainCacheHolder &) {}
        RainCacheHolder &operator=(const RainCacheHolder &) {
            p = std::make_unique<RainCache>();
            return *this;
        }
        RainCache *operator->() const { return p.get(); }
    } rains_;
    const StormRain &storm_rain(int64_t index);
    CellOnce<storms::Spot> spot_, basin_spot_;  // where a cell, and its river's catchment, sit in the storms' grid
    // What this season's cyclones move a place's rain by, as a share of its normal season's rain, and the
    // spread its years keep (docs/weather.md, "One budget of rain"). Where no cyclone is ever expected and none
    // came: 0, and `cv` untouched.
    double storm_departure(const storms::Spot &at, int64_t index, double normal_season_mm, double &cv);
    std::shared_ptr<const legends::Habitats> habitats_;
    std::shared_ptr<const wonders::Lands> wonder_lands_;
    std::vector<uint8_t> wonder_of_, wonder_hold_;     // per cell, empty: none
    uint64_t wonder_serial_ = 0, wonder_state_ = 0;    // (the wonders::State it was last given)
    double sail_days(int c) const;                     // a sea or great lake cell under sail
    mutable std::vector<double> landmass_km2_;
    mutable std::vector<float> forest_cover_;
    mutable uint64_t forest_cover_gen_ = 0;
    const CrossingServices *services_ = nullptr;
    mutable CellOnce<double> crossing_days_;  // by river cell, for the services set
    // Cached river-crossing side per directed edge (2 bits per neighbor slot: 0=none, 1=source, 2=dest).
    // Depends only on drainage_ and grid_, built lazily once per world generation.
    mutable std::vector<uint16_t> edge_cross_mask_;
    mutable uint64_t edge_cross_gen_ = 0;
    void ensure_edge_cross_mask() const;
    inline double crossing_extra_edge(int from, int slot, int to) const {
        const uint32_t code = (static_cast<uint32_t>(edge_cross_mask_[static_cast<size_t>(from)]) >> (2 * slot)) & 3u;
        if (code == 0u) return 0.0;
        const int cell = code == 2u ? to : from;
        return crossing_days_.get(static_cast<size_t>(cell), [&] { return crossing_days(cell, crossing_kind(cell, services_)); });
    }
    std::map<int, double> overburden_;
    int ore_rule_ = 2;  // 0: legacy 155 km cube hash, 1: geological provinces, 2: and beds deep enough for districts
    // Phase 8: what ore_rule 2 holds, against rule 1 (sized for villages of hundreds, emptied in years by districts).
    static constexpr double kDeepBeds = 40.0, kDeepBog = 10.0;
    struct OreCell {
        int8_t good = -1;
        int8_t sign_kind = -1;
        uint8_t flags = 0;  // 1: bog iron
        float grade = 0.0f;
        float depth_m = 0.0f;
        float reserve = 0.0f;
        int32_t root = -1;
    };
    struct OreMap {
        std::vector<OreCell> cells;
    };
    struct OreCache {
        std::mutex mu;
        std::shared_ptr<const OreMap> map;
        std::atomic<const OreMap *> fast{nullptr};
    };
    struct OreCacheHolder {
        std::unique_ptr<OreCache> p = std::make_unique<OreCache>();
        OreCacheHolder() = default;
        OreCacheHolder(OreCacheHolder &&) noexcept = default;
        OreCacheHolder &operator=(OreCacheHolder &&) noexcept = default;
        OreCacheHolder(const OreCacheHolder &o) {
            std::lock_guard<std::mutex> lk(o.p->mu);
            p->map = o.p->map;
            p->fast.store(p->map.get(), std::memory_order_release);
        }
        OreCacheHolder &operator=(const OreCacheHolder &o) {
            if (this == &o) return *this;
            std::shared_ptr<const OreMap> copy;
            {
                std::lock_guard<std::mutex> lk(o.p->mu);
                copy = o.p->map;
            }
            std::lock_guard<std::mutex> lk(p->mu);
            p->map = std::move(copy);
            p->fast.store(p->map.get(), std::memory_order_release);
            return *this;
        }
        void clear() const {
            std::lock_guard<std::mutex> lk(p->mu);
            p->fast.store(nullptr, std::memory_order_release);
            p->map.reset();
        }
    } ore_cache_;
    std::shared_ptr<const OreMap> ore_map();
    const OreMap *ore_map_ptr();
    Outcrop read_outcrop(int cell, double river_ratio, const OreMap *map);
    uint64_t generation_ = 0;
    uint64_t road_revision_ = 0;
    uint64_t pass_serial_ = 0;
    std::vector<int32_t> added_roads_;
    mutable std::array<TradeLinkCache, 2> link_cache_;
    std::shared_ptr<const HexGrid> grid_;
    std::vector<float> elevation_;
    double sea_ = 0.0, radius_km_ = 6371.0;
    uint64_t seed_ = 0;
    NameBook names_;
    Vec3 home_{0.0, 0.0, 1.0};
    std::vector<float> temp_, rain_;
    std::vector<int32_t> salt_cells_;  // sprint 10: salt laid bare (sorted)
    std::shared_ptr<const HexGrid> regions_;  // planetwide: the coarse grid of regions
    mutable std::vector<int32_t> region_;     // per cell, its region (-2: not yet asked)
    mutable std::vector<int8_t> shore_across_;  // per cell: -1 not yet looked, else 0 or 1
    mutable std::vector<int32_t> landmass_;   // per cell, its landmass (empty: not yet worked out)
    std::shared_ptr<const GroundMap> ground_;  // Restless Ground
    std::vector<GroundMark> ground_marks_;
    Drainage drainage_;
    // Simulation Pace (path 1): every cache below may be read from many
    // threads at once (the season's parallel passes); each fills a cell or an
    // entry once, whichever thread asks first, with the same value.
    CellOnce<LandYield> land_;
    // Per cell (filled when first asked): where it and its river's
    // catchment sit in the weather grid.
    CellOnce<WeatherPoint> point_, basin_point_;
    // The years' weather fields, by year (cleared with the ground; trimmed by
    // trim_years() between seasons, never while anyone reads).
    struct YearCache {
        std::mutex mu;
        std::map<int32_t, std::unique_ptr<WeatherYear>> by_index;
        std::atomic<const WeatherYear *> last{nullptr};
    };
    // A copied world starts with no years' fields (they are worked out again, the same).
    struct YearCacheHolder {
        std::unique_ptr<YearCache> p = std::make_unique<YearCache>();
        YearCacheHolder() = default;
        YearCacheHolder(YearCacheHolder &&) noexcept = default;
        YearCacheHolder &operator=(YearCacheHolder &&) noexcept = default;
        YearCacheHolder(const YearCacheHolder &) {}
        YearCacheHolder &operator=(const YearCacheHolder &) {
            p = std::make_unique<YearCache>();
            return *this;
        }
        YearCache *operator->() const { return p.get(); }
    } years_;
    void clear_years();
    struct EventFlows {
        std::shared_mutex mu;
        std::map<int32_t, FlowChange> by_id;
    };
    struct EventFlowsHolder {
        std::unique_ptr<EventFlows> p = std::make_unique<EventFlows>();
        EventFlowsHolder() = default;
        EventFlowsHolder(EventFlowsHolder &&) noexcept = default;
        EventFlowsHolder &operator=(EventFlowsHolder &&) noexcept = default;
        EventFlowsHolder(const EventFlowsHolder &o) { p->by_id = o.p->by_id; }
        EventFlowsHolder &operator=(const EventFlowsHolder &o) {
            if (this != &o) {
                p = std::make_unique<EventFlows>();
                p->by_id = o.p->by_id;
            }
            return *this;
        }
        EventFlows *operator->() const { return p.get(); }
    } event_flow_;
    CellOnce<float> travel_;
    void forget_travel(size_t cell);
    // Derived geography only. World copies and reloads can start cold.
    struct ScoutRoutes {
        struct Step { double cost; int32_t cell, from; };
        struct Tree { uint64_t revision; double limit; std::vector<Step> steps; };
        uint64_t revision = 0;
        size_t steps = 0;
        std::vector<uint64_t> changed;
        std::unordered_map<int32_t, Tree> trees;
        std::deque<int32_t> fifo;
        ScoutRoutes() = default;
        ScoutRoutes(const ScoutRoutes &) {}
        ScoutRoutes &operator=(const ScoutRoutes &) { clear(); return *this; }
        void clear() {
            trees.clear();
            fifo.clear();
            changed.clear();
            steps = revision = 0;
        }
    } scouts_;
    std::vector<uint8_t> road_;      // per cell: a road crosses it
    size_t road_count_ = 0;
    // The last search, per cell: its cost (infinity where not reached), the
    // source that reached it and the cell it was reached from; and the cells
    // reached. Only the reached cells are ever other than clear.
    struct SearchScratch {
        void clear_reached();
        std::vector<double> dist;
        std::vector<int32_t> owner, from, reached;
        void fit(size_t n);  // clear, `n` cells long
    };
    mutable SearchScratch scratch_;  // the shared one
    SearchScratch &scratch() const;  // this thread's (see ThreadSearch)
    double cell_km_ = 28.0;          // the mean distance between neighbouring cells
    const WeatherPoint &point(int cell);
    const WeatherPoint &basin_point(int cell);
};

// --- Part 2's state (saved) ---------------------------------------------------------

// Each bit is one season that met the promise. Completed ribbons stay in the save.
struct Promises {
    static constexpr int duration = 5 * people::kSeasons;
    static constexpr int goals[] = {18, 4, 8};
    static constexpr const char *names[] = {"Bread for all", "Put down roots", "Many fires"};
    static constexpr double gift = 10.0;
    static bool valid(int i) { return i >= 0 && i < 3; }

    int32_t current = -1;
    int32_t elapsed = 0;
    int32_t tried = 0;
    int32_t kept = 0;
    uint32_t seasons[3] = {};
    int32_t first_event = 0;
    double food[3] = {};  // net person-months grown by our weather, including its echoes
    bool earned_bonus(int i) const { return (kept & (1 << i)) && food[i] >= 1.0; }
    double target = 0.0;
    int32_t origin = -1;

    bool active() const { return current >= 0 && elapsed < duration; }
    bool available(int i) const { return valid(i) && !active() && !(tried & (1 << i)); }
    int hits(int i) const;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int32_t next_record);
};

// Recent weather casts retain the first affected place and the group's
// identity separately. A band can leave, and a new one can occupy its site.
struct WeatherTrace {
    static constexpr size_t limit = 6;
    struct Change {
        int32_t group = -1, cell = -1;
        double population = 0.0;
        std::string place;
        double local = 0.0, downwind = 0.0;  // person-months of production
    };
    int32_t record = -1;
    int32_t turn = 0;
    WeatherTool tool = WeatherTool::Rain;
    Vec3 downwind;
    std::vector<Change> changes;
    void credit(const Group &g, bool echo, double months);
};

// When the food a cast changes is first counted, in era years: food is counted as a season ends, and a
// farmer's only in the growing seasons. -1 when no one lives under it or downwind, or its events are over.
double first_food_count(const Society &s, const HexGrid &grid, double planet_radius_km, int32_t record);

// How a community's current mouths compare with its ordinary production and
// trade when weather-added food (WeatherTrace / credit_events) stops. Derived
// from saved state; never adds a dependency meter or cast penalty.
struct FoodExposure {
    double ordinary_food = 0.0;            // annual production in normal weather without player weather (person-years)
    double trade_food = 0.0;               // smoothed annual food arriving by trade and transit (person-years)
    double ordinary_total = 0.0;           // ordinary_food + trade_food
    double weather_local_months = 0.0;     // recent signed local weather-added food (person-months)
    double weather_downwind_months = 0.0;  // recent signed downwind weather impact (person-months)
    double stores_years = 0.0;             // current reserves per person (years)
    double ordinary_gap = 0.0;             // max(0, population - ordinary_total)
    double cushion_years = 0.0;            // ordinary years reserves cushion before falling to 9 months/person
    double rain_ends_years = -1.0;         // when active wet player weather touching this group ends (-1 if none)
    int32_t downwind_harmed = -1;          // downwind neighbor with largest recent weather loss (-1 if none)
    double downwind_loss_months = 0.0;     // signed person-months lost by that neighbor (< 0 when harmed)
    bool rain_supported = false;           // recent weather added meaningful food here
    bool exposed = false;                  // rain_supported && ordinary_total < population
};
double ordinary_food(SocietyWorld &world, const Group &g);
FoodExposure food_exposure(const Society &s, const Group &g, double ordinary_food, double now_years);
FoodExposure food_exposure(const Society &s, SocietyWorld &world, const Group &g, double now_years);

// One flame, one generation. A branch keeps its founding site, even
// when it leaves or vanishes. Group IDs increase in order of founding.
struct Flame {
    static constexpr int duration = 25 * people::kSeasons;
    static constexpr int goal = 90;
    static constexpr int share_goal = 3;
    static constexpr double reward = 12.0;
    int shared() const;

    // The Third Path compares one two-year window with the better of two
    // forecasts. Freeze the benchmark when accepted. Never run lookahead on a tick.
    static constexpr int horizon = 2 * people::kSeasons;
    struct Trial {
        int32_t forecast = -1, start = 0, meals = 0, record = -1;
        Vec3 site{};
        std::string place;  // the first potential new camp, if one appeared in the forecast
        bool running() const { return forecast >= 0 && record < 0; }
        int score() const;
        void save(ByteWriter &w) const;
        bool load(ByteReader &r, const Society &s);
    } trial;
    bool new_camp() const;
    static constexpr double need = 0.8;
    struct Branch {
        int32_t id, parent, cell, born;
        double population;
        std::string place;
        int32_t hungry = 0, carried = 0;
    };
    std::vector<Branch> branches;
    int32_t bearer = -1, elapsed = 0, ready = 0, fed = 0, origin = -1, verdict = -1;
    bool active() const { return !branches.empty() && elapsed < duration && verdict < 0; }
    double need_for(int id) const { return id == bearer && active() ? need : 1.0; }
    int index(int id) const;
    void include(const Group &g, int parent, int born);
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells, const Society &s);
};

// A generation remembers who shared the fire. The old agreement can
// outlive its watch and run alongside the next one. Only ordinary trade
// routes carry the food. The first delivery is remembered separately.
struct SharedFire {
    std::vector<int32_t> homes;
    int64_t ends = 0;
    int32_t source = -1, record = -1, from = -1, to = -1, route = -1;
    int32_t gifts = 0;
    double sent = 0, arrived = 0;
    std::vector<int32_t> path;  // first journey, even if the trade route later disappears
    std::string sender, receiver;
    double first_sent = 0, first_arrived = 0;
    bool active(int64_t season) const { return homes.size() >= 2 && season < ends; }
    bool member(int id) const;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells, const Society &s);
};

struct GreatPerson {
    int32_t group, cell, calling;
    int64_t born;
    std::string name, place;
    int32_t taught = 0;
    int64_t age(int64_t season) const { return (season - born) / people::kSeasons; }
    static constexpr int lifetime = 72;
    static constexpr double reach_km = 600.0;
};

// What time has been let run to. A run to a result or a decision passes over everything but a
// crisis (news.cpp, notify_event). Saved in the byte that once held only
// "run to the next event" (0 or 1).
enum class RunUntil : uint8_t {
    None = 0,      // ordinary time: news that matters stops it
    Event = 1,     // at top speed, the next event that may stop time
    Result = 2,    // an act the player made shows whether it held (modes.h, Watch)
    Decision = 3,  // Carry the flame: something for the player to decide, or the watch's end
    Season = 4,    // this season's end; news stops time as it ordinarily does
};
constexpr int32_t kLastRunUntil = 4;

struct Society {
    struct ReserveCharter {
        int64_t until = 0;
        int32_t record = -1;
        std::vector<int32_t> members;
    };
    std::vector<ReserveCharter> reserve_charters;
    Aggregates aggregates;  // Simulation Pace, path 3: regions far from the view (sim/aggregates.h; not saved)
    bool trade_lens = false;
    static constexpr int reserve_charter = 20, trade_lens_instrument = 21, pilot = 22, bridgewright = 23;
    enum ProjectKind {
        HarvestFeast = 24, MarketTruce, TradeFair, CensusRoll, RiverWatcher, LongerForecast, Seismograph,
        FloodStair, StoneCircle, Beacon, BridgeNames, SharedGrainHouse, Pilgrimage,
        MarriageAlliance, SeedFleet, WaterCouncil, CommonHarbour, TideCharts, RefugeCompact,
        OrchardKeeper, KeeperOfWeights, NamesOfDead, SeedExchange, SacredGrove, SpringInspection, BridgeAid, SettlementAtlas
    };
    struct AcumenProject {
        int32_t kind = -1, site = -1, a = -1, b = -1, record = -1;
        int64_t started = 0;
        int32_t reading = 0;
    };
    struct CensusDistrict {
        int32_t id = -1, cell = -1;
        double population = 0.0, reserves = 0.0;
        std::string name;
    };
    std::vector<AcumenProject> projects;
    std::vector<CensusDistrict> census;
    int64_t census_season = -1;
    struct AtlasSite {
        int32_t cell = -1;
        uint8_t features = 0;  // settlement, road, coast, ruin
        std::string name;
    };
    enum AtlasFeature : uint8_t { AtlasHome = 1, AtlasRoad = 2, AtlasCoast = 4, AtlasRuin = 8 };
    std::vector<AtlasSite> atlas;
    int64_t atlas_season = -1;
    std::vector<AtlasSite> survey_atlas(const HexGrid &grid, const std::vector<float> &elevation) const;
    void save_atlas(ByteWriter &w) const;
    bool load_atlas(ByteReader &r, int cells);
    struct ProjectPlan {
        bool ready = false;
        int32_t a = -1, b = -1;
        std::string text;
    };
    const AcumenProject *project(int kind) const;
    ProjectPlan plan_project(int32_t id, int kind) const;
    static const char *project_name(int kind);
    static bool landmark_kind(int kind);
    ProjectPlan plan_work(int32_t id, int kind) const;
    ProjectPlan plan_craft(int32_t id, int kind) const;
    bool season_craft(AcumenProject &p, SocietyWorld &world, double now, bool harvest, Species *species);
    bool active_project(int kind, int32_t group) const;
    bool common_measure(int32_t a, int32_t b) const;
    bool season_work(AcumenProject &p, SocietyWorld &world, double now, bool harvest, Species *species);
    void begin_project(int32_t id, int kind, const HexGrid &grid, double now);
    bool market_truce(int32_t a, int32_t b) const;
    void survey_districts();
    void season_projects(SocietyWorld &world, double now, bool harvest, Species *species = nullptr);
    void save_projects(ByteWriter &w) const;
    bool load_projects(ByteReader &r, int cells, bool before_people);
    challenges::Board challenges;
    int32_t acumen = 0;
    // Sandbox and Chronicles (sim/modes.h, save version 50): how this world is
    // played, and what that play has followed and earned. Every paid command
    // asks can_pay and pays through these, so a mode's rules hold wherever a
    // command executes.
    PlayMode mode = PlayMode::Unchosen;
    ModesState play;
    bool observing = false;  // watched, not managed (PlaytestAid::Observe): how the view is used, so neither saved nor hashed
    ModeRules rules() const { return mode_rules(mode, observing); }
    bool free_play() const { return !rules().pays; }
    bool can_pay(double cost) const { return free_play() || mana >= cost - 1e-9; }
    double pay(double cost);  // takes the Mana (none in Sandbox); returns what was taken
    bool can_pay_acumen(int n) const { return free_play() || acumen >= n; }
    void pay_acumen(int n) {
        if (!free_play()) acumen -= n;
    }
    void save_play(ByteWriter &w) const;
    bool load_play(ByteReader &r, int cells, uint32_t version);
    void save_charts(ByteWriter &w) const;
    bool load_charts(ByteReader &r);
    std::vector<GreatPerson> lives;
    static constexpr int reward = 2;
    static constexpr int options = SettlementAtlas + 1;
    static constexpr bool is_birth(int i) {
        return (i >= 0 && i < 3) || (i >= 5 && i <= 7) || (i >= 10 && i < 20) || i == pilot || i == bridgewright;
    }
    static constexpr int cost(int i) {
        if (i == LongerForecast || i == SettlementAtlas) return 4;
        if (i == StoneCircle || i == Beacon || i == MarriageAlliance || i == SeedFleet || i == WaterCouncil) return 4;
        if (i == BridgeNames || i == SharedGrainHouse || i == CommonHarbour) return 5;
        if (i == NamesOfDead || i == SeedExchange || i == SpringInspection) return 2;
        if (i >= FloodStair) return 3;
        if (i == reserve_charter || i == pilot || i == bridgewright || i == RiverWatcher || i == Seismograph) return 3;
        return is_birth(i) || i == trade_lens_instrument || i == MarketTruce || i == TradeFair || i == CensusRoll ? 2 : 1;
    }
    static int calling_practice(int i);
    static std::string calling_work(int i);       // what a Great Person of this calling teaches, in words
    static std::string next_name(size_t lives);   // the name the next one born will have
    static bool charter_candidate(const Group &g);
    std::vector<int32_t> charter_members(int32_t group) const;
    void save_acumen_works(ByteWriter &w) const;
    bool load_acumen_works(ByteReader &r, bool before_people);
    static int envoy_options(const Contact &c);
    int inspiration_options(const Group &g, const People *p, int missions) const;
    bool can_inspire(int id, int choice) const;
    void inspire(int id, int choice, const HexGrid &grid, double now);
    static constexpr int peace_council_cost = 8;
    static bool ready_for_peace_council(const Contact &war);
    int peace_council_target(int32_t war_record) const;
    bool hold_peace_council(int32_t war_record, SocietyWorld &world, Species &species, double now);
    void remember(SocietyWorld &world, double now);
    void save_appendix(ByteWriter &w) const;
    void save_finds(ByteWriter &w) const;
    bool load_finds(ByteReader &r, int cells);
    // Planetwide (save version 29): the known land's marks, each group's next
    // look for new land, and each people's voyages.
    void save_reach(ByteWriter &w) const;
    bool load_reach(ByteReader &r, int cells);
    void save_lives(ByteWriter &w) const;
    bool load_lives(ByteReader &r, int cells);
    // Towns and Cities (save version 30): each group's name, rank, roles and footprint, and the
    // names the player gave regions, volcanoes and faults.
    NameBook names;
    void save_towns(ByteWriter &w) const;
    bool load_towns(ByteReader &r, int cells, uint32_t version);
    void save_bridges(ByteWriter &w) const;
    bool load_bridges(ByteReader &r, int cells);
    SharedFire shared_fire;
    Flame flame;
    bool can_light(int id, bool pass) const;
    void light(int id, bool pass, const Vec3 &at, double now);
    bool finish_flame_season(bool hungry, double now, const Vec3 &home);
    Promises promises;
    std::vector<WeatherTrace> weather_traces;
    void save_traces(ByteWriter &w) const;
    bool load_traces(ByteReader &r, int cells);
    void begin_promise(int i, double now);
    void judge_season(bool hungry, double now);
    const RecordEntry *bread_rescue() const;
    // A single local river gauge. A completed high-water season earns the
    // improved reading; inspection itself never changes this state.
    int32_t gauge_cell = -1;
    int64_t gauge_first_season = 0;
    bool gauge_improved = false;
    bool gauge_active = false;
    double gauge_last_flow = 1.0;
    double gauge_expected_flow = 1.0;
    bool gauge_high_water() const {
        return gauge_active && (gauge_last_flow > 1.5 || (gauge_improved && gauge_expected_flow > 1.5));
    }
    double mana = 0.0;
    // The people's calendar: seasons since it began; season % 4 is 0 to 2
    // while the crops grow, the harvest ends season 2, and 3 is the lean season.
    int64_t season = 0;
    double season_start_years = 0.0;
    double season_years = 0.25;   // a quarter of the planet's year
    bool cultivation = false;      // the first harvest has taught them to sow
    double first_harvest_years = -1.0;
    struct Find { int32_t people, cell, good; };
    std::vector<Find> finds;
    // Phase 4: cumulative extraction per worked deposit root cell (saved at v60).
    struct OreDrawn {
        int32_t cell = -1;
        int32_t good = -1;
        float drawn = 0.0f;
        uint8_t stage = 0;  // 0: fresh, 1: deepening shafts told, 2: exhausted told
    };
    std::vector<OreDrawn> ore_drawn;
    uint8_t ore_rule = 2;   // 0: legacy 155 km cube hash (pre-v60 saves), 1: geological provinces, 2: deeper beds (v70)
    std::vector<Group> groups;
    int32_t next_group = 0;
    double known_km = eon::kHomelandRadiusKm;  // the known disc round the homeland (to people::kMaxKnownKm)
    // Planetwide (saved in the appendix): the known land beyond the disc, per
    // cell: within people::kKnownMarginKm of every place a group has lived
    // (kLived). It only grows. The player's tools reach the disc and these.
    enum : uint8_t { kKnown = 1, kLived = 2 };
    std::vector<uint8_t> known;
    int32_t known_count = 0;              // cells marked known (derived): views key on it
    std::vector<int32_t> known_regions;   // marked cells in each region (derived; SocietyWorld::region_of)
    std::vector<int32_t> known_region_list;  // the regions with any (derived, in the order first marked)
    std::vector<WeatherEvent> events;
    int32_t next_event = 0;
    std::vector<Problem> problems;  // open ones, and ended ones until their story is told
    int32_t next_problem = 0;
    std::vector<RecordEntry> record;
    int32_t next_record = 0;
    // Mana from history: what has been earned once, and counts.
    uint32_t earned = 0;            // bits of kEarned*
    int32_t hard_times_survived = 0;
    double last_hunger_years = 0.0; // the last time anyone went hungry
    double last_plenty_years = 0.0; // the last generation-of-plenty award
    double last_again_years = -1e9; // the last award for coming through hard times again
    std::vector<ScoreSample> scores;
    std::vector<ChartSlice> chart_slices;  // Sprint 7: per-people/per-place annual comparison series (save v55+)
    double year_births = 0.0;
    double year_deaths = 0.0;
    double year_food_made = 0.0;
    double year_food_eaten = 0.0;
    Attention attention = Attention::Problems;
    RunUntil run_until = RunUntil::None;
    bool news_never_stops = false;  // a playtester's switch (PlaytestAid::NoStops): not saved
    Interrupt interrupt;
    // Where the story begins (sim/start.h). A start the player chose scales
    // the mana milestones earn by its difficulty (1 at the easiest start, up
    // to 2 at the hardest) and adds a larger opening store; a hard start is
    // named on the record and tells a founding story if the first generation
    // comes through a lean time.
    bool start_chosen = false;
    double start_difficulty = 0.0;
    double mana_scale = 1.0;
    double start_people = 0.0;       // the opening bands' people
    int32_t start_record = -1;       // the record's mark of the start
    bool start_reported = false;     // how the first generation went has been told
    double sea_level_m = 0.0;       // the sea at the commit: the rivers run to it
    std::vector<Diversion> diversions;  // changed river courses (sprint 7's river tool)
    // Sprint 7: the peoples, the contacts between them, and the marks of what
    // happened on the land.
    std::vector<People> peoples;
    int32_t next_people = 0;
    std::vector<Contact> contacts;
    std::vector<Mark> marks;
    // Sprint 9: the land each people works, worked out each season (derived,
    // not saved: a loaded game works it out for its first snapshot).
    LandUse land;
    std::vector<int64_t> land_key;  // not saved: what `land` was worked out from (Simulation Pace: unchanged, it is kept)
    double route_years = -1.0;      // when the routes were last worked out
    std::vector<Myth> myths;
    legends::State legends;  // Legendary beasts (save version 62)
    wonders::State wonders;  // Legendary biomes (save version 67)
    counting::Accounts accounts;  // technology web Phase 6: who owes whom (save version 68)
    civic::State civics;          // Phase 7: sicknesses and their courses (save version 69)
    industry::State industry;     // Phase 8: lines laid and what has been told (save version 70)
    storm_lore::State stormlore;  // Great storms (save version 65): what they did, and what people know of them
    void save_storms(ByteWriter &w) const { stormlore.save(w); }
    int32_t next_myth = 0;
    std::vector<Voice> voices;      // the chronicles: the latest voices, oldest first
    int32_t next_voice = 0;
    std::vector<RecurringVoice> recurring_voices;
    std::vector<RiverMove> river_moves;
    int32_t next_river_move = 0;
    // Sprint 10: the ground the player reshaped, and salt laid bare.
    std::vector<LandEdit> land_edits;
    int32_t next_land_edit = 0;
    std::vector<Deposit> deposits;
    int32_t next_deposit = 0;
    // Sprint 11: the trade network (worked out once a year), the routes goods
    // take along it, and a storm spell forced on every sea crossing (tests and captures).
    std::vector<TradeLink> links;
    std::vector<Route> routes;
    // The bridges peoples built over rivers (save version 31).
    std::vector<Bridge> bridges;
    // Capabilities You Can See (save version 32). The roads peoples built,
    // one per cell, in the order they were laid; and where each capability
    // was first used: one entry per capability and cell, in the order it
    // came (the knowledge view draws its fronts and dates from these).
    struct Road {
        int32_t cell = -1, people = -1;
        float years = 0.0f;
    };
    std::vector<Road> roads;
    struct FirstUse {
        int32_t cell = -1, people = -1;
        int16_t practice = 0;
        float years = 0.0f;
    };
    std::vector<FirstUse> first_uses;
    static constexpr size_t kMaxFirstUses = 400000;
    // The Chronicle's permanent annals (save version 59, docs/technology-web.md phase 2):
    // typed history of discoveries, spread, lapses and century-long refusals.
    std::vector<culture::Annal> annals;
    static constexpr size_t kMaxAnnals = 32768;
    // Derived, not saved: per cell, the capabilities logged there (bit per
    // practice) and whether a road crosses it; rebuilt when the sizes differ.
    std::vector<culture::Known> first_use_bits;
    std::vector<uint8_t> road_at;
    size_t first_use_bits_count = 0, road_at_count = 0;
    // Derived, not saved: per region / people, which practices already have an arrival or refusal annal.
    std::vector<culture::Known> annal_region_bits;
    std::vector<culture::Known> annal_refused_bits;
    std::vector<culture::Known> annal_people_bits;
    size_t annals_indexed = 0;
    void save_capabilities(ByteWriter &w) const;
    bool load_capabilities(ByteReader &r, int cells);
    void save_annals(ByteWriter &w) const;
    bool load_annals(ByteReader &r, int cells);
    void save_phase4(ByteWriter &w) const;
    bool load_phase4(ByteReader &r, int cells, uint32_t version);
    int32_t next_route = 0;
    double storm_until = -1.0;
    double links_years = -1.0;      // when the network was last worked out (-1: never)
    // Restless Ground (sim/upheaval.h): eased and held events and what was told
    // of them, when each people was last struck, and the latest events (for the view).
    std::vector<GroundMark> ground_marks;
    std::vector<std::pair<int32_t, double>> upheaval_hits;
    std::vector<Upheaval> recent_upheavals;
    // Powers That Grow (save version 34, sim/powers.h): the year's income and
    // all earned so far; each new land reached (a cell on it; the homeland's
    // first); great springs, passes, plagues and blights, and the places a
    // plague struck, spared another until the year given.
    double income_year = 0.0, income_total = 0.0;
    std::vector<int32_t> lands_reached;
    std::vector<Spring> springs;
    std::vector<Pass> passes;
    std::vector<Outbreak> outbreaks;
    int32_t next_outbreak = 0;
    std::vector<std::pair<int32_t, double>> spared;
    int32_t land_serial() const { return next_land_edit + (passes.empty() ? 0 : passes.back().record + 1); }
    void save_powers(ByteWriter &w) const;
    bool load_powers(ByteReader &r, int cells, uint32_t version);
    // A Ledger for a Growing World (sim/ledger.h): the places and peoples the
    // player follows (saved, version 33), and each year's populations for the
    // ledger's growth columns (derived: a loaded game starts without them).
    std::vector<ledger::Follow> follows;
    std::vector<ledger::PastYear> past;
    void save_follows(ByteWriter &w) const;
    bool load_follows(ByteReader &r);
    // News That Scales (sim/news.h, save version 35): per-kind overrides,
    // rarity history, and the live feed with decade/regional summaries.
    news::State news;
    void save_news(ByteWriter &w) const;
    bool load_news(ByteReader &r);
    // Living Resources (sim/living.h, save version 36): the wild ranges, the
    // first tamed of each kind, and (in the section) each group's kinds.
    living::State living;
    dawn::State dawn;  // The Dawn of Peoples (sim/dawn.h): empty in every ordinary world
    void save_dawn(ByteWriter &w) const;  // after everything else, and only in an experimental world
    bool load_dawn(ByteReader &r, int cells);
    wildlife::State wildlife;  // Living ecology: the planet's animals, and people's dealings with them (sim/wildlife.h)

    double population() const;
    const People *people_of(int32_t id) const;
    People *people_of(int32_t id);
    int32_t year_index() const { return static_cast<int32_t>(season / people::kSeasons); }
    int season_of_year() const { return static_cast<int>(season % people::kSeasons); }
    double season_end_years() const { return season_start_years + season_years; }
    const Group *group(int32_t id) const;  // by id (a binary search: ids increase along `groups`)
    Group *group(int32_t id);
    const Problem *problem(int32_t id) const;
    RecordEntry *entry(int32_t id);
    RecordEntry &add(RecordEntry entry);
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);  // as save() wrote it: the current version
    // Game files put climate, plates and the command log between these two sections.
    void save_body(ByteWriter &w) const;
    bool load_body(ByteReader &r, int cells);
    // `version`: the save version the bytes were written by (Simulation::kOldestSaveVersion or later).
    bool load_appendix(ByteReader &r, int cells, bool before_people, uint32_t version, std::string &error);
};

enum EarnedBit : uint32_t {
    kEarnedFirstHarvest = 1u << 0,
    kEarnedRiver = 1u << 1,
    kEarnedBeyond = 1u << 2,
    kEarnedPop1k = 1u << 3,
    kEarnedPop10k = 1u << 4,
    kEarnedPop100k = 1u << 5,  // Powers That Grow: each order of magnitude of people
    kEarnedPop1M = 1u << 6,
    kEarnedHardTimes = 1u << 7,
    // Sprint 7.
    kEarnedPeople = 1u << 8,
    kEarnedTrade = 1u << 9,
    kEarnedMyth = 1u << 10,
    // Powers That Grow.
    kEarnedPop10M = 1u << 11,
    kEarnedPop100M = 1u << 12,
    kEarnedTown = 1u << 13,
    kEarnedCity = 1u << 14,
    kEarnedGreatCity = 1u << 15,
};
struct ManaTrigger {
    uint32_t bit;
    double mana;
    const char *title;
};
// The moments in the people's history that earn mana, and how much.
const std::vector<ManaTrigger> &mana_triggers();
constexpr double kHardTimesAgainMana = 5.0;  // living through hard times again
constexpr double kPlentyMana = 5.0;          // a generation without hunger anywhere

// --- Running the society -------------------------------------------------------------

// What the society asks of the clock after a step.
struct ClockRequest {
    bool pause = false;
    bool slow = false;   // to a year a second, if faster
    int32_t result = -1;  // the pause is a RunUntil::Result's: the followed act's record entry
    bool step = false;    // the pause is a RunUntil::Season's
    std::string why;      // the pause is Carry the flame's: what there is to decide
};

// Starts Part 2's society at the species' arrival: the homeland's bands, the
// calendar from the homeland's spring, mana and the normals.
void begin_society(Society &s, SocietyWorld &world, const Species &species, double now_years, double year_years,
                   double spring_years);

// Advances the society to `now_years`, season by season. Returns what the
// clock should do (pause, slow) for the events that happened.
ClockRequest advance_society(Society &s, SocietyWorld &world, Species &species, double now_years);

// Works out every group's outlook again, as of now (after the weather was
// changed from outside the season's step: tests and tools).
void refresh_outlooks(Society &s, SocietyWorld &world, const Species &species, double now_years);

// The player's weather: refused (false) without the mana. The core adds its
// echo downwind (`wind_east`, `wind_north`: the prevailing wind there, m/s).
bool cast_weather(Society &s, SocietyWorld &world, const Species &species, WeatherTool tool, const Vec3 &where,
                  double now_years, double wind_east, double wind_north, int turn = 0);

// What a tool would do if cast at `where` now, for the preview: each group it
// reaches, its harvest outlook before and after, and the echo downwind.
struct ToolPreview {
    int turn = 0;
    // Largest community whose river is affected by the downwind weather,
    // including places outside both circles. Independent of food forecasts.
    int32_t river_group = -1;
    double river_change = 0.0;
    bool valid = false;
    WeatherTool tool = WeatherTool::Rain;
    Vec3 center{0.0, 0.0, 1.0};
    Vec3 downwind{0.0, 0.0, 1.0};
    double cost = 0.0, radius_km = 0.0, years = 0.0;
    double base_cost = 0.0, people = 0.0;  // Powers That Grow: the rules' price, and the people it touches
    bool affordable = false;
    std::string reason;    // why it can't be cast here (sprint 12: beyond its reach); then not valid
    std::string summary;   // the expected effect in words
    struct Effect {
        int32_t group = -1;
        std::string place;
        double people = 0.0;
        double before = 1.0, after = 1.0;  // the coming harvest relative to normal
        double food_before = 1.0, food_after = 1.0;  // food for the year ahead
        bool downwind = false;
        bool floods = false;  // the river would flood
    };
    std::vector<Effect> effects;
};
// How much food a group can expect in the year ahead with the land as it is now, in years of its need
// (Group::food_year, as refresh_outlooks would set it), and how many people its land could feed.
struct FoodOutlook {
    double food_year = 0.0, feeds = 0.0;
};
FoodOutlook food_outlook(const Society &s, SocietyWorld &world, const Group &g);
// When a change to a group's land starts to count in that food, in words.
std::string food_when(const Society &s, const Group &g);
ToolPreview preview_weather(const Society &s, SocietyWorld &world, const Species &species, WeatherTool tool,
                            const Vec3 &where, double now_years, double wind_east, double wind_north, int turn = 0);

// What the view draws of the society (derived): the known land's soil
// water, fields, crops and floods for the last season (texture G, four bytes
// a cell: water and crops at 128 when normal), and its rivers.
struct SocietyView {
    uint64_t key = 0;             // changes when anything below does
    double known_km = -1.0;       // the cells below are the known land at this reach
    int32_t known_count = -1;     // and across all discovered colonies (s.known)
    std::vector<int32_t> cells;   // the known land's cells
    std::vector<uint8_t> signs;  // visible weathering only, indexed like cells
    std::vector<uint8_t> rgba;    // four bytes per cell above
    struct River {
        int32_t cell = -1, to = -1;
        float flow_km3 = 0.0f;    // in a normal year
        bool populated = false;  // a settlement lies upstream or downstream on this river
        float ratio = 1.0f;       // the last season's flow, relative to normal
        RiverPassage passage = RiverPassage::Dry;
    };
    std::vector<River> rivers;       // the known land's rivers, then the natural rivers of the land beyond
    std::vector<River> natural;      // every river at a normal flow, kept for rivers on unknown land
    int64_t natural_generation = -1;  // the world `natural` was drawn from
    // River crossings (sim/crossings.h): where the open routes cross a river, and the bridges peoples built.
    std::vector<RouteCrossing> crossings;
};
void build_society_view(SocietyView &view, const Society &s, SocietyWorld &world, double now_years);
void refresh_trade_geography(Society &s, SocietyWorld &world, const Species &species, double now);

// The three dials, now (plus the richer annual series when world is supplied).
ScoreSample score_now(const Society &s, double now_years);
ScoreSample score_now(const Society &s, const SocietyWorld *world, double now_years);
ChartSlice chart_slice_now(const Society &s, double now_years);
// A people by name: "the Tavi", or the species' own name for the first people.
std::string people_label(const Society &s, const Species &species, int32_t people);

// Sprint 11: storms close every sea crossing until `until_years` (tests and captures).
void close_the_sea(Society &s, double until_years);

}  // namespace societas
