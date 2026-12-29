// Storms (climate/storms.h): the same planet always makes the same ones, they turn, move and end as their
// planet has them do, and planets that cannot feed a kind have none.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "doctest/doctest.h"
#include "societas/climate/storms.h"
#include "societas/climate/weather.h"
#include "societas/sim/simulation.h"

using namespace societas;
using storms::Kind;

namespace {

// A lot's storms, copied: the regime's cache may let go of the lot while a loop reads it.
std::vector<storms::Storm> list(const storms::SeasonRef &lot) { return lot->storms; }

using Edit = void (*)(PlanetParams &);

struct World {
    const char *name;
    uint64_t seed;
    Edit edit;
};

// One planet's regime, made once a run: the tests share them.
std::shared_ptr<const storms::Regime> regime_of(uint64_t seed, Edit edit = nullptr, bool fresh = false) {
    static std::map<std::pair<uint64_t, Edit>, std::shared_ptr<const storms::Regime>> made;
    if (!fresh) {
        const auto it = made.find({seed, edit});
        if (it != made.end()) return it->second;
    }
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 6;
    cfg.climate_level = 4;
    cfg.presets = PresetChoice::earth_like();
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    if (edit) {
        PlanetParams p = sim.params();
        edit(p);
        sim.apply(Command::set_developer_mode(true));
        sim.apply(Command::set_params(p, kParamDayLength | kParamTilt | kParamTidallyLocked | kParamOrbitRatio |
                                             kParamOceanLevel));
        sim.settle();
        for (int i = 0; i < 600; ++i) sim.step();  // let the air and the upper sea come round
    }
    auto r = sim.storm_job().run();
    REQUIRE(static_cast<bool>(r));
    if (!fresh) made[{seed, edit}] = r;
    return r;
}

void fast_spin(PlanetParams &p) { p.day_length_hours = 8.0; }
void slow_spin(PlanetParams &p) { p.day_length_hours = 400.0; }
void locked_world(PlanetParams &p) { p.tidally_locked = true; }
void upright(PlanetParams &p) { p.axial_tilt_deg = 0.0; }
void on_its_side(PlanetParams &p) { p.axial_tilt_deg = 75.0; }
void cold_world(PlanetParams &p) { p.orbit_ratio = 1.3; }
void hot_world(PlanetParams &p) { p.orbit_ratio = 0.9; }
void dry_world(PlanetParams &p) { p.ocean_level_m = -4330.0; }  // only the trenches hold water

double ms_since(std::chrono::steady_clock::time_point t) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
}
double lat_of(const Vec3 &v) { return std::asin(std::clamp(v.z, -1.0, 1.0)) * 180.0 / kPi; }

// What a planet's storms of some years add up to.
struct Count {
    int years = 0, cyclones = 0, landfalls = 0, severe = 0, great = 0;
    int quarter[2][4] = {};  // cyclones by hemisphere (0 north) and season
    double birth_lat = 0, life_days = 0, strongest = 0;
    double a_year() const { return static_cast<double>(cyclones) / years; }
    // The busiest quarter against the quietest, in the hemisphere where they differ least.
    double season_swing() const {
        double least = 1e9;
        for (const auto &h : quarter) {
            const int hi = *std::max_element(h, h + 4), lo = *std::min_element(h, h + 4);
            least = std::min(least, hi / std::max(1.0, static_cast<double>(lo)));
        }
        return least;
    }
};

Count count(const storms::Regime &r, int years) {
    Count c;
    c.years = years;
    for (int64_t k = 0; k < 4 * years; ++k)
        for (const storms::Storm &s : list(r.season(k))) {
            if (s.kind == Kind::Front) {
                ++c.great;
                continue;
            }
            ++c.cyclones;
            ++c.quarter[s.track[0].at.z < 0.0][k & 3];
            c.landfalls += s.landfall >= 0;
            c.severe += s.peak_ms >= storms::kSevereMs;
            c.birth_lat += std::fabs(lat_of(s.track[0].at));
            c.life_days += (s.end_years - s.start_years) * r.year_days();
            c.strongest = std::max(c.strongest, static_cast<double>(s.peak_ms));
        }
    c.birth_lat /= std::max(c.cyclones, 1);
    c.life_days /= std::max(c.cyclones, 1);
    return c;
}

// Alive at once, by kind, averaged over instants spread through `years`.
struct AtOnce {
    double of[storms::kKinds] = {};
    int least_front = 1000, most_front = 0, most = 0;
};
AtOnce at_once(const storms::Regime &r, double years, int instants) {
    AtOnce a;
    std::vector<storms::Now> now;
    for (int i = 0; i < instants; ++i) {
        r.now(years * (i + 0.37) / instants, now);
        int fronts = 0;
        for (const auto &w : now) {
            a.of[static_cast<int>(w.kind)] += 1.0 / instants;
            fronts += w.kind == Kind::Front;
        }
        a.least_front = std::min(a.least_front, fronts);
        a.most_front = std::max(a.most_front, fronts);
        a.most = std::max(a.most, static_cast<int>(now.size()));
    }
    return a;
}

void report(const char *name, const storms::Regime &r) {
    const Count c = count(r, 10);
    const AtOnce a = at_once(r, 4.0, 160);
    std::printf("%-12s %5.1f cyc/y  N %3d %3d %3d %3d  S %3d %3d %3d %3d  swing %4.1f  land %2.0f%%  severe %2.0f%%  born %4.1f  %4.1f d  top %2.0f m/s  great/y %.1f\n",
                name, c.a_year(), c.quarter[0][0], c.quarter[0][1], c.quarter[0][2], c.quarter[0][3], c.quarter[1][0], c.quarter[1][1],
                c.quarter[1][2], c.quarter[1][3], c.season_swing(), 100.0 * c.landfalls / std::max(c.cyclones, 1),
                100.0 * c.severe / std::max(c.cyclones, 1), c.birth_lat, c.life_days, c.strongest, c.great / 10.0);
    std::printf("             at once: cyclones %.1f fronts %.1f (%d to %d) thunder %.1f monsoon %.1f dust %.1f, most %d; cyclone sea %.1f C\n",
                a.of[0], a.of[1], a.least_front, a.most_front, a.of[2], a.of[3], a.of[4], a.most, r.cyclone_sea_c());
}

}  // namespace

TEST_CASE("storms: the same planet makes the same storms, in any order and on any thread") {
    const auto a = regime_of(1), b = regime_of(1, nullptr, true);
    CHECK(a->key() == b->key());
    // The other regime is asked backwards and from several threads at once.
    std::vector<std::thread> askers;
    for (int t = 0; t < 4; ++t)
        askers.emplace_back([&b, t] {
            for (int k = 7 - t; k >= 0; k -= 4) (void)b->season(k), (void)b->batch(k * 9), (void)b->storm_rain(k);
        });
    for (std::thread &t : askers) t.join();
    const auto same = [](const storms::SeasonRef &x, const storms::SeasonRef &y) {
        REQUIRE(x->storms.size() == y->storms.size());
        for (size_t i = 0; i < x->storms.size(); ++i) {
            const storms::Storm &p = x->storms[i], &q = y->storms[i];
            REQUIRE(p.id == q.id);
            REQUIRE(p.track.size() == q.track.size());
            CHECK(p.start_years == q.start_years);
            CHECK(p.peak_ms == q.peak_ms);
            CHECK(angle_between(p.track.back().at, q.track.back().at) == 0.0);
        }
    };
    for (int k = 0; k < 8; ++k) {
        same(a->season(k), b->season(k));
        same(a->batch(k * 9), b->batch(k * 9));
        CHECK(*a->storm_rain(k) == *b->storm_rain(k));
        for (const storms::Storm &s : list(a->season(k))) {
            const auto found = b->find(s.id);
            REQUIRE(static_cast<bool>(found));
            CHECK(found->start_years == s.start_years);
        }
        for (const storms::Storm &s : list(a->batch(k * 9))) REQUIRE(static_cast<bool>(b->find(s.id)));
    }
    // Part 1's clocks run to billions of years: the year's weather still answers.
    std::vector<storms::Now> x, y;
    a->now(4.3e9 + 0.37, x);
    b->now(4.3e9 + 0.37, y);
    REQUIRE(x.size() == y.size());
    CHECK(x.size() > 10);
}

TEST_CASE("storms: whirls turn by their hemisphere, thunderstorms and dust do not") {
    const auto r = regime_of(1);
    const auto check = [](const storms::SeasonRef &lot) {
        for (const storms::Storm &s : lot->storms) {
            const bool whirl = s.kind == Kind::Cyclone || s.kind == Kind::Front || s.kind == Kind::Monsoon;
            CHECK(s.spin == (!whirl ? 0 : s.track[0].at.z >= 0.0 ? 1 : -1));
            // None crosses the equator, where its turning would have to reverse.
            if (whirl && std::fabs(s.track[0].at.z) > 0.01) CHECK(s.track[0].at.z * s.track.back().at.z > 0.0);
        }
    };
    for (int k = 0; k < 8; ++k) check(r->season(k)), check(r->batch(k * 11));
}

TEST_CASE("storms: an Earth-like world has a storm season in each hemisphere") {
    for (const uint64_t seed : {1, 22}) {
        const auto r = regime_of(seed);
        const Count c = count(*r, 10);
        CAPTURE(seed);
        CHECK(c.a_year() > 50.0);
        CHECK(c.a_year() < 92.0);
        CHECK(c.season_swing() >= 3.0);
        CHECK(c.severe > c.cyclones / 3);
        CHECK(c.severe < c.cyclones / 2);
        CHECK(c.strongest > 70.0);
        CHECK(c.strongest < 90.0);
        CHECK(c.landfalls > c.cyclones / 10);
        CHECK(c.birth_lat > 8.0);
        CHECK(c.birth_lat < 20.0);
        CHECK(c.life_days > 4.0);
        CHECK(c.life_days < 10.0);
        const AtOnce a = at_once(*r, 3.0, 90);
        CHECK(a.of[1] > 10.0);
        CHECK(a.of[1] < 18.0);
        CHECK(a.of[2] > 8.0);
        CHECK(a.of[2] < 16.0);
        CHECK(a.of[3] > 0.7);
        CHECK(a.of[3] < 4.0);
        CHECK(a.of[4] < 3.0);
        // The great fronts are a handful a season, mostly the winter's, and blow harder than any ordinary one.
        int great[2] = {};  // [winter, summer] of their hemisphere
        for (int64_t k = 0; k < 40; ++k) {
            for (const storms::Storm &s : list(r->season(k)))
                if (s.kind == Kind::Front) {
                    CHECK(s.peak_ms > 28.0f);
                    if ((k & 1) == 0) ++great[((k & 3) == 0) != (s.track[0].at.z >= 0.0)];
                }
        }
        CHECK(great[0] > 3 * great[1]);
        CHECK(great[0] >= 40);  // twenty winters of them: at least two each
        CHECK(great[0] <= 240);
        int ordinary[2] = {};
        for (int64_t k = 0; k < 73 * 4; ++k)
            for (const storms::Storm &s : list(r->batch(k)))
                if (s.kind == Kind::Front) {
                    CHECK(s.peak_ms < 28.0f);
                    const int quarter = static_cast<int>(std::floor(s.start_years * 4.0)) & 3;
                    if (quarter == 0 || quarter == 2) ++ordinary[(quarter == 0) != (s.track[0].at.z >= 0.0)];
                }
        CHECK(ordinary[0] > ordinary[1]);
    }
}

TEST_CASE("storms: cyclones gather over warm sea, die on land, run west and swing poleward") {
    const auto r = regime_of(1);
    int grew = 0, young = 0, ashore = 0, weakened = 0, west = 0, turned = 0, far = 0, poleward = 0, n = 0;
    for (int64_t k = 0; k < 60; ++k)
        for (const storms::Storm &s : list(r->season(k))) {
            if (s.kind != Kind::Cyclone) continue;
            ++n;
            const auto &t = s.track;
            if (t.size() > 8 && t[0].land < 0.1f && t[8].land < 0.1f) ++young, grew += t[8].wind_ms > t[2].wind_ms;
            // Two days on from a clear landfall with the land still under it.
            if (s.landfall > 0 && s.landfall + 8 < static_cast<int>(t.size()) && t[s.landfall].wind_ms > 17.0f &&
                t[s.landfall + 4].land > 0.6f && t[s.landfall + 8].land > 0.6f)
                ++ashore, weakened += t[s.landfall + 8].wind_ms < 0.7f * t[s.landfall].wind_ms;
            const double lon0 = std::atan2(t[0].at.y, t[0].at.x), lon1 = std::atan2(t[4].at.y, t[4].at.x);
            west += std::remainder(lon1 - lon0, kTwoPi) < 0.0;
            poleward += std::fabs(t.back().at.z) > std::fabs(t[0].at.z);
            if (std::fabs(lat_of(t.back().at)) > 27.0) {
                const size_t m = t.size() - 1;
                ++far;
                turned += std::remainder(std::atan2(t[m].at.y, t[m].at.x) - std::atan2(t[m - 3].at.y, t[m - 3].at.x), kTwoPi) > 0.0;
            }
        }
    CAPTURE(n);
    REQUIRE(young > 100);
    CHECK(grew > young * 8 / 10);
    REQUIRE(ashore > 10);
    CHECK(weakened > ashore * 8 / 10);
    CHECK(west > n * 8 / 10);      // born in the trades
    CHECK(poleward > n * 8 / 10);
    REQUIRE(far > 20);
    CHECK(turned > far / 2);       // and most that get far come round to the east
}

TEST_CASE("storms: the spin shapes them") {
    const auto earth = regime_of(1), fast = regime_of(1, fast_spin), slow = regime_of(1, slow_spin);
    const Count e = count(*earth, 5), f = count(*fast, 5), s = count(*slow, 5);
    CHECK(f.cyclones > e.cyclones * 11 / 10);
    CHECK(s.cyclones == 0);
    const auto size = [](const storms::Regime &r, Kind kind, double &number) {
        double sum = 0.0;
        number = 0.0;
        std::vector<storms::Now> now;
        for (int i = 0; i < 60; ++i) {
            r.now(i / 30.0, now);
            for (const storms::Now &w : now)
                if (w.kind == kind) sum += w.radius_km, number += 1.0;
        }
        const double mean = sum / std::max(number, 1.0);
        number /= 60.0;
        return mean;
    };
    double ne, nf, ns;
    const double re = size(*earth, Kind::Front, ne), rf = size(*fast, Kind::Front, nf), rs = size(*slow, Kind::Front, ns);
    CHECK(nf > ne);
    CHECK(rf < 0.8 * re);
    CHECK(ns > 0.5);       // a few broad lows
    CHECK(ns < 0.5 * ne);
    CHECK(rs > 1.3 * re);
}

TEST_CASE("storms: a locked world keeps its storms under the sun") {
    const auto r = regime_of(1, locked_world);
    REQUIRE(r->locked());
    const Count c = count(*r, 5);
    CHECK(c.cyclones == 0);
    CHECK(c.great == 0);
    Vec3 sum{0, 0, 0};
    std::vector<Vec3> at;
    int thunder = 0, lows = 0, fronts = 0;
    for (int64_t k = 0; k < 40; ++k)
        for (const storms::Storm &s : list(r->batch(k))) {
            thunder += s.kind == Kind::Thunder;
            lows += s.kind == Kind::Monsoon;
            fronts += s.kind == Kind::Front;
            if (s.kind == Kind::Thunder || s.kind == Kind::Monsoon) at.push_back(s.track[0].at), sum = sum + s.track[0].at;
        }
    CHECK(fronts == 0);
    CHECK(thunder > 100);
    CHECK(lows > 20);
    const Vec3 middle = normalize(sum);
    int near = 0;
    for (const Vec3 &v : at) near += angle_between(v, middle) < kPi / 2;
    CHECK(near > static_cast<int>(at.size()) * 95 / 100);
}

TEST_CASE("storms: tilt makes the seasons of storms") {
    const Count level = count(*regime_of(1, upright), 8);
    CHECK(level.cyclones > 8 * 25);
    CHECK(level.season_swing() < 2.0);
    // On its side, the storms follow the summer's warm sea far from the equator.
    const auto r = regime_of(1, on_its_side);
    const Count steep = count(*r, 8);
    CHECK(steep.cyclones > 40);
    CHECK(steep.birth_lat > 35.0);
    CHECK(steep.quarter[0][0] + steep.quarter[0][1] < (steep.quarter[0][2] + steep.quarter[0][3]) / 10);
}

TEST_CASE("storms: a cold or a dry world makes none of what it cannot feed, a hot one is not one storm") {
    const auto earth = regime_of(1), cold = regime_of(1, cold_world), dry = regime_of(1, dry_world), hot = regime_of(1, hot_world);
    const Count e = count(*earth, 4), c = count(*cold, 4), d = count(*dry, 4), h = count(*hot, 4);
    CHECK(c.cyclones == 0);
    CHECK(d.cyclones == 0);
    CHECK(h.cyclones < e.cyclones * 14 / 10);
    CHECK(hot->cyclone_sea_c() > earth->cyclone_sea_c() + 3.0);
    const AtOnce ea = at_once(*earth, 2.0, 60), ca = at_once(*cold, 2.0, 60), da = at_once(*dry, 2.0, 60);
    CHECK(ca.of[2] < 0.1 * ea.of[2]);
    CHECK(ca.of[3] < 0.2);
    CHECK(da.of[2] < 0.2 * ea.of[2]);
    CHECK(da.of[3] < 0.2);
    CHECK(da.of[4] > ea.of[4] + 1.0);
}

TEST_CASE("storms: wet years bring more ordinary weather than droughts, and droughts more dust") {
    const auto r = regime_of(1);
    int wet[2] = {}, dry[2] = {};  // [rain's systems, dust]
    WeatherYear year;
    for (int64_t k = 0; k < 73 * 20; ++k)
        for (const storms::Storm &s : list(r->batch(k))) {
            const int32_t y = static_cast<int32_t>(std::floor(s.start_years));
            if (y != year.year) year = weather_year(r->seed(), y);
            const double z = anomaly_at(year.rain_z, weather_point(s.track[0].at));
            if (z > 1.0) ++wet[s.kind == Kind::Dust];
            if (z < -1.0) ++dry[s.kind == Kind::Dust];
        }
    REQUIRE(dry[0] > 500);
    CHECK(wet[0] > 2 * dry[0]);
    CHECK(dry[1] > wet[1]);
}

TEST_CASE("storms: what is drawn never jumps, and nothing pops into being") {
    const auto r = regime_of(1);
    const double step = 20.0 / (60.0 * 24.0) / r->year_days();  // twenty minutes
    std::vector<storms::Now> before, now;
    r->now(0.6, before);
    int followed = 0, born = 0, ended = 0;
    double jump_km = 0, jump_strength = 0, jump_radius = 0, pop = 0, turn = 0;
    for (int i = 1; i <= 72 * 20; ++i) {
        r->now(0.6 + i * step, now);
        std::unordered_map<uint64_t, const storms::Now *> was;
        for (const storms::Now &w : before) was[w.id] = &w;
        for (const storms::Now &w : now) {
            const auto it = was.find(w.id);
            if (it == was.end()) {
                ++born;
                pop = std::max(pop, static_cast<double>(w.strength));
                continue;
            }
            const storms::Now &p = *it->second;
            ++followed;
            jump_km = std::max(jump_km, angle_between(p.at, w.at) * r->radius_km());
            jump_strength = std::max(jump_strength, std::fabs(static_cast<double>(w.strength - p.strength)));
            jump_radius = std::max(jump_radius, std::fabs(static_cast<double>(w.radius_km - p.radius_km)) / p.radius_km);
            if (p.speed_ms > 3.0f && w.speed_ms > 3.0f) turn = std::max(turn, angle_between(p.heading, w.heading));
            was.erase(it);
        }
        for (const auto &gone : was) ++ended, pop = std::max(pop, static_cast<double>(gone.second->strength));
        before.swap(now);
    }
    CHECK(followed > 10000);
    CHECK(born > 100);
    CHECK(ended > 100);
    CHECK(jump_km < 60.0);
    CHECK(jump_strength < 0.1);
    CHECK(jump_radius < 0.03);
    CHECK(turn < 0.35);
    CHECK(pop < 0.15);
}

TEST_CASE("storms: the normals are the chances that other years bear out") {
    const auto r = regime_of(1);
    const storms::Normals &n = r->normals();
    CHECK(n.years >= 90);
    // Places spread over the belts the cyclones run in.
    std::vector<int> places;
    for (int y = 28; y < 62; y += 3)
        for (int x = 0; x < storms::kLon; x += 9) places.push_back(y * storms::kLon + x);
    constexpr int kYears = 40;
    std::vector<double> counted(places.size(), 0.0);
    std::vector<storms::Now> one(1);
    std::vector<uint8_t> hit(places.size());
    int born = 0;
    for (int64_t k = 0; k < 4 * kYears; ++k) {
        std::fill(hit.begin(), hit.end(), 0);
        for (int64_t i = k - 1; i <= k; ++i)
            for (const storms::Storm &s : list(r->season(4000 + i))) {
                if (s.kind != Kind::Cyclone) continue;
                born += i == k;
                for (double t = std::max(s.start_years, (4000 + k) * 0.25); t < std::min(s.end_years, (4001 + k) * 0.25); t += 0.125 / r->year_days()) {
                    if (!storms::at(s, t, r->year_days(), r->radius_km(), one[0]) || one[0].wind_ms < storms::kGaleMs) continue;
                    for (size_t p = 0; p < places.size(); ++p) {
                        const Vec3 dir = storms::cell_dir(places[p]);
                        if (hit[p] || dot(dir, one[0].at) < std::cos(one[0].radius_km / r->radius_km())) continue;
                        const storms::Local l = storms::local(one, dir, r->radius_km());
                        hit[p] = std::hypot(l.wind_east, l.wind_north) >= storms::kGaleMs;
                    }
                }
            }
        for (size_t p = 0; p < places.size(); ++p) counted[p] += hit[p] / static_cast<double>(kYears);
    }
    double said = 0, seen = 0, ss = 0, cc = 0, sc = 0;
    for (size_t p = 0; p < places.size(); ++p) {
        double a = 0;
        for (int q = 0; q < storms::kSeasons; ++q) a += n.passes[static_cast<size_t>(q) * storms::kCells + places[p]];
        said += a, seen += counted[p];
    }
    const double ma = said / places.size(), mb = seen / places.size();
    for (size_t p = 0; p < places.size(); ++p) {
        double a = 0;
        for (int q = 0; q < storms::kSeasons; ++q) a += n.passes[static_cast<size_t>(q) * storms::kCells + places[p]];
        ss += (a - ma) * (a - ma), cc += (counted[p] - mb) * (counted[p] - mb), sc += (a - ma) * (counted[p] - mb);
    }
    CAPTURE(said);
    CAPTURE(seen);
    CHECK(said == doctest::Approx(seen).epsilon(0.15));
    CHECK(sc / std::sqrt(ss * cc) > 0.9);
    CHECK(n.a_year[0] == doctest::Approx(born / static_cast<double>(kYears)).epsilon(0.1));
    // The ordinary weather and the great fronts.
    double sorts[storms::kKinds] = {};
    for (int64_t k = 0; k < 73 * 8; ++k)
        for (const storms::Storm &s : list(r->batch(20000 + k))) sorts[static_cast<int>(s.kind)] += 1.0 / 8;
    for (int64_t k = 0; k < 4 * 8; ++k)
        for (const storms::Storm &s : list(r->season(8000 + k)))
            if (s.kind == Kind::Front) sorts[1] += 1.0 / 8;
    for (int kind = 1; kind < storms::kKinds; ++kind) CHECK(n.a_year[kind] == doctest::Approx(sorts[kind]).epsilon(0.2));
    for (const std::vector<float> *f : {&n.births, &n.passes, &n.severe, &n.fronts, &n.thunder})
        CHECK(*std::max_element(f->begin(), f->end()) > 0.0f);
    for (size_t i = 0; i < n.passes.size(); ++i) {
        CHECK_MESSAGE(n.passes[i] <= 1.0f, i);
        CHECK_MESSAGE(n.severe[i] <= n.passes[i] + 1e-4f, i);
    }
}

TEST_CASE("storms: many threads may ask one planet for its rains while its cache turns over") {
    const auto once = regime_of(1), shared = regime_of(1, nullptr, true);
    const int kSeasonsAsked = 96;  // four times what the cache keeps, so it lets go of seasons all the while
    std::vector<double> alone(kSeasonsAsked, 0.0);
    for (int k = 0; k < kSeasonsAsked; ++k)
        for (const float mm : *once->storm_rain(k)) alone[static_cast<size_t>(k)] += mm;
    for (int round = 0; round < 6; ++round) {
        std::vector<double> together(kSeasonsAsked, 0.0);
        std::vector<std::thread> threads;
        for (int t = 0; t < 6; ++t)
            threads.emplace_back([&, t] {
                for (int k = t; k < kSeasonsAsked; k += 6) {
                    const auto rain = shared->storm_rain(k);
                    for (const float mm : *rain) together[static_cast<size_t>(k)] += mm;
                    shared->season(kSeasonsAsked - k);
                }
            });
        for (std::thread &t : threads) t.join();
        CHECK(together == alone);
    }
}

TEST_CASE("storms: a sky held clear parts the storm over it, and only there") {
    storms::Now storm;
    storm.kind = Kind::Cyclone;
    storm.at = normalize(Vec3{1.0, 0.0, 0.3});
    storm.strength = 1.0f, storm.radius_km = 1000.0f, storm.wind_ms = 50.0f, storm.rain_mm_h = 30.0f, storm.top = 1.0f, storm.lightning = 0.5f;
    storms::Now held;
    held.kind = static_cast<Kind>(storms::kCleared);
    held.spin = 0;
    held.at = normalize(storm.at + Vec3{0.0, 0.025, 0.0});  // in the thick of it, beside the eye
    held.strength = 1.0f, held.radius_km = 100.0f;
    const Vec3 away = normalize(storm.at - Vec3{0.0, 0.025, 0.0});
    const storms::Local before = storms::local({storm}, held.at, 6371.0), before_away = storms::local({storm}, away, 6371.0);
    REQUIRE(before.rain_mm_h > 1.0f);
    for (const auto &sky : {std::vector<storms::Now>{storm, held}, std::vector<storms::Now>{held, storm}}) {
        const storms::Local under = storms::local(sky, held.at, 6371.0), beside = storms::local(sky, away, 6371.0);
        CHECK(under.rain_mm_h == 0.0f);
        CHECK(under.cloud == 0.0f);
        CHECK(under.lightning == 0.0f);
        CHECK(under.wind_east == before.wind_east);  // the wind still blows
        CHECK(beside.rain_mm_h == before_away.rain_mm_h);
        CHECK(beside.cloud == before_away.cloud);
    }
}

TEST_CASE("storms: the sky's clock is the world's when time is slow and a sample when it is fast") {
    storms::ViewClock clock;
    const double days = 365.25, frame = 1.0 / 60.0;
    const double watch = storms::ViewClock::kWatchDays / days;
    double world = 12.0;
    clock.advance(frame, world, 0.0, days);
    CHECK(clock.years() == world);
    // Slow: it follows the world, which only tells of itself every third frame, and never leaps.
    const double slow = 0.5 * watch;
    double told = world, last = clock.years();
    for (int i = 1; i <= 600; ++i) {
        world += slow * frame;
        if (i % 3 == 0) told = world;
        clock.advance(frame, told, slow, days);
        CHECK(clock.live());
        CHECK(clock.years() - last >= -1e-12);
        CHECK(clock.years() - last <= 3.0 * slow * frame);
        last = clock.years();
    }
    CHECK(std::fabs(clock.years() - world) < 5.0 * slow * frame);
    // Fast: a sample advances by only a fiftieth of a storm day per second, including during fades.
    const double fast = 3.0;
    const double sample = 0.02 / days;
    int samples = 0;
    double shown = 1.0;
    for (int i = 0; i < 60 * 40; ++i) {
        world += fast * frame;
        const double leaving_before = clock.leaving();
        last = clock.years();
        clock.advance(frame, world, fast, days);
        CHECK(!clock.live());
        if (clock.shown() < shown) {
            ++samples;
            CHECK(std::fabs(clock.leaving() - last) <= 1.01 * watch * frame);
        } else {
            CHECK(clock.years() - last == doctest::Approx(sample * frame).epsilon(0.01));
            if (clock.shown() < 1.0)
                CHECK(clock.leaving() - leaving_before == doctest::Approx(sample * frame).epsilon(0.01));
        }
        shown = clock.shown();
    }
    CHECK(samples == 2);
    // Paused: a fade back to the world's own moment.
    clock.advance(frame, world, 0.0, days);
    CHECK(clock.live());
    CHECK(clock.years() == world);
    CHECK(clock.shown() < 1.0);
    CHECK_FALSE(clock.resample(world));
    for (int i = 0; i < 200; ++i) clock.advance(frame, world, 0.0, days);
    CHECK(clock.shown() == 1.0);
    CHECK(clock.years() == world);
    CHECK(clock.resample(world));
}

TEST_CASE("storms: what planets make (diagnostic)" * doctest::skip()) {
    const World worlds[] = {{"earth 1", 1, nullptr},     {"earth 2", 2, nullptr},   {"earth 3", 3, nullptr},
                            {"earth 22", 22, nullptr},   {"8 h day", 1, fast_spin}, {"400 h day", 1, slow_spin},
                            {"locked", 1, locked_world}, {"no tilt", 1, upright},   {"tilt 75", 1, on_its_side},
                            {"cold", 1, cold_world},     {"hot", 1, hot_world},     {"dry", 1, dry_world}};
    for (const World &w : worlds) report(w.name, *regime_of(w.seed, w.edit));
}

TEST_CASE("storms: timings (diagnostic)" * doctest::skip()) {
    for (const uint64_t seed : {1, 2, 3, 22}) {
        regime_of(seed);
        WorldConfig cfg;
        cfg.seed = seed;
        cfg.use_presets = true;
        cfg.grid_level = 6;
        cfg.climate_level = 4;
        cfg.presets = PresetChoice::earth_like();
        Simulation sim;
        std::string error;
        REQUIRE(sim.create(cfg, error));
        auto job = sim.storm_job();
        auto t = std::chrono::steady_clock::now();
        const auto r = job.run();
        const double whole = ms_since(t);
        t = std::chrono::steady_clock::now();
        const Orbit o(job.params);
        (void)storms::Regime::make(*job.climate, o, job.params, seed, 0.0);
        const double make_ms = ms_since(t);
        t = std::chrono::steady_clock::now();
        for (int64_t k = 0; k < 40; ++k) (void)r->season(k);
        const double season_ms = ms_since(t) / 40;
        std::vector<storms::Now> now;
        r->now(2.3, now);
        t = std::chrono::steady_clock::now();
        for (int i = 0; i < 2000; ++i) r->now(2.3 + i * 1e-7, now);
        const double now_ms = ms_since(t) / 2000;
        for (int64_t k = 99; k < 120; ++k) (void)r->season(k);
        t = std::chrono::steady_clock::now();
        for (int64_t k = 100; k < 120; ++k) (void)r->storm_rain(k);
        const double rain_ms = ms_since(t) / 20;
        t = std::chrono::steady_clock::now();
        for (int64_t k = 1000; k < 1050; ++k) (void)r->batch(k);
        const double batch_ms = ms_since(t) / 50;
        t = std::chrono::steady_clock::now();
        const auto &norm = r->normals();
        const double norm_ms = ms_since(t);
        std::printf("seed %llu: make %.0f ms (freeze and make %.0f), season %.3f, now %.4f (%zu alive), rain %.3f, batch %.3f, normals %.0f ms (%d years), most storm rain %.0f mm\n",
                    static_cast<unsigned long long>(seed), make_ms, whole, season_ms, now_ms, now.size(), rain_ms, batch_ms, norm_ms,
                    norm.years, *std::max_element(norm.storm_rain_mm.begin(), norm.storm_rain_mm.end()));
    }
}

// A whole world to look at, at the game's own size, saved paused: STORM_WORLD (the path to write), STORM_SEED,
// STORM_YEARS (years of history). For the capture tools.
TEST_CASE("storms: write a world to look at (diagnostic)" * doctest::skip()) {
    const char *path = std::getenv("STORM_WORLD"), *seed = std::getenv("STORM_SEED"), *years = std::getenv("STORM_YEARS");
    if (!path) return;
    WorldConfig cfg;
    cfg.seed = seed ? std::strtoull(seed, nullptr, 10) : 1;
    cfg.use_presets = true;
    cfg.presets = PresetChoice::earth_like();
    Simulation sim;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    const double until = years ? std::atof(years) : 0.0;
    sim.apply(Command::playtest(PlaytestAid::Uncapped, true));
    sim.apply(Command::playtest(PlaytestAid::NoStops, true));
    for (int guard = 0; sim.era_years() < until && guard < 2000000; ++guard) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        if (sim.speed_index() != society::kLastSpeedIndex) sim.apply(Command::set_speed(society::kLastSpeedIndex));
        sim.step();
    }
    if (!sim.paused()) sim.apply(Command::set_paused(true));
    const std::vector<uint8_t> bytes = sim.save();
    std::FILE *f = std::fopen(path, "wb");
    REQUIRE(static_cast<bool>(f));
    CHECK(std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size());
    std::fclose(f);
    std::printf("wrote %s: seed %llu, year %.1f, %zu places\n", path, static_cast<unsigned long long>(cfg.seed), sim.era_years(),
                sim.society().groups.size());
}

// Tracks and maps of some contrasting planets for tools/storm-maps.py: STORM_MAPS is the folder to write to.
TEST_CASE("storms: write maps (diagnostic)" * doctest::skip()) {
    const char *dir = std::getenv("STORM_MAPS");
    if (!dir) return;
    const World worlds[] = {{"earth-seed1", 1, nullptr}, {"earth-seed22", 22, nullptr},  {"fast-8h", 1, fast_spin},
                            {"slow-400h", 1, slow_spin}, {"locked", 1, locked_world},    {"tilt-75", 1, on_its_side}};
    for (const World &w : worlds) {
        const auto r = regime_of(w.seed, w.edit);
        const auto &n = r->normals();
        std::FILE *f = std::fopen((std::string(dir) + "/" + w.name + ".txt").c_str(), "w");
        REQUIRE(static_cast<bool>(f));
        std::fprintf(f, "grid %d %d\n", storms::kLon, storms::kLat);
        const auto field = [&](const char *name, const float *v) {
            std::fprintf(f, "field %s", name);
            for (int c = 0; c < storms::kCells; ++c) std::fprintf(f, " %.4g", v[c]);
            std::fprintf(f, "\n");
        };
        field("land", r->land.data());
        for (int s = 0; s < storms::kSeasons; ++s) {
            const size_t base = static_cast<size_t>(s) * storms::kCells;
            field(("passes" + std::to_string(s)).c_str(), &n.passes[base]);
            field(("fronts" + std::to_string(s)).c_str(), &n.fronts[base]);
            field(("thunder" + std::to_string(s)).c_str(), &n.thunder[base]);
        }
        const auto track = [&](const storms::Storm &s, const char *set) {
            std::fprintf(f, "track %s %d %.1f", set, static_cast<int>(s.kind), s.peak_ms);
            for (const storms::Node &p : s.track)
                std::fprintf(f, " %.2f %.2f %.1f", lat_of(p.at), std::atan2(p.at.y, p.at.x) * 180.0 / kPi, p.wind_ms);
            std::fprintf(f, "\n");
        };
        for (int64_t k = 0; k < 4; ++k)
            for (const storms::Storm &s : list(r->season(k))) track(s, "great");
        // Every system alive at one moment, late in the northern summer.
        std::vector<storms::Now> now;
        r->now(0.68, now);
        for (const storms::Now &s : now)
            std::fprintf(f, "now %d %.2f %.2f %.0f %.2f %d\n", static_cast<int>(s.kind), lat_of(s.at), std::atan2(s.at.y, s.at.x) * 180.0 / kPi,
                         s.radius_km, s.strength, s.spin);
        std::fclose(f);
    }
}
