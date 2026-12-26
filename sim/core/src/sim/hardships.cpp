#include "societas/sim/hardships.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>

#include "societas/sim/simulation.h"
#include "societas/util/half.h"
#include "society_internal.h"

namespace societas {
namespace {

constexpr double kTail = 1.645;  // one-sided twentieth-year weather anomaly
constexpr double kDistrictKm2 = kTargetCellWidthKm * kTargetCellWidthKm;
constexpr double kRegionKm2 = kPi * people::kMaxKnownKm * people::kMaxKnownKm;

struct Definition {
    const char *id;
    const char *name;
    const char *short_name;
    std::array<const char *, 5> causes;
};

constexpr Definition kDefinitions[kHardshipCount] = {
    {"fertile_land", "Scarce fertile land", "Fertile land", {"Thin wild harvests", "Few productive districts", "Little productive land across the globe"}},
    {"climate", "Harsh or swinging climate", "Climate", {"Persistent cold", "Persistent heat", "Strong seasonal sunlight swings", "Long lean seasons", "A wandering tilt"}},
    {"isolation", "Isolation", "Isolation", {"Water between stretches of land", "High, broken ground", "Cold overland routes", "Dry overland routes"}},
    {"soil", "Poor soil", "Soil", {"Heavy rain leaches the soil", "Thin upland soil", "Soil holds in the lowlands"}},
    {"salt", "Scarce salt", "Salt", {"Salt is far by land or water", "A coast, salt lake or dry hollow is close", "No salt source within reach"}},
    {"floods", "Floods", "Floods", {"Waterlog-prone ground", "High water can drown a floodplain", "Little exposure to high water"}},
    {"droughts", "Droughts", "Droughts", {"Dry years cut rain-fed harvests", "Low river flow cuts floodplain harvests", "Fish buffer the fall in wild food"}},
    {"volcanic", "Volcanic and seismic risk", "Volcanism", {"A lava province you began", "No volcano or active plate edge nearby", "Volcanoes over a diving plate", "An active plate edge shakes the ground", "Volcanoes over a mantle plume or a rift"}},
    {"first_homes", "Few good first homes", "First homes", {"A lean year leaves little food or shelter", "Fresh water is far away", "A dry site near fresh water and wild food"}},
};

double unit_score(double x) { return std::clamp(x, 0.0, 1.0); }
double cube(double x) { return x * x * x; }

HardshipScores summarize_cells(const HardshipSurvey &survey, const std::vector<double> &weights) {
    HardshipScores out;
    std::array<double, kHardshipCount> strongest{};
    strongest.fill(-1.0);
    double total = 0.0;
    for (int c = 0; c < survey.grid->cell_count(); ++c) {
        const double w = weights[c];
        if (w <= 0.0) continue;
        total += w;
        for (int i = 0; i < kHardshipCount; ++i) {
            HardshipReading &r = out.readings[i];
            const double score = survey.cells[c].score[i];
            r.score += w * score;
            const double contribution = w * score;
            if (contribution > strongest[i]) {
                strongest[i] = contribution;
                r.cell = c;
            }
        }
    }
    for (int i = 0; i < kHardshipCount; ++i) {
        HardshipReading &r = out.readings[i];
        r.score = total > 0.0 ? unit_score(r.score / total) : 1.0;
        if (r.cell < 0) {
            r.cause = "There is no land in reach";
            continue;
        }
        const Vec3 &at = survey.grid->center(r.cell);
        r.place = region_name(survey.seed, at) + " · " + place_text(at);
        r.cause = kDefinitions[i].causes[survey.cells[r.cell].feature[i]];
    }
    return out;
}

std::vector<double> distances(SocietyWorld &world, const std::vector<int32_t> &sources, double km) {
    // SocietyWorld's search takes district-days. Convert back to easy-ground
    // kilometres so changing the survey resolution doesn't change the budget.
    const double cell_km = 1.0746 * std::sqrt(4.0 * kPi / world.grid().cell_count()) * world.radius_km();
    std::vector<double> out(world.grid().cell_count(), km);
    if (sources.empty()) return out;
    for (int c : world.search(sources, km / cell_km)) out[c] = world.searched_cost(c) * cell_km;
    return out;
}

std::vector<float> contiguous_land(const SocietyWorld &world) {
    const HexGrid &g = world.grid();
    const Drainage &d = world.drainage();
    std::vector<float> cover(g.cell_count(), -1.0f);
    std::vector<int> component;
    for (int c = 0; c < g.cell_count(); ++c) {
        if (!d.land[c] || cover[c] >= 0.0f) continue;
        component.assign(1, c);
        cover[c] = 0.0f;
        double km2 = 0.0;
        for (size_t j = 0; j < component.size(); ++j) {
            const int at = component[j];
            km2 += g.area(at) * world.radius_km() * world.radius_km();
            for (int e = g.neighbor_begin(at); e < g.neighbor_end(at); ++e) {
                const int n = g.neighbor(e);
                if (!d.land[n] || cover[n] >= 0.0f) continue;
                cover[n] = 0.0f;
                component.push_back(n);
            }
        }
        const float share = static_cast<float>(unit_score(std::sqrt(km2 / kRegionKm2)));
        for (int at : component) cover[at] = share;
    }
    return cover;
}

double river_at_tail(const Drainage &d, int c, double z) {
    if (!d.river(c)) return 1.0;
    const double cv = rain_variability(d.basin_rain_mm[c]);
    return d.relative_flow(c, rain_factor(z * d.weather_scale(c), cv));
}

double bad_year_food(LandYield yield, const SeasonWeather &dry, double warmth) {
    const double district = kDistrictKm2 / yield.area_km2;
    yield.forage *= district;
    yield.forage_water *= district;
    Group band;
    band.population = people::kStartPopulation / people::kStartBands;
    band.way = Way::Foraging;
    band.survival.home = Home::Band;
    SeasonWeather bad = dry;
    bad.warm_c = -warmth;
    double food = 0.0, need = 0.0;
    for (int season = 0; season < 4; ++season) {
        food += detail::survival_gather(band, yield, bad, season);
        need += 0.25 * band.population * detail::survival_need(band, yield, bad, season);
    }
    return unit_score(food / need);
}

}  // namespace

double opening_band_food(SocietyWorld &world, int c) {
    const LandYield &y = world.land(c);
    const double cv = rain_variability(y.rain_mm);
    SeasonWeather dry;
    dry.rain = rain_factor(-kTail, cv);
    dry.river = river_at_tail(world.drainage(), c, -kTail);
    return bad_year_food(y, dry, kTail * warmth_spread_c(world.grid().latitude(c)));
}

namespace {

HardshipCell score_cell(SocietyWorld &world, int c, double swing, double volcano, uint8_t volcano_feature,
                        double long_years, double tilt_wander, double fresh_km, double salt_km,
                        double land_cover) {
    const LandYield &y = world.land(c);
    const Drainage &d = world.drainage();
    const auto &g = world.grid();
    const double h = world.elevation()[c] - world.sea();
    const double cv = rain_variability(y.rain_mm);
    SeasonWeather dry, wet;
    dry.rain = rain_factor(-kTail, cv);
    dry.river = river_at_tail(d, c, -kTail);
    wet.rain = rain_factor(kTail, cv);
    wet.river = river_at_tail(d, c, kTail);
    const double food = opening_band_food(world, c);
    const double growth = food_index(y.temp_c, y.rain_mm);
    const double fertile = 0.7 * growth + 0.3 * food;

    const double extreme = unit_score(std::max((10.0 - y.temp_c) / 30.0, (y.temp_c - 28.0) / 20.0));
    const double seasons = unit_score((swing - 55.0) / 175.0);
    const double long_lean = unit_score((long_years - 1.0) / 2.0) * (0.2 + 0.8 * seasons);
    const double wander = tilt_wander * (0.35 + 0.65 * std::fabs(g.center(c).z));
    const double climate = unit_score(std::max(extreme, seasons) * 0.78 + 0.15 * long_lean + 0.18 * wander);

    const TravelCost travel = world.travel_parts(c);
    double nearby = 0.0;
    for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e)
        nearby += unit_score((world.travel(g.neighbor(e)) - 1.0) / 4.0);
    nearby /= g.neighbor_end(c) - g.neighbor_begin(c);
    const double crossing = 0.5 * unit_score((travel.total() - 1.0) / 4.0) + 0.5 * nearby;
    const double isolation = std::max(0.85 * (1.0 - land_cover), crossing);

    const double floodplain = d.floodplain_share(c);
    const double river_flood = std::sqrt(floodplain / drainage::kFloodplainMax) * (1.0 - floodplain_ratio(wet.river));
    const double rain_flood = 1.0 - waterlog_ratio(y.rain_mm, wet.rain);
    const double flood = unit_score(std::max(river_flood, rain_flood) * 2.5);
    const SeasonFood shortage = season_food(y, Way::Farming, dry);
    const double wild_loss = (1.0 - forage_ratio(dry.rain)) * (1.0 - y.forage_water / std::max(1e-9, y.forage));
    const double moisture = (1.0 - field_ratio(y.rain_mm, dry.rain)) * (y.river ? 0.35 : 1.0);
    const double drought = unit_score(std::max({shortage.dry + shortage.low_river, wild_loss, moisture}));
    const double water = 1.0 - unit_score(fresh_km / 500.0);
    const double home = y.settle ? food * (0.42 + 0.58 * water) * (1.0 - 0.25 * flood) : 0.0;

    HardshipCell out;
    out.home = static_cast<float>(home);
    out.score = {static_cast<float>(1.0 - fertile), static_cast<float>(climate), static_cast<float>(isolation),
                 static_cast<float>(1.0 - soil_retention(y.rain_mm, h)), static_cast<float>(unit_score(salt_km / 900.0)),
                 static_cast<float>(flood), static_cast<float>(drought), static_cast<float>(volcano),
                 static_cast<float>(1.0 - home)};
    const std::array<double, 5> climate_causes = {y.temp_c < 10.0 ? 0.78 * extreme : 0.0,
        y.temp_c > 28.0 ? 0.78 * extreme : 0.0, 0.78 * seasons, 0.15 * long_lean, 0.18 * wander};
    const auto climate_feature = std::max_element(climate_causes.begin(), climate_causes.end()) - climate_causes.begin();
    const std::array<double, 4> barriers = {0.85 * (1.0 - land_cover) + (y.coast ? nearby * 0.5 : 0.0),
                                           travel.height, travel.cold, travel.desert};
    const auto barrier = std::max_element(barriers.begin(), barriers.end()) - barriers.begin();
    out.feature = {0, static_cast<uint8_t>(climate_feature), static_cast<uint8_t>(barrier),
                   static_cast<uint8_t>(h > 1500.0 ? 1 : y.rain_mm > 2000.0 ? 0 : 2),
                   static_cast<uint8_t>(salt_km >= 900.0 ? 2 : salt_km < 80.0 ? 1 : 0),
                   static_cast<uint8_t>(flood < 0.03 ? 2 : river_flood > rain_flood ? 1 : 0),
                   static_cast<uint8_t>(shortage.low_river > shortage.dry ? 1 : drought < 0.10 && y.forage_water > 0.0 ? 2 : 0),
                   static_cast<uint8_t>(volcano > 0.0 ? volcano_feature : 1),
                   static_cast<uint8_t>(home > 0.8 ? 2 : water < food ? 1 : 0)};
    return out;
}

// Survey centres are fixed for each pair of grid levels. Reuse their precise
// display-grid samples through brushes, settings and new worlds.
const std::vector<int> &sample_cells(const HexGrid &fine, const HexGrid &survey) {
    static std::mutex mutex;
    static std::array<std::vector<int>, kMaxPlanetLevel + 1> tables;
    std::lock_guard<std::mutex> lock(mutex);
    auto &samples = tables[fine.level()];
    if (samples.empty()) {
        samples.reserve(survey.cell_count());
        for (int c = 0; c < survey.cell_count(); ++c)
            samples.push_back(fine.level() == survey.level() ? c : fine.cell_at(survey.center(c)));
    }
    return samples;
}

}  // namespace

const char *hardship_id(int i) { return kDefinitions[i].id; }
const char *hardship_name(int i) { return kDefinitions[i].name; }
const char *hardship_short_name(int i) { return kDefinitions[i].short_name; }

double intelligence_years(double difficulty) {
    const double d = unit_score(difficulty);
    return kKindWorldYears + (kHardWorldYears - kKindWorldYears) * d * d;
}

void combine_hardships(HardshipScores &scores) {
    constexpr double means[] = {1.2, 0.0, 1.0, 0.8, 0.8, 0.0, 0.0, 0.0, 1.2};
    constexpr double swings[] = {0.0, 1.4, 0.0, 0.0, 0.0, 1.0, 1.0, 0.6, 0.0};
    double m = 0.0, s = 0.0;
    for (int i = 0; i < kHardshipCount; ++i) {
        const double x = cube(scores.readings[i].score);
        m += means[i] * x;
        s += swings[i] * x;
    }
    scores.ease = 1.0 - std::cbrt(m / 5.0);
    scores.steadiness = 1.0 - std::cbrt(s / 4.0);
    scores.difficulty = unit_score(std::cbrt(0.5 * (m / 5.0 + s / 4.0)));
    scores.years = intelligence_years(scores.difficulty);
}

HardshipScores HardshipSurvey::area(const Vec3 &center) const {
    std::vector<double> weights(cells.size());
    const Vec3 at = normalize(center);
    const double extent = std::cos(std::min(kPi, people::kMaxKnownKm / radius_km));
    for (int c = 0; c < grid->cell_count(); ++c)
        if (cells[c].score[kFertileLand] >= 0.0f && dot(at, grid->center(c)) >= extent)
            weights[c] = grid->area(c);
    HardshipScores scores = summarize_cells(*this, weights);
    combine_hardships(scores);
    return scores;
}

HardshipSurvey assess_hardships(SocietyWorld &world, std::shared_ptr<const HexGrid> grid,
                                const std::vector<float> &seasonal, const std::vector<float> &volcanic,
                                double long_years, double tilt_wander, const std::vector<uint8_t> *volcanic_feature) {
    HardshipSurvey out;
    out.grid = std::move(grid);
    out.radius_km = world.radius_km();
    out.seed = world.seed();
    const HexGrid &g = *out.grid;
    const Drainage &d = world.drainage();
    out.cells.resize(g.cell_count());
    std::vector<int32_t> fresh, salt, homes;
    for (int c = 0; c < g.cell_count(); ++c) {
        if (!d.land[c]) continue;
        const LandYield &y = world.land(c);
        if ((y.river && !d.lake[c]) || (d.lake[c] && !y.salt)) fresh.push_back(c);
        if (y.salt || (!d.lake[c] && holds_salt(d.filled_m[c] - world.elevation()[c], y.rain_mm, d.pet_mm[c])))
            salt.push_back(c);
    }
    const auto fresh_km = distances(world, fresh, 500.0);
    const auto salt_km = distances(world, salt, 900.0);
    const auto land_cover = contiguous_land(world);
    int best = -1;
    double good_area = 0.0, fertile_area = 0.0;
    for (int c = 0; c < g.cell_count(); ++c) {
        if (!d.land[c]) {
            out.cells[c].score.fill(-1.0f);
            continue;
        }
        HardshipCell &cell = out.cells[c];
        cell = score_cell(world, c, seasonal[c], volcanic[c], volcanic_feature ? (*volcanic_feature)[c] : 0, long_years,
                          tilt_wander, fresh_km[c], salt_km[c], land_cover[c]);
        if (cell.home >= 0.62f) homes.push_back(c);
        if (best < 0 || cell.home > out.cells[best].home) best = c;
        good_area += g.area(c) * unit_score((cell.home - 0.45) / 0.40);
        fertile_area += g.area(c) * unit_score((0.82 - cell.score[kFertileLand]) / 0.62);
    }
    if (homes.empty() && best >= 0) homes.push_back(best);
    const auto reach = distances(world, homes, people::kMaxKnownKm);
    std::vector<double> weights(g.cell_count());
    for (int c = 0; c < g.cell_count(); ++c) {
        if (!d.land[c] || reach[c] >= people::kMaxKnownKm) continue;
        weights[c] = g.area(c) * (0.20 + 0.80 * out.cells[c].home * out.cells[c].home);
    }
    out.stage = summarize_cells(out, weights);
    auto &fertility = out.stage.readings[kFertileLand];
    auto &first = out.stage.readings[kFirstHomes];
    const double shortage = 1.0 - unit_score(fertile_area / (4.0 * kPi * 0.20));
    const double few_homes = 1.0 - unit_score(good_area / (4.0 * kPi * 0.12));
    fertility.score = 0.6 * fertility.score + 0.4 * shortage;
    if (fertility.cell >= 0 && shortage > 0.6) fertility.cause = kDefinitions[kFertileLand].causes[2];
    first.score = 0.55 * first.score + 0.45 * few_homes;
    combine_hardships(out.stage);
    return out;
}

std::shared_ptr<const HardshipSurvey> survey_hardships(const Simulation &sim) {
    const auto grid = HexGrid::get(std::min(kHardshipSurveyLevel, sim.grid().level()));
    const auto &samples = sample_cells(sim.grid(), *grid);
    const int n = grid->cell_count();
    const Climate &climate = sim.climate();
    const Orbit orbit = sim.orbit();
    const auto &light = sim.hardship_sunlight();
    std::vector<float> elevation(n), seasonal(n), volcanic(n);
    std::vector<uint8_t> volcanic_feature(n, 1);
    const TectonicField &plates = sim.tectonic_field();
    std::vector<uint16_t> temp(n), rain(n);
    std::vector<Vec3> provinces;
    for (const RecordedCommand &entry : sim.command_log()) {
        const Command &c = entry.command;
        if (c.type == CommandType::Act && c.act == static_cast<int32_t>(ActKind::VolcanicAge))
            provinces.push_back(normalize(c.brush.center));
    }
    const double sea = sim.params().ocean_level_m;
    const double radius = sim.params().radius_km;
    const double reach = std::cos(std::min(kPi, acts::kProvinceRadiusKm / radius));
    for (int c = 0; c < n; ++c) {
        const int fine = samples[c];
        elevation[c] = sim.elevation()[fine];
        if (elevation[c] <= sea) continue;
        double t = 0.0, p = 0.0;
        climate.annual_land_at(fine, elevation[c] - sea, t, p);
        temp[c] = float_to_half(static_cast<float>(t));
        rain[c] = float_to_half(static_cast<float>(p));
        for (int k = 0; k < 3; ++k)
            seasonal[c] += climate.mapping().interp_weight(fine, k) * light[climate.mapping().interp_cell(fine, k)];
        for (const Vec3 &at : provinces) {
            const double near = dot(at, grid->center(c));
            if (near > reach) {
                volcanic[c] = std::max(volcanic[c], static_cast<float>((near - reach) / (1.0 - reach)));
                volcanic_feature[c] = 0;
            }
        }
        // Restless Ground: the volcanoes and the active plate edges.
        if (plates.ready()) {
            const int p = plates.cell_at(grid->center(c));
            const double fire = tectonics::kHazardVolcanic * plates.volcanic[p];
            const double shake = tectonics::kHazardQuake * plates.quake[p];
            if (std::max(fire, shake) > volcanic[c]) {
                volcanic[c] = static_cast<float>(std::max(fire, shake));
                bool arc = false;
                for (const Volcano &v : plates.volcanoes)
                    if (v.kind == VolcanoKind::Arc &&
                        angle_between(v.at, grid->center(c)) * radius < tectonics::kVolcanoReachKm) arc = true;
                volcanic_feature[c] = fire >= shake ? (arc ? 2 : 4) : 3;
            }
        }
    }
    SocietyWorld world;
    // The courses cut with the River tool name the planet's own cells, so only a survey on that grid follows them.
    const bool own_grid = grid->level() == sim.grid().level();
    world.build(grid, elevation, sea, radius, sim.config().seed, temp, rain, {0.0, 0.0, 1.0},
                own_grid ? with_guides(sim.craft().guides, elevation) : std::vector<Diversion>{}, {});
    return std::make_shared<HardshipSurvey>(assess_hardships(world, grid, seasonal, volcanic, orbit.year_years(),
                                                            1.0 - moon_steadiness(sim.fate().moon_mass), &volcanic_feature));
}

}  // namespace societas
