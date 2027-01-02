// Technology web Phase 7: water, filth, the sicknesses people give each other, and power (sim/civic.h).
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "society_internal.h"
#include "stock.h"

namespace societas {
namespace civic {

const char *sickness_name(int k) { return k == kFever ? "the spotted fever" : "the flux"; }

void Place::save(ByteWriter &w) const {
    for (const float v : {supply, clean, wells_for, drains_for, wells, drains, mill, power, heat, lift, pump, sick, shut_until}) w.put(v);
    w.put(static_cast<uint8_t>(drive));
    w.put(static_cast<uint8_t>(mill_idle));
    w.put(static_cast<uint8_t>(furnace_idle));
    for (int k = 0; k < kSicknesses; ++k) {
        w.put(immune[static_cast<size_t>(k)]);
        w.put(struck[static_cast<size_t>(k)]);
        w.put(outbreak[static_cast<size_t>(k)]);
    }
}

bool Place::load(ByteReader &r, size_t outbreaks) {
    const auto share = [&](float &v) { return r.get(v) && v >= 0.0f && v <= 1.0f; };
    const auto count = [&](float &v) { return r.get(v) && std::isfinite(v) && v >= 0.0f; };
    const auto year = [&](float &v) { return r.get(v) && std::isfinite(v); };
    uint8_t d = 0, mi = 0, fi = 0;
    if (!share(supply) || !share(clean) || !count(wells_for) || !count(drains_for) || !share(wells) || !share(drains) ||
        !share(mill) || !share(power) || !share(heat) || !share(lift) || !share(pump) || !share(sick) || !year(shut_until) ||
        !r.get(d) || d > 2 || !r.get(mi) || mi > kLastIdle || !r.get(fi) || fi > kLastIdle)
        return false;
    drive = static_cast<Power>(d);
    mill_idle = static_cast<Idle>(mi);
    furnace_idle = static_cast<Idle>(fi);
    for (int k = 0; k < kSicknesses; ++k) {
        const size_t i = static_cast<size_t>(k);
        if (!share(immune[i]) || !year(struck[i]) || !r.get(outbreak[i]) || outbreak[i] < kNoOutbreak ||
            (outbreak[i] >= 0 && static_cast<size_t>(outbreak[i]) >= outbreaks))
            return false;
    }
    return true;
}

void State::save(ByteWriter &w) const {
    w.put(static_cast<uint32_t>(outbreaks.size()));
    for (const Epidemic &o : outbreaks) {
        w.put(o.kind);
        w.put(o.told);
        w.put(o.cell);
        w.put(o.group);
        w.put(o.people);
        w.put(o.places);
        w.put(o.dead);
        w.put(o.began);
        w.put(o.last);
    }
    for (const double v : dead) w.put(v);
    w.put(fouled);
    w.put(shut);
    w.put<uint8_t>((told_shut ? 1 : 0) | (told_mill ? 2 : 0));
}

bool State::load(ByteReader &r, int cells) {
    uint32_t n = 0;
    if (!r.get(n) || n > r.remaining() / 26) return false;
    outbreaks.assign(n, Epidemic{});
    for (Epidemic &o : outbreaks)
        if (!r.get(o.kind) || o.kind >= kSicknesses || !r.get(o.told) || o.told > 2 || !r.get(o.cell) || o.cell < 0 || o.cell >= cells ||
            !r.get(o.group) || !r.get(o.people) || !r.get(o.places) || o.places < 0 || !r.get(o.dead) || !std::isfinite(o.dead) ||
            !r.get(o.began) || !std::isfinite(o.began) || !r.get(o.last) || !std::isfinite(o.last))
            return false;
    uint8_t told = 0;
    for (double &v : dead)
        if (!r.get(v) || !std::isfinite(v) || v < 0.0) return false;
    if (!r.get(fouled) || !std::isfinite(fouled) || fouled < 0.0 || !r.get(shut) || shut < 0 || !r.get(told) || told > 3) return false;
    told_shut = (told & 1) != 0;
    told_mill = (told & 2) != 0;
    return true;
}

namespace {

// What one cell's river, lake or springs can water. Heat takes back rain: a spring in hot country
// gives far less than one under the same rain in a cool one.
double cell_water(SocietyWorld &world, int cell) {
    const LandYield &y = world.land(cell);
    if (y.river) return kRiverServes + 3.0 * kRiverServes * std::clamp(std::log10(1.0 + y.flow_km3) / 2.0, 0.0, 1.0);
    if (y.lake_shore) return kLakeServes;
    const double wet = std::clamp((y.rain_mm - 100.0 - 10.0 * std::max(0.0, static_cast<double>(y.temp_c))) / 700.0, 0.0, 1.0);
    return kSpringServes + kRainServes * wet * std::sqrt(wet);
}

}  // namespace

double natural_water(SocietyWorld &world, const Group &g) {
    double serves = cell_water(world, g.cell);
    // A town that has grown into the land beside it draws on that land's water too, though only what
    // can be carried in.
    for (const int32_t c : g.extent) serves += kCarriedIn * cell_water(world, c);
    return serves;
}

double dig_ground(SocietyWorld &world, const Group &g) {
    const LandYield &y = world.land(g.cell);
    return y.river || y.lake_shore ? 1.0 : std::clamp((y.rain_mm - 100.0) / 300.0, 0.0, 1.0);
}

double fouling(SocietyWorld &world, const Group &g) {
    const LandYield &y = world.land(g.cell);
    const double foul = std::clamp((g.population - kFoulFrom) / (kFoulFull - kFoulFrom), 0.0, 1.0);
    return foul * (y.river ? kFlowing : 1.0);
}

double stream_power(SocietyWorld &world, const Group &g) {
    const LandYield &y = world.land(g.cell);
    if (!y.river || y.flow_km3 <= 0.0) return 0.0;
    double p = 0.3 + 0.4 * std::clamp(std::log10(1.0 + y.flow_km3), 0.0, 1.0) + 0.3 * std::clamp(world.slope_m_per_km(g.cell) / 4.0, 0.0, 1.0);
    if (y.temp_c < -2.0) p *= 0.4;  // frozen half the year
    return std::clamp(p, 0.0, 1.0);
}

double wind_power(SocietyWorld &world, const Group &g) {
    const LandYield &y = world.land(g.cell);
    double p = std::clamp((world.wind_ms(g.cell) - 2.0) / 5.0, 0.0, 1.0) + (y.coast ? 0.2 : 0.0);
    p *= 1.0 - 0.7 * std::clamp(y.forest, 0.0, 1.0);  // trees break the wind
    return std::clamp(p, 0.0, 1.0);
}

double memory_of(const Group &g, int k, double now) {
    const double ago = now - g.civics.struck[static_cast<size_t>(k)];
    return ago < 0.0 ? 1.0 : std::clamp(1.0 - ago / kRemembered, 0.0, 1.0);
}

bool gates_shut(const Group &g, double now) { return now < g.civics.shut_until; }

uint32_t seen(const Group &g, double now) {
    using namespace culture;
    const Place &c = g.civics;
    if (g.survival.mobile()) return 0u;
    uint32_t v = 0u;
    if (c.power >= 0.15f) v |= c.drive == Power::Water ? kSeenWaterTurns : c.drive == Power::Wind ? kSeenWindTurns : 0u;
    // One well where they are dug at all, and more as more are dug.
    if (g.culture.uses(kWells)) v |= static_cast<uint32_t>(std::min(6, 1 + static_cast<int>(c.wells_for / 1500.0f))) << kSeenWells;
    if (g.culture.uses(kDrains) && c.drains > 0.15f) v |= kSeenDrains;
    if (g.culture.uses(kGuardedSprings) && c.drains > 0.15f) v |= kSeenSprings;
    if (g.culture.uses(kFurnaces)) v |= kSeenFurnace | (c.heat >= 0.15f ? kSeenFurnaceLit : 0u);
    const uint32_t sick = c.sick > 0.25f ? 3u : c.sick > 0.1f ? 2u : c.sick > 0.02f ? 1u : 0u;
    v |= sick << kSeenSick;
    if (gates_shut(g, now)) v |= kSeenShut;
    if (g.culture.uses(kTending)) v |= kSeenTending;
    if (c.lift >= 0.15f) v |= kSeenLiftTurns;
    if (c.pump >= 0.15f) v |= kSeenPumpTurns;
    return v;
}

}  // namespace civic

double mill_saving(const Group &g) {
    return g.way == Way::Farming ? civic::kMillSaves * g.civics.power + civic::kFurnaceSaves * g.civics.heat : 0.0;
}

double civic_hands(const Group &g) {
    return civic::kCarryHands * (1.0 - g.civics.supply) + civic::kCareHands * g.culture.use[culture::kTending] + 0.3 * g.civics.sick;
}

double thirst_factor(const Group &g) {
    return g.survival.mobile() ? 1.0 : 1.0 - civic::kThirstBirths * (1.0 - g.civics.supply);
}

namespace detail {

using namespace civic;
using culture::kDrains;
using culture::kFurnaces;
using culture::kGuardedSprings;
using culture::kIsolation;
using culture::kPumps;
using culture::kTending;
using culture::kWaterLift;
using culture::kWatermill;
using culture::kWells;
using culture::kWindmill;

namespace {

// Works sized for so many: dug toward what is wanted while there are hands and timber, and lost without.
void keep_works(float &served, float &condition, bool wanted, double target, bool can) {
    if (wanted && can) {
        condition = static_cast<float>(std::min(1.0, condition + kMendYear));
        if (target > served) served = static_cast<float>(served + (target - served) * kDigYear);
    } else {
        condition = static_cast<float>(std::max(0.0, condition - kDecayYear));
        if (condition <= 0.0f) served = 0.0f;
    }
}

double burn(Group &g, double want) {
    const double take = std::clamp(g.econ.stock[economy::kTimber], 0.0, want);
    detail::consume_stock(g, economy::kTimber, take);
    return take;
}

void yearly_works(Ctx &x, Group &g) {
    SocietyWorld &world = x.world;
    Place &c = g.civics;
    if (g.survival.mobile()) {
        const Place was = c;  // a camp moves on from its filth and leaves its works; what it has lived through, it keeps
        c = Place{};
        c.immune = was.immune;
        c.struck = was.struck;
        c.outbreak = was.outbreak;
        return;
    }
    const double n = std::max(1.0, g.population);
    const LandYield &y = world.land(g.cell);
    const auto &use = g.culture.use;
    const bool can = g.econ.timber_met >= 0.6 && !g.econ.hungry_year;

    // Water: what lies at hand in this year's weather, and what was dug for.
    const double natural = natural_water(world, g);
    const double weather = std::clamp(y.river ? g.harvest_river : g.harvest_rain, 0.55, 1.1);
    const double wells_want = std::min(kWellsServe * dig_ground(world, g), kWorksAhead * std::max(0.0, n - 0.8 * natural));
    keep_works(c.wells_for, c.wells, g.culture.uses(kWells), wells_want, can);
    const bool guards = g.culture.uses(kGuardedSprings) || g.culture.uses(kDrains);
    keep_works(c.drains_for, c.drains, guards, kWorksAhead * n, can);
    if (guards || g.culture.uses(kWells)) burn(g, kWorksTimber * std::min(n, static_cast<double>(c.wells_for) + 0.2 * c.drains_for));
    c.supply = static_cast<float>(std::clamp((natural * weather + static_cast<double>(c.wells_for) * c.wells) / n, 0.0, 1.0));
    const double cover = std::min(1.0, c.drains_for / n) * c.drains;
    const double works = industry::kSmokeFoul * g.works.smoke;  // waste from furnaces and engines
    const double foul = std::min(1.0, fouling(world, g) + works) * (1.0 - kSpringGuard * cover * use[kGuardedSprings]) * (1.0 - kDrainsClear * cover * use[kDrains]);
    c.clean = static_cast<float>(std::clamp(1.0 - foul, 0.0, 1.0));

    // Power: a wheel in a stream or sails in the wind, and what they drive.
    const bool water = use[kWatermill] > 0.0f, wind = use[kWindmill] > 0.0f;
    const bool machines = water || wind || use[kWaterLift] > 0.0f || use[kFurnaces] > 0.0f || use[kPumps] > 0.0f;
    if (machines && can)
        c.mill = static_cast<float>(std::min(1.0, c.mill + kMendYear));
    else
        c.mill = static_cast<float>(std::max(0.0, c.mill - kDecayYear));
    if (water || wind) burn(g, kMillTimber * n * std::max(use[kWatermill], use[kWindmill]));
    const double turns = use[kWatermill] * stream_power(world, g) * std::clamp(g.harvest_river, 0.0, 1.0);
    const double blows = use[kWindmill] * wind_power(world, g);
    c.drive = !water && !wind ? Power::None : water && (!wind || turns >= blows) ? Power::Water : Power::Wind;
    c.power = static_cast<float>(std::clamp(std::max(turns, blows) * c.mill, 0.0, 1.0));
    c.mill_idle = c.drive == Power::None || c.power >= 0.15f ? Idle::Working
                  : c.mill < 0.5f                             ? Idle::Upkeep
                  : c.drive == Power::Water                   ? Idle::Stream
                                                              : Idle::Wind;
    c.lift = y.river ? static_cast<float>(use[kWaterLift] * c.mill * std::clamp(g.harvest_river, 0.0, 1.0)) : 0.0f;
    c.heat = 0.0f;
    c.furnace_idle = Idle::Working;
    if (use[kFurnaces] > 0.0f) {
        const double want = kFurnaceWood * n * use[kFurnaces];
        const double coal = 2.0 * mineral_share(g, economy::kCoal);
        const double lit = std::clamp(coal + (want > 0.0 ? burn(g, want * std::max(0.0, 1.0 - coal)) / want : 0.0), 0.0, 1.0);
        c.heat = static_cast<float>(use[kFurnaces] * lit * c.mill);
        if (c.heat < 0.15f) c.furnace_idle = c.mill < 0.5f ? Idle::Upkeep : Idle::Fuel;
    }
    c.pump = static_cast<float>(use[kPumps] * c.mill * (c.power > 0.1f || c.lift > 0.1f ? 1.0 : 0.0));
}

// --- Sickness --------------------------------------------------------------------------------------

struct Rising {
    Epidemic o;
    int32_t index = kNoOutbreak;  // in the kept list, once it is
    std::vector<uint32_t> struck;  // groups this year
    size_t source = 0;
};

// Who meets whom in a year: villages joined by a trade link that is open, and off screen those of one region.
std::vector<std::vector<uint32_t>> ties_of(Ctx &x) {
    Society &s = x.s;
    std::vector<std::vector<uint32_t>> ties(s.groups.size());
    std::vector<int32_t> at(static_cast<size_t>(std::max(0, s.next_group)), -1);
    for (size_t i = 0; i < s.groups.size(); ++i)
        if (s.groups[i].id >= 0 && s.groups[i].id < s.next_group) at[static_cast<size_t>(s.groups[i].id)] = static_cast<int32_t>(i);
    const auto join = [&](size_t a, size_t b) {
        ties[a].push_back(static_cast<uint32_t>(b));
        ties[b].push_back(static_cast<uint32_t>(a));
    };
    for (const TradeLink &l : s.links) {
        if (l.a < 0 || l.b < 0 || l.a >= s.next_group || l.b >= s.next_group) continue;
        const int32_t a = at[static_cast<size_t>(l.a)], b = at[static_cast<size_t>(l.b)];
        if (a < 0 || b < 0 || !link_closed(x, l, &at).empty()) continue;
        join(static_cast<size_t>(a), static_cast<size_t>(b));
    }
    if (s.aggregates.any) {
        std::vector<std::pair<int32_t, size_t>> away;
        for (size_t i = 0; i < s.groups.size(); ++i)
            if (s.groups[i].merged && s.groups[i].population > 0.0 && !s.groups[i].survival.mobile())
                away.emplace_back(x.world.region_of(s.groups[i].cell), i);
        std::sort(away.begin(), away.end());
        // Each village there with the three beside it in the list: a web about as close as trade makes.
        for (size_t k = 0; k < away.size(); ++k)
            for (size_t j = k + 1; j < away.size() && j <= k + 3 && away[j].first == away[k].first; ++j)
                join(away[k].second, away[j].second);
    }
    return ties;
}

std::string named(const Group &g) { return g.name.empty() ? g.place : g.name; }

void tell_shut(Ctx &x, const Group &g) {
    Society &s = x.s;
    if (s.civics.told_shut) return;
    s.civics.told_shut = true;
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Culture;
    e.title = sentence(town(g)) + " shuts its gates against sickness";
    e.text = "Nobody is let in from the villages where people lie sick.";
    e.cause = "They remember what came in with travellers before.";
    e.effect = "Less sickness reaches them, and nothing else does either: no food or goods come by the road while the gates are shut.";
    e.has_place = true;
    e.place = x.world.grid().center(g.cell);
    e.people = g.people;
    s.add(e);
}

bool great(const Epidemic &o) { return o.dead >= 2000.0f || o.places >= 15; }

// The people it rose among: with those it has killed, and as they are now.
void count_them(const Society &s, RecordEntry &e, const Epidemic &o) {
    double now_there = 0.0;
    for (const Group &g : s.groups) now_there += g.people == o.people ? g.population : 0.0;
    e.has_before = e.has_after = true;
    e.before_people = now_there + o.dead;
    e.after_people = now_there;
}

void tell_outbreaks(Ctx &x, const std::vector<Rising> &rising) {
    Society &s = x.s;
    // One a year at most: the worst of those not yet told that is the first of its kind, or great.
    int32_t best = -1;
    bool best_first = false;
    for (const Rising &r : rising) {
        if (r.index < 0) continue;
        const Epidemic &o = s.civics.outbreaks[static_cast<size_t>(r.index)];
        if (o.told) continue;
        bool first = true;
        for (const Epidemic &p : s.civics.outbreaks) first = first && !(p.kind == o.kind && p.told);
        if (!first && !great(o)) continue;
        if (best < 0 || (first && !best_first) ||
            (first == best_first && o.dead > s.civics.outbreaks[static_cast<size_t>(best)].dead)) {
            best = r.index;
            best_first = first;
        }
    }
    if (best >= 0) {
        Epidemic &o = s.civics.outbreaks[static_cast<size_t>(best)];
        o.told = 1;
        const Group *g = s.group(o.group);
        const std::string where = g ? named(*g) : x.world.place_of(o.cell);
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Problem;
        e.title = std::string(o.kind == kFever ? "A spotted fever" : "The flux") + " goes out from " + where;
        e.text = "It began at " + where + " and has reached " + thousands(static_cast<double>(o.places)) +
                 (o.places == 1 ? " village. " : " villages. ") + sentence(people_words(o.dead)) + " have died.";
        e.cause = o.kind == kFever ? "Many people close together and many travellers between them: it passes from one to the next."
                                   : "So many live beside the same water that it is fouled, and those who drink it fall sick.";
        e.next = o.kind == kFever ? "It follows their roads and boats. Villages with no ties to the sick are safe."
                                  : "Clean water stops it: guarded springs, drains, or fewer people on the same stream.";
        e.has_place = true;
        e.place = x.world.grid().center(o.cell);
        e.people = o.people;
        count_them(s, e, o);
        s.add(e);
        if (best_first) {
            news::Event ev;
            ev.kind = kInterruptWarning;
            ev.text = e.title;
            ev.has_place = true;
            ev.place = e.place;
            ev.group_id = o.group;
            ev.people_id = o.people;
            ev.people = o.dead;
            ev.place_name = where;
            ev.first = news::FirstScope::World;
            notify_event(x, std::move(ev));
        }
    }
    // The end of each it told of.
    for (Epidemic &o : s.civics.outbreaks) {
        if (o.told != 1 || x.now - o.last < 1.5) continue;
        o.told = 2;
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Problem;
        e.title = std::string(o.kind == kFever ? "The spotted fever" : "The flux") + " from " + x.world.place_of(o.cell) + " has burned out";
        e.text = "It struck " + thousands(static_cast<double>(o.places)) + (o.places == 1 ? " village" : " villages") + " and killed " +
                 people_words(o.dead) + ".";
        e.cause = "Those it reached have had it, or keep it off, and it found no one new.";
        e.next = "The living remember it. Their grandchildren will not have had it.";
        e.has_place = true;
        e.place = x.world.grid().center(o.cell);
        e.people = o.people;
        count_them(s, e, o);
        s.add(e);
    }
}

void yearly_contagion(Ctx &x) {
    Society &s = x.s;
    State &st = s.civics;
    const size_t n = s.groups.size();
    if (n == 0) return;
    const uint64_t seed = x.world.seed() ^ 0x7C0A7A6E107ull;
    const uint64_t year = static_cast<uint64_t>(s.year_index());
    const float now = static_cast<float>(x.now);
    const auto ties = ties_of(x);
    for (Group &g : s.groups) {
        g.civics.sick = 0.0f;
        for (float &v : g.civics.immune) v = static_cast<float>(v * (1.0 - kImmuneLost));
    }
    const auto settled = [&](size_t i) { return !s.groups[i].survival.mobile() && s.groups[i].population > people::kMinGroup; };
    const auto open = [&](size_t i, int k) {
        const Group &g = s.groups[i];
        return settled(i) && now - g.civics.struck[static_cast<size_t>(k)] >= kAgain && g.civics.immune[static_cast<size_t>(k)] < kSpared;
    };

    for (int k = 0; k < kSicknesses; ++k) {
        const size_t slot = static_cast<size_t>(k);
        std::vector<Rising> rising;
        std::vector<std::pair<uint32_t, int32_t>> front;  // a sick village, and its outbreak's place in `rising`
        // Those still sick from last year carry it on.
        std::vector<int32_t> carried(st.outbreaks.size(), -1);
        for (size_t i = 0; i < n; ++i) {
            const Group &g = s.groups[i];
            const float ago = now - g.civics.struck[slot];
            if (!settled(i) || ago <= 0.0f || ago > 1.5f) continue;
            const int32_t old = g.civics.outbreak[slot];
            int32_t r = old >= 0 ? carried[static_cast<size_t>(old)] : -1;
            if (r < 0) {
                Rising next;
                if (old >= 0) {
                    next.index = old;
                } else {
                    next.o.kind = static_cast<uint8_t>(k);
                    next.o.cell = g.cell;
                    next.o.group = g.id;
                    next.o.people = g.people;
                    next.o.began = g.civics.struck[slot];
                    next.o.places = 1;
                }
                next.source = i;
                r = static_cast<int32_t>(rising.size());
                rising.push_back(std::move(next));
                if (old >= 0) carried[static_cast<size_t>(old)] = r;
            }
            front.emplace_back(static_cast<uint32_t>(i), r);
        }
        // New ones: the flux out of fouled water, a fever out of a great town with many ties.
        for (size_t i = 0; i < n; ++i) {
            if (!open(i, k)) continue;
            const Group &g = s.groups[i];
            double p = 0.0;
            if (k == kFlux)
                p = g.population >= kFluxFrom ? kFluxRise * std::max(0.0, 1.0 - g.civics.clean - 0.15) : 0.0;
            else
                p = g.population >= kFeverFrom ? kFeverRise * std::min(1.0, static_cast<double>(ties[i].size()) / 6.0) : 0.0;
            if (p <= 0.0 || unit(key_of(seed, year, static_cast<uint64_t>(g.id), static_cast<uint64_t>(k))) >= p) continue;
            Rising next;
            next.o.kind = static_cast<uint8_t>(k);
            next.o.cell = g.cell;
            next.o.group = g.id;
            next.o.people = g.people;
            next.o.began = now;
            next.source = i;
            next.struck.push_back(static_cast<uint32_t>(i));
            s.groups[i].civics.struck[slot] = now;
            front.emplace_back(static_cast<uint32_t>(i), static_cast<int32_t>(rising.size()));
            rising.push_back(std::move(next));
        }
        // From village to village along the ties, a few in a year.
        for (int hop = 0; hop < kHops && !front.empty(); ++hop) {
            // Those beside the sick who keep the sick apart shut their gates first.
            for (const auto &[from, r] : front)
                for (const uint32_t to : ties[from]) {
                    Group &g = s.groups[to];
                    if (!g.culture.uses(kIsolation) || gates_shut(g, x.now) || !settled(to)) continue;
                    g.civics.shut_until = now + 0.9f;
                    ++st.shut;
                    tell_shut(x, g);
                }
            std::vector<std::pair<uint32_t, int32_t>> next;
            for (const auto &[from, r] : front)
                for (const uint32_t to : ties[from]) {
                    if (!open(to, k)) continue;
                    const Group &g = s.groups[to];
                    double p = k == kFever ? kFeverPass : kFluxPass * (1.0 - g.civics.clean);
                    if (gates_shut(g, x.now)) p *= 1.0 - kShutStops * g.culture.use[kIsolation];
                    const uint64_t pair = (static_cast<uint64_t>(static_cast<uint32_t>(s.groups[from].id)) << 32) |
                                          static_cast<uint32_t>(g.id);
                    if (unit(key_of(seed ^ 0x9A55ull, year, pair, static_cast<uint64_t>(k))) >= p) continue;
                    s.groups[to].civics.struck[slot] = now;
                    rising[static_cast<size_t>(r)].struck.push_back(to);
                    next.emplace_back(to, r);
                }
            front = std::move(next);
        }
        // What it costs, and what is kept of its course.
        for (Rising &r : rising) {
            if (r.struck.empty()) continue;
            double dead_here = 0.0;
            for (const uint32_t i : r.struck) {
                Group &g = s.groups[i];
                Place &c = g.civics;
                const double attack = k == kFlux ? 0.1 + 0.4 * (1.0 - c.clean)
                                                 : (1.0 - c.immune[slot]) * (0.25 + 0.35 * std::clamp(g.population / 6000.0, 0.0, 1.0));
                const double fatality = (k == kFlux ? kFluxDeaths : kFeverDeaths) * (1.0 - kCareSaves * g.culture.use[kTending]);
                const double d = std::clamp(g.population * attack * fatality, 0.0, std::max(0.0, g.population - people::kMinGroup));
                g.population -= d;
                lose_people(s, g, d, 0.0);
                s.year_deaths += d;
                dead_here += d;
                c.sick = static_cast<float>(std::clamp(c.sick + attack, 0.0, 1.0));
                if (k == kFever) c.immune[slot] = static_cast<float>(std::clamp(c.immune[slot] + attack * (1.0 - c.immune[slot]), 0.0, 1.0));
                g.culture.trouble(kTending, 1.0);
                if (k == kFlux) {
                    g.culture.trouble(kGuardedSprings, 1.0);
                    g.culture.trouble(kDrains, 1.0);
                } else {
                    g.culture.trouble(kIsolation, 1.0);
                }
            }
            st.dead[slot] += dead_here;
            // Only what travels, or kills many, is kept: a bad summer in one village is not history.
            if (r.index < 0 && (r.o.places + static_cast<int32_t>(r.struck.size()) >= 2 || dead_here >= 200.0) &&
                st.outbreaks.size() < kMostOutbreaks) {
                r.index = static_cast<int32_t>(st.outbreaks.size());
                st.outbreaks.push_back(r.o);
            }
            if (r.index >= 0) {
                Epidemic &o = st.outbreaks[static_cast<size_t>(r.index)];
                o.places += static_cast<int32_t>(r.struck.size());
                o.dead += static_cast<float>(dead_here);
                o.last = now;
            }
            for (const uint32_t i : r.struck) s.groups[i].civics.outbreak[slot] = r.index;
        }
        tell_outbreaks(x, rising);
    }
}

}  // namespace

// The year's water, works and machines, and then what sickness goes round.
void yearly_civic(Ctx &x) {
    Society &s = x.s;
    for (Group &g : s.groups) {
        yearly_works(x, g);
        // Fouled water wears at a place every year, sickness or none.
        const double d = std::clamp(g.population * kFoulDeaths * (1.0 - g.civics.clean), 0.0, std::max(0.0, g.population - people::kMinGroup));
        if (d > 0.0) {
            g.population -= d;
            lose_people(s, g, d, 0.0);
            s.year_deaths += d;
            s.civics.fouled += d;
        }
        if (!s.civics.told_mill && g.civics.power >= 0.3f) {
            s.civics.told_mill = true;
            RecordEntry e;
            e.years = x.now;
            e.kind = RecordKind::Culture;
            e.title = sentence(town(g)) + (g.civics.drive == Power::Water ? " sets its stream to grinding" : " sets the wind to grinding");
            e.text = "A wheel does what took hours of hands every day.";
            e.cause = "Many mouths to grind for, and a force at hand that does not tire.";
            e.effect = "Some who ground grain are free for other work. The wheel must be mended, with timber, every year.";
            e.has_place = true;
            e.place = x.world.grid().center(g.cell);
            e.people = g.people;
            s.add(e);
        }
    }
    yearly_contagion(x);
}

}  // namespace detail
}  // namespace societas
