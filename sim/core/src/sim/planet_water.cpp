#include "societas/sim/planet_water.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "societas/sim/fine_relief.h"
#include "societas/sim/region.h"
#include "societas/util/binary_io.h"
#include "societas/util/half.h"
#include "societas/util/parallel.h"

namespace societas {

std::vector<uint8_t> cut_cells(const std::vector<Diversion> &guides, const std::vector<float> &elevation) {
    std::vector<uint8_t> out(elevation.size(), 0);
    for (const Diversion &d : with_guides(guides, elevation)) out[d.cell] = out[d.to] = 1;
    return out;
}

Vec3 river_node(const HexGrid &grid, uint64_t world_seed, int cell, int up, int down, const std::vector<float> *elevation,
                const FineRelief *cut) {
    const Vec3 at = grid.center(cell);
    Vec3 p = at;
    if (up >= 0 && down >= 0) p = normalize(at * 0.5 + grid.center(up) * 0.25 + grid.center(down) * 0.25);
    const double cell_rad = std::sqrt(4.0 * kPi / grid.cell_count());
    if (cut && elevation) {
        // The lowest ground round about, the nearer to the course the better among ground as low.
        const Vec3 east = east_at(p), north = cross(p, east);
        Vec3 best = p;
        double lowest = globe_height_m(grid, *elevation, p, cut);
        // As far as a cut channel wanders from the cells it was cut through.
        for (int ring = 1; ring <= 8; ++ring)
            for (int k = 0; k < 6 * ring; ++k) {
                const double a = 0.85 * cell_rad * ring / 8.0, t = kTwoPi * k / (6 * ring);
                const Vec3 q = normalize(p * std::cos(a) + (east * std::cos(t) + north * std::sin(t)) * std::sin(a));
                const double h = globe_height_m(grid, *elevation, q, cut) + 4.0 * ring;
                if (h < lowest) lowest = h, best = q;
            }
        return best;
    }
    const GradientNoise &wind = terrain_noise(world_seed ^ 0x51AE11ull);
    const Vec3 q = at * (1.0 / (3.2 * cell_rad));
    const Vec3 aside{wind.at(q), wind.at(q + Vec3{7.3, 1.9, 4.1}), wind.at(q + Vec3{-2.8, 8.2, -5.6})};
    return normalize(p + (aside - at * dot(aside, at)) * (0.34 * cell_rad));
}

std::vector<SocietyView::River> natural_rivers(const HexGrid &grid, const std::vector<float> &elevation, const Drainage &d,
                                               double radius_km) {
    std::vector<SocietyView::River> out;
    for (int c = 0; c < grid.cell_count(); ++c) {
        if (!d.land[c] || !(d.river(c) || d.lake[c]) || d.receiver[c] < 0) continue;
        const int r = d.receiver[c];
        // Skip interior lake-to-lake edges so river ribbons don't draw across flat lake sheets.
        if (d.lake[c] && d.lake[r] && d.lake_id[c] >= 0 && d.lake_id[c] == d.lake_id[r]) continue;
        SocietyView::River rv;
        rv.cell = c;
        rv.to = r;
        rv.flow_km3 = d.flow_km3[c];
        rv.passage = river_reach(d, elevation, c, angle_between(grid.center(c), grid.center(r)) * radius_km, 1.0).passage;
        out.push_back(rv);
    }
    return out;
}

std::vector<uint16_t> pack_lake_texture(const HexGrid &g, const std::vector<float> &elevation, const Drainage &drain,
                                        const LakeWater &water, size_t texels) {
    std::vector<uint16_t> out(texels * 4, 0);
    auto put_lake = [&](int c, float surf, double sal, double km2, float pres) {
        uint16_t *p = &out[static_cast<size_t>(c) * 4];
        p[0] = float_to_half(surf);
        p[1] = float_to_half(static_cast<float>(sal));
        p[2] = float_to_half(static_cast<float>(std::log10(std::max(1.0, km2))));
        p[3] = float_to_half(pres);
    };
    for (int c = 0; c < drain.cells && static_cast<size_t>(c) < texels; ++c) {
        if (water.kind[c] == LakeWater::kWater) {
            const WaterBody *wb = drain.water_body_at(c);
            put_lake(c, water.level_m[c], wb->salinity, wb->area_km2, 1.0f);
        } else if (water.kind[c] == LakeWater::kPan) {
            put_lake(c, elevation[c], 1.0, water.pan_km2[c], 0.25f);
        } else {
            // A dry bank carries its largest lake's values, so they hold steady
            // across the triangles where the shore runs.
            int best = -1;
            for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
                const int k = g.neighbor(e);
                if (water.kind[k] == LakeWater::kWater &&
                    (best < 0 || drain.water_body_at(k)->area_km2 > drain.water_body_at(best)->area_km2))
                    best = k;
            }
            if (best >= 0) {
                const WaterBody *wb = drain.water_body_at(best);
                put_lake(c, water.level_m[best], wb->salinity, wb->area_km2, 0.0f);
            }
        }
    }
    return out;
}

PlanetWater survey_water(const HexGrid &grid, const std::vector<float> &elevation, double sea_m, const std::vector<float> &temp_c,
                         const std::vector<float> &rain_mm, double radius_km, size_t texels,
                         const std::vector<Diversion> &guides) {
    const auto t0 = std::chrono::steady_clock::now();
    PlanetWater out;
    out.drainage = build_drainage(grid, elevation, sea_m, temp_c, rain_mm, radius_km, with_guides(guides, elevation));
    auto lakes = std::make_shared<LakeWater>(build_lake_water(grid, elevation, out.drainage, radius_km));
    out.lake_texture = pack_lake_texture(grid, elevation, out.drainage, *lakes, texels);
    out.lakes = std::move(lakes);
    out.rivers = natural_rivers(grid, elevation, out.drainage, radius_km);
    uint64_t geometry = kFnvOffset, flow = kFnvOffset;
    for (const SocietyView::River &r : out.rivers) {
        const int32_t ends[2] = {r.cell, r.to};
        fnv1a(geometry, ends, sizeof(ends));
        // The drawn width follows the flow: a tenth more or less is a new shape.
        const int32_t size = static_cast<int32_t>(std::floor(std::log(std::max(0.1f, r.flow_km3)) * 5.0f));
        fnv1a(geometry, &size, sizeof(size));
        fnv1a(flow, &r.flow_km3, sizeof(r.flow_km3));
    }
    out.river_geometry_key = geometry;
    out.river_flow_key = flow;
    // The player works anywhere, on the open sea too, so the close-up terrain covers the whole planet.
    auto mask = std::make_shared<std::vector<uint8_t>>(static_cast<size_t>(grid.cell_count()), uint8_t{255});
    out.tiles = std::make_shared<KnownTileGrid>(build_known_tile_grid(grid, *mask));
    out.mask = std::move(mask);
    out.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return out;
}

void GroundWatch::cell_blocks(const HexGrid &grid, std::vector<int32_t> &offsets, std::vector<int32_t> &blocks) {
    const int n = grid.cell_count();
    // A cell's height is felt as far as its neighbours' centres.
    const double reach = 1.35 * std::sqrt(4.0 * kPi / n), block = (kPi / 2.0) / 64.0;
    const int rings = std::max(1, static_cast<int>(std::ceil(reach / (0.7 * block))));
    std::vector<std::vector<int32_t>> part(static_cast<size_t>((n + 4095) / 4096));
    std::vector<int32_t> count(static_cast<size_t>(n), 0);
    parallel_for(static_cast<int>(part.size()), parallel_threads(), [&](int b, int e) {
        std::vector<int32_t> mine;
        for (int p = b; p < e; ++p)
            for (int c = p * 4096; c < std::min(n, (p + 1) * 4096); ++c) {
                mine.clear();
                const Vec3 at = grid.center(c), east = east_at(at), north = cross(at, east);
                auto add = [&](const Vec3 &d) {
                    int face = 0;
                    double u = 0.0, v = 0.0;
                    dir_to_cube_face(d, face, u, v);
                    const int x = std::clamp(static_cast<int>((u + 1.0) * 32.0), 0, 63), y = std::clamp(static_cast<int>((v + 1.0) * 32.0), 0, 63);
                    const int32_t id = (face * 64 + y) * 64 + x;
                    if (std::find(mine.begin(), mine.end(), id) == mine.end()) mine.push_back(id);
                };
                add(at);
                for (int r = 1; r <= rings; ++r) {
                    const double a = reach * r / rings;
                    const int spokes = 8 * r;
                    for (int k = 0; k < spokes; ++k) {
                        const double t = kTwoPi * k / spokes;
                        add(at * std::cos(a) + (east * std::cos(t) + north * std::sin(t)) * std::sin(a));
                    }
                }
                count[static_cast<size_t>(c)] = static_cast<int32_t>(mine.size());
                part[static_cast<size_t>(p)].insert(part[static_cast<size_t>(p)].end(), mine.begin(), mine.end());
            }
    }, 1);
    offsets.assign(static_cast<size_t>(n) + 1, 0);
    for (int c = 0; c < n; ++c) offsets[static_cast<size_t>(c) + 1] = offsets[static_cast<size_t>(c)] + count[static_cast<size_t>(c)];
    blocks.clear();
    blocks.reserve(static_cast<size_t>(offsets.back()));
    for (const auto &p : part) blocks.insert(blocks.end(), p.begin(), p.end());
}

void GroundWatch::reset() {
    seen_.clear();
    seen_sea_ = 0.0;
    seen_fine_.reset();
    seen_lakes_.reset();
    counts_.reset();
    seen_terrain_serial_ = 0;
    seen_tolerance_m_ = 0.0;
}

void GroundWatch::look(const std::shared_ptr<const HexGrid> &grid, const std::vector<float> &elevation, double sea_m,
                       const std::shared_ptr<const FineRelief> &fine, const std::shared_ptr<const LakeWater> &lakes, double tolerance_m,
                       uint64_t terrain_serial) {
    const int n = grid->cell_count();
    const bool same_base = grid == grid_ && seen_.size() == elevation.size() && counts_ &&
                           std::fabs(sea_m - seen_sea_) <= std::max(0.5, tolerance_m);
    // The same cell heights as last looked at, to at least as fine a tolerance.
    const bool same_cells = terrain_serial != 0 && terrain_serial == seen_terrain_serial_ && tolerance_m >= seen_tolerance_m_;
    if (same_base && same_cells && fine == seen_fine_ && lakes == seen_lakes_) {
        return;
    }
    std::vector<uint8_t> hit(kBlocks, 0);
    bool any = false;
    if (!same_base) {
        if (grid != grid_) cell_blocks(*grid, offsets_, blocks_);
        grid_ = grid;
        std::fill(hit.begin(), hit.end(), uint8_t{1});
        any = true;
        seen_ = elevation;
        seen_sea_ = sea_m;
    } else {
        std::vector<int32_t> moved;
        if (!same_cells) {
            for (int c = 0; c < n; ++c)
                if (std::fabs(elevation[c] - seen_[c]) > tolerance_m) moved.push_back(c);
        }
        if (lakes != seen_lakes_) {
            const bool a = seen_lakes_ && !seen_lakes_->empty(), b = lakes && !lakes->empty();
            if (a || b)
                for (int c = 0; c < n; ++c) {
                    const int ka = a ? seen_lakes_->kind[c] : 0, kb = b ? lakes->kind[c] : 0;
                    if (ka != kb || (ka && kb && std::fabs(seen_lakes_->level_m[c] - lakes->level_m[c]) > std::max(0.5, tolerance_m)))
                        moved.push_back(c);
                }
        }
        for (int32_t c : moved) {
            seen_[c] = elevation[c];
            for (int32_t k = offsets_[c]; k < offsets_[c + 1]; ++k) hit[static_cast<size_t>(blocks_[k])] = 1;
        }
        any = !moved.empty();
    }
    seen_terrain_serial_ = terrain_serial;
    seen_tolerance_m_ = tolerance_m;
    if (fine != seen_fine_) {
        static const FineRelief kNone;
        const double block = (kPi / 2.0) / 64.0;
        for (const Vec3 &d : FineRelief::changed(seen_fine_ ? *seen_fine_ : kNone, fine ? *fine : kNone)) {
            // A tile of the fine relief is half a block wide; its edge is felt one step past it.
            const Vec3 east = east_at(d), north = cross(d, east);
            for (int i = -1; i <= 1; ++i)
                for (int j = -1; j <= 1; ++j) {
                    int face = 0;
                    double u = 0.0, v = 0.0;
                    dir_to_cube_face(normalize(d + (east * i + north * j) * (0.4 * block)), face, u, v);
                    const int x = std::clamp(static_cast<int>((u + 1.0) * 32.0), 0, 63), y = std::clamp(static_cast<int>((v + 1.0) * 32.0), 0, 63);
                    hit[static_cast<size_t>((face * 64 + y) * 64 + x)] = 1;
                }
            any = true;
        }
    }
    seen_fine_ = fine;
    seen_lakes_ = lakes;
    if (!any) return;
    auto next = counts_ ? std::make_shared<std::vector<uint32_t>>(*counts_) : std::make_shared<std::vector<uint32_t>>(kBlocks, 0u);
    ++next_;
    for (int b = 0; b < kBlocks; ++b)
        if (hit[static_cast<size_t>(b)]) (*next)[static_cast<size_t>(b)] = next_;
    counts_ = std::move(next);
}

uint32_t GroundWatch::newest(const std::vector<uint32_t> &counts, int face, int level, int tx, int ty) {
    if (counts.size() != kBlocks || face < 0 || face > 5) return 0;
    if (level >= 6) {
        const int up = level - 6;
        const int x = std::clamp(tx >> up, 0, 63), y = std::clamp(ty >> up, 0, 63);
        return counts[static_cast<size_t>((face * 64 + y) * 64 + x)];
    }
    const int span = 1 << (6 - level);
    uint32_t most = 0;
    for (int y = ty * span; y < std::min(64, (ty + 1) * span); ++y)
        for (int x = tx * span; x < std::min(64, (tx + 1) * span); ++x) most = std::max(most, counts[static_cast<size_t>((face * 64 + y) * 64 + x)]);
    return most;
}

}  // namespace societas
