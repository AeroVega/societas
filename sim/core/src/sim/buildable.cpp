#include "societas/sim/buildable.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace societas::buildable {

Footprint footprint(const TownGround &ground, double reach_m, double enough_m2) {
    Footprint out;
    const int n = std::max(1, static_cast<int>(reach_m / kGridM));
    const int side = 2 * n + 1;
    const auto at = [&](int i, int j) { return static_cast<size_t>(j + n) * side + static_cast<size_t>(i + n); };
    // Heights are asked for only where the search comes: a place on a plain looks at no more than it needs.
    std::vector<float> height(static_cast<size_t>(side) * side);
    std::vector<uint8_t> read(height.size(), 0), seen(height.size(), 0);
    const auto h = [&](int i, int j) {
        const size_t k = at(i, j);
        if (!read[k]) {
            read[k] = 1;
            height[k] = static_cast<float>(ground.height_m(i * kGridM, j * kGridM));
        }
        return static_cast<double>(height[k]);
    };
    constexpr double kCell = kGridM * kGridM;
    std::vector<std::pair<int, int>> ring{{0, 0}};
    seen[at(0, 0)] = 1;
    for (size_t k = 0; k < ring.size() && out.open_m2 < enough_m2; ++k) {
        const auto [i, j] = ring[k];
        out.looked_m2 += kCell;
        const double wet = ground.water_m(i * kGridM, j * kGridM);
        if (std::abs(i) < n && std::abs(j) < n && wet >= town_plan::kPlotDry) {
            const double gx = (h(i + 1, j) - h(i - 1, j)) / (2.0 * kGridM), gy = (h(i, j + 1) - h(i, j - 1)) / (2.0 * kGridM);
            if (std::hypot(gx, gy) <= kHomeGrade) {
                out.open_m2 += kCell;
                out.reach_m = std::max(out.reach_m, std::hypot(i, j) * kGridM);
            }
        }
        for (const auto &[di, dj] : {std::pair<int, int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
            const int a = i + di, b = j + dj;
            if (std::hypot(a, b) > n || seen[at(a, b)]) continue;
            if (ground.water_m(a * kGridM, b * kGridM) < town_plan::kStreetDry) continue;
            if (std::fabs(h(a, b) - h(i, j)) > kStreetGrade * kGridM) continue;
            seen[at(a, b)] = 1;
            ring.emplace_back(a, b);
        }
    }
    out.open_m2 = std::min(out.open_m2, enough_m2);
    return out;
}

WayGrade grade_of(const std::vector<double> &heights_m, double step_m) {
    WayGrade out;
    for (size_t i = 1; i < heights_m.size(); ++i) {
        const double grade = std::fabs(heights_m[i] - heights_m[i - 1]) / step_m;
        out.steepest = std::max(out.steepest, grade);
        if (grade > kRoadGrade) out.steep_m += step_m;
        if (grade > kRoadMostGrade) out.too_steep_m += step_m;
    }
    return out;
}

double uphill(const std::vector<double> &heights_m, int *at) {
    double lowest = 1e18, worst = 0.0;
    for (size_t i = 0; i < heights_m.size(); ++i) {
        lowest = std::min(lowest, heights_m[i]);
        if (heights_m[i] - lowest > worst) {
            worst = heights_m[i] - lowest;
            if (at) *at = static_cast<int>(i);
        }
    }
    return worst;
}

}  // namespace societas::buildable
