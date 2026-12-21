// Sprint 10's powers over the land: see sim/land_tools.h.
#include "societas/sim/land_tools.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <unordered_set>

#include "societas/planet/planet.h"
#include "societas/sim/living.h"
#include "societas/sim/play.h"
#include "societas/sim/society.h"
#include "societas/util/half.h"
#include "society_internal.h"

namespace societas {

bool holds_salt(double hollow_m, double rain_mm, double pet_mm) {
    return hollow_m >= ground::kHollowM && rain_mm < ground::kDryMm && rain_mm < pet_mm;
}

using namespace detail;

void LandEdit::save(ByteWriter &w) const {
    w.put(id);
    w.put(years);
    w.put(record);
    w.put(center);
    w.put(static_cast<uint8_t>(raise ? 1 : 0));
    w.put(step_m);
    w.put(cost);
    put_ids(w, cells);
    w.put_array(delta_m);
    w.put(days_before);
    w.put(days_after);
    w.put(route_record);
    w.put(settle_record);
    w.put(static_cast<uint8_t>(route_before ? 1 : 0));
    put_ids(w, water_lost);
    put_ids(w, water_gained);
}

bool LandEdit::load(ByteReader &r, int n_cells) {
    if (!r.get(id) || !get_finite(r, years) || !r.get(record) || !r.get(center) || !get_bool(r, raise) ||
        !get_finite(r, step_m) || !get_finite(r, cost) || !get_ids(r, cells) || !r.get_array(delta_m, ground::kMaxEditCells) ||
        !get_finite(r, days_before) || !get_finite(r, days_after) || !r.get(route_record) || !r.get(settle_record) || !get_bool(r, route_before) ||
        !get_ids(r, water_lost) || !get_ids(r, water_gained))
        return false;
    for (const auto *v : {&water_lost, &water_gained})
        for (const int32_t c : *v)
            if (c < 0 || c >= n_cells) return false;
    if (cells.size() != delta_m.size() || cells.size() > ground::kMaxEditCells) return false;
    for (size_t i = 0; i < cells.size(); ++i)
        if (cells[i] < 0 || cells[i] >= n_cells || !std::isfinite(delta_m[i]) ||
            std::fabs(delta_m[i]) > ground::kBroadMaxStepM + 1.0)
            return false;
    return center >= 0 && center < n_cells && cost >= 0.0;
}

void Deposit::save(ByteWriter &w) const {
    w.put(id);
    w.put(cell);
    w.put(years);
    w.put(record);
    w.put(hollow_m);
    w.put(rain_mm);
    w.put(pet_mm);
    w.put(use_record);
}

bool Deposit::load(ByteReader &r, int n_cells) {
    if (!r.get(id) || !r.get(cell) || !get_finite(r, years) || !r.get(record) || !get_finite(r, hollow_m) ||
        !get_finite(r, rain_mm) || !get_finite(r, pet_mm) || !r.get(use_record))
        return false;
    return cell >= 0 && cell < n_cells;
}

std::vector<std::pair<int32_t, double>> land_changes(const Society &s) {
    std::map<int32_t, double> sum;
    for (const LandEdit &e : s.land_edits)
        for (size_t i = 0; i < e.cells.size(); ++i) sum[e.cells[i]] += e.delta_m[i];
    std::vector<std::pair<int32_t, double>> out;
    for (const auto &[c, d] : sum)
        if (std::fabs(d) > 1e-3) out.emplace_back(c, d);
    return out;
}

std::vector<int32_t> revealed_cells(const Society &s) {
    std::vector<int32_t> out;
    for (const Deposit &d : s.deposits) out.push_back(d.cell);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

namespace {

double change_of(const std::vector<std::pair<int32_t, double>> &changes, int32_t c) {
    const auto it = std::lower_bound(changes.begin(), changes.end(), std::make_pair(c, -1e300));
    return it != changes.end() && it->first == c ? it->second : 0.0;
}

std::string metres(double m) { return thousands(std::round(m)) + " m"; }

std::string days_words(double d) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f", std::max(0.0, d));
    std::string t = buf;
    if (t.size() > 2 && t.compare(t.size() - 2, 2, ".0") == 0) t.resize(t.size() - 2);
    return t + (t == "1" ? " day" : " days");
}

// How slow a district would be to cross with its own height and its
// neighbours' changed by `delta` (the travel rule of sprint 7, worked on a copy).
double crossing_days(SocietyWorld &world, int c, const std::vector<int32_t> &cells, const std::vector<float> &after_m) {
    const HexGrid &g = world.grid();
    const double sea = world.sea();
    auto height = [&](int k) {
        for (size_t i = 0; i < cells.size(); ++i)
            if (cells[i] == k) return static_cast<double>(after_m[i]) + sea;
        return static_cast<double>(world.elevation()[k]);
    };
    TravelCost t = world.travel_parts(c);
    const double h_c = height(c);
    if (h_c <= sea) return std::max(0.5, t.total());
    double rough = 0.0;
    for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
        const int k = g.neighbor(e);
        const double hk = height(k);
        if (hk > sea) rough = std::max(rough, std::fabs(hk - h_c));
    }
    t.height = std::min(6.0, std::max(0.0, h_c - sea - 600.0) / 800.0 + std::max(0.0, rough - 300.0) / 600.0);
    return std::max(0.5, t.total());
}

}  // namespace

ShapePlan plan_shape(const Society &s, SocietyWorld &world, const Vec3 &where, bool raise, double step_m, int rings) {
    ShapePlan p;
    p.raise = raise;
    // Sandbox: the broad brush. Every other mode keeps the one district and its ring.
    const bool broad = s.rules().broad_land;
    const double max_step = broad ? ground::kBroadMaxStepM : ground::kMaxStepM;
    const double max_change = broad ? ground::kBroadMaxChangeM : ground::kMaxChangeM;
    const int reach = 1 + (broad ? std::clamp(rings, 0, ground::kBroadRings) : 0);
    p.step_m = std::clamp(std::isfinite(step_m) ? step_m : ground::kDefaultStepM, ground::kMinStepM, max_step);
    if (!world.ready()) {
        p.reason = "The world is not ready.";
        return p;
    }
    const HexGrid &g = world.grid();
    const Drainage &d = world.drainage();
    const double sea = world.sea();
    const int c0 = g.cell_at(normalize(where));
    p.center = c0;
    // Sandbox crosses the shore: the sea floor rises into land, and land sinks under the sea.
    // Everywhere else the shore holds.
    if (!d.land[c0] && !(broad && raise)) {
        p.reason = broad ? "Raise the sea floor here, or point at land to lower it." : "Point at land: the sea floor stays as it is.";
        return p;
    }
    if (const std::string far = out_of_reach(s, world, PlayerTool::ShapeLand, g.center(c0)); !far.empty()) {
        p.reason = far;
        return p;
    }
    if (s.land_edits.size() >= (broad ? ground::kBroadMaxEdits : ground::kMaxEdits)) {
        p.reason = "The land has been reshaped as often as it can be.";
        return p;
    }
    p.place = world.place_of(c0);
    if (!d.land[c0]) {  // the sea floor is named for the nearest land
        p.place = "the open sea floor";
        for (const int c : world.rings(c0, 12))
            if (d.land[c]) {
                p.place = "the sea floor off " + world.place_of(c);
                break;
            }
    }
    const auto changes = land_changes(s);
    const double sign = raise ? 1.0 : -1.0;
    // The centre, then ring after ring outward; each ring moves by less (the first by kRingShare).
    std::vector<int32_t> cells{c0};
    std::vector<int> ring_of{0};
    std::unordered_set<int32_t> seen{c0};
    for (size_t at = 0; at < cells.size(); ++at) {
        if (ring_of[at] >= reach) continue;
        for (int e = g.neighbor_begin(cells[at]); e < g.neighbor_end(cells[at]); ++e) {
            const int n = g.neighbor(e);
            if (!seen.insert(n).second) continue;
            cells.push_back(n);
            ring_of.push_back(ring_of[at] + 1);
        }
    }
    const ReliefLimits relief = relief_limits(world.radius_km());
    const double top_m = relief.max_height_m - sea;  // gravity: rock stands no higher
    // Land stays above the shore, except in Sandbox, where it may sink to the deepest sea floor.
    const double floor_m = broad ? -relief.max_depth_m - sea : ground::kShoreM;
    const double r2 = world.radius_km() * world.radius_km();
    int used = static_cast<int>(changes.size());
    int added = 0;
    double centre_after = 0.0;
    for (size_t i = 0; i < cells.size(); ++i) {
        const int c = cells[i];
        if (!d.land[c] && !(broad && raise)) continue;  // the sea stays (Sandbox may raise it)
        const double fall = 1.0 - static_cast<double>(ring_of[i]) / (reach + 1.0);  // one ring: kRingShare (a half) at the ring
        const double now_m = world.elevation()[c] - sea;
        const double was = change_of(changes, c);
        const double part1_m = now_m - was;
        double want = sign * p.step_m * fall;
        // Bounds: Part 1's height +- the mode's change, between the floor and gravity's top.
        double lo = std::max(part1_m - max_change, floor_m);
        double hi = std::min(part1_m + max_change, top_m);
        lo = std::min(lo, now_m);  // never forced past where it stands
        hi = std::max(hi, now_m);
        double target = std::clamp(now_m + want, lo, hi);
        if (std::fabs(target - (now_m + want)) > 1e-6) p.limited = true;
        if (i == 0) {
            centre_after = target;
        } else if (raise) {
            // The ring rises toward the centre's new top, never past it (a mound, not a wall around a pit).
            if (now_m >= centre_after) continue;
            target = std::min(target, centre_after);
        } else {
            // And sinks toward the cut's floor, never below it: a notch cuts the ridge, not the plain at its foot.
            if (now_m <= centre_after) continue;
            target = std::max(target, centre_after);
        }
        const double delta = target - now_m;
        if (std::fabs(delta) < 0.5) {
            if (i == 0) break;  // the centre can't move: nothing to do here
            continue;
        }
        const bool fresh = std::fabs(was) < 1e-3 && std::fabs(was + delta) > 1e-3;
        const bool freed = std::fabs(was) >= 1e-3 && std::fabs(was + delta) <= 1e-3;
        added += fresh ? 1 : (freed ? -1 : 0);
        p.cells.push_back(c);
        p.before_m.push_back(static_cast<float>(now_m));
        p.after_m.push_back(static_cast<float>(target));
        p.moved_km2m += g.area(c) * r2 * std::fabs(delta);
    }
    p.cells_used = used;
    p.cells_after = used + added;
    if (p.cells.empty() || p.cells.front() != c0) {
        p.reason = raise ? "This ground is already as high as it can be raised: " + metres(max_change) +
                               " above the land as it was."
                         : "This ground can't go lower: at most " + metres(max_change) +
                               " below the land as it was" + (broad ? "." : ", and never into the sea.");
        p.cells.clear();
        return p;
    }
    if (!broad && p.cells_after > ground::kMaxCells) {
        p.reason = "You have reshaped " + thousands(used) + " districts: the land takes at most " +
                   thousands(ground::kMaxCells) + " changed in all.";
        p.cells.clear();
        return p;
    }
    p.cost = p.moved_km2m / ground::kKm2MPerMana;
    p.affordable = s.can_pay(p.cost);
    p.days_before = world.travel(c0);
    p.days_after = crossing_days(world, c0, p.cells, p.after_m);
    p.river = d.river(c0);
    const double centre_change = p.after_m.front() - p.before_m.front();
    std::string sum = std::string(raise ? "Raise " : "Lower ") + p.place + " by " + metres(std::fabs(centre_change)) +
                      " (from " + metres(p.before_m.front()) + " to " + metres(p.after_m.front()) + "), the ground around it by up to " +
                      metres(p.step_m * (1.0 - 1.0 / (reach + 1.0))) +
                      (reach > 1 ? " over " + thousands(reach) + " rings, about " +
                                       thousands(std::round((2.0 * reach + 1.0) * 1.0746 * std::sqrt(4.0 * kPi / g.cell_count()) *
                                                            world.radius_km() / 10.0) * 10.0) + " km across."
                                 : ".");
    if (std::fabs(p.days_after - p.days_before) >= 0.05)
        sum += " Crossing it: " + days_words(p.days_before) + " → " + days_words(p.days_after) + ".";
    if (p.river) sum += " A river runs here: its water will find the lowest way again.";
    int rise = 0, sink = 0;
    for (size_t i = 0; i < p.cells.size(); ++i) {
        rise += p.before_m[i] <= 0.0f && p.after_m[i] > 0.0f;
        sink += p.before_m[i] > 0.0f && p.after_m[i] <= 0.0f;
    }
    if (rise > 0) sum += " " + thousands(rise) + (rise == 1 ? " district rises" : " districts rise") + " from the sea.";
    if (sink > 0)
        sum += " " + thousands(sink) + (sink == 1 ? " district sinks" : " districts sink") +
               " under the sea; anyone living there moves to dry ground near by, or to their own people.";
    p.summary = sum;
    p.valid = true;
    return p;
}

bool shape_land(Society &s, SocietyWorld &world, const Species &species, const ShapePlan &plan,
                std::vector<float> &elevation, std::vector<uint16_t> &normal_temp, double now) {
    if (!plan.valid || !s.can_pay(plan.cost) || plan.cells.empty()) return false;
    s.pay(plan.cost);
    const double sea = world.sea();
    LandEdit ed;
    ed.id = s.next_land_edit++;
    ed.years = now;
    ed.center = plan.center;
    ed.raise = plan.raise;
    ed.step_m = plan.step_m;
    ed.cost = plan.cost;
    ed.days_before = plan.days_before;
    ed.days_after = plan.days_after;
    // A route already over this ground isn't news when it goes on using it.
    for (const Contact &k : s.contacts)
        for (const int32_t c : k.path)
            if (k.current && std::find(plan.cells.begin(), plan.cells.end(), c) != plan.cells.end()) ed.route_before = true;
    for (size_t i = 0; i < plan.cells.size(); ++i) {
        const int c = plan.cells[i];
        const double delta = plan.after_m[i] - plan.before_m[i];
        elevation[c] = static_cast<float>(plan.after_m[i] + sea);
        if (c < static_cast<int>(normal_temp.size()))
            normal_temp[c] = float_to_half(static_cast<float>(half_to_float(normal_temp[c]) - ground::kLapseCPerM * delta));
        ed.cells.push_back(c);
        ed.delta_m.push_back(static_cast<float>(delta));
    }
    const double centre = plan.after_m.front() - plan.before_m.front();
    RecordEntry e;
    e.years = now;
    e.kind = RecordKind::Ground;
    const std::string place = plan.place.empty() ? world.place_of(plan.center) : plan.place;
    e.title = std::string(plan.raise ? "Ground raised at " : "Ground cut at ") + place;
    e.text = "You " + std::string(plan.raise ? "raised" : "lowered") + " " + place + " by " + metres(std::fabs(centre)) +
             " and the ground around it by up to " + metres(plan.step_m * ground::kRingShare) + " (" +
             thousands(std::round(plan.cost * 10.0) / 10.0) + " mana).";
    e.cause = "Your choice.";
    e.effect = plan.summary;
    e.next = "Whether anyone uses it is theirs to decide: a route through it, or a village on it, will be told here.";
    e.has_place = true;
    e.place = world.grid().center(plan.center);
    ed.record = s.add(e).id;
    s.land_edits.push_back(ed);
    (void)species;
    return true;
}

RevealPlan plan_reveal(const Society &s, SocietyWorld &world, const Vec3 &where) {
    RevealPlan p;
    p.affordable = s.can_pay(p.cost);
    if (!world.ready()) {
        p.reason = "The world is not ready.";
        return p;
    }
    const HexGrid &g = world.grid();
    const Drainage &d = world.drainage();
    const int c = g.cell_at(normalize(where));
    p.cell = c;
    for (const Group &gr : s.groups) {
        const double km = world.distance_km(gr.cell, c);
        if (p.nearest_km < 0.0 || km < p.nearest_km) p.nearest_km = km;
    }
    if (!d.land[c]) {
        p.reason = "The sea: salt is boiled from it on any coast already.";
        return p;
    }
    if (const std::string far = out_of_reach(s, world, PlayerTool::RevealSalt, g.center(c)); !far.empty()) {
        p.reason = far;
        return p;
    }
    p.hollow_m = d.filled_m[c] - world.elevation()[c];
    p.rain_mm = d.rain_mm[c];
    p.pet_mm = d.pet_mm[c];
    for (const Deposit &dep : s.deposits)
        if (dep.cell == c) {
            p.already = true;
            p.reason = "Already laid bare.";
            return p;
        }
    const LandYield &y = world.land(c);
    if (y.salt) {
        p.already = true;
        p.reason = d.lake[c] ? "A salt lake: its shore already gives salt."
                   : y.coast ? "A coast: salt is boiled from the sea here already."
                             : "Salt is already at hand here, on a salt lake's shore.";
        return p;
    }
    if (d.lake[c]) {
        p.reason = "A lake that keeps its water fresh: no salt gathers under it.";
        return p;
    }
    // Ground the player reshaped (or beside it) shows nothing of what Part 1 laid down.
    for (const auto &[cell, delta] : land_changes(s)) {
        (void)delta;
        if (cell == c) {
            p.reason = "You reshaped this ground: what the planet laid down here is no longer plain to see.";
            return p;
        }
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e)
            if (g.neighbor(e) == cell) {
                p.reason = "You reshaped the ground beside it: what the planet laid down here is no longer plain to see.";
                return p;
            }
    }
    const std::string climate = thousands(std::round(p.rain_mm)) + " mm of rain a year, and the air could take back " +
                                thousands(std::round(p.pet_mm)) + " mm";
    if (p.hollow_m < ground::kHollowM) {
        p.reason = "Water drains away from here toward the sea: no closed hollow holds it, so no salt is left behind (" +
                   climate + ").";
        return p;
    }
    if (!holds_salt(p.hollow_m, p.rain_mm, p.pet_mm)) {
        p.reason = "A hollow " + metres(p.hollow_m) + " deep, but the land is too wet: " + climate +
                   ", so rain washes salts away rather than leaving them.";
        return p;
    }
    p.reason = "A closed hollow " + metres(p.hollow_m) + " below its rim in dry country (" + climate +
               "): water that reaches it leaves only into the air, and leaves its salt behind.";
    p.summary = "Salt lies in " + world.place_of(c) + ". " + p.reason +
                (p.nearest_km >= 0.0 ? " The nearest village is " + thousands(std::round(p.nearest_km / 10.0) * 10.0) + " km away."
                                     : std::string());
    p.valid = true;
    return p;
}

std::vector<int32_t> reveal_candidates(const Society &s, SocietyWorld &world, double reach_km) {
    std::vector<int32_t> out;
    if (!world.ready()) return out;
    const HexGrid &g = world.grid();
    const Drainage &d = world.drainage();
    const double min_dot = std::cos(std::min(reach_km / world.radius_km(), kPi));
    const Vec3 home = world.home();
    for (int c = 0; c < g.cell_count(); ++c) {
        const bool marked = static_cast<size_t>(c) < s.known.size() && (s.known[c] & Society::kKnown);
        if ((dot(g.center(c), home) < min_dot && !marked) || !d.land[c] || d.lake[c]) continue;
        // plan_reveal refuses these whatever else holds: skip them without asking it.
        if (d.filled_m[c] - world.elevation()[c] < ground::kHollowM || d.rain_mm[c] >= ground::kDryMm) continue;
        if (plan_reveal(s, world, g.center(c)).valid) out.push_back(c);
    }
    return out;
}

bool reveal_salt(Society &s, SocietyWorld &world, const Species &species, const RevealPlan &plan, double now) {
    if (!plan.valid || !s.can_pay(plan.cost)) return false;
    const double paid = s.pay(plan.cost);
    Deposit dep;
    dep.id = s.next_deposit++;
    dep.cell = plan.cell;
    dep.years = now;
    dep.hollow_m = plan.hollow_m;
    dep.rain_mm = plan.rain_mm;
    dep.pet_mm = plan.pet_mm;
    RecordEntry e;
    e.years = now;
    e.kind = RecordKind::Deposit;
    const std::string place = world.place_of(plan.cell);
    e.title = "Salt laid bare in " + place;
    e.text = "You laid bare the salt of " + place + " (" + paid_words(s, paid) + ").";
    e.cause = plan.reason;
    e.effect = plan.nearest_km >= 0.0
                   ? "The nearest village is " + thousands(std::round(plan.nearest_km / 10.0) * 10.0) + " km away."
                   : std::string("No one lives near.");
    e.next = "Villages that live by it may cure their stores with it, and trade may carry it; if anyone does, it will be told here.";
    e.has_place = true;
    e.place = world.grid().center(plan.cell);
    dep.record = s.add(e).id;
    s.deposits.push_back(dep);
    (void)species;
    return true;
}

namespace {

// Sandbox's strokes cross the shore, and a stroke may also leave a new lake
// behind it: whoever lived on ground now under water moves, in this order, to
// the best free dry ground near by (a village's own move, kMoveReach), into
// their own people's nearest village within kJoinKm, to the nearest free dry
// ground within kDrownedReach, or into their own people's nearest village
// anywhere. With none, the village is lost. The emptied go at once. Each is
// told, traced to the stroke.
constexpr int kDrownedReach = 30;
constexpr double kJoinKm = 300.0;

void drowned(Ctx &x, const LandEdit &ed) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    std::vector<int32_t> taken = group_cells(s);
    const auto add = [&](const Group &g, const std::string &title, const std::string &text, int cell) {
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Moved;
        e.title = title;
        e.text = text;
        e.cause = std::string("You ") + (ed.raise ? "raised" : "lowered") + " the ground at " + world.place_of(ed.center) + ".";
        e.cause_record = ed.record;
        e.people = g.people;
        e.has_place = true;
        e.place = world.grid().center(cell);
        s.add(e);
    };
    const auto free_dry = [&](int c) {
        const LandYield &y = world.land(c);
        return y.land && y.settle && !claimed(taken, world.grid(), c);
    };
    for (Group &g : s.groups) {
        if (!(g.population > 0.0)) continue;
        // Districts of a town's footprint under the water are lost to it; the village moves only if its own is.
        g.extent.erase(std::remove_if(g.extent.begin(), g.extent.end(), [&](int32_t c) { return !world.land(c).settle; }),
                       g.extent.end());
        if (world.land(g.cell).settle) continue;
        const int old = g.cell;
        const auto called = [](const Group &o) { return o.name.empty() ? o.place : o.name; };
        const std::string was = called(g);
        const std::string water = world.land(old).land ? "A lake filled over " : "The sea came over ";
        const std::string many = thousands(std::round(g.population));
        const auto km_to = [&](int c) { return thousands(std::round(world.distance_km(old, c))) + " km away."; };
        int best = -1;
        double best_score = 0.0;
        for (const int c : world.rings(old, people::kMoveReach)) {
            if (!free_dry(c)) continue;
            const double score = living::settle_value(s, world, g, c);
            if (score > best_score) {
                best_score = score;
                best = c;
            }
        }
        Group *kin = nullptr;
        for (Group &o : s.groups)
            if (&o != &g && o.people == g.people && o.population > 0.0 && world.land(o.cell).settle &&
                (!kin || world.distance_km(o.cell, old) < world.distance_km(kin->cell, old)))
                kin = &o;
        const bool kin_near = kin && world.distance_km(kin->cell, old) <= kJoinKm;
        if (best < 0 && !kin_near) {
            double near = 1e18;
            for (const int c : world.rings(old, kDrownedReach))
                if (free_dry(c) && world.distance_km(old, c) < near) {
                    near = world.distance_km(old, c);
                    best = c;
                }
        }
        if (best >= 0) {
            leave_works(g);
            survival_relocate(x, g, best);
            take_cell(taken, best);
            add(g, "The water took " + was, water + was + "; its " + many + " people built again at " + g.place + ", " + km_to(best), best);
            continue;
        }
        if (kin) {
            kin->population += g.population;
            kin->stores += g.stores;
            add(g, "The water took " + was, water + was + "; its " + many + " people went to live at " + called(*kin) + ", " + km_to(kin->cell), kin->cell);
        } else {
            add(g, "The water took " + was, water + was + ". With no dry ground near and none of their own people to go to, its " + many +
                                                " people were lost.", old);
        }
        g.population = 0.0;
        g.stores = 0.0;
    }
    // The emptied go now, as a village left in a war does, not at the season's end: none stands in the water.
    const size_t before = s.groups.size();
    s.groups.erase(std::remove_if(s.groups.begin(), s.groups.end(), [](const Group &g) { return g.population <= 0.0; }),
                   s.groups.end());
    if (s.groups.size() != before) {
        for (Group &g : s.groups)
            if (g.town >= 0 && !s.group(g.town)) g.town = -1;
        refresh_land(s, world);
    }
}

}  // namespace

void land_shaped(Society &s, SocietyWorld &world, const Species &species, double now, const std::vector<float> *flow_before) {
    if (flow_before && !s.land_edits.empty() && s.land_edits.back().years == now) {
        LandEdit &ed = s.land_edits.back();
        const Drainage &d = world.drainage();
        const size_t n = std::min(flow_before->size(), d.flow_km3.size());
        for (size_t c = 0; c < n; ++c) {
            const double was = (*flow_before)[c], is = d.flow_km3[c];
            if (std::max(was, is) < drainage::kRiverKm3) continue;
            if (std::fabs(is - was) < std::max(0.25 * was, 1.0)) continue;
            if (ed.water_lost.size() + ed.water_gained.size() >= 400) break;
            (is < was ? ed.water_lost : ed.water_gained).push_back(static_cast<int32_t>(c));
        }
    }
    Ctx x{s, world, const_cast<Species &>(species), {}, now};
    if (flow_before && !s.land_edits.empty() && s.land_edits.back().years == now) drowned(x, s.land_edits.back());
    refresh_outlooks(x);
}

namespace detail {

void trace_land(Ctx &x, Problem &p) {
    const Society &s = x.s;
    for (const int32_t id : p.groups) {
        const Group *g = s.group(id);
        if (!g) continue;
        for (const LandEdit &ed : s.land_edits) {
            const double ago = x.now - ed.years;
            if (ago > ground::kTraceYears || ago < 0.0) continue;
            const bool lost = std::find(ed.water_lost.begin(), ed.water_lost.end(), g->cell) != ed.water_lost.end();
            const bool gained = std::find(ed.water_gained.begin(), ed.water_gained.end(), g->cell) != ed.water_gained.end();
            const std::string when = thousands(std::max(1.0, std::round(ago))) + " years ago";
            const std::string what = std::string(ed.raise ? "raised" : "cut down") + " at " + x.world.place_of(ed.center);
            if (lost) {
                p.cause += " Their river carries less since the ground was " + what + ", " + when + ": its water found another way.";
                p.cause_record = ed.record;
                return;
            }
            if (gained && p.kind == ProblemKind::Flood) {
                p.cause += " Their river carries more since the ground was " + what + ", " + when + ": the water turned this way.";
                p.cause_record = ed.record;
                return;
            }
            if (gained && p.kind == ProblemKind::Drought) {
                p.cause += " Since the ground was " + what + ", " + when + ", their river gathers water from other land: its dry years follow that land's rain.";
                p.cause_record = ed.record;
                return;
            }
        }
    }
}

// Once a year: what the people made of the changed land, told once each and
// traced back to the stroke or the reveal. Only what happened is told; the
// absence of a response is left to the map (nothing there) and the hover.
void yearly_land(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const HexGrid &g = world.grid();
    if (!s.land_edits.empty()) {
        for (LandEdit &ed : s.land_edits) {
            const double ago = x.now - ed.years;
            if (ago < 0.0 || ago > ground::kTraceYears) continue;
            auto touches = [&](int32_t c) {
                return std::find(ed.cells.begin(), ed.cells.end(), c) != ed.cells.end();
            };
            if (ed.route_record < 0) {
                for (const Contact &k : s.contacts) {
                    if (!k.current || ed.route_before) continue;
                    if (!std::any_of(k.path.begin(), k.path.end(), touches)) continue;
                    RecordEntry e;
                    e.years = x.now;
                    e.kind = RecordKind::Contact;
                    e.title = std::string(ed.raise ? "A way over the raised ground" : "A way through the cut");
                    e.text = sentence(who(x, k.a)) + " and " + who(x, k.b) + " meet along a route that crosses " +
                             world.place_of(ed.center) + ", the ground you " + (ed.raise ? "raised" : "lowered") + " " +
                             thousands(std::max(1.0, std::round(ago))) + " years ago.";
                    e.cause = "Crossing it takes " + days_words(ed.days_after) + " where it took " + days_words(ed.days_before) +
                              "; the route, " + days_words(k.cost) + " in all, runs through it.";
                    e.next = "What passes along it (trade, raids or nothing) is theirs to decide.";
                    e.has_place = true;
                    e.place = g.center(ed.center);
                    e.cause_record = ed.record;
                    e.people = k.a;
                    ed.route_record = s.add(e).id;
                    break;
                }
            }
            if (ed.settle_record < 0) {
                for (const Group &gr : s.groups) {
                    if (gr.founded_years < ed.years || !touches(gr.cell)) continue;
                    double delta = 0.0;
                    for (size_t i = 0; i < ed.cells.size(); ++i)
                        if (ed.cells[i] == gr.cell) delta = ed.delta_m[i];
                    RecordEntry e;
                    e.years = x.now;
                    e.kind = RecordKind::Settled;
                    e.title = std::string("A village on the ") + (ed.raise ? "raised ground" : "cut ground") + " at " + gr.place;
                    e.text = sentence(people_words(gr.population)) + " of " + who(x, gr.people) + " settled " + gr.place + ", " +
                             (delta >= 0.0 ? metres(delta) + " higher" : metres(-delta) + " lower") + " than the land was.";
                    e.cause = flood_ground(world, gr.cell) ? "They chose it as the best land within reach; it is still flood ground."
                                                           : "They chose it as the best land within reach; it is not flood ground.";
                    e.has_place = true;
                    e.place = g.center(gr.cell);
                    e.cause_record = ed.record;
                    e.people = gr.people;
                    ed.settle_record = s.add(e).id;
                    break;
                }
            }
        }
    }
    for (Deposit &dep : s.deposits) {
        if (dep.use_record >= 0) continue;
        for (const Group &gr : s.groups) {
            bool near = gr.cell == dep.cell;
            for (int e = g.neighbor_begin(gr.cell); !near && e < g.neighbor_end(gr.cell); ++e) near = g.neighbor(e) == dep.cell;
            if (!near) continue;
            RecordEntry e;
            e.years = x.now;
            e.kind = RecordKind::Deposit;
            e.title = "Salt from " + world.place_of(dep.cell);
            e.text = sentence(who(x, gr.people)) + " at " + gr.place + " take salt from the hollow you laid bare, " +
                     thousands(std::max(1.0, std::round(x.now - dep.years))) + " years ago.";
            e.cause = "They live beside it.";
            e.effect = "With salt their stores keep longer, and it may go to others by trade.";
            e.has_place = true;
            e.place = g.center(dep.cell);
            e.cause_record = dep.record;
            e.people = gr.people;
            dep.use_record = s.add(e).id;
            break;
        }
    }
}

}  // namespace detail

}  // namespace societas
