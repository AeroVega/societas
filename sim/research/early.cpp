#include "early.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace societas::research {

namespace {

std::string num(double v, int digits = 0) {
    char text[40];
    std::snprintf(text, sizeof(text), "%.*f", digits, std::isfinite(v) ? v : -1.0);
    return text;
}

struct Object {
    std::string text = "{";
    Object &raw(const std::string &name, const std::string &value) {
        text += (text.size() > 1 ? ",\"" : "\"") + name + "\":" + value;
        return *this;
    }
    Object &add(const std::string &name, double v, int digits = 0) { return raw(name, num(v, digits)); }
    std::string done() const { return text + "}"; }
};

bool lives(const Group &g) { return g.population > 0.0 && !g.merged; }

double fields(const Group &g) { return g.plots.share > 0.0 ? g.plots.share : g.way == Way::Farming ? 1.0 : 0.0; }

int mode(const Group &g) {
    if (g.survival.home == Home::Village) return 3;
    if (g.survival.home == Home::Band) return 0;
    return g.life->rules.gradual && g.life->stay >= 0.5 ? 2 : 1;
}

double at(const std::vector<double> &v, double q) {
    return v.empty() ? 0.0 : v[std::min(v.size() - 1, static_cast<size_t>(q * static_cast<double>(v.size())))];
}

constexpr size_t kMostPlaces = 2000;  // past this, places are told by region

std::string latlon(const Vec3 &p) {
    return num(std::asin(std::clamp(p.z, -1.0, 1.0)) * 57.29577951308232, 2) + "," + num(std::atan2(p.y, p.x) * 57.29577951308232, 2);
}

}  // namespace

std::string early(const Society &s, const SocietyWorld &world) {
    static const char *const modes[] = {"bands", "camps", "settled_camps", "villages"};
    static const char *const livings[] = {"gathering", "fishing", "herding", "mixed", "farming"};
    std::vector<double> sizes, fed;
    std::array<double, 4> places_by{}, people_by{};
    std::array<double, 5> living_places{}, living_people{};
    double total = 0.0, hungry = 0.0, stores = 0.0, permanent_unfarmed = 0.0;
    for (const Group &g : s.groups) {
        if (!lives(g)) continue;
        const size_t m = static_cast<size_t>(mode(g));
        ++places_by[m];
        people_by[m] += g.population;
        total += g.population;
        stores += g.stores;
        sizes.push_back(g.population);
        if (g.hunger > society::kCrisisHunger) hungry += g.population;
        const double f = fields(g);
        const LandYield &y = const_cast<SocietyWorld &>(world).land(g.cell);
        const double water = g.life->on ? g.life->year.water : y.forage_water;
        const double wild = g.life->on ? g.life->year.wild : y.forage - y.forage_water;
        const size_t living = f >= 0.5 ? 4 : f > 0.0 ? 3 : g.way == Way::Herding ? 2 : water > wild ? 1 : 0;
        ++living_places[living];
        living_people[living] += g.population;
        if (m == 3 && f < 0.5) permanent_unfarmed += g.population;
    }
    std::sort(sizes.begin(), sizes.end());
    Object o, homes, ways, size, food, work;
    for (size_t i = 0; i < 4; ++i) homes.raw(modes[i], Object().add("communities", places_by[i]).add("people", people_by[i]).done());
    for (size_t i = 0; i < 5; ++i) ways.raw(livings[i], Object().add("communities", living_places[i]).add("people", living_people[i]).done());
    size.add("p10", at(sizes, 0.1)).add("median", at(sizes, 0.5)).add("p90", at(sizes, 0.9)).add("most", sizes.empty() ? 0.0 : sizes.back());
    o.add("communities", static_cast<double>(sizes.size())).raw("size", size.done()).raw("homes", homes.done()).raw("living", ways.done());
    o.add("hungry", total > 0.0 ? hungry / total : 0.0, 4).add("stores", total > 0.0 ? stores / total : 0.0, 3);
    o.add("villages_unfarmed", permanent_unfarmed);
    const auto &r = world.receipts;  // the four seasons to the last harvest
    food.add("grain", r.grain, 1).add("wild", r.wild, 1).add("fish", r.fish, 1).add("herd", r.herd, 1);
    o.raw("food", food.done());
    o.raw("work", work.add("fields", r.fields / 4.0, 1).add("other", r.other / 4.0, 1).done());
    if (s.dawn.on()) {
        using namespace dawn;
        const Counts &c = s.dawn.counts;
        Object model, what, who, first, weight, stayed, lived, hands, accounts;
        for (int i = 0; i < kWhats; ++i) {
            what.add(what_name(static_cast<What>(i)), c.events[static_cast<size_t>(i)]);
            who.add(what_name(static_cast<What>(i)), c.people[static_cast<size_t>(i)]);
        }
        for (int i = 0; i < kReasons; ++i) {
            first.add(reason_name(static_cast<Reason>(i)), c.founded[static_cast<size_t>(i)]);
            weight.add(reason_name(static_cast<Reason>(i)), c.weight[static_cast<size_t>(i)], 2);
        }
        for (int i = 0; i < kStays; ++i) stayed.add(stay_name(static_cast<Stay>(i)), c.stayed[static_cast<size_t>(i)]);
        for (size_t i = 0; i < 4; ++i) lived.add(modes[i], c.lived[i]);
        hands.add("gathering", c.hands[0]).add("fields", c.hands[1]).add("moving", c.hands[2]).add("scouting", c.hands[3]);
        accounts.add("born", c.born, 1).add("hunger_deaths", c.died, 1).add("deaths", c.dead, 1).add("fare", c.fare, 2).add("left", c.left, 2).add("helped", c.helped, 2)
            .add("built", c.built, 2).add("cleared", c.cleared, 2).add("over_water", c.by_sea);
        double drawn = 0.0, tension = 0.0, bent = 0.0, stay = 0.0;
        for (const int32_t cell : s.dawn.used) drawn += s.dawn.drawn[static_cast<size_t>(cell)];
        for (const Group &g : s.groups)
            if (lives(g)) {
                fed.push_back(g.life->fed);
                tension += g.life->tension * g.population;
                bent += g.life->bent * g.population;
                stay += g.life->stay * g.population;
            }
        std::sort(fed.begin(), fed.end());
        model.raw("events", what.done()).raw("people", who.done()).raw("strongest", first.done()).raw("reasons", weight.done())
            .raw("stayed", stayed.done()).raw("person_years", lived.done()).raw("hands", hands.done()).raw("accounts", accounts.done());
        model.raw("fed", Object().add("p10", at(fed, 0.1), 2).add("median", at(fed, 0.5), 2).add("p90", at(fed, 0.9), 2).done());
        model.add("drawn", s.dawn.used.empty() ? 0.0 : drawn / static_cast<double>(s.dawn.used.size()), 3).add("cells_used", static_cast<double>(s.dawn.used.size()));
        const double n = std::max(total, 1.0);
        model.add("tension", tension / n, 3).add("bent", bent / n, 3).add("stay", stay / n, 3);
        o.raw("model", model.done());
    }
    return "\"early\":" + o.done();
}

std::string places(const Society &s, const SocietyWorld &world) {
    std::string out;
    size_t n = 0;
    for (const Group &g : s.groups) n += lives(g);
    const auto row = [&](const std::string &where, double people, int how, double share, int32_t id, int32_t of) {
        out += (out.empty() ? "" : ";") + where + "," + num(people) + "," + std::to_string(how) + "," + num(share, 2) + "," + std::to_string(id) + "," +
               std::to_string(of);
    };
    if (n <= kMostPlaces) {
        for (const Group &g : s.groups)
            if (lives(g)) row(latlon(world.grid().center(g.cell)), g.population, mode(g), fields(g), g.id, g.people);
        return "\"" + out + "\"";
    }
    struct Region {
        double people = 0.0, fields = 0.0, most = 0.0;
        int how = 0, communities = 0;
        int32_t of = -1;
    };
    std::vector<Region> regions(static_cast<size_t>(world.regions().cell_count()));
    for (const Group &g : s.groups) {
        if (!lives(g)) continue;
        Region &r = regions[static_cast<size_t>(world.region_of(g.cell))];
        r.people += g.population;
        r.fields += fields(g) * g.population;
        ++r.communities;
        if (g.population > r.most) {
            r.most = g.population;
            r.how = mode(g);
            r.of = g.people;
        }
    }
    for (size_t i = 0; i < regions.size(); ++i)
        if (const Region &r = regions[i]; r.communities) row(latlon(world.regions().center(static_cast<int>(i))), r.people, r.how, r.fields / r.people, -r.communities, r.of);
    return "\"" + out + "\"";
}

std::string events(const Society &s, const SocietyWorld &world) {
    using namespace dawn;
    std::string out;
    const auto at_cell = [&](int32_t c) { return c >= 0 ? latlon(world.grid().center(c)) : std::string(","); };
    for (const Event &e : s.dawn.events) {
        if (e.what == What::ScoutsOut || e.what == What::ScoutsHome) continue;  // the counts have them
        out += (out.empty() ? "" : ";") + num(e.years, 2) + "," + what_name(e.what) + "," + std::to_string(e.group) + "," + std::to_string(e.other) + "," +
               at_cell(e.from) + "," + at_cell(e.to) + "," + num(e.people, 1) + "," + num(e.food, 2) + "," + (e.sea ? "1" : "0");
        if (e.what == What::Founded) {
            out += "," + std::string(reason_name(static_cast<Reason>(e.reason)));
            for (const float v : e.reasons) out += "," + num(v, 3);
            for (const float v : e.costs) out += "," + num(v, 3);
            out += "," + num(e.here, 2) + "," + num(e.there, 2);
        }
    }
    return Object().add("unkept", s.dawn.unkept).raw("events", "\"" + out + "\"").done();
}

}  // namespace societas::research
