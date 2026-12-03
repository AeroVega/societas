#include "societas/sim/globe_mesh.h"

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

}  // namespace societas
