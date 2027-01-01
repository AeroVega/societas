#pragma once
// Shared by the society's modules (society.cpp, peoples.cpp, and sprint 7's
// chronicles, river tool and myths): the running context of a season and the
// small helpers they all use. Not a public header.
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "societas/sim/society.h"
#include "societas/util/binary_io.h"

namespace societas::detail {

struct FindKey {
    int32_t people = -1;
    int32_t cell = -1;
    int32_t good = -1;
    bool operator==(const FindKey &o) const { return people == o.people && cell == o.cell && good == o.good; }
};

struct FindKeyHash {
    size_t operator()(const FindKey &k) const noexcept {
        uint64_t h = (static_cast<uint64_t>(static_cast<uint32_t>(k.people)) << 32) | static_cast<uint32_t>(k.cell);
        h ^= static_cast<uint64_t>(static_cast<uint32_t>(k.good)) * 0x9E3779B97F4A7C15ull;
        h = (h ^ (h >> 30)) * 0xbf58476d1ce4e5b9ull;
        h = (h ^ (h >> 27)) * 0x94d049bb133111ebull;
        return static_cast<size_t>(h ^ (h >> 31));
    }
};

struct Ctx {
    Society &s;
    SocietyWorld &world;
    Species &species;
    ClockRequest req;
    double now = 0.0;  // the moment being written about
    // Sprint 7: the last choice of land a story changed (set by best_land and
    // the pioneers; written into the record once the group is founded there).
    int32_t story_chosen = -1;    // the cell chosen because a story drew them
    int32_t story_shunned = -1;   // the cell they would have chosen, had a story not kept them away
    // Simulation Pace: during a season's pass over the groups, the rock each
    // cell beside a group shows with this season's river (prospect()'s view
    // of a neighbouring cell), by cell, sorted (worked out side by side first).
    const std::vector<std::pair<int32_t, SocietyWorld::Outcrop>> *near_rock = nullptr;
    const std::vector<int32_t> *near_rock_idx = nullptr;
    // Lazy incremental indices for Society::finds and Society::ore_drawn (valid for this Ctx).
    size_t finds_indexed = 0;
    std::unordered_set<FindKey, FindKeyHash> finds_set;
    size_t ore_drawn_indexed = 0;
    std::unordered_map<uint64_t, size_t> ore_drawn_index;
};

// Words.
std::string pct(double share);
std::string sentence(std::string s);
void tell(std::string &story, const std::string &more);
std::string people_words(double n);
// A settlement in words: its own name, for a title; and with the country it stands in, for a sentence
// ("Taidadin in the river valley of Dikim"), so the map's name and the land's are never two places.
std::string town(const Group &g);
std::string town_in(const Group &g);
std::string months_words(double food_year);
std::string duration_words(double years);
std::string who(const Species &sp);
std::string who(const Ctx &x, int32_t people);  // "the Tavi"

// Seeded numbers: the same inputs give the same number, everywhere.
uint64_t key_of(uint64_t seed, uint64_t a, uint64_t b, uint64_t c);
double unit(uint64_t key);
// The first of these wordings, from the key on, that nobody at this place has said (in the kept voices);
// once all have been said, the one said longest ago. So a place never says the same words twice running.
std::string least_told(const Society &s, int32_t group, const std::vector<std::string> &options, uint64_t key);

// Saves.
void put_vec(ByteWriter &w, const Vec3 &v);
bool get_vec(ByteReader &r, Vec3 &v);
bool get_finite(ByteReader &r, double &v);
bool get_bool(ByteReader &r, bool &v);
void put_ids(ByteWriter &w, const std::vector<int32_t> &v);
bool get_ids(ByteReader &r, std::vector<int32_t> &v);

// Telling the player.
void notify_event(Ctx &x, news::Event ev);
// Whether a way runs through any of some districts.
bool runs_through(const std::vector<int32_t> &path, const std::vector<int32_t> &cells);
void notify(Ctx &x, int kind, const std::string &text, bool has_place, const Vec3 &place, int32_t problem);
void award(Ctx &x, uint32_t bit, const std::string &why, const Vec3 *place);
std::string mana_text(double mana);
// Where the story begins: once the first generation is over, how a hard
// start went (and, if they came through a lean time, the founding story).
void start_report(Ctx &x);
void founding_story(Ctx &x);

// The people on the land.
double normal_food(SocietyWorld &world, const Group &g);
double crowding(SocietyWorld &world, const Group &g);
double crowding(const Society &s, SocietyWorld &world, const Group &g);
bool stay_and_grow(SocietyWorld &world, const Group &g, double now);
// The land already lived on or worked, and whether settlers may found beside it (settlements.cpp, the
// rules in sim/settlements.h, namespace founding).
struct TakenLand {
    std::vector<int32_t> cells;        // every place's cell and the cells of its footprint, sorted
    std::vector<int32_t> markets;      // the cells of the places ranked town or more, sorted
    std::vector<uint16_t> counts;      // per-cell occupancy count for O(1) holds()
    std::vector<uint8_t> market_mask;  // per-cell market flag for O(1) has_market()
    bool established = false;          // the people sow and are past their first generations here (founding::kPioneerYears)
    bool holds(int cell) const {
        if (!counts.empty())
            return cell >= 0 && static_cast<size_t>(cell) < counts.size() && counts[static_cast<size_t>(cell)] != 0;
        return std::binary_search(cells.begin(), cells.end(), cell);
    }
    bool has_market(int cell) const {
        if (!market_mask.empty())
            return cell >= 0 && static_cast<size_t>(cell) < market_mask.size() && market_mask[static_cast<size_t>(cell)] != 0;
        return std::binary_search(markets.begin(), markets.end(), cell);
    }
    void take(int cell) {  // a place was founded there
        cells.insert(std::upper_bound(cells.begin(), cells.end(), cell), cell);
        if (cell >= 0 && !counts.empty()) {
            if (static_cast<size_t>(cell) >= counts.size()) counts.resize(static_cast<size_t>(cell) + 1, 0);
            ++counts[static_cast<size_t>(cell)];
        }
    }
    void release(int cell) {  // the band there moved on
        const auto it = std::lower_bound(cells.begin(), cells.end(), cell);
        if (it != cells.end() && *it == cell) {
            cells.erase(it);
            if (cell >= 0 && static_cast<size_t>(cell) < counts.size() && counts[static_cast<size_t>(cell)] > 0)
                --counts[static_cast<size_t>(cell)];
        }
    }
};
TakenLand taken_land(const Society &s);
std::vector<int32_t> group_cells(const Society &s);  // its cells alone
// Whether a new place may stand on this cell: no one lives on it or works it, and the land leaves it
// enough of the country around for its people (founding::elbow_room).
bool open_to_settlers(SocietyWorld &world, const TakenLand &taken, int cell);
// The cell of the largest town in the six districts round this one, or -1.
int32_t market_next_door(const Society &s, const HexGrid &grid, int cell);
// How much founders favour a cell for what lies at its door besides its yield: water, a road, a market
// in reach, easy ground (about 0.6 to 1.6).
double founding_draw(SocietyWorld &world, const TakenLand &taken, int cell);
void refresh_land(Society &s, const SocietyWorld &world);   // the land each people works (peoples.cpp), after places come or go
void drop_emptied(Society &s, SocietyWorld &world);        // the places left with nobody go (peoples.cpp)
// Planetwide: a group that looked for new land and found none looks again
// after a quarter of the time since `since` (when it last sent people away,
// or was founded), people::kLookAgainYears to kLookAgainMaxYears, and a
// seeded part of a year (so groups that fail together look again apart).
double look_again(uint64_t seed, const Group &g, double now, double since, uint64_t salt);
Way way_for(const Society &s, const LandYield &y);
// The best free land within `reach` rings for a group to found on, as its crops and herds would feed it (-1: none feeds `min_people`).
int best_land(Ctx &x, const Group &from, const TakenLand &taken, int reach, double min_people, bool now_weather, uint64_t salt);
bool can_found(const Group &from, double share);
Group &found_group(Ctx &x, Group &from, int cell, double share, double now);
void settle_in_aggregate(const Society &s, SocietyWorld &world, const Group &from, Group &n);
void firsts_for(Ctx &x, const Group &g);
void update_outlook(Ctx &x, Group &g);
void refresh_outlooks(Ctx &x);
double survival_capacity(const Group &g);
double survival_need(const Group &g, const LandYield &y, const SeasonWeather &w, int season);
// `herd`: what the group's herds make of this land's grass (living::herd_factor).
double survival_gather(const Group &g, const LandYield &y, const SeasonWeather &w, int season,
                       std::array<double, economy::kKinds> *parts = nullptr, double herd = 1.0);
// Its two halves: what the land offers, and what the hands can bring in; and how they meet.
double survival_catch(const Group &g, const LandYield &y, const SeasonWeather &w, int season,
                      std::array<double, economy::kKinds> *parts, double herd);
double survival_hands(const Group &g, const LandYield &y, const SeasonWeather &w, int season);
double gathered(double offered, double hands);
void survival_prepare(Ctx &x, Group &g, const LandYield &y, const SeasonWeather &w, int season);
void survival_finish(Ctx &x, Group &g, const LandYield &y, const SeasonWeather &w, int season);
void survival_moves(Ctx &x);
// The opening band's survival state on its land (sim/start.h).
void survival_opening(SocietyWorld &world, int cell, Survival &h, double &stores_years, double &winter, bool chosen);
void survival_relocate(Ctx &x, Group &g, int cell);
void survival_harvest(Ctx &x, const Group &g, double grain);
// How much a people's stories draw them to a cell (more than 1) or keep
// them away (less than 1) (sprint 7, myths.cpp).
double story_pull(const Society &s, SocietyWorld &world, int32_t people, int cell);
// Sprint 8 (myths.cpp): a flood remembered. Flood ground is a river cell with
// a floodplain. A group on flood ground its people's flood story covers
// lives above the flood line (and a group anywhere else doesn't): set when
// a group is founded or moves.
bool flood_ground(SocietyWorld &world, int cell);
void build_above_flood(Ctx &x, Group &g);
// The year as the record shows it: year 1 is the species' first.
int year_number(const Ctx &x, double years);
// A new people takes its parent's stories with it.
void inherit_stories(Society &s, int32_t from_people, int32_t to_people);
// Legendary beasts (legends_season.cpp): their season, and what a new people keeps of what its parent held
// about them. A story of one, in myths.cpp's keeping like any other (-1: the people has stories enough).
void seasonal_beasts(Ctx &x, bool harvest);
void inherit_lore(Society &s, int32_t from_people, int32_t to_people);
struct BeastStory {
    std::string title, story, effect;
    double radius_km = 0.0;
};
int32_t tell_beast_story(Ctx &x, int32_t people, bool blessed, const Vec3 &place, const BeastStory &story, int32_t record);

// Great storms (storm_lore.cpp): the strikes due up to `until`, the year's memory and good rains, a village
// founded back from a feared shore, and what a new people keeps.
void apply_strikes(Ctx &x, double until_years);
void yearly_storms(Ctx &x);
void storm_turned(Ctx &x, const Group &g, int32_t shunned);
void inherit_storm_lore(Society &s, int32_t from_people, int32_t to_people);
int32_t tell_storm_story(Ctx &x, int32_t people, bool blessed, const Vec3 &place, const BeastStory &story, int32_t record);

// Ruins That Remain (ruins.cpp): the mark a village's ending leaves, taken while it still stands (its
// material, size, works and land as they are now); the caller sets the record id and the clue.
Mark ruin_mark(Ctx &x, const Group &g, RuinCause cause, bool burned, MarkKind kind);

// Sprint 7 (peoples.cpp): once a year, the routes, the peoples and their
// contacts; every season, trade and raids; pioneers at the harvest.
void yearly_peoples(Ctx &x);
void seasonal_contact(Ctx &x);
void send_pioneers(Ctx &x);
void send_voyagers(Ctx &x);  // planetwide: across the open sea to new land
// Sprint 7 (chronicles.cpp): a few voices a season.
void seasonal_voices(Ctx &x, const std::vector<int32_t> &first_weather = {});
void reconcile_recurring_voices(Ctx &x, const std::vector<RecurringVoiceKey> &roles);
// Sprint 7 (river_tool.cpp): trouble on a moved river's old or new course, traced back to the move.
void trace_river(Ctx &x, Problem &p);
// Sprint 7 (myths.cpp): the stories acts become.
void river_stories(Ctx &x);
void yearly_stories(Ctx &x);
void weather_story(Ctx &x, const WeatherEvent &e, const RecordEntry &act);
void flood_story(Ctx &x, const Problem &p);
// Sprint 10 (land_tools.cpp): once a year, a route through or a village on
// reshaped ground, and the first use of salt laid bare, told and traced back.
void yearly_land(Ctx &x);
// Restless Ground (upheaval.cpp): the season's eruptions, earthquakes and their signs.
void seasonal_ground(Ctx &x);
void lose_people(Society &s, Group &g, double dead, double left);
// Whether a settlement is large enough and supplied enough to keep boats (economy.cpp).
bool keeps_boats(const Group &g);
// Trouble where a stroke turned a river's water away (or toward), traced back to it.
void trace_land(Ctx &x, Problem &p);
// After a group is founded where best_land chose: if a story changed the choice, say so.
void story_turned(Ctx &x, const Group &g);

// Towns and Cities (settlements.cpp): once a year, names, roles, ranks, and footprints that grow and shrink.
void yearly_settlements(Ctx &x);
bool can_work_more_land(Ctx &x, const Group &g, const std::vector<int32_t> &taken);

// Living Resources (living.cpp): the best kind a group could use on its land,
// held or growing wild there (*wild: wild only), its factor on fields (0),
// floodplain (1) or grass (2), taming one, and the year's taming and spread.
int usable_kind(Ctx &x, const Group &g, bool animal, bool *wild);
double kind_factor(SocietyWorld &world, const Group &g, int k, int cell, int which);
// `strain`: the kind as bred where it came from (Group::adapt units; 0 from the wild).
void tame(Ctx &x, Group &g, int k, bool wild, std::vector<uint16_t> *people_bits, int16_t strain = 0);
void yearly_sickness(Ctx &x);  // Living Resources: herd sickness rises, passes and kills
void yearly_breeding(Ctx &x);  // and kinds are bred for the land they are grown on
void yearly_living(Ctx &x);
// Living ecology (wildlife_people.cpp): the year of the planet's animals, and of people's dealings with them.
void yearly_wildlife(Ctx &x);
void yearly_wonders(Ctx &x);  // Legendary biomes (wonders_people.cpp)

// Sprint 11 (economy.cpp): goods, trade and seafaring.
std::array<double, economy::kKinds> food_parts(const LandYield &y, Way way, bool gathering);
void econ_begin_season(Group &g);
void econ_follow(Group &g);
void econ_store(Group &g, const std::array<double, economy::kKinds> &parts, double amount);
void econ_grow(Group &g, const std::array<double, economy::kKinds> &parts, double amount);
void econ_harvest(Group &g);
void econ_forget_crop(Group &g);
void econ_take(Group &g, double amount, bool eaten);
void econ_spoil(Group &g, double years);
void econ_cap(Group &g, double cap);
double econ_cache_food(Group &g, double amount);
void econ_recover_cache(Group &g);
double mineral_share(const Group &g, int k);
// Phase 4: each worked mineral's best nearby deposit (yield factor and root cell for depletion).
struct WorkedOre {
    uint32_t mask = 0;
    std::array<int32_t, economy::kKinds> root{};
    std::array<double, economy::kKinds> factor{};
    std::array<double, economy::kKinds> reserve{};
};
WorkedOre prospect_ore(Ctx &x, Group &g);
uint32_t prospect(Ctx &x, Group &g);
void draw_ore(Ctx &x, const Group &g, int root_cell, int good, double amount, double reserve);
double ore_yield_factor(const Society &s, const Group &g, const SocietyWorld::Outcrop &rock);
void econ_crafts(Ctx &x, Group &g);
void econ_split(Group &from, Group &to, double share);
double timber_store_factor(const Group &g);
double timber_growth_factor(const Group &g);
// Wool wanted a person a year: for warmth in a cold land, and by a town's weavers (economy.h).
double wool_need(const Group &g, const LandYield &y);
// `g` (optional): the village making it, whose fibre plants add to the land's fibre and whose flock gives wool (living.h).
double make_rate(SocietyWorld &world, int cell, int good, const Group *g = nullptr);
// The economy works ordinary salt at home or in one adjacent district.
// An optional source edit supplies the post-edit salt flag for its districts.
int salt_source(SocietyWorld &world, int cell, const std::vector<int32_t> &edited = {}, bool add = false);
double salt_basin(SocietyWorld &world, int cell);
bool makes_well(SocietyWorld &world, int cell, int good, const Group *g = nullptr);
int specialty_of(SocietyWorld &world, int cell, const std::array<double, economy::kKinds> &asked, const Group *g = nullptr);
std::string link_closed(Ctx &x, const TradeLink &l, const std::vector<int32_t> *index = nullptr);
void build_links(Ctx &x);
void seasonal_trade(Ctx &x);
void yearly_trade(Ctx &x);
void build_bridges(Ctx &x);  // a people with the labour bridges a river where goods cross by ferry or raft
CrossingServices services_of(const Society &s, SocietyWorld &world);

// Knowledge travels (culture.cpp): practices, language, belief and political organization.
LandYield worked_land(const LandYield &land, const Group &g);  // the land as its weirs, groves, gardens and milking make it
double garden_food(const LandYield &land, const Group &g);     // what a place without fields grows in its beds
double larder_spoil(const Group &g);                           // smoked meat, fish and game spoiling, relative
double larder_room(const Group &g);                            // the stores' room for a place without fields, relative
double felt_warmth(const Group &g);                            // cold kept out by felt
double plot_land(SocietyWorld &world, const Group &g, int cell);
// Research only (sim/mobility.h). What a season's round gives on land like this, at most `kMostCamps` camps: `fresh`
// ranges nobody camped on this year, and `shores` stretches of water. `camps`: how many of them it takes.
double round_food(const Group &g, const LandYield &y, const SeasonWeather &w, int sy, double herd, double fresh, double shores,
                  int *camps = nullptr);
double fresh_ground(const Group &g, const LandYield &y, int cell, double now);  // ranges left in this cell
double shores_of(const LandYield &y);
void use_ground(Group &g, int camps);  // a season stayed in this cell, in so many camps
mobility::Choice weigh_settling(Ctx &x, const Group &g, int next_season);  // changes nothing
void leave_camp(Group &g, double now);                          // before it moves: the camp is remembered
double camp_standing(const Group &g, int cell, double now);     // the building left at a camp it remembers
void reach_camp(Group &g, double now);                          // after it moves: a remembered camp is taken up again
void part_bands(Ctx &x);
// The Dawn of Peoples (sim/dawn.h, dawn.cpp). Each does nothing in an ordinary world.
void dawn_begin(Society &s, SocietyWorld &world, const dawn::Rules &rules);  // before the first season
void dawn_season(Ctx &x, int sy);                                 // who works which ground, and what is there
void dawn_gathered(Ctx &x, const Group &g, const LandYield &reached, const SeasonWeather &w, int sy, double herd, double got);
void dawn_arrived(Ctx &x, Group &g, const Group *from);           // on new ground; `from`: the community they left
void dawn_moved(Ctx &x, const Group &g, int from, bool whole_village);
void dawn_parting(Ctx &x, bool harvest);                          // founding, scouts, kin, and the end of a community
void dawn_settle(Ctx &x, Group &g, const LandYield &y, int sy, bool flooded);
void dawn_gardens(Ctx &x, Group &g, const LandYield &y, const SeasonWeather &w, int sy);
double dawn_camp_food(Ctx &x, const Group &g, int cell, const SeasonWeather &w, int sy);
bool dawn_knows(Ctx &x, const Group &g, int cell);
double dawn_wild(SocietyWorld &world, const Group &g);
double dawn_growth(const Group &g, double room);                  // births a year, over the way of life's own
double dawn_room(const Group &g);
double dawn_low_water(const Group &g, const LandYield &y, const SeasonWeather &w);  // 1 but for a river's fish under the ecology rules                                 // years of food they can keep
double hands_left(const Group &g);                                // the share of hands at the gathering (1 in an ordinary world)
void village_founded(Ctx &x, const Group &g, const std::string &cause);
void watch_season(const Society &s, SocietyWorld &world);
double cell_land(SocietyWorld &world, const Group &g, int cell);
double culture_land(SocietyWorld &world, const Group &g);  // the land a group works, with its practices
double culture_labour(const Group &g);                     // a worker's food, relative to way_labour
double hands_free(const Group &g);                         // the share of hands on their own food
void culture_shield(const Group &g, SeasonFood &f);        // canals keep part of a flood's or a low river's loss
double record_level(const Group &g);                        // how well their accounts are kept, 0 to 1 (counting.cpp)
double money_level(const Group &g);                         // how far goods pass for a medium, 0 to 1 (counting.cpp)
double move_food(Group &from, Group &to, double amount);    // food between two stores, kind by kind (culture.cpp)
double keeper_want(const Group &g);                         // the keepers its practices ask (counting.cpp)
double teaching_strength(const Group &g);                   // how well it teaches, 0 to 1
void yearly_keepers(Ctx &x);                                // keepers trained, and lost to hungry years
void yearly_civic(Ctx &x);                                  // water, works, machines and sickness (civic.cpp)
void works_season(Ctx &x, Group &g);                        // what its workshops and engines do (industry.cpp)
void yearly_industry(Ctx &x);                               // what is built, mended and lost (industry.cpp)
void seasonal_credit(Ctx &x);                               // loans given, repaid and broken (counting.cpp)
double granary_spoil(const Group &g);                      // grain's spoiling, relative
double drying_spoil(const Group &g);                       // fresh fish's spoiling, relative
double granary_room(const Group &g);                       // the stores' room, relative
// Capabilities You Can See (culture.h).
double pottery_spoil(const Group &g);                      // grain's and wild food's spoiling, relative
double timber_tools(const Group &g);                       // home timber made, relative (copper and iron working)
double needs_timber(const Group &g);                       // timber needed, relative (masonry)
double needs_fiber(const Group &g);                        // fibre needed, relative (weaving)
double weavers(const Group &g);                            // how fully they weave, 0 to 1
double both_use(const Society &s, const TradeLink &l, int p);  // how fully both ends of a link use a practice, 0 to 1
double voyage_reach(const Group &port, double years_at_sea);   // the days under sail its voyagers dare
void sync_roads(Society &s, SocietyWorld &world);          // the world's road cells follow the society's roads
const std::vector<culture::Known> &first_use_bits(Society &s, int cells);  // per cell, the capabilities logged there
void carry_culture(const Group &from, Group &to);          // migrants: habits go, works stay
void carry_annals(Society &s, const SocietyWorld &world, const Group &from, Group &to, double now);
bool teach_with_annal(Society &s, const SocietyWorld &world, Group &g, int p, int32_t from_people, int32_t from_cell,
                      int32_t from_annal, double now, bool always_record = false);
void leave_works(Group &g);                                // a village moved
void new_people_culture(Ctx &x, int32_t from, int32_t to);
void yearly_culture(Ctx &x);
void seasonal_culture(Ctx &x);                             // the chief's stores to the hungry
double war_muster(const Society &s, const Group &g);
double war_shield(const Group &g);
double raid_take_shield(const Group &g);
double raid_kill_shield(const Group &g);
double raid_reluctance(const Society &s, int32_t raider, int32_t target);
int press_seasons(const Society &s, int32_t people, int32_t other);
void war_front(Ctx &x, Contact &c, const std::vector<Group *> &fa, const std::vector<Group *> &fb);
void war_dead(Ctx &x, int32_t people, double dead);
void raided(Ctx &x, Group &target, int32_t raider, double killed);
void after_war(Ctx &x, Contact &c);

// Powers That Grow (powers.cpp).
// Acts followed (goals.cpp): how one came out (Verdict), or 0 while it has not shown; the community it is judged at.
int judge(Society &s, SocietyWorld &world, Watch &w);
const Group *community(const Society &s, const Watch &w);
std::vector<const Group *> groups_at(const Society &s, const SocietyWorld &world, const std::vector<int32_t> &cells);
void season_play(Ctx &x);  // Sandbox and Chronicles: interventions judged, resource edits told (modes.cpp)
void season_powers(Ctx &x, bool harvest);  // towns, cities and new lands each season; the income at the harvest; what springs and passes did
void seasonal_outbreaks(Ctx &x);           // plague and blight: the toll, the spread, the end
double plague_crowding(const Group &g);    // how hard a plague strikes a place, relative to a village

}  // namespace societas::detail
