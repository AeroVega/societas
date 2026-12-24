#include "societas/sim/ages.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#include "societas/planet/planet.h"
#include "societas/sim/simulation.h"
#include "societas/util/check.h"
#include "societas/util/rng.h"

namespace societas {

namespace {

std::string fmt(const char *format, double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), format, v);
    return buf;
}
std::string percent(double v) { return fmt("%.0f", 100.0 * v) + "%"; }

double seeded(uint64_t seed, uint64_t what) {
    uint64_t s = hash64(seed ^ (what * 0x9E6C63D0876A9A47ull));
    return static_cast<double>(splitmix64(s) >> 11) * (1.0 / 9007199254740992.0);
}

// The land as life meets it, per climate cell.
struct Land {
    const HexGrid *grid = nullptr;
    double radius_km = 0.0;
    std::vector<uint8_t> land, ice;
    std::vector<float> food, temp_c, rain_mm;
    double area = 0.0;      // steradians
    double growth = 0.0;    // food times area, over all land
    double ice_share = 0.0;
    double rain_mean_mm = 0.0;  // a year, over all land
};

Land read_land(const Climate &cl, double radius_km) {
    Land f;
    const HexGrid &g = cl.coarse();
    const int n = g.cell_count();
    f.grid = &g;
    f.radius_km = radius_km;
    f.land.assign(n, 0);
    f.ice.assign(n, 0);
    f.food.assign(n, 0.0f);
    f.temp_c.assign(n, 0.0f);
    f.rain_mm.assign(n, 0.0f);
    double iced = 0.0;
    for (int c = 0; c < n; ++c) {
        f.land[c] = cl.land_share()[c] >= 0.5f;
        f.temp_c[c] = f.land[c] ? cl.annual_land_temperature()[c] : cl.annual_ocean_temperature()[c];
        f.rain_mm[c] = static_cast<float>(cl.annual_precipitation()[c] * constants::kDaysPerYear);
        if (!f.land[c]) {
            f.ice[c] = cl.sea_ice()[c] > 0.5f;
            continue;
        }
        f.ice[c] = f.temp_c[c] < -10.0f;
        f.food[c] = static_cast<float>(food_index(f.temp_c[c], f.rain_mm[c]));
        f.area += g.area(c);
        f.growth += f.food[c] * g.area(c);
        f.rain_mean_mm += f.rain_mm[c] * g.area(c);
        if (f.ice[c]) iced += g.area(c);
    }
    f.ice_share = f.area > 0.0 ? iced / f.area : 0.0;
    if (f.area > 0.0) f.rain_mean_mm /= f.area;
    return f;
}

double km_between(const Vec3 &a, const Vec3 &b, double radius_km) { return angle_between(a, b) * radius_km; }

Vec3 along(const Vec3 &from, const Vec3 &heading, double angle) { return normalize(from * std::cos(angle) + heading * std::sin(angle)); }

Vec3 heading_at(const Vec3 &at, double turn) {
    Vec3 east = cross(Vec3{0.0, 0.0, 1.0}, at);
    if (length(east) < 1e-9) east = Vec3{1.0, 0.0, 0.0};
    east = normalize(east);
    const Vec3 north = cross(at, east);
    return east * std::cos(turn) + north * std::sin(turn);
}

// The biome of a display cell by its own height, as the globe classifies it.
int biome_at(const Simulation &sim, int cell, double *food = nullptr) {
    const double above = sim.elevation()[cell] - sim.params().ocean_level_m;
    if (above <= 0.0) {
        if (food) *food = 0.0;
        return kBiomeOcean;
    }
    double t = 0.0, mm = 0.0;
    sim.climate().annual_land_at(cell, above, t, mm);
    if (food) *food = food_index(t, mm);
    return land_biome(t, mm);
}

// The point of the coast nearest a place: a land cell with the sea beside it.
struct Shore {
    int land = -1, sea = -1;
};
Shore nearest_shore(const Simulation &sim, const Vec3 &at) {
    const HexGrid &g = sim.grid();
    const auto &elev = sim.elevation();
    const double level = sim.params().ocean_level_m;
    Shore best;
    double near = std::numeric_limits<double>::infinity();
    for (int c = 0; c < g.cell_count(); ++c) {
        if (elev[c] <= level || elev[c] > level + 400.0) continue;
        const double d = 1.0 - dot(g.center(c), at);
        if (d >= near) continue;
        int sea = -1;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const int m = g.neighbor(e);
            if (elev[m] <= level && (sea < 0 || elev[m] < elev[sea])) sea = m;
        }
        if (sea < 0) continue;
        near = d;
        best = {c, sea};
    }
    return best;
}

// --- Where the world takes root -------------------------------------------------

struct Flight {
    Vec3 from, mid, to;
    int habitat = kBiomeGrassland;
    double arrival = 0.0;  // when life has reached the whole of it, years
    double score = -1.0;
    bool found() const { return score >= 0.0; }
};

double habitat_worth(int biome) {
    switch (biome) {
        case kBiomeTemperateForest:
        case kBiomeTemperateRainforest:
        case kBiomeTropicalRainforest:
        case kBiomeSeasonalForest: return 1.0;
        case kBiomeBorealForest: return 0.9;
        case kBiomeSavanna: return 0.62;
        case kBiomeGrassland: return 0.5;
        case kBiomeShrubland: return 0.38;
        case kBiomeTundra: return 0.25;
        default: return 0.0;
    }
}

// The finest unbroken stretch of the world's best habitat, eight hundred
// kilometres long, that life has reached in time: with some relief to fly
// over, near where life landed rather than far, and over a coast if it can be.
// `was`: the stretch foreseen before the player changed the land, which stays the
// one unless another is now clearly finer (`kept`: how it compares, and against
// what share of the best it is held).
Flight find_flight(const Simulation &sim, const Land &f, const std::vector<float> &arrival_myr, const Vec3 &landing, double latest,
                   const Chapter *was, double &kept_share) {
    const HexGrid &g = *f.grid, &fine = sim.grid();
    const double level = sim.params().ocean_level_m, radius = f.radius_km;
    const auto &elev = sim.elevation();
    std::vector<std::pair<double, int>> order;
    for (int c = 0; c < g.cell_count(); ++c) {
        if (!f.land[c] || f.food[c] < 0.02f || arrival_myr[c] * 1e6 + ages::kGreenYears > latest) continue;
        const double far = km_between(g.center(c), landing, radius);
        order.push_back({-(0.15 + f.food[c]) * (0.3 + habitat_worth(land_biome(f.temp_c[c], f.rain_mm[c]))) / (1.0 + far / 9000.0), c});
    }
    std::sort(order.begin(), order.end());
    if (order.size() > 160) order.resize(160);
    constexpr int kHeadings = 16, kSamples = 17;
    const double length = std::min(800.0 / radius, 0.35);
    const auto fly = [&](const Vec3 &centre, const Vec3 &way) {
        Flight flight;
        double worth = 0.0, low = 1e9, high = -1e9, arrives = 0.0;
        int wet = 0, start_wet = 0;
        for (int k = 0; k < kSamples; ++k) {
            const Vec3 at = along(centre, way, length * (static_cast<double>(k) / (kSamples - 1) - 0.5));
            const int c = fine.cell_at(at);
            if (elev[c] <= level) {
                ++wet;
                if (k < 3) ++start_wet;
                continue;
            }
            double food = 0.0;
            worth += habitat_worth(biome_at(sim, c, &food)) * (0.45 + 0.55 * std::min(1.0, food / 0.5));
            low = std::min(low, elev[c] - level);
            high = std::max(high, elev[c] - level);
            arrives = std::max(arrives, static_cast<double>(arrival_myr[g.cell_at(at)]) * 1e6);
        }
        // Open water anywhere but under the start breaks the flight.
        if (wet - start_wet > 2 || arrives + ages::kGreenYears > latest) return flight;
        const double relief = std::clamp((high - low) / 1400.0, 0.0, 1.0), wall = std::clamp((high - 3000.0) / 2000.0, 0.0, 1.0);
        const double near = 1.0 / (1.0 + km_between(centre, landing, radius) / 12000.0);
        flight.score = (worth / kSamples) * (0.8 + 0.2 * relief) * (1.0 - 0.5 * wall) * near *
                       (start_wet > 0 && start_wet < 3 ? 1.12 : 1.0);
        flight.from = along(centre, way, -0.5 * length);
        flight.mid = centre;
        flight.to = along(centre, way, 0.5 * length);
        flight.arrival = arrives;
        return flight;
    };
    Flight best;
    for (const auto &entry : order) {
        const Vec3 centre = g.center(entry.second);
        for (int h = 0; h < kHeadings; ++h) {
            const Flight flight = fly(centre, heading_at(centre, kTwoPi * h / kHeadings));
            if (flight.score > best.score) best = flight;
        }
    }
    bool kept = false;
    if (was) {
        const Flight flight = fly(was->place, normalize(was->to - was->place * dot(was->to, was->place)));
        const double least = ages::kKeepsPlace * kept_share;
        kept_share = flight.found() && best.found() ? flight.score / best.score : 0.0;
        kept = flight.found() && kept_share >= least;
        if (kept) best = flight;
    }
    if (best.found()) {
        // What it is a flight over: the habitat most of it crosses.
        std::vector<int> count(kBiomeCount, 0);
        for (int k = 0; k < 33; ++k) {
            const Vec3 at = normalize(best.from * (1.0 - k / 32.0) + best.to * (k / 32.0));
            const int b = biome_at(sim, fine.cell_at(at));
            if (habitat_worth(b) > 0.0) ++count[b];
        }
        if (kept && was->habitat >= 0 && was->habitat < kBiomeCount) count[was->habitat] = static_cast<int>(count[was->habitat] / ages::kKeepsPlace) + 1;
        best.habitat = static_cast<int>(std::max_element(count.begin(), count.end()) - count.begin());
        if (count[best.habitat] == 0) best.habitat = kBiomeColdDesert;
    }
    return best;
}

const char *root_title(int habitat) {
    switch (habitat) {
        case kBiomeTemperateForest:
        case kBiomeTemperateRainforest: return "The first forests";
        case kBiomeSeasonalForest:
        case kBiomeTropicalRainforest: return "Forests under a warm rain";
        case kBiomeBorealForest: return "Dark forests of the cold";
        case kBiomeSavanna: return "Trees among the grass";
        case kBiomeGrassland: return "The land turns to grass";
        case kBiomeShrubland: return "Scrub on dry ground";
        case kBiomeTundra: return "A thin green line";
        default: return "Life holds on at the edges";
    }
}
const char *habitat_words(int habitat) {
    switch (habitat) {
        case kBiomeTemperateForest: return "temperate forest";
        case kBiomeTemperateRainforest: return "rainforest in a cool, wet air";
        case kBiomeSeasonalForest: return "forest that rests in the dry season";
        case kBiomeTropicalRainforest: return "tropical rainforest";
        case kBiomeBorealForest: return "boreal forest";
        case kBiomeSavanna: return "savanna";
        case kBiomeGrassland: return "open grassland";
        case kBiomeShrubland: return "dry scrub";
        case kBiomeTundra: return "tundra";
        default: return "sparse, hardy growth";
    }
}

// --- A world under pressure -------------------------------------------------------

// The planet's climate under other air, or another tilt, on a copy.
struct Trial {
    PressureKind kind = PressureKind::None;
    double co2_bar = 0.0, years = 0.0, mean_c = 0.0, loss = 0.0;
    Land land;
};

class Rehearsal {
public:
    // Where the player's influences on the climate count: on the land before the hard age, and through it.
    Rehearsal(const Simulation &sim, double oxygen_bar, bool on_the_land, bool through_it) : sim_(sim), base_(sim.climate()), air_(sim.atmosphere()) {
        const int o2 = gas_index("oxygen");
        if (o2 >= 0) air_.partial_bar[o2] = oxygen_bar;
        co2_ = gas_index("carbon_dioxide");
        if (through_it) held_ = base_.regional();
        // Where they have faded, the ground's own colour stays.
        if (!on_the_land && !sim.craft().influences.empty()) {
            Craft ground = sim.craft();
            ground.influences.clear();
            base_.set_regional(ground.regional() ? regional_climate(ground, base_, sim.params().radius_km, sim.time_years(),
                                                                    ground_albedo(ground, base_), base_.annual_insolation(sim.orbit()))
                                                 : Climate::Regional{});
        }
        run(base_, air_, sim.orbit(), sim.time_years(), ages::kSettleSteps);
        before_ = read_land(base_, sim.params().radius_km);
        mean_c_ = base_.global_annual_mean_temperature();
    }
    const Land &before() const { return before_; }
    double mean_c() const { return mean_c_; }
    double co2_bar() const { return air_.partial_bar[co2_]; }

    // The air once the land's plants weather `faster` times as much rock.
    double drawn_down(double faster) const {
        Climate scratch(base_);
        AtmosphereState air = air_;
        const Orbit o = sim_.orbit();
        AtmosphereInputs in;
        in.escape_velocity_kms = sim_.physics().escape_velocity_kms;
        in.relative_sunlight = o.orbit_mean_flux() / constants::kSolarConstant;
        in.volcanism = 1.0 / faster;  // the same balance as weathering that much faster
        for (int i = 0; i < 14; ++i) {
            in.mean_temperature_c = scratch.global_annual_mean_temperature();
            step_atmosphere(air, in, 3.0e5);
            run(scratch, air, o, sim_.time_years(), 1);
        }
        return std::max(air.partial_bar[co2_], std::min(co2_bar(), ages::kMinCo2Bar));
    }

    Trial under(PressureKind kind, double co2_bar, double years) const {
        Trial t;
        t.kind = kind;
        t.years = years;
        Climate scratch(base_);
        // A planet pushed too far would run away: the push is eased until it stays a hardship.
        for (int attempt = 0; attempt < 5; ++attempt) {
            if (attempt > 0) scratch = Climate(base_);
            if (!held_.land_wm2.empty()) scratch.set_regional(held_);
            AtmosphereState air = air_;
            air.partial_bar[co2_] = co2_bar;
            run(scratch, air, sim_.orbit_at(years), years, ages::kPressureSteps);
            const FateReading r = assess_fate(scratch.global_annual_mean_temperature(), scratch.liquid_ocean_share(), co2_bar, 0.0);
            if (r.stage < FateStage::Alarm && scratch.liquid_ocean_share() > 0.45) break;
            co2_bar = std::sqrt(co2_bar * this->co2_bar());
        }
        t.co2_bar = co2_bar;
        t.mean_c = scratch.global_annual_mean_temperature();
        t.land = read_land(scratch, sim_.params().radius_km);
        double lost = 0.0;
        const HexGrid &g = *before_.grid;
        for (int c = 0; c < g.cell_count(); ++c)
            if (before_.land[c]) lost += std::max(0.0f, before_.food[c] - t.land.food[c]) * g.area(c);
        t.loss = before_.growth > 0.0 ? lost / before_.growth : 0.0;
        return t;
    }

private:
    static void run(Climate &climate, const AtmosphereState &air, const Orbit &orbit, double years, int steps) {
        for (int i = 0; i < steps; ++i) {
            ClimateDrivers d;
            d.orbit = &orbit;
            d.greenhouse = compute_greenhouse(air);
            d.greenhouse.forcing_wm2 += fate::runaway_forcing_wm2(climate.global_annual_mean_temperature());
            d.rotation_hours = orbit.sidereal_day_years() * constants::kHoursPerYear;
            climate.step(years, ages::kStepYears, d, true);
        }
    }

    const Simulation &sim_;
    Climate base_;
    AtmosphereState air_;
    Climate::Regional held_;
    Land before_;
    int co2_ = 0;
    double mean_c_ = 0.0;
};

}  // namespace

double green_share(const Simulation &sim) {
    const Land f = read_land(sim.climate(), sim.params().radius_km);
    double green = 0.0;
    for (int c = 0; c < f.grid->cell_count(); ++c)
        if (f.food[c] >= 0.1f) green += f.grid->area(c);
    return f.area > 0.0 ? green / f.area : 0.0;
}

const char *chapter_id(ChapterKind kind) {
    static const char *const names[] = {"world", "first_life", "oxygen", "ashore", "roots", "pressure", "people"};
    return names[static_cast<int32_t>(kind)];
}

void plan_chapters(const Simulation &sim, EonPlan &plan, const std::vector<Chapter> *done, const std::vector<uint8_t> *done_survival,
                   const std::vector<Chapter> *was_ahead) {
    if (!plan.valid) return;
    EonHistory &h = plan.history;
    const HexGrid &fine = sim.grid();
    const auto &elev = sim.elevation();
    const double level = sim.params().ocean_level_m, radius = sim.params().radius_km;
    const uint64_t seed = sim.config().seed;
    h.chapters = done ? *done : std::vector<Chapter>{};
    h.survival = done_survival ? *done_survival : std::vector<uint8_t>{};
    const auto reached = [&](ChapterKind k) { return !h.chapters.empty() && h.chapters.back().kind >= k; };
    const auto of = [&](MilestoneKind k) -> const Milestone & { return h.milestones[static_cast<size_t>(k)]; };
    const auto from_milestone = [&](MilestoneKind m, ChapterKind k) {
        Chapter c;
        c.kind = k;
        c.years = of(m).years;
        c.place = c.from = c.to = of(m).place;
        c.planet_scale = of(m).planet_scale;
        c.title = of(m).title;
        c.where = of(m).where;
        c.cause = of(m).cause;
        return c;
    };
    const auto finish = [&](Chapter c) {
        if (!h.chapters.empty()) c.years = std::max(c.years, h.chapters.back().years);
        c.habitat = biome_at(sim, fine.cell_at(c.place));
        h.chapters.push_back(std::move(c));
    };

    if (!reached(ChapterKind::World)) {
        // The world as it was made, seen over its highest ground.
        Chapter c = from_milestone(MilestoneKind::World, ChapterKind::World);
        const int peak = static_cast<int>(std::max_element(elev.begin(), elev.end()) - elev.begin());
        c.place = c.to = fine.center(peak);
        const Shore s = nearest_shore(sim, c.place);
        c.from = s.sea >= 0 ? fine.center(s.sea) : of(MilestoneKind::World).place;
        finish(std::move(c));
    }
    if (!reached(ChapterKind::FirstLife)) {
        Chapter c = from_milestone(MilestoneKind::FirstLife, ChapterKind::FirstLife);
        c.detail = plan.first_life_cell >= 0 && plan.first_life_cell < static_cast<int>(sim.shores().fine.size()) &&
                           sim.shores().fine[plan.first_life_cell] ? 1 : 0;
        const Shore s = nearest_shore(sim, c.place);
        if (s.land >= 0) {
            // A shore cradle is the coast itself; a vent is reached from the nearest land.
            c.from = fine.center(s.land);
            if (c.detail == 1) {
                c.place = fine.center(s.land);
                c.to = fine.center(s.sea);
            }
        }
        finish(std::move(c));
    }
    if (!reached(ChapterKind::Oxygen)) {
        // The widest sunlit shallows, warm rather than cold, near the cradle rather than far.
        Chapter c = from_milestone(MilestoneKind::Oxygen, ChapterKind::Oxygen);
        const Climate &cl = sim.climate();
        const GridMapping &m = cl.mapping();
        double best = -1.0;
        for (int k = 0; k < cl.coarse().cell_count(); ++k) {
            if (h.arrival_myr[k] * 1e6 > c.years + 0.5 * eon::kSeaWaveYears) continue;
            int shallow = -1;
            double shelf = 0.0;
            for (int e = m.child_begin(k); e < m.child_end(k); ++e) {
                const int f = m.child(e);
                const double depth = level - elev[f];
                if (depth <= 0.0 || depth > eon::kShelfDepthM) continue;
                shelf += 1.0;
                if (shallow < 0 || std::fabs(depth - 40.0) < std::fabs(level - elev[shallow] - 40.0)) shallow = f;
            }
            if (shallow < 0) continue;
            const double warm = std::clamp((cl.annual_ocean_temperature()[k] + 2.0) / 24.0, 0.05, 1.0);
            const double score = (0.5 + shelf) * warm / (1.0 + km_between(fine.center(shallow), of(MilestoneKind::FirstLife).place, radius) / 5000.0);
            if (score <= best) continue;
            best = score;
            c.place = c.to = fine.center(shallow);
        }
        c.from = of(MilestoneKind::FirstLife).place;
        finish(std::move(c));
    }
    if (!reached(ChapterKind::LifeAshore)) {
        Chapter c = from_milestone(MilestoneKind::LifeAshore, ChapterKind::LifeAshore);
        const Shore s = nearest_shore(sim, c.place);
        if (s.land >= 0) {
            c.place = fine.center(s.land);
            c.from = fine.center(s.sea);
            // Inland, away from the sea.
            c.to = normalize(c.place * 2.0 - c.from);
        }
        finish(std::move(c));
    }

    // What the planet's own climate does to all this, run on copies of it.
    // An influence holds through the age after the chapter it was laid at (Simulation::under_influence).
    const bool hard_next = done && h.chapters.back().kind == ChapterKind::TakesRoot;
    const Rehearsal rehearsal(sim, plan.oxygen_bar, done && !hard_next, hard_next);
    const Land &land = rehearsal.before();
    const HexGrid &g = *land.grid;
    const double t_end = plan.end_years;
    // What lay ahead before the player changed the land.
    const auto foreseen = [&](ChapterKind k) -> const Chapter * {
        if (!done) return nullptr;
        for (const Chapter &c : was_ahead ? *was_ahead : sim.eon().chapters)
            if (c.kind == k) return &c;
        return nullptr;
    };
    if (!reached(ChapterKind::TakesRoot)) {
        const Chapter &ashore = h.chapters.back();
        const double soonest = std::max(ashore.years, done && !done->empty() ? done->back().years : 0.0) + ages::kGreenYears;
        const double latest = std::max(soonest, t_end - ages::kMinRootsGap);
        Chapter c;
        c.kind = ChapterKind::TakesRoot;
        plan.kept.roots = sim.ages().drift.roots;
        const Flight flight = find_flight(sim, land, h.arrival_myr, ashore.place, latest, foreseen(ChapterKind::TakesRoot), plan.kept.roots);
        // Half the land that can turn green has, unless the flight's own land comes later.
        std::vector<std::pair<float, double>> waves;
        double greenable = 0.0;
        for (int k = 0; k < g.cell_count(); ++k)
            if (land.food[k] >= 0.1f) {
                waves.push_back({h.arrival_myr[k], g.area(k)});
                greenable += g.area(k);
            }
        std::sort(waves.begin(), waves.end());
        double seen = 0.0, half = ashore.years;
        for (const auto &w : waves) {
            seen += w.second;
            half = w.first * 1e6;
            if (seen >= 0.5 * greenable) break;
        }
        c.years = std::clamp(std::max(half, flight.found() ? flight.arrival : 0.0) + ages::kGreenYears, soonest, latest);
        double green = 0.0;
        for (const auto &w : waves)
            if (w.first * 1e6 <= c.years) green += w.second;
        c.share = land.area > 0.0 ? green / land.area : 0.0;
        if (flight.found()) {
            c.from = flight.from;
            c.place = flight.mid;
            c.to = flight.to;
        } else {
            c.from = ashore.from;
            c.place = ashore.place;
            c.to = ashore.to;
        }
        const int habitat = flight.found() ? flight.habitat : static_cast<int>(kBiomeColdDesert);
        c.title = root_title(habitat);
        c.where = std::string(habitat_words(habitat)) + " at " + place_text(c.place);
        const int cell = fine.cell_at(c.place);
        double t = 0.0, mm = 0.0;
        sim.climate().annual_land_at(cell, std::max(0.0, elev[cell] - level), t, mm);
        c.cause = years_text(c.years - of(MilestoneKind::LifeAshore).years) + " after life came ashore, " + percent(c.share) +
                  " of the land is green. Here, with " + thousands(mm) + " mm of rain and " + fmt("%.0f", t) + " °C a year, it has become " +
                  habitat_words(habitat) + ".";
        finish(std::move(c));
        h.chapters.back().habitat = habitat;
    }
    if (!reached(ChapterKind::Pressure) && t_end - h.chapters.back().years > ages::kMinPressureGap * 1.2) {
        const double begin = h.chapters.back().years, room = t_end - ages::kMinPressureGap - begin;
        const double share = 0.55 + 0.35 * seeded(seed, 71);
        double when = begin + room * share;
        // It stays at the moment foreseen while that still fits: under a wandering tilt a few hundred
        // thousand years more or less are another climate, and no doing of the player's.
        if (const Chapter *green = foreseen(ChapterKind::TakesRoot), *people = foreseen(ChapterKind::ToolUsers); green && people) {
            const double then = green->years + (people->years - ages::kMinPressureGap - green->years) * share;
            if (then > begin + 0.3 * room && then < begin + room) when = then;
        }
        std::vector<Trial> trials;
        const double greened = std::clamp(land.area > 0.0 ? land.growth / land.area / 0.6 : 0.0, 0.0, 1.0);
        trials.push_back(rehearsal.under(PressureKind::Ice, rehearsal.drawn_down(1.0 + ages::kPlantWeathering * greened), when));
        // The tilt at the farthest it strays, near the same moment.
        {
            double stray = 0.0, at = when;
            for (int k = -40; k <= 40; ++k) {
                const double y = when + k * 2.0e5, d = std::fabs(sim.tilt_wander_at(y));
                if (y > begin && y < begin + room && d > stray) {
                    stray = d;
                    at = y;
                }
            }
            if (stray >= ages::kMinTiltSwing) trials.push_back(rehearsal.under(PressureKind::Tilt, rehearsal.co2_bar(), at));
        }
        const Trial *worst = nullptr;
        double weight = 0.0;
        const Chapter *was = foreseen(ChapterKind::Pressure);
        // How far past its bounds a hardship must go: less for the one foreseen, more for another.
        const auto bound = [&](PressureKind k) {
            if (!done) return 1.0;
            return was && was->detail == static_cast<int32_t>(k) ? 1.0 / ages::kKeepsHardship : ages::kKeepsHardship;
        };
        for (Trial &t : trials) {
            // Cold alone is no ice age: the ice has to come. Where it does not, cool
            // air that carries less rain can cost as much.
            if (t.kind == PressureKind::Ice &&
                (t.land.ice_share < 0.1 || t.land.ice_share - land.ice_share < ages::kPressureIce * bound(PressureKind::Ice))) {
                if (t.land.rain_mean_mm > (1.0 - ages::kPressureDrought * bound(PressureKind::Drought)) * land.rain_mean_mm) continue;
                t.kind = PressureKind::Drought;
            }
            const double least = t.kind == PressureKind::Ice ? 0.5 * ages::kPressureLoss
                                 : t.kind == PressureKind::Tilt ? ages::kPressureTilt : ages::kPressureLoss;
            const double heavy = t.loss / bound(t.kind);
            if (heavy < least || heavy <= weight) continue;
            weight = heavy;
            worst = &t;
        }
        if (worst) {
            const Trial &t = *worst;
            Chapter c;
            c.kind = ChapterKind::Pressure;
            c.years = t.years;
            c.detail = static_cast<int32_t>(t.kind);
            c.amount = t.co2_bar;
            c.share = t.loss;
            c.ice_share = t.land.ice_share;
            h.survival.assign(static_cast<size_t>(g.cell_count()), 127);
            for (int k = 0; k < g.cell_count(); ++k) {
                double kept = 1.0;
                if (land.land[k] && land.food[k] > 0.02f) kept = std::clamp(t.land.food[k] / static_cast<double>(land.food[k]), 0.0, 1.0);
                h.survival[k] = static_cast<uint8_t>(std::lround(127.0 * kept)) | (t.land.ice[k] ? 128 : 0);
            }
            // From where it took the most, to where life held on.
            const auto around = [&](int k, auto &&value) {
                double sum = value(k);
                for (int e = g.neighbor_begin(k); e < g.neighbor_end(k); ++e) sum += value(g.neighbor(e));
                return sum;
            };
            int hurt = -1, refuge = -1;
            double most = 0.0, held = 0.0;
            const auto alive = [&](int k) { return land.land[k] && h.arrival_myr[k] * 1e6 <= c.years; };
            const auto lost = [&](int k) {
                return alive(k) ? around(k, [&](int m) { return alive(m) ? std::max(0.0f, land.food[m] - t.land.food[m]) : 0.0; }) : 0.0;
            };
            const auto holds = [&](int k, double most_km) {
                const double far = km_between(g.center(k), g.center(hurt), radius);
                if (!alive(k) || t.land.food[k] < 0.05f || far < 250.0 || far > most_km) return 0.0;
                return t.land.food[k] * std::min(1.0, t.land.food[k] / std::max(0.05, static_cast<double>(land.food[k]))) / (1.0 + far / 4000.0);
            };
            // Two far places can lose nearly as much: the ones foreseen stay while they are about the worst, and about the best.
            const bool same = was && was->detail == c.detail;
            const double least = ages::kKeepsPlace * sim.ages().drift.hardship;
            for (int k = 0; k < g.cell_count(); ++k)
                if (const double here = lost(k); here > most) {
                    most = here;
                    hurt = k;
                }
            if (same && hurt >= 0) {
                const int then = g.cell_at(was->from);
                plan.kept.hardship = lost(then) / most;
                if (plan.kept.hardship >= least) hurt = then;
            }
            for (const double most_km : {3500.0, kPi * radius}) {
                if (hurt < 0 || refuge >= 0) break;
                for (int k = 0; k < g.cell_count(); ++k)
                    if (const double here = holds(k, most_km); here > held) {
                        held = here;
                        refuge = k;
                    }
                if (!same || refuge < 0) continue;
                const int then = g.cell_at(was->place);
                const double share = holds(then, most_km) / held;
                plan.kept.hardship = std::min(plan.kept.hardship, share);
                if (share >= least) refuge = then;
            }
            if (hurt < 0) hurt = g.cell_at(h.chapters.back().place);
            if (refuge < 0) refuge = g.cell_at(h.chapters.back().place);
            const auto ground = [&](int k) {
                // The coarse cell's own low land, so that the view comes down on ground.
                const GridMapping &m = sim.climate().mapping();
                int best = -1;
                for (int e = m.child_begin(k); e < m.child_end(k); ++e)
                    if (elev[m.child(e)] > level && (best < 0 || elev[m.child(e)] < elev[best])) best = m.child(e);
                return best >= 0 ? fine.center(best) : g.center(k);
            };
            c.from = ground(hurt);
            c.place = c.to = ground(refuge);
            c.where = "from " + place_text(c.from) + " to a refuge at " + place_text(c.place);
            const double change = t.mean_c - rehearsal.mean_c();
            const std::string swing = fmt("%.0f", std::fabs(change)) + " °C";
            const std::string took = "Plants lost " + percent(t.loss) + " of their growth";
            const std::string soil = "Roots broke rock into soil, and the new soil drew carbon dioxide out of the air: from " +
                                     thousands(rehearsal.co2_bar() * 1e6) + " to " + thousands(t.co2_bar * 1e6) + " µbar. The planet cooled by " + swing;
            if (t.kind == PressureKind::Ice) {
                c.title = "The ice comes down";
                c.cause = soil + ". Ice covered " + percent(t.land.ice_share) + " of the land, up from " + percent(land.ice_share) + ". " + took +
                          ", and life drew back to the ground that stayed mild.";
            } else if (t.kind == PressureKind::Drought) {
                c.title = "The rains fall short";
                c.cause = soil + ", and cool air carries less water: rain over the land fell by " +
                          percent(1.0 - t.land.rain_mean_mm / std::max(1.0, land.rain_mean_mm)) + ". " + took +
                          ", and life drew back to the ground that was still watered.";
            } else {
                c.title = "The wandering sky";
                c.cause = std::string(sim.fate().has_moon() ? "The small moon could not hold the planet steady" : "With no moon to hold it, the planet tipped") +
                          ": its tilt strayed by " + fmt("%.0f", std::fabs(sim.tilt_wander_at(t.years))) + "°, and every climate belt moved with it. " + took +
                          ", and what lived had to follow the rain.";
            }
            finish(std::move(c));
        }
    }
    {
        Chapter c = from_milestone(MilestoneKind::ToolUsers, ChapterKind::ToolUsers);
        // They come out of the land that held through the last age.
        c.from = h.chapters.back().place;
        c.to = plan.species.plain;
        finish(std::move(c));
    }
}

// --- What the player may do -------------------------------------------------------

const char *age_tool_id(AgeTool tool) {
    static const char *const names[] = {"ground", "path", "area", "influence", "volcano", "impact", "endow", "ground_colour",
                                        "volcanic_age", "water", "air", "plates", "moon", "settings", "passing"};
    return names[static_cast<int32_t>(tool)];
}

namespace ages {

bool tool_of(const Command &c, AgeTool &tool) {
    switch (c.type) {
        case CommandType::Brush:
        case CommandType::BeginStroke:
        case CommandType::EndStroke:
        case CommandType::Sculpt: tool = AgeTool::Ground; return true;
        case CommandType::ShapePath: tool = AgeTool::Path; return true;
        case CommandType::ShapeArea: tool = AgeTool::Area; return true;
        case CommandType::Influence: tool = AgeTool::Influence; return true;
        case CommandType::RaiseVolcano: tool = AgeTool::Volcano; return true;
        case CommandType::Impact: tool = AgeTool::Impact; return true;
        case CommandType::Endow: tool = AgeTool::Endow; return true;
        case CommandType::GroundColour: tool = AgeTool::GroundColour; return true;
        case CommandType::PlanetWater: tool = AgeTool::Water; return true;
        case CommandType::Air: tool = AgeTool::Air; return true;
        case CommandType::Plates: tool = AgeTool::Plates; return true;
        case CommandType::SetParams:
        case CommandType::RenewNature:
        case CommandType::ChooseStart: tool = AgeTool::Settings; return true;
        case CommandType::Act:
            switch (static_cast<ActKind>(c.act)) {
                case ActKind::VolcanicAge: tool = AgeTool::VolcanicAge; break;
                case ActKind::Comet: tool = AgeTool::Water; break;
                case ActKind::MoonImpact: tool = AgeTool::Moon; break;
                case ActKind::Weathering:
                case ActKind::Outgas: tool = AgeTool::Air; break;
                default: tool = AgeTool::Passing; break;
            }
            return true;
        default: return false;
    }
}

ToolRule tool_rule(ChapterKind at, AgeTool tool) {
    ToolRule r;
    if (at == ChapterKind::World) {
        r.text = "The age of life has only just begun. The land can be shaped again once first life has come.";
        return r;
    }
    if (at == ChapterKind::ToolUsers) {
        r.text = "The first people are here, and the planet stays as it is.";
        return r;
    }
    const bool ashore = at >= ChapterKind::LifeAshore;
    switch (tool) {
        case AgeTool::Ground:
        case AgeTool::Path:
        case AgeTool::Area:
        case AgeTool::Endow:
        case AgeTool::GroundColour:
            r.allowed = true;
            if (ashore && tool != AgeTool::Endow && tool != AgeTool::GroundColour) r.text = "Ground that sinks under the sea takes the life on it.";
            break;
        case AgeTool::Influence:
            r.allowed = true;
            r.text = "It holds through the next age, and fades before the first people come.";
            break;
        case AgeTool::Volcano:
            r.allowed = true;
            r.text = "It will be fully grown when time moves on.";
            break;
        case AgeTool::Impact:
            r.allowed = true;
            r.limit = ashore ? 1 : 2;
            r.text = ashore ? "Only a strike the land can heal from: a larger one would end the life that stands on it."
                            : "Up to a regional strike: a larger one would end the life in the sea.";
            break;
        case AgeTool::VolcanicAge:
            r.allowed = !ashore;
            r.text = ashore ? "Three million years of lava would smother what lives on the land. A single volcano can still be raised."
                            : "It will have run its course when time moves on.";
            break;
        case AgeTool::Water:
            r.text = "The planet's water was set when the age of life began. Basins, straits and rivers can still move where it lies.";
            break;
        case AgeTool::Air:
            r.text = "The air is life's to make now: oxygen from the sea, carbon dioxide from the rock and the plants.";
            break;
        case AgeTool::Plates:
            r.text = "The plates were set when the age of life began. The ground can still be raised, sunk and opened by a volcano.";
            break;
        case AgeTool::Moon:
            r.text = "The blow that makes a moon would end the life that is here.";
            break;
        case AgeTool::Settings:
            r.text = "The planet's size, star, orbit, day and tilt were set when the age of life began.";
            break;
        case AgeTool::Passing:
            r.text = "Time moves by whole chapters here: weather and drift do their work between them.";
            break;
    }
    return r;
}

}  // namespace ages

// --- The journey itself ------------------------------------------------------------

// The planet as it stands becomes what the chapters ahead are worked out from.
void Simulation::capture_base() {
    AgesBase &b = ages_.base;
    b.years = time_years_;
    b.atmosphere_last = atmosphere_last_;
    b.ocean_level_m = params_.ocean_level_m;
    b.partial_bar = atmosphere_.partial_bar;
    ByteWriter w;
    climate_->save(w);
    climate_->save_circulation(w);
    b.climate = std::move(w.bytes());
    b.circulation_due = circulation_due_;
    b.fate = fate_;
    b.life = life_;
    b.influences = craft_.influences;
    b.dust_wm2 = craft_.dust_wm2;
    const auto &share = climate_->land_share();
    ages_.ground.resize(share.size());
    for (size_t c = 0; c < share.size(); ++c) ages_.ground[c] = share[c] >= 0.5f ? 1 : 0;
}

// Back to the base, on the land as it is now.
void Simulation::restore_base(bool refresh) {
    const AgesBase &b = ages_.base;
    time_years_ = b.years;
    time_carry_ = 0.0;
    atmosphere_last_ = b.atmosphere_last;
    params_.ocean_level_m = b.ocean_level_m;
    atmosphere_.partial_bar = b.partial_bar;
    fate_ = b.fate;
    life_ = b.life;
    craft_.influences = b.influences;
    craft_.dust_wm2 = b.dust_wm2;
    auto climate = std::make_unique<Climate>(grid_, climate_->coarse().level());
    climate->set_circulation(climate_->circulation());
    ByteReader r(b.climate.data(), b.climate.size());
    const bool ok = climate->load(r) && climate->load_circulation(r) && r.at_end();
    SOCIETAS_CHECK(ok, "the planet the ages are worked out from loads again");
    climate_ = std::move(climate);
    if (refresh) refresh_terrain_derived(false);
    circulation_due_ = b.circulation_due;
    ground_marked_ = true;
    if (refresh) {
        refresh_regional();
        read_fate();
    }
}

// What the sky held has long settled, and the player's influences have faded.
void Simulation::quiet_sky() {
    fate_.ages.clear();
    fate_.strikes.clear();
    fate_.impact_heat_wm2 = 0.0;
    craft_.dust_wm2 = 0.0;
    craft_.influences.clear();
    ++craft_serial_;
    refresh_regional();
    aerosols_.clear();
    aerosol_dt_ = 0.0;
}

void Simulation::settle_climate(int steps) {
    const Orbit o = orbit();
    for (int i = 0; i < steps; ++i) climate_->step(time_years_, ages::kStepYears, drivers(o), true);
}

void Simulation::keep_plan(EonPlan &plan, double commit_years) {
    ages_.oxygen_bar = plan.oxygen_bar;
    ages_.end_years = plan.end_years;
    ages_.first_life_years = plan.first_life_years;
    ages_.first_life_cell = plan.first_life_cell;
    ages_.species = std::move(plan.species);
    ages_.note = std::move(plan.note);
    eon_ = std::move(plan.history);
    eon_.commit_years = commit_years;
    bump_eon_serial();
}

// The commit: the planet's settings lock, and its history from here to the first
// tool users is planned (plan_eons and plan_chapters are pure).
bool Simulation::begin_ages() {
    if (era_ != Era::Worldbuilding) return false;
    settle();
    EonPlan plan = plan_eons(*this);
    if (!plan.valid) return false;
    plan_chapters(*this, plan);
    close_stroke();
    clear_undo();
    ages_ = AgesState{};
    capture_base();
    keep_plan(plan, time_years_);
    era_ = Era::Ages;
    paused_ = true;
    return true;
}

// The world as it stands when a chapter is complete, worked out from the base.
void Simulation::show_chapter(int index) {
    restore_base(false);
    const Chapter &chapter = eon_.chapters[static_cast<size_t>(index)];
    ages_.stage = index;
    ages_.edits = 0;
    ages_.settling = 0;
    ages_.checkpoint.clear();
    clear_undo();
    time_years_ = atmosphere_last_ = chapter.years;
    if (chapter.kind >= ChapterKind::FirstLife && !life_.present()) {
        life_.progress = 1.0;
        life_.first_life_years = ages_.first_life_years;
        life_.first_life_cell = ages_.first_life_cell;
    }
    if (chapter.kind >= ChapterKind::Oxygen) atmosphere_.partial_bar[gas_index("oxygen")] = ages_.oxygen_bar;
    quiet_sky();
    land_changed(0);
    settle();
    settle_climate(ages::kSettleSteps);
    if (chapter.kind == ChapterKind::Pressure) {
        // The hardship at its height: its air, its cold or heat, and the sea its ice has taken up.
        atmosphere_.partial_bar[gas_index("carbon_dioxide")] = chapter.amount;
        settle_climate(ages::kPressureSteps);
        update_fate(0.0, true);
        settle();
    }
    ages_.water_before_m = fate_.water_added_m;
    ++hardship_edit_;
    bump_eon_serial();
    update_life(0.0);
    read_fate();
}

// Time moves on from a chapter the player has shaped: what they began is
// finished, the climate settles round it, and everything still to come is planned
// again. What has happened stays. The plan is made as the first one was, from the
// planet at the commit on the land as it is now: so the land is all that differs,
// and a change that alters nothing leaves the future as it stood. False (and in
// words why) when no first people could follow from this land; the caller puts the
// chapter back as it was.
bool Simulation::close_chapter(std::string &reason) {
    close_stroke();
    if (ages_.edits == 0) return true;
    for (VolcanoSite &s : craft_.volcanoes) {
        const bool natural = s.source != static_cast<int32_t>(VolcanoSource::Player) && s.source != static_cast<int32_t>(VolcanoSource::Province);
        if (natural || !s.active() || s.built >= 1.0) continue;
        s.due = 1.0 - s.built;
        lay_lava(s);
        s.quiet_years = time_years_;
    }
    const bool first = !ages_.shaped;
    const std::vector<Influence> held = craft_.influences;
    replan_base();
    EonPlan plan = replan();
    const PlacesKept &kept = plan.kept;
    if (first && plan.valid && !ages_.checkpoint.empty() && std::min({kept.landing, kept.home, kept.roots, kept.hardship}) < ages::kKeepsPlace) {
        // A world committed while its climate was still finding its balance drifts
        // on by itself. What the untouched chapter would do too is not the player's
        // doing, and does not move what was to come.
        Simulation untouched;
        std::string error;
        if (untouched.load(ages_.checkpoint.data(), ages_.checkpoint.size(), error)) {
            untouched.replan_base();
            const PlacesKept drift = untouched.replan().kept;
            ages_.drift = {std::min(1.0, drift.landing), std::min(1.0, drift.home), std::min(1.0, drift.roots), std::min(1.0, drift.hardship)};
            plan = replan();
        }
    }
    if (!plan.valid) {
        reason = plan.reason;
        return false;
    }
    if (!held.empty()) under_influence(held, plan);
    ages_.drift = {};
    capture_base();
    keep_plan(plan, eon_.commit_years);
    ages_.edits = 0;
    ages_.settling = 0;
    ages_.checkpoint.clear();
    clear_undo();
    return true;
}

// What lies ahead of the chapter that stands, planned again from the planet as it is.
EonPlan Simulation::replan(const std::vector<Chapter> *was_ahead) const {
    EonPlan plan = plan_eons(*this);
    const std::vector<Chapter> done(eon_.chapters.begin(), eon_.chapters.begin() + ages_.stage + 1);
    plan_chapters(*this, plan, &done, done.back().kind >= ChapterKind::Pressure ? &eon_.survival : nullptr, was_ahead);
    return plan;
}

// What the player laid over the climate at a chapter holds through the age after it
// and no longer. So that age is planned under it, and the rest from how it left the
// world. (The first people never live under it: an age that ends with them stays as it was.)
void Simulation::under_influence(const std::vector<Influence> &held, EonPlan &plan) const {
    const std::vector<uint8_t> world = save();
    std::string error;
    Simulation during;
    if (!during.load(world.data(), world.size(), error)) return;
    during.ages_.drift = ages_.drift;
    during.craft_.influences = held;
    during.ground_marked_ = true;
    during.refresh_regional();
    const std::vector<Chapter> &foreseen = eon_.chapters;
    const size_t index = static_cast<size_t>(ages_.stage) + 1;
    // A hard age is met by the land as it was; the others by a land that has long lived under it.
    if (foreseen[index - 1].kind != ChapterKind::TakesRoot) during.settle_climate(ages::kEditSteps);
    EonPlan next = during.replan();
    if (!next.valid) return;
    std::vector<Chapter> &told = plan.history.chapters, &lived = next.history.chapters;
    if (lived[index].kind == ChapterKind::ToolUsers) {
        // Under it nothing stands between this age and the people.
        if (told[index].kind == ChapterKind::Pressure) {
            told.erase(told.begin() + static_cast<std::ptrdiff_t>(index));
            told[index].from = told[index - 1].place;
            plan.history.survival.clear();
        }
        return;
    }
    Simulation after;
    if (!after.load(world.data(), world.size(), error)) return;
    after.ages_.drift = ages_.drift;
    after.ages_.oxygen_bar = next.oxygen_bar;
    after.ages_.stage = static_cast<int32_t>(index);
    after.eon_ = std::move(next.history);
    // What lay beyond that age is still what was foreseen before.
    if (EonPlan rest = after.replan(&foreseen); rest.valid) plan = std::move(rest);
}

// The base again with the land the player has shaped, its climate settled round it.
void Simulation::replan_base() {
    const double water = fate_.water_added_m - ages_.water_before_m;
    const LifeState life = life_;
    restore_base(false);
    quiet_sky();
    life_ = life;
    fate_.water_added_m += water;
    ground_marked_ = true;
    refresh_regional();
    land_changed(0);
    settle();
    settle_climate(ages::kEditSteps);
    update_fate(0.0, true);
    settle();
    crust_follows();
    ages_.shaped = true;
}

void Simulation::advance_age(bool to_the_end) {
    close_stroke();
    ages_.refusal.clear();
    if (ages_.edits > 0) {
        const std::vector<uint8_t> before = save();
        std::string reason;
        if (!close_chapter(reason)) {
            rewind(before);
            ages_.refusal = reason;
            return;
        }
    }
    const int next = ages_.stage + 1;
    if (to_the_end || next + 1 >= static_cast<int>(eon_.chapters.size())) emerge();
    else show_chapter(next);
}

// Every change to this chapter taken back at once, whether or not the undo
// history still reaches that far.
void Simulation::restore_chapter() {
    const std::vector<uint8_t> world = ages_.checkpoint;
    rewind(world);
    clear_undo();
}

// While a chapter stands: the climate settles round what the player has changed,
// a step a tick, so the change is seen to arrive. (Going on works it out again
// from the base, so it never matters how much of this was watched.)
void Simulation::step_ages() {
    if (ages_.settling <= 0 || stroke_open_) return;
    refresh_regional();
    settle_climate(1);
    if (--ages_.settling == 0) {
        update_fate(0.0, true);
        ++hardship_edit_;
    }
    read_fate();
}

bool Simulation::age_allows(const Command &c, std::string &why) const {
    AgeTool tool;
    if (era_ != Era::Ages || !ages::tool_of(c, tool)) return true;
    const ToolRule rule = ages::tool_rule(eon_.chapters[static_cast<size_t>(ages_.stage)].kind, tool);
    bool ok = rule.allowed;
    if (ok && tool == AgeTool::Impact && length(c.brush.center) >= 1e-9) {
        Impactor body;
        body.kind = static_cast<ImpactorKind>(std::clamp<int32_t>(c.act, 0, kLastImpactorKind));
        body.diameter_km = std::clamp(c.brush.radius_km, impact::kMinDiameterKm, impact::kMaxDiameterKm);
        body.speed_kms = std::clamp(c.brush.strength, impact::kMinSpeedKms, impact::kMaxSpeedKms);
        body.angle_deg = std::clamp(c.level, impact::kMinAngleDeg, impact::kMaxAngleDeg);
        ok = plan_impact(body, normalize(c.brush.center)).severity <= rule.limit;
    }
    if (!ok) why = rule.text;
    return ok;
}

// --- The way ahead ----------------------------------------------------------------

namespace {

// The journey ahead, before and after the player's changes, told as differences.
std::vector<std::string> tell_changes(const std::vector<Chapter> &was, const AgesOutlook &now, int stage, double radius_km) {
    std::vector<std::string> out;
    const auto find = [stage](const std::vector<Chapter> &list, ChapterKind kind) -> const Chapter * {
        for (size_t i = static_cast<size_t>(stage) + 1; i < list.size(); ++i)
            if (list[i].kind == kind) return &list[i];
        return nullptr;
    };
    const auto moved = [&](const Chapter *a, const Chapter *b) { return a && b ? km_between(a->place, b->place, radius_km) : 0.0; };
    constexpr double kFarKm = 250.0;
    const Chapter *people = find(was, ChapterKind::ToolUsers), *people_now = find(now.chapters, ChapterKind::ToolUsers);
    if (const double far = moved(people, people_now); far > kFarKm)
        out.push_back("The first people will arise at " + place_text(people_now->place) + ", " + thousands(far) + " km from where they would have.");
    const Chapter *hard = find(was, ChapterKind::Pressure), *hard_now = find(now.chapters, ChapterKind::Pressure);
    if (hard && !hard_now) out.push_back("\u201c" + hard->title + "\u201d no longer lies ahead: life will not meet that hardship.");
    else if (hard_now && !hard) out.push_back("A hardship now lies ahead: \u201c" + hard_now->title + "\u201d.");
    else if (hard && hard->detail != hard_now->detail)
        out.push_back("The hardship ahead will be \u201c" + hard_now->title + "\u201d, not \u201c" + hard->title + "\u201d.");
    else if (hard && std::fabs(hard->share - hard_now->share) >= 0.02)
        out.push_back("The hardship ahead will cost life " + percent(hard_now->share) + " of its growth, not " + percent(hard->share) + ".");
    else if (moved(hard, hard_now) > kFarKm)
        out.push_back("In the hardship ahead, life will find its refuge at " + place_text(hard_now->place) + " instead of " + place_text(hard->place) + ".");
    if (std::fabs(now.green_share - now.green_before) >= 0.004)
        out.push_back(fmt("%.1f", 100.0 * now.green_share) + "% of the land can grow green, " +
                      (now.green_share > now.green_before ? "up" : "down") + " from " + fmt("%.1f", 100.0 * now.green_before) + "%.");
    const Chapter *ashore = find(was, ChapterKind::LifeAshore), *ashore_now = find(now.chapters, ChapterKind::LifeAshore);
    if (const double far = moved(ashore, ashore_now); far > kFarKm)
        out.push_back("Life will come ashore at " + place_text(ashore_now->place) + " instead of " + place_text(ashore->place) + ".");
    const Chapter *roots = find(was, ChapterKind::TakesRoot), *roots_now = find(now.chapters, ChapterKind::TakesRoot);
    if (roots && roots_now && (roots->habitat != roots_now->habitat || moved(roots, roots_now) > kFarKm))
        out.push_back("The first great growth will be " + std::string(habitat_words(roots_now->habitat)) + " at " + place_text(roots_now->place) + ".");
    if (people && people_now && std::fabs(people_now->years - people->years) >= ages::kKeepsYears)
        out.push_back("The first people will come " + years_text(std::fabs(people_now->years - people->years)) +
                      (people_now->years < people->years ? " sooner." : " later."));
    return out;
}

}  // namespace

AgesOutlook look_ahead(const std::vector<uint8_t> &world, double green_before_hint) {
    AgesOutlook out;
    Simulation sim;
    std::string error;
    if (!sim.load(world.data(), world.size(), error) || sim.era() != Era::Ages) return out;
    out.green_share = out.green_before = green_share(sim);
    if (green_before_hint >= 0.0) {
        out.green_before = green_before_hint;
    } else if (const std::vector<uint8_t> &began = sim.ages().checkpoint; !began.empty()) {
        Simulation before;
        if (before.load(began.data(), began.size(), error)) out.green_before = green_share(before);
    }
    const std::vector<Chapter> was = sim.eon().chapters;
    const int stage = sim.ages().stage;
    out.valid = sim.close_chapter(out.reason);
    out.note = sim.ages().note;
    out.chapters = sim.eon().chapters;
    if (out.valid) out.changes = tell_changes(was, out, stage, sim.params().radius_km);
    out.ready = true;
    return out;
}

// --- Saving -----------------------------------------------------------------------

void AgesBase::save(ByteWriter &w) const {
    w.put(years);
    w.put(atmosphere_last);
    w.put(ocean_level_m);
    w.put_array(partial_bar);
    w.put_array(climate);
    w.put(circulation_due);
    fate.save(w);
    w.put(life.progress);
    w.put(life.first_life_years);
    w.put(life.first_life_cell);
    w.put<uint32_t>(static_cast<uint32_t>(influences.size()));
    for (const Influence &i : influences) i.save(w);
    w.put(dust_wm2);
}

bool AgesBase::load(ByteReader &r, size_t cells) {
    uint32_t n = 0;
    if (!r.get(years) || !r.get(atmosphere_last) || !r.get(ocean_level_m) || !std::isfinite(years) || !std::isfinite(atmosphere_last) ||
        !std::isfinite(ocean_level_m) || !r.get_array(partial_bar, 64) || partial_bar.size() != gas_table().size() ||
        !std::all_of(partial_bar.begin(), partial_bar.end(), [](double v) { return std::isfinite(v) && v >= 0.0; }) ||
        !r.get_array(climate, size_t(1) << 28) || climate.empty() || !r.get(circulation_due) || !fate.load(r) || !r.get(life.progress) ||
        !r.get(life.first_life_years) || !r.get(life.first_life_cell) || !std::isfinite(life.progress) || life.progress < 0.0 ||
        life.progress > 1.0 || !std::isfinite(life.first_life_years) || life.first_life_cell < -1 ||
        life.first_life_cell >= static_cast<int32_t>(cells) || (life.present() && life.first_life_cell < 0) || !r.get(n) ||
        n > Craft::kMaxInfluences)
        return false;
    influences.resize(n);
    for (Influence &i : influences)
        if (!i.load(r)) return false;
    return r.get(dust_wm2) && std::isfinite(dust_wm2);
}

void AgesState::save(ByteWriter &w) const {
    w.put(stage);
    w.put(edits);
    w.put<uint8_t>(shaped ? 1 : 0);
    w.put(settling);
    w.put(oxygen_bar);
    w.put(end_years);
    w.put(first_life_years);
    w.put(first_life_cell);
    species.save(w);
    w.put_string(note);
    w.put(water_before_m);
    base.save(w);
    w.put_array(ground);
    w.put_array(checkpoint);
}

bool AgesState::load(ByteReader &r, size_t cells, size_t coarse_cells) {
    uint8_t was = 0;
    if (!r.get(stage) || !r.get(edits) || !r.get(was) || !r.get(settling) || !r.get(oxygen_bar) || !r.get(end_years) ||
        !r.get(first_life_years) || !r.get(first_life_cell) || !species.load(r, cells) || !r.get_string(note, 4096) || !r.get(water_before_m) ||
        !std::isfinite(end_years) || !std::isfinite(first_life_years) || first_life_cell < 0 || first_life_cell >= static_cast<int32_t>(cells) ||
        !species.present() || stage < 0 || stage > kLastChapterKind || edits < 0 || settling < 0 || settling > ages::kEditSteps || !std::isfinite(oxygen_bar) || oxygen_bar < 0.0 ||
        !std::isfinite(water_before_m) || !base.load(r, cells) || !r.get_array(ground, coarse_cells) || ground.size() != coarse_cells ||
        !r.get_array(checkpoint, size_t(1) << 28))
        return false;
    shaped = was != 0;
    refusal.clear();
    return true;
}

}  // namespace societas
