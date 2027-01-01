#include "societas/terrain/brush.h"

#include <algorithm>
#include <cmath>

#include "societas/util/noise.h"
#include "societas/util/thread_scratch.h"

namespace societas {

namespace {
constexpr int kMaxSmoothIterations = 200;
}  // namespace

BrushFootprint brush_footprint(const HexGrid &grid, double planet_radius_km, const Vec3 &center_in, double radius_km) {
    BrushFootprint fp;
    const Vec3 center = normalize(center_in);
    const double max_angle = radius_km / planet_radius_km;
    const int start = grid.cell_at(center);
    const int n = grid.cell_count();
    struct StampScratch {
        std::vector<uint32_t> stamp;
        uint32_t gen = 0;
    };
    static const ThreadScratch<StampScratch> stamp_scratch;
    StampScratch &st = stamp_scratch.get();
    std::vector<uint32_t> &stamp = st.stamp;
    uint32_t &gen = st.gen;
    if (static_cast<int>(stamp.size()) < n) stamp.assign(static_cast<size_t>(n), 0u);
    if (++gen == 0) {
        std::fill(stamp.begin(), stamp.end(), 0u);
        gen = 1;
    }
    std::vector<int> frontier{start};
    stamp[start] = gen;
    // Include the center cell even when the brush is smaller than a cell.
    fp.cells.push_back(start);
    fp.distance_km.push_back(angle_between(center, grid.center(start)) * planet_radius_km);
    while (!frontier.empty()) {
        std::vector<int> next;
        for (int c : frontier) {
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                const int nb = grid.neighbor(e);
                if (stamp[nb] == gen) continue;
                stamp[nb] = gen;
                const double ang = angle_between(center, grid.center(nb));
                if (ang <= max_angle) {
                    fp.cells.push_back(nb);
                    fp.distance_km.push_back(ang * planet_radius_km);
                    next.push_back(nb);
                }
            }
        }
        frontier.swap(next);
    }
    return fp;
}

BrushResult apply_brush(const HexGrid &grid, double planet_radius_km, std::vector<float> &elevation,
                        const BrushStroke &stroke, const ReliefLimits &limits) {
    BrushResult result;
    if (stroke.radius_km <= 0.0) return result;
    // Records a cell's new height, clamped to the relief limits.
    auto set = [&](int cell, double h_new) {
        const double clamped = limits.clamp(h_new);
        if (clamped != h_new) result.limited = true;
        const float v = static_cast<float>(clamped);
        if (v == elevation[cell]) return;
        result.cells.push_back(cell);
        result.before.push_back(elevation[cell]);
        elevation[cell] = v;
    };
    const BrushFootprint fp = brush_footprint(grid, planet_radius_km, stroke.center, stroke.radius_km);
    const size_t m = fp.cells.size();
    std::vector<double> weight(m);
    for (size_t i = 0; i < m; ++i) {
        const double t = std::min(1.0, fp.distance_km[i] / stroke.radius_km);
        weight[i] = 0.5 * (1.0 + std::cos(kPi * t));  // smooth cosine falloff
    }

    if (stroke.kind == BrushKind::Drag) {
        // Each cell takes the height found upstream along the move (the
        // inverse rotation from `from` to `center`), blended by the falloff,
        // which stays full over the inner part so a continent moves as a block.
        const Vec3 to = normalize(stroke.center), from = normalize(stroke.from);
        const double angle = angle_between(from, to);
        if (!(angle > 1e-9)) return result;
        const Vec3 axis = normalize(cross(from, to));
        auto rotate_back = [&](const Vec3 &v) {  // Rodrigues, by -angle about axis
            const double c = std::cos(-angle), s = std::sin(-angle);
            return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1.0 - c));
        };
        // Samples the field at a direction: the nearest cell and its two
        // nearest neighbours, weighted by inverse squared distance.
        auto sample = [&](const Vec3 &p) {
            const int c0 = grid.cell_at(p);
            int best[2] = {-1, -1};
            double bd[2] = {1e30, 1e30};
            for (int e = grid.neighbor_begin(c0); e < grid.neighbor_end(c0); ++e) {
                const int nb = grid.neighbor(e);
                const double d = 1.0 - dot(p, grid.center(nb));
                if (d < bd[0]) { bd[1] = bd[0]; best[1] = best[0]; bd[0] = d; best[0] = nb; }
                else if (d < bd[1]) { bd[1] = d; best[1] = nb; }
            }
            double sum = 0.0, ws = 0.0;
            const int ids[3] = {c0, best[0], best[1]};
            for (int id : ids) {
                if (id < 0) continue;
                const double d = std::max(1e-12, 1.0 - dot(p, grid.center(id)));
                const double w = 1.0 / (d * d);
                sum += w * elevation[id];
                ws += w;
            }
            return sum / ws;
        };
        std::vector<double> moved(m);
        for (size_t i = 0; i < m; ++i) moved[i] = sample(rotate_back(grid.center(fp.cells[i])));
        for (size_t i = 0; i < m; ++i) {
            const double t = std::min(1.0, fp.distance_km[i] / stroke.radius_km);
            const double w = t < 0.6 ? 1.0 : 0.5 * (1.0 + std::cos(kPi * (t - 0.6) / 0.4));
            const int c = fp.cells[i];
            set(c, elevation[c] + w * (moved[i] - elevation[c]));
        }
        return result;
    }

    if (stroke.kind == BrushKind::Roughen) {
        // Fractal relief on the brush's own scale: the largest bumps about a
        // third of its radius across, down to two cells. Fixed in space (the
        // noise is a function of position), so a stroke never flickers and
        // repeated strokes build the same ridges higher.
        static const GradientNoise noise(0x52306857ull);
        const double cell_km = std::sqrt(4.0 * kPi / grid.cell_count()) * planet_radius_km;
        const double wave_km = std::max(stroke.radius_km / 1.5, 2.0 * cell_km);
        const int octaves = std::clamp(static_cast<int>(std::floor(std::log2(wave_km / (2.0 * cell_km)))) + 1, 1, 5);
        const double freq = planet_radius_km / wave_km;
        for (size_t i = 0; i < m; ++i) {
            const int c = fp.cells[i];
            const double n = noise.fbm(grid.center(c) * freq, octaves);
            set(c, elevation[c] + stroke.strength * weight[i] * std::clamp(n * 1.6, -1.0, 1.0));
        }
        return result;
    }

    if (stroke.kind == BrushKind::Raise || stroke.kind == BrushKind::Lower) {
        const double sign = stroke.kind == BrushKind::Raise ? 1.0 : -1.0;
        for (size_t i = 0; i < m; ++i) {
            const int c = fp.cells[i];
            set(c, elevation[c] + sign * stroke.strength * weight[i]);
        }
        return result;
    }

    // Smooth: diffuse inside the footprint with a kernel a third of the
    // brush radius wide. Neighbor averaging spreads about one cell width per
    // iteration squared, so the iteration count scales with resolution and
    // the kernel stays the same size in km.
    // Neighbor table in footprint-local indices (-1: outside, read the field).
    std::vector<int> local(grid.cell_count(), -1);
    for (size_t i = 0; i < m; ++i) local[fp.cells[i]] = static_cast<int>(i);
    std::vector<int> nb_local;
    std::vector<int> nb_off(m + 1, 0);
    for (size_t i = 0; i < m; ++i) {
        const int c = fp.cells[i];
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int nb = grid.neighbor(e);
            nb_local.push_back(local[nb] >= 0 ? local[nb] : -1 - nb);  // encode outside cells as -1 - id
        }
        nb_off[i + 1] = static_cast<int>(nb_local.size());
    }
    const double cell_km = std::sqrt(4.0 * kPi / grid.cell_count()) * planet_radius_km;
    const double kernel_km = stroke.radius_km / 3.0;
    const int iterations = std::clamp(static_cast<int>(std::lround((kernel_km / cell_km) * (kernel_km / cell_km))), 1,
                                      kMaxSmoothIterations);
    std::vector<double> cur(m), nxt(m);
    for (size_t i = 0; i < m; ++i) cur[i] = elevation[fp.cells[i]];
    for (int it = 0; it < iterations; ++it) {
        for (size_t i = 0; i < m; ++i) {
            double sum = cur[i];
            for (int k = nb_off[i]; k < nb_off[i + 1]; ++k) {
                const int v = nb_local[k];
                sum += v >= 0 ? cur[v] : elevation[-1 - v];
            }
            nxt[i] = sum / (1 + nb_off[i + 1] - nb_off[i]);
        }
        cur.swap(nxt);
    }
    const double amount = std::clamp(stroke.strength, 0.0, 1.0);
    // Smoothing averages heights already inside the limits, so it never
    // crosses them.
    for (size_t i = 0; i < m; ++i) {
        const int c = fp.cells[i];
        set(c, elevation[c] + amount * weight[i] * (cur[i] - elevation[c]));
    }
    return result;
}

}  // namespace societas
