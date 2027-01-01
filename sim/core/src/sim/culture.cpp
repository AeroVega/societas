// Knowledge travels: practices, language, belief and political organization.
// See sim/culture.h for the rules and their facts.
#include "societas/sim/culture.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "societas/sim/eon.h"
#include "societas/util/rng.h"
#include "societas/util/thread_scratch.h"
#include "culture_web.h"
#include "society_internal.h"

namespace societas {

using namespace detail;

namespace culture {

namespace {
const web::Entry *entry(int p) { return p >= 0 && p < kPractices ? &web::kWeb[p] : nullptr; }

// What a village can do: what it knows, and the best of each means its crafts give.
struct Able {
    Known known;
    std::array<float, web::kMeans> means{};
};

// `least`: the means of crafts used at least this much (0: of all they know).
Able able_of(const GroupCulture &g, float least) {
    Able a;
    a.known = g.known;
    for (int p = 0; p < kPractices; ++p) {
        const web::Entry &e = web::kWeb[p];
        if (e.gives_n == 0 || !g.knows(p) || g.use[static_cast<size_t>(p)] < least) continue;
        for (int k = 0; k < e.gives_n; ++k) {
            float &m = a.means[static_cast<size_t>(e.gives[k].what)];
            m = std::max(m, e.gives[k].weight);
        }
    }
    return a;
}

bool met(const web::Need &n, const Able &a) {
    for (int k = 0; k < n.n; ++k) {
        const web::Either &t = n.any[k];
        if (t.what < 0 ? a.known[static_cast<size_t>(-1 - t.what)] : a.means[static_cast<size_t>(t.what)] + 1e-6f >= t.level) return true;
    }
    return false;
}

bool all_met(const web::Need *needs, int n, const Able &a) {
    for (int k = 0; k < n; ++k)
        if (!met(needs[k], a)) return false;
    return true;
}

// Whether they have all it rests on, by some route.
bool can_know(const web::Entry &e, const Able &a) {
    if (!all_met(e.needs, e.needs_n, a)) return false;
    for (int k = 0; k < e.routes_n; ++k)
        if (all_met(e.routes[k].needs, e.routes[k].needs_n, a)) return true;
    return false;
}

std::string need_words(const web::Need &n) {
    std::string out;
    for (int k = 0; k < n.n; ++k) {
        const web::Either &t = n.any[k];
        const char *w = t.what < 0 ? practice_name(-1 - t.what)
                                   : (t.what < web::kMeans ? web::kMeansWords[t.what] : "");
        if (w && *w) out += (out.empty() ? "" : " or ") + std::string(w);
    }
    return out;
}
}  // namespace

void put_known(ByteWriter &w, const Known &k) {
    w.put(static_cast<uint16_t>(k.size()));
    for (size_t at = 0; at < k.size(); at += 8) {
        uint8_t byte = 0;
        for (size_t b = 0; b < 8 && at + b < k.size(); ++b) byte |= static_cast<uint8_t>(k[at + b] << b);
        w.put(byte);
    }
}

bool get_known(ByteReader &r, Known &k) {
    uint16_t n = 0;
    if (!r.get(n) || n > 4096) return false;
    k.reset();
    for (size_t at = 0; at < n; at += 8) {
        uint8_t byte = 0;
        if (!r.get(byte)) return false;
        for (size_t b = 0; b < 8 && at + b < k.size(); ++b) k[at + b] = (byte >> b) & 1u;
    }
    return true;
}

const char *practice_name(int p) { return entry(p) ? entry(p)->name : ""; }
const char *practice_short(int p) { return entry(p) ? entry(p)->short_name : ""; }
const char *practice_does(int p) { return entry(p) ? entry(p)->does : ""; }
const char *practice_fits(int p) { return entry(p) ? entry(p)->fits : ""; }

const char *route_by(int p, uint8_t route) {
    if (!entry(p) || entry(p)->routes_n == 0) return "";
    return entry(p)->routes[route < entry(p)->routes_n ? route : 0].by;
}

const char *signal_words(uint8_t sig) { return sig < web::kSignals ? web::kSignalInfo[sig].words : ""; }

std::string lapse_words(int p, uint8_t against) {
    if (!entry(p)) return "";
    const web::Entry &e = *entry(p);
    const Against why = static_cast<Against>(against);
    if (why == Against::Rests) return "What it rests on has gone out of use too.";
    const char *words = why <= Against::Hands ? e.lapse[static_cast<size_t>(why)] : "";
    return *words ? words : e.lapse[static_cast<size_t>(Against::Hands)];
}

int practice_named(const std::string &id) {
    for (int p = 0; p < kPractices; ++p)
        if (id == web::kWeb[p].id) return p;
    return -1;
}

std::string why_not(int p, uint8_t against) {
    if (!entry(p)) return "";
    // What it is worth doing for, or takes, that they lack, in the web's own words.
    auto lacking = [&](Against kind) {
        std::string out;
        auto add = [&](int signal) {
            const web::SignalInfo &s = web::kSignalInfo[signal];
            if (s.lack == kind) out += (out.empty() ? "" : ", or ") + std::string(s.words);
        };
        for (int k = 0; k < entry(p)->uses_n; ++k) add(entry(p)->uses[k].what);
        for (int k = 0; k < entry(p)->asks_n; ++k) add(entry(p)->asks[k]);
        return out;
    };
    switch (static_cast<Against>(against)) {
        case Against::Land: return "It is worth little here: it wants " + lacking(Against::Land) + ".";
        case Against::Material: return "They lack what it takes: " + lacking(Against::Material) + ".";
        case Against::Accord: return "It takes " + lacking(Against::Accord) + ".";
        case Against::Hands: return "Their hands are full: other work suits them better.";
        case Against::Rests: return "It rests on something they no longer do.";
        case Against::None:
        case Against::Unknown: break;
    }
    return "";
}

std::string pushed_by(int p, uint8_t route) {
    if (!entry(p) || entry(p)->routes_n == 0) return "";
    const web::Route &r = entry(p)->routes[route < entry(p)->routes_n ? route : 0];
    return web::kSignalInfo[r.push[0].what].words;
}

std::string why_not(int p, const GroupCulture &g) {
    if (!entry(p) || g.uses(p)) return "";
    const uint8_t against = g.against[static_cast<size_t>(p)];
    if (against == static_cast<uint8_t>(Against::Rests)) {
        const web::Entry &e = *entry(p);
        const Able able = able_of(g, static_cast<float>(kUsed));
        std::string missing;
        auto check = [&](const web::Need *needs, int n) {
            for (int k = 0; k < n; ++k)
                if (!met(needs[k], able)) {
                    const std::string w = need_words(needs[k]);
                    if (!w.empty()) missing += (missing.empty() ? "" : " and ") + w;
                }
        };
        check(e.needs, e.needs_n);
        if (missing.empty() && e.routes_n > 0) {
            bool any_route = false;
            for (int k = 0; k < e.routes_n; ++k)
                if (all_met(e.routes[k].needs, e.routes[k].needs_n, able)) any_route = true;
            if (!any_route) check(e.routes[0].needs, e.routes[0].needs_n);
        }
        if (!missing.empty()) return "It rests on " + missing + ", which they do not have here.";
        return why_not(p, against);
    }
    if (against != static_cast<uint8_t>(Against::Hands)) return why_not(p, against);
    std::vector<int> work;
    for (int q = 0; q < kPractices; ++q)
        if (q != p && g.uses(q)) work.push_back(q);
    // The three that take the most hands say enough.
    std::stable_sort(work.begin(), work.end(), [&](int a, int b) {
        return web::kWeb[a].hands * g.use[static_cast<size_t>(a)] > web::kWeb[b].hands * g.use[static_cast<size_t>(b)];
    });
    if (work.empty()) return why_not(p, against);
    work.resize(std::min<size_t>(work.size(), 3));
    std::string names;
    for (size_t k = 0; k < work.size(); ++k)
        names += std::string(k == 0 ? "" : k + 1 == work.size() ? " and " : ", ") + practice_short(work[k]);
    return "Their hands are full with " + names + ".";
}

int trying(uint64_t seed, int32_t region, const GroupCulture &g) {
    int best = -1;
    double most = kTrying;
    for (int p = 0; p < kPractices; ++p) {
        const size_t q = static_cast<size_t>(p);
        if (g.knows(p) || g.need[q] < 0.1f || g.work[q] <= 0.0f) continue;
        const double done = g.work[q] / hidden_amount(seed, region, p);
        if (done < most) continue;
        most = done;
        best = p;
    }
    return best;
}

// The hidden amount of working out a region takes to come to a thing: 1 on average (a gamma of kGammaShape), fixed by the seed.
double hidden_amount(uint64_t seed, int32_t region, int p) {
    uint64_t name = 1469598103934665603ull;  // the entry's own name, so that adding entries changes no others
    for (const char *c = web::kWeb[p].id; *c; ++c) name = (name ^ static_cast<uint8_t>(*c)) * 1099511628211ull;
    double sum = 0.0;
    for (int k = 0; k < kGammaShape; ++k)
        sum -= std::log(std::max(1e-12, unit(key_of(seed, 0xC1B + static_cast<uint64_t>(k), static_cast<uint64_t>(region + 1), name))));
    return sum / kGammaShape;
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
        case Polity::League: return "a league of councils";
    }
    return "";
}

}  // namespace culture

using namespace culture;

// --- Saves ------------------------------------------------------------------------------------------

namespace {
// The village body holds practices [0, kFirstPractices); the appendix the rest up to kOldPractices; the web block what came after.
constexpr uint32_t kFirstBits = (1u << kFirstPractices) - 1u;
// Practices [from, to) as the bits of a word, from bit 0 (to - from at most 32: the two old save blocks).
uint32_t word_of(const Known &k, int from, int to) {
    uint32_t out = 0;
    for (int p = from; p < to; ++p) out |= static_cast<uint32_t>(k[static_cast<size_t>(p)]) << (p - from);
    return out;
}
void set_word(Known &k, int from, int to, uint32_t bits) {
    for (int p = from; p < to; ++p) k[static_cast<size_t>(p)] = (bits >> (p - from)) & 1u;
}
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
    w.put(word_of(known, 0, kFirstPractices));
    w.put(word_of(stone, 0, kFirstPractices));
    w.put(war_hands);
    w.put(war_lost);
    w.put(tribute);
    w.put(given);
    w.put(seat_days);
}

bool GroupCulture::load(ByteReader &r) {
    // (A band at war could once pile its need past any bound, and the save then would not load: take it, and cap it.)
    if (!get_f(r, use, 0, kFirstPractices) || !get_f(r, heard, 0, kFirstPractices) ||
        !get_f(r, need, 0, kFirstPractices, 1e9f))
        return false;
    for (int i = 0; i < kFirstPractices; ++i)
        need[static_cast<size_t>(i)] = std::min(need[static_cast<size_t>(i)], kMostNeed);
    for (int i = 0; i < kFirstPractices; ++i)
        if (!r.get(from[static_cast<size_t>(i)])) return false;
    uint32_t k = 0, st = 0;
    if (!r.get(k) || k > kFirstBits || !r.get(st) || st > kFirstBits) return false;
    set_word(known, 0, kFirstPractices, k);
    set_word(stone, 0, kFirstPractices, st);
    return get_finite(r, war_hands) && get_finite(r, war_lost) && get_finite(r, tribute) && get_finite(r, given) &&
           get_finite(r, seat_days);
}

void GroupCulture::save_more(ByteWriter &w) const {
    put_f(w, use, kFirstPractices, kOldPractices);
    put_f(w, heard, kFirstPractices, kOldPractices);
    put_f(w, need, kFirstPractices, kOldPractices);
    for (int i = kFirstPractices; i < kOldPractices; ++i) w.put(from[static_cast<size_t>(i)]);
    w.put(word_of(known, kFirstPractices, kOldPractices));
    w.put(word_of(stone, kFirstPractices, kOldPractices));
}

bool GroupCulture::load_more(ByteReader &r) {
    uint32_t k = 0, st = 0;
    if (!get_f(r, use, kFirstPractices, kOldPractices) || !get_f(r, heard, kFirstPractices, kOldPractices) ||
        !get_f(r, need, kFirstPractices, kOldPractices, 100.0f))
        return false;
    for (int i = kFirstPractices; i < kOldPractices; ++i)
        if (!r.get(from[static_cast<size_t>(i)])) return false;
    if (!r.get(k) || !r.get(st) || k >= (1u << (kOldPractices - kFirstPractices)) ||
        st >= (1u << (kOldPractices - kFirstPractices)))
        return false;
    set_word(known, kFirstPractices, kOldPractices, k);
    set_word(stone, kFirstPractices, kOldPractices, st);
    return true;
}

void save_web(ByteWriter &w, const std::vector<const GroupCulture *> &villages, const std::vector<const PeopleCulture *> &peoples) {
    w.put(static_cast<uint32_t>(kPractices));
    for (const web::Entry &e : web::kWeb) w.put_string(e.id);
    for (const GroupCulture *g : villages)
        for (size_t p = 0; p < kPractices; ++p) {
            w.put(g->work[p]);
            w.put(g->route[p]);
            w.put(g->against[p]);
            if (p < kOldPractices) continue;
            w.put(g->use[p]);
            w.put(g->heard[p]);
            w.put(g->need[p]);
            w.put(g->from[p]);
            w.put(static_cast<uint8_t>(static_cast<int>(g->known[p]) | static_cast<int>(g->stone[p]) << 1));
        }
    for (const PeopleCulture *c : peoples)
        for (size_t p = kOldPractices; p < kPractices; ++p) {
            w.put_string(c->word[p]);
            w.put(c->word_from[p]);
            w.put(c->practice_record[p]);
            w.put(c->practice_since[p]);
            w.put(c->learned_from[p]);
            w.put(c->practice_faded[p]);
        }
}

bool load_web(ByteReader &r, const std::vector<GroupCulture *> &villages, const std::vector<PeopleCulture *> &peoples,
              std::vector<int> *ids) {
    uint32_t n = 0;
    if (!r.get(n) || n < kOldPractices || n > 4096) return false;
    std::vector<int> at(n);
    for (int &p : at) {
        std::string id;
        if (!r.get_string(id, 64)) return false;
        p = practice_named(id);  // -1: a thing this build's web no longer has
    }
    if (ids) *ids = at;
    auto share = [&](float &v, float most) { return r.get(v) && std::isfinite(v) && v >= 0.0f && v <= most; };
    for (GroupCulture *g : villages)
        for (size_t i = 0; i < at.size(); ++i) {
            float work = 0.0f, use = 0.0f, heard = 0.0f, need = 0.0f;
            uint8_t route = 0, against = 0, bits = 0;
            int32_t from = -1;
            if (!share(work, 1e6f) || !r.get(route) || !r.get(against) || against > kLastAgainst) return false;
            const bool more = i >= kOldPractices;
            if (more && (!share(use, 1.5f) || !share(heard, 1.5f) || !share(need, 100.0f) || !r.get(from) || !r.get(bits) || bits > 3)) return false;
            if (at[i] < 0) continue;
            const size_t p = static_cast<size_t>(at[i]);
            g->work[p] = work;
            g->route[p] = route;
            g->against[p] = against;
            if (!more) continue;
            g->use[p] = use;
            g->heard[p] = heard;
            g->need[p] = need;
            g->from[p] = from;
            g->known[p] = bits & 1u;
            g->stone[p] = (bits >> 1) & 1u;
        }
    for (PeopleCulture *c : peoples)
        for (size_t i = kOldPractices; i < at.size(); ++i) {
            std::string word;
            int32_t word_from = -1, record = -1, learned = -1;
            double since = -1.0, faded = -1e9;
            if (!r.get_string(word, 64) || !r.get(word_from) || !r.get(record) || !get_finite(r, since) || !r.get(learned) || !get_finite(r, faded))
                return false;
            if (at[i] < 0) continue;
            const size_t p = static_cast<size_t>(at[i]);
            c->word[p] = word;
            c->word_from[p] = word_from;
            c->practice_record[p] = record;
            c->practice_since[p] = since;
            c->learned_from[p] = learned;
            c->practice_faded[p] = faded;
        }
    return true;
}

void Society::save_annals(ByteWriter &w) const {
    w.put(static_cast<uint32_t>(kPractices));
    for (const web::Entry &e : web::kWeb) w.put_string(e.id);
    w.put(static_cast<uint32_t>(annals.size()));
    for (const Annal &a : annals) {
        w.put(static_cast<uint8_t>(a.kind));
        w.put(a.practice);
        w.put(a.route);
        w.put(a.how);
        w.put(a.cell);
        w.put(a.region);
        w.put(a.group);
        w.put(a.people);
        w.put(a.years);
        w.put(a.from_annal);
        w.put(a.from_cell);
        w.put(a.rests[0]);
        w.put(a.rests[1]);
        w.put(a.causes[0]);
        w.put(a.causes[1]);
    }
    w.put(static_cast<uint32_t>(groups.size()));
    for (const Group &g : groups) {
        std::vector<uint16_t> slots;
        for (int p = 0; p < kPractices; ++p)
            if (g.culture.knows(p) || g.culture.annal[static_cast<size_t>(p)] >= 0 || g.culture.idle_since[static_cast<size_t>(p)] >= 0.0f)
                slots.push_back(static_cast<uint16_t>(p));
        w.put(static_cast<uint16_t>(slots.size()));
        for (const uint16_t p : slots) {
            w.put(p);
            w.put(g.culture.annal[p]);
            w.put(g.culture.idle_since[p]);
        }
    }
}

bool Society::load_annals(ByteReader &r, int cells) {
    uint32_t pn = 0, an = 0, gn = 0;
    if (!r.get(pn) || pn < kOldPractices || pn > 4096) return false;
    std::vector<int> at(pn);
    for (int &p : at) {
        std::string id;
        if (!r.get_string(id, 64)) return false;
        p = practice_named(id);
    }
    if (!r.get(an) || an > kMaxAnnals) return false;
    annals.assign(an, Annal{});
    for (Annal &a : annals.mut()) {
        uint8_t kind = 0, prac = 0;
        if (!r.get(kind) || kind > kLastAnnalKind || !r.get(prac) || !r.get(a.route) || !r.get(a.how) || !r.get(a.cell) ||
            !r.get(a.region) || !r.get(a.group) || !r.get(a.people) || !r.get(a.years) || !std::isfinite(a.years) ||
            !r.get(a.from_annal) || !r.get(a.from_cell) || !r.get(a.rests[0]) || !r.get(a.rests[1]) || !r.get(a.causes[0]) ||
            !r.get(a.causes[1]))
            return false;
        if (prac != 255 && prac >= pn) return false;
        if (a.cell < -1 || a.cell >= cells || a.from_cell < -1 || a.from_cell >= cells) return false;
        if (a.from_annal < -1 || a.from_annal >= static_cast<int32_t>(an)) return false;
        if (a.rests[0] < -1 || a.rests[0] >= static_cast<int32_t>(an) || a.rests[1] < -1 || a.rests[1] >= static_cast<int32_t>(an))
            return false;
        a.kind = static_cast<AnnalKind>(kind);
        a.practice = prac == 255 || at[prac] < 0 ? 255 : static_cast<uint8_t>(at[prac]);
    }
    if (!r.get(gn) || gn != groups.size()) return false;
    for (Group &g : groups) {
        g.culture.annal.fill(-1);
        g.culture.idle_since.fill(-1.0f);
        uint16_t count = 0;
        if (!r.get(count) || count > pn) return false;
        for (uint16_t i = 0; i < count; ++i) {
            uint16_t slot = 0;
            int32_t aid = -1;
            float idle = -1.0f;
            if (!r.get(slot) || slot >= pn || !r.get(aid) || aid < -1 || aid >= static_cast<int32_t>(an) || !r.get(idle) ||
                !std::isfinite(idle))
                return false;
            if (at[slot] < 0) continue;
            const size_t p = static_cast<size_t>(at[slot]);
            g.culture.annal[p] = aid;
            g.culture.idle_since[p] = idle;
        }
    }
    derived.annal_region_bits.clear();
    derived.annal_refused_bits.clear();
    derived.annal_people_bits.clear();
    derived.annals_indexed = 0;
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
    for (int i = kFirstPractices; i < kOldPractices; ++i) w.put_string(word[static_cast<size_t>(i)]);
    for (int i = kFirstPractices; i < kOldPractices; ++i) w.put(word_from[static_cast<size_t>(i)]);
    for (int i = kFirstPractices; i < kOldPractices; ++i) w.put(practice_record[static_cast<size_t>(i)]);
    for (int i = kFirstPractices; i < kOldPractices; ++i) w.put(practice_since[static_cast<size_t>(i)]);
    for (int i = kFirstPractices; i < kOldPractices; ++i) w.put(learned_from[static_cast<size_t>(i)]);
    for (int i = kFirstPractices; i < kOldPractices; ++i) w.put(practice_faded[static_cast<size_t>(i)]);
}

bool PeopleCulture::load_more(ByteReader &r) { return load_practices(r, kFirstPractices, kOldPractices); }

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
    const std::optional<double> t = parted_years(s, a, b, now);
    // Their speech began to drift a century before they became a people.
    return t ? std::clamp((now - (*t - peoples::kApartYears)) / kTongueYears, 0.0, 1.0) : 1.0;
}

double farm_saving(const Group &g) {
    double saved = 1.0;
    for (int p = 0; p < kPractices; ++p) saved += web::kWeb[p].saves * g.culture.use[static_cast<size_t>(p)];
    return saved + mill_saving(g) + industry::wares_saving(g);
}

double craft_people(const Group &g) {
    if (g.way != Way::Farming || g.survival.mobile()) return 0.0;
    double hands = 0.0;
    for (int p = 0; p < kPractices; ++p) hands += web::kWeb[p].hands * g.culture.use[static_cast<size_t>(p)];
    if (hands <= 0.0) return 0.0;
    // What the fields can spare: only what tools add to a plain farm, so that taking up a craft never leaves
    // the village short or slows its births.
    const double grows = way_labour(g.way) * detail::culture_labour(g) * farm_saving(g);
    const double spare = std::clamp(1.0 - kFarmKept / grows, 0.0, kMostCrafts);
    const double away = g.econ.craft + g.culture.war_hands + industry::hands_share(g);  // already off the fields
    return std::clamp(std::min(kCraftHands * hands, spare - away), 0.0, kMostCrafts);
}

std::optional<double> parted_years(const Society &s, int32_t a, int32_t b, double now) {
    if (a == b) return now;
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
        // The lines parted when the first of them left the common ancestor.
        double t = now;
        if (i > 0)
            if (const People *p = s.people_of(la[i - 1])) t = std::min(t, p->founded_years);
        if (j > 0)
            if (const People *p = s.people_of(lb[j - 1])) t = std::min(t, p->founded_years);
        return t;
    }
    return std::nullopt;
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

std::string village_words(int n) { return n == 1 ? std::string("one village") : thousands(static_cast<double>(n)) + " villages"; }

}  // namespace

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
        from.econ.year.write().other[k] -= t;
        to.econ.stock[k] += t;
        to.econ.year.write().other[k] += t;
    }
    from.stores = std::max(0.0, from.stores - amount);
    to.stores += amount;
    return amount;
}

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

// The land as this village's weirs and tended ground make it: more food from the water, and from the wild.
LandYield worked_land(const LandYield &land, const Group &g) {
    LandYield y = land;
    const double water = y.forage_water * kWeirFish * g.culture.use[kWeirs];
    const double wild = std::max(0.0, y.forage - y.forage_water) * kTendedFood * g.culture.use[kTendedWild];
    y.forage_water += water;
    y.forage += water + wild + garden_food(land, g);
    y.herd *= 1.0 + kMilk * g.culture.use[kMilkFelt];
    return y;
}

double garden_food(const LandYield &land, const Group &g) {
    if (g.way == Way::Farming) return 0.0;
    // Beds beside the houses: as much as the village can tend, shared over the ground it works.
    const double tended = kGardenFed * g.population / static_cast<double>(1 + g.extent.size());
    return std::min(kGardenShare * (land.fields + land.floodplain), tended) * g.culture.use[kGardens];
}

double larder_spoil(const Group &g) { return 1.0 - kSmokeSpoil * g.culture.use[kSmokeHouses]; }
double larder_room(const Group &g) { return g.way == Way::Farming ? 1.0 : 1.0 + kSmokeRoom * g.culture.use[kSmokeHouses]; }
double felt_warmth(const Group &g) { return kFeltWarmth * g.culture.use[kMilkFelt]; }

// The same fraction of the district and food labour is assigned to plots.
// Clearing is limited to 1.5 annual rations of land per assigned worker.
double plot_land(SocietyWorld &world, const Group &g, int cell) {
    const LandYield &y = world.land(cell);
    const double grain = (y.fields * living::field_factor(world, g, cell) +
                          y.floodplain * living::flood_factor(world, g, cell)) * g.animals.fields;
    return std::min(grain, 1.5 * g.population / static_cast<double>(1 + g.extent.size()));
}

double cell_land(SocietyWorld &world, const Group &g, int cell) {
    LandYield y = worked_land(world.land(cell), g);
    if (g.life->on) dawn::narrow(y, g, cell == g.cell ? g.life->year : dawn::Reach{});  // what they can walk to
    // Living Resources: fields yield as the best crop the village holds does on
    // this land, herds as its best herd (sim/living.h).
    double k = y.for_way(g.way);
    // Living ecology: the game, the fish, the grass and the crop raiders as they are now (sim/wildlife.h).
    const double wild = wildlife::wild_food(g, y);
    if (g.plots.share > 0) {
        const double other = g.plots.alternative == Way::Herding
            ? y.herd * living::herd_factor(world, g, cell) * g.animals.pasture + people::kGatherAlongside * wild : wild;
        if (g.life->on)  // (hands are divided, not the ground; and a garden is as big as its gardeners can make it in some years)
            return other + g.plots.efficiency() * std::min(plot_land(world, g, cell), people::kFarmLabour * g.population * std::min(1.0, g.plots.share + 0.2));
        return g.plots.mix(other, plot_land(world, g, cell));
    }
    if (g.way == Way::Farming)
        k = (y.fields * living::field_factor(world, g, cell) + y.floodplain * living::flood_factor(world, g, cell)) * g.animals.fields +
            people::kGatherAlongside * wild;
    else if (g.way == Way::Herding)
        k = y.herd * living::herd_factor(world, g, cell) * g.animals.pasture + people::kGatherAlongside * wild;
    else
        k = wild;
    if (g.way == Way::Farming && k > 0.0) {
        const double fields = y.fields / std::max(1e-9, y.farm());
        k *= 1.0 + (y.river ? kCanalLand * g.culture.use[kCanals] + civic::kLiftLand * g.civics.lift : 0.0) + kPloughLand * g.culture.use[kPlough] * fields +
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

double both_use(const Society &s, const TradeLink &l, int p) {
    const Group *a = s.group(l.a), *b = s.group(l.b);
    if (!a || !b) return 0.0;
    return std::min(a->culture.use[static_cast<size_t>(p)], b->culture.use[static_cast<size_t>(p)]);
}

double voyage_reach(const Group &port, double years_at_sea) {
    const double learned = std::clamp((years_at_sea + kStarYears * port.culture.use[kStarPaths]) / voyages::kLearnYears, 0.0, 1.0);
    const double days = voyages::kFirstDays + (voyages::kFarDays - voyages::kFirstDays) * learned;
    const double needle = 1.0 + 0.20 * mineral_share(port, economy::kLodestone);
    const double hull = kOutriggerReach * port.culture.use[kOutrigger] + kPlankReach * port.culture.use[kPlankShips];
    return std::min(voyages::kFarDays, days * (1.0 + hull) * needle);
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
    // What it rests on comes first (bronze: copper working, then pottery): the first way to
    // each need they don't meet, and, if no route is open to them, the first route's needs.
    auto bring = [&](auto &&self, int q, int depth) -> void {
        if (knows(q) || depth > culture::kPractices) return;
        const web::Entry &e = web::kWeb[q];
        auto meet = [&](const web::Need *needs, int n) {
            for (int k = 0; k < n; ++k) {
                if (met(needs[k], able_of(*this, 0.0f))) continue;
                const web::Either &t = needs[k].any[0];
                int from_entry = -1 - t.what;
                if (t.what >= 0)
                    for (int o = culture::kPractices - 1; o >= 0; --o)
                        for (int j = 0; j < web::kWeb[o].gives_n; ++j)
                            if (web::kWeb[o].gives[j].what == t.what && web::kWeb[o].gives[j].weight >= t.level) from_entry = o;
                if (from_entry >= 0) self(self, from_entry, depth + 1);
            }
        };
        meet(e.needs, e.needs_n);
        if (!can_know(e, able_of(*this, 0.0f))) meet(e.routes[0].needs, e.routes[0].needs_n);
        known.set(static_cast<size_t>(q));
        from[static_cast<size_t>(q)] = people;
        heard[static_cast<size_t>(q)] = 1.0f;
        route[static_cast<size_t>(q)] = culture::kTaught;
    };
    bring(bring, p, 0);
    return fresh;
}

namespace detail {

namespace {

void index_annal(Society &s, const Annal &a) {
    if (a.practice >= kPractices) return;
    const size_t bit = a.practice;
    if (a.kind == AnnalKind::WorkedOut || a.kind == AnnalKind::Learned || a.kind == AnnalKind::Carried) {
        if (a.region >= 0) {
            if (static_cast<size_t>(a.region) >= s.derived.annal_region_bits.size())
                s.derived.annal_region_bits.resize(static_cast<size_t>(a.region) + 1);
            s.derived.annal_region_bits[static_cast<size_t>(a.region)].set(bit);
        }
        if (a.people >= 0) {
            if (static_cast<size_t>(a.people) >= s.derived.annal_people_bits.size())
                s.derived.annal_people_bits.resize(static_cast<size_t>(a.people) + 1);
            s.derived.annal_people_bits[static_cast<size_t>(a.people)].set(bit);
        }
    } else if (a.kind == AnnalKind::Refused && a.region >= 0) {
        if (static_cast<size_t>(a.region) >= s.derived.annal_refused_bits.size())
            s.derived.annal_refused_bits.resize(static_cast<size_t>(a.region) + 1);
        s.derived.annal_refused_bits[static_cast<size_t>(a.region)].set(bit);
    }
}

void ensure_annal_index(Society &s) {
    if (s.derived.annals_indexed == s.annals.size()) return;
    if (s.derived.annals_indexed > s.annals.size()) {
        s.derived.annal_region_bits.clear();
        s.derived.annal_refused_bits.clear();
        s.derived.annal_people_bits.clear();
        s.derived.annals_indexed = 0;
    }
    for (size_t i = s.derived.annals_indexed; i < s.annals.size(); ++i) index_annal(s, s.annals[i]);
    s.derived.annals_indexed = s.annals.size();
}

bool region_has_annal(Society &s, int32_t region, int p) {
    ensure_annal_index(s);
    return region >= 0 && static_cast<size_t>(region) < s.derived.annal_region_bits.size() &&
           s.derived.annal_region_bits[static_cast<size_t>(region)][static_cast<size_t>(p)];
}

bool people_has_annal(Society &s, int32_t people, int p) {
    ensure_annal_index(s);
    return people >= 0 && static_cast<size_t>(people) < s.derived.annal_people_bits.size() &&
           s.derived.annal_people_bits[static_cast<size_t>(people)][static_cast<size_t>(p)];
}

bool region_has_refusal(Society &s, int32_t region, int p) {
    ensure_annal_index(s);
    return region >= 0 && static_cast<size_t>(region) < s.derived.annal_refused_bits.size() &&
           s.derived.annal_refused_bits[static_cast<size_t>(region)][static_cast<size_t>(p)];
}

int32_t find_arrival_annal(const Society &s, int32_t region, int32_t people, int p) {
    int32_t by_people = -1;
    for (int32_t i = static_cast<int32_t>(s.annals.size()) - 1; i >= 0; --i) {
        const Annal &a = s.annals[static_cast<size_t>(i)];
        if (a.practice != p) continue;
        if (a.kind != AnnalKind::WorkedOut && a.kind != AnnalKind::Learned && a.kind != AnnalKind::Carried) continue;
        if (region >= 0 && a.region == region) return i;
        if (by_people < 0 && people >= 0 && a.people == people) by_people = i;
    }
    return by_people;
}

int32_t add_annal(Society &s, const Annal &a) {
    ensure_annal_index(s);
    if (s.annals.size() >= Society::kMaxAnnals) return -1;
    const int32_t id = static_cast<int32_t>(s.annals.size());
    s.annals.push_back(a);
    index_annal(s, a);
    s.derived.annals_indexed = s.annals.size();
    return id;
}

// Earlier annal indices this discovery rested on (direct practice needs or the practice supplying a needed means).
std::array<int32_t, 2> find_rests(const GroupCulture &gc, int p, uint8_t route) {
    std::array<int32_t, 2> out{{-1, -1}};
    int n_out = 0;
    const web::Entry &e = web::kWeb[p];
    auto push_unique = [&](int32_t aid) {
        if (aid < 0 || n_out >= 2) return;
        if (n_out == 1 && out[0] == aid) return;
        out[static_cast<size_t>(n_out++)] = aid;
    };
    auto scan = [&](const web::Need *needs, int n) {
        for (int k = 0; k < n && n_out < 2; ++k) {
            int best_q = -1;
            float best_use = -1.0f;
            for (int a = 0; a < needs[k].n; ++a) {
                const web::Either &t = needs[k].any[a];
                if (t.what < 0) {
                    const int q = -1 - t.what;
                    if (q >= 0 && q < kPractices && gc.knows(q) && gc.annal[static_cast<size_t>(q)] >= 0 &&
                        gc.use[static_cast<size_t>(q)] > best_use) {
                        best_use = gc.use[static_cast<size_t>(q)];
                        best_q = q;
                    }
                } else {
                    for (int q = 0; q < kPractices; ++q) {
                        if (!gc.knows(q) || gc.annal[static_cast<size_t>(q)] < 0) continue;
                        for (int j = 0; j < web::kWeb[q].gives_n; ++j)
                            if (web::kWeb[q].gives[j].what == t.what && web::kWeb[q].gives[j].weight + 1e-6f >= t.level &&
                                gc.use[static_cast<size_t>(q)] > best_use) {
                                best_use = gc.use[static_cast<size_t>(q)];
                                best_q = q;
                            }
                    }
                }
            }
            if (best_q >= 0) push_unique(gc.annal[static_cast<size_t>(best_q)]);
        }
    };
    scan(e.needs, e.needs_n);
    if (route < e.routes_n) scan(e.routes[route].needs, e.routes[route].needs_n);
    return out;
}

}  // namespace

const std::vector<Known> &first_use_bits(Society &s, int cells) {
    if (s.derived.first_use_bits.size() != static_cast<size_t>(std::max(cells, 0)) || s.derived.first_use_bits_count != s.first_uses.size()) {
        s.derived.first_use_bits.assign(static_cast<size_t>(std::max(cells, 0)), Known{});
        for (const Society::FirstUse &f : s.first_uses)
            if (f.cell >= 0 && f.cell < cells) s.derived.first_use_bits[static_cast<size_t>(f.cell)].set(static_cast<size_t>(f.practice));
        s.derived.first_use_bits_count = s.first_uses.size();
    }
    return s.derived.first_use_bits;
}

double culture_land(SocietyWorld &world, const Group &g) {
    // Towns and Cities: a settlement's footprint is its land, every cell of it.
    double k = cell_land(world, g, g.cell);
    for (const int32_t c : g.extent) k += cell_land(world, g, c);
    return k;
}

double culture_labour(const Group &g) {
    const double obsidian = g.culture.uses(kIronWork) ? 0.0 : 0.08 * mineral_share(g, economy::kObsidian);
    return g.way == Way::Farming ? 1.0 + kPloughLabour * g.culture.use[kPlough] + kCopperLabour * metal(g, kCopperWork) +
                                       kBronzeLabour * metal(g, kBronze) + obsidian
                                 : 1.0 + obsidian;
}

double hands_free(const Group &g) {
    const double kept = g.population > 0.0 ? std::min(0.1, g.culture.keepers / g.population) : 0.0;  // keepers don't farm
    return std::max(0.2, 1.0 - g.econ.craft - g.culture.war_hands - craft_people(g) - kept - civic_hands(g) - industry::hands_share(g));
}

void culture_shield(const Group &g, SeasonFood &f) {
    if (const double count = g.culture.use[kCalendar]; count > 0.0) {
        const double keep = kCalendarShield * count;
        f.total = (f.total + keep * (f.dry + f.flood + f.low_river + f.cold)) * (1.0 + kCalendarGain * count);
        f.dry *= 1.0 - keep;
        f.flood *= 1.0 - keep;
        f.low_river *= 1.0 - keep;
        f.cold *= 1.0 - keep;
    }
    if (g.way != Way::Farming) return;
    const double kept = kCanalShield * g.culture.use[kCanals] * (f.flood + f.low_river);
    if (kept > 0.0) {
        f.total += kept;
        f.flood *= 1.0 - kCanalShield * g.culture.use[kCanals];
        f.low_river *= 1.0 - kCanalShield * g.culture.use[kCanals];
    }
    // A lifting wheel still reaches a river that has dropped, though it does nothing against a flood.
    if (const double lifted = civic::kLiftShield * g.civics.lift; lifted > 0.0) {
        f.total += lifted * f.low_river;
        f.low_river *= 1.0 - lifted;
    }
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
    // Habits travel with the migrants; built works (canals, palisades, roads, dressed stone, terraces) stay with the place.
    for (size_t p = 0; p < kPractices; ++p) to.culture.use[p] = web::kWeb[p].works ? 0.0f : f01(from.culture.use[p] * kCarryHabit);
    to.culture.stone.reset();
    for (float &n : to.culture.need) n *= 0.5f;
    for (float &n : to.culture.work) n *= 0.5f;  // half of what they had puzzled out goes with them
    to.culture.war_hands = to.culture.war_lost = to.culture.tribute = to.culture.given = 0.0;
    to.culture.seat_days = -1.0;
}

void carry_annals(Society &s, const SocietyWorld &world, const Group &from, Group &to, double now) {
    const int32_t region = world.region_of(to.cell);
    for (int p = 0; p < kPractices; ++p) {
        const size_t q = static_cast<size_t>(p);
        if (!to.culture.knows(p)) {
            to.culture.idle_since[q] = -1.0f;
            continue;
        }
        to.culture.idle_since[q] = to.culture.uses(p) ? -1.0f : static_cast<float>(now);
        const int32_t prev = from.culture.annal[q];
        if (!region_has_annal(s, region, p) || !people_has_annal(s, to.people, p)) {
            Annal a;
            a.kind = AnnalKind::Carried;
            a.practice = static_cast<uint8_t>(p);
            a.route = kTaught;
            a.cell = to.cell;
            a.region = region;
            a.group = to.id;
            a.people = to.people;
            a.years = static_cast<float>(now);
            a.from_annal = prev;
            a.from_cell = from.cell;
            const int32_t id = add_annal(s, a);
            if (id >= 0) to.culture.annal[q] = id;
        } else {
            to.culture.annal[q] = prev;
        }
    }
}

bool teach_with_annal(Society &s, const SocietyWorld &world, Group &g, int p, int32_t from_people, int32_t from_cell,
                      int32_t from_annal, double now, bool always_record) {
    const Known before = g.culture.known;
    if (!g.culture.teach(p, from_people)) return false;
    const Known added = g.culture.known & ~before;
    const int32_t region = world.region_of(g.cell);
    for (int q = 0; q < kPractices; ++q) {
        if (!added[static_cast<size_t>(q)]) continue;
        const size_t qi = static_cast<size_t>(q);
        g.culture.idle_since[qi] = g.culture.uses(q) ? -1.0f : static_cast<float>(now);
        if ((always_record && q == p) || !region_has_annal(s, region, q) || !people_has_annal(s, g.people, q)) {
            Annal a;
            a.kind = AnnalKind::Learned;
            a.practice = static_cast<uint8_t>(q);
            a.route = kTaught;
            a.how = static_cast<uint8_t>(LearnWay::GreatPerson);
            a.cell = g.cell;
            a.region = region;
            a.group = g.id;
            a.people = g.people;
            a.years = static_cast<float>(now);
            a.from_annal = q == p ? from_annal : -1;
            a.from_cell = from_cell;
            const int32_t id = add_annal(s, a);
            if (id >= 0) g.culture.annal[qi] = id;
        } else {
            g.culture.annal[qi] = q == p && from_annal >= 0 ? from_annal : find_arrival_annal(s, region, g.people, q);
        }
    }
    return true;
}

void leave_works(Group &g) {
    for (size_t p = 0; p < kPractices; ++p)
        if (web::kWeb[p].works) g.culture.use[p] = 0.0f;
    g.culture.stone.reset();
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
    const People *pp = s.people_of(g.people);
    const double together = pp && pp->culture.polity == Polity::League ? kLeagueMuster : 0.0;
    return 1.0 + together + kMuster * coordination_of(s, g.people) + 0.25 * g.culture.use[kPalisades] +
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
        const Group *enemy_src = nullptr;
        for (const Group *e : enemy)
            if (e->culture.use[kPalisades] > enemy_wall) {
                enemy_wall = e->culture.use[kPalisades];
                enemy_src = e;
            }
        for (Group *g : front) {
            GroupCulture &gc = g->culture;
            gc.war_hands = kWarHands + kWarHandsCoord * coord;
            // The hands at war don't work the fields: a season's food not grown.
            const double worked = std::min(way_labour(g->way) * culture_labour(*g) * g->population, culture_land(x.world, *g));
            const double lost = worked * gc.war_hands * 0.25;
            gc.war_lost += lost;
            if (cul) cul->war_lost_year += lost;
            (side == 0 ? c.culture.lost_a : c.culture.lost_b) += lost;
            gc.trouble(kPalisades, 0.25 * (1.0 + belief_of(s, people, kWarDead)));
            if (!gc.knows(kPalisades) && enemy_wall >= kUsed) {
                gc.heard[kPalisades] = f01(gc.heard[kPalisades] + kHearWar * enemy_wall);
                if (gc.heard[kPalisades] >= 1.0f) {
                    gc.known.set(kPalisades);
                    gc.from[kPalisades] = enemy_people;
                    gc.route[kPalisades] = kTaught;
                    gc.idle_since[kPalisades] = static_cast<float>(x.now);
                    const int32_t region = x.world.region_of(g->cell);
                    if (!region_has_annal(s, region, kPalisades) || !people_has_annal(s, g->people, kPalisades)) {
                        Annal a;
                        a.kind = AnnalKind::Learned;
                        a.practice = static_cast<uint8_t>(kPalisades);
                        a.route = kTaught;
                        a.how = static_cast<uint8_t>(LearnWay::War);
                        a.cell = g->cell;
                        a.region = region;
                        a.group = g->id;
                        a.people = g->people;
                        a.years = static_cast<float>(x.now);
                        a.from_annal = enemy_src ? enemy_src->culture.annal[kPalisades] : -1;
                        a.from_cell = enemy_src ? enemy_src->cell : -1;
                        const int32_t id = add_annal(s, a);
                        if (id >= 0) gc.annal[kPalisades] = id;
                    } else if (enemy_src) {
                        gc.annal[kPalisades] = enemy_src->culture.annal[kPalisades];
                    }
                }
            }
        }
    }
}

void war_dead(Ctx &x, int32_t people, double dead) {
    if (x.s.dawn.on()) x.s.dawn.counts.dead += dead;
    if (PeopleCulture *c = pc(x.s, people)) c->dead_year += dead;
}

void raided(Ctx &x, Group &target, int32_t raider, double killed) {
    Society &s = x.s;
    target.culture.trouble(kPalisades, 1.3 * (1.0 + belief_of(s, target.people, kWarDead)));  // a burned village learns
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
        if (beaten) cul->legitimacy = std::max(0.0, cul->legitimacy - 0.15);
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

static double pop_of(const Society &s, int32_t people) {
    double n = 0.0;
    for (const Group &g : s.groups)
        if (g.people == people) n += g.population;
    return n;
}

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
            c.legitimacy = std::min(1.0, c.legitimacy + 0.05 * g.population / std::max(1.0, pop_of(s, pp.id)));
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

inline uint64_t pack_pair_i32(int32_t a, int32_t b) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(a)) << 32) | static_cast<uint32_t>(b);
}

struct Year {
    std::vector<int32_t> at;          // group id -> index
    std::vector<uint64_t> traded;     // sorted group id pairs goods passed between this year
    std::vector<uint64_t> peoples_traded;  // sorted people id pairs
    std::vector<uint8_t> livestock;   // per group index: oxen within reach
    std::vector<std::pair<int32_t, double>> threat;  // sorted per people: how near the last raid or war (0 to 1)
    std::vector<uint8_t> border;      // per group index: linked to a village of another people
    std::vector<uint8_t> busy;        // per group index: goods passed overland along one of its links this year
    std::vector<uint8_t> by_sea;      // and by sea
    std::vector<uint8_t> deep;        // per group index: a mine by it has gone down past the easy ore
};

struct SignalCache {
    std::bitset<web::kSignals> ready;
    std::array<double, web::kSignals> val{};
};

double share(const Group &g, int k) { return mineral_share(g, k); }
double forest_at(const LandYield &y) { return y.forest; }
// A smith's trade wants a steady supply: from kMetalFrom of the village's want
// of the metal (its own diggings or trade), full at kMetalFull.
double metal_fit(double share) { return std::clamp((share - kMetalFrom) / (kMetalFull - kMetalFrom), 0.0, 1.0); }
double settled_size(const Group &g) { return std::clamp(g.population / (2.0 * kMasonryVillage), 0.0, 1.0); }

// What the simulation measures of a village this year, for the web (technology.toml's [signals]).
double signal(Ctx &x, const Group &g, size_t i, const Year &yr, web::Signal what) {
    using web::Signal;
    const LandYield &y = x.world.land(g.cell);
    const double n = std::max(1.0, g.population);
    const bool farms = g.way == Way::Farming;
    const auto &spoiled = g.econ.year->spoiled;
    const PeopleCulture *people = pc(x.s, g.people);
    const bool chiefs = people && people->polity == Polity::Chiefs;
    switch (what) {
        // Trouble, and what it is worth to be rid of it.
        case Signal::HungryStore:
            return farms && g.econ.hungry_year ? (0.35 + 1.5 * spoiled[economy::kGrain] / n) * (1.0 + belief_of(x.s, g.people, kLeanYears)) : 0.0;
        case Signal::SeatStore: return chiefs && people->seat == g.id ? 1.0 : 0.0;
        case Signal::Flooded: return farms && y.river ? 1.5 * g.harvest_flood * (1.0 + belief_of(x.s, g.people, kRiverGives)) : 0.0;
        case Signal::LowRiver: return farms && y.river ? 1.5 * g.harvest_dry * (1.0 + belief_of(x.s, g.people, kRiverGives)) : 0.0;
        // Oxen near, and land their hands can't work: a plough would open it.
        case Signal::IdleLand: return farms && yr.livestock[i] ? 0.2 + 0.8 * std::max(0.0, 1.0 - crowding(x.world, g)) : 0.0;
        case Signal::Raided: return x.now - g.raided_years < 1.01 ? 1.0 : 0.0;  // (the raid itself, and war, add more: raided, war_front)
        case Signal::FishSpoiled: return spoiled[economy::kFish] / n;
        case Signal::FoodSpoiled: return (spoiled[economy::kGrain] + spoiled[economy::kWild]) / n;
        case Signal::Waterside: return y.river || y.lake_shore ? 1.0 : 0.0;
        case Signal::ShortOfCloth: return 1.0 - g.econ.fiber_met;
        case Signal::Cold: return y.temp_c < 5.0 ? 1.0 : 0.0;
        case Signal::CopperNear: return share(g, economy::kCopper);
        case Signal::MixedOre: return std::min(share(g, economy::kCopper),
                                               std::max({share(g, economy::kTin), share(g, economy::kLead), share(g, economy::kSulfur)}));
        case Signal::IronNear: return share(g, economy::kIron);
        case Signal::GoodsSent: {
            double sent = 0.0;
            for (int k = 0; k < economy::kKinds; ++k)
                if (economy::is_traded(k)) sent += g.econ.last->out[k];
            return std::min(0.3, 3.0 * sent / n);
        }
        case Signal::OxenFarm: return farms && yr.livestock[i] ? 1.0 : 0.0;
        case Signal::BusyWay: return farms && yr.busy[i] ? 1.0 : 0.0;
        // A chief's word is worth a road where it has days to go.
        case Signal::SeatFar: return farms && chiefs && g.culture.seat_days >= 2.0 ? std::min(1.0, g.culture.seat_days / 6.0) : 0.0;
        case Signal::TimberShort: return farms && g.population >= 0.5 * kMasonryVillage ? settled_size(g) * (1.0 - g.econ.timber_met) : 0.0;
        case Signal::BareGreat: return farms && g.population >= 0.5 * kMasonryVillage ? settled_size(g) * (1.0 - forest_at(y)) : 0.0;
        case Signal::HungryHill: return farms && g.econ.hungry_year ? terrace_ground(x.world, g.cell) : 0.0;
        case Signal::CrowdedHill: return farms ? terrace_ground(x.world, g.cell) * std::clamp(crowding(x.world, g) - 0.8, 0.0, 1.0) : 0.0;
        // Where it is worth doing. Where the harvest swings (dry land swings hardest), a store that keeps is worth building.
        case Signal::HarvestSwing: return farms ? std::clamp(1.4 - y.rain_mm / 1000.0, 0.15, 1.0) : g.way == Way::Herding ? 0.2 : 0.1;
        case Signal::RiverFields:
            if (!farms || !y.river) return 0.0;
            return y.floodplain > 0.0 ? 1.0 : std::clamp((900.0 - y.rain_mm) / 500.0, 0.2, 0.7);
        // Living Resources: no plough without an animal to pull it.
        case Signal::Ploughland:
            return farms && y.fields > 0.0 && living::draught(x.world, g) ? std::clamp(1.5 * y.fields / std::max(1e-9, y.farm()), 0.3, 1.0) : 0.0;
        case Signal::Threat: {
            double threat = 0.0;
            if (x.now - g.raided_years < kThreatYears) threat = 1.0 - (x.now - g.raided_years) / kThreatYears * 0.5;
            if (g.culture.war_hands > 0.0) threat = 1.0;
            // A people's last raid or war worries its villages on the border, not those deep inside.
            const auto it = std::lower_bound(yr.threat.begin(), yr.threat.end(), g.people,
                                             [](const auto &e, int32_t id) { return e.first < id; });
            if (it != yr.threat.end() && it->first == g.people && yr.border[i]) threat = std::max(threat, 0.6 * it->second);
            return threat * (farms ? 1.0 : g.way == Way::Herding ? 0.4 : 0.3);
        }
        case Signal::FreshFish:
            return std::clamp(3.0 * food_parts(y, g.way, false)[economy::kFish], 0.0, 1.0) * (1.0 - 0.6 * g.econ.salt_met);
        // Clay is everywhere a village settles, and best by water.
        case Signal::SettledClay: return (farms ? 1.0 : g.way == Way::Herding ? 0.3 : 0.6) * (y.river || y.lake_shore ? 1.0 : 0.75);
        // Fibre to hand, or wool, and cold winters to clothe.
        case Signal::Fibre:
            return std::clamp(0.3 + economy::fiber_index(y.rain_mm, y.temp_c) + (g.way == Way::Herding ? 0.3 : 0.0) + (y.temp_c < 8.0 ? 0.2 : 0.0),
                              0.0, 1.0);
        case Signal::CopperSupply: return metal_fit(share(g, economy::kCopper));
        case Signal::AlloySupply:
            return metal_fit(std::min(share(g, economy::kCopper),
                                      std::max({share(g, economy::kTin), share(g, economy::kLead), share(g, economy::kSulfur)})));
        case Signal::IronSupply: return metal_fit(share(g, economy::kIron));
        // Carts want open, level ground.
        case Signal::OpenGround:
            return g.way == Way::Foraging ? 0.0
                                          : (farms ? 1.0 : 0.8) * (1.0 - 0.6 * forest_at(y)) *
                                                (1.0 - std::clamp(x.world.slope_m_per_km(g.cell) / 25.0, 0.0, 0.8));
        // Stone pays in a big village, more where timber is short or the ground is stony.
        case Signal::GreatVillage:
            return farms && g.population >= 0.5 * kMasonryVillage
                       ? settled_size(g) * std::clamp(0.5 + 0.5 * (1.0 - forest_at(y)) + 0.3 * (1.0 - g.econ.timber_met), 0.0, 1.0)
                       : 0.0;
        case Signal::HillFields: return farms && y.fields > 0.0 ? terrace_ground(x.world, g.cell) : 0.0;
        // A living from the water, or from the wild land itself.
        case Signal::FishLiving: return std::clamp(3.0 * food_parts(y, g.way, false)[economy::kFish], 0.0, 1.0);
        case Signal::WildLiving: return std::clamp(1.5 * food_parts(y, g.way, false)[economy::kWild], 0.0, 1.0);
        case Signal::HungryGatherers: return g.way == Way::Foraging && g.econ.hungry_year ? 1.0 : 0.0;
        // Food to keep, a plot beside another living, and the herd.
        case Signal::CatchSpoiled: return (spoiled[economy::kFish] + spoiled[economy::kWild] + spoiled[economy::kLivestock]) / n;
        case Signal::LarderLiving: return 1.0 - food_parts(y, g.way, false)[economy::kGrain];
        case Signal::UnfarmedLean: return !farms && g.econ.hungry_year ? 1.0 : 0.0;
        case Signal::SmokeWood: return std::clamp(g.econ.timber_met + 2.0 * share(g, economy::kCoal), 0.0, 1.0);
        case Signal::GardenGround: return farms ? 0.0 : std::clamp((y.fields + y.floodplain) / (0.3 * n), 0.0, 1.0);
        case Signal::SeedNear: return usable_kind(x, g, false, nullptr) >= 0 ? 1.0 : 0.0;
        case Signal::Herding: return g.way == Way::Herding ? 1.0 : 0.0;
        case Signal::ColdHerd: return g.way == Way::Herding && y.temp_c < 8.0 ? 1.0 : 0.0;
        // The open sea.
        case Signal::OpenShore: return y.coast ? 1.0 : 0.0;
        case Signal::ShoreNear: return y.coast && x.world.shore_across(g.cell) ? 1.0 : 0.0;
        case Signal::SeaGoods: return yr.by_sea[i] ? 1.0 : 0.0;
        case Signal::Boats: return std::clamp(std::min(g.econ.timber_met, g.econ.fiber_met) / economy::kBoatMet, 0.0, 1.0);
        case Signal::Seafaring: {
            const People *p = x.s.people_of(g.people);
            return p && p->sail_since >= 0.0 && y.coast ? 1.0 : 0.0;
        }
        // What it takes: hands from many villages, oxen, fuel, people who can dig.
        case Signal::Accord: return std::clamp((coordination_of(x.s, g.people) - kWorksFrom) / (kWorksFull - kWorksFrom), 0.0, 1.0);
        case Signal::SomeAccord: return std::clamp((coordination_of(x.s, g.people) - 0.1) / 0.3, 0.0, 1.0);
        case Signal::Oxen: return yr.livestock[i] || g.culture.use[kPlough] >= kUsed || g.culture.use[kWheel] >= kUsed ? 1.0 : 0.0;
        case Signal::KilnFuel: return std::clamp(g.econ.timber_met + 2.0 * share(g, economy::kCoal), 0.0, 1.0);
        case Signal::SmeltingFuel: return share(g, economy::kCoal) > 0.0 || (g.econ.timber_met >= 0.8 && forest_at(y) >= 0.3) ? 1.0 : 0.0;
        case Signal::RareMedium:
            return std::max({y.coast ? 0.7 : 0.0, share(g, economy::kGold), share(g, economy::kSilver), share(g, economy::kObsidian),
                             share(g, economy::kCopper)});
        case Signal::CoinMetal:
            return std::max({share(g, economy::kGold), share(g, economy::kSilver), share(g, economy::kCopper)});
        case Signal::StoreCount: return std::clamp(g.stores / n, 0.0, 1.0);
        // Iron wants digging: miners who know how to follow a bed underground.
        case Signal::Digging:
            return g.culture.stone.any() || g.culture.knows(kCanals) || g.culture.knows(kPlough) || g.culture.knows(kMasonry) ? 1.0 : 0.0;
        // Water and filth as the ground and the crowd make them, before anything is done about it: what
        // is dug or drained must not take away the reason for keeping it up.
        case Signal::WaterShort: return std::clamp(3.0 * (1.0 - civic::natural_water(x.world, g) / n), 0.0, 1.0);
        case Signal::FoulWater: return std::clamp(2.0 * civic::fouling(x.world, g), 0.0, 1.0);
        case Signal::DigGround: return civic::dig_ground(x.world, g);
        case Signal::Dense: return std::clamp((g.population - 1000.0) / 4000.0, 0.0, 1.0);
        case Signal::FluxMemory: return civic::memory_of(g, civic::kFlux, x.now);
        case Signal::FeverMemory: return civic::memory_of(g, civic::kFever, x.now);
        case Signal::SickMemory: return std::max(civic::memory_of(g, civic::kFlux, x.now), civic::memory_of(g, civic::kFever, x.now));
        // Phase 7: power.
        case Signal::DryFields: return farms && y.river ? std::clamp((900.0 - y.rain_mm) / 500.0, 0.0, 1.0) : 0.0;
        case Signal::MillStream: return civic::stream_power(x.world, g);
        case Signal::Windy: return civic::wind_power(x.world, g);
        case Signal::Grinding:
            return farms ? std::clamp((g.population - 250.0) / 750.0, 0.0, 1.0) * std::clamp(2.0 * food_parts(y, g.way, false)[economy::kGrain], 0.0, 1.0)
                         : 0.0;
        case Signal::MillWood: return std::clamp(g.econ.timber_met, 0.0, 1.0);
        case Signal::MetalWork:
            return std::max({g.culture.use[kCopperWork], g.culture.use[kBronze], g.culture.use[kIronWork]});
        case Signal::WetMine: return i < yr.deep.size() && yr.deep[i] ? 1.0 : 0.0;
        case Signal::Drive: return g.civics.power > 0.1f || g.civics.lift > 0.1f ? 1.0 : 0.0;
        // Phase 8: industry. A town whose fields can spare hands; workshops that are busy, or that no wheel can drive.
        case Signal::ManyHands: return farms ? std::clamp((g.population - industry::kFromPeople) / 4000.0, 0.0, 1.0) : 0.0;
        case Signal::WorksBusy: return g.works.open() ? std::clamp(g.works.hands / 300.0, 0.0, 1.0) : 0.0;
        case Signal::WorksShortPower:
            return g.works.open() ? std::clamp(g.works.hands / 300.0, 0.0, 1.0) * std::clamp(1.2 - 1.5 * g.works.powered, 0.0, 1.0) : 0.0;
        case Signal::HeavyLoads: {
            double loads = 0.0;
            for (const int k : {economy::kGrain, economy::kTimber, economy::kIron, economy::kCoal, economy::kCopper, economy::kWares})
                loads += g.econ.last->in[k] + g.econ.last->out[k];
            return std::clamp(loads / (2.0 * industry::kRailFrom), 0.0, 1.0);
        }
        case Signal::IronCome:
            return std::max(metal_fit(share(g, economy::kIron)),
                            std::clamp((g.econ.last->used[economy::kIron] + g.econ.year->in[economy::kIron]) / (0.06 * n), 0.0, 1.0));
        case Signal::WorksStuff:
            return std::clamp((g.econ.stock[economy::kIron] + g.econ.last->in[economy::kIron] + g.econ.year->in[economy::kIron]) /
                                      (industry::kIronPer * 200.0) +
                                  share(g, economy::kIron) + (g.culture.uses(kWeaving) ? g.econ.fiber_met : 0.0),
                              0.0, 1.0) *
                   std::clamp(g.econ.timber_met, 0.0, 1.0);
    }
    return 0.0;
}

inline double signal_cached(Ctx &x, const Group &g, size_t i, const Year &yr, web::Signal what, SignalCache &sc) {
    const unsigned idx = static_cast<unsigned>(what);
    if (sc.ready[idx]) return sc.val[idx];
    const double v = signal(x, g, i, yr, what);
    sc.val[idx] = v;
    sc.ready.set(idx);
    return v;
}

// What a thing would be worth to a village if it had the hands, 0 to 1, and what stands in its way most.
struct Worth {
    double fit = 0.0;    // how well it suits the place
    double full = 0.0;   // and with what it takes to do it
    Against against = Against::None;
};

Worth worth_of(Ctx &x, const Group &g, size_t i, const Year &yr, int p, const Able &able, SignalCache &sc) {
    const web::Entry &e = web::kWeb[p];
    Worth w;
    Against lack = web::kSignalInfo[e.uses[0].what].lack;
    for (int k = 0; k < e.uses_n; ++k)
        w.fit = std::max(w.fit, e.uses[k].weight * signal_cached(x, g, i, yr, static_cast<web::Signal>(e.uses[k].what), sc));
    double least = 1.0;
    Against asks = Against::None;
    for (int k = 0; k < e.asks_n; ++k) {
        const double v = signal_cached(x, g, i, yr, static_cast<web::Signal>(e.asks[k]), sc);
        if (v < least) {
            least = v;
            asks = web::kSignalInfo[e.asks[k]].lack;
        }
    }
    w.full = w.fit * least;
    if (!can_know(e, able)) {
        w.full = 0.0;
        w.against = Against::Rests;
    } else if (w.full < kUsed) {
        w.against = w.fit < kUsed ? lack : asks;
    }
    return w;
}

// How many crafts a village keeps up: more in a town, and where trade brings what it doesn't make.
double craft_room(const Group &g) {
    const double n = std::max(1.0, g.population);
    double traded = g.econ.transit;
    for (int k = 0; k < economy::kKinds; ++k)
        if (economy::is_traded(k)) traded += g.econ.last->out[k] + g.econ.last->in[k];
    return kRoomSmall + kRoomTenfold * std::max(0.0, std::log10(n / kRoomPeople)) + kRoomTrade * std::min(1.0, 4.0 * traded / n);
}

// Why a practice went, in words.
std::string fade_words(int p, Against why) {
    const web::Entry &e = web::kWeb[p];
    if (why == Against::Rests) return "What it rests on has gone out of use too.";
    const char *words = why <= Against::Hands ? e.lapse[static_cast<size_t>(why)] : "";
    return *words ? words : e.lapse[static_cast<size_t>(Against::Hands)];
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
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Culture;
    e.title = sentence(who(x, pp.id)) + " " + web::kWeb[p].verb;
    e.text = "At " + town_in(g) + ": " + practice_does(p);
    std::string word = "They call it \"" + c.word[p] + "\"";
    if (c.word_from[p] >= 0 && c.word_from[p] != pp.id)
        word += ", " + who(x, c.word_from[p]) + "'s word";
    else if (!own)
        word += ", a word of their own: " + who(x, from) + "'s speech is strange to them";
    if (own) {
        // How they came to it: the route that brought them there.
        const uint8_t route = g.culture.route[static_cast<size_t>(p)];
        e.cause = std::string(web::kWeb[p].routes[route < web::kWeb[p].routes_n ? route : 0].by) + " " + word + ".";
    } else {
        e.cause = "They saw it among " + who(x, from) + ", along the ways their goods travel, and it suits them: " +
                  web::kWeb[p].fits + ". " + word + ".";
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
    if (own && *web::kWeb[p].said && said_now < chronicles::kPerSeason && !g.merged) {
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
        v.text = web::kWeb[p].said;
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

// A thing their people already do, worked out again in a region where nobody had it: no one taught them.
void tell_again(Ctx &x, const Group &g, int p) {
    const PeopleCulture *c = pc(x.s, g.people);
    if (!c || c->practice_since[p] < 0.0) return;  // the first of their people to use it: tell_practice tells it
    const int32_t region = x.world.region_of(g.cell);
    for (const Group &o : x.s.groups)
        if (o.id != g.id && o.culture.knows(p) && x.world.region_of(o.cell) == region) return;
    const web::Entry &e = web::kWeb[p];
    const uint8_t route = g.culture.route[static_cast<size_t>(p)];
    RecordEntry r;
    r.years = x.now;
    r.kind = RecordKind::Culture;
    r.title = sentence(town(g)) + " comes to " + std::string(e.short_name) + " on its own";
    r.text = "Others of " + who(x, g.people) + " have had " + std::string(e.name) + " since year " +
             thousands(year_number(x, c->practice_since[p])) + ". No one from there taught " + town_in(g) + ": they worked it out again.";
    r.cause = e.routes[route < e.routes_n ? route : 0].by;
    r.effect = practice_does(p);
    r.has_place = true;
    r.place = x.world.grid().center(g.cell);
    r.people = g.people;
    r.cause_record = c->practice_record[p];
    x.s.add(r);
}

// The last who knew how are gone. They remember that it could be done.
void forget(Ctx &x, Group &g, int p) {
    Society &s = x.s;
    GroupCulture &gc = g.culture;
    const size_t q = static_cast<size_t>(p);
    const int32_t was = gc.annal[q];
    gc.known.reset(q);
    gc.lost.set(q);
    gc.use[q] = 0.0f;
    gc.work[q] = 0.0f;
    gc.heard[q] = static_cast<float>(kHeardOf);
    gc.idle_since[q] = -1.0f;
    gc.against[q] = static_cast<uint8_t>(Against::Unknown);
    const int32_t region = x.world.region_of(g.cell);
    for (const Group &o : s.groups)
        if (o.id != g.id && o.culture.knows(p) && x.world.region_of(o.cell) == region) return;  // others near still know: no loss to tell
    Annal a;
    a.kind = AnnalKind::Lost;
    a.practice = static_cast<uint8_t>(p);
    a.cell = g.cell;
    a.region = region;
    a.group = g.id;
    a.people = g.people;
    a.years = static_cast<float>(x.now);
    a.from_annal = was;
    gc.annal[q] = add_annal(s, a);
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Culture;
    e.title = sentence(town(g)) + " forgets " + web::kWeb[p].short_name;
    e.text = "No one left at " + town_in(g) + " knows how to do it: " + practice_name(p) + " is only a thing the old spoke of.";
    e.cause = "Unused for generations, never written down, with no one set to teach it and no neighbour still doing it.";
    e.effect = "They remember it could be done: learning or working it out again comes faster than the first time.";
    e.has_place = true;
    e.place = x.world.grid().center(g.cell);
    e.people = g.people;
    s.add(e);
}

void tell_fade(Ctx &x, People &pp, int p, Against against, const Group &best) {
    const std::string why = fade_words(p, against);
    const Vec3 where = x.world.grid().center(best.cell);
    PeopleCulture &c = pp.culture;
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Culture;
    e.title = "The " + std::string(web::kWeb[p].works_name) + " of " + who(x, pp.id) + " fall out of use";
    e.text = "Since year " + thousands(year_number(x, c.practice_since[p])) + " their villages used " + practice_name(p) +
             "; now none does to speak of.";
    e.cause = why;
    e.effect = "They still know how: should the need come back, it comes back faster than it came.";
    e.has_place = true;
    e.place = where;
    e.people = pp.id;
    e.cause_record = c.practice_record[p];
    if (x.now - c.practice_faded[p] >= kRetellYears) {
        x.s.add(e);
        Annal a;
        a.kind = AnnalKind::Lapsed;
        a.practice = static_cast<uint8_t>(p);
        a.route = static_cast<uint8_t>(against);
        a.cell = best.cell;
        a.region = x.world.region_of(best.cell);
        a.group = best.id;
        a.people = pp.id;
        a.years = static_cast<float>(x.now);
        a.from_annal = best.culture.annal[static_cast<size_t>(p)];
        add_annal(x.s, a);
    }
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
    yr.traded.reserve(s.routes.size() * 2 + 16);
    yr.peoples_traded.reserve(s.contacts.size() * 2 + 8);
    yr.threat.reserve(s.contacts.size() * 2 + 8);
    for (const Route &r : s.routes) {
        if (!r.open || r.arrived <= 0.0) continue;
        for (size_t k = 1; k < r.hops.size(); ++k)
            yr.traded.push_back(pack_pair_i32(std::min(r.hops[k - 1], r.hops[k]), std::max(r.hops[k - 1], r.hops[k])));
        const Group *a = group_at(r.from), *b = group_at(r.to);
        if (a && b && a->people != b->people)
            yr.peoples_traded.push_back(pack_pair_i32(std::min(a->people, b->people), std::max(a->people, b->people)));
    }
    std::sort(yr.traded.begin(), yr.traded.end());
    yr.traded.erase(std::unique(yr.traded.begin(), yr.traded.end()), yr.traded.end());
    std::sort(yr.peoples_traded.begin(), yr.peoples_traded.end());
    yr.peoples_traded.erase(std::unique(yr.peoples_traded.begin(), yr.peoples_traded.end()), yr.peoples_traded.end());
    // Who is threatened: the last raid or war each people lived through.
    std::vector<std::pair<int32_t, double>> threat_cands;
    threat_cands.reserve(s.contacts.size() * 2 + 8);
    for (const Contact &c : s.contacts) {
        double last = c.war ? x.now : std::max(c.war_ended_years, c.raids > 0 ? c.last_raid_years : -1e9);
        const double t = std::clamp(1.0 - (x.now - last) / kThreatYears, 0.0, 1.0);
        for (const int32_t p : {c.a, c.b}) threat_cands.emplace_back(p, t);
    }
    std::sort(threat_cands.begin(), threat_cands.end(), [](const auto &u, const auto &v) { return u.first < v.first; });
    for (const auto &[p, t] : threat_cands) {
        if (yr.threat.empty() || yr.threat.back().first != p) yr.threat.emplace_back(p, t);
        else yr.threat.back().second = std::max(yr.threat.back().second, t);
    }
    // Open links, and oxen within reach of each village.
    struct Edge {
        size_t a, b;
        bool traded;
        const TradeLink *link;
    };
    std::vector<Edge> edges;
    edges.reserve(s.links.size());
    yr.livestock.assign(s.groups.size(), 0);
    yr.border.assign(s.groups.size(), 0);
    yr.busy.assign(s.groups.size(), 0);
    yr.by_sea.assign(s.groups.size(), 0);
    yr.deep.assign(s.groups.size(), 0);
    {
        const int n_cells = world.grid().cell_count();
        struct DeepScratch {
            std::vector<uint8_t> flag;
            std::vector<int32_t> touched;
        };
        static const ThreadScratch<DeepScratch> deep_scratch;
        DeepScratch &ds = deep_scratch.get();
        if (static_cast<int>(ds.flag.size()) != n_cells) {
            ds.flag.assign(static_cast<size_t>(std::max(n_cells, 0)), 0);
            ds.touched.clear();
        } else {
            for (const int32_t c : ds.touched) ds.flag[static_cast<size_t>(c)] = 0;
            ds.touched.clear();
        }
        for (const Society::OreDrawn &d : s.ore_drawn) {
            if (d.stage >= 1 && d.cell >= 0 && d.cell < n_cells && !ds.flag[static_cast<size_t>(d.cell)]) {
                ds.flag[static_cast<size_t>(d.cell)] = 1;
                ds.touched.push_back(d.cell);
            }
        }
        if (!ds.touched.empty())
            for (size_t i = 0; i < s.groups.size(); ++i) {
                const Group &g = s.groups[i];
                bool near = g.cell >= 0 && g.cell < n_cells && ds.flag[static_cast<size_t>(g.cell)] != 0;
                for (const int32_t c : world.rings(g.cell, 1))
                    if (c >= 0 && c < n_cells && ds.flag[static_cast<size_t>(c)] != 0) near = true;
                yr.deep[i] = near;
            }
    }
    for (size_t i = 0; i < s.groups.size(); ++i)
        yr.livestock[i] = s.groups[i].way == Way::Herding || s.groups[i].econ.year->in[economy::kLivestock] > 0.0;
    for (const TradeLink &l : s.links) {
        Group *a = group_at(l.a), *b = group_at(l.b);
        if (!a || !b) continue;
        const size_t ia = static_cast<size_t>(a - s.groups.data()), ib = static_cast<size_t>(b - s.groups.data());
        if (a->people != b->people) yr.border[ia] = yr.border[ib] = 1;  // open or closed: the border is there
        if (!link_closed(x, l, &yr.at).empty()) continue;
        edges.push_back({ia, ib, std::binary_search(yr.traded.begin(), yr.traded.end(), pack_pair_i32(std::min(l.a, l.b), std::max(l.a, l.b))), &l});
        if (edges.back().traded && l.land > 0.0 && a->people == b->people) yr.busy[ia] = yr.busy[ib] = 1;
        if (edges.back().traded && l.sea > 0.0) yr.by_sea[ia] = yr.by_sea[ib] = 1;
        if (a->way == Way::Herding) yr.livestock[ib] = 1;
        if (b->way == Way::Herding) yr.livestock[ia] = 1;
    }

    // Phase 3: regional connectivity for off-screen (merged) regions and the boundary between
    // watched and unwatched land, so practices and trade signals develop alike everywhere.
    struct RegPrac {
        float use = 0.0f;
        int32_t people = -1;
        int32_t cell = -1;
        int32_t annal = -1;
        int32_t from = -1;
    };
    struct RegInfo {
        std::array<RegPrac, kPractices> prac{};
        uint8_t livestock = 0;
        uint8_t coast = 0;
        int32_t landmass = -1;
        int32_t settled = 0;
        int32_t first_people = -1;
        uint8_t multi_people = 0;
    };
    std::vector<RegInfo> reg_info;
    if (s.aggregates.any) {
        const HexGrid &regions = world.regions();
        const size_t nr = static_cast<size_t>(regions.cell_count());
        reg_info.resize(nr);
        for (size_t i = 0; i < s.groups.size(); ++i) {
            const Group &g = s.groups[i];
            if (g.population <= 0.0) continue;
            const int32_t r = world.region_of(g.cell);
            if (r < 0 || static_cast<size_t>(r) >= nr) continue;
            RegInfo &ri = reg_info[static_cast<size_t>(r)];
            if (ri.landmass < 0) ri.landmass = world.landmass(g.cell);
            if (g.way == Way::Herding || g.econ.year->in[economy::kLivestock] > 0.0) ri.livestock = 1;
            if (world.land(g.cell).coast) ri.coast = 1;
            if (!g.survival.mobile()) {
                ++ri.settled;
                if (ri.first_people < 0) ri.first_people = g.people;
                else if (ri.first_people != g.people) ri.multi_people = 1;
                for (int p = 0; p < kPractices; ++p) {
                    if (!g.culture.uses(p)) continue;
                    RegPrac &rp = ri.prac[static_cast<size_t>(p)];
                    if (g.culture.use[static_cast<size_t>(p)] > rp.use) {
                        rp.use = g.culture.use[static_cast<size_t>(p)];
                        rp.people = g.people;
                        rp.cell = g.cell;
                        rp.annal = g.culture.annal[static_cast<size_t>(p)];
                        rp.from = g.culture.from[static_cast<size_t>(p)];
                    }
                }
            }
        }
        for (size_t i = 0; i < s.groups.size(); ++i) {
            const Group &g = s.groups[i];
            if (!g.merged || g.population <= 0.0) continue;
            const int32_t r = world.region_of(g.cell);
            if (r < 0 || static_cast<size_t>(r) >= nr) continue;
            const RegInfo &ri = reg_info[static_cast<size_t>(r)];
            const int32_t lm = world.landmass(g.cell);
            const People *pp = s.people_of(g.people);
            const bool sails = pp && pp->sail_since >= 0.0;
            if (ri.livestock) yr.livestock[i] = 1;
            if (ri.multi_people) yr.border[i] = 1;
            if (!g.survival.mobile() && ri.settled >= 3) yr.busy[i] = 1;
            if (!g.survival.mobile() && world.land(g.cell).coast && ri.settled >= 3 && ri.coast) yr.by_sea[i] = 1;
            for (int e = regions.neighbor_begin(r); e < regions.neighbor_end(r); ++e) {
                const RegInfo &nb = reg_info[static_cast<size_t>(regions.neighbor(e))];
                if (nb.settled == 0 && !nb.livestock) continue;
                const bool same_land = lm >= 0 && nb.landmass == lm;
                const bool sea_hop = sails && world.land(g.cell).coast && nb.coast;
                if (!same_land && !sea_hop) continue;
                if (nb.livestock) yr.livestock[i] = 1;
                if (nb.multi_people || (nb.first_people >= 0 && nb.first_people != g.people)) yr.border[i] = 1;
                if (!g.survival.mobile() && same_land && nb.settled > 0 && (nb.first_people == g.people || nb.multi_people))
                    yr.busy[i] = 1;
                if (!g.survival.mobile() && sea_hop && nb.settled > 0) yr.by_sea[i] = 1;
            }
        }
    }

    // Experience: what this year's trouble taught each village.
    // Before the first village: bands and camps are not villages. They keep the habits they had and
    // their people's beliefs, and come only to what suits a roaming life (the web's `roams`: fish
    // weirs, tended wild land). In all else they accumulate no need, learn and give up no practice.
    auto open_to = [&](const Group &g, int p) { return !g.survival.mobile() || web::kWeb[p].roams; };
    for (size_t i = 0; i < s.groups.size(); ++i) {
        Group &g = s.groups[i];
        GroupCulture &gc = g.culture;
        SignalCache sc;
        // Every route that is open to them, and what pushes them along it this year.
        const Able able = able_of(gc, static_cast<float>(kUsed));
        for (int p = 0; p < kPractices; ++p) {
            const web::Entry &e = web::kWeb[p];
            if (!open_to(g, p)) continue;
            double push = 0.0, best = 0.0;
            if (all_met(e.needs, e.needs_n, able))
                for (int k = 0; k < e.routes_n; ++k) {
                    const web::Route &r = e.routes[k];
                    if (!all_met(r.needs, r.needs_n, able)) continue;
                    double here = 0.0;
                    for (int j = 0; j < r.push_n; ++j)
                        here += r.push[j].weight * signal_cached(x, g, i, yr, static_cast<web::Signal>(r.push[j].what), sc);
                    push += here;
                    if (here > best) {
                        best = here;
                        if (!gc.knows(p)) gc.route[static_cast<size_t>(p)] = static_cast<uint8_t>(k);
                    }
                }
            float &need = gc.need[static_cast<size_t>(p)];
            need = std::min(kMostNeed, need * static_cast<float>(kNeedDecay) + static_cast<float>(push));
        }
    }
    // Hearing: a year of a neighbour's practice along an open link (and across/within merged regions).
    std::vector<std::pair<uint64_t, double>> under;
    under.reserve(s.contacts.size() + 8);
    auto under_of = [&](int32_t pa, int32_t pb) {
        if (pa == pb || pa < 0 || pb < 0) return 1.0;
        const uint64_t key = pack_pair_i32(std::min(pa, pb), std::max(pa, pb));
        const auto it = std::lower_bound(under.begin(), under.end(), key,
                                         [](const auto &e, uint64_t k) { return e.first < k; });
        if (it != under.end() && it->first == key) return it->second;
        const double val = understanding(s, pa, pb, x.now);
        under.emplace(it, key, val);
        return val;
    };
    // What a neighbour in reach still does is not forgotten.
    std::vector<Known> near_use(s.groups.size());
    for (const Edge &e : edges) {
        for (int p = 0; p < kPractices; ++p) {
            if (s.groups[e.a].culture.uses(p)) near_use[e.b].set(static_cast<size_t>(p));
            if (s.groups[e.b].culture.uses(p)) near_use[e.a].set(static_cast<size_t>(p));
        }
    }
    auto hear_one = [&](Group &taker, const Able &able, int p, double rate, float giver_use, int32_t giver_people,
                        int32_t giver_from, int32_t giver_cell, int32_t giver_annal) {
        // Those who lack what it rests on only learn that it can be done.
        const double most = can_know(web::kWeb[p], able) ? 1.0 : kHeardMost;
        const double heard = taker.culture.heard[p];
        const float next_heard =
            f01(std::max(heard, std::min(most, heard + rate * giver_use / web::kHopYears[web::kWeb[p].carry])));
        taker.culture.heard[p] = next_heard;
        // Remember who they first heard it from while learning or glimpsing (used for stimulus diffusion and hints).
        if (next_heard > heard && taker.culture.annal[p] < 0 && giver_annal >= 0) taker.culture.annal[p] = giver_annal;
        if (taker.culture.heard[p] >= 1.0f) {
            taker.culture.known.set(static_cast<size_t>(p));
            taker.culture.route[p] = kTaught;
            taker.culture.from[p] = giver_people != taker.people ? giver_people : giver_from;
            taker.culture.idle_since[p] = static_cast<float>(x.now);
            const int32_t region = world.region_of(taker.cell);
            if (!region_has_annal(s, region, p) || !people_has_annal(s, taker.people, p) || taker.culture.lost[p]) {
                Annal an;
                an.kind = AnnalKind::Learned;
                an.practice = static_cast<uint8_t>(p);
                an.route = kTaught;
                an.how = static_cast<uint8_t>(LearnWay::Trade);
                an.cell = taker.cell;
                an.region = region;
                an.group = taker.id;
                an.people = taker.people;
                an.years = static_cast<float>(x.now);
                an.from_annal = giver_annal;
                an.from_cell = giver_cell;
                const int32_t id = add_annal(s, an);
                if (id >= 0) taker.culture.annal[p] = id;
            } else {
                taker.culture.annal[p] = giver_annal;
            }
        }
    };
    for (const Edge &e : edges) {
        Group &a = s.groups[e.a], &b = s.groups[e.b];
        const double u = under_of(a.people, b.people);
        for (int dir = 0; dir < 2; ++dir) {
            const Group &giver = dir == 0 ? a : b;
            Group &taker = dir == 0 ? b : a;
            // Written ways can be read where the speech is strange; keepers and schools teach what must be taught.
            const double read = giver.culture.uses(kWriting) ? std::max(u, kReadAcross) : u;
            const double rate = (e.traded ? 1.0 : kHearIdle) * (0.3 + 0.7 * read);
            const double teach = 1.0 + kTeach * teaching_strength(giver);
            Able able;
            bool worked_out = false;
            for (int p = 0; p < kPractices; ++p) {
                if (!giver.culture.uses(p) || taker.culture.knows(p)) continue;
                if (!worked_out) {
                    able = able_of(taker.culture, static_cast<float>(kUsed));
                    worked_out = true;
                }
                hear_one(taker, able, p, rate * (web::kWeb[p].carry == 0 ? 1.0 : teach), giver.culture.use[p], giver.people,
                         giver.culture.from[p], giver.cell, giver.culture.annal[p]);
            }
        }
    }
    // And over the sea, from those whose ships still meet: sailors' tales.
    for (const Contact &c : s.contacts) {
        if (!c.sea || !c.current || c.war) continue;
        Group *a = s.group(c.group_a), *b = s.group(c.group_b);
        if (!a || !b || a->population <= 0.0 || b->population <= 0.0) continue;
        const double rate = kSeaTales * (0.3 + 0.7 * under_of(a->people, b->people));
        for (int dir = 0; dir < 2; ++dir) {
            const Group &giver = dir == 0 ? *a : *b;
            Group &taker = dir == 0 ? *b : *a;
            const Able able = able_of(taker.culture, static_cast<float>(kUsed));
            for (int p = 0; p < kPractices; ++p)
                if (giver.culture.uses(p) && !taker.culture.knows(p))
                    hear_one(taker, able, p, rate, giver.culture.use[p], giver.people, giver.culture.from[p], giver.cell,
                             giver.culture.annal[p]);
        }
    }
    if (s.aggregates.any && !reg_info.empty()) {
        const HexGrid &regions = world.regions();
        const size_t nr = reg_info.size();
        for (Group &taker : s.groups) {
            if (taker.population <= 0.0 || taker.survival.mobile()) continue;
            const int32_t r = world.region_of(taker.cell);
            if (r < 0 || static_cast<size_t>(r) >= nr) continue;
            const bool r_merged = s.aggregates.merged[static_cast<size_t>(r)] != 0;
            const int32_t lm = world.landmass(taker.cell);
            const bool coastal = world.land(taker.cell).coast;
            const People *tpp = s.people_of(taker.people);
            const bool t_sails = tpp && tpp->sail_since >= 0.0;
            Able able;
            bool worked_out = false;
            auto pull_region = [&](int32_t sr, double base_rate) {
                const RegInfo &src = reg_info[static_cast<size_t>(sr)];
                if (src.settled == 0) return;
                for (int p = 0; p < kPractices; ++p) {
                    const RegPrac &rp = src.prac[static_cast<size_t>(p)];
                    if (rp.use < static_cast<float>(kUsed) || taker.culture.knows(p)) continue;
                    if (!worked_out) {
                        able = able_of(taker.culture, static_cast<float>(kUsed));
                        worked_out = true;
                    }
                    const double u = under_of(taker.people, rp.people);
                    hear_one(taker, able, p, base_rate * (0.3 + 0.7 * u), rp.use, rp.people, rp.from, rp.cell, rp.annal);
                }
            };
            if (r_merged) pull_region(r, 0.45);
            for (int e = regions.neighbor_begin(r); e < regions.neighbor_end(r); ++e) {
                const int32_t nb = regions.neighbor(e);
                const bool nb_merged = s.aggregates.merged[static_cast<size_t>(nb)] != 0;
                if (!r_merged && !nb_merged) continue;  // both in full: already handled by s.links
                const RegInfo &nri = reg_info[static_cast<size_t>(nb)];
                if (nri.settled == 0) continue;
                const bool same_land = lm >= 0 && nri.landmass == lm;
                const People *npp = nri.first_people >= 0 ? s.people_of(nri.first_people) : nullptr;
                const bool sea_hop = coastal && nri.coast && (t_sails || (npp && npp->sail_since >= 0.0));
                if (!same_land && !sea_hop) continue;
                pull_region(nb, 0.22);
            }
        }
    }
    const auto used_near = [&](const Group &g, int p) {
        const int32_t r = world.region_of(g.cell);
        if (r < 0 || static_cast<size_t>(r) >= reg_info.size()) return false;
        const auto there = [&](int32_t region) { return reg_info[static_cast<size_t>(region)].prac[static_cast<size_t>(p)].use > 0.0f; };
        if (there(r)) return true;
        const HexGrid &regions = world.regions();
        for (int e = regions.neighbor_begin(r); e < regions.neighbor_end(r); ++e)
            if (there(regions.neighbor(e))) return true;
        return false;
    };
    // Working it out themselves, taking it up, letting it go.
    for (size_t i = 0; i < s.groups.size(); ++i) {
        Group &g = s.groups[i];
        GroupCulture &gc = g.culture;
        const LandYield &y = world.land(g.cell);
        const Able able = able_of(gc, static_cast<float>(kUsed));
        SignalCache sc;
        std::array<Worth, kPractices> worth;
        std::array<double, kPractices> target{};
        std::array<int, kPractices> order{};
        for (int p = 0; p < kPractices; ++p) {
            const size_t q = static_cast<size_t>(p);
            order[q] = p;
            if (!open_to(g, p)) continue;
            worth[q] = worth_of(x, g, i, yr, p, able, sc);
            if (gc.knows(p)) continue;
            // Years of trouble and trying add up, faster once they know it can be done.
            if (worth[q].fit > kWorthDoing && worth[q].against != Against::Rests) {
                const web::Entry &e = web::kWeb[p];
                const bool untold = gc.heard[q] < kHeardOf;
                gc.work[q] += static_cast<float>(std::min(1.0, static_cast<double>(gc.need[q])) * (gc.heard[q] >= kHeardOf ? kHeardHelps : 1.0) /
                                                 web::kGradeYears[e.grade]);
                if (gc.work[q] >= hidden_amount(world.seed(), world.region_of(g.cell), p)) {
                    const uint8_t chosen_route = gc.route[q] < e.routes_n ? gc.route[q] : 0;
                    const int32_t heard_from = untold ? -1 : gc.annal[q];
                    gc.known.set(q);
                    if (p == kCanals || p == kPlough || p == kMasonry)
                        sc.ready.reset(static_cast<unsigned>(web::Signal::Digging));
                    gc.from[q] = g.people;
                    gc.heard[q] = 1.0f;
                    gc.idle_since[q] = static_cast<float>(x.now);
                    const int32_t region = world.region_of(g.cell);
                    if (!region_has_annal(s, region, p) || !people_has_annal(s, g.people, p) || gc.lost[q]) {
                        Annal an;
                        an.kind = AnnalKind::WorkedOut;
                        an.practice = static_cast<uint8_t>(p);
                        an.route = chosen_route;
                        an.cell = g.cell;
                        an.region = region;
                        an.group = g.id;
                        an.people = g.people;
                        an.years = static_cast<float>(x.now);
                        an.from_annal = heard_from;
                        if (heard_from >= 0 && static_cast<size_t>(heard_from) < s.annals.size())
                            an.from_cell = s.annals[static_cast<size_t>(heard_from)].cell;
                        an.rests = find_rests(gc, p, chosen_route);
                        // Record the strongest 1-2 signals on the chosen route that drove this discovery.
                        const web::Route &rt = e.routes[chosen_route];
                        std::array<std::pair<double, uint8_t>, 4> scored{};
                        for (int j = 0; j < rt.push_n; ++j) {
                            const double sv = signal_cached(x, g, i, yr, static_cast<web::Signal>(rt.push[j].what), sc);
                            scored[static_cast<size_t>(j)] = {rt.push[j].weight * (sv > 0.0 ? sv + 1.0 : 0.001),
                                                              static_cast<uint8_t>(rt.push[j].what)};
                        }
                        std::stable_sort(scored.begin(), scored.begin() + rt.push_n,
                                         [](const auto &a, const auto &b) { return a.first > b.first; });
                        an.how = static_cast<uint8_t>(std::min(2, rt.push_n));
                        for (int j = 0; j < an.how; ++j) an.causes[static_cast<size_t>(j)] = scored[static_cast<size_t>(j)].second;
                        const int32_t id = add_annal(s, an);
                        if (id >= 0) gc.annal[q] = id;
                    } else if (gc.annal[q] < 0) {
                        gc.annal[q] = find_arrival_annal(s, region, g.people, p);
                    }
                    if (untold) tell_again(x, g, p);
                }
            }
        }
        // Their hands go first to what suits them best; what they already do, and what would ease the trouble they are in,
        // has the better of it.
        std::array<double, kPractices> scores{};
        for (int p = 0; p < kPractices; ++p) {
            const size_t q = static_cast<size_t>(p);
            scores[q] = worth[q].full + kHabit * gc.use[q] +
                        (worth[q].full > 0.0 ? kPressing * std::min(1.0, static_cast<double>(gc.need[q])) : 0.0);
        }
        std::sort(order.begin(), order.end(), [&](int a, int b) {
            const double sa = scores[static_cast<size_t>(a)], sb = scores[static_cast<size_t>(b)];
            return sa != sb ? sa > sb : a < b;
        });
        gc.trying = static_cast<int16_t>(trying(world.seed(), world.region_of(g.cell), gc));
        double room = craft_room(g);
        for (const int p : order) {
            const size_t q = static_cast<size_t>(p);
            if (!open_to(g, p)) continue;
            Against why = Against::Unknown;
            if (gc.knows(p)) {
                const double hands = web::kWeb[p].hands * worth[q].full;
                const double got = hands > 0.0 ? std::clamp(room / hands, 0.0, 1.0) : 0.0;
                room = std::max(0.0, room - hands);
                target[q] = worth[q].full * got;
                why = worth[q].against == Against::None && target[q] < kUsed ? Against::Hands : worth[q].against;
            }
            gc.against[q] = static_cast<uint8_t>(why);
        }
        for (int pi = 0; pi < kPractices; ++pi) {
            const size_t p = static_cast<size_t>(pi);
            if (!open_to(g, pi)) continue;
            const float before = gc.use[p];
            if (gc.use[p] < target[p])
                gc.use[p] = f01(std::min(target[p], gc.use[p] + kAdoptPerYear + kNeedSpeedsUp * std::min(1.0, static_cast<double>(gc.need[p]))));
            else
                gc.use[p] = f01(std::max(target[p], gc.use[p] - kFadePerYear * (p == kPalisades ? 1.5 : 1.0)));
            // Built of what the land gives: stone where timber is short.
            if (before < 0.01f && gc.use[p] >= 0.01f && (p == kPalisades || p == kGranaries)) {
                const bool short_of_timber = y.forest < 0.25 || g.econ.timber_met < 0.6;
                gc.stone[p] = short_of_timber;
            }
            // Track how long a known practice has gone unused here, and log century-long refusals.
            if (gc.uses(pi)) {
                gc.idle_since[p] = -1.0f;
            } else if (gc.knows(pi)) {
                if (gc.idle_since[p] < 0.0f) gc.idle_since[p] = static_cast<float>(x.now);
                const Against why = static_cast<Against>(gc.against[p]);
                if (x.now - gc.idle_since[p] >= kRefusalYears && why != Against::None && why != Against::Unknown) {
                    const int32_t region = world.region_of(g.cell);
                    if (!region_has_refusal(s, region, pi)) {
                        Annal an;
                        an.kind = AnnalKind::Refused;
                        an.practice = static_cast<uint8_t>(pi);
                        an.route = gc.against[p];
                        an.cell = g.cell;
                        an.region = region;
                        an.group = g.id;
                        an.people = g.people;
                        an.years = static_cast<float>(x.now);
                        an.from_annal = gc.annal[p];
                        add_annal(s, an);
                    }
                }
            }
        }
        // What only a few knew, unused and unwritten where nobody near still does it, can be forgotten.
        if (!g.survival.mobile() && g.population < kForgetPeople && record_level(g) < kKnotRecord &&
            teaching_strength(g) < 0.25)
            for (int p = 0; p < kPractices; ++p) {
                const size_t q = static_cast<size_t>(p);
                const web::Entry &e = web::kWeb[p];
                if (!gc.knows(p) || gc.uses(p) || near_use[i][q] || e.grade < kForgetGrade || e.carry == 0 ||
                    gc.idle_since[q] < 0.0f || x.now - gc.idle_since[q] < kForgetYears)
                    continue;
                if (g.merged && used_near(g, p)) continue;  // off screen: anyone in the region or beside it
                forget(x, g, p);
            }
        // Where each capability was first used: the knowledge view's fronts.
        if (g.cell >= 0 && g.cell < world.grid().cell_count()) {
            const std::vector<Known> &bits = first_use_bits(s, world.grid().cell_count());
            for (int p = 0; p < kPractices; ++p) {
                if (!gc.uses(p) || bits[static_cast<size_t>(g.cell)][static_cast<size_t>(p)] || s.first_uses.size() >= Society::kMaxFirstUses) continue;
                s.first_uses.push_back({g.cell, g.people, static_cast<int16_t>(p), static_cast<float>(x.now)});
                s.derived.first_use_bits[static_cast<size_t>(g.cell)].set(static_cast<size_t>(p));
                s.derived.first_use_bits_count = s.first_uses.size();
            }
        }
        // Palisades take timber to keep.
        if (gc.use[kPalisades] > 0.0f && !gc.stone[kPalisades]) {
            const double want = kPalisadeTimber * economy::kNeedTimber * g.population * gc.use[kPalisades];
            const double take = std::min(want, g.econ.stock[economy::kTimber]);
            g.econ.stock[economy::kTimber] -= take;
            g.econ.year.write().used[economy::kTimber] += take;
        }
    }

    // Roads: villages of one people that both build roads lay one along the
    // busy way between them, a few dozen cells a year at most for each people.
    {
        const int cells = world.grid().cell_count();
        if (s.derived.road_at.size() != static_cast<size_t>(cells) || s.derived.road_at_count != s.roads.size()) {
            s.derived.road_at.assign(static_cast<size_t>(cells), 0);
            for (const Society::Road &r : s.roads) s.derived.road_at[static_cast<size_t>(r.cell)] = 1;
            s.derived.road_at_count = s.roads.size();
        }
        std::vector<std::pair<int32_t, int>> laid;
        laid.reserve(s.peoples.size());
        auto laid_of = [&](int32_t pid) -> int & {
            const auto it = std::lower_bound(laid.begin(), laid.end(), pid,
                                             [](const auto &e, int32_t id) { return e.first < id; });
            if (it != laid.end() && it->first == pid) return it->second;
            return laid.emplace(it, pid, 0)->second;
        };
        for (const Edge &e : edges) {
            const Group &a = s.groups[e.a], &b = s.groups[e.b];
            if (!e.traded || a.people != b.people || !a.culture.uses(kRoads) || !b.culture.uses(kRoads)) continue;
            const TradeLink &l = *e.link;
            int &n = laid_of(a.people);
            for (size_t k = 0; k < l.path.size() && n < kRoadCellsPerYear; ++k) {
                const int32_t c = l.path[k];
                // Over land only: a road ends at the water.
                const bool land_step = (k < l.modes.size() && l.modes[k] == TravelMode::Land) ||
                                       (k > 0 && k - 1 < l.modes.size() && l.modes[k - 1] == TravelMode::Land);
                if (c < 0 || c >= cells || !land_step || s.derived.road_at[static_cast<size_t>(c)]) continue;
                s.derived.road_at[static_cast<size_t>(c)] = 1;
                s.roads.push_back({c, a.people, static_cast<float>(x.now)});
                s.derived.road_at_count = s.roads.size();
                ++n;
            }
        }
        sync_roads(s, world);
    }

    // Each people: what its villages practise, believe, and how they coordinate.
    for (People &pp : s.peoples) {
        PeopleCulture &c = pp.culture;
        double pop = 0.0, farm = 0.0, flooded = 0.0, hungry = 0.0, guest = 0.0, shared = 0.0, works = 0.0, foreign = 0.0;
        int villages = 0, reckoners = 0, lawyers = 0, keepers_of_custom = 0;
        Group *big = nullptr;
        for (size_t gi = 0; gi < s.groups.size(); ++gi) {
            Group &g = s.groups[gi];
            if (g.people != pp.id || g.survival.mobile()) continue;  // villages only (bands and camps aren't)
            ++villages;
            pop += g.population;
            const LandYield &y = world.land(g.cell);
            if (g.way == Way::Farming) farm += g.population;
            if (g.way == Way::Farming && y.river && g.harvest_flood > 0.12) flooded += g.population;
            if (g.econ.hungry_year) hungry += g.population;
            works += g.population * g.culture.use[kCanals];
            const GroupCulture &k = g.culture;
            reckoners += k.uses(kWeights) || k.uses(kKnots) || k.uses(kWriting) || k.uses(kMemoryKeeping) || k.uses(kShellMoneyUse) ||
                         k.uses(kCoin);
            lawyers += k.uses(kWrittenLaw);
            keepers_of_custom += k.uses(kMemoryKeeping);
            // Off-screen villages have no explicit Route records; count their regional grain sharing
            // and border trade so coordination, polity, accord and roads develop alike off screen.
            if (g.merged && g.econ.last->in[economy::kGrain] > 0.0) {
                shared += g.econ.last->in[economy::kGrain];
                if (yr.border[gi]) foreign += g.econ.last->in[economy::kGrain];
            }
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
                if (g.people == pp.id && open_to(g, p) && (!best || g.culture.use[p] > best->culture.use[p])) best = &g;
            if (!best) continue;
            if (c.practice_since[p] < 0.0 && best->culture.use[p] >= kUsed) {
                if (x.now - c.practice_faded[p] < kRetellYears) {
                    c.practice_since[p] = x.now;  // back again soon after it went: the map shows it, the record has told it
                    continue;
                }
                tell_practice(x, pp, p, *best);
            } else if (c.practice_since[p] >= 0.0 && best->culture.use[p] < kFaded) {
                tell_fade(x, pp, p, static_cast<Against>(best->culture.against[static_cast<size_t>(p)]), *best);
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
        c.legitimacy += std::clamp(kLegitimacyStart - c.legitimacy, -kLegitimacyDrift, kLegitimacyDrift);
        // A form long held, and held rightful, outlasts a weak spell.
        const double settled_in = was == Polity::Bands ? 0.0
                                  : kSettledHold * std::clamp((x.now - c.polity_since) / kOldRule, 0.0, 1.0) * c.legitimacy;
        const double hold = kPolityHold + settled_in;
        if (c.coordination < kEldersFrom - (was != Polity::Bands ? hold : 0.0)) now = Polity::Bands;
        else if (c.hierarchy >= kChiefsFrom - (was == Polity::Chiefs ? hold : 0.0) &&
                 c.coordination >= kChiefsCoordination - (was == Polity::Chiefs ? hold : 0.0) && big)
            now = Polity::Chiefs;
        else if (villages >= kLeagueVillages && share + trade >= kLeagueFrom - (was == Polity::League ? hold : 0.0) &&
                 reckoners >= kLeagueReckoners * villages && c.coordination >= kChiefsCoordination - (was == Polity::League ? hold : 0.0))
            now = Polity::League;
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
            } else if (now == Polity::League) {
                e.title = "The villages of " + who(x, pp.id) + " bind themselves in a league";
                e.text = "Their councils send go-betweens to one another and settle what passes between them; no one rules the rest.";
                e.cause = "So much passes between their villages and beyond that it must be agreed, and they can keep count of it: " + reasons + ".";
                e.effect = "Members lend to one another on the league's word and turn out together; each gives a little of its harvest to the meetings.";
                e.next = "It lasts while the exchange does.";
            } else if (now == Polity::Elders) {
                e.title = sentence(who(x, pp.id)) + (was == Polity::Chiefs ? " turn from their chief" : was == Polity::League ? " let their league go" : " meet in councils");
                e.text = was == Polity::Chiefs ? "No one man decides for them now: each village's elders meet, as before the chief."
                                               : "The elders of their villages meet to decide together what no village can do alone.";
                e.cause = was == Polity::Chiefs
                              ? "The chief lost his hold: " +
                                    (c.tension > 0.5    ? std::string("his villages refused his share")
                                     : war_recent < 0.3 ? std::string("the wars that made the chiefs are a lifetime past")
                                                        : std::string("without works to dig together, the villages need no one man to decide")) +
                                    "."
                              : was == Polity::League ? "Too little passes between their villages now to hold them to one another."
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
                // A share set down, or fixed by custom, is borne with less quarrel.
                const double ease = lawyers > 0 ? kWrittenEase : keepers_of_custom > 0 ? kCustomEase : 0.0;
                c.tension += (1.0 - ease) * (0.6 * hungry_paying / pop + 0.1 * far / pop);
                c.legitimacy = std::max(0.0, c.legitimacy - 0.05 * (1.0 - ease) * hungry_paying / pop);
                if (c.tension >= kTensionBreaks * (kBearsBase + c.legitimacy)) {
                    c.legitimacy = std::max(0.0, c.legitimacy - 0.15);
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
        if (c.polity == Polity::League)
            for (Group &g : s.groups)
                if (g.people == pp.id && !g.survival.mobile()) {
                    econ_follow(g);
                    econ_take(g, kLeagueDues * (g.way == Way::Farming ? g.last_harvest : 0.25 * g.stores), true);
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
        const bool traded = ct.current && !ct.war && std::binary_search(yr.peoples_traded.begin(), yr.peoples_traded.end(), pack_pair_i32(ct.a, ct.b));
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
