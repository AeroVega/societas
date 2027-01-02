#include "societas/sim/river_beds.h"

#include <algorithm>
#include <cstddef>

namespace societas::river_beds {

namespace {
constexpr double kFree = 1e9;
constexpr double kEaseMPerKm = 12.0;  // how steeply a reach comes down to one that was cut lower than it
}  // namespace

void settle(std::vector<Reach> &reaches, const std::vector<float> &lake_bed_m) {
    const size_t cells = lake_bed_m.size();
    std::vector<int32_t> next(cells, -1), waiting(cells, 0), order;
    for (size_t i = 0; i < reaches.size(); ++i) {
        next[static_cast<size_t>(reaches[i].from)] = static_cast<int32_t>(i);
        ++waiting[static_cast<size_t>(reaches[i].to)];
    }
    order.reserve(reaches.size());
    std::vector<uint8_t> taken(reaches.size(), 0);
    const auto take = [&](int32_t i) {
        if (i < 0 || taken[static_cast<size_t>(i)]) return;
        taken[static_cast<size_t>(i)] = 1;
        order.push_back(i);
    };
    for (size_t i = 0; i < reaches.size(); ++i)
        if (waiting[static_cast<size_t>(reaches[i].from)] == 0) take(static_cast<int32_t>(i));
    for (size_t k = 0; k < order.size(); ++k) {
        const size_t to = static_cast<size_t>(reaches[static_cast<size_t>(order[k])].to);
        if (--waiting[to] == 0) take(next[to]);
    }

    // The lake each cell's water comes to next holds it up.
    std::vector<double> held(cells, 0.0), come(cells, kFree), leave(cells, kFree);
    for (size_t k = order.size(); k > 0; --k) {
        const Reach &r = reaches[static_cast<size_t>(order[k - 1])];
        const size_t to = static_cast<size_t>(r.to);
        if (r.sunk) continue;
        double &at_source = held[static_cast<size_t>(r.from)];
        at_source = lake_bed_m[to] >= 0.0f ? lake_bed_m[to] : held[to];
        for (const double wades : r.least_m) at_source = std::max(at_source, wades);
    }
    // Down from the sources: never higher than the country can carry it, nor than it has already been.
    for (const int32_t i : order) {
        Reach &r = reaches[static_cast<size_t>(i)];
        const size_t from = static_cast<size_t>(r.from), to = static_cast<size_t>(r.to);
        double bed = lake_bed_m[from] >= 0.0f ? kFree : come[from];
        // (down to where it leaves the last water on its way it is held level with that, and beyond only by what comes after)
        std::vector<double> least(r.bed_m.size(), r.sunk ? 0.0 : lake_bed_m[to] >= 0.0f ? lake_bed_m[to] : held[to]);
        for (size_t p = std::min(least.size(), r.least_m.size()); p-- > 0;)
            least[p] = std::max(r.least_m[p], p + 1 < least.size() ? std::max(least[p], least[p + 1]) : least[p]);
        if (r.fall_m > 0.0 && !r.bed_m.empty()) {
            // It cannot fall further than it stands over the water it comes to.
            const double has = std::min({bed, r.bed_m.front(), r.most_m.front()}) - least.back();
            if (r.fall_m > has) r.fall_m = has > 6.0 ? has : 0.0;
        }
        for (size_t p = 0; p < r.bed_m.size(); ++p) {
            const double fallen = r.fall_m > 0.0 && r.km[p] > r.fall_km ? r.fall_m : 0.0;
            bed = std::min(bed, std::min(r.bed_m[p], r.most_m[p] + fallen));
            r.bed_m[p] = std::max(bed, least[p] + fallen);
        }
        // (held up below its waterfall, it is held up above it too)
        for (size_t p = r.bed_m.size(); p-- > 1;) r.bed_m[p - 1] = std::max(r.bed_m[p - 1], r.bed_m[p]);
        if (r.bed_m.empty()) continue;
        leave[from] = r.bed_m.front();
        if (!r.sunk) come[to] = std::min(come[to], r.bed_m.back() - r.fall_m);
    }
    // And each comes down to the one it runs into, where another stream has cut that lower.
    for (const int32_t i : order) {
        Reach &r = reaches[static_cast<size_t>(i)];
        const size_t to = static_cast<size_t>(r.to);
        if (r.bed_m.empty() || r.sunk || lake_bed_m[to] >= 0.0f || leave[to] >= r.bed_m.back() - r.fall_m) continue;
        for (size_t p = 0; p < r.bed_m.size(); ++p)
            r.bed_m[p] = std::min(r.bed_m[p], leave[to] + r.fall_m + kEaseMPerKm * (r.km.back() - r.km[p]));
    }
}

}  // namespace societas::river_beds
