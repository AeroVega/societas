#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

class FineRelief;
class HexGrid;
struct ReliefLimits;

class SocietyWorld;
struct Society;
struct Species;
struct Group;

// Powers That Grow: mana that keeps coming as the world grows, prices that
// follow what a power touches, and powers at a civilization's scale. Every
// power still changes only physical conditions; what people make of them is
// theirs, and each has a cost someone else pays.
//
// Earning. History's one-time moments (society.h's mana_triggers) now run on
// with the world: each order of magnitude of people, the first town, city
// and great city, and each new land of continental size the people reach.
// Beside them, a steady income each year follows the scoreboard: how many
// people the world holds, how well its poorest tenth eat and how secure food
// has been (never how much it suffers). The income grows with the world's
// people as the price of a power grows with its target's, so the share of
// the world a player can touch stays about the same from a few villages to
// millions.
//
// Prices. A power's price is its base price times cost_scale(people it
// touches): 1 over an empty land or a camp, about 3.4 over a town of
// 100,000, 8 over a province of a million.
//
// The new powers (dock indices after the five weather tools and four land
// tools; the long weather uses the weather tools' machinery, society.h):
//   - a wet or dry decade, a warm or cold decade (WeatherTool 5 to 8);
//   - raise a great spring: deep water rises in a district and runs down to
//     the sea as a river, drawing down the wells of the dry land around it;
//   - open or close a mountain pass: a rockfall cleared or brought down
//     changes how slow a high, rough district and its ring are to cross;
//     traders, settlers and raiders all use what it opens;
//   - plague on one place: a sickness that kills, carried along its trade
//     links and to its near neighbours, weaker at each step, leaving those it
//     struck spared from another for a lifetime;
//   - blight on one place's crops: a share of the farmers' crop lost for six
//     seasons, carried to farms near by and along links.
// Facts first: great karst springs flow 20 to 100 m3/s (the largest on Earth,
// the Dumanli in Turkey, about 50 m3/s; 2 km3 a year is 63 m3/s). Pandemics
// killed a sixth to a half of the cities they reached (the Plague of Justinian,
// the Black Death) and fewer in the dispersed countryside; they followed trade
// roads and sea lanes. A blight (the potato blight of the 1840s, wheat rusts)
// takes a large share of one crop over a few seasons and spreads from field to
// field and with seed.
namespace powers {
// Prices.
constexpr double kScalePeople = 5000.0;
constexpr double kScaleExponent = 0.4;
// Earning.
constexpr double kIncomeRate = 0.3;          // mana a year at kScalePeople people doing well
constexpr double kIncomeFloor = 0.4;         // the share of the income paid however badly people eat
constexpr double kNewLandKm2 = 1.0e6;        // a landmass at least this large is a new land when reached
constexpr double kNewLandMana = 20.0;
// The dock's indices (the view arms tools by index; society.h's weather tools
// 0, 1 and 6 to 12, the river 2, the land 3 and 4, easing the ground 5).
constexpr int kSpringTool = 13;
constexpr int kPassTool = 14;
constexpr int kPlagueTool = 15;
constexpr int kBlightTool = 16;
constexpr int kSpreadTool = 17;  // Living Resources: let a wild plant or herd spread (sim/living.h)
constexpr int kLastTool = 17;
// Raise a spring.
constexpr double kSpringCost = 30.0;
constexpr double kSpringKm3 = 2.0;           // a year: a great karst spring, a river at once
constexpr double kSpringDrawKm = 220.0;      // the wells it draws down, within this of it
constexpr double kSpringDraw = 0.12;         // dry fields' water lost at the spring itself (falls off to none)
constexpr double kSpringDryMm = 900.0;       // only where the rain is under this
constexpr double kSpringStreamKm3 = 0.5;     // and no river larger than this runs there already (a stream may)
constexpr size_t kMaxSprings = 24;
// Open or close a pass.
constexpr double kPassCost = 35.0;
constexpr double kPassOpen = 0.35;           // the days to cross the pass's districts, opened
constexpr double kPassClosed = 3.0;          // and closed
constexpr double kPassMinDays = 2.5;         // only where a district is this slow to cross, at least
constexpr size_t kMaxPasses = 24;
constexpr double kPassReachKm = 450.0;       // the preview looks for villages this far either side
constexpr double kPassViewKm = 700.0;        // where one would matter is looked for among the places this near the view
constexpr size_t kPassPlaces = 40;           // the largest of them, this many
constexpr double kPassWayDays = 40.0;        // over ways no longer than this
// Plague and blight.
constexpr double kPlagueCost = 30.0;
constexpr double kBlightCost = 20.0;
constexpr int kSickSeasons = 4;              // a place is sick this long after it is struck
constexpr double kPlagueDeaths[kSickSeasons] = {0.07, 0.05, 0.03, 0.01};  // shares of a village, season by season
// Measured on the planetwide save (7.5 million people, 2,200 places): at
// 0.35 along links, 0.2 to neighbours and a fade of 0.75 a plague reached
// 1,291 places and killed 935,000, because each case passed it to more than
// one other. These keep a plague to a region: a handful of places, a few
// dozen at most, and never more than kMaxHops steps from where it began.
constexpr double kSpreadLink = 0.15;         // a season's chance along a link of no days
constexpr double kSpreadLinkDays = 25.0;     // which falls by e every this many days
constexpr double kSpreadNear = 0.08;         // a season's chance to a neighbour within kNearKm
constexpr double kNearKm = 140.0;
constexpr double kHopFade = 0.55;            // each step from the first place weaker by this
constexpr int kMaxHops = 3;                  // and none further than this many steps
constexpr double kSparedYears = 60.0;        // struck once, spared another plague this long
constexpr int kBlightSeasons = 6;
constexpr double kBlightLoss = 0.45;         // of a blighted farm's crop
constexpr double kFollowYears = 20.0;        // a spring's or a pass's story is told this long after
}  // namespace powers

// The price of a power over `people`, relative to its base.
double cost_scale(double people);
// A price: the base times the scale, to a tenth of a mana.
double scaled_cost(double base, double people);
// The people a circle reaches, each group weighted by how strongly (full
// within the inner half of the radius).
double people_within(const Society &s, SocietyWorld &world, const Vec3 &center, double radius_km);

// The year's income from how well the world is doing: population, the
// poorest tenth's food (food for the year ahead) and how secure food has been.
struct Income {
    double mana = 0.0;          // a year
    double people = 0.0;
    double poorest = 1.0;       // food for the year ahead of the worst-fed tenth (1: a year's)
    double secure = 1.0;        // the share of the last five years people ate fully
    double wellbeing = 1.0;     // what of the full income they earn, kIncomeFloor to 1
};
Income world_income(const Society &s);

// A great spring the player raised.
struct Spring {
    int32_t cell = -1;
    double years = 0.0;
    double km3 = powers::kSpringKm3;
    int32_t record = -1;
    bool told = false;           // its later story is in the record
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

// A pass opened or closed. The latest at a district rules it.
struct Pass {
    int32_t cell = -1;
    bool open = true;
    double years = 0.0;
    int32_t record = -1;
    bool told = false;
    bool crossed = false;        // opened, and goods have gone through it since
    std::vector<int32_t> cells;  // the district and its ring
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells, uint32_t version);
};

// A plague or a blight, from the place the player struck to every place it reached.
enum class OutbreakKind : int32_t { Plague = 0, Blight = 1 };
struct Outbreak {
    int32_t id = 0;
    OutbreakKind kind = OutbreakKind::Plague;
    int32_t origin = -1;         // the group first struck
    Vec3 center{0.0, 0.0, 1.0};
    std::string place;
    double start_years = 0.0, end_years = -1.0;  // -1: still running
    int32_t record = -1;
    struct Case {
        int32_t group = -1;
        int32_t from = -1;       // the group it came from (-1: the first)
        int64_t season = 0;      // the season it struck
        int32_t hop = 0;         // steps from the first place
        double people = 0.0;     // when struck
        double toll = 0.0;       // the dead (plague) or the food lost (blight, person-years)
    };
    std::vector<Case> cases;
    double toll = 0.0;
    bool active() const { return end_years < 0.0; }
    const Case *case_of(int32_t group) const;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// What a power would do here, now, before it is paid for (springs, passes,
// plague and blight; the long weather previews as the weather does).
struct PowerPlan {
    int tool = -1;
    bool valid = false;
    bool open = true;            // a pass: open (true) or close
    std::string reason;          // why not here
    int32_t cell = -1;
    Vec3 center{0.0, 0.0, 1.0};
    double radius_km = 0.0;
    double base_cost = 0.0, cost = 0.0, people = 0.0;
    bool affordable = false;
    std::string name;            // the power and its place: "A great spring in the dry hills of Tavi"
    std::string summary;
    std::vector<int32_t> cells;  // drawn on the land: the new river's course, the pass's districts
    struct Effect {
        int32_t group = -1;
        std::string place;
        double people = 0.0;
        double before = 0.0, after = 0.0;  // what it feeds / days / people
        double chance = 1.0;     // plague and blight: the chance it is struck in the first season
        bool loses = false;      // pays the cost (drawn wells, struck, a longer way)
        std::string note;        // a line of its own, in words
    };
    std::vector<Effect> effects;
    // Living Resources: the kind let spread, and the range it comes from (sim/living.h).
    int32_t kind = -1, source = -1;
};

// The high or rough country a pass is for, and the districts one at `c` would take in.
bool pass_ground(SocietyWorld &world, int c);
std::vector<int32_t> pass_cells(SocietyWorld &world, int c);

// The ways between places that a pass at `cell` would shorten (or a rockfall lengthen) most: their days by
// land now and after (-1: none within 80 days). At most three.
struct PassWay {
    int32_t a = -1, b = -1;      // groups
    double before = -1.0, after = -1.0;
};
std::vector<PassWay> pass_ways(const Society &s, SocietyWorld &world, int cell, const std::vector<int32_t> &cells, bool open);

// Where a pass would bring two places nearer each other, the most worthwhile first: at most `most`,
// among the larger places around `center`.
struct PassSite {
    int32_t cell = -1;
    int32_t a = -1, b = -1;
    double before = -1.0, after = -1.0;
    double worth = 0.0;
    std::vector<int32_t> cells;
};
std::vector<PassSite> pass_sites(const Society &s, SocietyWorld &world, const Vec3 &center, size_t most);

// Cuts an opened pass through the ridge, or brings a slope down into a closed one, in the ground as it is
// drawn (`fine`); the cells' heights stay. `room` (0 to 1) keeps it off rivers and homes.
void shape_pass(const HexGrid &grid, double radius_km, const std::vector<float> &elevation, FineRelief &fine, double sea_m,
                uint64_t seed, const ReliefLimits &limits, const Pass &pass, const std::function<double(const Vec3 &)> &room);

PowerPlan plan_power(const Society &s, SocietyWorld &world, int tool, const Vec3 &where, bool open, double now_years);
// Pays and records a supported plan; false if it isn't (or no longer is) one.
bool use_power(Society &s, SocietyWorld &world, const Species &species, const PowerPlan &plan, double now_years);
// The springs and passes as the world reads them.
void sync_powers(const Society &s, SocietyWorld &world);
// The share of a farm's crop blight takes in a season, 0 to 1.
double blight_loss(const Society &s, const Group &g, int64_t season);

}  // namespace societas
