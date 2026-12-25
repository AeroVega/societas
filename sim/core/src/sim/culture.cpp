// Knowledge travels: practices, language, belief and political organization.
// See sim/culture.h for the rules and their facts.
#include "societas/sim/culture.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

#include "societas/sim/eon.h"
#include "societas/util/rng.h"
#include "society_internal.h"

namespace societas {

using namespace detail;

namespace culture {

const char *practice_name(int p) {
    static const char *n[kPractices] = {"raised granaries", "canals and flood banks", "the plough and draught oxen",
                                        "palisades", "drying racks", "pottery and kilns", "the loom",
                                        "copper working", "bronze", "iron working", "the wheel and carts",
                                        "roads", "masonry", "terraced fields"};
    return p >= 0 && p < kPractices ? n[p] : "";
}

const char *practice_short(int p) {
    static const char *n[kPractices] = {"granaries", "canals", "the plough", "palisades", "drying racks",
                                        "pottery", "weaving", "copper", "bronze", "iron", "the wheel", "roads",
                                        "masonry", "terraces"};
    return p >= 0 && p < kPractices ? n[p] : "";
}

const char *practice_does(int p) {
    static const char *n[kPractices] = {
        "Grain kept off the damp ground spoils half as fast, and the stores hold more against a bad year.",
        "Ditches carry the river to more fields, and banks hold back its floods: a flood or a low river costs half as much.",
        "Oxen pull the plough: one farmer works more land, and heavier soils open to fields.",
        "A wall of stakes around the village: raiders carry off less and kill fewer, and the front holds longer in a war. "
        "It takes timber to keep.",
        "Fish dried and smoked on racks keeps for months without salt.",
        "Pots fired in kilns keep grain and food from damp and vermin: a fifth less of it spoils.",
        "On the loom the same fibre gives more cloth and rope: a quarter less of it is needed.",
        "Smiths smelt the green stone in a kiln's heat: copper edges cut more timber and turn more soil.",
        "Copper alloyed with a second ore makes a harder metal: better tools, and arms that tell in war.",
        "Iron smelted with charcoal or coal: iron axes and hoes open forest land to fields, and iron arms tell in war.",
        "Oxen draw carts: loads carried overland lose a third less on the way between villages that cart them.",
        "Built roads along the busy ways: travel over the road is nearly twice as fast.",
        "Dressed stone and mortar: houses and walls need less timber, and the walls hold better.",
        "Stone-walled terraces hold the thin soil of the hills: more fields on high and steep ground.",
    };
    return p >= 0 && p < kPractices ? n[p] : "";
}

const char *belief_name(int b) {
    static const char *n[kBeliefs] = {"The river gives and takes", "The lean years are remembered", "The guest is fed",
                                      "The dead of the war are owed"};
    return b >= 0 && b < kBeliefs ? n[b] : "";
}

const char *belief_does(int b) {
    static const char *n[kBeliefs] = {
        "They work the river together: floods teach them faster, and they pool their hands for banks and ditches.",
        "They hoard against hunger: hungry years teach them to build better granaries, and they keep more in store.",
        "They feed strangers who come in peace: they are slow to raid or fight the peoples they trade with.",
        "They honour their war dead and keep their grudges: they go to war sooner, honour their war leaders, and "
        "raise palisades faster.",
    };
    return b >= 0 && b < kBeliefs ? n[b] : "";
}

const char *polity_name(Polity p) {
    switch (p) {
        case Polity::Bands: return "bands";
        case Polity::Elders: return "councils of elders";
        case Polity::Chiefs: return "a chief";
    }
    return "";
}

}  // namespace culture

using namespace culture;

// --- Saves ------------------------------------------------------------------------------------------

namespace {
// The village body holds practices [0, kFirstPractices); the appendix the rest.
constexpr uint32_t kFirstBits = (1u << kFirstPractices) - 1u;
void put_f(ByteWriter &w, const std::array<float, kPractices> &a, int from, int to) {
    for (int i = from; i < to; ++i) w.put(a[static_cast<size_t>(i)]);
}
bool get_f(ByteReader &r, std::array<float, kPractices> &a, int from, int to, float most = 1.5f) {
    for (int i = from; i < to; ++i) {
        float &v = a[static_cast<size_t>(i)];
        if (!r.get(v) || !std::isfinite(v) || v < 0.0f || v > most) return false;
    }
    return true;
}
}  // namespace

void GroupCulture::save(ByteWriter &w) const {
    put_f(w, use, 0, kFirstPractices);
    put_f(w, heard, 0, kFirstPractices);
    put_f(w, need, 0, kFirstPractices);
    for (int i = 0; i < kFirstPractices; ++i) w.put(from[static_cast<size_t>(i)]);
    w.put(known & kFirstBits);
    w.put(stone & kFirstBits);
    w.put(war_hands);
    w.put(war_lost);
    w.put(tribute);
    w.put(given);
    w.put(seat_days);
}

bool GroupCulture::load(ByteReader &r) {
    if (!get_f(r, use, 0, kFirstPractices) || !get_f(r, heard, 0, kFirstPractices) ||
        !get_f(r, need, 0, kFirstPractices, 100.0f))
        return false;
    for (int i = 0; i < kFirstPractices; ++i)
        if (!r.get(from[static_cast<size_t>(i)])) return false;
    return r.get(known) && known <= kFirstBits && r.get(stone) && stone <= kFirstBits &&
           get_finite(r, war_hands) && get_finite(r, war_lost) && get_finite(r, tribute) && get_finite(r, given) &&
           get_finite(r, seat_days);
}

void GroupCulture::save_more(ByteWriter &w) const {
    put_f(w, use, kFirstPractices, kPractices);
    put_f(w, heard, kFirstPractices, kPractices);
    put_f(w, need, kFirstPractices, kPractices);
    for (int i = kFirstPractices; i < kPractices; ++i) w.put(from[static_cast<size_t>(i)]);
    w.put(known >> kFirstPractices);
    w.put(stone >> kFirstPractices);
}

bool GroupCulture::load_more(ByteReader &r) {
    uint32_t k = 0, st = 0;
    if (!get_f(r, use, kFirstPractices, kPractices) || !get_f(r, heard, kFirstPractices, kPractices) ||
        !get_f(r, need, kFirstPractices, kPractices, 100.0f))
        return false;
    for (int i = kFirstPractices; i < kPractices; ++i)
        if (!r.get(from[static_cast<size_t>(i)])) return false;
    if (!r.get(k) || !r.get(st) || k >= (1u << (kPractices - kFirstPractices)) ||
        st >= (1u << (kPractices - kFirstPractices)))
        return false;
    known = (known & kFirstBits) | (k << kFirstPractices);
    stone = (stone & kFirstBits) | (st << kFirstPractices);
    return true;
}

bool PeopleCulture::load_practices(ByteReader &r, int from, int to) {
    for (int i = from; i < to; ++i)
        if (!r.get_string(word[static_cast<size_t>(i)], 64)) return false;
    for (int i = from; i < to; ++i)
        if (!r.get(word_from[static_cast<size_t>(i)])) return false;
    for (int i = from; i < to; ++i)
        if (!r.get(practice_record[static_cast<size_t>(i)])) return false;
    for (int i = from; i < to; ++i)
        if (!get_finite(r, practice_since[static_cast<size_t>(i)])) return false;
    for (int i = from; i < to; ++i)
        if (!r.get(learned_from[static_cast<size_t>(i)])) return false;
    for (int i = from; i < to; ++i)
        if (!get_finite(r, practice_faded[static_cast<size_t>(i)])) return false;
    return true;
}

void PeopleCulture::save_more(ByteWriter &w) const {
    for (int i = kFirstPractices; i < kPractices; ++i) w.put_string(word[static_cast<size_t>(i)]);
    for (int i = kFirstPractices; i < kPractices; ++i) w.put(word_from[static_cast<size_t>(i)]);
    for (int i = kFirstPractices; i < kPractices; ++i) w.put(practice_record[static_cast<size_t>(i)]);
    for (int i = kFirstPractices; i < kPractices; ++i) w.put(practice_since[static_cast<size_t>(i)]);
    for (int i = kFirstPractices; i < kPractices; ++i) w.put(learned_from[static_cast<size_t>(i)]);
    for (int i = kFirstPractices; i < kPractices; ++i) w.put(practice_faded[static_cast<size_t>(i)]);
}

bool PeopleCulture::load_more(ByteReader &r) { return load_practices(r, kFirstPractices, kPractices); }

void PeopleCulture::save(ByteWriter &w) const {
    for (float v : belief) w.put(v);
    for (int32_t v : belief_record) w.put(v);
    for (double v : belief_since) w.put(v);
    for (int i = 0; i < kFirstPractices; ++i) w.put_string(word[static_cast<size_t>(i)]);
    for (int i = 0; i < kFirstPractices; ++i) w.put(word_from[static_cast<size_t>(i)]);
    for (int i = 0; i < kFirstPractices; ++i) w.put(practice_record[static_cast<size_t>(i)]);
    for (int i = 0; i < kFirstPractices; ++i) w.put(practice_since[static_cast<size_t>(i)]);
    for (int i = 0; i < kFirstPractices; ++i) w.put(learned_from[static_cast<size_t>(i)]);
    for (int i = 0; i < kFirstPractices; ++i) w.put(practice_faded[static_cast<size_t>(i)]);
    w.put(coordination);
    w.put(hierarchy);
    w.put(static_cast<int32_t>(polity));
    w.put(seat);
    w.put(tension);
    w.put(polity_record);
    w.put(polity_since);
    w.put_string(polity_why);
    w.put(war_lost);
    w.put(war_lost_year);
    w.put(dead_year);
    w.put<uint8_t>(fed_told ? 1 : 0);
}

bool PeopleCulture::load(ByteReader &r) {
    for (float &v : belief)
        if (!r.get(v) || !std::isfinite(v) || v < 0.0f || v > 1.0f) return false;
    for (int32_t &v : belief_record)
        if (!r.get(v)) return false;
    for (double &v : belief_since)
        if (!get_finite(r, v)) return false;
    if (!load_practices(r, 0, kFirstPractices)) return false;
    int32_t pol = 0;
    if (!get_finite(r, coordination) || !get_finite(r, hierarchy) || !r.get(pol) || pol < 0 || pol > kLastPolity ||
        !r.get(seat) || !get_finite(r, tension) || !r.get(polity_record) || !get_finite(r, polity_since) ||
        !r.get_string(polity_why, 4096) || !get_finite(r, war_lost) || !get_finite(r, war_lost_year) ||
        !get_finite(r, dead_year) || !get_bool(r, fed_told))
        return false;
    polity = static_cast<Polity>(pol);
    return true;
}

void ContactCulture::save(ByteWriter &w) const {
    w.put(familiar);
    w.put(grudge_a);
    w.put(grudge_b);
    w.put(parted_record);
    w.put(familiar_record);
    w.put(lost_a);
    w.put(lost_b);
}

bool ContactCulture::load(ByteReader &r) {
    return get_finite(r, familiar) && get_finite(r, grudge_a) && get_finite(r, grudge_b) && r.get(parted_record) &&
           r.get(familiar_record) && get_finite(r, lost_a) && get_finite(r, lost_b);
}

// --- Language ---------------------------------------------------------------------------------------

double speech_apart(const Society &s, int32_t a, int32_t b, double now) {
    if (a == b) return 0.0;
    auto line = [&](int32_t id) {
        std::vector<int32_t> l;
        while (id >= 0 && l.size() < 64) {
            l.push_back(id);
            const People *p = s.people_of(id);
            id = p ? p->parent : -1;
        }
        return l;
    };
    const std::vector<int32_t> la = line(a), lb = line(b);
    for (size_t i = 0; i < la.size(); ++i) {
        const auto it = std::find(lb.begin(), lb.end(), la[i]);
        if (it == lb.end()) continue;
        const size_t j = static_cast<size_t>(it - lb.begin());
        // The lines parted when the first of them left the common ancestor;
        // their speech began to drift a century before they became a people.
        double t = now;
        if (i > 0)
            if (const People *p = s.people_of(la[i - 1])) t = std::min(t, p->founded_years);
        if (j > 0)
            if (const People *p = s.people_of(lb[j - 1])) t = std::min(t, p->founded_years);
        return std::clamp((now - (t - peoples::kApartYears)) / kTongueYears, 0.0, 1.0);
    }
    return 1.0;
}

namespace {
const Contact *find_contact(const Society &s, int32_t a, int32_t b) {
    const int32_t lo = std::min(a, b), hi = std::max(a, b);
    for (const Contact &c : s.contacts)
        if (c.a == lo && c.b == hi) return &c;
    return nullptr;
}
Contact *find_contact(Society &s, int32_t a, int32_t b) {
    return const_cast<Contact *>(find_contact(static_cast<const Society &>(s), a, b));
}
}  // namespace

double understanding(const Society &s, int32_t a, int32_t b, double now) {
    if (a == b) return 1.0;
    const double apart = speech_apart(s, a, b, now);
    const Contact *c = find_contact(s, a, b);
    const double familiar = c ? c->culture.familiar : 0.0;
    return std::clamp(1.0 - apart * (1.0 - 0.6 * familiar), 0.0, 1.0);
}

namespace detail {

namespace {

float f01(double v) { return static_cast<float>(std::clamp(v, 0.0, 1.0)); }

PeopleCulture *pc(Society &s, int32_t people) {
    People *p = s.people_of(people);
    return p ? &p->culture : nullptr;
}
const PeopleCulture *pc(const Society &s, int32_t people) {
    const People *p = s.people_of(people);
    return p ? &p->culture : nullptr;
}
double belief_of(const Society &s, int32_t people, int b) {
    const PeopleCulture *c = pc(s, people);
    return c ? c->belief[b] : 0.0;
}
double coordination_of(const Society &s, int32_t people) {
    const PeopleCulture *c = pc(s, people);
    return c ? c->coordination : 0.0;
}

std::string lower(std::string w) {
    for (char &ch : w)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return w;
}

// A people's own word for a practice, in the world's sound.
std::string coin_word(uint64_t seed, int32_t people, int p) {
    return lower(person_name(seed, key_of(seed, 0xC0117, static_cast<uint64_t>(people), static_cast<uint64_t>(p))));
}

// Moves food from one village's stores to another's, kind by kind.
double move_food(Group &from, Group &to, double amount) {
    using namespace economy;
    const int kinds[4] = {kGrain, kLivestock, kFish, kWild};
    econ_follow(from);
    econ_follow(to);
    double have = 0.0;
    for (const int k : kinds) have += from.econ.stock[k];
    amount = std::clamp(amount, 0.0, std::min(have, from.stores));
    if (amount <= 0.0 || have <= 0.0) return 0.0;
    const double f = amount / have;
    for (const int k : kinds) {
        const double t = from.econ.stock[k] * f;
        from.econ.stock[k] -= t;
        from.econ.year.other[k] -= t;
        to.econ.stock[k] += t;
        to.econ.year.other[k] += t;
    }
    from.stores = std::max(0.0, from.stores - amount);
    to.stores += amount;
    return amount;
}

std::string village_words(int n) { return n == 1 ? std::string("one village") : thousands(static_cast<double>(n)) + " villages"; }

}  // namespace

// --- Effects on the people's work ---------------------------------------------------------------------

namespace {
// Metal working pays as far as the village had the metal last year.
double metal(const Group &g, int p) {
    const int k = p == kIronWork ? economy::kIron : economy::kCopper;
    return g.culture.use[p] * mineral_share(g, k);
}

// How far a cell is upland or steep ground, where terraces hold the soil, 0 to 1.
double terrace_ground(SocietyWorld &world, int cell) {
    const double h = world.height_m(cell);
    const double steep = world.slope_m_per_km(cell);
    return std::clamp(std::max((h - kUplandFrom) / kUplandFrom, (steep - kSteepFrom) / kSteepFrom), 0.0, 1.0);
}

}  // namespace

double cell_land(SocietyWorld &world, const Group &g, int cell) {
    const LandYield &y = world.land(cell);
    // Living Resources: fields yield as the best crop the village holds does on
    // this land, herds as its best herd (sim/living.h).
    double k = y.for_way(g.way);
    // Living ecology: the game, the fish, the grass and the crop raiders as they are now (sim/wildlife.h).
    const double wild = wildlife::wild_food(g, y);
    if (g.way == Way::Farming)
        k = (y.fields * living::field_factor(world, g, cell) + y.floodplain * living::flood_factor(world, g, cell)) * g.animals.fields +
            people::kGatherAlongside * wild;
    else if (g.way == Way::Herding)
        k = y.herd * living::herd_factor(world, g, cell) * g.animals.pasture + people::kGatherAlongside * wild;
    else
        k = wild;
    if (g.way == Way::Farming && k > 0.0) {
        const double fields = y.fields / std::max(1e-9, y.farm());
        k *= 1.0 + (y.river ? kCanalLand * g.culture.use[kCanals] : 0.0) + kPloughLand * g.culture.use[kPlough] * fields +
             (kIronForest * metal(g, kIronWork) * y.forest +
              kTerraceFields * g.culture.use[kTerraces] * terrace_ground(world, cell)) * fields;
    }
    return k;
}

double pottery_spoil(const Group &g) { return 1.0 - kPotterySpoil * g.culture.use[kPottery]; }
double timber_tools(const Group &g) { return 1.0 + kCopperTimber * metal(g, kCopperWork) + kIronTimber * metal(g, kIronWork); }
double needs_timber(const Group &g) { return 1.0 - kMasonryTimber * g.culture.use[kMasonry]; }
double needs_fiber(const Group &g) { return 1.0 - kWeavingFiber * g.culture.use[kWeaving]; }
double weavers(const Group &g) { return g.culture.use[kWeaving]; }

double cart_share(const Society &s, const TradeLink &l) {
    const Group *a = s.group(l.a), *b = s.group(l.b);
    if (!a || !b) return 0.0;
    return std::min(a->culture.use[kWheel], b->culture.use[kWheel]);
}

void sync_roads(Society &s, SocietyWorld &world) {
    if (world.road_count() == s.roads.size()) return;
    std::vector<int32_t> cells;
    cells.reserve(s.roads.size());
    for (const Society::Road &r : s.roads) cells.push_back(r.cell);
    world.set_roads(cells);
}

}  // namespace detail

bool GroupCulture::teach(int p, int32_t people) {
    if (!culture::teachable(p)) return false;
    const bool fresh = !knows(p);
    uint32_t bits = 1u << p;  // p and everything under it (bronze: copper working, then pottery)
    for (uint32_t before = 0; before != bits;) {
        before = bits;
        for (int q = 0; q < culture::kPractices; ++q)
            if ((bits >> q) & 1u) bits |= culture::requires_known(q);
    }
    for (int q = 0; q < culture::kPractices; ++q) {
        if (!((bits >> q) & 1u) || knows(q)) continue;
        known |= 1u << q;
        from[static_cast<size_t>(q)] = people;
        heard[static_cast<size_t>(q)] = 1.0f;
    }
    return fresh;
}

namespace detail {

const std::vector<uint16_t> &first_use_bits(Society &s, int cells) {
    if (s.first_use_bits.size() != static_cast<size_t>(std::max(cells, 0)) || s.first_use_bits_count != s.first_uses.size()) {
        s.first_use_bits.assign(static_cast<size_t>(std::max(cells, 0)), 0);
        for (const Society::FirstUse &f : s.first_uses)
            if (f.cell >= 0 && f.cell < cells) s.first_use_bits[static_cast<size_t>(f.cell)] |= static_cast<uint16_t>(1u << f.practice);
        s.first_use_bits_count = s.first_uses.size();
    }
    return s.first_use_bits;
}

double culture_land(SocietyWorld &world, const Group &g) {
    // Towns and Cities: a settlement's footprint is its land, every cell of it.
    double k = cell_land(world, g, g.cell);
    for (const int32_t c : g.extent) k += cell_land(world, g, c);
    return k;
}

double culture_labour(const Group &g) {
    return g.way == Way::Farming ? 1.0 + kPloughLabour * g.culture.use[kPlough] + kCopperLabour * metal(g, kCopperWork) +
                                       kBronzeLabour * metal(g, kBronze)
                                 : 1.0;
}

double hands_free(const Group &g) { return std::max(0.2, 1.0 - g.econ.craft - g.culture.war_hands); }

void culture_shield(const Group &g, SeasonFood &f) {
    if (g.way != Way::Farming) return;
    const double kept = kCanalShield * g.culture.use[kCanals] * (f.flood + f.low_river);
    if (kept <= 0.0) return;
    f.total += kept;
    f.flood *= 1.0 - kCanalShield * g.culture.use[kCanals];
    f.low_river *= 1.0 - kCanalShield * g.culture.use[kCanals];
}

double granary_spoil(const Group &g) { return 1.0 - kGranarySpoil * g.culture.use[kGranaries]; }
double drying_spoil(const Group &g) { return 1.0 - kDryingFish * g.culture.use[kDrying]; }
// Before the first village: a band or camp has no granary (what it keeps is survival_capacity's).
double granary_room(const Group &g) {
    return g.survival.mobile() ? 1.0 : 1.0 + kGranaryRoom * g.culture.use[kGranaries];
}

// --- Migration and new peoples ----------------------------------------------------------------------

void carry_culture(const Group &from, Group &to) {
    to.culture = from.culture;
    // Habits travel with the migrants; built works stay with the place.
    for (const int p : {kGranaries, kPlough, kDrying, kPottery, kWeaving, kCopperWork, kBronze, kIronWork, kWheel})
        to.culture.use[p] = f01(from.culture.use[p] * kCarryHabit);
    // Built works stay with the place: canals, palisades, roads, dressed stone and terraces.
    for (const int p : {kCanals, kPalisades, kRoads, kMasonry, kTerraces}) to.culture.use[p] = 0.0f;
    to.culture.stone = 0;
    for (float &n : to.culture.need) n *= 0.5f;
    to.culture.war_hands = to.culture.war_lost = to.culture.tribute = to.culture.given = 0.0;
    to.culture.seat_days = -1.0;
}

void leave_works(Group &g) {
    for (const int p : {kCanals, kPalisades, kRoads, kMasonry, kTerraces}) g.culture.use[p] = 0.0f;
    g.culture.stone = 0;
}

void new_people_culture(Ctx &x, int32_t from, int32_t to) {
    Society &s = x.s;
    const People *pf = s.people_of(from);
    People *pt = s.people_of(to);
    if (!pf || !pt) return;
    const PeopleCulture old = pf->culture;
    PeopleCulture &c = pt->culture;
    c = PeopleCulture{};
    for (int b = 0; b < kBeliefs; ++b) c.belief[b] = f01(old.belief[b] * kBeliefCarry);
    for (int b = 0; b < kBeliefs; ++b) c.belief_since[b] = c.belief[b] >= kBeliefHeld ? x.now : -1.0;
    // Their words come with them (the parent's words, kept in a drifting tongue).
    c.word = old.word;
    for (int p = 0; p < kPractices; ++p) c.word_from[p] = old.word_from[p] >= 0 ? old.word_from[p] : from;
    // Their practices are their villages' own: the record of them starts again.
    // The chief stays behind: a council at most goes with them.
    c.coordination = old.coordination * 0.5;
    c.hierarchy = old.hierarchy * 0.25;
    c.polity = c.coordination >= kEldersFrom ? Polity::Elders : Polity::Bands;
    c.polity_since = x.now;
    c.polity_why = "they left " + who(x, from) + "'s " + (old.polity == Polity::Chiefs ? "chief" : "elders") + " behind";
    for (Group &g : s.groups)
        if (g.people == to) {
            g.culture.tribute = 0.0;
            g.culture.seat_days = -1.0;
        }
    if (old.polity == Polity::Chiefs) {
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Culture;
        e.title = sentence(who(x, to)) + " owe no chief";
        e.text = "The chief of " + who(x, from) + " no longer reaches " + who(x, to) +
                 ": they keep their own harvests, and decide in councils, if at all.";
        e.cause = "Out of touch for a century, they became a people of their own; the chief's share cannot be carried that far.";
        e.effect = "They keep " + who(x, from) + "'s words and stories, and what their villages know how to do; not the chief.";
        e.has_place = true;
        e.place = pt->home;
        e.people = to;
        s.add(e);
    }
}

// --- War and raids ----------------------------------------------------------------------------------

double war_muster(const Society &s, const Group &g) {
    return 1.0 + kMuster * coordination_of(s, g.people) + 0.25 * g.culture.use[kPalisades] +
           kBronzeMuster * metal(g, kBronze) + kIronMuster * metal(g, kIronWork);
}

// Dressed stone makes the walls hold better (masonry adds to the palisade's share, never past 90%).
double wall_of(const Group &g, double base) {
    return std::min(0.9, base * g.culture.use[kPalisades] * (1.0 + kMasonryWall / std::max(0.05, base) * g.culture.use[kMasonry]));
}
double war_shield(const Group &g) { return 1.0 - wall_of(g, kPalisadeWar); }
double raid_take_shield(const Group &g) { return 1.0 - wall_of(g, kPalisadeRaid); }
double raid_kill_shield(const Group &g) { return 1.0 - wall_of(g, kPalisadeKill); }

double raid_reluctance(const Society &s, int32_t raider, int32_t target) {
    const Contact *c = find_contact(s, raider, target);
    double r = 0.0;
    if (c) {
        r += 0.3 * belief_of(s, raider, kGuestRight) * (0.5 + c->culture.familiar);
        r -= 0.2 * (raider == c->a ? c->culture.grudge_a : c->culture.grudge_b);
    }
    return r;
}

int press_seasons(const Society &s, int32_t people, int32_t other) {
    int n = war::kPressSeasons;
    if (belief_of(s, people, kWarDead) >= 0.5) n -= 1;
    const Contact *c = find_contact(s, people, other);
    if (c && belief_of(s, people, kGuestRight) >= 0.5 && c->culture.familiar >= 0.3) n += 2;
    return n;
}

void war_front(Ctx &x, Contact &c, const std::vector<Group *> &fa, const std::vector<Group *> &fb) {
    Society &s = x.s;
    for (int side = 0; side < 2; ++side) {
        const std::vector<Group *> &front = side == 0 ? fa : fb;
        const std::vector<Group *> &enemy = side == 0 ? fb : fa;
        const int32_t people = side == 0 ? c.a : c.b;
        PeopleCulture *cul = pc(s, people);
        const double coord = cul ? cul->coordination : 0.0;
        float enemy_wall = 0.0f;
        int32_t enemy_people = side == 0 ? c.b : c.a;
        for (const Group *e : enemy) enemy_wall = std::max(enemy_wall, e->culture.use[kPalisades]);
        for (Group *g : front) {
            GroupCulture &gc = g->culture;
            gc.war_hands = kWarHands + kWarHandsCoord * coord;
            // The hands at war don't work the fields: a season's food not grown.
            const double worked = std::min(way_labour(g->way) * culture_labour(*g) * g->population, culture_land(x.world, *g));
            const double lost = worked * gc.war_hands * 0.25;
            gc.war_lost += lost;
            if (cul) cul->war_lost_year += lost;
            (side == 0 ? c.culture.lost_a : c.culture.lost_b) += lost;
            gc.need[kPalisades] += static_cast<float>(0.25 * (1.0 + belief_of(s, people, kWarDead)));
            if (!gc.knows(kPalisades) && enemy_wall >= kUsed) {
                gc.heard[kPalisades] = f01(gc.heard[kPalisades] + kHearWar * enemy_wall);
                if (gc.heard[kPalisades] >= 1.0f) {
                    gc.known |= 1u << kPalisades;
                    gc.from[kPalisades] = enemy_people;
                }
            }
        }
    }
}

void war_dead(Ctx &x, int32_t people, double dead) {
    if (PeopleCulture *c = pc(x.s, people)) c->dead_year += dead;
}

void raided(Ctx &x, Group &target, int32_t raider, double killed) {
    Society &s = x.s;
    target.culture.need[kPalisades] += static_cast<float>(1.3 * (1.0 + belief_of(s, target.people, kWarDead)));  // a burned village learns
    war_dead(x, target.people, killed);
    if (Contact *c = find_contact(s, raider, target.people)) {
        double &g = target.people == c->a ? c->culture.grudge_a : c->culture.grudge_b;
        g = std::min(1.0, g + 0.3);
    }
}

void after_war(Ctx &x, Contact &c) {
    Society &s = x.s;
    const int32_t sides[2] = {c.a, c.b};
    const int left[2] = {c.war_left_a, c.war_left_b};
    const double deaths[2] = {c.war_deaths_a, c.war_deaths_b};
    const double lost[2] = {c.culture.lost_a, c.culture.lost_b};
    std::string text, cause, effect;
    bool more_say = false;
    for (int i = 0; i < 2; ++i) {
        const int32_t p = sides[i];
        PeopleCulture *cul = pc(s, p);
        const People *pp = s.people_of(p);
        if (!cul || !pp) continue;
        double &grudge = i == 0 ? c.culture.grudge_a : c.culture.grudge_b;
        grudge = std::min(1.0, grudge + 0.3 + 10.0 * deaths[i] / std::max(1.0, pp->population));
        const bool beaten = left[i] > left[1 - i];
        const bool held = left[1 - i] > left[i];
        const double h0 = cul->hierarchy;
        std::string change;
        cul->coordination = std::min(1.0, cul->coordination + 0.08);
        if (beaten && cul->polity == Polity::Chiefs) {
            cul->hierarchy = std::max(0.0, cul->hierarchy - 0.22);
            change = "the chief who led " + who(x, p) + " lost the land, and his standing with it";
        } else if (beaten) {
            cul->hierarchy = std::min(1.0, cul->hierarchy + 0.15);
            change = who(x, p) + ", beaten by a people that fought as one, keep the war leader they chose";
        } else if (held) {
            cul->hierarchy = std::min(1.0, cul->hierarchy + 0.1);
            change = "the war leader who held the land for " + who(x, p) + " keeps his place in peace";
        } else {
            cul->hierarchy = std::min(1.0, cul->hierarchy + 0.05);
            change = "the men who led " + who(x, p) + " come home with more say than they left with";
        }
        more_say = more_say || cul->hierarchy > h0;
        text += (text.empty() ? "" : "; ") + change;
        cause += (cause.empty() ? "" : " ") + sentence(who(x, p)) + " buried " + thousands(std::round(deaths[i])) + " of their own" +
                 (left[i] > 0 ? " and left " + village_words(left[i]) : "") + ".";
        effect += (effect.empty() ? "Hands at the front did not work the fields: " : ", and ") + who(x, p) + " gave food for " +
                  people_words(lost[i]) + " for a year to it";
    }
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Culture;
    e.title = "After the war: " + who(x, c.a) + " and " + who(x, c.b);
    e.text = sentence(text) + ".";
    e.cause = cause + " Their villages had to act together.";
    e.effect = effect + ". Both remember who killed their own.";
    e.next = more_say ? "More say for the men who led the war: a chief may come of it, or stay." : "Less say for the chief: the villages may refuse his share.";
    e.has_place = true;
    e.place = c.war_place;
    e.people = c.a;
    e.cause_record = c.war_record;
    s.add(e);
    c.culture.lost_a = c.culture.lost_b = 0.0;
}

// --- The chief's stores ------------------------------------------------------------------------------

void seasonal_culture(Ctx &x) {
    Society &s = x.s;
    for (People &pp : s.peoples) {
        PeopleCulture &c = pp.culture;
        if (c.polity != Polity::Chiefs || c.seat < 0) continue;
        Group *seat = nullptr;
        for (Group &g : s.groups)
            if (g.id == c.seat) seat = &g;
        if (!seat || seat->people != pp.id) continue;
        double surplus = seat->stores - kSeatKeeps * seat->population;
        if (surplus <= 0.0) continue;
        for (Group &g : s.groups) {
            if (g.people != pp.id || g.id == seat->id || g.culture.seat_days < 0.0 || g.survival.mobile()) continue;
            if (g.ration_ahead >= 0.95 && g.hunger < 0.05) continue;
            const double short_of = g.population * 0.25 * std::max(1.0 - g.ration_ahead, g.hunger) * kGiveBack;
            const double gave = move_food(*seat, g, std::min(short_of, surplus));
            if (gave <= 0.0) continue;
            surplus -= gave;
            g.culture.given += gave;
            update_outlook(x, g);
            if (!c.fed_told && gave >= 10.0) {
                c.fed_told = true;
                RecordEntry e;
                e.years = x.now;
                e.kind = RecordKind::Culture;
                e.title = "The chief's stores feed " + town(g);
                e.text = "From the stores at " + town_in(*seat) + ", the chief of " + who(x, pp.id) + " sends food for " +
                         people_words(gave * 4.0) + " for a season to " + town_in(g) + ", where they were going short.";
                e.cause = "Every village within reach gives the chief a share of its harvest; in a lean season, he gives it back.";
                e.effect = "Hunger is spread across the chief's villages instead of falling on one.";
                e.has_place = true;
                e.place = x.world.grid().center(g.cell);
                e.people = pp.id;
                s.add(e);
            }
            if (surplus <= 0.0) break;
        }
    }
}

// --- The year ----------------------------------------------------------------------------------------

namespace {

struct Year {
    std::vector<int32_t> at;          // group id -> index
    std::set<std::pair<int32_t, int32_t>> traded;  // group id pairs goods passed between this year
    std::set<std::pair<int32_t, int32_t>> peoples_traded;
    std::vector<uint8_t> livestock;   // per group index: oxen within reach
    std::map<int32_t, double> threat; // per people: how near the last raid or war (0 to 1)
    std::vector<uint8_t> border;      // per group index: linked to a village of another people
    std::vector<uint8_t> busy;        // per group index: goods passed overland along one of its links this year
};

double share(const Group &g, int k) { return mineral_share(g, k); }
double forest_at(const LandYield &y) { return y.forest; }
// A smith's trade wants a steady supply: from kMetalFrom of the village's want
// of the metal (its own diggings or trade), full at kMetalFull.
double metal_fit(double share) { return std::clamp((share - kMetalFrom) / (kMetalFull - kMetalFrom), 0.0, 1.0); }
double settled_size(const Group &g) { return std::clamp(g.population / (2.0 * kMasonryVillage), 0.0, 1.0); }

double fit_of(Ctx &x, const Group &g, int p, const Year &yr) {
    const LandYield &y = x.world.land(g.cell);
    switch (p) {
        // Where the harvest swings (dry land swings hardest), a store that keeps is worth building.
        case kGranaries:
            return g.way == Way::Farming ? std::clamp(1.4 - y.rain_mm / 1000.0, 0.15, 1.0) : g.way == Way::Herding ? 0.2 : 0.1;
        case kCanals:
            if (g.way != Way::Farming || !y.river) return 0.0;
            return y.floodplain > 0.0 ? 1.0 : std::clamp((900.0 - y.rain_mm) / 500.0, 0.2, 0.7);
        case kPlough:
            // Living Resources: no plough without an animal to pull it.
            if (g.way != Way::Farming || y.fields <= 0.0 || !living::draught(x.world, g)) return 0.0;
            return std::clamp(1.5 * y.fields / std::max(1e-9, y.farm()), 0.3, 1.0);
        case kPalisades: {
            const double way = g.way == Way::Farming ? 1.0 : g.way == Way::Herding ? 0.4 : 0.3;
            double threat = 0.0;
            if (x.now - g.raided_years < kThreatYears) threat = 1.0 - (x.now - g.raided_years) / kThreatYears * 0.5;
            if (g.culture.war_hands > 0.0) threat = 1.0;
            // A people's last raid or war worries its villages on the border, not those deep inside.
            const int32_t i = g.id >= 0 && g.id < static_cast<int32_t>(yr.at.size()) ? yr.at[static_cast<size_t>(g.id)] : -1;
            const auto it = yr.threat.find(g.people);
            if (it != yr.threat.end() && i >= 0 && yr.border[static_cast<size_t>(i)]) threat = std::max(threat, 0.6 * it->second);
            return way * threat;
        }
        case kDrying: {
            const auto parts = food_parts(y, g.way, false);
            return std::clamp(3.0 * parts[economy::kFish], 0.0, 1.0) * (1.0 - 0.6 * g.econ.salt_met);
        }
        // Clay is everywhere a village settles, and best by water.
        case kPottery:
            return (g.way == Way::Farming ? 1.0 : g.way == Way::Herding ? 0.3 : 0.6) *
                   (y.river || y.lake_shore ? 1.0 : 0.75);
        // Fibre to hand, or wool, and cold winters to clothe.
        case kWeaving:
            return std::clamp(0.3 + economy::fiber_index(y.rain_mm, y.temp_c) + (g.way == Way::Herding ? 0.3 : 0.0) +
                                  (y.temp_c < 8.0 ? 0.2 : 0.0),
                              0.0, 1.0);
        case kCopperWork: {
            return metal_fit(share(g, economy::kCopper));
        }
        case kBronze: {
            const double alloy = std::min(share(g, economy::kCopper), std::max(share(g, economy::kLead), share(g, economy::kSulfur)));
            return metal_fit(alloy);
        }
        case kIronWork: {
            const double fe = share(g, economy::kIron);
            const bool fuel = share(g, economy::kCoal) > 0.0 || (g.econ.timber_met >= 0.8 && forest_at(y) >= 0.3);
            return fuel ? metal_fit(fe) : 0.0;
        }
        // Carts want open, level ground.
        case kWheel: {
            if (g.way == Way::Foraging) return 0.0;
            const double way = g.way == Way::Farming ? 1.0 : 0.8;
            return way * (1.0 - 0.6 * forest_at(y)) * (1.0 - std::clamp(x.world.slope_m_per_km(g.cell) / 25.0, 0.0, 0.8));
        }
        case kRoads: {
            const int32_t i = g.id >= 0 && g.id < static_cast<int32_t>(yr.at.size()) ? yr.at[static_cast<size_t>(g.id)] : -1;
            return g.way == Way::Farming && i >= 0 && yr.busy[static_cast<size_t>(i)] ? 1.0 : 0.0;
        }
        // Stone pays in a big village, more where timber is short or the ground is stony.
        case kMasonry:
            return g.way == Way::Farming && g.population >= 0.5 * kMasonryVillage
                       ? settled_size(g) * std::clamp(0.5 + 0.5 * (1.0 - forest_at(y)) + 0.3 * (1.0 - g.econ.timber_met), 0.0, 1.0)
                       : 0.0;
        case kTerraces:
            return g.way == Way::Farming && y.fields > 0.0 ? terrace_ground(x.world, g.cell) : 0.0;
    }
    return 0.0;
}

// What lets them practise what fits: hands enough for works, oxen for the plough.
double gate_of(Ctx &x, const Group &g, int p, size_t i, const Year &yr) {
    const uint32_t needs = requires_known(p);
    if ((g.culture.known & needs) != needs) return 0.0;
    switch (p) {
        case kCanals: return std::clamp((coordination_of(x.s, g.people) - kWorksFrom) / (kWorksFull - kWorksFrom), 0.0, 1.0);
        case kPlough: return yr.livestock[i] || g.culture.use[kPlough] >= kUsed ? 1.0 : 0.0;
        // A kiln needs fuel.
        case kPottery: return std::clamp(g.econ.timber_met + 2.0 * share(g, economy::kCoal), 0.0, 1.0);
        // Iron wants digging: miners who know how to follow a bed underground.
        case kIronWork:
            return g.culture.stone != 0 || g.culture.knows(kCanals) || g.culture.knows(kPlough) || g.culture.knows(kMasonry) ? 1.0 : 0.0;
        case kWheel: return yr.livestock[i] || g.culture.use[kPlough] >= kUsed || g.culture.use[kWheel] >= kUsed ? 1.0 : 0.0;
        // Roads and dressed stone take hands no single village gives.
        case kRoads: return std::clamp((coordination_of(x.s, g.people) - kWorksFrom) / (kWorksFull - kWorksFrom), 0.0, 1.0);
        case kMasonry: return std::clamp((coordination_of(x.s, g.people) - 0.1) / 0.3, 0.0, 1.0);
        default: return 1.0;
    }
}

// Why a practice went, in words.
std::string fade_words(Ctx &x, const Group &g, int p, double fit, double gate) {
    switch (p) {
        case kGranaries:
            return g.way == Way::Farming ? std::string("Their harvests come sure enough: raised stores aren't worth the timber.")
                                         : std::string("They no longer farm: there is little grain to keep.");
        case kCanals:
            if (fit <= 0.0) return "The villages that dug them left the river or its fields.";
            (void)gate;
            return "Too few hands work together any more to clear the ditches and mend the banks.";
        case kPlough: return "No oxen near: the herds that drew the plough are gone.";
        case kPalisades:
            return "No raid or war in " + thousands(kThreatYears) + " years: nobody mends the stakes, and they rot.";
        case kDrying:
            return g.econ.salt_met > 0.5 ? std::string("Salt now keeps their fish: the racks stand empty.")
                                         : std::string("Little fish comes in any more.");
        case kPottery: return "Their kilns went cold: no fuel to fire them.";
        case kWeaving: return "Little fibre or wool comes to the looms any more.";
        case kCopperWork: return "No copper comes to their smiths any more.";
        case kBronze: return "The second ore that made their bronze no longer comes.";
        case kIronWork: return "No iron, or no fuel to smelt it, comes to their smiths any more.";
        case kWheel: return "No oxen to draw the carts, or no open ground to roll them.";
        case kRoads:
            return gate <= 0.0 ? std::string("Too few hands work together any more to mend the roads.")
                               : std::string("Goods no longer pass along their ways: the roads grow over.");
        case kMasonry: return "Their great villages have shrunk: no one dresses stone any more.";
        case kTerraces: return "They no longer farm the hills.";
    }
    (void)x;
    return "";
}

// What taught a people a practice they worked out themselves, in words.
std::string invent_words(Ctx &x, const Group &g, int p) {
    const LandYield &y = x.world.land(g.cell);
    switch (p) {
        case kGranaries: return "Hungry years with grain rotting in the stores: they learned to keep it off the ground.";
        case kCanals:
            return std::string(y.floodplain > 0.0 ? "Floods drowned their fields and low rivers dried them" : "The river ran low when the fields were thirsty") +
                   "; enough villages now work together to dig.";
        case kPlough: return "Herders' oxen beside their fields, and more land than hands to work it.";
        case kPalisades: return "Raiders and war came to their villages.";
        case kDrying: return "Fish rotted before the lean season, and they had little salt to keep it.";
        case kPottery: return "Grain and food spoiled in baskets and pits: they learned to fire clay hard enough to keep it.";
        case kWeaving: return "Short of cloth and rope, they learned to set the threads on a frame.";
        case kCopperWork: return "Green stone in a kiln's heat ran as metal: their potters' fires taught them to smelt.";
        case kBronze: return "Copper smelted with a second ore came out harder: their smiths kept the mixture.";
        case kIronWork: return "Their smiths and miners worked the red rock in charcoal fires until it gave iron.";
        case kWheel: return "Loads carried far on backs and in sledges: a rolling log taught them the wheel.";
        case kRoads: return std::string("Goods pass along their ways every year, and enough villages work together to build a road.");
        case kMasonry: return "A great village short of timber: they learned to cut and set stone.";
        case kTerraces: return std::string(y.fields > 0.0 ? "Hungry years on thin hill soil" : "Thin hill soil") + ": they walled the slopes to hold it.";
    }
    return "";
}

std::string fits_words(Ctx &x, const Group &g, int p) {
    const LandYield &y = x.world.land(g.cell);
    switch (p) {
        case kGranaries: return "they farm dry land, where a bad year is never far";
        case kCanals: return y.floodplain > 0.0 ? "their fields lie on a river's floodplain" : "their fields lie by a river in dry country";
        case kPlough: return "they have fields to plough and oxen within reach";
        case kPalisades: return "raiders and war have come near them too";
        case kDrying: return "they live on fish and have little salt";
        case kPottery: return "they live settled, with clay and fuel to hand";
        case kWeaving: return "they have fibre or wool to spin";
        case kCopperWork: return "copper comes to them, and their kilns are hot enough";
        case kBronze: return "their smiths work copper, and a second ore comes to them";
        case kIronWork: return "iron and fuel come to them";
        case kWheel: return "they have oxen and open ground";
        case kRoads: return "goods pass along their ways, and their villages work together";
        case kMasonry: return "their village is great and stone is to hand";
        case kTerraces: return y.fields > 0.0 ? "they farm high or steep ground" : "they live on high ground";
    }
    return "";
}

void tell_practice(Ctx &x, People &pp, int p, const Group &g) {
    Society &s = x.s;
    PeopleCulture &c = pp.culture;
    c.practice_since[p] = x.now;
    const int32_t from = g.culture.from[p];
    const bool own = from < 0 || from == pp.id;
    c.learned_from[p] = own ? pp.id : from;
    // Their word for it: the givers' word where they understand them, else one of their own.
    if (c.word[p].empty()) {
        const PeopleCulture *giver = own ? nullptr : pc(s, from);
        if (giver && !giver->word[p].empty() && understanding(s, pp.id, from, x.now) >= kBorrowWord) {
            c.word[p] = giver->word[p];
            c.word_from[p] = giver->word_from[p] >= 0 ? giver->word_from[p] : from;
        } else {
            c.word[p] = coin_word(x.world.seed(), pp.id, p);
            c.word_from[p] = pp.id;
        }
    }
    static const char *verbs[kPractices] = {"build raised granaries", "dig canals and flood banks", "take up the plough",
                                            "raise palisades", "dry their fish on racks", "fire pots in kilns",
                                            "weave on looms", "work copper", "cast bronze", "smelt iron",
                                            "build carts", "build roads", "build in dressed stone", "terrace the hills"};
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Culture;
    e.title = sentence(who(x, pp.id)) + " " + verbs[p];
    e.text = "At " + town_in(g) + ": " + practice_does(p);
    std::string word = "They call it \"" + c.word[p] + "\"";
    if (c.word_from[p] >= 0 && c.word_from[p] != pp.id)
        word += ", " + who(x, c.word_from[p]) + "'s word";
    else if (!own)
        word += ", a word of their own: " + who(x, from) + "'s speech is strange to them";
    if (own) {
        e.cause = invent_words(x, g, p) + " " + word + ".";
    } else {
        e.cause = "They saw it among " + who(x, from) + ", along the ways their goods travel, and it suits them: " +
                  fits_words(x, g, p) + ". " + word + ".";
    }
    e.effect = practice_does(p);
    e.next = "Villages that trade with them may see it too, and take it up where it fits their land.";
    e.has_place = true;
    e.place = x.world.grid().center(g.cell);
    e.people = pp.id;
    // First of its kind: a capability they worked out themselves gets a voice
    // from the place, and the record can take the player there. It counts
    // against the season's few new voices (chronicles::kPerSeason).
    const auto said_now = std::count_if(s.voices.begin(), s.voices.end(), [&](const Voice &v) { return v.years == x.now; });
    // (Simulation Pace, path 3: an aggregate's villages keep the record, not a voice.)
    if (own && p >= kFirstPractices && said_now < chronicles::kPerSeason && !g.merged) {
        static const char *said[kPractices] = {
            "", "", "", "", "",
            "The pots from the new kiln ring when struck. The grain in them stays dry all winter.",
            "My mother's loom makes in a month the cloth we used to twist in a year.",
            "We put the green stone in the hottest kiln, and it ran out red. Copper: its edge bites the wood.",
            "Mix the ores, and the metal comes out hard as stone and bright as the sun.",
            "Iron from the red rock: an axe of it fells an oak in a morning.",
            "Two oxen and a cart carry what ten of us could, and it rolls all day.",
            "We laid stones along the way to the river villages: no more mud to the knees.",
            "This wall will stand when our grandchildren's grandchildren are old.",
            "We built the hill into steps, and the rain no longer carries the soil away.",
        };
        Voice v;
        v.id = s.next_voice++;
        v.years = x.now;
        v.people = pp.id;
        v.group = g.id;
        v.place = e.place;
        v.where = town(g);
        v.role = VoiceRole::Elder;
        v.topic = VoiceTopic::Trade;
        v.speaker = person_name(x.world.seed(), key_of(x.world.seed(), 0xCA9, static_cast<uint64_t>(g.id), static_cast<uint64_t>(p)));
        v.text = said[p];
        v.truth = e.text;
        e.next = v.text + "   /   " + v.speaker + ", an elder at " + town(g);
        s.voices.push_back(std::move(v));
        if (s.voices.size() > chronicles::kKept) s.voices.erase(s.voices.begin());
    }
    c.practice_record[p] = s.add(e).id;
    int peoples_using = 0;
    for (const People &op : s.peoples) peoples_using += op.culture.practice_since[p] >= 0.0;
    news::Event ev;
    ev.kind = kInterruptCulture;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = e.place;
    ev.group_id = g.id;
    ev.people_id = pp.id;
    ev.subkind = p;
    ev.place_name = town(g);
    ev.first = peoples_using <= 1 ? news::FirstScope::World : news::FirstScope::People;
    notify_event(x, std::move(ev));
}

void tell_fade(Ctx &x, People &pp, int p, const std::string &why, const Vec3 &where) {
    PeopleCulture &c = pp.culture;
    static const char *what[kPractices] = {"granaries", "canals", "ploughs", "palisades", "drying racks", "kilns",
                                           "looms", "copper smithies", "bronze foundries", "iron smithies", "carts",
                                           "roads", "stone works", "terraces"};
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Culture;
    e.title = "The " + std::string(what[p]) + " of " + who(x, pp.id) + " fall out of use";
    e.text = "Since year " + thousands(year_number(x, c.practice_since[p])) + " their villages used " + practice_name(p) +
             "; now none does to speak of.";
    e.cause = why;
    e.effect = "They still know how: should the need come back, it comes back faster than it came.";
    e.has_place = true;
    e.place = where;
    e.people = pp.id;
    e.cause_record = c.practice_record[p];
    if (x.now - c.practice_faded[p] >= kRetellYears) x.s.add(e);
    c.practice_since[p] = -1.0;
    c.practice_faded[p] = x.now;
}

void tell_belief(Ctx &x, People &pp, int b, bool held) {
    static const char *why[kBeliefs] = {
        "Floods that drowned their fields, lived through, year after year: the river feeds them and takes from them.",
        "Hungry years, remembered by every family: what the store holds is life.",
        "Food that came from strangers when they went short: those who come in peace are to be fed.",
        "Their dead in raids and war: the dead are owed, and their killers remembered.",
    };
    static const char *said[kBeliefs] = {
        "\"The river gives and takes\": they keep its banks together, and what it takes, they take back.",
        "\"The lean years are remembered\": no one eats the seed, and the stores are never left low.",
        "\"The guest is fed\": a stranger who comes in peace eats at the fire.",
        "\"The dead of the war are owed\": the names of the dead are kept, and so are the names of those who killed them.",
    };
    PeopleCulture &c = pp.culture;
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Culture;
    e.has_place = true;
    e.place = pp.home;
    e.people = pp.id;
    if (held) {
        c.belief_since[b] = x.now;
        e.title = sentence(who(x, pp.id)) + ": " + belief_name(b);
        e.text = said[b];
        e.cause = why[b];
        e.effect = belief_does(b);
        e.next = "It lasts while life keeps teaching it; when nothing renews it, it fades over generations.";
        c.belief_record[b] = x.s.add(e).id;
    } else {
        e.title = sentence(who(x, pp.id)) + " forget: " + belief_name(b);
        e.text = "Few tell it now; the young have not lived what made it.";
        e.cause = "Nothing has renewed it for generations.";
        e.cause_record = c.belief_record[b];
        x.s.add(e);
        c.belief_since[b] = -1.0;
    }
}

}  // namespace

void yearly_culture(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    if (s.groups.empty()) return;
    Year yr;
    yr.at.assign(static_cast<size_t>(std::max(0, s.next_group)), -1);
    for (size_t i = 0; i < s.groups.size(); ++i)
        if (s.groups[i].id >= 0 && s.groups[i].id < s.next_group) yr.at[static_cast<size_t>(s.groups[i].id)] = static_cast<int32_t>(i);
    auto group_at = [&](int32_t id) -> Group * {
        if (id < 0 || id >= static_cast<int32_t>(yr.at.size()) || yr.at[id] < 0) return nullptr;
        return &s.groups[static_cast<size_t>(yr.at[id])];
    };
    // Goods that passed along the links this year.
    for (const Route &r : s.routes) {
        if (!r.open || r.arrived <= 0.0) continue;
        for (size_t k = 1; k < r.hops.size(); ++k)
            yr.traded.insert({std::min(r.hops[k - 1], r.hops[k]), std::max(r.hops[k - 1], r.hops[k])});
        const Group *a = group_at(r.from), *b = group_at(r.to);
        if (a && b && a->people != b->people)
            yr.peoples_traded.insert({std::min(a->people, b->people), std::max(a->people, b->people)});
    }
    // Who is threatened: the last raid or war each people lived through.
    for (const Contact &c : s.contacts) {
        double last = c.war ? x.now : std::max(c.war_ended_years, c.raids > 0 ? c.last_raid_years : -1e9);
        const double t = std::clamp(1.0 - (x.now - last) / kThreatYears, 0.0, 1.0);
        for (const int32_t p : {c.a, c.b}) yr.threat[p] = std::max(yr.threat[p], t);
    }
    // Open links, and oxen within reach of each village.
    struct Edge {
        size_t a, b;
        bool traded;
        const TradeLink *link;
    };
    std::vector<Edge> edges;
    yr.livestock.assign(s.groups.size(), 0);
    yr.border.assign(s.groups.size(), 0);
    yr.busy.assign(s.groups.size(), 0);
    for (size_t i = 0; i < s.groups.size(); ++i)
        yr.livestock[i] = s.groups[i].way == Way::Herding || s.groups[i].econ.year.in[economy::kLivestock] > 0.0;
    for (const TradeLink &l : s.links) {
        Group *a = group_at(l.a), *b = group_at(l.b);
        if (!a || !b) continue;
        const size_t ia = static_cast<size_t>(a - s.groups.data()), ib = static_cast<size_t>(b - s.groups.data());
        if (a->people != b->people) yr.border[ia] = yr.border[ib] = 1;  // open or closed: the border is there
        if (!link_closed(x, l, &yr.at).empty()) continue;
        edges.push_back({ia, ib, yr.traded.count({std::min(l.a, l.b), std::max(l.a, l.b)}) > 0, &l});
        if (edges.back().traded && l.land > 0.0 && a->people == b->people) yr.busy[ia] = yr.busy[ib] = 1;
        if (a->way == Way::Herding) yr.livestock[ib] = 1;
        if (b->way == Way::Herding) yr.livestock[ia] = 1;
    }

    // Experience: what this year's trouble taught each village.
    // Before the first village: bands and camps are not villages. They accumulate no need, learn
    // and give up no practice and build no works; they keep the habits they had, and their
    // people's beliefs.
    for (size_t i = 0; i < s.groups.size(); ++i) {
        Group &g = s.groups[i];
        if (g.survival.mobile()) continue;
        GroupCulture &gc = g.culture;
        const LandYield &y = world.land(g.cell);
        const double n = std::max(1.0, g.population);
        for (float &v : gc.need) v *= static_cast<float>(kNeedDecay);
        if (g.way == Way::Farming && g.econ.hungry_year)
            gc.need[kGranaries] += static_cast<float>((0.35 + 1.5 * g.econ.year.spoiled[economy::kGrain] / n) *
                                                      (1.0 + belief_of(s, g.people, kLeanYears)));
        if (g.way == Way::Farming && y.river)
            gc.need[kCanals] += static_cast<float>(1.5 * (g.harvest_flood + g.harvest_dry) * (1.0 + belief_of(s, g.people, kRiverGives)));
        // Oxen near, and land their hands can't work: a plough would open it.
        if (g.way == Way::Farming && yr.livestock[i])
            gc.need[kPlough] += static_cast<float>(0.2 + 0.8 * std::max(0.0, 1.0 - crowding(world, g)));
        if (x.now - g.raided_years < 1.01) gc.need[kPalisades] += 0.2f;  // (the raid itself added more)
        if (fit_of(x, g, kDrying, yr) > 0.0) gc.need[kDrying] += static_cast<float>(4.0 * g.econ.year.spoiled[economy::kFish] / n);
        // Capabilities You Can See: what each new capability's need grows from.
        gc.need[kPottery] += static_cast<float>(2.0 * (g.econ.year.spoiled[economy::kGrain] + g.econ.year.spoiled[economy::kWild]) / n);
        gc.need[kWeaving] += static_cast<float>(1.2 * (1.0 - g.econ.fiber_met) + (y.temp_c < 5.0 ? 0.1 : 0.0));
        gc.need[kCopperWork] += static_cast<float>(0.3 * share(g, economy::kCopper));
        gc.need[kBronze] += static_cast<float>(0.3 * g.culture.use[kCopperWork] *
                                               std::min(share(g, economy::kCopper), std::max(share(g, economy::kLead), share(g, economy::kSulfur))) * 2.0);
        gc.need[kIronWork] += static_cast<float>(0.3 * share(g, economy::kIron));
        {
            double sent = 0.0;
            for (int k = 0; k < economy::kTradeGoods; ++k) sent += g.econ.last.out[k];
            gc.need[kWheel] += static_cast<float>(std::min(0.3, 3.0 * sent / n) + (yr.livestock[i] && g.way == Way::Farming ? 0.05 : 0.0));
        }
        if (yr.busy[i]) gc.need[kRoads] += static_cast<float>(0.3 * (0.3 + coordination_of(s, g.people)));
        if (g.way == Way::Farming && g.population >= 0.5 * kMasonryVillage)
            gc.need[kMasonry] += static_cast<float>(settled_size(g) * (0.3 * (1.0 - g.econ.timber_met) + 0.1 * (1.0 - forest_at(y))));
        if (g.way == Way::Farming) {
            const double ground = terrace_ground(world, g.cell);
            gc.need[kTerraces] += static_cast<float>(ground * (0.4 * std::clamp(crowding(world, g) - 0.8, 0.0, 1.0) + (g.econ.hungry_year ? 0.3 : 0.0)));
        }
        for (float &v : gc.need) v = std::min(v, 5.0f);
    }
    // Hearing: a year of a neighbour's practice along an open link.
    std::map<std::pair<int32_t, int32_t>, double> under;
    for (const Edge &e : edges) {
        Group &a = s.groups[e.a], &b = s.groups[e.b];
        double u = 1.0;
        if (a.people != b.people) {
            const auto key = std::make_pair(std::min(a.people, b.people), std::max(a.people, b.people));
            auto it = under.find(key);
            if (it == under.end()) it = under.emplace(key, understanding(s, a.people, b.people, x.now)).first;
            u = it->second;
        }
        const double rate = (kHearBase + (e.traded ? kHearTrade : 0.0)) * (0.3 + 0.7 * u);
        for (int dir = 0; dir < 2; ++dir) {
            const Group &giver = dir == 0 ? a : b;
            Group &taker = dir == 0 ? b : a;
            for (int p = 0; p < kPractices; ++p) {
                if (!giver.culture.uses(p) || taker.culture.knows(p)) continue;
                taker.culture.heard[p] = f01(taker.culture.heard[p] + rate * giver.culture.use[p]);
                if (taker.culture.heard[p] >= 1.0f) {
                    taker.culture.known |= 1u << p;
                    taker.culture.from[p] = giver.people != taker.people ? giver.people : giver.culture.from[p];
                }
            }
        }
    }
    // Working it out themselves, taking it up, letting it go.
    for (size_t i = 0; i < s.groups.size(); ++i) {
        Group &g = s.groups[i];
        if (g.survival.mobile()) continue;
        GroupCulture &gc = g.culture;
        const LandYield &y = world.land(g.cell);
        for (int p = 0; p < kPractices; ++p) {
            const double fit = fit_of(x, g, p, yr);
            const double gate = gate_of(x, g, p, i, yr);
            const uint32_t rests_on = requires_known(p);
            if (!gc.knows(p) && fit > 0.2 && (gc.known & rests_on) == rests_on) {
                const double threshold = kInvent + 0.5 * unit(key_of(world.seed(), 0xC1A, static_cast<uint64_t>(g.id), static_cast<uint64_t>(p)));
                if (gc.need[p] >= threshold) {
                    gc.known |= 1u << p;
                    gc.from[p] = g.people;
                    gc.heard[p] = 1.0f;
                }
            }
            const double target = gc.knows(p) ? fit * gate : 0.0;
            const float before = gc.use[p];
            if (gc.use[p] < target)
                gc.use[p] = f01(std::min(target, gc.use[p] + kAdoptPerYear + kNeedSpeedsUp * std::min(1.0, static_cast<double>(gc.need[p]))));
            else
                gc.use[p] = f01(std::max(target, gc.use[p] - kFadePerYear * (p == kPalisades ? 1.5 : 1.0)));
            // Built of what the land gives: stone where timber is short.
            if (before < 0.01f && gc.use[p] >= 0.01f && (p == kPalisades || p == kGranaries)) {
                const bool short_of_timber = y.forest < 0.25 || g.econ.timber_met < 0.6;
                if (short_of_timber) gc.stone |= 1u << p;
                else gc.stone &= ~(1u << p);
            }
        }
        // Where each capability was first used: the knowledge view's fronts.
        if (g.cell >= 0 && g.cell < world.grid().cell_count()) {
            const std::vector<uint16_t> &bits = first_use_bits(s, world.grid().cell_count());
            for (int p = 0; p < kPractices; ++p) {
                if (!gc.uses(p) || ((bits[static_cast<size_t>(g.cell)] >> p) & 1u) || s.first_uses.size() >= Society::kMaxFirstUses) continue;
                s.first_uses.push_back({g.cell, g.people, static_cast<int16_t>(p), static_cast<float>(x.now)});
                s.first_use_bits[static_cast<size_t>(g.cell)] |= static_cast<uint16_t>(1u << p);
                s.first_use_bits_count = s.first_uses.size();
            }
        }
        // Palisades take timber to keep.
        if (gc.use[kPalisades] > 0.0f && !((gc.stone >> kPalisades) & 1u)) {
            const double want = kPalisadeTimber * economy::kNeedTimber * g.population * gc.use[kPalisades];
            const double take = std::min(want, g.econ.stock[economy::kTimber]);
            g.econ.stock[economy::kTimber] -= take;
            g.econ.year.used[economy::kTimber] += take;
        }
    }

    // Roads: villages of one people that both build roads lay one along the
    // busy way between them, a few dozen cells a year at most for each people.
    {
        const int cells = world.grid().cell_count();
        if (s.road_at.size() != static_cast<size_t>(cells) || s.road_at_count != s.roads.size()) {
            s.road_at.assign(static_cast<size_t>(cells), 0);
            for (const Society::Road &r : s.roads) s.road_at[static_cast<size_t>(r.cell)] = 1;
            s.road_at_count = s.roads.size();
        }
        std::map<int32_t, int> laid;
        for (const Edge &e : edges) {
            const Group &a = s.groups[e.a], &b = s.groups[e.b];
            if (!e.traded || a.people != b.people || !a.culture.uses(kRoads) || !b.culture.uses(kRoads)) continue;
            const TradeLink &l = *e.link;
            int &n = laid[a.people];
            for (size_t k = 0; k < l.path.size() && n < kRoadCellsPerYear; ++k) {
                const int32_t c = l.path[k];
                // Over land only: a road ends at the water.
                const bool land_step = (k < l.modes.size() && l.modes[k] == TravelMode::Land) ||
                                       (k > 0 && k - 1 < l.modes.size() && l.modes[k - 1] == TravelMode::Land);
                if (c < 0 || c >= cells || !land_step || s.road_at[static_cast<size_t>(c)]) continue;
                s.road_at[static_cast<size_t>(c)] = 1;
                s.roads.push_back({c, a.people, static_cast<float>(x.now)});
                s.road_at_count = s.roads.size();
                ++n;
            }
        }
        sync_roads(s, world);
    }

    // Each people: what its villages practise, believe, and how they coordinate.
    for (People &pp : s.peoples) {
        PeopleCulture &c = pp.culture;
        double pop = 0.0, farm = 0.0, flooded = 0.0, hungry = 0.0, guest = 0.0, shared = 0.0, works = 0.0, foreign = 0.0;
        int villages = 0;
        Group *big = nullptr;
        for (Group &g : s.groups) {
            if (g.people != pp.id || g.survival.mobile()) continue;  // villages only (bands and camps aren't)
            ++villages;
            pop += g.population;
            const LandYield &y = world.land(g.cell);
            if (g.way == Way::Farming) farm += g.population;
            if (g.way == Way::Farming && y.river && g.harvest_flood > 0.12) flooded += g.population;
            if (g.econ.hungry_year) hungry += g.population;
            works += g.population * g.culture.use[kCanals];
            if (g.apart_since < 0.0 && (!big || g.population > big->population)) big = &g;
        }
        if (villages == 0 || pop <= 0.0) continue;
        for (const Route &r : s.routes) {
            if (r.arrived <= 0.0) continue;
            const Group *from = group_at(r.from), *to = group_at(r.to);
            if (!from || !to || to->people != pp.id) continue;
            const bool food = economy::is_food(r.good);
            if (from->people == pp.id) {
                if (food) shared += r.arrived;
            } else {
                foreign += r.arrived;
                if (food && (to->econ.hungry_year || to->fed_at_harvest < 0.9)) guest += to->population;
            }
        }
        guest = std::min(guest, pop);
        const double settled = farm / pop;

        // Practices: the record tells of the first use, and of the last.
        for (int p = 0; p < kPractices; ++p) {
            const Group *best = nullptr;
            for (const Group &g : s.groups)
                if (g.people == pp.id && !g.survival.mobile() && (!best || g.culture.use[p] > best->culture.use[p])) best = &g;
            if (!best) continue;
            if (c.practice_since[p] < 0.0 && best->culture.use[p] >= kUsed) {
                if (x.now - c.practice_faded[p] < kRetellYears) {
                    c.practice_since[p] = x.now;  // back again soon after it went: the map shows it, the record has told it
                    continue;
                }
                tell_practice(x, pp, p, *best);
            } else if (c.practice_since[p] >= 0.0 && best->culture.use[p] < kFaded) {
                const size_t bi = static_cast<size_t>(best - s.groups.data());
                tell_fade(x, pp, p, fade_words(x, *best, p, fit_of(x, *best, p, yr), gate_of(x, *best, p, bi, yr)),
                          world.grid().center(best->cell));
            }
        }

        // Beliefs: what they lived through renews them; nothing renews them, they fade.
        const double gain[kBeliefs] = {0.15 * flooded / pop, 0.12 * hungry / pop, 0.25 * guest / pop,
                                       std::min(0.4, 10.0 * c.dead_year / pop)};
        for (int b = 0; b < kBeliefs; ++b) {
            const double was = c.belief[b];
            c.belief[b] = f01(was * kBeliefKeep - kBeliefFades + gain[b]);
            if (c.belief_since[b] < 0.0 && c.belief[b] >= kBeliefHeld) tell_belief(x, pp, b, true);
            else if (c.belief_since[b] >= 0.0 && c.belief[b] < 0.15f) tell_belief(x, pp, b, false);
        }
        c.dead_year = 0.0;

        // Political organization: what their life asks of them.
        double war_recent = 0.0;
        for (const Contact &ct : s.contacts)
            if (ct.a == pp.id || ct.b == pp.id)
                war_recent = std::max(war_recent, ct.war ? 1.0 : std::clamp(1.0 - (x.now - ct.war_ended_years) / kWarMemoryYears, 0.0, 1.0));
        const double share = std::clamp(8.0 * shared / pop, 0.0, 1.0);
        const double canals = works / pop;
        const double trade = std::clamp(4.0 * foreign / pop, 0.0, 1.0);
        double coord = villages < 2 ? 0.1 * settled
                                    : 0.05 + 0.3 * settled + 0.25 * share + 0.2 * canals + 0.15 * war_recent +
                                          0.1 * c.belief[kRiverGives];
        double hier = (0.3 * std::clamp((big ? big->population : 0.0) / 2500.0, 0.0, 1.0) + 0.25 * canals +
                       0.25 * war_recent + 0.1 * trade + 0.1 * c.belief[kWarDead]) *
                          (0.4 + 0.6 * settled) -
                      0.3 * std::min(1.0, c.tension);
        coord = std::clamp(coord, 0.0, 1.0);
        hier = std::clamp(hier, 0.0, 1.0);
        c.coordination += std::clamp(coord - c.coordination, -kCoordStep, kCoordStep);
        c.hierarchy += std::clamp(hier - c.hierarchy, -kHierDown, kHierUp);
        // The strongest reasons, in words.
        std::vector<std::pair<double, std::string>> why = {
            {0.3 * settled, "settled farming villages"},
            {0.25 * share, "food shared between their villages"},
            {0.2 * canals + 0.25 * canals, "canals dug together"},
            {0.15 * war_recent + 0.25 * war_recent, "war"},
            {0.1 * trade, "trade with other peoples"},
            {0.3 * std::clamp((big ? big->population : 0.0) / 2500.0, 0.0, 1.0), "a great village at " + (big ? town_in(*big) : std::string("their heart"))},
        };
        std::sort(why.begin(), why.end(), [](const auto &l, const auto &r) { return l.first > r.first; });
        const Polity was = c.polity;
        Polity now = was;
        if (c.coordination < kEldersFrom - (was != Polity::Bands ? kPolityHold : 0.0)) now = Polity::Bands;
        else if (c.hierarchy >= kChiefsFrom - (was == Polity::Chiefs ? kPolityHold : 0.0) &&
                 c.coordination >= kChiefsCoordination - (was == Polity::Chiefs ? kPolityHold : 0.0) && big)
            now = Polity::Chiefs;
        else now = Polity::Elders;
        if (now == Polity::Chiefs) {
            const Group *seat = group_at(c.seat);
            if (!seat || seat->people != pp.id || seat->apart_since >= 0.0 || seat->survival.mobile() ||
                seat->population < 0.6 * big->population)
                c.seat = big->id;
        } else {
            c.seat = -1;
        }
        if (now != was) {
            const std::string reasons = why[0].second + (why[1].first > 0.02 ? " and " + why[1].second : "");
            c.polity = now;
            c.polity_since = x.now;
            c.polity_why = reasons;
            const Group *seat = group_at(c.seat);
            RecordEntry e;
            e.years = x.now;
            e.kind = RecordKind::Culture;
            e.has_place = true;
            e.place = seat ? world.grid().center(seat->cell) : (big ? world.grid().center(big->cell) : pp.home);
            e.people = pp.id;
            e.cause_record = c.polity_record;
            if (now == Polity::Chiefs) {
                e.title = sentence(who(x, pp.id)) + " follow a chief at " + (seat ? town(*seat) : std::string("their heart"));
                e.text = "One man at " + (seat ? town_in(*seat) : std::string("their greatest village")) +
                         " now decides for the villages around: a great hall stands there.";
                e.cause = "What their life asks of them: " + reasons + ".";
                e.effect = "Every village within " + thousands(kSeatReach) + " days gives him a share of its harvest; in lean seasons he gives it to the hungry. "
                           "He can gather hands for works no council could, and musters more of them for war, away from the fields.";
                e.next = "Far or hungry villages resent his share; a lost war can unseat him.";
            } else if (now == Polity::Elders) {
                e.title = sentence(who(x, pp.id)) + (was == Polity::Chiefs ? " turn from their chief" : " meet in councils");
                e.text = was == Polity::Chiefs ? "No one man decides for them now: each village's elders meet, as before the chief."
                                               : "The elders of their villages meet to decide together what no village can do alone.";
                e.cause = was == Polity::Chiefs
                              ? "The chief lost his hold: " +
                                    (c.tension > 0.5    ? std::string("his villages refused his share")
                                     : war_recent < 0.3 ? std::string("the wars that made the chiefs are a lifetime past")
                                                        : std::string("without works to dig together, the villages need no one man to decide")) +
                                    "."
                              : "What their life asks of them: " + reasons + ".";
                e.effect = "They can share food between villages and dig canals together; no one takes a share of every harvest.";
            } else {
                e.title = sentence(who(x, pp.id)) + " live in bands again";
                e.text = "Each village goes its own way: no council meets.";
                e.cause = "What held them together has gone.";
                e.effect = "No works dug together; each village keeps its own.";
            }
            c.polity_record = x.s.add(e).id;
            news::Event ev;
            ev.kind = kInterruptCulture;
            ev.text = e.title;
            ev.has_place = true;
            ev.place = e.place;
            ev.people_id = pp.id;
            ev.first = news::FirstScope::People;
            notify_event(x, std::move(ev));
        }

        // The chief's share, and the resentment it breeds.
        for (Group &g : s.groups)
            if (g.people == pp.id) {
                g.culture.tribute = 0.0;
                g.culture.seat_days = -1.0;
                g.culture.given = 0.0;
            }
        c.tension *= 0.85;
        if (c.polity == Polity::Chiefs) {
            Group *seat = group_at(c.seat);
            if (seat) {
                seat->culture.seat_days = 0.0;
                world.search({seat->cell}, kSeatReach);
                double hungry_paying = 0.0, far = 0.0;
                for (Group &g : s.groups) {
                    if (g.people != pp.id || g.id == seat->id || g.apart_since >= 0.0 || g.survival.mobile()) continue;
                    const double d = world.searched_cost(g.cell);
                    if (!(d <= kSeatReach)) continue;
                    g.culture.seat_days = d;
                    const double base = g.way == Way::Farming ? g.last_harvest : 0.25 * g.stores;
                    g.culture.tribute = move_food(g, *seat, kTribute * base);
                    if (g.econ.hungry_year) hungry_paying += g.population;
                    if (d > 0.7 * kSeatReach) far += g.population;
                }
                c.tension += 0.6 * hungry_paying / pop + 0.1 * far / pop;
                if (c.tension >= kTensionBreaks) {
                    c.hierarchy = std::max(0.0, c.hierarchy - 0.25);
                    c.tension = 0.4;
                    RecordEntry e;
                    e.years = x.now;
                    e.kind = RecordKind::Culture;
                    e.title = "The villages of " + who(x, pp.id) + " refuse the chief's share";
                    e.text = "Villages that went hungry while they fed the stores at " + town_in(*seat) + " keep their harvests.";
                    e.cause = "His share was taken in hungry years, and from villages far from his hall.";
                    e.effect = "The chief's hold weakens: without his share, he cannot feed the hungry or call the hands.";
                    e.has_place = true;
                    e.place = world.grid().center(seat->cell);
                    e.people = pp.id;
                    e.cause_record = c.polity_record;
                    x.s.add(e);
                }
            }
        }
        c.war_lost += c.war_lost_year;
        c.war_lost_year = 0.0;
        for (Group &g : s.groups)
            if (g.people == pp.id) g.culture.war_lost = 0.0;
    }

    // Hospitality spreads with trade; speech parts and meets.
    for (Contact &ct : s.contacts) {
        People *pa = s.people_of(ct.a), *pb = s.people_of(ct.b);
        if (!pa || !pb) continue;
        const bool traded = ct.current && !ct.war && yr.peoples_traded.count({ct.a, ct.b}) > 0;
        ContactCulture &cc = ct.culture;
        cc.familiar = std::clamp(cc.familiar + (traded ? kFamiliarPerYear : ct.current && !ct.war ? 0.0 : -kFamiliarFade), 0.0, 1.0);
        cc.grudge_a *= 0.98;
        cc.grudge_b *= 0.98;
        const double u = understanding(s, ct.a, ct.b, x.now);
        if (traded) {
            float &ga = pa->culture.belief[kGuestRight], &gb = pb->culture.belief[kGuestRight];
            const float da = gb > ga ? f01(kGuestSpread * u * (gb - ga) / std::max(0.05f, gb)) : 0.0f;
            const float db = ga > gb ? f01(kGuestSpread * u * (ga - gb) / std::max(0.05f, ga)) : 0.0f;
            ga = f01(ga + da);
            gb = f01(gb + db);
        }
        const double apart = speech_apart(s, ct.a, ct.b, x.now);
        if (apart >= kParted && cc.parted_record < 0) {
            RecordEntry e;
            e.years = x.now;
            e.kind = RecordKind::Culture;
            e.title = "Two tongues: " + who(x, ct.a) + " and " + who(x, ct.b);
            e.text = "Their speech has drifted so far apart that " + who(x, ct.a) + " and " + who(x, ct.b) +
                     " no longer understand each other without go-betweens.";
            e.cause = "Generations apart: speech changes a little in every generation, and differently in each place.";
            e.effect = "What one people knows reaches the other more slowly; a thing taken up from them gets a new name.";
            e.next = cc.familiar > 0.3 ? "Traders between them still speak each other's tongue." : "Trade between them would breed go-betweens.";
            e.has_place = true;
            e.place = pb->home;
            e.people = ct.b;
            cc.parted_record = s.add(e).id;
        }
        if (cc.familiar >= 0.5 && cc.familiar_record < 0) {
            RecordEntry e;
            e.years = x.now;
            e.kind = RecordKind::Culture;
            e.title = "Go-betweens: " + who(x, ct.a) + " and " + who(x, ct.b);
            e.text = "Traders of " + who(x, ct.a) + " and " + who(x, ct.b) + " speak each other's tongue; " +
                     "words for goods pass between them.";
            e.cause = "Years of trade along the same ways.";
            e.effect = "Ideas pass between them more readily, and keep their names; each people keeps its own speech.";
            e.has_place = true;
            e.place = pa->home;
            e.people = ct.a;
            cc.familiar_record = s.add(e).id;
        }
    }
}

}  // namespace detail

}  // namespace societas
