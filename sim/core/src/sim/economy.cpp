// Sprint 11: goods, the trade network, specialization and seafaring. See
// sim/economy.h for the rules and their facts.
#include "societas/sim/economy.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <optional>
#include <queue>
#include <unordered_map>
#include <unordered_set>

#include "societas/climate/climate.h"
#include "societas/sim/living.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"
#include "societas/util/thread_scratch.h"
#include "society_internal.h"

namespace societas {

namespace economy {

const char *good_name(int k) {
    static const char *names[kKinds] = {"grain", "livestock", "fish", "salt", "timber", "fiber", "copper", "iron", "guano", "lead", "silver",
                                        "gold", "coal", "sulfur", "wool", "wild food", "tin", "obsidian", "lodestone", "glasswood", "wares"};
    return k >= 0 && k < kKinds ? names[k] : "goods";
}

double need_of(int k) {
    switch (k) {
        case kSalt: return kNeedSalt;
        case kTimber: return kNeedTimber;
        case kFiber: return kNeedFiber;
        case kWool: return kNeedWool;
        case kCopper: case kIron: return 0.12;
        case kGuano: case kCoal: return 0.5;
        case kLead: case kSulfur: return 0.08;
        case kGold: case kSilver: return 0.04;
        case kTin: return 0.06;
        case kObsidian: case kGlasswood: return 0.04;
        case kLodestone: return 0.02;
        case kWares: return industry::kNeedWares;
        default: return 0.0;
    }
}

const Carry &carry_of(int k, bool salted) {
    // Losses a day: overland, on a river, at sea; and at each end of a sea crossing.
    // Phase 4 (worth for weight): rare light goods lose far less per day than bulk grain or timber,
    // so they cross continents through chains of middleman towns.
    static const Carry grain{1.0 / 30.0, 0.012, 0.006, 0.02};
    static const Carry livestock{0.01, 0.02, 0.08, 0.05};
    static const Carry fish_salted{0.025, 0.01, 0.006, 0.02};
    static const Carry fish_fresh{0.25, 0.2, 0.15, 0.1};
    static const Carry salt{0.006, 0.003, 0.002, 0.01};
    static const Carry silver{0.0030, 0.0015, 0.0010, 0.006};
    static const Carry rare{0.0020, 0.0010, 0.0008, 0.005};
    static const Carry timber{0.08, 0.01, 0.008, 0.04};
    static const Carry fiber{0.015, 0.006, 0.004, 0.01};
    switch (k) {
        case kGrain: return grain;
        case kLivestock: return livestock;
        case kFish: return salted ? fish_salted : fish_fresh;
        case kTin: case kGold: case kObsidian: case kLodestone: case kGlasswood: return rare;
        case kSilver: return silver;
        case kSalt: return salt;
        case kCoal: case kGuano: case kTimber: return timber;
        default: return fiber;
    }
}

// Timber and fiber by biome: a comparative advantage, not a ban (the brief's
// mapping: forests for timber, more or less of it; the tropics for fiber).
double forest_index(double rain_mm, double temp_c) {
    switch (classify_biome(true, temp_c, rain_mm, 0.0)) {
        case kBiomeBorealForest: return 0.8;
        case kBiomeTemperateForest: return 0.9;
        case kBiomeTemperateRainforest: return 1.0;
        case kBiomeSeasonalForest: return 0.7;
        case kBiomeTropicalRainforest: return 0.6;
        case kBiomeSavanna: return 0.3;
        case kBiomeGrassland: return 0.2;
        case kBiomeShrubland: return 0.15;
        case kBiomeTundra: return 0.05;
        default: return 0.02;
    }
}

double fiber_index(double rain_mm, double temp_c) {
    switch (classify_biome(true, temp_c, rain_mm, 0.0)) {
        case kBiomeTropicalRainforest: return 1.0;
        case kBiomeSeasonalForest: return 0.6;
        case kBiomeSavanna: return 0.4;
        case kBiomeTemperateRainforest: return 0.3;
        case kBiomeGrassland: return 0.3;
        case kBiomeTemperateForest: return 0.25;
        case kBiomeShrubland: return 0.2;
        default: return 0.1;
    }
}

}  // namespace economy

using namespace economy;

// --- Saves ------------------------------------------------------------------------------------

namespace {
void put_arr(ByteWriter &w, const std::array<double, kKinds> &a) {
    for (int i = 0; i < kOldKinds; ++i) w.put(a[i]);
}
bool get_arr(ByteReader &r, std::array<double, kKinds> &a) {
    a.fill(0);
    for (int i = 0; i < kOldKinds; ++i)
        if (!r.get(a[i]) || !std::isfinite(a[i])) return false;
    return true;
}
}  // namespace

void TownFlow::clear_season() {
    season_made = {};
    season_used = {};
    season_sea_in = {};
    season_land_in = {};
    season_sea_out = {};
    season_land_out = {};
    season_river_in = {};
    season_river_out = {};
    port_sea_in = {};
    port_sea_out = {};
    reserve_draw = {};
}

void TownFlow::save(ByteWriter &w) const {
    for (const auto *a : {&season_start_stock, &season_made, &season_used, &season_sea_in, &season_land_in,
                          &season_sea_out, &season_land_out, &port_sea_in, &port_sea_out, &reserve_draw, &imported_stock,
                          &season_river_in, &season_river_out})
        put_arr(w, *a);
    w.put(storm_blocked_goods);
    w.put(storm_draw_goods);
    w.put(local_shift_goods);
    w.put(prev_buys);
    w.put(prev_craft);
    w.put(sea_closed_by_storm);
    w.put(local_work_shift);
}

bool TownFlow::load(ByteReader &r) {
    for (auto *a : {&season_start_stock, &season_made, &season_used, &season_sea_in, &season_land_in,
                    &season_sea_out, &season_land_out, &port_sea_in, &port_sea_out, &reserve_draw, &imported_stock,
                    &season_river_in, &season_river_out})
        if (!get_arr(r, *a)) return false;
    if (!r.get(storm_blocked_goods) || !r.get(storm_draw_goods) || !r.get(local_shift_goods) || !r.get(prev_buys) ||
        !r.get(prev_craft) || !std::isfinite(prev_craft) || prev_craft < 0.0 ||
        !r.get(sea_closed_by_storm) || !r.get(local_work_shift))
        return false;
    for (const auto *a : {&season_start_stock, &season_made, &season_used, &season_sea_in, &season_land_in,
                          &season_sea_out, &season_land_out, &port_sea_in, &port_sea_out, &reserve_draw, &imported_stock,
                          &season_river_in, &season_river_out})
        for (double v : *a)
            if (v < 0.0) return false;
    return true;
}

void GoodsLedger::clear() { *this = GoodsLedger{}; }

void GoodsLedger::save(ByteWriter &w) const {
    for (const auto *a : {&made, &used, &spoiled, &in, &out, &other, &asked}) put_arr(w, *a);
}

bool GoodsLedger::load(ByteReader &r) {
    for (auto *a : {&made, &used, &spoiled, &in, &out, &other, &asked})
        if (!get_arr(r, *a)) return false;
    return true;
}

void GroupEconomy::save(ByteWriter &w) const {
    put_arr(w, stock);
    put_arr(w, grown);
    year->save(w);
    last->save(w);
    w.put(craft);
    w.put(specialty);
    w.put(food_in);
    w.put(salt_met);
    w.put(timber_met);
    w.put(fiber_met);
    w.put(wool_met);
    w.put<uint8_t>(hungry_year ? 1 : 0);
    w.put(record);
    w.put(buys);
    flow->save(w);
}

bool GroupEconomy::load(ByteReader &r) {
    uint8_t h = 0;
    if (!get_arr(r, stock) || !get_arr(r, grown) || !year.write().load(r) || !last.write().load(r) || !r.get(craft) ||
        !std::isfinite(craft) || craft < 0.0 || craft > kMaxCraft + 1e-9 || !r.get(specialty) || specialty < -1 ||
        (specialty > kFiber && specialty != kWool) || !r.get(food_in) ||
        !std::isfinite(food_in) || !r.get(salt_met) || !r.get(timber_met) || !r.get(fiber_met) ||
        !r.get(wool_met) || !r.get(h) || !r.get(record) || !r.get(buys) || !flow.write().load(r))
        return false;
    hungry_year = h != 0;
    for (double v : {salt_met, timber_met, fiber_met, wool_met})
        if (!std::isfinite(v) || v < 0.0 || v > 1.0) return false;
    TownFlow &fl = flow.write();
    for (int k = 0; k < kKinds; ++k) fl.imported_stock[k] = std::min(fl.imported_stock[k], std::max(0.0, stock[k]));
    return true;
}

static bool load_modes(ByteReader &r, std::vector<TravelMode> &modes, size_t path_size) {
    const size_t count = path_size > 0 ? path_size - 1 : 0;
    return r.get_array(modes, count) && modes.size() == count &&
           std::all_of(modes.begin(), modes.end(), [](TravelMode m) { return m <= TravelMode::Sea; });
}

GroupsByCell::GroupsByCell(const Society &s) {
    at.reserve(s.groups.size());
    for (size_t i = 0; i < s.groups.size(); ++i) at.emplace_back(s.groups[i].cell, static_cast<int32_t>(i));
    std::sort(at.begin(), at.end());
}

int32_t resolve_port_group(const Society &s, const HexGrid &grid, int32_t dry_cell, int32_t fallback_group,
                           const GroupsByCell *by_cell) {
    if (dry_cell < 0 || dry_cell >= grid.cell_count()) return fallback_group;
    // The groups on a cell, in their order in s.groups; `f` returns true to stop.
    const auto on = [&](int cell, auto &&f) {
        if (by_cell) {
            for (auto it = std::lower_bound(by_cell->at.begin(), by_cell->at.end(), std::make_pair(cell, int32_t{-1}));
                 it != by_cell->at.end() && it->first == cell; ++it)
                if (f(s.groups[static_cast<size_t>(it->second)])) return true;
            return false;
        }
        for (const Group &g : s.groups)
            if (g.cell == cell && f(g)) return true;
        return false;
    };
    int32_t found = -1;
    if (on(dry_cell, [&](const Group &g) { found = g.id; return true; })) return found;
    const Group *best = nullptr;
    const auto weigh = [&](const Group &g) {
        if (g.id == fallback_group) {
            found = g.id;
            return true;
        }
        if (!best || g.population > best->population) best = &g;
        return false;
    };
    for (int e = grid.neighbor_begin(dry_cell); e < grid.neighbor_end(dry_cell); ++e)
        if (on(grid.neighbor(e), weigh)) return found;
    if (best) return best->id;
    for (int e = grid.neighbor_begin(dry_cell); e < grid.neighbor_end(dry_cell); ++e) {
        const int nc = grid.neighbor(e);
        for (int e2 = grid.neighbor_begin(nc); e2 < grid.neighbor_end(nc); ++e2)
            if (on(grid.neighbor(e2), weigh)) return found;
    }
    return best ? best->id : fallback_group;
}

void route_port_cells_with_drainage(const Route &r, const std::vector<float> &elevation, double sea_m,
                                    int32_t &embark_cell, int32_t &land_cell, const Drainage *drainage) {
    embark_cell = -1;
    land_cell = -1;
    if (!r.by_sea() || r.path.empty()) return;
    int first = -1, last = -1;
    const int n = static_cast<int>(r.path.size());
    const int ec = static_cast<int>(elevation.size());
    for (int i = 0; i < n; ++i) {
        const int32_t c = r.path[static_cast<size_t>(i)];
        const bool is_water = (c >= 0 && c < ec && elevation[c] <= sea_m) || (drainage && drainage->large_lake(c));
        if (is_water) {
            if (first < 0) first = i;
            last = i;
        }
    }
    if (first >= 1 && last >= first && last + 1 < n) {
        embark_cell = r.path[static_cast<size_t>(first - 1)];
        land_cell = r.path[static_cast<size_t>(last + 1)];
    }
}

void route_port_cells(const Route &r, const std::vector<float> &elevation, double sea_m, int32_t &embark_cell,
                      int32_t &land_cell) {
    route_port_cells_with_drainage(r, elevation, sea_m, embark_cell, land_cell, nullptr);
}

void TradeLink::save(ByteWriter &w) const {
    w.put(a);
    w.put(b);
    w.put(land);
    w.put(river);
    w.put(sea);
    w.put(sailor);
    w.put(port_a);
    w.put(port_b);
    detail::put_ids(w, path);
    w.put_array(modes);
}

bool TradeLink::load(ByteReader &r, int cells) {
    if (!r.get(a) || !r.get(b) || !detail::get_finite(r, land) || !detail::get_finite(r, river) ||
        !detail::get_finite(r, sea) || !r.get(sailor) || !r.get(port_a) || !r.get(port_b) || !detail::get_ids(r, path))
        return false;
    for (const int32_t c : path)
        if (c < 0 || c >= cells) return false;
    return port_a >= -1 && port_a < cells && port_b >= -1 && port_b < cells &&
           load_modes(r, modes, path.size());
}

void Route::save(ByteWriter &w) const {
    w.put(id);
    w.put(from);
    w.put(to);
    w.put(good);
    detail::put_ids(w, hops);
    detail::put_ids(w, path);
    w.put(land);
    w.put(river);
    w.put(sea);
    w.put(delivered);
    w.put<uint8_t>(open ? 1 : 0);
    w.put(since);
    w.put(closed_years);
    w.put_string(closed_why);
    w.put(sent);
    w.put(arrived);
    w.put(sent_last);
    w.put(arrived_last);
    w.put(total);
    w.put(carried_bits);
    w.put(record);
    w.put(storm_record);
    w.put_array(modes);
}

bool Route::load(ByteReader &r, int cells) {
    if (!r.get(id) || !r.get(from) || !r.get(to) || !r.get(good) || !is_traded(good) ||
        !detail::get_ids(r, hops) || !detail::get_ids(r, path) || !detail::get_finite(r, land) ||
        !detail::get_finite(r, river) || !detail::get_finite(r, sea) || !detail::get_finite(r, delivered) ||
        !detail::get_bool(r, open) || !detail::get_finite(r, since) || !detail::get_finite(r, closed_years) ||
        !r.get_string(closed_why, 1024) || !detail::get_finite(r, sent) || !detail::get_finite(r, arrived) ||
        !detail::get_finite(r, sent_last) || !detail::get_finite(r, arrived_last) || !detail::get_finite(r, total) ||
        !r.get(carried_bits) || !r.get(record) || !r.get(storm_record))
        return false;
    for (const int32_t c : path)
        if (c < 0 || c >= cells) return false;
    return load_modes(r, modes, path.size());
}

// --- The village's goods, season by season ---------------------------------------------------------

namespace detail {

bool keeps_boats(const Group &g) {
    return g.population >= kMinBoatPeople && g.econ.timber_met >= kUpkeepMet && g.econ.fiber_met >= kUpkeepMet;
}

namespace {

double food_stock(const Group &g) {
    return g.econ.stock[kGrain] + g.econ.stock[kLivestock] + g.econ.stock[kFish] + g.econ.stock[kWild];
}

constexpr int kFoodKinds[4] = {kGrain, kLivestock, kFish, kWild};

void sync_imported_shrink(Group &g, int k, double old_stock) {
    if (old_stock <= 1e-12 || g.econ.stock[k] <= 0.0) {
        g.econ.flow.write().imported_stock[k] = 0.0;
        return;
    }
    if (g.econ.stock[k] < old_stock) {
        g.econ.flow.write().imported_stock[k] =
            std::clamp(g.econ.flow->imported_stock[k] * (g.econ.stock[k] / old_stock), 0.0, g.econ.stock[k]);
    }
}

}  // namespace

void econ_begin_season(Group &g) {
    g.econ.flow.write().clear_season();
    g.econ.flow.write().season_start_stock = g.econ.stock;
}

// The parts of a season's food by kind, from what the land gives in a normal
// year to each way of life (shares that sum to 1).
std::array<double, kKinds> food_parts(const LandYield &y, Way way, bool gathering) {
    std::array<double, kKinds> p{};
    const double water = std::max(0.0, y.forage_water), wild = std::max(0.0, y.forage - y.forage_water);
    double gather = 1.0;
    if (!gathering && way == Way::Farming && y.farm() > 0.0) {
        p[kGrain] = y.fields + y.floodplain;
        gather = people::kGatherAlongside;
    } else if (!gathering && way == Way::Herding && y.herding() > 0.0) {
        p[kLivestock] = y.herd;
        gather = people::kGatherAlongside;
    }
    p[kFish] = gather * water;
    p[kWild] = gather * wild;
    double t = 0.0;
    for (double v : p) t += v;
    if (t <= 0.0) {
        p[kWild] = 1.0;
        return p;
    }
    for (double &v : p) v /= t;
    return p;
}

// The food kinds follow the food store: whatever changed it since we last
// looked (raids, war, floods, people leaving or arriving) moves every kind alike.
void econ_follow(Group &g) {
    const double have = food_stock(g);
    const double diff = g.stores - have;
    if (std::fabs(diff) < 1e-12) return;
    if (have > 1e-9) {
        const double f = g.stores / have;
        for (const int k : kFoodKinds) {
            const double before = g.econ.stock[k];
            g.econ.stock[k] *= f;
            g.econ.year.write().other[k] += g.econ.stock[k] - before;
            sync_imported_shrink(g, k, before);
        }
    } else {
        // Food from nowhere we know: call it grain if they farm, else wild.
        const int k = g.way == Way::Farming ? kGrain : g.way == Way::Herding ? kLivestock : kWild;
        for (const int j : kFoodKinds) {
            g.econ.year.write().other[j] -= g.econ.stock[j];
            g.econ.stock[j] = 0.0;
            g.econ.flow.write().imported_stock[j] = 0.0;
        }
        g.econ.stock[k] = std::max(0.0, g.stores);
        g.econ.year.write().other[k] += g.econ.stock[k];
    }
}

// Food made and put in store, by kind.
void econ_store(Group &g, const std::array<double, kKinds> &parts, double amount) {
    if (amount <= 0.0) return;
    for (const int k : kFoodKinds) {
        g.econ.stock[k] += amount * parts[k];
        g.econ.year.write().made[k] += amount * parts[k];
        g.econ.flow.write().season_made[k] += amount * parts[k];
    }
    g.stores += amount;
}

// The crop in the field, by kind (it reaches the store at the harvest).
void econ_grow(Group &g, const std::array<double, kKinds> &parts, double amount) {
    if (amount <= 0.0) return;
    for (const int k : kFoodKinds) g.econ.grown[k] += amount * parts[k];
}

void econ_harvest(Group &g) {
    for (const int k : kFoodKinds) {
        g.econ.stock[k] += g.econ.grown[k];
        g.econ.year.write().made[k] += g.econ.grown[k];
        g.econ.flow.write().season_made[k] += g.econ.grown[k];
        g.stores += g.econ.grown[k];
        g.econ.grown[k] = 0.0;
    }
}

void econ_forget_crop(Group &g) { g.econ.grown = {}; }

// Food taken from the store, every kind alike: eaten (used), or lost (other).
void econ_take(Group &g, double amount, bool eaten) {
    const double have = food_stock(g);
    amount = std::clamp(amount, 0.0, have);
    if (have <= 0.0 || amount <= 0.0) return;
    const double f = amount / have;
    for (const int k : kFoodKinds) {
        const double before = g.econ.stock[k];
        const double t = before * f;
        g.econ.stock[k] = std::max(0.0, before - t);
        sync_imported_shrink(g, k, before);
        if (eaten) {
            g.econ.year.write().used[k] += t;
            g.econ.flow.write().season_used[k] += t;
        } else {
            g.econ.year.write().other[k] -= t;  // `other` is what came in: a loss is negative
        }
    }
    g.stores = std::max(0.0, g.stores - amount);
}

// Last year's actual use, including imports, equips this year's workers.
double mineral_share(const Group &g, int k) {
    return std::clamp(g.econ.last->used[k] / (std::max(1.0, g.population) * need_of(k)), 0.0, 1.0);
}

void econ_spoil(Group &g, double years) {
    const double m = g.econ.salt_met;
    // Knowledge travels: raised granaries keep grain, drying racks keep fish.
    // Living Resources: a root crop keeps worse than grain (living::kRootSpoil).
    const double root = g.crop == living::kRootCrop ? living::kRootSpoil : 1.0;
    const double counted = 1.0 - culture::kRecordKeeps * detail::record_level(g);  // records: less food goes astray
    const double rate[kKinds] = {(kSpoilGrain + (kSpoilGrainSalted - kSpoilGrain) * m) * granary_spoil(g) * pottery_spoil(g) *
                                     (1 - 0.12 * mineral_share(g, kSulfur)) * (1 - kGlasswoodStores * mineral_share(g, kGlasswood)) * root,
                                 kSpoilMeat + (kSpoilMeatSalted - kSpoilMeat) * m,
                                 std::min(kSpoilFish + (kSpoilFishSalted - kSpoilFish) * m, kSpoilFish * drying_spoil(g)),
                                 kSpoilSalt,
                                 kSpoilTimber,
                                 kSpoilFiber,
                                 0, 0, 0.12, 0, 0, 0, 0, 0,
                                 kSpoilWool,
                                 (kSpoilWild + (kSpoilWildSalted - kSpoilWild) * m) * pottery_spoil(g),
                                 0, 0, 0};
    double food = 0.0;
    for (int k = 0; k < kKinds; ++k) {
        const double before = g.econ.stock[k];
        const bool cured = k == kLivestock || k == kFish || k == kWild;  // what smoke keeps
        const double smoke = !cured ? 1.0 : (g.survival.fire && g.survival.preserve ? 0.45 : 1.0) * larder_spoil(g);
        const double lost = before * rate[k] * years * smoke * (is_food(k) ? counted : 1.0);
        g.econ.stock[k] = std::max(0.0, before - lost);
        sync_imported_shrink(g, k, before);
        g.econ.year.write().spoiled[k] += lost;
        if (is_food(k)) food += lost;
    }
    g.stores = std::max(0.0, g.stores - food);
}

double econ_cache_food(Group &g, double amount) {
    const double have = food_stock(g);
    amount = std::clamp(amount, 0.0, have);
    if (amount <= 0.0) return 0.0;
    for (const int k : kFoodKinds) g.survival.cache[k] += g.econ.stock[k] * (amount / have);
    econ_take(g, amount, false);
    return amount;
}

void econ_recover_cache(Group &g) {
    for (const int k : kFoodKinds) {
        const double amount = g.survival.cache[k];
        g.econ.stock[k] += amount;
        g.econ.year.write().other[k] += amount;
        g.stores += amount;
    }
    g.survival.cache = {};
    g.survival.cache_cell = -1;
}

// No room in the granaries: what is beyond them rots.
void econ_cap(Group &g, double cap) {
    if (g.stores <= cap) return;
    const double have = food_stock(g);
    const double over = g.stores - cap;
    if (have > 0.0)
        for (const int k : kFoodKinds) {
            const double before = g.econ.stock[k];
            const double t = before * over / have;
            g.econ.stock[k] = std::max(0.0, before - t);
            sync_imported_shrink(g, k, before);
            g.econ.year.write().spoiled[k] += t;
        }
    g.stores = cap;
}

double timber_store_factor(const Group &g) { return kStoreWithoutTimber + (1.0 - kStoreWithoutTimber) * g.econ.timber_met; }
double timber_growth_factor(const Group &g) {
    return kGrowthWithoutTimber + (1.0 - kGrowthWithoutTimber) * g.econ.timber_met;
}

double wool_need(const Group &g, const LandYield &y) {
    const double cold = std::clamp((kWoolWarmLand - y.temp_c) / (kWoolWarmLand - kWoolColdLand), 0.0, 1.0);
    const bool town = !g.survival.mobile() && g.rank >= static_cast<int32_t>(SettlementLevel::Town);
    return kNeedWool * cold + (town ? kWoolCloth * weavers(g) : 0.0);
}

int salt_source(SocietyWorld &world, int cell, const std::vector<int32_t> &edited, bool add) {
    const auto has_salt = [&](int c) {
        return std::find(edited.begin(), edited.end(), c) != edited.end() ? add : world.land(c).salt;
    };
    if (has_salt(cell)) return cell;
    const HexGrid &grid = world.grid();
    for (int e = grid.neighbor_begin(cell); e < grid.neighbor_end(cell); ++e) {
        const int neighbor = grid.neighbor(e);
        if (has_salt(neighbor)) return neighbor;
    }
    return -1;
}

double salt_basin(SocietyWorld &world, int cell) {
    return world.wonder_near(cell, wonders::kMirrorBasin);
}

// What a hand makes in a year of each non-food good on this land.
double make_rate(SocietyWorld &world, int cell, int k, const Group *g) {
    const LandYield &y = world.land(cell);
    switch (k) {
        case kSalt: {
            if (const double pan = salt_basin(world, cell); pan > 0.0) return kSaltMake * (1.0 + 0.6 * pan);
            return salt_source(world, cell) >= 0 ? kSaltMake : 0.0;
        }
        case kTimber: return kTimberBase + kTimberForest * y.forest;
        case kFiber:  // Living Resources: what they sow for fibre adds to what the wild gives
            return kFiberBase + kFiberTropics * fiber_index(y.rain_mm, y.temp_c) +
                   (g ? living::kFibreCrop * living::fibre_factor(world, *g) : 0.0);
        case kWool:  // shorn from the flock they keep, as well as it thrives on their land
            return g ? kWoolMake * living::wool_factor(world, *g) : 0.0;
        default: return 0.0;
    }
}

bool makes_well(SocietyWorld &world, int cell, int k, const Group *g) {
    const double ref = k == kSalt ? kSaltRef : k == kTimber ? kTimberRef : k == kFiber ? kFiberRef : k == kWool ? kWoolRef : 0.0;
    return ref > 0.0 && make_rate(world, cell, k, g) / ref >= kSpecialtyRatio;
}

// What this season does to it: a flooded pan has no crust to cut, and those who hold the glass trees sacred,
// or keep away from them, cut none.
double season_rate(Ctx &x, const Group &g, int k) {
    if (k == kGlasswood) return kGlasswoodMake * x.world.wonder_near(g.cell, wonders::kGlasswood) * x.s.wonders.harvests(g.people, g.cell, x.world);
    const double rate = make_rate(x.world, g.cell, k, &g);
    if (k == kSalt && salt_basin(x.world, g.cell) > 0.0)
        return rate * std::clamp(1.8 * (1.0 - wonders::flood(x.world, g.cell, 0.25 * x.s.season_of_year() + 0.125)), 0.1, 1.5);
    return rate;
}

// Of the goods their land makes well, the one others ask them for most (or,
// when no one asks, the one it makes best).
int specialty_of(SocietyWorld &world, int cell, const std::array<double, kKinds> &asked, const Group *g) {
    const int goods[4] = {kSalt, kTimber, kFiber, kWool};
    const double refs[4] = {kSaltRef, kTimberRef, kFiberRef, kWoolRef};
    int best = -1;
    double best_asked = 0.0, best_r = 0.0;
    for (int i = 0; i < 4; ++i) {
        if (!makes_well(world, cell, goods[i], g)) continue;
        const double r = make_rate(world, cell, goods[i], g) / refs[i];
        const double a = asked[goods[i]];
        if (best < 0 || a > best_asked || (a == best_asked && r > best_r)) {
            best = goods[i];
            best_asked = a;
            best_r = r;
        }
    }
    return best;
}

// Producers can work a bed for export even when they have no local use.
// Phase 4: seats, hierarchical societies, and prosperous towns demand rare goods for standing;
// demand rises and falls with hierarchy, size, and surplus.
static double local_need_with_people(const Group &g, const LandYield &y, int k, const People *pp) {
    // Villages ask for wares once they have been sent some or make their own: not for what they have never seen.
    if (k == kWares)
        return g.way == Way::Farming && (g.econ.stock[kWares] > 0.0 || g.econ.last->used[kWares] > 0.0 || g.econ.year->in[kWares] > 0.0 ||
                                         g.econ.last->in[kWares] > 0.0 || g.works.open())
                   ? need_of(k)
                   : 0.0;
    if (k == kGuano && g.way != Way::Farming) return 0;
    if (k == kLead && y.forage_water <= 0) return 0;
    if (k == kSulfur && g.way != Way::Farming && g.econ.stock[kGrain] <= 0) return 0;
    if (k == kTimber) return kNeedTimber * (1 - 0.2 * mineral_share(g, kCoal)) * needs_timber(g);
    if (k == kFiber) return kNeedFiber * needs_fiber(g);
    if (k == kWool) return wool_need(g, y);
    if (k == kTin) {
        const bool uses_copper = g.culture.knows(culture::kCopperWork) || g.culture.knows(culture::kBronze) ||
                                 mineral_share(g, kCopper) > 0.05;
        return need_of(kTin) * (uses_copper ? 1.5 : 0.35);
    }
    if (is_standing(k)) {
        const bool seat = pp && pp->culture.polity == culture::Polity::Chiefs && pp->culture.seat == g.id;
        const double hier = pp ? pp->culture.hierarchy : 0.0;
        const double town = std::clamp((g.population - 250.0) / 1400.0, 0.0, 1.0);
        double mult = 0.25 + 1.8 * hier + 1.1 * town + (seat ? 2.4 : 0.0);
        if (k == kObsidian && !g.culture.uses(culture::kIronWork) && !g.culture.uses(culture::kBronze))
            mult = std::max(mult, 0.85);
        if (k == kLodestone && (y.coast || (pp && pp->sail_since >= 0.0)))
            mult += 1.4;
        if (g.econ.hungry_year && !(k == kObsidian && !g.culture.uses(culture::kIronWork)))
            mult *= 0.25;
        return need_of(k) * mult;
    }
    return need_of(k);
}

static double local_need(const Group &g, const LandYield &y, int k, const Society *s = nullptr) {
    return local_need_with_people(g, y, k, (s && is_standing(k)) ? s->people_of(g.people) : nullptr);
}

// A season of crafts and quarrying: made in the off-season for their own
// needs (and their specialty with any hands to spare), more by the hands
// taken from food work for the specialty; then used, and spoiled.
void econ_crafts(Ctx &x, Group &g) {
    SocietyWorld &world = x.world;
    const double n = std::max(g.population, 0.0);
    const WorkedOre wo = prospect_ore(x, g);
    const uint32_t worked = wo.mask;
    const LandYield &y = world.land(g.cell);
    const People *pp = x.s.people_of(g.people);
    double want_hands[kCraftCount] = {}, rate[kCraftCount] = {}, need[kCraftCount] = {}, loc[kCraftCount] = {};
    double sort_key[kCraftCount] = {};
    double total = 0.0;
    const double grove = x.s.active_project(Society::SacredGrove, g.id) ? 0.8 : 1.0;
    for (int i = 0; i < kCraftCount; ++i) {
        const int k = kCraftGoods[i];
        const double rare_mult = is_rare(k) ? 2.0 : 1.0;
        rate[i] = k == kWares ? 0.0 : !is_mineral(k) ? season_rate(x, g, k) :
                  (worked & (1u << k)) ? 125.0 * rare_mult * need_of(k) * wo.factor[k] : 0.0;
        if (k == kTimber)
            rate[i] *= (1 + 0.10 * mineral_share(g, kCopper) + 0.18 * mineral_share(g, kIron) +
                        0.08 * mineral_share(g, kObsidian)) * timber_tools(g) * grove;
        loc[i] = local_need_with_people(g, y, k, pp);
        need[i] = n * loc[i] * 0.25;
        const double works = industry::input_wanted(g, k) * 0.25;  // what its workshops and engines will use
        // Wool and standing goods follow local need; rare mineral exporters also stock up for trade orders.
        const double keep = (k == kWool || is_standing(k) || k == kTin) ? loc[i] : need_of(k);
        const double export_want = ((is_mineral(k) && (worked & (1u << k))) || (k == kGlasswood && rate[i] > 0.0))
                                       ? std::min(n * need_of(k) * (is_rare(k) ? 14.0 : (k == kIron || k == kCoal) ? 40.0 : 4.0),
                                                  0.35 * (g.econ.last->asked[k] + g.econ.year->asked[k]))
                                       : 0.0;
        const double gap = std::max(0.0, n * keep * (is_mineral(k) ? 2.0 : kKeepGoodsYears) + export_want + 4.0 * works - g.econ.stock[k]);
        // What trade brought last year they count on, and make less of themselves;
        // a good that comes by an open route they leave to trade altogether.
        const double coming = 0.25 * g.econ.last->in[k];
        const double want = (g.econ.buys >> k) & 1u ? 0.0 : std::max(0.0, need[i] + works + (is_mineral(k) ? 0.5 : 0.25) * gap - coming);
        want_hands[i] = rate[i] > 0.0 ? want / rate[i] : 0.0;
        sort_key[i] = need[i] > 0.0 && rate[i] > 0.0 ? want_hands[i] / need[i] : 1e18;
        total += want_hands[i];
    }
    // The off-season's hands go first to what comes easiest to them (fewest
    // hands for the need), then to the rest while hands last.
    // Everyone's off-season, and the makers' whole year.
    const double home = n * (kHomeHands + culture::kMakerGoods * craft_people(g)) * 0.25;
    int order[kCraftCount];
    for (int i = 0; i < kCraftCount; ++i) order[i] = i;
    // A worked bed comes first: digging what a village uses takes about one hand in a hundred, and left in
    // turn behind timber it was never dug at all (Phase 8 found no metal worked on any planet).
    std::sort(order, order + kCraftCount, [&](int p, int q) {
        const bool pm = is_mineral(kCraftGoods[p]) && want_hands[p] > 0.0, qm = is_mineral(kCraftGoods[q]) && want_hands[q] > 0.0;
        if (pm != qm) return pm;
        return sort_key[p] != sort_key[q] ? sort_key[p] < sort_key[q] : p < q;
    });
    double left = home;
    for (const int i : order) {
        const int k = kCraftGoods[i];
        const double hands = std::min(left, want_hands[i]);
        left -= hands;
        const double made = hands * rate[i];
        g.econ.stock[k] += made;
        g.econ.year.write().made[k] += made;
        g.econ.flow.write().season_made[k] += made;
        if (made > 0.0 && is_mineral(k) && wo.reserve[k] > 0.0)
            draw_ore(x, g, wo.root[k], k, made, wo.reserve[k]);
    }
    if (g.econ.specialty >= 0) {
        const double spare = std::max(0.0, home - total);
        const double hands = spare + n * g.econ.craft * 0.25;
        const double made = hands * season_rate(x, g, g.econ.specialty) * (g.econ.specialty == kTimber ? grove : 1.0);
        g.econ.stock[g.econ.specialty] += made;
        g.econ.year.write().made[g.econ.specialty] += made;
        g.econ.flow.write().season_made[g.econ.specialty] += made;
    }
    for (int i = 0; i < kCraftCount; ++i) {
        const int k = kCraftGoods[i];
        const double before_use = g.econ.stock[k];
        // Workshops and engines hold back what they work, up to half: households do not burn it all first.
        const double held = std::min(industry::input_wanted(g, k) * 0.25, 0.5 * before_use);
        const double used = std::min(before_use - held, need[i]);
        g.econ.stock[k] = std::max(0.0, before_use - used);
        sync_imported_shrink(g, k, before_use);
        g.econ.year.write().used[k] += used;
        g.econ.flow.write().season_used[k] += used;
        const double cap_mult = (is_rare(k) && (((worked >> k) & 1u) || (k == kGlasswood && rate[i] > 0.0))) ? 12.0 : (is_standing(k) ? 4.0 : 1.0);
        const double most = n * std::max(need_of(k), loc[i]) * kMaxGoodsYears * cap_mult + 2.0 * industry::input_wanted(g, k);
        if (g.econ.stock[k] > most) {
            const double before_cap = g.econ.stock[k];
            g.econ.year.write().spoiled[k] += before_cap - most;
            g.econ.stock[k] = most;
            sync_imported_shrink(g, k, before_cap);
        }
    }
    works_season(x, g);
}

// A new village takes its share of the old one's goods, and its habits.
void econ_split(Group &from, Group &to, double share) {
    for (int k = 0; k < kKinds; ++k) {
        const double t = from.econ.stock[k] * share;
        const double t_imp = std::min(t, from.econ.flow->imported_stock[k] * share);
        from.econ.stock[k] -= t;
        from.econ.flow.write().imported_stock[k] = std::max(0.0, from.econ.flow->imported_stock[k] - t_imp);
        from.econ.year.write().other[k] -= t;
        to.econ.stock[k] += t;
        to.econ.flow.write().imported_stock[k] = std::min(to.econ.stock[k], to.econ.flow->imported_stock[k] + t_imp);
        to.econ.year.write().other[k] += t;
    }
    to.econ.flow.write().season_start_stock = to.econ.stock;
    to.econ.salt_met = from.econ.salt_met;
    to.econ.timber_met = from.econ.timber_met;
    to.econ.fiber_met = from.econ.fiber_met;
    to.econ.wool_met = from.econ.wool_met;
}

}  // namespace detail

// --- The trade network ---------------------------------------------------------------------------

namespace detail {

namespace {

inline uint64_t pack_pair_i32(int32_t a, int32_t b) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(a)) << 32) | static_cast<uint32_t>(b);
}

struct RouteKey {
    int32_t from = 0;
    int32_t to = 0;
    int32_t good = 0;
    bool operator==(const RouteKey &o) const { return from == o.from && to == o.to && good == o.good; }
};

struct RouteKeyHash {
    size_t operator()(const RouteKey &k) const noexcept {
        uint64_t h = pack_pair_i32(k.from, k.to);
        h ^= static_cast<uint64_t>(static_cast<uint32_t>(k.good)) * 0x9E3779B97F4A7C15ull;
        h = (h ^ (h >> 30)) * 0xbf58476d1ce4e5b9ull;
        h = (h ^ (h >> 27)) * 0x94d049bb133111ebull;
        return static_cast<size_t>(h ^ (h >> 31));
    }
};

Group *find_group(Society &s, int32_t id) { return s.group(id); }

Contact *contact_of(Society &s, int32_t pa, int32_t pb) {
    const int32_t a = std::min(pa, pb), b = std::max(pa, pb);
    for (Contact &c : s.contacts)
        if (c.a == a && c.b == b) return &c;
    return nullptr;
}

bool at_peace(const Ctx &x, const Contact *c) {
    return c && c->current && !c->war && x.now - c->last_raid_years >= peoples::kRaidYears;
}

// Whether a stormy year closes the crossing at `cell` in year `y`: storms come
// seeded, in spells.
bool storm_year(uint64_t seed, int32_t cell, int64_t y) {
    auto base = [&](int64_t yy) { return unit(key_of(seed, 0x570A, static_cast<uint64_t>(cell), static_cast<uint64_t>(yy))) < kStormChance; };
    auto goes = [&](int64_t yy) { return unit(key_of(seed, 0x570B, static_cast<uint64_t>(cell), static_cast<uint64_t>(yy))) < kStormGoesOn; };
    return base(y) || (base(y - 1) && goes(y)) || (base(y - 2) && goes(y - 1) && goes(y));
}

double link_weight(const TradeLink &l, int k, bool salted) {
    const Carry &c = carry_of(k, salted);
    // The wheel: carts lose less of a load overland.
    const double handling = l.common_measure ? 0.75 : 1.0;
    const double port = ((l.sea > 0.0 ? 2.0 : 0.0) + (l.river > 0.0 ? 1.0 : 0.0)) * c.port;
    const double packing = (l.common_measure ? 0.9 : 1.0) * (l.maintained_approach ? 0.9 : 1.0);
    const double road = l.rail ? industry::kRailLoss : 1.0 - culture::kCartLand * l.carts;
    const double water = l.steam ? industry::kShipLoss : 1.0 - culture::kOutriggerSea * l.outriggers;
    return l.land * c.land * road * packing + l.river * c.river + l.sea * c.sea * water + port * handling;
}

// Sample each directed drainage edge at most once per network refresh. Land
// connections stay on the existing settlement graph. A transfer is possible
// only where an actual land or sea link meets a river link at a settlement.
class RiverWater {
public:
    RiverWater(Ctx &x, int64_t season, double from, double to)
        : x_(x), season_(season), from_(from), to_(to),
          known_cos_(std::cos(std::min(kPi, x.s.known_km / x.world.radius_km()))),
          cell_km_(std::sqrt(4.0 * kPi / x.world.grid().cell_count()) * x.world.radius_km()) {
        const size_t n = static_cast<size_t>(x.world.grid().cell_count());
        if (stamp_vec().size() != n) {
            stamp_vec().assign(n, 0);
            val_vec().assign(n, 0.0);
            stamp_cur() = 0;
        }
        if (++stamp_cur() == 0) {
            std::fill(stamp_vec().begin(), stamp_vec().end(), 0);
            stamp_cur() = 1;
        }
        stamp_ = stamp_cur();
    }

    double days(int c) {
        const Drainage &d = x_.world.drainage();
        const int to = d.receiver[c];
        if (to < 0 || !d.land[to] || (!d.river(c) && !(d.lake[c] && d.lake[to]))) return 0.0;
        auto &st = stamp_vec();
        auto &vl = val_vec();
        if (st[static_cast<size_t>(c)] == stamp_) return vl[static_cast<size_t>(c)];
        const HexGrid &grid = x_.world.grid();
        double cost = 0.0;
        auto known = [&](int k) {
            return dot(grid.center(k), x_.world.home()) >= known_cos_ ||
                   (static_cast<size_t>(k) < x_.s.known.size() && (x_.s.known[k] & Society::kKnown));
        };
        if (known(c) && known(to)) {
            const double length = x_.world.distance_km(c, to);
            const int year = static_cast<int>(season_ / people::kSeasons);
            const double ratio = x_.world.season_weather(c, year, season_, from_, to_, x_.s.events).river;
            const RiverReach reach = river_reach(d, x_.world.elevation(), c, length, ratio);
            if (reach.navigable()) cost = (0.30 + 0.14 * std::abs(reach.slope_m_per_km)) * length / cell_km_;
        }
        st[static_cast<size_t>(c)] = stamp_;
        vl[static_cast<size_t>(c)] = cost;
        return cost;
    }

private:
    struct WaterScratch {
        std::vector<uint32_t> stamps;
        std::vector<double> vals;
        uint32_t cur = 0;
    };
    static WaterScratch &water_scratch() {
        static const ThreadScratch<WaterScratch> s;
        return s.get();
    }
    static std::vector<uint32_t> &stamp_vec() { return water_scratch().stamps; }
    static std::vector<double> &val_vec() { return water_scratch().vals; }
    static uint32_t &stamp_cur() { return water_scratch().cur; }
    Ctx &x_;
    int64_t season_;
    double from_, to_, known_cos_, cell_km_;
    uint32_t stamp_ = 0;
};

void append_river_links(Ctx &x, RiverWater &water) {
    Society &s = x.s;
    const Drainage &d = x.world.drainage();
    const HexGrid &grid = x.world.grid();
    const size_t n_cells = static_cast<size_t>(grid.cell_count());

    struct CgScratch {
        std::vector<uint32_t> stamp;
        std::vector<int32_t> slot;
        uint32_t cur = 0;
    };
    static const ThreadScratch<CgScratch> cg_scratch;
    CgScratch &cg = cg_scratch.get();
    std::vector<uint32_t> &cg_stamp = cg.stamp;
    std::vector<int32_t> &cg_slot = cg.slot;
    uint32_t &cg_cur = cg.cur;
    if (cg_stamp.size() != n_cells) {
        cg_stamp.assign(n_cells, 0);
        cg_slot.assign(n_cells, -1);
        cg_cur = 0;
    }
    if (++cg_cur == 0) {
        std::fill(cg_stamp.begin(), cg_stamp.end(), 0);
        cg_cur = 1;
    }

    // Compact flat storage for groups on river/lake cells (preserves ascending gi order).
    std::vector<int32_t> cg_count;
    cg_count.reserve(s.groups.size() + 8);
    std::vector<std::pair<int32_t, size_t>> cg_raw;
    cg_raw.reserve(s.groups.size());
    std::vector<size_t> boat_groups;
    boat_groups.reserve(s.groups.size());

    for (size_t gi = 0; gi < s.groups.size(); ++gi) {
        const Group &g = s.groups[gi];
        if (g.survival.mobile() || g.merged) continue;  // bands and camps keep no boats on the river, nor an aggregate's villages
        bool near_lake = false;
        for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e) {
            if (d.lake[grid.neighbor(e)] != 0) {
                near_lake = true;
                break;
            }
        }
        if (d.river(g.cell) || d.lake[g.cell] || near_lake ||
            std::any_of(d.donors.begin() + d.donor_offsets[g.cell], d.donors.begin() + d.donor_offsets[g.cell + 1],
                        [&](int c) { return d.river(c) || d.lake[c]; })) {
            const size_t gc = static_cast<size_t>(g.cell);
            if (cg_stamp[gc] != cg_cur) {
                cg_stamp[gc] = cg_cur;
                cg_slot[gc] = static_cast<int32_t>(cg_count.size());
                cg_count.push_back(0);
            }
            const int32_t slot = cg_slot[gc];
            ++cg_count[static_cast<size_t>(slot)];
            cg_raw.emplace_back(slot, gi);
            if (keeps_boats(g)) boat_groups.push_back(gi);
        }
    }
    if (cg_count.size() < 2 || boat_groups.empty()) return;
    std::vector<int32_t> cg_off(cg_count.size() + 1, 0);
    for (size_t i = 0; i < cg_count.size(); ++i) cg_off[i + 1] = cg_off[i] + cg_count[i];
    std::vector<size_t> cg_groups(static_cast<size_t>(cg_off.back()));
    std::vector<int32_t> cg_cur_pos = cg_off;
    for (const auto &[slot, gi] : cg_raw) cg_groups[static_cast<size_t>(cg_cur_pos[static_cast<size_t>(slot)]++)] = gi;

    // Build a compact graph covering only river/lake cells within kLinkReach of boat_groups.
    // Multi-source Dijkstra evaluates water.days() serially (season_weather updates caches lazily)
    // and avoids expanding far beyond reach.
    struct CompactEdge {
        int32_t to;
        double step;
    };
    struct AdjFixed {
        CompactEdge e[8];
        uint8_t n = 0;
    };
    struct DiscoverItem {
        double dist;
        int32_t cell;
        int32_t u;
        bool operator>(const DiscoverItem &o) const {
            return dist != o.dist ? dist > o.dist : cell > o.cell;
        }
    };
    struct NoScratch {
        std::vector<uint32_t> stamp;
        std::vector<int32_t> idx;
        uint32_t cur = 0;
    };
    static const ThreadScratch<NoScratch> no_scratch;
    NoScratch &no = no_scratch.get();
    std::vector<uint32_t> &no_stamp = no.stamp;
    std::vector<int32_t> &no_idx = no.idx;
    uint32_t &no_cur = no.cur;
    if (no_stamp.size() != n_cells) {
        no_stamp.assign(n_cells, 0);
        no_idx.assign(n_cells, -1);
        no_cur = 0;
    }
    if (++no_cur == 0) {
        std::fill(no_stamp.begin(), no_stamp.end(), 0);
        no_cur = 1;
    }
    std::vector<int32_t> node_cell;
    node_cell.reserve(boat_groups.size() * 8 + 16);
    std::vector<double> min_dist;
    min_dist.reserve(boat_groups.size() * 8 + 16);
    std::vector<AdjFixed> temp_adj;
    temp_adj.reserve(boat_groups.size() * 8 + 16);
    std::vector<DiscoverItem> disc_heap;
    disc_heap.reserve(boat_groups.size() * 4 + 64);
    auto disc_cmp = std::greater<DiscoverItem>{};

    for (const size_t bi : boat_groups) {
        const int32_t c = s.groups[bi].cell;
        const size_t cs = static_cast<size_t>(c);
        if (no_stamp[cs] != no_cur) {
            const int32_t u = static_cast<int32_t>(node_cell.size());
            no_stamp[cs] = no_cur;
            no_idx[cs] = u;
            node_cell.push_back(c);
            min_dist.push_back(0.0);
            temp_adj.emplace_back();
            disc_heap.push_back(DiscoverItem{0.0, c, u});
            std::push_heap(disc_heap.begin(), disc_heap.end(), disc_cmp);
        }
    }

    const double cell_km = std::sqrt(4.0 * kPi / grid.cell_count()) * x.world.radius_km();
    while (!disc_heap.empty()) {
        const DiscoverItem top = disc_heap.front();
        std::pop_heap(disc_heap.begin(), disc_heap.end(), disc_cmp);
        disc_heap.pop_back();
        const double dist_u = top.dist;
        const int32_t cell = top.cell;
        const int32_t u = top.u;
        if (dist_u > min_dist[static_cast<size_t>(u)]) continue;
        if (dist_u >= kLinkReach) continue;
        const int eb = grid.neighbor_begin(cell), ee = grid.neighbor_end(cell);
        for (int e = eb; e < ee; ++e) {
            const int to = grid.neighbor(e);
            double step = 0.0;
            const int source = d.receiver[cell] == to ? cell : (d.receiver[to] == cell ? to : -1);
            if (source >= 0) {
                step = water.days(source);
            } else if ((d.lake[cell] && d.lake[to] && d.lake_id[cell] >= 0 && d.lake_id[cell] == d.lake_id[to]) ||
                       (d.lake[cell] && !d.lake[to] && cg_stamp[static_cast<size_t>(to)] == cg_cur) ||
                       (!d.lake[cell] && d.lake[to] && cg_stamp[static_cast<size_t>(cell)] == cg_cur)) {
                // Direct crossing between neighboring cells of the same lake (or a
                // lakeside settlement stepping onto/off the lake) bridges river inlets,
                // outlets, and opposite-shore settlements without following the
                // priority-flood receiver tree.
                step = 0.30 * x.world.distance_km(cell, to) / cell_km;
            }
            if (step <= 0.0 || dist_u + step > kLinkReach) continue;
            const size_t ts = static_cast<size_t>(to);
            int32_t to_u;
            if (no_stamp[ts] != no_cur) {
                to_u = static_cast<int32_t>(node_cell.size());
                no_stamp[ts] = no_cur;
                no_idx[ts] = to_u;
                node_cell.push_back(to);
                min_dist.push_back(std::numeric_limits<double>::infinity());
                temp_adj.emplace_back();
            } else {
                to_u = no_idx[ts];
            }
            AdjFixed &af = temp_adj[static_cast<size_t>(u)];
            if (af.n < 8) af.e[af.n++] = CompactEdge{to_u, step};
            const double nd = dist_u + step;
            if (nd < min_dist[static_cast<size_t>(to_u)]) {
                min_dist[static_cast<size_t>(to_u)] = nd;
                disc_heap.push_back(DiscoverItem{nd, to, to_u});
                std::push_heap(disc_heap.begin(), disc_heap.end(), disc_cmp);
            }
        }
    }

    const int n_nodes = static_cast<int>(node_cell.size());
    if (n_nodes < 2) return;

    std::vector<int32_t> adj_offsets(static_cast<size_t>(n_nodes) + 1, 0);
    size_t total_edges = 0;
    for (int u = 0; u < n_nodes; ++u) {
        total_edges += temp_adj[static_cast<size_t>(u)].n;
        adj_offsets[static_cast<size_t>(u) + 1] = static_cast<int32_t>(total_edges);
    }
    std::vector<CompactEdge> adj_edges;
    adj_edges.reserve(total_edges);
    for (int u = 0; u < n_nodes; ++u) {
        const AdjFixed &af = temp_adj[static_cast<size_t>(u)];
        for (uint8_t k = 0; k < af.n; ++k) adj_edges.push_back(af.e[k]);
    }

    std::vector<int32_t> node_cg_slot(static_cast<size_t>(n_nodes), -1);
    for (int u = 0; u < n_nodes; ++u) {
        const size_t nc = static_cast<size_t>(node_cell[static_cast<size_t>(u)]);
        if (cg_stamp[nc] == cg_cur) node_cg_slot[static_cast<size_t>(u)] = cg_slot[nc];
    }

    std::vector<int32_t> boat_nodes(boat_groups.size());
    for (size_t bi = 0; bi < boat_groups.size(); ++bi) {
        boat_nodes[bi] = no_idx[static_cast<size_t>(s.groups[boat_groups[bi]].cell)];
    }

    std::unordered_map<uint64_t, const Contact *> contact_map;
    contact_map.reserve(s.contacts.size() * 2 + 1);
    for (const Contact &c : s.contacts) {
        const int32_t pa = std::min(c.a, c.b), pb = std::max(c.a, c.b);
        contact_map.emplace(pack_pair_i32(pa, pb), &c);
    }

    const int n_boat = static_cast<int>(boat_groups.size());
    std::vector<std::vector<TradeLink>> per_group_links(static_cast<size_t>(n_boat));
    auto run_range = [&](int begin, int end) {
        struct HeapItem {
            double cost;
            int32_t cell;
            int32_t u;
            bool operator>(const HeapItem &o) const {
                return cost != o.cost ? cost > o.cost : cell > o.cell;
            }
        };
        std::vector<double> dist(static_cast<size_t>(n_nodes), 0.0);
        std::vector<int32_t> prev(static_cast<size_t>(n_nodes), -1);
        std::vector<uint32_t> stamp(static_cast<size_t>(n_nodes), 0);
        std::vector<HeapItem> heap;
        heap.reserve(256);
        uint32_t cur_stamp = 0;
        auto cmp = std::greater<HeapItem>{};

        for (int bi = begin; bi < end; ++bi) {
            const Group &a = s.groups[boat_groups[static_cast<size_t>(bi)]];
            const int32_t start_u = boat_nodes[static_cast<size_t>(bi)];
            std::vector<TradeLink> &out_links = per_group_links[static_cast<size_t>(bi)];
            if (++cur_stamp == 0) {
                std::fill(stamp.begin(), stamp.end(), 0);
                cur_stamp = 1;
            }
            heap.clear();
            stamp[static_cast<size_t>(start_u)] = cur_stamp;
            dist[static_cast<size_t>(start_u)] = 0.0;
            prev[static_cast<size_t>(start_u)] = -1;
            heap.push_back(HeapItem{0.0, a.cell, start_u});
            std::push_heap(heap.begin(), heap.end(), cmp);

            while (!heap.empty()) {
                const HeapItem top = heap.front();
                std::pop_heap(heap.begin(), heap.end(), cmp);
                heap.pop_back();
                const double cost = top.cost;
                const int32_t u = top.u;
                if (cost > dist[static_cast<size_t>(u)]) continue;
                const int32_t cslot = node_cg_slot[static_cast<size_t>(u)];
                if (u != start_u && cslot >= 0) {
                    const int32_t gb = cg_off[static_cast<size_t>(cslot)];
                    const int32_t ge = cg_off[static_cast<size_t>(cslot) + 1];
                    for (int32_t kgi = gb; kgi < ge; ++kgi) {
                        const Group *b = &s.groups[cg_groups[static_cast<size_t>(kgi)]];
                        if (b->id < a.id && keeps_boats(*b)) continue;
                        if (a.people != b->people) {
                            const int32_t pa = std::min(a.people, b->people), pb = std::max(a.people, b->people);
                            const auto cit = contact_map.find(pack_pair_i32(pa, pb));
                            const Contact *cc = cit != contact_map.end() ? cit->second : nullptr;
                            if (!at_peace(x, cc)) continue;
                        }
                        TradeLink link;
                        link.a = std::min(a.id, b->id);
                        link.b = std::max(a.id, b->id);
                        link.river = cost;
                        for (int32_t cur = u; cur >= 0; cur = prev[static_cast<size_t>(cur)])
                            link.path.push_back(node_cell[static_cast<size_t>(cur)]);
                        if (a.id < b->id) std::reverse(link.path.begin(), link.path.end());
                        link.modes.assign(link.path.size() - 1, TravelMode::River);
                        out_links.push_back(std::move(link));
                    }
                }
                const int32_t eb = adj_offsets[static_cast<size_t>(u)];
                const int32_t ee = adj_offsets[static_cast<size_t>(u) + 1];
                for (int32_t ei = eb; ei < ee; ++ei) {
                    const CompactEdge &edge = adj_edges[static_cast<size_t>(ei)];
                    const double nd = cost + edge.step;
                    if (nd > kLinkReach) continue;
                    const int32_t to_u = edge.to;
                    if (stamp[static_cast<size_t>(to_u)] == cur_stamp && dist[static_cast<size_t>(to_u)] <= nd) continue;
                    stamp[static_cast<size_t>(to_u)] = cur_stamp;
                    dist[static_cast<size_t>(to_u)] = nd;
                    prev[static_cast<size_t>(to_u)] = u;
                    heap.push_back(HeapItem{nd, node_cell[static_cast<size_t>(to_u)], to_u});
                    std::push_heap(heap.begin(), heap.end(), cmp);
                }
            }
        }
    };

    const int threads = std::max(1, parallel_threads());
    if (n_boat <= 16 || n_nodes <= 256 || threads <= 1) {
        run_range(0, n_boat);
    } else {
        const int chunk = std::max(1, (n_boat + threads - 1) / threads);
        parallel_for(n_boat, threads, run_range, chunk);
    }

    for (auto &vec : per_group_links) {
        s.links.insert(s.links.end(), std::make_move_iterator(vec.begin()), std::make_move_iterator(vec.end()));
    }
}

}  // namespace

// Ferries and bridges by river cell. A village that keeps boats runs a ferry at the river cell it
// stands on, or at the neighbouring river cell with the most water.
CrossingServices services_of(const Society &s, SocietyWorld &world) {
    CrossingServices out;
    const Drainage &d = world.drainage();
    const HexGrid &grid = world.grid();
    auto can_cross = [&](int c) { return d.land[c] && !d.lake[c] && d.river(c) && d.receiver[c] >= 0; };
    for (const Group &g : s.groups) {
        if (g.survival.mobile() || !keeps_boats(g)) continue;
        int at = can_cross(g.cell) ? g.cell : -1;
        if (at < 0)
            for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e) {
                const int k = grid.neighbor(e);
                if (can_cross(k) && (at < 0 || d.flow_km3[k] > d.flow_km3[at] || (d.flow_km3[k] == d.flow_km3[at] && k < at))) at = k;
            }
        if (at >= 0) out.emplace(at, CrossingKind::Ferry);
    }
    for (const Bridge &b : s.bridges)
        if (b.cell >= 0 && b.cell < d.cells && d.river(b.cell) && !d.lake[b.cell]) out[b.cell] = CrossingKind::Bridge;
    return out;
}

namespace {

bool path_passable(Ctx &x, const Route &r, RiverWater &water) {
    const Group *from = x.s.group(r.from), *to = x.s.group(r.to);
    if (!from || !to || r.path.empty() || r.path.front() != from->cell || r.path.back() != to->cell ||
        r.modes.size() + 1 != r.path.size())
        return false;
    const Drainage &d = x.world.drainage();
    for (size_t i = 0; i < r.modes.size(); ++i) {
        const int a = r.path[i], b = r.path[i + 1];
        switch (r.modes[i]) {
            case TravelMode::River:
                if (d.receiver[a] == b ? water.days(a) <= 0.0 : d.receiver[b] != a || water.days(b) <= 0.0)
                    return false;
                break;
            case TravelMode::Land:
                if (!d.land[a] || !d.land[b] || d.lake[a] || d.lake[b]) return false;
                break;
            case TravelMode::Sea:
                if (d.land[a] && d.land[b]) return false;
                break;
        }
    }
    return true;
}

struct Net {
    struct Edge {
        int32_t to = -1;
        int32_t li = -1;
        double land = 0.0, river = 0.0, sea = 0.0;
        float carts = 0.0f, outriggers = 0.0f;
        uint8_t flags = 0;  // 1: common_measure, 2: maintained_approach, 4: a line, 8: steamers
    };
    size_t n_nodes = 0;
    std::vector<int32_t> index;    // group id -> index (or -1)
    std::vector<int32_t> adj_off;  // CSR offsets (n_nodes + 1)
    std::vector<Edge> adj_edges;   // compact contiguous edges
    std::vector<uint8_t> open;     // per link: usable now
};

inline double edge_weight(const Net::Edge &e, const Carry &c) {
    const bool cm = (e.flags & 1u) != 0u;
    const bool ma = (e.flags & 2u) != 0u;
    const double handling = cm ? 0.75 : 1.0;
    const double port = ((e.sea > 0.0 ? 2.0 : 0.0) + (e.river > 0.0 ? 1.0 : 0.0)) * c.port;
    const double packing = (cm ? 0.9 : 1.0) * (ma ? 0.9 : 1.0);
    const double road = (e.flags & 4u) != 0u ? industry::kRailLoss : 1.0 - culture::kCartLand * e.carts;
    const double water = (e.flags & 8u) != 0u ? industry::kShipLoss : 1.0 - culture::kOutriggerSea * e.outriggers;
    return e.land * c.land * road * packing + e.river * c.river + e.sea * c.sea * water + port * handling;
}

}  // namespace

// Why a link can't be used now ("" when it can).
std::string link_closed(Ctx &x, const TradeLink &l, const std::vector<int32_t> *index) {
    Society &s = x.s;
    auto lookup = [&](int32_t id) -> const Group * {
        if (!index) return find_group(s, id);
        if (id < 0 || id >= static_cast<int32_t>(index->size()) || (*index)[id] < 0) return nullptr;
        return &s.groups[(*index)[id]];
    };
    const Group *a = lookup(l.a), *b = lookup(l.b);
    if (!a || !b) return "a village on the way is gone";
    if (a->survival.mobile() || b->survival.mobile()) return "one end of the route has become a camp";
    if (l.path.empty() || l.path.front() != a->cell || l.path.back() != b->cell)
        return "a village on the way has moved";
    if (civic::gates_shut(*a, x.now) || civic::gates_shut(*b, x.now)) return "gates shut against sickness";
    if (a->people != b->people) {
        const Contact *c = contact_of(s, a->people, b->people);
        if (!c || !c->current) return "they no longer reach each other";
        if (c->war) return "war between " + who(x, a->people) + " and " + who(x, b->people);
        if (x.now - c->last_raid_years < peoples::kRaidYears) return "raids between " + who(x, a->people) + " and " + who(x, b->people);
    }
    if (l.sea > 0.0) {
        const People *p = s.people_of(l.sailor);
        if (!p || p->sail_since < 0.0) return "no one sails it";
        // The sailing end must keep its boats.
        const Group *port = a->people == l.sailor ? a : b;
        if (port->econ.timber_met < kUpkeepMet || port->econ.fiber_met < kUpkeepMet)
            return "short of timber and fiber, the boats at " + town(*port) + " can't be kept";
        if (x.now < s.storm_until) return "storms close the sea";
        if (!s.stormlore.closures.empty() &&
            (s.stormlore.closed(x.world, l.port_a >= 0 ? l.port_a : l.path.front(), x.now) ||
             (l.port_b >= 0 && s.stormlore.closed(x.world, l.port_b, x.now))))
            return "storms close the sea";
        if (!l.steam && storm_year(x.world.seed(), l.port_a >= 0 ? l.port_a : l.path.front(), s.year_index()))
            return "storms close the sea";
    }
    if (l.river > 0.0 && !keeps_boats(*a) && !keeps_boats(*b))
        return "the river villages can't keep their boats";
    return "";
}

namespace {

bool link_is_open_fast(const Ctx &x, const TradeLink &l, const std::vector<int32_t> &index,
                       const std::vector<std::pair<uint64_t, Contact *>> &contacts,
                       const std::vector<const People *> &peoples) {
    const Society &s = x.s;
    const int32_t ia = (l.a >= 0 && l.a < static_cast<int32_t>(index.size())) ? index[static_cast<size_t>(l.a)] : -1;
    const int32_t ib = (l.b >= 0 && l.b < static_cast<int32_t>(index.size())) ? index[static_cast<size_t>(l.b)] : -1;
    if (ia < 0 || ib < 0) return false;
    const Group &a = s.groups[static_cast<size_t>(ia)];
    const Group &b = s.groups[static_cast<size_t>(ib)];
    if (a.survival.mobile() || b.survival.mobile()) return false;
    if (l.path.empty() || l.path.front() != a.cell || l.path.back() != b.cell) return false;
    if (civic::gates_shut(a, x.now) || civic::gates_shut(b, x.now)) return false;
    if (a.people != b.people) {
        const int32_t pa = std::min(a.people, b.people), pb = std::max(a.people, b.people);
        const uint64_t key = pack_pair_i32(pa, pb);
        const auto cit = std::lower_bound(contacts.begin(), contacts.end(), key,
                                          [](const auto &entry, uint64_t k) { return entry.first < k; });
        const Contact *c = (cit != contacts.end() && cit->first == key) ? cit->second : nullptr;
        if (!c || !c->current || c->war || x.now - c->last_raid_years < peoples::kRaidYears) return false;
    }
    if (l.sea > 0.0) {
        const People *p = (l.sailor >= 0 && l.sailor < static_cast<int32_t>(peoples.size()))
                              ? peoples[static_cast<size_t>(l.sailor)]
                              : nullptr;
        if (!p || p->sail_since < 0.0) return false;
        const Group &port = a.people == l.sailor ? a : b;
        if (port.econ.timber_met < kUpkeepMet || port.econ.fiber_met < kUpkeepMet) return false;
        if (x.now < s.storm_until) return false;
        if (!s.stormlore.closures.empty() &&
            (s.stormlore.closed(x.world, l.port_a >= 0 ? l.port_a : l.path.front(), x.now) ||
             (l.port_b >= 0 && s.stormlore.closed(x.world, l.port_b, x.now))))
            return false;
        if (!l.steam && storm_year(x.world.seed(), l.port_a >= 0 ? l.port_a : l.path.front(), s.year_index())) return false;
    }
    if (l.river > 0.0 && !keeps_boats(a) && !keeps_boats(b)) return false;
    return true;
}

Net build_net(Ctx &x, std::vector<int32_t> index, const std::vector<std::pair<uint64_t, Contact *>> &contacts,
              const std::vector<const People *> &peoples) {
    Society &s = x.s;
    Net net;
    net.n_nodes = s.groups.size();
    net.index = std::move(index);
    net.adj_off.assign(net.n_nodes + 1, 0);
    net.open.assign(s.links.size(), 0);
    for (size_t li = 0; li < s.links.size(); ++li) {
        const TradeLink &l = s.links[li];
        if (!link_is_open_fast(x, l, net.index, contacts, peoples)) continue;
        net.open[li] = 1;
        const int32_t ia = net.index[static_cast<size_t>(l.a)], ib = net.index[static_cast<size_t>(l.b)];
        ++net.adj_off[static_cast<size_t>(ia) + 1];
        ++net.adj_off[static_cast<size_t>(ib) + 1];
    }
    for (size_t i = 0; i < net.n_nodes; ++i) net.adj_off[i + 1] += net.adj_off[i];
    net.adj_edges.resize(static_cast<size_t>(net.adj_off[net.n_nodes]));
    std::vector<int32_t> cur = net.adj_off;
    for (size_t li = 0; li < s.links.size(); ++li) {
        if (!net.open[li]) continue;
        const TradeLink &l = s.links[li];
        const int32_t ia = net.index[static_cast<size_t>(l.a)], ib = net.index[static_cast<size_t>(l.b)];
        const uint8_t flags = static_cast<uint8_t>((l.common_measure ? 1u : 0u) | (l.maintained_approach ? 2u : 0u) |
                                                   (l.rail ? 4u : 0u) | (l.steam ? 8u : 0u));
        net.adj_edges[static_cast<size_t>(cur[static_cast<size_t>(ia)]++)] =
            Net::Edge{ib, static_cast<int32_t>(li), l.land, l.river, l.sea, l.carts, l.outriggers, flags};
        net.adj_edges[static_cast<size_t>(cur[static_cast<size_t>(ib)]++)] =
            Net::Edge{ia, static_cast<int32_t>(li), l.land, l.river, l.sea, l.carts, l.outriggers, flags};
    }
    return net;
}

struct Best {
    std::vector<double> dist;
    std::vector<int32_t> owner, prev, via;  // group indices; via: the link from prev
};

struct Best2 {
    std::vector<std::array<double, 2>> dist;
    std::vector<std::array<int32_t, 2>> owner, prev, prev_slot, via;
};

// From every supplier at once, the cheapest way (least lost) to every village.
Best nearest(const Ctx &x, const Net &net, const std::vector<uint8_t> &supplier, int k, bool salted) {
    (void)x;
    const size_t n = net.n_nodes;
    const Carry &c = carry_of(k, salted);
    Best b;
    b.dist.assign(n, std::numeric_limits<double>::infinity());
    b.owner.assign(n, -1);
    b.prev.assign(n, -1);
    b.via.assign(n, -1);
    using Item = std::pair<double, int32_t>;
    static const ThreadScratch<std::vector<Item>> open_scratch;
    std::vector<Item> &open = open_scratch.get();
    open.clear();
    if (open.capacity() < n) open.reserve(n);
    auto cmp = std::greater<Item>{};
    for (size_t i = 0; i < n; ++i)
        if (supplier[i]) {
            b.dist[i] = 0.0;
            b.owner[i] = static_cast<int32_t>(i);
            open.emplace_back(0.0, static_cast<int32_t>(i));
            std::push_heap(open.begin(), open.end(), cmp);
        }
    while (!open.empty()) {
        const auto [d, i] = open.front();
        std::pop_heap(open.begin(), open.end(), cmp);
        open.pop_back();
        if (d > b.dist[i]) continue;
        const int32_t eb = net.adj_off[static_cast<size_t>(i)];
        const int32_t ee = net.adj_off[static_cast<size_t>(i) + 1];
        for (int32_t ei = eb; ei < ee; ++ei) {
            const Net::Edge &edge = net.adj_edges[static_cast<size_t>(ei)];
            const double nd = d + edge_weight(edge, c);
            if (nd >= 1.0 - kMinDelivered || nd >= b.dist[edge.to]) continue;
            b.dist[edge.to] = nd;
            b.owner[edge.to] = b.owner[i];
            b.prev[edge.to] = i;
            b.via[edge.to] = edge.li;
            open.emplace_back(nd, edge.to);
            std::push_heap(open.begin(), open.end(), cmp);
        }
    }
    return b;
}

// Single multi-source Dijkstra keeping the two cheapest paths from distinct peoples at each node,
// answering "nearest supplier of another people" for every people in one pass.
Best2 nearest_other_people(const Ctx &x, const Net &net, const std::vector<uint8_t> &supplier, int k, bool salted) {
    const size_t n = net.n_nodes;
    const Carry &c = carry_of(k, salted);
    const double inf = std::numeric_limits<double>::infinity();
    Best2 b;
    b.dist.assign(n, {inf, inf});
    b.owner.assign(n, {-1, -1});
    b.prev.assign(n, {-1, -1});
    b.prev_slot.assign(n, {-1, -1});
    b.via.assign(n, {-1, -1});
    struct Heap2 {
        double d;
        int32_t node;
        int32_t owner;
        bool operator>(const Heap2 &o) const {
            if (d != o.d) return d > o.d;
            if (node != o.node) return node > o.node;
            return owner > o.owner;
        }
    };
    static const ThreadScratch<std::vector<Heap2>> open_scratch;
    std::vector<Heap2> &open = open_scratch.get();
    open.clear();
    if (open.capacity() < n * 2) open.reserve(n * 2);
    auto cmp = std::greater<Heap2>{};
    for (size_t i = 0; i < n; ++i)
        if (supplier[i]) {
            b.dist[i][0] = 0.0;
            b.owner[i][0] = static_cast<int32_t>(i);
            open.push_back(Heap2{0.0, static_cast<int32_t>(i), static_cast<int32_t>(i)});
            std::push_heap(open.begin(), open.end(), cmp);
        }
    while (!open.empty()) {
        const Heap2 top = open.front();
        std::pop_heap(open.begin(), open.end(), cmp);
        open.pop_back();
        const double d = top.d;
        const int32_t i = top.node;
        const int32_t own = top.owner;
        int slot = -1;
        if (b.owner[i][0] == own && b.dist[i][0] == d) slot = 0;
        else if (b.owner[i][1] == own && b.dist[i][1] == d) slot = 1;
        if (slot < 0) continue;
        const int32_t col = x.s.groups[own].people;
        const int32_t eb = net.adj_off[static_cast<size_t>(i)];
        const int32_t ee = net.adj_off[static_cast<size_t>(i) + 1];
        for (int32_t ei = eb; ei < ee; ++ei) {
            const Net::Edge &edge = net.adj_edges[static_cast<size_t>(ei)];
            const int32_t j = edge.to;
            const int32_t li = edge.li;
            const double nd = d + edge_weight(edge, c);
            if (nd >= 1.0 - kMinDelivered) continue;
            if (b.owner[j][0] >= 0 && x.s.groups[b.owner[j][0]].people == col) {
                if (nd < b.dist[j][0]) {
                    b.dist[j][0] = nd;
                    b.owner[j][0] = own;
                    b.prev[j][0] = i;
                    b.prev_slot[j][0] = slot;
                    b.via[j][0] = li;
                    open.push_back(Heap2{nd, j, own});
                    std::push_heap(open.begin(), open.end(), cmp);
                }
            } else if (nd < b.dist[j][0]) {
                b.dist[j][1] = b.dist[j][0];
                b.owner[j][1] = b.owner[j][0];
                b.prev[j][1] = b.prev[j][0];
                b.prev_slot[j][1] = b.prev_slot[j][0];
                b.via[j][1] = b.via[j][0];
                b.dist[j][0] = nd;
                b.owner[j][0] = own;
                b.prev[j][0] = i;
                b.prev_slot[j][0] = slot;
                b.via[j][0] = li;
                open.push_back(Heap2{nd, j, own});
                std::push_heap(open.begin(), open.end(), cmp);
            } else if (nd < b.dist[j][1]) {
                b.dist[j][1] = nd;
                b.owner[j][1] = own;
                b.prev[j][1] = i;
                b.prev_slot[j][1] = slot;
                b.via[j][1] = li;
                open.push_back(Heap2{nd, j, own});
                std::push_heap(open.begin(), open.end(), cmp);
            }
        }
    }
    return b;
}

// A route's way through the network now, as the links between its hops (empty if one is closed or gone).
std::vector<int32_t> hop_links(const Ctx &x, const Net &net, const std::vector<int32_t> &hops, int good, bool salted) {
    (void)x;
    const Carry &c = carry_of(good, salted);
    std::vector<int32_t> out;
    out.reserve(hops.size());
    for (size_t h = 0; h + 1 < hops.size(); ++h) {
        const int32_t a = hops[h], b = hops[h + 1];
        if (a < 0 || b < 0 || a >= static_cast<int32_t>(net.index.size()) || b >= static_cast<int32_t>(net.index.size()))
            return {};
        const int32_t ia = net.index[a], ib = net.index[b];
        if (ia < 0 || ib < 0) return {};
        int32_t found = -1;
        double cost = std::numeric_limits<double>::infinity();
        const int32_t eb = net.adj_off[static_cast<size_t>(ia)];
        const int32_t ee = net.adj_off[static_cast<size_t>(ia) + 1];
        for (int32_t ei = eb; ei < ee; ++ei) {
            const Net::Edge &edge = net.adj_edges[static_cast<size_t>(ei)];
            if (edge.to != ib) continue;
            const double weight = edge_weight(edge, c);
            if (weight >= cost) continue;
            found = edge.li;
            cost = weight;
        }
        if (found < 0) return {};
        out.push_back(found);
    }
    return out;
}

// Zero-allocation loss calculation along hops (forward or reversed), matching hop_links + route_loss.
bool hop_links_loss(const Net &net, const std::vector<int32_t> &hops, bool reversed, int good, bool salted, double &out_loss) {
    const Carry &c = carry_of(good, salted);
    double total = 0.0;
    const size_t m = hops.size();
    for (size_t h = 0; h + 1 < m; ++h) {
        const int32_t a = reversed ? hops[m - 1 - h] : hops[h];
        const int32_t b = reversed ? hops[m - 2 - h] : hops[h + 1];
        if (a < 0 || b < 0 || a >= static_cast<int32_t>(net.index.size()) || b >= static_cast<int32_t>(net.index.size()))
            return false;
        const int32_t ia = net.index[static_cast<size_t>(a)], ib = net.index[static_cast<size_t>(b)];
        if (ia < 0 || ib < 0) return false;
        int32_t found = -1;
        double cost = std::numeric_limits<double>::infinity();
        const int32_t eb = net.adj_off[static_cast<size_t>(ia)];
        const int32_t ee = net.adj_off[static_cast<size_t>(ia) + 1];
        for (int32_t ei = eb; ei < ee; ++ei) {
            const Net::Edge &edge = net.adj_edges[static_cast<size_t>(ei)];
            if (edge.to != ib) continue;
            const double weight = edge_weight(edge, c);
            if (weight >= cost) continue;
            found = edge.li;
            cost = weight;
        }
        if (found < 0) return false;
        total += cost;
    }
    out_loss = total;
    return true;
}

// Zero-allocation check matching hop_links + follows_links for open-route closure checks.
// Returns 0 if intact, 1 if a hop link is missing/closed, 2 if river way changed.
uint8_t check_route_broken(const Ctx &x, const Net &net, const Route &r, bool salted) {
    const Carry &c = carry_of(r.good, salted);
    const bool check_river = r.river > 0.0 && (r.carried_bits & 1u) == 0u;
    size_t offset = 0;
    bool river_same = true;
    for (size_t h = 0; h + 1 < r.hops.size(); ++h) {
        const int32_t a = r.hops[h], b = r.hops[h + 1];
        if (a < 0 || b < 0 || a >= static_cast<int32_t>(net.index.size()) || b >= static_cast<int32_t>(net.index.size()))
            return 1;
        const int32_t ia = net.index[a], ib = net.index[b];
        if (ia < 0 || ib < 0) return 1;
        int32_t found = -1;
        double cost = std::numeric_limits<double>::infinity();
        const int32_t eb = net.adj_off[static_cast<size_t>(ia)];
        const int32_t ee = net.adj_off[static_cast<size_t>(ia) + 1];
        for (int32_t ei = eb; ei < ee; ++ei) {
            const Net::Edge &edge = net.adj_edges[static_cast<size_t>(ei)];
            if (edge.to != ib) continue;
            const double weight = edge_weight(edge, c);
            if (weight >= cost) continue;
            found = edge.li;
            cost = weight;
        }
        if (found < 0) return 1;
        if (check_river && river_same) {
            const TradeLink &l = x.s.links[static_cast<size_t>(found)];
            if (offset + l.path.size() > r.path.size() || offset + l.modes.size() > r.modes.size()) {
                river_same = false;
            } else {
                const auto path_at = r.path.begin() + static_cast<ptrdiff_t>(offset);
                const auto mode_at = r.modes.begin() + static_cast<ptrdiff_t>(offset);
                if (l.a == a) {
                    if (!std::equal(l.path.begin(), l.path.end(), path_at) ||
                        !std::equal(l.modes.begin(), l.modes.end(), mode_at))
                        river_same = false;
                } else if (!std::equal(l.path.rbegin(), l.path.rend(), path_at) ||
                           !std::equal(l.modes.rbegin(), l.modes.rend(), mode_at)) {
                    river_same = false;
                }
                offset += l.modes.size();
            }
        }
    }
    if (check_river && (!river_same || offset != r.modes.size())) return 2;
    return 0;
}

// Flat open-addressed hash table for (from, to, good) -> route index (zero per-node allocations).
class RouteIndex {
public:
    struct Slot {
        RouteKey key;
        size_t val = 0;
        uint32_t stamp = 0;
    };

    void reset(size_t expected) {
        size_t want = 64;
        while (want < expected * 2 + 16) want <<= 1;
        if (slots_.size() < want) {
            slots_.assign(want, Slot{});
            cur_stamp_ = 1;
        } else if (++cur_stamp_ == 0) {
            for (Slot &sl : slots_) sl.stamp = 0;
            cur_stamp_ = 1;
        }
        mask_ = slots_.size() - 1;
        count_ = 0;
    }

    size_t find(const RouteKey &k) const {
        size_t idx = RouteKeyHash{}(k) & mask_;
        while (slots_[idx].stamp == cur_stamp_) {
            if (slots_[idx].key == k) return slots_[idx].val;
            idx = (idx + 1) & mask_;
        }
        return kNotFound;
    }

    void insert_or_assign(const RouteKey &k, size_t val) {
        if ((count_ + 1) * 10 >= slots_.size() * 6) grow();
        size_t idx = RouteKeyHash{}(k) & mask_;
        while (slots_[idx].stamp == cur_stamp_) {
            if (slots_[idx].key == k) {
                slots_[idx].val = val;
                return;
            }
            idx = (idx + 1) & mask_;
        }
        slots_[idx] = Slot{k, val, cur_stamp_};
        ++count_;
    }

    static constexpr size_t kNotFound = ~size_t{0};

private:
    void grow() {
        const size_t new_cap = slots_.empty() ? 64 : slots_.size() * 2;
        std::vector<Slot> next(new_cap);
        const size_t nmask = new_cap - 1;
        for (const Slot &sl : slots_) {
            if (sl.stamp != cur_stamp_) continue;
            size_t idx = RouteKeyHash{}(sl.key) & nmask;
            while (next[idx].stamp == 1) idx = (idx + 1) & nmask;
            next[idx] = Slot{sl.key, sl.val, 1};
        }
        slots_ = std::move(next);
        mask_ = nmask;
        cur_stamp_ = 1;
    }

    std::vector<Slot> slots_;
    size_t mask_ = 0;
    size_t count_ = 0;
    uint32_t cur_stamp_ = 0;
};

// The cells of a way through the network, from the first hop to the last.
void lay_route(const Ctx &x, Route &r, const std::vector<int32_t> &links) {
    r.path.clear();
    r.modes.clear();
    r.land = r.river = r.sea = 0.0;
    for (size_t h = 0; h < links.size(); ++h) {
        const TradeLink &l = x.s.links[links[h]];
        const size_t skip = r.path.empty() ? 0 : 1;  // the shared village
        if (l.a == r.hops[h]) {
            r.path.insert(r.path.end(), l.path.begin() + skip, l.path.end());
            r.modes.insert(r.modes.end(), l.modes.begin(), l.modes.end());
        } else {
            r.path.insert(r.path.end(), l.path.rbegin() + skip, l.path.rend());
            r.modes.insert(r.modes.end(), l.modes.rbegin(), l.modes.rend());
        }
        r.land += l.land;
        r.river += l.river;
        r.sea += l.sea;
    }
}

bool follows_links(const Ctx &x, const Route &r, const std::vector<int32_t> &links) {
    size_t offset = 0;
    for (size_t h = 0; h < links.size(); ++h) {
        const TradeLink &l = x.s.links[links[h]];
        if (offset + l.path.size() > r.path.size() || offset + l.modes.size() > r.modes.size()) return false;
        const auto path_at = r.path.begin() + offset;
        const auto mode_at = r.modes.begin() + offset;
        if (l.a == r.hops[h]) {
            if (!std::equal(l.path.begin(), l.path.end(), path_at) ||
                !std::equal(l.modes.begin(), l.modes.end(), mode_at)) return false;
        } else if (!std::equal(l.path.rbegin(), l.path.rend(), path_at) ||
                   !std::equal(l.modes.rbegin(), l.modes.rend(), mode_at)) {
            return false;
        }
        offset += l.modes.size();
    }
    return offset == r.modes.size();
}

double route_loss(const Ctx &x, const std::vector<int32_t> &links, int k, bool salted) {
    double w = 0.0;
    for (const int32_t li : links) w += link_weight(x.s.links[li], k, salted);
    return w;
}

// The first trade between two peoples, in the record (sprint 7's story, now
// from the villages that trade).
void tell_people_trade(Ctx &x, Contact &c, int32_t giver, int32_t taker, double arrived, const Group &to, const Route &r) {
    Society &s = x.s;
    if (c.trade_record >= 0 || arrived < 5.0) return;
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Trade;
    e.title = sentence(who(x, giver)) + " carry food to " + who(x, taker);
    e.text = sentence(who(x, giver)) + " had food to spare; " + who(x, taker) + " were short. Food for " +
             people_words(arrived) + " for a year reached them this season.";
    e.cause = "A good year on one side and a thin one on the other, and a way between them: " +
              pct(1.0 - r.delivered) + " of what is carried is lost or eaten on the way.";
    e.effect = "It eases the hunger of " + who(x, taker) + ".";
    e.next = "Trade carries a neighbour through a bad year; the longer and harder the way, the less arrives.";
    e.has_place = true;
    e.place = x.world.grid().center(to.cell);
    e.people = taker;
    c.trade_record = s.add(e).id;
    award(x, kEarnedTrade, "The first trade between peoples: what one land has, another lacks.", &e.place);
    news::Event ev;
    ev.kind = kInterruptContact;
    ev.text = e.title;
    ev.has_place = e.has_place;
    ev.place = e.place;
    ev.group_id = to.id;
    ev.people_id = taker;
    ev.other_people_id = giver;
    ev.first = news::FirstScope::People;
    notify_event(x, std::move(ev));
}

}  // namespace

// A shipment earns this story only when a former bearer supplied food
// without a normal trade offer. The amounts come from the route ledger.
static void remember_gift(Ctx &x, const Group &from, const Group &to, const Route &r,
                          double sent, double arrived) {
    auto &s = x.s;
    auto &m = s.shared_fire;
    m.sent += sent;
    m.arrived += arrived;
    if (++m.gifts > 1) return;
    m.from = from.id;
    m.to = to.id;
    m.route = r.id;
    m.path = r.path;
    if (m.path.empty()) m.path = {from.cell, to.cell};
    m.sender = from.place;
    m.receiver = to.place;
    m.first_sent = sent;
    m.first_arrived = arrived;
    RecordEntry e;
    e.kind = RecordKind::Trade;
    e.years = x.now;
    e.people = to.people;
    e.has_place = true;
    e.place = x.world.grid().center(to.cell);
    e.cause_record = m.source;
    e.title = "The spare bowl at " + to.place;
    e.text = sentence(from.place) + " sent " + good_name(r.good) + " to " + to.place +
             ". The two homes once tended the same flame. This time no return cargo was needed.";
    e.cause = "There was food to spare in one home, a shortfall in the other and an open way between them.";
    e.effect = pct(1.0 - r.delivered) + " of the gift was used or lost on the journey.";
    Voice v;
    v.id = s.next_voice++;
    v.years = x.now;
    v.people = to.people;
    v.group = to.id;
    v.place = e.place;
    v.where = to.place;
    v.role = VoiceRole::Elder;
    v.topic = VoiceTopic::Trade;
    v.speaker = person_name(x.world.seed(), key_of(x.world.seed(), to.id, m.source, 0xB041));
    v.text = "My mother kept an empty bowl by the fire. I asked her once who it was for. Today the people from " +
             from.place + " came with " + good_name(r.good) + ". Now I know.";
    v.truth = e.text;
    e.next = v.text + "   /   " + v.speaker + ", an elder at " + to.place;
    m.record = s.add(e).id;
    s.voices.push_back(std::move(v));
    if (s.voices.size() > chronicles::kKept) s.voices.erase(s.voices.begin());
    news::Event ev;
    ev.kind = kInterruptContact;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = e.place;
    ev.group_id = to.id;
    ev.people_id = to.people;
    ev.first = news::FirstScope::World;
    notify_event(x, std::move(ev));
}

// Every season: what each village has to spare and lacks, and goods carried
// from the nearest that has it to those that need it, along the network.
void seasonal_trade(Ctx &x) {
    Society &s = x.s;
    for (Contact &c : s.contacts) c.season_ab = c.season_ba = 0.0;
    for (Group &g : s.groups) econ_follow(g);
    const size_t n = s.groups.size();
    // Simulation Pace, path 3: an aggregate's villages trade by no route; the
    // routes they had wait, unaged, for their region to come back in full.
    auto frozen = [&](const Route &r) {
        if (!s.aggregates.any) return false;
        const Group *a = s.group(r.from), *b = s.group(r.to);
        return (a && a->merged) || (b && b->merged);
    };
    // Routes age by a season. The network is worked out once a year (and at once the first time).
    for (Route &r : s.routes)
        if (!frozen(r)) r.carried_bits <<= 1;
    if (s.links_years < 0.0) build_links(x);
    s.links.erase(std::remove_if(s.links.begin(), s.links.end(), [](const TradeLink &l) { return l.river > 0.0; }), s.links.end());
    RiverWater water(x, s.season, s.season_start_years, s.season_end_years());
    append_river_links(x, water);
    int32_t top_group_id = 0;
    for (const Group &g : s.groups) top_group_id = std::max(top_group_id, g.id);
    std::vector<int32_t> group_index(static_cast<size_t>(top_group_id) + 1, -1);
    for (size_t i = 0; i < s.groups.size(); ++i) group_index[static_cast<size_t>(s.groups[i].id)] = static_cast<int32_t>(i);
    bool has_weights = false, has_bridge_aid = false;
    for (const auto &p : s.projects) {
        if (p.reading != 1) continue;
        if (p.kind == Society::KeeperOfWeights) has_weights = true;
        else if (p.kind == Society::BridgeAid) has_bridge_aid = true;
    }
    // Lines and steamers: which links they serve this season, and what each line can still haul.
    std::vector<std::pair<uint64_t, size_t>> lines;
    for (size_t i = 0; i < s.industry.rails.size(); ++i) {
        industry::Rail &r = s.industry.rails[i];
        r.room = static_cast<float>(industry::kRailCarry);
        if (r.running) lines.emplace_back(pack_pair_i32(r.a, r.b), i);
    }
    std::sort(lines.begin(), lines.end());
    std::vector<int32_t> line_of;  // link -> rail, or -1
    line_of.assign(s.links.size(), -1);
    for (size_t li = 0; li < s.links.size(); ++li) {
        TradeLink &l = s.links[li];
        l.rail = false;
        l.steam = false;
        if (l.land > 0.0 && l.sea <= 0.0 && !lines.empty()) {
            const uint64_t key = pack_pair_i32(l.a, l.b);
            const auto it = std::lower_bound(lines.begin(), lines.end(), std::make_pair(key, size_t{0}));
            if (it != lines.end() && it->first == key) {
                l.rail = true;
                line_of[li] = static_cast<int32_t>(it->second);
            }
        }
        if (l.sea > 0.0)
            for (const int32_t id : {l.a, l.b})
                if (id >= 0 && id <= top_group_id && group_index[static_cast<size_t>(id)] >= 0) {
                    const Group &end = s.groups[static_cast<size_t>(group_index[static_cast<size_t>(id)])];
                    l.steam = l.steam || end.works.sailing();
                }
    }
    std::vector<float> sea_room(n, static_cast<float>(industry::kShipCarry));  // each port's steamers, this season
    for (TradeLink &l : s.links) {
        const int32_t ia = (l.a >= 0 && l.a <= top_group_id) ? group_index[static_cast<size_t>(l.a)] : -1;
        const int32_t ib = (l.b >= 0 && l.b <= top_group_id) ? group_index[static_cast<size_t>(l.b)] : -1;
        if (ia >= 0 && ib >= 0) {
            const Group &ga = s.groups[static_cast<size_t>(ia)];
            const Group &gb = s.groups[static_cast<size_t>(ib)];
            l.carts = static_cast<float>(std::min(ga.culture.use[culture::kWheel], gb.culture.use[culture::kWheel]));
            // A hull that keeps out the sea at both ends: an outrigger or a plank ship.
            const auto hull = [](const Group &g) {
                return std::max(g.culture.use[culture::kOutrigger], g.culture.use[culture::kPlankShips]);
            };
            l.outriggers = l.sea > 0.0 ? static_cast<float>(std::min(hull(ga), hull(gb))) : 0.0f;
        } else {
            l.carts = 0.0f;
            l.outriggers = 0.0f;
        }
        // Weighed alike: the keeper of weights the powers helped agree, or common stones both ends took up themselves.
        l.common_measure = (has_weights && s.common_measure(l.a, l.b)) ||
                           (ia >= 0 && ib >= 0 && s.groups[static_cast<size_t>(ia)].culture.uses(culture::kWeights) &&
                            s.groups[static_cast<size_t>(ib)].culture.uses(culture::kWeights));
        l.maintained_approach = has_bridge_aid && l.land > 0.0 && std::any_of(s.projects.begin(), s.projects.end(), [&](const auto &p) {
            return p.kind == Society::BridgeAid && p.reading == 1 &&
                   ((p.site == l.a && p.a == l.b) || (p.site == l.b && p.a == l.a)) &&
                   std::find(l.path.begin(), l.path.end(), p.b) != l.path.end();
        });
    }
    if (n < 2 || s.links.empty()) {
        for (Route &r : s.routes)
            if (r.open && !frozen(r)) {
                r.open = false;
                r.closed_years = x.now;
                r.closed_why = "the way is gone";
            }
        return;
    }
    std::vector<std::pair<uint64_t, Contact *>> contact_by_pair;
    contact_by_pair.reserve(s.contacts.size());
    for (Contact &c : s.contacts) {
        const int32_t pa = std::min(c.a, c.b), pb = std::max(c.a, c.b);
        contact_by_pair.emplace_back(pack_pair_i32(pa, pb), &c);
    }
    std::sort(contact_by_pair.begin(), contact_by_pair.end(),
              [](const auto &a, const auto &b) { return a.first < b.first; });
    int32_t top_people_id = 0;
    for (const People &p : s.peoples) top_people_id = std::max(top_people_id, p.id);
    std::vector<const People *> people_by_id(static_cast<size_t>(top_people_id) + 1, nullptr);
    for (const People &p : s.peoples)
        if (p.id >= 0) people_by_id[static_cast<size_t>(p.id)] = &p;
    Net net = build_net(x, std::move(group_index), contact_by_pair, people_by_id);
    // Planetwide: build the sorted closed-link index lazily — only closed links explain route closure or storm blocks.
    std::vector<std::array<int32_t, 3>> pair_links;  // (a, b, link index), a < b
    bool pair_links_ready = false;
    auto links_between = [&](int32_t u, int32_t v) {
        if (!pair_links_ready) {
            pair_links_ready = true;
            for (size_t li = 0; li < s.links.size(); ++li)
                if (!net.open[li])
                    pair_links.push_back({s.links[li].a, s.links[li].b, static_cast<int32_t>(li)});
            std::sort(pair_links.begin(), pair_links.end());
        }
        const std::array<int32_t, 3> lo{std::min(u, v), std::max(u, v), std::numeric_limits<int32_t>::min()};
        const std::array<int32_t, 3> hi{std::min(u, v), std::max(u, v), std::numeric_limits<int32_t>::max()};
        return std::make_pair(std::lower_bound(pair_links.begin(), pair_links.end(), lo),
                              std::upper_bound(pair_links.begin(), pair_links.end(), hi));
    };
    // What each village can give and needs this season.
    std::vector<std::array<double, kKinds>> avail(n), need(n);
    for (size_t i = 0; i < n; ++i) {
        Group &g = s.groups[i];
        if (g.merged) continue;  // an aggregate's village neither gives nor asks
        const double pop = std::max(g.population, 1.0);
        const double keep = std::min(peoples::kKeepYears, 0.8 * way_store_years(g.way));
        const double spare = std::max(0.0, g.stores - pop * keep);
        // Money moves what is there: more of a surplus finds a taker (Phase 6).
        const double taken = 1.0 + culture::kMoneyTrade * detail::money_level(g);
        if (g.stores > 0.0)
            for (const int k : {kGrain, kLivestock, kFish})
                avail[i][k] = spare * g.econ.stock[k] / g.stores * kFoodTradeShare * taken;
        // Food, of any kind: when the year ahead looks short; a village that gives
        // hands to trade counts on trade to keep its store fuller.
        need[i][kWild] = pop * std::max(0.0, peoples::kNeedFood + g.econ.craft - g.food_year);
        for (int ci = 0; ci < kCraftCount; ++ci) {
            const int k = kCraftGoods[ci];
            const double loc = local_need(g, x.world.land(g.cell), k, &s);
            const double keep_need = (k == kWool || is_standing(k) || k == kTin) ? loc : need_of(k);
            const double works = industry::input_wanted(g, k);
            avail[i][k] = std::max(0.0, g.econ.stock[k] - pop * keep_need * kKeepGoodsYears - works) * kGoodsTradeShare * taken;
            // They look to trade for a good only when their own hands fell short of it last year
            // (or they already leave it to trade): a village that makes what it needs doesn't buy.
            const double met = k == kSalt ? g.econ.salt_met : k == kTimber ? g.econ.timber_met : k == kWool ? g.econ.wool_met : g.econ.fiber_met;
            const bool short_of = is_mineral(k) || k == kGlasswood || k == kWares || works > 0.0 || met < 0.95 || ((g.econ.buys >> k) & 1u) != 0u;
            need[i][k] = short_of ? std::max(0.0, pop * loc * kKeepGoodsYears + works - g.econ.stock[k]) * 0.5 : 0.0;
        }
    }
    // Each village's best supplier of each good (fish salted or fresh by the
    // supplier's salt). Salt, timber and fiber go to whoever needs them. Food
    // goes as trade, not alms: from a village they already send goods to, or,
    // as sprint 7 had it, from another people in a lean year.
    // Lightweight POD candidate: hops and links are materialized only for asks
    // that actually carry cargo, eliminating tens of thousands of per-season
    // vector allocations.
    enum class CandKind : uint8_t { None = 0, CraftJob = 1, FoodJob = 2, Partner = 3, Gift = 4, KeepRoute = 5 };
    struct Cand {
        int32_t supplier = -1;
        int32_t aux = -1;
        double loss = 1.0;
        int16_t src = -1;
        int8_t slot = 0;
        CandKind kind = CandKind::None;
        bool salted = true;
        bool gift = false;
    };
    std::vector<std::array<Cand, 4>> food_opts(n);  // grain, livestock, fish salted, fish fresh
    std::vector<std::array<Cand, kCraftCount>> goods_opts(n);
    struct {
        int good;
        bool salted;
    } searches[4 + kCraftCount] = {{kGrain, true}, {kLivestock, true}, {kFish, true}, {kFish, false}};
    for (int q = 0; q < kCraftCount; ++q) searches[4 + q] = {kCraftGoods[q], true};
    auto path_of_vecs = [&](const Best &b, int32_t i, std::vector<int32_t> &hops, std::vector<int32_t> &links) {
        size_t len = 1;
        for (int32_t j = i; b.prev[j] >= 0; j = b.prev[j]) ++len;
        hops.resize(len);
        links.resize(len - 1);
        size_t p = len - 1;
        hops[p] = s.groups[static_cast<size_t>(i)].id;
        for (int32_t j = i; b.prev[j] >= 0; j = b.prev[j]) {
            --p;
            links[p] = b.via[j];
            hops[p] = s.groups[static_cast<size_t>(b.prev[j])].id;
        }
    };
    auto path_of2_vecs = [&](const Best2 &b, int32_t i, int slot, std::vector<int32_t> &hops, std::vector<int32_t> &links) {
        size_t len = 1;
        for (int32_t j = i, cs = slot; cs >= 0 && b.prev[j][cs] >= 0;) {
            const int32_t nj = b.prev[j][cs];
            cs = b.prev_slot[j][cs];
            j = nj;
            ++len;
        }
        hops.resize(len);
        links.resize(len - 1);
        size_t p = len - 1;
        hops[p] = s.groups[static_cast<size_t>(i)].id;
        int32_t j = i;
        int cur_slot = slot;
        while (cur_slot >= 0 && b.prev[j][cur_slot] >= 0) {
            --p;
            links[p] = b.via[j][cur_slot];
            const int32_t next_j = b.prev[j][cur_slot];
            cur_slot = b.prev_slot[j][cur_slot];
            hops[p] = s.groups[static_cast<size_t>(next_j)].id;
            j = next_j;
        }
    };
    auto supplies = [&](size_t i, int q) {
        const int k = searches[q].good;
        return avail[i][k] >= 1.0 && (k != kFish || (s.groups[i].econ.salt_met >= 0.5) == searches[q].salted);
    };
    bool any_want_food = false;
    for (size_t i = 0; i < n; ++i)
        if (need[i][kWild] > 1e-6) {
            any_want_food = true;
            break;
        }
    // Planetwide: every search below reads the network and writes nothing, so
    // they run side by side on the worker threads; their answers are applied
    // after, in the order they were asked (the same history on any machine).
    struct Search {
        int q = 0;
        bool is_food = false;
        std::vector<uint8_t> sup;
        Best b;
        Best2 b2;
    };
    std::vector<Search> jobs;
    for (int q = 0; q < 4 + kCraftCount; ++q) {
        if (q < 4 && !any_want_food) continue;
        Search job;
        job.q = q;
        job.is_food = q < 4;
        job.sup.assign(n, 0);
        bool any = false;
        for (size_t i = 0; i < n; ++i)
            if (supplies(i, q)) any = job.sup[i] = 1;
        if (any) jobs.push_back(std::move(job));
    }
    parallel_for(static_cast<int>(jobs.size()), static_cast<int>(jobs.size()), [&](int begin, int end) {
        for (int j = begin; j < end; ++j) {
            if (jobs[j].is_food)
                jobs[j].b2 = nearest_other_people(x, net, jobs[j].sup, searches[jobs[j].q].good, searches[jobs[j].q].salted);
            else
                jobs[j].b = nearest(x, net, jobs[j].sup, searches[jobs[j].q].good, searches[jobs[j].q].salted);
        }
    }, 1);
    // Each village's answers, in the order asked: villages side by side, each writing only its own.
    parallel_for(static_cast<int>(n), 16, [&](int begin, int end) {
        for (size_t i = static_cast<size_t>(begin); i < static_cast<size_t>(end); ++i)
            for (size_t ji = 0; ji < jobs.size(); ++ji) {
                const Search &job = jobs[ji];
                const int q = job.q;
                if (job.is_food) {
                    if (need[i][kWild] <= 1e-6) continue;
                    const Best2 &b2 = job.b2;
                    const int32_t p = s.groups[i].people;
                    const int slot = (b2.owner[i][0] >= 0 && s.groups[b2.owner[i][0]].people != p) ? 0 : 1;
                    if (b2.owner[i][slot] < 0) continue;
                    food_opts[i][q] = Cand{b2.owner[i][slot], -1, b2.dist[i][slot], static_cast<int16_t>(ji),
                                           static_cast<int8_t>(slot), CandKind::FoodJob, searches[q].salted, false};
                    continue;
                }
                const Best &b = job.b;
                if (b.owner[i] < 0 || b.owner[i] == static_cast<int32_t>(i) || need[i][searches[q].good] <= 1e-6)
                    continue;
                goods_opts[i][q - 4] = Cand{b.owner[i], -1, b.dist[i], static_cast<int16_t>(ji),
                                            0, CandKind::CraftJob, true, false};
            }
    }, 64);
    // Food from a trading partner: a village this one sent goods to in the last two years.
    // Flat CSR keeps first-seen partner order and latest hops pointer without per-group vectors or hash maps.
    struct PartnerEdge {
        int32_t j = -1;
        const std::vector<int32_t> *hops = nullptr;
    };
    std::vector<int32_t> partner_off(n + 1, 0);
    for (const Route &r : s.routes) {
        if (r.total <= 0.0 || (!r.open && x.now - r.closed_years > 2.0)) continue;
        if (r.from >= static_cast<int32_t>(net.index.size()) || r.to >= static_cast<int32_t>(net.index.size())) continue;
        const int32_t i = net.index[r.from], j = net.index[r.to];
        if (i < 0 || j < 0) continue;
        ++partner_off[static_cast<size_t>(i) + 1];
    }
    for (size_t i = 0; i < n; ++i) partner_off[i + 1] += partner_off[i];
    std::vector<PartnerEdge> partner_edges(static_cast<size_t>(partner_off[n]));
    {
        std::vector<int32_t> pcur = partner_off;
        for (const Route &r : s.routes) {
            if (r.total <= 0.0 || (!r.open && x.now - r.closed_years > 2.0)) continue;
            if (r.from >= static_cast<int32_t>(net.index.size()) || r.to >= static_cast<int32_t>(net.index.size())) continue;
            const int32_t i = net.index[r.from], j = net.index[r.to];
            if (i < 0 || j < 0) continue;
            partner_edges[static_cast<size_t>(pcur[static_cast<size_t>(i)]++)] = PartnerEdge{j, &r.hops};
        }
    }
    std::vector<int32_t> partner_end(n, 0);
    for (size_t i = 0; i < n; ++i) {
        const int32_t b = partner_off[i], e = partner_off[i + 1];
        int32_t out = b;
        for (int32_t k = b; k < e; ++k) {
            const PartnerEdge pe = partner_edges[static_cast<size_t>(k)];
            int32_t found = -1;
            for (int32_t m = b; m < out; ++m) {
                if (partner_edges[static_cast<size_t>(m)].j == pe.j) {
                    found = m;
                    break;
                }
            }
            if (found >= 0) {
                partner_edges[static_cast<size_t>(found)].hops = pe.hops;
            } else {
                partner_edges[static_cast<size_t>(out++)] = pe;
            }
        }
        partner_end[i] = out;
    }
    // Each village reads the network and the routes and writes only its own options: side by side.
    parallel_for(static_cast<int>(n), 16, [&](int begin, int end) {
    for (size_t i = static_cast<size_t>(begin); i < static_cast<size_t>(end); ++i) {
        if (need[i][kWild] <= 1e-6) continue;
        const int32_t pb = partner_off[i], pe = partner_end[i];
        for (int32_t pi = pb; pi < pe; ++pi) {
            const int32_t j = partner_edges[static_cast<size_t>(pi)].j;
            const std::vector<int32_t> &sent_hops = *partner_edges[static_cast<size_t>(pi)].hops;
            for (int q = 0; q < 4; ++q) {
                if (!supplies(static_cast<size_t>(j), q)) continue;
                double loss = 0.0;
                if (!hop_links_loss(net, sent_hops, true, searches[q].good, searches[q].salted, loss)) continue;
                if (loss >= 1.0 - kMinDelivered || loss >= food_opts[i][q].loss) continue;
                food_opts[i][q] = Cand{j, pi, loss, -1, 0, CandKind::Partner, searches[q].salted, false};
            }
        }
    }
    }, 64);
    // Where no ordinary offer reaches a former keeper of the flame, try
    // other keepers. Same freight, weather, reserves and capacity as trade.
    // One multi-source search per commodity, independent of family size.
    std::array<std::optional<Best>, 4> gift_best;
    if (s.shared_fire.active(s.season)) {
        std::vector<size_t> donors, receivers;
        for (size_t i = 0; i < n; ++i) {
            if (!s.shared_fire.member(s.groups[i].id) || s.groups[i].survival.mobile()) continue;
            if (need[i][kWild] <= 1e-6) donors.push_back(i);
            else if (std::none_of(food_opts[i].begin(), food_opts[i].end(),
                                 [](const Cand &o) { return o.supplier >= 0; })) receivers.push_back(i);
        }
        if (!receivers.empty() && !donors.empty()) {
            for (int q = 0; q < 4; ++q) {
                std::vector<uint8_t> sup(n, 0);
                bool any = false;
                for (auto i : donors)
                    if (supplies(i, q)) any = sup[i] = 1;
                if (!any) continue;
                const auto &search = searches[q];
                gift_best[q] = nearest(x, net, sup, search.good, search.salted);
                const Best &b = *gift_best[q];
                for (auto i : receivers) {
                    if (b.owner[i] < 0 || s.groups[i].people != s.groups[b.owner[i]].people) continue;
                    food_opts[i][q] = Cand{b.owner[i], -1, b.dist[i], static_cast<int16_t>(q),
                                           0, CandKind::Gift, search.salted, true};
                }
            }
        }
    }
    // The route a village already takes a good by: kept while it still works,
    // is still allowed, and isn't much worse than the best now.
    std::vector<int32_t> current(n * static_cast<size_t>(kKinds), -1);  // (to_idx * kKinds + good) -> route index
    for (size_t ri = 0; ri < s.routes.size(); ++ri) {
        if (!s.routes[ri].open) continue;
        const int32_t to_id = s.routes[ri].to;
        const int32_t ti = (to_id >= 0 && to_id < static_cast<int32_t>(net.index.size())) ? net.index[static_cast<size_t>(to_id)] : -1;
        if (ti >= 0) current[static_cast<size_t>(ti) * static_cast<size_t>(kKinds) + static_cast<size_t>(s.routes[ri].good)] = static_cast<int32_t>(ri);
    }
    auto has_partner = [&](int32_t i, int32_t si) {
        const int32_t pb = partner_off[static_cast<size_t>(i)], pe = partner_end[static_cast<size_t>(i)];
        for (int32_t pi = pb; pi < pe; ++pi)
            if (partner_edges[static_cast<size_t>(pi)].j == si) return true;
        return false;
    };
    auto choose = [&](int32_t i, int good, const Cand &o) -> Cand {
        const Group &g = s.groups[i];
        const int32_t cur_ri = current[static_cast<size_t>(i) * static_cast<size_t>(kKinds) + static_cast<size_t>(good)];
        if (cur_ri >= 0) {
            const Route &r = s.routes[static_cast<size_t>(cur_ri)];
            const int32_t si = r.from < static_cast<int32_t>(net.index.size()) ? net.index[r.from] : -1;
            const bool allowed = si >= 0 && (!is_food(good) || s.groups[si].people != g.people || has_partner(i, si));
            const bool salted = si >= 0 && s.groups[si].econ.salt_met >= 0.5;
            if (allowed && avail[si][good] >= 1.0 && r.hops.size() >= 2) {
                double loss = 1.0;
                if (hop_links_loss(net, r.hops, false, good, salted, loss) &&
                    loss < 1.0 - kMinDelivered &&
                    (o.supplier < 0 || loss <= o.loss + kSwitchMargin)) {
                    return Cand{si, cur_ri, loss, -1, 0, CandKind::KeepRoute, salted, false};
                }
            }
        }
        return o;
    };
    // Requests, filled supplier by supplier in proportion; food in up to three
    // passes (the least lost first), the other goods in one.
    struct Ask {
        int32_t to = -1;
        Cand c;
        int good = 0;
        double want = 0.0;  // to arrive
    };
    struct ResolvedAsk {
        std::vector<int32_t> hops;
        std::vector<int32_t> links;
        int8_t same_way = -1;
    };
    std::vector<double> food_left(n);
    for (size_t i = 0; i < n; ++i) food_left[i] = need[i][kWild];
    std::vector<std::array<Cand, kKinds>> chosen(n);
    std::vector<std::array<uint8_t, kKinds>> has_choice(n);
    // Planetwide: each village's choice reads the network and the routes and
    // writes only its own slot, so the villages choose side by side.
    parallel_for(static_cast<int>(n), 16, [&](int begin, int end) {
    for (size_t i = static_cast<size_t>(begin); i < static_cast<size_t>(end); ++i) {
        if (need[i][kWild] > 1e-6) {
            for (int q = 0; q < 4; ++q) {
                const int good = q < 3 ? searches[q].good : kFish;
                if (q == 3 && has_choice[i][kFish]) {
                    // Fresh fish only if it beats salted fish.
                    const Cand c = choose(static_cast<int32_t>(i), kFish, food_opts[i][3]);
                    if (c.supplier >= 0 && c.loss < chosen[i][kFish].loss) chosen[i][kFish] = c;
                    continue;
                }
                const Cand c = choose(static_cast<int32_t>(i), good, food_opts[i][q]);
                if (c.supplier >= 0) {
                    chosen[i][good] = c;
                    has_choice[i][good] = 1;
                }
            }
        }
        for (int q = 0; q < kCraftCount; ++q) {
            const int good = searches[q + 4].good;
            if (need[i][good] <= 1e-6) continue;
            const Cand c = choose(static_cast<int32_t>(i), good, goods_opts[i][q]);
            if (c.supplier >= 0) {
                chosen[i][good] = c;
                has_choice[i][good] = 1;
            }
        }
    }
    }, 64);
    // A want no one can meet reaches the nearest village whose land makes the
    // good well: they hear of it, and may turn their hands to it.
    // Simulation Pace: the four goods' searches side by side (reads only), heard in order.
    // Metals are heard of too, from those who work them (Phase 8): a mine that
    // hears nothing digs only for itself, and no forge far from a bed is fed.
    // They are asked of the diggers even where a neighbour has a little to
    // spare, since that neighbour only passes on what it was given.
    constexpr int kHeard = 6;
    const int heard_goods[kHeard] = {kSalt, kTimber, kFiber, kWool, kIron, kCopper};
    auto works_metal = [](const Group &g, int k) {
        return !is_mineral(k) || industry::input_wanted(g, k) > 0.0 ||
               (k == kIron ? g.culture.uses(culture::kIronWork)
                           : g.culture.uses(culture::kCopperWork) || g.culture.uses(culture::kBronze));
    };
    std::array<std::optional<Best>, kHeard> heard;
    parallel_for(kHeard, 4, [&](int begin, int end) {
        for (int j = begin; j < end; ++j) {
            const int k = heard_goods[j];
            std::vector<uint8_t> makers(n, 0);
            bool any = false, wanting = false;
            for (size_t i = 0; i < n; ++i) {
                const Group &g = s.groups[i];
                makers[i] = (is_mineral(k) ? g.econ.last->made[k] + g.econ.year->made[k] > 0.0
                                           : makes_well(x.world, g.cell, k, &g))
                                ? 1
                                : 0;
                any = any || makers[i];
                wanting = wanting || ((!has_choice[i][k] || is_mineral(k)) && need[i][k] > 1e-6 && works_metal(g, k));
            }
            if (any && wanting) heard[j] = nearest(x, net, makers, k, true);
        }
    }, 1);
    for (int j = 0; j < kHeard; ++j) {
        if (!heard[j]) continue;
        const int k = heard_goods[j];
        const Best &b = *heard[j];
        for (size_t i = 0; i < n; ++i)
            if ((!has_choice[i][k] || is_mineral(k)) && need[i][k] > 1e-6 && b.owner[i] >= 0 && b.owner[i] != static_cast<int32_t>(i) &&
                works_metal(s.groups[i], k))
                s.groups[b.owner[i]].econ.year.write().asked[k] += need[i][k] / std::max(1e-9, 1.0 - b.dist[i]);
    }
    static const ThreadScratch<RouteIndex> by_key_scratch;
    RouteIndex &by_key = by_key_scratch.get();  // (from, to, good) -> route index
    by_key.reset(s.routes.size());
    for (size_t ri = 0; ri < s.routes.size(); ++ri)
        by_key.insert_or_assign(RouteKey{s.routes[ri].from, s.routes[ri].to, s.routes[ri].good}, ri);
    auto group_of = [&](int32_t id) -> Group * {
        if (id < 0 || id >= static_cast<int32_t>(net.index.size())) return nullptr;
        const int32_t gi = net.index[static_cast<size_t>(id)];
        return gi >= 0 ? &s.groups[static_cast<size_t>(gi)] : nullptr;
    };
    auto contact_fast = [&](int32_t pa, int32_t pb) -> Contact * {
        if (pa > pb) std::swap(pa, pb);
        const uint64_t key = pack_pair_i32(pa, pb);
        const auto cit = std::lower_bound(contact_by_pair.begin(), contact_by_pair.end(), key,
                                          [](const auto &entry, uint64_t k) { return entry.first < k; });
        return (cit != contact_by_pair.end() && cit->first == key) ? cit->second : nullptr;
    };
    std::vector<std::array<double, kKinds>> got(n);  // arrived, per village and good
    const GroupsByCell by_cell(s);  // no group moves while goods are carried
    std::vector<double> asked_buf(n * static_cast<size_t>(kKinds), 0.0);
    std::vector<size_t> asked_touched;
    asked_touched.reserve(n * 2);
    auto fill = [&](std::vector<Ask> &asks) {
        asked_touched.clear();
        for (const Ask &a : asks) {
            const size_t slot = static_cast<size_t>(a.c.supplier) * static_cast<size_t>(kKinds) + static_cast<size_t>(a.good);
            if (asked_buf[slot] == 0.0) asked_touched.push_back(slot);
            asked_buf[slot] += a.want / std::max(1e-9, 1.0 - a.c.loss);
        }
        for (Ask &a : asks) {
            const size_t slot = static_cast<size_t>(a.c.supplier) * static_cast<size_t>(kKinds) + static_cast<size_t>(a.good);
            const double wanted = a.want / std::max(1e-9, 1.0 - a.c.loss);
            const double total = asked_buf[slot];
            const double ratio = total > 0.0 ? std::min(1.0, avail[a.c.supplier][a.good] / total) : 0.0;
            a.want = wanted * ratio;  // now: what is sent
        }
        for (const size_t slot : asked_touched) {
            const double total = asked_buf[slot];
            asked_buf[slot] = 0.0;
            const size_t supplier = slot / static_cast<size_t>(kKinds);
            const size_t good = slot % static_cast<size_t>(kKinds);
            Group &g = s.groups[supplier];
            g.econ.year.write().asked[good] += total;
            avail[supplier][good] = std::max(0.0, avail[supplier][good] - total);
        }
    };
    // `same_way`: whether the route already runs the way asked (-1: find out here).
    auto carry_resolved = [&](int32_t to_idx, int32_t supplier_idx, int good, double want, double loss, bool gift,
                              const std::vector<int32_t> &hops, const std::vector<int32_t> &links, int8_t same_way = -1) {
        if (want <= 1e-9) return;
        Group &from = s.groups[supplier_idx];
        Group &to = s.groups[to_idx];
        double sent = std::min(want, from.econ.stock[good]);
        if (sent <= 1e-9) return;
        // A line or a steamer hauls only so much: what is over goes as it would have gone without.
        double over = 0.0;  // further losses, as a share of what is sent
        for (const int32_t li : links) {
            const TradeLink &l = s.links[static_cast<size_t>(li)];
            const Carry &c = carry_of(good, true);
            float *room = nullptr;
            double extra = 0.0;
            if (l.rail && line_of[static_cast<size_t>(li)] >= 0) {
                industry::Rail &r = s.industry.rails[static_cast<size_t>(line_of[static_cast<size_t>(li)])];
                room = &r.room;
                extra = l.land * c.land * (1.0 - culture::kCartLand * l.carts - industry::kRailLoss);
                r.carried += static_cast<float>(std::min(sent, static_cast<double>(r.room)));
            } else if (l.steam) {
                for (const int32_t id : {l.a, l.b}) {
                    const int32_t at = id >= 0 && id < static_cast<int32_t>(net.index.size()) ? net.index[static_cast<size_t>(id)] : -1;
                    if (at >= 0 && s.groups[static_cast<size_t>(at)].works.sailing()) {
                        room = &sea_room[static_cast<size_t>(at)];
                        break;
                    }
                }
                extra = l.sea * c.sea * (1.0 - culture::kOutriggerSea * l.outriggers - industry::kShipLoss);
            }
            if (!room) continue;
            const double taken = std::min(sent, static_cast<double>(*room));
            *room = static_cast<float>(*room - taken);
            over += std::max(0.0, extra) * (1.0 - taken / sent);
        }
        const double arrived = sent * std::max(0.0, 1.0 - loss - over);
        const double from_before = from.econ.stock[good];
        from.econ.stock[good] -= sent;
        sync_imported_shrink(from, good, from_before);
        from.econ.year.write().out[good] += sent;
        to.econ.stock[good] += arrived;
        to.econ.flow.write().imported_stock[good] =
            std::min(to.econ.stock[good], to.econ.flow->imported_stock[good] + arrived);
        to.econ.year.write().in[good] += arrived;
        if (is_food(good)) {
            from.stores = std::max(0.0, from.stores - sent);
            to.stores += arrived;
        }
        got[to_idx][good] += arrived;
        // The route.
        Route *r = nullptr;
        if (const size_t ri = by_key.find(RouteKey{from.id, to.id, good}); ri != RouteIndex::kNotFound) r = &s.routes[ri];
        const size_t cur_slot = static_cast<size_t>(to_idx) * static_cast<size_t>(kKinds) + static_cast<size_t>(good);
        if (current[cur_slot] >= 0 && &s.routes[static_cast<size_t>(current[cur_slot])] != r) {
            Route &old = s.routes[static_cast<size_t>(current[cur_slot])];
            if (old.open) {
                old.open = false;
                old.closed_years = x.now;
                const std::string why = old.hops.empty() ? std::string() : [&]() {
                    for (size_t h = 0; h + 1 < old.hops.size(); ++h)
                        for (auto [it, end] = links_between(old.hops[h], old.hops[h + 1]); it != end; ++it) {
                            const std::string w = link_closed(x, s.links[(*it)[2]]);
                            if (!w.empty()) return w;
                        }
                    return std::string();
                }();
                old.closed_why = !why.empty() ? why : "a nearer or surer supplier: " + from.place;
            }
            current[cur_slot] = -1;
        }
        if (!r) {
            by_key.insert_or_assign(RouteKey{from.id, to.id, good}, s.routes.size());
            s.routes.push_back(Route{});
            r = &s.routes.back();
            r->id = s.next_route++;
            r->from = from.id;
            r->to = to.id;
            r->good = good;
            r->since = x.now;
        }
        if (!r->open) {
            r->open = true;
            r->since = x.now;
            r->closed_years = -1.0;
            r->closed_why.clear();
        }
        if (same_way >= 0 ? same_way != 0 : (r->hops == hops && follows_links(x, *r, links))) {
            // Planetwide: the same way as last season; only the days along it may have changed.
            r->land = r->river = r->sea = 0.0;
            for (const int32_t li : links) {
                r->land += s.links[li].land;
                r->river += s.links[li].river;
                r->sea += s.links[li].sea;
            }
        } else {
            r->hops = hops;
            lay_route(x, *r, links);
        }
        r->delivered = 1.0 - loss;
        const bool first_ship = r->by_sea() && s.challenges.watches_first_ship(to.id) &&
            std::none_of(s.routes.begin(), s.routes.end(), [&](const Route &other) {
                return other.to == to.id && other.by_sea() && other.total > 0.0;
            });
        r->sent += sent;
        r->arrived += arrived;
        r->total += arrived;
        r->cargo_years = x.now;
        r->cargo_sent = sent;
        r->cargo_arrived = arrived;
        r->carried_bits |= 1u;
        current[cur_slot] = static_cast<int32_t>(r - s.routes.data());
        if (gift) remember_gift(x, from, to, *r, sent, arrived);
        if (r->by_sea()) {
            s.challenges.witness_event(challenges::Board::Arrival, to.id, to.cell, x.world, from.id, first_ship);
            from.econ.flow.write().season_sea_out[good] += sent;
            to.econ.flow.write().season_sea_in[good] += arrived;
            int32_t embark_cell = -1, land_cell = -1;
            route_port_cells_with_drainage(*r, x.world.elevation(), x.world.sea(), embark_cell, land_cell, &x.world.drainage());
            const int32_t ep = resolve_port_group(s, x.world.grid(), embark_cell, from.id, &by_cell);
            const int32_t lp = resolve_port_group(s, x.world.grid(), land_cell, to.id, &by_cell);
            if (Group *ge = group_of(ep)) ge->econ.flow.write().port_sea_out[good] += sent;
            if (Group *gl = group_of(lp)) gl->econ.flow.write().port_sea_in[good] += arrived;
        } else {
            // Over land and by river: what left by the first edge, what arrived by the last.
            const bool river_out = !r->modes.empty() && r->modes.front() == TravelMode::River;
            const bool river_in = !r->modes.empty() && r->modes.back() == TravelMode::River;
            (river_out ? from.econ.flow.write().season_river_out : from.econ.flow.write().season_land_out)[good] += sent;
            (river_in ? to.econ.flow.write().season_river_in : to.econ.flow.write().season_land_in)[good] += arrived;
        }
        // Phase 4 (resale & middleman towns): every town between source and destination on a long
        // rare-good road buys and resells the cargo along the chain, earning brokerage livelihood
        // that sustains market towns in poor land while the road lives (and vanishes when it fails).
        if (r->hops.size() >= 3 && (is_rare(good) || good == kSilver)) {
            const double broker_per_unit = 0.14 / std::max(0.02, need_of(good));
            const double raw_gain = arrived * broker_per_unit;
            for (size_t h = 1; h + 1 < r->hops.size(); ++h) {
                if (Group *mid = group_of(r->hops[h])) {
                    const double cap_gain = std::max(35.0, mid->population * 0.45);
                    mid->econ.transit_year += std::min(raw_gain, cap_gain);
                }
            }
            if (is_rare(good)) {
                for (size_t h = 1; h < r->hops.size(); ++h) {
                    const Group *ga = group_of(r->hops[h - 1]), *gb = group_of(r->hops[h]);
                    if (ga && gb && ga->people != gb->people)
                        if (Contact *c = contact_fast(ga->people, gb->people)) c->last_trade_years = x.now;
                }
            }
        }
        // Between peoples: the contact's counts and story (sprint 7).
        if (from.people != to.people && is_food(good)) {
            if (Contact *c = contact_fast(from.people, to.people)) {
                const bool ab = from.people == c->a;
                (ab ? c->food_ab : c->food_ba) += arrived;
                (ab ? c->season_ab : c->season_ba) += arrived;
                c->food_total += arrived;
                if (arrived >= 1.0) c->last_trade_years = x.now;
                const double short_share = need[to_idx][kWild] / std::max(1.0, to.population);
                if (short_share >= 0.05 && arrived >= 0.25 * need[to_idx][kWild]) ++c->lean_years_carried;
                tell_people_trade(x, *c, from.people, to.people, arrived, to, *r);
            }
        } else if (from.people != to.people) {
            if (Contact *c = contact_fast(from.people, to.people))
                if (arrived >= 1.0) c->last_trade_years = x.now;
        }
    };
    // Food: the least lost kind first, the rest of the need from the next.
    // Snapshot hops for any winning Partner choices before Pass 0 can grow or update s.routes.
    std::vector<std::vector<int32_t>> partner_saved_hops;
    for (size_t i = 0; i < n; ++i) {
        if (food_left[i] <= 1e-6) continue;
        for (const int k : {kGrain, kLivestock, kFish}) {
            if (has_choice[i][k] && chosen[i][k].kind == CandKind::Partner) {
                const std::vector<int32_t> &sh = *partner_edges[static_cast<size_t>(chosen[i][k].aux)].hops;
                chosen[i][k].aux = static_cast<int32_t>(partner_saved_hops.size());
                partner_saved_hops.emplace_back(sh.rbegin(), sh.rend());
            }
        }
    }
    // Simulation Pace: materialize hops/links and check whether each ask's route
    // already runs the way asked, side by side (reads only), only for asks that
    // actually carry cargo.
    auto resolve_asks = [&](const std::vector<Ask> &asks) {
        std::vector<ResolvedAsk> out(asks.size());
        const RouteIndex &by_key_ref = by_key;
        parallel_for(static_cast<int>(asks.size()), 16, [&](int begin, int end) {
            for (int j = begin; j < end; ++j) {
                const Ask &a = asks[j];
                if (a.want <= 1e-9) continue;
                ResolvedAsk &res = out[static_cast<size_t>(j)];
                const size_t existing_ri = by_key_ref.find(RouteKey{s.groups[a.c.supplier].id, s.groups[a.to].id, a.good});
                switch (a.c.kind) {
                    case CandKind::CraftJob:
                        path_of_vecs(jobs[static_cast<size_t>(a.c.src)].b, a.to, res.hops, res.links);
                        break;
                    case CandKind::FoodJob:
                        path_of2_vecs(jobs[static_cast<size_t>(a.c.src)].b2, a.to, a.c.slot, res.hops, res.links);
                        break;
                    case CandKind::Gift:
                        path_of_vecs(*gift_best[static_cast<size_t>(a.c.src)], a.to, res.hops, res.links);
                        break;
                    case CandKind::Partner: {
                        res.hops = partner_saved_hops[static_cast<size_t>(a.c.aux)];
                        res.links = hop_links(x, net, res.hops, a.good, a.c.salted);
                        break;
                    }
                    case CandKind::KeepRoute: {
                        const Route &kr = s.routes[static_cast<size_t>(a.c.aux)];
                        res.links = hop_links(x, net, kr.hops, a.good, a.c.salted);
                        if (existing_ri == static_cast<size_t>(a.c.aux)) {
                            const bool same = follows_links(x, kr, res.links);
                            res.same_way = same ? 1 : 0;
                            if (!same) res.hops = kr.hops;
                            continue;
                        }
                        res.hops = kr.hops;
                        break;
                    }
                    case CandKind::None:
                        continue;
                }
                if (existing_ri != RouteIndex::kNotFound) {
                    const Route &r = s.routes[existing_ri];
                    res.same_way = (r.hops == res.hops && follows_links(x, r, res.links)) ? 1 : 0;
                }
            }
        }, 64);
        return out;
    };
    for (int pass = 0; pass < 3; ++pass) {
        std::vector<Ask> asks;
        for (size_t i = 0; i < n; ++i) {
            if (food_left[i] <= 1e-6) continue;
            int kinds[3];
            int nk = 0;
            for (const int k : {kGrain, kLivestock, kFish})
                if (has_choice[i][k]) kinds[nk++] = k;
            if (pass >= nk) continue;
            // Stable sort up to 3 elements by loss (exact match to std::stable_sort).
            if (nk >= 2 && chosen[i][kinds[1]].loss < chosen[i][kinds[0]].loss) std::swap(kinds[0], kinds[1]);
            if (nk == 3) {
                if (chosen[i][kinds[2]].loss < chosen[i][kinds[1]].loss) std::swap(kinds[1], kinds[2]);
                if (chosen[i][kinds[1]].loss < chosen[i][kinds[0]].loss) std::swap(kinds[0], kinds[1]);
            }
            const int k = kinds[pass];
            asks.push_back(Ask{static_cast<int32_t>(i), chosen[i][k], k, food_left[i]});
        }
        if (asks.empty()) break;
        fill(asks);
        const std::vector<ResolvedAsk> resolved = resolve_asks(asks);
        for (size_t j = 0; j < asks.size(); ++j) {
            const Ask &a = asks[j];
            if (a.want <= 1e-9) continue;
            const double before = got[a.to][a.good];
            carry_resolved(a.to, a.c.supplier, a.good, a.want, a.c.loss, a.c.gift,
                           resolved[j].hops, resolved[j].links, resolved[j].same_way);
            food_left[a.to] = std::max(0.0, food_left[a.to] - (got[a.to][a.good] - before));
        }
    }
    // A charter is a last resort, after ordinary deliveries. Keep six months
    // of food at the donor and carry only grain that actually exists.
    for (const auto &charter : s.reserve_charters) {
        for (int32_t id : charter.members) {
            if (id >= static_cast<int32_t>(net.index.size())) continue;
            const int32_t to = net.index[id];
            if (to < 0 || s.groups[to].survival.mobile() || food_left[to] <= 1e-6) continue;
            int32_t best_from = -1;
            double best_loss = 1.0, best_want = 0.0;
            std::vector<int32_t> best_hops, best_links;
            double delivered = 0.0;
            for (int32_t from_id : charter.members) {
                if (from_id == id || from_id >= static_cast<int32_t>(net.index.size())) continue;
                const int32_t from = net.index[from_id];
                if (from < 0 || food_left[from] > 1e-6) continue;
                const auto &g = s.groups[from];
                if (g.people != s.groups[to].people || g.survival.mobile() || !g.culture.uses(culture::kGranaries)) continue;
                const double spare = std::min(g.econ.stock[kGrain], g.stores - 0.5 * g.population);
                if (spare <= 1e-6) continue;
                std::vector<int32_t> hops = {from_id, id};
                std::vector<int32_t> links = hop_links(x, net, hops, kGrain, true);
                if (links.empty()) continue;
                const double loss = route_loss(x, links, kGrain, true);
                if (loss >= 1.0 - kMinDelivered) continue;
                const double credit = std::min(food_left[to], spare * (1.0 - loss));
                if (credit <= delivered) continue;
                delivered = credit;
                best_from = from;
                best_loss = loss;
                best_want = credit / (1.0 - loss);
                best_hops = std::move(hops);
                best_links = std::move(links);
            }
            if (delivered <= 1e-6) continue;
            carry_resolved(to, best_from, kGrain, best_want, best_loss, false, best_hops, best_links);
            food_left[to] -= delivered;
            RecordEntry e;
            e.kind = RecordKind::Trade;
            e.years = x.now;
            e.cause_record = charter.record;
            e.title = "Grain from the reserve";
            e.text = s.groups[best_from].place + " sent " +
                     thousands(std::round(delivered * 12.0)) + " person-months of grain after travel losses to " +
                     s.groups[to].place + ".";
            e.has_place = true;
            e.place = x.world.grid().center(s.groups[to].cell);
            s.add(e);
        }
    }
    for (auto &mission : s.projects) {
        if (mission.reading || (mission.kind != Society::SeedFleet && mission.kind != Society::RefugeCompact)) continue;
        Group *source = group_of(mission.site), *target = group_of(mission.a);
        if (!source || !target || source->survival.mobile() || target->survival.mobile()) continue;
        const bool seeds = mission.kind == Society::SeedFleet;
        const int crop = source->crop;
        if (seeds && (crop < 0 || (target->tamed & (1u << crop)) ||
                      kind_factor(x.world, *source, crop, target->cell, 0) < 0.45)) continue;
        const auto former = std::find_if(s.routes.begin(), s.routes.end(), [&](const Route &r) {
            return r.from == source->id && r.to == target->id && r.good == kGrain && r.open && (!seeds || r.by_sea());
        });
        if (former == s.routes.end()) continue;
        const int32_t supplier = net.index[source->id];
        const std::vector<int32_t> hops = former->hops;
        const std::vector<int32_t> links = hop_links(x, net, hops, kGrain, true);
        if (links.empty()) continue;
        if (seeds && std::none_of(links.begin(), links.end(),
            [&](int link) { return s.links[link].sea > 0.0; })) continue;
        const double loss = route_loss(x, links, kGrain, true);
        if (loss >= 1.0 - kMinDelivered) continue;
        const int receiver = net.index[target->id];
        const double spare = std::min(source->econ.stock[kGrain], source->stores - 0.75 * source->population);
        const double wanted = seeds ? std::max(1.0, target->population / 120.0) : food_left[receiver];
        const double sent = std::min(spare, wanted / (1.0 - loss));
        if (sent <= 1e-6) continue;
        if (seeds && sent * (1.0 - loss) < wanted - 1e-6) continue;
        const double before = got[receiver][kGrain];
        carry_resolved(receiver, supplier, kGrain, sent, loss, false, hops, links);
        const double arrived = got[receiver][kGrain] - before;
        if (arrived <= 1e-6) continue;
        food_left[receiver] = std::max(0.0, food_left[receiver] - arrived);
        if (seeds) tame(x, *target, crop, false, nullptr, source->adapt[crop]);
        mission.reading = 1;
        RecordEntry e;
        e.kind = RecordKind::Trade;
        e.years = x.now;
        e.title = seeds ? "The seed fleet lands" : "Grain for the displaced";
        e.text = town_in(*source) + " delivered " + mana_text(arrived * 12.0) + " person-months of grain to " + town_in(*target) + ".";
        e.cause_record = mission.record;
        e.has_place = true;
        e.place = x.world.grid().center(target->cell);
        s.add(e);
    }
    {
        std::vector<Ask> asks;
        asks.reserve(n * 2);
        for (size_t i = 0; i < n; ++i)
            for (int ci = 0; ci < kCraftCount; ++ci) {
                const int k = kCraftGoods[ci];
                if (has_choice[i][k] && need[i][k] > 1e-6) asks.push_back(Ask{static_cast<int32_t>(i), chosen[i][k], k, need[i][k]});
            }
        fill(asks);
        const std::vector<ResolvedAsk> resolved = resolve_asks(asks);
        for (size_t j = 0; j < asks.size(); ++j) {
            if (asks[j].want <= 1e-9) continue;
            carry_resolved(asks[j].to, asks[j].c.supplier, asks[j].good, asks[j].want, asks[j].c.loss, asks[j].c.gift,
                           resolved[j].hops, resolved[j].links, resolved[j].same_way);
        }
    }
    // What each village now leaves to trade: a good an open route brings a good share of.
    for (size_t i = 0; i < n; ++i) {
        Group &g = s.groups[i];
        if (g.merged) continue;  // what it leaves to trade is as it was
        g.econ.buys = 0;
        for (int ci = 0; ci < kCraftCount; ++ci) {
            const int k = kCraftGoods[ci];
            const int32_t cur_ri = current[i * static_cast<size_t>(kKinds) + static_cast<size_t>(k)];
            if (cur_ri < 0 || !s.routes[static_cast<size_t>(cur_ri)].open) continue;
            const double used = std::max(g.econ.last->used[k], 1e-9);
            if (g.econ.last->in[k] + g.econ.year->in[k] >= kBuyShare * used && got[i][k] > 0.0) g.econ.buys |= 1u << k;
        }
    }
    // Routes that carried nothing for a year, or whose villages are gone, close.
    auto gone = [&](const Route &r) {
        return r.from >= static_cast<int32_t>(net.index.size()) || r.to >= static_cast<int32_t>(net.index.size()) ||
               net.index[r.from] < 0 || net.index[r.to] < 0;
    };
    // Planetwide: check each open route's way side by side without allocating per-route link vectors.
    std::vector<uint8_t> broken_kind(s.routes.size(), 0);
    parallel_for(static_cast<int>(s.routes.size()), 16, [&](int begin, int end) {
        for (int ri = begin; ri < end; ++ri) {
            const Route &r = s.routes[ri];
            if (!r.open || gone(r) || frozen(r)) continue;
            broken_kind[static_cast<size_t>(ri)] =
                check_route_broken(x, net, r, s.groups[net.index[r.from]].econ.salt_met >= 0.5);
        }
    }, 256);
    for (size_t ri = 0; ri < s.routes.size(); ++ri) {
        Route &r = s.routes[ri];
        if (!r.open) continue;
        if (gone(r)) {
            r.open = false;
            r.closed_years = x.now;
            r.closed_why = "a village at its end is gone";
            continue;
        }
        if (frozen(r)) continue;
        // A way that closed (storms, war, a village gone) closes its routes at once; a route that
        // carried nothing for a year closes too.
        const Group &from = s.groups[net.index[r.from]];
        const uint8_t bk = broken_kind[ri];
        const bool river_changed = r.river > 0.0 && (r.carried_bits & 1u) == 0u &&
                                   (bk == 2 || (bk == 1 && !r.modes.empty()));
        const bool broken = bk != 0;
        if (!broken && ((r.carried_bits & 0xFu) != 0u || x.now - r.since < 1.0)) continue;
        r.open = false;
        r.closed_years = x.now;
        std::string why;
        if (broken) {
            for (size_t h = 0; h + 1 < r.hops.size() && why.empty(); ++h)
                for (auto [it, end] = links_between(r.hops[h], r.hops[h + 1]); it != end; ++it) {
                    const int32_t li = (*it)[2];
                    if (!net.open[static_cast<size_t>(li)]) {
                        const std::string w = link_closed(x, s.links[static_cast<size_t>(li)], &net.index);
                        if (!w.empty()) why = w;
                    }
                }
            if (why.empty()) why = river_changed ? "the river way has changed" : "the way between them is gone";
        }
        if (why.empty()) why = avail[net.index[r.from]][r.good] < 1.0 ? from.place + " has none to spare" : "no longer needed";
        r.closed_why = why;
    }
    // Presentation-facing supply-chain attribution for the season now ended.
    for (Group &g : s.groups) {
        g.econ.flow.write().storm_blocked_goods = 0;
        g.econ.flow.write().storm_draw_goods = 0;
        g.econ.flow.write().local_shift_goods = 0;
        g.econ.flow.write().sea_closed_by_storm = 0;
        g.econ.flow.write().local_work_shift = 0;
    }
    for (const Route &r : s.routes) {
        if (r.open || !r.by_sea() || r.closed_why != "storms close the sea" ||
            x.now - r.closed_years > kRouteForgetYears)
            continue;
        bool still_stormy = x.now < s.storm_until;
        for (size_t h = 0; !still_stormy && h + 1 < r.hops.size(); ++h)
            for (auto [it, end] = links_between(r.hops[h], r.hops[h + 1]); it != end && !still_stormy; ++it) {
                const int32_t li = (*it)[2];
                if (!net.open[static_cast<size_t>(li)])
                    still_stormy = link_closed(x, s.links[static_cast<size_t>(li)], &net.index) == "storms close the sea";
            }
        if (!still_stormy) continue;
        if (Group *to = group_of(r.to)) {
            to->econ.flow.write().storm_blocked_goods |= (1u << r.good);
            to->econ.flow.write().sea_closed_by_storm = 1;
        }
        if (Group *from = group_of(r.from)) from->econ.flow.write().sea_closed_by_storm = 1;
        int32_t embark_cell = -1, land_cell = -1;
        route_port_cells_with_drainage(r, x.world.elevation(), x.world.sea(), embark_cell, land_cell, &x.world.drainage());
        const int32_t ep = resolve_port_group(s, x.world.grid(), embark_cell, r.from, &by_cell);
        const int32_t lp = resolve_port_group(s, x.world.grid(), land_cell, r.to, &by_cell);
        if (Group *ge = group_of(ep)) ge->econ.flow.write().sea_closed_by_storm = 1;
        if (Group *gl = group_of(lp)) {
            gl->econ.flow.write().sea_closed_by_storm = 1;
            gl->econ.flow.write().storm_blocked_goods |= (1u << r.good);
        }
    }
    for (Group &g : s.groups) {
        if (g.survival.mobile()) continue;  // a band or camp has no town to show it
        const double pop = std::max(g.population, 1.0);
        for (int k = 0; k < kKinds; ++k) {
            const double inflow = g.econ.flow->season_made[k] + g.econ.flow->season_sea_in[k] +
                                  g.econ.flow->season_land_in[k] + g.econ.flow->season_river_in[k];
            const double drop = std::max(0.0, g.econ.flow->season_start_stock[k] - g.econ.stock[k]);
            const double draw = std::min(drop, std::max(0.0, g.econ.flow->season_used[k] - inflow));
            g.econ.flow.write().reserve_draw[k] = draw;
            const double met = k == kSalt ? g.econ.salt_met : k == kTimber ? g.econ.timber_met : k == kFiber ? g.econ.fiber_met :
                               k == kWool ? g.econ.wool_met : 1.0;
            if (((g.econ.flow->storm_blocked_goods >> k) & 1u) != 0u && (draw > 1e-6 || (k >= kSalt && met < 0.75)))
                g.econ.flow.write().storm_draw_goods |= (1u << k);
        }
        for (int ci = 0; ci < kCraftCount; ++ci) {
            const int k = kCraftGoods[ci];
            const bool had_import = ((g.econ.flow->prev_buys >> k) & 1u) != 0u ||
                                    ((g.econ.flow->storm_blocked_goods >> k) & 1u) != 0u;
            if (had_import && g.econ.flow->season_made[k] > 0.05 * pop * need_of(k) * 0.25)
                g.econ.flow.write().local_shift_goods |= (1u << k);
        }
        if (g.econ.flow->local_shift_goods != 0u ||
            (g.econ.flow->sea_closed_by_storm != 0u && g.econ.craft + 1e-6 < g.econ.flow->prev_craft)) {
            g.econ.flow.write().local_work_shift = 1;
        }
    }
}

}  // namespace detail

// --- Once a year ------------------------------------------------------------------------------

namespace detail {

namespace {

// Deterministic hash of river crossing services (ferries + bridges) for surface-link caching.
uint64_t hash_crossing_services(const CrossingServices &services) {
    std::vector<std::pair<int32_t, uint8_t>> entries;
    entries.reserve(services.size());
    for (const auto &[cell, kind] : services) entries.emplace_back(cell, static_cast<uint8_t>(kind));
    std::sort(entries.begin(), entries.end());
    uint64_t h = 0xcbf29ce484222325ull;
    for (const auto &[cell, kind] : entries) {
        h ^= static_cast<uint64_t>(static_cast<uint32_t>(cell)) | (static_cast<uint64_t>(kind) << 32);
        h *= 0x100000001b3ull;
    }
    return h | 1u;
}

// Use the same land search and costs for portages and all-land trade. Keep
// land links independently of sailing, so a shorter sea crossing can close
// without erasing a viable land way.
void append_surface_links(Ctx &x, const std::vector<int32_t> &sources, const std::vector<int32_t> &source_ids,
                          const std::vector<int32_t> &source_peoples, const std::vector<uint8_t> &sails,
                          const CrossingServices &services, uint64_t services_hash, bool sea_only) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const HexGrid &grid = world.grid();
    const double sea = world.sea();
    const Drainage &drain = world.drainage();
    auto is_open_water = [&](int c) { return world.elevation()[c] <= sea || drain.large_lake(c); };
    auto &cache = world.trade_link_cache(sea_only ? 1 : 0);
    const uint64_t wgen = world.generation();
    const uint64_t rrev = world.road_revision();
    const uint64_t pser = world.pass_serial();
    const auto &added_roads = world.added_roads();
    const int n_cells = grid.cell_count();

    // 1. Exact cache hit: world, roads, passes, crossings, and active sources unchanged.
    if (cache.valid && cache.world_gen == wgen && cache.road_revision == rrev && cache.pass_serial == pser &&
        cache.road_cursor == added_roads.size() && cache.services_hash == services_hash &&
        cache.source_cells == sources && cache.source_ids == source_ids &&
        (!sea_only || (cache.sails == sails && cache.source_peoples == source_peoples))) {
        return;
    }

    auto build_one_link = [&](int32_t oa, int32_t ob, const SocietyWorld::TradeLinkCache::Meet &m,
                              TradeLink &l) -> bool {
        l = TradeLink{};
        std::vector<int32_t> pa;
        for (int32_t cur = m.u; cur >= 0; cur = cache.from[static_cast<size_t>(cur)]) pa.push_back(cur);
        std::reverse(pa.begin(), pa.end());
        for (int32_t cur = m.v; cur >= 0; cur = cache.from[static_cast<size_t>(cur)]) pa.push_back(cur);
        const Group &ga = s.groups[static_cast<size_t>(oa)], &gb = s.groups[static_cast<size_t>(ob)];
        for (size_t i = 0; i + 1 < pa.size(); ++i) {
            const int c = pa[i], k = pa[i + 1];
            int e = grid.neighbor_begin(c);
            while (e < grid.neighbor_end(c) && grid.neighbor(e) != k) ++e;
            if (e >= grid.neighbor_end(c)) continue;
            const double d = world.trade_step(c, e, true);
            const bool wet_c = is_open_water(c), wet_k = is_open_water(k);
            if (wet_c || wet_k) {
                l.modes.push_back(TravelMode::Sea);
                l.sea += d;
                if (!wet_c && wet_k && l.port_a < 0) l.port_a = c;
                if (wet_c && !wet_k) l.port_b = k;
            } else {
                l.modes.push_back(TravelMode::Land);
                l.land += d;
            }
        }
        if (sea_only && l.sea <= 0.0) return false;
        if (l.sea > 0.0) l.sailor = sails[static_cast<size_t>(oa)] ? ga.people : gb.people;
        if (ga.id < gb.id) {
            l.a = ga.id;
            l.b = gb.id;
        } else {
            l.a = gb.id;
            l.b = ga.id;
            std::reverse(pa.begin(), pa.end());
            std::reverse(l.modes.begin(), l.modes.end());
            std::swap(l.port_a, l.port_b);
        }
        l.path = std::move(pa);
        return true;
    };

    // 2. Incremental monotone Voronoi update when only new sources, new roads, and/or
    // new/upgraded bridges & ferries were added (all strictly cost-decreasing).
    bool can_incremental = cache.valid && cache.world_gen == wgen && cache.road_revision == rrev &&
                           cache.pass_serial == pser && cache.road_cursor <= added_roads.size() &&
                           cache.dist.size() == static_cast<size_t>(n_cells) &&
                           sources.size() >= cache.source_cells.size();
    std::vector<int32_t> new_indices;
    std::vector<int32_t> cheaper_cells;
    if (can_incremental) {
        // Check crossing services: every previous ferry/bridge must remain at equal or better rank.
        if (cache.services_hash != services_hash) {
            auto rank = [](CrossingKind k) {
                return k == CrossingKind::Bridge ? 2 : (k == CrossingKind::Ferry ? 1 : 0);
            };
            for (const auto &[cell, prev_kind] : cache.services) {
                auto it = services.find(cell);
                if (it == services.end() || rank(it->second) < rank(prev_kind)) {
                    can_incremental = false;
                    break;
                }
            }
            if (can_incremental) {
                for (const auto &[cell, cur_kind] : services) {
                    auto it = cache.services.find(cell);
                    if (it == cache.services.end() || rank(cur_kind) > rank(it->second))
                        cheaper_cells.push_back(cell);
                }
            }
        }
        if (can_incremental && cache.road_cursor < added_roads.size()) {
            const size_t n_new_roads = added_roads.size() - cache.road_cursor;
            if (n_new_roads > 128) {
                can_incremental = false;
            } else {
                for (size_t ri = cache.road_cursor; ri < added_roads.size(); ++ri)
                    cheaper_cells.push_back(added_roads[ri]);
            }
        }
        if (can_incremental && cheaper_cells.size() > 160) can_incremental = false;
    }
    if (can_incremental) {
        const size_t prev_n = cache.source_cells.size();
        for (size_t i = 0; i < prev_n; ++i) {
            if (cache.source_ids[i] != source_ids[i]) {
                can_incremental = false;
                break;
            }
            const int32_t old_c = cache.source_cells[i];
            const int32_t new_c = sources[i];
            if (old_c >= 0) {
                if (new_c != old_c || (sea_only && (cache.sails[i] != sails[i] || cache.source_peoples[i] != source_peoples[i]))) {
                    can_incremental = false;
                    break;
                }
            } else if (new_c >= 0) {
                if (new_c >= n_cells || cache.dist[static_cast<size_t>(new_c)] == 0.0) {
                    can_incremental = false;
                    break;
                }
                new_indices.push_back(static_cast<int32_t>(i));
            }
        }
        if (can_incremental) {
            for (size_t i = prev_n; i < sources.size(); ++i) {
                if (sources[i] >= 0) {
                    if (sources[i] >= n_cells || cache.dist[static_cast<size_t>(sources[i])] == 0.0) {
                        can_incremental = false;
                        break;
                    }
                    new_indices.push_back(static_cast<int32_t>(i));
                }
            }
        }
        if (new_indices.size() > 64) can_incremental = false;
    }

    if (can_incremental) {
        cache.source_cells = sources;
        cache.source_ids = source_ids;
        cache.road_cursor = added_roads.size();
        cache.services_hash = services_hash;
        cache.services = services;
        if (sea_only) {
            cache.sails = sails;
            cache.source_peoples = source_peoples;
        }
        cache.owner_cells.resize(sources.size());
        if (new_indices.empty() && cheaper_cells.empty()) {
            // Only inactive/mobile/merged groups were appended; links are identical.
            return;
        }
        std::vector<int32_t> dirty_cells;
        dirty_cells.reserve((new_indices.size() + cheaper_cells.size()) * 64);
        std::vector<uint8_t> affected(sources.size(), 0);
        world.trade_search_incremental(cache, new_indices, cheaper_cells, sources, sails, kLinkReach, dirty_cells,
                                       affected);
        std::sort(dirty_cells.begin(), dirty_cells.end());
        dirty_cells.erase(std::unique(dirty_cells.begin(), dirty_cells.end()), dirty_cells.end());
        for (size_t o = 0; o < affected.size(); ++o) {
            if (!affected[o]) continue;
            auto &vec = cache.owner_cells[o];
            vec.erase(std::remove_if(vec.begin(), vec.end(), [&](int32_t c) {
                          return cache.owner[static_cast<size_t>(c)] != static_cast<int32_t>(o);
                      }),
                      vec.end());
        }
        // Only push dirty cells whose owner actually changed (already in owner_cells if same owner).
        std::vector<uint8_t> in_owner_cells(static_cast<size_t>(n_cells), 0);
        for (size_t o = 0; o < affected.size(); ++o) {
            if (!affected[o]) continue;
            for (const int32_t c : cache.owner_cells[o]) in_owner_cells[static_cast<size_t>(c)] = 1;
        }
        for (const int32_t c : dirty_cells) {
            const int32_t o = cache.owner[static_cast<size_t>(c)];
            if (o >= 0 && !in_owner_cells[static_cast<size_t>(c)]) {
                cache.owner_cells[static_cast<size_t>(o)].push_back(c);
                in_owner_cells[static_cast<size_t>(c)] = 1;
            }
        }
        auto is_affected_pair = [&](uint64_t pk) {
            const uint32_t oa = static_cast<uint32_t>(pk >> 32);
            const uint32_t ob = static_cast<uint32_t>(pk & 0xFFFFFFFFu);
            return (oa < affected.size() && affected[oa]) || (ob < affected.size() && affected[ob]);
        };
        for (auto it = cache.best.begin(); it != cache.best.end();) {
            if (is_affected_pair(it->first))
                it = cache.best.erase(it);
            else
                ++it;
        }
        std::vector<uint64_t> touched;
        for (size_t o = 0; o < affected.size(); ++o) {
            if (!affected[o]) continue;
            for (const int32_t c : cache.owner_cells[o]) {
                const int32_t oc = cache.owner[static_cast<size_t>(c)];
                for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                    const int k = grid.neighbor(e);
                    const int32_t ok = cache.owner[static_cast<size_t>(k)];
                    if (ok < 0 || ok == oc) continue;
                    if (oc > ok && affected[static_cast<size_t>(ok)]) continue;
                    const int32_t lo = oc < ok ? oc : ok;
                    const int32_t hi = oc < ok ? ok : oc;
                    const int32_t u = oc < ok ? c : k;
                    const int32_t v = oc < ok ? k : c;
                    const bool wet = is_open_water(u) || is_open_water(v);
                    if (wet && !sails[static_cast<size_t>(lo)] && !sails[static_cast<size_t>(hi)]) continue;
                    int ue = e;
                    if (oc > ok) {
                        ue = grid.neighbor_begin(u);
                        while (ue < grid.neighbor_end(u) && grid.neighbor(ue) != v) ++ue;
                        if (ue >= grid.neighbor_end(u)) continue;
                    }
                    const double step = world.trade_step(u, ue, true);
                    const double cost = cache.dist[static_cast<size_t>(u)] + step + cache.dist[static_cast<size_t>(v)];
                    if (cost > kLinkReach) continue;
                    const uint64_t pk = pack_pair_i32(lo, hi);
                    auto it = cache.best.find(pk);
                    if (it == cache.best.end()) {
                        cache.best.emplace(pk, SocietyWorld::TradeLinkCache::Meet{cost, u, v});
                        touched.push_back(pk);
                    } else if (cost < it->second.cost) {
                        it->second = SocietyWorld::TradeLinkCache::Meet{cost, u, v};
                    }
                }
            }
        }
        std::sort(touched.begin(), touched.end());
        std::vector<uint64_t> new_keys;
        std::vector<TradeLink> new_links;
        new_keys.reserve(touched.size());
        new_links.reserve(touched.size());
        for (const uint64_t pk : touched) {
            const int32_t lo = static_cast<int32_t>(pk >> 32);
            const int32_t hi = static_cast<int32_t>(pk & 0xFFFFFFFFu);
            TradeLink l;
            if (build_one_link(lo, hi, cache.best[pk], l)) {
                new_keys.push_back(pk);
                new_links.push_back(std::move(l));
            }
        }
        // Linear merge of surviving unchanged links + sorted newly built links (zero extra copies).
        std::vector<uint64_t> merged_keys;
        std::vector<TradeLink> merged_links;
        merged_keys.reserve(cache.link_keys.size() + new_keys.size());
        merged_links.reserve(cache.links.size() + new_links.size());
        size_t i = 0, j = 0;
        while (i < cache.link_keys.size() || j < new_keys.size()) {
            while (i < cache.link_keys.size() && is_affected_pair(cache.link_keys[i])) ++i;
            if (i < cache.link_keys.size() && (j >= new_keys.size() || cache.link_keys[i] < new_keys[j])) {
                merged_keys.push_back(cache.link_keys[i]);
                merged_links.push_back(std::move(cache.links[i]));
                ++i;
            } else if (j < new_keys.size()) {
                merged_keys.push_back(new_keys[j]);
                merged_links.push_back(std::move(new_links[j]));
                ++j;
            }
        }
        cache.link_keys = std::move(merged_keys);
        cache.links = std::move(merged_links);
        return;
    }

    // 3. Full rebuild directly into cache (no scratch -> cache copy, single TradeLink list).
    world.trade_search_into(cache, sources, sails, kLinkReach);
    cache.world_gen = wgen;
    cache.road_revision = rrev;
    cache.pass_serial = pser;
    cache.road_cursor = added_roads.size();
    cache.services_hash = services_hash;
    cache.services = services;
    cache.source_cells = sources;
    cache.source_ids = source_ids;
    if (sea_only) {
        cache.sails = sails;
        cache.source_peoples = source_peoples;
    } else {
        cache.sails.clear();
        cache.source_peoples.clear();
    }
    cache.owner_cells.assign(sources.size(), {});
    for (const int32_t c : cache.reached) {
        const int32_t oc = cache.owner[static_cast<size_t>(c)];
        if (oc >= 0 && static_cast<size_t>(oc) < cache.owner_cells.size())
            cache.owner_cells[static_cast<size_t>(oc)].push_back(c);
    }
    cache.best.clear();
    for (const int32_t c : cache.reached) {
        const int32_t oc = cache.owner[static_cast<size_t>(c)];
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int k = grid.neighbor(e);
            const int32_t ok = cache.owner[static_cast<size_t>(k)];
            if (ok < 0 || ok <= oc) continue;
            const bool wet = is_open_water(c) || is_open_water(k);
            if (wet && !sails[static_cast<size_t>(oc)] && !sails[static_cast<size_t>(ok)]) continue;
            const double step = world.trade_step(c, e, true);
            const double cost = cache.dist[static_cast<size_t>(c)] + step + cache.dist[static_cast<size_t>(k)];
            if (cost > kLinkReach) continue;
            const uint64_t pk = pack_pair_i32(oc, ok);
            auto it = cache.best.find(pk);
            if (it == cache.best.end() || cost < it->second.cost)
                cache.best[pk] = SocietyWorld::TradeLinkCache::Meet{cost, c, k};
        }
    }
    std::vector<uint64_t> keys;
    keys.reserve(cache.best.size());
    for (const auto &[pk, _] : cache.best) keys.push_back(pk);
    std::sort(keys.begin(), keys.end());
    cache.link_keys.clear();
    cache.links.clear();
    cache.link_keys.reserve(keys.size());
    cache.links.reserve(keys.size());
    for (const uint64_t pk : keys) {
        const int32_t oa = static_cast<int32_t>(pk >> 32);
        const int32_t ob = static_cast<int32_t>(pk & 0xFFFFFFFFu);
        TradeLink l;
        if (build_one_link(oa, ob, cache.best[pk], l)) {
            cache.link_keys.push_back(pk);
            cache.links.push_back(std::move(l));
        }
    }
    cache.valid = true;
}

}  // namespace

void build_links(Ctx &x) {
    Society &s = x.s;
    s.links.clear();
    s.links_years = x.now;
    if (s.groups.size() < 2) return;
    std::vector<int32_t> sources, source_ids, source_peoples;
    std::vector<uint8_t> sails;
    sources.reserve(s.groups.size());
    source_ids.reserve(s.groups.size());
    source_peoples.reserve(s.groups.size());
    sails.reserve(s.groups.size());
    for (const Group &g : s.groups) {
        sources.push_back(g.survival.mobile() || g.merged ? -1 : g.cell);  // bands and camps keep no links, nor an aggregate's villages
        source_ids.push_back(g.id);
        source_peoples.push_back(g.people);
        const People *p = s.people_of(g.people);
        sails.push_back(p && p->sail_since >= 0.0 && x.world.land(g.cell).coast ? 1 : 0);
    }
    // The search charges a river crossing at the ferries and bridges there are now.
    const CrossingServices services = services_of(s, x.world);
    const uint64_t services_hash = hash_crossing_services(services);
    x.world.set_crossing_services(&services);
    x.world.warm_edge_cross_mask();
    const bool any_sails = std::any_of(sails.begin(), sails.end(), [](uint8_t sail) { return sail != 0; });
    const std::vector<uint8_t> no_sails(sources.size(), 0);
    if (any_sails && parallel_threads() > 1) {
        parallel_for(2, 2, [&](int begin, int end) {
            for (int layer = begin; layer < end; ++layer) {
                if (layer == 0)
                    append_surface_links(x, sources, source_ids, source_peoples, no_sails, services, services_hash, false);
                else
                    append_surface_links(x, sources, source_ids, source_peoples, sails, services, services_hash, true);
            }
        }, 1);
    } else {
        append_surface_links(x, sources, source_ids, source_peoples, no_sails, services, services_hash, false);
        if (any_sails)
            append_surface_links(x, sources, source_ids, source_peoples, sails, services, services_hash, true);
    }
    const auto &land_links = x.world.trade_link_cache(0).links;
    s.links.insert(s.links.end(), land_links.begin(), land_links.end());
    if (any_sails) {
        const auto &sea_links = x.world.trade_link_cache(1).links;
        s.links.insert(s.links.end(), sea_links.begin(), sea_links.end());
    }
    x.world.set_crossing_services(nullptr);
}

namespace {

const Route *main_food_route(const Society &s, int32_t to) {
    const Route *best = nullptr;
    for (const Route &r : s.routes)
        if (r.to == to && is_food(r.good) && r.arrived_last > 0.0 && (!best || r.arrived_last > best->arrived_last)) best = &r;
    return best;
}

std::string place_of_group(const Society &s, int32_t id) {
    const Group *g = s.group(id);
    return g ? town_in(*g) : std::string("a village now gone");
}

}  // namespace

// A people that can gather the labour builds a bridge where goods have crossed a river by ferry or raft
// in numbers that warrant it (most traffic first, a couple a year at most).
void build_bridges(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const Drainage &d = world.drainage();
    const CrossingServices services = services_of(s, world);
    const double cell_km = std::sqrt(4.0 * kPi / world.grid().cell_count()) * world.radius_km();
    struct TrafficScratch {
        std::vector<double> acc;
        std::vector<uint8_t> seen;
        std::vector<int32_t> touched;
    };
    static const ThreadScratch<TrafficScratch> traffic_scratch;
    TrafficScratch &ts = traffic_scratch.get();
    if (static_cast<int>(ts.acc.size()) < d.cells) {
        ts.acc.assign(static_cast<size_t>(d.cells), 0.0);
        ts.seen.assign(static_cast<size_t>(d.cells), 0);
    }
    ts.touched.clear();
    for (const Route &r : s.routes) {
        if (r.sent_last <= 0.0) continue;
        for (const RiverCrossing &c : world.crossings_along(r.path, r.modes, &services))
            if (c.kind == CrossingKind::Raft || c.kind == CrossingKind::Ferry) {
                const size_t idx = static_cast<size_t>(c.cell);
                if (!ts.seen[idx]) {
                    ts.seen[idx] = 1;
                    ts.touched.push_back(c.cell);
                }
                ts.acc[idx] += r.sent_last;
            }
    }
    std::sort(ts.touched.begin(), ts.touched.end());
    std::vector<std::pair<double, int32_t>> wanted;
    for (const int32_t cell : ts.touched) {
        const size_t idx = static_cast<size_t>(cell);
        const double goods = ts.acc[idx];
        ts.acc[idx] = 0.0;
        ts.seen[idx] = 0;
        const bool ferried = services.count(cell) != 0;
        const double threshold = ferried ? crossings::kBridgeTrafficFerry : crossings::kBridgeTrafficRaft;
        if (goods < threshold * 0.75) continue;
        const bool taught = goods < threshold && std::any_of(s.lives.begin(), s.lives.end(), [&](const GreatPerson &teacher) {
            const auto age = teacher.age(s.season);
            return teacher.calling == Society::bridgewright && age >= 16 && age < GreatPerson::lifetime &&
                   s.group(teacher.group) && world.distance_km(teacher.cell, cell) <= crossings::kBridgeReachCells * cell_km;
        });
        if (goods >= threshold || taught) wanted.emplace_back(-goods, cell);
    }
    std::sort(wanted.begin(), wanted.end());
    int built = 0;
    for (const auto &[neg_goods, cell] : wanted) {
        if (built >= crossings::kBridgesAYear) break;
        if (std::any_of(s.bridges.begin(), s.bridges.end(), [&](const Bridge &b) { return b.cell == cell; })) continue;
        const bool great = d.flow_km3[cell] >= crossings::kGreatBridgeKm3;
        const Group *builder = nullptr;
        for (const Group &g : s.groups) {
            if (g.survival.mobile() || g.population < crossings::kBridgeWorkers || g.econ.timber_met < kUpkeepMet) continue;
            if (world.distance_km(g.cell, cell) > crossings::kBridgeReachCells * cell_km) continue;
            const People *p = s.people_of(g.people);
            if (!p || p->culture.coordination < (great ? crossings::kGreatBridgeCoordination : crossings::kBridgeCoordination)) continue;
            if (great && p->culture.polity == culture::Polity::Bands) continue;
            if (!builder || g.population > builder->population) builder = &g;
        }
        if (!builder) continue;
        const bool ferried = services.count(cell) != 0;
        const double was = world.crossing_days(cell, ferried ? CrossingKind::Ferry : CrossingKind::Raft);
        Bridge b;
        b.cell = cell;
        b.group = builder->id;
        b.people = builder->people;
        b.years = x.now;
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Trade;
        e.title = sentence(who(x, builder->people)) + " bridge the river near " + town(*builder);
        e.text = "Near " + town_in(*builder) + " " + who(x, builder->people) + " raise a " + (great ? "great " : "") +
                 "bridge of timber over a river about " + thousands(std::round(crossings::river_width_m(d.flow_km3[cell]))) +
                 " metres wide.";
        e.cause = "Goods worth " + thousands(std::round(-neg_goods)) + " a year had to cross by " + (ferried ? "ferry" : "raft") +
                  ", taking " + counted(std::round(was * 10.0) / 10.0, "day") + " each time, and " + who(x, builder->people) +
                  " had the labour and the timber to build.";
        if (-neg_goods < (ferried ? crossings::kBridgeTrafficFerry : crossings::kBridgeTrafficRaft))
            e.cause += " A bridgewright helped the builders make the crossing viable at this level of traffic.";
        e.effect = "The crossing takes hours now, so traders come this way rather than another.";
        e.next = "Roads and goods will gather here while the river keeps its course.";
        e.has_place = true;
        e.place = world.grid().center(cell);
        e.people = builder->people;
        b.record = s.add(e).id;
        news::Event ev;
        ev.kind = kInterruptCulture;
        ev.text = e.title;
        ev.has_place = true;
        ev.place = e.place;
        ev.group_id = builder->id;
        ev.people_id = builder->people;
        ev.people = builder->population;
        ev.place_name = town(*builder);
        ev.first = s.bridges.empty() ? news::FirstScope::People : news::FirstScope::None;
        notify_event(x, std::move(ev));
        s.bridges.push_back(b);
        ++built;
    }
}

void yearly_trade(Ctx &x) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    // Phase 3: lightweight per-region supply summary for merged regions so off-screen villages
    // still receive realistic material, ore, boat and trade signals without per-village routing.
    std::vector<std::array<uint8_t, kKinds>> reg_has;
    std::vector<int32_t> reg_villages;
    std::vector<int32_t> reg_landmass;
    if (s.aggregates.any) {
        const size_t nr = static_cast<size_t>(world.regions().cell_count());
        reg_has.assign(nr, {});
        reg_villages.assign(nr, 0);
        reg_landmass.assign(nr, -1);
        for (const Group &g : s.groups) {
            if (g.population <= 0.0 || g.survival.mobile()) continue;
            const int32_t r = world.region_of(g.cell);
            if (r < 0 || static_cast<size_t>(r) >= nr) continue;
            const size_t ru = static_cast<size_t>(r);
            ++reg_villages[ru];
            if (reg_landmass[ru] < 0) reg_landmass[ru] = world.landmass(g.cell);
            for (const int k : {kSalt, kTimber, kFiber, kWool})
                if (makes_well(world, g.cell, k, &g)) reg_has[ru][static_cast<size_t>(k)] = 1;
            const auto out = world.outcrop(g.cell);
            if (is_mineral(out.good)) reg_has[ru][static_cast<size_t>(out.good)] = 1;
        }
    }
    // The year's accounts close; what they met of their needs sets next year's stores and boats.
    for (Group &g : s.groups) {
        if (g.merged) {
            // Phase 3: approximate local off-season crafts + regional trade for merged villages
            // using the same kHomeHands budget and makes_well specialties as watched regions.
            econ_follow(g);
            const double n = std::max(g.population, 1.0);
            const LandYield &y = world.land(g.cell);
            const int32_t r = world.region_of(g.cell);
            const HexGrid &regions = world.regions();
            auto avail = [&](int k) -> int {
                // 2: specialty/outcrop in this region, 1: in an adjacent same-landmass region, 0: neither.
                if (r < 0 || static_cast<size_t>(r) >= reg_has.size()) return 0;
                const size_t ru = static_cast<size_t>(r);
                if (reg_has[ru][static_cast<size_t>(k)]) return 2;
                const int32_t lm = world.landmass(g.cell);
                for (int e = regions.neighbor_begin(r); e < regions.neighbor_end(r); ++e) {
                    const size_t nb = static_cast<size_t>(regions.neighbor(e));
                    if (reg_has[nb][static_cast<size_t>(k)] && (lm < 0 || reg_landmass[nb] == lm)) return 1;
                }
                return 0;
            };
            // Local off-season hands budget (matches econ_crafts' kHomeHands share across the 4 craft goods).
            const int goods[4] = {kSalt, kTimber, kFiber, kWool};
            double needs[4] = {kNeedSalt, local_need(g, y, kTimber), local_need(g, y, kFiber), local_need(g, y, kWool)};
            double rates[4] = {};
            double want_hands = 0.0;
            for (int j = 0; j < 4; ++j) {
                rates[j] = make_rate(world, g.cell, goods[j], &g);
                if (goods[j] == kTimber)
                    rates[j] *= (1.0 + 0.10 * mineral_share(g, kCopper) + 0.18 * mineral_share(g, kIron)) * timber_tools(g);
                if (needs[j] > 0.0 && rates[j] > 0.0) want_hands += needs[j] / rates[j];
            }
            const double local_scale =
                want_hands > 0.0 ? std::min(1.0, (kHomeHands + culture::kMakerGoods * craft_people(g)) / want_hands) : 1.0;
            auto met_of = [&](int j, double reg_share, double adj_share) {
                if (needs[j] <= 0.0) return 1.0;
                double m = rates[j] > 0.0 ? local_scale : 0.0;
                const int a = avail(goods[j]);
                if (a == 2) m = std::max(m, reg_share);
                else if (a == 1) m = std::max(m, adj_share);
                return std::clamp(m, 0.0, 1.0);
            };
            g.econ.salt_met = met_of(0, 0.65, 0.40);
            g.econ.timber_met = met_of(1, 0.70, 0.45);
            g.econ.fiber_met = met_of(2, 0.70, 0.45);
            g.econ.wool_met = met_of(3, 0.65, 0.40);
            const auto out = world.outcrop(g.cell);
            for (int ci = 0; ci < kCraftCount; ++ci) {
                const int k = kCraftGoods[ci];
                if (!is_mineral(k)) continue;
                const double yf = out.good == k ? ore_yield_factor(s, g, out) : 0.0;
                const double share = yf > 0.0 ? yf : (avail(k) == 2 ? 0.45 : (avail(k) == 1 ? 0.25 : 0.0));
                if (share > 0.0) {
                    const double used = n * local_need(g, y, k, &s) * share;
                    g.econ.year.write().used[static_cast<size_t>(k)] = used;
                    if (out.good == k && out.reserve > 0.0)
                        draw_ore(x, g, out.root >= 0 ? out.root : g.cell, k, used, out.reserve);
                }
            }
            if (!g.survival.mobile() && r >= 0 && static_cast<size_t>(r) < reg_villages.size()) {
                bool linked = reg_villages[static_cast<size_t>(r)] >= 2;
                if (!linked) {
                    const int32_t lm = world.landmass(g.cell);
                    for (int e = regions.neighbor_begin(r); e < regions.neighbor_end(r); ++e) {
                        const size_t nb = static_cast<size_t>(regions.neighbor(e));
                        if (reg_villages[nb] > 0 && (lm < 0 || reg_landmass[nb] == lm)) {
                            linked = true;
                            break;
                        }
                    }
                }
                if (linked) {
                    g.econ.year.write().out[kGrain] = std::max(g.econ.year->out[kGrain], 0.05 * n);
                    g.econ.year.write().in[kGrain] = std::max(g.econ.year->in[kGrain], 0.05 * n);
                }
            }
            for (const int k : {kIron, kCoal, kTimber, kFiber, kWool}) {
                const double want = industry::input_wanted(g, k);
                const int a = avail(k);
                if (want > 0.0 && a > 0) g.econ.stock[k] += want * (a == 2 ? 0.7 : 0.45);
            }
            for (int season = 0; season < 4; ++season) works_season(x, g);
            g.econ.food_in *= 0.6;
            g.econ.transit *= 0.75;
            g.econ.transit_year = 0.0;
            g.econ.hungry_year = false;
            g.econ.last = std::move(g.econ.year);
            g.econ.year.reset();
            continue;
        }
        econ_follow(g);
        const double n = std::max(g.population, 1.0);
        g.econ.salt_met = std::clamp(g.econ.year->used[kSalt] / (n * kNeedSalt), 0.0, 1.0);
        g.econ.timber_met = std::clamp(g.econ.year->used[kTimber] / (n * local_need(g, world.land(g.cell), kTimber)), 0.0, 1.0);
        g.econ.fiber_met = std::clamp(g.econ.year->used[kFiber] / (n * local_need(g, world.land(g.cell), kFiber)), 0.0, 1.0);
        const double wool = local_need(g, world.land(g.cell), kWool);  // none wanted in a warm land without weavers: met
        g.econ.wool_met = wool > 0.0 ? std::clamp(g.econ.year->used[kWool] / (n * wool), 0.0, 1.0) : 1.0;
        double food_in = 0.0;
        for (const int k : {kGrain, kLivestock, kFish}) food_in += g.econ.year->in[k];
        g.econ.food_in = 0.6 * g.econ.food_in + 0.4 * food_in;
        g.econ.transit = 0.65 * g.econ.transit + 0.35 * g.econ.transit_year;
        g.econ.transit_year = 0.0;
        // Specialization: more hands to their specialty while someone takes it
        // and their food comes; fewer when no one does, or they went hungry.
        g.econ.flow.write().prev_craft = g.econ.craft;
        g.econ.flow.write().prev_buys = g.econ.buys;
        g.econ.specialty = specialty_of(world, g.cell, g.econ.year->asked, &g);
        if (g.econ.specialty < 0) {
            g.econ.craft = std::max(0.0, g.econ.craft - kCraftStep);
        } else {
            const int k = g.econ.specialty;
            const double made = g.econ.year->made[k];
            const bool wanted = made > 0.0 && (g.econ.year->out[k] >= kCraftDemand * made || g.econ.year->asked[k] > 1.2 * g.econ.year->out[k] + 1.0);
            if (g.econ.hungry_year)
                g.econ.craft = std::max(0.0, g.econ.craft - 2.0 * kCraftStep);
            else if (!wanted)
                g.econ.craft = std::max(0.0, g.econ.craft - kCraftStep);
            else if (g.food_year >= 0.85 || food_in > 0.0)
                g.econ.craft = std::min(kMaxCraft, g.econ.craft + kCraftStep);
        }
        g.econ.hungry_year = false;
        g.econ.last = std::move(g.econ.year);
        g.econ.year.reset();
    }
    // Routes' years.
    for (Route &r : s.routes) {
        r.sent_last = r.sent;
        r.arrived_last = r.arrived;
        r.sent = r.arrived = 0.0;
    }
    s.routes.erase(std::remove_if(s.routes.begin(), s.routes.end(),
                                  [&](const Route &r) { return !r.open && x.now - r.closed_years > kRouteForgetYears; }),
                   s.routes.end());
    // The record: a village that turned to its specialty.
    for (Group &g : s.groups) {
        if (g.econ.record >= 0 || g.econ.craft < kSpecialisedNotice || g.econ.specialty < 0) continue;
        const Route *food = main_food_route(s, g.id);
        const int k = g.econ.specialty;
        const double made_per = g.econ.last->made[k] / std::max(1.0, g.population);
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Trade;
        e.title = sentence(town(g)) + " turns to " + good_name(k);
        e.text = "At " + town_in(g) + " a " + pct(g.econ.craft) + " share of the hands that worked the land now make " +
                 good_name(k) + " for trade" + (food ? ", and eat " + std::string(good_name(food->good)) + " from " + place_of_group(s, food->from) : std::string()) + ".";
        e.cause = std::string(k == kWool ? "Their flocks thrive and give good wool" : "Their land is good for " + std::string(good_name(k))) + " (a hand makes " +
                  thousands(std::round(make_rate(world, g.cell, k, &g))) + " people's year of it, against " +
                  thousands(k == kTimber ? kTimberRef : k == kFiber ? kFiberRef : k == kWool ? kWoolRef : kSaltRef) +
                  " on most land), others take what they make, and the food they ask for comes.";
        e.effect = sentence(people_words(g.population)) + " live there; food for " + people_words(g.econ.food_in) +
                   " a year comes by trade. They make " + thousands(std::round(made_per * 10.0) / 10.0) + " of " +
                   good_name(k) + " a person.";
        e.next = "While the trade holds they can be more than their land feeds; if it fails, they must go back to the fields, hungry until the crop comes in.";
        e.has_place = true;
        e.place = world.grid().center(g.cell);
        e.people = g.people;
        g.econ.record = s.add(e).id;
    }
    // Seafaring: boats built for the shore, year after year, become boats for the open sea.
    for (People &p : s.peoples) {
        if (p.sail_since >= 0.0) continue;
        const Group *port = nullptr;
        for (const Group &g : s.groups) {
            const LandYield ly = world.land(g.cell);
            if (g.people == p.id && (ly.coast || ly.large_lake_shore) && g.population >= kMinBoatPeople &&
                g.econ.timber_met >= kBoatMet && g.econ.fiber_met >= kBoatMet && (!port || g.population > port->population))
                port = &g;
        }
        const bool taught = port && std::any_of(s.lives.begin(), s.lives.end(), [&](const GreatPerson &teacher) {
            const auto age = teacher.age(s.season);
            if (teacher.calling != Society::pilot || age < 16 || age >= GreatPerson::lifetime) return false;
            const auto *home = s.group(teacher.group);
            return home && home->people == p.id;
        });
        p.boat_years = port ? p.boat_years + (taught ? 2.0 : 1.0) : std::max(0.0, p.boat_years - 1.0);
        if (!port || p.boat_years < kBoatYears) continue;
        p.sail_since = x.now;
        auto from_where = [&](int k) {
            const Route *best = nullptr;
            for (const Route &r : s.routes)
                if (r.to == port->id && r.good == k && r.arrived_last > 0.0 && (!best || r.arrived_last > best->arrived_last)) best = &r;
            return best && best->arrived_last > 0.3 * port->econ.last->used[k] ? " from " + place_of_group(s, best->from)
                                                                              : std::string(" of their own");
        };
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Trade;
        e.title = sentence(who(x, p.id)) + " sail out of sight of land";
        e.text = "At " + town_in(*port) + " " + who(x, p.id) + " build boats that cross open water, with sails and rope.";
        e.cause = taught ? "A pilot helped them practise with seaworthy boats, using timber" + from_where(kTimber) +
                              " and fiber" + from_where(kFiber) + "." :
                  "For " + thousands(kBoatYears) + " years they have had timber" + from_where(kTimber) + " and fiber" +
                      from_where(kFiber) + " for rope and sails at a coast they fish.";
        e.effect = "The sea is a road for them now: goods go by boat to villages they know across the water, losing little on the way.";
        e.next = "Their boats need timber and fiber to be kept; storms close the sea some years.";
        e.has_place = true;
        e.place = world.grid().center(port->cell);
        e.people = p.id;
        p.sail_record = s.add(e).id;
        int sailing = 0;
        for (const People &op : s.peoples) sailing += op.sail_since >= 0.0;
        news::Event ev;
        ev.kind = kInterruptPeople;
        ev.text = e.title;
        ev.has_place = true;
        ev.place = e.place;
        ev.group_id = port->id;
        ev.people_id = p.id;
        ev.place_name = town(*port);
        ev.first = sailing <= 1 ? news::FirstScope::World : news::FirstScope::People;
        notify_event(x, std::move(ev));
    }
    // Bridges where the traffic warrants them, then the network for the year ahead; open routes are
    // laid on it again as they next carry.
    build_bridges(x);
    build_links(x);
    // Salt between peoples, from the salt that went between their villages last year.
    for (People &p : s.peoples) p.salt_traded = false;
    for (Contact &c : s.contacts) c.salt_ab = c.salt_ba = false;
    for (const Route &r : s.routes) {
        if (r.good != kSalt || r.arrived_last <= 0.0) continue;
        const Group *from = s.group(r.from), *to = s.group(r.to);
        if (!from || !to) continue;
        if (People *p = s.people_of(to->people); p && from->people != to->people) p->salt_traded = true;
        if (from->people == to->people) continue;
        if (Contact *c = contact_of(s, from->people, to->people)) {
            (from->people == c->a ? c->salt_ab : c->salt_ba) = true;
            if (c->salt_record < 0) {
                RecordEntry e;
                e.years = x.now;
                e.kind = RecordKind::Trade;
                e.title = "Salt from " + who(x, from->people) + " reaches " + who(x, to->people);
                e.text = sentence(who(x, from->people)) + " trade salt to " + who(x, to->people) + ", from " + town_in(*from) + " to " + town_in(*to) + ".";
                e.cause = "Salt comes from the coast and from salt lakes in dry country; " + town(*to) + " is far from both.";
                e.effect = "With salt to cure meat and fish, " + who(x, to->people) + "'s stores keep longer.";
                e.next = "As long as the way stays open and peaceful, the salt keeps coming.";
                e.has_place = true;
                e.place = world.grid().center(to->cell);
                e.people = to->people;
                c->salt_record = s.add(e).id;
                c->last_trade_years = x.now;
                award(x, kEarnedTrade, "The first trade between peoples: what one land has, another lacks.", &e.place);
            }
        }
    }
    // A sea route's first cargo to a village (told once in a generation for
    // that village), and a crossing closed by storms on a village that leaned on it.
    auto told_lately = [&](const std::string &prefix, const std::string &place, double years) {
        for (auto it = s.record.rbegin(); it != s.record.rend(); ++it) {
            if (x.now - it->years > years) break;
            if (it->kind == RecordKind::Trade && it->title.rfind(prefix, 0) == 0 && it->title.size() >= place.size() &&
                it->title.compare(it->title.size() - place.size(), place.size(), place) == 0)
                return it->id;
        }
        return -1;
    };
    for (Route &r : s.routes) {
        const Group *to = s.group(r.to);
        if (!to || !r.by_sea() || r.record != -1 || r.arrived_last < 1.0) continue;
        if (told_lately("Boats carry", town(*to), 30.0) >= 0) {
            r.record = -2;  // told already, with another cargo or another year's
            continue;
        }
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Trade;
        e.title = "Boats carry " + std::string(good_name(r.good)) + " to " + town(*to);
        e.text = "Boats carry " + std::string(good_name(r.good)) + " from " + place_of_group(s, r.from) + " to " + town_in(*to) +
                 " across the water: " + counted(std::max(1.0, std::round(r.land + r.river + r.sea)), "day") + ", " + pct(r.delivered) +
                 " of it arriving.";
        // The way round by land, if there is one.
        const SocietyWorld::LandWay round = world.land_way(s.group(r.from) ? s.group(r.from)->cell : -1, to->cell);
        e.cause = round.days > 0.0 ? "By land the way is " + counted(std::round(round.days), "day") + ", and " +
                                         pct(std::max(0.0, 1.0 - round.days * carry_of(r.good).land)) + " of a load of it would arrive."
                                   : std::string("There is no way round by land within reach.");
        e.effect = "What one shore has, the other can count on.";
        e.next = "Storms close the sea some years; the boats need timber and fiber.";
        e.has_place = true;
        e.place = world.grid().center(to->cell);
        e.people = to->people;
        r.record = s.add(e).id;
    }
    for (Route &r : s.routes) {
        const Group *to = s.group(r.to);
        if (!to || !r.by_sea()) continue;
        const int k = r.good;
        if (!r.open && r.storm_record < 0 && r.closed_why == "storms close the sea" && x.now - r.closed_years < 1.0) {
            // The village leaned on it: food it ate by trade, or a good that came to it in good part by this route.
            const double leaned = is_food(k) ? to->econ.food_in : r.arrived_last;
            if (is_food(k) ? leaned < 0.05 * to->population : leaned < kBuyShare * std::max(1.0, to->econ.last->used[k])) continue;
            const int32_t same = told_lately("Storms close the sea to", town(*to), 3.0);
            if (same >= 0) {
                r.storm_record = same;
                continue;
            }
            RecordEntry e;
            e.years = x.now;
            e.kind = RecordKind::Trade;
            e.title = "Storms close the sea to " + town(*to);
            e.text = "No boats cross to " + town_in(*to) + ": the " + std::string(good_name(k)) + " from " + place_of_group(s, r.from) +
                     " doesn't come.";
            e.cause = is_food(k) ? "Stormy years on the crossing; it brought food for " + people_words(leaned) + " a year."
                                 : "Stormy years on the crossing; it brought " + thousands(std::round(leaned)) + " people's year of " +
                                       good_name(k) + " in its last year.";
            e.effect = is_food(k) ? "They must find food elsewhere, or go back to their own fields."
                                  : "They must make it themselves again, or go short.";
            e.next = "The storms pass in a year or two; until then they live on what they have.";
            e.has_place = true;
            e.place = world.grid().center(to->cell);
            e.people = to->people;
            r.storm_record = s.add(e).id;
        } else if (r.storm_record >= 0 && r.closed_years >= 0.0 && x.now - r.closed_years >= 1.0 && x.now - r.closed_years < 2.0) {
            // A year on: what the village did without it.
            RecordEntry *e = s.entry(r.storm_record);
            if (!e || e->updated_years > e->years) continue;
            std::string what;
            if (is_food(k)) {
                const double ate = to->econ.last->used[kGrain] + to->econ.last->used[kFish] + to->econ.last->used[kLivestock] +
                                   to->econ.last->used[kWild];
                if (to->hungry_seasons > 0 || ate < 0.9 * to->population) what = "They went hungry. ";
                const Route *other = main_food_route(s, to->id);
                if (other && other != &r && other->arrived_last > 0.0)
                    what += "Food came instead from " + place_of_group(s, other->from) + (other->by_sea() ? " by sea." : " over land.");
                else
                    what += "No other way brought food.";
                what += " A " + pct(to->econ.craft) + " share of their hands works for trade now.";
            } else {
                const double met = is_mineral(k) || k == kGlasswood ? mineral_share(*to, k) : k == kTimber ? to->econ.timber_met : k == kFiber ? to->econ.fiber_met :
                                 k == kWool ? to->econ.wool_met : to->econ.salt_met;
                what = "They made " + thousands(std::round(to->econ.last->made[k])) + " people's year of " + good_name(k) +
                       " themselves, and had " + pct(met) + " of what they need.";
                const Route *alt = nullptr;
                for (const Route &o : s.routes)
                    if (o.to == to->id && o.good == k && o.open && &o != &r && o.arrived_last > 0.0) alt = &o;
                if (alt) what += " Some came instead from " + place_of_group(s, alt->from) + (alt->by_sea() ? " by sea." : " over land.");
            }
            e->effect = what;
            e->updated_years = x.now;
        }
    }
}

}  // namespace detail

CrossingServices crossing_services(const Society &s, SocietyWorld &world) { return detail::services_of(s, world); }

std::vector<RouteCrossing> route_crossings(const Society &s, SocietyWorld &world) {
    const Drainage &d = world.drainage();
    const HexGrid &grid = world.grid();
    const CrossingServices services = detail::services_of(s, world);
    struct CrossScratch {
        std::vector<int32_t> slot;
        std::vector<RouteCrossing> entries;
    };
    static const ThreadScratch<CrossScratch> cross_scratch;
    CrossScratch &cs = cross_scratch.get();
    if (static_cast<int>(cs.slot.size()) < d.cells) cs.slot.assign(static_cast<size_t>(d.cells), -1);
    cs.entries.clear();
    auto get_entry = [&](int cell, bool &fresh) -> RouteCrossing & {
        int32_t &idx = cs.slot[static_cast<size_t>(cell)];
        if (idx < 0) {
            idx = static_cast<int32_t>(cs.entries.size());
            cs.entries.emplace_back();
            fresh = true;
        } else {
            fresh = false;
        }
        return cs.entries[static_cast<size_t>(idx)];
    };
    auto far_of = [&](int cell) {
        for (int e = grid.neighbor_begin(cell); e < grid.neighbor_end(cell); ++e)
            if (d.land[grid.neighbor(e)] && river_bank(d, grid, cell, grid.neighbor(e)) == 2) return grid.neighbor(e);
        return -1;
    };
    for (const Route &r : s.routes) {
        if (!r.open) continue;
        for (size_t i = 0; i + 1 < r.path.size() && i < r.modes.size(); ++i) {
            if (r.modes[i] != TravelMode::Land) continue;
            const int cell = river_crossing_cell(d, grid, r.path[i], r.path[i + 1]);
            if (cell < 0) continue;
            bool fresh = false;
            RouteCrossing &c = get_entry(cell, fresh);
            if (fresh) {
                c.cell = cell;
                c.far = cell == r.path[i] ? r.path[i + 1] : r.path[i];
                c.kind = world.crossing_kind(cell, &services);
                c.days = world.crossing_days(cell, c.kind);
                c.flow_km3 = d.flow_km3[cell];
            }
            c.busy = c.busy || (r.carried_bits & 1u) != 0;
            c.traffic += r.sent + r.sent_last;
        }
    }
    for (const Bridge &b : s.bridges) {
        if (b.cell < 0 || b.cell >= d.cells || !d.river(b.cell) || d.lake[b.cell]) continue;
        bool fresh = false;
        RouteCrossing &c = get_entry(b.cell, fresh);
        if (fresh) {
            c.cell = b.cell;
            c.far = far_of(b.cell);
            c.days = crossings::kBridgeDays;
            c.flow_km3 = d.flow_km3[b.cell];
        }
        c.kind = CrossingKind::Bridge;
        c.group = b.group;
    }
    std::vector<RouteCrossing> out;
    out.reserve(cs.entries.size());
    for (const RouteCrossing &c : cs.entries) {
        cs.slot[static_cast<size_t>(c.cell)] = -1;
        if (c.far >= 0) out.push_back(c);
    }
    std::sort(out.begin(), out.end(), [](const RouteCrossing &a, const RouteCrossing &b) { return a.cell < b.cell; });
    return out;
}

void refresh_trade_geography(Society &s, SocietyWorld &world, const Species &species, double now) {
    detail::Ctx x{s, world, const_cast<Species &>(species), {}, now};
    detail::build_links(x);
    detail::RiverWater water(x, std::max<int64_t>(0, s.season - 1), s.season_start_years - s.season_years,
                             s.season_start_years);
    detail::append_river_links(x, water);
    for (Route &r : s.routes) {
        if (!r.open || detail::path_passable(x, r, water)) continue;
        r.open = false;
        r.closed_years = now;
        r.closed_why = "the shape of the land cut the way";
    }
    detail::reconcile_recurring_voices(x, recurring_voice_roles(s));
}

void close_the_sea(Society &s, double until_years) { s.storm_until = until_years; }

}  // namespace societas
