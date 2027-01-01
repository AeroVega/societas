#include "society_internal.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace societas {
using namespace economy;

namespace {

const char *mineral_use(int k) {
    switch (k) {
        case kCopper: return "shape copper into cutting tools";
        case kIron: return "forge iron edges for tools";
        case kGuano: return "spread guano over the fields";
        case kLead: return "weight fishing nets with lead";
        case kSilver: return "work silver into ornaments";
        case kGold: return "hammer gold into jewellery";
        case kCoal: return "burn coal in place of firewood";
        case kSulfur: return "fumigate grain stores with sulfur";
        case kTin: return "alloy tin with copper into hard bronze";
        case kObsidian: return "knap black volcanic glass into keen blades";
        case kLodestone: return "magnetize needles that find the pole at sea";
        default: return "work the stone";
    }
}

const char *mineral_mark(int k) {
    switch (k) {
        case kCopper: return "a green stain";
        case kIron: return "a rust-red band";
        case kGuano: return "a white streak on the cliff";
        case kLead: return "a blue-grey vein";
        case kSilver: return "a bright vein";
        case kGold: return "ochre flecks in the gravel";
        case kCoal: return "a dark seam";
        case kSulfur: return "a yellow crust";
        case kTin: return "heavy dark grains in the gravel";
        case kObsidian: return "black glass along the slope";
        case kLodestone: return "heavy black rock that pulls on iron";
        default: return "a stain in the rock";
    }
}

// Smooth C2 3D value noise on the sphere (0..1) — no 155 km cube discontinuities.
double smooth_noise3(uint64_t seed, const Vec3 &p, double scale) {
    const double x = p.x * scale + 100.0;
    const double y = p.y * scale + 100.0;
    const double z = p.z * scale + 100.0;
    const int64_t ix = static_cast<int64_t>(std::floor(x));
    const int64_t iy = static_cast<int64_t>(std::floor(y));
    const int64_t iz = static_cast<int64_t>(std::floor(z));
    const double fx = x - static_cast<double>(ix);
    const double fy = y - static_cast<double>(iy);
    const double fz = z - static_cast<double>(iz);
    auto fade = [](double t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); };
    const double ux = fade(fx), uy = fade(fy), uz = fade(fz);
    auto corner = [&](int64_t dx, int64_t dy, int64_t dz) {
        return detail::unit(detail::key_of(seed, static_cast<uint64_t>(ix + dx),
                                           static_cast<uint64_t>(iy + dy),
                                           static_cast<uint64_t>(iz + dz)));
    };
    const double c000 = corner(0, 0, 0), c100 = corner(1, 0, 0);
    const double c010 = corner(0, 1, 0), c110 = corner(1, 1, 0);
    const double c001 = corner(0, 0, 1), c101 = corner(1, 0, 1);
    const double c011 = corner(0, 1, 1), c111 = corner(1, 1, 1);
    const double x00 = c000 + (c100 - c000) * ux;
    const double x10 = c010 + (c110 - c010) * ux;
    const double x01 = c001 + (c101 - c001) * ux;
    const double x11 = c011 + (c111 - c011) * ux;
    const double y0 = x00 + (x10 - x00) * uy;
    const double y1 = x01 + (x11 - x01) * uy;
    return y0 + (y1 - y0) * uz;
}

}  // namespace

void Society::save_finds(ByteWriter &w) const {
    w.put<uint32_t>(static_cast<uint32_t>(finds.size()));
    for (const Find &f : finds) {
        w.put(f.people);
        w.put(f.cell);
        w.put(f.good);
    }
}

bool Society::load_finds(ByteReader &r, int cells) {
    uint32_t n = 0;
    if (!r.get(n) || n > r.remaining() / 12 || n > 1000000) return false;
    finds.resize(n);
    for (Find &f : finds)
        if (!r.get(f.people) || !people_of(f.people) || !r.get(f.cell) || f.cell < 0 || f.cell >= cells ||
            !r.get(f.good) || !is_mineral(f.good)) return false;
    return true;
}

void Society::save_phase4(ByteWriter &w) const {
    w.put<uint8_t>(ore_rule);
    w.put<uint32_t>(static_cast<uint32_t>(ore_drawn.size()));
    for (const OreDrawn &d : ore_drawn) {
        w.put(d.cell);
        w.put(d.good);
        w.put(d.drawn);
        w.put(d.stage);
    }
    w.put<uint32_t>(static_cast<uint32_t>(groups.size()));
    auto has_extra_goods = [](const GroupEconomy &e) {
        for (int k = kOldKinds; k < kKinds; ++k) {
            if (e.stock[k] != 0.0 || e.grown[k] != 0.0 ||
                e.year.made[k] != 0.0 || e.year.used[k] != 0.0 || e.year.spoiled[k] != 0.0 ||
                e.year.in[k] != 0.0 || e.year.out[k] != 0.0 || e.year.other[k] != 0.0 || e.year.asked[k] != 0.0 ||
                e.last.made[k] != 0.0 || e.last.used[k] != 0.0 || e.last.spoiled[k] != 0.0 ||
                e.last.in[k] != 0.0 || e.last.out[k] != 0.0 || e.last.other[k] != 0.0 || e.last.asked[k] != 0.0 ||
                e.flow.season_start_stock[k] != 0.0 || e.flow.season_made[k] != 0.0 || e.flow.season_used[k] != 0.0 ||
                e.flow.season_sea_in[k] != 0.0 || e.flow.season_land_in[k] != 0.0 ||
                e.flow.season_sea_out[k] != 0.0 || e.flow.season_land_out[k] != 0.0 ||
                e.flow.port_sea_in[k] != 0.0 || e.flow.port_sea_out[k] != 0.0 ||
                e.flow.reserve_draw[k] != 0.0 || e.flow.imported_stock[k] != 0.0 ||
                e.flow.season_river_in[k] != 0.0 || e.flow.season_river_out[k] != 0.0)
                return true;
        }
        return false;
    };
    for (const Group &g : groups) {
        const bool ht = g.econ.transit != 0.0 || g.econ.transit_year != 0.0;
        const bool hg = has_extra_goods(g.econ);
        w.put<uint8_t>((ht ? 1u : 0u) | (hg ? 2u : 0u));
        if (ht) {
            w.put(g.econ.transit);
            w.put(g.econ.transit_year);
        }
        if (hg) {
            for (int k = kOldKinds; k < kKinds; ++k) {
                w.put(g.econ.stock[k]);
                w.put(g.econ.grown[k]);
                for (const auto *a : {&g.econ.year.made, &g.econ.year.used, &g.econ.year.spoiled, &g.econ.year.in,
                                      &g.econ.year.out, &g.econ.year.other, &g.econ.year.asked,
                                      &g.econ.last.made, &g.econ.last.used, &g.econ.last.spoiled, &g.econ.last.in,
                                      &g.econ.last.out, &g.econ.last.other, &g.econ.last.asked,
                                      &g.econ.flow.season_start_stock, &g.econ.flow.season_made, &g.econ.flow.season_used,
                                      &g.econ.flow.season_sea_in, &g.econ.flow.season_land_in,
                                      &g.econ.flow.season_sea_out, &g.econ.flow.season_land_out,
                                      &g.econ.flow.port_sea_in, &g.econ.flow.port_sea_out,
                                      &g.econ.flow.reserve_draw, &g.econ.flow.imported_stock,
                                      &g.econ.flow.season_river_in, &g.econ.flow.season_river_out})
                    w.put((*a)[k]);
            }
        }
    }
}

bool Society::load_phase4(ByteReader &r, int cells, uint32_t version) {
    const int kinds = version >= 70 ? kKinds : version >= 67 ? kGlasswood + 1 : kLodestone + 1;  // (67: glasswood; 70: wares)
    uint8_t rule = 0;
    if (!r.get(rule) || rule > 2) return false;
    ore_rule = rule;
    uint32_t dn = 0;
    if (!r.get(dn) || dn > 1000000) return false;
    ore_drawn.resize(dn);
    for (OreDrawn &d : ore_drawn) {
        if (!r.get(d.cell) || d.cell < 0 || d.cell >= cells || !r.get(d.good) || !is_mineral(d.good) ||
            !r.get(d.drawn) || !std::isfinite(d.drawn) || d.drawn < 0.0f || !r.get(d.stage) || d.stage > 2)
            return false;
    }
    uint32_t gn = 0;
    if (!r.get(gn) || gn != groups.size()) return false;
    for (Group &g : groups) {
        uint8_t mask = 0;
        if (!r.get(mask) || mask > 3) return false;
        if (mask & 1u) {
            if (!r.get(g.econ.transit) || !std::isfinite(g.econ.transit) || g.econ.transit < 0.0 ||
                !r.get(g.econ.transit_year) || !std::isfinite(g.econ.transit_year) || g.econ.transit_year < 0.0)
                return false;
        }
        if (mask & 2u) {
            for (int k = kOldKinds; k < kinds; ++k) {
                if (!r.get(g.econ.stock[k]) || !std::isfinite(g.econ.stock[k]) ||
                    !r.get(g.econ.grown[k]) || !std::isfinite(g.econ.grown[k]))
                    return false;
                for (auto *a : {&g.econ.year.made, &g.econ.year.used, &g.econ.year.spoiled, &g.econ.year.in,
                                &g.econ.year.out, &g.econ.year.other, &g.econ.year.asked,
                                &g.econ.last.made, &g.econ.last.used, &g.econ.last.spoiled, &g.econ.last.in,
                                &g.econ.last.out, &g.econ.last.other, &g.econ.last.asked,
                                &g.econ.flow.season_start_stock, &g.econ.flow.season_made, &g.econ.flow.season_used,
                                &g.econ.flow.season_sea_in, &g.econ.flow.season_land_in,
                                &g.econ.flow.season_sea_out, &g.econ.flow.season_land_out,
                                &g.econ.flow.port_sea_in, &g.econ.flow.port_sea_out,
                                &g.econ.flow.reserve_draw, &g.econ.flow.imported_stock,
                                &g.econ.flow.season_river_in, &g.econ.flow.season_river_out})
                    if (!r.get((*a)[k]) || !std::isfinite((*a)[k])) return false;
                g.econ.flow.imported_stock[k] = std::min(g.econ.flow.imported_stock[k], std::max(0.0, g.econ.stock[k]));
            }
        }
    }
    return true;
}

void SocietyWorld::set_ore_rule(int rule) {
    const int clamped = std::clamp(rule, 0, 2);
    if (ore_rule_ == clamped) return;
    ore_rule_ = clamped;
    ore_cache_.clear();
}

void SocietyWorld::set_overburden(const Society &s) {
    const auto changes = land_changes(s);
    std::map<int, double> next(changes.begin(), changes.end());
    if (next == overburden_) return;
    overburden_ = std::move(next);
    ore_cache_.clear();
}

// Phase 4: geological ore provinces and discrete irregular deposits derived from real relief,
// tectonics (volcanic arcs, fault belts), sedimentary basins and drainage — no 155 km cubes.
std::shared_ptr<const SocietyWorld::OreMap> SocietyWorld::ore_map() {
    {
        std::lock_guard<std::mutex> lk(ore_cache_.p->mu);
        if (ore_cache_.p->map) return ore_cache_.p->map;
    }
    auto built = std::make_shared<OreMap>();
    const int n = grid_ ? grid_->cell_count() : 0;
    built->cells.assign(static_cast<size_t>(n), OreCell{});
    if (n <= 0 || ore_rule_ == 0) {
        std::lock_guard<std::mutex> lk(ore_cache_.p->mu);
        if (!ore_cache_.p->map) {
            ore_cache_.p->map = built;
            ore_cache_.p->fast.store(ore_cache_.p->map.get(), std::memory_order_release);
        }
        return ore_cache_.p->map;
    }

    auto change = [&](int i) {
        auto it = overburden_.find(i);
        return it == overburden_.end() ? 0.0 : it->second;
    };
    auto height = [&](int i) { return elevation_[static_cast<size_t>(i)] - sea_ - change(i); };

    struct Geo {
        float h = 0.0f;
        float slope = 0.0f;
        float high = 0.0f;
        float low = 0.0f;
        float vent = 0.0f;
        float quake = 0.0f;
        uint8_t flags = 0;  // 1=land, 2=coast, 4=river, 8=upland, 16=mountain, 32=layers, 64=wet_low
    };
    std::vector<Geo> geo(static_cast<size_t>(n));
    std::vector<int32_t> land_cells;
    land_cells.reserve(static_cast<size_t>(n) / 3);
    const bool has_vent = ground_ && ground_->volcanic.size() == static_cast<size_t>(n);
    const bool has_quake = ground_ && ground_->quake.size() == static_cast<size_t>(n);

    for (int c = 0; c < n; ++c) {
        if (!drainage_.land[static_cast<size_t>(c)]) continue;
        Geo &g = geo[static_cast<size_t>(c)];
        const double h = height(c);
        double relief = 0.0, high = h, low = h;
        bool coast = false;
        for (int e = grid_->neighbor_begin(c); e < grid_->neighbor_end(c); ++e) {
            const int nb = grid_->neighbor(e);
            if (!drainage_.land[static_cast<size_t>(nb)]) coast = true;
            const double z = height(nb);
            high = std::max(high, z);
            low = std::min(low, z);
            relief = std::max(relief, std::abs(z - h));
        }
        const double slope = relief / std::max(1.0, cell_km_);
        const double vent = has_vent ? static_cast<double>(ground_->volcanic[static_cast<size_t>(c)]) : 0.0;
        const double quake = has_quake ? static_cast<double>(ground_->quake[static_cast<size_t>(c)]) : 0.0;
        const bool river = drainage_.river(c);
        const double rain = static_cast<size_t>(c) < rain_.size() ? static_cast<double>(rain_[static_cast<size_t>(c)]) : 600.0;
        const bool upland = h > 850.0 || slope > 9.0;
        const bool mountain = h > 1300.0 || slope > 14.0;
        const bool basin = h <= low + 12.0 && high > h + 25.0;
        const bool layers = (h < 950.0 && high > h + 90.0 && slope < 22.0) || (basin && rain < 500.0);
        const bool wet_low = h > 5.0 && h < 360.0 && slope < 5.0 && (river || rain > 950.0);
        g.h = static_cast<float>(h);
        g.slope = static_cast<float>(slope);
        g.high = static_cast<float>(high);
        g.low = static_cast<float>(low);
        g.vent = static_cast<float>(vent);
        g.quake = static_cast<float>(quake);
        g.flags = static_cast<uint8_t>(1u | (coast ? 2u : 0u) | (river ? 4u : 0u) | (upland ? 8u : 0u) |
                                       (mountain ? 16u : 0u) | (layers ? 32u : 0u) | (wet_low ? 64u : 0u));
        land_cells.push_back(c);
    }

    const double world_scale = std::clamp(radius_km_ / 6371.0, 0.35, 1.8);
    const double land_share = n > 0 ? static_cast<double>(land_cells.size()) / static_cast<double>(n) : 0.3;
    const double area_scale = std::clamp(world_scale * world_scale * (land_share / 0.30), 0.3, 2.5);
    const uint64_t oseed = seed_ ^ 0x4F524550ull;

    // 1. Bog iron (nearly everywhere in wet lowlands/marshes): shallow, low-grade, finite local reserve
    // so every fertile region has a path to iron without matching deep mountain iron belts.
    for (const int32_t c : land_cells) {
        const Geo &g = geo[static_cast<size_t>(c)];
        if (!(g.flags & 64u)) continue;
        const Vec3 &p = grid_->center(c);
        const double patch = smooth_noise3(oseed ^ 0xB061u, p, radius_km_ / 180.0);
        const double local = detail::unit(detail::key_of(oseed ^ 0xB062u, static_cast<uint64_t>(c), kIron, 3));
        const double score = 0.65 * patch + 0.35 * local;
        if (score >= 0.72) {
            OreCell &oc = built->cells[static_cast<size_t>(c)];
            oc.good = score >= 0.78 ? static_cast<int8_t>(kIron) : -1;
            oc.sign_kind = static_cast<int8_t>(kIron);
            oc.flags = 1u;  // bog iron
            oc.grade = static_cast<float>(score);
            oc.depth_m = static_cast<float>(-6.0 + 18.0 * detail::unit(detail::key_of(oseed, static_cast<uint64_t>(c), kIron, 5)));
            oc.reserve = 700.0f;
            oc.root = c;
        }
    }

    // 2. Discrete geological deposits: order-free geology-weighted placement with minimum planetary spacing,
    // stamped with smooth organic footprints (no cube faces) and graded core + outer staining halo.
    struct Spec {
        int good;
        int min_count, max_count;
        bool can_be_zero;
        double rad_min_km, rad_max_km;
        double spacing_km;
        double res_min, res_max;
        double base_depth_lo, base_depth_hi;
        bool scale_count;
    };
    // Order: common basins -> mountain belts -> coastal/volcanic -> copper -> silver -> truly rare (1-3 per planet).
    const Spec specs[] = {
        {kCoal,      10, 18, false, 120.0, 210.0,  580.0, 16000.0, 36000.0, -10.0, 62.0, true},
        {kIron,      14, 22, false, 125.0, 220.0,  500.0, 14000.0, 34000.0, -18.0, 56.0, true},
        {kLead,       9, 15, false,  90.0, 155.0,  620.0,  7000.0, 15000.0, -16.0, 50.0, true},
        {kGuano,      7, 13, false,  75.0, 135.0,  680.0,  5000.0, 12000.0, -28.0,  8.0, true},
        {kSulfur,     5, 10, false,  60.0, 105.0,  650.0,  4500.0, 10000.0, -30.0, 12.0, true},
        {kCopper,    13, 21, false, 110.0, 195.0,  520.0,  9000.0, 22000.0, -24.0, 48.0, true},
        {kSilver,     5,  9, false,  70.0, 120.0,  880.0,  3500.0,  8500.0, -12.0, 52.0, true},
        // Truly scarce tier: 1-3 sources on a whole planet (and occasionally none for tin/obsidian/lodestone).
        {kTin,        1,  3, true,   65.0, 115.0, 2100.0,  4500.0, 10000.0, -18.0, 38.0, false},
        {kGold,       1,  3, false,  70.0, 120.0, 2100.0,  3200.0,  7500.0, -22.0, 26.0, false},
        {kObsidian,   1,  3, true,   60.0, 105.0, 2100.0,  4000.0,  9000.0, -28.0, 14.0, false},
        {kLodestone,  1,  3, true,   60.0, 105.0, 2100.0,  3500.0,  8000.0, -16.0, 42.0, false},
    };

    auto fit_of = [&](int good, int32_t c) -> double {
        const Geo &g = geo[static_cast<size_t>(c)];
        const double rain = static_cast<size_t>(c) < rain_.size() ? static_cast<double>(rain_[static_cast<size_t>(c)]) : 600.0;
        switch (good) {
            case kCoal:
                return (g.flags & 32u) ? (0.4 + 0.6 * std::clamp(1.0 - g.slope / 22.0, 0.0, 1.0)) : 0.0;
            case kIron:
                if (g.flags & 16u) return 0.9 + 0.3 * g.quake;
                if (g.flags & 8u) return 0.55 + 0.25 * g.quake;
                return 0.0;
            case kCopper:
                if (g.vent > 0.08f) return 1.1 + 1.4 * g.vent;
                if (g.flags & 8u) return 0.5 + 0.7 * g.quake + 0.3 * std::clamp(g.slope / 20.0, 0.0, 1.0);
                return 0.0;
            case kLead:
                return (g.flags & 8u) && g.slope > 5.0f ? (0.4 + 0.6 * g.quake + 0.4 * std::clamp(g.slope / 20.0, 0.0, 1.0)) : 0.0;
            case kSilver:
                return ((g.flags & 16u) || g.vent > 0.15f) && g.slope > 6.0f
                           ? (0.4 + 0.8 * g.vent + 0.6 * g.quake + 0.3 * std::clamp(g.slope / 25.0, 0.0, 1.0))
                           : 0.0;
            case kSulfur:
                return g.vent >= 0.32f ? (0.5 + 2.0 * g.vent) : 0.0;
            case kGuano:
                return (g.flags & 2u) && g.slope > 3.0f && rain < 1200.0
                           ? (0.4 + 0.6 * std::clamp((1200.0 - rain) / 1000.0, 0.0, 1.0))
                           : 0.0;
            case kTin:
                // Granite mountain roots: high eroded uplands & collision ranges, away from active basalt vents.
                return ((g.flags & 16u) || ((g.flags & 8u) && g.slope > 8.0f)) && g.vent < 0.25f
                           ? (0.5 + 0.5 * std::clamp((g.h - 900.0) / 1400.0, 0.0, 1.0) + 0.4 * g.quake)
                           : 0.0;
            case kGold:
                // Mountain rivers cutting down from high rock (placer gold).
                return (g.flags & 4u) && g.high > g.h + 100.0f && g.slope > 2.0f
                           ? (0.5 + 0.7 * std::clamp((g.high - g.h) / 400.0, 0.0, 1.0) + 0.5 * g.quake)
                           : 0.0;
            case kObsidian:
                // Volcanic glass domes: volcanic centres (or steep high ridges if no tectonic map is attached).
                if (has_vent) return g.vent >= 0.12f ? (0.4 + 2.0 * g.vent) : 0.0;
                return (g.flags & 16u) && g.slope > 14.0f ? 0.5 : 0.0;
            case kLodestone:
                // Magnetite-bearing faulted mountain belts.
                if (has_quake) return (g.flags & 8u) && g.quake >= 0.12f ? (0.4 + 1.5 * g.quake + 0.3 * std::clamp(g.h / 2000.0, 0.0, 1.0)) : 0.0;
                return (g.flags & 16u) && g.slope > 12.0f ? 0.5 : 0.0;
            default:
                return 0.0;
        }
    };

    struct OreCand {
        int32_t cell;
        double fit;
        Vec3 pos;
    };
    auto within_km = [&](int32_t c, const Vec3 &pc, int32_t o, const Vec3 &po, double km, double cos_hi, double cos_lo) {
        const double dp = dot(pc, po);
        if (dp > cos_hi) return true;
        if (dp < cos_lo) return false;
        return distance_km(c, o) < km;
    };

    std::vector<int32_t> all_roots;
    std::vector<Vec3> all_root_pos;
    std::vector<OreCand> cands;
    for (const Spec &sp : specs) {
        const double u_cnt = detail::unit(detail::key_of(oseed ^ 0xC071u, static_cast<uint64_t>(sp.good), 0, 1));
        int want = 0;
        if (sp.can_be_zero && u_cnt < 0.12) {
            want = 0;
        } else {
            const double lo = sp.scale_count ? std::max(1.0, sp.min_count * area_scale) : static_cast<double>(sp.min_count);
            const double hi = sp.scale_count ? std::max(lo, sp.max_count * area_scale) : static_cast<double>(sp.max_count);
            const double t = sp.can_be_zero ? (u_cnt - 0.12) / 0.88 : u_cnt;
            want = static_cast<int>(std::floor(lo + t * (hi - lo + 0.999)));
        }
        if (want <= 0) continue;

        const double min_sep = sp.spacing_km * std::min(1.0, world_scale);
        const double min_ang = min_sep / radius_km_;
        const double min_cos_hi = min_ang < kPi ? std::cos(std::max(0.0, min_ang - 1e-9)) : -2.0;
        const double min_cos_lo = min_ang < kPi ? std::cos(std::min(kPi, min_ang + 1e-9)) : -2.0;
        const bool rare = is_rare(sp.good);
        const double rare_sep = std::max(60.0, cell_km_ * 2.0);
        const double rare_ang = rare_sep / radius_km_;
        const double rare_cos_hi = rare_ang < kPi ? std::cos(std::max(0.0, rare_ang - 1e-9)) : -2.0;
        const double rare_cos_lo = rare_ang < kPi ? std::cos(std::min(kPi, rare_ang + 1e-9)) : -2.0;

        cands.clear();
        for (const int32_t c : land_cells) {
            const double f = fit_of(sp.good, c);
            if (f <= 0.0) continue;
            const Vec3 pc = grid_->center(c);
            if (rare) {
                bool near = false;
                for (size_t ri = 0; ri < all_roots.size(); ++ri)
                    if (within_km(c, pc, all_roots[ri], all_root_pos[ri], rare_sep, rare_cos_hi, rare_cos_lo)) {
                        near = true;
                        break;
                    }
                if (near) continue;
            }
            cands.push_back({c, f, pc});
        }

        for (int b = 0; b < want; ++b) {
            int32_t best = -1;
            double best_key = -std::numeric_limits<double>::infinity();
            const uint64_t bseed = oseed ^ (static_cast<uint64_t>(sp.good) << 12);
            for (const OreCand &cand : cands) {
                const double v = detail::unit(detail::key_of(bseed, static_cast<uint64_t>(b), static_cast<uint64_t>(cand.cell), 7));
                const double key = std::log(std::max(v, 1e-300)) / cand.fit;
                if (key > best_key) {
                    best_key = key;
                    best = cand.cell;
                }
            }
            if (best < 0) break;
            const Vec3 best_pos = grid_->center(best);
            all_roots.push_back(best);
            all_root_pos.push_back(best_pos);
            if (b + 1 < want) {
                cands.erase(std::remove_if(cands.begin(), cands.end(), [&](const OreCand &cand) {
                                return within_km(cand.cell, cand.pos, best, best_pos, min_sep, min_cos_hi, min_cos_lo);
                            }),
                            cands.end());
            }

            const double ur = detail::unit(detail::key_of(oseed ^ 0x4AD1u, static_cast<uint64_t>(sp.good), static_cast<uint64_t>(b), static_cast<uint64_t>(best)));
            const double radius_km = (sp.rad_min_km + (sp.rad_max_km - sp.rad_min_km) * ur) * std::min(1.15, world_scale);
            const double ures = detail::unit(detail::key_of(oseed ^ 0x5E5Bu, static_cast<uint64_t>(sp.good), static_cast<uint64_t>(b), static_cast<uint64_t>(best)));
            const float reserve = static_cast<float>(sp.res_min + (sp.res_max - sp.res_min) * ures);
            const int reach = std::max(2, static_cast<int>(std::ceil(radius_km * 1.35 / std::max(1.0, cell_km_))) + 1);
            const uint64_t shape_seed = oseed ^ (static_cast<uint64_t>(sp.good) * 0x9E3779B9ull) ^ static_cast<uint64_t>(best);

            for (const int32_t c : rings(best, reach)) {
                const Geo &cg = geo[static_cast<size_t>(c)];
                if (!(cg.flags & 1u)) continue;
                // Geology check: require at least minimal setting compatibility except right at the root.
                if (c != best) {
                    if (sp.good == kGuano && !(cg.flags & 2u)) continue;
                    if (sp.good == kGold && !(cg.flags & 4u)) continue;
                    if (sp.good == kSulfur && cg.vent < 0.15f) continue;
                }
                const double d = c == best ? 0.0 : distance_km(best, c);
                const Vec3 &cp = grid_->center(c);
                const double warp = 0.72 + 0.56 * smooth_noise3(shape_seed, cp, radius_km_ / std::max(35.0, radius_km * 0.65));
                const double eff_r = radius_km * warp;
                if (d > eff_r) continue;
                const double core = 1.0 - d / std::max(1.0, eff_r);
                const double local = 0.65 * smooth_noise3(shape_seed ^ 0x1337u, cp, radius_km_ / std::max(25.0, radius_km * 0.35))
                                   + 0.35 * detail::unit(detail::key_of(oseed, static_cast<uint64_t>(c), static_cast<uint64_t>(sp.good), 17));
                const double w = c == best ? 1.0 : (0.62 * core + 0.38 * local);
                if (w < 0.24) continue;
                OreCell &oc = built->cells[static_cast<size_t>(c)];
                // Don't let an outer halo erase a richer core already placed here.
                const bool workable = c == best || w >= 0.42;
                if (oc.good >= 0 && !workable) continue;
                if (oc.good >= 0 && is_rare(oc.good) && !is_rare(sp.good)) continue;
                oc.good = workable ? static_cast<int8_t>(sp.good) : -1;
                oc.sign_kind = static_cast<int8_t>(sp.good);
                oc.flags = 0u;
                oc.grade = static_cast<float>(w);
                const double ud = detail::unit(detail::key_of(oseed, static_cast<uint64_t>(c), static_cast<uint64_t>(sp.good), 19));
                // Root cell and steep slopes lie shallower so surface signs appear reliably on outcrops.
                const double base_d = c == best ? sp.base_depth_lo
                                                : (sp.base_depth_lo + (sp.base_depth_hi - sp.base_depth_lo) * ud);
                oc.depth_m = static_cast<float>(base_d - std::min(28.0, static_cast<double>(cg.slope)));
                oc.reserve = reserve;
                oc.root = best;
            }
        }
    }

    std::lock_guard<std::mutex> lk(ore_cache_.p->mu);
    if (!ore_cache_.p->map) {
        ore_cache_.p->map = std::move(built);
        ore_cache_.p->fast.store(ore_cache_.p->map.get(), std::memory_order_release);
    }
    return ore_cache_.p->map;
}

const SocietyWorld::OreMap *SocietyWorld::ore_map_ptr() {
    if (const OreMap *p = ore_cache_.p->fast.load(std::memory_order_acquire)) return p;
    return ore_map().get();
}

// Bedrock follows the pre-stroke relief. A cut can uncover a bed but cannot
// change its grade. River gravel and the thickness of cover follow today's water.
SocietyWorld::Outcrop SocietyWorld::outcrop(int c, double river_ratio) {
    return read_outcrop(c, river_ratio, nullptr);
}

SocietyWorld::Outcrop SocietyWorld::read_outcrop(int c, double river_ratio, const OreMap *map) {
    if (!drainage_.land[c]) return {};
    // Sandbox and Chronicles: a bed the player laid (close under the surface,
    // its stain showing) or took away. Finding it is still the people's work.
    if (!sources_.empty()) {
        if (const SourceEdit *edit = source(c); edit && edit->mineral != -1) {
            if (edit->mineral < 0) return {};
            return {edit->mineral, edit->mineral, -12.0, 20000.0, c, false};
        }
    }
    const bool has_overburden = !overburden_.empty();
    auto change = [&](int i) {
        if (!has_overburden) return 0.0;
        auto it = overburden_.find(i);
        return it == overburden_.end() ? 0.0 : it->second;
    };
    auto has_salt_cell = [&](int i) {
        return !salt_cells_.empty() && std::binary_search(salt_cells_.begin(), salt_cells_.end(), i);
    };

    if (ore_rule_ >= 1) {
        const size_t index = static_cast<size_t>(c);
        const OreCell oc = (map ? map : ore_map_ptr())->cells[index];
        const auto &y = land(c);
        if (oc.sign_kind < 0 && oc.good < 0) {
            if (y.salt && !y.coast && y.rain_mm < 500) return {kSalt, kSalt, 0.0, 0.0, c, false};
            if (has_salt_cell(c)) return {-1, kSalt, 0.0, 0.0, c, false};
            return {};
        }
        double cut = 0.0;
        if (y.river) {
            const double h = elevation_[c] - sea_ - change(c);
            double relief = 0.0;
            for (int e = grid_->neighbor_begin(c); e < grid_->neighbor_end(c); ++e) {
                const int nb = grid_->neighbor(e);
                const double z = elevation_[nb] - sea_ - change(nb);
                relief = std::max(relief, std::abs(z - h));
            }
            const double slope = relief / cell_km_;
            cut = (slope > 3.0 ? 48.0 : -20.0) * std::clamp(river_ratio, 0.0, 3.0);
        }
        const double cover = change(c) + static_cast<double>(oc.depth_m) - cut;
        int sign = (oc.sign_kind >= 0 && cover <= 0.0) ? static_cast<int>(oc.sign_kind) : -1;
        if (has_salt_cell(c)) sign = kSalt;
        const double deep = ore_rule_ >= 2 ? (oc.flags & 1u ? kDeepBog : kDeepBeds) : 1.0;  // Phase 8: beds sized for districts
        return {static_cast<int>(oc.good), sign, cover, deep * static_cast<double>(oc.reserve), oc.root, (oc.flags & 1u) != 0u};
    }

    auto height = [&](int i) { return elevation_[i] - sea_ - change(i); };
    const double h = height(c);
    double relief = 0, high = h, low = h;
    for (int e = grid_->neighbor_begin(c); e < grid_->neighbor_end(c); ++e) {
        const double z = height(grid_->neighbor(e));
        high = std::max(high, z);
        low = std::min(low, z);
        relief = std::max(relief, std::abs(z - h));
    }
    const auto &y = land(c);
    const double slope = relief / cell_km_;

    // Legacy ore_rule == 0 (pre-v60 saves): keep the original 155 km cube hash so old worlds keep their beds.
    const double vent = ground_ && !ground_->volcanic.empty() ? ground_->volcanic[c] : 0;
    const bool upland = h > 850 || slope > 9;
    const bool basin = h <= low + 12 && high > h + 25;
    const bool layers = (h < 950 && high > h + 90 && slope < 22) || (basin && y.rain_mm < 500);
    const auto &p = grid_->center(c);
    auto field = [&](uint64_t tag, double km) {
        auto bin = [&](double v) { return uint64_t((v + 1.0) * radius_km_ / km); };
        return detail::unit(detail::key_of(seed_ ^ tag, bin(p.x), bin(p.y), bin(p.z)));
    };
    const double belt = field(0xBED, 155);
    int kind = -1;
    if (vent >= 0.48) kind = kSulfur;
    else if (y.coast && slope > 3 && y.rain_mm < 1200) kind = kGuano;
    else if (y.river && high > h + 140 && slope > 2) kind = kGold;
    else if (layers && belt < 0.48) kind = kCoal;
    else if (vent > 0.08 || (upland && belt < 0.35)) kind = kCopper;
    else if (upland && belt < 0.72) kind = kIron;
    else if (upland && slope > 6) kind = belt < 0.90 ? kLead : kSilver;
    else if (y.salt && !y.coast && y.rain_mm < 500) return {kSalt, kSalt, 0, 0.0, c, false};
    if (kind < 0) return {};

    const double grade = 0.55 * field(0xACE, 75) + 0.45 * detail::unit(detail::key_of(seed_, c, kind, 17));
    const double cut = y.river ? (slope > 3 ? 48 : -20) * std::clamp(river_ratio, 0.0, 3.0) : 0;
    const double cover = change(c) + 125 * detail::unit(detail::key_of(seed_, c, kind, 19))
                         - 58 - std::min(30.0, slope) - cut;
    int sign = grade >= 0.48 && cover <= 0 ? kind : -1;
    if (std::binary_search(salt_cells_.begin(), salt_cells_.end(), c)) sign = kSalt;
    return {grade >= 0.59 ? kind : -1, sign, cover, 0.0, c, false};
}

namespace detail {

double ore_yield_factor(const Society &s, const Group &g, const SocietyWorld::Outcrop &rock) {
    if (!is_mineral(rock.good)) return 0.0;
    if (rock.reserve <= 0.0) return 1.0;  // legacy unlimited bed
    double drawn = 0.0;
    const int32_t root = rock.root >= 0 ? rock.root : g.cell;
    for (const Society::OreDrawn &d : s.ore_drawn)
        if (d.cell == root && d.good == rock.good) {
            drawn = static_cast<double>(d.drawn);
            break;
        }
    const double used = drawn / rock.reserve;
    if (used >= 1.0) return 0.0;
    const double bog_cap = rock.bog ? 0.55 : 1.0;
    // Surface ore (0..40%) is easy; deeper shafts (40..100%) need digging/masonry/iron to keep output up.
    if (used < 0.40) return bog_cap;
    const bool shafts = g.culture.uses(culture::kMasonry) || g.culture.uses(culture::kCanals) ||
                        g.culture.uses(culture::kIronWork) || g.culture.stone.any() || g.civics.pump > 0.0f;
    const double remain = std::clamp((1.0 - used) / 0.60, 0.0, 1.0);
    if (!shafts) return bog_cap * 0.28 * remain;
    const double dry = std::min(1.0, 0.25 + 1.15 * remain);
    return bog_cap * (dry + (civic::kPumpDeep * g.civics.pump + industry::kSteamDeep * g.works.steam) * (1.0 - dry));
}

inline uint64_t pack_ore_key(int32_t cell, int32_t good) {
    return (static_cast<uint64_t>(static_cast<uint32_t>(cell)) << 32) | static_cast<uint32_t>(good);
}

static void sync_ore_drawn_index(Ctx &x) {
    const auto &od = x.s.ore_drawn;
    if (x.ore_drawn_indexed > od.size()) {
        x.ore_drawn_index.clear();
        x.ore_drawn_indexed = 0;
    }
    if (x.ore_drawn_indexed < od.size()) {
        if (x.ore_drawn_index.bucket_count() < od.size() * 2 + 8) x.ore_drawn_index.reserve(od.size() * 2 + 16);
        for (size_t i = x.ore_drawn_indexed; i < od.size(); ++i)
            x.ore_drawn_index.emplace(pack_ore_key(od[i].cell, od[i].good), i);
        x.ore_drawn_indexed = od.size();
    }
}

static void sync_finds_index(Ctx &x) {
    const auto &finds = x.s.finds;
    if (x.finds_indexed > finds.size()) {
        x.finds_set.clear();
        x.finds_indexed = 0;
    }
    if (x.finds_indexed < finds.size()) {
        if (x.finds_set.bucket_count() < finds.size() * 2 + 8) x.finds_set.reserve(finds.size() * 2 + 16);
        for (size_t i = x.finds_indexed; i < finds.size(); ++i)
            x.finds_set.insert(FindKey{finds[i].people, finds[i].cell, finds[i].good});
        x.finds_indexed = finds.size();
    }
}

static double ore_yield_factor_indexed(Ctx &x, const Group &g, const SocietyWorld::Outcrop &rock) {
    if (!is_mineral(rock.good)) return 0.0;
    if (rock.reserve <= 0.0) return 1.0;  // legacy unlimited bed
    sync_ore_drawn_index(x);
    double drawn = 0.0;
    const int32_t root = rock.root >= 0 ? rock.root : g.cell;
    const auto it = x.ore_drawn_index.find(pack_ore_key(root, rock.good));
    if (it != x.ore_drawn_index.end()) drawn = static_cast<double>(x.s.ore_drawn[it->second].drawn);
    const double used = drawn / rock.reserve;
    if (used >= 1.0) return 0.0;
    const double bog_cap = rock.bog ? 0.55 : 1.0;
    if (used < 0.40) return bog_cap;
    const bool shafts = g.culture.uses(culture::kMasonry) || g.culture.uses(culture::kCanals) ||
                        g.culture.uses(culture::kIronWork) || g.culture.stone.any() || g.civics.pump > 0.0f;
    const double remain = std::clamp((1.0 - used) / 0.60, 0.0, 1.0);
    if (!shafts) return bog_cap * 0.28 * remain;
    const double dry = std::min(1.0, 0.25 + 1.15 * remain);
    return bog_cap * (dry + (civic::kPumpDeep * g.civics.pump + industry::kSteamDeep * g.works.steam) * (1.0 - dry));
}

void draw_ore(Ctx &x, const Group &g, int root_cell, int good, double amount, double reserve) {
    if (root_cell < 0 || !is_mineral(good) || !(amount > 0.0) || !(reserve > 0.0)) return;
    Society &s = x.s;
    sync_ore_drawn_index(x);
    Society::OreDrawn *entry = nullptr;
    const uint64_t key = pack_ore_key(root_cell, good);
    if (const auto it = x.ore_drawn_index.find(key); it != x.ore_drawn_index.end()) {
        entry = &s.ore_drawn[it->second];
    } else {
        const size_t idx = s.ore_drawn.size();
        s.ore_drawn.push_back({root_cell, good, 0.0f, 0});
        x.ore_drawn_index.emplace(key, idx);
        x.ore_drawn_indexed = s.ore_drawn.size();
        entry = &s.ore_drawn.back();
    }
    entry->drawn += static_cast<float>(amount);
    const double share = static_cast<double>(entry->drawn) / reserve;
    if (entry->stage == 0 && share >= 0.45) {
        entry->stage = 1;
        RecordEntry e;
        e.kind = RecordKind::Culture;
        e.years = x.now;
        e.people = g.people;
        e.has_place = true;
        e.place = x.world.grid().center(g.cell);
        e.title = "The " + std::string(good_name(good)) + " shafts deepen at " + town(g);
        e.text = "The easy surface " + std::string(good_name(good)) + " near " + town_in(g) +
                 " is gone; miners now follow the vein underground.";
        e.cause = "Generations of digging have taken the shallow ore.";
        e.effect = "Without skilled diggers and masonry, output falls off.";
        s.add(e);
    } else if (entry->stage < 2 && share >= 0.98) {
        entry->stage = 2;
        RecordEntry e;
        e.kind = RecordKind::Culture;
        e.years = x.now;
        e.people = g.people;
        e.has_place = true;
        e.place = x.world.grid().center(g.cell);
        e.title = "The " + std::string(good_name(good)) + " vein at " + town(g) + " runs dry";
        e.text = "The " + std::string(good_name(good)) + " workings near " + town_in(g) + " have given out.";
        e.cause = "Years of extraction emptied the bed.";
        e.effect = "Smiths and traders who counted on this ore must look to other beds or do without.";
        s.add(e);
    }
}

static void remember_find(Ctx &x, const Group &g, int c, int k, bool seen) {
    auto &s = x.s;
    s.finds.push_back({g.people, c, k});
    if (x.finds_indexed + 1 == s.finds.size()) {
        x.finds_set.insert(FindKey{g.people, c, k});
        x.finds_indexed = s.finds.size();
    }
    RecordEntry e;
    e.kind = RecordKind::Culture;
    e.years = x.now;
    e.people = g.people;
    e.has_place = true;
    e.place = x.world.grid().center(c);
    e.title = sentence(good_name(k)) + " near " + town(g);
    e.text = sentence(who(x, g.people)) + " found " + good_name(k) + " while working near " + town_in(g) + ".";
    e.cause = seen ? "They followed " + std::string(mineral_mark(k)) + " and tested what lay beneath."
                   : "Digging reached a layer hidden from sight.";
    e.effect = "They can " + std::string(mineral_use(k)) + " and trade the surplus.";
    Voice v;
    v.id = s.next_voice++;
    v.years = x.now;
    v.people = g.people;
    v.group = g.id;
    v.place = e.place;
    v.where = town(g);
    v.role = VoiceRole::Elder;
    v.topic = VoiceTopic::Trade;
    v.speaker = person_name(x.world.seed(), key_of(x.world.seed(), g.people, c, k));
    const std::string good = good_name(k);
    v.text = least_told(s, g.id, {"We brought " + good + " home. Now we can " + mineral_use(k) + ".",
                                  "There was " + good + " in the next place we looked, too. We know the signs now.",
                                  "The young ones found " + good + " again, and came home singing."}, 0);
    v.truth = e.text;
    e.next = v.text + "   /   " + v.speaker + ", an elder at " + town(g);
    s.add(e);
    s.voices.push_back(std::move(v));
    if (s.voices.size() > chronicles::kKept) s.voices.erase(s.voices.begin());
}

WorkedOre prospect_ore(Ctx &x, Group &g) {
    auto &world = x.world;
    const auto &grid = world.grid();
    WorkedOre out;
    out.root.fill(-1);
    const bool stone = g.culture.stone.any();
    const bool digging = stone || g.culture.knows(culture::kCanals) || g.culture.knows(culture::kPlough);
    const bool contact = g.econ.buys != 0 || g.econ.food_in > 0 ||
        std::any_of(g.econ.last.out.begin(), g.econ.last.out.end(), [](double n) { return n > 0; });
    auto visit = [&](int c) {
        if (!knows_cell(x.s, world, c)) return;
        const auto rock = [&] {
            if (c != g.cell && x.near_rock) {
                if (x.near_rock_idx && c >= 0 && static_cast<size_t>(c) < x.near_rock_idx->size()) {
                    const int32_t slot = (*x.near_rock_idx)[static_cast<size_t>(c)];
                    if (slot >= 0) return (*x.near_rock)[static_cast<size_t>(slot)].second;
                } else {
                    const auto &near = *x.near_rock;
                    const auto it = std::lower_bound(near.begin(), near.end(), c,
                                                     [](const auto &p, int32_t cell) { return p.first < cell; });
                    if (it != near.end() && it->first == c) return it->second;
                }
            }
            double flow = 1;
            if (world.drainage().river(c))
                flow = c == g.cell ? g.season_river :
                    world.season_weather(c, x.s.year_index(), x.s.season, x.s.season_start_years,
                                         x.s.season_end_years(), x.s.events).river;
            return world.outcrop(c, flow);
        }();
        const int k = rock.good;
        if (!is_mineral(k)) return;
        const double cover = rock.cover;
        if (cover > (digging ? 55 : 12)) return;
        sync_finds_index(x);
        const bool known = x.finds_set.find(FindKey{g.people, c, k}) != x.finds_set.end();
        if (!known) {
            double chance = (digging ? 0.014 : 0.003) + (stone ? 0.012 : 0) + (contact ? 0.008 : 0);
            if (cover > 0) chance *= 0.3;
            if (c != g.cell) chance *= 0.45;
            if (k == kCoal || k == kIron) chance *= digging ? 0.65 : 0.12;
            if (unit(key_of(world.seed() ^ g.id, x.s.season, c, k)) >= chance) return;
            remember_find(x, g, c, k, rock.sign == k);
        }
        const double yf = ore_yield_factor_indexed(x, g, rock);
        if (yf <= 0.0) return;
        out.mask |= 1u << k;
        if (yf > out.factor[k]) {
            out.factor[k] = yf;
            out.root[k] = rock.root >= 0 ? rock.root : c;
            out.reserve[k] = rock.reserve;
        }
    };
    visit(g.cell);
    for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e)
        visit(grid.neighbor(e));
    return out;
}

uint32_t prospect(Ctx &x, Group &g) { return prospect_ore(x, g).mask; }

}  // namespace detail
}  // namespace societas
