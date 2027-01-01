#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "societas/util/binary_io.h"
#include "societas/util/cow.h"

namespace societas {

// Sprint 11: the trade overhaul. Every village makes, uses, keeps and loses
// food and craft goods, and trades them along the cheapest way that is worth it. Trade
// changes what a village makes: one whose land is good for one thing can
// put its hands to it, and live partly on food brought from elsewhere,
// prosperous while it comes and hungry when the way closes. Boats come when
// a people has timber and fiber at a coast; then the sea is a road. Nothing
// here knows the player.
//
// Facts first (the decision log has each number and its bend):
// - Overland, pack animals and porters eat a load of grain in about a month
//   on the road (sprint 7's kFoodRange); by boat a crew eats little of a
//   cargo, and ships carried grain across seas. Sailing ships made 50 to 150
//   km a day; walkers 20 to 30.
// - Timber was floated down rivers and shipped by sea; overland it was
//   carried only short distances. Livestock walked to market on its own
//   feet. Fresh fish spoils in days; salted or dried it keeps for months.
// - Salt, light and precious, travelled hundreds of kilometres; it cures
//   meat and fish.
// - Early seafaring needed timber for hulls and fiber for rope and sails;
//   storms closed the sea for seasons, and years.
// Mode of each edge, in path order. A change of mode is a transfer at the shared cell.
enum class TravelMode : uint8_t { Land, River, Sea };

namespace economy {

// The goods. Wild food (game and wild plants) is part of a village's food
// store but isn't traded: it is eaten where it is gathered.
enum Good : int32_t { kGrain = 0, kLivestock = 1, kFish = 2, kSalt = 3, kTimber = 4, kFiber = 5, kCopper = 6, kIron = 7,
                      kGuano = 8, kLead = 9, kSilver = 10, kGold = 11, kCoal = 12, kSulfur = 13, kWool = 14, kWild = 15,
                      kTin = 16, kObsidian = 17, kLodestone = 18, kGlasswood = 19, kWares = 20 };
constexpr int kOldKinds = 16;   // goods stored in the v51-v59 GroupEconomy block (0..15)
constexpr int kTradeGoods = kWild;
constexpr int kKinds = kWares + 1;  // (wares: tools, hardware and cloth from workshops, Phase 8)
constexpr bool is_food(int k) { return k == kGrain || k == kLivestock || k == kFish || k == kWild; }
constexpr bool is_traded(int k) { return k >= 0 && k < kKinds && k != kWild; }
constexpr bool is_mineral(int k) { return (k >= kCopper && k <= kSulfur) || (k >= kTin && k <= kLodestone); }
constexpr bool is_rare(int k) { return k == kTin || k == kGold || k == kObsidian || k == kLodestone || k == kGlasswood; }
constexpr bool is_standing(int k) { return k == kGold || k == kSilver || k == kObsidian || k == kLodestone || k == kGlasswood; }
constexpr int kCraftGoods[] = {kSalt, kTimber, kFiber, kCopper, kIron, kGuano, kLead, kSilver,
                               kGold, kCoal, kSulfur, kWool, kTin, kObsidian, kLodestone, kGlasswood, kWares};
constexpr int kCraftCount = static_cast<int>(sizeof(kCraftGoods) / sizeof(kCraftGoods[0]));
const char *good_name(int k);

// What people need of the non-food goods, a person a year (in "a person's
// year" of the good: units).
constexpr double kNeedSalt = 0.5;
constexpr double kNeedTimber = 1.0;
constexpr double kNeedFiber = 0.3;
// Wool (Living Resources, fourth part): its own good, shorn from the hill
// flock (and, half as well, from the cold-country herd: llama, alpaca, yak and
// camel hair), not plant fibre. People of cold lands want it to keep warm, and
// weaving towns work it into cloth whatever their climate, so flock country
// can live by selling wool to cloth towns far away, as medieval England sold
// its wool to Flanders and Italy. Facts: wool was England's chief export from
// the 13th to the 15th century, shipped through the Calais staple to the
// looms of Flanders (Power 1941, *The Wool Trade in English Medieval
// History*); sheep were first kept for milk and meat, and woolly fleeces were
// bred later (by about 6,000 years ago). Bends: every flock gives wool, and
// cloth is folded into what wool meets.
constexpr double kNeedWool = 0.25;      // a person a year where winters are coldest
constexpr double kWoolWarmLand = 18.0;  // C, annual mean: no wool wanted for warmth above this
constexpr double kWoolColdLand = 4.0;   // C: the full need from here down
constexpr double kWoolCloth = 0.15;     // a person a year in a town of weavers, at any climate
// Glasswood (sim/wonders.h): the heartwood of the glass trees, more opal than timber. It splits to an edge,
// takes a polish, holds water and lets no mouse through. It grows in one country on the planets that have it,
// and what is cut there takes some two centuries to grow again.
constexpr double kGlasswoodMake = 6.0;   // a hand's year, in the thick of the forest
constexpr double kGlasswoodStores = 0.10; // stores kept in it spoil this much less
constexpr double kWoolMake = 8.0;       // a hand's year of wool from a flock that thrives (times its yield and fit)
constexpr double kWoolWarmth = 0.12;    // wool clothes keep out this much more of the cold (survival_need's protection)
double need_of(int k);  // 0 for food (food need is the hunger model's)
// Off-season work: hands a person gives a year to timber, fiber and salt for
// their own needs, at no cost in food (the lean season, the evenings).
constexpr double kHomeHands = 0.15;
// What one hand makes in a year, by the land.
constexpr double kSaltMake = 50.0;       // at a salt source; none elsewhere
constexpr double kTimberBase = 2.0;      // bushes and scrub, anywhere that grows
constexpr double kTimberForest = 14.0;   // more by how much forest the land carries
constexpr double kFiberBase = 1.5;       // flax, nettle, bark
constexpr double kFiberTropics = 10.0;
// A good a village's land makes this many times better than most land is its specialty.
constexpr double kTimberRef = 8.0, kFiberRef = 5.0, kSaltRef = 25.0, kWoolRef = 5.0;
constexpr double kSpecialtyRatio = 1.25;
// Specialization: hands taken from food work for the specialty, at most this share.
constexpr double kMaxCraft = 0.5;
constexpr double kCraftStep = 0.05;      // a year, up or down
constexpr double kCraftDemand = 0.25;    // trade took this share of what they made: someone wants it
constexpr double kSpecialisedNotice = 0.2;  // the record tells of a village this specialised
// Spoilage a year, without salt and with it (sprint 7: salt halves grain's spoiling).
constexpr double kSpoilGrain = 0.10, kSpoilGrainSalted = 0.05;
constexpr double kSpoilMeat = 0.10, kSpoilMeatSalted = 0.05;      // livestock, kept on the hoof
constexpr double kSpoilFish = 0.40, kSpoilFishSalted = 0.05;      // fresh fish rots; salted keeps
constexpr double kSpoilWild = 0.10, kSpoilWildSalted = 0.05;
constexpr double kSpoilSalt = 0.02, kSpoilTimber = 0.05, kSpoilFiber = 0.10, kSpoilWool = 0.05;
// Non-food goods: a village keeps up to this many years of its need, and sells what is beyond.
constexpr double kKeepGoodsYears = 1.0;
constexpr double kMaxGoodsYears = 3.0;   // stock beyond this is left to rot (booked as spoiled)
// Timber builds granaries and houses: short of it, a village stores less and grows more slowly.
constexpr double kStoreWithoutTimber = 0.75;
constexpr double kGrowthWithoutTimber = 0.7;
// Trade: a share of the surplus a season; what arrives must be at least this share of what was sent.
constexpr double kFoodTradeShare = 0.25;   // sprint 7's kTradeShare
constexpr double kGoodsTradeShare = 0.5;
constexpr double kMinDelivered = 0.4;
constexpr double kSwitchMargin = 0.05;     // a new supplier must lose this much less on the way to replace the old
constexpr double kRouteForgetYears = 10.0; // a closed route stays on the map and in the record this long
constexpr double kBuyShare = 0.25;         // trade brought this share of what they used: they leave the good to trade
// Losses on the way, a day: overland, on a river, at sea, and once at each
// end of a sea crossing (loading and landing).
struct Carry {
    double land, river, sea, port;
};
const Carry &carry_of(int k, bool salted = true);  // fish: salted at the source, or fresh
// Seafaring.
constexpr double kSailDays = 0.35;      // a sea cell (about 28 km) under sail
constexpr double kBoatYears = 20.0;     // years of boats built at a coast before they sail out of sight of land
constexpr double kBoatMet = 0.8;        // the share of timber and fiber needs met that keeps boats
constexpr double kUpkeepMet = 0.5;      // a sailing port short of this can't keep its boats
constexpr double kMinBoatPeople = 150.0;
// Storms: a crossing has a stormy year this often, and a stormy year is followed by another this often.
constexpr double kStormChance = 0.06;
constexpr double kStormGoesOn = 0.5;
// The reach of a village's links, in days: neighbours (sprint 7's contacts reach 24).
constexpr double kLinkReach = 16.0;

// What the land under a village makes best, 0 to 1 (from the climate's
// normals, by the biome they make: a comparative advantage, never a ban).
double forest_index(double rain_mm, double temp_c);
double fiber_index(double rain_mm, double temp_c);

}  // namespace economy

// A year's accounting for one village, per good (units; food in person-years).
// stock now = stock then + made + in - used - spoiled - out + other, where
// `other` is what raids, war, floods and people leaving or arriving moved.
struct GoodsLedger {
    std::array<double, economy::kKinds> made{}, used{}, spoiled{}, in{}, out{}, other{};
    std::array<double, economy::kKinds> asked{};  // what others asked of them (sent at their end)
    void clear();
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// Presentation-facing supply-chain facts per season, maintained by the
// authoritative economy and trade steps (never inferred by views).
struct TownFlow {
    std::array<double, economy::kKinds> season_start_stock{};
    std::array<double, economy::kKinds> season_made{};
    std::array<double, economy::kKinds> season_used{};
    std::array<double, economy::kKinds> season_sea_in{};
    std::array<double, economy::kKinds> season_land_in{};
    std::array<double, economy::kKinds> season_sea_out{};
    std::array<double, economy::kKinds> season_land_out{};
    std::array<double, economy::kKinds> port_sea_in{};
    std::array<double, economy::kKinds> port_sea_out{};
    std::array<double, economy::kKinds> reserve_draw{};
    std::array<double, economy::kKinds> imported_stock{};
    // Goods that left by, or arrived by, a river edge on a route with no sea leg:
    // the first edge for what left, the last edge for what arrived (a transfer
    // village on the way is a hop, never a delivery, so it counts nothing).
    // A route with a sea leg counts as sea, as the harbour sees it.
    std::array<double, economy::kKinds> season_river_in{};
    std::array<double, economy::kKinds> season_river_out{};
    uint32_t storm_blocked_goods = 0;
    uint32_t storm_draw_goods = 0;
    uint32_t local_shift_goods = 0;
    uint32_t prev_buys = 0;
    double prev_craft = 0.0;
    uint8_t sea_closed_by_storm = 0;
    uint8_t local_work_shift = 0;
    void clear_season();
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

// A village's economy (saved with the village).
struct GroupEconomy {
    // Stocks. The food kinds sum to the village's food store (Group::stores).
    std::array<double, economy::kKinds> stock{};
    std::array<double, economy::kKinds> grown{};  // the crop in the field, by kind (farming)
    CowBox<GoodsLedger> year, last;   // this year so far, and the last full year (to the harvest)
    double craft = 0.0;               // share of hands on the specialty, from food work
    int32_t specialty = -1;           // the good their land makes best (-1: none)
    double food_in = 0.0;             // food that came by trade a year, smoothed (person-years)
    // Phase 4: brokerage livelihood earned by handing multi-hop trade on to the next town (person-years, smoothed).
    double transit = 0.0;
    double transit_year = 0.0;
    // Last year's needs met, 0 to 1 (a new people starts without salt, and with the timber and fiber it needs).
    double salt_met = 0.0, timber_met = 1.0, fiber_met = 1.0;
    double wool_met = 0.0;            // version 39: wool, like salt, starts unmet (1 where none is wanted)
    bool hungry_year = false;         // hungry in a season this year
    int32_t record = -1;              // the record's entry that told of their specialising
    uint32_t buys = 0;                // goods (bit per good) they leave to trade: an open route brings a good share of what they use
    CowBox<TownFlow> flow;
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

class HexGrid;
struct Society;
struct Route;

// Planetwide: the groups by the cell they live on, built once for many
// lookups (each cell's groups in their order in Society::groups).
struct GroupsByCell {
    std::vector<std::pair<int32_t, int32_t>> at;  // (cell, index into groups), sorted
    explicit GroupsByCell(const Society &s);
};

// Resolves which town/village owns a dry coastal landing cell on a sea route
// (with `by_cell`, built from `s` as it is now, without scanning every group).
int32_t resolve_port_group(const Society &s, const HexGrid &grid, int32_t dry_cell, int32_t fallback_group,
                           const GroupsByCell *by_cell = nullptr);
void route_port_cells(const Route &r, const std::vector<float> &elevation, double sea_m, int32_t &embark_cell,
                      int32_t &land_cell);

// Two villages whose reaches meet: a link of the trade network (worked out
// once a year, saved so a loaded game trades as the running one did).
struct TradeLink {
    int32_t a = -1, b = -1;          // group ids, a < b
    double land = 0.0, river = 0.0, sea = 0.0;  // days of each
    int32_t sailor = -1;             // the people whose boats make the crossing (-1: no sea)
    // Capabilities You Can See: how fully both ends cart their loads (the
    // wheel), 0 to 1. Not saved: worked out from the villages each season.
    float carts = 0.0f;
    float outriggers = 0.0f;         // and how fully both sail outriggers
    bool rail = false;               // a line runs along it this season, derived
    bool steam = false;              // steamers cross it from one of its ends this season, derived
    bool common_measure = false;    // working agreement for this season, derived
    bool maintained_approach = false;  // joint bridge crews worked this link
    int32_t port_a = -1, port_b = -1;  // the coast cells where the sea part begins and ends
    std::vector<int32_t> path;       // its cells, from a's to b's
    std::vector<TravelMode> modes;  // one per edge, in the same order
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

// A good carried from one village to another (one supplier, one taker).
struct Route {
    int32_t id = 0;
    int32_t from = -1, to = -1;      // group ids
    int32_t good = 0;
    std::vector<int32_t> hops;       // the villages it passes, from `from` to `to`
    std::vector<int32_t> path;       // its cells
    std::vector<TravelMode> modes;
    double land = 0.0, river = 0.0, sea = 0.0;  // days of each
    double delivered = 1.0;          // the share of what is sent that arrives
    bool open = true;
    double since = 0.0, closed_years = -1.0;
    std::string closed_why;          // why it closed, in words
    double sent = 0.0, arrived = 0.0;           // this year
    double sent_last = 0.0, arrived_last = 0.0; // the last full year
    double total = 0.0;              // all that ever arrived
    double cargo_years = -1.0, cargo_sent = 0.0, cargo_arrived = 0.0;  // last actual season of deliveries
    uint32_t carried_bits = 0;       // the last 32 seasons: 1 where it carried
    int32_t record = -1;             // the record's entry for a sea route's first cargo (-2: told with another good)
    int32_t storm_record = -1;       // the record's entry for storms that closed it
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
    bool by_sea() const { return sea > 0.0; }
};

}  // namespace societas
