// Towns and Cities (sim/settlements.h): names, roles, ranks, and footprints
// that grow and shrink.
#include "societas/sim/settlements.h"

#include <algorithm>
#include <optional>
#include <cmath>

#include "society_internal.h"
#include "societas/sim/ruins.h"
#include "societas/util/parallel.h"

namespace societas {

using namespace towns;

double footprint_people(int cells) { return kFootprintPeople * std::pow(std::max(cells, 1), 1.5); }

double rank_people(int rank) {
    return rank >= static_cast<int>(SettlementLevel::GreatCity) ? kGreatCityPeople
           : rank == static_cast<int>(SettlementLevel::City)    ? kCityPeople
                                                                : kTownPeople;
}

int rank_roles(int rank) { return std::clamp(rank - static_cast<int>(SettlementLevel::Town) + 1, 1, 3); }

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
    return g.survival.home == Home::Village && g.population > 0.0;
}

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
    std::optional<GroupsByCell> by_cell;
    for (const TradeLink &l : s.links) {
        if (l.sea > 0.0) {
            if (!by_cell) by_cell.emplace(s);
            const int ports[] = {resolve_port_group(s, world.grid(), l.port_a, l.a, &*by_cell),
                                 resolve_port_group(s, world.grid(), l.port_b, l.b, &*by_cell)};
            for (int id : ports)
                if (const int i = index_of(id); i >= 0 && world.land(s.groups[i].cell).coast) roles[i] |= kPort;
        }
        const int a = index_of(l.a), b = index_of(l.b);
        for (const int i : {a, b}) {
            if (i < 0) continue;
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
// A town can coordinate with a neighbouring village while both keep their
// own households, trade, land, and local works.
void update_districts(Ctx &x) {
    Society &s = x.s;
    const int town_rank = static_cast<int>(SettlementLevel::Town);
    std::vector<const Group *> centres(s.groups.size(), nullptr);
    std::vector<double> costs(s.groups.size(), 0.0);
    std::vector<uint8_t> has_districts(s.groups.size(), 0);
    for (Group &g : s.groups) {
        if (g.town < 0) continue;
        const Group *town = s.group(g.town);
        if (!town || town->rank < town_rank || town->people != g.people ||
            town->population <= 0.0 || g.rank >= town_rank || g.survival.mobile()) {
            g.town = -1;
            continue;
        }
        has_districts[static_cast<size_t>(town - s.groups.data())] = 1;
    }
    auto consider = [&](const Group &village, const Group &town, double days) {
        const size_t i = static_cast<size_t>(&village - s.groups.data());
        if (village.rank >= town_rank || village.town >= 0 || village.survival.mobile() ||
            has_districts[i] || village.people != town.people || village.population <= 0.0 ||
            town.rank < town_rank || town.population <= village.population || town.town >= 0)
            return;
        if (!centres[i] || days < costs[i] || (days == costs[i] && town.id < centres[i]->id)) {
            centres[i] = &town;
            costs[i] = days;
        }
    };
    for (const TradeLink &link : s.links) {
        const double days = link.land + link.river;
        if (link.sea > 0.0 || days <= 0.0 || days > 2.5) continue;
        const Group *a = s.group(link.a), *b = s.group(link.b);
        if (!a || !b) continue;
        consider(*a, *b, days);
        consider(*b, *a, days);
    }
    for (size_t i = 0; i < centres.size(); ++i) {
        if (!centres[i]) continue;
        Group &village = s.groups[i];
        const Group &town = *centres[i];
        village.town = town.id;
        RecordEntry e = town_entry(x, village, village.name + " joins " + town.name,
                                   village.name + " becomes a district of " + town.name +
                                   ". Its homes and fields stay where they are.");
        s.add(e);
    }
}

void shrink(Ctx &x, Group &g) {
    if (g.extent.empty()) return;
    SocietyWorld &world = x.world;
    // First give up land lost to water. Otherwise reduce the working area
    // when the population falls, starting with its least productive land.
    const auto least = std::min_element(g.extent.begin(), g.extent.end(), [&](int a, int b) {
        return cell_land(world, g, a) < cell_land(world, g, b);
    });
    if (cell_land(world, g, *least) > 0.0 && g.population >= kReleaseShare * footprint_people(g.footprint()))
        return;
    g.extent.erase(least);
    g.released_years = x.now;
    x.s.add(town_entry(x, g, g.name + " gives up outlying land",
                       "People at " + g.name + " have stopped working some of their outlying land."));
}

bool needs_land(const Group &g, double now) {
    return !g.survival.mobile() && g.footprint() < kMaxFootprint &&
           g.population >= footprint_people(g.footprint() + 1) && now - g.released_years >= kRegrowYears;
}

// The land a place could take on next, before others' claims: each cell in
// ring order with its worth. Safe on a worker thread (under a ThreadSearch).
std::vector<std::pair<int32_t, double>> field_choices(SocietyWorld &world, const Group &g) {
    const HexGrid &grid = world.grid();
    const auto holds = [&](int c) {
        return c == g.cell || std::find(g.extent.begin(), g.extent.end(), c) != g.extent.end();
    };
    world.trade_search({g.cell}, {0}, 6.0);
    std::vector<std::pair<int32_t, double>> out;
    for (int c : world.rings(g.cell, kMaxRing)) {
        if (world.searched_owner(c) < 0) continue;
        const LandYield &land = world.land(c);
        if (!land.land || !land.settle) continue;
        bool adjoining = false;
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e)
            if (holds(grid.neighbor(e))) adjoining = true;
        if (!adjoining) continue;
        out.emplace_back(c, cell_land(world, g, c) / (1.0 + world.searched_cost(c)));
    }
    return out;
}

// The best of them no one has taken (-1: none).
int best_field(const std::vector<std::pair<int32_t, double>> &choices, const std::vector<int32_t> &taken) {
    int best = -1;
    double best_score = 0.0;
    for (const auto &[c, score] : choices) {
        if (std::binary_search(taken.begin(), taken.end(), c)) continue;
        if (score > best_score) {
            best_score = score;
            best = c;
        }
    }
    return best;
}

int pick_field(Ctx &x, const Group &g, const std::vector<int32_t> &taken) {
    return best_field(field_choices(x.world, g), taken);
}

}  // namespace

bool can_work_more_land(Ctx &x, const Group &g, const std::vector<int32_t> &taken) {
    // A town or its district can absorb moderate crowding through more
    // fields. Independent villages still look to found an offshoot.
    const bool belongs_to_town = g.rank >= static_cast<int>(SettlementLevel::Town) || g.town >= 0;
    return belongs_to_town && crowding(x.world, g) < 1.25 && needs_land(g, x.now) && pick_field(x, g, taken) >= 0;
}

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
    update_districts(x);
    for (Group &g : s.groups)
        if (g.population > 0.0 && !g.extent.empty()) shrink(x, g);

    std::vector<size_t> growing;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        const Group &g = s.groups[i];
        if (!needs_land(g, x.now) ||
            crowding(world, g) < people::kSplitCrowding)
            continue;
        growing.push_back(i);
    }
    if (growing.empty()) return;
    std::stable_sort(growing.begin(), growing.end(), [&](size_t a, size_t b) {
        return s.groups[a].population > s.groups[b].population;
    });
    const CrossingServices services = services_of(s, world);
    world.set_crossing_services(&services);
    std::vector<int32_t> taken = group_cells(s);
    // Simulation Pace: each place's choices on the worker threads (a place's
    // own land and the ground don't change before its turn), then the claims
    // in order, each seeing those before it.
    std::vector<std::vector<std::pair<int32_t, double>>> choices(growing.size());
    parallel_for(static_cast<int>(growing.size()), 64, [&](int begin, int end) {
        const SocietyWorld::ThreadSearch own(world);
        for (int k = begin; k < end; ++k) choices[k] = field_choices(world, s.groups[growing[k]]);
    }, 8);
    for (size_t k = 0; k < growing.size(); ++k) {
        Group &g = s.groups[growing[k]];
        const int field = best_field(choices[k], taken);
        if (field < 0) continue;
        g.extent.push_back(field);
        take_cell(taken, field);
    }
    world.set_crossing_services(nullptr);
}

}  // namespace detail

void name_places(Society &s, uint64_t seed) {
    for (Group &g : s.groups)
        if (g.name.empty()) g.name = place_name(seed, g.people, g.id);
}

}  // namespace societas
