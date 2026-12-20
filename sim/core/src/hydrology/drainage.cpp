#include "societas/hydrology/drainage.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <queue>
#include <unordered_map>

#include "societas/util/parallel.h"

namespace societas {

void erode_land(const HexGrid &grid, const Drainage &d, const std::vector<float> &temperature,
                std::vector<float> &height, double sea_m, double max_height_m) {
    // Incision is limited by local relief. Snow-fed valleys also abrade
    // under moving ice. Read a single surface, then route in drainage order.
    std::vector<double> cut(d.cells), load(d.cells);
    parallel_for(d.cells, 16, [&](int begin, int end) {
        for (int i = begin; i < end; ++i) {
            const int j = d.receiver[i];
            if (!d.land[i] || d.lake[i] || j < 0) continue;
            const double drop = height[i] - std::max(sea_m, static_cast<double>(d.filled_m[j]));
            if (drop <= 0.0) continue;
            const double water = std::sqrt(d.flow_km3[i] / drainage::kRiverKm3);
            const double ice = temperature[i] < 0 ? std::min(1.0, d.rain_mm[i] / 600.0) : 0.0;
            cut[i] = std::min(0.38 * drop, (35.0 * water + 100.0 * ice) * std::sqrt(drop / 100.0));
        }
    });
    // Grid areas are steradians. Radius squared cancels when converting
    // sediment volume back to height. Flat reaches and mouths trap more.
    for (int i : d.order) {
        const int j = d.receiver[i];
        if (j < 0) continue;
        const double volume = load[i] + cut[i] * grid.area(i);
        const double keep = d.lake[i] ? 1.0 : 0.8 / (1.0 + cut[i] / 20.0);
        const double deposit = std::min(load[i] * keep, std::max(0.0, max_height_m - height[i]) * grid.area(i));
        height[i] += static_cast<float>(deposit / grid.area(i) - cut[i]);
        load[j] += volume - deposit;
    }
    parallel_for(d.cells, 16, [&](int begin, int end) {
        for (int i = begin; i < end; ++i)
            if (!d.land[i] && load[i] > 0.0)
                height[i] = static_cast<float>(std::min({max_height_m, sea_m + 10.0, height[i] + load[i] / grid.area(i)}));
    });
}

double potential_evaporation_mm(double annual_c) { return std::clamp(300.0 + 50.0 * annual_c, 0.0, 2000.0); }

double runoff_mm(double rain_mm, double pet_mm) {
    if (!(rain_mm > 0.0)) return 0.0;
    if (!(pet_mm > 0.0)) return rain_mm;
    const double phi = pet_mm / rain_mm;
    const double w = drainage::kFuOmega;
    const double r = rain_mm * (std::pow(1.0 + std::pow(phi, w), 1.0 / w) - phi);
    return std::clamp(r, 0.0, rain_mm);
}

double runoff_elasticity(double rain_mm, double pet_mm) {
    const double a = runoff_mm(rain_mm, pet_mm);
    const double b = runoff_mm(rain_mm * 1.02, pet_mm);
    if (!(a > 1e-9) || !(b > 1e-9)) return drainage::kFuOmega;
    return std::clamp(std::log(b / a) / std::log(1.02), 1.0, 4.0);
}

double floodplain_share_for(double flow_km3) {
    if (flow_km3 < drainage::kRiverKm3) return 0.0;
    return std::clamp(drainage::kFloodplainMin + 0.05 * std::log10(flow_km3 / drainage::kRiverKm3), drainage::kFloodplainMin,
                      drainage::kFloodplainMax);
}

double Drainage::floodplain_share(int c) const {
    if (c < 0 || c >= cells) return 0.0;
    return floodplain_share_for(flow_km3[c]);
}

double Drainage::weather_scale(int c) const {
    return 1.0 / std::sqrt(1.0 + basin_km2[c] / 2.0e6);
}

double Drainage::relative_flow(int c, double rain_factor) const {
    const double eps = runoff_elasticity(basin_rain_mm[c], basin_pet_mm[c]);
    return std::max(0.05, 1.0 + eps * (rain_factor - 1.0));
}

uint64_t Drainage::fingerprint() const {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](const void *p, size_t n) {
        const auto *b = static_cast<const uint8_t *>(p);
        for (size_t i = 0; i < n; ++i) h = (h ^ b[i]) * 1099511628211ull;
    };
    mix(receiver.data(), receiver.size() * sizeof(int32_t));
    mix(flow_km3.data(), flow_km3.size() * sizeof(float));
    mix(lake.data(), lake.size());
    mix(salt_pan.data(), salt_pan.size());
    mix(lake_id.data(), lake_id.size() * sizeof(int32_t));
    for (const WaterBody &wb : water_bodies) {
        mix(&wb.kind, sizeof(wb.kind));
        mix(&wb.surface_m, sizeof(wb.surface_m));
        mix(&wb.salinity, sizeof(wb.salinity));
    }
    return h;
}

namespace {

struct Item {
    double level;
    int32_t cell;
    bool operator>(const Item &o) const { return level > o.level || (level == o.level && cell > o.cell); }
};

bool is_neighbour(const HexGrid &g, int c, int k) {
    for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e)
        if (g.neighbor(e) == k) return true;
    return false;
}

}  // namespace

Drainage build_drainage(const HexGrid &g, const std::vector<float> &elev, double sea, const std::vector<float> &temp_c,
                        const std::vector<float> &rain, double radius_km, const std::vector<Diversion> &diversions) {
    Drainage d;
    const int n = g.cell_count();
    if (static_cast<int>(elev.size()) != n || static_cast<int>(temp_c.size()) != n ||
        static_cast<int>(rain.size()) != n)
        return d;
    d.cells = n;
    d.receiver.assign(n, -1);
    d.filled_m.assign(n, 0.0f);
    d.rain_mm.assign(n, 0.0f);
    d.pet_mm.assign(n, 0.0f);
    d.runoff_mm.assign(n, 0.0f);
    d.flow_km3.assign(n, 0.0f);
    d.lake.assign(n, 0);
    d.salt_pan.assign(n, 0);
    d.land.assign(n, 0);
    d.lake_id.assign(n, -1);
    d.lake_surface_m.assign(n, 0.0f);
    for (int c = 0; c < n; ++c) d.land[c] = elev[c] > sea ? 1 : 0;
    auto land = [&](int c) { return d.land[c] != 0; };

    // Priority flood from the coasts inward: each land cell is reached first
    // from its lowest neighbour, which becomes its receiver; a hollow is
    // filled to the level it spills at, with a small slope so it drains.
    std::vector<uint8_t> done(n, 0);
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    for (int c = 0; c < n; ++c) {
        if (land(c)) continue;
        done[c] = 1;
        d.filled_m[c] = static_cast<float>(sea);
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e)
            if (land(g.neighbor(e))) {
                open.push({sea, c});
                break;
            }
    }
    while (!open.empty()) {
        const Item it = open.top();
        open.pop();
        for (int e = g.neighbor_begin(it.cell); e < g.neighbor_end(it.cell); ++e) {
            const int k = g.neighbor(e);
            if (done[k]) continue;
            done[k] = 1;
            const double level = std::max<double>(elev[k], it.level + drainage::kFillStepM);
            d.filled_m[k] = static_cast<float>(level);
            d.receiver[k] = it.cell;
            open.push({level, k});
        }
    }
    // Land never reached (no sea at all) keeps its own height and drains nowhere.
    for (int c = 0; c < n; ++c)
        if (!done[c]) d.filled_m[c] = elev[c];

    // Changed courses: each to a neighbour, and never in a circle. A new
    // channel is a chain of diversions whose cells would each drain back
    // into the river on their own, so the circle check is made with the
    // whole set in place: apply them all, then undo, newest first, any
    // that close a loop, until none does.
    std::vector<int32_t> natural(d.receiver);
    std::vector<Diversion> applied;
    for (const Diversion &v : diversions) {
        if (v.cell < 0 || v.cell >= n || v.to < 0 || v.to >= n || !land(v.cell) || !is_neighbour(g, v.cell, v.to))
            continue;
        d.receiver[v.cell] = v.to;
        applied.push_back(v);
    }
    auto in_circle = [&](int start) {
        int at = d.receiver[start];
        for (int steps = 0; at >= 0 && steps < n; ++steps) {
            if (at == start) return true;
            at = land(at) ? d.receiver[at] : -1;
        }
        return false;
    };
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = applied.size(); i-- > 0;) {
            if (!in_circle(applied[i].cell)) continue;
            // Undo this one (a later diversion of the same cell takes its place, if any).
            const int32_t cell = applied[i].cell;
            applied.erase(applied.begin() + static_cast<long>(i));
            d.receiver[cell] = natural[cell];
            for (const Diversion &w : applied)
                if (w.cell == cell) d.receiver[cell] = w.to;
            changed = true;
            break;
        }
    }
    d.diversions = applied;

    // Donors (compressed rows) and an order with every cell before its receiver.
    std::vector<int32_t> count(n + 1, 0);
    for (int c = 0; c < n; ++c)
        if (land(c) && d.receiver[c] >= 0) ++count[d.receiver[c] + 1];
    for (int c = 0; c < n; ++c) count[c + 1] += count[c];
    d.donor_offsets = count;
    d.donors.assign(count[n], -1);
    {
        std::vector<int32_t> fill(count.begin(), count.end() - 1);
        for (int c = 0; c < n; ++c)
            if (land(c) && d.receiver[c] >= 0) d.donors[fill[d.receiver[c]]++] = c;
    }
    std::vector<int32_t> waiting(n, 0);
    std::deque<int32_t> ready;
    for (int c = 0; c < n; ++c) {
        if (!land(c)) continue;
        waiting[c] = d.donor_offsets[c + 1] - d.donor_offsets[c];
        if (waiting[c] == 0) ready.push_back(c);
    }
    d.order.reserve(n);
    while (!ready.empty()) {
        const int c = ready.front();
        ready.pop_front();
        d.order.push_back(c);
        const int r = d.receiver[c];
        if (r >= 0 && land(r) && --waiting[r] == 0) ready.push_back(r);
    }

    // Runoff pass 1: gather per-cell rain, PET, runoff, and catchment sums.
    const double r2 = radius_km * radius_km;
    std::vector<double> cell_area_km2(n, 0.0);
    std::vector<double> inflow(n, 0.0);
    // Catchment sums, carried downstream with the water.
    struct Basin {
        double km2 = 0.0, rain = 0.0, pet = 0.0, x = 0.0, y = 0.0, z = 0.0, w = 0.0;
    };
    std::vector<Basin> basin(n);
    d.basin_km2.assign(n, 0.0f);
    d.basin_rain_mm.assign(n, 0.0f);
    d.basin_pet_mm.assign(n, 0.0f);
    d.basin_x.assign(n, 0.0f);
    d.basin_y.assign(n, 0.0f);
    d.basin_z.assign(n, 0.0f);
    for (const int c : d.order) {
        const double area_km2 = g.area(c) * r2;
        cell_area_km2[c] = area_km2;
        const double p = std::max(0.0f, rain[c]);
        const double pet = potential_evaporation_mm(temp_c[c]);
        const double ro = runoff_mm(p, pet);
        d.rain_mm[c] = static_cast<float>(p);
        d.pet_mm[c] = static_cast<float>(pet);
        d.runoff_mm[c] = static_cast<float>(ro);
        const double out = inflow[c] + ro * area_km2 * 1e-6;
        d.flow_km3[c] = static_cast<float>(out);
        Basin &b = basin[c];
        const double weight = ro * area_km2 + 1e-9;
        const Vec3 &at = g.center(c);
        b.km2 += area_km2;
        b.rain += p * area_km2;
        b.pet += pet * area_km2;
        b.x += at.x * weight;
        b.y += at.y * weight;
        b.z += at.z * weight;
        b.w += weight;
        d.basin_km2[c] = static_cast<float>(b.km2);
        d.basin_rain_mm[c] = static_cast<float>(b.rain / b.km2);
        d.basin_pet_mm[c] = static_cast<float>(b.pet / b.km2);
        d.basin_x[c] = static_cast<float>(b.x / b.w);
        d.basin_y[c] = static_cast<float>(b.y / b.w);
        d.basin_z[c] = static_cast<float>(b.z / b.w);
        const int r = d.receiver[c];
        if (r >= 0 && land(r)) {
            inflow[r] += out;
            Basin &to = basin[r];
            to.km2 += b.km2;
            to.rain += b.rain;
            to.pet += b.pet;
            to.x += b.x;
            to.y += b.y;
            to.z += b.z;
            to.w += b.w;
        }
    }

    // Connected depression basins and climate-normal equilibrium levels.
    // Every land cell below its priority-flood water surface belongs to a
    // depression; adjacent depression cells are grouped with union-find.
    std::vector<uint8_t> in_dep(n, 0);
    std::vector<int32_t> parent(n, -1);
    for (int c = 0; c < n; ++c) {
        if (land(c) && static_cast<double>(d.filled_m[c]) - static_cast<double>(elev[c]) > 0.05) {
            in_dep[c] = 1;
            parent[c] = c;
        }
    }
    auto uf_find = [&](int x) {
        int r = x;
        while (parent[r] != r) r = parent[r];
        while (parent[x] != r) {
            const int next = parent[x];
            parent[x] = r;
            x = next;
        }
        return r;
    };
    auto uf_join = [&](int a, int b) {
        a = uf_find(a);
        b = uf_find(b);
        if (a == b) return;
        if (a < b) parent[b] = a;
        else parent[a] = b;
    };
    for (int c = 0; c < n; ++c) {
        if (!in_dep[c]) continue;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const int k = g.neighbor(e);
            if (in_dep[k]) uf_join(c, k);
        }
    }
    std::unordered_map<int32_t, std::vector<int32_t>> groups;
    for (int c = 0; c < n; ++c) {
        if (in_dep[c]) groups[uf_find(c)].push_back(c);
    }

    // Sort root IDs for deterministic water body ordering.
    std::vector<int32_t> roots;
    roots.reserve(groups.size());
    for (const auto &[root, _] : groups) roots.push_back(root);
    std::sort(roots.begin(), roots.end());

    // Remember per-basin outflow adjustments so a single topological pass can
    // propagate exact closed/open water balances downstream.
    std::vector<uint8_t> closed_cell(n, 0);
    std::vector<double> cell_loss_km3(n, 0.0);
    std::vector<uint8_t> basin_mark(n, 0);

    for (const int32_t root : roots) {
        const std::vector<int32_t> &cells = groups[root];
        for (const int32_t c : cells) basin_mark[c] = 1;

        double floor_m = elev[cells[0]];
        double rim_m = -1e30;
        double ext_inflow = 0.0;
        double total_rain_w = 0.0, total_pet_w = 0.0, total_area = 0.0;
        int32_t floor_cell = cells[0];
        int32_t outlet_cell = -1;
        double outlet_filled = 1e30;

        for (const int32_t c : cells) {
            const double h = elev[c];
            if (h < floor_m) {
                floor_m = h;
                floor_cell = c;
            }
            const double a = cell_area_km2[c];
            total_area += a;
            total_rain_w += d.rain_mm[c] * a;
            total_pet_w += d.pet_mm[c] * a;

            const int r = d.receiver[c];
            const bool spills_out = (r < 0 || !land(r) || !basin_mark[r]);
            if (spills_out && static_cast<double>(d.filled_m[c]) < outlet_filled) {
                outlet_filled = static_cast<double>(d.filled_m[c]);
                outlet_cell = c;
            }
            if (static_cast<double>(d.filled_m[c]) > rim_m) rim_m = static_cast<double>(d.filled_m[c]);

            for (int k = d.donor_offsets[c]; k < d.donor_offsets[c + 1]; ++k) {
                const int donor = d.donors[k];
                if (!basin_mark[donor]) ext_inflow += d.flow_km3[donor];
            }
        }
        if (outlet_cell >= 0 && outlet_filled < 1e29) {
            // Use the depression's spill rim level so the whole basin shares one flat surface.
            rim_m = std::max(floor_m, outlet_filled);
        } else {
            rim_m = std::max(floor_m, rim_m);
        }

        // Balance at trial water level L:
        // external inflow + runoff from dry cells (elev >= L)
        // + (runoff - net open-water evaporation) from submerged cells (elev < L).
        // Keeping runoff on submerged cells matches the drainage mass-balance
        // contract in wet climates (loss == 0 -> exact runoff conservation).
        auto balance_at = [&](double level) {
            double bal = ext_inflow;
            for (const int32_t c : cells) {
                const double a = cell_area_km2[c];
                bal += d.runoff_mm[c] * a * 1e-6;
                if (static_cast<double>(elev[c]) < level) {
                    const double net_loss = std::max(0.0, static_cast<double>(d.pet_mm[c]) - static_cast<double>(d.rain_mm[c]));
                    bal -= net_loss * a * 1e-6;
                }
            }
            return bal;
        };

        const double rim_bal = balance_at(rim_m);
        bool closed = rim_bal < 0.0;
        double surface_m = rim_m;
        if (closed) {
            double lo = floor_m, hi = rim_m;
            for (int iter = 0; iter < 36; ++iter) {
                const double mid = 0.5 * (lo + hi);
                if (balance_at(mid) > 0.0) lo = mid;
                else hi = mid;
            }
            surface_m = 0.5 * (lo + hi);
        }

        double sub_area = 0.0, sub_vol = 0.0, sub_evap = 0.0, land_inflow = ext_inflow;
        double sub_rain_w = 0.0, sub_pet_w = 0.0;
        std::vector<int32_t> sub_cells;
        for (const int32_t c : cells) {
            const double a = cell_area_km2[c];
            if (static_cast<double>(elev[c]) < surface_m) {
                const double depth = surface_m - static_cast<double>(elev[c]);
                sub_cells.push_back(c);
                sub_area += a;
                sub_vol += depth * a * 1e-3;
                sub_rain_w += d.rain_mm[c] * a;
                sub_pet_w += d.pet_mm[c] * a;
                sub_evap += std::max(0.0, static_cast<double>(d.pet_mm[c]) - static_cast<double>(d.rain_mm[c])) * a * 1e-6;
                land_inflow += d.runoff_mm[c] * a * 1e-6;
            } else {
                land_inflow += d.runoff_mm[c] * a * 1e-6;
            }
        }

        const double max_depth = std::max(0.0, surface_m - floor_m);
        const double mean_rain = total_area > 0.0 ? total_rain_w / total_area : 0.0;
        const double mean_pet = total_area > 0.0 ? total_pet_w / total_area : 0.0;

        if (!sub_cells.empty() && max_depth >= drainage::kLakeDepthM && land_inflow > 0.05 && sub_area > 0.0) {
            WaterBody wb;
            wb.id = static_cast<int32_t>(d.water_bodies.size());
            wb.closed = closed;
            wb.surface_m = surface_m;
            wb.floor_m = floor_m;
            wb.rim_m = rim_m;
            wb.area_km2 = sub_area;
            wb.volume_km3 = sub_vol;
            wb.max_depth_m = max_depth;
            wb.mean_depth_m = (sub_vol * 1000.0) / sub_area;
            wb.inflow_km3 = land_inflow;
            wb.evap_km3 = sub_evap;
            wb.outflow_km3 = closed ? 0.0 : std::max(0.0, rim_bal);
            wb.outlet_cell = closed ? floor_cell : (outlet_cell >= 0 ? outlet_cell : floor_cell);
            if (closed) {
                const double s_rain = sub_rain_w / sub_area;
                const double s_pet = std::max(sub_pet_w / sub_area, 1.0);
                wb.salinity = std::clamp(0.45 + 0.55 * (1.0 - std::min(1.0, s_rain / s_pet)), 0.35, 1.0);
            } else {
                wb.salinity = 0.0;
            }
            const bool large = wb.area_km2 >= drainage::kLargeLakeKm2;
            const bool salty = wb.salinity >= drainage::kSalinityThreshold;
            if (large && salty) wb.kind = WaterBodyKind::InlandSea;
            else if (large) wb.kind = WaterBodyKind::GreatLake;
            else if (salty) wb.kind = WaterBodyKind::SaltLake;
            else wb.kind = WaterBodyKind::Lake;

            // Only cells at least kLakeDepthM below the equilibrium surface hold
            // standing water (matching drainage::kLakeDepthM), so shallow 0.1-1.9m
            // priority-flood flats along rivers stay settleable land.
            std::vector<int32_t> lake_cells;
            lake_cells.reserve(sub_cells.size());
            double lake_area = 0.0;
            for (const int32_t c : sub_cells) {
                if (surface_m - static_cast<double>(elev[c]) < drainage::kLakeDepthM) continue;
                lake_cells.push_back(c);
                lake_area += cell_area_km2[c];
            }
            if (!lake_cells.empty()) {
                wb.area_km2 = lake_area;
                wb.mean_depth_m = lake_area > 0.0 ? (sub_vol * 1000.0) / lake_area : wb.max_depth_m;
                const bool lake_large = wb.area_km2 >= drainage::kLargeLakeKm2;
                if (lake_large && salty) wb.kind = WaterBodyKind::InlandSea;
                else if (lake_large) wb.kind = WaterBodyKind::GreatLake;
                else if (salty) wb.kind = WaterBodyKind::SaltLake;
                else wb.kind = WaterBodyKind::Lake;
                wb.cells = std::move(lake_cells);

                for (const int32_t c : wb.cells) {
                    d.lake[c] = 1;
                    d.lake_id[c] = wb.id;
                    d.lake_surface_m[c] = static_cast<float>(surface_m);
                    d.filled_m[c] = static_cast<float>(surface_m);
                    cell_loss_km3[c] = std::max(0.0, static_cast<double>(d.pet_mm[c]) - static_cast<double>(d.rain_mm[c])) * cell_area_km2[c] * 1e-6;
                    if (closed) closed_cell[c] = 1;
                }
                d.water_bodies.push_back(std::move(wb));
            }
        } else if (closed && (rim_m - floor_m) >= drainage::kLakeDepthM && mean_pet > mean_rain * 1.2) {
            // Closed arid basin too shallow or dry to hold standing water: salt pan / playa.
            WaterBody wb;
            wb.id = static_cast<int32_t>(d.water_bodies.size());
            wb.kind = WaterBodyKind::SaltPan;
            wb.closed = true;
            wb.surface_m = floor_m;
            wb.floor_m = floor_m;
            wb.rim_m = rim_m;
            wb.salinity = 1.0;
            wb.inflow_km3 = land_inflow;
            wb.evap_km3 = land_inflow;
            wb.outflow_km3 = 0.0;
            wb.outlet_cell = floor_cell;
            for (const int32_t c : cells) {
                if (static_cast<double>(elev[c]) <= floor_m + drainage::kLakeDepthM) {
                    wb.cells.push_back(c);
                    wb.area_km2 += cell_area_km2[c];
                    d.salt_pan[c] = 1;
                    d.lake_id[c] = wb.id;
                    d.lake_surface_m[c] = static_cast<float>(elev[c]);
                    closed_cell[c] = 1;
                }
            }
            if (!wb.cells.empty()) d.water_bodies.push_back(std::move(wb));
        }

        for (const int32_t c : cells) basin_mark[c] = 0;
    }

    // Runoff pass 2: re-propagate exact flow_km3 downstream with lake evaporation
    // and closed endorheic sinks applied.
    std::fill(inflow.begin(), inflow.end(), 0.0);
    for (const int c : d.order) {
        double out = inflow[c] + d.runoff_mm[c] * cell_area_km2[c] * 1e-6;
        if (d.lake[c]) {
            out = closed_cell[c] ? 0.0 : std::max(0.0, out - cell_loss_km3[c]);
        } else if (d.salt_pan[c]) {
            out = 0.0;
        }
        d.flow_km3[c] = static_cast<float>(out);
        const int r = d.receiver[c];
        if (r >= 0 && land(r)) inflow[r] += out;
    }
    return d;
}

std::vector<int32_t> catchment(const Drainage &d, int cell, size_t limit) {
    std::vector<int32_t> out;
    if (cell < 0 || cell >= d.cells) return out;
    out.push_back(cell);
    for (size_t i = 0; i < out.size() && out.size() < limit; ++i) {
        const int c = out[i];
        for (int k = d.donor_offsets[c]; k < d.donor_offsets[c + 1]; ++k) out.push_back(d.donors[k]);
    }
    return out;
}

RiverReach river_reach(const Drainage &d, const std::vector<float> &elevation, int cell, double length_km,
                       double flow_ratio) {
    RiverReach reach;
    const int to = d.receiver[cell];
    if (to < 0 || length_km <= 0.0) return reach;
    const double flow = d.flow_km3[cell] * flow_ratio;
    const bool lake = d.lake[cell] && d.lake[to];
    if (lake && std::abs(d.filled_m[cell] - d.filled_m[to]) <= 1.0) {
        reach.depth_m = std::min(d.filled_m[cell] - elevation[cell], d.filled_m[to] - elevation[to]);
        reach.passage = RiverPassage::Lake;
        return reach;
    }
    if (!d.river(cell) || flow < 0.15) return reach;
    // Use actual ground at a dry bank or diversion and the surface at a
    // lake. The priority flood's fictitious slope through an empty hollow
    // must never turn dry ground or a ridge into a navigable channel.
    const double start = d.lake[cell] ? d.filled_m[cell] : elevation[cell];
    const double end = !d.land[to] || d.lake[to] ? d.filled_m[to] : elevation[to];
    const double drop = start - end;
    reach.slope_m_per_km = drop / length_km;
    const double slope = std::abs(reach.slope_m_per_km);
    // Discharge-based depth estimate, reduced on steeper ground. Draft
    // plus clearance for a loaded shallow-draft boat is 0.8 m.
    reach.depth_m = 0.95 * std::pow(flow / 8.0, 0.35) / std::pow(1.0 + slope, 0.35);
    if (drop < -0.5 || slope > 2.0) reach.passage = RiverPassage::Rapids;
    else if (reach.depth_m < 0.8) reach.passage = RiverPassage::Shallow;
    else reach.passage = d.land[to] ? RiverPassage::Open : RiverPassage::Mouth;
    return reach;
}

double FlowChange::at(int cell) const {
    const auto it = std::lower_bound(cells.begin(), cells.end(), cell);
    return it != cells.end() && *it == cell ? km3[it - cells.begin()] : 0.0;
}

FlowChange route_extra(const Drainage &d, const std::vector<std::pair<int32_t, double>> &extra) {
    std::map<int32_t, double> acc;
    for (const auto &[source, km3] : extra) {
        if (source < 0 || source >= d.cells || km3 == 0.0 || !d.land[source]) continue;
        int at = source;
        for (int steps = 0; at >= 0 && d.land[at] && steps < d.cells; ++steps) {
            acc[at] += km3;
            at = d.receiver[at];  // the sea ends it
        }
    }
    FlowChange f;
    f.cells.reserve(acc.size());
    f.km3.reserve(acc.size());
    for (const auto &[c, v] : acc) {
        f.cells.push_back(c);
        f.km3.push_back(static_cast<float>(v));
    }
    return f;
}

}  // namespace societas
