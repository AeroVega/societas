// People and the planet's animals (sim/wildlife.h): once a year, at the harvest, what people take and
// clear, what the animals round each place make of its food, what each people comes to know and call
// them, and the long work by which a few kinds come to live and breed under people's care.
#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "societas/sim/living.h"
#include "societas/sim/simulation.h"
#include "societas/sim/wildlife.h"
#include "societas/util/parallel.h"
#include "society_internal.h"

namespace societas {

namespace wildlife {

using detail::key_of;
using detail::unit;

namespace {

double trapezoid(double v, double lo0, double lo1, double hi1, double hi0) {
    if (v <= lo0 || v >= hi0) return 0.0;
    if (v < lo1) return (v - lo0) / (lo1 - lo0);
    if (v > hi1) return (hi0 - v) / (hi0 - hi1);
    return 1.0;
}

}  // namespace

double keeps_well(int s, const LandYield &y) {
    const Species &sp = species(s);
    if (!y.land || sp.docile <= 0.0f) return 0.0;
    // Under a roof, with water carried and winter fodder, they live a little beyond their wild country.
    const double warm = trapezoid(y.temp_c, sp.t0 - 6.0, sp.t1 - 4.0, sp.t2 + 4.0, sp.t3 + 5.0);
    const double rain = trapezoid(y.rain_mm, 0.5 * sp.p0, 0.7 * sp.p1, 1.3 * sp.p2, 1.4 * sp.p3);
    double feed = 1.0;
    if (sp.diet == Diet::Meat) feed = 1.0;  // it lives off its people's leavings and the hunt
    else if (sp.size == kFowl) feed = 1.0;
    else if (sp.size == kMedium && sp.diet == Diet::Mixed && sp.forest > 0.5) feed = std::min(1.0, 0.45 + y.forest);
    else feed = y.herd > 0.0 ? std::clamp(y.herd / std::max(1.0, y.area_km2 * people::kHerdDensity) * 2.2, 0.0, 1.0) : 0.0;
    if (sp.medium == Medium::Fresh && !y.river && !y.lake_shore && !y.coast) feed *= 0.15;
    return warm * rain * feed;
}

bool tamed_at_once(const State &st, int living_kind) { return !st.born || !living::is_animal(living_kind); }

uint16_t services(const State &st, const Group &g) {
    uint16_t bits = 0;
    if (const Folk *f = st.of(g.id))
        for (const Keep &k : f->keeps) {
            const Species &sp = species(k.species);
            // A line of their own gives all it can. Of the kinds that never breed in care, single tame ones can still work.
            if (sp.docile > 0.0f ? (k.bond >= 1.0f && k.stock > 0.1f) : k.bond >= kTamed) bits |= sp.services;
        }
    return bits;
}

double wild_food(const Group &g, const LandYield &y) {
    return std::max(0.0, y.forage - y.forage_water) * g.animals.game + y.forage_water * g.animals.fishery;
}

std::string called(const State &st, int32_t people, int s, bool plural) {
    const Lore *l = st.know(people, s);
    const Species &sp = species(s);
    if (l && l->heed == Heed::Named && !l->name.empty()) return l->name;
    return plural ? sp.plural : sp.name;
}

const char *regard_words(Regard r) {
    switch (r) {
        case Regard::Game: return "hunted for food";
        case Regard::Feared: return "feared";
        case Regard::Pest: return "driven from the fields";
        case Regard::Sacred: return "held sacred";
        case Regard::Kept: return "kept and bred";
        case Regard::Companion: return "lives among them";
        default: return "known";
    }
}

const char *cause_words(int32_t cause) {
    switch (cause) {
        case kLostHardAge: return "They did not live through the hard age.";
        case kLostHunting: return "They were hunted faster than they could breed.";
        case kLostFields: return "Fields and houses took the land they lived on.";
        case kLostHunters: return "There was no longer enough for them to hunt.";
        default: return "The land and its weather no longer suited the few that were left.";
    }
}

}  // namespace wildlife

namespace detail {

using namespace wildlife;
using Animal = wildlife::Species;  // (societas::Species is the people)

namespace {

constexpr float kMinorGap = 9.0f;      // years between the lesser stories
constexpr double kEffect = 0.4;        // how far a rich or an empty country moves what gathering brings

// Written into the record, and told where the player has asked to hear of such things.
RecordEntry &write(Ctx &x, const Group *g, RecordKind kind, std::string title, std::string text, std::string cause, std::string next, bool news,
                   news::FirstScope first = news::FirstScope::People) {
    RecordEntry e;
    e.years = x.now;
    e.kind = kind;
    e.title = std::move(title);
    e.text = std::move(text);
    e.cause = std::move(cause);
    e.next = std::move(next);
    if (g) {
        e.has_place = true;
        e.place = x.world.grid().center(g->cell);
        e.people = g->people;
    }
    RecordEntry &added = x.s.add(e);
    if (news && g) {
        news::Event ev;
        ev.kind = kInterruptCulture;
        ev.text = added.title;
        ev.has_place = true;
        ev.place = added.place;
        ev.group_id = g->id;
        ev.people_id = g->people;
        ev.people = g->population;
        ev.place_name = g->name.empty() ? g->place : g->name;
        ev.first = first;
        notify_event(x, std::move(ev));
    }
    return added;
}

std::string word_for(uint64_t seed, int32_t people, int s, uint64_t salt) {
    std::string w = person_name(seed, key_of(seed, 0xBEA57 + salt, static_cast<uint64_t>(people), static_cast<uint64_t>(s)));
    for (char &ch : w)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return w;
}

bool minor_ready(const State &st, double now) { return now - st.told >= kMinorGap; }

// --- What people do to the animals -------------------------------------------------------------------

std::vector<Pressure> pressure_of(Ctx &x) {
    Society &s = x.s;
    const State &st = s.wildlife;
    const Table &t = *st.table;
    std::vector<Pressure> p(t.district.size());
    int32_t top_people_id = 0;
    for (const Lore &l : st.lore)
        if (l.regard == Regard::Sacred) top_people_id = std::max(top_people_id, l.people);
    std::vector<std::array<uint8_t, 2>> sacred_by_people(static_cast<size_t>(top_people_id) + 1, {0, 0});
    for (const Lore &l : st.lore) {
        if (l.regard != Regard::Sacred || l.people < 0) continue;
        auto &sp = sacred_by_people[static_cast<size_t>(l.people)];
        const uint8_t mark = static_cast<uint8_t>(l.species + 1);
        if (sp[0] == mark || sp[1] == mark) continue;
        if (!sp[0]) sp[0] = mark;
        else if (!sp[1]) sp[1] = mark;
    }
    for (const Group &g : s.groups) {
        if (g.population <= 0.0 || g.cell < 0) continue;
        const int d = t.parent[g.cell];
        const Table::District &q = t.district[d];
        const LandYield &y = x.world.land(g.cell);
        const double wild = g.way == Way::Foraging ? 1.0 : g.way == Way::Herding ? 0.3 : 0.12;
        const double water = y.forage > 0.0 ? std::clamp(y.forage_water / y.forage, 0.0, 1.0) : 0.0;
        const double land = std::max(q.land_km2, 100.0f);
        p[d].hunters += static_cast<float>(g.population * wild * (1.0 - 0.7 * water) / land);
        p[d].fishers += static_cast<float>(g.population * std::max(wild, 0.25) * water / std::max(q.fresh_km2, 40.0f));
        const double fields = g.way == Way::Farming ? 0.011 : g.way == Way::Herding ? 0.001 : 0.0002;
        p[d].farmed += static_cast<float>(g.population * fields / land);
        const double grazing = g.way == Way::Herding ? 0.12 : (g.tamed & (living::bit(living::kHillFlock) | living::bit(living::kGreatGrazer) | living::bit(living::kColdHerd))) ? 0.012 : 0.0;
        p[d].grazed += static_cast<float>(g.population * grazing / land);
        if (g.people >= 0 && g.people <= top_people_id && !p[d].spare[1]) {
            const auto &sp = sacred_by_people[static_cast<size_t>(g.people)];
            for (const uint8_t mark : sp) {
                if (!mark) break;
                if (p[d].spare[0] == mark || p[d].spare[1] == mark) continue;
                (p[d].spare[0] ? p[d].spare[1] : p[d].spare[0]) = mark;
            }
        }
    }
    for (Pressure &q : p) {
        q.farmed = std::min(q.farmed, 0.92f);
        q.grazed = std::min(q.grazed, 0.9f);
    }
    // The player's rain and drought of the last year.
    for (const WeatherEvent &e : s.events) {
        const double share = event_share(e, x.now - 1.0, x.now);
        if (share <= 0.0) continue;
        for (size_t d = 0; d < p.size(); ++d) {
            const double f = event_falloff(e, t.grid->center(static_cast<int>(d)), x.world.radius_km());
            if (f <= 0.0) continue;
            const double normal = std::max(60.0f, t.district[d].rain_mm);
            const double held = std::clamp((e.end_years - e.start_years) * share, 0.0, 1.0) * e.hold_share;
            p[d].rain = static_cast<float>(std::clamp(p[d].rain * (1.0 - f * held) + f * share * e.rain_mm / normal, 0.1, 3.0));
        }
    }
    // A great eruption kills what stands round it.
    if (const GroundMap *ground = x.world.ground())
        for (const Upheaval &u : s.recent_upheavals) {
            if (u.kind != UpheavalKind::Eruption || u.years < x.now - 1.0 || u.years > x.now) continue;
            if (u.feature < 0 || static_cast<size_t>(u.feature) >= ground->volcanoes.size()) continue;
            const int c = ground->volcanoes[static_cast<size_t>(u.feature)].cell;
            if (c < 0 || static_cast<size_t>(c) >= t.parent.size()) continue;
            const int d = t.parent[c];
            p[d].blow = std::max(p[d].blow, u.size >= 2 ? 0.7f : 0.25f);
            if (u.size >= 2)
                for (int e = t.grid->neighbor_begin(d); e < t.grid->neighbor_end(d); ++e) p[t.grid->neighbor(e)].blow = std::max(p[t.grid->neighbor(e)].blow, 0.2f);
        }
    return p;
}

// --- Domestic animals -----------------------------------------------------------------------------------

int32_t line_of(State &st, const Group &g, int s) {
    // The line their own people keep, else any living one, else one of their own.
    int32_t any = -1;
    for (int32_t i = static_cast<int32_t>(st.lines.size()) - 1; i >= 0; --i) {
        const Lineage &l = st.lines[static_cast<size_t>(i)];
        if (l.species != s || l.ended >= 0.0f) continue;
        if (l.people == g.people) return i;
        if (any < 0) any = i;
    }
    return any;
}

// Their own people's living line, or -1.
int32_t own_line(const State &st, int32_t people, int s) {
    for (size_t i = 0; i < st.lines.size(); ++i)
        if (st.lines[i].species == s && st.lines[i].people == people && st.lines[i].ended < 0.0f) return static_cast<int32_t>(i);
    return -1;
}

int32_t new_line(Ctx &x, const Group &g, int s, int32_t parent) {
    State &st = x.s.wildlife;
    if (st.lines.size() >= 4096) return line_of(st, g, s);
    Lineage l;
    l.species = s;
    l.parent = parent;
    l.people = g.people;
    l.group = g.id;
    l.cell = g.cell;
    l.years = static_cast<float>(x.now);
    l.name = word_for(x.world.seed(), g.people, s, 1);
    st.lines.push_back(l);
    return static_cast<int32_t>(st.lines.size()) - 1;
}

// What a species gives its keepers, in a sentence.
std::string gives(int s) {
    const uint16_t v = species(s).services;
    std::string out;
    const auto add = [&](uint16_t bit, const char *w) {
        if (v & bit) out += (out.empty() ? "" : ", ") + std::string(w);
    };
    add(kMeat, "meat");
    add(kMilk, "milk");
    add(kEggs, "eggs");
    add(kWool, "wool");
    add(kHide, "hides");
    add(kPull, "strength to pull");
    add(kCarry, "a back for loads");
    add(kRide, "a back to ride");
    add(kGuard, "a guard at night");
    add(kHunt, "help in the hunt");
    add(kCompany, "company");
    const size_t last = out.rfind(", ");
    if (last != std::string::npos) out.replace(last, 2, " and ");
    return out;
}

bool wild_near(const State &st, int s, int cell) {
    const int i = st.table->entry(st.table->parent[cell], s);
    return i >= 0 && st.n[i] >= 12.0f && suits(s, st.table->ground[cell]) > 0.05;
}

// Some peoples take to a kind of animal and others never do: 0 to 1.
double leaning_to(uint64_t world_seed, int32_t people, int s) {
    return unit(key_of(world_seed ^ 0xD0E57ull, static_cast<uint64_t>(people), static_cast<uint64_t>(s), 1));
}
constexpr double kNotForUs = 0.2;  // a people that leans less than this takes no such animals from its neighbours

// How many kinds a place has the hands for: a camp one, a hamlet of a few families none, a town of thousands most.
int hands_for(const Group &g) {
    if (g.survival.home != Home::Village) return 1;
    if (g.population < 150.0) return g.life->rules.ecology ? 1 : 0;  // (its villages are of sixty people, not of hundreds)
    return 1 + static_cast<int>(std::clamp(std::log2(std::max(g.population, 1.0) / 250.0), 0.0, 6.0));
}
int bred_kinds(const Folk &f) {
    return static_cast<int>(std::count_if(f.keeps.begin(), f.keeps.end(), [](const Keep &k) { return k.bond >= 1.0f; }));
}
bool on_pasture(const Animal &a) { return a.diet != Diet::Meat && a.size != kFowl && !(a.size == kMedium && a.forest > 0.5 && a.diet == Diet::Mixed); }

// One year of a place's long dealings with the animals it might keep.
void keep_year(Ctx &x, Group &g, Folk &f, std::vector<living::Bits> &people_bits) {
    Society &s = x.s;
    State &st = s.wildlife;
    const LandYield &y = x.world.land(g.cell);
    const uint64_t seed = x.world.seed() ^ 0xD0E57ull;
    const std::string where = g.name.empty() ? g.place : g.name;
    // The herds they hold by Living Resources' own rules (seed carried, trade, neighbours) are domestic ones.
    for (int k = living::kFirstAnimal; k <= living::kColdHerd; ++k) {
        const int sp = species_of_kind(k);
        const bool held = (g.tamed >> k) & 1u;
        auto it = std::find_if(f.keeps.begin(), f.keeps.end(), [&](const Keep &q) { return q.species == sp; });
        if (held && (it == f.keeps.end() || it->bond < 1.0f)) {
            if (it == f.keeps.end()) it = f.keeps.insert(f.keeps.end(), Keep{static_cast<uint8_t>(sp)});
            it->bond = 1.0f;
            it->stock = std::max(it->stock, 0.35f);
            it->lean = 0.0f;
            const int32_t line = line_of(st, g, sp);
            it->line = static_cast<int16_t>(line >= 0 ? line : new_line(x, g, sp, -1));
        }
    }
    const bool settled = g.survival.home == Home::Village;
    const double fed = std::clamp(1.0 - 2.5 * g.hunger, 0.0, 1.0);
    const int hands = hands_for(g);
    const bool busy = bred_kinds(f) >= hands;
    // Dealings with the wild ones round them.
    for (int sp = 0; sp < kSpecies; ++sp) {
        const Animal &a = species(sp);
        if (!a.tameable || a.medium == Medium::Sea) continue;
        auto it = std::find_if(f.keeps.begin(), f.keeps.end(), [&](const Keep &q) { return q.species == sp; });
        if (it != f.keeps.end() && it->bond >= 1.0f) continue;
        const bool near = wild_near(st, sp, g.cell);
        if (it == f.keeps.end() && !near) continue;
        const Lore *l = st.know(g.people, sp);
        const bool known = l && l->heed >= Heed::Tracked;
        const double leaning = leaning_to(x.world.seed(), g.people, sp);
        double rate = 0.0;
        if (known && near && fed > 0.5) {
            if (a.docile > 0.0f && busy) {
                // No one to spare for another kind.
            } else if (a.docile > 0.0f) {
                const double land = keeps_well(sp, y);
                // Herds are followed and penned by any who live among them; pigs and fowl come to a village's
                // leavings; the pack hunters come to a camp's fires. Scarcer game makes a kept herd worth more.
                const bool yard = a.size == kFowl || (a.size == kMedium && a.forest > 0.5 && a.diet == Diet::Mixed);
                const double way = a.diet == Diet::Meat ? 0.8 : yard ? (settled ? 0.9 : 0.0) : g.way == Way::Herding ? 1.0 : settled ? 0.75 : 0.55;
                const double need = std::clamp(1.35 - 0.5 * g.animals.game, 0.5, 1.2);
                const double awe = l->regard == Regard::Sacred ? 0.6 : 1.0;
                if (land > 0.15) rate = a.docile * land * way * need * awe * (0.45 + 1.1 * leaning) / 34.0;
            } else if (leaning > 0.72 && a.danger < 0.8f) {
                rate = 0.35 / 40.0;  // young ones raised by hand: they stay, and never breed there
            }
        }
        if (it == f.keeps.end()) {
            if (rate <= 0.0) continue;
            it = f.keeps.insert(f.keeps.end(), Keep{static_cast<uint8_t>(sp)});
        }
        const float was = it->bond;
        if (rate > 0.0) {
            it->bond += static_cast<float>(rate);
            it->lean = std::max(0.0f, it->lean - 1.0f);
            if (a.docile <= 0.0f) it->bond = std::min(it->bond, 0.6f);
        } else {
            // Hunger, a move or the end of the wild ones: what was begun comes undone.
            it->lean += 1.0f;
            if (it->lean > 4.0f) it->bond -= g.hunger > 0.25 ? 0.05f : 0.012f;
        }
        // Now and then the tame ones sicken, or are eaten, or run: years of patience lost.
        if (it->bond > kTamed && unit(key_of(seed, static_cast<uint64_t>(s.year_index()), static_cast<uint64_t>(g.id), 100 + static_cast<uint64_t>(sp))) < 0.012) it->bond *= 0.6f;
        if (it->bond <= 0.0f) {
            f.keeps.erase(it);
            continue;
        }
        if (was < kTamed && it->bond >= kTamed && a.services && minor_ready(st, x.now)) {
            bool before = false;
            for (const Folk &o : st.folk)
                if (o.group != g.id)
                    if (const Keep *q = o.keep(sp)) before = before || q->bond >= kTamed;
            if (!before) {
                st.told = static_cast<float>(x.now);
                write(x, &g, RecordKind::Culture, "Tame " + std::string(a.plural) + " at " + where,
                      "At " + where + ", " + who(x, g.people) + " raise " + a.plural + " taken young from the wild. They stay by the houses, but every one still comes from outside.",
                      a.docile > 0.0f ? "Generations of living beside them have taught people which ones will bear a hand."
                                      : "A few can be won over by patience. Their kind does not breed in people's care.",
                      a.docile > 0.0f ? "If they keep the gentlest and those have young, a line of their own can come of it; hunger or a move could end it first."
                                      : "They will always have to be taken from the wild, one by one.",
                      false);
            }
        }
        if (a.docile > 0.0f && was < 1.0f && it->bond >= 1.0f) {
            it->bond = 1.0f;
            it->stock = 0.2f;
            it->lean = 0.0f;
            bool first = true;
            for (const Lineage &o : st.lines) first = first && o.species != sp;
            // Theirs join the line their people have, if another village of them came to it first.
            const int32_t own = own_line(st, g.people, sp);
            it->line = static_cast<int16_t>(own >= 0 ? own : new_line(x, g, sp, -1));
            const std::string name = st.lines[static_cast<size_t>(it->line)].name;
            if (Lore *mine = st.know(g.people, sp)) mine->regard = a.services & kCompany ? Regard::Companion : Regard::Kept;
            if (a.living_kind >= 0) {
                tame(x, g, a.living_kind, true, &people_bits);  // (it tells of it)
            } else if (own < 0 && (first || minor_ready(st, x.now))) {
                st.told = static_cast<float>(x.now);
                write(x, &g, RecordKind::Culture, (first ? "The first kept " : "Another line of ") + std::string(a.plural),
                      "At " + where + ", " + who(x, g.people) + " no longer take " + a.plural + " from the wild: theirs are born among the houses, and they call them " + name + ".",
                      "It took " + std::to_string(static_cast<int>(std::lround(1.0 / std::max(rate, 1e-4)))) + " years or more of keeping the gentlest and letting those breed.",
                      "They give " + gives(sp) + ". They can go with migrants and along trade, wherever the land can feed them; the wild ones live on beside them.", true,
                      first ? news::FirstScope::World : news::FirstScope::People);
            }
        }
    }
    // The lines they keep: how full the folds, yards and kennels are. Those the land suits best come first,
    // for the pasture and for the hands there are.
    const std::vector<Keep> all = f.keeps;
    const auto before = [&](const Keep &k, bool pasture) {
        const auto worth = [&](const Keep &q) { return keeps_well(q.species, y) + (species(q.species).living_kind >= 0 ? 1.0 : 0.0); };
        const double mine = worth(k);
        int n = 0;
        for (const Keep &q : all) {
            if (q.species == k.species || q.bond < 1.0f || (pasture && !on_pasture(species(q.species)))) continue;
            const double w = worth(q);
            n += w > mine || (w == mine && q.species < k.species);
        }
        return n;
    };
    for (size_t i = 0; i < f.keeps.size();) {
        Keep &k = f.keeps[i];
        const Animal &a = species(k.species);
        if (k.bond < 1.0f) {
            ++i;
            continue;
        }
        const double land = keeps_well(k.species, y);
        const bool given_up = a.living_kind < 0 && before(k, false) >= hands;  // (the herds of sim/living.h go by their own rules)
        const double target = given_up ? 0.0 : std::min(1.0, 1.25 * land) * (0.35 + 0.65 * fed) / (on_pasture(a) ? 1.0 + before(k, true) : 1.0);
        k.stock += static_cast<float>((target - k.stock) * (target > k.stock ? std::min(0.5, 0.35 * a.growth + 0.02) : 0.12));
        if (g.hunger > 0.3) k.stock *= 0.82f;  // they eat the breeding stock
        const bool failing = k.stock < 0.06f || land < 0.05;
        k.lean = failing ? k.lean + 1.0f : 0.0f;
        const bool lives_by_it = a.living_kind >= 0 && (g.way == Way::Herding || g.herd == a.living_kind);
        if (k.lean > 14.0f && !lives_by_it) {
            if (a.living_kind >= 0) g.tamed &= static_cast<uint16_t>(~living::bit(a.living_kind));
            f.keeps.erase(f.keeps.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        ++i;
    }
}

// The kinds Living Resources does not carry spread the same ways: with those who found a new place, to
// neighbours, and along trade.
void spread_lines(Ctx &x) {
    Society &s = x.s;
    State &st = s.wildlife;
    const uint64_t seed = x.world.seed() ^ 0x5B4EADull;
    const uint64_t year = static_cast<uint64_t>(s.year_index());
    const auto carried = [](const Keep &k) { return k.bond >= 1.0f && k.stock > 0.25f && species(k.species).living_kind < 0; };
    const int n_cells = x.world.grid().cell_count();
    int32_t top_id = 0;
    for (const Group &g : s.groups) top_id = std::max(top_id, g.id);
    std::vector<int32_t> group_idx(static_cast<size_t>(top_id) + 1, -1);
    for (size_t i = 0; i < s.groups.size(); ++i) group_idx[static_cast<size_t>(s.groups[i].id)] = static_cast<int32_t>(i);
    std::vector<int32_t> folk_idx(static_cast<size_t>(top_id) + 1, -1);
    for (size_t i = 0; i < st.folk.size(); ++i)
        if (st.folk[i].group >= 0 && st.folk[i].group <= top_id)
            folk_idx[static_cast<size_t>(st.folk[i].group)] = static_cast<int32_t>(i);

    std::vector<uint8_t> has_carried(s.groups.size(), 0);
    std::vector<int32_t> cell_slot(static_cast<size_t>(n_cells), -1);
    std::vector<std::vector<size_t>> at_lists;
    std::vector<int32_t> carrier_cells;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const int32_t fi = folk_idx[static_cast<size_t>(s.groups[i].id)];
        if (fi < 0) continue;
        const Folk &f = st.folk[static_cast<size_t>(fi)];
        if (std::any_of(f.keeps.begin(), f.keeps.end(), carried)) {
            has_carried[i] = 1;
            const int32_t c = s.groups[i].cell;
            if (c >= 0 && c < n_cells) {
                int32_t &slot = cell_slot[static_cast<size_t>(c)];
                if (slot < 0) {
                    slot = static_cast<int32_t>(at_lists.size());
                    at_lists.emplace_back();
                    carrier_cells.push_back(c);
                }
                at_lists[static_cast<size_t>(slot)].push_back(i);
            }
        }
    }
    if (at_lists.empty()) return;
    const auto pass = [&](size_t from_i, size_t to_i, double chance, uint64_t salt) {
        if (!has_carried[from_i]) return;
        const Group &from = s.groups[from_i];
        Group &to = s.groups[to_i];
        const int32_t fa = folk_idx[static_cast<size_t>(from.id)];
        const int32_t fb = folk_idx[static_cast<size_t>(to.id)];
        if (fa < 0 || fb < 0) return;
        const Folk *a = &st.folk[static_cast<size_t>(fa)];
        Folk *b = &st.folk[static_cast<size_t>(fb)];
        for (const Keep &k : a->keeps) {
            if (!carried(k)) continue;
            const Animal &sp = species(k.species);
            const bool yard = sp.diet != Diet::Meat && sp.size != kLarge;
            if (yard && to.survival.home != Home::Village) continue;
            auto it = std::find_if(b->keeps.begin(), b->keeps.end(), [&](const Keep &q) { return q.species == k.species; });
            if (it != b->keeps.end() && it->bond >= 1.0f) continue;
            const double land = keeps_well(k.species, x.world.land(to.cell));
            if (land < 0.2 || bred_kinds(*b) >= hands_for(to)) continue;
            if (from.people != to.people && leaning_to(x.world.seed(), to.people, k.species) < kNotForUs) continue;
            if (unit(key_of(seed ^ salt, year, static_cast<uint64_t>(to.id), static_cast<uint64_t>(from.id) * 64 + k.species)) >= chance * land) continue;
            if (it == b->keeps.end()) it = b->keeps.insert(b->keeps.end(), Keep{k.species});
            it->bond = 1.0f;
            it->stock = 0.15f;
            it->lean = 0.0f;
            int32_t line = k.line;
            if (from.people != to.people) {
                // Another people's: bred to their own taste from here on.
                line = own_line(st, to.people, k.species);
                if (line < 0) {
                    line = new_line(x, to, k.species, k.line);
                    if (minor_ready(st, x.now)) {
                        st.told = static_cast<float>(x.now);
                        write(x, &to, RecordKind::Culture, sentence(who(x, to.people)) + " keep " + sp.plural,
                              "They came to " + (to.name.empty() ? to.place : to.name) + " from " + who(x, from.people) + ", whose people bred them first. Here they are called " +
                                  st.lines[static_cast<size_t>(line)].name + ".",
                              "Their neighbours kept them, and this land can feed them.", "They give " + gives(k.species) + ".", false);
                    }
                }
            }
            it->line = static_cast<int16_t>(line);
        }
    };
    const int reach = std::max(1, static_cast<int>(std::ceil(living::kNeighbourKm / (std::sqrt(4.0 * kPi / x.world.grid().cell_count()) * x.world.radius_km()))));
    std::vector<uint8_t> near_carrier;
    if (carrier_cells.size() * 4 < s.groups.size()) {
        near_carrier.assign(static_cast<size_t>(n_cells), 0);
        std::vector<int32_t> ring_buf;
        for (const int32_t cc : carrier_cells) {
            x.world.rings_into(cc, reach, ring_buf);
            for (const int32_t c : ring_buf) near_carrier[static_cast<size_t>(c)] = 1;
        }
    }
    struct SpreadHit {
        size_t from_i;
        uint8_t species;
        int16_t line;
    };
    const size_t ng = s.groups.size();
    std::vector<std::vector<SpreadHit>> hits(ng);
    parallel_for(static_cast<int>(ng), 16, [&](int begin, int end) {
        std::vector<int32_t> ring_buf;
        for (size_t i = static_cast<size_t>(begin); i < static_cast<size_t>(end); ++i) {
            const Group &g = s.groups[i];
            if (g.population <= 0.0 || g.cell < 0 || g.cell >= n_cells) continue;
            if (!near_carrier.empty() && !near_carrier[static_cast<size_t>(g.cell)]) continue;
            if (g.id < 0 || g.id > top_id) continue;
            const int32_t fb = folk_idx[static_cast<size_t>(g.id)];
            if (fb < 0) continue;
            const Folk &b = st.folk[static_cast<size_t>(fb)];
            if (bred_kinds(b) >= hands_for(g)) continue;
            const LandYield &yg = x.world.land(g.cell);
            x.world.rings_into(g.cell, reach, ring_buf);
            for (const int32_t c : ring_buf) {
                const int32_t slot = cell_slot[static_cast<size_t>(c)];
                if (slot < 0) continue;
                for (const size_t j : at_lists[static_cast<size_t>(slot)]) {
                    if (j == i) continue;
                    const Group &from = s.groups[j];
                    const int32_t fa = folk_idx[static_cast<size_t>(from.id)];
                    if (fa < 0) continue;
                    const double chance = from.people == g.people ? 0.012 : 0.005;
                    const Folk &a = st.folk[static_cast<size_t>(fa)];
                    for (const Keep &k : a.keeps) {
                        if (!carried(k)) continue;
                        const Animal &sp = species(k.species);
                        const bool yard = sp.diet != Diet::Meat && sp.size != kLarge;
                        if (yard && g.survival.home != Home::Village) continue;
                        auto it = std::find_if(b.keeps.begin(), b.keeps.end(), [&](const Keep &q) { return q.species == k.species; });
                        if (it != b.keeps.end() && it->bond >= 1.0f) continue;
                        const double land = keeps_well(k.species, yg);
                        if (land < 0.2) continue;
                        if (from.people != g.people && leaning_to(x.world.seed(), g.people, k.species) < kNotForUs) continue;
                        if (unit(key_of(seed ^ 1ull, year, static_cast<uint64_t>(g.id), static_cast<uint64_t>(from.id) * 64 + k.species)) >= chance * land)
                            continue;
                        hits[i].push_back({j, k.species, k.line});
                    }
                }
            }
        }
    }, 32);
    for (size_t i = 0; i < ng; ++i) {
        if (hits[i].empty()) continue;
        Group &to = s.groups[i];
        const int32_t fb = folk_idx[static_cast<size_t>(to.id)];
        if (fb < 0) continue;
        Folk &b = st.folk[static_cast<size_t>(fb)];
        for (const SpreadHit &h : hits[i]) {
            if (bred_kinds(b) >= hands_for(to)) break;
            auto it = std::find_if(b.keeps.begin(), b.keeps.end(), [&](const Keep &q) { return q.species == h.species; });
            if (it != b.keeps.end() && it->bond >= 1.0f) continue;
            if (it == b.keeps.end()) it = b.keeps.insert(b.keeps.end(), Keep{h.species});
            it->bond = 1.0f;
            it->stock = 0.15f;
            it->lean = 0.0f;
            const Group &from = s.groups[h.from_i];
            int32_t line = h.line;
            if (from.people != to.people) {
                line = own_line(st, to.people, h.species);
                if (line < 0) {
                    line = new_line(x, to, h.species, h.line);
                    if (minor_ready(st, x.now)) {
                        const Animal &sp = species(h.species);
                        st.told = static_cast<float>(x.now);
                        write(x, &to, RecordKind::Culture, sentence(who(x, to.people)) + " keep " + sp.plural,
                              "They came to " + (to.name.empty() ? to.place : to.name) + " from " + who(x, from.people) + ", whose people bred them first. Here they are called " +
                                  st.lines[static_cast<size_t>(line)].name + ".",
                              "Their neighbours kept them, and this land can feed them.", "They give " + gives(h.species) + ".", false);
                    }
                }
            }
            it->line = static_cast<int16_t>(line);
        }
    }
    for (const TradeLink &l : s.links) {
        if (l.a < 0 || l.a > top_id || l.b < 0 || l.b > top_id) continue;
        const int32_t ia = group_idx[static_cast<size_t>(l.a)];
        const int32_t ib = group_idx[static_cast<size_t>(l.b)];
        if (ia < 0 || ib < 0) continue;
        if (has_carried[static_cast<size_t>(ia)]) pass(static_cast<size_t>(ia), static_cast<size_t>(ib), 0.01, 2);
        if (has_carried[static_cast<size_t>(ib)]) pass(static_cast<size_t>(ib), static_cast<size_t>(ia), 0.01, 2);
    }
}

// --- What they know ----------------------------------------------------------------------------------------

Regard regard_for(uint64_t seed, int32_t people, int s) {
    const Animal &a = species(s);
    const double u = unit(key_of(seed ^ 0x5AC4EDull, static_cast<uint64_t>(people), static_cast<uint64_t>(s), 0));
    // The great, the strange and the dangerous are what stories gather round.
    const double wonder = 0.04 + 0.16 * a.danger + (a.kg > 800.0 ? 0.14 : 0.0) + (a.size == kFowl ? 0.05 : 0.0) + (a.medium == Medium::Sea && a.kg > 50.0 ? 0.2 : 0.0);
    if (u < wonder) return Regard::Sacred;
    if (a.danger >= 0.5f || a.raider >= 0.6f) return Regard::Feared;
    if (a.pest >= 0.35f) return Regard::Pest;
    if (a.hunted >= 0.45f) return Regard::Game;
    return Regard::Plain;
}

void learn(Ctx &x) {
    Society &s = x.s;
    State &st = s.wildlife;
    const Table &t = *st.table;
    const uint64_t seed = x.world.seed();
    // What lives in each people's land, and a place of theirs that lives among it.
    struct Land {
        uint64_t here = 0;
        std::array<int32_t, kSpecies> where{};
        std::array<float, kSpecies> most{};
    };
    std::unordered_map<int32_t, Land> lands;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const Group &g = s.groups[i];
        if (g.population <= 0.0 || g.people < 0) continue;
        Land &l = lands[g.people];
        const int d = t.parent[g.cell];
        const auto see = [&](int d2, bool sea) {
            for (int e = t.first[d2]; e < t.first[d2 + 1]; ++e) {
                if (st.n[e] <= 0.0f || (species(t.who[e]).medium == Medium::Sea) != sea) continue;
                l.here |= 1ull << t.who[e];
                if (st.n[e] > l.most[t.who[e]]) {
                    l.most[t.who[e]] = st.n[e];
                    l.where[t.who[e]] = static_cast<int32_t>(i);
                }
            }
        };
        see(d, false);
        if (t.ground[g.cell].kind & Ground::kCoast) {
            see(d, true);
            for (int e = t.grid->neighbor_begin(d); e < t.grid->neighbor_end(d); ++e) see(t.grid->neighbor(e), true);
        }
    }
    std::vector<Lore> fresh;
    for (const People &p : s.peoples) {
        const auto it = lands.find(p.id);
        if (it == lands.end()) continue;
        const Land &land = it->second;
        const auto from = std::lower_bound(st.lore.begin(), st.lore.end(), p.id, [](const Lore &a, int32_t id) { return a.people < id; });
        uint64_t have = 0;
        // A new people carries its parent's words with it.
        if ((from == st.lore.end() || from->people != p.id) && p.parent >= 0) {
            for (const Lore &o : st.lore) {
                if (o.people != p.parent) continue;
                Lore c = o;
                c.people = p.id;
                if (c.from < 0 && c.heed == Heed::Named) c.from = p.parent;
                have |= 1ull << c.species;
                fresh.push_back(c);
            }
        }
        for (auto l = from; l != st.lore.end() && l->people == p.id; ++l) {
            have |= 1ull << l->species;
            const Animal &a = species(l->species);
            const bool here = (land.here >> l->species) & 1u;
            if (l->heed < Heed::Named) {
                if (here) l->years += 1.0f;
                // What feeds, frightens or robs them they learn soonest.
                const double matter = std::clamp(0.35 + 0.6 * a.hunted + 0.7 * a.danger + 0.4 * a.pest + 0.3 * a.raider + (a.kg > 100.0 ? 0.2 : 0.0), 0.35, 1.7);
                const double pace = 0.7 + 0.6 * unit(key_of(seed ^ 0x1EA4ull, static_cast<uint64_t>(p.id), l->species, 0));
                if (l->years >= 8.0 * pace / matter) l->heed = std::max(l->heed, Heed::Tracked);
                if (l->years >= 26.0 * pace / matter) {
                    l->heed = Heed::Named;
                    l->since = static_cast<float>(x.now);
                    l->years = 0.0f;
                    if (l->name.empty()) l->name = word_for(seed, p.id, l->species, 0);
                    if (l->regard == Regard::Plain) l->regard = regard_for(seed, p.id, l->species);
                    if ((l->regard == Regard::Sacred || (l->regard == Regard::Feared && a.danger > 0.5f)) && minor_ready(st, x.now)) {
                        const Group &g = s.groups[static_cast<size_t>(land.where[l->species])];
                        st.told = static_cast<float>(x.now);
                        const std::string us = who(x, p.id);
                        if (l->regard == Regard::Sacred)
                            write(x, &g, RecordKind::Culture, sentence(us) + " and the " + l->name,
                                  sentence(us) + " hold the " + a.plural + " of their land sacred. They call them " + l->name + ", and will not hunt them.",
                                  "They have lived beside these " + std::string(a.plural) + ", " + a.about + ", for longer than anyone remembers.",
                                  "Where the " + l->name + " are spared they may thrive, whatever else is hunted out.", false);
                        else
                            write(x, &g, RecordKind::Culture, "They call it " + l->name,
                                  sentence(us) + " have a word for the " + a.plural + " that prowl round " + (g.name.empty() ? g.place : g.name) + ": " + l->name + ". Children learn it early.",
                                  "The land is theirs too: " + std::string(a.about) + ".", "Where villages grow thick, they will be hunted down.", false);
                    }
                }
            } else if (here) {
                if (l->gone && l->regard != Regard::Plain && minor_ready(st, x.now)) {
                    st.told = static_cast<float>(x.now);
                    const Group &g = s.groups[static_cast<size_t>(land.where[l->species])];
                    write(x, &g, RecordKind::Culture, "The " + l->name + " come back",
                          sentence(a.plural) + " are seen again near " + (g.name.empty() ? g.place : g.name) + ". " + sentence(who(x, p.id)) + " had kept the word " + l->name + " only in stories.",
                          "Some lived on elsewhere, and found their way back.", "Whether they stay is up to the land, and to the people on it.", false);
                }
                l->gone = false;
                l->years = 0.0f;
            } else {
                l->years += 1.0f;
                if (!l->gone && l->years >= 15.0f) {
                    l->gone = true;
                    if (l->regard != Regard::Plain && l->since + 60.0f < x.now && minor_ready(st, x.now)) {
                        const Group *g = nullptr;
                        for (const Group &o : s.groups)
                            if (o.people == p.id && (!g || o.population > g->population)) g = &o;
                        st.told = static_cast<float>(x.now);
                        write(x, g, RecordKind::Culture, "No more " + l->name + " in the land of " + who(x, p.id),
                              "It is " + std::to_string(static_cast<int>(l->years)) + " years since anyone saw " + a.plural + " there. The word " + l->name + " is still told to children.",
                              l->regard == Regard::Feared || l->regard == Regard::Pest ? "They were driven off, and their country became fields and pasture."
                                                                                      : "They were hunted, and what they lived on was cleared or grazed.",
                              st.total(l->species) > 0.0 ? "They live on elsewhere, and could come back if they were let." : "There are none left anywhere.", false);
                    }
                }
            }
        }
        for (int sp = 0; sp < kSpecies; ++sp) {
            if (((have >> sp) & 1u) || !((land.here >> sp) & 1u)) continue;
            Lore l;
            l.people = p.id;
            l.species = static_cast<uint8_t>(sp);
            l.heed = Heed::Seen;
            fresh.push_back(l);
        }
    }
    // Word of animals travels between peoples who meet: what one has named, the other has heard of.
    if (s.year_index() % 5 == 0)
        for (const Contact &c : s.contacts) {
            if (!c.current || c.war) continue;
            for (int dir = 0; dir < 2; ++dir) {
                const int32_t a = dir ? c.b : c.a, b = dir ? c.a : c.b;
                for (auto l = std::lower_bound(st.lore.begin(), st.lore.end(), a, [](const Lore &o, int32_t id) { return o.people < id; });
                     l != st.lore.end() && l->people == a; ++l) {
                    if (l->heed != Heed::Named) continue;
                    if (st.know(b, l->species)) continue;
                    if (unit(key_of(seed ^ 0x7A1Eull, static_cast<uint64_t>(s.year_index()), static_cast<uint64_t>(b), l->species)) > 0.2) continue;
                    Lore n;
                    n.people = b;
                    n.species = l->species;
                    n.heed = Heed::Seen;
                    n.from = a;
                    n.name = l->name;  // a borrowed word, for an animal most of them have never seen
                    fresh.push_back(n);
                }
            }
        }
    if (!fresh.empty()) {
        std::stable_sort(fresh.begin(), fresh.end(), [](const Lore &a, const Lore &b) { return a.people != b.people ? a.people < b.people : a.species < b.species; });
        fresh.erase(std::unique(fresh.begin(), fresh.end(), [](const Lore &a, const Lore &b) { return a.people == b.people && a.species == b.species; }), fresh.end());
        std::vector<Lore> all;
        all.reserve(st.lore.size() + fresh.size());
        std::merge(st.lore.begin(), st.lore.end(), fresh.begin(), fresh.end(), std::back_inserter(all),
                   [](const Lore &a, const Lore &b) { return a.people != b.people ? a.people < b.people : a.species < b.species; });
        st.lore = std::move(all);
    }
}

// --- What the animals do for people, and to them ------------------------------------------------------------

void around(Ctx &x, Group &g, const Folk &f) {
    const State &st = x.s.wildlife;
    const Table &t = *st.table;
    const LandYield &y = x.world.land(g.cell);
    const int d = t.parent[g.cell];
    double pest = 0.0, raid = 0.0;
    for (int e = t.first[d]; e < t.first[d + 1]; ++e) {
        const Animal &a = species(t.who[e]);
        if ((a.pest <= 0.0f && a.raider <= 0.0f) || st.n[e] <= 0.0f || t.cap[e] <= 0.0f) continue;
        const double full = std::min(1.0f, st.n[e] / t.cap[e]) * suits(t.who[e], t.ground[g.cell]);
        pest += a.pest * full;
        raid += a.raider * full;
    }
    double guard = 0.0, hunt = 0.0, yard = 0.0, second = 0.0;
    for (const Keep &k : f.keeps) {
        if (k.bond < 1.0f) continue;
        const Animal &a = species(k.species);
        if (a.services & kGuard) guard = std::max(guard, static_cast<double>(k.stock) * (a.services & kHunt ? 1.0 : 0.5));
        if (a.services & kHunt) hunt = std::max(hunt, static_cast<double>(k.stock));
        if (a.living_kind < 0 && (a.services & kMeat)) {
            if (a.size == kLarge) second = std::max(second, static_cast<double>(k.stock));
            else yard += k.stock * (a.size == kFowl ? 0.015 : 0.028);
        }
    }
    const double game = 1.0 + kEffect * (std::clamp(game_worth(st, g.cell), 0.0, 1.9) - 1.0) + 0.05 * hunt;
    const double fishery = y.forage_water > 0.0 ? 1.0 + kEffect * (std::clamp(fish_worth(st, g.cell), 0.0, 1.8) - 1.0) : 1.0;
    const double pasture = std::clamp(static_cast<double>(st.cover[d]), 0.4, 1.0) * (1.0 - 0.09 * std::min(raid, 1.5) * (1.0 - 0.7 * guard)) + 0.12 * second;
    const double fields = (1.0 - 0.06 * std::min(pest, 1.6) * (1.0 - 0.5 * guard)) * (1.0 + yard);
    // They change over years, as the places people hunt and the ways they guard do.
    const auto toward = [](float &v, double to) { v += static_cast<float>(0.2 * (to - v)); };
    toward(g.animals.game, game);
    toward(g.animals.fishery, fishery);
    toward(g.animals.pasture, pasture);
    toward(g.animals.fields, fields);
}

void count_lines(Ctx &x) {
    State &st = x.s.wildlife;
    for (Lineage &l : st.lines) l.places = 0;
    for (const Folk &f : st.folk)
        for (const Keep &k : f.keeps)
            if (k.bond >= 1.0f && k.line >= 0) ++st.lines[static_cast<size_t>(k.line)].places;
    for (Lineage &l : st.lines) {
        if (l.places > 0 || l.ended >= 0.0f) continue;
        l.ended = static_cast<float>(x.now);
        if (x.now - l.years < 25.0 || !minor_ready(st, x.now)) continue;
        const Group *g = nullptr;
        for (const Group &o : x.s.groups)
            if (o.people == l.people && (!g || o.population > g->population)) g = &o;
        if (!g) continue;
        st.told = static_cast<float>(x.now);
        write(x, g, RecordKind::Culture, "The last of the " + l.name,
              "No one keeps the " + l.name + " any more, the " + species(l.species).plural + " " + who(x, l.people) + " bred for " +
                  std::to_string(static_cast<int>(x.now - l.years)) + " years.",
              "The land could no longer feed them, or hunger took the breeding stock.",
              st.total(l.species) > 0.0 ? "Their wild cousins still live, and the work could be begun again." : "There are no wild ones left to begin again from.", false);
    }
}

}  // namespace

void yearly_wildlife(Ctx &x) {
    Society &s = x.s;
    State &st = s.wildlife;
    if (!st.born) return;
    wildlife::sync(st, x.world);
    if (!st.table) return;
    const size_t lost = st.losses.size();
    wildlife::step(st, x.world, s.year_index(), 1.0, pressure_of(x));
    // Who keeps what: in step with the places there are.
    {
        std::vector<Folk> now;
        now.reserve(s.groups.size());
        std::vector<const Group *> by_id;
        by_id.reserve(s.groups.size());
        for (const Group &g : s.groups)
            if (g.population > 0.0) by_id.push_back(&g);
        std::sort(by_id.begin(), by_id.end(), [](const Group *a, const Group *b) { return a->id < b->id; });
        for (const Group *g : by_id) {
            if (Folk *f = st.of(g->id)) {
                now.push_back(*f);
                continue;
            }
            Folk f;
            f.group = g->id;
            // Those who leave to found a place take animals with them, and what they had learned of others.
            if (const Folk *from = g->parent >= 0 ? st.of(g->parent) : nullptr)
                for (Keep k : from->keeps) {
                    if (species(k.species).living_kind >= 0 && k.bond >= 1.0f) continue;  // (Group::tamed carries those)
                    if (k.bond >= 1.0f && (k.stock < 0.2f || keeps_well(k.species, x.world.land(g->cell)) < 0.1)) continue;
                    if (k.bond >= 1.0f) k.stock *= 0.5f;
                    else k.bond *= 0.7f;
                    k.lean = 0.0f;
                    f.keeps.push_back(k);
                }
            now.push_back(std::move(f));
        }
        st.folk = std::move(now);
    }
    learn(x);
    std::vector<living::Bits> people_bits(static_cast<size_t>(std::max(s.next_people, 0)), 0);
    for (const Group &g : s.groups)
        if (g.people >= 0 && static_cast<size_t>(g.people) < people_bits.size()) people_bits[static_cast<size_t>(g.people)] |= g.tamed;
    int32_t top_folk_id = 0;
    for (const Folk &f : st.folk) top_folk_id = std::max(top_folk_id, f.group);
    std::vector<int32_t> folk_by_id(static_cast<size_t>(top_folk_id) + 1, -1);
    for (size_t i = 0; i < st.folk.size(); ++i)
        if (st.folk[i].group >= 0) folk_by_id[static_cast<size_t>(st.folk[i].group)] = static_cast<int32_t>(i);
    for (Group &g : s.groups) {
        if (g.population <= 0.0 || g.cell < 0) continue;
        if (g.id < 0 || g.id > top_folk_id) continue;
        const int32_t fi = folk_by_id[static_cast<size_t>(g.id)];
        if (fi < 0) continue;
        Folk &f = st.folk[static_cast<size_t>(fi)];
        keep_year(x, g, f, people_bits);
        around(x, g, f);
    }
    spread_lines(x);
    count_lines(x);
    // Gone from the whole planet: known only where someone had a word for them.
    for (size_t i = lost; i < st.losses.size(); ++i) {
        Loss &l = st.losses[i];
        l.years = static_cast<float>(x.now);
        const Lore *best = nullptr;
        for (const Lore &o : st.lore)
            if (o.species == l.species && o.heed == Heed::Named && (!best || (o.from < 0 && best->from >= 0))) best = &o;
        if (!best) continue;
        const Group *g = nullptr;
        for (const Group &o : s.groups)
            if (o.people == best->people && (!g || o.population > g->population)) g = &o;
        const Animal &a = species(l.species);
        const bool kept = std::any_of(st.lines.begin(), st.lines.end(), [&](const Lineage &o) { return o.species == l.species && o.ended < 0.0f; });
        l.record = write(x, g, RecordKind::Culture, "The last wild " + std::string(a.name),
                         "There are no more " + std::string(a.plural) + " in the wild, anywhere. " + sentence(who(x, best->people)) + " called them " + best->name + ".",
                         cause_words(l.cause),
                         kept ? "Their kind lives on only in people's folds and yards." : "What they ate, and what ate them, will change after them.", true, news::FirstScope::World).id;
    }
}

}  // namespace detail

}  // namespace societas
