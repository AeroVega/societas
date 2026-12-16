#include "societas/sim/knowledge.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>

#include "societas/sim/ledger.h"
#include "societas/sim/society.h"
#include "societas/util/vec3.h"

namespace societas::knowledge {

const char *name(int k) {
    if (k == kSailing) return "sailing out of sight of land";
    if (k == kBridges) return "bridges";
    return culture::practice_name(k);
}

std::vector<Origin> origins(const Society &s, int k) {
    std::vector<Origin> out;
    if (k >= 0 && k < culture::kPractices) {
        for (const Society::FirstUse &f : s.first_uses)
            if (f.practice == k) out.push_back({f.cell, f.years, f.people});
    } else if (k == kBridges) {
        for (const Bridge &b : s.bridges) out.push_back({b.cell, static_cast<float>(b.years), b.people});
    } else if (k == kSailing) {
        // Seafaring is a people's: its villages show the year the people first sailed.
        std::map<int32_t, double> since;
        for (const People &p : s.peoples)
            if (p.sail_since >= 0.0) since[p.id] = p.sail_since;
        for (const Group &g : s.groups)
            if (auto it = since.find(g.people); it != since.end())
                out.push_back({g.cell, static_cast<float>(it->second), g.people});
    }
    return out;
}

std::vector<float> reach(const Society &s, const HexGrid &grid, int k) {
    const int cells = grid.cell_count();
    std::vector<float> year(static_cast<size_t>(cells), -1.0f);
    std::vector<Origin> at = origins(s, k);
    std::stable_sort(at.begin(), at.end(), [](const Origin &a, const Origin &b) { return a.years < b.years; });
    // Earliest first: a cell keeps the first year that reaches it. Each place
    // walks its own few rings (a stamp per place), so a later place still
    // reaches past cells an earlier one coloured.
    std::vector<int32_t> stamp(static_cast<size_t>(cells), -1);
    std::vector<int32_t> ring, next;
    for (size_t i = 0; i < at.size(); ++i) {
        const int32_t c0 = at[i].cell;
        if (c0 < 0 || c0 >= cells) continue;
        ring.assign(1, c0);
        stamp[static_cast<size_t>(c0)] = static_cast<int32_t>(i);
        for (int step = 0; step <= kReachSteps && !ring.empty(); ++step) {
            next.clear();
            for (const int32_t c : ring) {
                float &y = year[static_cast<size_t>(c)];
                if (y < 0.0f || at[i].years < y) y = at[i].years;
                if (step == kReachSteps) continue;
                for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
                    const int n = grid.neighbor(e);
                    if (stamp[static_cast<size_t>(n)] == static_cast<int32_t>(i)) continue;
                    stamp[static_cast<size_t>(n)] = static_cast<int32_t>(i);
                    next.push_back(n);
                }
            }
            ring.swap(next);
        }
    }
    return year;
}

std::vector<uint8_t> map(const std::vector<float> &reach, const std::vector<Origin> &at, const HexGrid &grid,
                         int width, int height) {
    std::vector<uint8_t> out(static_cast<size_t>(std::max(width, 0)) * std::max(height, 0) * 4, 0);
    if (width <= 0 || height <= 0 || reach.size() != static_cast<size_t>(grid.cell_count())) return out;
    // Each pixel's cell, cached per grid and size (shared with the society views).
    const std::shared_ptr<const std::vector<int32_t>> lookup = ledger::map_cells(grid, width, height);
    std::vector<uint8_t> origin(reach.size(), 0);
    for (const Origin &o : at)
        if (o.cell >= 0 && static_cast<size_t>(o.cell) < origin.size()) origin[static_cast<size_t>(o.cell)] = 1;
    const auto &cells = *lookup;
    for (size_t i = 0; i < cells.size(); ++i) {
        const int c = cells[i];
        uint8_t *px = &out[i * 4];
        px[3] = 255;
        if (c < 0 || static_cast<size_t>(c) >= reach.size() || reach[static_cast<size_t>(c)] < 0.0f) continue;
        const int v = std::clamp(static_cast<int>(std::floor(reach[static_cast<size_t>(c)])) + 1, 1, 65535);
        px[0] = static_cast<uint8_t>(v >> 8);
        px[1] = static_cast<uint8_t>(v & 255);
        px[2] = origin[static_cast<size_t>(c)] ? 255 : 0;
    }
    return out;
}

}  // namespace societas::knowledge
