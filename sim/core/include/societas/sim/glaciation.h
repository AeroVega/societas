#pragma once

#include <cstdint>
#include <vector>

#include "societas/grid/hex_grid.h"

namespace societas {

// Present-day land components joined by a temporary fall in sea level.
// Each result identifies a shallow cell and the components it connects.
struct GlacialConnection {
    int32_t shelf = -1;
    int32_t from = -1;
    int32_t to = -1;
};

inline std::vector<GlacialConnection> glacial_connections(const HexGrid &grid, const std::vector<float> &height,
                                                           double sea, double fall) {
    const int n = grid.cell_count();
    if (height.size() != static_cast<size_t>(n) || fall <= 0) return {};
    std::vector<int32_t> component(n, -1), queue;
    int count = 0;
    for (int start = 0; start < n; ++start) {
        if (height[start] <= sea || component[start] >= 0) continue;
        queue.clear();
        queue.push_back(start);
        component[start] = count;
        for (size_t i = 0; i < queue.size(); ++i) {
            const int c = queue[i];
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                const int j = grid.neighbor(e);
                if (height[j] > sea && component[j] < 0) {
                    component[j] = count;
                    queue.push_back(j);
                }
            }
        }
        ++count;
    }
    std::vector<uint8_t> visited(n, 0);
    std::vector<GlacialConnection> result;
    for (int start = 0; start < n; ++start) {
        if (visited[start] || height[start] > sea || height[start] <= sea - fall) continue;
        queue.clear();
        queue.push_back(start);
        visited[start] = 1;
        std::vector<int32_t> shores;
        for (size_t i = 0; i < queue.size(); ++i) {
            const int c = queue[i];
            for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                const int j = grid.neighbor(e);
                if (component[j] >= 0) {
                    bool seen = false;
                    for (int shore : shores) if (component[shore] == component[j]) seen = true;
                    if (!seen) shores.push_back(j);
                } else if (!visited[j] && height[j] > sea - fall && height[j] <= sea) {
                    visited[j] = 1;
                    queue.push_back(j);
                }
            }
        }
        for (size_t a = 0; a < shores.size(); ++a)
            for (size_t b = a + 1; b < shores.size(); ++b)
                result.push_back({start, shores[a], shores[b]});
    }
    return result;
}

}  // namespace societas
