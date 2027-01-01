// What great storms do to people, and what people make of it: see sim/storm_lore.h.
#include "societas/sim/storm_lore.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "society_internal.h"
#include "societas/sim/eon.h"
#include "societas/util/parallel.h"

namespace societas {

using namespace detail;

namespace storm_lore {
namespace {

double smooth(double a, double b, double x) {
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

}  // namespace

double wind_at(storms::Kind kind, double wind_ms, double radius_km, double km) {
    if (!(radius_km > 0.0)) return 0.0;
    const double r = km / radius_km;
    // As the sky's own picture has it (storms::local): round a cyclone's middle strongest just outside the eye.
    if (kind == storms::Kind::Cyclone) return wind_ms * std::pow(0.08 / std::max(r, 0.08), 0.55) * (1.0 - smooth(0.8, 1.15, r));
    return wind_ms * (1.0 - smooth(0.55, 1.1, r));
}

Passing passing(const storms::Storm &s, const Vec3 &at, double year_days, double radius_km) {
    Passing out;
    const double step = storms::kStepHours / 24.0 / year_days;
    double most = 0.0;
    size_t where = 0;
    double part = 0.0;
    for (size_t i = 0; i + 1 < s.track.size(); ++i) {
        const storms::Node &a = s.track[i], &b = s.track[i + 1];
        if (std::max(a.wind_ms, b.wind_ms) < kHarmMs) continue;
        // The nearest the middle comes on this step.
        const Vec3 way = b.at - a.at;
        const double l2 = dot(way, way);
        const double u = l2 > 1e-18 ? std::clamp(dot(at - a.at, way) / l2, 0.0, 1.0) : 0.0;
        const Vec3 mid = normalize(a.at * (1.0 - u) + b.at * u);
        const double km = angle_between(mid, at) * radius_km;
        const double reach = a.radius_km + (b.radius_km - a.radius_km) * u;
        if (km >= reach * 1.15) continue;
        const double w = wind_at(s.kind, a.wind_ms + (b.wind_ms - a.wind_ms) * u, reach, km);
        if (w > most) {
            most = w;
            where = i;
            part = u;
        }
    }
    if (most < kHarmMs) return out;
    const storms::Node &a = s.track[where], &b = s.track[where + 1];
    out.years = s.start_years + (static_cast<double>(where) + part) * step;
    out.wind_ms = static_cast<float>(most);
    const Vec3 back = a.at - b.at;
    const Vec3 flat = back - at * dot(back, at);
    out.from = length(flat) > 1e-12 ? normalize(flat) : Vec3{0.0, 0.0, 0.0};
    out.from_sea = s.track[where > 4 ? where - 4 : 0].land < 0.4f;
    return out;
}

Damage damage(double wind_ms, const Exposure &e, double know) {
    Damage d;
    const double q = std::clamp((wind_ms - kHarmMs) / (kGreatMs - kHarmMs), 0.0, 1.0);
    d.severity = std::pow(q, 1.4);
    const double harm = std::pow(std::clamp((wind_ms - kLossMs) / (kGreatMs - kLossMs), 0.0, 1.0), 1.8);
    const double v = harm, k = std::clamp(know, 0.0, 1.0), surge = std::clamp(e.surge, 0.0, 1.0);
    const double flood = e.flood ? 1.0 : 0.0;
    d.crop = std::min(0.35, v * (0.2 + 0.12 * surge + 0.1 * flood) * (1.0 - 0.3 * k) * (e.terraces ? 0.85 : 1.0) *
                               (e.flood && e.canals ? 0.85 : 1.0));
    d.stores = std::min(0.25, v * (0.04 + 0.11 * surge + 0.11 * flood) * (1.0 - 0.5 * k) * (e.granaries ? 0.5 : 1.0) *
                                 (e.pottery ? 0.85 : 1.0) * (e.built ? 0.75 : 1.0));
    d.homes = 0.05 * std::pow(v, 1.5) * (1.0 + surge) * (e.masonry ? 0.55 : 1.0) * (e.built ? 0.6 : 1.0) * (1.0 - 0.35 * k);
    d.catch_ = e.boats ? std::min(0.4, 0.3 * v) * (1.0 - 0.5 * k) * (e.harbour ? 0.7 : 1.0) : 0.0;
    const double great = std::clamp((wind_ms - kDeadlyMs) / (kGreatMs - kDeadlyMs), 0.0, 1.0);
    d.deaths = std::min(0.08, 0.012 * std::pow(great, 1.5) * (1.0 + 2.5 * surge + flood) * (1.0 - 0.65 * k) *
                                  (e.watch ? 0.7 : 1.0) * (e.built ? 0.75 : 1.0) * (e.polity >= 2 ? 0.85 : e.polity == 1 ? 0.92 : 1.0));
    return d;
}

double Lore::known_at(double years) const { return know * std::pow(0.5, std::max(0.0, years - know_years) / kKnowHalfYears); }

const Lore *State::lore_of(int32_t people) const {
    const auto it = std::lower_bound(lore.begin(), lore.end(), people, [](const Lore &l, int32_t p) { return l.people < p; });
    return it != lore.end() && it->people == people ? &*it : nullptr;
}

void State::keep(const Strike &k) {
    recent.push_back(k);
    if (recent.size() <= kMaxRecent) return;
    auto out = recent.begin();
    if (k.years - out->years <= kRepairYears)
        out = std::min_element(recent.begin(), recent.end(), [](const Strike &a, const Strike &b) { return a.wind_ms < b.wind_ms; });
    recent.erase(out);
}

const Hit *State::hit_of(int32_t group) const {
    for (const Hit &h : hits)
        if (h.group == group) return &h;
    return nullptr;
}

bool State::closed(const SocietyWorld &world, int cell, double years) const {
    for (const Closure &c : closures)
        if (years < c.until_years && world.distance_km(c.at, world.grid().center(cell)) <= c.radius_km) return true;
    return false;
}

Exposure exposure_of(const Society &s, SocietyWorld &world, const Group &g) {
    Exposure e;
    const LandYield &y = world.land(g.cell);
    if (y.coast) e.surge = 0.3 + 0.7 * std::clamp((120.0 - world.height_m(g.cell)) / 120.0, 0.0, 1.0);
    e.flood = y.river && y.floodplain > 0.0 && !g.above_flood();
    e.boats = y.coast || y.river;
    e.granaries = g.culture.uses(culture::kGranaries);
    e.pottery = g.culture.uses(culture::kPottery);
    e.canals = g.culture.uses(culture::kCanals);
    e.terraces = g.culture.uses(culture::kTerraces);
    e.masonry = g.culture.uses(culture::kMasonry);
    if (!s.projects.empty()) {
        e.watch = s.active_project(Society::Beacon, g.id) || s.active_project(Society::StoneCircle, g.id);
        e.harbour = s.active_project(Society::CommonHarbour, g.id);
    }
    if (const People *p = s.people_of(g.people)) e.polity = p->culture.polity == culture::Polity::League ? 1 : static_cast<int>(p->culture.polity);  // a league meets a storm as councils do
    if (const Lore *l = s.stormlore.lore_of(g.people)) e.built = l->stage >= static_cast<int32_t>(Stage::Built);
    return e;
}

double shun(const Society &s, SocietyWorld &world, int32_t people, int cell) {
    double fear = 0.0;
    for (const Scar &c : s.stormlore.scars) {
        if (c.people != people) continue;
        const double f = c.fear * std::pow(0.5, std::max(0.0, s.season_start_years - c.years) / kFearHalfYears);
        if (f > fear && world.distance_km(c.cell, cell) <= kShunKm) fear = f;
    }
    if (fear <= 0.0 || !world.land(cell).coast) return 1.0;
    return 1.0 - kShunPull * fear;
}

std::vector<Due> strikes_between(const Society &s, const SocietyWorld &world, double from, double to) {
    std::vector<Due> out;
    const storms::Regime *regime = world.storms();
    if (!regime || s.groups.empty() || !(to > from)) return out;
    const HexGrid &grid = world.grid();
    // Nearly every storm passes nowhere near anyone, so this runs each season over caps: one round all the
    // villages, and one round each short stretch of a track that holds its harmful winds.
    const double radius_km = world.radius_km(), year_days = regime->year_days();
    std::vector<Vec3> at;
    at.reserve(s.groups.size());
    Vec3 sum{0.0, 0.0, 0.0};
    for (const Group &g : s.groups) {
        at.push_back(grid.center(g.cell));
        sum = sum + at.back();
    }
    const Vec3 middle = length(sum) > 1e-9 ? normalize(sum) : at.front();
    double spread = 0.0;
    for (const Vec3 &p : at) spread = std::max(spread, angle_between(middle, p));
    constexpr size_t kStretch = 8;  // track steps a cap holds
    struct Cap {
        Vec3 at;
        double cos_reach;
    };
    struct ActiveStorm {
        const storms::Storm *st;
        std::vector<Cap> caps;
    };
    std::vector<storms::SeasonRef> lots;
    std::vector<ActiveStorm> active;
    const int64_t first = static_cast<int64_t>(std::floor(from * 4.0));
    const int64_t back = std::min<int64_t>(8, static_cast<int64_t>(std::ceil(storms::kCycloneDays / (year_days * 0.25))));
    const int64_t last = static_cast<int64_t>(std::ceil(to * 4.0)) - 1;
    for (int64_t index = first - back; index <= last; ++index) {
        auto lot = regime->season(index);
        bool keep = false;
        for (const storms::Storm &st : lot->storms) {
            if (st.peak_ms < kHarmMs || st.end_years <= from || st.start_years >= to) continue;
            std::vector<Cap> caps;
            for (size_t i = 0; i + 1 < st.track.size(); i += kStretch) {
                const size_t end = std::min(i + kStretch, st.track.size() - 1);
                Vec3 c{0.0, 0.0, 0.0};
                double wind = 0.0, wide = 0.0;
                for (size_t k = i; k <= end; ++k) {
                    c = c + st.track[k].at;
                    wind = std::max(wind, static_cast<double>(st.track[k].wind_ms));
                    wide = std::max(wide, static_cast<double>(st.track[k].radius_km));
                }
                if (wind < kHarmMs) continue;
                c = normalize(c);
                double reach = 0.0;
                for (size_t k = i; k <= end; ++k) reach = std::max(reach, angle_between(c, st.track[k].at));
                // How far its harmful winds go from the track.
                const double share = st.kind == storms::Kind::Cyclone ? std::min(1.15, 0.08 * std::pow(wind / kHarmMs, 1.0 / 0.55)) : 1.15;
                reach += (share * wide + 30.0) / radius_km;
                if (angle_between(c, middle) <= reach + spread) caps.push_back({c, std::cos(std::min(reach, kPi))});
            }
            if (!caps.empty()) {
                keep = true;
                active.push_back({&st, std::move(caps)});
            }
        }
        if (keep) lots.push_back(std::move(lot));
    }
    if (active.empty()) return out;
    const size_t n_groups = at.size();
    const int chunks = (n_groups >= 64 && parallel_threads() > 1) ? std::min(16, parallel_threads() * 2) : 1;
    if (chunks <= 1) {
        for (const ActiveStorm &as : active) {
            for (size_t i = 0; i < n_groups; ++i) {
                if (std::none_of(as.caps.begin(), as.caps.end(), [&](const Cap &c) { return dot(at[i], c.at) >= c.cos_reach; }))
                    continue;
                const Passing p = passing(*as.st, at[i], year_days, radius_km);
                if (p.wind_ms <= 0.0f || p.years < from || p.years >= to) continue;
                out.push_back(Due{p.years, as.st->id, s.groups[i].id, p.wind_ms, p.from, p.from_sea});
            }
        }
    } else {
        std::vector<std::vector<Due>> local(static_cast<size_t>(chunks));
        parallel_for(chunks, chunks, [&](int cb, int ce) {
            for (int ci = cb; ci < ce; ++ci) {
                const size_t begin = static_cast<size_t>(ci) * n_groups / static_cast<size_t>(chunks);
                const size_t end = static_cast<size_t>(ci + 1) * n_groups / static_cast<size_t>(chunks);
                auto &dst = local[static_cast<size_t>(ci)];
                for (const ActiveStorm &as : active) {
                    for (size_t i = begin; i < end; ++i) {
                        const Vec3 &pos = at[i];
                        if (std::none_of(as.caps.begin(), as.caps.end(), [&](const Cap &c) { return dot(pos, c.at) >= c.cos_reach; }))
                            continue;
                        const Passing p = passing(*as.st, pos, year_days, radius_km);
                        if (p.wind_ms <= 0.0f || p.years < from || p.years >= to) continue;
                        dst.push_back(Due{p.years, as.st->id, s.groups[i].id, p.wind_ms, p.from, p.from_sea});
                    }
                }
            }
        }, 1);
        size_t total = 0;
        for (const auto &v : local) total += v.size();
        out.reserve(total);
        for (auto &v : local) out.insert(out.end(), v.begin(), v.end());
    }
    std::sort(out.begin(), out.end(), [](const Due &a, const Due &b) {
        return a.years != b.years ? a.years < b.years : a.storm != b.storm ? a.storm < b.storm : a.group < b.group;
    });
    return out;
}

// --- Saving ---------------------------------------------------------------------------

void State::save(ByteWriter &w) const {
    w.put(done_years);
    w.put<uint32_t>(static_cast<uint32_t>(lore.size()));
    for (const Lore &l : lore) {
        w.put(l.people);
        w.put(l.struck);
        for (const int32_t n : l.season) w.put(n);
        w.put(l.worst_wind);
        w.put(l.worst_years);
        w.put_string(l.worst_name);
        w.put(l.worst_record);
        w.put(l.know);
        w.put(l.know_years);
        w.put(l.stage);
        w.put(l.learned_record);
        w.put(l.built_record);
        w.put(l.learned_years);
        w.put(l.story_years);
        w.put(l.good_years);
        w.put(l.heard_from);
        w.put(l.storm);
        for (const float f : {l.tally_know, l.tally_severity, l.tally_wind, l.tally_dead, l.tally_lost, l.tally_people}) w.put(f);
        w.put(l.tally_villages);
        w.put(l.tally_record);
        w.put<uint8_t>(l.tally_told ? 1 : 0);
        w.put(l.shore_years);
    }
    w.put<uint32_t>(static_cast<uint32_t>(scars.size()));
    for (const Scar &c : scars) {
        w.put(c.people);
        w.put(c.cell);
        w.put(c.fear);
        w.put(c.years);
    }
    w.put<uint32_t>(static_cast<uint32_t>(hits.size()));
    for (const Hit &h : hits) {
        w.put(h.group);
        w.put(h.crop);
        w.put(h.catch_);
    }
    w.put<uint32_t>(static_cast<uint32_t>(closures.size()));
    for (const Closure &c : closures) {
        put_vec(w, c.at);
        w.put(c.radius_km);
        w.put(c.until_years);
    }
    w.put<uint32_t>(static_cast<uint32_t>(recent.size()));
    for (const Strike &k : recent) {
        w.put(k.storm);
        w.put(k.group);
        w.put(k.people);
        w.put(k.cell);
        w.put(k.years);
        w.put(k.wind_ms);
        w.put(k.dead);
        w.put(k.lost);
        w.put(k.crop);
        w.put(k.record);
    }
    w.put<uint32_t>(static_cast<uint32_t>(regions.size()));
    for (const Region &g : regions) {
        w.put(g.region);
        w.put(g.dry_years);
        w.put(g.good_years);
    }
}

bool State::load(ByteReader &r, int cells) {
    *this = State{};
    const auto share = [](float v) { return std::isfinite(v) && v >= 0.0f && v <= 1.0f; };
    const auto amount = [](float v) { return std::isfinite(v) && v >= 0.0f; };
    uint32_t n = 0;
    if (!get_finite(r, done_years) || !r.get(n) || n > 4096) return false;
    lore.resize(n);
    for (size_t i = 0; i < lore.size(); ++i) {
        Lore &l = lore[i];
        uint8_t told = 0;
        if (!r.get(l.people) || (i > 0 && l.people <= lore[i - 1].people) || !r.get(l.struck) || l.struck < 0) return false;
        for (int32_t &k : l.season)
            if (!r.get(k) || k < 0) return false;
        if (!r.get(l.worst_wind) || !amount(l.worst_wind) || !get_finite(r, l.worst_years) || !r.get_string(l.worst_name, 256) ||
            !r.get(l.worst_record) || !r.get(l.know) || !share(l.know) || !get_finite(r, l.know_years) || !r.get(l.stage) ||
            l.stage < 0 || l.stage > static_cast<int32_t>(Stage::Built) || !r.get(l.learned_record) || !r.get(l.built_record) ||
            !get_finite(r, l.learned_years) || !get_finite(r, l.story_years) || !get_finite(r, l.good_years) || !r.get(l.heard_from) ||
            !r.get(l.storm))
            return false;
        for (float *f : {&l.tally_know, &l.tally_severity, &l.tally_wind, &l.tally_dead, &l.tally_lost, &l.tally_people})
            if (!r.get(*f) || !amount(*f)) return false;
        if (!r.get(l.tally_villages) || !r.get(l.tally_record) || !r.get(told) || told > 1 || !get_finite(r, l.shore_years)) return false;
        l.tally_told = told != 0;
    }
    if (!r.get(n) || n > 65536) return false;
    scars.resize(n);
    for (Scar &c : scars)
        if (!r.get(c.people) || !r.get(c.cell) || c.cell < 0 || c.cell >= cells || !r.get(c.fear) || !share(c.fear) ||
            !get_finite(r, c.years))
            return false;
    if (!r.get(n) || n > static_cast<uint32_t>(std::max(cells, 0))) return false;
    hits.resize(n);
    for (Hit &h : hits)
        if (!r.get(h.group) || !r.get(h.crop) || !share(h.crop) || !r.get(h.catch_) || !share(h.catch_)) return false;
    if (!r.get(n) || n > kMaxClosures) return false;
    closures.resize(n);
    for (Closure &c : closures)
        if (!get_vec(r, c.at) || !r.get(c.radius_km) || !amount(c.radius_km) || !get_finite(r, c.until_years)) return false;
    if (!r.get(n) || n > kMaxRecent) return false;
    recent.resize(n);
    for (Strike &k : recent)
        if (!r.get(k.storm) || !r.get(k.group) || !r.get(k.people) || !r.get(k.cell) || k.cell < 0 || k.cell >= cells ||
            !get_finite(r, k.years) || !r.get(k.wind_ms) || !amount(k.wind_ms) || !r.get(k.dead) || !amount(k.dead) ||
            !r.get(k.lost) || !amount(k.lost) || !r.get(k.crop) || !share(k.crop) || !r.get(k.record))
            return false;
    if (!r.get(n) || n > 1u << 20) return false;
    regions.resize(n);
    for (Region &g : regions)
        if (!r.get(g.region) || !get_finite(r, g.dry_years) || !get_finite(r, g.good_years)) return false;
    return true;
}

}  // namespace storm_lore

// --- Strikes, memory and history ----------------------------------------------------

namespace detail {

namespace {

using storm_lore::Lore;
using storm_lore::Stage;

const char *const kSeasonWords[4] = {"in spring", "in summer", "in autumn", "in winter"};

// The season at a place. The era's clock starts in the homeland's spring (Simulation::homeland_spring);
// across the equator the same months are the other half of the year.
int season_of(double years, const Vec3 &at, const Vec3 &home) {
    const int64_t q = static_cast<int64_t>(std::floor(years * 4.0)) + ((at.z >= 0.0) != (home.z >= 0.0) ? 2 : 0);
    return static_cast<int>(((q % 4) + 4) % 4);
}

// The point of the compass a tangent at `at` points to.
std::string compass(const Vec3 &at, const Vec3 &way) {
    const Vec3 east = std::fabs(at.z) > 0.999999 ? Vec3{0.0, 1.0, 0.0} : normalize(Vec3{-at.y, at.x, 0.0});
    const Vec3 north = cross(at, east);
    static const char *const kWords[8] = {"east", "northeast", "north", "northwest", "west", "southwest", "south", "southeast"};
    const int k = static_cast<int>(std::floor(std::atan2(dot(way, north), dot(way, east)) / (kPi / 4) + 0.5));
    return kWords[((k % 8) + 8) % 8];
}

std::string food_words(double person_years) { return "food for " + people_words(person_years) + " for a year"; }

Lore &lore_for(Society &s, int32_t people) {
    auto &all = s.stormlore.lore;
    auto it = std::lower_bound(all.begin(), all.end(), people, [](const Lore &l, int32_t p) { return l.people < p; });
    if (it == all.end() || it->people != people) {
        Lore l;
        l.people = people;
        it = all.insert(it, l);
    }
    return *it;
}

// A voice about a storm: within the season's share of voices (chronicles.h).
void storm_voice(Ctx &x, const Group &g, const std::string &text, const std::string &truth) {
    Society &s = x.s;
    int said = 0;
    for (const Voice &v : s.voices) said += v.years > x.now - s.season_years + 1e-9 ? 1 : 0;
    if (said >= chronicles::kPerSeason || g.merged) return;
    Voice v;
    v.id = s.next_voice++;
    v.years = x.now;
    v.people = g.people;
    v.group = g.id;
    v.place = x.world.grid().center(g.cell);
    v.where = town(g);
    v.role = VoiceRole::Elder;
    v.topic = VoiceTopic::Wet;
    v.speaker = person_name(x.world.seed(), key_of(x.world.seed(), static_cast<uint64_t>(g.id), static_cast<uint64_t>(s.season), 0x570Aull));
    v.text = text;
    v.truth = truth;
    s.voices.push_back(std::move(v));
    if (s.voices.size() > chronicles::kKept) s.voices.erase(s.voices.begin());
}

bool can_build(const Society &s, int32_t people) {
    if (const People *p = s.people_of(people))
        if (p->culture.polity != culture::Polity::Bands) return true;
    for (const Group &g : s.groups)
        if (g.people == people && (g.culture.uses(culture::kMasonry) || g.culture.uses(culture::kGranaries) || g.above_flood()))
            return true;
    return false;
}

void learned_entry(Ctx &x, Lore &l, const Group *g, int32_t from_people) {
    Society &s = x.s;
    if (x.now - l.learned_years < 150.0) return;
    l.learned_years = x.now;
    const std::string them = who(x, l.people);
    int most = 0;
    for (int k = 1; k < 4; ++k)
        if (l.season[k] > l.season[most]) most = k;
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Storm;
    e.people = l.people;
    if (from_people >= 0) {
        e.title = sentence(them) + " learn of the great storms from " + who(x, from_people);
        e.text = sentence(who(x, from_people)) + " tell them what comes before a great storm: the long swell, the red sky, the birds gone from the shore. " +
                 sentence(them) + " begin to draw their boats high and carry their stores inland when the signs show.";
        e.cause = "They trade with " + who(x, from_people) + ", who have lived with such storms.";
        if (const Lore *teacher = s.stormlore.lore_of(from_people)) e.cause_record = teacher->learned_record;
    } else {
        e.title = sentence(them) + " learn the season of the great storms";
        e.text = sentence(them) + " have seen " + thousands(l.struck) + " great storms, most of them " + kSeasonWords[most] +
                 ". Now they watch for the signs: the long swell, the red sky, the birds gone from the shore. When they see them, " +
                 "they draw the boats high and carry their stores inland.";
        e.cause = "The storms came often enough, and were remembered.";
        e.cause_record = l.worst_record;
    }
    e.effect = "Fewer will die, and less will be spoiled, when the next one comes.";
    e.next = "The knowledge lasts while the storms keep coming; after some generations without one it fades.";
    if (g) {
        e.has_place = true;
        e.place = x.world.grid().center(g->cell);
    }
    l.learned_record = s.add(e).id;
    if (g)
        storm_voice(x, *g, "When the swell comes long and the birds go inland, we pull up the boats. My mother lost hers before we knew that.",
                    "They have learned the signs of the great storms.");
}

void built_entry(Ctx &x, Lore &l, const Group *g) {
    Society &s = x.s;
    const std::string them = who(x, l.people);
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Storm;
    e.people = l.people;
    e.title = sentence(them) + " build against the great storms";
    e.text = sentence(them) + " set their houses and stores on the higher ground, weight their roofs, and keep a place to draw up the boats.";
    e.cause = "They know the storms of their country" + std::string(l.worst_name.empty() ? "" : ", and have not forgotten " + l.worst_name) + ".";
    e.cause_record = l.worst_record >= 0 ? l.worst_record : l.learned_record;
    e.effect = "A storm that once would have ruined a village now takes its roofs and part of its crop.";
    e.next = "Their new villages are built the same way.";
    if (g) {
        e.has_place = true;
        e.place = x.world.grid().center(g->cell);
    }
    l.built_record = s.add(e).id;
}

struct ApplyCache {
    std::vector<int32_t> group_idx;
    std::unordered_map<int32_t, size_t> hits_idx;
    std::unordered_map<int32_t, double> people_pop;
    std::unordered_map<int32_t, std::string> people_who;
    explicit ApplyCache(const Ctx &x) {
        const Society &s = x.s;
        int32_t max_gid = -1;
        for (const Group &g : s.groups) max_gid = std::max(max_gid, g.id);
        if (max_gid >= 0) {
            group_idx.assign(static_cast<size_t>(max_gid) + 1, -1);
            for (size_t i = 0; i < s.groups.size(); ++i)
                if (s.groups[i].id >= 0) group_idx[static_cast<size_t>(s.groups[i].id)] = static_cast<int32_t>(i);
        }
        hits_idx.reserve(s.stormlore.hits.size() * 2 + 16);
        for (size_t i = 0; i < s.stormlore.hits.size(); ++i) hits_idx[s.stormlore.hits[i].group] = i;
        people_pop.reserve(s.peoples.size() * 2 + 8);
        for (const Group &g : s.groups) people_pop[g.people] += g.population;
    }
    Group *group_of(Society &s, int32_t id) const {
        if (id < 0 || id >= static_cast<int32_t>(group_idx.size())) return nullptr;
        const int32_t gi = group_idx[static_cast<size_t>(id)];
        return gi >= 0 ? &s.groups[static_cast<size_t>(gi)] : nullptr;
    }
    const std::string &who_fast(const Ctx &x, int32_t people) {
        auto [it, inserted] = people_who.emplace(people, std::string());
        if (inserted) it->second = who(x, people);
        return it->second;
    }
};

// One storm at one village.
void apply(Ctx &x, const storm_lore::Due &due, ApplyCache &cache) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    Group *g = cache.group_of(s, due.group);
    if (!g || g->founded_years > due.years || g->population <= 0.0) return;
    const storm_lore::Exposure ex = storm_lore::exposure_of(s, world, *g);
    Lore &l = lore_for(s, g->people);
    const bool first = l.storm != due.storm;
    if (first) {
        l.storm = due.storm;
        l.tally_know = static_cast<float>(l.known_at(due.years));
        l.tally_severity = l.tally_wind = l.tally_dead = l.tally_lost = l.tally_people = 0.0f;
        l.tally_villages = 0;
        l.tally_record = -1;
        l.tally_told = false;
        ++l.struck;
        ++l.season[season_of(due.years, world.grid().center(g->cell), world.home())];
    }
    // What they knew when it came: the same for every village it reaches.
    const storm_lore::Damage d = storm_lore::damage(due.wind_ms, ex, l.tally_know);
    const double n = g->population;

    // The crop standing now, and what this season would still add to it.
    double crop_lost = g->grown * d.crop;
    g->grown -= crop_lost;
    g->grown_natural *= 1.0 - d.crop;
    for (double &k : g->econ.grown) k *= 1.0 - d.crop;
    // Stores soaked, and food spent putting homes up again.
    const double soaked = g->stores * d.stores;
    const double rebuild = std::min(std::max(0.0, g->stores - soaked), d.homes * n);
    if (soaked + rebuild > 0.0) econ_take(*g, soaked + rebuild, false);
    // A low coast gathers what the sea throws up.
    if (ex.surge > 0.0 && d.severity > 0.02) {
        const double drift = 0.02 * d.severity * n;
        g->econ.stock[economy::kTimber] += drift;
        g->econ.year.write().made[economy::kTimber] += drift;
    }
    double dead = std::min(n * d.deaths, std::max(0.0, n - people::kMinGroup));
    if (dead > 0.0) {
        g->population -= dead;
        s.year_deaths += dead;
        lose_people(s, *g, dead, 0.0);
        cache.people_pop[g->people] -= dead;
    }
    if (d.severity > 0.1) g->culture.trouble(culture::kGranaries, 0.2 * d.severity);
    if (d.severity > 0.2) g->culture.trouble(culture::kMasonry, 0.2 * d.severity);

    if (d.crop > 0.0 || d.catch_ > 0.0) {
        storm_lore::Hit *h = nullptr;
        const auto hit = cache.hits_idx.find(g->id);
        if (hit != cache.hits_idx.end()) {
            h = &s.stormlore.hits[hit->second];
        } else {
            cache.hits_idx[g->id] = s.stormlore.hits.size();
            s.stormlore.hits.push_back({g->id, 0.0f, 0.0f});
            h = &s.stormlore.hits.back();
        }
        h->crop = static_cast<float>(1.0 - (1.0 - h->crop) * (1.0 - d.crop));
        h->catch_ = static_cast<float>(1.0 - (1.0 - h->catch_) * (1.0 - d.catch_));
    }
    // The sea ways near a struck shore close for a while.
    if (ex.surge > 0.0 && d.severity > 0.05) {
        const storm_lore::Closure c{world.grid().center(g->cell), static_cast<float>(150.0 + 200.0 * d.severity),
                                    due.years + 0.15 + 0.3 * d.severity};
        auto &all = s.stormlore.closures;
        all.erase(std::remove_if(all.begin(), all.end(), [&](const storm_lore::Closure &o) { return o.until_years <= due.years; }), all.end());
        bool merged = false;
        for (storm_lore::Closure &o : all)
            if (!merged && world.distance_km(o.at, c.at) < 0.5 * o.radius_km) {
                o.radius_km = std::max(o.radius_km, c.radius_km);
                o.until_years = std::max(o.until_years, c.until_years);
                merged = true;
            }
        if (!merged && all.size() < storm_lore::kMaxClosures) all.push_back(c);
    }
    // An exposed shore is remembered.
    if (ex.surge > 0.0 && d.severity >= 0.08) {
        const float fear = static_cast<float>(std::min(1.0, 0.3 + d.severity + dead / std::max(1.0, n) * 5.0));
        storm_lore::Scar *at = nullptr, *weakest = nullptr;
        size_t theirs = 0;
        for (storm_lore::Scar &c : s.stormlore.scars) {
            if (c.people != g->people) continue;
            ++theirs;
            if (world.distance_km(c.cell, g->cell) < 0.5 * storm_lore::kShunKm) at = &c;
            if (!weakest || c.fear < weakest->fear) weakest = &c;
        }
        if (at) {
            const double was = at->fear * std::pow(0.5, std::max(0.0, due.years - at->years) / storm_lore::kFearHalfYears);
            at->fear = std::max(fear, static_cast<float>(was));
            at->years = due.years;
        } else if (theirs >= storm_lore::kMaxScars && weakest) {
            *weakest = {g->people, g->cell, fear, due.years};
        } else {
            s.stormlore.scars.push_back({g->people, g->cell, fear, due.years});
        }
    }

    // What they learn from it.
    const double organised = (ex.polity >= 2 ? 1.3 : ex.polity == 1 ? 1.15 : 1.0) * (ex.watch ? 1.2 : 1.0);
    double gain = first ? 0.006 : 0.0;
    if (d.severity > l.tally_severity) gain += 0.1 * (d.severity - l.tally_severity);
    l.know = static_cast<float>(std::min(1.0, l.known_at(due.years) + organised * gain));
    l.know_years = due.years;
    l.stage = std::max(l.stage, static_cast<int32_t>(Stage::Feared));

    const double lost = soaked + rebuild + crop_lost;
    ++l.tally_villages;
    l.tally_people += static_cast<float>(n);
    l.tally_dead += static_cast<float>(dead);
    l.tally_lost += static_cast<float>(lost);
    l.tally_severity = std::max(l.tally_severity, static_cast<float>(d.severity));
    l.tally_wind = std::max(l.tally_wind, due.wind_ms);
    const bool worst = due.wind_ms > l.worst_wind * (l.worst_record >= 0 ? 1.15f : 1.0f);

    s.stormlore.keep({due.storm, g->id, g->people, g->cell, due.years, due.wind_ms, static_cast<float>(dead),
                                  static_cast<float>(soaked + rebuild), static_cast<float>(d.crop), l.tally_record});

    // The record: a storm is one entry for a people, however many of its villages it reached.
    const Vec3 at = world.grid().center(g->cell);
    RecordEntry *told = l.tally_record >= 0 ? s.entry(l.tally_record) : nullptr;
    if (!told && l.tally_record < 0) {
        // Measured against the villages it reached, not the whole people, so a great people's storms are told too.
        const bool deadly = l.tally_dead >= std::max(6.0, 0.012 * l.tally_people);
        const bool ruinous = l.tally_severity >= 0.3 && l.tally_lost >= 0.06 * l.tally_people;
        const bool first_great = l.worst_record < 0 && l.tally_severity >= 0.15;
        const double since = due.years - l.story_years;
        const bool ready = l.tally_know >= storm_lore::kLearnedKnow && l.tally_severity >= 0.25 && l.learned_record >= 0;
        const bool due_one = since >= (ready ? storm_lore::kReadyStoryYears : storm_lore::kStoryYears) ||
                             (since >= 6.0 && (l.tally_dead >= std::max(20.0, 0.03 * l.tally_people) || (worst && l.tally_severity >= 0.3)));
        if ((deadly || ruinous || first_great) && due_one) {
            const std::string &them = cache.who_fast(x, g->people);
            RecordEntry e;
            e.years = due.years;
            e.kind = RecordKind::Storm;
            e.people = g->people;
            if (worst && l.tally_severity >= 0.3) {
                l.worst_name = person_name(world.seed(), key_of(world.seed(), due.storm, static_cast<uint64_t>(g->people), 0x57A3ull));
                e.title = l.worst_name + ", the great storm that struck " + town(*g);
            } else {
                e.title = (ready ? "A great storm finds " + them + " ready at " : "A great storm strikes ") + town(*g);
            }
            // Being ready grew from what they had learned; a storm grows from no earlier one.
            e.cause_record = !ready ? -1 : l.built_record >= 0 ? l.built_record : l.learned_record;
            e.cause = std::string("It came ") + (due.from_sea ? "up out of the sea" : "overland") +
                      (length(due.from) > 0.5 ? " from the " + compass(at, due.from) : std::string()) + ", " + kSeasonWords[season_of(due.years, at, world.home())] + ".";
            if (l.struck > 1 && l.worst_years > 0.0 && l.worst_years < due.years - 0.25)  // (not this storm itself)
                e.cause += " They had known such storms before: the worst in year " + thousands(std::floor(l.worst_years) + 1) + ".";
            e.has_place = true;
            e.place = at;
            e.has_before = true;
            e.before_people = l.tally_people;
            l.tally_record = s.add(e).id;
            l.story_years = due.years;
            told = s.entry(l.tally_record);
            // Every village this storm has reached so far belongs to the entry, not the last one only.
            for (storm_lore::Strike &k : s.stormlore.recent)
                if (k.storm == due.storm && k.people == g->people) k.record = l.tally_record;
            storm_voice(x, *g,
                        dead >= 1.0 ? "The wind took the roof first, then the sea came into the house. We have not found all of ours."
                                    : "The wind took the roofs and laid the grain flat. We are all here. That is what I count.",
                        "A great storm passed over " + town(*g) + ".");
        }
    }
    if (told) {
        const std::string &them = cache.who_fast(x, g->people);
        const bool ready = l.tally_know >= storm_lore::kLearnedKnow && l.learned_record >= 0;
        told->text = std::string(ready ? "The signs were seen in time. " : "") + "The wind " +
                     (l.tally_severity >= 0.6 ? "tore down houses and trees" : "stripped roofs and flattened the fields") + " in " +
                     (l.tally_villages > 1 ? thousands(l.tally_villages) + " villages of " + them : town(*g)) +
                     (ex.surge > 0.0 ? ", and the sea came over the low shore" : ex.flood ? ", and the river rose behind it" : "") + ".";
        told->effect = sentence(l.tally_dead >= 1.0 ? people_words(l.tally_dead) + " died" : std::string("no one died")) +
                       (l.tally_lost >= 1.0 ? "; " + food_words(l.tally_lost) + " was lost or spent on rebuilding."
                                             : l.tally_dead >= 1.0 ? "." : ", and little was lost.");
        told->next = ready ? "They rebuild. What they had learned kept many alive."
                           : "They rebuild, with the food they have left. What comes before such a storm will be remembered.";
        told->has_after = true;
        told->after_people = std::max(0.0, std::round(l.tally_people) - (l.tally_dead >= 1.0 ? std::round(l.tally_dead) : 0.0));  // (whole people, to agree with the words)
        told->before_people = l.tally_people;
        // Food ahead in the villages it reached, as it stood and less what the storm took.
        double ahead = 0.0, fed = 0.0;
        for (const storm_lore::Strike &k : s.stormlore.recent) {
            const Group *v = k.storm == due.storm && k.people == g->people ? cache.group_of(s, k.group) : nullptr;
            if (!v) continue;
            ahead += static_cast<double>(v->food_year) * v->population;
            fed += v->population;
        }
        told->before_food_year = fed > 0.0 ? ahead / fed : 0.0;
        told->after_food_year = std::max(0.0, told->before_food_year - l.tally_lost / std::max(1.0, static_cast<double>(l.tally_people)));
        told->updated_years = due.years;
        // Time stops only for the exceptional.
        const double all = cache.people_pop[g->people];
        if (!l.tally_told && l.tally_dead >= std::max(25.0, 0.03 * all)) {
            l.tally_told = true;
            news::Event ev;
            ev.kind = kInterruptUpheaval;
            ev.text = told->title;
            ev.has_place = true;
            ev.place = at;
            ev.people = l.tally_people;
            ev.people_id = g->people;
            ev.group_id = g->id;
            ev.place_name = g->place;
            notify_event(x, std::move(ev));
        }
    }
    if (due.wind_ms > l.worst_wind) {
        l.worst_wind = due.wind_ms;
        l.worst_years = due.years;
    }
    // The worst that was told.
    if (l.tally_record >= 0 && (worst || l.worst_record < 0) && l.tally_severity >= 0.15) l.worst_record = l.tally_record;

    // The storm that took the village.
    // (Deaths are rare now: a handful from one village, or one as the sea comes right over it, is a night to tell.)
    if (dead >= std::max(4.0, 0.015 * n) || (ex.surge > 0.0 && d.severity >= 0.7 && dead >= 1.0)) {
        const std::string &them = cache.who_fast(x, g->people);
        BeastStory story;
        story.title = "The night the sea took " + town(*g);
        story.story = "At " + town(*g) + " the wind rose in the night and the sea came over the houses. By morning there was little left, and " +
                      "many were gone. " + sentence(them) + " do not like to build on that low shore.";
        story.effect = "They keep their new villages back from the low coast near " + town(*g) + ".";
        story.radius_km = myths::kCursedKm;
        if (ex.surge <= 0.0) {
            story.title = "The night of the great wind at " + town(*g);
            story.story = "At " + town(*g) + " the wind rose in the night and the houses came down on the sleepers. " + sentence(them) +
                          " tell it when the sky turns that colour again.";
            story.effect = "They remember it, and watch the sky.";
        }
        tell_storm_story(x, g->people, false, at, story, l.tally_record);
    }

    // Stages of knowing.
    if (l.stage < static_cast<int32_t>(Stage::Learned) && l.know >= storm_lore::kLearnedKnow && l.struck >= storm_lore::kLearnedStorms && l.worst_wind >= 28.0f) {
        l.stage = static_cast<int32_t>(Stage::Learned);
        learned_entry(x, l, g, -1);
    }
}

}  // namespace

void apply_strikes(Ctx &x, double until) {
    Society &s = x.s;
    storm_lore::State &st = s.stormlore;
    if (!x.world.storms()) return;
    const double from = s.season_start_years, to = s.season_end_years();
    if (st.due_from != from || st.due_world != x.world.generation() || st.due_groups != s.groups.size() ||
        st.due_next_group != s.next_group) {
        st.due = storm_lore::strikes_between(s, x.world, from, to);
        st.due_from = from;
        st.due_world = x.world.generation();
        st.due_groups = s.groups.size();
        st.due_next_group = s.next_group;
    }
    const double was = x.now, done = st.done_years;
    bool any = false;
    for (const storm_lore::Due &due : st.due) {
        if (due.years <= done) continue;
        if (due.years > until) break;
        any = true;
        break;
    }
    if (!any) return;
    ApplyCache cache(x);
    for (const storm_lore::Due &due : st.due) {
        if (due.years <= done) continue;
        if (due.years > until) break;
        x.now = due.years;
        apply(x, due, cache);
        st.done_years = due.years;
    }
    x.now = was;
}

void yearly_storms(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    storm_lore::State &st = s.stormlore;
    if (!world.storms()) return;
    const double now = x.now;
    st.closures.erase(std::remove_if(st.closures.begin(), st.closures.end(), [&](const auto &c) { return c.until_years <= now; }),
                      st.closures.end());
    st.scars.erase(std::remove_if(st.scars.begin(), st.scars.end(),
                                  [&](const storm_lore::Scar &c) {
                                      return !s.people_of(c.people) ||
                                             c.fear * std::pow(0.5, std::max(0.0, now - c.years) / storm_lore::kFearHalfYears) < 0.05;
                                  }),
                   st.scars.end());

    // Knowledge goes with trade, to those who live where it matters.
    if (!st.lore.empty()) {
        std::vector<int32_t> shore;  // peoples with a village on a coast
        for (const Group &g : s.groups)
            if (world.land(g.cell).coast) shore.push_back(g.people);
        std::sort(shore.begin(), shore.end());
        for (const Contact &c : s.contacts) {
            if (!c.current || c.war || now - c.last_trade_years > peoples::kTradeYears) continue;
            for (int way = 0; way < 2; ++way) {
                const int32_t a = way ? c.b : c.a, b = way ? c.a : c.b;
                const Lore *teacher = st.lore_of(a);
                if (!teacher || teacher->known_at(now) < storm_lore::kLearnedKnow) continue;
                if (!st.lore_of(b) && !std::binary_search(shore.begin(), shore.end(), b)) continue;
                const double most = 0.7 * teacher->known_at(now);
                Lore &l = lore_for(s, b);  // (may move the teacher: not read after)
                const double has = l.known_at(now);
                if (has >= most) continue;
                l.know = static_cast<float>(std::min(most, has + 0.03));
                l.know_years = now;
                if (l.stage < static_cast<int32_t>(Stage::Learned) && l.know >= storm_lore::kLearnedKnow) {
                    l.stage = static_cast<int32_t>(Stage::Learned);
                    l.heard_from = a;
                    const Group *lead = nullptr;
                    for (const Group &g : s.groups)
                        if (g.people == b && (!lead || g.population > lead->population)) lead = &g;
                    learned_entry(x, l, lead, a);
                }
            }
        }
    }
    for (Lore &l : st.lore) {
        const double has = l.known_at(now);
        if (l.stage >= static_cast<int32_t>(Stage::Learned) && has < 0.15) l.stage = static_cast<int32_t>(Stage::Feared);
        if (l.stage == static_cast<int32_t>(Stage::Learned) && has >= storm_lore::kBuiltKnow && now - l.learned_years >= storm_lore::kBuildYears &&
            can_build(s, l.people)) {
            l.stage = static_cast<int32_t>(Stage::Built);
            const Group *lead = nullptr;
            for (const Group &g : s.groups)
                if (g.people == l.people && (!lead || g.population > lead->population)) lead = &g;
            if (lead) built_entry(x, l, lead);
        }
    }

    // Good rains over farming land: told at most once a generation in a region.
    std::vector<std::pair<int32_t, const Group *>> farms;  // (region, a village)
    for (const Group &g : s.groups)
        if (g.way == Way::Farming && !g.first_crop) farms.emplace_back(world.region_of(g.cell), &g);
    std::stable_sort(farms.begin(), farms.end(), [](const auto &a, const auto &b) {
        return a.first != b.first ? a.first < b.first : a.second->population > b.second->population;
    });
    for (size_t i = 0; i < farms.size(); ++i) {
        if (i > 0 && farms[i].first == farms[i - 1].first) continue;
        const Group &g = *farms[i].second;
        const int32_t r = farms[i].first;
        double rain = 0.0;
        for (int k = 0; k < 3; ++k) {
            const double from = now - (3 - k) * s.season_years;
            rain += world.season_weather(g.cell, s.year_index(), s.season - 2 + k, from, from + s.season_years, {}).rain_natural / 3.0;
        }
        auto it = std::lower_bound(st.regions.begin(), st.regions.end(), r,
                                   [](const storm_lore::Region &a, int32_t id) { return a.region < id; });
        const bool known = it != st.regions.end() && it->region == r;
        if (rain >= 0.75 && rain < 1.35) continue;
        if (!known) it = st.regions.insert(it, {r, -1e9, -1e9});
        if (rain < 0.75) {
            it->dry_years = now;
            continue;
        }
        if (now - it->good_years < storm_lore::kGoodRainYears || g.last_harvest_ratio < 1.1) continue;
        const bool broke = now - it->dry_years <= 4.0;
        Lore &l = lore_for(s, g.people);
        if ((!broke && rain < 1.5) || now - l.good_years < 2.0 * storm_lore::kGoodRainYears) continue;
        it->good_years = now;
        l.good_years = now;
        const std::string them = who(x, g.people);
        const Vec3 at = world.grid().center(g.cell);
        RecordEntry e;
        e.years = now;
        e.kind = RecordKind::Storm;
        e.people = g.people;
        e.title = broke ? "The rains come back to " + town(g) : "A year of great rains at " + town(g);
        e.text = "The rain came heavy and came on time over " + town_in(g) + ". The fields stood thick, and " + them +
                 " filled every jar and loft they had.";
        e.cause = broke ? "It followed dry years, when the fields there had withered." : "A far wetter year than usual.";
        e.effect = "The harvest was " + pct(g.last_harvest_ratio) + " of a common one.";
        e.next = broke ? "They hold a feast when the first rains come, and will tell of this year." : "Stores this full carry them through a lean year.";
        e.has_place = true;
        e.place = at;
        const int32_t record = s.add(e).id;
        if (broke) {
            BeastStory story;
            story.title = "The rain that broke the drought at " + town(g);
            story.story = "The sky had been hard for years, and then the rain came to " + town(g) + " and did not stop until the ground had drunk. " +
                          sentence(them) + " keep a feast for it when the first clouds come.";
            story.effect = "They settle near " + town(g) + ", which they think blessed.";
            story.radius_km = myths::kBlessedKm;
            tell_storm_story(x, g.people, true, at, story, record);
        }
    }
}

// A new village was founded elsewhere than the shore that would have drawn them.
void storm_turned(Ctx &x, const Group &g, int32_t shunned) {
    Society &s = x.s;
    if (storm_lore::shun(s, x.world, g.people, shunned) >= 0.8) return;
    Lore &l = lore_for(s, g.people);
    if (x.now - l.shore_years < 150.0) return;
    l.shore_years = x.now;
    const std::string them = who(x, g.people);
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Settled;
    e.people = g.people;
    e.title = sentence(them) + " settle " + town(g) + ", back from the shore";
    e.text = sentence(people_words(g.population)) + " settle " + town_in(g) + ".";
    e.cause = "They passed by richer land on the low coast: the great storms are not forgotten.";
    e.cause_record = l.worst_record;
    e.has_place = true;
    e.place = x.world.grid().center(g.cell);
    s.add(e);
}

void inherit_storm_lore(Society &s, int32_t from, int32_t to) {
    if (const Lore *old = s.stormlore.lore_of(from)) {
        Lore copy = *old;
        copy.people = to;
        copy.storm = 0;
        copy.tally_record = -1;
        lore_for(s, to) = copy;
    }
    const size_t n = s.stormlore.scars.size();
    for (size_t i = 0; i < n; ++i)
        if (s.stormlore.scars[i].people == from) {
            storm_lore::Scar c = s.stormlore.scars[i];
            c.people = to;
            s.stormlore.scars.push_back(c);
        }
}

}  // namespace detail
}  // namespace societas
