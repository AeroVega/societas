// Powers That Grow (sim/powers.h): earning that runs on with the world,
// prices by the people a power touches, and four powers at a civilization's
// scale: a great spring, a pass opened or closed, plague and blight.
#include "societas/sim/powers.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

#include "societas/sim/play.h"
#include "societas/sim/society.h"
#include "society_internal.h"

namespace societas {

using namespace detail;

// --- Prices and income -------------------------------------------------------------------------

double cost_scale(double people) {
    return std::pow(1.0 + std::max(0.0, people) / powers::kScalePeople, powers::kScaleExponent);
}

double scaled_cost(double base, double people) { return std::round(base * cost_scale(people) * 10.0) / 10.0; }

double people_within(const Society &s, SocietyWorld &world, const Vec3 &center, double radius_km) {
    double n = 0.0;
    const Vec3 c = normalize(center);
    for (const Group &g : s.groups) {
        const double km = world.distance_km(c, world.grid().center(g.cell));
        if (km >= radius_km) continue;
        n += g.population * std::min(1.0, 2.0 * (1.0 - km / radius_km));
    }
    return n;
}

Income world_income(const Society &s) {
    Income in;
    std::vector<std::pair<double, double>> fed;  // food for the year ahead, people
    fed.reserve(s.groups.size());
    double secure = 0.0;
    for (const Group &g : s.groups) {
        if (g.population <= 0.0) continue;
        fed.emplace_back(g.food_year, g.population);
        in.people += g.population;
        secure += g.population * std::min(g.well_seasons, 20) / 20.0;
    }
    if (in.people <= 0.0) {
        in.wellbeing = 0.0;
        return in;
    }
    // The worst-fed tenth of the people (by group, the last one counted in part).
    std::sort(fed.begin(), fed.end());
    const double tenth = 0.1 * in.people;
    double counted = 0.0, food = 0.0;
    for (const auto &[f, n] : fed) {
        const double take = std::min(n, tenth - counted);
        food += std::clamp(f, 0.0, 1.0) * take;
        counted += take;
        if (counted >= tenth) break;
    }
    in.poorest = counted > 0.0 ? food / counted : 1.0;
    in.secure = secure / in.people;
    in.wellbeing = powers::kIncomeFloor + (1.0 - powers::kIncomeFloor) * (0.5 * in.poorest + 0.5 * in.secure);
    in.mana = powers::kIncomeRate * std::pow(in.people / powers::kScalePeople, powers::kScaleExponent) * in.wellbeing;
    return in;
}

// --- Saves ----------------------------------------------------------------------------------------

void Spring::save(ByteWriter &w) const {
    w.put(cell);
    w.put(years);
    w.put(km3);
    w.put(record);
    w.put<uint8_t>(told ? 1 : 0);
}

bool Spring::load(ByteReader &r, int cells) {
    uint8_t t = 0;
    if (!r.get(cell) || cell < 0 || cell >= cells || !get_finite(r, years) || !get_finite(r, km3) || !(km3 > 0.0) ||
        km3 > 100.0 || !r.get(record) || !r.get(t) || t > 1)
        return false;
    told = t != 0;
    return true;
}

void Pass::save(ByteWriter &w) const {
    w.put(cell);
    w.put<uint8_t>(open ? 1 : 0);
    w.put(years);
    w.put(record);
    w.put<uint8_t>(told ? 1 : 0);
    put_ids(w, cells);
}

bool Pass::load(ByteReader &r, int n) {
    uint8_t o = 0, t = 0;
    if (!r.get(cell) || cell < 0 || cell >= n || !r.get(o) || o > 1 || !get_finite(r, years) || !r.get(record) || !r.get(t) ||
        t > 1 || !get_ids(r, cells) || cells.size() > 64)
        return false;
    for (const int32_t c : cells)
        if (c < 0 || c >= n) return false;
    open = o != 0;
    told = t != 0;
    return true;
}

const Outbreak::Case *Outbreak::case_of(int32_t group) const {
    for (const Case &c : cases)
        if (c.group == group) return &c;
    return nullptr;
}

void Outbreak::save(ByteWriter &w) const {
    w.put(id);
    w.put(static_cast<int32_t>(kind));
    w.put(origin);
    put_vec(w, center);
    w.put_string(place);
    w.put(start_years);
    w.put(end_years);
    w.put(record);
    w.put(toll);
    w.put(static_cast<uint32_t>(cases.size()));
    for (const Case &c : cases) {
        w.put(c.group);
        w.put(c.from);
        w.put(c.season);
        w.put(c.hop);
        w.put(c.people);
        w.put(c.toll);
    }
}

bool Outbreak::load(ByteReader &r) {
    int32_t k = 0;
    uint32_t n = 0;
    if (!r.get(id) || !r.get(k) || k < 0 || k > 1 || !r.get(origin) || !get_vec(r, center) || !r.get_string(place, 512) ||
        !get_finite(r, start_years) || !get_finite(r, end_years) || !r.get(record) || !get_finite(r, toll) || !r.get(n) ||
        n > 100000)
        return false;
    kind = static_cast<OutbreakKind>(k);
    cases.assign(n, Case{});
    for (Case &c : cases)
        if (!r.get(c.group) || !r.get(c.from) || !r.get(c.season) || c.season < 0 || !r.get(c.hop) || c.hop < 0 ||
            !get_finite(r, c.people) || !get_finite(r, c.toll))
            return false;
    return true;
}

void Society::save_powers(ByteWriter &w) const {
    w.put(income_year);
    w.put(income_total);
    put_ids(w, lands_reached);
    w.put(static_cast<uint32_t>(springs.size()));
    for (const Spring &sp : springs) sp.save(w);
    w.put(static_cast<uint32_t>(passes.size()));
    for (const Pass &p : passes) p.save(w);
    w.put(next_outbreak);
    w.put(static_cast<uint32_t>(outbreaks.size()));
    for (const Outbreak &o : outbreaks) o.save(w);
    w.put(static_cast<uint32_t>(spared.size()));
    for (const auto &[g, until] : spared) {
        w.put(g);
        w.put(until);
    }
}

bool Society::load_powers(ByteReader &r, int cells) {
    uint32_t n = 0;
    if (!get_finite(r, income_year) || income_year < 0.0 || !get_finite(r, income_total) || income_total < 0.0 ||
        !get_ids(r, lands_reached) || lands_reached.size() > 4096)
        return false;
    for (const int32_t c : lands_reached)
        if (c < 0 || c >= cells) return false;
    if (!r.get(n) || n > powers::kMaxSprings) return false;
    springs.assign(n, Spring{});
    for (Spring &sp : springs)
        if (!sp.load(r, cells)) return false;
    if (!r.get(n) || n > powers::kMaxPasses) return false;
    passes.assign(n, Pass{});
    for (Pass &p : passes)
        if (!p.load(r, cells)) return false;
    if (!r.get(next_outbreak) || next_outbreak < 0 || !r.get(n) || n > 64) return false;
    outbreaks.assign(n, Outbreak{});
    for (Outbreak &o : outbreaks)
        if (!o.load(r) || o.id >= next_outbreak) return false;
    if (!r.get(n) || n > 1000000) return false;
    spared.assign(n, {});
    for (auto &[g, until] : spared)
        if (!r.get(g) || !get_finite(r, until)) return false;
    return true;
}

// --- Helpers ---------------------------------------------------------------------------------------

namespace {

std::string label(const Group &g) { return g.name.empty() ? g.place : g.name; }

// The group nearest a place, within about three districts of it.
const Group *group_at(const Society &s, SocietyWorld &world, const Vec3 &at, double max_km) {
    const Group *best = nullptr;
    double best_km = max_km;
    for (const Group &g : s.groups) {
        double km = world.distance_km(at, world.grid().center(g.cell));
        for (const int32_t c : g.extent) km = std::min(km, world.distance_km(at, world.grid().center(c)));
        if (km < best_km) {
            best_km = km;
            best = &g;
        }
    }
    return best;
}

double cell_km(const SocietyWorld &world) { return std::sqrt(4.0 * kPi / world.grid().cell_count()) * world.radius_km(); }

// The passes as factors on the days to cross, the latest at a district ruling it.
std::vector<std::pair<int32_t, float>> pass_factors(const std::vector<Pass> &passes) {
    std::unordered_map<int32_t, float> at;
    std::vector<int32_t> order;
    for (const Pass &p : passes)
        for (const int32_t c : p.cells) {
            if (!at.count(c)) order.push_back(c);
            at[c] = static_cast<float>(p.open ? powers::kPassOpen : powers::kPassClosed);
        }
    std::vector<std::pair<int32_t, float>> out;
    out.reserve(order.size());
    for (const int32_t c : order) out.emplace_back(c, at[c]);
    return out;
}

double spared_until(const Society &s, int32_t group) {
    double until = -1e18;
    for (const auto &[g, t] : s.spared)
        if (g == group) until = std::max(until, t);
    return until;
}

// The links of the trade network touching each group: (other group, days).
std::unordered_map<int32_t, std::vector<std::pair<int32_t, double>>> link_map(const Society &s) {
    std::unordered_map<int32_t, std::vector<std::pair<int32_t, double>>> m;
    for (const TradeLink &l : s.links) {
        const double days = l.land + l.river + l.sea;
        m[l.a].emplace_back(l.b, days);
        m[l.b].emplace_back(l.a, days);
    }
    return m;
}

// A season's chance that a sick (or blighted) place passes it to another.
double spread_chance(double base, int hop) { return base * std::pow(powers::kHopFade, hop + 1); }
double link_chance(double days, int hop) { return spread_chance(powers::kSpreadLink * std::exp(-days / powers::kSpreadLinkDays), hop); }

// Over a sick place's whole course, the chance a season's chance comes up at least once.
double over_course(double p, int seasons) { return 1.0 - std::pow(1.0 - std::clamp(p, 0.0, 1.0), seasons); }

bool pass_ground(SocietyWorld &world, int c) {
    return world.land(c).land && (world.height_m(c) > 600.0 || world.slope_m_per_km(c) > 12.0);
}

}  // namespace

namespace detail {

double plague_crowding(const Group &g) {
    if (g.survival.mobile()) return 0.6;
    switch (g.rank) {
        case static_cast<int32_t>(SettlementLevel::Town): return 1.3;
        case static_cast<int32_t>(SettlementLevel::City): return 1.6;
        case static_cast<int32_t>(SettlementLevel::GreatCity): return 1.8;
        default: return 1.0;
    }
}

}  // namespace detail

double blight_loss(const Society &s, const Group &g, int64_t season) {
    if (s.outbreaks.empty() || g.way != Way::Farming) return 0.0;
    for (const Outbreak &o : s.outbreaks) {
        if (o.kind != OutbreakKind::Blight) continue;
        if (const Outbreak::Case *c = o.case_of(g.id))
            if (season >= c->season && season < c->season + powers::kBlightSeasons) return powers::kBlightLoss;
    }
    return 0.0;
}

void sync_powers(const Society &s, SocietyWorld &world) {
    std::vector<std::pair<int32_t, double>> springs;
    for (const Spring &sp : s.springs) springs.emplace_back(sp.cell, sp.km3);
    world.set_springs(springs);
    world.set_passes(pass_factors(s.passes));
}

// --- Plans ---------------------------------------------------------------------------------------

namespace {

PowerPlan plan_spring(const Society &s, SocietyWorld &world, PowerPlan pv) {
    const int c = pv.cell;
    const LandYield &y = world.land(c);
    const Drainage &d = world.drainage();
    pv.name = "A great spring";
    if (!y.land || d.lake[c]) {
        pv.reason = "A spring must rise on dry land.";
        return pv;
    }
    if (d.flow_km3[c] > powers::kSpringStreamKm3) {
        pv.reason = "A river already runs here; a spring matters where there is at most a stream.";
        return pv;
    }
    if (y.rain_mm >= powers::kSpringDryMm) {
        pv.reason = "The land here is not dry: " + thousands(y.rain_mm) + " mm of rain a year. A spring matters where the rain is under " +
                    thousands(powers::kSpringDryMm) + " mm.";
        return pv;
    }
    if (s.springs.size() >= powers::kMaxSprings) {
        pv.reason = "The deep water has given all it can: " + thousands(static_cast<double>(powers::kMaxSprings)) + " great springs already rise.";
        return pv;
    }
    for (const Spring &sp : s.springs)
        if (world.distance_km(c, sp.cell) < 2.5 * cell_km(world)) {
            pv.reason = "A great spring already rises here.";
            return pv;
        }
    const FlowChange fc = route_extra(d, {{c, powers::kSpringKm3}});
    pv.cells = fc.cells;
    std::unordered_map<int32_t, double> extra;
    for (size_t i = 0; i < fc.cells.size(); ++i) extra[fc.cells[i]] = fc.km3[i];
    double room = 0.0, course_km = 0.0;
    int steps = 0;
    for (const int32_t k : fc.cells) {
        const LandYield &b = world.land(k);
        if (!b.land) break;
        LandYield a = world.yield_with_flow(k, d.flow_km3[k] + extra[k]);
        a.fields *= (1.0 - world.spring_draw_with(k, c)) / std::max(1e-6, 1.0 - world.spring_draw(k));
        room += std::max(0.0, a.farm() - b.farm());
        ++steps;
    }
    course_km = steps * 1.07 * cell_km(world);
    // Who it reaches: villages on its course gain; villages near it off the course lose dry fields' water.
    double gain_people = 0.0, lose_people_n = 0.0;
    for (const Group &g : s.groups) {
        const double km = world.distance_km(c, g.cell);
        const bool course = extra.count(g.cell) != 0;
        if (!course && km >= powers::kSpringDrawKm) continue;
        const LandYield &b = world.land(g.cell);
        LandYield a = course ? world.yield_with_flow(g.cell, d.flow_km3[g.cell] + extra[g.cell]) : b;
        a.fields *= (1.0 - world.spring_draw_with(g.cell, c)) / std::max(1e-6, 1.0 - world.spring_draw(g.cell));
        PowerPlan::Effect fx;
        fx.group = g.id;
        fx.place = label(g);
        fx.people = g.population;
        fx.before = b.for_way(g.way);
        fx.after = a.for_way(g.way);
        if (std::fabs(fx.after - fx.before) < 0.5) continue;
        fx.loses = fx.after < fx.before;
        (fx.loses ? lose_people_n : gain_people) += g.population;
        pv.effects.push_back(fx);
    }
    std::sort(pv.effects.begin(), pv.effects.end(), [](const auto &a, const auto &b) {
        return std::fabs(a.after - a.before) > std::fabs(b.after - b.before);
    });
    pv.people = gain_people + lose_people_n;
    pv.base_cost = powers::kSpringCost;
    pv.cost = scaled_cost(pv.base_cost, pv.people);
    pv.radius_km = powers::kSpringDrawKm;
    pv.name = "A great spring at " + world.place_of(c);
    pv.summary = "Deep water would rise here, about " + thousands(powers::kSpringKm3 * 1e9 / 3.156e7) + " m3 a second, and run " +
                 thousands(std::round(course_km / 10.0) * 10.0) + " km" + (fc.cells.empty() ? "" : " down to the sea or a lake") +
                 ". Along it, land for about " + people_words(room) + " more.";
    int losers = 0;
    for (const auto &fx : pv.effects) losers += fx.loses ? 1 : 0;
    if (losers > 0)
        pv.summary += " The wells of " + thousands(static_cast<double>(losers)) + (losers == 1 ? " village" : " villages") + " within " +
                      thousands(powers::kSpringDrawKm) + " km would fall: their dry fields get less water.";
    else
        pv.summary += " The dry land around it would find its wells lower; no village there now.";
    pv.valid = true;
    return pv;
}

PowerPlan plan_pass(const Society &s, SocietyWorld &world, PowerPlan pv) {
    const int c = pv.cell;
    pv.name = pv.open ? "Open a pass" : "Close a pass";
    if (!pass_ground(world, c)) {
        pv.reason = "Passes are in high or rough country; this district is " + thousands(std::max(0.0, world.height_m(c))) +
                    " m up and gentle.";
        return pv;
    }
    const double days = world.travel(c);
    if (pv.open && days < powers::kPassMinDays) {
        pv.reason = "The way here is already easy: " + societas::counted(days, "day") + " to cross. A pass matters where it takes " +
                    thousands(powers::kPassMinDays) + " or more.";
        return pv;
    }
    const std::vector<std::pair<int32_t, float>> before = world.passes();
    for (const auto &[cell, f] : before)
        if (cell == c && (f < 1.0f) == pv.open) {
            pv.reason = pv.open ? "A pass is already open here." : "This pass is already closed.";
            return pv;
        }
    if (pv.open && s.passes.size() >= powers::kMaxPasses) {
        pv.reason = "The mountains have given all the passes they will.";
        return pv;
    }
    pv.cells.push_back(c);
    for (int e = world.grid().neighbor_begin(c); e < world.grid().neighbor_end(c); ++e) {
        const int k = world.grid().neighbor(e);
        if (world.land(k).land && pass_ground(world, k)) pv.cells.push_back(k);
    }
    // The villages near it, and their way to the pass now and then.
    std::vector<const Group *> near;
    for (const Group &g : s.groups)
        if (world.distance_km(c, g.cell) < powers::kPassReachKm) near.push_back(&g);
    std::sort(near.begin(), near.end(), [](const Group *a, const Group *b) { return a->population > b->population; });
    if (near.size() > 10) near.resize(10);
    const double inf = std::numeric_limits<double>::infinity();
    std::vector<double> c0(near.size(), inf), c1(near.size(), inf);
    world.search({c}, 90.0);
    for (size_t i = 0; i < near.size(); ++i) c0[i] = world.searched_cost(near[i]->cell);
    std::vector<std::pair<int32_t, float>> after = before;
    for (const int32_t k : pv.cells) after.emplace_back(k, static_cast<float>(pv.open ? powers::kPassOpen : powers::kPassClosed));
    world.set_passes(after);
    world.search({c}, 90.0);
    for (size_t i = 0; i < near.size(); ++i) c1[i] = world.searched_cost(near[i]->cell);
    // The pairs whose way through the pass changes most, then their real way, now and after.
    struct Pair {
        size_t a, b;
        double change;
    };
    std::vector<Pair> pairs;
    for (size_t i = 0; i < near.size(); ++i)
        for (size_t j = i + 1; j < near.size(); ++j) {
            if (!std::isfinite(c0[i] + c0[j]) && !std::isfinite(c1[i] + c1[j])) continue;
            if (near[i]->people == near[j]->people && world.distance_km(near[i]->cell, near[j]->cell) < 60.0) continue;
            const double t0 = std::isfinite(c0[i] + c0[j]) ? c0[i] + c0[j] : 200.0;
            const double t1 = std::isfinite(c1[i] + c1[j]) ? c1[i] + c1[j] : 200.0;
            if (std::fabs(t0 - t1) > 0.5) pairs.push_back({i, j, std::fabs(t0 - t1)});
        }
    std::sort(pairs.begin(), pairs.end(), [](const Pair &a, const Pair &b) { return a.change > b.change; });
    if (pairs.size() > 3) pairs.resize(3);
    std::vector<double> way_after(pairs.size(), -1.0), way_before(pairs.size(), -1.0);
    for (size_t i = 0; i < pairs.size(); ++i) way_after[i] = world.land_way(near[pairs[i].a]->cell, near[pairs[i].b]->cell).days;
    world.set_passes(before);
    const double cross_now = world.travel(c);
    for (size_t i = 0; i < pairs.size(); ++i) way_before[i] = world.land_way(near[pairs[i].a]->cell, near[pairs[i].b]->cell).days;
    double touched = 0.0;
    std::vector<int32_t> counted;
    for (size_t i = 0; i < pairs.size(); ++i) {
        const double b = way_before[i], a = way_after[i];
        if (std::fabs((a < 0 ? 999.0 : a) - (b < 0 ? 999.0 : b)) < 0.5) continue;
        const Group &ga = *near[pairs[i].a], &gb = *near[pairs[i].b];
        PowerPlan::Effect fx;
        fx.group = ga.id;
        fx.place = label(ga) + " and " + label(gb);
        fx.people = ga.population + gb.population;
        fx.before = b;
        fx.after = a;
        fx.loses = a < 0.0 || (b >= 0.0 && a > b);
        auto words = [](double d) { return d < 0.0 ? std::string("no way within 80 days") : societas::counted(d, "day"); };
        fx.note = "The way between " + label(ga) + " and " + label(gb) + ": " + words(b) + " now, " + words(a) + " after.";
        pv.effects.push_back(fx);
        for (const Group *g : {&ga, &gb})
            if (std::find(counted.begin(), counted.end(), g->id) == counted.end()) {
                counted.push_back(g->id);
                touched += g->population;
            }
    }
    pv.people = touched + people_within(s, world, pv.center, 2.0 * cell_km(world));
    pv.base_cost = powers::kPassCost;
    pv.cost = scaled_cost(pv.base_cost, pv.people);
    pv.radius_km = 1.5 * cell_km(world);
    pv.name = std::string(pv.open ? "A pass opened at " : "A pass closed at ") + world.place_of(c);
    const double factor = pv.open ? powers::kPassOpen : powers::kPassClosed;
    pv.summary = std::string(pv.open ? "A rockfall cleared: " : "A rockfall brought down: ") + "crossing these " +
                 societas::counted(static_cast<double>(pv.cells.size()), "district") + " would take " + societas::counted(cross_now, "day") + " now, about " +
                 thousands(std::max(0.25, cross_now * factor)) + " after.";
    if (pv.effects.empty())
        pv.summary += pv.open ? " No two villages would find a shorter way yet; whoever comes later will."
                              : " No village's way runs through it now.";
    else
        pv.summary += pv.open ? " Traders, settlers and raiders alike will use what it opens." : " Trade and travel through it would go round, or stop.";
    pv.valid = true;
    return pv;
}

PowerPlan plan_outbreak(const Society &s, SocietyWorld &world, PowerPlan pv, OutbreakKind kind, double now) {
    const bool plague = kind == OutbreakKind::Plague;
    pv.name = plague ? "Plague" : "Blight";
    const Group *g = group_at(s, world, pv.center, 3.0 * cell_km(world));
    if (!g) {
        pv.reason = "No village here: point at a place where people live.";
        return pv;
    }
    if (!plague && g->way != Way::Farming) {
        pv.reason = sentence(label(*g)) + " does not live from fields; a blight takes only crops.";
        return pv;
    }
    for (const Outbreak &o : s.outbreaks)
        if (o.active() && o.kind == kind) {
            pv.reason = std::string(plague ? "A plague" : "A blight") + " is already running its course, from " + o.place + ".";
            return pv;
        }
    if (plague && spared_until(s, g->id) > now) {
        pv.reason = sentence(label(*g)) + " came through a plague not long ago; its people are spared another for now.";
        return pv;
    }
    pv.cell = g->cell;
    pv.center = world.grid().center(g->cell);
    pv.radius_km = powers::kNearKm;
    pv.people = g->population;
    pv.base_cost = plague ? powers::kPlagueCost : powers::kBlightCost;
    pv.cost = scaled_cost(pv.base_cost, pv.people);
    pv.name = std::string(plague ? "A plague at " : "A blight at ") + label(*g);
    // The first place, then where it may be carried in its first course.
    double first_toll = 0.0;
    {
        PowerPlan::Effect fx;
        fx.group = g->id;
        fx.place = label(*g);
        fx.people = g->population;
        fx.loses = true;
        fx.before = g->population;
        if (plague) {
            double share = 0.0;
            for (const double d : powers::kPlagueDeaths) share += d;
            first_toll = g->population * std::min(0.9, share * plague_crowding(*g));
            fx.after = g->population - first_toll;
        } else {
            first_toll = powers::kBlightLoss * normal_food(world, *g) * 0.5 * powers::kBlightSeasons / people::kSeasons;
            fx.before = normal_food(world, *g);
            fx.after = fx.before * (1.0 - powers::kBlightLoss);
        }
        pv.effects.push_back(fx);
    }
    // Where it may go, step by step as the season's spread does (seasonal_outbreaks):
    // from each place it may reach to its links and near neighbours, weaker at each
    // step, no further than kMaxHops. A place's chance: that any of the places
    // before it passes it on. The first step is listed; all of them are priced and
    // counted in the expected toll. (Measured on the planetwide save: counting the
    // first step alone promised 10,000 dead where 94,000 died, in 108 places.)
    const int seasons = plague ? powers::kSickSeasons : powers::kBlightSeasons;
    const auto links = link_map(s);
    auto open_to = [&](const Group &k) {
        return k.population > 0.0 && (plague ? spared_until(s, k.id) <= now : k.way == Way::Farming);
    };
    std::unordered_map<int32_t, double> reached{{g->id, 1.0}};
    std::vector<std::pair<int32_t, double>> layer{{g->id, 1.0}};
    std::vector<std::pair<double, const Group *>> next;  // the first step, for the list
    for (int hop = 0; hop < powers::kMaxHops && !layer.empty(); ++hop) {
        std::unordered_map<int32_t, double> miss;  // the chance none passes it on
        const double near_q = over_course(spread_chance(powers::kSpreadNear, hop), seasons);
        for (const auto &[src, ps] : layer) {
            const Group *from = s.group(src);
            if (!from) continue;
            auto pass_on = [&](int32_t other, double q) {
                if (reached.count(other)) return;
                const Group *k = s.group(other);
                if (!k || !open_to(*k)) return;
                auto [it, fresh] = miss.emplace(other, 1.0);
                it->second *= 1.0 - ps * q;
            };
            if (auto it = links.find(src); it != links.end())
                for (const auto &[other, days] : it->second) pass_on(other, over_course(link_chance(days, hop), seasons));
            for (const Group &k : s.groups)
                if (k.id != src && world.distance_km(from->cell, k.cell) < powers::kNearKm) pass_on(k.id, near_q);
        }
        layer.clear();
        for (const auto &[id, m] : miss) {
            const double p = 1.0 - m;
            if (p < 0.005) continue;
            layer.emplace_back(id, p);
            reached[id] = p;
            if (hop == 0) next.emplace_back(p, s.group(id));
        }
        std::sort(layer.begin(), layer.end());
    }
    std::sort(next.begin(), next.end(), [](const auto &a, const auto &b) { return a.first > b.first || (a.first == b.first && a.second->id < b.second->id); });
    double share = 0.0;
    for (const double d : powers::kPlagueDeaths) share += d;
    double at_risk = 0.0, expected = first_toll, places = 1.0;
    for (const auto &[id, p] : reached) {
        if (id == g->id) continue;
        const Group *k = s.group(id);
        places += p;
        at_risk += p * k->population;
        expected += p * (plague ? k->population * std::min(0.9, share * plague_crowding(*k))
                                : powers::kBlightLoss * normal_food(world, *k) * 0.5 * powers::kBlightSeasons / people::kSeasons);
    }
    pv.people = g->population + at_risk;
    pv.cost = scaled_cost(pv.base_cost, pv.people);
    for (size_t i = 0; i < next.size() && i < 6; ++i) {
        PowerPlan::Effect fx;
        fx.group = next[i].second->id;
        fx.place = label(*next[i].second);
        fx.people = next[i].second->population;
        fx.chance = next[i].first;
        fx.loses = true;
        fx.before = fx.after = fx.people;
        pv.effects.push_back(fx);
    }
    if (plague)
        pv.summary = "About " + people_words(first_toll) + " would die in " + label(*g) +
                     (plague_crowding(*g) > 1.05 ? " (crowded places suffer most)" : "") + "; with the places it may reach (about " +
                     thousands(std::round(places)) + "), about " + people_words(expected) + " in all.";
    else
        pv.summary = "Its farmers would lose " + pct(powers::kBlightLoss) + " of their crop for " +
                     thousands(static_cast<double>(powers::kBlightSeasons)) + " seasons: about " + people_words(first_toll) +
                     "'s food for a year; with the farms it may reach (about " + thousands(std::round(places)) + "), about " +
                     people_words(expected) + "'s.";
    if (next.empty())
        pv.summary += std::string(" It has no trade and no near neighbours to carry it to.");
    else {
        pv.summary += " It may be carried to ";
        for (size_t i = 0; i < next.size() && i < 3; ++i)
            pv.summary += (i ? (i + 1 == std::min<size_t>(next.size(), 3) ? " and " : ", ") : "") + label(*next[i].second) + " (" +
                          pct(next[i].first) + ")";
        pv.summary += ", weaker at each step and no more than " + thousands(static_cast<double>(powers::kMaxHops)) + " steps out.";
        // Spared: a neighbour or partner with little chance.
        for (auto it = next.rbegin(); it != next.rend(); ++it)
            if (it->first < 0.15) {
                pv.summary += " " + sentence(label(*it->second)) + " would most likely be spared.";
                break;
            }
    }
    pv.valid = true;
    return pv;
}

}  // namespace

PowerPlan plan_power(const Society &s, SocietyWorld &world, int tool, const Vec3 &where, bool open, double now) {
    PowerPlan pv;
    pv.tool = tool;
    pv.open = open;
    if (!world.ready() || tool < powers::kSpringTool || tool > powers::kLastTool) return pv;
    pv.center = normalize(where);
    pv.cell = world.grid().cell_at(pv.center);
    const PlayerTool kinds[] = {PlayerTool::Spring, PlayerTool::Pass, PlayerTool::Plague, PlayerTool::Blight, PlayerTool::Spread};
    pv.reason = out_of_reach(s, world, kinds[tool - powers::kSpringTool], pv.center);
    if (!pv.reason.empty()) return pv;
    switch (tool) {
        case powers::kSpringTool: pv = plan_spring(s, world, pv); break;
        case powers::kPassTool: pv = plan_pass(s, world, pv); break;
        case powers::kPlagueTool: pv = plan_outbreak(s, world, pv, OutbreakKind::Plague, now); break;
        case powers::kSpreadTool: pv = living::plan_spread(s, world, pv, open); break;
        default: pv = plan_outbreak(s, world, pv, OutbreakKind::Blight, now); break;
    }
    pv.affordable = pv.valid && s.can_pay(pv.cost);
    return pv;
}

bool use_power(Society &s, SocietyWorld &world, const Species &species, const PowerPlan &plan, double now) {
    (void)species;
    if (!plan.valid || !s.can_pay(plan.cost) || plan.cell < 0) return false;
    const double taken = s.pay(plan.cost);
    RecordEntry rec;
    rec.years = now;
    rec.kind = RecordKind::Intervention;
    rec.title = plan.name;
    rec.has_place = true;
    rec.place = plan.center;
    rec.cause = "Your choice.";
    const std::string paid = " (" + paid_words(s, taken) + ").";
    double people_n = 0.0;
    for (const auto &fx : plan.effects) people_n += fx.people;
    rec.has_before = true;
    rec.before_people = plan.tool == powers::kPlagueTool || plan.tool == powers::kBlightTool ? plan.effects.front().people : people_n;
    switch (plan.tool) {
        case powers::kSpreadTool: {
            // Living Resources: a new wild range where it landed (sim/living.h).
            if (plan.kind < 0 || plan.source < 0 || static_cast<size_t>(plan.source) >= s.living.ranges.size()) {
                s.mana += taken;
                return false;
            }
            const living::Kind &kd = living::kind(plan.kind);
            rec.text = std::string("You let the wild ") + kd.name + " into " + world.place_of(plan.cell) + paid + " " + plan.summary;
            rec.next = "In " + thousands(living::kFollowYears) + " years: who keeps it.";
            rec.open = true;
            living::Range r;
            r.kind = plan.kind;
            r.cell = plan.cell;
            r.radius_km = static_cast<float>(living::kSpreadRadiusKm);
            r.years = static_cast<float>(now);
            r.from = plan.source;
            r.living_before = living::living_by(s, world, r);
            r.record = s.add(rec).id;
            s.living.ranges.push_back(r);
            break;
        }
        case powers::kSpringTool: {
            rec.text = "You raised a great spring at " + world.place_of(plan.cell) + paid + " " + plan.summary;
            rec.next = "In " + thousands(powers::kFollowYears) + " years: who lives along its water.";
            rec.open = true;
            Spring sp;
            sp.cell = plan.cell;
            sp.years = now;
            sp.record = s.add(rec).id;
            s.springs.push_back(sp);
            break;
        }
        case powers::kPassTool: {
            rec.text = std::string(plan.open ? "You opened a pass at " : "You closed a pass at ") + world.place_of(plan.cell) + paid + " " +
                       plan.summary;
            for (const auto &fx : plan.effects)
                if (!fx.note.empty()) tell(rec.text, " " + fx.note);
            rec.next = "In " + thousands(powers::kFollowYears) + " years: who travels through it.";
            rec.open = true;
            Pass p;
            p.cell = plan.cell;
            p.open = plan.open;
            p.years = now;
            p.cells = plan.cells;
            p.record = s.add(rec).id;
            s.passes.push_back(p);
            if (s.passes.size() > powers::kMaxPasses) s.passes.erase(s.passes.begin());
            break;
        }
        default: {
            const bool plague = plan.tool == powers::kPlagueTool;
            const Group *g = group_at(s, world, plan.center, 0.5 * cell_km(world) + 1.0);
            if (!g) {
                s.mana += taken;
                return false;
            }
            rec.text = std::string(plague ? "You brought a plague on " : "You brought a blight on the fields of ") + label(*g) + paid + " " +
                       plan.summary;
            rec.next = plague ? "It will be carried along its trade and to its neighbours, weaker at each step, until it runs out."
                              : "It will be carried to farms near by and along trade, until it runs out.";
            rec.open = true;
            Outbreak o;
            o.id = s.next_outbreak++;
            o.kind = plague ? OutbreakKind::Plague : OutbreakKind::Blight;
            o.origin = g->id;
            o.center = world.grid().center(g->cell);
            o.place = label(*g);
            o.start_years = now;
            o.cases.push_back({g->id, -1, s.season, 0, g->population, 0.0});
            o.record = s.add(rec).id;
            // Keep the running ones and the latest few that ended.
            s.outbreaks.push_back(o);
            while (s.outbreaks.size() > 16) {
                auto old = std::find_if(s.outbreaks.begin(), s.outbreaks.end(), [](const Outbreak &x) { return !x.active(); });
                if (old == s.outbreaks.end()) break;
                s.outbreaks.erase(old);
            }
            break;
        }
    }
    return true;
}

// --- Each season --------------------------------------------------------------------------------

namespace detail {

namespace {

void tell_outbreak(Ctx &x, Outbreak &o, bool over) {
    Society &s = x.s;
    RecordEntry *e = s.entry(o.record);
    if (!e) return;
    const bool plague = o.kind == OutbreakKind::Plague;
    std::vector<const Outbreak::Case *> worst;
    for (const auto &c : o.cases) worst.push_back(&c);
    std::sort(worst.begin(), worst.end(), [](const auto *a, const auto *b) { return a->toll > b->toll; });
    std::string where;
    for (size_t i = 0; i < worst.size() && i < 4; ++i) {
        const Group *g = s.group(worst[i]->group);
        where += (i ? ", " : "") + (g ? label(*g) : std::string("a place since gone"));
    }
    if (worst.size() > 4) where += " and " + thousands(static_cast<double>(worst.size() - 4)) + " more";
    const std::string toll = plague ? people_words(o.toll) + " dead" : people_words(o.toll) + "'s food for a year lost";
    e->effect = std::string(over ? "It has run its course: " : "So far: ") + toll + " in " +
                thousands(static_cast<double>(o.cases.size())) + (o.cases.size() == 1 ? " place" : " places") + " (" + where + ").";
    if (over && plague) e->effect += " Those it struck are spared another plague for a lifetime.";
    e->has_after = true;
    double people_n = 0.0;
    if (const Group *g = s.group(o.origin)) people_n = g->population;
    e->after_people = people_n;
    e->updated_years = x.now;
    if (over) e->open = false;
}

}  // namespace

void seasonal_outbreaks(Ctx &x) {
    Society &s = x.s;
    bool any = false;
    for (const Outbreak &o : s.outbreaks) any = any || o.active();
    if (!any) return;
    SocietyWorld &world = x.world;
    const auto links = link_map(s);
    const int sy = s.season_of_year();
    for (Outbreak &o : s.outbreaks) {
        if (!o.active()) continue;
        const bool plague = o.kind == OutbreakKind::Plague;
        const int seasons = plague ? powers::kSickSeasons : powers::kBlightSeasons;
        std::vector<Outbreak::Case> fresh;
        auto taken = [&](int32_t id) {
            if (o.case_of(id)) return true;
            for (const auto &c : fresh)
                if (c.group == id) return true;
            return false;
        };
        bool sick_next = false;
        for (size_t i = 0; i < o.cases.size(); ++i) {
            Outbreak::Case &c = o.cases[i];
            const int64_t k = s.season - c.season;
            if (k < 0) {
                sick_next = true;
                continue;
            }
            if (k >= seasons) continue;
            if (k + 1 < seasons) sick_next = true;
            Group *g = s.group(c.group);
            if (!g) continue;
            // The toll.
            if (plague) {
                double dead = g->population * powers::kPlagueDeaths[k] * plague_crowding(*g);
                dead = std::clamp(dead, 0.0, std::max(0.0, g->population - people::kMinGroup));
                g->population -= dead;
                lose_people(s, *g, dead, 0.0);
                c.toll += dead;
                o.toll += dead;
            } else if (sy <= people::kHarvestSeason) {
                const double lost = powers::kBlightLoss * normal_food(world, *g) / 3.0;
                c.toll += lost;
                o.toll += lost;
            }
            // The spread: along its links, and to near neighbours, no further than kMaxHops.
            const int hop = c.hop;
            if (hop >= powers::kMaxHops) continue;
            auto roll = [&](int32_t other, double p) {
                if (taken(other)) return;
                const Group *t = s.group(other);
                if (!t || (!plague && t->way != Way::Farming) || (plague && spared_until(s, other) > x.now)) return;
                const double u = unit(key_of(world.seed() ^ 0x0B5EA4ull, static_cast<uint64_t>(o.id) << 32 | static_cast<uint32_t>(s.season),
                                             static_cast<uint64_t>(c.group), static_cast<uint64_t>(other)));
                if (u < p) fresh.push_back({other, c.group, s.season + 1, hop + 1, t->population, 0.0});
            };
            if (auto it = links.find(c.group); it != links.end())
                for (const auto &[other, days] : it->second) roll(other, link_chance(days, hop));
            const double near_p = spread_chance(powers::kSpreadNear, hop);
            for (const Group &t : s.groups)
                if (t.id != c.group && world.distance_km(g->cell, t.cell) < powers::kNearKm) roll(t.id, near_p);
        }
        if (!fresh.empty()) sick_next = true;
        o.cases.insert(o.cases.end(), fresh.begin(), fresh.end());
        if (!sick_next) {
            o.end_years = x.now;
            if (plague)
                for (const auto &c : o.cases) s.spared.emplace_back(c.group, x.now + powers::kSparedYears);
        }
        tell_outbreak(x, o, !sick_next);
    }
}

void season_powers(Ctx &x, bool harvest) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    if (s.groups.empty()) return;
    // Towns and cities: the first of each rank.
    const Group *best = nullptr;
    for (const Group &g : s.groups)
        if (!best || g.best_rank > best->best_rank) best = &g;
    if (best) {
        const struct {
            uint32_t bit;
            SettlementLevel rank;
            const char *what;
        } ranks[] = {{kEarnedTown, SettlementLevel::Town, "a town"},
                     {kEarnedCity, SettlementLevel::City, "a city"},
                     {kEarnedGreatCity, SettlementLevel::GreatCity, "a great city"}};
        for (const auto &r : ranks)
            if (best->best_rank >= static_cast<int32_t>(r.rank) && !(s.earned & r.bit)) {
                const Vec3 at = world.grid().center(best->cell);
                award(x, r.bit, sentence(label(*best)) + " has become " + r.what + ": a place others come to.", &at);
            }
    }
    if (!harvest) return;
    // New lands: a landmass of continental size reached for the first time.
    if (s.lands_reached.empty()) s.lands_reached.push_back(world.grid().cell_at(world.home()));
    for (const Group &g : s.groups) {
        const int32_t land = world.landmass(g.cell);
        if (land < 0) continue;
        bool known = false;
        for (const int32_t c : s.lands_reached) known = known || world.landmass(c) == land;
        if (known) continue;
        s.lands_reached.push_back(g.cell);
        if (world.landmass_km2(land) < powers::kNewLandKm2) continue;
        const double got = std::round(powers::kNewLandMana * s.mana_scale * 10.0) / 10.0;
        s.mana += got;
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Mana;
        e.title = "Mana +" + mana_text(got) + ": a new land";
        e.text = sentence(who(x, g.people)) + " have reached a new land: " + label(g) + ", on land of " +
                 thousands(std::round(world.landmass_km2(land) / 1e5) * 1e5) + " km2 no people knew.";
        e.cause = "History gives you mana: moments the people will remember and retell." + std::string(s.mana_scale > 1.005 ? " Your hard start raises it." : "");
        e.has_place = true;
        e.place = world.grid().center(g.cell);
        s.add(e);
        news::Event ev;
        ev.kind = kInterruptMana;
        ev.text = e.title;
        ev.has_place = true;
        ev.place = e.place;
        ev.group_id = g.id;
        ev.people_id = g.people;
        ev.people = g.population;
        ev.place_name = label(g);
        ev.first = news::FirstScope::Landmass;
        notify_event(x, std::move(ev));
    }
    // The year's income, from how well the world is doing.
    const Income in = world_income(s);
    const double got = in.mana * s.mana_scale;
    const int32_t century = static_cast<int32_t>(std::floor(x.now / 100.0));
    const int32_t century_before = static_cast<int32_t>(std::floor((x.now - s.season_years * people::kSeasons) / 100.0));
    s.mana += got;
    s.income_year = got;
    s.income_total += got;
    if (century != century_before && s.income_total > 0.0) {
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Mana;
        e.title = "Mana from a world that does well: " + mana_text(std::round(got * 10.0) / 10.0) + " a year";
        e.text = "Each year brings mana by how many people the world holds (" + people_words(in.people) + "), how well its poorest tenth eat (" +
                 months_words(in.poorest) + " ahead) and how secure food has been (" + pct(in.secure) + "). " +
                 mana_text(std::round(s.income_total)) + " so far.";
        e.cause = "A world that does well for everyone, not one that suffers, pays.";
        s.add(e);
    }
    s.spared.erase(std::remove_if(s.spared.begin(), s.spared.end(), [&](const auto &p) { return p.second <= x.now; }), s.spared.end());
    // What came of the springs and the passes.
    for (Spring &sp : s.springs) {
        if (sp.told || x.now - sp.years < powers::kFollowYears) continue;
        sp.told = true;
        RecordEntry *e = s.entry(sp.record);
        const FlowChange fc = route_extra(world.drainage(), {{sp.cell, sp.km3}});
        int villages = 0;
        double people_n = 0.0;
        for (const Group &g : s.groups)
            if (fc.at(g.cell) > 0.0 || g.cell == sp.cell) {
                ++villages;
                people_n += g.population;
            }
        if (!e) continue;
        e->effect = thousands(powers::kFollowYears) + " years on: " +
                    (villages ? thousands(static_cast<double>(villages)) + (villages == 1 ? " village lives" : " villages live") +
                                    " along its water, " + people_words(people_n) + "."
                              : std::string("no one has settled along its water yet."));
        e->has_after = true;
        e->after_people = people_n;
        e->open = false;
        e->updated_years = x.now;
    }
    for (Pass &p : s.passes) {
        if (p.told || x.now - p.years < powers::kFollowYears) continue;
        p.told = true;
        RecordEntry *e = s.entry(p.record);
        int crossing = 0;
        std::vector<int32_t> peoples;
        for (const TradeLink &l : s.links) {
            bool through = false;
            for (const int32_t c : l.path) through = through || std::find(p.cells.begin(), p.cells.end(), c) != p.cells.end();
            if (!through) continue;
            ++crossing;
            for (const int32_t id : {l.a, l.b})
                if (const Group *g = s.group(id))
                    if (std::find(peoples.begin(), peoples.end(), g->people) == peoples.end()) peoples.push_back(g->people);
        }
        if (!e) continue;
        e->effect = thousands(powers::kFollowYears) + " years on: " +
                    (crossing ? thousands(static_cast<double>(crossing)) + (crossing == 1 ? " trade link crosses" : " trade links cross") +
                                    " it, between " + thousands(static_cast<double>(peoples.size())) + (peoples.size() == 1 ? " people." : " peoples.")
                              : std::string(p.open ? "no trade crosses it yet." : "no trade crosses it."));
        e->open = false;
        e->updated_years = x.now;
    }
}

}  // namespace detail

}  // namespace societas
