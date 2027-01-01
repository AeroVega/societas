// Peoples and the legendary biomes (sim/wonders.h): what clearing and cutting take of them, what a people
// comes to call one and to do about it, and the word that is left when one is gone.
#include <algorithm>
#include <cmath>
#include <map>

#include "societas/sim/simulation.h"
#include "societas/sim/wonders.h"
#include "society_internal.h"

namespace societas::detail {

using namespace wonders;

namespace {

constexpr double kClearedKm2 = 0.045;    // the woodland a person's fires, herds and fields keep down
constexpr double kPannedKm2 = 0.004;     // and of a salt pan, which has little to clear
constexpr double kCutKm2 = 0.011;        // glass forest felled for a unit of its heartwood
constexpr double kSpared = 0.25;         // the share of that wear where the place is held sacred
constexpr float kKnowsYears = 25.0f;     // beside it this long, a people has a word for it and a way with it
constexpr double kDwindled = 0.45;       // the share of its first ground at which those who cut it think again

struct Words {
    const char *seen;        // what stands there, in a sentence that follows "where"
    const char *why;         // how it came to be, as far as anyone there can tell
    const char *worked, *kept, *shunned, *passed;
    const char *gone;
};
const Words &words(int kind) {
    static const Words glass{
        "the trees are pale and hard as shell, and the light comes through them",
        "Old ash lies under the soil, and rain the year round carries it into the wood.",
        "They fell the pale trees for the heartwood, which splits to an edge, takes a polish and holds water. What is cut takes many lifetimes to grow again.",
        "Nobody cuts there. The dead are carried under the trees, and what falls is left where it fell.",
        "They say a voice put into that forest comes back changed. Children are kept out of it, and paths go round.",
        "The wood blunts their axes and will not burn, so they leave it to the animals.",
        "Where it stood there is ash soil, good for fields. The splinters still turn up under the plough."};
    static const Words mirror{
        "the ground is white and flat to the edge of sight, and after the rains the whole sky lies in it",
        "Water runs in and no river leaves. What it carried stays when the sun has taken it.",
        "They cut the crust in the dry months and carry it away in blocks. The next flood lays it down again.",
        "They go there when the water is a hand deep and there is sky above and below, and speak to those who went before. No salt is cut.",
        "There is no edge to walk towards out there, and some who went did not come back. They keep to the shore.",
        "Nothing they plant will grow in it, and they have salt enough. They go round.",
        "The water runs elsewhere, or stays. The white ground is gone under it, or under grass."};
    static const Words other{"the country is like nothing else they know", "Nobody there can say why.", "They live by it.", "They hold it sacred.",
                             "They keep away.", "They pay it no heed.", "It is gone."};
    return kind == kGlasswood ? glass : kind == kMirrorBasin ? mirror : other;
}

int32_t tell(Ctx &x, const Group &g, const Region &r, std::string title, std::string text, std::string cause, std::string next) {
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Culture;
    e.title = std::move(title);
    e.text = std::move(text);
    e.cause = std::move(cause);
    e.next = std::move(next);
    e.has_place = true;
    e.place = x.world.grid().center(r.living() ? r.heart : g.cell);
    e.people = g.people;
    return x.s.add(e).id;
}

const char *way_words(const Words &w, Stance s) {
    return s == Stance::Worked ? w.worked : s == Stance::Kept ? w.kept : s == Stance::Shunned ? w.shunned : w.passed;
}

Stance stance_of(const Ctx &x, const People &p, const Region &r) {
    // Those with chiefs to please find a use for a rare thing. For the rest it is their own turn of mind.
    const double chiefs = std::clamp(static_cast<double>(p.culture.hierarchy), 0.0, 1.0);
    const double worked = 0.42 + 0.3 * chiefs, kept = 0.27 - 0.1 * chiefs, shunned = r.kind == kMirrorBasin ? 0.08 : 0.15;
    const double u = unit(key_of(x.world.seed() ^ 0x57A2CEull, static_cast<uint64_t>(p.id), static_cast<uint64_t>(r.id), 0));
    return u < worked ? Stance::Worked : u < worked + kept ? Stance::Kept : u < worked + kept + shunned ? Stance::Shunned : Stance::Passed;
}

}  // namespace

void yearly_wonders(Ctx &x) {
    Society &s = x.s;
    State &st = s.wonders;
    const int32_t year = s.year_index();
    if (st.regions.empty() || year % kStepYears != 0 || year <= st.year) return;
    SocietyWorld &world = x.world;

    // Who lives on or beside which, and what each place takes of the ground round it.
    std::map<int32_t, double> taken;
    struct Beside {
        size_t group;
        int32_t region;
    };
    std::vector<Beside> beside;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const Group &g = s.groups[i];
        if (g.population <= 0.0 || g.cell < 0) continue;
        std::vector<std::pair<int32_t, double>> ground;  // the cells of it within their reach
        const Region *r = nullptr;
        double km2 = 0.0;
        for (const int32_t c : world.rings(g.cell, 1)) {
            const Region *o = st.region_at(c);
            if (!o || (r && o != r)) continue;
            r = o;
            const double a = world.grid().area(c) * world.radius_km() * world.radius_km();
            ground.push_back({c, a});
            km2 += a;
        }
        if (!r) continue;
        beside.push_back({i, r->id});
        const Tie *t = st.tie(g.people, r->id);
        const double care = t && t->stance == Stance::Kept ? kSpared : 1.0;
        double wear = g.population * (r->kind == kMirrorBasin ? kPannedKm2 : kClearedKm2) * care;
        // What is felled stays bare for as long as the forest takes to come back over it.
        if (r->kind == kGlasswood) wear += g.econ.last->made[economy::kGlasswood] * kCutKm2 * rules(r->kind).grow_years;
        for (const auto &[c, a] : ground) taken[c] += wear / km2;
    }
    std::vector<std::pair<int32_t, float>> list;
    for (const auto &[c, share] : taken) list.push_back({c, static_cast<float>(std::min(share, 0.98))});
    const uint64_t was = st.serial;
    wonders::step(st, world, year, x.now, list);
    if (st.serial != was) world.set_wonders(st);

    // What each people has seen, and what it comes to make of it.
    for (const Beside &b : beside) {
        const Group &g = s.groups[b.group];
        if (g.people < 0 || st.tie(g.people, b.region)) continue;
        Tie t;
        t.people = g.people;
        t.region = b.region;
        // A people that parted from another beside it keeps the word and the ways.
        const People *p = s.people_of(g.people);
        if (const Tie *old = p && p->parent >= 0 ? st.tie(p->parent, b.region) : nullptr) {
            t = *old;
            t.people = g.people;
        }
        const auto at = std::lower_bound(st.ties.begin(), st.ties.end(), t, [](const Tie &a, const Tie &o) { return std::pair(a.people, a.region) < std::pair(o.people, o.region); });
        st.ties.insert(at, t);
    }
    for (Tie &t : st.ties) {
        const Region *r = st.region(t.region);
        if (!r || t.over) continue;
        const Group *g = nullptr;  // the largest of their places beside it
        for (const Beside &b : beside)
            if (const Group &o = s.groups[b.group]; b.region == t.region && o.people == t.people && (!g || o.population > g->population)) g = &o;
        const Words &w = words(r->kind);
        if (!r->living()) {
            t.over = true;
            if (t.stance == Stance::None) continue;
            for (const Group &o : s.groups)
                if (o.people == t.people && (!g || o.population > g->population)) g = &o;
            if (!g) continue;
            tell(x, *g, *r, t.name + " is gone", "There was a country called " + t.name + ", where " + w.seen + ". The old people of " + who(x, t.people) + " say they saw the last of it.",
                 r->end == End::People ? "It was cut and cleared faster than it could grow." : "The land and its weather changed, and it did not.", w.gone);
            continue;
        }
        if (!g) continue;
        t.met += static_cast<float>(kStepYears);
        const People *p = s.people_of(t.people);
        if (!p) continue;
        const std::string us = who(x, t.people);
        if (t.stance == Stance::None && t.met >= kKnowsYears) {
            t.stance = stance_of(x, *p, *r);
            t.since = static_cast<float>(x.now);
            t.name = person_name(world.seed(), key_of(world.seed(), 0x3013ull, static_cast<uint64_t>(t.people), static_cast<uint64_t>(t.region)));
            t.record = tell(x, *g, *r, "The country they call " + t.name,
                            "Beyond " + (g->name.empty() ? g->place : g->name) + " is a country where " + w.seen + ". " + sentence(us) + " call it " + t.name + ".", w.why, way_words(w, t.stance));
        } else if (t.stance == Stance::Worked && r->end != End::Ground && r->now_km2 < kDwindled * r->first_km2 &&
                   unit(key_of(world.seed() ^ 0x7E12ull, static_cast<uint64_t>(t.people), static_cast<uint64_t>(t.region), static_cast<uint64_t>(year))) < 0.18) {
            // Those who have watched it shrink may stop before it is gone.
            t.stance = Stance::Kept;
            t.since = static_cast<float>(x.now);
            tell(x, *g, *r, sentence(us) + " leave " + t.name + " to grow", "The grandparents of " + us + " could not see across " + t.name + ". Now anyone can. They have agreed to take no more from it.",
                 "Less than half of it still stands.", "What is left may spread again, more slowly than anyone now living will see.");
        }
    }
}

}  // namespace societas::detail
