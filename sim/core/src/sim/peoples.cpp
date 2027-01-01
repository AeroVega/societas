// Peoples that geography sets apart (sprint 7): routes, peoples, contact,
// trade and raids. See sim/peoples.h for the rules and their facts.
#include "societas/sim/peoples.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>
#include <queue>

#include "societas/sim/living.h"
#include "societas/sim/ruins.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"
#include "societas/util/thread_scratch.h"
#include "society_internal.h"

namespace societas {

using namespace detail;

const char *life_way_name(LifeWay w) {
    switch (w) {
        case LifeWay::Foragers: return "hunters and gatherers";
        case LifeWay::Fishers: return "fishers";
        case LifeWay::Herders: return "herders";
        case LifeWay::Farmers: return "farmers";
        case LifeWay::RiverFarmers: return "river farmers";
    }
    return "hunters and gatherers";
}

const char *life_way_food(LifeWay w) {
    switch (w) {
        case LifeWay::Foragers: return "game and wild plants";
        case LifeWay::Fishers: return "fish and shellfish from the shore, which don't fail when the rain does";
        case LifeWay::Herders: return "milk and meat from herds that follow the grass";
        case LifeWay::Farmers: return "grain from fields the rain waters";
        case LifeWay::RiverFarmers: return "grain from fields the river floods";
    }
    return "game and wild plants";
}

// --- Saves ------------------------------------------------------------------------------

void People::save(ByteWriter &w) const {
    w.put(id);
    w.put(parent);
    w.put_string(name);
    w.put<uint8_t>(renamed ? 1 : 0);
    w.put(founded_years);
    put_vec(w, home);
    w.put_string(barrier);
    w.put_string(origin);
    w.put(static_cast<int32_t>(way));
    w.put<uint8_t>(salt ? 1 : 0);
    w.put<uint8_t>(salt_traded ? 1 : 0);
    w.put(population);
    w.put(groups);
    // Sprint 11 (save version 12).
    w.put(sail_since);
    w.put(boat_years);
    w.put(sail_record);
    culture.save(w);  // knowledge travels (save version 14)
}

bool People::load(ByteReader &r) {
    int32_t wy = 0;
    return r.get(id) && r.get(parent) && r.get_string(name, 256) && get_bool(r, renamed) &&
           get_finite(r, founded_years) && get_vec(r, home) && r.get_string(barrier, 4096) &&
           r.get_string(origin, 4096) && r.get(wy) && wy >= 0 && wy <= kLastLifeWay &&
           (way = static_cast<LifeWay>(wy), true) && get_bool(r, salt) && get_bool(r, salt_traded) &&
           get_finite(r, population) && r.get(groups) && get_finite(r, sail_since) && get_finite(r, boat_years) &&
           boat_years >= 0.0 && r.get(sail_record) && culture.load(r);
}

void Contact::save(ByteWriter &w) const {
    w.put(a);
    w.put(b);
    w.put(cost);
    w.put(group_a);
    w.put(group_b);
    put_ids(w, path);
    w.put(met_years);
    w.put<uint8_t>(current ? 1 : 0);
    w.put(static_cast<int32_t>(state));
    w.put(last_trade_years);
    w.put(last_raid_years);
    w.put(food_ab);
    w.put(food_ba);
    w.put(food_total);
    w.put(lean_years_carried);
    w.put<uint8_t>(salt_ab ? 1 : 0);
    w.put<uint8_t>(salt_ba ? 1 : 0);
    w.put(threat_ab);
    w.put(threat_ba);
    w.put(threat_record);
    w.put(record);
    w.put(trade_record);
    w.put(salt_record);
    w.put(raid_record);
    w.put(raids);
    w.put(carried_last);
    w.put<uint8_t>(war ? 1 : 0);
    w.put(war_since);
    w.put(war_ended_years);
    w.put(war_seasons);
    w.put(pressed_a);
    w.put(pressed_b);
    w.put(war_record);
    w.put(war_cells);
    w.put(war_cells_start);
    w.put(war_stake);
    w.put(war_deaths_a);
    w.put(war_deaths_b);
    w.put(war_strength_a);
    w.put(war_strength_b);
    w.put(war_left_a);
    w.put(war_left_b);
    put_vec(w, war_place);
    w.put(war_push);
    w.put(war_by);
    w.put(war_eased);
    culture.save(w);  // knowledge travels (save version 14)
}

bool Contact::load(ByteReader &r, int cells) {
    int32_t st = 0;
    if (!r.get(a) || !r.get(b) || !get_finite(r, cost) || !r.get(group_a) || !r.get(group_b) || !get_ids(r, path) ||
        !get_finite(r, met_years) || !get_bool(r, current) || !r.get(st) || st < 0 || st > 2 ||
        !get_finite(r, last_trade_years) || !get_finite(r, last_raid_years) || !get_finite(r, food_ab) ||
        !get_finite(r, food_ba) || !get_finite(r, food_total) || !r.get(lean_years_carried) || !get_bool(r, salt_ab) ||
        !get_bool(r, salt_ba) || !r.get(threat_ab) || !r.get(threat_ba) || !r.get(threat_record) || !r.get(record) ||
        !r.get(trade_record) || !r.get(salt_record) || !r.get(raid_record) || !r.get(raids) ||
        !get_finite(r, carried_last) || carried_last < 0.0)
        return false;
    if (!get_bool(r, war) || !get_finite(r, war_since) || !get_finite(r, war_ended_years) || !r.get(war_seasons) ||
        !r.get(pressed_a) || !r.get(pressed_b) || !r.get(war_record) || !r.get(war_cells) || !r.get(war_cells_start) || !get_finite(r, war_stake) ||
        !get_finite(r, war_deaths_a) || !get_finite(r, war_deaths_b) || !get_finite(r, war_strength_a) ||
        !get_finite(r, war_strength_b) || !r.get(war_left_a) || !r.get(war_left_b) || !get_vec(r, war_place) ||
        !get_finite(r, war_push) || !r.get(war_by) || !r.get(war_eased) || !culture.load(r))
        return false;
    state = static_cast<ContactState>(st);
    for (const int32_t c : path)
        if (c < 0 || c >= cells) return false;
    return true;
}

void Mark::save(ByteWriter &w) const {
    w.put(cell);
    w.put(years);
    w.put(static_cast<int32_t>(kind));
    w.put(people);
    w.put(toward);
    w.put(group);
    w.put(myth);
    w.put(record);
    w.put_string(clue);
    w.put(static_cast<int32_t>(cause));
    w.put<uint8_t>(burned ? 1 : 0);
    w.put(material);
    w.put(reclaim);
    w.put(works);
    w.put(homes);
    w.put(level);
    w.put(later_years);
    w.put(later_people);
}

bool Mark::load(ByteReader &r, int cells) {
    int32_t k = 0, c = 0;
    uint8_t b = 0;
    if (!r.get(cell) || !get_finite(r, years) || !r.get(k) || k < 0 || k > kLastMarkKind || !r.get(people) ||
        !r.get(toward) || toward < -1 || toward >= cells || !r.get(group) || !r.get(myth) || !r.get(record) ||
        !r.get_string(clue, 4096))
        return false;
    if (!r.get(c) || c < 0 || c > kLastRuinCause || !r.get(b) || !r.get(material) || material < 0 || material > 3 ||
        !r.get(reclaim) || !(reclaim >= 0.0f && reclaim <= 1.0f) || !r.get(works) || works >= 64u || !r.get(homes) ||
        homes < 0 || homes > 1000 || !r.get(level) || level < 0 || level > kLastSettlementLevel || !get_finite(r, later_years) ||
        !r.get(later_people))
        return false;
    kind = static_cast<MarkKind>(k);
    cause = static_cast<RuinCause>(c);
    burned = b != 0;
    return cell >= 0 && cell < cells;
}

// --- Names ----------------------------------------------------------------------------------

namespace {

// Every world draws its own sound from these: a handful of consonants and
// vowels, so its names sound like one family of languages.
constexpr const char *kOnsets[] = {"b", "d", "g", "h", "k", "l", "m", "n", "p", "r", "s", "t", "v", "z", "sh", "th", "y", "w"};
constexpr const char *kVowels[] = {"a", "e", "i", "o", "u", "a", "i", "ai", "au", "ei"};
constexpr const char *kCodas[] = {"n", "r", "s", "l", "k", "m", "sh", "t"};
constexpr int kOnsetCount = sizeof(kOnsets) / sizeof(kOnsets[0]);
constexpr int kVowelCount = sizeof(kVowels) / sizeof(kVowels[0]);
constexpr int kCodaCount = sizeof(kCodas) / sizeof(kCodas[0]);

struct Sound {
    int onsets[7], vowels[4], codas[3];
};

Sound world_sound(uint64_t seed) {
    Sound s{};
    uint64_t st = hash64(seed ^ 0x50EC1E7A5ull);
    for (int &o : s.onsets) o = static_cast<int>(splitmix64(st) % kOnsetCount);
    for (int &v : s.vowels) v = static_cast<int>(splitmix64(st) % kVowelCount);
    for (int &c : s.codas) c = static_cast<int>(splitmix64(st) % kCodaCount);
    return s;
}

std::string make_name(uint64_t seed, uint64_t key, int min_syllables, int max_syllables) {
    const Sound snd = world_sound(seed);
    uint64_t st = hash64(seed ^ key * 0x9E3779B97F4A7C15ull);
    const int syllables = min_syllables + static_cast<int>(splitmix64(st) % (max_syllables - min_syllables + 1));
    std::string out;
    for (int i = 0; i < syllables; ++i) {
        // Now and then a syllable starts with its vowel (but not two in a row).
        const bool bare = i > 0 && splitmix64(st) % 6 == 0 && !out.empty() &&
                          std::string("aeiou").find(out.back()) == std::string::npos;
        if (!bare) out += kOnsets[snd.onsets[splitmix64(st) % 7]];
        out += kVowels[snd.vowels[splitmix64(st) % 4]];
    }
    if (splitmix64(st) % 2 == 0) out += kCodas[snd.codas[splitmix64(st) % 3]];
    if (!out.empty() && out[0] >= 'a' && out[0] <= 'z') out[0] = static_cast<char>(out[0] - 'a' + 'A');
    return out;
}

}  // namespace

std::string person_name(uint64_t seed, uint64_t key) { return make_name(seed, 0x7E50000000ull ^ key, 2, 2); }

int32_t region_at(const Vec3 &dir) { return HexGrid::get(kRegionLevel)->cell_at(normalize(dir)); }

std::string region_name(uint64_t seed, const Vec3 &dir, const NameBook *book) {
    const int32_t region = region_at(dir);
    if (book) {
        const auto it = book->regions.find(region);
        if (it != book->regions.end()) return it->second;
    }
    return make_name(seed, 0x2E61000000ull + static_cast<uint64_t>(region), 2, 3);
}

void NameBook::save(ByteWriter &w) const {
    w.put(static_cast<uint32_t>(regions.size()));
    for (const auto &[k, v] : regions) {
        w.put(k);
        w.put_string(v);
    }
    w.put(static_cast<uint32_t>(features.size()));
    for (const auto &[k, v] : features) {
        w.put(k);
        w.put_string(v);
    }
    w.put(static_cast<uint32_t>(lives.size()));
    for (const auto &[k, v] : lives) {
        w.put(k);
        w.put_string(v);
    }
    std::vector<uint64_t> in_order(used.begin(), used.end());  // the same names, the same bytes
    std::sort(in_order.begin(), in_order.end());
    w.put(static_cast<uint32_t>(in_order.size()));
    for (const uint64_t k : in_order) w.put(k);
}

bool NameBook::load(ByteReader &r, uint32_t version) {
    used.clear();
    regions.clear();
    features.clear();
    lives.clear();
    const int region_cells = HexGrid::get(kRegionLevel)->cell_count();
    uint32_t n = 0;
    if (!r.get(n) || n > static_cast<uint32_t>(region_cells)) return false;
    for (uint32_t i = 0; i < n; ++i) {
        int32_t k = 0;
        std::string v;
        if (!r.get(k) || k < 0 || k >= region_cells || !r.get_string(v, 256) || v.empty() || !regions.emplace(k, v).second) return false;
    }
    if (!r.get(n) || n > 1u << 20) return false;
    for (uint32_t i = 0; i < n; ++i) {
        int64_t k = 0;
        std::string v;
        if (!r.get(k) || k < 0 || !r.get_string(v, 256) || v.empty() || !features.emplace(k, v).second) return false;
    }
    if (!r.get(n) || n > 1u << 20) return false;
    for (uint32_t i = 0; i < n; ++i) {
        int32_t k = 0;
        std::string v;
        if (!r.get(k) || k < 0 || !r.get_string(v, 256) || v.empty() || !lives.emplace(k, v).second) return false;
    }
    if (version < 56) return true;  // (name_places keeps those of the places standing)
    if (!r.get(n) || n > 1u << 24 || n > r.remaining() / sizeof(uint64_t)) return false;
    for (uint32_t i = 0; i < n; ++i) {
        uint64_t k = 0;
        if (!r.get(k)) return false;
        used.insert(k);
    }
    return true;
}

// --- Helpers ----------------------------------------------------------------------------------

namespace {


// What a path crosses, in words: "the mountains", "the desert", "the sea",
// "the cold", or "" when it is only far.
std::string barrier_kind(SocietyWorld &world, const std::vector<int32_t> &path) {
    double height = 0.0, desert = 0.0, cold = 0.0, sea = 0.0, total = 0.0;
    for (const int32_t c : path) {
        const TravelCost t = world.travel_parts(c);
        height += t.height;
        desert += t.desert;
        cold += t.cold;
        sea += t.sea;
        total += t.total();
    }
    const double most = std::max({height, desert, cold, sea});
    if (path.empty() || most < 0.3 * total || most < 2.0) return "";
    if (most == height) return "the mountains";
    if (most == sea) return "the sea";
    if (most == desert) return "the desert";
    return "the cold";
}

// A route in words: "a few days along the river", "a hard way over the mountains".
std::string route_words(SocietyWorld &world, const std::vector<int32_t> &path, double cost) {
    double river = 0.0;
    for (const int32_t c : path) river -= world.travel_parts(c).river;
    const std::string across = barrier_kind(world, path);
    const std::string days = thousands(std::max(1.0, std::round(cost))) + (std::round(cost) <= 1.0 ? " day" : " days");
    if (across == "the sea") return "a hard way across the sea, about " + days + " by boat";
    if (!across.empty()) return std::string("a hard way ") + (across == "the mountains" ? "over " : "across ") + across + ", about " + days + " on foot";
    if (river > 0.15 * cost) return "an easy way along the river, about " + days;
    return "a way of about " + days + " on foot";
}

Group *group_by_id(Society &s, int32_t id) { return s.group(id); }

// The groups of a people near a route's end: they trade, and are raided, along it.
std::vector<Group *> market(Ctx &x, int32_t people, int32_t end_group) {
    std::vector<Group *> out;
    const Group *end = group_by_id(x.s, end_group);
    if (!end || end->people != people) return out;
    const Vec3 at = x.world.grid().center(end->cell);
    for (Group &g : x.s.groups)
        if (g.people == people && g.population > 0.0 &&  // (a village emptied by war this season is gone)
            x.world.distance_km(at, x.world.grid().center(g.cell)) <= peoples::kMarketKm)
            out.push_back(&g);
    return out;
}

double people_in(const std::vector<Group *> &gs) {
    double n = 0.0;
    for (const Group *g : gs) n += g->population;
    return n;
}

LifeWay group_life(SocietyWorld &world, const Group &g) {
    const LandYield &y = world.land(g.cell);
    switch (g.way) {
        case Way::Farming: return y.floodplain > y.fields ? LifeWay::RiverFarmers : LifeWay::Farmers;
        case Way::Herding: return LifeWay::Herders;
        case Way::Foraging: break;
    }
    return y.forage_water >= 0.5 * y.forage && y.forage_water > 0.0 ? LifeWay::Fishers : LifeWay::Foragers;
}

bool salt_near(SocietyWorld &world, int cell) {
    if (world.land(cell).salt) return true;
    const HexGrid &g = world.grid();
    for (int e = g.neighbor_begin(cell); e < g.neighbor_end(cell); ++e)
        if (world.land(g.neighbor(e)).salt) return true;
    return false;
}

// Moves a whole group to new land (a place abandoned after a raid).
void relocate(Ctx &x, Group &g, int cell) {
    leave_works(g);  // knowledge travels: canals and palisades stay with the place
    survival_relocate(x, g, cell);
}

}  // namespace

// --- Spoilage, pioneers ------------------------------------------------------------------------

namespace detail {

void send_pioneers(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    int sent = 0;
    const size_t n_groups = s.groups.size();
    TakenLand taken = taken_land(s);  // kept as pioneers settle
    const auto may_send = [&](const Group &g) {
        return !(g.survival.mobile() || x.now < g.pioneer_look_years || crowding(s, world, g) < world.research_rules().split_crowding ||
                 x.now - g.last_pioneer_years < peoples::kPioneerCooldownYears ||
                 x.now - g.last_split_years < 1.0 || !can_found(g, peoples::kPioneerShare) || stay_and_grow(world, g, x.now));
    };
    // Simulation Pace: the searches out from every village that may send
    // pioneers, on the worker threads, before the villages take their turns
    // in order. The ground's costs don't change in between, so each is the
    // search the village would make in turn: every cell reached, in order,
    // with its days. (A village whose near land turns out free wastes its.)
    std::vector<int32_t> senders;
    std::vector<int32_t> sender_of(n_groups, -1);
    for (size_t i = 0; i < n_groups; ++i)
        if (may_send(s.groups[i])) {
            sender_of[i] = static_cast<int32_t>(senders.size());
            senders.push_back(static_cast<int32_t>(i));
        }
    std::vector<std::vector<std::pair<int32_t, double>>> routes(senders.size());
    parallel_for(static_cast<int>(senders.size()), 64, [&](int begin, int end) {
        const SocietyWorld::ThreadSearch own(world);
        for (int k = begin; k < end; ++k) {
            const std::vector<int32_t> &reached = world.search({s.groups[senders[k]].cell}, peoples::kPioneerCost);
            routes[k].reserve(reached.size());
            for (const int32_t c : reached) routes[k].emplace_back(c, world.searched_cost(c));
        }
    }, 4);
    for (size_t i = 0; i < n_groups && sent < peoples::kPioneersPerYear; ++i) {
        Group &g = s.groups[i];
        if (!may_send(g)) continue;
        const double need = g.population * peoples::kPioneerShare * 1.5;
        // Only where the near land is full.
        bool near_free = false;
        for (const int c : world.rings(g.cell, people::kSplitReach)) {
            const LandYield &y = world.land(c);
            if (y.land && y.settle && std::max({y.forage, y.farm(), y.herding()}) >= need && open_to_settlers(world, taken, c) &&
                living::settle_value(s, world, g, c) >= need) {
                near_free = true;
                break;
            }
        }
        if (near_free) continue;
        // The best free land a route reaches.
        std::vector<std::pair<int32_t, double>> searched;
        if (sender_of[i] < 0) {  // (not foreseen above)
            for (const int32_t c : world.search({g.cell}, peoples::kPioneerCost)) searched.emplace_back(c, world.searched_cost(c));
        }
        const std::vector<std::pair<int32_t, double>> &reached = sender_of[i] >= 0 ? routes[sender_of[i]] : searched;
        int best = -1, plain_best = -1;
        double best_score = 0.0, best_cost = 0.0, plain_score = 0.0;
        for (const auto &[c, cost] : reached) {
            const LandYield &y = world.land(c);
            if (!y.land || !y.settle || std::max({y.forage, y.farm(), y.herding()}) < need || !open_to_settlers(world, taken, c)) continue;
            const double k = living::settle_value(s, world, g, c);  // Living Resources: as their crops and herds make it
            if (k < need) continue;
            const double jitter = 0.9 + 0.2 * unit(key_of(world.seed(), 0x91013Eull ^ static_cast<uint64_t>(s.season),
                                                          static_cast<uint64_t>(g.id), static_cast<uint64_t>(c)));
            const double plain = k * (1.0 - cost / (1.5 * peoples::kPioneerCost)) * founding_draw(world, taken, c) * jitter;
            const double score = plain * story_pull(s, world, g.people, c);
            if (score > best_score) {
                best_score = score;
                best = c;
                best_cost = cost;
            }
            if (plain > plain_score) {
                plain_score = plain;
                plain_best = c;
            }
        }
        if (best < 0) {
            g.pioneer_look_years = look_again(world.seed(), g, x.now, std::max(g.last_pioneer_years, g.founded_years), 2);  // planetwide: no route leads to free land yet
            continue;
        }
        x.story_chosen = x.story_shunned = -1;
        if (plain_best >= 0 && plain_best != best) {
            if (story_pull(s, world, g.people, best) > 1.0) x.story_chosen = best;
            if (story_pull(s, world, g.people, plain_best) < 1.0) x.story_shunned = plain_best;
        }
        world.search({g.cell}, peoples::kPioneerCost);  // again, for its way back
        const std::vector<int32_t> path = world.path_back(best);
        g.last_pioneer_years = x.now;
        g.last_split_years = x.now;
        const std::string from_place = g.place;
        taken.take(best);
        Group &p = found_group(x, s.groups[i], best, peoples::kPioneerShare, x.now);
        settle_in_aggregate(s, world, s.groups[i], p);
        p.last_pioneer_years = x.now;
        ++sent;
        story_turned(x, p);
        // A journey across a real barrier is worth telling, now and then.
        const std::string across = barrier_kind(world, path);
        double hardest = 0.0;
        for (const int32_t c : path) hardest = std::max(hardest, world.travel(c));
        bool told_lately = false;
        for (auto it = s.record.rbegin(); it != s.record.rend() && x.now - it->years < 30.0; ++it)
            told_lately = told_lately || (it->kind == RecordKind::Settled && it->people == p.people &&
                                          it->title.rfind("Pioneers", 0) == 0);
        if (best_cost > peoples::kTouchCost && !across.empty() && hardest >= 3.5 && !told_lately) {
            RecordEntry e;
            e.years = x.now;
            e.kind = RecordKind::Settled;
            e.title = "Pioneers cross " + across + " to " + p.place;
            e.text = sentence(people_words(p.population)) + " leave " + from_place + ", where every field is worked, and cross " +
                     across + " to settle " + p.place + ".";
            e.cause = "The land near them is full. Few will follow such a hard way: out of touch with the rest of " +
                      who(x, p.people) + ", they may in time become a people of their own.";
            e.has_place = true;
            e.place = world.grid().center(p.cell);
            e.people = p.people;
            s.add(e);
        }
        const Group copy = p;
        firsts_for(x, copy);
    }
}

namespace {
// A village on a coast that keeps boats, of a people that sails out of sight of land.
bool port_with_boats(SocietyWorld &world, const Group &g) {
    return !g.survival.mobile() && world.land(g.cell).coast && g.population >= economy::kMinBoatPeople &&
           g.econ.timber_met >= economy::kBoatMet && g.econ.fiber_met >= economy::kBoatMet;
}
}  // namespace

// Planetwide: voyages. A crowded port of a seafaring people, its near land
// full, sends a boatload across the open sea to free land on another shore.
void send_voyagers(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    if (x.now < s.storm_until) return;
    int sent = 0;
    const size_t n_groups = s.groups.size();
    TakenLand taken;
    bool have_taken = false;
    const int64_t year = static_cast<int64_t>(std::floor(x.now));
    for (size_t i = 0; i < n_groups && sent < voyages::kPerYear; ++i) {
        Group &g = s.groups[i];
        if (g.survival.mobile() || x.now < g.voyage_look_years || s.stormlore.closed(world, g.cell, x.now)) continue;
        const People *nation = s.people_of(g.people);
        if (!nation || nation->sail_since < 0.0) continue;
        // A port with boats kept, crowded, that did not just send people off. Plank ships carry more.
        const double share = voyages::kShare * (1.0 + culture::kPlankVoyagers * g.culture.use[culture::kPlankShips]);
        if (!port_with_boats(world, g) || crowding(s, world, g) < world.research_rules().split_crowding ||
            x.now - g.last_split_years < 1.0 || g.population * share < voyages::kMinVoyagers ||
            !can_found(g, share) || stay_and_grow(world, g, x.now))
            continue;
        // Not every crowded port sails every year.
        if (unit(key_of(world.seed(), 0x40Ea6Eull, static_cast<uint64_t>(g.id), static_cast<uint64_t>(year))) >= voyages::kSailChance)
            continue;
        if (!have_taken) {
            taken = taken_land(s);
            have_taken = true;
        }
        // How far they dare: farther with every generation at sea.
        const double reach = voyage_reach(g, x.now - nation->sail_since);
        const double need = g.population * share * 1.5;
        const int32_t home_mass = world.landmass(g.cell);
        int best = -1;
        double best_score = 0.0, best_days = 0.0;
        for (const SocietyWorld::Landfall &l : world.sea_reach(g.cell, reach)) {
            if (world.landmass(l.cell) == home_mass) continue;  // across the sea: another shore, not their own
            const LandYield &y = world.land(l.cell);
            if (!y.land || !y.settle || std::max({y.forage, y.farm(), y.herding()}) < need || !open_to_settlers(world, taken, l.cell)) continue;
            const double k = living::settle_value(s, world, g, l.cell);  // Living Resources: as their crops and herds make it
            if (k < need) continue;
            const double jitter = 0.9 + 0.2 * unit(key_of(world.seed(), 0x40Ea6Full ^ static_cast<uint64_t>(year),
                                                          static_cast<uint64_t>(g.id), static_cast<uint64_t>(l.cell)));
            const double score = k * (1.0 - l.days / (1.5 * reach)) * founding_draw(world, taken, l.cell) * jitter *
                                 story_pull(s, world, g.people, l.cell);
            if (score > best_score) {
                best_score = score;
                best = l.cell;
                best_days = l.days;
            }
        }
        if (best < 0) {
            g.voyage_look_years = look_again(world.seed(), g, x.now, std::max(g.last_split_years, g.founded_years), 3);  // no shore in reach with free land, yet
            continue;
        }
        // The first of their people on that land?
        const int32_t mass = world.landmass(best);
        bool first = true;
        for (const Group &o : s.groups) first = first && !(o.people == g.people && world.landmass(o.cell) == mass);
        const std::string from_place = g.place;
        const double km = world.distance_km(g.cell, best);
        g.voyage_look_years = x.now + voyages::kPortCooldownYears;
        g.last_split_years = x.now;
        taken.take(best);
        Group &v = found_group(x, s.groups[i], best, share, x.now);
        settle_in_aggregate(s, world, s.groups[i], v);
        s.challenges.note_landfall(s.groups[i].id, v.id, first);
        v.last_pioneer_years = x.now;
        v.voyage_look_years = x.now + voyages::kPortCooldownYears;
        ++sent;
        People *pp = s.people_of(v.people);
        bool told_lately = false;
        if (pp) {
            ++pp->voyages;
            told_lately = x.now - pp->last_voyage_years < 50.0;
            pp->last_voyage_years = x.now;
        }
        story_turned(x, v);
        if (first || !told_lately) {
            RecordEntry e;
            e.years = x.now;
            e.kind = RecordKind::Settled;
            e.title = first ? "Voyagers find new land at " + v.place : "Voyagers settle " + v.place;
            e.text = sentence(people_words(v.population)) + " sail from " + from_place + " across " +
                     thousands(std::round(km / 10.0) * 10.0) + " km of open sea, about " +
                     counted(std::max(1.0, std::round(best_days)), "day") + " under sail, and settle " + v.place + ".";
            e.cause = "Every field near " + from_place + " is worked, and " + who(x, v.people) +
                      " have sailed out of sight of land for " + thousands(std::round(x.now - nation->sail_since)) +
                      " years: they dare farther with every generation." +
                      (g.culture.uses(culture::kStarPaths) ? " Their pilots steer by the stars." : "") +
                      (g.culture.uses(culture::kPlankShips)  ? " Their ships are built of sewn planks."
                       : g.culture.uses(culture::kOutrigger) ? " Their canoes carry a float alongside."
                                                             : "");
            e.next = "Across the water they will rarely see the rest of " + who(x, v.people) +
                     ". Out of touch and living from new land, they may in time become a people of their own.";
            e.has_place = true;
            e.place = world.grid().center(v.cell);
            e.people = v.people;
            s.add(e);
            if (first) {
                news::Event ev;
                ev.kind = kInterruptSettled;
                ev.text = e.title;
                ev.has_place = true;
                ev.place = e.place;
                ev.group_id = v.id;
                ev.people_id = v.people;
                ev.people = v.population;
                ev.place_name = v.place;
                ev.first = news::FirstScope::Landmass;
                notify_event(x, std::move(ev));
            }
        }
        const Group copy = v;
        firsts_for(x, copy);
    }
}

// --- Once a year: the routes, the peoples, their contacts ------------------------------------------

namespace {

struct Link {
    int32_t a = -1, b = -1;  // group indices, a < b
    double cost = 0.0;
    int32_t u = -1, v = -1;  // the cells where their reaches meet (u reached from a, v from b)
};

struct UnionFind {
    std::vector<int32_t> p;
    explicit UnionFind(size_t n) : p(n) { std::iota(p.begin(), p.end(), 0); }
    int32_t find(int32_t i) {
        while (p[i] != i) i = p[i] = p[p[i]];
        return i;
    }
    void join(int32_t a, int32_t b) {
        a = find(a);
        b = find(b);
        if (a != b) p[std::max(a, b)] = std::min(a, b);
    }
};

std::vector<int32_t> link_path(SocietyWorld &world, const Link &l) {
    // From a's cell to b's: back from u to a reversed, then v back to b.
    std::vector<int32_t> pa = world.path_back(l.u);
    std::reverse(pa.begin(), pa.end());
    const std::vector<int32_t> pb = world.path_back(l.v);
    pa.insert(pa.end(), pb.begin(), pb.end());
    return pa;
}

// Sprint 9: a cluster's local practice: how most of them live, whether most
// have salt near, and whether most keep their houses above a flood line.
struct Practice3 {
    LifeWay way = LifeWay::Foragers;
    bool salt = false;
    bool flood = false;
};

Practice3 practice_of(Ctx &x, const std::vector<int32_t> &members) {
    std::array<double, 5> ways{};
    std::array<uint8_t, 5> seen_way{};
    double n = 0.0, salt = 0.0, flood = 0.0;
    for (const int32_t gi : members) {
        const Group &g = x.s.groups[gi];
        const int wi = static_cast<int>(group_life(x.world, g));
        if (wi >= 0 && wi < 5) {
            ways[static_cast<size_t>(wi)] += g.population;
            seen_way[static_cast<size_t>(wi)] = 1;
        }
        n += g.population;
        if (salt_near(x.world, g.cell)) salt += g.population;
        if (g.above_flood()) flood += g.population;
    }
    Practice3 p;
    double most = -1.0;
    for (int wi = 0; wi < 5; ++wi)
        if (seen_way[static_cast<size_t>(wi)] && ways[static_cast<size_t>(wi)] > most) {
            most = ways[static_cast<size_t>(wi)];
            p.way = static_cast<LifeWay>(wi);
        }
    p.salt = salt > 0.5 * n;
    p.flood = flood > 0.5 * n;
    return p;
}

int32_t practice_differs(const Practice3 &a, const Practice3 &b) {
    return (a.way != b.way ? peoples::kPracticeWay : 0) | (a.salt != b.salt ? peoples::kPracticeSalt : 0) |
           (a.flood != b.flood ? peoples::kPracticeFlood : 0);
}

// What differs, in words: "they live as herders, while the Folk live as farmers".
std::string practice_words(Ctx &x, const Practice3 &apart, const Practice3 &home, int32_t people) {
    const std::string them = who(x, people);
    std::vector<std::string> parts;
    if (apart.way != home.way)
        parts.push_back(std::string("they live as ") + life_way_name(apart.way) + ", while " + them + " live as " +
                        life_way_name(home.way));
    if (apart.salt != home.salt)
        parts.push_back(apart.salt ? "they cure their stores with salt from near at hand, which " + them + " lack"
                                   : "they have no salt to cure their stores, as " + them + " do");
    if (apart.flood != home.flood)
        parts.push_back(apart.flood ? "they build above the flood line, as " + them + " don't"
                                    : "they build on the flood ground, which " + them + " shun");
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) out += (i == 0 ? "" : "; ") + parts[i];
    return out;
}

// The record tells of a drift: a cluster out of touch that lives differently.
void note_drift(Ctx &x, const std::vector<int32_t> &members, int32_t lead, int32_t people, const Practice3 &apart,
                const Practice3 &home, double since) {
    Society &s = x.s;
    const Group &g = s.groups[lead];
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::People;
    e.title = "Drifting apart: " + g.place;
    double n = 0.0;
    for (const int32_t gi : members) n += s.groups[gi].population;
    e.text = sentence(people_words(n)) + " of " + who(x, people) + " around " + g.place + " have been out of touch with the rest for " +
             thousands(std::round(x.now - since)) + " years.";
    e.cause = "No short way links them to the rest of " + who(x, people) + " any more.";
    e.effect = sentence(practice_words(x, apart, home, people)) + ".";
    e.next = "If it lasts, they will become a people of their own. If the way between them opens again, they may not.";
    e.has_place = true;
    e.place = x.world.grid().center(g.cell);
    e.people = people;
    const int32_t id = s.add(e).id;
    for (const int32_t gi : members) s.groups[gi].drift_record = id;
}

void form_people(Ctx &x, const std::vector<int32_t> &cluster, int32_t from_people, const std::vector<int32_t> &barrier_path,
                 double apart_years, const std::string &drift) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    People np;
    np.id = s.next_people++;
    np.parent = from_people;
    np.name = choose_people_name(s, world.seed(), np.id);
    np.founded_years = x.now;
    np.origin = who(x, from_people);
    Vec3 sum{0.0, 0.0, 0.0};
    double n = 0.0;
    int32_t lead = cluster.front();
    for (const int32_t gi : cluster) {
        const Group &g = s.groups[gi];
        sum += world.grid().center(g.cell) * g.population;
        n += g.population;
        if (g.population > s.groups[lead].population) lead = gi;
    }
    np.home = length(sum) > 1e-12 ? normalize(sum) : world.grid().center(s.groups[lead].cell);
    const std::string across = barrier_kind(world, barrier_path);
    np.barrier = across.empty() ? "distance" : across;
    // Their way of life, from their land.
    std::array<double, 5> ways{};
    std::array<uint8_t, 5> seen_way{};
    for (const int32_t gi : cluster) {
        const int wi = static_cast<int>(group_life(world, s.groups[gi]));
        if (wi >= 0 && wi < 5) {
            ways[static_cast<size_t>(wi)] += s.groups[gi].population;
            seen_way[static_cast<size_t>(wi)] = 1;
        }
    }
    double most = -1.0;
    for (int wi = 0; wi < 5; ++wi)
        if (seen_way[static_cast<size_t>(wi)] && ways[static_cast<size_t>(wi)] > most) {
            most = ways[static_cast<size_t>(wi)];
            np.way = static_cast<LifeWay>(wi);
        }
    np.population = n;
    np.groups = static_cast<int32_t>(cluster.size());
    s.peoples.push_back(np);
    for (const int32_t gi : cluster) {
        s.groups[gi].people = np.id;
        s.groups[gi].apart_since = -1.0;
        s.groups[gi].diverged_since = -1.0;
        s.groups[gi].divergence = 0;
    }
    inherit_stories(s, from_people, np.id);
    inherit_lore(s, from_people, np.id);
    inherit_storm_lore(s, from_people, np.id);
    new_people_culture(x, from_people, np.id);  // knowledge travels: beliefs and words go with them; the chief stays
    const std::string name = "the " + np.name;
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::People;
    e.title = "A people of their own: " + name;
    e.text = sentence(people_words(n)) + " in " + thousands(static_cast<double>(cluster.size())) +
             (cluster.size() == 1 ? " place" : " places") + " around " + s.groups[lead].place + " have lived apart from " +
             np.origin + " for " + thousands(std::round(apart_years)) +
             " years. Their speech and their ways have drifted: they are a people of their own now, " + name + ".";
    double days = 0.0;
    for (const int32_t c : barrier_path) days += world.travel(c);
    const std::string far = days > 1.0 ? ", about " + thousands(std::round(days)) + " days' travel," : "";
    e.cause = across.empty()
                  ? "Distance set them apart: they live too far" + far + " from where " + np.origin +
                        " began to meet them often."
                  : sentence(across) + " set them apart: the way to where " + np.origin + " began crosses " + across +
                        far + " too hard to travel often.";
    if (!drift.empty()) e.cause += " Apart, their ways drifted: " + drift + ".";
    e.effect = sentence(name) + " live as " + life_way_name(np.way) + ", on " + life_way_food(np.way) + ".";
    e.next = "Their ways will follow their land. Where their range meets " + np.origin +
             "'s again, what each has and lacks will decide whether they trade or fight.";
    e.has_place = true;
    e.place = np.home;
    e.people = np.id;
    for (const int32_t gi : cluster)
        if (s.groups[gi].drift_record >= 0) e.cause_record = s.groups[gi].drift_record;  // it grew from the drift the record told of
    s.add(e);
    award(x, kEarnedPeople, "A people of their own: " + name + ". Peoples remember their beginnings.", &np.home);
    news::Event ev;
    ev.kind = kInterruptPeople;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = np.home;
    ev.people_id = np.id;
    ev.first = s.peoples.size() <= 2 ? news::FirstScope::World : news::FirstScope::People;
    notify_event(x, std::move(ev));
}

// What one people's villages know that none of the other's do, in words (at most three things), or "".
std::string ways_new_to(const Society &s, int32_t from, int32_t to) {
    culture::Known has, lacks;
    for (const Group &g : s.groups) {
        if (g.people == from) has |= g.culture.known;
        if (g.people == to) lacks |= g.culture.known;
    }
    std::vector<std::string> names;
    for (int p = 0; p < culture::kPractices && names.size() < 3; ++p)
        if (has[static_cast<size_t>(p)] && !lacks[static_cast<size_t>(p)]) names.push_back(culture::practice_short(p));
    std::string out;
    for (size_t i = 0; i < names.size(); ++i) out += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
    return out;
}

// Two peoples find each other again. `since` is how long they had been out of touch.
void tell_reunion(Ctx &x, Contact &c, double since, bool met_before) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const Group *ga = group_by_id(s, c.group_a);
    const Group *gb = group_by_id(s, c.group_b);
    const People *pa = s.people_of(c.a);
    const People *pb = s.people_of(c.b);
    if (!ga || !gb || !pa || !pb) return;
    ++c.reunions;
    const std::string na = who(x, c.a), nb = who(x, c.b);
    const std::string years = thousands(std::round(since / 10.0) * 10.0);
    const double share = understanding(s, c.a, c.b, x.now);
    const std::string speech = share >= 0.75   ? " They still speak alike."
                               : share >= 0.35 ? " Their speech has grown apart, but they make themselves understood."
                                               : " They can barely understand one another.";
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Contact;
    e.title = sentence(na) + " and " + nb + " meet again";
    e.text = years + " years " + (met_before ? "after they last reached each other" : "after their forebears parted") + ", " +
             na + " (" + life_way_name(pa->way) + ") and " + nb + " (" + life_way_name(pb->way) + ") meet " +
             (c.sea ? "across " + thousands(std::round(world.distance_km(ga->cell, gb->cell) / 10.0) * 10.0) +
                          " km of open sea, between " + town(*ga) + " and " + town(*gb) + "."
                    : "near " + town(*gb) + ".") +
             speech;
    const People *sailor = c.sea ? (pa->sail_since >= 0.0 ? pa : pb) : nullptr;
    e.cause = sailor ? sentence(who(x, sailor->id)) + " have sailed out of sight of land for " +
                           thousands(std::round(x.now - sailor->sail_since)) + " years, and at last their ships reached this shore."
                     : "Their ranges have grown together again: the way between them is " + route_words(world, c.path, c.cost) + ".";
    const std::string a_new = ways_new_to(s, c.a, c.b), b_new = ways_new_to(s, c.b, c.a);
    std::string effect;
    if (!a_new.empty()) effect = sentence(na) + " bring ways the others lack: " + a_new + ".";
    if (!b_new.empty()) effect += std::string(effect.empty() ? "" : " ") + sentence(nb) + " bring " + b_new + ".";
    e.effect = effect.empty() ? "Neither knows a way the other lacks." : effect;
    e.next = c.sea ? "While ships keep coming, goods and ways can cross the water. If they stop, the two will drift apart again."
                   : "Whether they trade, raid or keep apart will follow from what each has and lacks.";
    e.has_place = true;
    e.place = world.grid().center(gb->cell);
    c.record = s.add(e).id;
    news::Event ev;
    ev.kind = kInterruptContact;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = e.place;
    ev.people_id = c.a;
    ev.other_people_id = c.b;
    ev.place_name = town(*gb);
    ev.first = news::FirstScope::People;
    notify_event(x, std::move(ev));
}

// One is the other's offshoot, or both went out from the same people. Every people on a world shares forebears
// far enough back, so further cousins are not kin here.
bool near_kin(const Society &s, int32_t a, int32_t b) {
    const People *pa = s.people_of(a), *pb = s.people_of(b);
    return pa && pb && (pa->parent == b || pb->parent == a || (pa->parent >= 0 && pa->parent == pb->parent));
}

// The years two peoples have been out of touch: since they last reached each other, or, for kin who never
// have, since their forebears parted. 0 for strangers who have never met.
double years_apart(const Society &s, int32_t a, int32_t b, double last_seen, double now) {
    if (last_seen > -1e8) return now - last_seen;
    if (!near_kin(s, a, b)) return 0.0;
    const std::optional<double> parted = parted_years(s, a, b, now);
    return parted ? now - *parted : 0.0;
}

// A people comes back to its kin once: near kin long out of touch, neither of whom has had a reunion. Strangers
// who lose each other and return, and later cousins' returns, simply take the road up again.
bool reunion_due(const Society &s, const Contact &c, double since) {
    if (since < voyages::kReunionYears || !near_kin(s, c.a, c.b)) return false;
    for (const Contact &o : s.contacts)
        if (o.reunions > 0 && (o.a == c.a || o.b == c.a || o.a == c.b || o.b == c.b)) return false;
    return true;
}

// A meeting made by ships, between peoples who did not know each other by that way.
void tell_sea_meeting(Ctx &x, Contact &c, const Group &from, const Group &to) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const People *pf = s.people_of(from.people);
    const People *pt = s.people_of(to.people);
    if (!pf || !pt) return;
    const std::string nf = who(x, pf->id), nt = who(x, pt->id);
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Contact;
    e.title = sentence(nf) + " reach " + nt + " across the sea";
    e.text = "A ship out of " + town(from) + " comes to " + town(to) + ", " +
             thousands(std::round(world.distance_km(from.cell, to.cell) / 10.0) * 10.0) + " km over open water: " + nf + " (" +
             life_way_name(pf->way) + ") meet " + nt + " (" + life_way_name(pt->way) + ").";
    e.cause = sentence(nf) + " have sailed out of sight of land for " + thousands(std::round(x.now - pf->sail_since)) +
              " years, and put out to see who lives on the other shores." +
              (from.culture.uses(culture::kStarPaths) ? " Their pilots steer by the stars." : "");
    const std::string new_to_them = ways_new_to(s, pf->id, pt->id), new_to_us = ways_new_to(s, pt->id, pf->id);
    std::string effect;
    if (!new_to_them.empty()) effect = sentence(nf) + " bring ways the others lack: " + new_to_them + ".";
    if (!new_to_us.empty()) effect += std::string(effect.empty() ? "" : " ") + sentence(nt) + " have " + new_to_us + ".";
    e.effect = effect.empty() ? "Neither knows a way the other lacks." : effect;
    e.next = "While ships keep coming, goods and ways can cross the water. If they stop, the two will drift apart again.";
    e.has_place = true;
    e.place = world.grid().center(to.cell);
    c.record = s.add(e).id;
    news::Event ev;
    ev.kind = kInterruptContact;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = e.place;
    ev.people_id = c.a;
    ev.other_people_id = c.b;
    ev.place_name = town(to);
    ev.first = s.contacts.size() <= 1 ? news::FirstScope::World : news::FirstScope::People;
    notify_event(x, std::move(ev));
}

// Voyages of contact. Each sailing people may, in a given year, put out from one of its ports to another
// people's shore within reach: those it has lost or never met first, the nearest first.
void send_envoys(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    if (x.now < s.storm_until) return;
    const int64_t year = static_cast<int64_t>(std::floor(x.now));
    struct Port {
        uint64_t draw;
        size_t group;
    };
    struct PortCand {
        int32_t people;
        uint64_t draw;
        size_t group;
    };
    struct ShoreScratch {
        std::vector<int32_t> group_at;
        std::vector<int32_t> touched;
    };
    static const ThreadScratch<ShoreScratch> shore_scratch;
    ShoreScratch &sh = shore_scratch.get();
    const int n_cells = world.grid().cell_count();
    if (static_cast<int>(sh.group_at.size()) != n_cells) {
        sh.group_at.assign(static_cast<size_t>(std::max(n_cells, 0)), -1);
        sh.touched.clear();
    } else {
        for (const int32_t c : sh.touched) sh.group_at[static_cast<size_t>(c)] = -1;
        sh.touched.clear();
    }
    std::vector<PortCand> port_cands;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const Group &g = s.groups[i];
        if (g.survival.mobile() || g.population <= 0.0 || !world.land(g.cell).coast) continue;
        if (g.cell >= 0 && g.cell < n_cells && sh.group_at[static_cast<size_t>(g.cell)] < 0) {
            sh.group_at[static_cast<size_t>(g.cell)] = static_cast<int32_t>(i);
            sh.touched.push_back(g.cell);
        }
        const People *nation = s.people_of(g.people);
        if (!nation || nation->sail_since < 0.0 || !port_with_boats(world, g) || g.hunger > 0.1 ||
            s.stormlore.closed(world, g.cell, x.now))
            continue;
        const uint64_t draw = key_of(world.seed(), 0x40Eac7ull, static_cast<uint64_t>(g.id), static_cast<uint64_t>(year));
        port_cands.push_back({g.people, draw, i});
    }
    std::sort(port_cands.begin(), port_cands.end(), [](const PortCand &u, const PortCand &v) {
        if (u.people != v.people) return u.people < v.people;
        if (u.draw != v.draw) return u.draw < v.draw;
        return u.group < v.group;
    });
    std::vector<std::pair<int32_t, Port>> sailing;
    int32_t prev_people = std::numeric_limits<int32_t>::min();
    bool have_prev = false;
    for (const PortCand &pc : port_cands) {
        if (have_prev && pc.people == prev_people) continue;
        have_prev = true;
        prev_people = pc.people;
        if (unit(key_of(world.seed(), 0x40Eac8ull, static_cast<uint64_t>(pc.people), static_cast<uint64_t>(year))) < voyages::kEnvoyChance)
            sailing.emplace_back(pc.people, Port{pc.draw, pc.group});
    }
    // In an order of the year's own, so that no people always goes first.
    std::sort(sailing.begin(), sailing.end(), [](const auto &u, const auto &v) {
        return u.second.draw != v.second.draw ? u.second.draw < v.second.draw : u.first < v.first;
    });
    if (sailing.size() > static_cast<size_t>(voyages::kEnvoysPerYear)) sailing.resize(voyages::kEnvoysPerYear);
    for (const auto &[people_id, port] : sailing) {
        const Group &from = s.groups[port.group];
        const People *nation = s.people_of(people_id);
        const double reach = voyage_reach(from, x.now - nation->sail_since);
        int best_cell = -1;
        size_t best_group = 0;
        double best_score = 0.0, best_days = 0.0;
        for (const SocietyWorld::Landfall &l : world.sea_reach(from.cell, reach)) {
            if (l.cell < 0 || l.cell >= n_cells) continue;
            const int32_t to_idx = sh.group_at[static_cast<size_t>(l.cell)];
            if (to_idx < 0) continue;
            const size_t ti = static_cast<size_t>(to_idx);
            const Group &to = s.groups[ti];
            if (to.people == people_id) continue;
            const int32_t lo = std::min(people_id, to.people), hi = std::max(people_id, to.people);
            const Contact *c = nullptr;
            for (const Contact &o : s.contacts)
                if (o.a == lo && o.b == hi) c = &o;
            if (c && ((c->current && !c->sea) || c->war)) continue;  // they meet overland already
            // Kin long lost, or strangers, draw them most; a route they keep, least.
            const bool lost = !c || years_apart(s, lo, hi, c->seen_years, x.now) >= voyages::kReunionYears;
            const double weight = lost ? 3.0 : !c->current ? 2.0 : 1.0;
            const double score = weight / (1.0 + l.days / 10.0);
            if (score > best_score) {
                best_score = score;
                best_cell = l.cell;
                best_group = ti;
                best_days = l.days;
            }
        }
        if (best_cell < 0) continue;
        std::vector<int32_t> path = world.path_back(best_cell);  // from the shore back to the port
        std::reverse(path.begin(), path.end());
        const Group &to = s.groups[best_group];
        const int32_t lo = std::min(people_id, to.people), hi = std::max(people_id, to.people);
        Contact *c = nullptr;
        for (Contact &o : s.contacts)
            if (o.a == lo && o.b == hi) c = &o;
        const bool fresh = c == nullptr;
        if (fresh) {
            if (s.contacts.size() >= 4096) continue;  // (a save's limit)
            s.contacts.push_back(Contact{});
            c = &s.contacts.back();
            c->a = lo;
            c->b = hi;
            c->met_years = x.now;
        }
        const double since = years_apart(s, lo, hi, c->seen_years, x.now);
        const bool a_first = people_id == lo;
        c->current = true;
        c->sea = true;
        c->seen_years = x.now;
        c->cost = best_days;
        c->group_a = a_first ? from.id : to.id;
        c->group_b = a_first ? to.id : from.id;
        if (!a_first) std::reverse(path.begin(), path.end());
        c->path = std::move(path);
        if (reunion_due(s, *c, since))
            tell_reunion(x, *c, since, !fresh);
        else if (fresh)
            tell_sea_meeting(x, *c, from, to);
    }
}

void open_contact(Ctx &x, Contact &c) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const Group *ga = group_by_id(s, c.group_a);
    const Group *gb = group_by_id(s, c.group_b);
    const People *pa = s.people_of(c.a);
    const People *pb = s.people_of(c.b);
    if (!ga || !gb || !pa || !pb) return;
    const std::string na = who(x, c.a), nb = who(x, c.b);
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Contact;
    e.title = sentence(na) + " meet " + nb;
    e.text = "Near " + town_in(*gb) + ", " + na + " (" + life_way_name(pa->way) + ") meet " + nb + " (" +
             life_way_name(pb->way) + ").";
    const bool split = (pa->parent == pb->id && pa->founded_years == x.now) || (pb->parent == pa->id && pb->founded_years == x.now);
    e.cause = split ? "They were one people, and are neighbours still: the way between them is " + route_words(world, c.path, c.cost) + "."
                    : "Their ranges have grown until they meet: the way between them is " + route_words(world, c.path, c.cost) + ".";
    std::string has;
    if (pa->salt && !pb->salt) has = sentence(na) + " have salt; " + nb + " have none.";
    else if (pb->salt && !pa->salt) has = sentence(nb) + " have salt; " + na + " have none.";
    else if (pa->salt) has = "Both have salt of their own.";
    else has = "Neither has salt.";
    e.effect = has;
    e.next = "Whether they trade, raid or keep apart will follow from what each has and lacks, how crowded their land "
             "is, and how easy the way between them is.";
    e.has_place = true;
    e.place = world.grid().center(gb->cell);
    c.record = s.add(e).id;
    news::Event ev;
    ev.kind = kInterruptContact;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = e.place;
    ev.people_id = c.a;
    ev.other_people_id = c.b;
    ev.place_name = town(*gb);
    ev.first = s.contacts.size() <= 1 ? news::FirstScope::World : news::FirstScope::People;
    notify_event(x, std::move(ev));
}

}  // namespace

void yearly_peoples(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    s.route_years = x.now;
    yearly_stories(x);
    // A moved river is traced for 300 years; after that only its record remains.
    s.river_moves.erase(std::remove_if(s.river_moves.begin(), s.river_moves.end(),
                                       [&](const RiverMove &m) { return x.now - m.years > rivers::kTraceYears; }),
                        s.river_moves.end());
    // Ruins wear by the years since and their material (sim/ruins.h), not by a fixed span; the cap holds.
    ruins::age_marks(s, world.grid(), x.now);
    if (s.groups.empty()) return;
    const size_t n = s.groups.size();
    const HexGrid &grid = world.grid();

    // How far each group lives from its people's homeland, in days.
    std::vector<uint8_t> near_home(n, 0);
    {
        std::vector<std::pair<int32_t, size_t>> pid_map;
        pid_map.reserve(s.peoples.size());
        for (size_t pi = 0; pi < s.peoples.size(); ++pi) pid_map.emplace_back(s.peoples[pi].id, pi);
        std::sort(pid_map.begin(), pid_map.end());
        std::vector<std::vector<size_t>> groups_by_people(s.peoples.size());
        for (size_t i = 0; i < n; ++i) {
            const auto it = std::lower_bound(pid_map.begin(), pid_map.end(), s.groups[i].people,
                                             [](const auto &e, int32_t id) { return e.first < id; });
            if (it != pid_map.end() && it->first == s.groups[i].people) groups_by_people[it->second].push_back(i);
        }
        struct HomeJob {
            int32_t home_cell;
            const std::vector<size_t> *groups;
        };
        std::vector<HomeJob> home_jobs;
        home_jobs.reserve(s.peoples.size());
        for (size_t pi = 0; pi < s.peoples.size(); ++pi) {
            if (!groups_by_people[pi].empty())
                home_jobs.push_back({grid.cell_at(s.peoples[pi].home), &groups_by_people[pi]});
        }
        if (home_jobs.size() > 1) {
            parallel_for(static_cast<int>(home_jobs.size()), static_cast<int>(home_jobs.size()), [&](int begin, int end) {
                SocietyWorld::ThreadSearch ts(world);
                for (int j = begin; j < end; ++j) {
                    const HomeJob &job = home_jobs[static_cast<size_t>(j)];
                    world.search({job.home_cell}, peoples::kHomeReach);
                    for (const size_t gi : *job.groups)
                        if (world.searched_cost(s.groups[gi].cell) <= peoples::kHomeReach) near_home[gi] = 1;
                }
            }, 1);
        } else if (home_jobs.size() == 1) {
            const HomeJob &job = home_jobs[0];
            world.search({job.home_cell}, peoples::kHomeReach);
            for (const size_t gi : *job.groups)
                if (world.searched_cost(s.groups[gi].cell) <= peoples::kHomeReach) near_home[gi] = 1;
        }
    }

    // One search from every group: where their reaches meet, the cheapest
    // route between neighbouring groups.
    std::vector<int32_t> sources;
    sources.reserve(n);
    for (const Group &g : s.groups) sources.push_back(g.cell);
    const std::vector<int32_t> &reached = world.search(sources, peoples::kContactCost);
    std::vector<Link> link_cands;
    link_cands.reserve(n * 8 + 16);
    for (const int32_t c : reached) {
        const int32_t oc = world.searched_owner(c);
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int k = grid.neighbor(e);
            const int32_t ok = world.searched_owner(k);
            if (ok < 0 || ok <= oc) continue;  // each meeting once, from the lower owner's side
            const double cost = world.searched_cost(c) + world.step_cost(c, e) + world.searched_cost(k);
            if (cost > peoples::kContactCost) continue;
            link_cands.push_back(Link{oc, ok, cost, c, k});
        }
    }
    std::sort(link_cands.begin(), link_cands.end(), [](const Link &u, const Link &v) {
        if (u.a != v.a) return u.a < v.a;
        if (u.b != v.b) return u.b < v.b;
        if (u.cost != v.cost) return u.cost < v.cost;
        if (u.u != v.u) return u.u < v.u;
        return u.v < v.v;
    });
    std::vector<Link> links;
    links.reserve(link_cands.size());
    for (const Link &l : link_cands) {
        if (!links.empty() && links.back().a == l.a && links.back().b == l.b) continue;
        links.push_back(l);
    }
    // Each link's way on the land (later searches overwrite the one they come from).
    std::vector<std::vector<int32_t>> link_paths;
    link_paths.reserve(links.size());
    for (const Link &l : links) link_paths.push_back(link_path(world, l));
    std::vector<int32_t> group_people(n);
    for (size_t i = 0; i < n; ++i) group_people[i] = s.groups[i].people;
    std::vector<int32_t> pids = group_people;
    std::sort(pids.begin(), pids.end());
    pids.erase(std::unique(pids.begin(), pids.end()), pids.end());
    std::vector<size_t> group_pidx(n, 0);
    for (size_t i = 0; i < n; ++i)
        group_pidx[i] = static_cast<size_t>(std::lower_bound(pids.begin(), pids.end(), group_people[i]) - pids.begin());

    // Each people's groups stay one people while a chain of short routes
    // links them (through any group's land).
    UnionFind uf(n);
    // Direct same-people links within kTouchCost immediately join their endpoints;
    // any people whose groups already form one component need no cross-people Dijkstra.
    for (const Link &l : links)
        if (l.cost <= peoples::kTouchCost && group_people[static_cast<size_t>(l.a)] == group_people[static_cast<size_t>(l.b)])
            uf.join(l.a, l.b);
    std::vector<int32_t> first_root(pids.size(), -1);
    std::vector<uint8_t> split_peoples(pids.size(), 0);
    bool any_split = false;
    for (size_t i = 0; i < n; ++i) {
        const size_t pi = group_pidx[i];
        const int32_t root = uf.find(static_cast<int32_t>(i));
        if (first_root[pi] < 0) {
            first_root[pi] = root;
        } else if (first_root[pi] != root) {
            split_peoples[pi] = 1;
            any_split = true;
        }
    }
    if (any_split) {
        struct AdjEdge {
            int32_t to;
            double cost;
        };
        std::vector<int32_t> adj_off(n + 1, 0);
        for (const Link &l : links) {
            ++adj_off[static_cast<size_t>(l.a) + 1];
            ++adj_off[static_cast<size_t>(l.b) + 1];
        }
        for (size_t i = 0; i < n; ++i) adj_off[i + 1] += adj_off[i];
        std::vector<AdjEdge> adj_edges(static_cast<size_t>(adj_off[n]));
        std::vector<int32_t> adj_cur = adj_off;
        for (const Link &l : links) {
            adj_edges[static_cast<size_t>(adj_cur[static_cast<size_t>(l.a)]++)] = {l.b, l.cost};
            adj_edges[static_cast<size_t>(adj_cur[static_cast<size_t>(l.b)]++)] = {l.a, l.cost};
        }
        // Only boundary vertices of split peoples (those with a <= kTouchCost edge leaving their
        // own people) can begin a cross-people shortest path of cost <= kTouchCost to another
        // component of the same people.
        std::vector<int32_t> sources_to_run;
        sources_to_run.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            if (!split_peoples[group_pidx[i]]) continue;
            const int32_t pi = group_people[i];
            const int32_t eb = adj_off[i], ee = adj_off[i + 1];
            bool boundary = false;
            for (int32_t ei = eb; ei < ee; ++ei) {
                const AdjEdge &edge = adj_edges[static_cast<size_t>(ei)];
                if (edge.cost <= peoples::kTouchCost && group_people[static_cast<size_t>(edge.to)] != pi) {
                    boundary = true;
                    break;
                }
            }
            if (boundary) sources_to_run.push_back(static_cast<int32_t>(i));
        }
        // Planetwide: a search from every group of a split people, side by side on the worker
        // threads; the groups each one joins are joined after, in order. A set's root is always
        // its lowest index, so the peoples come out the same however the work was split.
        std::vector<std::vector<int32_t>> joins(sources_to_run.size());
        parallel_for(static_cast<int>(sources_to_run.size()), 16, [&](int begin, int end) {
            std::vector<double> d(n, 0.0);
            std::vector<uint32_t> stamp(n, 0);
            uint32_t cur_stamp = 0;
            using Item = std::pair<double, int32_t>;
            std::vector<Item> open;
            open.reserve(128);
            auto cmp = std::greater<Item>{};
            for (int si = begin; si < end; ++si) {
                const int32_t a = sources_to_run[static_cast<size_t>(si)];
                const int32_t pa = group_people[static_cast<size_t>(a)];
                if (++cur_stamp == 0) {
                    std::fill(stamp.begin(), stamp.end(), 0);
                    cur_stamp = 1;
                }
                open.clear();
                stamp[static_cast<size_t>(a)] = cur_stamp;
                d[static_cast<size_t>(a)] = 0.0;
                open.emplace_back(0.0, a);
                while (!open.empty()) {
                    const auto [da, ga] = open.front();
                    std::pop_heap(open.begin(), open.end(), cmp);
                    open.pop_back();
                    if (da > d[static_cast<size_t>(ga)]) continue;
                    // One people while a chain of short routes links them, however
                    // long the chain (sprint 9: distance alone no longer parts them).
                    if (group_people[static_cast<size_t>(ga)] == pa && ga != a)
                        joins[static_cast<size_t>(si)].push_back(ga);
                    const int32_t eb = adj_off[static_cast<size_t>(ga)];
                    const int32_t ee = adj_off[static_cast<size_t>(ga) + 1];
                    for (int32_t ei = eb; ei < ee; ++ei) {
                        const AdjEdge &edge = adj_edges[static_cast<size_t>(ei)];
                        const double nd = da + edge.cost;
                        if (nd > peoples::kTouchCost) continue;
                        const size_t gb = static_cast<size_t>(edge.to);
                        if (stamp[gb] == cur_stamp && nd >= d[gb]) continue;
                        stamp[gb] = cur_stamp;
                        d[gb] = nd;
                        open.emplace_back(nd, edge.to);
                        std::push_heap(open.begin(), open.end(), cmp);
                    }
                }
            }
        }, 32);
        for (size_t si = 0; si < sources_to_run.size(); ++si) {
            const int32_t a = sources_to_run[si];
            for (const int32_t ga : joins[si]) uf.join(a, ga);
        }
    }

    // Each people's heart is its biggest cluster; the others are apart, and
    // a cluster apart for a century becomes a people of its own.
    struct Cluster {
        int32_t root = -1;
        size_t pidx = 0;
        std::vector<int32_t> members;
        Practice3 practice;
    };
    std::vector<std::pair<int32_t, int32_t>> root_groups;
    root_groups.reserve(n);
    for (size_t i = 0; i < n; ++i)
        root_groups.emplace_back(uf.find(static_cast<int32_t>(i)), static_cast<int32_t>(i));
    std::sort(root_groups.begin(), root_groups.end());
    std::vector<Cluster> clusters;
    for (const auto &[root, gi] : root_groups) {
        if (clusters.empty() || clusters.back().root != root) {
            Cluster cl;
            cl.root = root;
            cl.pidx = group_pidx[static_cast<size_t>(gi)];
            clusters.push_back(std::move(cl));
        }
        clusters.back().members.push_back(gi);
    }
    std::vector<size_t> heart(pids.size(), SIZE_MAX);  // people idx -> cluster idx of its heart
    std::vector<double> heart_n(pids.size(), 0.0);
    for (size_t ci = 0; ci < clusters.size(); ++ci) {
        const Cluster &cl = clusters[ci];
        double pop = 0.0;
        for (const int32_t gi : cl.members) pop += s.groups[gi].population;
        // Near the homeland first; a people that has left its homeland keeps its biggest cluster.
        const double score = pop + (near_home[cl.members.front()] ? 1e12 : 0.0);
        if (heart[cl.pidx] == SIZE_MAX || score > heart_n[cl.pidx]) {
            heart[cl.pidx] = ci;
            heart_n[cl.pidx] = score;
        }
    }
    std::vector<std::vector<int32_t>> to_form;
    std::vector<std::vector<int32_t>> barrier_paths;
    std::vector<double> apart_for;
    std::vector<std::string> drift_words;
    // Each cluster's practice, to set against its people's heart's.
    for (Cluster &cl : clusters) cl.practice = practice_of(x, cl.members);
    for (size_t ci = 0; ci < clusters.size(); ++ci) {
        const Cluster &cl = clusters[ci];
        const auto &members = cl.members;
        const int32_t p = s.groups[members.front()].people;
        const size_t hci = heart[cl.pidx];
        if (hci == ci) {
            for (const int32_t gi : members) {
                s.groups[gi].apart_since = -1.0;
                s.groups[gi].diverged_since = -1.0;
                s.groups[gi].divergence = 0;
            }
            continue;
        }
        int32_t lead = members.front();
        double pop = 0.0;
        for (const int32_t gi : members) {
            Group &g = s.groups[gi];
            if (g.apart_since < 0.0) g.apart_since = x.now;
            pop += g.population;
            if (g.population > s.groups[lead].population) lead = gi;
        }
        // How they live now, against how their people's heart lives.
        const int32_t differs = practice_differs(cl.practice, clusters[hci].practice);
        for (const int32_t gi : members) {
            Group &g = s.groups[gi];
            if (differs == 0) {
                g.diverged_since = -1.0;
                g.divergence = 0;
            } else {
                if (g.diverged_since < 0.0) g.diverged_since = x.now;
                g.divergence = differs;
            }
        }
        const double since = s.groups[lead].apart_since;
        const double drift = s.groups[lead].diverged_since;
        // The record tells of a drift once it has lasted (a passing one isn't told).
        if (differs != 0 && drift >= 0.0 && x.now - drift >= peoples::kDriftNoticeYears &&
            x.now - since >= peoples::kDriftNoticeYears && s.groups[lead].drift_record < 0)
            note_drift(x, members, lead, p, cl.practice, clusters[hci].practice, since);
        if (differs == 0 || drift < 0.0 || x.now - since < peoples::kApartYears || x.now - drift < peoples::kDivergeYears ||
            pop < peoples::kMinPopulation || static_cast<int>(s.peoples.size() + to_form.size()) >= peoples::kMaxPeoples)
            continue;
        to_form.push_back(members);
        barrier_paths.push_back({});
        apart_for.push_back(x.now - since);
        drift_words.push_back(practice_words(x, cl.practice, clusters[hci].practice, p));
    }
    // The way from their people's homeland names what set them apart.
    for (size_t i = 0; i < to_form.size(); ++i) {
        const People *parent = s.people_of(s.groups[to_form[i].front()].people);
        int32_t lead = to_form[i].front();
        for (const int32_t gi : to_form[i])
            if (s.groups[gi].population > s.groups[lead].population) lead = gi;
        if (parent) {
            world.search({grid.cell_at(parent->home)}, 4.0 * peoples::kContactCost);
            barrier_paths[i] = world.path_back(s.groups[lead].cell);
            if (barrier_paths[i].size() <= 1) barrier_paths[i].clear();
        }
    }
    for (size_t i = 0; i < to_form.size(); ++i)
        form_people(x, to_form[i], s.groups[to_form[i].front()].people, barrier_paths[i], apart_for[i], drift_words[i]);

    // Each people's way of life, salt, numbers.
    for (People &p : s.peoples) {
        std::array<double, 5> ways{};
        std::array<uint8_t, 5> seen_way{};
        p.population = 0.0;
        p.groups = 0;
        p.salt = false;
        for (const Group &g : s.groups) {
            if (g.people != p.id) continue;
            const int wi = static_cast<int>(group_life(world, g));
            if (wi >= 0 && wi < 5) {
                ways[static_cast<size_t>(wi)] += g.population;
                seen_way[static_cast<size_t>(wi)] = 1;
            }
            p.population += g.population;
            ++p.groups;
            p.salt = p.salt || salt_near(world, g.cell);
        }
        double most = -1.0;
        for (int wi = 0; wi < 5; ++wi)
            if (seen_way[static_cast<size_t>(wi)] && ways[static_cast<size_t>(wi)] > most) {
                most = ways[static_cast<size_t>(wi)];
                p.way = static_cast<LifeWay>(wi);
            }
    }

    // Contacts: the cheapest direct route between each pair of peoples.
    struct PairCand {
        int32_t a, b;
        double cost;
        size_t li;
    };
    std::vector<PairCand> pair_cands;
    pair_cands.reserve(links.size());
    for (size_t li = 0; li < links.size(); ++li) {
        const Link &l = links[li];
        const int32_t pa = s.groups[l.a].people, pb = s.groups[l.b].people;
        if (pa == pb) continue;
        pair_cands.push_back({std::min(pa, pb), std::max(pa, pb), l.cost, li});
    }
    std::sort(pair_cands.begin(), pair_cands.end(), [](const PairCand &u, const PairCand &v) {
        if (u.a != v.a) return u.a < v.a;
        if (u.b != v.b) return u.b < v.b;
        if (u.cost != v.cost) return u.cost < v.cost;
        return u.li < v.li;
    });
    std::vector<std::pair<std::pair<int32_t, int32_t>, size_t>> pairs;  // the best link's index
    pairs.reserve(pair_cands.size());
    for (const PairCand &pc : pair_cands) {
        if (!pairs.empty() && pairs.back().first.first == pc.a && pairs.back().first.second == pc.b) continue;
        pairs.emplace_back(std::make_pair(pc.a, pc.b), pc.li);
    }
    for (Contact &c : s.contacts) {
        // A route no one walks any more carries nothing.
        if (!c.current) c.carried_last = 0.0;
        c.current = false;
    }
    for (const auto &[key, li] : pairs) {
        const Link *l = &links[li];
        Contact *c = nullptr;
        for (Contact &o : s.contacts)
            if (o.a == key.first && o.b == key.second) c = &o;
        const bool fresh = c == nullptr;
        if (fresh) {
            s.contacts.push_back(Contact{});
            c = &s.contacts.back();
            c->a = key.first;
            c->b = key.second;
            c->met_years = x.now;
        }
        const double since = years_apart(s, c->a, c->b, c->seen_years, x.now);
        c->current = true;
        c->sea = false;
        c->seen_years = x.now;
        c->cost = l->cost;
        std::vector<int32_t> path = link_paths[li];
        // The path runs from the lower-numbered group; turn it to run from people a.
        const bool a_first = s.groups[l->a].people == c->a;
        c->group_a = s.groups[a_first ? l->a : l->b].id;
        c->group_b = s.groups[a_first ? l->b : l->a].id;
        if (!a_first) std::reverse(path.begin(), path.end());
        c->path = std::move(path);
        c->carried_last = c->food_ab + c->food_ba;  // the year just ended: the route's traffic
        c->food_ab = c->food_ba = 0.0;
        if (reunion_due(s, *c, since))
            tell_reunion(x, *c, since, !fresh);
        else if (fresh)
            open_contact(x, *c);
    }
    // Over the sea, a meeting holds while ships have come lately and both ends still stand.
    for (Contact &c : s.contacts) {
        if (c.current || !c.sea || x.now - c.seen_years >= voyages::kSeaHoldYears) continue;
        const Group *ga = group_by_id(s, c.group_a), *gb = group_by_id(s, c.group_b);
        if (!ga || !gb || ga->people != c.a || gb->people != c.b) continue;
        c.current = true;
        c.carried_last = c.food_ab + c.food_ba;
        c.food_ab = c.food_ba = 0.0;
    }
    send_envoys(x);

    // Sprint 11: salt and food go between villages along the trade network
    // (economy.cpp); what passed between peoples last year sets their state.
    for (Contact &c : s.contacts) {
        const bool hostile = c.war || x.now - c.last_raid_years < peoples::kRaidYears;
        if (c.salt_ab || c.salt_ba) c.last_trade_years = x.now;
        c.state = hostile ? ContactState::Raiding
                  : x.now - c.last_trade_years < peoples::kTradeYears ? ContactState::Trading
                                                                      : ContactState::Met;
    }
}

// --- Every season: trade and raids ---------------------------------------------------------------

namespace {

std::string hunger_cause(Ctx &x, const std::vector<Group *> &gs) {
    const Group *worst = nullptr;
    for (const Group *g : gs)
        if (!worst || g->food_year < worst->food_year) worst = g;
    if (worst)
        if (const Problem *p = x.s.problem(worst->problem); p && !p->cause.empty()) {
            std::string c = p->cause;
            while (!c.empty() && (c.back() == '.' || c.back() == ' ')) c.pop_back();
            if (!c.empty() && c[0] >= 'A' && c[0] <= 'Z') c[0] = static_cast<char>(c[0] - 'A' + 'a');
            return c;
        }
    return "their stores have run low";
}

// One side's raid on the other: the threat first, then the raid if it holds.
void raid_check(Ctx &x, Contact &c, std::vector<Group *> &raiders, std::vector<Group *> &targets, bool a_raids, double fed) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    int32_t &threat = a_raids ? c.threat_ab : c.threat_ba;
    const int32_t raider = a_raids ? c.a : c.b, target = a_raids ? c.b : c.a;
    if (raiders.empty() || targets.empty()) return;
    // The hungriest place on one side, the best-stocked on the other.
    Group *hungriest = raiders.front();
    for (Group *g : raiders)
        if (g->food_year < hungriest->food_year) hungriest = g;
    Group *rich = targets.front();
    for (Group *g : targets)
        if (g->stores > rich->stores) rich = g;
    const double food_r = hungriest->food_year;
    // Hunger starts a threat; once they are warned of, being short of food is enough to carry it through.
    const bool hungry = threat >= peoples::kThreatSeasons
                            ? hungriest->hunger > 0.02 || food_r < peoples::kNeedFood - 0.15
                            : hungriest->hunger > society::kCrisisHunger || food_r < peoples::kRaidHungry;
    // Knowledge travels: a people that feeds its guests is slow to raid them; a grudge makes it quicker.
    const bool full = rich->stores >= peoples::kRaidRich * rich->population &&
                      rich->food_year >= food_r + peoples::kRaidGap + raid_reluctance(s, raider, target);
    double need = 0.0;
    for (const Group *g : raiders) need += g->population * std::max(0.0, peoples::kNeedFood - g->food_year);
    const bool helped = need > 0.0 && fed >= 0.5 * need;
    const bool resting = x.now - c.last_raid_years < peoples::kRaidCooldownYears;
    if (!(hungry && full && !helped) || resting) {
        if (threat > 0) {
            if (RecordEntry *e = s.entry(c.threat_record); e && e->open) {
                e->open = false;
                e->updated_years = x.now;
                e->effect = helped ? "Food from " + who(x, target) + " reached them, and they stayed home."
                                   : "Their hunger eased, and they stayed home.";
                e->next = "No raid this time.";
            }
            c.threat_record = -1;
        }
        threat = 0;
        return;
    }
    ++threat;
    const Vec3 at = world.grid().center(rich->cell);
    // A season's dip is no threat: hunger that lasts is warned of, and a
    // season later, if nothing changes, they raid.
    if (threat < peoples::kThreatSeasons) return;
    if (threat == peoples::kThreatSeasons) {
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Raid;
        e.title = sentence(who(x, raider)) + " may raid " + who(x, target);
        e.text = sentence(who(x, raider)) + " at " + town_in(*hungriest) + " are going hungry" +
                 (hungriest->hunger > society::kCrisisHunger ? " this season" : ", with " + months_words(food_r) + " for the year ahead") +
                 ", while " + who(x, target) + " at " + town_in(*rich) + ", " + route_words(world, c.path, c.cost) +
                 " away, have stores for " + months_words(rich->stores / std::max(1.0, rich->population)) + ".";
        e.cause = "Hunger beside full stores: " + hunger_cause(x, raiders) + ".";
        e.next = "If they are still hungry next season, they will raid. Food in their own fields before then would take away the reason.";
        e.has_place = true;
        e.place = world.grid().center(hungriest->cell);
        e.people = raider;
        e.open = true;
        c.threat_record = s.add(e).id;
        news::Event ev;
        ev.kind = kInterruptRaidWarning;
        ev.text = e.title + ": hunger beside full stores";
        ev.has_place = true;
        ev.place = e.place;
        ev.group_id = rich->id;
        ev.people_id = target;
        ev.other_people_id = raider;
        ev.people = rich->population;
        ev.place_name = town(*rich);
        notify_event(x, std::move(ev));
        return;
    }
    if (c.threat_record < 0) return;
    // The raid.
    const double taken = peoples::kRaidTake * rich->stores * raid_take_shield(*rich);  // palisades keep some
    rich->stores -= taken;
    hungriest->stores += taken * peoples::kRaidCarry;
    const double killed = std::min(peoples::kRaidKill * rich->population * raid_kill_shield(*rich),
                                   std::max(0.0, rich->population - people::kMinGroup));
    rich->population -= killed;
    raided(x, *rich, raider, killed);  // knowledge travels: palisades, the dead, a grudge
    rich->raided_years = x.now;
    rich->raided_by = raider;
    // The place's ruin, taken while it stands: one mark for the burning and, if they leave, the leaving.
    Mark ruin = ruin_mark(x, *rich, RuinCause::Raid, true, MarkKind::Burned);
    const std::string old_place = rich->place;
    // Too little left to live on: they leave, away from the raiders.
    std::string fled;
    int targets_people = 0;
    for (const Group &g : s.groups) targets_people += g.people == target;
    if (rich->stores < peoples::kAbandonFood * rich->population && targets_people > 1) {
        const TakenLand taken_cells = taken_land(s);
        const double from_raiders = world.distance_km(rich->cell, hungriest->cell);
        int best = -1;
        double best_score = 0.0;
        for (const int c2 : world.rings(rich->cell, people::kMoveReach)) {
            const LandYield &y = world.land(c2);
            if (!y.land || !y.settle || !open_to_settlers(world, taken_cells, c2) ||
                world.distance_km(c2, hungriest->cell) <= from_raiders + 30.0)
                continue;
            const double score = living::settle_value(s, world, *rich, c2) * story_pull(s, world, target, c2);
            if (score > best_score) {
                best_score = score;
                best = c2;
            }
        }
        if (best >= 0) {
            relocate(x, *rich, best);
            ruin.kind = MarkKind::Abandoned;
            fled = " The survivors abandoned it and fled to " + town_in(*rich) + ".";
        }
    }
    c.last_raid_years = x.now;
    c.state = ContactState::Raiding;
    ++c.raids;
    threat = 0;
    RecordEntry *e = s.entry(c.threat_record);
    RecordEntry fresh;
    if (!e) {
        fresh.years = x.now;
        fresh.kind = RecordKind::Raid;
        e = &fresh;
    }
    e->title = sentence(who(x, raider)) + " raid " + who(x, target) + " at " + (fled.empty() ? town(*rich) : std::string("their village"));
    e->text = "Raiders of " + who(x, raider) + ", short of food, came by " + route_words(world, c.path, c.cost) +
              ", and carried off food for " + people_words(taken * peoples::kRaidCarry) + " for a year. " +
              sentence(people_words(killed)) + " died, and the place burned." + fled;
    e->cause = "Hunger beside full stores: " + hunger_cause(x, raiders) + ". " + sentence(who(x, raider)) + " at " +
               town_in(*hungriest) + " had gone short for seasons, with " + months_words(food_r) +
               " for the year ahead, while " + who(x, target) + "'s stores were full a short way off, and the way was open.";
    e->effect = sentence(who(x, target)) + " lost a third of their stores there. Trade between them stops for a generation.";
    e->next = "Hungry neighbours on an open way raid again. Rain on " + who(x, raider) +
              "'s land before they go hungry would take away their reason; a hard way between them would keep raiders off.";
    e->has_place = true;
    e->place = at;
    e->people = target;
    e->open = false;
    e->updated_years = x.now;
    if (e == &fresh) c.raid_record = s.add(fresh).id;
    else c.raid_record = c.threat_record;
    c.threat_record = -1;
    ruin.record = c.raid_record;
    ruin.clue = "The village of " + old_place + ", raided in year " + thousands(year_number(x, x.now)) + " by " + who(x, raider) +
                ": " + people_words(killed) + " died, and it burned." +
                (ruin.kind == MarkKind::Abandoned
                     ? " With too little food left to stay, its survivors left it empty and fled to " + town_in(*rich) + "."
                     : std::string(" Its people stayed and rebuilt."));
    ruins::add_mark(s, std::move(ruin));
    news::Event ev;
    ev.kind = kInterruptRaid;
    ev.text = sentence(who(x, raider)) + " raid " + who(x, target) + ": " + e->cause;
    ev.has_place = true;
    ev.place = at;
    ev.group_id = rich->id;
    ev.people_id = target;
    ev.other_people_id = raider;
    ev.people = rich->population;
    ev.place_name = old_place;
    notify_event(x, std::move(ev));
}


// --- Sprint 9: war ------------------------------------------------------------------------------

// The land two peoples both work (the land use's shared cells), what it
// feeds, and its middle.
struct Shared {
    std::vector<int32_t> cells;
    double stake = 0.0;
    Vec3 middle{0.0, 0.0, 1.0};
};

Shared shared_ground(Ctx &x, const LandUse &lu, int32_t a, int32_t b) {
    Shared out;
    Vec3 sum{0.0, 0.0, 0.0};
    for (size_t i = 0; i < lu.cell.size(); ++i) {
        if (!lu.shares_at(i, a, b)) continue;
        const int c = lu.cell[i];
        out.cells.push_back(c);
        const LandYield &y = x.world.land(c);
        out.stake += std::max(y.farm(), y.herding());
        sum += x.world.grid().center(c);
    }
    if (!out.cells.empty()) out.middle = normalize(sum);
    return out;
}

// A people's villages on or beside the shared ground: the front.
std::vector<Group *> front_of(Ctx &x, int32_t people, const std::vector<int32_t> &cells) {
    std::vector<Group *> out;
    if (cells.empty()) return out;
    const HexGrid &grid = x.world.grid();
    std::vector<int32_t> near(cells);
    for (const int32_t c : cells)
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) near.push_back(grid.neighbor(e));
    std::sort(near.begin(), near.end());
    near.erase(std::unique(near.begin(), near.end()), near.end());
    for (Group &g : x.s.groups)
        if (g.people == people && g.population > 0.0 && std::binary_search(near.begin(), near.end(), g.cell)) out.push_back(&g);
    return out;
}

bool pressed(const std::vector<Group *> &front) {
    for (const Group *g : front)
        if (g->food_year < war::kPressed || g->hunger > war::kHungry || g->outlook_crowd > war::kCrowded) return true;
    return false;
}

double strength(const Society &so, const std::vector<Group *> &front) {
    double s = 0.0;
    // Knowledge travels: a people that acts together musters more; palisades hold.
    for (const Group *g : front) s += g->population * std::clamp(g->food_year, 0.3, 1.2) * war_muster(so, *g);
    return s;
}

// Why a side is pressed, from the village that is: hungry, short of food, or crowded.
std::string pressed_words(Ctx &x, const std::vector<Group *> &front) {
    (void)x;
    const Group *hungry = nullptr, *short_of = nullptr, *crowded = nullptr;
    for (const Group *g : front) {
        if (g->hunger > war::kHungry && (!hungry || g->hunger > hungry->hunger)) hungry = g;
        if (g->food_year < war::kPressed && (!short_of || g->food_year < short_of->food_year)) short_of = g;
        if (g->outlook_crowd > war::kCrowded && (!crowded || g->outlook_crowd > crowded->outlook_crowd)) crowded = g;
    }
    if (hungry) return "at " + town(*hungry) + " they are going hungry";
    if (short_of) return "at " + town(*short_of) + " they have " + months_words(short_of->food_year) + " for the year ahead";
    if (crowded) return "the land near " + town(*crowded) + " is full: there is no more land to work";
    return "they are short of land and food";
}

void begin_war(Ctx &x, Contact &c, const Shared &sh, int32_t pressed_people, const std::vector<Group *> &front) {
    Society &s = x.s;
    c.war = true;
    c.war_since = x.now;
    c.war_seasons = 0;
    c.war_cells = c.war_cells_start = static_cast<int32_t>(sh.cells.size());
    c.war_stake = sh.stake;
    c.war_place = sh.middle;
    c.war_deaths_a = c.war_deaths_b = 0.0;
    c.war_left_a = c.war_left_b = 0;
    c.war_push = 0.0;
    c.war_by = pressed_people;
    c.war_eased = 0;
    c.threat_ab = c.threat_ba = 0;
    c.state = ContactState::Raiding;
    const int32_t other = pressed_people == c.a ? c.b : c.a;
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::War;
    e.title = "War: " + who(x, c.a) + " and " + who(x, c.b);
    e.text = sentence(who(x, pressed_people)) + " and " + who(x, other) + " both work the land around " +
             x.world.place_of(x.world.grid().cell_at(sh.middle)) + ", " + thousands(static_cast<double>(sh.cells.size())) +
             " districts that feed " + people_words(sh.stake) + ". Now they fight for it.";
    e.cause = sentence(who(x, pressed_people)) + " are pressed there: " + pressed_words(x, front) +
              ". Land both work, and hard times on one side, turn neighbours into enemies.";
    e.effect = "No trade between them while it lasts. Every season both sides lose people and stores on the shared land; "
               "where one side is much the weaker there, its villages leave.";
    e.next = "It ends when one side no longer works the shared land, when " + who(x, pressed_people) +
             " are pressed no more, or when both are worn out. A fed side fights harder.";
    e.has_place = true;
    e.place = sh.middle;
    e.people = pressed_people;
    e.open = true;
    c.war_record = s.add(e).id;
    news::Event ev;
    ev.kind = kInterruptWar;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = sh.middle;
    ev.people_id = c.a;
    ev.other_people_id = c.b;
    ev.people = sh.stake;
    notify_event(x, std::move(ev));
}

void end_war(Ctx &x, Contact &c, int32_t shared_cells, const std::string &why) {
    Society &s = x.s;
    c.war = false;
    c.war_ended_years = x.now;
    c.last_raid_years = x.now;  // no trade for a generation after
    c.pressed_a = c.pressed_b = 0;
    c.war_cells = shared_cells;
    const double years = x.now - c.war_since;
    after_war(x, c);  // knowledge travels: what the war changed in how each side decides and what it remembers
    if (RecordEntry *open = s.entry(c.war_record)) {
        open->open = false;
        open->updated_years = x.now;
    }
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::War;
    e.title = "Peace: " + who(x, c.a) + " and " + who(x, c.b);
    e.text = "After " + thousands(std::max(1.0, std::round(years))) + (std::round(years) <= 1.0 ? " year" : " years") +
             " of war, " + why + ". " + sentence(people_words(c.war_deaths_a)) + " of " + who(x, c.a) + " and " +
             people_words(c.war_deaths_b) + " of " + who(x, c.b) + " died in it.";
    e.cause = "The war over the land around " + x.world.place_of(x.world.grid().cell_at(c.war_place)) + ", which fed " +
              people_words(c.war_stake) + ".";
    auto villages = [](int32_t n) { return n == 1 ? std::string("one village") : thousands(static_cast<double>(n)) + " villages"; };
    e.effect = c.war_left_a + c.war_left_b == 0 ? std::string("No village was left in it.")
               : c.war_left_b == 0              ? sentence(who(x, c.a)) + " left " + villages(c.war_left_a) + " in it."
               : c.war_left_a == 0              ? sentence(who(x, c.b)) + " left " + villages(c.war_left_b) + " in it."
                                                : sentence(who(x, c.a)) + " left " + villages(c.war_left_a) + " in it, " +
                                                      who(x, c.b) + " " + villages(c.war_left_b) + ".";
    e.next = "No trade between them for a generation; then, if the way is open and one has what the other lacks, it may come back.";
    e.has_place = true;
    e.place = c.war_place;
    e.people = c.a;
    e.cause_record = c.war_record;
    s.add(e);
    c.war_record = -1;
    news::Event ev;
    ev.kind = kInterruptPeace;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = c.war_place;
    ev.people_id = c.a;
    ev.other_people_id = c.b;
    ev.people = c.war_stake;
    notify_event(x, std::move(ev));
}

// A village of the weaker side leaves the shared ground: away from the
// other side, to free land; or, with none, to its own people's nearest village.
bool leave_front(Ctx &x, const Contact &c, Group &g, const std::vector<Group *> &enemy) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const int old = g.cell;
    const TakenLand taken_cells = taken_land(s);
    auto from_enemy = [&](int c) {
        double d = 1e18;
        for (const Group *o : enemy) d = std::min(d, world.distance_km(c, o->cell));
        return d;
    };
    const double now_d = from_enemy(old);
    int best = -1;
    double best_score = 0.0;
    for (const int c2 : world.rings(old, people::kMoveReach)) {
        const LandYield &y = world.land(c2);
        if (!y.land || !y.settle || !open_to_settlers(world, taken_cells, c2) ||
            from_enemy(c2) <= now_d + 30.0)
            continue;
        const double score = living::settle_value(s, world, g, c2) * story_pull(s, world, g.people, c2);
        if (score > best_score) {
            best_score = score;
            best = c2;
        }
    }
    // The village's ruin, taken while it stands: one mark for the burning and, if they leave, the leaving.
    Mark ruin = ruin_mark(x, g, RuinCause::War, true, MarkKind::Burned);
    ruin.record = c.war_record;
    const std::string where = "The village of " + town_in(g) + ", in the war between " + who(x, c.a) + " and " + who(x, c.b) + ", ";
    const std::string year = " in year " + thousands(year_number(x, x.now));
    auto leave = [&]() {
        ruin.kind = MarkKind::Abandoned;
        ruin.clue = where + "left" + year + ", burned, when the front moved past it.";
        ruins::add_mark(s, ruin);
        return true;
    };
    if (best >= 0) {
        relocate(x, g, best);
        return leave();
    }
    // No free land: the survivors go to their own people's nearest village
    // farther from the fighting, and the village is left empty (it goes at
    // the season's end).
    Group *to = nullptr;
    for (Group &o : s.groups)
        if (o.people == g.people && o.id != g.id && o.population > 0.0 && from_enemy(o.cell) > now_d &&
            (!to || world.distance_km(o.cell, old) < world.distance_km(to->cell, old)))
            to = &o;
    if (!to) {  // nowhere to go: they stay, and fight on
        ruin.clue = where + "burned" + year + "; its people stayed and fought on.";
        ruins::add_mark(s, std::move(ruin));
        return false;
    }
    to->population += g.population;
    to->stores += g.stores;
    g.population = 0.0;
    g.stores = 0.0;
    return leave();
}

// One season of war, or of the pressure that leads to it.
void war_season(Ctx &x, Contact &c, const LandUse &lu) {
    const Shared sh = shared_ground(x, lu, c.a, c.b);
    std::vector<Group *> fa = front_of(x, c.a, sh.cells), fb = front_of(x, c.b, sh.cells);
    if (!c.war) {
        const bool worth = static_cast<int>(sh.cells.size()) >= war::kMinCells && sh.stake >= war::kStake;
        const bool resting = x.now - c.war_ended_years < war::kPeaceYears;
        const bool pa = worth && !fa.empty() && pressed(fa), pb = worth && !fb.empty() && pressed(fb);
        // Each side's pressure counts on its own: one side easing does not hand
        // its seasons to the other.
        const bool can = !resting && c.cost <= peoples::kRaidCost;
        c.pressed_a = pa && can ? c.pressed_a + 1 : 0;
        c.pressed_b = pb && can ? c.pressed_b + 1 : 0;
        // Knowledge travels: the war dead make a people quicker to fight; guest-right, slower against trading partners.
        const bool war_a = c.pressed_a >= press_seasons(x.s, c.a, c.b), war_b = c.pressed_b >= press_seasons(x.s, c.b, c.a);
        if ((war_a || war_b) && !fa.empty() && !fb.empty())
            begin_war(x, c, sh, war_a ? c.a : c.b, war_a ? fa : fb);
        return;
    }
    ++c.war_seasons;
    c.war_cells = static_cast<int32_t>(sh.cells.size());
    if (!sh.cells.empty()) c.war_place = sh.middle;
    if (sh.cells.empty() || fa.empty() || fb.empty()) {
        // One side no longer works the shared land.
        const bool a_holds = !fa.empty() && (fb.empty() || people_in(fa) >= people_in(fb));
        end_war(x, c, c.war_cells, sentence(who(x, a_holds ? c.a : c.b)) + " hold the land; " + who(x, a_holds ? c.b : c.a) +
                              " have left it");
        return;
    }
    const double sa = strength(x.s, fa), sb = strength(x.s, fb);
    c.war_strength_a = sa;
    c.war_strength_b = sb;
    // Losses: each side's front by the other side's share of the strength.
    for (int side = 0; side < 2; ++side) {
        std::vector<Group *> &front = side == 0 ? fa : fb;
        const double share = (side == 0 ? sb : sa) / std::max(1.0, sa + sb);
        double &deaths = side == 0 ? c.war_deaths_a : c.war_deaths_b;
        for (Group *g : front) {
            const double killed = std::min(2.0 * war::kLoss * share * g->population * war_shield(*g),
                                           std::max(0.0, g->population - people::kMinGroup));
            g->population -= killed;
            war_dead(x, g->people, killed);
            g->stores *= 1.0 - war::kBurned;
            deaths += killed;
        }
    }
    // Knowledge travels: hands at the front leave the fields, and each side sees the other's works.
    war_front(x, c, fa, fb);
    // The front moves by the balance of strength; a whole edge, and the
    // weaker side's weakest village on the shared land leaves.
    c.war_push += (sb - sa) / std::max(1.0, sa + sb);
    if (std::fabs(c.war_push) >= war::kPushVillage) {
        const bool a_gives = c.war_push > 0.0;
        std::vector<Group *> &weak = a_gives ? fa : fb;
        Group *last = weak.front();
        for (Group *g : weak)
            if (g->population * g->food_year < last->population * last->food_year) last = g;
        if (leave_front(x, c, *last, a_gives ? fb : fa)) (a_gives ? c.war_left_a : c.war_left_b) += 1;
        c.war_push += a_gives ? -war::kPushVillage : war::kPushVillage;
    }
    // The side that went to war, at ease for two years: they make peace.
    bool at_ease = true;
    for (const Group *g : c.war_by == c.a ? fa : fb)
        at_ease = at_ease && g->food_year >= war::kAtEase && g->hunger < war::kHungry && g->outlook_crowd < war::kCrowded;
    c.war_eased = at_ease ? c.war_eased + 1 : 0;
    if (c.war_eased >= war::kEasedSeasons)
        end_war(x, c, c.war_cells, who(x, c.war_by) + " are at ease again: the hunger that drove them to it has passed");
    else if (c.war_seasons >= war::kMaxSeasons)
        end_war(x, c, c.war_cells, "both sides are worn out, and the shared land is still shared");
}

}  // namespace

// Sprint 9: the land each people works, for the wars and the map. Simulation
// Pace: worked out again only when a place, its people, its way (herds reach
// farther), its footprint or the ground changed; otherwise it is the same.
void refresh_land(Society &s, const SocietyWorld &world) {
    std::vector<int64_t> key;
    key.reserve(s.groups.size() * 2 + 2);
    key.push_back(static_cast<int64_t>(world.generation()));
    key.push_back(static_cast<int64_t>(std::llround(world.sea() * 1000.0)));
    for (const Group &g : s.groups) {
        key.push_back((static_cast<int64_t>(g.cell) << 32) | static_cast<uint32_t>(g.people));
        key.push_back((static_cast<int64_t>(g.extent.size()) << 2) | (g.way == Way::Herding ? 2 : 0) | (g.population > 0.0 ? 1 : 0));
        for (const int32_t c : g.extent) key.push_back(c);
    }
    if (key == s.land_key) return;
    s.land = land_use(s.groups, world.grid(), world.elevation(), world.sea());
    s.land_key = std::move(key);
}

void seasonal_contact(Ctx &x) {
    Society &s = x.s;
    refresh_land(s, x.world);
    const LandUse &lu = s.land;
    for (Group &g : s.groups) g.culture.war_hands = 0.0;  // the war seasons below call them up again
    seasonal_trade(x);  // sprint 11: goods between villages, of one people or of peoples at peace
    for (Contact &c : s.contacts) {
        if (!c.current) {
            if (c.war) {
                // Out of reach of each other: the war ends where it stands.
                end_war(x, c, 0, "they no longer reach each other");
            }
            continue;
        }
        if (!c.sea) war_season(x, c, lu);  // nobody fights over shared ground across an ocean
        if (c.war) {
            c.state = ContactState::Raiding;
            continue;  // no trade, and raids give way to the war
        }
        std::vector<Group *> ma = market(x, c.a, c.group_a);
        std::vector<Group *> mb = market(x, c.b, c.group_b);
        if (ma.empty() || mb.empty()) continue;  // (a village left in a war: the market moves with the routes next year)
        // Sprint 11: the food that came between them this season came along the trade network.
        const double to_b = c.season_ab, to_a = c.season_ba;
        if (c.cost <= peoples::kRaidCost && !c.sea && !s.market_truce(c.a, c.b)) {
            raid_check(x, c, ma, mb, true, to_a);
            raid_check(x, c, mb, ma, false, to_b);
        }
        c.state = x.now - c.last_raid_years < peoples::kRaidYears ? ContactState::Raiding
                  : x.now - c.last_trade_years < peoples::kTradeYears ? ContactState::Trading
                                                                      : ContactState::Met;
    }
    // Villages left in a war, emptied into their own people's others.
    drop_emptied(s, x.world);
}

void drop_emptied(Society &s, SocietyWorld &world) {
    const size_t before = s.groups.size();
    s.groups.erase(std::remove_if(s.groups.begin(), s.groups.end(), [](const Group &g) { return g.population <= 0.0; }),
                   s.groups.end());
    if (s.groups.size() == before) return;
    for (Group &g : s.groups)
        if (g.town >= 0 && !s.group(g.town)) g.town = -1;
    refresh_land(s, world);
}

}  // namespace detail

bool Society::ready_for_peace_council(const Contact &c) {
    constexpr double weary_loss = 0.10;
    return c.war && c.current && c.war_record >= 0 && c.war_seasons >= 2 * war::kMaxSeasons / 3 &&
           c.war_strength_a > 0.0 && c.war_strength_b > 0.0 &&
           c.war_deaths_a >= weary_loss * c.war_strength_a && c.war_deaths_b >= weary_loss * c.war_strength_b;
}

int Society::peace_council_target(int32_t war_record) const {
    if (war_record < 0 || !can_pay_acumen(peace_council_cost)) return -1;
    const auto it = std::find_if(contacts.begin(), contacts.end(), [war_record](const Contact &c) {
        return c.war_record == war_record && ready_for_peace_council(c);
    });
    return it == contacts.end() ? -1 : static_cast<int>(it - contacts.begin());
}

bool Society::hold_peace_council(int32_t war_record, SocietyWorld &world, Species &species, double now) {
    const int target = peace_council_target(war_record);
    if (target < 0) return false;
    Contact &c = contacts[target];
    pay_acumen(peace_council_cost);
    Ctx x{*this, world, species, {}, now};
    end_war(x, c, c.war_cells, "both weary peoples agree to lay down arms at a council you convened for " +
                              std::to_string(peace_council_cost) + " Acumen");
    return true;
}

}  // namespace societas

namespace societas {

LandUse land_use(const std::vector<Group> &groups, const HexGrid &grid, const std::vector<float> &elevation, double sea_m) {
    LandUse out;
    // Each group's reach, as (cell, people, reach), then summed per cell and people.
    struct Reach {
        int32_t cell, people;
        double r;
    };
    std::vector<Reach> reach;
    reach.reserve(groups.size() * 20);
    auto land = [&](int c) { return c >= 0 && c < static_cast<int>(elevation.size()) && elevation[c] > sea_m; };
    std::vector<int32_t> ring1, ring2;
    for (const Group &g : groups) {
        if (g.cell < 0 || g.cell >= grid.cell_count() || g.population <= 0.0) continue;
        reach.push_back({g.cell, g.people, landuse::kOwn});
        for (const int32_t c : g.extent) {  // Towns and Cities: the footprint's cells, and the land beside them
            reach.push_back({c, g.people, landuse::kOwn});
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e)
                if (land(grid.neighbor(e))) reach.push_back({grid.neighbor(e), g.people, landuse::kReach});
        }
        ring1.clear();
        for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e) {
            const int k = grid.neighbor(e);
            if (!land(k)) continue;  // herds walk on from land only, not across a strait
            ring1.push_back(k);
            reach.push_back({k, g.people, landuse::kReach});
        }
        if (g.way != Way::Herding) continue;
        ring2.clear();
        for (const int32_t k : ring1)
            for (int f = grid.neighbor_begin(k); f < grid.neighbor_end(k); ++f) {
                const int j2 = grid.neighbor(f);
                if (j2 != g.cell && land(j2) && std::find(ring1.begin(), ring1.end(), j2) == ring1.end() &&
                    std::find(ring2.begin(), ring2.end(), j2) == ring2.end())
                    ring2.push_back(j2);
            }
        for (const int32_t j2 : ring2) reach.push_back({j2, g.people, landuse::kHerdReach});
    }
    std::sort(reach.begin(), reach.end(),
              [](const Reach &a, const Reach &b) { return a.cell != b.cell ? a.cell < b.cell : a.people < b.people; });
    // Who uses each cell: every people whose reach there is enough, most
    // first (ties keep the older people first). The first two are the cell's
    // people and other; the rest go on in `more` (sprint 12: a third people
    // was dropped silently, from borders and war stakes).
    std::vector<std::pair<double, int32_t>> users;
    for (size_t i = 0; i < reach.size();) {
        const int32_t cell = reach[i].cell;
        users.clear();
        while (i < reach.size() && reach[i].cell == cell) {
            const int32_t p = reach[i].people;
            double r = 0.0;
            while (i < reach.size() && reach[i].cell == cell && reach[i].people == p) r += reach[i++].r;
            if (r >= landuse::kUses) users.push_back({r, p});
        }
        if (users.empty()) continue;
        std::stable_sort(users.begin(), users.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
        out.cell.push_back(cell);  // in cell order: found below by binary search
        out.people.push_back(users[0].second);
        out.other.push_back(users.size() > 1 ? users[1].second : -1);
        out.more_begin.push_back(static_cast<int32_t>(out.more.size()));
        for (size_t k = 2; k < users.size(); ++k) out.more.push_back(users[k].second);
    }
    out.more_begin.push_back(static_cast<int32_t>(out.more.size()));
    struct LuScratch {
        std::vector<uint32_t> stamp;
        std::vector<int32_t> idx;
        uint32_t cur = 0;
    };
    static const ThreadScratch<LuScratch> lu_scratch;
    LuScratch &lu = lu_scratch.get();
    std::vector<uint32_t> &lu_stamp = lu.stamp;
    std::vector<int32_t> &lu_idx = lu.idx;
    uint32_t &lu_cur = lu.cur;
    const size_t n_grid = static_cast<size_t>(grid.cell_count());
    if (lu_stamp.size() != n_grid) {
        lu_stamp.assign(n_grid, 0);
        lu_idx.assign(n_grid, -1);
        lu_cur = 0;
    }
    if (++lu_cur == 0) {
        std::fill(lu_stamp.begin(), lu_stamp.end(), 0);
        lu_cur = 1;
    }
    for (size_t i = 0; i < out.cell.size(); ++i) {
        const size_t c = static_cast<size_t>(out.cell[i]);
        lu_stamp[c] = lu_cur;
        lu_idx[c] = static_cast<int32_t>(i);
    }
    auto uses = [&](int cell, int32_t p) {
        const size_t c = static_cast<size_t>(cell);
        if (c >= n_grid || lu_stamp[c] != lu_cur) return false;
        return out.uses_at(static_cast<size_t>(lu_idx[c]), p);
    };
    // The outline: each edge of a used cell where the land beyond isn't that people's.
    for (size_t i = 0; i < out.cell.size(); ++i) {
        const int cell = out.cell[i];
        const int begin = grid.neighbor_begin(cell), n = grid.neighbor_count(cell);
        for (int k = 0; k < n; ++k) {
            const int nb = grid.neighbor(begin + k);
            auto edge = [&](int32_t p) {
                if (p < 0 || uses(nb, p)) return;
                out.edge_a.push_back(grid.corner(grid.cell_corner(begin + (k + n - 1) % n)));
                out.edge_b.push_back(grid.corner(grid.cell_corner(begin + k)));
                out.edge_people.push_back(p);
                out.edge_inside.push_back(cell);
            };
            edge(out.people[i]);
            edge(out.other[i]);
            for (int32_t m = out.more_begin[i]; m < out.more_begin[i + 1]; ++m) edge(out.more[m]);
        }
    }
    return out;
}

bool LandUse::uses_at(size_t i, int32_t p) const {
    if (p < 0 || i >= cell.size()) return false;
    if (people[i] == p || other[i] == p) return true;
    if (more_begin.size() != cell.size() + 1) return false;
    for (int32_t m = more_begin[i]; m < more_begin[i + 1]; ++m)
        if (more[m] == p) return true;
    return false;
}

SharedOutline shared_outline(const LandUse &land, const HexGrid &grid, int32_t a, int32_t b) {
    SharedOutline out;
    auto shared = [&](int cell) {
        const auto it = std::lower_bound(land.cell.begin(), land.cell.end(), cell);
        if (it == land.cell.end() || *it != cell) return false;
        return land.shares_at(static_cast<size_t>(it - land.cell.begin()), a, b);
    };
    for (const int32_t cell : land.cell) {
        if (!shared(cell)) continue;
        const int begin = grid.neighbor_begin(cell), n = grid.neighbor_count(cell);
        for (int k = 0; k < n; ++k) {
            if (shared(grid.neighbor(begin + k))) continue;
            out.a.push_back(grid.corner(grid.cell_corner(begin + (k + n - 1) % n)));
            out.b.push_back(grid.corner(grid.cell_corner(begin + k)));
            out.inside.push_back(cell);
        }
    }
    return out;
}

}  // namespace societas
