// The planet's animals as populations (sim/wildlife.h): what each district could carry, how the
// numbers change in a year, and how a world came to have the animals it has.
#include "societas/sim/wildlife.h"
#include "societas/sim/storm_lore.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>

#include "societas/climate/climate.h"
#include "societas/sim/ages.h"
#include "societas/sim/society.h"
#include "societas/util/parallel.h"
#include "society_internal.h"

namespace societas::wildlife {

using detail::key_of;
using detail::unit;

namespace {

// Places in the table that a rule names (checked by the tests).
constexpr int kCliffwing = 22, kArcback = 34, kShorecrab = 35;

double smooth(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}

bool eats_plants(const Species &s) { return s.diet == Diet::Graze || s.diet == Diet::Browse || s.diet == Diet::Mixed; }

// What a hunter eats: the sizes, the share of its prey's weight it can be, and its appetite (its own weight, a year).
struct Table_ {
    uint8_t prey = 0;
    double share = 0.0;     // kg of it that a kg of prey keeps
    double appetite = 0.0;
    double needs = 1.0;     // how much of its living is that prey (the rest: fish, carrion, berries)
};
Table_ hunts(int s) {
    const Species &sp = species(s);
    switch (sp.diet) {
        case Diet::Meat:
            if (sp.size == kSmall) return {static_cast<uint8_t>(kSmall | kFowl), 0.03, 22.0, 1.0};
            if (sp.medium == Medium::Fresh) return {static_cast<uint8_t>(kMedium | kLarge | kGameFish), 0.02, 3.0, 0.4};
            return {static_cast<uint8_t>(sp.size == kLarge ? kMedium | kLarge | kFowl : kSmall | kMedium | kLarge), 0.010, 13.0, 1.0};
        case Diet::Carrion: return {static_cast<uint8_t>(kMedium | kLarge | kHuge), 0.0022, 0.0, 1.0};
        default: break;
    }
    if (s == kArcback) return {static_cast<uint8_t>(kFry | kGameFish), 0.012, 16.0, 1.0};
    if (s == kCliffwing) return {static_cast<uint8_t>(kFry), 0.004, 60.0, 0.7};
    return {};
}

struct Rules {
    std::array<Table_, kSpecies> hunt{};
    std::array<std::array<float, kSpecies>, kSpecies> crowd{};  // how much one of `j`'s fullness costs `i`
    std::array<double, kSpecies> weight{};                      // food one eats, by body mass
    Rules() {
        for (int i = 0; i < kSpecies; ++i) {
            const Species &a = species(i);
            hunt[i] = hunts(i);
            weight[i] = std::pow(a.kg, 0.75);
            for (int j = 0; j < kSpecies; ++j) {
                const Species &b = species(j);
                double v = 0.0;
                if (i == j) v = 1.0;
                else if ((a.medium == Medium::Sea) != (b.medium == Medium::Sea)) v = 0.0;
                else if (eats_plants(a) && eats_plants(b)) {
                    const bool same = a.diet == b.diet || a.diet == Diet::Mixed || b.diet == Diet::Mixed;
                    v = !same ? 0.05 : a.size == b.size ? 0.34 : a.size > b.size && b.size <= kMedium ? 0.05 : 0.10;
                    if (a.medium != b.medium) v *= 0.3;
                } else if (a.diet == Diet::Meat && b.diet == Diet::Meat && a.medium == b.medium) {
                    v = a.size == b.size ? 0.35 : b.size > a.size ? 0.2 : 0.08;
                } else if ((a.size & (kGameFish | kFry)) && (b.size & (kGameFish | kFry))) {
                    v = 0.25;
                }
                crowd[i][j] = static_cast<float>(v);
            }
        }
    }
};
const Rules &rules() {
    static const Rules r;
    return r;
}

// The km2 of a cell that a species lives on.
double room(int s, const Ground &g, double km2) {
    const Species &sp = species(s);
    if (sp.medium == Medium::Fresh) return km2 * ((g.kind & Ground::kLake) ? 0.6 : (g.kind & Ground::kRiver) ? 0.02 : 0.008);
    if (s == kShorecrab) return km2 * 0.004;
    return km2;
}

double plant_growth(double temp_c, double rain_mm) {
    return std::min(1.0 / (1.0 + std::exp(1.315 - 0.119 * temp_c)), 1.0 - std::exp(-0.000664 * std::max(0.0, rain_mm)));
}

// Animals per km2 a cell can carry of one species, alone there in a normal year.
double carries(int s, const Ground &g) {
    const double fit = suits(s, g);
    if (fit < 0.02) return 0.0;
    const Species &sp = species(s);
    double d = sp.density * fit;
    if (sp.medium == Medium::Land && eats_plants(sp)) d *= 0.3 + 0.7 * std::min(1.0, plant_growth(g.temp_c, g.rain_mm) / 0.42);
    return d;
}

// What land and water like this usually hold of what people hunt and fish, kg a km2.
// (Set so that the districts of many worlds stand about it: tests/sim/wildlife_test.cpp.)
double usual_game(double plants) { return 12.0 + 2100.0 * plants * std::exp(-plants / 0.3) * smooth(plants / 0.2); }
double usual_fish(double temp_c) { return 1050.0 * (0.35 + 0.65 * smooth((temp_c + 12.0) / 20.0)); }

Ground ground_of(SocietyWorld &world, int c) {
    Ground g;
    g.temp_c = static_cast<float>(world.normal_temp(c));
    g.rain_mm = static_cast<float>(world.normal_rain(c));
    const double h = world.height_m(c);
    const HexGrid &grid = world.grid();
    bool land_near = false, sea_near = false;
    for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) (world.height_m(grid.neighbor(e)) > 0.0 ? land_near : sea_near) = true;
    if (h <= 0.0) {
        g.kind = h > -260.0 ? Ground::kShelf : Ground::kDeep;
        if (land_near) g.kind = static_cast<uint8_t>(Ground::kShelf | Ground::kCoast);
        if (g.temp_c < -9.0f) g.kind |= Ground::kIce;
        return g;
    }
    const int biome = land_biome(g.temp_c, g.rain_mm);
    if (biome == kBiomeIceSheet) {
        g.kind = Ground::kBarren;
        return g;
    }
    g.kind = Ground::kLand;
    if (sea_near) g.kind |= Ground::kCoast;
    const Drainage &d = world.drainage();
    if (d.built()) {
        if (d.lake[c]) g.kind |= Ground::kLake;
        else if (d.river(c)) g.kind |= Ground::kRiver;
    }
    // Shares of each country in a biome: grass, wood, forest, desert, tundra.
    static const double kCover[kBiomeCount][5] = {
        {0, 0, 0, 0, 0},          {0, 0, 0, 0, 0},          {0, 0, 0, 0, 0},           {0.2, 0.05, 0, 0, 0.75},   {0.02, 0.18, 0.8, 0, 0},
        {0.2, 0.02, 0, 0.78, 0},  {0.24, 0.06, 0, 0.7, 0},  {0.9, 0.1, 0, 0, 0},       {0.1, 0.22, 0.68, 0, 0},   {0.02, 0.1, 0.88, 0, 0},
        {0.05, 0.02, 0, 0.93, 0}, {0.3, 0.6, 0, 0.1, 0},    {0.58, 0.4, 0.02, 0, 0},   {0.1, 0.3, 0.6, 0, 0},     {0, 0.06, 0.94, 0, 0}};
    std::array<double, 5> cover{};
    for (int i = 0; i < 5; ++i) cover[i] = kCover[biome][i];
    if (const SourceEdit *edit = world.source(c)) {
        // Forest the player planted or felled; and more game or less.
        const double more = std::clamp(static_cast<double>(edit->forest), -1.0, 1.0);
        if (more > 0.0) {
            for (double &v : cover) v *= 1.0 - more;
            cover[2] += more;
        } else if (more < 0.0) {
            const double felled = cover[2] * -more;
            cover[2] -= felled;
            cover[0] += 0.5 * felled;
            cover[1] += 0.5 * felled;
        }
        g.bounty = static_cast<int8_t>(std::lround(std::clamp(static_cast<double>(edit->game), -1.0, 1.25) * 100.0));
    }
    const auto byte = [](double v) { return static_cast<uint8_t>(std::lround(255.0 * std::clamp(v, 0.0, 1.0))); };
    g.grass = byte(cover[0]);
    g.wood = byte(cover[1]);
    g.forest = byte(cover[2]);
    g.desert = byte(cover[3]);
    g.tundra = byte(cover[4]);
    g.hills = byte(std::max(smooth((world.slope_m_per_km(c) - 9.0) / 34.0), smooth((h - 1300.0) / 1500.0)));
    g.wonder = static_cast<int8_t>(world.wonder_kind(c));
    g.hold = byte(world.wonder_hold(c));
    return g;
}

double bounty(const Ground &g, const Species &sp) { return g.bounty != 0 && sp.hunted > 0.0f && sp.medium == Medium::Land ? std::max(0.0, 1.0 + 0.01 * g.bounty) : 1.0; }

std::shared_ptr<const Table> build_table(SocietyWorld &world, const State &st) {
    auto t = std::make_shared<Table>();
    t->generation = world.generation();
    t->wonders = world.wonder_serial();
    t->cells = HexGrid::get(world.grid().level());
    t->grid = HexGrid::get(std::min(kGridLevel, world.grid().level()));
    const HexGrid &fine = *t->cells, &dg = *t->grid;
    const int n = fine.cell_count(), m = dg.cell_count();
    const Table *old = st.table.get();
    const double r2 = world.radius_km() * world.radius_km();
    t->district_km = std::sqrt(4.0 * kPi / m) * world.radius_km();
    if (old && static_cast<int>(old->parent.size()) == n && old->district.size() == static_cast<size_t>(m)) {
        t->parent = old->parent;
    } else {
        t->parent.resize(static_cast<size_t>(n));
        parallel_for(n, 64, [&](int b, int e) {
            for (int c = b; c < e; ++c) t->parent[c] = dg.cell_at(fine.center(c));
        });
    }
    t->ground.resize(static_cast<size_t>(n));
    parallel_for(n, 64, [&](int b, int e) {
        for (int c = b; c < e; ++c) t->ground[c] = ground_of(world, c);
    });
    std::vector<int32_t> begin(static_cast<size_t>(m) + 1, 0), child(static_cast<size_t>(n));
    for (int c = 0; c < n; ++c) ++begin[t->parent[c] + 1];
    for (int d = 0; d < m; ++d) begin[d + 1] += begin[d];
    {
        std::vector<int32_t> at(begin.begin(), begin.end() - 1);
        for (int c = 0; c < n; ++c) child[at[t->parent[c]]++] = c;
    }
    t->district.resize(static_cast<size_t>(m));
    std::vector<std::array<float, kSpecies>> caps(static_cast<size_t>(m));
    const auto pool_grid = HexGrid::get(std::max(0, dg.level() - 3));
    t->pools = pool_grid->cell_count();
    parallel_for(m, 64, [&](int b, int e) {
        for (int d = b; d < e; ++d) {
            Table::District &q = t->district[d];
            std::array<double, kSpecies> cap{};
            double temp = 0.0, rain = 0.0, whole = 0.0, land_t = 0.0, land_r = 0.0;
            for (int i = begin[d]; i < begin[d + 1]; ++i) {
                const int c = child[i];
                const Ground &g = t->ground[c];
                const double km2 = fine.area(c) * r2;
                whole += km2;
                temp += km2 * g.temp_c;
                rain += km2 * g.rain_mm;
                const bool land = (g.kind & Ground::kLand) != 0;
                if (land) {
                    q.land_km2 += static_cast<float>(km2);
                    land_t += km2 * g.temp_c;
                    land_r += km2 * g.rain_mm;
                    if (g.kind & (Ground::kRiver | Ground::kLake)) q.fresh_km2 += static_cast<float>(room(20, g, km2));
                } else if (g.kind & (Ground::kShelf | Ground::kDeep)) {
                    q.sea_km2 += static_cast<float>((g.kind & Ground::kShelf) ? km2 : 0.0);
                }
                for (int s = 0; s < kSpecies; ++s) {
                    if ((species(s).medium == Medium::Sea) == land) continue;
                    const double v = carries(s, g);
                    if (v > 0.0) cap[s] += v * room(s, g, km2) * bounty(g, species(s));
                }
            }
            if (whole <= 0.0) whole = 1.0;
            q.temp_c = static_cast<float>(q.land_km2 > 0.0f ? land_t / q.land_km2 : temp / whole);
            q.rain_mm = static_cast<float>(q.land_km2 > 0.0f ? land_r / q.land_km2 : rain / whole);
            q.plants = static_cast<float>(plant_growth(q.temp_c, q.rain_mm));
            q.game_ref = static_cast<float>(usual_game(q.plants));
            q.fish_ref = static_cast<float>(usual_fish(q.temp_c));
            // How far midsummer stands above the year, on the homeland's calendar.
            const double lat = dg.latitude(d);
            q.swing_c = static_cast<float>(15.0 * std::sin(lat) * (world.home().z < 0.0 ? -1.0 : 1.0));
            q.weather = weather_point(dg.center(d));
            q.storm = storms::spot(dg.center(d));
            q.pool = pool_grid->cell_at(dg.center(d));
            for (int s = 0; s < kSpecies; ++s) caps[d][s] = cap[s] >= 1.0 ? static_cast<float>(cap[s]) : 0.0f;
        }
    }, 256);
    // The entries: what could live there, and what does though it no longer suits it.
    std::vector<uint64_t> held(static_cast<size_t>(m), 0);
    if (old && st.n.size() == old->who.size())
        for (size_t e = 0; e < old->who.size(); ++e)
            if (st.n[e] > 0.0f) held[old->home[e]] |= 1ull << old->who[e];
    for (size_t e = 0; e < st.raw.n.size(); ++e)
        if (st.raw.district[e] < m && st.raw.n[e] > 0.0f) held[st.raw.district[e]] |= 1ull << st.raw.who[e];
    t->first.assign(static_cast<size_t>(m) + 1, 0);
    for (int d = 0; d < m; ++d) {
        for (int s = 0; s < kSpecies; ++s)
            if (caps[d][s] > 0.0f || ((held[d] >> s) & 1ull)) {
                t->who.push_back(static_cast<uint8_t>(s));
                t->cap.push_back(caps[d][s]);
                t->home.push_back(d);
            }
        t->first[d + 1] = static_cast<int32_t>(t->who.size());
    }
    t->next.assign(6 * t->who.size(), -1);
    parallel_for(static_cast<int>(t->who.size()), 64, [&](int b, int e) {
        for (int i = b; i < e; ++i) {
            const int d = t->home[i];
            int k = 0;
            for (int j = dg.neighbor_begin(d); j < dg.neighbor_end(d); ++j, ++k) t->next[6 * static_cast<size_t>(i) + k] = t->entry(dg.neighbor(j), t->who[i]);
        }
    });
    // Midsummer, midwinter and the two between: how far the year's warmth stands off its mean.
    constexpr double kSwing[4] = {0.25, 1.0, -0.1, -1.0};
    for (int s = 0; s < kSpecies; ++s) {
        const Species &sp = species(s);
        if (!sp.migrant) continue;
        for (size_t e = 0; e < t->who.size(); ++e) {
            if (t->who[e] != s) continue;
            const Table::District &q = t->district[t->home[e]];
            Table::Mover m{static_cast<int32_t>(e), static_cast<uint8_t>(s), {}};
            for (int sy = 0; sy < 4; ++sy) {
                // They follow the warmth they like best: poleward and up in summer, back in winter; in
                // the hot lands, where the year is wet and dry instead, toward the rain and away.
                const double warm = q.temp_c + kSwing[sy] * q.swing_c, best = 0.5 * (sp.t1 + sp.t2), wide = 0.6 * (sp.t2 - sp.t1);
                const double like = sp.t1 > 10.0 ? std::exp(0.0016 * (kSwing[sy] * (q.swing_c < 0.0f ? -1.0 : 1.0)) * (q.rain_mm - 0.5 * (sp.p1 + sp.p2)))
                                                 : std::exp(-0.5 * (warm - best) * (warm - best) / (wide * wide));
                m.likes[sy] = static_cast<float>(std::clamp(like, 0.04, 6.0));
            }
            t->movers.push_back(m);
        }
    }
    return t;
}

// The largest share a year may take of a population by any one cause, over `years`.
double survives(double rate, double years) { return std::exp(-std::max(0.0, rate) * years); }

}  // namespace

int Table::entry(int d, int s) const {
    if (d < 0 || static_cast<size_t>(d) + 1 >= first.size()) return -1;
    for (int i = first[d]; i < first[d + 1]; ++i)
        if (who[i] == s) return i;
    return -1;
}

const Keep *Folk::keep(int s) const {
    for (const Keep &k : keeps)
        if (k.species == s) return &k;
    return nullptr;
}

double State::total(int s) const {
    double sum = 0.0;
    if (!table || n.size() != table->who.size()) return 0.0;
    for (size_t e = 0; e < n.size(); ++e)
        if (table->who[e] == s) sum += n[e];
    return sum;
}

void sync(State &st, SocietyWorld &world) {
    if (!world.ready() || (!st.born && st.raw.n.empty())) return;
    if (st.table && st.table->generation == world.generation() && st.table->wonders == world.wonder_serial() && st.raw.n.empty()) return;
    const std::shared_ptr<const Table> was = st.table;
    std::shared_ptr<const Table> now = build_table(world, st);
    std::vector<float> n(now->who.size(), 0.0f);
    if (was && st.n.size() == was->who.size())
        for (size_t e = 0; e < st.n.size(); ++e)
            if (st.n[e] > 0.0f)
                if (const int i = now->entry(was->home[e], was->who[e]); i >= 0) n[i] = st.n[e];
    for (size_t e = 0; e < st.raw.n.size(); ++e)
        if (const int i = now->entry(st.raw.district[e], st.raw.who[e]); i >= 0) n[i] = st.raw.n[e];
    st.raw = {};
    st.n = std::move(n);
    st.table = std::move(now);
    if (st.cover.size() != st.table->district.size()) st.cover.assign(st.table->district.size(), 1.0f);
    const int season_was = std::max(0, st.shift_season);
    st.shift_season = -1;
    st.shift.clear();  // (its entries were the old table's)
    season(st, world, season_was);
    ++st.serial;
}

void step(State &st, SocietyWorld &world, int32_t year_index, double years, const std::vector<Pressure> &pressure) {
    sync(st, world);
    if (!st.born || !st.table) return;
    const Table &t = *st.table;
    const Rules &r = rules();
    const int m = static_cast<int>(t.district.size());
    years = std::clamp(years, 0.05, kMaxStepYears);
    const bool weather = year_index != std::numeric_limits<int32_t>::min();
    const WeatherYear *wy = weather ? &world.year(year_index) : nullptr;
    const bool people = pressure.size() == static_cast<size_t>(m);
    static const Pressure kNone;
    // Where cyclones go, the year's rain moves by what they brought against what they usually do, once
    // (docs/weather.md, "One budget of rain").
    const storms::Regime *regime = weather ? world.storms() : nullptr;
    std::array<std::shared_ptr<const std::vector<float>>, storms::kSeasons> came;
    if (regime)
        for (int k = 0; k < storms::kSeasons; ++k) came[static_cast<size_t>(k)] = regime->storm_rain(static_cast<int64_t>(year_index) * 4 + k);
    const storms::Normals *usual = regime ? &regime->normals() : nullptr;
    std::array<double, kSpecies> grow{}, leave{};
    for (int s = 0; s < kSpecies; ++s) {
        grow[s] = std::exp(species(s).growth * years);
        // Spread by walking: the share that is in the next district when the step is over.
        leave[s] = std::min(0.45, 4.0 * species(s).vagility * years / (t.district_km * t.district_km));
    }
    std::array<double, kSpecies> before{};
    std::array<int32_t, kSpecies> last_at{};
    std::array<float, kSpecies> last_n{};
    for (size_t e = 0; e < st.n.size(); ++e) {
        before[t.who[e]] += st.n[e];
        if (st.n[e] > last_n[t.who[e]]) {
            last_n[t.who[e]] = st.n[e];
            last_at[t.who[e]] = t.home[e];
        }
    }
    std::vector<float> mid(st.n.size(), 0.0f);
    std::vector<float> &cover_mut = st.cover.mut();
    parallel_for(m, 64, [&](int from, int to) {
        for (int d = from; d < to; ++d) {
            const int a = t.first[d], b = t.first[d + 1];
            bool any = false;
            for (int i = a; i < b && !any; ++i) any = st.n[i] > 0.0f;
            const Table::District &q = t.district[d];
            if (!any) {
                cover_mut[d] += static_cast<float>((1.0 - cover_mut[d]) * (1.0 - survives(0.25, years)));
                continue;
            }
            const Pressure &p = people ? pressure[d] : kNone;
            double rain = p.rain, chill = 0.0;
            if (wy) {
                double cv = rain_variability(q.rain_mm), departure = 0.0;
                if (usual) {
                    double mm = 0.0, var = 0.0;
                    bool any = false;
                    for (int k = 0; k < storms::kSeasons; ++k) {
                        const size_t base = static_cast<size_t>(k) * storms::kCells;
                        const double expected = q.storm.of(usual->storm_rain_mm, base);
                        const std::vector<float> *f = came[static_cast<size_t>(k)].get();
                        const double got = f && !f->empty() ? q.storm.of(*f) : 0.0;
                        const double v = q.storm.of(usual->storm_rain_var, base);
                        any = any || expected >= storm_lore::kTraceRainMm || got >= storm_lore::kTraceRainMm;
                        mm += got - expected;
                        var += v;
                    }
                    if (any) {
                        const double annual = std::max(1.0, static_cast<double>(q.rain_mm));
                        cv = std::sqrt(std::max(0.25 * cv * cv, cv * cv - var / (annual * annual)));
                        departure = mm / annual;
                    }
                }
                const double natural = rain_factor(anomaly_at(wy->rain_z, q.weather), 0.8 * cv);
                rain *= departure != 0.0 ? std::max(0.0, natural + departure) : natural;
                chill = wy->cold_c + (q.swing_c * (world.home().z < 0.0 ? -1.0 : 1.0) >= 0.0 ? wy->cold_north_c : wy->cold_south_c);
            }
            // A year's food against a normal one: dry country follows the rain, wet country barely.
            const double dry = 1.0 - smooth((q.rain_mm - 300.0) / 1100.0);
            const double food = std::clamp(std::pow(std::max(rain, 0.05), 0.25 + 0.75 * dry), 0.25, 1.35) * (1.0 - 0.10 * std::min(chill, 4.0));
            const double water = std::clamp(std::pow(std::max(rain, 0.05), 0.35 + 0.35 * dry), 0.35, 1.25);
            // What each could number this year, and the prey there is of each size.
            std::array<double, kSpecies> k{};
            std::array<double, 7> prey{};
            const auto size_slot = [](uint8_t bit) {
                int i = 0;
                while (bit > 1) {
                    bit = static_cast<uint8_t>(bit >> 1);
                    ++i;
                }
                return i;
            };
            double mouths = 0.0, usual = 0.0;
            for (int i = a; i < b; ++i) {
                const int s = t.who[i];
                const Species &sp = species(s);
                double c = t.cap[i];
                if (sp.medium == Medium::Land) {
                    // Fields shut out the shy and the large; the bold live off them.
                    c *= std::max(0.0, 1.0 - p.farmed * (sp.pest > 0.5f ? 0.45 : sp.size == kSmall || sp.size == kFowl ? 0.7 : 1.15));
                    if (eats_plants(sp)) {
                        c *= food * cover_mut[d];
                        if (sp.diet != Diet::Browse) c *= 1.0 - 0.7 * p.grazed;
                        usual += t.cap[i] * r.weight[s];
                        mouths += st.n[i] * r.weight[s];
                    }
                } else if (sp.medium == Medium::Fresh) {
                    c *= water * (1.0 - 0.35 * p.farmed);
                }
                k[s] = c;
                prey[size_slot(sp.size)] += st.n[i] * sp.kg;
            }
            std::array<double, 7> eaten{};
            for (int i = a; i < b; ++i) {
                const int s = t.who[i];
                const Table_ &h = r.hunt[s];
                if (!h.prey) continue;
                double have = 0.0;
                for (int z = 0; z < 7; ++z)
                    if ((h.prey >> z) & 1) have += prey[z];
                const Species &sp = species(s);
                const double fed = have * h.share / sp.kg;
                k[s] = k[s] * (1.0 - h.needs) + h.needs * k[s] * fed / (k[s] + fed + 1e-9) * (1.0 + 0.35);
                if (h.appetite > 0.0 && have > 0.0) {
                    // Shared by weight, and less of it taken where prey is thin on the ground.
                    const double want = st.n[i] * sp.kg * h.appetite * h.needs;
                    const double rate = want / have * have / (have + 2.0 * want);
                    for (int z = 0; z < 7; ++z)
                        if ((h.prey >> z) & 1) eaten[z] += rate;
                }
            }
            std::array<double, kSpecies> packed{};  // how full each is of its own kind
            for (int j = a; j < b; ++j)
                if (st.n[j] > 0.0f) packed[t.who[j]] = std::min(st.n[j] / std::max(k[t.who[j]], 0.02 * t.cap[j] + 1e-3), 6.0);
            for (int i = a; i < b; ++i) {
                const double have = st.n[i];
                if (have <= 0.0) continue;
                const int s = t.who[i];
                const Species &sp = species(s);
                double crowd = 0.0;
                for (int j = a; j < b; ++j) crowd += r.crowd[s][t.who[j]] * packed[t.who[j]];
                double after = k[s] > 1e-3 ? have * grow[s] / (1.0 + (grow[s] - 1.0) * std::min(crowd, 12.0)) : have * survives(0.35, years);
                // Hunters live off the yearly young: the more of them there are the more they take, but
                // what breeds slowly is what is hard to catch (big, armoured, or away on the wing).
                const double chased = eaten[size_slot(sp.size)];
                double toll = (sp.diet == Diet::Meat || sp.diet == Diet::Carrion ? 0.1 : 0.55) * sp.growth * chased / (chased + 0.25);
                if (people) {
                    const bool sacred = p.spare[0] == s + 1 || p.spare[1] == s + 1;
                    const bool fish = sp.size & (kGameFish | kFry);
                    const double effort = sp.medium == Medium::Land ? p.hunters : fish || sp.medium == Medium::Sea ? p.fishers : 0.5 * p.hunters + 0.3 * p.fishers;
                    // Hunters take what they meet, and go after what is plentiful; the last few are only met by chance.
                    const double full = have / std::max(k[s], 1.0);
                    double take = (sp.medium == Medium::Land ? 0.5 : sp.medium == Medium::Fresh ? 0.15 : 0.05) * sp.hunted * effort *
                                  (0.3 + 0.7 * full / (full + 0.3) * 1.3);
                    // Those that kill people or stock are hunted down where villages stand thick.
                    take += 0.9 * (sp.danger + sp.raider) * 0.5 * p.farmed;
                    if (sacred) take *= 0.1;
                    toll += std::min(take, 1.5);
                }
                after *= survives(toll, years) * (1.0 - p.blow);
                mid[i] = static_cast<float>(after);
            }
            // The plants answer: more mouths than the country usually feeds wear it thin.
            const double worn = usual > 0.0 ? mouths / (0.62 * usual) : 0.0;
            const double target = std::clamp(1.12 - 0.12 * worn * worn - 0.25 * p.grazed * p.grazed, 0.35, 1.08);
            cover_mut[d] += static_cast<float>((target - cover_mut[d]) * (1.0 - survives(target > cover_mut[d] ? 0.12 : 0.3, years)));
        }
    }, 256);
    // Some move on, more of them where they are crowded; too few arriving in empty country do not last.
    std::vector<float> &n_mut = st.n.mut();
    parallel_for(static_cast<int>(mid.size()), 64, [&](int from, int to) {
        for (int i = from; i < to; ++i) {
            const int s = t.who[i];
            const double share = leave[s] / 6.0;
            const double few = species(s).kg > 8.0 ? 6.0 : 30.0;
            double in = 0.0;
            int ways = 0;
            for (int j = 0; j < 6; ++j) {
                const int o = t.next[6 * static_cast<size_t>(i) + j];
                if (o < 0 || t.cap[o] <= 0.0f) continue;
                ++ways;
                if (t.cap[i] > 0.0f) in += mid[o] * share;
            }
            double v = mid[i] * (1.0 - share * ways) + in;
            if (mid[i] < 0.5f * few && in < 0.25 * few) v = 0.0;
            n_mut[i] = static_cast<float>(v < 0.4 * few ? 0.0 : v);
        }
    });
    // Now and then a few cross open water, or a stretch no one of their kind could live in.
    if (weather) {
        const uint64_t seed = world.seed() ^ 0xF10C5ull;
        for (int s = 0; s < kSpecies; ++s) {
            if (species(s).crossing_km <= 0.0 || before[s] <= 0.0) continue;
            for (int k = 0; k < 3; ++k) {
                const uint64_t key = key_of(seed, static_cast<uint64_t>(year_index), static_cast<uint64_t>(s), static_cast<uint64_t>(k));
                const int d = static_cast<int>(unit(key) * m) % m;
                const int i = t.entry(d, s);
                if (i < 0 || n_mut[i] < 200.0f) continue;
                const double way = 2.0 * kPi * unit(key_of(key, 1, 0, 0)), far = species(s).crossing_km * unit(key_of(key, 2, 0, 0)) / world.radius_km();
                const Vec3 at = t.grid->center(d);
                const Vec3 to = normalize(at * std::cos(far) + (t.grid->east(d) * std::cos(way) + t.grid->north(d) * std::sin(way)) * std::sin(far));
                const int j = t.entry(t.grid->cell_at(to), s);
                if (j >= 0 && t.cap[j] > 0.0f && n_mut[j] <= 0.0f) n_mut[j] = std::min(24.0f, 0.1f * n_mut[i]);
            }
        }
    }
    std::array<double, kSpecies> after{};
    for (size_t e = 0; e < st.n.size(); ++e) after[t.who[e]] += st.n[e];
    for (int s = 0; s < kSpecies; ++s) {
        if (before[s] <= 0.0 || after[s] > 0.0) continue;
        Loss l;
        l.species = s;
        l.years = weather ? static_cast<float>(year_index) : -1.0f;
        l.district = last_at[s];
        const Pressure &p = people ? pressure[last_at[s]] : kNone;
        const Species &sp = species(s);
        const double hunted = sp.hunted * p.hunters + (sp.danger + sp.raider) * p.farmed;
        l.cause = p.farmed > 0.45 && hunted < 0.6 * p.farmed ? kLostFields : hunted > 0.02 ? kLostHunting
                  : r.hunt[s].prey ? kLostHunters : kLostClimate;
        st.losses.push_back(l);
    }
    st.year = weather ? year_index : st.year;
    ++st.serial;
}

void season(State &st, const SocietyWorld &world, int sy) {
    if (!st.table || (st.shift_season == sy && st.shift.size() == st.n.size())) return;
    (void)world;
    const Table &t = *st.table;
    if (st.shift.size() != st.n.size()) st.shift.assign(st.n.size(), 1.0f);
    std::vector<float> &shift_mut = st.shift.mut();
    st.shift_season = sy;
    std::vector<double> all(static_cast<size_t>(t.pools)), pull(static_cast<size_t>(t.pools));
    for (size_t a = 0, b = 0; a < t.movers.size(); a = b) {
        while (b < t.movers.size() && t.movers[b].who == t.movers[a].who) ++b;
        std::fill(all.begin(), all.end(), 0.0);
        std::fill(pull.begin(), pull.end(), 0.0);
        for (size_t i = a; i < b; ++i) {
            const Table::Mover &m = t.movers[i];
            const int32_t pool = t.district[t.home[m.entry]].pool;
            all[pool] += st.n[m.entry];
            pull[pool] += st.n[m.entry] * m.likes[sy];
        }
        for (size_t i = a; i < b; ++i) {
            const Table::Mover &m = t.movers[i];
            const int32_t pool = t.district[t.home[m.entry]].pool;
            shift_mut[m.entry] = st.n[m.entry] > 0.0f ? static_cast<float>(m.likes[sy] * all[pool] / std::max(pull[pool], 1e-9)) : 1.0f;
        }
    }
}

double introduce(State &st, SocietyWorld &world, int s, int cell, double animals) {
    if (s < 0 || s >= kSpecies || cell < 0) return 0.0;
    if (!st.born) st.born = true;
    sync(st, world);
    if (!st.table) return 0.0;
    const int d = st.table->parent[cell];
    const int i = st.table->entry(d, s);
    if (i < 0 || st.table->cap[i] <= 0.0f) return 0.0;
    const double had = st.n[i];
    st.n.mut()[i] = static_cast<float>(std::max(had, std::min(had + animals, static_cast<double>(st.table->cap[i]))));
    if (st.arose.size() != kSpecies) st.arose.assign(kSpecies, 0);
    st.arose[s] = 1;
    if (had <= 0.0) {
        st.brought.push_back(s);
        st.brought.push_back(d);
        if (st.brought.size() > 128) st.brought.erase(st.brought.begin(), st.brought.begin() + 2);
    }
    st.losses.erase(std::remove_if(st.losses.begin(), st.losses.end(), [&](const Loss &l) { return l.species == s; }), st.losses.end());
    ++st.serial;
    return st.n[i] - had;
}

// --- How a world came by its animals -----------------------------------------------------------

namespace {

// The districts a species reaches from `starts` in the ages it has had: through all it can live in, over
// bad country as far as its kind walks, and over open water as far as it crosses.
void spread(const Table &t, int s, std::vector<uint8_t> &there) {
    const Species &sp = species(s);
    const HexGrid &g = *t.grid;
    // What it got across in the ages it has had: climates moved to and fro, and the sea stood lower.
    const double walk = std::clamp(110.0 * std::sqrt(sp.vagility), 350.0, 2600.0);
    const double swim = sp.medium == Medium::Sea ? 5000.0 : sp.crossing_km + 130.0;
    std::vector<float> spent(there.size(), std::numeric_limits<float>::infinity());
    std::queue<int32_t> todo;
    for (size_t d = 0; d < there.size(); ++d)
        if (there[d]) {
            spent[d] = 0.0f;
            todo.push(static_cast<int32_t>(d));
        }
    while (!todo.empty()) {
        const int d = todo.front();
        todo.pop();
        for (int e = g.neighbor_begin(d); e < g.neighbor_end(d); ++e) {
            const int o = g.neighbor(e);
            const int i = t.entry(o, s);
            float cost = 0.0f;
            if (i < 0 || t.cap[i] <= 0.0f) {
                const bool dry = t.district[o].land_km2 > 0.0f;
                const double most = dry ? (sp.medium == Medium::Sea ? 0.0 : walk) : swim;
                if (most <= 0.0) continue;
                cost = spent[d] + static_cast<float>(t.district_km / most);
                if (cost > 1.0f) continue;
            }
            if (cost >= spent[o]) continue;
            spent[o] = cost;
            if (cost == 0.0f) there[o] = 1;
            todo.push(o);
        }
    }
}

// The ways of life a land of any size has someone to fill.
constexpr int kWays = 9;
int way_of(int s) {
    const Species &sp = species(s);
    if (sp.medium == Medium::Sea || sp.native >= 0) return -1;
    if (sp.medium == Medium::Fresh) return sp.size == kGameFish ? 0 : sp.size == kFowl ? 1 : -1;
    if (sp.size == kFowl) return sp.diet == Diet::Carrion ? 2 : 3;
    if (sp.size == kSmall) return sp.diet == Diet::Meat ? 4 : 5;
    if (sp.raider > 0.3f) return 6;
    return sp.diet == Diet::Browse ? 7 : 8;
}

// Which land or sea each district is part of (-1: neither).
std::vector<int32_t> bodies(const Table &t, bool sea, std::vector<double> &km2) {
    const HexGrid &g = *t.grid;
    std::vector<int32_t> body(t.district.size(), -1);
    const auto in = [&](int d) { return sea ? t.district[d].land_km2 <= 0.35 * t.district_km * t.district_km : t.district[d].land_km2 > 0.05 * t.district_km * t.district_km; };
    std::vector<int32_t> todo;
    for (int d = 0; d < g.cell_count(); ++d) {
        if (body[d] >= 0 || !in(d)) continue;
        const int32_t id = static_cast<int32_t>(km2.size());
        km2.push_back(0.0);
        todo.assign(1, d);
        body[d] = id;
        while (!todo.empty()) {
            const int c = todo.back();
            todo.pop_back();
            km2[id] += sea ? t.district_km * t.district_km - t.district[c].land_km2 : t.district[c].land_km2;
            for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e)
                if (const int o = g.neighbor(e); body[o] < 0 && in(o)) {
                    body[o] = id;
                    todo.push_back(o);
                }
        }
    }
    return body;
}

}  // namespace

void assemble(State &st, SocietyWorld &world, const History &history, const std::vector<int32_t> *living_ranges) {
    st = State{};
    if (!world.ready()) return;
    st.born = true;
    st.natural = true;
    st.arose.assign(kSpecies, 0);
    sync(st, world);
    const Table &t = *st.table;
    const int m = static_cast<int>(t.district.size());
    const uint64_t seed = world.seed() ^ 0xA21A15ull;
    std::vector<double> land_km2, sea_km2;
    const std::vector<int32_t> land = bodies(t, false, land_km2), sea = bodies(t, true, sea_km2);
    std::vector<std::vector<uint8_t>> there(kSpecies, std::vector<uint8_t>(static_cast<size_t>(m), 0));
    std::vector<double> mouths(land_km2.size(), 0.0);  // how many kinds of plant-eater each land has already
    // In an order of its own on each world, so that no species always comes first to an empty land.
    std::vector<int> order(kSpecies);
    for (int s = 0; s < kSpecies; ++s) order[s] = s;
    std::sort(order.begin(), order.end(), [&](int a, int b) { return key_of(seed, 1, a, 0) < key_of(seed, 1, b, 0); });
    for (const int s : order) {
        const Species &sp = species(s);
        std::vector<uint8_t> &at = there[s];
        if (sp.native >= 0) {  // it became what it is with the country it lives in, and is wherever that is
            for (size_t e = 0; e < t.who.size(); ++e)
                if (t.who[e] == s && t.cap[e] > 0.0f) st.arose[s] = at[t.home[e]] = 1;
            continue;
        }
        // Bone and muscle do not carry the largest bodies on a heavy planet.
        if (sp.kg * std::pow(std::max(history.gravity, 0.1), 3.0) > 9000.0) continue;
        double best_key = -std::numeric_limits<double>::infinity(), whole = 0.0;
        int origin = -1;
        std::vector<double> held(sp.medium == Medium::Sea ? sea_km2.size() : land_km2.size(), 0.0);
        const std::vector<int32_t> &body = sp.medium == Medium::Sea ? sea : land;
        for (int d = 0; d < m; ++d) {
            const int i = t.entry(d, s);
            if (i < 0 || body[d] < 0) continue;
            whole += t.cap[i];
            held[body[d]] += t.cap[i];
        }
        const double enough = sp.kg > 100 ? 4000.0 : 20000.0;  // fewer than this never make a species
        if (whole < enough) continue;
        // Some shapes a world never comes upon. The fish and the shore's small life always come.
        const bool everywhere = (sp.size & (kFry | kGameFish)) || s == kShorecrab || sp.size == kSmall;
        if (!everywhere && sp.living_kind < 0 && unit(key_of(seed, 2, static_cast<uint64_t>(s), 0)) < 0.16) continue;
        for (int d = 0; d < m; ++d) {
            const int i = t.entry(d, s);
            if (i < 0 || body[d] < 0 || held[body[d]] < 0.5 * enough) continue;
            // The likelier the more of it could live there, and on lands with room in nature for one more.
            double w = t.cap[i];
            if (sp.medium == Medium::Land && eats_plants(sp)) w /= 1.0 + mouths[land[d]];
            const double key = std::log(std::max(unit(key_of(seed, 3, static_cast<uint64_t>(s), static_cast<uint64_t>(d))), 1e-300)) / std::max(w, 1e-6);
            if (key > best_key) {
                best_key = key;
                origin = d;
            }
        }
        if (living_ranges && sp.living_kind >= 0) {
            // The herds' own wild ranges, as the world placed them (living::Range): kind, cell, radius in km.
            for (size_t i = 0; i + 2 < living_ranges->size(); i += 3) {
                if ((*living_ranges)[i] != sp.living_kind) continue;
                const int heart = (*living_ranges)[i + 1];
                for (int d = 0; d < m; ++d)
                    if (const int e = t.entry(d, s); e >= 0 && t.cap[e] > 0.0f && world.distance_km(world.grid().center(heart), t.grid->center(d)) <= (*living_ranges)[i + 2]) at[d] = 1;
            }
            origin = -1;
        }
        if (origin >= 0) at[origin] = 1;
        if (std::find(at.begin(), at.end(), 1) == at.end()) continue;
        spread(t, s, at);
        // Old crossings: the sea has stood lower, ice has joined shores and logs have drifted. The nearer
        // another land lies to where it lives, the likelier some once came over.
        if (sp.living_kind < 0) {
            std::vector<double> near(held.size(), std::numeric_limits<double>::infinity());
            std::vector<int32_t> door(held.size(), -1);
            std::vector<uint8_t> has(held.size(), 0);
            std::vector<int32_t> edge;
            for (int d = 0; d < m; ++d)
                if (at[d] && body[d] >= 0) {
                    has[body[d]] = 1;
                    bool shore = false;
                    for (int e = t.grid->neighbor_begin(d); e < t.grid->neighbor_end(d); ++e) shore = shore || !at[t.grid->neighbor(e)];
                    if (shore) edge.push_back(d);
                }
            for (int d = 0; d < m; ++d) {
                const int i = t.entry(d, s);
                if (i < 0 || body[d] < 0 || has[body[d]] || held[body[d]] < 0.5 * enough || t.cap[i] <= 0.0f) continue;
                for (size_t k = 0; k < edge.size(); k += 1 + edge.size() / 160) {
                    const double km = angle_between(t.grid->center(d), t.grid->center(edge[k])) * world.radius_km();
                    if (km < near[body[d]]) {
                        near[body[d]] = km;
                        door[body[d]] = d;
                    }
                }
            }
            bool more = false;
            for (size_t b = 0; b < held.size(); ++b) {
                if (door[b] < 0) continue;
                const double big = sp.kg > 400.0 ? 0.6 : 1.0;
                const double chance = (everywhere ? 0.8 : 0.6) * big * std::exp(-near[b] / (1500.0 + 4.0 * sp.crossing_km)) + (everywhere ? 0.35 : 0.05);
                if (unit(key_of(seed, 4, static_cast<uint64_t>(s), static_cast<uint64_t>(b))) >= chance) continue;
                at[door[b]] = 1;
                more = true;
            }
            if (more) spread(t, s, at);
        }
        st.arose[s] = 1;
        if (sp.medium == Medium::Land && eats_plants(sp) && sp.kg > 20.0) {
            std::vector<uint8_t> seen(land_km2.size(), 0);
            for (int d = 0; d < m; ++d)
                if (at[d] && land[d] >= 0 && !seen[land[d]]) {
                    seen[land[d]] = 1;
                    mouths[land[d]] += 1.0;
                }
        }
    }
    // Nature fills an empty place: where a whole way of life is missing from much of a land, some kind
    // that suits it took it up there. So every land has its hunters and hunted, and not the same ones.
    std::vector<std::vector<int32_t>> on(land_km2.size());
    for (int d = 0; d < m; ++d)
        if (land[d] >= 0) on[land[d]].push_back(d);
    for (int way = 0; way < kWays; ++way) {
        std::vector<uint8_t> served(static_cast<size_t>(m), 0), could(static_cast<size_t>(m), 0);
        for (int s = 0; s < kSpecies; ++s) {
            if (way_of(s) != way) continue;
            for (int i = 0; i < static_cast<int>(t.who.size()); ++i)
                if (t.who[i] == s && t.cap[i] > 0.0f) {
                    could[t.home[i]] = 1;
                    if (there[s][t.home[i]]) served[t.home[i]] = 1;
                }
        }
        for (size_t b = 0; b < land_km2.size(); ++b) {
            if (land_km2[b] < 250000.0) continue;  // islands may do without
            for (int round = 0; round < 4; ++round) {
                double open = 0.0, all = 0.0;
                std::array<double, kSpecies> gain{};
                std::array<double, kSpecies> best{};
                std::array<int32_t, kSpecies> door{};
                for (const int d : on[b]) {
                    if (!could[d]) continue;
                    all += 1.0;
                    if (served[d]) continue;
                    open += 1.0;
                    for (int i = t.first[d]; i < t.first[d + 1]; ++i) {
                        const int s = t.who[i];
                        if (way_of(s) != way || species(s).kg * std::pow(std::max(history.gravity, 0.1), 3.0) > 9000.0) continue;
                        const double v = t.cap[i] / species(s).density;
                        gain[s] += v;
                        if (v > best[s]) {
                            best[s] = v;
                            door[s] = d;
                        }
                    }
                }
                if (open < 0.2 * all || open < 12.0) break;
                int pick = -1;
                double top = 0.0;
                for (int s = 0; s < kSpecies; ++s) {
                    if (gain[s] <= 0.0 || (living_ranges && species(s).living_kind >= 0)) continue;
                    const double v = gain[s] * (st.arose[s] ? 1.0 : 0.6) * (0.4 + unit(key_of(seed, 5, static_cast<uint64_t>(s), b * 8 + static_cast<size_t>(round))));
                    if (v > top) {
                        top = v;
                        pick = s;
                    }
                }
                if (pick < 0) break;
                there[pick][door[pick]] = 1;
                spread(t, pick, there[pick]);
                st.arose[pick] = 1;
                for (int d = 0; d < m; ++d)
                    if (there[pick][d]) served[d] = 1;
            }
        }
    }
    // The hard age: life held on in some places and not in others. What was left spread again, as far as
    // the seas let it.
    int hard_level = -1;  // (it is kept on the climate's grid)
    if (history.survival)
        for (int l = 0; l <= world.grid().level(); ++l)
            if (static_cast<size_t>(HexGrid::cell_count_for_level(l)) == history.survival->size()) hard_level = l;
    if (hard_level >= 0) {
        const auto hard_grid = HexGrid::get(hard_level);
        std::vector<double> kept(static_cast<size_t>(m), 1.0);
        for (int d = 0; d < m; ++d) kept[d] = ((*history.survival)[static_cast<size_t>(hard_grid->cell_at(t.grid->center(d)))] & 127) / 127.0;
        for (int s = 0; s < kSpecies; ++s) {
            if (!st.arose[s] || species(s).native >= 0) continue;  // (where a biome stands today, it lived through that age)
            const Species &sp = species(s);
            // The cold's own animals bear an ice age, the drylands' a drought; what lives in the sea is spared most of it.
            const bool hardy = (history.hardship == static_cast<int>(PressureKind::Ice) && sp.t1 < -4.0) ||
                               (history.hardship == static_cast<int>(PressureKind::Drought) && (sp.p1 < 210.0 || sp.desert > 0.5));
            const double power = sp.medium == Medium::Sea ? 0.35 : hardy ? 0.5 : sp.kg > 400.0 ? 1.7 : 1.2;
            double left = 0.0;
            int32_t last = -1;
            double most = 0.0;
            std::vector<uint8_t> &at = there[s];
            const std::vector<uint8_t> was = at;
            for (int d = 0; d < m; ++d) {
                if (!at[d]) continue;
                const double keep = std::pow(kept[d], power);
                const double n = keep * t.cap[t.entry(d, s)];
                if (n > most) {
                    most = n;
                    last = d;
                }
                if (keep < 0.16) at[d] = 0;
                else left += n;
            }
            if (left < (sp.kg > 100 ? 1500.0 : 6000.0)) {
                std::fill(at.begin(), at.end(), 0);
                Loss l;
                l.species = s;
                l.years = -1.0f;
                l.district = last;
                l.cause = kLostHardAge;
                st.losses.push_back(l);
                continue;
            }
            if (!history.to_the_hardship) {
                spread(t, s, at);
                // Only where it had been: the crossings of older days are not made again.
                for (int d = 0; d < m; ++d) at[d] = at[d] && was[d];
            }
        }
    }
    {
        std::vector<float> &n_init = st.n.mut();
        for (int s = 0; s < kSpecies; ++s)
            for (int d = 0; d < m; ++d)
                if (there[s][d])
                    if (const int i = t.entry(d, s); i >= 0) n_init[i] = 0.6f * t.cap[i];
    }
    // Long enough together to have found their numbers.
    const std::vector<Loss> hard = st.losses;
    for (int i = 0; i < 45; ++i) step(st, world, std::numeric_limits<int32_t>::min(), kMaxStepYears, {});
    st.losses = hard;  // (what cannot live beside the others never made a species here)
    for (int s = 0; s < kSpecies; ++s)
        if (st.arose[s] && st.total(s) <= 0.0 && std::none_of(hard.begin(), hard.end(), [&](const Loss &l) { return l.species == s; })) st.arose[s] = 0;
}

// --- Reads -----------------------------------------------------------------------------------------

namespace {

double density(const Table &t, const std::vector<float> &n, const std::vector<float> *shift, int s, int cell) {
    if (cell < 0 || static_cast<size_t>(cell) >= t.parent.size()) return 0.0;
    const int i = t.entry(t.parent[cell], s);
    if (i < 0 || n[i] <= 0.0f || t.cap[i] <= 0.0f) return 0.0;
    const Ground &g = t.ground[cell];
    // The district's animals stand where it suits them, cell by cell.
    const double here = carries(s, g) * bounty(g, species(s)) * (species(s).medium == Medium::Land ? 1.0 : room(s, g, 1.0));
    return here * n[i] / t.cap[i] * (shift ? (*shift)[i] : 1.0f);
}

double hunted_kg(const State &st, int cell, bool fish) {
    if (!st.table || st.n.size() != st.table->who.size()) return 0.0;
    const Table &t = *st.table;
    const int d = t.parent[cell];
    double kg = 0.0;
    for (int i = t.first[d]; i < t.first[d + 1]; ++i) {
        const Species &sp = species(t.who[i]);
        if (sp.hunted <= 0.0f || st.n[i] <= 0.0f || sp.medium == Medium::Sea) continue;
        const bool swims = (sp.size & (kGameFish | kFry)) != 0;
        if (swims != fish) continue;
        // One great beast feeds a camp for a week and then the crows: it counts for less than its weight.
        kg += density(t, st.n, nullptr, t.who[i], cell) * std::min(sp.kg, 260.0) * sp.hunted / (fish ? std::max(room(t.who[i], t.ground[cell], 1.0), 1e-6) : 1.0);
    }
    return kg;
}

}  // namespace

double density_at(const State &st, int s, int cell, bool of_year) {
    if (!st.table || st.n.size() != st.table->who.size()) return 0.0;
    return density(*st.table, st.n, !of_year && st.shift.size() == st.n.size() ? &st.shift.vec() : nullptr, s, cell);
}

double fullness_at(const State &st, int s, int cell, bool of_year) {
    const double here = density_at(st, s, cell, of_year);
    if (here <= 0.0) return 0.0;
    const double share = species(s).medium == Medium::Land ? 1.0 : room(s, st.table->ground[cell], 1.0);
    return std::clamp(here / (species(s).density * std::max(share, 1e-6)), 0.0, 1.0);
}

double game_kg_km2(const State &st, int cell) { return hunted_kg(st, cell, false); }

double fish_kg_km2(const State &st, int cell) {
    if (!st.table || cell < 0 || st.n.size() != st.table->who.size()) return 0.0;
    const Table &t = *st.table;
    double kg = (t.ground[cell].kind & (Ground::kRiver | Ground::kLake)) ? hunted_kg(st, cell, true) : 0.0;
    if (t.ground[cell].kind & Ground::kCoast) {
        // The sea off this shore.
        const HexGrid &g = *t.cells;
        double sea = 0.0;
        int shores = 0;
        for (int e = g.neighbor_begin(cell); e < g.neighbor_end(cell); ++e) {
            const int o = g.neighbor(e);
            if (!(t.ground[o].kind & Ground::kShelf)) continue;
            ++shores;
            const int d = t.parent[o];
            for (int i = t.first[d]; i < t.first[d + 1]; ++i) {
                const Species &sp = species(t.who[i]);
                if (sp.medium == Medium::Sea && sp.hunted > 0.0f) sea += density(t, st.n, nullptr, t.who[i], o) * sp.kg * sp.hunted;
            }
        }
        if (shores > 0) kg = std::max(kg, sea / shores * 0.25);
    }
    return kg;
}

double game_worth(const State &st, int cell) {
    if (!st.table || cell < 0 || st.n.size() != st.table->who.size()) return 1.0;
    const Table &t = *st.table;
    const double usual = usual_game(plant_growth(t.ground[cell].temp_c, t.ground[cell].rain_mm)) * std::max(0.05, 1.0 + 0.01 * t.ground[cell].bounty);
    return std::clamp(game_kg_km2(st, cell) / usual, 0.0, 2.2);
}

double fish_worth(const State &st, int cell) {
    if (!st.table || cell < 0 || st.n.size() != st.table->who.size()) return 1.0;
    return std::clamp(fish_kg_km2(st, cell) / usual_fish(st.table->ground[cell].temp_c), 0.0, 1.8);
}

double draw(const State &st, int cell) {
    if (!st.born || !st.table || st.n.size() != st.table->who.size()) return 1.0;
    const Table &t = *st.table;
    double danger = 0.0;
    const int d = t.parent[cell];
    for (int i = t.first[d]; i < t.first[d + 1]; ++i)
        if (const Species &sp = species(t.who[i]); sp.danger > 0.3f && st.n[i] > 0.0f && t.cap[i] > 0.0f)
            danger += sp.danger * std::min(1.0f, st.n[i] / t.cap[i]) * std::min(1.0, suits(t.who[i], t.ground[cell]));
    return std::clamp(1.0 + 0.10 * (std::min(game_worth(st, cell), 2.0) - 1.0) - 0.05 * std::min(danger, 2.0), 0.85, 1.12);
}

bool wild_herd(const State &st, int living_kind, int cell) {
    if (!st.born) return true;  // a world without the count: the range is all there is to go by
    if (!st.table || st.n.size() != st.table->who.size()) return true;
    const int s = species_of_kind(living_kind);
    if (s < 0) return true;
    const int i = st.table->entry(st.table->parent[cell], s);
    return i >= 0 && st.n[i] >= 12.0f;
}

// --- Saves ---------------------------------------------------------------------------------------------

namespace {
constexpr uint8_t kWildlifeFormat = 1;
}

void State::save(ByteWriter &w) const {
    w.put(kWildlifeFormat);
    w.put<uint8_t>(born ? 1 : 0);
    if (!born) return;
    w.put<uint8_t>(natural ? 1 : 0);
    w.put(year);
    w.put<int32_t>(shift_season);
    w.put<uint8_t>(kSpecies);
    for (int s = 0; s < kSpecies; ++s) w.put<uint8_t>(static_cast<size_t>(s) < arose.size() ? arose[s] : 0);
    // The animals: district, species, number.
    std::vector<int32_t> d;
    std::vector<uint8_t> who;
    std::vector<float> num;
    if (table && n.size() == table->who.size()) {
        for (size_t e = 0; e < n.size(); ++e) {
            if (n[e] <= 0.0f) continue;
            d.push_back(table->home[e]);
            who.push_back(table->who[e]);
            num.push_back(n[e]);
        }
    } else {
        d = raw.district;
        who = raw.who;
        num = raw.n;
    }
    w.put_array(d);
    w.put_array(who);
    w.put_array(num);
    w.put_array(cover.vec());
    w.put<uint32_t>(static_cast<uint32_t>(losses.size()));
    for (const Loss &l : losses) {
        w.put(l.species);
        w.put(l.years);
        w.put(l.district);
        w.put(l.cause);
        w.put(l.record);
    }
    w.put(told);
    w.put_array(brought);
    w.put<uint32_t>(static_cast<uint32_t>(lore.size()));
    for (const Lore &l : lore) {
        w.put(l.people);
        w.put(l.species);
        w.put(static_cast<uint8_t>(l.heed));
        w.put(static_cast<uint8_t>(l.regard));
        w.put(l.years);
        w.put(l.since);
        w.put(l.from);
        w.put<uint8_t>(l.gone ? 1 : 0);
        w.put_string(l.name);
    }
    w.put<uint32_t>(static_cast<uint32_t>(lines.size()));
    for (const Lineage &l : lines) {
        w.put(l.species);
        w.put(l.parent);
        w.put(l.people);
        w.put(l.group);
        w.put(l.cell);
        w.put(l.years);
        w.put(l.places);
        w.put(l.ended);
        w.put_string(l.name);
    }
    w.put<uint32_t>(static_cast<uint32_t>(folk.size()));
    for (const Folk &f : folk) {
        w.put(f.group);
        w.put<uint8_t>(static_cast<uint8_t>(f.keeps.size()));
        for (const Keep &k : f.keeps) {
            w.put(k.species);
            w.put(k.line);
            w.put(k.bond);
            w.put(k.stock);
            w.put(k.lean);
        }
    }
}

bool State::load(ByteReader &r, int cells, int32_t next_people, int32_t next_group) {
    *this = State{};
    uint8_t format = 0, b = 0, kinds = 0;
    if (!r.get(format) || format != kWildlifeFormat || !r.get(b) || b > 1) return false;
    born = b != 0;
    if (!born) return true;
    int32_t season_was = -1;
    if (!r.get(b) || b > 1 || !r.get(year) || !r.get(season_was) || season_was < -1 || season_was > 3 || !r.get(kinds) || kinds > kSpecies) return false;
    natural = b != 0;
    shift_season = season_was;
    arose.assign(kSpecies, 0);
    for (int s = 0; s < kinds; ++s)  // (a save from before the table's last species were added has fewer)
        if (!r.get(arose[static_cast<size_t>(s)]) || arose[static_cast<size_t>(s)] > 1) return false;
    const auto fine = [](float v, float lo, float hi) { return std::isfinite(v) && v >= lo && v <= hi; };
    const size_t most = static_cast<size_t>(HexGrid::cell_count_for_level(kGridLevel));
    if (!r.get_array(raw.district, most * kSpecies) || !r.get_array(raw.who, most * kSpecies) || !r.get_array(raw.n, most * kSpecies) ||
        raw.district.size() != raw.who.size() || raw.district.size() != raw.n.size())
        return false;
    const int districts = std::min(static_cast<int>(most), cells);
    for (size_t e = 0; e < raw.n.size(); ++e)
        if (raw.district[e] < 0 || raw.district[e] >= districts || raw.who[e] >= kSpecies || !fine(raw.n[e], 0.0f, 1e15f)) return false;
    if (!r.get_array(cover.mut(), most) || (!cover.empty() && cover.size() != static_cast<size_t>(districts))) return false;
    for (const float v : cover)
        if (!fine(v, 0.0f, 2.0f)) return false;
    uint32_t count = 0;
    if (!r.get(count) || count > 256) return false;
    losses.resize(count);
    for (Loss &l : losses)
        if (!r.get(l.species) || l.species < 0 || l.species >= kSpecies || !r.get(l.years) || !std::isfinite(l.years) || !r.get(l.district) ||
            l.district >= districts || !r.get(l.cause) || l.cause < 0 || l.cause > kLostHunters || !r.get(l.record))
            return false;
    if (!r.get(told) || !std::isfinite(told) || !r.get_array(brought, 256) || brought.size() % 2) return false;
    for (size_t i = 0; i < brought.size(); i += 2)
        if (brought[i] < 0 || brought[i] >= kSpecies || brought[i + 1] < 0 || brought[i + 1] >= districts) return false;
    if (!r.get(count) || count > 400000) return false;
    lore.resize(count);
    for (size_t i = 0; i < lore.size(); ++i) {
        Lore &l = lore[i];
        uint8_t heed = 0, regard = 0, gone = 0;
        if (!r.get(l.people) || l.people < 0 || l.people >= next_people || !r.get(l.species) || l.species >= kSpecies || !r.get(heed) ||
            heed > static_cast<uint8_t>(Heed::Named) || !r.get(regard) || regard > static_cast<uint8_t>(Regard::Companion) || !r.get(l.years) ||
            !std::isfinite(l.years) || !r.get(l.since) || !std::isfinite(l.since) || !r.get(l.from) || l.from >= next_people || !r.get(gone) || gone > 1 ||
            !r.get_string(l.name, 128))
            return false;
        l.heed = static_cast<Heed>(heed);
        l.regard = static_cast<Regard>(regard);
        l.gone = gone != 0;
        if (i > 0 && (lore[i - 1].people > l.people || (lore[i - 1].people == l.people && lore[i - 1].species >= l.species))) return false;
    }
    if (!r.get(count) || count > 30000) return false;
    lines.resize(count);
    for (size_t i = 0; i < lines.size(); ++i) {
        Lineage &l = lines[i];
        if (!r.get(l.species) || l.species < 0 || l.species >= kSpecies || !r.get(l.parent) || l.parent < -1 || l.parent >= static_cast<int32_t>(i) ||
            !r.get(l.people) || !r.get(l.group) || !r.get(l.cell) || l.cell < -1 || l.cell >= cells || !r.get(l.years) || !std::isfinite(l.years) ||
            !r.get(l.places) || !r.get(l.ended) || !std::isfinite(l.ended) || !r.get_string(l.name, 128))
            return false;
    }
    if (!r.get(count) || count > static_cast<uint32_t>(std::max(next_group, 0))) return false;
    folk.resize(count);
    for (size_t i = 0; i < folk.size(); ++i) {
        Folk &f = folk[i];
        uint8_t keeps = 0;
        if (!r.get(f.group) || f.group < 0 || f.group >= next_group || (i > 0 && f.group <= folk[i - 1].group) || !r.get(keeps) || keeps > kSpecies)
            return false;
        f.keeps.resize(keeps);
        for (Keep &k : f.keeps)
            if (!r.get(k.species) || k.species >= kSpecies || !r.get(k.line) || k.line < -1 || k.line >= static_cast<int>(lines.size()) || !r.get(k.bond) ||
                !fine(k.bond, 0.0f, 1.0f) || !r.get(k.stock) || !fine(k.stock, 0.0f, 1.0f) || !r.get(k.lean) || !fine(k.lean, 0.0f, 1e6f))
                return false;
    }
    return true;
}

const Folk *State::of(int32_t group) const {
    const auto it = std::lower_bound(folk.begin(), folk.end(), group, [](const Folk &f, int32_t id) { return f.group < id; });
    return it != folk.end() && it->group == group ? &*it : nullptr;
}
Folk *State::of(int32_t group) { return const_cast<Folk *>(static_cast<const State *>(this)->of(group)); }

const Lore *State::know(int32_t people, int s) const {
    const auto it = std::lower_bound(lore.begin(), lore.end(), std::make_pair(people, s), [](const Lore &l, const std::pair<int32_t, int> &k) {
        return l.people < k.first || (l.people == k.first && l.species < k.second);
    });
    return it != lore.end() && it->people == people && it->species == s ? &*it : nullptr;
}
Lore *State::know(int32_t people, int s) { return const_cast<Lore *>(static_cast<const State *>(this)->know(people, s)); }

}  // namespace societas::wildlife
