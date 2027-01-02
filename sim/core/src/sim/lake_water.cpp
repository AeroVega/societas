#include "societas/sim/lake_water.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include "societas/sim/coast.h"
#include "societas/sim/land_tools.h"

namespace societas {

namespace {

constexpr double kClearM = 2.0;  // the bed lies this far under the level, and a dry bank this far over it

}  // namespace

double drawn_lake_level(const HexGrid &grid, const std::vector<float> &elevation, const Drainage &drainage,
                        const WaterBody &body) {
    std::vector<int32_t> banks;
    for (const int32_t c : body.cells)
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int k = grid.neighbor(e);
            if (!drainage.lake[k] && drainage.land[k]) banks.push_back(k);
        }
    std::sort(banks.begin(), banks.end());
    banks.erase(std::unique(banks.begin(), banks.end()), banks.end());

    // The mismatch (metres of bank under the level plus metres of bed over it)
    // is convex and turns only at these heights. Sweep them from the top: each
    // bank below a level pulls it down, and each bed above it pulls it up.
    struct Turn {
        double level;
        int slope;
    };
    std::vector<Turn> turns;
    turns.reserve(banks.size() + body.cells.size());
    for (const int32_t k : banks) turns.push_back({elevation[k] - kClearM, 1});
    for (const int32_t c : body.cells) turns.push_back({elevation[c] + kClearM, 1});
    std::sort(turns.begin(), turns.end(), [](const Turn &a, const Turn &b) { return a.level > b.level; });
    // Above every turn, all banks count (slope = banks). Each turn passed takes one off.
    int slope = static_cast<int>(banks.size());
    double level = body.surface_m;
    for (const Turn &t : turns) {
        if (slope <= 0) break;
        if (t.level < level) level = t.level;
        slope -= t.slope;
    }
    return std::min(level, body.surface_m);
}

LakeWater build_lake_water(const HexGrid &grid, const std::vector<float> &elevation, const Drainage &drainage,
                           double radius_km, const std::vector<int32_t> &beds) {
    LakeWater out;
    if (!drainage.built()) return out;
    const int n = std::min(grid.cell_count(), drainage.cells);
    out.kind.assign(static_cast<size_t>(grid.cell_count()), LakeWater::kDry);
    out.level_m.assign(out.kind.size(), 0.0f);
    out.pan_km2.assign(out.kind.size(), 0.0f);
    out.salt.assign(out.kind.size(), 0.0f);
    out.radius_km = radius_km;
    out.cell_km = 1.0746 * std::sqrt(4.0 * kPi / grid.cell_count()) * radius_km;
    out.key = drainage.fingerprint() | 1u;

    for (const WaterBody &body : drainage.water_bodies) {
        const float level = static_cast<float>(drawn_lake_level(grid, elevation, drainage, body));
        for (const int32_t c : body.cells) {
            out.kind[c] = LakeWater::kWater;
            out.level_m[c] = level;
        }
    }
    // Salt pans: the dry hollows that hold salt (the rule the land tools and the
    // hardships use), each with the area of its connected cells.
    for (int c = 0; c < n; ++c)
        if (drainage.land[c] && !drainage.lake[c] &&
            holds_salt(drainage.filled_m[c] - elevation[c], drainage.rain_mm[c], drainage.pet_mm[c]))
            out.kind[c] = LakeWater::kPan;
    for (const int32_t c : beds)
        if (c >= 0 && c < n && drainage.land[c] && !drainage.lake[c]) out.kind[c] = LakeWater::kPan;
    std::vector<uint8_t> seen(out.kind.size(), 0);
    std::vector<int> members;
    for (int c = 0; c < n; ++c) {
        if (out.kind[c] != LakeWater::kPan || seen[c]) continue;
        members.assign(1, c);
        seen[c] = 1;
        double km2 = 0.0, lowest = 1e30, brim = -1e30;
        for (size_t i = 0; i < members.size(); ++i) {
            const int at = members[i];
            km2 += grid.area(at) * radius_km * radius_km;
            lowest = std::min(lowest, static_cast<double>(elevation[at]));
            brim = std::max(brim, static_cast<double>(drainage.filled_m[at]));
            for (int e = grid.neighbor_begin(at); e < grid.neighbor_end(at); ++e) {
                const int k = grid.neighbor(e);
                if (out.kind[k] != LakeWater::kPan || seen[k]) continue;
                seen[k] = 1;
                members.push_back(k);
            }
        }
        for (const int m : members) {
            out.pan_km2[m] = static_cast<float>(km2);
            const double up = (elevation[m] - lowest - 4.0) / std::max(8.0, 0.22 * (brim - lowest));
            out.salt[m] = static_cast<float>(1.0 - 0.58 * smooth01(up));
        }
    }
    if (!beds.empty()) out.bed.assign(out.kind.size(), 0);
    for (const int32_t c : beds)
        if (c >= 0 && c < n && out.kind[c] == LakeWater::kPan) {
            out.salt[c] = 1.0f;
            out.bed[c] = 1;
        }
    return out;
}

LakeShore lake_shore(const LakeWater &water, const GradientNoise &noise, const Vec3 &dir, const CellBlend &at) {
    LakeShore out;
    if (water.empty()) return out;
    double share = 0.0, level = 0.0, pan = 0.0, bed = 0.0;
    for (int i = 0; i < at.n; ++i) {
        const int c = at.cells[i];
        const uint8_t kind = water.kind[c];
        if (kind == LakeWater::kWater) {
            share += at.weights[i];
            level += at.weights[i] * water.level_m[c];
        } else if (kind == LakeWater::kPan) {
            pan += at.weights[i] * water.salt[c];
            if (!water.bed.empty() && water.bed[c]) bed += at.weights[i];
        }
    }
    if (share <= 0.0 && pan <= 0.0) return out;

    // The line half way between a wet cell and a dry one, bent into bays and
    // headlands. The bend is nothing at the cells' own middles, so a wet cell
    // stays wet there and a dry one dry.
    const Vec3 p = dir * (water.radius_km / 45.0);
    const double bays = noise.fbm(shore_noise_at(dir, water.radius_km, water.cell_km) * 2.3 + Vec3{4.4, 0.8, 6.6}, 5);
    auto bend = [&](double x) { return x - 0.5 + 4.0 * x * (1.0 - x) * std::clamp(1.05 * bays, -0.24, 0.24); };
    if (pan > 0.0) out.pan = 0.5 + bend(pan);
    if (share <= 0.0) return out;
    out.level_m = level / share;
    const double own = water.kind[at.own] == LakeWater::kWater ? 1.0 : 0.0;
    double km = (own_side(bend(share) + 0.5, at, own) - 0.5) * water.cell_km;
    if (std::abs(km) < 5.0) {  // spits and inlets, down to tens of metres
        const double near = 1.0 - std::abs(km) / 5.0;
        km += near * (1.20 * noise.fbm(p * 17.0, 4) + 0.10 * noise.fbm(p * 260.0, 4));
    }
    if (share > lakes::kIslandShare) {
        const double isle = noise.fbm(shore_noise_at(dir, water.radius_km, water.cell_km) * 1.55 + Vec3{8.1, 2.9, 5.2}, 5);
        const double open = smooth01((share - lakes::kIslandShare) / 0.15);
        km = std::min(km, 9.0 - open * 60.0 * (isle - 0.16));
    }
    out.shore_km = km;
    // A salt pan beside the lake thins out toward its shore.
    if (km > -12.0) out.pan = std::min(out.pan, std::max(0.0, 0.29 - 0.07 * (km + 1.5)));
    // (a mirror basin's bed is level right down to the water)
    if (bed > 0.0) out.pan = std::max(out.pan, std::min(1.0, 0.5 + bend(std::min(1.0, bed / std::max(1.0 - share, 1e-3)))));
    out.island = smooth01((share - 0.45) / 0.2);
    return out;
}

bool in_lake(const LakeWater *water, const HexGrid &grid, const Vec3 &dir) {
    return water && !water->empty() && lake_cell(water, grid.cell_at(dir));
}

double lake_rim_m(double level_m, double off_km, double ground) {
    if (ground >= level_m) return ground;
    return std::max(ground, level_m + 0.1 - 9.0 * std::max(0.0, off_km - 1.5) - (level_m + 0.1 - ground) * smooth01((off_km - 7.0) / 6.0));
}

double lake_ground(const LakeShore &s, double ground, double smooth, double bank_km) {
    if (s.pan > 0.0) ground += (smooth - ground) * 0.94 * smooth01((s.pan - 0.25) / 0.45);
    if (s.shore_km <= lakes::kNoShoreKm) return ground;
    if (s.shore_km > 0.0) {
        // A shelf, then the basin's own depth further out.
        const double shelf = 0.3 + 2.6 * s.shore_km;
        const double basin = std::max(0.0, s.level_m - ground - shelf);
        return s.level_m - shelf - basin * smooth01(s.shore_km / 9.0);
    }
    const double off = -s.shore_km;
    // Low ground beside a lake that stands above it goes down to its own height by degrees, never as a pit. A river
    // that runs by lower than the lake keeps its valley, and the more of one the lower it runs.
    const double rim = lake_rim_m(s.level_m, off, ground);
    const double bank = smooth01(bank_km / (0.06 + 0.018 * (rim - ground) * smooth01((off - 1.5) / 3.0)));
    const double beach = s.level_m + 0.1 + 0.05 * off +
                         bank * (lakes::kDryShoreM - 0.1 + 1.35 * std::min(off, 4.0));
    if (bank < 1.0 && off < 4.5)
        ground += std::max(0.0, s.level_m + 0.1 + 0.05 * off - ground) * (1.0 - bank) * (1.0 - smooth01((off - 1.5) / 3.0));
    ground += (rim - ground) * bank;
    // Land that lies lower than the lake falls away only behind the shore flat, never at the water.
    // An island stands on the lake's bed: its hills rise from the water's height, not from the bed's.
    if (s.island > 0.0) ground += s.island * (std::max(ground, beach + 0.30 * std::max(0.0, ground - smooth)) - ground);
    const double from = ground < beach && bank >= 1.0 ? 4.0 : 0.15;
    return beach + (ground - beach) * smooth01((off - from) / lakes::kBankKm);
}

}  // namespace societas
