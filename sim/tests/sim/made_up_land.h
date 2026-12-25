// The made-up land the peoples' tests share (sprint 7, shared since
// sprint 9): a small flat continent, a society on it, and groups and
// peoples placed by hand.
#pragma once
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include "societas/sim/simulation.h"
#include "societas/util/half.h"

namespace societas {

namespace {  // each test file its own copy

const char *kind_tag(RecordKind k) {
    switch (k) {
        case RecordKind::Problem: return "PROBLEM";
        case RecordKind::Mana: return "mana";
        case RecordKind::People: return "PEOPLE";
        case RecordKind::Contact: return "CONTACT";
        case RecordKind::Trade: return "TRADE";
        case RecordKind::Raid: return "RAID";
        case RecordKind::Myth: return "MYTH";
        case RecordKind::River: return "RIVER";
        case RecordKind::Settled: return "settled";
        case RecordKind::War: return "WAR";
        default: return "";
    }
}

// A small made-up continent (level 6: cells about 110 km apart), flat,
// temperate and well watered, with whatever the test adds: a mountain ridge,
// a desert band, a dry corner.
struct Land {
    std::shared_ptr<const HexGrid> grid = HexGrid::get(6);
    std::vector<float> elev;
    std::vector<float> temp, rain;
    Vec3 home = normalize(Vec3{0.3, 0.2, 0.93});
    Vec3 east, north;
    static constexpr double R = 6371.0;

    explicit Land(int level = 6) : grid(HexGrid::get(level)) {
        const int n = grid->cell_count();
        east = normalize(cross(Vec3{0.0, 0.0, 1.0}, home));
        north = cross(home, east);
        elev.assign(n, -3000.0f);
        temp.assign(n, 15.0f);
        rain.assign(n, 600.0f);
        for (int c = 0; c < n; ++c)
            if (angle_between(grid->center(c), home) * R < 1700.0) elev[c] = 200.0f;
    }
    double x(int c) const { return dot(grid->center(c), east) * R; }
    double y(int c) const { return dot(grid->center(c), north) * R; }
    int at(double x_km, double y_km) const {
        const double d = std::sqrt(x_km * x_km + y_km * y_km) / R;
        Vec3 dir = home;
        if (d > 1e-12) dir = normalize(home * std::cos(d) + normalize(east * x_km + north * y_km) * std::sin(d));
        return grid->cell_at(dir);
    }
    bool on_land(int c) const { return elev[c] > 0.0f; }
    // A band across the whole continent, x0 - w/2 < x < x0 + w/2.
    template <class F> void band(double x0, double w, F f) {
        for (int c = 0; c < grid->cell_count(); ++c)
            if (on_land(c) && std::fabs(x(c) - x0) < 0.5 * w && angle_between(grid->center(c), home) * R < 1650.0) f(c);
    }
    void world(SocietyWorld &w, const std::vector<Diversion> &diversions = {}) const {
        std::vector<uint16_t> th(temp.size()), rh(rain.size());
        for (size_t i = 0; i < temp.size(); ++i) {
            th[i] = float_to_half(temp[i]);
            rh[i] = float_to_half(rain[i]);
        }
        w.build(grid, elev, 0.0, R, 7, th, rh, home, diversions, {}, drainage::kLowest);  // drawn cell by cell, its rivers too
    }
};

Species species_at(const Land &l) {
    Species sp;
    sp.emerged_years = 0.0;
    sp.origin = l.home;
    sp.origin_cell = l.grid->cell_at(l.home);
    sp.name = "Folk";
    sp.region_km = 400.0;
    return sp;
}

// A society that already farms, with no groups yet.
Society farming_society(SocietyWorld &world, const Species &sp) {
    Society s;
    begin_society(s, world, sp, 0.0, 1.0, 0.0);
    s.groups.clear();
    s.cultivation = true;
    s.attention = Attention::Never;
    return s;
}

Group &add_group(Society &s, SocietyWorld &world, int cell, double people, double stores_years, int32_t people_id = 0) {
    Group g;
    g.id = s.next_group++;
    g.cell = cell;
    g.people = people_id;
    const LandYield &y = world.land(cell);
    g.way = y.farm() > 1.2 * y.forage && y.farm() >= y.herding() ? Way::Farming
            : y.herding() > 1.2 * y.forage                        ? Way::Herding
                                                                  : Way::Foraging;
    g.population = people;
    g.stores = people * stores_years;
    g.place = world.place_of(cell);
    g.well_seasons = 20;
    g.tamed = living::kFoodAndHerds;  // Living Resources: every food crop and herd, as the land's yields assumed before them
    s.groups.push_back(g);
    return s.groups.back();
}

People &add_people(Society &s, const Vec3 &home, const char *name) {
    People p;
    p.id = s.next_people++;
    p.name = name;
    p.home = home;
    s.peoples.push_back(p);
    return s.peoples.back();
}

void run(Society &s, SocietyWorld &world, Species &sp, double years) {
    const double end = s.season_start_years + years;
    while (s.season_start_years < end) advance_society(s, world, sp, std::min(end, s.season_start_years + 10.0));
}

int count(const Society &s, RecordKind k) {
    return static_cast<int>(std::count_if(s.record.begin(), s.record.end(), [&](const RecordEntry &e) { return e.kind == k; }));
}

const RecordEntry *last_of(const Society &s, RecordKind k) {
    for (auto it = s.record.rbegin(); it != s.record.rend(); ++it)
        if (it->kind == k) return &*it;
    return nullptr;
}

// The dry grass nearest a point beyond the ridge, off the rivers: where people herd.
int herding_cell(const Land &l, SocietyWorld &w, double x, double y) {
    int best = -1;
    double best_d = 1e18;
    for (int c = 0; c < l.grid->cell_count(); ++c) {
        if (!l.on_land(c) || l.x(c) < 520.0 || w.drainage().river(c) || w.drainage().lake[c] || !w.land(c).settle) continue;
        if (w.land(c).herding() <= w.land(c).farm()) continue;
        const double d = std::hypot(l.x(c) - x, l.y(c) - y);
        if (d < best_d) {
            best_d = d;
            best = c;
        }
    }
    return best;
}

}  // namespace

}  // namespace societas
