#include "audit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "societas/climate/climate.h"
#include "societas/sim/living.h"

namespace societas::research {

namespace {

struct Row {
    std::string text;
    Row &put(const std::string &v) {
        text += (text.empty() ? "" : ",") + v;
        return *this;
    }
    Row &put(double v, int digits = 2) {
        char out[40];
        std::snprintf(out, sizeof(out), "%.*f", digits, std::isfinite(v) ? v : -1.0);
        return put(std::string(out));
    }
    Row &put(int v) { return put(std::to_string(v)); }
};

const char *const kLandNames = "cell,lat,lon,landmass,biome,temp,rain,flow,river,lake,coast,area,wild,water,herd,fields,floodplain,wild_crop,wild_herd,herd_fit";

// The land itself: what the whole cell gives in a year, and whether a crop or a herd lives wild there.
void land(Row &r, const Society &s, SocietyWorld &world, int cell) {
    const LandYield &y = world.land(cell);
    const Vec3 p = world.grid().center(cell);
    const living::Bits wild = living::wild_at(s, cell);
    double fit = 0.0;
    int herd = 0;
    const auto &w = s.wildlife;
    for (int k = living::kFirstAnimal; k <= living::kColdHerd; ++k) {
        fit = std::max(fit, living::best_factor(world, living::bit(k), cell, 2, nullptr));
        const int sp = wildlife::species_of_kind(k);
        if (w.born && w.table && sp >= 0) {
            const int i = w.table->entry(w.table->parent[static_cast<size_t>(cell)], sp);
            herd |= i >= 0 && w.n[static_cast<size_t>(i)] >= 12.0f;
        }
    }
    r.put(cell).put(std::asin(std::clamp(p.z, -1.0, 1.0)) * 57.29577951308232).put(std::atan2(p.y, p.x) * 57.29577951308232)
        .put(world.landmass(cell)).put(std::string(biome_name(y.biome))).put(y.temp_c, 1).put(y.rain_mm, 0).put(y.flow_km3).put(y.river).put(y.lake_shore)
        .put(y.coast).put(y.area_km2, 0).put(y.forage - y.forage_water, 1).put(y.forage_water, 1).put(y.herd, 0).put(y.fields, 0).put(y.floodplain, 0)
        .put((wild & living::kFood) != 0).put(herd).put(fit);
}

}  // namespace

std::string audit_header() {
    return std::string("year,id,parent,people,population,home,way,share,stay,bent,tension,lean,learnt,skill,hungry,fed,stores,hunger,"
                       "reach_wild,reach_water,reach_herd,lost,camps,game,fishery,pasture,made_grain,made_herd,made_fish,made_wild,used,spoiled,tamed_crop,tamed_herd,bond,") +
           kLandNames + "\n";
}

std::string audit(const Society &s, SocietyWorld &world, double year) {
    using namespace economy;
    std::string out;
    for (const Group &g : s.groups) {
        if (g.population <= 0.0 || g.merged) continue;
        const dawn::Life &l = g.life.read();
        double camps = 0.0, used = 0.0, spoiled = 0.0, bond = 0.0;
        for (const float c : l.work.camps) camps += c;
        const GoodsLedger &b = g.econ.last.read();
        for (int k = 0; k < kKinds; ++k)
            if (is_food(k)) {
                used += b.used[static_cast<size_t>(k)];
                spoiled += b.spoiled[static_cast<size_t>(k)];
            }
        if (const wildlife::Folk *f = s.wildlife.of(g.id))
            for (const wildlife::Keep &k : f->keeps)
                if (wildlife::species(k.species).living_kind >= 0) bond = std::max(bond, static_cast<double>(k.bond));
        Row r;
        r.put(year, 0).put(static_cast<int>(g.id)).put(static_cast<int>(g.parent)).put(static_cast<int>(g.people)).put(g.population, 1)
            .put(static_cast<int>(g.survival.home)).put(static_cast<int>(g.way)).put(g.plots.share > 0.0 ? g.plots.share : g.way == Way::Farming ? 1.0 : 0.0)
            .put(l.stay).put(l.bent).put(l.tension).put(l.lean).put(l.learnt).put(l.skill).put(static_cast<int>(l.hungry)).put(l.fed).put(g.stores / g.population)
            .put(g.hunger).put(l.year.wild, 1).put(l.year.water, 1).put(l.year.herd, 1).put(static_cast<double>(l.work.lost)).put(camps, 1)
            .put(g.animals.game).put(g.animals.fishery).put(g.animals.pasture).put(b.made[kGrain], 1).put(b.made[kLivestock], 1).put(b.made[kFish], 1)
            .put(b.made[kWild], 1).put(used, 1).put(spoiled, 1).put((g.tamed & living::kFood) != 0).put((g.tamed & living::kAnimals) != 0).put(bond);
        land(r, s, world, g.cell);
        out += r.text + "\n";
    }
    return out;
}

std::string audit_looks(const Society &s, SocietyWorld &world) {
    std::string out = "year,group,cell,outcome,here,people,leaving,places,poor,shores,poor_shores";
    for (const char *at : {"best", "sea"})
        for (const char *name : {"cell", "sea", "days", "sure", "score", "there", "pressure", "autonomy", "opportunity", "resilience", "exploration", "journey", "doubt", "attachment"})
            out += std::string(",") + at + "_" + name;
    out += "\n";
    for (const dawn::Look &l : s.dawn.looks) {
        Row r;
        r.put(l.years, 2).put(static_cast<int>(l.group)).put(static_cast<int>(l.cell))
            .put(std::string(l.outcome < 0 ? "went" : dawn::stay_name(static_cast<dawn::Stay>(l.outcome)))).put(l.here).put(l.people, 0).put(l.leaving, 0)
            .put(static_cast<int>(l.places)).put(static_cast<int>(l.poor)).put(static_cast<int>(l.shores)).put(static_cast<int>(l.poor_shores));
        for (const dawn::Option *o : {&l.best, &l.over_water}) {
            r.put(static_cast<int>(o->place.cell)).put(o->place.sea).put(static_cast<double>(o->place.days), 1).put(static_cast<double>(o->place.sure))
                .put(static_cast<double>(std::max(o->score, -9.0f)), 3).put(static_cast<double>(o->there));
            for (const float v : o->reasons) r.put(static_cast<double>(v), 3);
            for (const float v : o->costs) r.put(static_cast<double>(v), 3);
        }
        out += r.text + "\n";
    }
    (void)world;
    return out;
}

std::string audit_seasons(const Society &s, double until) {
    std::string out = "season,id,cell,home,way,people,fields,grain,herd,fish,wild,used,stores,hunger,rain,river\n";
    for (const dawn::Season &v : s.dawn.seasons) {
        if (v.season >= until * 4.0) break;
        Row r;
        r.put(static_cast<int>(v.season)).put(static_cast<int>(v.group)).put(static_cast<int>(v.cell)).put(static_cast<int>(v.home)).put(static_cast<int>(v.way));
        for (const float x : {v.people, v.fields, v.grain, v.herd, v.fish, v.wild, v.used, v.stores, v.hunger, v.rain, v.river}) r.put(static_cast<double>(x));
        out += r.text + "\n";
    }
    return out;
}

std::string audit_land(const Society &s, SocietyWorld &world, double km) {
    std::string out = std::string("lived_in,km_home,strait,strait_cells,") + kLandNames + "\n";
    // Of each landmass, how many cells people could live on; and from each shore, the nearest other one in sight of a chart.
    std::vector<int> size;
    for (int c = 0; c < world.grid().cell_count(); ++c)
        if (const int32_t m = world.landmass(c); m >= 0 && world.land(c).settle) {
            if (static_cast<size_t>(m) >= size.size()) size.resize(static_cast<size_t>(m) + 1, 0);
            ++size[static_cast<size_t>(m)];
        }
    std::vector<uint8_t> lived(static_cast<size_t>(world.grid().cell_count()), 0);
    for (const Group &g : s.groups)
        if (g.population > 0.0) lived[static_cast<size_t>(g.cell)] = 1;
    for (int c = 0; c < world.grid().cell_count(); ++c) {
        const double far = world.distance_km(world.home(), world.grid().center(c));
        if (far > km || !world.land(c).settle) continue;
        Row r;
        double strait = -1.0;
        int over = 0;
        if (world.land(c).coast)
            for (const int32_t o : world.rings(c, 8)) {
                const int32_t m = world.landmass(o);
                if (m < 0 || m == world.landmass(c) || !world.land(o).settle) continue;
                const double d = world.distance_km(c, o);
                if (strait < 0.0 || d < strait) {
                    strait = d;
                    over = size[static_cast<size_t>(m)];
                }
            }
        r.put(static_cast<int>(lived[static_cast<size_t>(c)])).put(far, 0).put(strait, 0).put(over);
        land(r, s, world, c);
        out += r.text + "\n";
    }
    return out;
}

}  // namespace societas::research
