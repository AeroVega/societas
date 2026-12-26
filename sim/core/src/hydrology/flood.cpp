#include "societas/hydrology/flood.h"

#include <algorithm>
#include <cmath>
#include <queue>

#include "societas/util/parallel.h"
#include "societas/util/rng.h"

namespace societas {

namespace {

constexpr double kFillStepM = 0.01;  // the slope given to filled hollows, so they drain to their rim
// Water only strays among ways down nearly as steep as the steepest, so a valley or a cut channel is followed.
constexpr double kNearlySteepest = 0.5;

struct Item {
    double level;
    int32_t cell;
    bool operator>(const Item &o) const { return level > o.level || (level == o.level && cell > o.cell); }
};

}  // namespace

void flood_route(const HexGrid &g, const std::vector<float> &elev, const std::vector<uint8_t> &land, double sea,
                 FloodRoute &out) {
    const int n = g.cell_count();
    out.filled.assign(n, 0.0f);
    out.receiver.assign(n, -1);
    out.order.clear();
    out.order.reserve(n);
    std::vector<uint8_t> done(n, 0);
    std::vector<Item> store;
    store.reserve(n / 4);
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open({}, std::move(store));
    for (int c = 0; c < n; ++c) {
        if (land[c]) continue;
        done[c] = 1;
        out.filled[c] = static_cast<float>(sea);
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e)
            if (land[g.neighbor(e)]) {
                open.push({sea, c});
                break;
            }
    }
    while (!open.empty()) {
        const Item it = open.top();
        open.pop();
        if (land[it.cell]) out.order.push_back(it.cell);
        for (int e = g.neighbor_begin(it.cell); e < g.neighbor_end(it.cell); ++e) {
            const int k = g.neighbor(e);
            if (done[k]) continue;
            done[k] = 1;
            // A step that varies from cell to cell, so water on a flat finds a wandering way out, not a ruled one.
            const double step = kFillStepM * (0.3 + 1.4 * static_cast<double>(hash64(static_cast<uint64_t>(k)) >> 40) * 0x1.0p-24);
            const double level = std::max<double>(elev[k], it.level + step);
            out.filled[k] = static_cast<float>(level);
            out.receiver[k] = it.cell;
            open.push({level, k});
        }
    }
    // Land never reached (no sea at all) keeps its own height and drains nowhere.
    for (int c = 0; c < n; ++c)
        if (!done[c]) out.filled[c] = elev[c];
}

void wander(const HexGrid &g, const std::vector<float> &elev, FloodRoute &route, uint64_t seed, double pull) {
    const std::vector<int32_t> first(route.receiver);
    parallel_for(g.cell_count(), 16, [&](int begin, int end) {
        for (int c = begin; c < end; ++c) {
            if (first[c] < 0 || route.filled[c] > elev[c]) continue;
            double steepest = 0.0;
            for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e)
                steepest = std::max(steepest, static_cast<double>(route.filled[c]) - route.filled[g.neighbor(e)]);
            double best = 0.0;
            for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
                const int k = g.neighbor(e);
                const double drop = static_cast<double>(route.filled[c]) - route.filled[k];
                if (!(drop > 0.0) || drop < kNearlySteepest * steepest) continue;
                const double open = static_cast<double>(hash64(static_cast<uint64_t>(k) + seed * 0x9E3779B97F4A7C15ull) >> 11) * 0x1.0p-53;
                const double draws = drop * std::exp(pull * (2.0 * open - 1.0));
                if (draws > best) {
                    best = draws;
                    route.receiver[c] = k;
                }
            }
        }
    });
}

}  // namespace societas
