#include "societas/sim/people.h"

#include <algorithm>
#include <cmath>

#include "societas/sim/eon.h"

namespace societas {

double soil_retention(double annual_mm, double height_m) {
    const double leach = std::clamp(1.0 - (annual_mm - 2000.0) / 3000.0, 0.4, 1.0);
    const double high = std::clamp(1.0 - (height_m - 1500.0) / 2500.0, 0.3, 1.0);
    return leach * high;
}

namespace {

double smoothstep01(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}

bool get_finite(ByteReader &r, double &v) { return r.get(v) && std::isfinite(v); }

}  // namespace

double LandYield::farm() const { return fields + floodplain + people::kGatherAlongside * forage; }
double LandYield::herding() const { return herd + people::kGatherAlongside * forage; }

double way_labour(Way w) {
    return w == Way::Farming ? people::kFarmLabour : w == Way::Herding ? people::kHerdLabour : people::kForageLabour;
}
double way_growth(Way w) {
    return w == Way::Farming ? people::kGrowthFarming : w == Way::Herding ? people::kGrowthHerding : people::kGrowthForaging;
}
double way_store_years(Way w) {
    return w == Way::Farming   ? people::kStoreYearsFarming
           : w == Way::Herding ? people::kStoreYearsHerding
                               : people::kStoreYearsForaging;
}

double grass_index(double rain_mm, double temp_c) {
    const double wet = smoothstep01((rain_mm - 120.0) / 230.0);           // thin toward the desert
    const double trees = 1.0 - 0.7 * smoothstep01((rain_mm - 800.0) / 1000.0);  // forest takes the wet land
    // Thin in the cold, not gone: reindeer graze the tundra (sprint 12, decision 5).
    const double warm = smoothstep01((temp_c + 8.0) / 14.0);
    return wet * trees * warm;
}

double dry_farming(double rain_mm) {
    return smoothstep01((rain_mm - people::kDryFarmMinMm) / (people::kDryFarmFullMm - people::kDryFarmMinMm));
}

double crop_warmth(double c) { return smoothstep01((c + 4.0) / 18.0) * (1.0 - smoothstep01((c - 28.0) / 8.0)); }

double field_ratio(double normal_mm, double rain_ratio) {
    // Where the normal rain falls short of the grain's need, the crop follows
    // the rain, and a wet year brings a bumper crop; where it is ample, a dry
    // spell costs little.
    const double need = people::kGrainNeedMm;
    const double normal = std::pow(std::min(1.0, std::max(normal_mm, 1.0) / need), 1.3);
    const double now_mm = std::max(0.0, rain_ratio) * std::max(normal_mm, 1.0);
    return std::clamp(std::pow(std::min(1.0, now_mm / need), 1.3) / normal, 0.0, 1.4);
}

double waterlog_ratio(double normal_mm, double rain_ratio) {
    // Far more rain than the land is used to, and far more than the grain
    // wants, waterlogs the fields.
    const double now_mm = std::max(0.0, rain_ratio) * std::max(normal_mm, 1.0);
    const double excess = std::min(rain_ratio - 1.5, (now_mm - 2.5 * people::kGrainNeedMm) / people::kGrainNeedMm);
    return excess > 0.0 ? std::max(0.6, 1.0 - 0.3 * excess) : 1.0;
}

double floodplain_ratio(double q) {
    q = std::max(0.0, q);
    if (q < 0.6) return 0.2 + 0.8 * q / 0.6;
    if (q <= 1.5) return 1.0;
    return std::max(0.15, 1.0 - 0.9 * (q - 1.5));
}

double forage_ratio(double rain) { return std::clamp(0.35 + 0.65 * rain, 0.3, 1.25); }

double warmth_ratio(double annual_c, double anomaly_c) {
    const double base = crop_warmth(annual_c);
    if (base < 1e-6) return anomaly_c > 0.0 ? 1.0 : 0.0;
    return std::clamp(crop_warmth(annual_c + anomaly_c) / base, 0.0, 1.3);
}

SeasonFood season_food(const LandYield &y, Way way, const SeasonWeather &w, bool natural) {
    SeasonFood f;
    const double rain = natural ? w.rain_natural : w.rain;
    const double river = natural ? w.river_natural : w.river;
    const double warm = natural ? w.warm_natural_c : w.warm_c;
    // Wild food answers warmth through plant growth, more gently than grain.
    const double wild_warm = std::clamp(1.0 + 0.5 * (warmth_ratio(y.temp_c, warm) - 1.0), 0.5, 1.15);
    const double wild = forage_ratio(rain) * wild_warm;
    if (way == Way::Herding && y.herding() > 0.0) {
        // Herds follow the pasture, which follows the rain like wild food.
        f.total = wild;
        f.dry = std::max(0.0, 1.0 - forage_ratio(rain));
        f.cold = std::max(0.0, forage_ratio(rain) * (1.0 - wild_warm));
        return f;
    }
    if (way != Way::Farming || y.farm() <= 0.0) {
        // Fish and shellfish don't fail with the rain: only the land's part does.
        const double water = y.forage > 0.0 ? std::clamp(y.forage_water / y.forage, 0.0, 1.0) : 0.0;
        f.total = (1.0 - water) * wild + water;
        f.dry = (1.0 - water) * std::max(0.0, 1.0 - forage_ratio(rain));
        f.cold = (1.0 - water) * std::max(0.0, forage_ratio(rain) * (1.0 - wild_warm));
        return f;
    }
    const double k = y.farm();
    const double crop_warm = warmth_ratio(y.temp_c, warm);
    const double water = field_ratio(y.rain_mm, rain);
    const double logged = waterlog_ratio(y.rain_mm, rain);
    const double fields = water * logged;
    const double plain = floodplain_ratio(river);
    const double gather = people::kGatherAlongside * y.forage;
    f.total = (y.fields * fields * crop_warm + y.floodplain * plain * crop_warm + gather * wild) / k;
    f.dry = (y.fields * std::max(0.0, 1.0 - water) + gather * std::max(0.0, 1.0 - forage_ratio(rain))) / k;
    f.flood = y.fields * water * (1.0 - logged) / k;
    if (river > 1.5)
        f.flood += y.floodplain * (1.0 - plain) / k;
    else
        f.low_river = y.floodplain * (1.0 - plain) / k;
    f.cold = (y.fields * fields + y.floodplain * plain) * std::max(0.0, 1.0 - crop_warm) / k;
    return f;
}

void Group::save(ByteWriter &w) const {
    w.put(id);
    w.put(cell);
    w.put(parent);
    w.put(people);
    w.put(apart_since);
    w.put(last_pioneer_years);
    w.put(raided_years);
    w.put(raided_by);
    w.put(static_cast<int32_t>(way));
    w.put(population);
    w.put(stores);
    w.put(founded_years);
    w.put(last_split_years);
    w.put_string(place);
    w.put(grown);
    w.put(grown_natural);
    w.put(season_rain);
    w.put(season_river);
    w.put(season_warm_c);
    w.put(last_food.total);
    w.put(last_food.dry);
    w.put(last_food.flood);
    w.put(last_food.low_river);
    w.put(last_food.cold);
    w.put(food_year);
    w.put(ration_ahead);
    w.put(harvest_outlook);
    w.put(outlook_dry);
    w.put(outlook_flood);
    w.put(outlook_cold);
    w.put(outlook_crowd);
    w.put(year_dry);
    w.put(year_flood);
    w.put(year_cold);
    w.put(harvest_dry);
    w.put(harvest_flood);
    w.put(harvest_cold);
    w.put(last_harvest);
    w.put(last_harvest_ratio);
    w.put(fed_at_harvest);
    w.put(hunger);
    w.put(hungry_seasons);
    w.put(well_seasons);
    w.put(ate_recent);
    w.put(problem);
    w.put<uint8_t>(first_crop ? 1 : 0);
    w.put(year_rain);
    w.put(year_river);
    w.put(year_rain_natural);
    w.put(year_river_natural);
    w.put(year_warm_natural);
    w.put(year_seasons);
    w.put(harvest_rain);
    w.put(harvest_river);
    // Sprint 8 (save version 9).
    w.put(above_flood_years);
    w.put(uphill);
    w.put(flood_myth);
    w.put(kept_dry);
    // Sprint 9 (save version 10).
    w.put(diverged_since);
    w.put(divergence);
    w.put(drift_record);
    // Sprint 11 (save version 12).
    econ.save(w);
    survival.save(w);
    // Knowledge travels (save version 14).
    culture.save(w);
}

bool Group::load(ByteReader &r, int cells, economy::GoodsLayout layout) {
    int32_t w = 0;
    if (!r.get(id) || !r.get(cell) || !r.get(parent) || !r.get(people) || people < 0 || !get_finite(r, apart_since) ||
        !get_finite(r, last_pioneer_years) || !get_finite(r, raided_years) || !r.get(raided_by) || !r.get(w) || w < 0 ||
        w > kLastWay)
        return false;
    way = static_cast<Way>(w);
    if (!get_finite(r, population) || !get_finite(r, stores) || !get_finite(r, founded_years) ||
        !get_finite(r, last_split_years) || !r.get_string(place, 4096))
        return false;
    double *ds[] = {&grown, &grown_natural, &season_rain, &season_river, &season_warm_c, &last_food.total,
                    &last_food.dry, &last_food.flood, &last_food.low_river, &last_food.cold, &food_year,
                    &ration_ahead, &harvest_outlook, &outlook_dry, &outlook_flood, &outlook_cold, &outlook_crowd,
                    &year_dry, &year_flood, &year_cold, &harvest_dry, &harvest_flood, &harvest_cold, &last_harvest,
                    &last_harvest_ratio, &fed_at_harvest, &hunger};
    for (double *d : ds)
        if (!get_finite(r, *d)) return false;
    uint8_t fc = 0;
    if (!r.get(hungry_seasons) || !r.get(well_seasons) || !get_finite(r, ate_recent) || !r.get(problem) || !r.get(fc))
        return false;
    first_crop = fc != 0;
    if (!get_finite(r, year_rain) || !get_finite(r, year_river) || !get_finite(r, year_rain_natural) ||
        !get_finite(r, year_river_natural) || !get_finite(r, year_warm_natural) || !r.get(year_seasons) ||
        !get_finite(r, harvest_rain) || !get_finite(r, harvest_river))
        return false;
    if (!get_finite(r, above_flood_years) || !r.get(uphill) || uphill < -1 || uphill >= cells || !r.get(flood_myth) ||
        !get_finite(r, kept_dry) || kept_dry < 0.0)
        return false;
    if (!get_finite(r, diverged_since) || !r.get(divergence) || divergence < 0 || divergence > 7 || !r.get(drift_record))
        return false;
    if (!econ.load(r, layout)) return false;
    if (!survival.load(r, cells)) return false;
    if (survival.cache_cell == cell) return false;
    if (!culture.load(r)) return false;
    return cell >= 0 && cell < cells && population >= 0.0 && stores >= 0.0;
}

SettlementLevel settlement_level(const Group &g, const LandYield &y, double now) {
    if (g.rank >= static_cast<int32_t>(SettlementLevel::Town) && !g.survival.mobile())
        return static_cast<SettlementLevel>(std::min(g.rank, kLastSettlementLevel));
    if (g.survival.mobile())
        return g.survival.home == Home::Band ? SettlementLevel::Farmsteads : SettlementLevel::Hamlet;
    const double n = std::max(g.population, 1.0);
    const double land = std::max(y.for_way(g.way), 1.0);
    const double worked = std::clamp(way_labour(g.way) * n / land, 0.0, 1.2);  // how fully they work their land
    double traded = 0.0;
    for (int k = 0; k < economy::kTradeGoods; ++k) traded += g.econ.last.in[k] + g.econ.last.out[k];
    const double market = std::clamp(traded / n, 0.0, 2.0) / 2.0;                 // goods in and out a person, up to 2
    const double rooted = std::clamp((now - g.founded_years) / 150.0, 0.0, 1.0) + (g.above_flood() ? 0.3 : 0.0);
    const double score = std::log10(n) + 0.6 * worked + 0.6 * market + 0.5 * rooted;
    SettlementLevel level = score < 3.1   ? SettlementLevel::Farmsteads
                            : score < 3.8 ? SettlementLevel::Hamlet
                                          : SettlementLevel::Village;  // a town is a rank now (Group::rank)
    if (g.way != Way::Farming && level > SettlementLevel::Hamlet) level = SettlementLevel::Hamlet;
    return g.survival.home == Home::Village ? std::max(level, SettlementLevel::Village) : level;
}

const BiomeFood &biome_food(int biome) {
    // grain, floodplain, livestock, fish, wild.
    static const BiomeFood table[kBiomeCount] = {
        {0.0, 0.0, 0.0, 0.0, 0.0},     // ocean
        {0.0, 0.0, 0.0, 0.0, 0.0},     // sea ice
        {0.0, 0.0, 0.0, 0.0, 0.0},     // ice sheet: nothing grows or grazes
        {0.0, 0.0, 0.35, 1.0, 0.3},    // tundra: no grain; reindeer, fish and game
        {0.25, 0.3, 0.3, 1.0, 0.5},    // boreal forest: barley and rye at the edges; fish, game, berries
        {0.0, 1.0, 0.5, 0.7, 0.2},     // cold desert: only watered fields; steppe herds
        {0.1, 1.0, 0.6, 0.7, 0.25},    // temperate desert: oases and floodplains; herds
        {1.0, 1.0, 1.0, 0.8, 0.7},     // grassland: the wheat belts and the great herds
        {0.75, 1.0, 0.6, 1.0, 1.0},    // temperate forest: fields once cleared; pigs, game, nuts
        {0.3, 0.6, 0.35, 1.0, 1.0},    // temperate rainforest: wet, leached, cool; salmon and forest food
        {0.0, 1.0, 0.35, 0.6, 0.1},    // hot desert: only the floodplain (the Nile); camels and goats
        {0.8, 1.0, 0.9, 0.8, 0.6},     // shrubland: Mediterranean and Sahel grain, flocks
        {0.75, 1.0, 1.0, 0.8, 1.0},    // savanna: sorghum and millet, cattle, rich game
        {0.55, 1.0, 0.4, 1.0, 0.9},    // tropical seasonal forest: shifting fields; few herds
        {0.3, 0.7, 0.1, 1.0, 0.8},     // tropical rainforest: leached soils, no grass; fish and forest food
    };
    return table[std::clamp(biome, 0, static_cast<int>(kBiomeCount) - 1)];
}

std::string place_words(const LandYield &y, double elevation_m, double km, const std::string &region,
                        double great_river_km3) {
    std::string kind;
    if (y.river && y.flow_km3 >= great_river_km3)
        kind = "the great river's valley";
    else if (y.river)
        kind = "the river valley";
    else if (y.lake_shore)
        kind = "the lake shore";
    else if (y.coast)
        kind = "the coast";
    else if (elevation_m > 1800.0)
        kind = "the high country";
    else if (elevation_m > 700.0)
        kind = "the hills";
    else if (y.temp_c < 4.0)
        kind = "the cold plain";
    else if (y.rain_mm < 450.0)
        kind = "the dry plain";
    else if (forest_biome(y.biome))
        kind = "the forest";
    else
        kind = "the open land";
    if (km < 15.0) return kind + " of the homeland";
    return kind + " of " + region;
}

}  // namespace societas
