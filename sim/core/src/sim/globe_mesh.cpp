#include "societas/sim/globe_mesh.h"
#include "societas/util/parallel.h"

#include <algorithm>
#include <cmath>

namespace societas {

GlobeMesh build_globe_mesh(const HexGrid &grid) {
    GlobeMesh m;
    const int n = grid.cell_count();
    const int k = grid.corner_count();
    m.center_count = n;
    m.corner_count = k;
    m.positions.resize(static_cast<size_t>(n + k) * 3);
    m.custom.resize(static_cast<size_t>(n + k) * 4);
    for (int c = 0; c < n; ++c) {
        const Vec3 &p = grid.center(c);
        m.positions[3 * c + 0] = static_cast<float>(p.x);
        m.positions[3 * c + 1] = static_cast<float>(p.y);
        m.positions[3 * c + 2] = static_cast<float>(p.z);
        for (int i = 0; i < 3; ++i) m.custom[4 * c + i] = static_cast<float>(c);
        m.custom[4 * c + 3] = 0.0f;
    }
    for (int q = 0; q < k; ++q) {
        const Vec3 &p = grid.corner(q);
        const size_t v = static_cast<size_t>(n + q);
        m.positions[3 * v + 0] = static_cast<float>(p.x);
        m.positions[3 * v + 1] = static_cast<float>(p.y);
        m.positions[3 * v + 2] = static_cast<float>(p.z);
        const int *cells = grid.corner_cells(q);
        for (int i = 0; i < 3; ++i) m.custom[4 * v + i] = static_cast<float>(cells[i]);
        m.custom[4 * v + 3] = 1.0f;
    }
    m.indices.reserve(static_cast<size_t>(grid.total_neighbor_entries()) * 3);
    for (int c = 0; c < n; ++c) {
        const int b = grid.neighbor_begin(c), cnt = grid.neighbor_count(c);
        for (int i = 0; i < cnt; ++i) {
            const int a = n + grid.cell_corner(b + i);
            const int z = n + grid.cell_corner(b + (i + 1) % cnt);
            // Corners run counter-clockwise; emit center, next, this for clockwise.
            m.indices.push_back(c);
            m.indices.push_back(z);
            m.indices.push_back(a);
        }
    }
    return m;
}

GlobeMesh build_smooth_globe_mesh(const HexGrid &grid) {
    GlobeMesh m;
    const int n = grid.cell_count();
    const int k = grid.corner_count();
    m.center_count = n;
    m.positions.resize(static_cast<size_t>(n) * 3);
    m.custom.resize(static_cast<size_t>(n) * 4);
    for (int c = 0; c < n; ++c) {
        const Vec3 &p = grid.center(c);
        m.positions[3 * c + 0] = static_cast<float>(p.x);
        m.positions[3 * c + 1] = static_cast<float>(p.y);
        m.positions[3 * c + 2] = static_cast<float>(p.z);
        for (int i = 0; i < 3; ++i) m.custom[4 * c + i] = static_cast<float>(c);
        m.custom[4 * c + 3] = 0.0f;
    }
    m.indices.reserve(static_cast<size_t>(k) * 3);
    for (int q = 0; q < k; ++q) {
        const int *cells = grid.corner_cells(q);
        const Vec3 &a = grid.center(cells[0]), &b = grid.center(cells[1]), &c = grid.center(cells[2]);
        // Clockwise seen from outside: the normal of (a, b, c) must point inward.
        const bool ccw = dot(cross(b - a, c - a), grid.corner(q)) > 0.0;
        m.indices.push_back(cells[0]);
        m.indices.push_back(ccw ? cells[2] : cells[1]);
        m.indices.push_back(ccw ? cells[1] : cells[2]);
    }
    return m;
}

namespace {
// Barycentric weights of direction d in the flat triangle (a, b, c), through
// the ray's intersection with the triangle's plane; false if d lies outside.
bool map_barycentric(const Vec3 &d, const Vec3 &a, const Vec3 &b, const Vec3 &c, double w[3]) {
    const Vec3 n = cross(b - a, c - a);
    const double denom = dot(d, n);
    if (std::fabs(denom) < 1e-15) return false;
    const Vec3 p = d * (dot(a, n) / denom);
    const double nn = dot(n, n);
    w[1] = dot(cross(p - a, c - a), n) / nn;
    w[2] = dot(cross(b - a, p - a), n) / nn;
    w[0] = 1.0 - w[1] - w[2];
    return w[0] >= -1e-7 && w[1] >= -1e-7 && w[2] >= -1e-7;
}
}  // namespace

MapLookup build_map_lookup(const HexGrid &grid, int width, int height) {
    MapLookup m;
    if (width <= 0 || height <= 0) return m;
    m.width = width;
    m.height = height;
    const size_t px = static_cast<size_t>(width) * height;
    m.cells.assign(px * 3, 0);
    m.weights.assign(px * 3, 0.0f);
    parallel_for(height, parallel_threads(), [&](int y0, int y1) {
        for (int y = y0; y < y1; ++y) {
            const double lat = kPi / 2.0 - (y + 0.5) / height * kPi;
            const double cos_lat = std::cos(lat);
            const double sin_lat = std::sin(lat);
            for (int x = 0; x < width; ++x) {
                const double lon = -kPi + (x + 0.5) / width * 2.0 * kPi;
                const Vec3 d{cos_lat * std::cos(lon), cos_lat * std::sin(lon), sin_lat};
                const int p = grid.cell_at(d);
                const size_t o = 3 * (static_cast<size_t>(y) * width + x);
                m.cells[o] = m.cells[o + 1] = m.cells[o + 2] = p;
                m.weights[o] = 1.0f;
                // The smooth globe's triangles around p join it to each pair of
                // consecutive neighbours.
                const int b = grid.neighbor_begin(p), cnt = grid.neighbor_count(p);
                for (int k = 0; k < cnt; ++k) {
                    const int q = grid.neighbor(b + k), r = grid.neighbor(b + (k + 1) % cnt);
                    double w[3];
                    if (!map_barycentric(d, grid.center(p), grid.center(q), grid.center(r), w)) continue;
                    double sum = 0.0;
                    for (double &v : w) { v = std::max(0.0, v); sum += v; }
                    const int ids[3] = {p, q, r};
                    for (int i = 0; i < 3; ++i) {
                        m.cells[o + i] = ids[i];
                        m.weights[o + i] = static_cast<float>(w[i] / sum);
                    }
                    break;
                }
            }
        }
    }, 16);
    return m;
}

}  // namespace societas
