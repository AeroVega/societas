#pragma once
#include "societas/sim/people.h"

#include <algorithm>

namespace societas::detail {

// Consumption draws down local and imported goods in the same proportion.
inline void sync_imported_shrink(Group &g, int k, double old_stock) {
    if (old_stock <= 1e-12 || g.econ.stock[k] <= 0.0) {
        g.econ.flow.imported_stock[k] = 0.0;
        return;
    }
    if (g.econ.stock[k] < old_stock) {
        g.econ.flow.imported_stock[k] =
            std::clamp(g.econ.flow.imported_stock[k] * (g.econ.stock[k] / old_stock), 0.0, g.econ.stock[k]);
    }
}

inline void consume_stock(Group &g, int k, double amount) {
    const double before = g.econ.stock[k];
    g.econ.stock[k] = std::max(0.0, before - amount);
    sync_imported_shrink(g, k, before);
}

// Gifts and splits carry the original provenance. Trade arrivals separately
// become imports regardless of their provenance at the sending end.
inline void transfer_share(Group &from, Group &to, int k, double share) {
    const double t = from.econ.stock[k] * share;
    const double t_imp = std::min(t, from.econ.flow.imported_stock[k] * share);
    from.econ.stock[k] -= t;
    from.econ.flow.imported_stock[k] = std::clamp(from.econ.flow.imported_stock[k] - t_imp, 0.0, from.econ.stock[k]);
    from.econ.year.other[k] -= t;
    to.econ.stock[k] += t;
    to.econ.flow.imported_stock[k] = std::min(to.econ.stock[k], to.econ.flow.imported_stock[k] + t_imp);
    to.econ.year.other[k] += t;
}

}  // namespace societas::detail
