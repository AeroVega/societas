// Peoples that geography sets apart (sprint 7): routes, peoples, contact,
// trade and raids. See sim/peoples.h for the rules and their facts.
#include "societas/sim/peoples.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <queue>

#include "societas/util/rng.h"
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
}

bool People::load(ByteReader &r) {
    int32_t wy = 0;
    return r.get(id) && r.get(parent) && r.get_string(name, 256) && get_bool(r, renamed) &&
           get_finite(r, founded_years) && get_vec(r, home) && r.get_string(barrier, 4096) &&
           r.get_string(origin, 4096) && r.get(wy) && wy >= 0 && wy <= kLastLifeWay &&
           (way = static_cast<LifeWay>(wy), true) && get_bool(r, salt) && get_bool(r, salt_traded) &&
           get_finite(r, population) && r.get(groups);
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
}

bool Mark::load(ByteReader &r, int cells) {
    int32_t k = 0;
    if (!r.get(cell) || !get_finite(r, years) || !r.get(k) || k < 0 || k > kLastMarkKind || !r.get(people) ||
        !r.get(toward) || toward < -1 || toward >= cells || !r.get(group) || !r.get(myth) || !r.get(record) ||
        !r.get_string(clue, 4096))
        return false;
    kind = static_cast<MarkKind>(k);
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

std::string people_name(uint64_t seed, int32_t id) { return make_name(seed, 0x9E0000ull + static_cast<uint64_t>(id), 2, 3); }

std::string person_name(uint64_t seed, uint64_t key) { return make_name(seed, 0x7E50000000ull ^ key, 2, 2); }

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

Group *group_by_id(Society &s, int32_t id) {
    for (Group &g : s.groups)
        if (g.id == id) return &g;
    return nullptr;
}

// The groups of a people near a route's end: they trade, and are raided, along it.
std::vector<Group *> market(Ctx &x, int32_t people, int32_t end_group) {
    std::vector<Group *> out;
    const Group *end = group_by_id(x.s, end_group);
    if (!end || end->people != people) return out;
    const Vec3 at = x.world.grid().center(end->cell);
    for (Group &g : x.s.groups)
        if (g.people == people && x.world.distance_km(at, x.world.grid().center(g.cell)) <= peoples::kMarketKm)
            out.push_back(&g);
    return out;
}

double mean_food(const std::vector<Group *> &gs) {
    double f = 0.0, n = 0.0;
    for (const Group *g : gs) {
        f += g->food_year * g->population;
        n += g->population;
    }
    return n > 0.0 ? f / n : 1.0;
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

std::string unique_name(const Society &s, uint64_t seed, int32_t id) {
    for (int salt = 0; salt < 32; ++salt) {
        const std::string n = people_name(seed, id + salt * 1000);
        bool taken = false;
        for (const People &p : s.peoples) taken = taken || p.name == n;
        if (!taken) return n;
    }
    return people_name(seed, id);
}

// Moves a whole group to new land (a place abandoned after a raid).
void relocate(Ctx &x, Group &g, int cell) {
    g.cell = cell;
    g.place = x.world.place_of(cell);
    const Way w = way_for(x.s, x.world.land(cell));
    if (w != g.way) {
        g.way = w;
        g.first_crop = w == Way::Farming;
    }
    g.grown = g.grown_natural = 0.0;  // the crop in the field is left behind
    build_above_flood(x, g);          // sprint 8: on remembered flood ground, above the flood line
}

}  // namespace

// --- Spoilage, pioneers ------------------------------------------------------------------------

namespace detail {

double spoil_per_year(const Society &s, const Group &g) {
    const People *p = s.people_of(g.people);
    return p && (p->salt || p->salt_traded) ? peoples::kSaltSpoilPerYear : people::kSpoilPerYear;
}

void send_pioneers(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    int sent = 0;
    const size_t n_groups = s.groups.size();
    for (size_t i = 0; i < n_groups && sent < peoples::kPioneersPerYear &&
                       static_cast<int>(s.groups.size()) < people::kMaxGroups;
         ++i) {
        Group &g = s.groups[i];
        if (crowding(world, g) < people::kSplitCrowding || x.now - g.last_pioneer_years < peoples::kPioneerCooldownYears ||
            x.now - g.last_split_years < 1.0 || !can_found(g, peoples::kPioneerShare))
            continue;
        const std::vector<int32_t> taken = group_cells(s);
        const double need = g.population * peoples::kPioneerShare * 1.5;
        // Only where the near land is full.
        bool near_free = false;
        for (const int c : world.rings(g.cell, people::kSplitReach)) {
            const LandYield &y = world.land(c);
            if (y.land && y.settle && !claimed(taken, world.grid(), c) && y.for_way(way_for(s, y)) >= need) {
                near_free = true;
                break;
            }
        }
        if (near_free) continue;
        // The best free land a route reaches.
        const std::vector<int32_t> reached = world.search({g.cell}, peoples::kPioneerCost);
        int best = -1, plain_best = -1;
        double best_score = 0.0, best_cost = 0.0, plain_score = 0.0;
        for (const int32_t c : reached) {
            const LandYield &y = world.land(c);
            if (!y.land || !y.settle || claimed(taken, world.grid(), c)) continue;
            const double k = y.for_way(way_for(s, y));
            if (k < need) continue;
            const double cost = world.searched_cost(c);
            const double jitter = 0.9 + 0.2 * unit(key_of(world.seed(), 0x91013Eull ^ static_cast<uint64_t>(s.season),
                                                          static_cast<uint64_t>(g.id), static_cast<uint64_t>(c)));
            const double plain = k * (1.0 - cost / (1.5 * peoples::kPioneerCost)) * jitter;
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
        if (best < 0) continue;
        x.story_chosen = x.story_shunned = -1;
        if (plain_best >= 0 && plain_best != best) {
            if (story_pull(s, world, g.people, best) > 1.0) x.story_chosen = best;
            if (story_pull(s, world, g.people, plain_best) < 1.0) x.story_shunned = plain_best;
        }
        const std::vector<int32_t> path = world.path_back(best);
        g.last_pioneer_years = x.now;
        g.last_split_years = x.now;
        const std::string from_place = g.place;
        Group &p = found_group(x, s.groups[i], best, peoples::kPioneerShare, x.now);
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

void form_people(Ctx &x, const std::vector<int32_t> &cluster, int32_t from_people, const std::vector<int32_t> &barrier_path,
                 double apart_years) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    People np;
    np.id = s.next_people++;
    np.parent = from_people;
    np.name = unique_name(s, world.seed(), np.id);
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
    std::map<int32_t, double> ways;
    for (const int32_t gi : cluster) ways[static_cast<int32_t>(group_life(world, s.groups[gi]))] += s.groups[gi].population;
    double most = -1.0;
    for (const auto &[w, people_n] : ways)
        if (people_n > most) {
            most = people_n;
            np.way = static_cast<LifeWay>(w);
        }
    np.population = n;
    np.groups = static_cast<int32_t>(cluster.size());
    s.peoples.push_back(np);
    for (const int32_t gi : cluster) {
        s.groups[gi].people = np.id;
        s.groups[gi].apart_since = -1.0;
    }
    inherit_stories(s, from_people, np.id);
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
    e.effect = sentence(name) + " live as " + life_way_name(np.way) + ", on " + life_way_food(np.way) + ".";
    e.next = "Their ways will follow their land. Where their range meets " + np.origin +
             "'s again, what each has and lacks will decide whether they trade or fight.";
    e.has_place = true;
    e.place = np.home;
    e.people = np.id;
    s.add(e);
    award(x, kEarnedPeople, "A people of their own: " + name + ". Peoples remember their beginnings.", &np.home);
    notify(x, kInterruptPeople, e.title, true, np.home, -1);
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
    e.text = "Near " + gb->place + ", " + na + " (" + life_way_name(pa->way) + ") meet " + nb + " (" +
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
    notify(x, kInterruptContact, e.title, true, e.place, -1);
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
    s.marks.erase(std::remove_if(s.marks.begin(), s.marks.end(),
                                 [&](const Mark &m) {
                                     // An old village site stays (sprint 8): the land keeps it longer than anyone's memory.
                                     return m.kind != MarkKind::OldVillage && x.now - m.years > peoples::kMarkYears;
                                 }),
                  s.marks.end());
    if (s.groups.empty()) return;
    const size_t n = s.groups.size();
    const HexGrid &grid = world.grid();

    // How far each group lives from its people's homeland, in days.
    std::vector<uint8_t> near_home(n, 0);
    for (const People &p : s.peoples) {
        bool any = false;
        for (const Group &g : s.groups) any = any || g.people == p.id;
        if (!any) continue;
        world.search({grid.cell_at(p.home)}, peoples::kHomeReach);
        for (size_t i = 0; i < n; ++i)
            if (s.groups[i].people == p.id && world.searched_cost(s.groups[i].cell) <= peoples::kHomeReach) near_home[i] = 1;
    }

    // One search from every group: where their reaches meet, the cheapest
    // route between neighbouring groups.
    std::vector<int32_t> sources;
    sources.reserve(n);
    for (const Group &g : s.groups) sources.push_back(g.cell);
    const std::vector<int32_t> &reached = world.search(sources, peoples::kContactCost);
    std::map<std::pair<int32_t, int32_t>, Link> best;
    for (const int32_t c : reached) {
        const int32_t oc = world.searched_owner(c);
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int k = grid.neighbor(e);
            const int32_t ok = world.searched_owner(k);
            if (ok < 0 || ok <= oc) continue;  // each meeting once, from the lower owner's side
            const double cost = world.searched_cost(c) + world.step_cost(c, e) + world.searched_cost(k);
            if (cost > peoples::kContactCost) continue;
            auto it = best.find({oc, ok});
            if (it == best.end() || cost < it->second.cost) best[{oc, ok}] = Link{oc, ok, cost, c, k};
        }
    }
    std::vector<Link> links;
    links.reserve(best.size());
    for (const auto &[key, l] : best) links.push_back(l);
    // Each link's way on the land (later searches overwrite the one they come from).
    std::vector<std::vector<int32_t>> link_paths;
    link_paths.reserve(links.size());
    for (const Link &l : links) link_paths.push_back(link_path(world, l));
    std::vector<std::vector<std::pair<int32_t, double>>> adj(n);
    for (const Link &l : links) {
        adj[l.a].emplace_back(l.b, l.cost);
        adj[l.b].emplace_back(l.a, l.cost);
    }

    // Each people's groups stay one people while a chain of short routes
    // links them (through any group's land).
    UnionFind uf(n);
    std::vector<double> d(n);
    for (size_t a = 0; a < n; ++a) {
        std::fill(d.begin(), d.end(), std::numeric_limits<double>::infinity());
        using Item = std::pair<double, int32_t>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
        d[a] = 0.0;
        open.emplace(0.0, static_cast<int32_t>(a));
        while (!open.empty()) {
            const auto [da, ga] = open.top();
            open.pop();
            if (da > d[ga]) continue;
            // One people while the chain is short, and both live within reach
            // of their homeland, or both beyond it.
            if (s.groups[ga].people == s.groups[a].people && near_home[ga] == near_home[a])
                uf.join(static_cast<int32_t>(a), ga);
            for (const auto &[gb, w] : adj[ga]) {
                const double nd = da + w;
                if (nd > peoples::kTouchCost || nd >= d[gb]) continue;
                d[gb] = nd;
                open.emplace(nd, gb);
            }
        }
    }

    // Each people's heart is its biggest cluster; the others are apart, and
    // a cluster apart for a century becomes a people of its own.
    std::map<int32_t, std::vector<int32_t>> clusters;  // root -> group indices
    for (size_t i = 0; i < n; ++i) clusters[uf.find(static_cast<int32_t>(i))].push_back(static_cast<int32_t>(i));
    std::map<int32_t, int32_t> heart;  // people -> root of its heart: the biggest cluster near its homeland
    std::map<int32_t, double> heart_n;
    for (const auto &[root, members] : clusters) {
        double pop = 0.0;
        for (const int32_t gi : members) pop += s.groups[gi].population;
        const int32_t p = s.groups[members.front()].people;
        // Near the homeland first; a people that has left its homeland keeps its biggest cluster.
        const double score = pop + (near_home[members.front()] ? 1e12 : 0.0);
        if (!heart.count(p) || score > heart_n[p]) {
            heart[p] = root;
            heart_n[p] = score;
        }
    }
    std::vector<std::vector<int32_t>> to_form;
    std::vector<std::vector<int32_t>> barrier_paths;
    std::vector<double> apart_for;
    for (const auto &[root, members] : clusters) {
        const int32_t p = s.groups[members.front()].people;
        if (heart[p] == root) {
            for (const int32_t gi : members) s.groups[gi].apart_since = -1.0;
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
        const double since = s.groups[lead].apart_since;
        if (x.now - since < peoples::kApartYears || pop < peoples::kMinPopulation ||
            static_cast<int>(s.peoples.size() + to_form.size()) >= peoples::kMaxPeoples)
            continue;
        to_form.push_back(members);
        barrier_paths.push_back({});
        apart_for.push_back(x.now - since);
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
        form_people(x, to_form[i], s.groups[to_form[i].front()].people, barrier_paths[i], apart_for[i]);

    // Each people's way of life, salt, numbers.
    for (People &p : s.peoples) {
        std::map<int32_t, double> ways;
        p.population = 0.0;
        p.groups = 0;
        p.salt = false;
        for (const Group &g : s.groups) {
            if (g.people != p.id) continue;
            ways[static_cast<int32_t>(group_life(world, g))] += g.population;
            p.population += g.population;
            ++p.groups;
            p.salt = p.salt || salt_near(world, g.cell);
        }
        double most = -1.0;
        for (const auto &[w, people_n] : ways)
            if (people_n > most) {
                most = people_n;
                p.way = static_cast<LifeWay>(w);
            }
    }

    // Contacts: the cheapest direct route between each pair of peoples.
    std::map<std::pair<int32_t, int32_t>, size_t> pairs;  // the best link's index
    for (size_t li = 0; li < links.size(); ++li) {
        const Link &l = links[li];
        int32_t pa = s.groups[l.a].people, pb = s.groups[l.b].people;
        if (pa == pb) continue;
        const auto key = std::make_pair(std::min(pa, pb), std::max(pa, pb));
        auto it = pairs.find(key);
        if (it == pairs.end() || l.cost < links[it->second].cost) pairs[key] = li;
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
        c->current = true;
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
        if (fresh) open_contact(x, *c);
    }

    // Salt travels along every peaceful route.
    for (People &p : s.peoples) p.salt_traded = false;
    for (Contact &c : s.contacts) {
        People *pa = s.people_of(c.a);
        People *pb = s.people_of(c.b);
        const bool hostile = x.now - c.last_raid_years < peoples::kRaidYears;
        c.salt_ab = c.current && !hostile && pa && pb && pa->salt && !pb->salt;
        c.salt_ba = c.current && !hostile && pa && pb && pb->salt && !pa->salt;
        if (c.salt_ab && pb) pb->salt_traded = true;
        if (c.salt_ba && pa) pa->salt_traded = true;
        if ((c.salt_ab || c.salt_ba) && c.salt_record < 0) {
            const int32_t from = c.salt_ab ? c.a : c.b, to = c.salt_ab ? c.b : c.a;
            const Group *at = group_by_id(s, c.salt_ab ? c.group_b : c.group_a);
            RecordEntry e;
            e.years = x.now;
            e.kind = RecordKind::Trade;
            e.title = "Salt from " + who(x, from) + " reaches " + who(x, to);
            e.text = sentence(who(x, from)) + " trade salt to " + who(x, to) + ", who have none of their own.";
            e.cause = "Salt comes from the coast and from salt lakes in dry country; " + who(x, to) +
                      " live far from both. The way between them is " + route_words(world, c.path, c.cost) + ".";
            e.effect = "With salt to cure meat and fish, " + who(x, to) + "'s stores keep twice as long.";
            e.next = "As long as the way stays open and peaceful, the salt keeps coming.";
            e.has_place = at != nullptr;
            if (at) e.place = world.grid().center(at->cell);
            e.people = to;
            c.salt_record = s.add(e).id;
            c.last_trade_years = x.now;
            award(x, kEarnedTrade, "The first trade between peoples: what one land has, another lacks.", at ? &e.place : nullptr);
        }
        if (c.salt_ab || c.salt_ba) c.last_trade_years = x.now;
        c.state = hostile ? ContactState::Raiding
                  : x.now - c.last_trade_years < peoples::kTradeYears ? ContactState::Trading
                                                                      : ContactState::Met;
    }
}

// --- Every season: trade and raids ---------------------------------------------------------------

namespace {

// Food carried from one people's market to the other's, if one has to
// spare and the other is short. Returns the food that arrived.
double carry_food(Ctx &x, Contact &c, std::vector<Group *> &from, std::vector<Group *> &to, bool a_to_b) {
    double surplus = 0.0, need = 0.0;
    std::vector<double> give(from.size()), want(to.size());
    for (size_t i = 0; i < from.size(); ++i) {
        const double keep = std::min(peoples::kKeepYears, 0.8 * way_store_years(from[i]->way));
        give[i] = std::max(0.0, from[i]->stores - from[i]->population * keep);
        surplus += give[i];
    }
    for (size_t i = 0; i < to.size(); ++i) {
        want[i] = to[i]->population * std::max(0.0, peoples::kNeedFood - to[i]->food_year);
        need += want[i];
    }
    const double eff = std::clamp(1.0 - c.cost / peoples::kFoodRange, 0.0, 1.0);
    if (surplus <= 0.0 || need <= 0.0 || eff < 0.05) return 0.0;
    const double sent = std::min(surplus * peoples::kTradeShare, need / eff);
    const double arrived = sent * eff;
    for (size_t i = 0; i < from.size(); ++i) from[i]->stores -= sent * give[i] / surplus;
    for (size_t i = 0; i < to.size(); ++i) to[i]->stores += arrived * want[i] / need;
    (a_to_b ? c.food_ab : c.food_ba) += arrived;
    c.food_total += arrived;
    if (arrived >= 1.0) c.last_trade_years = x.now;
    // A lean season carried: real shortage on the receiving side, and a good share of it met.
    const double short_share = need / std::max(1.0, people_in(to));
    const bool lean = short_share >= 0.05 && arrived >= 0.25 * need;
    if (lean) ++c.lean_years_carried;
    Society &s = x.s;
    const int32_t giver = a_to_b ? c.a : c.b, taker = a_to_b ? c.b : c.a;
    if (c.trade_record < 0 && arrived >= 5.0) {
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Trade;
        e.title = sentence(who(x, giver)) + " carry food to " + who(x, taker);
        e.text = sentence(who(x, giver)) + " had food to spare; " + who(x, taker) + " were short. Food for " +
                 people_words(arrived) + " for a year reached them this season.";
        e.cause = "A good year on one side and a thin one on the other, and a way between them of " +
                  route_words(x.world, c.path, c.cost) + ": " + pct(1.0 - eff) + " of what is carried is eaten on the way.";
        e.effect = "It eases the hunger of " + who(x, taker) + ".";
        e.next = "Trade carries a neighbour through a bad year; the longer and harder the way, the less arrives.";
        e.has_place = !to.empty();
        if (!to.empty()) e.place = x.world.grid().center(to.front()->cell);
        e.people = taker;
        c.trade_record = s.add(e).id;
        award(x, kEarnedTrade, "The first trade between peoples: what one land has, another lacks.", e.has_place ? &e.place : nullptr);
        notify(x, kInterruptContact, e.title, e.has_place, e.place, -1);
    } else if (RecordEntry *e = s.entry(c.trade_record); e && lean && arrived >= 1.0) {
        e->effect = "In " + thousands(c.lean_years_carried) + (c.lean_years_carried == 1 ? " lean season" : " lean seasons") +
                    " food carried between " + who(x, c.a) + " and " + who(x, c.b) +
                    " kept hunger away; in all, food for " + people_words(c.food_total) +
                    " for a year has passed between them, the last of it to " + who(x, taker) + ".";
        e->updated_years = x.now;
    }
    return arrived;
}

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
    const bool full = rich->stores >= peoples::kRaidRich * rich->population && rich->food_year >= food_r + peoples::kRaidGap;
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
        e.text = sentence(who(x, raider)) + " at " + hungriest->place + " are going hungry" +
                 (hungriest->hunger > society::kCrisisHunger ? " this season" : ", with " + months_words(food_r) + " for the year ahead") +
                 ", while " + who(x, target) + " at " + rich->place + ", " + route_words(world, c.path, c.cost) +
                 " away, have stores for " + months_words(rich->stores / std::max(1.0, rich->population)) + ".";
        e.cause = "Hunger beside full stores: " + hunger_cause(x, raiders) + ".";
        e.next = "If they are still hungry next season, they will raid. Food in their own fields before then would take away the reason.";
        e.has_place = true;
        e.place = world.grid().center(hungriest->cell);
        e.people = raider;
        e.open = true;
        c.threat_record = s.add(e).id;
        notify(x, kInterruptRaidWarning, e.title + ": hunger beside full stores", true, e.place, -1);
        return;
    }
    if (c.threat_record < 0) return;
    // The raid.
    const double taken = peoples::kRaidTake * rich->stores;
    rich->stores -= taken;
    hungriest->stores += taken * peoples::kRaidCarry;
    const double killed = std::min(peoples::kRaidKill * rich->population, std::max(0.0, rich->population - people::kMinGroup));
    rich->population -= killed;
    rich->raided_years = x.now;
    rich->raided_by = raider;
    s.marks.push_back(Mark{rich->cell, x.now, MarkKind::Burned, target});
    // Too little left to live on: they leave, away from the raiders.
    std::string fled;
    int targets_people = 0;
    for (const Group &g : s.groups) targets_people += g.people == target;
    if (rich->stores < peoples::kAbandonFood * rich->population && targets_people > 1) {
        const std::vector<int32_t> taken_cells = group_cells(s);
        const double from_raiders = world.distance_km(rich->cell, hungriest->cell);
        int best = -1;
        double best_score = 0.0;
        for (const int c2 : world.rings(rich->cell, people::kMoveReach)) {
            const LandYield &y = world.land(c2);
            if (!y.land || !y.settle || claimed(taken_cells, world.grid(), c2) ||
                world.distance_km(c2, hungriest->cell) <= from_raiders + 30.0)
                continue;
            const double score = y.for_way(way_for(s, y)) * story_pull(s, world, target, c2);
            if (score > best_score) {
                best_score = score;
                best = c2;
            }
        }
        if (best >= 0) {
            const int old = rich->cell;
            relocate(x, *rich, best);
            s.marks.push_back(Mark{old, x.now, MarkKind::Abandoned, target});
            fled = " The survivors abandoned it and fled to " + rich->place + ".";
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
    e->title = sentence(who(x, raider)) + " raid " + who(x, target) + " at " + (fled.empty() ? rich->place : std::string("their village"));
    e->text = "Raiders of " + who(x, raider) + ", short of food, came by " + route_words(world, c.path, c.cost) +
              ", and carried off food for " + people_words(taken * peoples::kRaidCarry) + " for a year. " +
              sentence(people_words(killed)) + " died, and the place burned." + fled;
    e->cause = "Hunger beside full stores: " + hunger_cause(x, raiders) + ". " + sentence(who(x, raider)) + " at " +
               hungriest->place + " had gone short for seasons, with " + months_words(food_r) +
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
    notify(x, kInterruptRaid, sentence(who(x, raider)) + " raid " + who(x, target) + ": " + e->cause, true, at, -1);
}

}  // namespace

void seasonal_contact(Ctx &x) {
    Society &s = x.s;
    for (Contact &c : s.contacts) {
        if (!c.current) continue;
        std::vector<Group *> ma = market(x, c.a, c.group_a);
        std::vector<Group *> mb = market(x, c.b, c.group_b);
        if (ma.empty() || mb.empty()) continue;
        const bool hostile = x.now - c.last_raid_years < peoples::kRaidYears;
        double to_b = 0.0, to_a = 0.0;
        if (!hostile) {
            to_b = carry_food(x, c, ma, mb, true);
            to_a = carry_food(x, c, mb, ma, false);
        }
        if (c.cost <= peoples::kRaidCost) {
            raid_check(x, c, ma, mb, true, to_a);
            raid_check(x, c, mb, ma, false, to_b);
        }
        c.state = x.now - c.last_raid_years < peoples::kRaidYears ? ContactState::Raiding
                  : x.now - c.last_trade_years < peoples::kTradeYears ? ContactState::Trading
                                                                      : ContactState::Met;
    }
}

}  // namespace detail

}  // namespace societas

namespace societas {

LandUse land_use(const std::vector<Group> &groups, const HexGrid &grid, const std::vector<float> &elevation, double sea_m) {
    LandUse out;
    // Each cell's reach, per people: a few peoples at most touch any cell.
    std::map<int32_t, std::map<int32_t, double>> reach;  // cell -> people -> reach
    auto land = [&](int c) { return c >= 0 && c < static_cast<int>(elevation.size()) && elevation[c] > sea_m; };
    for (const Group &g : groups) {
        if (g.cell < 0 || g.cell >= grid.cell_count() || g.population <= 0.0) continue;
        reach[g.cell][g.people] += landuse::kOwn;
        std::vector<int32_t> ring1;
        for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e) {
            const int k = grid.neighbor(e);
            ring1.push_back(k);
            if (land(k)) reach[k][g.people] += landuse::kReach;
        }
        if (g.way != Way::Herding) continue;
        std::vector<int32_t> ring2;
        for (const int32_t k : ring1)
            for (int f = grid.neighbor_begin(k); f < grid.neighbor_end(k); ++f) {
                const int j = grid.neighbor(f);
                if (j != g.cell && land(j) && std::find(ring1.begin(), ring1.end(), j) == ring1.end() &&
                    std::find(ring2.begin(), ring2.end(), j) == ring2.end())
                    ring2.push_back(j);
            }
        for (const int32_t j : ring2) reach[j][g.people] += landuse::kHerdReach;
    }
    // Who uses each cell: the one or two peoples whose reach there is enough.
    std::map<int32_t, std::pair<int32_t, int32_t>> users;  // cell -> (first, second or -1)
    for (const auto &[cell, by_people] : reach) {
        int32_t first = -1, second = -1;
        double r1 = 0.0, r2 = 0.0;
        for (const auto &[p, r] : by_people) {  // ordered by people id: ties keep the older people first
            if (r < landuse::kUses) continue;
            if (r > r1) {
                second = first;
                r2 = r1;
                first = p;
                r1 = r;
            } else if (r > r2) {
                second = p;
                r2 = r;
            }
        }
        if (first < 0) continue;
        users[cell] = {first, second};
        out.cell.push_back(cell);
        out.people.push_back(first);
        out.other.push_back(second);
    }
    auto uses = [&](int cell, int32_t p) {
        const auto it = users.find(cell);
        return it != users.end() && (it->second.first == p || it->second.second == p);
    };
    // The outline: each edge of a used cell where the land beyond isn't that people's.
    for (const auto &[cell, u] : users) {
        const int begin = grid.neighbor_begin(cell), n = grid.neighbor_count(cell);
        for (int k = 0; k < n; ++k) {
            const int nb = grid.neighbor(begin + k);
            const Vec3 &a = grid.corner(grid.cell_corner(begin + (k + n - 1) % n));
            const Vec3 &b = grid.corner(grid.cell_corner(begin + k));
            for (const int32_t p : {u.first, u.second}) {
                if (p < 0 || uses(nb, p)) continue;
                out.edge_a.push_back(a);
                out.edge_b.push_back(b);
                out.edge_people.push_back(p);
                out.edge_inside.push_back(cell);
            }
        }
    }
    return out;
}

}  // namespace societas
