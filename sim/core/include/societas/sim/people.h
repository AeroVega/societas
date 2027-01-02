#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "societas/sim/civic.h"
#include "societas/sim/industry.h"
#include "societas/climate/climate.h"
#include "societas/climate/weather.h"
#include "societas/grid/hex_grid.h"
#include "societas/hydrology/drainage.h"
#include "societas/sim/culture.h"
#include "societas/sim/dawn.h"
#include "societas/sim/economy.h"
#include "societas/sim/mobility.h"
#include "societas/sim/wildlife.h"
#include "societas/util/binary_io.h"
#include "societas/util/vec3.h"

namespace societas {

// The people (sprint 6): what the first tool users are made of in the
// simulation, as small as this loop needs (a proposal in the design notes,
// for Connie's review).
//
// A group is the people living in one cell of land (about 28 km across):
// how many they are, the food they have stored, and how they live, by
// gathering or, once the first harvest has taught them to sow, by farming.
// Their food comes from the land they work: wild food from the land's plant
// growth, fish and game by water; rain-fed fields from the warmth and the
// rain; floodplain fields from the river. The year's weather moves all of
// it. Well fed, a group grows; crowded, it sends some of its people to new
// land; hungry, some die and some leave. Nothing here knows the player.
//
// Facts first (the decision log has each number and its bend):
// - Foragers live at 0.01 to 1 person per km2, most at 0.05 to 0.3; more by
//   rich waters. Early farming fed 1 to 10 people per km2 across a region and
//   20 to 30 on good land near a village; floodplains fed more.
// - Early cereals need 300 to 600 mm of rain in the growing season; their
//   yield follows the rain where it is short and the warmth where the summer
//   is cool. A farmer grew food for about 1.2 to 2 people.
// - Populations could grow by 1 to 3% a year when well fed, but over the
//   Neolithic they grew about 0.04% a year: famine, disease and war ate the
//   rest. Farmers spread at about 1 km a year.
// - Granaries kept about a year's food; foragers stored little.
// - People live through rations of about 85% of their need; in famines
//   mortality doubles or triples, and many leave.
namespace people {
constexpr int kSeasons = 4;
constexpr int kHarvestSeason = 2;           // seasons 0, 1 and 2 grow; the harvest ends season 2; 3 is the lean season
constexpr double kForageDensity = 0.25;     // foragers per km2 on the richest land
constexpr double kWaterDensity = 0.2;       // more beside a river, lake or coast
constexpr double kFieldDensity = 12.0;      // rain-fed fields on the best land
constexpr double kFloodplainDensity = 40.0; // on a river's floodplain, watered by its floods
constexpr double kLandHandShare = 0.07;     // richer land stretches a gatherer's day: this share of its food beyond the hands' day is gathered
constexpr double kGatherAlongside = 0.3;    // farmers still gather this share of the land's wild food
constexpr double kGrainNeedMm = 500.0;      // a year's rain early cereals need for a full crop
constexpr double kFarmLabour = 1.3;         // a farmer grows food for this many people in a normal year
constexpr double kForageLabour = 1.6;       // a forager gathers for this many, where the land allows
constexpr double kGrowthFarming = 0.025;    // a year, when well fed
constexpr double kGrowthForaging = 0.01;
constexpr double kPrudentSurplus = 1.15;    // growth stops as the land's food per person falls to this (the preventive check)
constexpr double kStoreYearsFarming = 1.5;  // granaries hold a year's food and more, against a bad one
constexpr double kStoreYearsForaging = 0.25;
constexpr double kRationMargin = 0.15;      // rations of 85% kill nobody
constexpr double kHungerDeath = 0.12;       // a season's deaths per unit of hunger past the margin
constexpr double kStartPopulation = 300.0;  // the homeland's bands together
constexpr int kStartBands = 3;
constexpr double kStartShareOfLand = 0.85; // of what their land feeds
constexpr double kMinGroup = 20.0;          // no hardship takes a group below this (an archnid can: sim/legends.h)
constexpr double kSowPeople = 1.45;         // a village sows once its fields would feed this many times its people
constexpr double kSplitShare = 0.3;
constexpr double kSplitCrowding = 1.0;      // a group splits once its people could work more land than they have
constexpr double kSplitCooldownYears = 10.0;
constexpr int kSplitReach = 3;              // cells (about 85 km)
constexpr int kMoveReach = 6;               // the hungry go farther
constexpr double kMoveShare = 0.4;
constexpr int kHungerSeasonsToMove = 2;
// Planetwide: no cap on the groups and no edge to the land they may settle.
// The whole planet is open; what the land feeds, the way there and the
// people's own pressures decide where they go. Ice, open desert and bare
// rock feed no one and stay empty, which also keeps the simulation's work
// to the land people live on.
// The known land: a disc round the homeland that grows to kMaxKnownKm (the
// opening's land, which the hardship survey weighs), and beyond it the land
// within kKnownMarginKm of every place a group has lived (Society::known).
constexpr double kKnownMarginKm = 150.0;
constexpr double kMaxKnownKm = 1500.0;
// A crowded group that looks for free land and finds none looks again only
// after some years (and a seeded part of a year more), not every harvest:
// the land around it rarely frees up sooner. The longer its land has been
// full, the longer it waits: a quarter of that time, 5 to 40 years.
constexpr double kLookAgainYears = 5.0;
constexpr double kLookAgainMaxYears = 40.0;
// Sprint 7: herding on dry grassland, and the dry limit of rain-fed fields.
// Facts first: pastoralists live at about 0.5 to 3 people per km2 on
// semi-arid grassland, between foragers and farmers; rain-fed cereals fail
// most years below about 250 to 300 mm (the dry-farming line), where herds
// take over; herders keep their stores on the hoof.
constexpr double kHerdDensity = 3.0;        // herders per km2 on the best grassland
constexpr double kHerdLabour = 1.4;         // a herder keeps animals that feed this many
constexpr double kGrowthHerding = 0.015;
constexpr double kStoreYearsHerding = 0.5;
constexpr double kDryFarmMinMm = 250.0;     // no rain-fed fields below this
constexpr double kDryFarmFullMm = 450.0;    // full rain-fed fields from this (the grain's own need still applies)
// The rules a research experiment may move (docs/research-station.md), and only as far as a declared
// experiment has studied them. The game never sets them: nothing in the bindings does, they are neither
// saved nor hashed, and a new or loaded world starts with the game's own.
struct ResearchRules {
    double sow_people = kSowPeople;          // the sowing bar of survival_finish
    double split_crowding = kSplitCrowding;  // how crowded a village is before it sends settlers or a boat out
    double plots = 0.0;  // maximum additional fraction of food workers trained per year
    bool rounds = false;   // bands keep their camps and settle only where staying beats moving (sim/mobility.h)
    bool fission = false;  // bands and camps send daughter bands out themselves
    bool valid() const {
        if (rounds || fission) return plots == 0.0 && sow_people == kSowPeople && split_crowding == kSplitCrowding;
        if (plots != 0.0)
            return (plots == 0.001 || plots == 0.005 || plots == 0.02) &&
                   sow_people == kSowPeople && split_crowding == kSplitCrowding;
        return sow_people >= kSowPeople && sow_people <= 12.0 && split_crowding >= 0.1 && split_crowding <= kSplitCrowding;
    }
};
}  // namespace people

enum class Way : int32_t { Foraging = 0, Farming = 1, Herding = 2 };
constexpr int32_t kLastWay = 2;
// A person's labour, by way of life: the people one worker feeds in a normal year.
double way_labour(Way w);
double way_growth(Way w);       // a year, when well fed
double way_store_years(Way w);  // what their stores hold at most

// Food by biome (owner's decision 5, Dec 6, 2026): which foods a biome can
// yield and how much, as a share of what the same rain and warmth would give
// on the best land for that food. Grain is rain-fed fields; floodplain is
// fields a river waters; livestock is herds on the land's grass; fish is food
// from rivers, lakes and the coast; wild is gathering and hunting. Based on
// where people have farmed, herded, fished and foraged (decision log,
// technical design, sprint 12).
struct BiomeFood {
    double grain = 0.0, floodplain = 0.0, livestock = 0.0, fish = 0.0, wild = 0.0;
};
const BiomeFood &biome_food(int biome);

// What one cell of land gives in a normal year, as the people it can feed.
struct LandYield {
    bool land = false;
    int biome = 0;                // the one biome rule (climate.h), from the normals
    bool settle = false;          // land a group can live on (not a lake, not ice)
    double area_km2 = 0.0;
    double rain_mm = 0.0, temp_c = 0.0;  // the climate's normals
    double forage = 0.0;          // by gathering: wild food, and fish and game by water
    double forage_water = 0.0;    // the part of it from the water (fish, shellfish, fowl): it doesn't fail with the rain
    double fields = 0.0;          // by rain-fed fields
    double floodplain = 0.0;      // by floodplain fields
    double herd = 0.0;            // by herds on the land's grass (sprint 7)
    double flow_km3 = 0.0;        // the river through it in a normal year
    bool river = false, lake_shore = false, large_lake_shore = false, coast = false;
    bool salt = false;            // a source of salt: a coast, or a salt lake in dry country (sprint 7)
    double forest = 0.0;          // how much forest the land carries, 0 to 1 (economy::forest_index, and the player's edits)
    double farm() const;          // a farming group's land: its fields, its floodplain and some gathering
    double herding() const;       // a herding group's land: its pasture and some gathering
    double for_way(Way w) const { return w == Way::Farming ? farm() : w == Way::Herding ? herding() : forage; }
};

// Pasture: grass grows best on semi-arid land (about 300 to 700 mm of rain),
// thins toward the desert and gives way to forest in wet lands; thin in the
// cold (tundra pasture). 0 to 1.
double grass_index(double rain_mm, double temp_c);
// The dry limit of rain-fed fields: 0 below people::kDryFarmMinMm, 1 from people::kDryFarmFullMm.
double dry_farming(double rain_mm);

// Crops and warmth: none below about -4 C of annual mean, full from 14 C,
// failing in great heat. In a cool land a summer 1 C colder costs about 7 to
// 10% of the crop (cereals in cool climates: about 5 to 10% a degree).
double crop_warmth(double annual_c);
// The leaching and shallow upland soil factors used in land yields.
double soil_retention(double annual_mm, double height_m);
// The share of a normal year's crop that a season's rain gives, from the
// rain relative to normal: where the normal rain is short of the grain's
// need, the crop follows the rain; where it is ample, a dry spell costs
// little. Very wet seasons waterlog the fields a little.
double field_ratio(double normal_mm, double rain_ratio);
// Far more rain than usual, and than the grain wants, waterlogs the fields
// (1 unless the rain is over 1.5 times normal and over 1,250 mm a year).
double waterlog_ratio(double normal_mm, double rain_ratio);
// The share of a normal crop on a floodplain from the river's flow relative
// to normal: too low and the fields go dry, too high and they drown.
double floodplain_ratio(double flow_ratio);
// Wild food follows the rain less steeply.
double forage_ratio(double rain_ratio);
// The crop's share in a warmer or colder year.
double warmth_ratio(double annual_c, double anomaly_c);

// A season's weather at a group's land, relative to normal.
struct SeasonWeather {
    double rain = 1.0;          // rain on the land, the player's weather included
    double rain_natural = 1.0;  // without the player's weather
    double river = 1.0;         // the river's flow, the player's weather included
    double river_natural = 1.0;
    double warm_c = 0.0;        // the warmth anomaly, the player's weather included
    double warm_natural_c = 0.0;
};

// The share of a normal season's food a season gives, by way of life.
struct SeasonFood {
    double total = 1.0;
    // How much each cause took away (shares of a normal season; positive is a loss).
    double dry = 0.0, flood = 0.0, low_river = 0.0, cold = 0.0;
};
SeasonFood season_food(const LandYield &y, Way way, const SeasonWeather &w, bool natural = false);

// Keep these values stable: they are serialized in Society saves.
enum class Home : uint8_t { Band = 1, Camp = 2, Village = 3 };
enum class Provision : uint8_t { None, Gathered, Fished, Herded, Stored, Recovered };

struct Survival {
    Home home = Home::Village;
    bool fire = false;
    bool insulated = false;
    bool preserve = false;
    bool wintered = false;      // fed through a lean season at this site
    double work = 0.0;          // food invested in site improvements, per resident
    int32_t cache_cell = -1;    // one supply stop kept away from the group's occupied site
    std::array<double, economy::kKinds> cache{};
    Provision provision = Provision::None;  // actual last season's provisioning

    double cached_food() const;
    bool mobile() const { return home == Home::Band || home == Home::Camp; }
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

// Research only: like ResearchRules, local to this run and never serialized. An experimental world (sim/dawn.h)
// uses it for its gardens, and saves it.
struct Plots {
    Way alternative = Way::Foraging;
    double share = 0.0, skill = 0.0;
    double gathered = 0.0, last_food = 0.0;
    double mix(double other, double farm) const { return (1 - share) * other + share * farm; }
    double efficiency() const { return 0.8 + 0.2 * skill; }
};

struct Group {
    Plots plots;
    mobility::Rounds rounds;  // research only, never serialized
    dawn::Life life;  // experimental worlds only (sim/dawn.h), saved in a section of their own
    int32_t id = 0;
    int32_t cell = -1;
    int32_t parent = -1;     // the group it came from (-1: the first bands)
    int32_t people = 0;      // the people it belongs to (sprint 7)
    double apart_since = -1.0;      // out of touch with the rest of its people since (-1: in touch)
    double last_pioneer_years = -1e9;  // the last time it sent pioneers far away
    double raided_years = -1e9;     // the last time raiders struck it
    int32_t raided_by = -1;         // and the people that did
    Way way = Way::Foraging;
    double population = 0.0;
    double stores = 0.0;      // food stored, in person-years (a year's food for one person)
    double founded_years = 0.0;
    double last_split_years = -1e9;
    // Planetwide (saved in the appendix): when a crowded group that found no
    // free land near it, by a route, or across the sea looks again.
    double split_look_years = -1e9, pioneer_look_years = -1e9, voyage_look_years = -1e9;
    std::string place;        // "the dry plain 230 km east of the homeland"
    // The year in progress.
    double grown = 0.0;           // a farming group's crop so far this year (person-years)
    double grown_natural = 0.0;   // the same without the player's weather
    double season_rain = 1.0;     // the last season's water on the land, relative to normal
    double season_river = 1.0;
    double season_warm_c = 0.0;
    SeasonFood last_food;         // the last season's food, relative to normal
    // The outlook: food for the year ahead (1 = a year's need) and the coming
    // harvest relative to a normal one, and what is holding it back.
    double food_year = 1.0;
    double chart_food_made = 0.0;  // derived annual accumulator for per-place charts (reset at year end)
    double chart_food_eaten = 0.0;
    double ration_ahead = 1.0;    // the ration expected in the season under way (hunger comes season by season)
    double harvest_outlook = 1.0;
    double outlook_dry = 0.0, outlook_flood = 0.0, outlook_cold = 0.0, outlook_crowd = 0.0;
    // This growing year's losses so far (shares of a normal crop), kept at
    // the harvest as its causes.
    double year_dry = 0.0, year_flood = 0.0, year_cold = 0.0;
    double harvest_dry = 0.0, harvest_flood = 0.0, harvest_cold = 0.0;
    // The last harvest (person-years) and food per person then (stores after it / population).
    double last_harvest = 0.0;
    double last_harvest_ratio = 1.0;
    double fed_at_harvest = 1.0;
    double hunger = 0.0;          // the unmet share of the last season's need
    int32_t hungry_seasons = 0;
    int32_t well_seasons = 0;     // seasons in a row without hunger (capped)
    double ate_recent = 1.0;      // the share of their need eaten over the last year
    int32_t problem = -1;         // the problem it belongs to
    // Newly farming: they keep gathering as before until their first crop is in.
    bool first_crop = false;
    // This growing year's rain and river so far (sums of the seasons'
    // ratios), and their means at the last harvest: the causes in words.
    double year_rain = 0.0, year_river = 0.0;
    double year_rain_natural = 0.0, year_river_natural = 0.0, year_warm_natural = 0.0;
    int32_t year_seasons = 0;
    double harvest_rain = 1.0, harvest_river = 1.0;
    // Sprint 8: a flood remembered (sim/myths.h). Where their people tell of a
    // flood on this flood ground, they keep their houses and granaries above
    // the flood line, on the valley side, and still farm the flood ground.
    double above_flood_years = -1.0;  // since when (-1: they live on the flood ground, or it isn't flood ground)
    int32_t uphill = -1;              // the neighbouring cell on the side they built toward
    int32_t flood_myth = -1;          // the story that keeps them there
    double kept_dry = 0.0;            // stores a flood would have soaked, kept dry, not yet told (person-years)
    // Sprint 9: out of touch with its people, a cluster's local practice
    // (how it lives, its salt, a remembered habit) may drift from theirs.
    double diverged_since = -1.0;     // its cluster's practice has differed from its people's since (-1: it doesn't)
    int32_t divergence = 0;           // what differs (peoples::Practice bits)
    int32_t drift_record = -1;        // the record's entry that told of it
    // Sprint 11: its goods, its work and its accounts (sim/economy.h).
    GroupEconomy econ;
    Survival survival;
    // Knowledge travels: what they know how to do, and what war and the chief ask of them (sim/culture.h).
    GroupCulture culture;
    civic::Place civics;  // water, works, machines and sickness (sim/civic.h, save version 69)
    industry::Works works;  // workshops, engines and what they made (sim/industry.h, save version 70)
    // Towns and Cities (save version 30, sim/settlements.h): the place's own
    // name, kept from its founding through every change of size; the cells
    // it has grown into beyond its own, in the order taken (its footprint is
    // `cell` and these); its rank and the roles that earned it.
    std::string name;
    std::vector<int32_t> extent;  // additional worked land
    int32_t town = -1;  // centre this named district belongs to, if any
    int32_t rank = 0;             // SettlementLevel from Town up, or 0 (below a town: settlement_level's own score)
    int32_t best_rank = 0;        // the highest it has reached
    uint32_t roles = 0;           // towns::Role bits, as of the last harvest
    double rank_since = -1.0;     // when it reached its rank
    double released_years = -1e9; // when it last gave up a cell
    double rank_wane = -1.0;      // since when it has fallen short of its rank (-1: it hasn't)
    double trade_avg = 0.0;       // goods in and out a year, averaged over about kMarketYears (a market's memory)
    bool renamed = false;         // the player named it
    // Where in its district the place stands, worked out from the land by the views (save version 52).
    // `site_rule` is the rule its founders followed: a place keeps it, and so its site, for as long as
    // it stays (towns::kSiteRule for new places; 0 for places founded before version 52). `toward` is
    // the market town's cell next door that drew them, or -1. `peak` is the most people it has held,
    // fading over generations of decline: what its streets and empty plots remember.
    int32_t site_rule = 1;
    int32_t toward = -1;
    double peak = 0.0;
    // Living Resources (save version 36, sim/living.h): the crops and herds it
    // holds (bit per living::kind), and the crop and herd it lives by on its
    // own land (derived each year: -1 none). Version 37: the herd sicknesses
    // its people have come through (a bit per herd kind). Version 38: how far
    // each kind it holds has been bred from its wild climate, in hundredths of
    // a degree (living::shift_of; below 0 for colder land).
    // Version 39 (living.h, sickness by contact), a byte per herd kind (index
    // kind - living::kFirstAnimal): years they have lived among keepers of it
    // (their own herds, their trade, their neighbours; at most 255), and years
    // since its sickness last went round among them (0: it goes round now).
    uint16_t tamed = 0;
    uint16_t ills = 0;
    std::array<uint8_t, 3> among{};
    std::array<uint8_t, 3> ill_ago{};
    std::array<int16_t, 10> adapt{};
    int8_t crop = -1, herd = -1;
    wildlife::Around animals;  // Living ecology: what the wild and kept animals round it make of its food (sim/wildlife.h)
    int8_t fibre = -1;  // the fibre plant a farming place sows (derived each year as crop and herd are; -1 none)
    // Simulation Pace, path 3 (not saved; set each season, sim/aggregates.h):
    // its region lies far from the player's view and is simulated as one.
    bool merged = false;
    int footprint() const { return 1 + static_cast<int>(extent.size()); }
    bool above_flood() const { return above_flood_years >= 0.0; }
    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int cells);
};

// Sprint 11 (playtest): how built-up a village's place is, for the map:
// farmsteads among their fields, a hamlet, a village or a town. From its
// people (how many, and how hard they work their land: a crowded district
// draws its houses together), its trade (goods made for others and brought
// in: a market), and how attached its people are to the place (how long
// they have lived there, and whether they remember a flood there). Herders
// and foragers keep camps: a hamlet at most.
// Towns and Cities: town, city and great city are ranks a place earns by its
// people and its roles (Group::rank, sim/settlements.h); below a town the
// score above still decides. Markets grow denser and towns spread along
// their rivers by rank.
enum class SettlementLevel : int32_t { Farmsteads = 0, Hamlet = 1, Village = 2, Town = 3, City = 4, GreatCity = 5 };
constexpr int32_t kLastSettlementLevel = 5;
SettlementLevel settlement_level(const Group &g, const LandYield &y, double now_years);

// A place in words: the kind of land and the region it lies in ("the coast
// of Tarvo"); the homeland's own district is "... of the homeland" (sprint
// 11, the playtest: no longer a distance and a bearing from the homeland).
std::string place_words(const LandYield &y, double elevation_m, double distance_km, const std::string &region,
                        double great_river_km3);

}  // namespace societas
