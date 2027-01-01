#include "society_internal.h"

#include <algorithm>
#include <limits>
#include <set>

namespace societas::challenges {
namespace {

enum Family { Food, Settlement, Trade, Diplomacy, Knowledge, Cities, Restraint, Discovery, Witness, FamilyCount };
enum Condition {
    Fed, Reserve, Village, Cargo, Peace, Crafts, Town, CitySupply, FedUnassisted, Learn,
    DryGranary, Upland, Centenary, DiverseCrops, SaltRoad, PreservedFish, RoadAfterWar, Grudge,
    SeaCargo, Voyage, CommonMarket, GrainUpriver, SupportTown, CopperFind, BridgeUse, NewHearth,
    WatchHearth, WatchLesson, WatchArrival, WatchFlood, WatchFair, WatchBridge, WatchFirstShip, WatchLandmark,
    FirstWinter, CachedHearth, Grove, TwoPantries, BothBanks, LowRiver, FestivalFood, TradeUnassisted, PracticeMemory,
    ThreeValleys, BorderBread, RecoverFuel, PilgrimPath, AgreedWeights
};

struct Definition {
    Terms terms;
    Family family;
    Condition condition;
    double mana;
    int acumen;
};

constexpr Definition definitions[] = {
#include "challenge_catalogue.inc"
};

constexpr int max_offers = 3;
constexpr int offer_seasons = 8;

const Definition &definition(const Offer &o) { return definitions[o.rule]; }

bool fed(const Group *g) { return g && g->population > 0 && g->hunger <= 0.1; }
bool reserve(const Group *g) { return fed(g) && g->stores >= 0.25 * g->population; }
bool town(const Group *g) { return g && g->rank >= static_cast<int>(SettlementLevel::Town); }
bool city(const Group *g) { return g && g->rank >= static_cast<int>(SettlementLevel::City); }
bool pilot_port(const Society &s, const Group &g) {
    const auto *p = s.people_of(g.people);
    return p && p->sail_since >= 0.0 && !g.survival.mobile() && g.population >= economy::kMinBoatPeople &&
           g.econ.timber_met >= economy::kBoatMet && g.econ.fiber_met >= economy::kBoatMet &&
           g.outlook_crowd >= 0.1 && s.season_start_years >= g.voyage_look_years;
}
bool practice(const Group *g, int p) { return fed(g) && g->culture.uses(p); }
bool contact_rule(Condition c) { return c == Peace || c == Grudge || c == RoadAfterWar || c == CommonMarket || c == BorderBread; }
bool route_rule(Condition c) {
    return c == Cargo || c == SeaCargo || c == SaltRoad || c == GrainUpriver || c == SupportTown || c == TradeUnassisted;
}
bool witness_rule(Condition c) { return c >= WatchHearth && c <= WatchLandmark; }
bool contact_opportunity(Condition condition, const Contact &c) {
    if (condition == Grudge) return c.culture.grudge_a > 1e-5 || c.culture.grudge_b > 1e-5;
    if (condition == RoadAfterWar) return c.war_ended_years >= 0.0 && c.last_trade_years < c.war_ended_years;
    if (condition == CommonMarket) return c.food_ab > 0.0 && c.food_ba > 0.0;
    if (condition == BorderBread) return (c.culture.grudge_a > 0 || c.culture.grudge_b > 0) && c.carried_last > 0;
    return true;
}

int suppliers(const Society &s, SocietyWorld &world, int id, bool valleys) {
    std::array<int, 3> outlets{-1, -1, -1};
    unsigned meals = 0;
    size_t count = 0;
    const auto &drainage = world.drainage();
    for (const auto &route : s.routes) {
        if (route.to != id || !route.open || !(route.carried_bits & 0xfu) || !economy::is_food(route.good)) continue;
        const auto *from = s.group(route.from);
        if (!reserve(from)) continue;
        if (!valleys) {
            meals |= 1u << route.good;
            if ((meals & (1u << economy::kGrain)) && (meals & (1u << economy::kFish))) return 2;
            continue;
        }
        int outlet = from->cell;
        while (drainage.receiver[outlet] >= 0 && drainage.land[drainage.receiver[outlet]]) outlet = drainage.receiver[outlet];
        if (std::find(outlets.begin(), outlets.end(), outlet) == outlets.end()) {
            outlets[count++] = outlet;
            if (count == outlets.size()) break;
        }
    }
    return static_cast<int>(count);
}

bool copper_at(const Society &s, int people, int cell) {
    return std::any_of(s.finds.begin(), s.finds.end(), [&](const Society::Find &f) {
        return f.people == people && f.cell == cell && f.good == economy::kCopper;
    });
}

int bridge_cell(const Route &r, SocietyWorld &world, const CrossingServices &services, CrossingKind kind) {
    for (const auto &crossing : world.crossings_along(r.path, r.modes, &services))
        if (crossing.kind == kind) return crossing.cell;
    return -1;
}

bool return_cargo(const Society &s, const Route &route, bool sea) {
    return std::any_of(s.routes.begin(), s.routes.end(), [&](const Route &other) {
        return other.from == route.to && other.to == route.from && other.open && (other.carried_bits & 0xfu) &&
               (sea ? other.by_sea() : economy::is_food(other.good));
    });
}

const Society::AcumenProject *pilgrimage(const Society &s, int from, int to) {
    const auto found = std::find_if(s.projects.begin(), s.projects.end(), [&](const auto &p) {
        return p.kind == Society::Pilgrimage && p.site == from && p.a == to;
    });
    return found == s.projects.end() ? nullptr : &*found;
}
int crafts(const Group &g) {
    int count = 0;
    for (int p = 0; p < culture::kPractices; ++p)
        if (g.culture.uses(p)) ++count;
    return count;
}

const Route *route_for(const Society &s, int32_t id) {
    const auto it = std::find_if(s.routes.begin(), s.routes.end(), [id](const Route &r) { return r.id == id; });
    return it == s.routes.end() ? nullptr : &*it;
}

const Contact *contact_for(const Society &s, const Group &a, const Group &b) {
    const auto it = std::find_if(s.contacts.begin(), s.contacts.end(), [&](const auto &c) {
        return c.a == std::min(a.people, b.people) && c.b == std::max(a.people, b.people);
    });
    return it == s.contacts.end() ? nullptr : &*it;
}

bool eligible(const Society &s, const Offer &o) {
    const auto *a = s.group(o.a), *b = s.group(o.b);
    if (!a) return false;
    const auto condition = definition(o).condition;
    if (route_rule(condition) || condition == CitySupply || condition == SupportTown) {
        const auto *r = route_for(s, o.route);
        return r && r->open && (r->carried_bits & 1u) && fed(a) && fed(b) &&
               (condition != CitySupply || (city(a) && reserve(a) && reserve(b)));
    }
    if (contact_rule(condition)) {
        const auto *c = b ? contact_for(s, *a, *b) : nullptr;
        if (!c || !c->current || c->war || c->raids != o.baseline || !fed(a) || !fed(b)) return false;
        return contact_opportunity(condition, *c);
    }
    switch (definition(o).condition) {
    case Fed: return a->population > 0;
    case Reserve: return a->food_year >= 0.75;
    case Village: return a->survival.home == Home::Camp && a->food_year >= 0.85;
    case Crafts: return town(a) && fed(a) && crafts(*a) >= 3;
    case Town: return town(a) && fed(a);
    case FedUnassisted: return fed(a) && a->well_seasons >= 8;
    case Learn: return fed(a) && fed(b) && a->people != b->people && b->culture.uses(o.baseline) &&
                       !a->culture.knows(o.baseline) && a->culture.heard[o.baseline] >= 0.5f;
    case DryGranary: return a->above_flood() && practice(a, culture::kGranaries);
    case Upland: return practice(a, culture::kTerraces);
    case PreservedFish: return practice(a, culture::kDrying) && a->econ.stock[economy::kFish] > 0.0;
    case Centenary: return town(a) && fed(a) && s.season_start_years - a->founded_years >= 96.0 &&
                           s.season_start_years - a->founded_years < 100.0;
    case DiverseCrops: return b && a->crop >= 0 && b->crop >= 0 && a->crop != b->crop && fed(a) && fed(b);
    case Voyage: return fed(a) && pilot_port(s, *a);
    case CopperFind: return fed(a) && !a->survival.mobile() && !copper_at(s, a->people, o.cell);
    case BridgeUse: return fed(a) && fed(b);
    case NewHearth: return fed(a) && !a->survival.mobile() && a->outlook_crowd >= 0.2;
    case WatchHearth: return fed(a) && a->survival.home == Home::Camp && a->food_year >= 0.85;
    case WatchLesson: return fed(a);
    case WatchArrival: return fed(a) && fed(b);
    case WatchFlood: return fed(a) && a->above_flood();
    case WatchFair: return fed(a) && fed(b);
    case WatchBridge: return fed(a) && fed(b);
    case WatchFirstShip: return fed(a) && fed(b) &&
        std::none_of(s.routes.begin(), s.routes.end(), [&](const auto &r) { return r.to == o.a && r.by_sea() && r.total > 0.0; });
    case WatchLandmark: return town(a) && fed(a) && std::find(a->extent.begin(), a->extent.end(), o.cell) == a->extent.end();
    case FirstWinter: return a->survival.home == Home::Camp && !a->survival.wintered && fed(a);
    case CachedHearth: return a->survival.mobile() && a->survival.cached_food() > 0 && fed(a);
    case Grove: return fed(a) && s.active_project(Society::SacredGrove, a->id);
    case TwoPantries: return reserve(a) && reserve(b);
    case AgreedWeights: return reserve(a) && reserve(b) && s.common_measure(a->id, b->id);
    case PilgrimPath: {
        const auto *p = b ? pilgrimage(s, a->id, b->id) : nullptr;
        return p && p->reading >= 1 && fed(a) && fed(b) && s.season - p->started <= 76;
    }
    case BothBanks: return fed(a) && fed(b);
    case LowRiver: return fed(a) && a->cell == s.gauge_cell && s.gauge_active && s.gauge_expected_flow < 0.75;
    case FestivalFood: return town(a) && fed(a);
    case ThreeValleys: return city(a) && fed(a);
    case PracticeMemory: return fed(a) && culture::teachable(o.baseline) && a->culture.uses(o.baseline) &&
                                a->culture.from[o.baseline] >= 0 && a->culture.from[o.baseline] != a->people;
    case RecoverFuel: return practice(a, culture::kPottery) && a->econ.timber_met < 0.75;
    default: return false;
    }
    return false;
}

enum Result { Miss, Hit, Lost };

Result judge(const Society &s, const Offer &o, SocietyWorld &world) {
    const auto *a = s.group(o.a), *b = s.group(o.b);
    if (!a || (o.b >= 0 && !b)) return Lost;
    const auto condition = definition(o).condition;
    if (condition == WatchLandmark) {
        if (s.challenges.observed_cell < 0 || !fed(a) || world.distance_km(o.cell, s.challenges.observed_cell) > 150.0) return Miss;
        return std::find(a->extent.begin(), a->extent.end(), o.cell) != a->extent.end() ? Hit : Miss;
    }
    if (witness_rule(condition) && condition != WatchBridge) return o.baseline > 0 && fed(a) ? Hit : Miss;
    if (route_rule(condition)) {
        if (condition == TradeUnassisted && o.baseline != 0) return Lost;
        const auto *r = route_for(s, o.route);
        if (!r || !r->open) return Lost;
        if (!(r->carried_bits & 1u) || !fed(a) || !fed(b)) return Miss;
        if (condition == SupportTown && (!town(a) || !return_cargo(s, *r, false))) return Miss;
        if (condition == SeaCargo && (!r->by_sea() || !return_cargo(s, *r, true))) return Miss;
        if (condition == TradeUnassisted && !return_cargo(s, *r, false)) return Miss;
        return Hit;
    }
    if (contact_rule(condition)) {
        const auto *c = contact_for(s, *a, *b);
        if (!c || c->war || c->raids != o.baseline || c->a != o.people_a || c->b != o.people_b) return Lost;
        if (!c->current || !fed(a) || !fed(b)) return Miss;
        if (condition == Grudge) return c->culture.grudge_a <= 1e-5 && c->culture.grudge_b <= 1e-5 ? Hit : Miss;
        if (condition == RoadAfterWar) return c->last_trade_years > c->war_ended_years ? Hit : Miss;
        if (condition == CommonMarket) return c->carried_last > 0.0 && c->food_ab > 0.0 && c->food_ba > 0.0 ? Hit : Miss;
        if (condition == BorderBread) return c->food_ab > 0.0 && c->food_ba > 0.0 ? Hit : Miss;
        return Hit;
    }
    switch (condition) {
    case Fed: return fed(a) ? Hit : Miss;
    case FedUnassisted: return o.baseline != 0 ? Lost : fed(a) ? Hit : Miss;
    case Reserve: return reserve(a) ? Hit : Miss;
    case Village: return fed(a) && a->survival.home == Home::Village ? Hit : Miss;
    case Crafts: return town(a) && fed(a) && crafts(*a) >= 3 ? Hit : Miss;
    case Town: return town(a) && fed(a) ? Hit : Miss;
    case CitySupply: return city(a) && reserve(a) && reserve(b) ? Hit : Miss;
    case Learn:
        return fed(a) && fed(b) && a->culture.uses(o.baseline) && a->culture.from[o.baseline] == b->people ? Hit : Miss;
    case DryGranary: return a->above_flood() && reserve(a) && practice(a, culture::kGranaries) ? Hit : Miss;
    case Upland: return practice(a, culture::kTerraces) ? Hit : Miss;
    case PreservedFish:
        return practice(a, culture::kDrying) && a->econ.stock[economy::kFish] >= a->population / 48.0 ? Hit : Miss;
    case Centenary: return town(a) && fed(a) ? Hit : Miss;
    case DiverseCrops: return fed(a) && fed(b) && a->crop >= 0 && b->crop >= 0 && a->crop != b->crop ? Hit : Miss;
    case Voyage: return fed(a) && fed(b) ? Hit : Miss;
    case FirstWinter: return fed(a) && a->survival.wintered ? Hit : Miss;
    case CachedHearth: return fed(a) && a->survival.fire && a->survival.cached_food() > 0.0 ? Hit : Miss;
    case Grove: return fed(a) && a->cell == o.cell && s.active_project(Society::SacredGrove, a->id) ? Hit : Miss;
    case TwoPantries: return reserve(a) && reserve(b) ? Hit : Miss;
    case AgreedWeights:
        if (!eligible(s, o)) return Miss;
        return std::any_of(s.routes.begin(), s.routes.end(), [&](const auto &r) {
            return r.open && (r.carried_bits & 1u) &&
                   ((r.from == o.a && r.to == o.b) || (r.from == o.b && r.to == o.a));
        }) ? Hit : Miss;
    case PilgrimPath: {
        const auto *p = pilgrimage(s, o.a, o.b);
        if (!p || p->reading < o.baseline) return Lost;
        return fed(a) && fed(b) && p->reading >= o.baseline + 3 ? Hit : Miss;
    }
    case BothBanks: return fed(a) && fed(b) && a->food_year >= 0.75 && b->food_year >= 0.75 ? Hit : Miss;
    case LowRiver: return fed(a) && a->cell == o.cell ? Hit : Miss;
    case FestivalFood: return fed(a) && suppliers(s, world, a->id, false) == 2 ? Hit : Miss;
    case ThreeValleys: return city(a) && fed(a) && suppliers(s, world, a->id, true) == 3 ? Hit : Miss;
    case PracticeMemory: return eligible(s, o) ? Hit : Miss;
    case RecoverFuel: return practice(a, culture::kPottery) && a->econ.timber_met >= 0.85 &&
                       a->econ.stock[economy::kTimber] >= 0.1 * a->population * economy::kNeedTimber ? Hit : Miss;
    case NewHearth: return fed(a) && fed(b) && b->survival.home == Home::Village ? Hit : Miss;
    case CopperFind:
        return fed(a) && copper_at(s, a->people, o.cell) &&
               (a->econ.year->used[economy::kCopper] > 0.0 || a->econ.year->out[economy::kCopper] > 0.0 ||
                a->econ.last->used[economy::kCopper] > 0.0 || a->econ.last->out[economy::kCopper] > 0.0) ? Hit : Miss;
    case BridgeUse:
    case WatchBridge: {
        if (condition == WatchBridge &&
            (s.challenges.observed_cell < 0 || world.distance_km(o.cell, s.challenges.observed_cell) > 150.0)) return Miss;
        if (!fed(a) || !fed(b) ||
            std::none_of(s.bridges.begin(), s.bridges.end(), [&](const auto &bridge) { return bridge.cell == o.cell; })) return Miss;
        const auto services = crossing_services(s, world);
        for (const Route &r : s.routes) {
            if (!r.open || !(r.carried_bits & 1u) || !((r.from == o.a && r.to == o.b) || (r.from == o.b && r.to == o.a))) continue;
            const auto crossings = world.crossings_along(r.path, r.modes, &services);
            if (std::any_of(crossings.begin(), crossings.end(), [&](const RiverCrossing &x) {
                    return x.cell == o.cell && x.kind == CrossingKind::Bridge;
                })) return Hit;
        }
        return Miss;
    }
    default: return Miss;
    }
    return Miss;
}

std::string name(const Group &g) { return g.name.empty() ? g.place : g.name; }

bool permitted(const Offer &o, const Society &s) {
    if (o.id < 0 || o.expires <= s.season || !eligible(s, o)) return false;
    if (!contact_rule(definition(o).condition)) return true;
    const auto *a = s.group(o.a), *b = s.group(o.b);
    return std::min(a->people, b->people) == o.people_a && std::max(a->people, b->people) == o.people_b;
}

}  // namespace

std::string standing(const Society &s, const Offer &o) {
    std::string out;
    for (const int32_t id : {o.a, o.b}) {
        const Group *g = s.group(id);
        if (!g) continue;
        out += (out.empty() ? "Now: " : " ") + detail::sentence(name(*g)) + " has " + detail::people_words(g->population) + ", ate " +
               detail::pct(1.0 - g->hunger) + " of its need last season and holds " +
               detail::months_words(g->population > 0.0 ? g->stores / g->population : 0.0) + ".";
    }
    return out;
}

const Terms &Offer::terms() const { return definition(*this).terms; }
bool Offer::witness() const { return witness_rule(definition(*this).condition); }
bool Offer::fixed_observation() const {
    const auto condition = definition(*this).condition;
    return condition == WatchBridge || condition == WatchLesson || condition == WatchLandmark;
}

void Board::refresh(const Society &s, SocietyWorld &world) {
    if (s.season < refresh_at) {
        offers.erase(std::remove_if(offers.begin(), offers.end(), [&](const Offer &o) { return !permitted(o, s); }), offers.end());
        if (!offers.empty() || active.id >= 0 || s.groups.empty()) return;
    }
    offers.clear();
    refresh_at = s.season + offer_seasons;
    if (s.groups.empty() || next_id > std::numeric_limits<int32_t>::max() - max_offers) return;
    struct Candidate { Offer offer; uint64_t score = 0; };
    std::array<Candidate, std::size(definitions)> candidates;
    std::set<std::pair<int32_t, int32_t>> food_ways;
    for (const Route &route : s.routes)
        if (route.open && (route.carried_bits & 0xfu) && economy::is_food(route.good))
            food_ways.emplace(route.from, route.to);
    const uint64_t round = static_cast<uint64_t>(s.season / offer_seasons);
    auto consider = [&](int rule, const Group &a, const Group *b = nullptr, int route = -1,
                        int baseline = 0, int people_a = -1, int people_b = -1) {
        if (active.rule == rule && active.a == a.id && active.b == (b ? b->id : -1)) return;
        if (last.rule == rule && last.a == a.id && last.b == (b ? b->id : -1)) return;
        const uint64_t key = detail::key_of(world.seed(), round, rule, (static_cast<uint64_t>(a.id) << 32) |
                                              static_cast<uint32_t>(b ? b->id : 0));
        Candidate &best = candidates[rule];
        if (best.offer.rule >= 0 && key <= best.score) return;
        best.score = key;
        best.offer.rule = rule;
        best.offer.a = a.id;
        best.offer.b = b ? b->id : -1;
        best.offer.route = route;
        best.offer.cell = a.cell;
        best.offer.people_a = people_a;
        best.offer.people_b = people_b;
        best.offer.baseline = baseline;
    };
    for (int rule = 0; rule < static_cast<int>(std::size(definitions)); ++rule) {
        switch (definitions[rule].condition) {
        case Cargo:
        case TradeUnassisted:
        case TwoPantries:
        case BothBanks:
        case WatchArrival:
        case BridgeUse:
        case WatchBridge:
        case SeaCargo:
        case SaltRoad:
        case GrainUpriver:
        case SupportTown:
        case DiverseCrops:
        case CitySupply:
        case Learn:
            for (const Route &r : s.routes) {
                if (!r.open || !(r.carried_bits & 1u)) continue;
                const auto *a = s.group(r.from), *b = s.group(r.to);
                const auto condition = definitions[rule].condition;
                if (condition == CitySupply) {
                    if (city(b) && reserve(a) && reserve(b)) consider(rule, *b, a, r.id);
                } else if (!fed(a) || !fed(b)) continue;
                else if (condition == Learn && a->people != b->people) {
                    for (int p = 0; p < culture::kPractices; ++p) {
                        if (b->culture.uses(p) && !a->culture.knows(p) && a->culture.heard[p] >= 0.5f)
                            consider(rule, *a, b, -1, p);
                        if (a->culture.uses(p) && !b->culture.knows(p) && b->culture.heard[p] >= 0.5f)
                            consider(rule, *b, a, -1, p);
                    }
                } else if (condition == DiverseCrops && a->crop >= 0 && b->crop >= 0 && a->crop != b->crop)
                    consider(rule, *a, b);
                else if (condition == WatchArrival && r.by_sea()) consider(rule, *b, a);
                else if (condition == TwoPantries && a->way == Way::Farming && b->way == Way::Farming &&
                         reserve(a) && reserve(b) && world.distance_km(a->cell, b->cell) < 250.0 &&
                         std::abs(world.land(a->cell).rain_mm - world.land(b->cell).rain_mm) > 100.0)
                    consider(rule, *a, b);
                else if (condition == BothBanks && a->way == Way::Farming && b->way == Way::Farming && r.land > 0.0) {
                    if (!world.crossings_along(r.path, r.modes, nullptr).empty()) consider(rule, *a, b);
                }
                else if (condition == TradeUnassisted && economy::is_food(r.good) && food_ways.count({r.to, r.from}))
                    consider(rule, *a, b, r.id);
                else if (condition == Cargo || (condition == SeaCargo && r.by_sea()) ||
                         (condition == SaltRoad && r.good == economy::kSalt && b->econ.salt_met < 0.95) ||
                         (condition == SupportTown && town(a) && b->way == Way::Farming && b->rank < a->rank &&
                          (r.good == economy::kTimber || r.good == economy::kFiber))) consider(rule, *a, b, r.id);
                else if ((condition == BridgeUse || condition == WatchBridge) && r.land > 0.0 &&
                         r.sent_last >= crossings::kBridgeTrafficRaft * 0.75) {
                    const CrossingServices unbuilt;
                    const int cell = bridge_cell(r, world, unbuilt, CrossingKind::Raft);
                    if (cell >= 0 && std::none_of(s.bridges.begin(), s.bridges.end(), [&](const auto &b) { return b.cell == cell; })) {
                        consider(rule, *a, b, -1, cell);
                        if (candidates[rule].offer.baseline == cell) candidates[rule].offer.cell = cell;
                    }
                } else if (condition == GrainUpriver && r.good == economy::kGrain && r.river > 0.0) {
                    const auto &receiver = world.drainage().receiver;
                    bool upstream = false;
                    for (size_t i = 1; i < r.path.size(); ++i)
                        if (r.modes[i - 1] == TravelMode::River && receiver[r.path[i]] == r.path[i - 1]) upstream = true;
                    if (upstream) consider(rule, *a, b, r.id);
                }
            }
            break;
        case WatchLesson:
            for (const auto &v : s.lives) {
                const auto *home = s.group(v.group);
                if (v.age(s.season) >= 50 && v.age(s.season) < 52 && fed(home) && Society::calling_practice(v.calling) >= 0) {
                    consider(rule, *home, nullptr, -1, v.cell);
                    if (candidates[rule].offer.baseline == v.cell) candidates[rule].offer.cell = v.cell;
                }
            }
            break;
        case WatchFair:
            for (const auto &c : s.contacts) {
                if (!c.current || c.war || c.war_ended_years < 0.0 || c.last_trade_years <= c.war_ended_years ||
                    s.season_start_years - c.last_trade_years > 5.0) continue;
                const auto *a = s.group(c.group_a), *b = s.group(c.group_b);
                if (fed(a) && fed(b)) consider(rule, *a, b);
            }
            break;
        case WatchFirstShip:
            for (const auto &link : s.links) {
                if (link.sea <= 0.0) continue;
                const auto *a = s.group(link.a), *b = s.group(link.b);
                if (!fed(a) || !fed(b)) continue;
                for (const auto *port : {a, b}) {
                    if (s.season_start_years - port->founded_years > 5.0) continue;
                    const bool arrived = std::any_of(s.routes.begin(), s.routes.end(), [&](const auto &r) {
                        return r.to == port->id && r.by_sea() && r.total > 0.0;
                    });
                    if (!arrived) consider(rule, *port, port == a ? b : a);
                }
            }
            break;
        case WatchLandmark:
            for (const auto &mark : s.projects) {
                if (!Society::landmark_kind(mark.kind) || mark.reading != 1) continue;
                for (const Group &g : s.groups) {
                    if (!town(&g) || !fed(&g) || g.cell == mark.a || world.distance_km(g.cell, mark.a) > 100.0 ||
                        std::find(g.extent.begin(), g.extent.end(), mark.a) != g.extent.end()) continue;
                    consider(rule, g, nullptr, -1, mark.a);
                    if (candidates[rule].offer.baseline == mark.a) candidates[rule].offer.cell = mark.a;
                }
            }
            break;
        case CopperFind:
            for (const auto &g : s.groups) {
                if (!fed(&g) || g.survival.mobile() || !world.land(g.cell).river) continue;
                const auto rock = world.outcrop(g.cell, g.season_river);
                if (rock.good == economy::kCopper && rock.cover <= 12.0 && !copper_at(s, g.people, g.cell))
                    consider(rule, g);
            }
            break;
        case Peace:
        case Grudge:
        case RoadAfterWar:
        case CommonMarket:
        case BorderBread:
            for (const auto &c : s.contacts) {
                if (!c.current || c.war) continue;
                const auto *a = s.group(c.group_a), *b = s.group(c.group_b);
                if (!fed(a) || !fed(b) || a->people != c.a || b->people != c.b) continue;
                if (contact_opportunity(definitions[rule].condition, c))
                    consider(rule, *a, b, -1, c.raids, c.a, c.b);
            }
            break;
        case PracticeMemory:
            for (const Group &g : s.groups) {
                if (!fed(&g)) continue;
                for (int p = 0; p < culture::kPractices; ++p)
                    if (g.culture.uses(p) && g.culture.from[p] >= 0 && g.culture.from[p] != g.people)
                        consider(rule, g, nullptr, -1, p);
            }
            break;
        case AgreedWeights:
        case PilgrimPath:
            for (const auto &p : s.projects) {
                const bool pilgrim = definitions[rule].condition == PilgrimPath;
                if (pilgrim ? p.kind != Society::Pilgrimage || p.reading < 1 || s.season - p.started > 76
                            : p.kind != Society::KeeperOfWeights || p.reading != 1 || s.season - p.started > 32) continue;
                const auto *a = s.group(p.site), *b = s.group(p.a);
                if (pilgrim ? fed(a) && fed(b) : reserve(a) && reserve(b))
                    consider(rule, *a, b, -1, pilgrim ? p.reading : 0);
            }
            break;
        case FestivalFood:
        case ThreeValleys:
            for (const Group &g : s.groups) {
                const bool valleys = definitions[rule].condition == ThreeValleys;
                if (fed(&g) && (valleys ? city(&g) : town(&g)) && suppliers(s, world, g.id, valleys) >= (valleys ? 3 : 2))
                    consider(rule, g);
            }
            break;
        default:
            for (const Group &g : s.groups) {
                Offer candidate;
                candidate.rule = rule;
                candidate.a = g.id;
                if (definitions[rule].condition == Voyage && !world.land(g.cell).coast) continue;
                if (eligible(s, candidate)) consider(rule, g);
            }
            break;
        }
    }
    // A one-band opening and a hard start can always aim to feed a hearth.
    // The fallback can return after a verdict if there is nothing else to offer.
    if (std::none_of(candidates.begin(), candidates.end(), [](const auto &c) { return c.offer.rule >= 0; })) {
        if (active.id >= 0) return;
        auto &fallback = candidates[0].offer;
        fallback.rule = 0;
        fallback.a = s.groups.front().id;
        fallback.cell = s.groups.front().cell;
    }
    std::sort(candidates.begin(), candidates.end(), [](const auto &a, const auto &b) {
        const bool starter_a = a.offer.rule == 0, starter_b = b.offer.rule == 0;
        if (starter_a != starter_b) return starter_a;
        if (a.score != b.score) return a.score > b.score;
        return a.offer.rule < b.offer.rule;
    });
    const double scale = std::min(8.0, cost_scale(s.population())) * s.mana_scale;
    std::array<bool, FamilyCount> families{};
    for (bool distinct : {true, false}) {
        for (auto &candidate : candidates) {
            Offer &o = candidate.offer;
            if (o.rule < 0 || o.id >= 0 || (distinct && families[definition(o).family])) continue;
            const auto *a = s.group(o.a), *b = s.group(o.b);
            o.id = next_id++;
            o.expires = refresh_at;
            o.mana = std::max(1.0, std::round(definition(o).mana * scale));
            o.acumen = definition(o).acumen;
            o.target = name(*a) + (b ? " and " + name(*b) : "");
            if (route_rule(definition(o).condition)) o.target += " · " + std::string(economy::good_name(route_for(s, o.route)->good));
            if (definition(o).condition == Learn || definition(o).condition == PracticeMemory)
                o.target += " · " + std::string(culture::practice_short(o.baseline));
            families[definition(o).family] = true;
            offers.push_back(o);
            if (offers.size() == max_offers) return;
        }
    }
}

bool Board::available(const Society &s, int32_t id) const {
    return active.id < 0 && std::any_of(offers.begin(), offers.end(), [&](const auto &o) {
        return o.id == id && permitted(o, s);
    });
}

void Board::accept(Society &s, SocietyWorld &world, int32_t id, double now) {
    if (!available(s, id)) return;
    const auto it = std::find_if(offers.begin(), offers.end(), [id](const auto &o) { return o.id == id; });
    active = *it;
    observed_cell = -1;
    if (definition(active).condition == PilgrimPath)
        active.baseline = pilgrimage(s, active.a, active.b)->reading;
    if (active.witness() && definition(active).condition != WatchBridge) active.baseline = 0;
    offers.erase(it);
    elapsed = hits = 0;
    RecordEntry e;
    e.kind = RecordKind::Milestone;
    e.years = now;
    e.open = true;
    e.title = std::string("Challenge taken: ") + active.terms().title;
    e.text = active.target + ". " + active.terms().condition +
             (active.witness() ? " within " + std::to_string(active.terms().seasons) + " seasons." :
              " for " + std::to_string(active.terms().goal) + " of the next " +
              std::to_string(active.terms().seasons) + " seasons, including the last.");
    e.has_place = true;
    e.place = world.grid().center(active.fixed_observation() ? active.cell : s.group(active.a)->cell);
    origin = s.add(e).id;
}

void Board::season(Society &s, SocietyWorld &world, double now) {
    if (active.id >= 0) {
        const Result result = judge(s, active, world);
        ++elapsed;
        if (result == Hit) ++hits;
        else if (definition(active).condition == Grudge || definition(active).condition == Voyage) hits = 0;
        const auto &terms = active.terms();
        if (result == Lost || elapsed == terms.seasons || (active.witness() && result == Hit) ||
            hits + terms.seasons - elapsed < terms.goal) {
            const auto *host = s.group(active.a);
            const bool anniversary = definition(active).condition != Centenary ||
                                     (host && now - host->founded_years >= 100.0);
            kept = (elapsed == terms.seasons || active.witness()) && result == Hit && hits >= terms.goal && anniversary;
            if (auto *entry = s.entry(origin)) {
                entry->open = false;
                entry->updated_years = now;
            }
            RecordEntry e;
            e.years = now;
            e.kind = kept ? RecordKind::Mana : RecordKind::Milestone;
            e.cause_record = origin;
            e.title = std::string(kept ? "Challenge kept: " : "Challenge ended: ") + terms.title;
            e.text = active.target + ". Terms: " + terms.condition + ". " +
                     (kept && active.witness() ? "You were watching when it happened. " :
                     counted(hits, "season") + " counted. ") +
                     (result == Lost ? "The original conditions ended." :
                      kept ? "The final season counted too." : "The terms of the challenge were missed.");
            if (auto *entry = s.entry(origin)) {
                e.has_place = true;
                e.place = entry->place;
            }
            if (kept) {
                s.mana += active.mana;
                s.acumen = std::min(100000000, s.acumen + active.acumen);
                // The board pays for the agreed outcome. It does not establish
                // which intervention, if any, brought that outcome about.
                e.text += " Challenge reward: " + detail::mana_text(active.mana) + " mana";
                if (active.acumen) e.text += " and " + std::to_string(active.acumen) + " Acumen";
                e.text += ".";
            }
            s.add(e);
            last = active;
            active = {};
            observed_cell = -1;
            origin = -1;
        }
    }
    refresh(s, world);
}

bool Board::watches_first_ship(int32_t group) const {
    return active.id >= 0 && definition(active).condition == WatchFirstShip && active.a == group;
}

void Board::witness_event(WitnessEvent event, int32_t group, int cell, SocietyWorld &world, int32_t source, bool first) {
    if (active.id < 0 || !active.witness() || active.a != group || observed_cell < 0) return;
    if ((event == Arrival || event == Fair) && active.b != source) return;
    const auto expected = static_cast<Condition>(WatchHearth + static_cast<int>(event));
    if ((definition(active).condition == expected || (event == Arrival && first && watches_first_ship(group))) &&
        world.distance_km(cell, observed_cell) <= 150.0)
        active.baseline = 1;
}

void Board::note_new_home(int32_t parent, int32_t home) {
    if (active.id >= 0 && definition(active).condition == NewHearth && active.a == parent && active.b < 0)
        active.b = home;
}

void Board::note_spending() {
    if (active.id >= 0 && (definition(active).condition == FedUnassisted || definition(active).condition == TradeUnassisted))
        active.baseline = 1;
}

void Board::note_landfall(int32_t parent, int32_t home, bool first) {
    if (active.id >= 0 && definition(active).condition == Voyage && active.a == parent && active.b < 0 && first)
        active.b = home;
}

void Offer::save(ByteWriter &w) const {
    w.put(id);
    if (id < 0) return;
    w.put(rule); w.put(a); w.put(b); w.put(route); w.put(cell); w.put(baseline);
    w.put(people_a); w.put(people_b); w.put(expires); w.put(mana); w.put(acumen); w.put_string(target);
}

bool Offer::load(ByteReader &r, const Society &s, int cells) {
    if (!r.get(id)) return false;
    if (id == -1) return true;
    if (id < 0 || !r.get(rule) || rule < 0 || rule >= static_cast<int>(std::size(definitions)) ||
        !r.get(a) || a < 0 || a >= s.next_group || !r.get(b) || b < -1 || b >= s.next_group ||
        !r.get(route) || !r.get(cell) || !r.get(baseline) || baseline < 0 ||
        !r.get(people_a) || !r.get(people_b) || !r.get(expires) || expires <= 0 || !detail::get_finite(r, mana) || mana < 1.0 || mana > 1000.0 ||
        !r.get(acumen) || acumen != definition(*this).acumen || !r.get_string(target, 8192)) return false;
    const auto condition = definition(*this).condition;
    if (contact_rule(condition)) return b >= 0 && route == -1 && people_a >= 0 && people_a < people_b && people_b < s.next_people && cell >= 0 && cell < cells;
    if (cell < 0 || cell >= cells) return false;
    if (route_rule(condition) || condition == CitySupply) return b >= 0 && route >= 0 && route < s.next_route;
    if (condition == Voyage || condition == NewHearth) return route == -1;
    if (condition == PilgrimPath) return b >= 0 && route == -1 && baseline >= 1 && baseline <= 25;
    if (condition == TwoPantries || condition == BothBanks || condition == AgreedWeights || condition == DiverseCrops || condition == BridgeUse || condition == WatchArrival || condition == WatchFair || condition == WatchFirstShip ||
        condition == WatchBridge) return b >= 0 && route == -1;
    if (condition == Learn) return b >= 0 && route == -1 && culture::teachable(baseline);
    if (condition == PracticeMemory) return b == -1 && route == -1 && culture::teachable(baseline);
    if ((condition == FedUnassisted || condition == TradeUnassisted) && baseline > 1) return false;
    return b == -1 && route == -1;
}

void Board::save(ByteWriter &w) const {
    w.put(next_id); w.put(refresh_at); w.put(origin); w.put(hits); w.put(elapsed); w.put<uint8_t>(kept);
    w.put<uint32_t>(static_cast<uint32_t>(offers.size()));
    for (const auto &o : offers) o.save(w);
    active.save(w);
    last.save(w);
}

bool Board::load(ByteReader &r, const Society &s, int cells) {
    uint32_t size = 0;
    if (!r.get(next_id) || next_id < 0 || !r.get(refresh_at) || refresh_at < 0 ||
        !r.get(origin) || origin < -1 || (origin >= 0 && (origin >= s.next_record)) ||
        !r.get(hits) || hits < 0 || !r.get(elapsed) || elapsed < hits || !detail::get_bool(r, kept) ||
        !r.get(size) || size > max_offers) return false;
    offers.resize(size);
    int previous = -1;
    for (auto &o : offers) {
        if (!o.load(r, s, cells) || o.id <= previous || o.id >= next_id || o.expires != refresh_at ||
            o.expires <= s.season || o.expires - s.season > offer_seasons) return false;
        previous = o.id;
    }
    if (!active.load(r, s, cells) || !last.load(r, s, cells) || active.id >= next_id || last.id >= next_id) return false;
    if (active.id < 0) return origin == -1;
    return origin >= 0 && elapsed < active.terms().seasons && active.id != last.id &&
           std::none_of(offers.begin(), offers.end(), [&](const auto &o) { return o.id == active.id || o.id == last.id; });
}

}  // namespace societas::challenges
