#include "societas/sim/upheaval.h"

#include <algorithm>
#include <cmath>

#include "societas/grid/hex_grid.h"
#include "societas/sim/craft.h"
#include "societas/sim/eon.h"
#include "societas/sim/play.h"
#include "societas/sim/peoples.h"
#include "societas/sim/society.h"
#include "societas/util/rng.h"
#include "society_internal.h"

namespace societas {

using detail::people_words;
using detail::sentence;

namespace {

double hashed(uint64_t seed, uint64_t a, uint64_t b, uint64_t c) {
    uint64_t k = hash64(seed ^ (a * 0x9E3779B97F4A7C15ull));
    k = hash64(k ^ (b * 0xBF58476D1CE4E5B9ull));
    k = hash64(k ^ (c * 0x94D049BB133111EBull));
    uint64_t s = k;
    return static_cast<double>(splitmix64(s) >> 11) * (1.0 / 9007199254740992.0);
}

double interval_of(const GroundMap &g, UpheavalKind kind, int32_t feature) {
    return kind == UpheavalKind::Eruption ? g.volcanoes[feature].interval_years : g.faults[feature].interval_years;
}

bool exists(const GroundMap &g, UpheavalKind kind, int32_t feature) {
    if (feature < 0) return false;
    return kind == UpheavalKind::Eruption ? feature < static_cast<int32_t>(g.volcanoes.size())
                                          : feature < static_cast<int32_t>(g.faults.size());
}

const GroundMark *mark_of(const std::vector<GroundMark> &marks, UpheavalKind kind, int32_t feature, int64_t slot) {
    for (const GroundMark &m : marks)
        if (m.kind == kind && m.feature == feature && m.slot == slot) return &m;
    return nullptr;
}

GroundMark &mark_for(std::vector<GroundMark> &marks, UpheavalKind kind, int32_t feature, int64_t slot) {
    for (GroundMark &m : marks)
        if (m.kind == kind && m.feature == feature && m.slot == slot) return m;
    if (marks.size() >= upheaval::kMaxMarks) marks.erase(marks.begin());
    GroundMark m;
    m.kind = kind;
    m.feature = feature;
    m.slot = slot;
    marks.push_back(m);
    return marks.back();
}

// The slot's event with its mark: eased ones are gone (feature -1), held ones later.
Upheaval marked(uint64_t seed, const GroundMap &g, const std::vector<GroundMark> &marks, UpheavalKind kind,
                int32_t feature, int64_t slot) {
    Upheaval u = upheaval_in_slot(seed, g, kind, feature, slot);
    if (const GroundMark *m = mark_of(marks, kind, feature, slot)) {
        if (m->eased) u.feature = -1;
        u.years += m->hold_years;
    }
    return u;
}

std::string km_words(double km) { return thousands(std::max(10.0, std::round(km / 10.0) * 10.0)) + " km"; }

}  // namespace

void GroundMark::save(ByteWriter &w) const {
    w.put(static_cast<int32_t>(kind));
    w.put(feature);
    w.put(slot);
    w.put<uint8_t>(eased ? 1 : 0);
    w.put(hold_years);
    w.put(told);
    w.put(record);
}

bool GroundMark::load(ByteReader &r) {
    int32_t k = 0;
    uint8_t e = 0;
    if (!r.get(k) || k < 0 || k > 1 || !r.get(feature) || feature < 0 || !r.get(slot) || !r.get(e) || e > 1 ||
        !r.get(hold_years) || !std::isfinite(hold_years) || hold_years < 0.0 || !r.get(told) || !r.get(record))
        return false;
    kind = static_cast<UpheavalKind>(k);
    eased = e != 0;
    return true;
}

double GroundMap::distance_km(UpheavalKind kind, int32_t feature, const Vec3 &at) const {
    if (kind == UpheavalKind::Eruption) return angle_between(volcanoes[feature].at, at) * radius_km;
    // A fault: the nearest of its stretches.
    const Fault &f = faults[feature];
    double best = angle_between(f.at, at) * radius_km;
    for (const Vec3 &p : f.points) best = std::min(best, angle_between(p, at) * radius_km);
    return best;
}

const Vec3 &GroundMap::where(UpheavalKind kind, int32_t feature) const {
    return kind == UpheavalKind::Eruption ? volcanoes[feature].at : faults[feature].at;
}

std::shared_ptr<const GroundMap> build_ground_map(const TectonicField &field, const HexGrid &display, const Craft *craft) {
    auto g = std::make_shared<GroundMap>();
    if (!field.ready()) return g;
    g->radius_km = field.radius_km;
    const int n = display.cell_count();
    g->volcanic.assign(n, 0.0f);
    g->soil.assign(n, 0.0f);
    g->quake.assign(n, 0.0f);
    const HexGrid &pg = *field.grid;
    if (pg.level() == display.level()) {
        for (int c = 0; c < n; ++c) {
            if (!field.volcanic.empty()) g->volcanic[c] = field.volcanic[c];
            g->soil[c] = field.soil[c];
            g->quake[c] = field.quake[c];
        }
    } else {
        for (int c = 0; c < n; ++c) {
            // Smooth enough at the plate grid's 110 km: the three nearest plate cells.
            const Vec3 &at = display.center(c);
            const int p = pg.cell_at(at);
            if (!field.volcanic.empty()) g->volcanic[c] = field.volcanic[p];
            double ws = 0.0, soil = 0.0, quake = 0.0;
            auto add = [&](int k) {
                const double d = angle_between(pg.center(k), at);
                const double w = 1.0 / (d * d + 1e-8);
                ws += w;
                soil += w * field.soil[k];
                quake += w * field.quake[k];
            };
            add(p);
            for (int e = pg.neighbor_begin(p); e < pg.neighbor_end(p); ++e) add(pg.neighbor(e));
            g->soil[c] = static_cast<float>(soil / ws);
            g->quake[c] = static_cast<float>(quake / ws);
        }
    }
    // Weathered lava is rich ground, wherever it came from.
    if (craft && !craft->lava.empty())
        for (int c = 0; c < n; ++c) g->soil[c] = std::max(g->soil[c], static_cast<float>(craft->lava_soil(static_cast<size_t>(c))));
    g->volcanoes = field.volcanoes;
    // The mountains the player raised and that still erupt are as restless as the plates' own.
    if (craft)
        for (const VolcanoSite &s : craft->volcanoes) {
            if (s.source != static_cast<int32_t>(VolcanoSource::Player) || !s.active() || s.built < 0.3) continue;
            Volcano v;
            v.id = static_cast<int32_t>(g->volcanoes.size());
            v.at = s.shape.at;
            v.kind = s.shape.form == VolcanoForm::Cone || s.shape.form == VolcanoForm::Caldera ? VolcanoKind::Arc : VolcanoKind::Hotspot;
            v.interval_years = v.kind == VolcanoKind::Arc ? 2200.0 : 1500.0;
            v.great_share = s.shape.form == VolcanoForm::Caldera ? 0.4 : v.kind == VolcanoKind::Arc ? 0.3 : 0.05;
            v.reach_km = v.kind == VolcanoKind::Arc ? 35.0 : 20.0;
            v.ash_km = v.kind == VolcanoKind::Arc ? 120.0 : 60.0;
            g->volcanoes.push_back(v);
        }
    for (Volcano &v : g->volcanoes) v.cell = display.cell_at(v.at);
    g->faults = field.faults;
    for (Fault &f : g->faults) {
        std::vector<int32_t> cells;
        for (const Vec3 &p : f.points) cells.push_back(display.cell_at(p));
        f.cells = std::move(cells);
    }
    return g;
}

Upheaval upheaval_in_slot(uint64_t seed, const GroundMap &g, UpheavalKind kind, int32_t feature, int64_t slot) {
    Upheaval u;
    u.kind = kind;
    u.feature = feature;
    u.slot = slot;
    const double interval = interval_of(g, kind, feature);
    const uint64_t k = static_cast<uint64_t>(kind) + 1;
    const double phase = hashed(seed, 0x5107u + k, static_cast<uint64_t>(feature), 0) * interval;
    const double at = 0.15 + 0.7 * hashed(seed, 0x5108u + k, static_cast<uint64_t>(feature), static_cast<uint64_t>(slot));
    u.years = phase + (static_cast<double>(slot) + at) * interval;
    const double great = kind == UpheavalKind::Eruption ? g.volcanoes[feature].great_share : 0.15;
    u.size = hashed(seed, 0x5109u + k, static_cast<uint64_t>(feature), static_cast<uint64_t>(slot)) < great ? 2 : 1;
    return u;
}

std::vector<Upheaval> upheavals_between(uint64_t seed, const GroundMap &g, const std::vector<GroundMark> &marks,
                                        UpheavalKind kind, int32_t feature, double from, double to) {
    std::vector<Upheaval> out;
    if (!exists(g, kind, feature) || to <= from) return out;
    const double interval = interval_of(g, kind, feature);
    const int64_t first = static_cast<int64_t>(std::floor(from / interval)) - 2;
    const int64_t last = static_cast<int64_t>(std::floor(to / interval)) + 1;
    for (int64_t slot = std::max<int64_t>(first, -1); slot <= last; ++slot) {
        const Upheaval u = marked(seed, g, marks, kind, feature, slot);
        if (u.feature < 0 || u.years < upheaval::kQuietOpeningYears) continue;
        if (u.years >= from && u.years < to) out.push_back(u);
    }
    return out;
}

Upheaval next_upheaval(uint64_t seed, const GroundMap &g, const std::vector<GroundMark> &marks, UpheavalKind kind,
                       int32_t feature, double from) {
    Upheaval none;
    none.feature = -1;
    if (!exists(g, kind, feature)) return none;
    const double interval = interval_of(g, kind, feature);
    const auto list = upheavals_between(seed, g, marks, kind, feature, from, from + 3.0 * interval);
    if (list.empty()) return none;
    return *std::min_element(list.begin(), list.end(), [](const Upheaval &a, const Upheaval &b) { return a.years < b.years; });
}

VolcanicCold volcanic_cold(uint64_t seed, const GroundMap &g, const std::vector<GroundMark> &marks, int32_t year) {
    VolcanicCold out;
    double strongest = 0.0;
    for (const Volcano &v : g.volcanoes) {
        if (v.great_share <= 0.0) continue;
        for (const Upheaval &u :
             upheavals_between(seed, g, marks, UpheavalKind::Eruption, v.id, year - 1.0, year + 1.0)) {
            if (u.size < 2) continue;
            const int32_t when = static_cast<int32_t>(std::floor(u.years));
            const double share = when == year ? 1.0 : when == year - 1 ? 0.5 : 0.0;
            if (share <= 0.0) continue;
            const double c = share * (upheaval::kColdMinC + (upheaval::kColdMaxC - upheaval::kColdMinC) *
                                                                 hashed(seed, 0x51C0, static_cast<uint64_t>(v.id),
                                                                        static_cast<uint64_t>(u.slot)));
            const double lat = std::asin(std::clamp(v.at.z, -1.0, 1.0)) * kRadToDeg;
            const bool both = std::fabs(lat) < upheaval::kTropicsDeg;
            if (both || lat >= 0.0) out.north_c = std::max(out.north_c, c);
            if (both || lat < 0.0) out.south_c = std::max(out.south_c, c);
            if (c > strongest) {
                strongest = c;
                out.volcano = v.id;
                out.years = u.years;
            }
        }
    }
    return out;
}

std::string feature_name(const GroundMap &g, uint64_t seed, UpheavalKind kind, int32_t feature, const NameBook *book) {
    if (!exists(g, kind, feature)) return "the ground";
    if (book) {
        const auto it = book->features.find(NameBook::feature_key(static_cast<int32_t>(kind), feature));
        if (it != book->features.end()) return it->second;
    }
    const Vec3 &at = g.where(kind, feature);
    const std::string region = region_name(seed, at, book);
    if (kind == UpheavalKind::Eruption) {
        switch (g.volcanoes[feature].kind) {
            case VolcanoKind::Rift: return "the rift volcano of " + region;
            case VolcanoKind::Hotspot: return "the shield volcano of " + region;
            default: return "the fire mountain of " + region;
        }
    }
    return g.faults[feature].kind == Boundary::Transform ? "the great fault of " + region : "the restless ground of " + region;
}

// --- Ease the ground --------------------------------------------------------------------------

EasePlan plan_ease(const Society &s, SocietyWorld &world, const Vec3 &where_in, double now) {
    EasePlan p;
    const Vec3 where = normalize(where_in);
    const GroundMap *g = world.ground();
    if (!g || (g->volcanoes.empty() && g->faults.empty())) {
        p.reason = "No volcano or active fault on this world.";
        return p;
    }
    p.reason = out_of_reach(s, world, PlayerTool::EaseGround, where);
    if (!p.reason.empty()) return p;
    double best = upheaval::kEaseReachKm;
    for (const Volcano &v : g->volcanoes) {
        const double km = angle_between(v.at, where) * g->radius_km;
        if (km < best) {
            best = km;
            p.kind = UpheavalKind::Eruption;
            p.feature = v.id;
        }
    }
    for (const Fault &f : g->faults) {
        const double km = g->distance_km(UpheavalKind::Quake, f.id, where);
        // A volcano wins when both are near: it is the thing the pointer is on.
        if (km + 25.0 < best) {
            best = km;
            p.kind = UpheavalKind::Quake;
            p.feature = f.id;
        }
    }
    if (p.feature < 0) {
        p.reason = "No volcano or active fault within " + thousands(upheaval::kEaseReachKm) +
                   " km: the ground here is quiet.";
        return p;
    }
    p.km = best;
    p.at = g->where(p.kind, p.feature);
    p.name = feature_name(*g, world.seed(), p.kind, p.feature, &world.names());
    const Upheaval next = next_upheaval(world.seed(), *g, s.ground_marks, p.kind, p.feature, now);
    if (next.feature < 0) {
        p.reason = "Nothing is building beneath " + p.name + ".";
        return p;
    }
    p.next_years = next.years;
    p.size = next.size;
    // The sooner it would come, the more strain there is to bleed away.
    const double interval = interval_of(*g, p.kind, p.feature);
    const double charge = std::clamp(1.0 - (next.years - now) / interval, 0.0, 1.0);
    const double base = p.kind == UpheavalKind::Eruption ? upheaval::kEaseVolcanoCost : upheaval::kEaseFaultCost;
    p.cost = std::round(base * (0.5 + 0.5 * charge) * (next.size >= 2 ? 1.5 : 1.0));
    p.affordable = s.can_pay(p.cost);
    const double reach = p.kind == UpheavalKind::Eruption ? g->volcanoes[p.feature].ash_km : g->faults[p.feature].reach_km;
    for (const Group &grp : s.groups) {
        if (g->distance_km(p.kind, p.feature, world.grid().center(grp.cell)) > reach) continue;
        ++p.groups_near;
        p.people_near += grp.population;
    }
    p.valid = true;
    const std::string what = p.kind == UpheavalKind::Eruption ? (next.size >= 2 ? "a great eruption" : "an eruption")
                                                              : (next.size >= 2 ? "a great earthquake" : "a strong earthquake");
    p.summary = "Bleed the strain from " + p.name + ": " + what + " is building there. " +
                (p.groups_near > 0 ? sentence(people_words(p.people_near)) + " live within its reach."
                                   : std::string("No one lives within its reach yet."));
    return p;
}

bool ease_ground(Society &s, SocietyWorld &world, const Species &species, const EasePlan &plan, double now) {
    (void)species;
    const GroundMap *g = world.ground();
    if (!plan.valid || !g || !s.can_pay(plan.cost)) return false;
    const Upheaval next = next_upheaval(world.seed(), *g, s.ground_marks, plan.kind, plan.feature, now);
    if (next.feature < 0) return false;
    const double paid = s.pay(plan.cost);
    RecordEntry e;
    e.years = now;
    e.kind = RecordKind::Ground;
    e.has_place = true;
    e.place = plan.at;
    if (plan.kind == UpheavalKind::Eruption) {
        e.title = "A vent opened on " + plan.name;
        e.text = "You opened a vent on the flank of " + plan.name + " (" + paid_words(s, paid) +
                 "). Its pressure bleeds away in a small eruption: steam, a little ash, a slow tongue of lava.";
        e.cause = "Magma was gathering beneath it: " + std::string(next.size >= 2 ? "a great eruption" : "an eruption") +
                  " would have come.";
        e.next = "The mountain is quiet again for now; the pressure will build once more, over centuries.";
    } else {
        e.title = "The fault crept at " + plan.name;
        e.text = "You let the fault at " + plan.name + " creep (" + paid_words(s, paid) +
                 "): a season of small tremors, and the strain is gone.";
        e.cause = "Strain was building on the fault: a strong earthquake would have come.";
        e.next = "The fault is quiet again for now; the plates keep moving, and the strain will build once more.";
    }
    e.effect = plan.groups_near > 0 ? sentence(people_words(plan.people_near)) +
                                          " live within reach. They feel small tremors, and never learn why the worst did not come."
                                    : std::string("No one lives within its reach.");
    GroundMark &m = mark_for(s.ground_marks, plan.kind, plan.feature, next.slot);
    m.eased = true;
    m.record = s.add(e).id;
    world.sync_ground(s.ground_marks);
    return true;
}

// --- The view ---------------------------------------------------------------------------------

std::vector<GroundSight> ground_sights(const Society &s, const SocietyWorld &world, double now, double reach_km) {
    std::vector<GroundSight> out;
    const GroundMap *g = world.ground();
    if (!g) return out;
    auto add = [&](UpheavalKind kind, int32_t feature, const Vec3 &at, int vk) {
        if (world.distance_km(world.home(), at) > reach_km && !near_known(s, world, at, upheaval::kSightMarginKm)) return;
        GroundSight sight;
        sight.kind = kind;
        sight.feature = feature;
        sight.at = at;
        sight.volcano_kind = vk;
        sight.name = feature_name(*g, world.seed(), kind, feature, &world.names());
        const double lead = kind == UpheavalKind::Eruption ? upheaval::kStirYears : upheaval::kTremorYears;
        const Upheaval next = next_upheaval(world.seed(), *g, s.ground_marks, kind, feature, now);
        sight.stirring = next.feature >= 0 && next.years - now <= lead;
        for (const Upheaval &u : s.recent_upheavals) {
            if (u.kind != kind || u.feature != feature || u.years > now) continue;
            if (sight.since_years < 0.0 || now - u.years < sight.since_years) {
                sight.since_years = now - u.years;
                sight.last_size = u.size;
            }
        }
        out.push_back(sight);
    };
    for (const Volcano &v : g->volcanoes) add(UpheavalKind::Eruption, v.id, v.at, static_cast<int>(v.kind));
    for (const Fault &f : g->faults)
        if (f.kind != Boundary::Ridge) add(UpheavalKind::Quake, f.id, f.at, 0);
    return out;
}

// --- The season's ground ------------------------------------------------------------------------

namespace detail {

namespace {

double people_hit_years(const Society &s, int32_t people) {
    for (const auto &[p, years] : s.upheaval_hits)
        if (p == people) return years;
    return -1e9;
}

void people_hit(Society &s, int32_t people, double years) {
    for (auto &[p, y] : s.upheaval_hits)
        if (p == people) {
            y = years;
            return;
        }
    s.upheaval_hits.push_back({people, years});
}

// The groups an event would reach, and their peoples.
std::vector<size_t> reached(const Society &s, const SocietyWorld &world, const GroundMap &g, UpheavalKind kind,
                            int32_t feature, double reach_km) {
    std::vector<size_t> out;
    for (size_t i = 0; i < s.groups.size(); ++i)
        if (g.distance_km(kind, feature, world.grid().center(s.groups[i].cell)) <= reach_km) out.push_back(i);
    return out;
}

void signs(Ctx &x, const GroundMap &g, UpheavalKind kind, int32_t feature, const Upheaval &next) {
    Society &s = x.s;
    GroundMark &m = mark_for(s.ground_marks, kind, feature, next.slot);
    if (m.told & 1) return;
    m.told |= 1;
    const double reach = kind == UpheavalKind::Eruption ? g.volcanoes[feature].ash_km : g.faults[feature].reach_km;
    const auto near = reached(s, x.world, g, kind, feature, reach);
    if (near.empty()) return;  // no one to notice
    double people_near = 0.0;
    for (const size_t i : near) people_near += s.groups[i].population;
    const std::string name = feature_name(g, x.world.seed(), kind, feature, &x.world.names());
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Upheaval;
    e.has_place = true;
    e.place = g.where(kind, feature);
    e.people = s.groups[near.front()].people;
    if (kind == UpheavalKind::Eruption) {
        e.title = "The mountain stirs: " + name;
        e.text = "Steam rises from " + name + ", the springs around it run warm, and the ground trembles at night.";
        e.cause = "Magma is gathering beneath it. Volcanoes stir like this for years, sometimes decades, before they erupt.";
        e.next = "It may erupt within a generation. You can bleed its pressure away (Ease the ground) before it does.";
    } else {
        e.title = "Tremors at " + name;
        e.text = "Small tremors shake " + name + ", again and again.";
        e.cause = "Strain is building where two plates grind past each other; small shocks can come before a large one.";
        e.next = "A strong earthquake may come within a few years. You can let the fault creep (Ease the ground) before it does.";
    }
    e.effect = sentence(people_words(people_near)) + " live within its reach.";
    m.record = s.add(e).id;
    news::Event ev;
    ev.kind = kInterruptStirring;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = e.place;
    ev.people = people_near;
    ev.place_name = name;
    notify_event(x, std::move(ev));
}

void strike(Ctx &x, const GroundMap &g, const Upheaval &u) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    GroundMark &m = mark_for(s.ground_marks, u.kind, u.feature, u.slot);
    if (m.told & 2) return;
    const bool eruption = u.kind == UpheavalKind::Eruption;
    const double reach = eruption ? g.volcanoes[u.feature].ash_km : g.faults[u.feature].reach_km;
    const auto near = reached(s, world, g, u.kind, u.feature, reach);
    // The gap: a people struck hard is spared again for a while; the ground holds.
    double hold_until = -1e9;
    for (const size_t i : near)
        hold_until = std::max(hold_until, people_hit_years(s, s.groups[i].people) + upheaval::kGapYears);
    if (hold_until > u.years) {
        m.hold_years += hold_until - u.years + 1.0;
        world.sync_ground(s.ground_marks);
        return;
    }
    m.told |= 2;
    s.recent_upheavals.push_back(u);
    if (s.recent_upheavals.size() > upheaval::kMaxRecent) s.recent_upheavals.erase(s.recent_upheavals.begin());
    const std::string name = feature_name(g, world.seed(), u.kind, u.feature, &world.names());
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Upheaval;
    e.has_place = true;
    e.place = g.where(u.kind, u.feature);
    e.cause_record = m.record;
    double dead = 0.0, lost = 0.0, people = 0.0;
    std::vector<int32_t> peoples_hit;
    for (const size_t i : near) {
        Group &grp = s.groups[i];
        const double km = g.distance_km(u.kind, u.feature, world.grid().center(grp.cell));
        const double fall = std::clamp(1.0 - km / reach, 0.0, 1.0);
        double die = 0.0, take = 0.0;
        if (eruption) {
            const double core = g.volcanoes[u.feature].reach_km * (u.size >= 2 ? 1.6 : 1.0);
            if (km <= core) {
                die = u.size >= 2 ? 0.12 : 0.06;
                take = u.size >= 2 ? 0.8 : 0.6;
            } else {
                die = 0.0;
                take = (u.size >= 2 ? 0.4 : 0.25) * fall;
            }
            // Ash on the fields: this year's crop is buried.
            grp.grown *= 1.0 - (km <= core ? 1.0 : 0.6 * fall);
            grp.grown_natural *= 1.0 - (km <= core ? 1.0 : 0.6 * fall);
        } else {
            const bool walls = grp.survival.home == Home::Village;
            die = (walls ? 0.03 : 0.005) * fall * (u.size >= 2 ? 1.5 : 1.0);
            take = (walls ? 0.25 : 0.05) * fall;
        }
        const double d = std::min(grp.population * die, std::max(0.0, grp.population - people::kMinGroup));
        const double t = grp.stores * take;
        econ_take(grp, t, false);
        grp.population -= d;
        lose_people(s, grp, d, 0.0);
        dead += d;
        lost += t;
        people += grp.population + d;
        if (std::find(peoples_hit.begin(), peoples_hit.end(), grp.people) == peoples_hit.end())
            peoples_hit.push_back(grp.people);
        if (d > 0.5 || t > 1.0) people_hit(s, grp.people, u.years);
    }
    if (!peoples_hit.empty()) e.people = peoples_hit.front();
    if (eruption) {
        e.title = (u.size >= 2 ? "A great eruption: " : "Fire from ") + name;
        e.text = u.size >= 2 ? sentence(name) + " blew apart. Ash darkened the sky for days and fell over the land far around."
                             : sentence(name) + " erupted: ash and burning clouds poured down its slopes.";
        e.cause = g.volcanoes[u.feature].kind == VolcanoKind::Arc
                      ? "A plate dives beneath the land here; the rock it carries down melts and rises."
                      : g.volcanoes[u.feature].kind == VolcanoKind::Rift
                            ? "The land is pulling apart here, and molten rock rises into the gap."
                            : "A plume of hot rock rises from deep in the mantle beneath it.";
        e.next = "The ash will weather into rich soil; in a few years the fields around it will bear more than before.";
        if (u.size >= 2) e.next += " Its haze will dim the sun for a year or two: expect a cold summer.";
    } else {
        e.title = (u.size >= 2 ? "A great earthquake at " : "The ground shook at ") + name;
        e.text = "The earth heaved and split; walls and granaries fell.";
        e.cause = std::string("Two plates grind against each other here: ") + boundary_name(g.faults[u.feature].kind) +
                  ". The strain they build breaks loose all at once.";
        e.next = "They will rebuild; the fault will be quiet for a long while, then build its strain again.";
    }
    if (near.empty()) {
        e.effect = "No one lives near enough to be harmed.";
    } else {
        e.effect = sentence(people_words(people)) + " lived within reach. " +
                   (dead >= 1.0 ? sentence(people_words(dead)) + " died; " : std::string("No one died; ")) +
                   "about " + thousands(std::round(lost)) + " years' food for one person was lost.";
        e.has_before = true;
        e.before_people = people;
        e.has_after = true;
        e.after_people = people - dead;
    }
    m.record = s.add(e).id;
    if (!near.empty()) {
        news::Event ev;
        ev.kind = kInterruptUpheaval;
        ev.text = e.title;
        ev.has_place = true;
        ev.place = e.place;
        ev.people = people;
        ev.people_id = peoples_hit.empty() ? -1 : peoples_hit.front();
        ev.place_name = name;
        if (u.size >= 2) ev.first = news::FirstScope::Landmass;
        notify_event(x, std::move(ev));
    }
}

}  // namespace

void seasonal_ground(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const GroundMap *g = world.ground();
    if (!g || s.groups.empty()) return;
    const double from = s.season_start_years, to = s.season_end_years();
    const double reach = s.known_km + upheaval::kSightMarginKm;
    for (int kind = 0; kind < 2; ++kind) {
        const UpheavalKind k = static_cast<UpheavalKind>(kind);
        const int32_t count = static_cast<int32_t>(kind == 0 ? g->volcanoes.size() : g->faults.size());
        const double lead = kind == 0 ? upheaval::kStirYears : upheaval::kTremorYears;
        for (int32_t f = 0; f < count; ++f) {
            if (kind == 1 && g->faults[f].kind == Boundary::Ridge) continue;  // the deep sea floor
            if (world.distance_km(world.home(), g->where(k, f)) > reach && !near_known(s, world, g->where(k, f), upheaval::kSightMarginKm))
                continue;
            for (const Upheaval &u : upheavals_between(world.seed(), *g, s.ground_marks, k, f, from, to)) strike(x, *g, u);
            const Upheaval next = next_upheaval(world.seed(), *g, s.ground_marks, k, f, to);
            if (next.feature >= 0 && next.years - to <= lead) signs(x, *g, k, f, next);
        }
    }
    // A cold summer from a great eruption anywhere: told once, at the year's start, where people live under it.
    if (s.season_of_year() == 0) {
        const int32_t year = s.year_index();
        const WeatherYear &w = world.year(year);
        const double cold = std::max(w.cold_north_c, w.cold_south_c);
        if (cold > 0.0 && w.cold_volcano >= 0) {
            bool under = false;
            for (const Group &grp : s.groups) {
                const bool north = world.grid().center(grp.cell).z >= 0.0;
                under = under || (north ? w.cold_north_c : w.cold_south_c) > 0.0;
            }
            const Upheaval when{UpheavalKind::Eruption, w.cold_volcano, -1000000 - year, w.cold_years, 2};
            GroundMark &m = mark_for(s.ground_marks, when.kind, when.feature, when.slot);
            if (under && !(m.told & 4)) {
                m.told |= 4;
                const Vec3 &at = g->where(UpheavalKind::Eruption, w.cold_volcano);
                const double km = world.distance_km(world.home(), at);
                RecordEntry e;
                e.years = x.now;
                e.kind = RecordKind::Upheaval;
                e.title = "A summer without warmth";
                e.text = "A thin haze hangs in the sky; the sun is pale and the summer cold.";
                e.cause = "A great eruption: " + feature_name(*g, world.seed(), UpheavalKind::Eruption, w.cold_volcano, &world.names()) +
                          (!knows_place(s, world, at) ? ", " + km_words(km) + " away, far beyond the land the people know. "
                                           : ". ") +
                          "Its haze veils the sun over half the world, or all of it from the tropics, for a year or two.";
                e.next = "Crops grow slowly in the cold; where the summer is already short, the harvest may fail.";
                e.has_place = true;
                e.place = at;
                s.add(e);
            }
        }
    }
}

}  // namespace detail

}  // namespace societas
