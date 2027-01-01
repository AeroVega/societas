#include "society_internal.h"
#include "societas/sim/coast.h"
#include "societas/sim/dawn.h"
#include "societas/sim/living.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <optional>
#include <unordered_map>

// The Dawn of Peoples: sim/dawn.h says what the three switches do, docs/sprints/dawn-of-peoples.md why.
namespace societas {

namespace dawn {

const char *what_name(What w) {
    static const char *const names[kWhats] = {"founded", "moved", "gave_up", "scouts_out", "scouts_home", "scouts_lost", "rejoined",
                                              "ended", "helped", "village", "unsettled", "gardens", "farming", "gardens_left"};
    return names[static_cast<size_t>(w)];
}
const char *rules_name(const Rules &r) {
    return r.ecology ? "refined" : r.branch && r.gradual ? "all" : r.branch ? "ground+branch" : r.gradual ? "ground+gradual" : r.ground ? "ground" : "none";
}

const char *reason_name(Reason r) {
    static const char *const names[kReasons] = {"pressure", "autonomy", "opportunity", "resilience", "exploration"};
    return names[static_cast<size_t>(r)];
}
const char *stay_name(Stay s) {
    static const char *const names[kStays] = {"few", "lately", "hungry", "nowhere", "content"};
    return names[static_cast<size_t>(s)];
}

void narrow(LandYield &y, const Group &g, const Reach &r) {
    if (!g.life.on) return;
    y.forage_water = r.water;
    y.forage = r.wild + r.water + detail::garden_food(y, g);  // (their beds stand beside the houses)
    y.herd = r.herd;
}

// --- Saves: a world of this kind only ------------------------------------------------------------------

namespace {

constexpr uint32_t kSection = 1;  // raise with any change to what follows

bool in(double v, double lo, double hi) { return std::isfinite(v) && v >= lo && v <= hi; }

template <class A> void put_all(ByteWriter &w, const A &a) {
    for (const auto &v : a) w.put(v);
}
template <class A> bool get_all(ByteReader &r, A &a) {
    for (auto &v : a)
        if (!r.get(v) || !std::isfinite(static_cast<double>(v))) return false;
    return true;
}

void put(ByteWriter &w, const Event &e) {
    w.put(e.years);
    w.put(static_cast<uint8_t>(e.what));
    w.put(e.reason);
    w.put<uint8_t>(e.sea);
    w.put(e.group); w.put(e.other); w.put(e.from); w.put(e.to);
    w.put(e.people); w.put(e.food);
    put_all(w, e.reasons);
    put_all(w, e.costs);
    w.put(e.here); w.put(e.there);
}

bool get(ByteReader &r, Event &e, int cells) {
    uint8_t what = 0, sea = 0;
    if (!r.get(e.years) || !r.get(what) || what >= kWhats || !r.get(e.reason) || e.reason >= kReasons || !r.get(sea) || sea > 1 ||
        !r.get(e.group) || !r.get(e.other) || !r.get(e.from) || !r.get(e.to) || !r.get(e.people) || !r.get(e.food) ||
        !get_all(r, e.reasons) || !get_all(r, e.costs) || !r.get(e.here) || !r.get(e.there))
        return false;
    e.what = static_cast<What>(what);
    e.sea = sea != 0;
    return std::isfinite(e.years) && std::isfinite(e.people) && std::isfinite(e.food) && std::isfinite(e.here) &&
           std::isfinite(e.there) && e.from >= -1 && e.from < cells && e.to >= -1 && e.to < cells;
}

}  // namespace

void Life::save(ByteWriter &w) const {
    put_all(w, work.cell);
    put_all(w, work.camps);
    put_all(w, work.home);
    w.put(work.lost);
    for (const Reach *r : {&year, &season}) { w.put(r->wild); w.put(r->water); w.put(r->herd); }
    for (const double v : {stay, tension, bent, lean, learnt, skill, fed, scouted, parted}) w.put(v);
    w.put(hungry);
    w.put(party.to); w.put(party.people); w.put(party.food); w.put(party.days); w.put(party.back);
    w.put<uint32_t>(static_cast<uint32_t>(known.size()));
    for (const Place &p : known) {
        w.put(p.cell); w.put(p.years); w.put(p.sure); w.put(p.says); w.put(p.days); w.put<uint8_t>(p.sea);
    }
}

bool Life::load(ByteReader &r, int cells) {
    if (!get_all(r, work.cell) || !get_all(r, work.camps) || !get_all(r, work.home) || !r.get(work.lost) || !in(work.lost, 0.0, 1.0)) return false;
    for (int i = 0; i < kCells; ++i)
        if (work.cell[i] < -1 || work.cell[i] >= cells || work.camps[i] < 0.0f || work.home[i] < 0.0f || work.home[i] > 1.0f) return false;
    for (Reach *q : {&year, &season})
        if (!r.get(q->wild) || !r.get(q->water) || !r.get(q->herd) || !in(q->wild, 0.0, 1e9) || !in(q->water, 0.0, 1e9) || !in(q->herd, 0.0, 1e9))
            return false;
    for (double *v : {&stay, &tension, &bent, &lean, &learnt, &skill, &fed, &scouted, &parted})
        if (!r.get(*v) || !std::isfinite(*v)) return false;
    if (!in(stay, 0, 1) || !in(tension, 0, 1) || !in(bent, 0, 1) || !in(learnt, 0, 1) || !in(skill, 0, 1) || lean < 0.0) return false;
    if (!r.get(hungry) || hungry < 0 || hungry > 8 || !r.get(party.to) || party.to < -1 || party.to >= cells || !r.get(party.people) ||
        !r.get(party.food) || !r.get(party.days) || !r.get(party.back) || !in(party.people, 0, 1e6) || !in(party.food, 0, 1e6) ||
        !in(party.days, 0, 1e4) || !std::isfinite(party.back))
        return false;
    uint32_t n = 0;
    if (!r.get(n) || n > kKnown) return false;
    known.resize(n);
    for (Place &p : known) {
        uint8_t sea = 0;
        if (!r.get(p.cell) || p.cell < 0 || p.cell >= cells || !r.get(p.years) || !r.get(p.sure) || !r.get(p.says) || !r.get(p.days) ||
            !r.get(sea) || sea > 1 || !std::isfinite(p.years) || !in(p.sure, 0, 1) || !in(p.says, 0, 10) || !in(p.days, 0, 1e4))
            return false;
        p.sea = sea != 0;
    }
    return true;
}

void State::save(ByteWriter &w) const {
    w.put(kSection);
    w.put<uint8_t>((rules.ground ? 1 : 0) | (rules.branch ? 2 : 0) | (rules.gradual ? 4 : 0) | (rules.ecology ? 8 : 0));
    w.put<uint32_t>(static_cast<uint32_t>(events.size()));
    for (const Event &e : events) put(w, e);
    w.put(unkept);
    put_all(w, counts.events); put_all(w, counts.people); put_all(w, counts.founded); put_all(w, counts.weight);
    put_all(w, counts.stayed); put_all(w, counts.lived); put_all(w, counts.hands);
    for (const double v : {counts.built, counts.cleared, counts.born, counts.died, counts.dead, counts.fare, counts.left, counts.helped, counts.by_sea}) w.put(v);
    w.put<uint32_t>(static_cast<uint32_t>(used.size()));
    for (const int32_t c : used) {
        w.put(c);
        w.put(drawn[static_cast<size_t>(c)]);
    }
}

bool State::load(ByteReader &r, int cells) {
    uint32_t section = 0, n = 0;
    uint8_t bits = 0;
    if (!r.get(section) || section != kSection || !r.get(bits) || bits > 15) return false;
    rules = {(bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0, (bits & 8) != 0};
    if (!rules.any() || !rules.valid()) return false;
    if (!r.get(n) || n > kMostEvents) return false;
    events.resize(n);
    for (Event &e : events)
        if (!get(r, e, cells)) return false;
    if (!r.get(unkept) || !in(unkept, 0, 1e12) || !get_all(r, counts.events) || !get_all(r, counts.people) || !get_all(r, counts.founded) ||
        !get_all(r, counts.weight) || !get_all(r, counts.stayed) || !get_all(r, counts.lived) || !get_all(r, counts.hands))
        return false;
    for (double *v : {&counts.built, &counts.cleared, &counts.born, &counts.died, &counts.dead, &counts.fare, &counts.left, &counts.helped, &counts.by_sea})
        if (!r.get(*v) || !std::isfinite(*v)) return false;
    if (!r.get(n) || n > static_cast<uint32_t>(cells)) return false;
    drawn.assign(static_cast<size_t>(cells), 0.0f);
    camps.assign(static_cast<size_t>(cells), 0.0f);
    worked.clear();
    used.resize(n);
    for (int32_t &c : used) {
        float v = 0.0f;
        if (!r.get(c) || c < 0 || c >= cells || !r.get(v) || !(v > 0.0f && v <= 1.0f) || drawn[static_cast<size_t>(c)] > 0.0f) return false;
        drawn[static_cast<size_t>(c)] = v;
    }
    return true;
}

}  // namespace dawn

void Society::save_dawn(ByteWriter &w) const {
    dawn.save(w);
    for (const Group &g : groups) {
        w.put(g.id);
        g.life.save(w);
        w.put(static_cast<int32_t>(g.plots.alternative));
        for (const double v : {g.plots.share, g.plots.skill, g.plots.gathered, g.plots.last_food}) w.put(v);
    }
}

bool Society::load_dawn(ByteReader &r, int cells) {
    if (!dawn.load(r, cells)) return false;
    for (Group &g : groups) {
        int32_t id = 0, way = 0;
        if (!r.get(id) || id != g.id || !g.life.load(r, cells) || !r.get(way) || way < 0 || way > kLastWay) return false;
        g.life.on = true;
        g.life.rules = dawn.rules;
        g.plots.alternative = static_cast<Way>(way);
        for (double *v : {&g.plots.share, &g.plots.skill, &g.plots.gathered, &g.plots.last_food})
            if (!r.get(*v) || !std::isfinite(*v) || *v < 0.0) return false;
        if (g.plots.share > 1.0 || g.plots.skill > 1.0) return false;
        for (int i = 0; i < dawn::kCells; ++i)
            if (const int32_t c = g.life.work.cell[i]; c >= 0) {
                if (dawn.camps[static_cast<size_t>(c)] == 0.0f && g.life.work.camps[i] > 0.0f) dawn.worked.push_back(c);
                dawn.camps[static_cast<size_t>(c)] += g.life.work.camps[i];
            }
    }
    return true;
}

namespace detail {

using namespace dawn;

namespace {

double fare(double days) { return kFare * days / 365.0; }

void write_record(Ctx &x, const Group &g, RecordKind kind, std::string title, std::string text, std::string cause, std::string next, int cell);

// --- The ground --------------------------------------------------------------------------------------

// One cell as a community could work it: what it grows in a year for them, who else is there, how rested it is.
struct Ground {
    int32_t cell = -1;
    double wild = 0.0, water = 0.0, herd = 0.0, others = 0.0, rested = 1.0, area = 1.0;
};
struct Country {
    std::array<Ground, kCells> at;
    int n = 0;
    double herd_worth = 0.0;  // the food their animals make of a unit of pasture, where only so many can be minded; else 0
};

// Pasture beyond the animals their hands can mind feeds nobody. (`hands` is people::kHerdLabour for each of them.)
double minded(const Country &k, double herd, double hands) { return k.herd_worth > 0.0 ? std::min(herd, hands / k.herd_worth) : herd; }

double cover(double camps, double reach_km2, double area) { return 1.0 - std::exp(-camps * reach_km2 / area); }

// How far the animals they keep have filled the pasture they could: a herd starts small.
double herd_grown(const Society &s, const Group &g) {
    if (!g.life.rules.ecology || !s.wildlife.born) return 1.0;
    double most = 0.35;  // (what the engine counts for animals just come to them, before the year's end counts theirs)
    if (const wildlife::Folk *f = s.wildlife.of(g.id)) {
        double theirs = 0.0;
        for (const wildlife::Keep &k : f->keeps)
            if (wildlife::species(k.species).living_kind >= 0 && k.bond >= 1.0f) theirs = std::max(theirs, static_cast<double>(k.stock));
        if (theirs > 0.0) most = theirs;
    }
    return std::min(1.0, most);
}

// What a river's size makes of its fish. Seas and lakes are as the engine has them.
double river_fish(const LandYield &y) {
    if (!y.river || y.coast || y.lake_shore) return 1.0;
    return std::min(kRiverFishMost, std::pow(y.flow_km3 / kRiverFishKm3, kRiverFishPower));
}

Country country_of(Ctx &x, const Group &g, int cell) {
    Country out;
    SocietyWorld &world = x.world;
    const HexGrid &grid = world.grid();
    const State &st = x.s.dawn;
    const double herd = g.way == Way::Herding || (g.plots.share > 0.0 && g.plots.alternative == Way::Herding) ? herd_grown(x.s, g) : 0.0;
    const auto add = [&](int c) {
        const LandYield &land = world.land(c);
        if (!land.land || !(land.area_km2 > 0.0)) return;
        Ground &k = out.at[static_cast<size_t>(out.n)];
        const LandYield y = worked_land(land, g);
        k.cell = c;
        k.area = land.area_km2;
        k.water = y.forage_water;
        k.wild = std::max(0.0, y.forage - y.forage_water - garden_food(land, g));
        if (g.life.rules.ecology) k.water *= river_fish(land);
        k.herd = y.herd * herd;
        double own = 0.0;
        for (int i = 0; i < kCells; ++i)
            if (g.life.work.cell[i] == c) own = g.life.work.camps[i];
        k.others = std::max(0.0, static_cast<double>(st.camps[static_cast<size_t>(c)]) - own);
        if (k.others < 1e-4) k.others = 0.0;  // (sums of floats, taken apart again)
        k.rested = 1.0 - st.drawn[static_cast<size_t>(c)];
        ++out.n;
    };
    add(cell);
    if (out.n == 0) return out;
    if (g.life.rules.ecology && out.at[0].herd > 0.0) out.herd_worth = living::herd_factor(world, g, cell) * g.animals.pasture;
    for (int e = grid.neighbor_begin(cell); e < grid.neighbor_end(cell) && out.n < kCells; ++e) add(grid.neighbor(e));
    return out;
}

// How hard they work the wild ground: farmers only alongside their fields.
double wild_effort(const Group &g) {
    return g.plots.share > 0.0 ? 1.0 - (1.0 - kFarmersGather) * g.plots.share : g.way == Way::Farming ? kFarmersGather : 1.0;
}

Reach reach_of(const Country &k, const Work &w, bool standing, bool lived_in, double hands) {
    Reach r;
    for (int i = 0; i < k.n; ++i) {
        const Ground &a = k.at[static_cast<size_t>(i)];
        const double mine = w.camps[static_cast<size_t>(i)];
        if (mine <= 0.0) continue;
        const double all = mine + a.others, part = mine / all * w.home[static_cast<size_t>(i)];
        // Ground lived on all year gives each season only that season's growth.
        const double rest = standing && !(lived_in && i == 0) ? kStanding * a.rested : 0.0;
        r.wild += a.wild * cover(all, kWildKm2, a.area) * part * (1.0 + rest);
        r.water += a.water * cover(all, kWaterKm2, a.area) * part;
        r.herd += a.herd * cover(all, kHerdKm2, a.area) * part;
    }
    r.herd = minded(k, r.herd, hands);
    return r;
}

// Where `n` of them would work, living at the middle of this country: one camp more at a time, wherever it brings
// most, until another brings less than it costs. `hands`: the food a year they could bring in if they never walked.
Work share_out(const Country &k, const Group &g, double n, bool settled, bool lived_in, double hands) {
    Work w;
    if (k.n == 0) return w;
    const double effort = wild_effort(g), herd_factor = g.animals.pasture;
    std::array<double, kCells> camps{}, kept{};
    camps[0] = settled ? std::max(1.0, n / kHamlet) : 1.0;
    kept[0] = camps[0];
    const auto gives = [&](int i, double mine, double keeps) {
        const Ground &a = k.at[static_cast<size_t>(i)];
        const double all = mine * effort + a.others, part = keeps * effort / all;
        const double rest = lived_in && i == 0 ? 0.0 : kStanding * a.rested;
        return part * (a.wild * g.animals.game * cover(all, kWildKm2, a.area) * (1.0 + rest) +
                       a.water * g.animals.fishery * cover(all, kWaterKm2, a.area) + a.herd * herd_factor * cover(all, kHerdKm2, a.area));
    };
    const auto grazed = [&](int i, double mine, double keeps) {  // the herds' part of it
        const Ground &a = k.at[static_cast<size_t>(i)];
        const double all = mine * effort + a.others;
        return k.herd_worth > 0.0 ? keeps * effort / all * a.herd * cover(all, kHerdKm2, a.area) : 0.0;
    };
    const auto unminded = [&](double herd, double can) { return (herd - minded(k, herd, can)) * herd_factor; };
    std::array<double, kCells> now{}, graze{};
    now[0] = gives(0, camps[0], kept[0]);
    graze[0] = grazed(0, camps[0], kept[0]);
    double total = now[0], lost = 0.0, herd = graze[0];
    double food = gathered(total - unminded(herd, hands), hands);
    const int most = settled ? std::min(kMostParties, static_cast<int>(n / kPartyPeople)) : kMostMoves;
    const double carry = settled ? kPartyCarry : 1.0;
    for (int m = 0; m < most; ++m) {
        int best = -1;
        double best_food = food * kWorthwhile, best_gives = 0.0, best_lost = 0.0;
        for (int i = 0; i < k.n; ++i) {
            const size_t j = static_cast<size_t>(i);
            const double got = gives(i, camps[j] + 1.0, kept[j] + carry);
            const double gone = lost + (settled ? kPartyHands * (i == 0 ? 1.0 : 1.5) / n
                                                : (kMoveDays + (i == 0 ? 0.0 : kFarDays)) / kDaysInSeason);
            const double can = hands * (1.0 - gone);
            const double f = gathered(total - now[j] + got - unminded(herd - graze[j] + grazed(i, camps[j] + 1.0, kept[j] + carry), can), can);
            if (f > best_food) {
                best = i;
                best_food = f;
                best_gives = got;
                best_lost = gone;
            }
        }
        if (best < 0) break;
        const size_t j = static_cast<size_t>(best);
        camps[j] += 1.0;
        kept[j] += carry;
        total += best_gives - now[j];
        now[j] = best_gives;
        herd -= graze[j];
        herd += graze[j] = grazed(best, camps[j], kept[j]);
        lost = best_lost;
        food = best_food;
    }
    for (int i = 0; i < k.n; ++i) {
        const size_t j = static_cast<size_t>(i);
        w.cell[j] = k.at[j].cell;
        w.camps[j] = static_cast<float>(camps[j] * effort);
        w.home[j] = camps[j] > 0.0 ? static_cast<float>(kept[j] / camps[j]) : 0.0f;
    }
    w.lost = static_cast<float>(std::min(lost, 0.6));
    return w;
}

bool lives_all_year(const Group &g) {
    return g.survival.home == Home::Village || (g.life.rules.gradual && g.survival.home == Home::Camp && g.life.stay >= 0.5);
}
bool long_here(const Ctx &x, const Group &g) { return lives_all_year(g) && x.now - g.founded_years > 1.0; }

double year_hands(const Group &g, double n) {
    const Way way = g.plots.share > 0.0 ? g.plots.alternative : g.way == Way::Farming ? Way::Foraging : g.way;
    return way_labour(way) * n * hands_free(g) * (1.0 - g.plots.share);
}

void count_camps(State &st, const Work &w, double sign) {
    for (int i = 0; i < kCells; ++i) {
        const int32_t c = w.cell[static_cast<size_t>(i)];
        if (c < 0 || w.camps[static_cast<size_t>(i)] <= 0.0f) continue;
        float &all = st.camps[static_cast<size_t>(c)];
        if (sign > 0.0 && all == 0.0f) st.worked.push_back(c);
        all = std::max(0.0f, all + static_cast<float>(sign) * w.camps[static_cast<size_t>(i)]);
    }
}

// What a year at `cell` gives `n` of them, in food against need: 1 is just enough all year, and seasons their stores
// could not bridge count twice.
struct Year {
    double fed = 0.0;
    double got = 0.0;  // food a head
};
constexpr double kSeasonOf[people::kSeasons] = {0.25, 0.25, 0.25, 0.25};

Year year_with(Ctx &x, const Group &g, int cell, double n, bool settled, double share, bool farmers) {
    SocietyWorld &world = x.world;
    const LandYield &land = world.land(cell);
    Year out;
    if (!land.settle || n <= 0.0) return out;
    const bool here = cell == g.cell;
    const Country k = country_of(x, g, cell);
    if (k.n == 0) return out;
    const double free = hands_free(g);
    double grain = 0.0, fields = 0.0;
    if (share > 0.0 || farmers) {
        fields = (land.fields * living::field_factor(world, g, cell) + land.floodplain * living::flood_factor(world, g, cell)) *
                              g.animals.fields;
        const double work = people::kFarmLabour * culture_labour(g) * n * free;
        if (!farmers) grain = (g.plots.share > 0.0 ? g.plots.efficiency() : 0.8) * std::min(fields, share * work);
    }
    const double hands = way_labour(g.way == Way::Farming ? Way::Foraging : g.way) * n * free * (1.0 - share);
    const Work w = share_out(k, g, n, settled, settled && here && long_here(x, g), hands);
    if (farmers) {  // they gather beside the fields: the engine's own yearly account
        const Reach r = reach_of(k, w, false, true, hands);
        const double land_gives = fields + kFarmersGather * (r.wild * g.animals.game + r.water * g.animals.fishery);
        out.got = std::min(people::kFarmLabour * culture_labour(g) * n * free, land_gives) / n;
        out.fed = std::min(1.6, land_gives / n);  // their labour always feeds them; land is what they can be short of
        return out;
    }
    LandYield y = worked_land(land, g);
    narrow(y, g, reach_of(k, w, true, settled && here && long_here(x, g), hands));
    const double left = std::max(0.05, hands_left(g));
    const double room = settled ? 0.9 : 0.3;
    const SeasonWeather normal;
    const double herd = living::herd_factor(world, g, cell);
    double stores = std::min(room, g.stores / std::max(g.population, 1.0)), needs = 0.0, got = 0.0, short_of = 0.0;
    // The second year repeats the same weather and work. Only the stores carry over.
    std::array<double, people::kSeasons> season_need, season_food;
    for (int i = 0; i < people::kSeasons; ++i) {
        const int sy = (people::kHarvestSeason + 1 + i) % people::kSeasons;
        season_need[i] = kSeasonOf[sy] * survival_need(g, y, normal, sy);
        double food = gathered(survival_catch(g, y, normal, sy, nullptr, herd),
                               survival_hands(g, y, normal, sy) / left * (1.0 - share) * (1.0 - w.lost) * n / std::max(g.population, 1.0)) / n;
        if (sy == people::kHarvestSeason) food += grain / n;
        season_food[i] = food;
    }
    const double capacity = share > 0.3 ? 1.5 : room;
    for (int year = 0; year < 2; ++year) {
        for (int i = 0; i < people::kSeasons; ++i) {
            stores += season_food[i] - season_need[i];
            if (year == 1) {
                needs += season_need[i];
                got += season_food[i];
                short_of += std::max(0.0, -stores);
            }
            stores = std::clamp(stores, 0.0, capacity);
        }
    }
    out.got = got;
    out.fed = (got - 2.0 * short_of) / needs;
    return out;
}

Year year_at(Ctx &x, const Group &g, int cell, double n, bool settled) {
    return year_with(x, g, cell, n, settled, g.plots.share, g.way == Way::Farming && g.plots.share == 0.0);
}

// --- Herds ------------------------------------------------------------------------------------------------

Way gathering_way(const Group &g) { return g.plots.share > 0.0 ? g.plots.alternative : g.way; }

// The same people, living from their herds instead of from the wild, or the other way about.
Group other_way(const Group &g, Way way) {
    Group o = g;
    (o.plots.share > 0.0 ? o.plots.alternative : o.way) = way;
    return o;
}

// Whether they have animals that would live on a cell's grass. Full farmers keep theirs beside the fields.
bool could_herd(Ctx &x, const Group &g, int cell) {
    return g.life.rules.ecology && (g.tamed & living::kAnimals) && gathering_way(g) != Way::Farming && x.world.land(cell).herd > 0.0 &&
           living::herd_factor(x.world, g, cell) > 0.0;
}

// The better of a year with herds and a year without, for people who could have either.
Year best_year(Ctx &x, const Group &g, int cell, double n, bool settled) {
    const Year as_now = year_at(x, g, cell, n, settled);
    if (!g.life.rules.ecology || !(g.tamed & living::kAnimals) || gathering_way(g) == Way::Farming) return as_now;
    const bool herds = gathering_way(g) == Way::Herding;
    if (!herds && !could_herd(x, g, cell)) return as_now;
    const Year other = year_at(x, other_way(g, herds ? Way::Foraging : Way::Herding), cell, n, settled);
    return other.fed > as_now.fed ? other : as_now;
}

// Once a year, and wherever they come to live: do herds or gathering feed them better here?
void weigh_herds(Ctx &x, Group &g, bool arriving) {
    if (!g.life.rules.ecology || gathering_way(g) == Way::Farming || !(g.tamed & living::kAnimals)) return;
    Way &way = g.plots.share > 0.0 ? g.plots.alternative : g.way;
    const Way was = way;
    bool herds = false;
    if (could_herd(x, g, g.cell)) {
        const bool settled = lives_all_year(g);
        const double with = year_at(x, other_way(g, Way::Herding), g.cell, g.population, settled).fed;
        const double without = year_at(x, other_way(g, Way::Foraging), g.cell, g.population, settled).fed;
        herds = with > (was == Way::Herding ? kHerdsKeep : kHerdsPay) * without;
    }
    if (herds == (was == Way::Herding)) return;
    if (herds && !arriving) {
        if (g.stores < (0.11 + kFirstHerd) * g.population) return;
        econ_take(g, kFirstHerd * g.population, false);
        x.s.dawn.counts.cleared += kFirstHerd * g.population;
    }
    way = herds ? Way::Herding : Way::Foraging;
    if (herds) g.herd = static_cast<int8_t>(living::herd_of(x.world, g));
    if (arriving) return;
    const std::string animals = g.herd >= 0 ? living::kind(g.herd).name : "animals";
    if (herds)
        write_record(x, g, RecordKind::Survival, "Herds at " + town(g), "The people at " + town_in(g) + " now live from the " + animals + " they keep on the grass.",
                     "By their own reckoning a year with the herds feeds them better here than a year of gathering.",
                     "They can take the animals with them, or keep them round a village.", g.cell);
    else
        write_record(x, g, RecordKind::Survival, "Fewer animals at " + town(g), "The people at " + town_in(g) + " go back to living from the wild.",
                     "The grass here no longer feeds their herds as well as the country feeds them.", "They still know how to keep them.", g.cell);
}

void work_ground(Ctx &x, Group &g) {
    g.life.work = share_out(country_of(x, g, g.cell), g, g.population, lives_all_year(g), long_here(x, g), year_hands(g, g.population));
}

void read_ground(Ctx &x, Group &g) {
    const Country k = country_of(x, g, g.cell);
    const bool lived_in = long_here(x, g);
    const double hands = year_hands(g, g.population);
    g.life.year = reach_of(k, g.life.work, false, lived_in, hands);
    g.life.season = reach_of(k, g.life.work, true, lived_in, hands);
}

// --- The history they leave ------------------------------------------------------------------------------

void write_event(Ctx &x, const Event &e) {
    State &st = x.s.dawn;
    st.counts.events[static_cast<size_t>(e.what)] += 1.0;
    st.counts.people[static_cast<size_t>(e.what)] += e.people;
    // Parties are many: they get a quarter of the room, so that they cannot crowd out who founded what.
    const bool party = e.what == What::ScoutsOut || e.what == What::ScoutsHome || e.what == What::ScoutsLost;
    if (st.events.size() < (party ? kMostEvents / 4 : kMostEvents)) st.events.push_back(e);
    else st.unkept += 1.0;
}

Event event_of(const Ctx &x, What what, const Group &g, double people) {
    Event e;
    e.years = static_cast<float>(x.now);
    e.what = what;
    e.group = g.id;
    e.from = g.cell;
    e.people = static_cast<float>(people);
    return e;
}

void write_record(Ctx &x, const Group &g, RecordKind kind, std::string title, std::string text, std::string cause, std::string next, int cell) {
    RecordEntry e;
    e.years = x.now;
    e.kind = kind;
    e.title = std::move(title);
    e.text = std::move(text);
    e.cause = std::move(cause);
    e.next = std::move(next);
    e.people = g.people;
    e.has_place = true;
    e.place = x.world.grid().center(cell);
    x.s.add(e);
}

// Why they went, as the reckoning had it.
std::string why(const Event &e) {
    static const char *const words[kReasons] = {
        "The ground at home no longer fed them all well.",
        "They had grown to more than could live and decide together.",
        "The new ground offered more than what was left to them at home.",
        "They had been through bad years, and did not want everyone to depend on one place.",
        "They could spare the hands and the food, and wanted to live beyond the land they knew."};
    int first = 0, second = -1;
    for (int i = 1; i < kReasons; ++i)
        if (e.reasons[static_cast<size_t>(i)] > e.reasons[static_cast<size_t>(first)]) first = i;
    for (int i = 0; i < kReasons; ++i)
        if (i != first && e.reasons[static_cast<size_t>(i)] >= 0.1f && (second < 0 || e.reasons[static_cast<size_t>(i)] > e.reasons[static_cast<size_t>(second)])) second = i;
    return std::string(words[first]) + (second >= 0 ? std::string(" ") + words[second] : std::string());
}

// --- Knowing the country ---------------------------------------------------------------------------------

struct Shore {
    int32_t cell = -1;
    double days = 0.0;
};

// Shores across water no wider than `km`, from a coast: a raft in sight of the far side.
std::vector<Shore> far_shores(SocietyWorld &world, int cell, double km) {
    std::vector<Shore> out;
    const HexGrid &grid = world.grid();
    const int wide = std::max(1, static_cast<int>(km / cell_spacing_km(grid, world.radius_km()) + 0.5));
    const int32_t home = world.landmass(cell);
    std::vector<int32_t> edge{cell}, next, seen{cell};
    for (int step = 1; step <= wide + 1 && !edge.empty(); ++step) {
        next.clear();
        for (const int32_t c : edge)
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                const int32_t nb = grid.neighbor(e);
                if (std::find(seen.begin(), seen.end(), nb) != seen.end()) continue;
                seen.push_back(nb);
                const LandYield &y = world.land(nb);
                if (y.land) {
                    if (step > 1 && y.settle && world.landmass(nb) != home) out.push_back({nb, kStraitDays * (step - 1) + 1.0});
                } else if (step <= wide) {
                    next.push_back(nb);
                }
            }
        edge.swap(next);
    }
    return out;
}

double crosses_km(const Group &g) {
    // By how much of their living has come from the water, for how long: read from what they reach, and their craft.
    const double all = g.life.year.wild + g.life.year.water;
    const bool water_people = all > 0.0 && g.life.year.water > 0.5 * all && g.life.stay >= 0.5;
    return water_people || g.culture.uses(culture::kWeirs) || g.culture.uses(culture::kOutrigger) ? kWaterPeopleKm : kStraitKm;
}

void learn_place(Life &l, Place p) {
    for (Place &q : l.known)
        if (q.cell == p.cell) {
            if (p.years >= q.years) q = p;
            return;
        }
    if (l.known.size() < static_cast<size_t>(kKnown)) {
        l.known.push_back(p);
        return;
    }
    auto worst = std::min_element(l.known.begin(), l.known.end(), [](const Place &a, const Place &b) {
        return a.sure * a.says + 0.002f * a.years < b.sure * b.says + 0.002f * b.years;
    });
    *worst = p;
}

// Every free place they could go to, with what they know of it.
std::vector<Place> places_in_mind(Ctx &x, const Group &g, const TakenLand &taken) {
    SocietyWorld &world = x.world;
    std::vector<Place> out;
    const double near = (kOwnRings + 0.4) * cell_spacing_km(world.grid(), world.radius_km());
    const double beside = 1.4 * cell_spacing_km(world.grid(), world.radius_km());
    const auto add = [&](int32_t c, double days, double sure, double says, bool sea) {
        if (c == g.cell || taken.holds(c) || !world.land(c).settle) return;
        for (Place &p : out)
            if (p.cell == c) {
                if (sure > p.sure) p = {c, static_cast<float>(x.now), static_cast<float>(sure), static_cast<float>(says), static_cast<float>(days), sea};
                return;
            }
        out.push_back({c, static_cast<float>(x.now), static_cast<float>(sure), static_cast<float>(says), static_cast<float>(days), sea});
    };
    for (const int32_t c : world.search({g.cell}, 9.0)) {
        const double km = world.distance_km(g.cell, c);
        if (km <= near) add(c, world.searched_cost(c), km <= beside ? 0.95 : 0.8, 1.0, false);
    }
    if (world.land(g.cell).coast)
        for (const Shore &w : far_shores(world, g.cell, crosses_km(g))) add(w.cell, w.days, 0.6, 1.0, true);
    for (const Place &p : g.life.known) {
        const double old = x.now - p.years;
        if (old < kForget) add(p.cell, p.days, p.sure * (1.0 - 0.6 * old / kForget), p.says, p.sea);
    }
    return out;
}

// --- Parting -----------------------------------------------------------------------------------------------

struct Lived {
    std::vector<uint8_t> region;  // where any of a people lives (by region; kept for one people at a time)
    int32_t people = -2;
    // The parting pass only appends groups. Read live cells and populations
    // by index so a move or a reallocation cannot leave stale references.
    size_t indexed = 0;
    std::unordered_map<int32_t, std::vector<size_t>> members;
};

struct Weighed {
    Place place;
    Event why;
    double score = -1e9;
    double leaving = 0.0;
};

double pressure_of(const Group &g, double fed) {
    return 0.8 * std::clamp((kPrudent - fed) / 0.5, 0.0, 1.0) + 0.3 * std::min(1.0, g.life.hungry / 4.0);
}

// By how much the year to this harvest brought in less than they ate, as a share of what they ate.
double short_year(const Group &g) {
    double made = 0.0, used = 0.0;
    for (int k = 0; k < economy::kKinds; ++k)
        if (economy::is_food(k)) {
            made += g.econ.year.made[static_cast<size_t>(k)];
            used += g.econ.year.used[static_cast<size_t>(k)];
        }
    return used > 0.0 ? std::clamp(1.0 - made / used, 0.0, 1.0) : 0.0;
}

// What different ground this is from their own: another water, another country, and farther from the same bad year.
double difference(SocietyWorld &world, int a, int b) {
    const LandYield &p = world.land(a), &q = world.land(b);
    const auto water = [](const LandYield &y) { return y.coast ? 3 : y.river ? 2 : y.lake_shore ? 1 : 0; };
    return (water(p) != water(q) ? 0.4 : 0.0) + (p.biome != q.biome ? 0.3 : 0.0) + 0.3 * std::min(1.0, world.distance_km(a, b) / 150.0);
}

Weighed weigh_places(Ctx &x, const Group &g, const TakenLand &taken, double leaving, double here, Lived &lived, bool *ground, bool whole, Look *look = nullptr) {
    SocietyWorld &world = x.world;
    if (lived.people != g.people) {
        lived.people = g.people;
        lived.region.assign(static_cast<size_t>(world.regions().cell_count()), 0);
        while (lived.indexed < x.s.groups.size()) {
            const size_t i = lived.indexed++;
            lived.members[x.s.groups[i].people].push_back(i);
        }
        for (size_t i : lived.members[g.people]) {
            const Group &o = x.s.groups[i];
            if (o.population > 0.0) lived.region[static_cast<size_t>(world.region_of(o.cell))] = 1;
        }
    }
    const bool settled = !whole && lives_all_year(g);  // (a village that leaves goes as a camp, and begins again)
    const double stores = g.stores / g.population;
    const LandYield &home = world.land(g.cell);
    const double spare = std::clamp((here - 1.05) / 0.25, 0.0, 1.0) * std::clamp((stores - kKeepBack) / 0.12, 0.0, 1.0);
    const bool sows = g.way == Way::Farming;
    Weighed best;
    for (const Place &p : places_in_mind(x, g, taken)) {
        if (stores < kKeepBack + kFirstSeason + fare(p.days) && !whole) continue;
        if (sows && !open_to_settlers(world, taken, p.cell)) continue;  // fields need the country round them (sim/settlements.h)
        const LandYield &there = world.land(p.cell);
        const double fed = best_year(x, g, p.cell, leaving, settled).fed * p.says;
        if (look) {
            ++look->places;
            look->poor += fed < kViable;
            look->shores += p.sea;
            look->poor_shores += p.sea && fed < kViable;
        }
        if (fed < kViable) continue;
        *ground = true;
        Weighed c;
        c.place = p;
        c.leaving = leaving;
        const double other = (there.forage_water > 2.0 * home.forage_water + 20.0 ? 0.08 : 0.0) +
                             (there.herd > 2.0 * home.herd + 50.0 ? 0.04 : 0.0) + (there.salt && !home.salt ? 0.04 : 0.0);
        const bool new_land = !lived.region[static_cast<size_t>(world.region_of(p.cell))];
        c.why.reasons = {static_cast<float>(pressure_of(g, here)), static_cast<float>(0.5 * g.life.tension),
                         static_cast<float>(std::min(0.4, 0.6 * std::max(0.0, std::log(fed / std::max(here, 0.3)))) + other),
                         static_cast<float>(0.25 * std::min(1.0, g.life.lean) * difference(world, g.cell, p.cell)),
                         static_cast<float>(0.5 * g.life.bent * spare * (new_land ? 1.0 : 0.35))};
        c.why.costs = {static_cast<float>(kDayCost * p.days), static_cast<float>(kUnsure * (1.0 - p.sure)),
                       static_cast<float>(kAttached * std::min(1.0, g.survival.work / 0.43) * (whole ? 1.0 : 0.5))};
        c.why.here = static_cast<float>(here);
        c.why.there = static_cast<float>(fed);
        c.score = std::accumulate(c.why.reasons.begin(), c.why.reasons.end(), 0.0) - std::accumulate(c.why.costs.begin(), c.why.costs.end(), 0.0) +
                  0.05 * (story_pull(x.s, world, g.people, p.cell) - 1.0) +
                  0.02 * unit(key_of(world.seed() ^ 0xDA3Aull, static_cast<uint64_t>(g.id), static_cast<uint64_t>(p.cell), static_cast<uint64_t>(x.s.season)));
        if (c.score > best.score || (c.score == best.score && p.cell < best.place.cell)) best = c;
        if (look)
            for (Option *o : {&look->best, p.sea ? &look->over_water : nullptr})
                if (o && c.score > o->score) *o = {p, static_cast<float>(c.score), static_cast<float>(fed), c.why.reasons, c.why.costs};
    }
    return best;
}

uint8_t strongest(const Event &e) {
    return static_cast<uint8_t>(std::max_element(e.reasons.begin(), e.reasons.end()) - e.reasons.begin());
}

void part(Ctx &x, size_t i, const Weighed &c, TakenLand &taken) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    State &st = s.dawn;
    Group &g = s.groups[i];
    const int32_t mass = world.landmass(g.cell);
    const bool new_mass = c.place.sea && std::none_of(s.groups.begin(), s.groups.end(), [&](const Group &o) {
        return o.people == g.people && world.landmass(o.cell) == world.landmass(c.place.cell); });
    bool new_region = true;
    for (const Group &o : s.groups)
        if (world.region_of(o.cell) == world.region_of(c.place.cell)) new_region = false;
    taken.take(c.place.cell);
    x.story_chosen = x.story_shunned = -1;
    g.last_split_years = g.life.parted = x.now;
    const double share = c.leaving / g.population;
    Group &d = found_group(x, s.groups[i], c.place.cell, share, x.now);
    Group &from = s.groups[i];
    const double eaten = std::min(d.stores, fare(c.place.days) * d.population);
    econ_take(d, eaten, false);
    // They carry no more than people can: the rest stays with those who stay.
    const double most = survival_capacity(d) * d.population;
    if (d.stores > most) {
        const double back = d.stores - most, part_of = back / d.stores;
        const auto start = from.econ.flow.season_start_stock;
        econ_split(d, from, part_of);
        from.econ.flow.season_start_stock = start;
        d.stores -= back;
        from.stores += back;
    }
    st.counts.fare += eaten;
    from.life.tension *= 0.35;
    d.life.tension = 0.5 * from.life.tension;
    from.life.bent = std::min(0.9, from.life.bent + kBentGains);
    // Those who go are the ones most ready to.
    d.life.bent = std::clamp(from.life.bent + 0.12 * (unit(key_of(world.seed(), 0xDA3BE27ull, static_cast<uint64_t>(d.id), 1)) - 0.35), 0.05, 0.9);
    d.life.parted = x.now;
    learn_place(d.life, {from.cell, static_cast<float>(x.now), 1.0f, 1.0f, c.place.days, c.place.sea});
    Event e = c.why;
    e.years = static_cast<float>(x.now);
    e.what = What::Founded;
    e.reason = strongest(e);
    e.sea = c.place.sea || world.landmass(d.cell) != mass;
    e.group = from.id;
    e.other = d.id;
    e.from = from.cell;
    e.to = d.cell;
    e.people = static_cast<float>(d.population);
    e.food = static_cast<float>(eaten);
    st.counts.founded[e.reason] += 1.0;
    for (int r = 0; r < kReasons; ++r) st.counts.weight[static_cast<size_t>(r)] += e.reasons[static_cast<size_t>(r)];
    st.counts.by_sea += e.sea;
    write_event(x, e);
    if (new_region || new_mass || st.counts.founded[e.reason] <= 1.0)
        write_record(x, d, RecordKind::Settled, new_mass ? "Across the water to " + town(d) : "Some of " + town(from) + " settle " + town(d),
                     people_words(d.population) + " leave " + town_in(from) + " and make their home at " + town_in(d) + ", " +
                         counted(std::max(1.0, std::round(static_cast<double>(c.place.days))), "day") + (e.sea ? " away by raft and on foot. " : " away on foot. ") +
                         people_words(from.population) + " stay.",
                     why(e), "They remain kin. If either falls on hard times the other may take them in.", d.cell);
    const Group copy = d;
    firsts_for(x, copy);
}

// All of `from` go to live with `to`: everything they can carry, know and keep goes with them.
void join(Ctx &x, Group &from, Group &to, What what) {
    Society &s = x.s;
    const double before = to.population;
    Event e = event_of(x, what, from, from.population);
    e.other = to.id;
    e.to = to.cell;
    write_event(x, e);
    write_record(x, to, RecordKind::Moved, "The last of " + town(from) + " come to " + town(to),
                 people_words(from.population) + " leave " + town_in(from) + " to live with their kin at " + town_in(to) + ".",
                 "They were too few to go on alone.", "What they knew and kept is now their kin's too.", to.cell);
    const auto start = to.econ.flow.season_start_stock;
    const double salt = to.econ.salt_met, timber = to.econ.timber_met, fiber = to.econ.fiber_met, wool = to.econ.wool_met;
    econ_follow(from);
    econ_follow(to);
    econ_split(from, to, 1.0);
    to.econ.flow.season_start_stock = start;
    to.econ.salt_met = salt; to.econ.timber_met = timber; to.econ.fiber_met = fiber; to.econ.wool_met = wool;
    to.stores += from.stores;
    from.stores = 0.0;
    s.dawn.counts.left += from.survival.cached_food();
    to.population += from.population;
    from.population = 0.0;
    to.tamed |= from.tamed;
    to.life.learnt = std::max(to.life.learnt, from.life.learnt * std::min(1.0, 10.0 * (to.population - before) / to.population));
    for (int p = 0; p < culture::kPractices; ++p)
        if (from.culture.knows(p) && !to.culture.knows(p) && culture::teachable(p))
            teach_with_annal(s, x.world, to, p, from.people, from.cell, from.culture.annal[static_cast<size_t>(p)], x.now);
    for (const Place &p : from.life.known)
        if (p.cell != to.cell) learn_place(to.life, p);
    count_camps(s.dawn, from.life.work, -1.0);
    from.life.work = {};
}

// The nearest of their kin who could take in, or feed, others; within `days` on foot. -1: none.
template <class F> int nearest_kin(Ctx &x, std::optional<GroupsByCell> &homes, const Group &g, double days, F fits) {
    if (!homes) homes.emplace(x.s);
    const auto &at = homes->at;
    int best = -1;
    double best_days = 1e18;
    for (const int32_t c : x.world.search({g.cell}, days)) {
        const double d = x.world.searched_cost(c);
        if (d > best_days || (d == best_days && c >= x.s.groups[best].cell)) continue;
        auto it = std::lower_bound(at.begin(), at.end(), std::make_pair(c, -1));
        for (; it != at.end() && it->first == c; ++it) {
            const Group &o = x.s.groups[it->second];
            if (o.id == g.id || o.people != g.people || o.population <= 0.0) continue;
            // As before, only the first living kin at a cell is considered.
            if (x.world.distance_km(c, g.cell) < 40.0 * days && fits(o)) {
                best_days = d;
                best = it->second;
            }
            break;
        }
    }
    return best;
}

// --- Scouts ------------------------------------------------------------------------------------------------

void send_scouts(Ctx &x, Group &g, double pressure) {
    Life &l = g.life;
    SocietyWorld &world = x.world;
    if (l.party.out() || x.now - l.scouted < kScoutEvery || g.population < 2.0 * kLeast || g.stores < 0.16 * g.population || g.hunger > 0.05) return;
    double in_mind = 0.0;
    for (const Place &p : l.known) in_mind += p.sure * std::max(0.0, 1.0 - (x.now - p.years) / kForget);
    if (0.6 * l.bent + 0.4 * l.tension + 0.4 * pressure + 0.2 * std::min(1.0, l.lean) - kKnowEnough * in_mind < 0.3) return;
    int32_t best = -1;
    double best_score = -1e9, best_days = 0.0;
    const uint64_t trip = key_of(world.seed() ^ 0x5C0075ull, static_cast<uint64_t>(g.id), static_cast<uint64_t>(x.s.season), 0);
    // Share the return search. Positive costs leave all shorter paths
    // unchanged, and the score breaks ties by cell, not discovery order.
    for (const int32_t c : world.scout_search(g.cell, kScoutDays + 4.0)) {
        if (world.searched_cost(c) > kScoutDays) continue;
        const LandYield &y = world.land(c);
        const double days = world.searched_cost(c);
        if (days < 5.0 || !y.settle || x.s.dawn.camps[static_cast<size_t>(c)] > 0.0f) continue;  // of lived-in country they need only ask
        const bool known = std::any_of(l.known.begin(), l.known.end(), [&](const Place &p) { return p.cell == c; });
        // Rivers and shores lead people on; and one way is as good as another until somebody has gone it.
        const double score = 0.5 * unit(key_of(trip, static_cast<uint64_t>(world.region_of(c)), 1, 0)) + 0.3 * days / kScoutDays +
                             (y.river || y.coast ? 0.2 : 0.0) - (known ? 0.6 : 0.0) +
                             0.05 * unit(key_of(trip, static_cast<uint64_t>(c), 2, 0));
        if (score > best_score || (score == best_score && c < best)) {
            best_score = score;
            best = c;
            best_days = days;
        }
    }
    l.scouted = x.now + (best < 0 ? 2.0 * kScoutEvery : 0.0);  // (country that is all lived in stays so)
    if (best < 0) return;
    l.party = {best, static_cast<float>(kScouts), 0.0f, static_cast<float>(best_days), x.now + 2.0 * best_days / 365.0};
    // They would have eaten at home as well: a journey takes half as much again.
    const double food = std::min(g.stores, kScouts * 2.0 * best_days / 365.0 * (kFare - 1.0));
    econ_take(g, food, false);
    l.party.food = static_cast<float>(food);
    x.s.dawn.counts.fare += food;
    Event e = event_of(x, What::ScoutsOut, g, kScouts);
    e.to = best;
    e.food = static_cast<float>(food);
    write_event(x, e);
}

void scouts_home(Ctx &x, Group &g, std::optional<GroupsByCell> &homes) {
    Life &l = g.life;
    SocietyWorld &world = x.world;
    if (!l.party.out() || x.now < l.party.back) return;
    const Party p = l.party;
    l.party = {};
    const uint64_t trip = key_of(world.seed() ^ 0x5C0076ull, static_cast<uint64_t>(g.id), static_cast<uint64_t>(p.to), static_cast<uint64_t>(std::llround(l.scouted * 4.0)));
    const LandYield &goal = world.land(p.to);
    const double hard = 1.0 + (goal.temp_c < 0.0 ? 1.0 : 0.0) + (goal.rain_mm < 200.0 ? 1.0 : 0.0);
    Event e = event_of(x, What::ScoutsHome, g, p.people);
    e.to = p.to;
    if (unit(key_of(trip, 1, 0, 0)) < 2.0 * p.days * kDanger * hard) {
        e.what = What::ScoutsLost;
        const double dead = std::min<double>(p.people, g.population);
        g.population -= dead;
        x.s.year_deaths += dead;
        l.bent = std::max(0.05, l.bent - 0.12);
        write_event(x, e);
        if (x.s.dawn.counts.events[static_cast<size_t>(What::ScoutsLost)] <= 1.0)
            write_record(x, g, RecordKind::Moved, "A party does not come home",
                         "Four people went out from " + town_in(g) + " to see what lies beyond, and were not seen again.",
                         "The way was long, and nobody knew it.", "Those who stay will think harder before they send others.", g.cell);
        return;
    }
    // Everything on the way there: they remember the best of it, not quite as it is.
    world.scout_search(g.cell, kScoutDays + 4.0);
    std::vector<int32_t> way = world.searched_owner(p.to) >= 0 ? world.path_back(p.to) : std::vector<int32_t>{p.to};
    std::vector<Place> seen;
    const auto see = [&](int32_t c, double days, double sure, bool sea) {
        const LandYield &y = world.land(c);
        if (!y.settle || c == g.cell || days < 2.0) return;
        const double says = 0.8 + 0.4 * unit(key_of(trip, 2, static_cast<uint64_t>(c), 0));
        seen.push_back({c, static_cast<float>(x.now), static_cast<float>(sure), static_cast<float>(says), static_cast<float>(days), sea});
    };
    for (const int32_t c : way) see(c, world.searched_owner(c) >= 0 ? world.searched_cost(c) : p.days, 0.75, false);
    const HexGrid &grid = world.grid();
    for (int n = grid.neighbor_begin(p.to); n < grid.neighbor_end(p.to); ++n)
        if (const int32_t c = grid.neighbor(n); world.searched_owner(c) >= 0) see(c, world.searched_cost(c), 0.7, false);
    // And from a shore, what they could see across the water.
    int shores = 0;
    for (const int32_t c : way)
        if (world.land(c).coast && shores < 3) {
            ++shores;
            for (const Shore &w : far_shores(world, c, crosses_km(g))) see(w.cell, (world.searched_owner(c) >= 0 ? world.searched_cost(c) : p.days) + w.days, 0.5, true);
        }
    std::stable_sort(seen.begin(), seen.end(), [&](const Place &a, const Place &b) {
        const double p1 = world.land(a.cell).forage * a.says * a.sure, p2 = world.land(b.cell).forage * b.says * b.sure;
        return p1 != p2 ? p1 > p2 : a.cell < b.cell;
    });
    int kept = 0;
    std::vector<int32_t> kept_cells;
    for (const Place &q : seen) {
        if (kept >= 4) break;
        // Not four corners of one valley.
        if (std::any_of(kept_cells.begin(), kept_cells.end(), [&](int32_t c) { return world.distance_km(c, q.cell) < 60.0; })) continue;
        learn_place(l, q);
        kept_cells.push_back(q.cell);
        ++kept;
    }
    // They stopped with whoever lives along the way, and told and heard.
    if (!homes) homes.emplace(x.s);
    std::vector<int32_t> visits;
    for (int32_t cell : way) {
        auto it = std::lower_bound(homes->at.begin(), homes->at.end(), std::make_pair(cell, -1));
        for (; it != homes->at.end() && it->first == cell; ++it) visits.push_back(it->second);
    }
    // Each conversation can affect the next. Keep the original group order.
    std::sort(visits.begin(), visits.end());
    for (int32_t i : visits) {
        Group &o = x.s.groups[i];
        if (o.id == g.id || !o.life.on) continue;
        const double days = world.searched_owner(o.cell) >= 0 ? world.searched_cost(o.cell) : p.days;
        const std::vector<Place> theirs = o.life.known;
        for (const Place &q : theirs)
            if (q.cell != g.cell) learn_place(l, {q.cell, q.years, q.sure * 0.7f, q.says, static_cast<float>(q.days + days), q.sea});
        for (const Place &q : seen)
            if (q.cell != o.cell && q.sure > 0.7f) { learn_place(o.life, {q.cell, q.years, q.sure * 0.7f, q.says, static_cast<float>(q.days + days), q.sea}); break; }
    }
    if (kept) l.bent = std::min(0.9, l.bent + kBentGains);
    e.food = static_cast<float>(kept);
    write_event(x, e);
}

}  // namespace

// --- Called by the engine -------------------------------------------------------------------------------------

double hands_left(const Group &g) {
    if (!g.life.on) return 1.0;
    const double away = g.life.party.out() ? std::min(0.3, g.life.party.people / std::max(g.population, 1.0)) : 0.0;
    return std::max(0.0, 1.0 - g.life.work.lost - away) * (1.0 - g.plots.share);
}

void dawn_begin(Society &s, SocietyWorld &world, const Rules &rules) {
    s.dawn = {};
    s.dawn.rules = rules;
    const size_t cells = static_cast<size_t>(world.grid().cell_count());
    s.dawn.drawn.assign(cells, 0.0f);
    s.dawn.camps.assign(cells, 0.0f);
    for (Group &g : s.groups) {
        g.life = {};
        g.life.on = rules.any();
        g.life.rules = rules;
        // Every people has its own bent for going to see, and so has every band.
        g.life.bent = 0.15 + 0.5 * unit(key_of(world.seed(), 0xBE27ull, static_cast<uint64_t>(g.people), 0)) +
                      0.2 * unit(key_of(world.seed(), 0xBE28ull, static_cast<uint64_t>(g.id), 0));
        g.life.parted = s.season_start_years - kSettleYears * 0.5;
    }
}

void dawn_arrived(Ctx &x, Group &g, const Group *from) {
    if (!x.s.dawn.on()) return;
    if (from) {
        g.life = from->life;
        g.life.work = {};
        g.life.party = {};
        g.life.hungry = 0;
        g.life.scouted = x.now;
        g.life.stay *= 0.7;
        g.life.skill = std::max(from->life.skill, from->plots.share > 0.0 ? from->plots.skill : from->way == Way::Farming ? 1.0 : 0.0) * 0.8;
    } else {
        count_camps(x.s.dawn, g.life.work, -1.0);
        g.life.work = {};
    }
    weigh_herds(x, g, true);
    work_ground(x, g);
    read_ground(x, g);
    count_camps(x.s.dawn, g.life.work, 1.0);
}

void dawn_season(Ctx &x, int sy) {
    State &st = x.s.dawn;
    if (!st.on()) return;
    // The ground first: what grew back since last season, where the growing seasons let it.
    if (sy != 3) {
        size_t kept = 0;
        for (const int32_t c : st.used) {
            float &d = st.drawn[static_cast<size_t>(c)];
            d = static_cast<float>(d * (1.0 - kGrowBack));
            if (d < 0.004f) d = 0.0f;
            else st.used[kept++] = c;
        }
        st.used.resize(kept);
    }
    // Everyone settles where to work by where the others worked last season, and then they share what is there: the
    // order they are asked in does not matter.
    for (Group &g : x.s.groups) work_ground(x, g);
    for (const int32_t c : st.worked) st.camps[static_cast<size_t>(c)] = 0.0f;
    st.worked.clear();
    for (const Group &g : x.s.groups) count_camps(st, g.life.work, 1.0);
    for (Group &g : x.s.groups) {
        read_ground(x, g);
        if (sy == 0 && g.stores < 0.04 * g.population && g.hunger <= society::kCrisisHunger) g.life.lean += kNearMiss;
        const double years = 0.25 * g.population;
        st.counts.lived[g.survival.home == Home::Village ? 3 : lives_all_year(g) ? 2 : g.survival.home == Home::Camp ? 1 : 0] += years;
        const double away = g.life.party.out() ? std::min(0.3, g.life.party.people / std::max(g.population, 1.0)) : 0.0;
        const double plots = g.plots.share > 0.0 ? g.plots.share : g.way == Way::Farming ? 1.0 : 0.0;
        st.counts.hands[0] += years * hands_free(g) * (1.0 - g.life.work.lost - away) * (1.0 - plots);
        st.counts.hands[1] += years * hands_free(g) * (1.0 - g.life.work.lost - away) * plots;
        st.counts.hands[2] += years * hands_free(g) * g.life.work.lost;
        st.counts.hands[3] += years * hands_free(g) * away;
    }
}

void dawn_gathered(Ctx &x, const Group &g, const LandYield &reached, const SeasonWeather &w, int sy, double herd, double got) {
    // What was taken beyond the season's own growth came from what stood on the ground.
    State &st = x.s.dawn;
    if (!st.on() || !(got > 0.0) || g.life.season.wild <= 0.0) return;
    const double offered = survival_catch(g, reached, w, sy, nullptr, herd);
    if (offered <= 0.0) return;
    const double worked = std::min(1.0, got / offered);
    const bool lived_in = long_here(x, g);
    for (int i = 0; i < kCells; ++i) {
        const int32_t c = g.life.work.cell[static_cast<size_t>(i)];
        const double mine = g.life.work.camps[static_cast<size_t>(i)];
        if (c < 0 || mine <= 0.0 || (lived_in && c == g.cell)) continue;
        const double all = std::max(mine, static_cast<double>(st.camps[static_cast<size_t>(c)]));
        const double d = st.drawn[static_cast<size_t>(c)];
        const double over = worked * (1.0 + kStanding * (1.0 - d)) - 1.0;
        if (over <= 0.0) continue;
        const double area = std::max(x.world.land(c).area_km2, 1.0);
        const double more = kDrawn * over * cover(all, kWildKm2, area) * mine / all;
        if (more > 0.0) st.takings.emplace_back(c, static_cast<float>(more));
    }
}

// What their gathering, fishing and herding could bring in an ordinary year, before the hands to do it.
double dawn_wild(SocietyWorld &world, const Group &g) {
    LandYield y = world.land(g.cell);
    narrow(y, g, g.life.year);
    const bool herds = (g.plots.share > 0.0 ? g.plots.alternative : g.way) == Way::Herding;
    return (herds ? y.herd * living::herd_factor(world, g, g.cell) * g.animals.pasture : 0.0) +
           (herds ? people::kGatherAlongside : 1.0) * wildlife::wild_food(g, y);
}

double dawn_growth(const Group &g, double room) {
    const double fields = g.plots.share > 0.0 ? g.plots.share : g.way == Way::Farming ? 1.0 : 0.0;
    const double learnt = g.culture.use[culture::kGranaries] + g.culture.use[culture::kPottery] + g.culture.use[culture::kTending];
    return kPlenty * (1.0 - fields) * std::clamp((room - 1.3) / 0.7, 0.0, 1.0) +
           (g.life.rules.gradual ? kHoused * (1.0 - fields) * std::min(1.0, g.survival.work / 0.43) - kCrowdedHomes * fields * (1.0 - learnt / 3.0) : 0.0);
}

// What a season camped at `cell` would bring a band of theirs, by the same account as what it does bring.
double dawn_camp_food(Ctx &x, const Group &g, int cell, const SeasonWeather &w, int sy) {
    const Country k = country_of(x, g, cell);
    if (k.n == 0) return 0.0;
    const Work work = share_out(k, g, g.population, false, false, year_hands(g, g.population));
    LandYield y = worked_land(x.world.land(cell), g);
    narrow(y, g, reach_of(k, work, true, false, year_hands(g, g.population)));
    const double left = std::max(0.05, hands_left(g));
    return gathered(survival_catch(g, y, w, sy, nullptr, living::herd_factor(x.world, g, cell)),
                    survival_hands(g, y, w, sy) / left * (1.0 - work.lost) * (1.0 - g.plots.share));
}

bool dawn_knows(Ctx &x, const Group &g, int cell) {
    return x.world.distance_km(g.cell, cell) <= (kOwnRings + 0.4) * cell_spacing_km(x.world.grid(), x.world.radius_km()) ||
           g.survival.cache_cell == cell ||
           std::any_of(g.life.known.begin(), g.life.known.end(), [&](const Place &p) { return p.cell == cell; });
}

void dawn_moved(Ctx &x, const Group &g, int from, bool whole_village) {
    if (!x.s.dawn.on()) return;
    Event e = event_of(x, whole_village ? What::GaveUp : What::Moved, g, g.population);
    e.from = from;
    e.to = g.cell;
    e.sea = x.world.landmass(from) != x.world.landmass(g.cell);
    e.here = static_cast<float>(g.life.fed);
    e.reasons[0] = static_cast<float>(pressure_of(g, g.life.fed));
    write_event(x, e);
}

void dawn_parting(Ctx &x, bool harvest) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    State &st = s.dawn;
    for (const auto &[c, more] : st.takings) {
        float &d = st.drawn[static_cast<size_t>(c)];
        if (d == 0.0f) st.used.push_back(c);
        d = std::min(1.0f, d + more);
    }
    st.takings.clear();
    if (st.trace)
        for (const Group &g : s.groups) {
            const auto &made = g.econ.flow.season_made, &used = g.econ.flow.season_used;
            using namespace economy;
            const auto f = [](double v) { return static_cast<float>(v); };
            st.seasons.push_back({static_cast<int32_t>(s.season), g.id, g.cell, static_cast<uint8_t>(g.survival.home), static_cast<uint8_t>(g.way),
                                  f(g.population), f(g.plots.share > 0.0 ? g.plots.share : g.way == Way::Farming ? 1.0 : 0.0), f(made[kGrain]), f(made[kLivestock]),
                                  f(made[kFish]), f(made[kWild]), f(used[kGrain] + used[kLivestock] + used[kFish] + used[kWild]), f(g.stores), f(g.hunger),
                                  f(g.season_rain), f(g.season_river)});
        }
    if (!st.rules.branch) return;
    std::optional<GroupsByCell> homes;
    for (Group &g : s.groups) {
        scouts_home(x, g, homes);
        if (g.hunger > society::kCrisisHunger) g.life.hungry = std::min(8, g.life.hungry + 1);
    }
    TakenLand taken = taken_land(s);
    Lived lived;
    const size_t n_groups = s.groups.size();
    for (size_t i = 0; i < n_groups; ++i) {
        Group &g = s.groups[i];
        Life &l = g.life;
        if (g.population <= 0.0) continue;
        const bool hungry = g.hungry_seasons >= people::kHungerSeasonsToMove;
        if (!harvest && !hungry) continue;
        const bool settled = lives_all_year(g);
        const double n = g.population;
        l.fed = year_at(x, g, g.cell, n, settled).fed;
        const double here = std::min(l.fed, hungry ? 1.0 - g.hunger : 9.0);
        if (harvest) {
            const double permanent = std::min(1.0, g.survival.work / 0.43) * (settled ? 1.0 : 0.3);
            const double fields = g.plots.share > 0.0 ? g.plots.share : g.way == Way::Farming ? 1.0 : 0.0;
            const People *p = s.people_of(g.people);
            const double together = 1.0 + 2.0 * (p ? p->culture.coordination : 0.0) + (g.culture.uses(culture::kMemoryKeeping) ? 0.3 : 0.0) + 1.5 * g.rank;
            const double holds = (kMobileHolds + (kVillageHolds - kMobileHolds) * permanent + (kFarmersHold - kVillageHolds) * fields) * together;
            l.tension += (std::clamp((n / holds - kEases) / 0.8, 0.0, 1.0) - l.tension) / kTensionYears;
            l.bent += kBentFades * (kBentRests - l.bent);
            const bool starved = g.econ.hungry_year || g.hunger > society::kCrisisHunger;
            l.lean = 0.9 * l.lean + (starved ? kBadYear : l.rules.ecology && x.now - g.founded_years > 1.0 ? kBadYear * std::min(1.0, short_year(g) / kShortBy) : 0.0);
            if (!g.econ.hungry_year && l.hungry > 0) --l.hungry;
        }
        const double pressure = pressure_of(g, here);
        const auto tell = [&](Stay why_not) { if (harvest) st.counts.stayed[static_cast<size_t>(why_not)] += 1.0; };
        double leaving = std::min(kDaughterShare * n, kDaughterMost);
        if (here < 1.1) leaving = std::max(leaving, kCrowdShare * n);
        const bool can_part = leaving >= kLeast && n - leaving >= kLeast;
        const bool lately = x.now - l.parted < (hungry ? 1.5 : kSettleYears);
        if (!can_part) tell(Stay::Few);
        else if (lately) tell(Stay::Lately);
        else if (g.stores < n * (kKeepBack + kFirstSeason) && !hungry) tell(Stay::Hungry);
        else if (x.now >= g.split_look_years || hungry) {
            bool ground = false;
            Look look;
            const Weighed c = weigh_places(x, g, taken, leaving, here, lived, &ground, hungry, st.trace ? &look : nullptr);
            if (st.trace) {
                look.years = static_cast<float>(x.now);
                look.here = static_cast<float>(here);
                look.people = static_cast<float>(n);
                look.leaving = static_cast<float>(leaving);
                look.group = g.id;
                look.cell = g.cell;
                look.outcome = c.score >= kBar ? -1 : static_cast<int32_t>(ground ? Stay::Content : Stay::Nowhere);
                st.looks.push_back(look);
            }
            if (c.score >= kBar) {
                part(x, i, c, taken);
                lived.people = -2;
                continue;
            }
            tell(ground ? Stay::Content : Stay::Nowhere);
            // Nothing changes from one year to the next that would change their minds: two or three years.
            g.split_look_years = x.now + (ground ? 1.9 : 2.9);
        } else tell(Stay::Content);
        if (harvest) send_scouts(x, s.groups[i], pressure);
        // A village whose ground has failed them can be left whole. (Bands and camps move by the season.)
        if (!g.survival.mobile() && l.hungry >= 3 && here < 0.95) {
            bool ground = false;
            const Weighed c = weigh_places(x, g, taken, n, here, lived, &ground, true);
            if (c.score >= kBar && c.why.there > 1.25 * here) {
                const int32_t old = g.cell;
                taken.release(old);
                taken.take(c.place.cell);
                const double eaten = std::min(g.stores, fare(c.place.days) * n);
                econ_take(g, eaten, false);
                st.counts.fare += eaten;
                const double left_food = std::max(0.0, g.stores - 0.16 * n);  // what a band can carry
                econ_take(g, left_food, false);
                st.counts.left += left_food;
                const std::string was = town_in(g);
                survival_relocate(x, g, c.place.cell);
                dawn_moved(x, g, old, true);
                write_record(x, g, RecordKind::Moved, "A village is left", people_words(n) + " leave " + was + " for " + g.place + ".",
                             why(c.why), "Their houses stand empty. They begin again as a camp.", old);
                l.hungry = 0;
                l.parted = x.now;
            }
        }
    }
    // Too few to go on: they live with kin, or come to an end.
    homes.reset();  // groups have moved or founded new homes
    bool emptied = false;
    for (size_t i = 0; i < s.groups.size(); ++i) {
        Group &g = s.groups[i];
        if (g.population <= 0.0 || g.population >= kFew || (!harvest && g.population >= kEnds)) continue;
        if (s.flame.active() && s.flame.index(g.id) >= 0) continue;  // a watch follows this community
        const double n = g.population;
        const int kin = nearest_kin(x, homes, g, kJoinDays, [&](const Group &o) {
            return !(s.flame.active() && s.flame.index(o.id) >= 0) && o.hunger < 0.05 && year_at(x, o, o.cell, o.population + n, lives_all_year(o)).fed >= 1.0;
        });
        if (kin >= 0) {
            join(x, g, s.groups[static_cast<size_t>(kin)], What::Rejoined);
        } else if (n < kEnds) {
            write_event(x, event_of(x, What::Ended, g, n));
            s.year_deaths += n;
            st.counts.left += g.stores;
            write_record(x, g, RecordKind::Moved, "Nobody is left at " + town(g), "The last few of " + town_in(g) + " die, or go where nobody hears of them again.",
                         "They were too few, and no kin were near enough to take them in.", "What they knew that nobody else did is gone.", g.cell);
            count_camps(st, g.life.work, -1.0);
            g.population = 0.0;
            g.stores = 0.0;
        } else {
            continue;
        }
        emptied = true;
    }
    if (emptied) {
        drop_emptied(s, world);
        homes.reset();  // compaction changed indices
    }
    // Kin with full stores carry food to the hungry.
    for (size_t i = 0; i < s.groups.size(); ++i) {
        Group &g = s.groups[i];
        if (g.hunger <= people::kRationMargin || g.population <= 0.0) continue;
        const int kin = nearest_kin(x, homes, g, kHelpDays, [](const Group &o) { return o.hunger < 0.02 && o.stores > 0.4 * o.population; });
        if (kin < 0) continue;
        Group &o = s.groups[static_cast<size_t>(kin)];
        const double food = move_food(o, g, std::min(0.3 * (o.stores - 0.3 * o.population), 0.15 * g.population));
        if (food <= 0.0) continue;
        st.counts.helped += food;
        Event e = event_of(x, What::Helped, o, g.population);
        e.other = g.id;
        e.to = g.cell;
        e.food = static_cast<float>(food);
        write_event(x, e);
    }
}

// --- Settling down, and gardens ----------------------------------------------------------------------------------

double dawn_low_water(const Group &g, const LandYield &y, const SeasonWeather &w) {
    // Where the fish come from a river, a dry year's low water costs them as it costs the land beside it (the
    // direction is known, Welcomme 1985; that it is as strong as the land's is an assumption).
    return g.life.rules.ecology && y.river && !y.coast && !y.lake_shore ? forage_ratio(std::min(1.0, w.river)) : 1.0;
}

double dawn_room(const Group &g) {
    // From what they can carry, through raised stores, to a village's; and a farmer's granary by how much they farm.
    const double built = std::min(1.0, g.survival.work / 0.43);
    const double fields = g.plots.share > 0.0 ? g.plots.share : g.way == Way::Farming ? 1.0 : 0.0;
    if (g.survival.home == Home::Band) return 0.16 + 0.4 * g.life.skill;  // people who have farmed bring jars, and dig a store first
    return 0.35 + 0.55 * built + (people::kStoreYearsFarming - 0.9) * built * fields;
}

void dawn_settle(Ctx &x, Group &g, const LandYield &y, int sy, bool flooded) {
    Survival &h = g.survival;
    Life &l = g.life;
    State &st = x.s.dawn;
    const double n = g.population;
    if (sy == 3) {
        weigh_herds(x, g, false);
        // A year here all year round, against a year on the move from here.
        const double fields = g.plots.share > 0.0 ? g.plots.share : g.way == Way::Farming ? 1.0 : 0.0;
        const bool farmers = fields >= 1.0;
        const double staying = year_with(x, g, g.cell, n, true, g.plots.share, farmers).fed;
        const double moving = farmers ? 0.0 : year_with(x, g, g.cell, n, false, g.plots.share, false).fed;
        const double worth = std::min(staying, 1.6) - std::min(moving, 1.6) + (staying >= kPrudent ? kComfort * (1.0 - l.bent / kNoPull) : 0.0) + 0.12 * h.work / 0.43 + 0.3 * fields;
        l.stay = std::clamp(l.stay + std::clamp(worth, -kStayStep, kStayStep), 0.0, 1.0);
    }
    if (h.home == Home::Band) return;
    if (l.stay >= 0.5 && h.wintered && !flooded && g.hunger < 0.06 && h.work < 1.0) {
        const double winter = std::clamp((6.0 - y.temp_c + 9.0) / 18.0, 0.0, 1.25);
        const double more = std::min(1.0 - h.work, kBuild * (1.0 + 2.0 * l.skill)), cost = more * (1.0 + 0.65 * winter);
        if (g.stores >= (0.12 + cost) * n) {
            econ_take(g, cost * n, false);
            st.counts.built += cost * n;
            h.work += more;
        }
    } else if (l.stay < 0.35) {
        h.work *= kFallsDown;
    }
    if (h.home == Home::Camp && h.work >= 0.43) {
        h.home = Home::Village;
        write_event(x, event_of(x, What::Village, g, n));
        village_founded(x, g, g.life.year.water > g.life.year.wild ? "The water beside them feeds them all year, and every good season went into better houses and stores."
                                                                   : "Staying had come to feed them better than moving on, and every good season went into better houses and stores.");
    } else if (h.home == Home::Village && h.work < kUnmade) {
        h.home = Home::Camp;
        write_event(x, event_of(x, What::Unsettled, g, n));
        write_record(x, g, RecordKind::Moved, "The houses at " + town(g) + " are let go",
                     "The people at " + town_in(g) + " live on the move for more of each year, and no longer keep up what they built.",
                     "A year's round feeds them better than staying.", "They may build again, here or elsewhere.", g.cell);
    }
}

void dawn_gardens(Ctx &x, Group &g, const LandYield &y, const SeasonWeather &w, int sy) {
    if (sy != 3) return;
    SocietyWorld &world = x.world;
    Life &l = g.life;
    Plots &p = g.plots;
    State &st = x.s.dawn;
    const double n = g.population;
    if (p.share == 0.0 && g.way == Way::Farming) {
        l.learnt = l.skill = 1.0;
        return;
    }
    bool wild = false;
    const int crop = usable_kind(x, g, false, &wild);
    if (crop >= 0 && l.learnt < 1.0) {
        // People come to know a plant by living beside it, or by watching those who grow it.
        double more = kTending * l.stay * (wild ? 1.0 : 3.0);
        const double near = (kOwnRings + 0.4) * cell_spacing_km(world.grid(), world.radius_km());
        for (const Group &o : x.s.groups)
            if (o.id != g.id && (o.way == Way::Farming || o.plots.share > 0.1) && world.distance_km(o.cell, g.cell) <= near) { more += kShown; break; }
        l.learnt = std::min(1.0, l.learnt + more);
    }
    const double wild_hands = n * (1.0 - p.share);
    const double some = 0.1 * n;
    // What one more pair of hands brings home from the wild, as things are.
    double margin = 0.0;
    if (wild_hands > some) {
        const Country k = country_of(x, g, g.cell);
        const bool settled = lives_all_year(g), lived_in = long_here(x, g);
        const double each = way_labour(p.share > 0.0 ? p.alternative : g.way) * hands_free(g);
        const auto brings = [&](double hands) {
            const Work v = share_out(k, g, n, settled, lived_in, each * hands);
            const Reach r = reach_of(k, v, false, lived_in, each * hands);
            return gathered(r.wild * g.animals.game + r.water * g.animals.fishery + r.herd * living::herd_factor(world, g, g.cell) * g.animals.pasture,
                            each * hands * (1.0 - v.lost));
        };
        margin = (brings(wild_hands) - brings(wild_hands - some)) / some;
    }
    const double fields = crop < 0 ? 0.0 : (y.fields * kind_factor(world, g, crop, g.cell, 0) + y.floodplain * kind_factor(world, g, crop, g.cell, 1)) * g.animals.fields;
    const double each = people::kFarmLabour * culture_labour(g) * hands_free(g);
    if (p.share > 0.0) {
        const double brought = g.last_harvest / (n * p.share);
        p.last_food = g.last_harvest + p.gathered;
        p.gathered = 0.0;
        const double was = p.share;
        const bool room = (p.share + 0.02) * n * each < fields;
        if (brought < 0.85 * margin || brought < 0.6 || crop < 0) {
            p.skill *= 0.9;
            p.share = std::max(0.0, p.share * 0.8 - 0.005);
        } else {
            p.skill += 0.1 * (1.0 - p.skill);
            l.skill = std::max(l.skill, p.skill);
            const double more = std::min(kPlotStep * (1.0 + 9.0 * p.skill * p.skill), 1.0 - p.share);
            if (room && brought > 1.05 * margin && g.stores >= n * (0.12 + kClearing * more)) {
                econ_take(g, kClearing * more * n, false);
                st.counts.cleared += kClearing * more * n;
                p.share += more;
            }
        }
        if (was < 0.5 && p.share >= 0.5) {
            write_event(x, event_of(x, What::Farming, g, n));
            if (st.counts.events[static_cast<size_t>(What::Farming)] <= 3.0)
                write_record(x, g, RecordKind::Survival, "More field than forest at " + town(g),
                             "Half the work of " + town_in(g) + " now goes into the fields.",
                             "Another pair of hands in the fields brings home more than it would in ground so many already gather from.",
                             "They have a harvest to lose now, and a store to live from.", g.cell);
        }
        g.way = p.share >= 0.5 ? Way::Farming : p.alternative;
        if (p.share < 0.01) {
            p = {};
            g.last_harvest = 0.0;
            write_event(x, event_of(x, What::GardensLeft, g, n));
        } else if (p.share >= kAllFields) {
            p = {};  // farmers as the engine knows them, gathering beside their fields
            l.learnt = l.skill = 1.0;
        }
        return;
    }
    if (crop < 0 || l.learnt < 1.0 || l.stay < 0.5 || (l.skill < 0.5 && (g.survival.home == Home::Band || !g.survival.wintered))) return;
    if (y.rain_mm * w.rain + (y.river ? 160.0 : 0.0) < people::kDryFarmMinMm || fields < 0.2 * n) return;
    const double start = kFirstPlots * (1.0 + 19.0 * l.skill * l.skill);
    if (0.8 * std::min(each, fields / (start * n)) <= 1.1 * margin || g.stores < n * (0.12 + kClearing * start)) return;
    econ_take(g, kClearing * start * n, false);
    st.counts.cleared += kClearing * start * n;
    tame(x, g, crop, wild, nullptr);
    p.alternative = g.way;
    p.share = start;
    p.skill = l.skill;
    p.last_food = l.fed * n;
    g.crop = static_cast<int8_t>(crop);
    write_event(x, event_of(x, What::Gardens, g, n));
    if (st.counts.events[static_cast<size_t>(What::Gardens)] <= 3.0 || l.skill < 0.1)
        write_record(x, g, RecordKind::Survival, "The first gardens at " + town(g),
                     std::string("A few people at ") + town_in(g) + " plant " + living::kind(crop).name + " on cleared ground beside the houses.",
                     std::string(wild ? "They had lived beside the wild plant for a generation. " : "They have the seed from their own people or their neighbours. ") +
                         "The ground they gather from is hard worked, and another gatherer would bring home little.",
                     "They go on living mostly as before. The gardens will grow only while they pay.", g.cell);
}

}  // namespace detail

}  // namespace societas
