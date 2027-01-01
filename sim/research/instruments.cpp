#include "instruments.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <numeric>
#include <queue>
#include <utility>

#include "societas/sim/coast.h"
#include "societas/sim/living.h"
#include "../core/src/sim/society_internal.h"

namespace societas::research {

namespace {

// --- JSON ------------------------------------------------------------------------------------------

std::string text_of(double v, int places) {
    if (!std::isfinite(v)) return "null";
    const double by = std::pow(10.0, places);
    v = std::round(v * by) / by;
    char t[40];
    std::snprintf(t, sizeof(t), "%.12g", v == 0.0 ? 0.0 : v);
    return t;
}

class Object {
public:
    Object &num(const char *name, double v, int places = 0) { return raw(name, text_of(v, places)); }
    Object &year(const char *name, double v) { return raw(name, v < 0.0 ? "null" : text_of(v, 1)); }
    Object &raw(const std::string &name, const std::string &value) {
        text_ += (text_.empty() ? "\"" : ",\"") + name + "\":" + value;
        return *this;
    }
    std::string done() const { return "{" + text_ + "}"; }
    const std::string &members() const { return text_; }

private:
    std::string text_;
};

std::string member(const char *name, const Object &o) { return "\"" + std::string(name) + "\":" + o.done(); }

// --- Small helpers ----------------------------------------------------------------------------------

// A group in an aggregate is counted like any other: the runner never sets a view, so there are none.
bool lives(const Group &g) { return g.population > 0.0 && g.cell >= 0; }
bool settled(const Group &g) { return lives(g) && !g.survival.mobile(); }

double at(const std::vector<double> &sorted, double q) {
    return sorted.empty() ? 0.0 : sorted[static_cast<size_t>(q * static_cast<double>(sorted.size() - 1) + 0.5)];
}

double share(double part, double whole) { return whole > 0.0 ? part / whole : 0.0; }

// The engine's own measures of land take a world whose caches they may fill. Filling them changes nothing
// anybody reads (each entry is a function of the ground alone).
SocietyWorld &caches(const SocietyWorld &w) { return const_cast<SocietyWorld &>(w); }

const std::array<const char *, kReaches> kReachNames{"home", "strait", "near_shore", "ocean"};
const std::array<const char *, culture::kLastAnnalKind + 1> kAnnalNames{"worked_out", "learned", "carried",
                                                                        "lapsed", "refused", "lost"};

}  // namespace

const std::array<Metal, 3> kMetals{{{economy::kCopper, culture::kCopperWork, "copper"},
                                    {economy::kIron, culture::kIronWork, "iron"},
                                    {economy::kCoal, -1, "coal"}}};

const char *broken_name(Broken b) {
    static const char *names[kBroken] = {"in_use", "no_bed", "no_shipment", "buried", "unfound", "spent", "undug", "trickle",
                                         "no_knowledge", "against_land", "against_material", "against_accord",
                                         "against_hands", "against_rests"};
    return names[static_cast<int>(b)];
}

// --- The land ---------------------------------------------------------------------------------------

bool Survey::open(const Landmass &l, const std::vector<uint8_t> &open_clusters) const {
    return l.reach <= Reach::Strait || open_clusters[static_cast<size_t>(l.cluster)];
}

bool Survey::open(const Region &r, const std::vector<uint8_t> &open_clusters) const {
    return r.reach <= Reach::Strait || open_clusters[static_cast<size_t>(landmasses[static_cast<size_t>(r.stands_on)].cluster)];
}

double Survey::water_between(int32_t a, int32_t b) const {
    if (a > b) std::swap(a, b);
    for (const auto &g : gaps)
        if (static_cast<int32_t>(g[0]) == a && static_cast<int32_t>(g[1]) == b) return g[2];
    return -1.0;
}

Survey survey_land(const SocietyWorld &world, int home_cell) {
    const HexGrid &grid = world.grid();
    const int n = grid.cell_count();
    const double spacing = cell_spacing_km(grid, world.radius_km());
    const auto &flow = world.drainage().flow_km3;
    Survey out;
    std::vector<int32_t> mass(static_cast<size_t>(n));
    int32_t most = -1;
    for (int c = 0; c < n; ++c) most = std::max(most, mass[static_cast<size_t>(c)] = world.landmass(c));
    out.landmasses.resize(static_cast<size_t>(most + 1));

    // What each cell could feed, from the ground alone (yield_with_flow keeps nothing).
    const int regions = world.regions().cell_count();
    std::vector<uint8_t> foothold(static_cast<size_t>(most + 1), 0);
    std::vector<std::array<double, kReaches>> by_reach(static_cast<size_t>(regions));
    std::vector<double> habitable(static_cast<size_t>(regions), 0.0), forager(static_cast<size_t>(regions), 0.0);
    std::vector<std::pair<int32_t, float>> fed;  // habitable cells and their area
    for (int c = 0; c < n; ++c) {
        const int32_t m = mass[static_cast<size_t>(c)];
        if (m < 0) continue;
        const LandYield y = world.yield_with_flow(c, flow[static_cast<size_t>(c)]);
        if (!y.settle) continue;
        foothold[static_cast<size_t>(m)] = 1;
        const double least = kHabitablePerKm2 * y.area_km2;
        if (std::max({y.forage, y.farm(), y.herding()}) < least) continue;
        const size_t r = static_cast<size_t>(world.region_of(c));
        Landmass &l = out.landmasses[static_cast<size_t>(m)];
        l.habitable_km2 += y.area_km2;
        habitable[r] += y.area_km2;
        fed.emplace_back(c, static_cast<float>(y.area_km2));
        if (y.forage >= least) {
            l.forager_km2 += y.area_km2;
            forager[r] += y.area_km2;
        }
    }

    // The water between landmasses: every coast spreads over the sea at once, and where two meet, that is
    // the narrowest water between them: straight across, from cell centre to cell centre less one cell. (The
    // steps from cell to cell zigzag, so they find the shores and do not measure the water.)
    struct Step {
        float km;
        int32_t cell;
        bool operator<(const Step &o) const { return km != o.km ? km > o.km : cell > o.cell; }
    };
    const double reach_km = 0.6 * (kNearKm + spacing) + spacing;
    std::vector<float> dist(static_cast<size_t>(n), 1e9f);
    std::vector<int32_t> shore(static_cast<size_t>(n), -1);  // the land cell each was reached from
    std::priority_queue<Step> open;
    for (int c = 0; c < n; ++c) {
        const int32_t m = mass[static_cast<size_t>(c)];
        if (m < 0) continue;
        dist[static_cast<size_t>(c)] = 0.0f;
        shore[static_cast<size_t>(c)] = c;
        if (!foothold[static_cast<size_t>(m)]) continue;
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e)
            if (mass[static_cast<size_t>(grid.neighbor(e))] < 0) {
                open.push({0.0f, c});
                break;
            }
    }
    std::map<std::pair<int32_t, int32_t>, double> gaps;
    while (!open.empty()) {
        const Step s = open.top();
        open.pop();
        const size_t from = static_cast<size_t>(s.cell);
        if (s.km > dist[from] || s.km > reach_km) continue;
        for (int e = grid.neighbor_begin(s.cell); e < grid.neighbor_end(s.cell); ++e) {
            const int k = grid.neighbor(e);
            const size_t to = static_cast<size_t>(k);
            if (mass[to] >= 0) continue;  // (land beside this coast is this coast's own)
            const float km = s.km + static_cast<float>(world.distance_km(s.cell, k));
            if (km < dist[to]) {
                dist[to] = km;
                shore[to] = shore[from];
                open.push({km, k});
            }
        }
    }
    for (int c = 0; c < n; ++c) {
        const size_t i = static_cast<size_t>(c);
        if (mass[i] >= 0 || shore[i] < 0) continue;
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const size_t k = static_cast<size_t>(grid.neighbor(e));
            if (shore[k] < 0) continue;
            const int32_t a = mass[static_cast<size_t>(shore[i])], b = mass[static_cast<size_t>(shore[k])];
            if (a == b || !foothold[static_cast<size_t>(b)]) continue;
            const double water = world.distance_km(shore[i], shore[k]) - spacing;
            if (water > kNearKm) continue;
            const auto key = std::minmax(a, b);
            const auto it = gaps.emplace(std::pair<int32_t, int32_t>(key.first, key.second), water).first;
            it->second = std::min(it->second, water);
        }
    }
    std::vector<std::vector<std::pair<int32_t, double>>> ties(static_cast<size_t>(most + 1));
    for (const auto &[pair, water] : gaps) {
        out.gaps.push_back({static_cast<double>(pair.first), static_cast<double>(pair.second), std::max(0.0, water)});
        ties[static_cast<size_t>(pair.first)].emplace_back(pair.second, std::max(0.0, water));
        ties[static_cast<size_t>(pair.second)].emplace_back(pair.first, std::max(0.0, water));
    }
    // From home outward, always by the narrowest widest water.
    const int32_t home = home_cell >= 0 ? mass[static_cast<size_t>(home_cell)] : -1;
    if (home >= 0) {
        std::priority_queue<Step> ways;
        out.landmasses[static_cast<size_t>(home)].gap_km = 0.0;
        ways.push({0.0f, home});
        while (!ways.empty()) {
            const Step s = ways.top();
            ways.pop();
            if (s.km > static_cast<float>(out.landmasses[static_cast<size_t>(s.cell)].gap_km) + 1e-3f) continue;
            for (const auto &[to, water] : ties[static_cast<size_t>(s.cell)]) {
                Landmass &l = out.landmasses[static_cast<size_t>(to)];
                const double widest = std::max(out.landmasses[static_cast<size_t>(s.cell)].gap_km, water);
                if (l.gap_km >= 0.0 && widest >= l.gap_km) continue;
                l.gap_km = widest;
                ways.push({static_cast<float>(widest), to});
            }
        }
    }
    for (size_t m = 0; m < out.landmasses.size(); ++m) {
        Landmass &l = out.landmasses[m];
        l.reach = static_cast<int32_t>(m) == home ? Reach::Home
                  : l.gap_km < 0.0                ? Reach::Ocean
                  : l.gap_km <= kStraitKm         ? Reach::Strait
                                                  : Reach::NearShore;
    }

    // Landmasses that chains of straits join, whoever's homeland they are.
    std::vector<int32_t> root(static_cast<size_t>(most + 1));
    std::iota(root.begin(), root.end(), 0);
    const auto top = [&](int32_t i) {
        while (root[static_cast<size_t>(i)] != i) i = root[static_cast<size_t>(i)] = root[static_cast<size_t>(root[static_cast<size_t>(i)])];
        return i;
    };
    for (const auto &g : out.gaps)
        if (g[2] <= kStraitKm) root[static_cast<size_t>(top(static_cast<int32_t>(g[0])))] = top(static_cast<int32_t>(g[1]));
    std::vector<int32_t> named(static_cast<size_t>(most + 1), -1);
    for (int32_t m = 0; m <= most; ++m) {
        int32_t &name = named[static_cast<size_t>(top(m))];
        if (name < 0) name = out.clusters++;
        out.landmasses[static_cast<size_t>(m)].cluster = name;
    }

    std::map<std::pair<int32_t, int32_t>, double> by_mass;  // habitable km2 by region and landmass
    for (const auto &[c, km2] : fed) {
        const int32_t r = world.region_of(c), m = mass[static_cast<size_t>(c)];
        by_reach[static_cast<size_t>(r)][static_cast<size_t>(out.landmasses[static_cast<size_t>(m)].reach)] += km2;
        by_mass[{r, m}] += km2;
    }
    out.region_index.assign(static_cast<size_t>(regions), -1);
    for (int r = 0; r < regions; ++r) {
        const size_t i = static_cast<size_t>(r);
        if (!(habitable[i] > 0.0)) continue;
        Region reg;
        reg.id = r;
        reg.habitable_km2 = habitable[i];
        reg.forager_km2 = forager[i];
        reg.reach = static_cast<Reach>(std::max_element(by_reach[i].begin(), by_reach[i].end()) - by_reach[i].begin());
        const double whole = world.regions().area(r) * world.radius_km() * world.radius_km();
        reg.counts = habitable[i] >= kRegionHabitable * whole;
        reg.forager_counts = forager[i] >= kRegionHabitable * whole;
        double most_km2 = 0.0;
        for (auto it = by_mass.lower_bound({r, 0}); it != by_mass.end() && it->first.first == r; ++it)
            if (out.landmasses[static_cast<size_t>(it->first.second)].reach == reg.reach && it->second > most_km2) {
                most_km2 = it->second;
                reg.stands_on = it->first.second;
            }
        out.region_index[i] = static_cast<int32_t>(out.regions.size());
        out.regions.push_back(reg);
    }
    return out;
}

// --- Following the years ---------------------------------------------------------------------------

Instruments::Instruments(const Society &s, const SocietyWorld &world) {
    int home = world.grid().cell_at(world.home());
    for (const Group &g : s.groups)
        if (lives(g)) {
            home = g.cell;
            break;
        }
    survey_ = survey_land(world, home);
    home_mass_ = world.landmass(home);
    for (const char *name : {"camp", "village", "herding", "farming", "half_farm", "half_settled", "strait_crossing",
                             "near_crossing", "ocean_crossing", "sailing", "second_people", "tenth_people", "trade",
                             "regions_10", "regions_25", "regions_50", "regions_75", "people_10k", "people_100k",
                             "people_1m", "people_10m", "town", "city", "elders", "chiefs", "league", "copper_dug",
                             "iron_dug", "coal_dug", "writing", "coin", "watermill", "windmill", "workshop",
                             "workshop_wares", "steam_engine", "railway", "steamship", "sickness", "famine", "craft_lost"})
        milestones_.push_back({name});
    for (const RecordEntry &e : s.record) last_record_ = std::max(last_record_, e.id);
    last_people_ = s.population();
    if (!s.scores.empty()) scored_ = s.scores.back().years;
    observe(s, world, 0.0);
    founding_km_.clear();
}

const Instruments::Seen *Instruments::seen(int32_t id) const {
    const auto it = std::lower_bound(seen_.begin(), seen_.end(), id, [](const Seen &a, int32_t b) { return a.id < b; });
    return it != seen_.end() && it->id == id ? &*it : nullptr;
}

void Instruments::reached(const char *name, double year, bool now) {
    if (!now) return;
    for (Milestone &m : milestones_)
        if (std::strcmp(m.name, name) == 0) {
            if (m.year < 0.0) m.year = year;
            return;
        }
}

double Instruments::milestone(const std::string &name) const {
    for (const Milestone &m : milestones_)
        if (name == m.name) return m.year;
    return -1.0;
}

void Instruments::observe(const Society &s, const SocietyWorld &world, double year) {
    const bool first = seen_.empty();
    const double spacing = cell_spacing_km(world.grid(), world.radius_km());
    std::vector<Seen> now;
    now.reserve(s.groups.size());
    double people = 0.0, farm_people = 0.0, settled_people = 0.0;
    int places = 0;
    std::array<int, culture::kPractices> known{}, used{};
    size_t kept = 0;
    for (const Group &g : s.groups) {
        if (!lives(g)) continue;
        const int32_t mass = world.landmass(g.cell);
        const Seen here{g.id, g.cell, mass, g.survival.home, g.way};
        const Seen *before = seen(g.id);
        const People *p = s.people_of(g.people);
        const auto cross = [&](int32_t from) {
            if (from == mass || from < 0 || mass < 0) return;
            const double water = survey_.water_between(from, mass);
            const int kind = water < 0.0 ? 2 : water <= kStraitKm ? 0 : 1;
            ++counts_.crossings[static_cast<size_t>(kind)];
            if (!p || p->sail_since < 0.0) ++counts_.crossings_before_sail;
            reached(kind == 0 ? "strait_crossing" : kind == 1 ? "near_crossing" : "ocean_crossing", year, true);
        };
        if (before) {
            ++kept;
            if (before->cell != g.cell) {
                ++counts_.moves;
                cross(before->landmass);
            }
            const bool was = before->home == Home::Village, is = g.survival.home == Home::Village;
            counts_.settled += !was && is;
            counts_.unsettled += was && !is;
            counts_.to_farming += before->way != Way::Farming && g.way == Way::Farming;
            if (before->way != Way::Farming && g.way == Way::Farming) {
                // The same fields the sowing bar weighs against the people, with the crop now held.
                const LandYield &y = caches(world).land(g.cell);
                sowing_.push_back(static_cast<float>((y.fields * living::field_factor(caches(world), g, g.cell) +
                                                      y.floodplain * living::flood_factor(caches(world), g, g.cell)) /
                                                     g.population));
            }
            counts_.from_farming += before->way == Way::Farming && g.way != Way::Farming;
        } else if (!first) {
            // Founded since the last look. Its parent may have gone the same year: then where it stood before.
            const Seen *old = seen(g.parent);
            const Group *parent = s.group(g.parent);
            const int32_t from = old ? old->cell : parent ? parent->cell : -1;
            if (from >= 0) {
                const double km = world.distance_km(from, g.cell);
                founding_km_.push_back(static_cast<float>(km));
                ++(km <= (people::kSplitReach + 0.5) * spacing ? counts_.daughters : counts_.pioneers);
                counts_.daughters_mobile += old && old->home != Home::Village;
                ++foundings_told_;
                if (world.mobility.on && foundings_.size() < kFoundings)
                    foundings_.push_back({static_cast<float>(year), static_cast<float>(km), from, g.cell, old && old->home != Home::Village});
                cross(world.landmass(from));
            }
        }
        now.push_back(here);

        people += g.population;
        if (g.way == Way::Farming) farm_people += g.population;
        reached("camp", year, g.survival.home == Home::Camp);
        reached("herding", year, g.way == Way::Herding);
        reached("farming", year, g.way == Way::Farming);
        for (int q = 0; q < culture::kPractices; ++q) {
            const size_t i = static_cast<size_t>(q);
            if (g.culture.knows(q) && crafts_[i].known < 0.0) crafts_[i].known = year;
            if (g.culture.uses(q)) {
                if (crafts_[i].used < 0.0) crafts_[i].used = year;
                used[i] += settled(g);
            }
        }
        if (settled(g)) {
            ++places;
            settled_people += g.population;
            reached("village", year, true);
            reached("town", year, g.rank >= static_cast<int32_t>(SettlementLevel::Town));
            reached("city", year, g.rank >= static_cast<int32_t>(SettlementLevel::City));
            for (const Metal &m : kMetals)
                if (g.econ.year->made[static_cast<size_t>(m.good)] > 0.0 || g.econ.last->made[static_cast<size_t>(m.good)] > 0.0)
                    reached(m.good == economy::kCopper ? "copper_dug" : m.good == economy::kIron ? "iron_dug" : "coal_dug", year, true);
            reached("watermill", year, g.civics.drive == civic::Power::Water && g.civics.power >= 0.15f);
            reached("windmill", year, g.civics.drive == civic::Power::Wind && g.civics.power >= 0.15f);
            reached("workshop", year, g.works.open());
            reached("workshop_wares", year, g.works.made_last > 0.0f);
            reached("steam_engine", year, g.works.engines > 0.0f && g.works.steam > 0.0f);
            reached("steamship", year, g.works.sailing());
            reached("famine", year, g.hunger > society::kCrisisHunger);
        }
        // Ground newly lived on.
        const size_t r = static_cast<size_t>(world.region_of(g.cell));
        if (survey_.region_index[r] >= 0) {
            Region &reg = survey_.regions[static_cast<size_t>(survey_.region_index[r])];
            if (reg.first_year < 0.0) {
                reg.first_year = year;
                last_new_region_ = year;
            }
        }
        if (mass >= 0 && survey_.landmasses[static_cast<size_t>(mass)].first_year < 0.0)
            survey_.landmasses[static_cast<size_t>(mass)].first_year = year;
        if (mass >= 0 && settled(g) && survey_.landmasses[static_cast<size_t>(mass)].first_settled_year < 0.0)
            survey_.landmasses[static_cast<size_t>(mass)].first_settled_year = year;
    }
    if (!first) counts_.ended += static_cast<int>(seen_.size() - kept);
    seen_ = std::move(now);

    for (size_t i = 0; i < used.size(); ++i) {
        if (places < 10) break;  // a share of a handful of places says nothing
        if (crafts_[i].tenth < 0.0 && 10 * used[i] >= places) crafts_[i].tenth = year;
        if (crafts_[i].half < 0.0 && 2 * used[i] >= places) crafts_[i].half = year;
    }
    if (world.measure_food && people > 0) {
        double mobile = 0;
        gardens_ = mixed_ = settled_wild_ = 0;
        for (const Group &g : s.groups) {
            if (!lives(g)) continue;
            if (g.survival.mobile()) mobile += g.population;
            else if (g.plots.share > 0 || g.way == Way::Farming) {
                if (first_plot_ < 0) first_plot_ = year;
                if (g.plots.share > 0 && g.plots.share < 0.1) gardens_ += g.population;
                if (g.plots.share >= 0.1 && g.plots.share < 0.9) mixed_ += g.population;
            } else settled_wild_ += g.population;
        }
        if (year > 0) {
            mobile_years_ += mobile / people;
            mixed_years_ += mixed_ / people;
        }
        const auto &r = world.receipts;
        const double food = r.grain + r.wild + r.fish + r.herd;
        if (food > 0 && partial_ < 0 && 10 * r.grain >= food) partial_ = year;
        if (food > 0 && majority_ < 0 && 2 * r.grain >= food) {
            majority_ = year;
            homeland_ = global_ = 0;
            for (const Region &reg : survey_.regions)
                if (reg.counts && reg.first_year >= 0) {
                    ++global_;
                    if (reg.reach <= Reach::Strait) ++homeland_;
                }
        }
    }
    reached("half_farm", year, 2.0 * farm_people >= people && people > 0.0);
    if (farm_tenth_ < 0.0 && people > 0.0 && 10.0 * farm_people >= people) farm_tenth_ = year;
    if (farm_nine_tenths_ < 0.0 && people > 0.0 && 10.0 * farm_people >= 9.0 * people) farm_nine_tenths_ = year;
    reached("half_settled", year, 2.0 * settled_people >= people && people > 0.0);
    reached("people_10k", year, people >= 1e4);
    reached("people_100k", year, people >= 1e5);
    reached("people_1m", year, people >= 1e6);
    reached("people_10m", year, people >= 1e7);
    reached("writing", year, crafts_[culture::kWriting].used >= 0.0);
    reached("coin", year, crafts_[culture::kCoin].used >= 0.0);
    reached("railway", year, std::any_of(s.industry.rails.begin(), s.industry.rails.end(), [](const auto &r) { return r.running != 0; }));
    reached("sickness", year, !s.civics.outbreaks.empty());
    int living_peoples = 0;
    for (const People &p : s.peoples) {
        if (!(p.population > 0.0)) continue;
        ++living_peoples;
        reached("sailing", year, p.sail_since >= 0.0);
        reached("elders", year, p.culture.polity == culture::Polity::Elders);
        reached("chiefs", year, p.culture.polity == culture::Polity::Chiefs);
        reached("league", year, p.culture.polity == culture::Polity::League);
    }
    reached("second_people", year, living_peoples >= 2);
    reached("tenth_people", year, living_peoples >= 10);
    reached("trade", year, std::any_of(s.routes.begin(), s.routes.end(), [](const Route &r) { return r.total > 0.0; }));
    int counted = 0, lived = 0;
    for (const Region &r : survey_.regions)
        if (r.counts && r.reach <= Reach::Strait) {
            ++counted;
            lived += r.first_year >= 0.0;
        }
    for (const auto &[name, part] : {std::pair<const char *, double>{"regions_10", 0.10}, {"regions_25", 0.25},
                                     {"regions_50", 0.50}, {"regions_75", 0.75}})
        reached(name, year, counted > 0 && lived >= part * counted);

    // The Record tells of camps moved. It keeps the latest 240 entries: any that went by unread are counted.
    int32_t newest = last_record_;
    int32_t unread = 0;
    for (const RecordEntry &e : s.record) {
        if (e.id <= last_record_) continue;
        ++unread;
        newest = std::max(newest, e.id);
        if (e.kind != RecordKind::Moved) continue;
        counts_.cache_returns += e.title == "The band returns to its cache";
        counts_.camp_moves += e.title == "The band moves camp";
    }
    counts_.record_gaps += (newest - last_record_) - unread;
    last_record_ = newest;

    for (; annals_read_ < s.annals.size(); ++annals_read_) {
        const culture::Annal &a = s.annals[annals_read_];
        ++crafts_[a.practice].annals[static_cast<size_t>(a.kind)];
        reached("craft_lost", year, a.kind == culture::AnnalKind::Lost);
    }

    for (const ScoreSample &sc : s.scores) {
        if (sc.years <= scored_) continue;
        scored_ = sc.years;
        births_ += sc.births;
        deaths_ += sc.deaths;
        ++years_scored_;
        years_falling_ += sc.population < last_people_;
        if (last_people_ > 0.0) worst_fall_ = std::max(worst_fall_, 1.0 - sc.population / last_people_);
        last_people_ = sc.population;
    }
}

// --- The figures at one moment ---------------------------------------------------------------------

std::string Instruments::adoption(const SocietyWorld &w) const {
    const auto &r = w.receipts;
    return member("adoption", Object().year("first", first_plot_).year("partial", partial_).year("majority", majority_)
        .year("fixed_at_half", homeland_).year("global_at_half", global_)
        .num("grain", r.grain, 6).num("fish", r.fish, 6).num("wild", r.wild, 6).num("herd", r.herd, 6)
        .num("fields", r.fields, 6).num("other", r.other, 6).num("gardens", gardens_).num("mixed", mixed_)
        .num("settled_wild", settled_wild_).num("mobile_years", mobile_years_, 4).num("mixed_years", mixed_years_, 4));
}

std::string Instruments::exploration(const Society &s, const SocietyWorld &world, double year) const {
    std::vector<uint8_t> here(survey_.regions.size(), 0);
    std::vector<uint8_t> on(survey_.landmasses.size(), 0);
    double farthest = 0.0;
    int crowded = 0, looked = 0, too_big = 0, places = 0;
    for (const Group &g : s.groups) {
        if (!lives(g)) continue;
        const int32_t r = survey_.region_index[static_cast<size_t>(world.region_of(g.cell))];
        if (r >= 0) here[static_cast<size_t>(r)] = 1;
        const int32_t m = world.landmass(g.cell);
        if (m >= 0) on[static_cast<size_t>(m)] = 1;
        farthest = std::max(farthest, world.distance_km(world.home(), world.grid().center(g.cell)));
        if (!settled(g)) continue;
        // Why a settled place sends nobody out: it must be crowded, and have looked and found nothing, or be
        // too large for any cell near it to feed the 45% of its people the engine asks of a new site.
        ++places;
        if (detail::crowding(s, caches(world), g) < people::kSplitCrowding) continue;
        ++crowded;
        looked += g.split_look_years > s.season_start_years;
        double best = 0.0;
        for (const int c : world.rings(g.cell, people::kSplitReach)) {
            const LandYield &y = caches(world).land(c);
            if (y.land && y.settle) best = std::max({best, y.forage, y.farm(), y.herding()});
        }
        too_big += best < 1.5 * people::kSplitShare * g.population;
    }
    // The land each people works, by reach.
    std::array<double, kReaches> worked{}, land{};
    for (const Landmass &l : survey_.landmasses) land[static_cast<size_t>(l.reach)] += l.habitable_km2;
    for (const int32_t c : s.land.cell) {
        const int32_t m = world.landmass(c);
        if (m >= 0) worked[static_cast<size_t>(survey_.landmasses[static_cast<size_t>(m)].reach)] +=
            world.grid().area(c) * world.radius_km() * world.radius_km();
    }
    Object regions, forager, masses, km2;
    for (int k = 0; k < kReaches; ++k) {
        int total = 0, now = 0, ever = 0, f_total = 0, f_now = 0, m_total = 0, m_now = 0;
        for (size_t i = 0; i < survey_.regions.size(); ++i) {
            const Region &r = survey_.regions[i];
            if (static_cast<int>(r.reach) != k) continue;
            total += r.counts;
            now += r.counts && here[i];
            ever += r.counts && r.first_year >= 0.0;
            f_total += r.forager_counts;
            f_now += r.forager_counts && here[i];
        }
        for (size_t i = 0; i < survey_.landmasses.size(); ++i) {
            const Landmass &l = survey_.landmasses[i];
            if (static_cast<int>(l.reach) != k || !l.counts()) continue;
            ++m_total;
            m_now += on[i];
        }
        const char *name = kReachNames[static_cast<size_t>(k)];
        regions.raw(name, Object().num("reachable", total).num("lived_in", now).num("ever", ever).done());
        forager.raw(name, Object().num("reachable", f_total).num("lived_in", f_now).done());
        masses.raw(name, Object().num("reachable", m_total).num("lived_on", m_now).done());
        km2.raw(name, Object().num("habitable", land[static_cast<size_t>(k)]).num("worked", worked[static_cast<size_t>(k)]).done());
    }
    std::vector<double> km(founding_km_.begin(), founding_km_.end());
    std::sort(km.begin(), km.end());
    Object o;
    o.raw("regions", regions.done()).raw("forager_regions", forager.done()).raw("landmasses", masses.done());
    o.raw("km2", km2.done());
    o.raw("founded", Object().num("daughters", counts_.daughters).num("pioneers", counts_.pioneers)
                         .num("by_bands", counts_.daughters_mobile).num("ended", counts_.ended)
                         .num("km_median", at(km, 0.5)).num("km_most", at(km, 1.0)).done());
    o.raw("crossings", Object().num("strait", counts_.crossings[0]).num("near_shore", counts_.crossings[1])
                           .num("ocean", counts_.crossings[2]).num("before_sailing", counts_.crossings_before_sail).done());
    o.raw("frontier", Object().num("settled", places).num("crowded", crowded).num("found_no_land", looked)
                          .num("too_big_to_split", too_big).num("years_still", year - last_new_region_, 1).done());
    o.num("farthest_km", farthest);
    return member("exploration", o);
}

std::string Instruments::subsistence(const Society &s, const SocietyWorld &world, double) const {
    static const char *homes[] = {"band", "camp", "village"}, *ways[] = {"foraging", "farming", "herding"};
    std::array<std::array<double, 3>, 3> people{};
    std::array<std::array<int, 3>, 3> groups{};
    std::vector<double> sizes;
    std::array<double, 4> food{};  // grain, livestock, fish, wild
    std::array<int, 6> ranks{};
    int caches_kept = 0, old_wild = 0;
    double old_wild_people = 0.0, total = 0.0;
    std::vector<double> crowds;
    const double now = s.season_start_years;
    for (const Group &g : s.groups) {
        if (!lives(g)) continue;
        static_assert(static_cast<int>(Home::Band) == 1 && static_cast<int>(Home::Village) == 3 && kLastWay == 2);
        const size_t h = static_cast<size_t>(g.survival.home) - 1, w = static_cast<size_t>(g.way);
        people[h][w] += g.population;
        ++groups[h][w];
        total += g.population;
        const auto &made = g.econ.last->made;
        food[0] += made[economy::kGrain];
        food[1] += made[economy::kLivestock];
        food[2] += made[economy::kFish];
        food[3] += made[economy::kWild];
        caches_kept += g.survival.mobile() && g.survival.cache_cell >= 0;
        if (!settled(g)) continue;
        sizes.push_back(g.population);
        ++ranks[static_cast<size_t>(std::clamp(g.rank, 0, 5))];
        crowds.push_back(detail::crowding(s, caches(world), g));
        if (g.way != Way::Farming && now - g.founded_years >= 100.0) {
            ++old_wild;
            old_wild_people += g.population;
        }
    }
    std::sort(sizes.begin(), sizes.end());
    std::sort(crowds.begin(), crowds.end());
    Object o;
    for (int h = 0; h < 3; ++h) {
        Object row;
        for (int w = 0; w < 3; ++w)
            row.raw(ways[w], Object().num("groups", groups[static_cast<size_t>(h)][static_cast<size_t>(w)])
                                 .num("people", people[static_cast<size_t>(h)][static_cast<size_t>(w)]).done());
        o.raw(homes[h], row.done());
    }
    const double all = std::accumulate(food.begin(), food.end(), 0.0);
    o.raw("food_share", Object().num("grain", share(food[0], all), 4).num("livestock", share(food[1], all), 4)
                            .num("fish", share(food[2], all), 4).num("wild", share(food[3], all), 4).done());
    o.raw("sizes", Object().num("p10", at(sizes, 0.1)).num("median", at(sizes, 0.5)).num("p90", at(sizes, 0.9))
                       .num("largest", at(sizes, 1.0)).num("largest_share", share(at(sizes, 1.0), total), 4).done());
    o.raw("ranks", Object().num("towns", ranks[3]).num("cities", ranks[4] + ranks[5]).done());
    o.raw("camps", Object().num("caches_kept", caches_kept).num("returns_to_cache", counts_.cache_returns)
                       .num("camp_moves", counts_.camp_moves).num("moves", counts_.moves).num("unread", counts_.record_gaps).done());
    o.raw("changes", Object().num("settled", counts_.settled).num("unsettled", counts_.unsettled)
                         .num("to_farming", counts_.to_farming).num("from_farming", counts_.from_farming).done());
    o.raw("without_fields", Object().num("villages_100_years", old_wild).num("people", old_wild_people).done());
    o.raw("crowding", Object().num("median", at(crowds, 0.5), 3).num("p90", at(crowds, 0.9), 3).done());
    return member("subsistence", o);
}

std::string Instruments::cultures(const Society &s, const SocietyWorld &, double) const {
    static const char *lives_by[] = {"foragers", "fishers", "herders", "farmers", "river_farmers"};
    static const char *rules[] = {"bands", "elders", "chiefs", "leagues"};
    std::array<int, 5> way{};
    std::array<int, 4> rule{};
    std::map<int32_t, std::pair<int, std::array<int, culture::kPractices>>> use;  // by people: settled places, users
    for (const Group &g : s.groups) {
        if (!settled(g)) continue;
        auto &u = use[g.people];
        ++u.first;
        for (int p = 0; p < culture::kPractices; ++p) u.second[static_cast<size_t>(p)] += g.culture.uses(p);
    }
    std::vector<std::pair<double, int32_t>> order;
    for (const People &p : s.peoples) {
        if (!(p.population > 0.0)) continue;
        ++way[static_cast<size_t>(p.way)];
        ++rule[static_cast<size_t>(p.culture.polity)];
        if (use.count(p.id)) order.emplace_back(-p.population, p.id);
    }
    // How unlike the peoples are: over pairs, the share of the practices either uses that only one does. A
    // people uses what a quarter of its settled places do. At most the 200 largest peoples.
    std::sort(order.begin(), order.end());
    if (order.size() > 200) order.resize(200);
    std::vector<culture::Known> sets;
    for (const auto &[_, id] : order) {
        const auto &u = use[id];
        culture::Known k;
        for (size_t p = 0; p < u.second.size(); ++p) k[p] = 4 * u.second[p] >= u.first;
        sets.push_back(k);
    }
    double unlike = 0.0;
    int pairs = 0;
    for (size_t a = 0; a < sets.size(); ++a)
        for (size_t b = a + 1; b < sets.size(); ++b) {
            const size_t either = (sets[a] | sets[b]).count(), both = (sets[a] & sets[b]).count();
            unlike += either ? 1.0 - static_cast<double>(both) / static_cast<double>(either) : 0.0;
            ++pairs;
        }
    int current = 0, sea = 0, trading = 0, raiding = 0, war = 0, routes = 0, sailing = 0;
    for (const Contact &c : s.contacts) {
        if (!c.current) continue;
        ++current;
        sea += c.sea;
        trading += c.state == ContactState::Trading;
        raiding += c.state == ContactState::Raiding;
        war += c.war;
    }
    for (const Route &r : s.routes) routes += r.open;
    for (const People &p : s.peoples) sailing += p.population > 0.0 && p.sail_since >= 0.0;
    std::array<int, culture::kLastAnnalKind + 1> told{};
    int known = 0, used = 0;
    for (const Craft &c : crafts_) {
        known += c.known >= 0.0;
        used += c.used >= 0.0;
        for (size_t k = 0; k < told.size(); ++k) told[k] += c.annals[k];
    }
    Object ways, polity, annals, o;
    for (size_t i = 0; i < way.size(); ++i) ways.num(lives_by[i], way[i]);
    for (size_t i = 0; i < rule.size(); ++i) polity.num(rules[i], rule[i]);
    for (size_t i = 0; i < told.size(); ++i) annals.num(kAnnalNames[i], told[i]);
    o.num("peoples", std::accumulate(way.begin(), way.end(), 0)).num("sailing_peoples", sailing);
    o.raw("live_by", ways.done()).raw("rule", polity.done());
    o.raw("unlikeness", pairs ? text_of(unlike / pairs, 4) : "null");
    o.raw("contacts", Object().num("current", current).num("by_sea", sea).num("trading", trading).num("raiding", raiding)
                          .num("at_war", war).num("trade_links", static_cast<double>(s.links.size())).num("open_routes", routes).done());
    o.raw("practices", Object().num("ever_known", known).num("ever_used", used).done());
    o.raw("annals", annals.num("full", s.annals.size() >= Society::kMaxAnnals).done());
    return member("cultures", o);
}

// The same order the engine works in: ground, a find, digging or a delivery, enough of it, the craft, its use.
Broken Instruments::broken_link(const Society &s, const SocietyWorld &world, const Group &g, const Metal &m, bool linked_digger) const {
    const size_t k = static_cast<size_t>(m.good);
    if (m.practice >= 0 ? g.culture.uses(m.practice) : g.econ.last->used[k] > 0.0) return Broken::InUse;
    const double enough = detail::mineral_share(g, m.good);
    if (enough < culture::kMetalFrom) {
        if (g.econ.last->made[k] > 0.0 || g.econ.last->in[k] > 0.0) return Broken::Trickle;
        const bool digging = g.culture.stone.any() || g.culture.knows(culture::kCanals) || g.culture.knows(culture::kPlough);
        int bed = 0, shallow = 0, found = 0, left = 0;  // (prospect_ore's own tests, in order)
        const auto look = [&](int c) {
            const SocietyWorld::Outcrop rock = caches(world).outcrop(c);
            if (rock.good != m.good) return;
            ++bed;
            if (rock.cover > (digging ? 55.0 : 12.0)) return;
            ++shallow;
            if (std::none_of(s.finds.begin(), s.finds.end(), [&](const Society::Find &f) {
                    return f.people == g.people && f.cell == c && f.good == m.good;
                }))
                return;
            ++found;
            left += detail::ore_yield_factor(s, g, rock) > 0.0;
        };
        look(g.cell);
        for (int e = world.grid().neighbor_begin(g.cell); e < world.grid().neighbor_end(g.cell); ++e) look(world.grid().neighbor(e));
        if (left) return Broken::Undug;
        if (found) return Broken::Spent;
        if (linked_digger) return Broken::NoShipment;
        if (shallow) return Broken::Unfound;
        return bed ? Broken::Buried : Broken::NoBed;
    }
    if (m.practice < 0) return Broken::InUse;
    if (!g.culture.knows(m.practice)) return Broken::NoKnowledge;
    switch (static_cast<culture::Against>(g.culture.against[static_cast<size_t>(m.practice)])) {
        case culture::Against::Material: return Broken::Material;
        case culture::Against::Accord: return Broken::Accord;
        case culture::Against::Hands: return Broken::Hands;
        case culture::Against::Rests: return Broken::Rests;
        case culture::Against::None: return Broken::InUse;  // taking it up
        default: return Broken::Land;
    }
}

std::string Instruments::supply(const Society &s, const SocietyWorld &world) {
    if (!beds_read_) {
        beds_read_ = true;
        const auto rock = caches(world).outcrop_reader();
        for (int c = 0; c < world.grid().cell_count(); ++c) {
            const int32_t m = world.landmass(c);
            if (m < 0 || survey_.landmasses[static_cast<size_t>(m)].reach > Reach::Strait) continue;
            const int good = rock(c, 1.0).good;
            for (size_t i = 0; i < kMetals.size(); ++i)
                if (kMetals[i].good == good) beds_[i].push_back(c);
        }
    }
    // Who is tied to whom by trade, over any number of links.
    std::vector<int32_t> root(s.groups.size());
    std::iota(root.begin(), root.end(), 0);
    const auto top = [&](int32_t i) {
        while (root[static_cast<size_t>(i)] != i) i = root[static_cast<size_t>(i)] = root[static_cast<size_t>(root[static_cast<size_t>(i)])];
        return i;
    };
    for (const TradeLink &l : s.links) {
        const Group *a = s.group(l.a), *b = s.group(l.b);
        if (a && b) root[static_cast<size_t>(top(static_cast<int32_t>(a - s.groups.data())))] = top(static_cast<int32_t>(b - s.groups.data()));
    }
    Object o;
    int places = 0;
    double people = 0.0;
    for (const Group &g : s.groups)
        if (settled(g)) {
            ++places;
            people += g.population;
        }
    o.num("settled", places);
    for (size_t i = 0; i < kMetals.size(); ++i) {
        const Metal &m = kMetals[i];
        const size_t k = static_cast<size_t>(m.good);
        std::vector<uint8_t> digs(s.groups.size(), 0);
        for (size_t j = 0; j < s.groups.size(); ++j)
            if (s.groups[j].econ.last->made[k] > 0.0) digs[static_cast<size_t>(top(static_cast<int32_t>(j)))] = 1;
        std::array<int, kBroken> stop{};
        std::array<double, kBroken> stop_people{};
        int dug = 0, sent = 0, enough = 0, knows = 0, uses = 0, linked = 0;
        double made = 0.0, burned = 0.0;
        std::vector<double> near;
        for (size_t j = 0; j < s.groups.size(); ++j) {
            const Group &g = s.groups[j];
            if (!settled(g)) continue;
            const bool tied = digs[static_cast<size_t>(top(static_cast<int32_t>(j)))] != 0;
            const size_t b = static_cast<size_t>(broken_link(s, world, g, m, tied));
            ++stop[b];
            stop_people[b] += g.population;
            linked += tied;
            dug += g.econ.last->made[k] > 0.0;
            sent += g.econ.last->in[k] > 0.0;
            made += g.econ.last->made[k];
            burned += g.econ.last->used[k];
            enough += detail::mineral_share(g, m.good) >= culture::kMetalFrom;
            if (m.practice >= 0) {
                knows += g.culture.knows(m.practice);
                uses += g.culture.uses(m.practice);
            }
            if (!beds_[i].empty()) {
                const Vec3 from = world.grid().center(g.cell);
                double most = -1.0;
                for (const int32_t c : beds_[i]) most = std::max(most, dot(from, world.grid().center(c)));
                near.push_back(std::acos(std::clamp(most, -1.0, 1.0)) * world.radius_km());
            }
        }
        std::sort(near.begin(), near.end());
        Object stops, weight, facts;
        for (int b = 0; b < kBroken; ++b)
            if (stop[static_cast<size_t>(b)]) {
                stops.num(broken_name(static_cast<Broken>(b)), stop[static_cast<size_t>(b)]);
                weight.num(broken_name(static_cast<Broken>(b)), stop_people[static_cast<size_t>(b)]);
            }
        facts.num("beds", static_cast<double>(beds_[i].size())).num("linked_to_digger", linked).num("dug", dug).num("sent", sent);
        facts.num("enough", enough);
        facts.raw("knows", m.practice < 0 ? "null" : std::to_string(knows)).raw("uses", m.practice < 0 ? "null" : std::to_string(uses));
        facts.num("made_a_year", made, 2).num("used_a_year", burned, 2);
        facts.raw("bed_km_nearest", near.empty() ? "null" : text_of(near.front(), 0));
        facts.raw("bed_km_median", near.empty() ? "null" : text_of(at(near, 0.5), 0));
        o.raw(m.name, Object().raw("stops", stops.done()).raw("people", weight.done()).raw("facts", facts.done()).done());
    }

    // Food, where last year's was short: what the engine itself held against the harvest.
    std::map<std::string, std::pair<int, double>> food;
    int unsent = 0;
    for (const Group &g : s.groups) {
        if (!settled(g)) continue;
        const char *why = "fed";
        if (g.econ.hungry_year || g.hungry_seasons > 0 || g.hunger > society::kCrisisHunger) {
            const double worst = std::max({g.harvest_dry, g.harvest_flood, g.harvest_cold});
            why = detail::crowding(s, caches(world), g) >= 1.0 ? "too_many_for_the_land"
                  : worst < 0.1                                ? "other"
                  : worst == g.harvest_dry                     ? "drought"
                  : worst == g.harvest_flood                   ? "flood"
                                                               : "cold";
            unsent += g.econ.food_in <= 0.0;
        }
        ++food[why].first;
        food[why].second += g.population;
    }
    Object stops, weight;
    for (const auto &[why, n] : food) {
        stops.num(why.c_str(), n.first);
        weight.num(why.c_str(), n.second);
    }
    o.raw("food", Object().raw("stops", stops.done()).raw("people", weight.done())
                      .raw("facts", Object().num("hungry_and_sent_nothing", unsent).done()).done());

    // Industry: how many settled places get past each step, each counted among those before it.
    static const char *idles[] = {"working", "material", "fuel", "hands", "demand", "upkeep", "water"};
    static const char *againsts[] = {"land", "material", "accord", "hands", "taking_it_up", "unknown", "rests"};
    int large = 0, stuff = 0, counting = 0, knows = 0, uses = 0, open = 0, working = 0, powered = 0, engines = 0, fleets = 0;
    std::array<int, 7> idle{}, against{};
    for (const Group &g : s.groups) {
        if (!settled(g) || g.population < industry::kFromPeople) continue;
        ++large;
        const auto &c = g.culture;
        if (!c.uses(culture::kIronWork) && !c.uses(culture::kWeaving)) continue;
        ++stuff;
        if (!c.uses(culture::kWeights) && !c.uses(culture::kShellMoneyUse) && !c.uses(culture::kCoin) && !c.uses(culture::kTallies)) continue;
        ++counting;
        if (!c.knows(culture::kWorkshops)) continue;
        ++knows;
        if (!c.uses(culture::kWorkshops)) {
            ++against[std::min<size_t>(c.against[culture::kWorkshops], 6)];
            continue;
        }
        ++uses;
    }
    double wares = 0.0, hands = 0.0;
    for (const Group &g : s.groups) {
        if (!settled(g)) continue;
        engines += g.works.engines > 0.0f;
        fleets += g.works.fleet > 0.0f;
        if (!g.works.open()) continue;
        ++open;
        working += g.works.made_last > 0.0f;
        powered += g.works.drive != industry::Drive::Hand;
        ++idle[static_cast<size_t>(g.works.idle)];
        wares += g.works.made_last;
        hands += g.works.hands;
    }
    Object idle_o, against_o;
    for (size_t i = 0; i < idle.size(); ++i)
        if (idle[i]) idle_o.num(idles[i], idle[i]);
    for (size_t i = 0; i < against.size(); ++i)
        if (against[i]) against_o.num(againsts[i], against[i]);
    o.raw("industry", Object().num("thousand_people", large).num("and_iron_or_cloth", stuff).num("and_counting", counting)
                          .num("and_know_workshops", knows).num("and_use_them", uses).num("open", open).num("working", working)
                          .num("powered", powered).num("engines", engines).num("railways", static_cast<double>(s.industry.rails.size()))
                          .num("steam_fleets", fleets).num("wares_a_year", wares).num("hands_share", share(hands, people), 4)
                          .raw("idle", idle_o.done()).raw("not_used_because", against_o.done()).done());
    return member("supply", o);
}

std::string Instruments::health(const Society &s, const SocietyWorld &) const {
    double people = 0.0, hungry = 0.0, stores = 0.0, dry = 0.0, foul = 0.0, sick = 0.0;
    int places = 0, hungry_places = 0, dry_places = 0, foul_places = 0;
    for (const Group &g : s.groups) {
        if (!lives(g)) continue;
        people += g.population;
        stores += g.stores;
        const bool h = g.hunger > society::kCrisisHunger;
        hungry += h ? g.population : 0.0;
        hungry_places += h;
        if (!settled(g)) continue;
        ++places;
        dry_places += g.civics.supply < 0.9f;
        foul_places += g.civics.clean < 0.7f;
        dry += g.civics.supply < 0.9f ? g.population : 0.0;
        foul += g.civics.clean < 0.7f ? g.population : 0.0;
        sick += g.population * g.civics.sick;
    }
    Object o;
    o.num("births", births_).num("deaths", deaths_).num("years_falling", years_falling_).num("years_counted", years_scored_);
    o.num("worst_yearly_fall", worst_fall_, 4);
    o.raw("hunger", Object().num("groups", hungry_places).num("people_share", share(hungry, people), 4).num("stores_years", share(stores, people), 3).done());
    o.raw("water", Object().num("settled", places).num("short_places", dry_places).num("short_people_share", share(dry, people), 4)
                       .num("foul_places", foul_places).num("foul_people_share", share(foul, people), 4).done());
    int struck = 0;
    for (const civic::Epidemic &e : s.civics.outbreaks) struck += e.places;
    o.raw("sickness", Object().num("outbreaks", static_cast<double>(s.civics.outbreaks.size())).num("places_struck", struck)
                          .num("flux_deaths", s.civics.dead[civic::kFlux]).num("fever_deaths", s.civics.dead[civic::kFever])
                          .num("filth_deaths", s.civics.fouled).num("sick_people_share", share(sick, people), 4).done());
    return member("health", o);
}

// --- The theoretical frontier ----------------------------------------------------------------------

std::string Instruments::expansion(const Society &s, const SocietyWorld &world) const {
    std::vector<uint8_t> here(survey_.regions.size(), 0), on(survey_.landmasses.size(), 0);
    std::vector<uint8_t> now(static_cast<size_t>(survey_.clusters), 0), ever(static_cast<size_t>(survey_.clusters), 0);
    int over = 0;
    for (const Group &g : s.groups) {
        if (!lives(g)) continue;
        const int32_t r = survey_.region_index[static_cast<size_t>(world.region_of(g.cell))];
        if (r >= 0) here[static_cast<size_t>(r)] = 1;
        const int32_t m = world.landmass(g.cell);
        if (m >= 0) {
            on[static_cast<size_t>(m)] = 1;
            now[static_cast<size_t>(survey_.landmasses[static_cast<size_t>(m)].cluster)] = 1;
        }
        over += settled(g) && detail::crowding(s, caches(world), g) >= world.research_rules().split_crowding;
    }
    int footholds_now = 0, footholds_ever = 0, masses_now = 0, masses_ever = 0;
    double global_km2 = 0.0, fixed_km2 = 0.0, now_km2 = 0.0, ever_km2 = 0.0;
    for (size_t i = 0; i < survey_.landmasses.size(); ++i) {
        const Landmass &l = survey_.landmasses[i];
        if (l.first_year < 0.0) continue;
        ++footholds_ever;
        ever[static_cast<size_t>(l.cluster)] = 1;
        masses_ever += l.counts();
    }
    for (size_t i = 0; i < survey_.landmasses.size(); ++i) {
        const Landmass &l = survey_.landmasses[i];
        footholds_now += on[i];
        masses_now += l.counts() && on[i];
        global_km2 += l.habitable_km2;
        fixed_km2 += l.reach <= Reach::Strait ? l.habitable_km2 : 0.0;
        now_km2 += survey_.open(l, now) ? l.habitable_km2 : 0.0;
        ever_km2 += survey_.open(l, ever) ? l.habitable_km2 : 0.0;
    }
    int global = 0, fixed = 0, fixed_here = 0, fixed_ever = 0, open_now = 0, open_now_here = 0, open_ever = 0, open_ever_ever = 0;
    int here_n = 0, ever_n = 0;
    for (size_t i = 0; i < survey_.regions.size(); ++i) {
        const Region &r = survey_.regions[i];
        if (!r.counts) continue;
        const bool lived = r.first_year >= 0.0, in = here[i] != 0;
        ++global;
        here_n += in;
        ever_n += lived;
        if (r.reach <= Reach::Strait) {
            ++fixed;
            fixed_here += in;
            fixed_ever += lived;
        }
        if (survey_.open(r, now)) {
            ++open_now;
            open_now_here += in;
        }
        if (survey_.open(r, ever)) {
            ++open_ever;
            open_ever_ever += lived;
        }
    }
    Object o;
    o.raw("global", Object().num("regions", global).num("habitable_km2", global_km2).done());
    o.raw("fixed", Object().num("regions", fixed).num("habitable_km2", fixed_km2).num("lived_in", fixed_here).num("ever", fixed_ever).done());
    o.raw("current", Object().num("footholds", footholds_now).num("regions", open_now).num("habitable_km2", now_km2)
                         .num("lived_in", open_now_here).done());
    o.raw("historical", Object().num("footholds", footholds_ever).num("regions", open_ever).num("habitable_km2", ever_km2)
                            .num("ever", open_ever_ever).done());
    o.raw("inhabited", Object().num("regions_now", here_n).num("regions_ever", ever_n).num("landmasses_now", masses_now)
                           .num("landmasses_ever", masses_ever).done());
    o.num("over_split_bar", over);
    return member("expansion", o);
}

// --- Established footholds (protocol 4) ------------------------------------------------------------

// A foothold a settled place holds, counted as expansion() counts footholds, but only for a village (not a band or
// a camp). A visitor that moves on leaves this frontier as it found it; a daughter settlement opens its land.
std::string Instruments::established(const Society &s, const SocietyWorld &world) const {
    std::vector<uint8_t> here(survey_.regions.size(), 0), on(survey_.landmasses.size(), 0);
    std::vector<uint8_t> now(static_cast<size_t>(survey_.clusters), 0), ever(static_cast<size_t>(survey_.clusters), 0);
    for (const Group &g : s.groups) {
        if (!lives(g)) continue;
        const int32_t r = survey_.region_index[static_cast<size_t>(world.region_of(g.cell))];
        if (r >= 0) here[static_cast<size_t>(r)] = 1;
        const int32_t m = world.landmass(g.cell);
        if (m >= 0 && settled(g)) {
            on[static_cast<size_t>(m)] = 1;
            now[static_cast<size_t>(survey_.landmasses[static_cast<size_t>(m)].cluster)] = 1;
        }
    }
    int footholds_now = 0, footholds_ever = 0;
    double now_km2 = 0.0, ever_km2 = 0.0;
    for (size_t i = 0; i < survey_.landmasses.size(); ++i) {
        const Landmass &l = survey_.landmasses[i];
        footholds_now += on[i];
        if (l.first_settled_year >= 0.0) {
            ++footholds_ever;
            ever[static_cast<size_t>(l.cluster)] = 1;
        }
    }
    for (const Landmass &l : survey_.landmasses) {
        now_km2 += survey_.open(l, now) ? l.habitable_km2 : 0.0;
        ever_km2 += survey_.open(l, ever) ? l.habitable_km2 : 0.0;
    }
    int open_now = 0, open_now_here = 0, open_ever = 0, open_ever_lived = 0;
    for (size_t i = 0; i < survey_.regions.size(); ++i) {
        const Region &r = survey_.regions[i];
        if (!r.counts) continue;
        if (survey_.open(r, now)) {
            ++open_now;
            open_now_here += here[i] != 0;
        }
        if (survey_.open(r, ever)) {
            ++open_ever;
            open_ever_lived += r.first_year >= 0.0;
        }
    }
    Object o;
    o.raw("now", Object().num("footholds", footholds_now).num("regions", open_now).num("habitable_km2", now_km2)
                         .num("lived_in", open_now_here).done());
    o.raw("ever", Object().num("footholds", footholds_ever).num("regions", open_ever).num("habitable_km2", ever_km2)
                      .num("ever", open_ever_lived).done());
    return member("established", o);
}

// --- Moving, settling and parting (protocol 6) ------------------------------------------------------

namespace {
constexpr int kLastingSeasons = 80;  // lived in for twenty years without a break
constexpr int kReturns = 3;          // arrivals that make a region one people come back to
}  // namespace

std::string Instruments::mobility(const Society &s, const SocietyWorld &world) const {
    static const char *homes[] = {"bands", "new_camps", "known_camps", "villages"};
    static const char *choices[] = {"none", "food", "known_fields", "packed", "dry", "lean_season", "lean_year", "better", "no_ground"};
    static const char *parts[] = {"few", "cooling", "unready", "unreachable", "taken", "poor", "no_better", "opportunity", "pressure"};
    const mobility::Ledger &m = world.mobility;
    Object years, settled_by, weighed, parted, o;
    for (size_t i = 0; i < m.people_years.size(); ++i) years.num(homes[i], m.people_years[i]);
    for (size_t i = 1; i < m.settled.size(); ++i) {
        settled_by.num(choices[i], m.settled[i]);
        weighed.num(choices[i], m.weighed[i]);
    }
    for (size_t i = 0; i < m.parted.size(); ++i) parted.num(parts[i], m.parted[i]);
    int alive = 0, now_settled = 0;
    double daughters = 0.0;
    for (const int32_t id : m.daughters)
        if (const Group *g = s.group(id); g && lives(*g)) {
            ++alive;
            now_settled += settled(*g);
            daughters += g->population;
        }
    // Each region the expansion figures call lived in counts once, by the best of: lived in for twenty years on end,
    // come back to, or passed through. They look once a year and the ledger every season, so a stay that began and
    // ended between two looks is in none of them. It is counted apart, as `between`.
    int lasting = 0, held = 0, recurring = 0, passing = 0, between = 0;
    for (const Region &r : survey_.regions) {
        if (!r.counts || static_cast<size_t>(r.id) >= m.visits.size()) continue;
        const auto &v = m.visits[static_cast<size_t>(r.id)];
        if (r.first_year < 0.0) {
            between += v.seasons > 0;
            continue;
        }
        held += v.run >= kLastingSeasons;
        ++(v.longest >= kLastingSeasons ? lasting : v.arrivals >= kReturns ? recurring : passing);
    }
    o.raw("people_years", years.done()).raw("settled", settled_by.done()).raw("weighed", weighed.done()).raw("parted", parted.done());
    o.raw("daughters", Object().num("sent", static_cast<double>(m.daughters.size())).num("alive", alive).num("settled", now_settled)
                           .num("people", daughters).num("provisions", m.provisions, 2).num("over_water", m.sea_parted)
                           .num("water_in_the_way", m.sea_blocked).done());
    o.raw("moves", Object().num("all", m.moves).num("returns", m.returns).done());
    o.raw("regions", Object().num("lasting", lasting).num("held", held).num("recurring", recurring).num("passing", passing).num("between", between).done());
    return member("mobility", o);
}

std::string Instruments::journeys(const SocietyWorld &world) const {
    const auto place = [&](int32_t cell) {
        const Vec3 p = world.grid().center(cell);
        return text_of(std::asin(std::clamp(p.z, -1.0, 1.0)) * 57.29577951308232, 1) + "," + text_of(std::atan2(p.y, p.x) * 57.29577951308232, 1);
    };
    std::string founded, stays;
    for (const Founding &f : foundings_)
        founded += (founded.empty() ? "[" : ",[") + text_of(f.year, 0) + "," + std::to_string(static_cast<int>(f.by_mobile)) + "," +
                   place(f.from) + "," + place(f.to) + "," + text_of(f.km, 0) + "]";
    for (const Region &r : survey_.regions) {
        const auto v = static_cast<size_t>(r.id) < world.mobility.visits.size() ? world.mobility.visits[static_cast<size_t>(r.id)]
                                                                                : mobility::Ledger::Visit{};
        stays += (stays.empty() ? "[" : ",[") + std::to_string(v.seasons) + "," + std::to_string(v.longest) + "," + std::to_string(v.arrivals) + "]";
    }
    return Object().num("founded", foundings_told_).raw("foundings", "[" + founded + "]").raw("stays", "[" + stays + "]").done();
}

std::string Instruments::screening(const SocietyWorld &) const {
    // When a region first came within the historical frontier: at once, or with the first foothold that opens it.
    std::vector<double> cluster_since(static_cast<size_t>(survey_.clusters), -1.0);
    for (const Landmass &l : survey_.landmasses) {
        double &since = cluster_since[static_cast<size_t>(l.cluster)];
        if (l.first_year >= 0.0 && (since < 0.0 || l.first_year < since)) since = l.first_year;
    }
    std::string opened;
    for (const Region &r : survey_.regions) {
        const double y = r.reach <= Reach::Strait
                             ? 0.0
                             : cluster_since[static_cast<size_t>(survey_.landmasses[static_cast<size_t>(r.stands_on)].cluster)];
        opened += (opened.empty() ? "" : ",") + (y < 0.0 ? std::string("null") : text_of(y, 1));
    }
    std::vector<double> margin(sowing_.begin(), sowing_.end());
    std::sort(margin.begin(), margin.end());
    const auto of = [&](double q) { return margin.empty() ? std::string("null") : text_of(at(margin, q), 2); };
    Object o;
    o.year("farm_tenth", farm_tenth_).year("farm_nine_tenths", farm_nine_tenths_);
    o.raw("sowing_margin", Object().num("sowings", static_cast<double>(margin.size())).raw("least", of(0.0))
                               .raw("p10", of(0.1)).raw("median", of(0.5)).done());
    o.raw("opened", "[" + opened + "]");
    return o.done();
}

// --- The history -----------------------------------------------------------------------------------

std::string Instruments::history(const Society &s, const SocietyWorld &world) const {
    Object stones, crafts;
    for (const Milestone &m : milestones_) stones.year(m.name, m.year);
    for (int p = 0; p < culture::kPractices; ++p) {
        const Craft &c = crafts_[static_cast<size_t>(p)];
        Object o;
        o.year("known", c.known).year("used", c.used).year("tenth", c.tenth).year("half", c.half);
        for (size_t k = 0; k < kAnnalNames.size(); ++k) o.num(kAnnalNames[k], c.annals[k]);
        crafts.raw(culture::practice_short(p), o.done());
    }
    std::vector<std::array<double, 3>> now(survey_.regions.size());
    std::vector<double> on(survey_.landmasses.size(), 0.0);
    for (const Group &g : s.groups) {
        if (!lives(g)) continue;
        const int32_t m = world.landmass(g.cell);
        if (m >= 0) on[static_cast<size_t>(m)] += g.population;
        const int32_t r = survey_.region_index[static_cast<size_t>(world.region_of(g.cell))];
        if (r < 0) continue;
        auto &row = now[static_cast<size_t>(r)];
        row[0] += g.population;
        row[1] += 1.0;
        if (g.way == Way::Farming) row[2] += g.population;
    }
    const auto year = [](double y) { return y < 0.0 ? std::string("null") : text_of(y, 1); };
    std::string map, masses;
    for (size_t i = 0; i < survey_.regions.size(); ++i) {
        const Region &r = survey_.regions[i];
        const Vec3 at_ = world.regions().center(r.id);
        map += (map.empty() ? "[" : ",[") + text_of(std::asin(std::clamp(at_.z, -1.0, 1.0)) * 57.29577951308232, 1) + "," +
               text_of(std::atan2(at_.y, at_.x) * 57.29577951308232, 1) + "," + std::to_string(static_cast<int>(r.reach)) + "," +
               std::to_string(r.counts ? 1 : 0) + "," + year(r.first_year) + "," + text_of(now[i][0], 0) + "," +
               text_of(now[i][1], 0) + "," + text_of(now[i][2], 0) + "]";
    }
    for (size_t i = 0; i < survey_.landmasses.size(); ++i) {
        const Landmass &l = survey_.landmasses[i];
        if (!l.counts() && l.first_year < 0.0) continue;
        masses += (masses.empty() ? "[" : ",[") + std::to_string(static_cast<int>(l.reach)) + "," +
                  (l.gap_km < 0.0 ? "null" : text_of(l.gap_km, 0)) + "," + text_of(l.habitable_km2, 0) + "," +
                  text_of(l.forager_km2, 0) + "," + year(l.first_year) + "," + text_of(on[i], 0) + "]";
    }
    return Object().raw("milestones", stones.done()).raw("practices", crafts.done()).raw("landmasses", "[" + masses + "]")
        .raw("regions", "[" + map + "]").done();
}

}  // namespace societas::research
