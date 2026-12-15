// River crossings: where a land way can cross a river (sim/crossings.h).
#include "societas/sim/crossings.h"

#include <algorithm>
#include <cmath>

#include "society_internal.h"

namespace societas {

namespace crossings {

double river_width_m(double flow_km3) {
    const double discharge = std::max(0.0, flow_km3) * 1e9 / (365.25 * 86400.0);  // m3/s
    return 6.0 * std::sqrt(discharge);
}

}  // namespace crossings

const char *crossing_name(CrossingKind k) {
    switch (k) {
        case CrossingKind::Ford: return "ford";
        case CrossingKind::Ferry: return "ferry";
        case CrossingKind::Bridge: return "bridge";
        default: return "raft crossing";
    }
}

void Bridge::save(ByteWriter &w) const {
    w.put(cell);
    w.put(group);
    w.put(people);
    w.put(years);
    w.put(record);
}

bool Bridge::load(ByteReader &r, int cells) {
    return r.get(cell) && cell >= 0 && cell < cells && r.get(group) && r.get(people) && detail::get_finite(r, years) &&
           r.get(record);
}

int river_bank(const Drainage &d, const HexGrid &grid, int cell, int neighbour) {
    if (cell < 0 || cell >= d.cells || !d.land[cell] || d.lake[cell] || !d.river(cell)) return 0;
    const int to = d.receiver[cell];
    if (to < 0) return 0;
    // The river's main stem comes in by the donor with the most flow; a source has no bank to cross.
    int main = -1;
    for (int i = d.donor_offsets[cell]; i < d.donor_offsets[cell + 1]; ++i) {
        const int from = d.donors[i];
        if (!d.river(from)) continue;
        if (main < 0 || d.flow_km3[from] > d.flow_km3[main] || (d.flow_km3[from] == d.flow_km3[main] && from < main)) main = from;
    }
    if (main < 0) return 0;
    // The grid lists neighbours counter-clockwise: those from the main stem round to the receiver are
    // on one hand of the course, the rest on the other.
    const int n = grid.neighbor_count(cell), begin = grid.neighbor_begin(cell);
    int at_main = -1, at_to = -1, at = -1;
    for (int i = 0; i < n; ++i) {
        const int k = grid.neighbor(begin + i);
        if (k == main) at_main = i;
        if (k == to) at_to = i;
        if (k == neighbour) at = i;
    }
    if (at < 0 || at_main < 0 || at_to < 0 || at == at_main || at == at_to) return 0;
    const int span = (at_to - at_main + n) % n;
    return (at - at_main + n) % n < span ? 1 : 2;
}

int river_crossing_cell(const Drainage &d, const HexGrid &grid, int u, int v) {
    if (u < 0 || v < 0 || u >= d.cells || v >= d.cells || !d.land[u] || !d.land[v]) return -1;
    if (d.river(v) && river_bank(d, grid, v, u) == 2) return v;
    if (d.river(u) && river_bank(d, grid, u, v) == 2) return u;
    return -1;
}

}  // namespace societas
