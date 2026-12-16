// Towns and Cities (sim/settlements.h): names, roles, ranks, and footprints
// that grow and shrink.
#include "societas/sim/settlements.h"

#include <algorithm>
#include <cmath>

#include "society_internal.h"
#include "societas/sim/ruins.h"

namespace societas {

using namespace towns;

double footprint_people(int cells) { return kFootprintPeople * std::pow(std::max(cells, 1), 1.5); }

double central_km(int cells) { return kCentralKm * std::sqrt(static_cast<double>(std::max(cells, 1))); }

double rank_people(int rank) {
    return rank >= static_cast<int>(SettlementLevel::GreatCity) ? kGreatCityPeople
           : rank == static_cast<int>(SettlementLevel::City)    ? kCityPeople
                                                                : kTownPeople;
}

int rank_roles(int rank) { return std::clamp(rank - static_cast<int>(SettlementLevel::Town) + 1, 1, 3); }

int rank_ring(int rank) {
    return rank < static_cast<int>(SettlementLevel::Town) ? 0 : std::min(rank - static_cast<int>(SettlementLevel::Town) + 1, kMaxRing);
}

int role_count(uint32_t roles) { return __builtin_popcount(roles & ((1u << kRoleCount) - 1u)); }

const char *rank_name(int rank) {
    switch (rank) {
        case static_cast<int>(SettlementLevel::Town): return "town";
        case static_cast<int>(SettlementLevel::City): return "city";
        case static_cast<int>(SettlementLevel::GreatCity): return "great city";
        default: return "village";
    }
}

std::string roles_words(uint32_t roles) {
    static const char *kWords[kRoleCount] = {"a market", "a port", "a chief's seat", "a crossing", "a shrine"};
    std::vector<std::string> parts;
    for (int i = 0; i < kRoleCount; ++i)
        if (roles & (1u << i)) parts.push_back(kWords[i]);
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += i + 1 == parts.size() ? " and " : ", ";
        out += parts[i];
    }
    return out;
}

namespace detail {

namespace {

bool can_rank(const Group &g) {
    return g.way == Way::Farming && g.survival.home == Home::Village && g.population > 0.0;
}

// The cells within three rings of `core`, with their ring.
struct Ringed {
    int32_t cell, ring;
};
std::vector<Ringed> rings_of(SocietyWorld &world, int core) {
    std::vector<Ringed> out;
    const std::vector<int32_t> r1 = world.rings(core, 1), r2 = world.rings(core, 2), r3 = world.rings(core, kMaxRing);
    out.reserve(r3.size());
    // rings() is breadth first from the same start, so each list begins with the one before.
    for (size_t i = 0; i < r3.size(); ++i)
        out.push_back({r3[i], i == 0 ? 0 : i < r1.size() ? 1 : i < r2.size() ? 2 : 3});
    return out;
}

int ring_in(const std::vector<Ringed> &rings, int cell) {
    for (const Ringed &r : rings)
        if (r.cell == cell) return r.ring;
    return -1;
}

// Every group's cells, each with the group's index: its own cell and its footprint's (sorted by cell).
struct Owner {
    int32_t cell, index;
    bool core;
    bool operator<(const Owner &o) const { return cell < o.cell; }
};
std::vector<Owner> owners_of(const Society &s) {
    std::vector<Owner> out;
    out.reserve(s.groups.size() + 64);
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const Group &g = s.groups[i];
        if (g.population <= 0.0) continue;
        out.push_back({g.cell, static_cast<int32_t>(i), true});
        for (const int32_t c : g.extent) out.push_back({c, static_cast<int32_t>(i), false});
    }
    std::sort(out.begin(), out.end());
    return out;
}
const Owner *owner_at(const std::vector<Owner> &owners, int cell) {
    const auto it = std::lower_bound(owners.begin(), owners.end(), Owner{cell, 0, false});
    return it != owners.end() && it->cell == cell ? &*it : nullptr;
}

std::string town_year(const Ctx &x) { return "year " + thousands(year_number(x, x.now)); }

RecordEntry town_entry(Ctx &x, const Group &g, const std::string &title, const std::string &text) {
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Settlement;
    e.title = title;
    e.text = text;
    e.has_place = true;
    e.place = x.world.grid().center(g.cell);
    e.people = g.people;
    e.has_after = true;
    e.after_people = g.population;
    return e;
}

// --- Roles ---

// Goods in and out of a place last year.
double year_trade(const Group &g) {
    double traded = 0.0;
    for (int k = 0; k < economy::kTradeGoods; ++k) traded += g.econ.last.in[k] + g.econ.last.out[k];
    return traded;
}

std::vector<uint32_t> roles_of(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const auto &drainage = world.drainage();
    std::vector<uint32_t> roles(s.groups.size(), 0);
    std::vector<int32_t> roads(s.groups.size(), 0);
    auto index_of = [&](int32_t id) -> int {
        const Group *g = s.group(id);
        return g ? static_cast<int>(g - s.groups.data()) : -1;
    };
    for (const TradeLink &l : s.links) {
        const int a = index_of(l.a), b = index_of(l.b);
        for (const int i : {a, b}) {
            if (i < 0) continue;
            if (l.sea > 0.0) roles[static_cast<size_t>(i)] |= kPort;
            if (l.land > 0.0) ++roads[static_cast<size_t>(i)];
        }
    }
    for (size_t i = 0; i < s.groups.size(); ++i) {
        Group &g = s.groups[i];
        if (!can_rank(g)) {
            roles[i] = 0;
            continue;
        }
        const double traded = year_trade(g);
        g.trade_avg += (traded - g.trade_avg) / kMarketYears;
        if ((g.roles & kMarket) ? std::max(traded, g.trade_avg) >= kMarketKeep : g.trade_avg >= kMarketGoods) roles[i] |= kMarket;
        if (const People *p = s.people_of(g.people); p && p->culture.polity == culture::Polity::Chiefs && p->culture.seat == g.id)
            roles[i] |= kSeat;
        if (drainage.river(g.cell)) {
            int inflows = 0;
            for (int e = world.grid().neighbor_begin(g.cell); e < world.grid().neighbor_end(g.cell); ++e) {
                const int k = world.grid().neighbor(e);
                if (drainage.receiver[k] == g.cell && drainage.river(k)) ++inflows;
            }
            // Where rivers meet, or where roads meet a great river (too wide to wade).
            if (inflows >= 2 || (drainage.flow_km3[g.cell] >= kCrossingKm3 && roads[i] >= kRoadsAtRiver)) roles[i] |= kCrossing;
        }
        // The town at a bridge, or beside one, is a crossing too: the way over the river runs through it.
        for (const Bridge &b : s.bridges) {
            bool beside = b.cell == g.cell;
            for (int e = world.grid().neighbor_begin(g.cell); !beside && e < world.grid().neighbor_end(g.cell); ++e)
                beside = world.grid().neighbor(e) == b.cell;
            if (beside) roles[i] |= kCrossing;
        }
        // A port keeps its role while it is on the coast and its people sail, through a year without a crossing.
        if ((g.roles & kPort) && world.land(g.cell).coast)
            if (const People *p = s.people_of(g.people); p && p->sail_since >= 0.0) roles[i] |= kPort;
        const Vec3 at = world.grid().center(g.cell);
        for (const Myth &m : s.myths)
            if (m.people == g.people && m.blessed && world.distance_km(m.place, at) <= kShrineKm) {
                roles[i] |= kShrine;
                break;
            }
    }
    return roles;
}

// --- Ranks ---

int rank_for(const Group &g, uint32_t roles) {
    if (!can_rank(g)) return 0;
    int best = 0;
    for (int r = static_cast<int>(SettlementLevel::Town); r <= kLastSettlementLevel; ++r) {
        const double need = rank_people(r) * (r <= g.rank ? kKeepShare : 1.0);
        if (g.population >= need && role_count(roles) >= rank_roles(r)) best = r;
    }
    return best;
}

void tell_rank(Ctx &x, const Group &g, int before, int after) {
    const std::string roles = roles_words(g.roles);
    const std::string name = g.name.empty() ? g.place : g.name;
    const int town = static_cast<int>(SettlementLevel::Town);
    if (after > before) {
        const bool again = g.best_rank >= after;
        const std::string what = rank_name(after);
        RecordEntry e = town_entry(x, g, name + (again ? " is a " + what + " again" : " becomes a " + what),
                                   name + ", in " + g.place + ", has " + people_words(g.population) +
                                       (roles.empty() ? std::string(".") : ", and is " + roles + "."));
        e.cause = after == town ? "A place of " + thousands(kTownPeople) + " people or more with a role beyond its fields is a town."
                  : after == town + 1
                      ? "A town of " + thousands(kCityPeople) + " people or more with two roles is a city."
                      : "A city of " + thousands(kGreatCityPeople) + " people or more with three roles is a great city.";
        e.next = "As its people grow it can spread into the land around it, as far as its " +
                 std::string(after == town ? "first" : after == town + 1 ? "second" : "third") +
                 " ring of districts, if no larger town stands near.";
        const Vec3 at = e.place;
        x.s.add(e);
        // The record tells of every town; weight decides whether it interrupts.
        int world_at_rank = 0, landmass_at_rank = 0, people_at_rank = 0;
        const int32_t lm = x.world.landmass(g.cell);
        for (const Group &o : x.s.groups) {
            if (o.best_rank < after) continue;
            ++world_at_rank;
            if (x.world.landmass(o.cell) == lm) ++landmass_at_rank;
            if (o.people == g.people) ++people_at_rank;
        }
        if (!again && (after > town || world_at_rank <= 1)) {
            news::Event ev;
            ev.kind = kInterruptSettled;
            ev.text = e.title;
            ev.has_place = true;
            ev.place = at;
            ev.group_id = g.id;
            ev.people_id = g.people;
            ev.people = g.population;
            ev.place_name = name;
            if (world_at_rank <= 1) ev.first = news::FirstScope::World;
            else if (after > town && landmass_at_rank <= 1) ev.first = news::FirstScope::Landmass;
            else if (after > town && people_at_rank <= 1) ev.first = news::FirstScope::People;
            notify_event(x, std::move(ev));
        }
        return;
    }
    // Down.
    std::string why;
    if (g.population < rank_people(before) * kKeepShare)
        why = "Its people have fallen to " + people_words(g.population) + ".";
    else
        why = role_count(g.roles) == 0 ? "It is no longer a market, a port, a seat, a crossing or a shrine."
                                       : "It is only " + roles + " now.";
    RecordEntry e = town_entry(x, g,
                               after >= town ? name + " is a " + std::string(rank_name(after)) + " again"
                                             : name + " is no longer a town",
                               name + ", in " + g.place + ", was a " + rank_name(before) + ".");
    e.cause = why;
    e.next = "Its outer districts empty as it shrinks; the quarters left become ruins.";
    x.s.add(e);
}

// --- Footprints ---

// A quarter left: its ruin, and the record.
void release_cell(Ctx &x, Group &g, size_t at, const std::string &why) {
    const int32_t cell = g.extent[at];
    g.extent.erase(g.extent.begin() + static_cast<long>(at));
    g.released_years = x.now;
    SocietyWorld &world = x.world;
    Mark m = ruin_mark(x, g, RuinCause::Decline, false, MarkKind::Abandoned);
    const LandYield &y = world.land(cell);
    m.cell = cell;
    m.reclaim = static_cast<float>(ruins::reclaim_of(y.rain_mm, y.temp_c));
    m.level = static_cast<int32_t>(SettlementLevel::Town);
    m.homes = ruins::homes_for(m.level, g.population / std::max(1, g.footprint() + 1), false);
    m.works &= ~static_cast<uint32_t>(ruins::kTerraces | ruins::kCanal | ruins::kPalisade);
    if (g.culture.uses(culture::kTerraces) && world.elevation()[static_cast<size_t>(cell)] - world.sea() >= culture::kUplandFrom)
        m.works |= ruins::kTerraces;
    const std::string name = g.name.empty() ? g.place : g.name;
    m.clue = "A quarter of " + name + ", left in " + town_year(x) + " " + why + ".";
    RecordEntry e = town_entry(x, g, "A quarter of " + name + " stands empty",
                               "The quarter of " + name + " at " + world.place_of(cell) + " is left " + why + ".");
    e.place = world.grid().center(cell);
    e.next = "The houses there will fall in and the fields go back to the wild, unless people come again.";
    m.record = x.s.add(e).id;
    ruins::add_mark(x.s, std::move(m));
}

void shrink(Ctx &x, Group &g) {
    if (g.extent.empty()) return;
    std::vector<Ringed> rings = rings_of(x.world, g.cell);
    // The outermost cell goes first; of those, the last taken.
    size_t worst = 0;
    int worst_ring = -1;
    for (size_t i = 0; i < g.extent.size(); ++i) {
        const int r = ring_in(rings, g.extent[i]);
        if (r < 0) {  // (cannot happen: a footprint keeps to its rings)
            worst = i;
            worst_ring = kMaxRing + 1;
            break;
        }
        if (r >= worst_ring) {
            worst_ring = r;
            worst = i;
        }
    }
    const bool too_few = g.population < kReleaseShare * footprint_people(g.footprint());
    const bool too_far = worst_ring > rank_ring(g.rank);
    if (too_few) release_cell(x, g, worst, "as its people grew fewer");
    else if (too_far) release_cell(x, g, worst, g.rank > 0 ? "as it fell from the rank that held it" : "as it ceased to be a town");
}

void absorb(Ctx &x, Group &into, Group &v) {
    econ_follow(into);
    econ_follow(v);
    for (int k = 0; k < economy::kKinds; ++k) {
        into.econ.stock[k] += v.econ.stock[k];
        into.econ.flow.imported_stock[k] = std::min(into.econ.stock[k], into.econ.flow.imported_stock[k] + v.econ.flow.imported_stock[k]);
        into.econ.year.other[k] += v.econ.stock[k];
        v.econ.year.other[k] -= v.econ.stock[k];
        v.econ.stock[k] = 0.0;
        v.econ.flow.imported_stock[k] = 0.0;
    }
    into.econ.flow.season_start_stock = into.econ.stock;
    // Only a smaller village is taken in, so the place keeps its name (a merged place takes the larger one's).
    const std::string v_name = v.name.empty() ? v.place : v.name;
    into.population += v.population;
    into.stores += v.stores;
    v.population = 0.0;  // gone at the season's end (peoples.cpp), as a village left in a war
    v.stores = 0.0;
    for (GreatPerson &p : x.s.lives)
        if (p.group == v.id) {
            p.group = into.id;
            p.cell = into.cell;
        }
    const std::string name = into.name.empty() ? into.place : into.name;
    RecordEntry e = town_entry(x, into, name + " takes in " + v_name,
                               "The village of " + v_name + ", at " + v.place + ", is now a quarter of " + name + ".");
    x.s.add(e);
}

struct Pick {
    int32_t cell = -1;
    int32_t ring = 0;
    int32_t absorb = -1;  // index of the village there
    double score = 0.0;
};

Pick pick_cell(Ctx &x, const Group &g, size_t gi, const std::vector<Owner> &owners, const std::vector<Ringed> &rings,
               const std::vector<int32_t> &roads) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const HexGrid &grid = world.grid();
    const int max_ring = rank_ring(g.rank);
    Pick best;
    auto in_footprint = [&](int c) { return c == g.cell || std::find(g.extent.begin(), g.extent.end(), c) != g.extent.end(); };
    auto others_land = [&](int c) {  // another people's place, or a cell beside one
        auto foreign = [&](int k) {
            const Owner *o = owner_at(owners, k);
            return o && o->index != static_cast<int32_t>(gi) && s.groups[static_cast<size_t>(o->index)].people != g.people;
        };
        if (foreign(c)) return true;
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e)
            if (foreign(grid.neighbor(e))) return true;
        return false;
    };
    for (const Ringed &r : rings) {
        if (r.ring == 0 || r.ring > max_ring || in_footprint(r.cell)) continue;
        int touching = 0;
        for (int e = grid.neighbor_begin(r.cell); e < grid.neighbor_end(r.cell); ++e) touching += in_footprint(grid.neighbor(e));
        if (touching == 0) continue;  // grows from its edge
        const LandYield &y = world.land(r.cell);
        if (!y.land || !y.settle || y.farm() <= 0.0) continue;
        int32_t absorb = -1;
        if (const Owner *o = owner_at(owners, r.cell)) {
            const Group &v = s.groups[static_cast<size_t>(o->index)];
            // Its own people's village, smaller and not a town, can become a quarter (a town nearby stays its own place).
            if (!o->core || v.people != g.people || v.population >= g.population || !v.extent.empty() ||
                v.rank >= static_cast<int>(SettlementLevel::Town) ||
                v.survival.mobile() || (s.flame.active() && s.flame.index(v.id) >= 0) ||
                std::find(s.shared_fire.homes.begin(), s.shared_fire.homes.end(), v.id) != s.shared_fire.homes.end())
                continue;
            absorb = o->index;
        }
        if (others_land(r.cell)) continue;
        const bool road = std::binary_search(roads.begin(), roads.end(), r.cell);
        double score = y.farm() * (1.0 + (y.river ? 0.5 : 0.0) + (y.coast ? 0.3 : 0.0) + (road ? 0.3 : 0.0)) *
                       (1.0 + 0.15 * (touching - 1)) * (1.0 - 0.15 * (r.ring - 1));
        score *= 0.95 + 0.1 * unit(key_of(world.seed(), 0x70A11ull, static_cast<uint64_t>(g.id), static_cast<uint64_t>(r.cell)));
        if (score > best.score) best = {r.cell, r.ring, absorb, score};
    }
    return best;
}

}  // namespace

void yearly_settlements(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const bool quiet = s.towns_quiet;  // a game from before the ranks: they are worked out without a word
    s.towns_quiet = false;
    name_places(s, world.seed());
    // Nor did it keep a market's years: its last year stands for them.
    if (quiet)
        for (Group &g : s.groups) g.trade_avg = year_trade(g);
    // Roles and ranks.
    const std::vector<uint32_t> roles = roles_of(x);
    for (size_t i = 0; i < s.groups.size(); ++i) {
        Group &g = s.groups[i];
        if (g.population <= 0.0) continue;
        g.roles = roles[i];
        const int before = g.rank, after = rank_for(g, g.roles);
        // A place falls in rank only once it has fallen short for years on end (a bad
        // harvest or a quiet market takes no rank away); it rises at once.
        if (after >= before) g.rank_wane = -1.0;
        if (after == before) continue;
        if (after < before) {
            if (g.rank_wane < 0.0) g.rank_wane = x.now;
            if (x.now - g.rank_wane < kRankMemoryYears) continue;
            g.rank_wane = -1.0;
        }
        g.rank = after;
        g.rank_since = x.now;
        if (!quiet) tell_rank(x, g, before, after);
        g.best_rank = std::max(g.best_rank, after);
    }
    // Decline: a cell a year.
    for (Group &g : s.groups)
        if (g.population > 0.0 && !g.extent.empty()) shrink(x, g);
    // Growth: a cell a year, the largest places first.
    std::vector<size_t> growing;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const Group &g = s.groups[i];
        if (g.population <= 0.0 || g.rank < static_cast<int>(SettlementLevel::Town) || g.footprint() >= kMaxFootprint ||
            g.population < footprint_people(g.footprint() + 1) || x.now - g.released_years < kRegrowYears ||
            crowding(world, g) < people::kSplitCrowding)
            continue;
        growing.push_back(i);
    }
    if (growing.empty()) return;
    std::sort(growing.begin(), growing.end(),
              [&](size_t a, size_t b) { return s.groups[a].population != s.groups[b].population ? s.groups[a].population > s.groups[b].population : a < b; });
    // The towns, largest first (for the central-place test).
    std::vector<size_t> towns;
    for (size_t i = 0; i < s.groups.size(); ++i)
        if (s.groups[i].population > 0.0 && s.groups[i].rank >= static_cast<int>(SettlementLevel::Town)) towns.push_back(i);
    // Each growing place's roads: the cells its land links pass.
    std::vector<std::vector<int32_t>> roads(growing.size());
    for (const TradeLink &l : s.links) {
        if (l.land <= 0.0) continue;
        for (size_t k = 0; k < growing.size(); ++k) {
            const int32_t id = s.groups[growing[k]].id;
            if (l.a == id || l.b == id) roads[k].insert(roads[k].end(), l.path.begin(), l.path.end());
        }
    }
    std::vector<Owner> owners = owners_of(s);
    for (size_t k = 0; k < growing.size(); ++k) {
        Group &g = s.groups[growing[k]];
        if (g.population <= 0.0) continue;  // taken in by a larger place this year
        std::sort(roads[k].begin(), roads[k].end());
        const std::vector<Ringed> rings = rings_of(world, g.cell);
        const Pick p = pick_cell(x, g, growing[k], owners, rings, roads[k]);
        if (p.cell < 0) continue;
        // No larger town within this ring's reach.
        const Vec3 at = world.grid().center(g.cell);
        bool central = true;
        for (const size_t t : towns) {
            const Group &o = s.groups[t];
            if (t == growing[k] || o.population <= g.population || o.population <= 0.0) continue;
            if (world.distance_km(world.grid().center(o.cell), at) < central_km(g.footprint() + 1)) {
                central = false;
                break;
            }
        }
        if (!central) continue;
        if (p.absorb >= 0) absorb(x, g, s.groups[static_cast<size_t>(p.absorb)]);
        g.extent.push_back(p.cell);
        owners = owners_of(s);
    }
}

}  // namespace detail

void name_places(Society &s, uint64_t seed) {
    for (Group &g : s.groups)
        if (g.name.empty()) g.name = place_name(seed, g.people, g.id);
}

}  // namespace societas
