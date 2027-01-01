// The river tool (sprint 7): see sim/river_tool.h.
#include "societas/sim/river_tool.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "societas/sim/society.h"
#include "society_internal.h"

namespace societas {

using namespace detail;

void RiverMove::save(ByteWriter &w) const {
    w.put(id);
    w.put(years);
    w.put(record);
    w.put(from);
    w.put(target);
    w.put(flow_km3);
    put_ids(w, dried);
    put_ids(w, watered);
    put_ids(w, losers);
    put_ids(w, gainers);
}

bool RiverMove::load(ByteReader &r, int cells) {
    if (!r.get(id) || !get_finite(r, years) || !r.get(record) || !r.get(from) || !r.get(target) ||
        !get_finite(r, flow_km3) || !get_ids(r, dried) || !get_ids(r, watered) || !get_ids(r, losers) ||
        !get_ids(r, gainers))
        return false;
    for (const int32_t c : dried)
        if (c < 0 || c >= cells) return false;
    for (const int32_t c : watered)
        if (c < 0 || c >= cells) return false;
    return from >= 0 && from < cells && target >= 0 && target < cells;
}

namespace {

int32_t next_cell(const Drainage &d, const std::vector<Diversion> &over, int32_t c) {
    for (const Diversion &v : over)
        if (v.cell == c) return v.to;
    return d.receiver[c];
}

// The most a cell's land feeds by any way of life (once they sow).
double best_food(const LandYield &y) { return std::max({y.farm(), y.herding(), y.forage}); }

std::string years_words(double years) {
    const double y = std::max(1.0, std::round(years));
    return y < 1.5 ? "a year" : thousands(y) + " years";
}

}  // namespace

RiverPlan plan_river(const Society &s, SocietyWorld &world, const Vec3 &where) {
    RiverPlan p;
    p.cost = rivers::kCost;
    p.affordable = s.can_pay(p.cost);
    if (!world.ready()) {
        p.reason = "The world is not ready.";
        return p;
    }
    const HexGrid &g = world.grid();
    const Drainage &d = world.drainage();
    const int t = g.cell_at(normalize(where));
    p.target = t;
    if (!d.land[t] || d.lake[t]) {
        p.reason = "Point at land beside a river: the river would run through the place you point at.";
        return p;
    }
    if (d.flow_km3[t] >= rivers::kMinFlowKm3) {
        p.reason = "A river already runs here. Point at the land beside it, where you want it to go.";
        return p;
    }
    if (const std::string far = out_of_reach(s, world, PlayerTool::MoveRiver, g.center(t)); !far.empty()) {
        p.reason = far;
        return p;
    }
    // The nearest river big enough, within reach.
    const std::vector<int32_t> near = world.rings(t, rivers::kReachCells);
    int r = -1;
    double best = 1e18;
    for (size_t i = 1; i < near.size(); ++i) {
        const int c = near[i];
        if (!d.land[c] || d.lake[c] || d.flow_km3[c] < rivers::kMinFlowKm3) continue;
        const double km = world.distance_km(c, t);
        if (km < best - 1e-6 || (std::fabs(km - best) <= 1e-6 && r >= 0 && d.flow_km3[c] > d.flow_km3[r])) {
            best = km;
            r = c;
        }
    }
    if (r < 0) {
        p.reason = "No river big enough runs within about 85 km of here: a river can be moved at most three cells from its bed.";
        return p;
    }
    p.from = r;
    p.flow_km3 = d.flow_km3[r];
    // The channel: from the break, step by step toward the pointed land.
    int at = r;
    for (int guard = 0; at != t && guard < rivers::kReachCells + 2; ++guard) {
        int nb = -1;
        double nd = 1e18;
        for (int e = g.neighbor_begin(at); e < g.neighbor_end(at); ++e) {
            const int k = g.neighbor(e);
            const double dk = world.distance_km(k, t);
            if (nb < 0 || dk < nd - 1e-6 || (std::fabs(dk - nd) <= 1e-6 && d.filled_m[k] < d.filled_m[nb])) {
                nd = dk;
                nb = k;
            }
        }
        at = nb;
        p.channel.push_back(at);
    }
    if (at != t || static_cast<int>(p.channel.size()) > rivers::kReachCells) {
        p.reason = "Too far from the river: a river can be moved at most three cells from its bed.";
        return p;
    }
    double top = d.filled_m[r];
    for (const int32_t c : p.channel) {
        if (!d.land[c] || d.lake[c]) {
            p.reason = "The way from the river to there crosses the sea or a lake.";
            return p;
        }
        top = std::max(top, static_cast<double>(d.filled_m[c]));
    }
    if (top - d.filled_m[r] > rivers::kMaxClimbM) {
        p.reason = "The land rises " + thousands(std::round((top - d.filled_m[r]) / 10.0) * 10.0) +
                   " m between the river and there: a river can cut through a rise of up to " +
                   thousands(rivers::kMaxClimbM) + " m, not climb a range.";
        return p;
    }
    p.diversions.push_back(Diversion{r, p.channel.front()});
    for (size_t i = 0; i + 1 < p.channel.size(); ++i) p.diversions.push_back(Diversion{p.channel[i], p.channel[i + 1]});
    std::vector<Diversion> all;
    for (const Diversion &v : s.diversions) {
        bool replaced = false;
        for (const Diversion &n : p.diversions) replaced = replaced || n.cell == v.cell;
        if (!replaced) all.push_back(v);
    }
    all.insert(all.end(), p.diversions.begin(), p.diversions.end());
    // The old bed below the break, as it runs now.
    std::vector<int32_t> old;
    for (int c = d.receiver[r], guard = 0; c >= 0 && guard < 20000; c = d.receiver[c], ++guard) old.push_back(c);
    // The new way: down to the sea, or until it joins the old bed.
    std::set<int32_t> seen{r};
    int32_t rejoin = -1;
    for (int c = r, guard = 0; guard < 20000; ++guard) {
        c = next_cell(d, all, c);
        if (c < 0) break;
        if (seen.count(c)) {
            p.reason = "The land there slopes back toward the river above the break: the water would run in a circle.";
            p.new_course.clear();
            return p;
        }
        seen.insert(c);
        p.new_course.push_back(c);
        if (std::find(old.begin(), old.end(), c) != old.end()) {
            rejoin = c;
            break;
        }
    }
    for (const int32_t o : old) {
        if (o == rejoin) break;
        p.old_course.push_back(o);
    }
    // What it does to the land: the old bed loses the river's water, the new course gains it.
    auto group_at = [&](int32_t c) -> const Group * {
        for (const Group &gr : s.groups)
            if (gr.cell == c) return &gr;
        return nullptr;
    };
    auto weigh = [&](int32_t c, double new_flow, bool new_course) {
        if (!d.land[c] || d.lake[c]) return;
        const LandYield &before = world.land(c);
        const LandYield after = world.yield_with_flow(c, std::max(0.0, new_flow));
        const double delta = best_food(after) - best_food(before);
        if (new_course) p.watered += std::max(0.0, delta);
        else p.dried += std::max(0.0, -delta);
        if (const Group *gr = group_at(c)) {
            RiverPlan::Effect fx;
            fx.group = gr->id;
            fx.place = town(*gr);
            fx.people = gr->population;
            fx.before = before.for_way(gr->way);
            fx.after = after.for_way(gr->way);
            if (std::fabs(fx.after - fx.before) >= 1.0) p.effects.push_back(fx);
        }
    };
    for (const int32_t c : p.old_course) weigh(c, d.flow_km3[c] - p.flow_km3, false);
    for (const int32_t c : p.new_course)
        if (c != rejoin) weigh(c, d.flow_km3[c] + p.flow_km3, true);
    std::sort(p.effects.begin(), p.effects.end(), [](const RiverPlan::Effect &a, const RiverPlan::Effect &b) {
        return std::fabs(a.after - a.before) > std::fabs(b.after - b.before);
    });
    double lost_people = 0.0;
    int losers = 0;
    for (const auto &fx : p.effects)
        if (fx.after < fx.before) {
            lost_people += fx.people;
            ++losers;
        }
    std::string sum = "The river (" + thousands(std::round(p.flow_km3)) + " km3 a year) would leave its bed at " +
                      world.place_of(r) + " and run through " + world.place_of(t) + ", then " +
                      (rejoin >= 0 ? (p.old_course.size() <= 1 ? std::string("rejoin its old bed a cell on")
                                                                : "rejoin its old bed " + thousands(static_cast<double>(p.old_course.size())) + " cells on")
                                   : "find its own way to the sea") +
                      ". ";
    sum += "Its new plain could feed about " + people_words(p.watered) + "; its old bed fed " + people_words(p.dried) + ".";
    if (losers > 0)
        sum += " " + sentence(people_words(lost_people)) + " in " + thousands(losers) +
               (losers == 1 ? " place farm" : " places farm") + " the old bed: their water goes.";
    p.summary = sum;
    p.valid = true;
    return p;
}

bool move_river(Society &s, SocietyWorld &world, const Species &species, const RiverPlan &plan, double now) {
    if (!plan.valid || !s.can_pay(plan.cost)) return false;
    s.pay(plan.cost);
    for (const Diversion &n : plan.diversions) {
        s.diversions.erase(std::remove_if(s.diversions.begin(), s.diversions.end(), [&](const Diversion &v) { return v.cell == n.cell; }),
                           s.diversions.end());
        s.diversions.push_back(n);
    }
    RiverMove m;
    m.id = s.next_river_move++;
    m.years = now;
    m.from = plan.from;
    m.target = plan.target;
    m.flow_km3 = plan.flow_km3;
    m.dried = plan.old_course;
    m.watered = plan.channel;
    for (const int32_t c : plan.new_course)
        if (std::find(m.watered.begin(), m.watered.end(), c) == m.watered.end()) m.watered.push_back(c);
    for (const RiverPlan::Effect &fx : plan.effects) {
        if (fx.before - fx.after >= myths::kRiverFood) m.losers.push_back(fx.group);
        if (fx.after - fx.before >= myths::kRiverFood) m.gainers.push_back(fx.group);
    }
    RecordEntry e;
    e.years = now;
    e.kind = RecordKind::River;
    const std::string to = world.place_of(plan.target);
    e.title = "The river moved through " + to;
    e.text = "You turned the river (" + thousands(std::round(plan.flow_km3)) + " km3 a year) out of its bed at " +
             world.place_of(plan.from) + " and through " + to + " (" + thousands(plan.cost) + " mana).";
    e.cause = "Your choice.";
    for (const Problem &p : s.problems)
        if ((p.stage == ProblemStage::Warning || p.stage == ProblemStage::Crisis) &&
            world.distance_km(p.center, world.grid().center(plan.target)) < 200.0) {
            e.cause = "To answer: " + p.place + ", " + problem_kind_name(p.kind) + ".";
            e.problem = p.id;
            break;
        }
    e.effect = plan.summary;
    e.next = "Its new plain will flood in wet years; those who farmed the old bed must find new fields or go hungry. What comes of it will be told here.";
    e.has_place = true;
    e.place = world.grid().center(plan.target);
    m.record = s.add(e).id;
    s.river_moves.push_back(m);
    (void)species;
    return true;
}

void river_moved(Society &s, SocietyWorld &world, const Species &species, double now) {
    Ctx x{s, world, const_cast<Species &>(species), {}, now};
    refresh_outlooks(x);
    river_stories(x);
    // Trace grievances when a moved river dries one people's fields while watering another's in contact.
    if (!s.river_moves.empty()) {
        const RiverMove &m = s.river_moves.back();
        for (const int32_t lid : m.losers) {
            const Group *loser = s.group(lid);
            if (!loser) continue;
            for (const int32_t gid : m.gainers) {
                const Group *gainer = s.group(gid);
                if (!gainer || gainer->people == loser->people) continue;
                for (Contact &ct : s.contacts) {
                    if (!ct.current) continue;
                    const bool ab = ct.a == loser->people && ct.b == gainer->people;
                    const bool ba = ct.b == loser->people && ct.a == gainer->people;
                    if (!ab && !ba) continue;
                    double &grudge = ab ? ct.culture.grudge_a : ct.culture.grudge_b;
                    grudge = std::min(1.0, grudge + 0.25);
                    RecordEntry ge;
                    ge.years = now;
                    ge.kind = RecordKind::Contact;
                    ge.title = "Bitter words over the river: " + who(x, loser->people) + " and " + who(x, gainer->people);
                    ge.text = sentence(who(x, loser->people)) + " at " + town(*loser) +
                              " watched their river bed crack while " + who(x, gainer->people) + " sowed its new plain at " +
                              town(*gainer) + ".";
                    ge.cause = "Lost water and open contact turned neighbours bitter toward one another.";
                    ge.cause_record = m.record;
                    ge.effect = sentence(who(x, loser->people)) + " hold a grievance against " + who(x, gainer->people) + ".";
                    ge.has_place = true;
                    ge.place = world.grid().center(loser->cell);
                    ge.people = loser->people;
                    s.add(ge);
                    break;
                }
            }
        }
    }
}

namespace detail {

void trace_river(Ctx &x, Problem &p) {
    const Society &s = x.s;
    for (const int32_t id : p.groups) {
        const Group *g = s.group(id);
        if (!g) continue;
        for (const RiverMove &m : s.river_moves) {
            const double ago = x.now - m.years;
            if (ago > rivers::kTraceYears || ago < 0.0) continue;
            const bool dried = std::find(m.dried.begin(), m.dried.end(), g->cell) != m.dried.end();
            const bool watered = std::find(m.watered.begin(), m.watered.end(), g->cell) != m.watered.end();
            if (dried) {
                p.cause += " Their floodplain fields dried up when the river was moved away " + years_words(ago) + " ago.";
                p.cause_record = m.record;
                return;
            }
            if (watered && (p.kind == ProblemKind::Flood || p.kind == ProblemKind::Drought)) {
                p.cause += p.kind == ProblemKind::Flood
                               ? " This plain is the river's new course: it was moved here " + years_words(ago) + " ago, and in a wet year it floods."
                               : " They farm the river's new course, moved here " + years_words(ago) + " ago: its year follows its hills.";
                p.cause_record = m.record;
                return;
            }
        }
    }
}

}  // namespace detail

}  // namespace societas
