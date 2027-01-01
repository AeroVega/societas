// The experimental model of early peoples (sim/dawn.h), as the playtest panel reads it (game/scripts/playtest/
// dawn_view.gd). It only reads. In the game's own worlds it says {on: false}.
#include "sim_core.h"

#include <algorithm>
#include <array>

#include "sim_internal.h"
#include "societas/sim/dawn.h"

using namespace godot;
using namespace societas_bindings;
namespace core = societas;
namespace dawn = societas::dawn;

namespace {

double fields(const core::Group &g) { return g.plots.share > 0.0 ? g.plots.share : g.way == core::Way::Farming ? 1.0 : 0.0; }

// As the research runner tells them (sim/research/early.cpp): 0 on the move, 1 camp, 2 camp lived in all year, 3 village.
int home(const core::Group &g) {
    if (g.survival.home == core::Home::Village) return 3;
    if (g.survival.home == core::Home::Band) return 0;
    return g.life->rules.gradual && g.life->stay >= 0.5 ? 2 : 1;
}

// What they brought in last year: from the wild, the water, their herds and their fields, as shares of it all. A
// community in its first year has none yet, and what its ground offers stands for it.
std::array<double, 4> brought(const core::Group &g) {
    namespace e = core::economy;
    const auto &made = g.econ.last->made;
    std::array<double, 4> out{made[e::kWild], made[e::kFish], made[e::kLivestock], made[e::kGrain]};
    double all = out[0] + out[1] + out[2] + out[3];
    if (all <= 0.0) {
        out = {g.life->year.wild, g.life->year.water, g.life->year.herd, 0.0};
        all = out[0] + out[1] + out[2];
    }
    for (double &v : out) v = all > 0.0 ? v / all : 0.0;
    return out;
}

// 0 gathering, 1 fishing, 2 herding, 3 some fields, 4 farming.
int living(const core::Group &g) {
    const double f = fields(g);
    const std::array<double, 4> food = brought(g);
    return f >= 0.5 ? 4 : f > 0.0 ? 3 : g.way == core::Way::Herding ? 2 : food[1] > food[0] ? 1 : 0;
}

template <class A> PackedFloat64Array floats(const A &a) {
    PackedFloat64Array out;
    for (const auto v : a) out.push_back(static_cast<double>(v));
    return out;
}

}  // namespace

// `near`: the direction looked at; the community nearest to it is told in full. `since`: only events after this many
// years, the newest `most` of them.
Dictionary SimCore::get_dawn_view(const Vector3 &near, double since, int most) const {
    Dictionary out;
    const std::shared_ptr<const core::Snapshot> snap = current_snapshot();
    const core::Society &so = snap->society;
    out["on"] = snap->has_planet && so.dawn.on();
    if (!out["on"]) return out;
    const dawn::State &st = so.dawn;
    const core::HexGrid &grid = *snap->grid;
    const auto at = [&](int32_t cell) { return cell >= 0 && cell < grid.cell_count() ? to_godot(grid.center(cell)) : Vector3(); };
    const auto place = [&](int32_t id) {
        const core::Group *g = so.group(id);
        return g ? String::utf8((g->name.empty() ? g->place : g->name).c_str()) : String();
    };
    out["rules"] = String(dawn::rules_name(st.rules));

    std::array<double, 4> homes{}, home_people{};
    std::array<double, 5> livings{}, living_people{};
    PackedVector3Array dirs, links;
    PackedFloat32Array people;
    PackedInt32Array how, lives, peoples, ids;
    const core::Group *nearest = nullptr;
    double best = -2.0, all = 0.0;
    for (const core::Group &g : so.groups) {
        if (g.population <= 0.0) continue;
        const Vector3 d = at(g.cell);
        const size_t h = static_cast<size_t>(home(g)), l = static_cast<size_t>(living(g));
        ++homes[h];
        home_people[h] += g.population;
        ++livings[l];
        living_people[l] += g.population;
        all += g.population;
        dirs.push_back(d);
        people.push_back(static_cast<float>(g.population));
        how.push_back(static_cast<int>(h));
        lives.push_back(static_cast<int>(l));
        peoples.push_back(g.people);
        ids.push_back(g.id);
        if (const core::Group *from = g.parent >= 0 ? so.group(g.parent) : nullptr) {
            links.push_back(at(from->cell));
            links.push_back(d);
        }
        if (const double c = d.dot(near); c > best) {
            best = c;
            nearest = &g;
        }
    }
    out["people"] = all;
    out["homes"] = floats(homes);
    out["home_people"] = floats(home_people);
    out["livings"] = floats(livings);
    out["living_people"] = floats(living_people);
    out["dirs"] = dirs;
    out["sizes"] = people;
    out["how"] = how;
    out["lives"] = lives;
    out["peoples"] = peoples;
    out["ids"] = ids;
    out["links"] = links;
    out["events"] = floats(st.counts.events);
    out["reasons"] = floats(st.counts.founded);
    out["stayed"] = floats(st.counts.stayed);

    const auto told = [&](const dawn::Event &e) {
        Dictionary d;
        d["years"] = e.years;
        d["what"] = String(dawn::what_name(e.what));
        d["reason"] = e.what == dawn::What::Founded ? String(dawn::reason_name(static_cast<dawn::Reason>(e.reason))) : String();
        d["place"] = place(e.group);
        d["other"] = place(e.other);
        d["group"] = e.group;
        d["other_id"] = e.other;
        d["from"] = at(e.from);
        d["to"] = at(e.to);
        d["people"] = e.people;
        d["food"] = e.food;
        d["sea"] = e.sea;
        if (e.what == dawn::What::Founded) {
            d["reasons"] = floats(e.reasons);
            d["costs"] = floats(e.costs);
            d["here"] = e.here;
            d["there"] = e.there;
        }
        return d;
    };
    Array news;
    for (auto e = st.events.rbegin(); e != st.events.rend() && e->years > since && news.size() < most; ++e)
        if (e->what != dawn::What::ScoutsOut && e->what != dawn::What::ScoutsHome) news.push_back(told(*e));
    out["news"] = news;  // the newest first

    if (nearest) {
        const core::Group &g = *nearest;
        const dawn::Life &l = g.life.read();
        Dictionary n;
        n["id"] = g.id;
        n["place"] = place(g.id);
        n["direction"] = at(g.cell);
        n["people"] = g.population;
        n["how"] = home(g);
        n["living"] = living(g);
        n["built"] = std::min(1.0, g.survival.work / 0.43);
        n["fields"] = fields(g);
        n["food"] = floats(brought(g));
        n["offers"] = floats(std::array<double, 3>{l.year.wild, l.year.water, l.year.herd});  // the people it would feed all year
        n["lean"] = l.lean;
        n["stores"] = g.stores / std::max(g.population, 1.0);
        n["fed"] = l.fed;
        n["hunger"] = g.hunger;
        n["stay"] = l.stay;
        n["tension"] = l.tension;
        n["bent"] = l.bent;
        n["learnt"] = l.learnt;
        n["known"] = static_cast<int>(l.known.size());
        n["scouts_back"] = l.party.out() ? std::max(0.0, l.party.back - so.season_start_years) : -1.0;
        n["moving"] = l.work.lost;
        n["parent"] = place(g.parent);
        n["parted"] = l.parted;
        Array history;
        for (auto e = st.events.rbegin(); e != st.events.rend() && history.size() < 6; ++e)
            if ((e->group == g.id || e->other == g.id) && e->what != dawn::What::ScoutsOut) history.push_back(told(*e));
        n["history"] = history;
        out["nearest"] = n;
    }
    return out;
}
