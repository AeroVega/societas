#include "societas/sim/process_preview.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>

#include "societas/planet/planet.h"
#include "societas/sim/planet_water.h"

namespace societas {

namespace {

constexpr size_t kMostCourses = 700;  // of cells drawn in view; fewer read, more make a mesh
constexpr int kMostLakeSpots = 10;
constexpr double kM3PerSKm3 = 1e9 / 3.156e7;  // a year's km3 as m3 a second

// Two figures, with thousands marked: 4,800 or 36.
std::string about(double v) {
    double unit = 1.0;
    while (v / unit >= 100.0) unit *= 10.0;
    std::string digits = std::to_string(static_cast<long long>(std::llround(v / unit) * static_cast<long long>(unit)));
    for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3) digits.insert(static_cast<size_t>(at), ",");
    return digits;
}

Drainage drain(const ProcessWorld &w) {
    return build_drainage(*w.grid, w.elevation, w.sea_m, w.temp_c, w.rain_mm, w.radius_km, with_guides(w.guides, w.elevation));
}

// The cells of the window, and what a course must gather there to be drawn.
struct Window {
    std::vector<int> cells;
    double cell_km2 = 0.0, least_km2 = 0.0, most_km2 = 0.0;
};

Window window_of(const ProcessWorld &w, const Drainage &d, const Vec3 &centre, double reach_km) {
    Window out;
    const HexGrid &g = *w.grid;
    out.cell_km2 = 4.0 * kPi * w.radius_km * w.radius_km / g.cell_count();
    const double nearest = std::cos(std::min(kPi, reach_km / w.radius_km));
    std::vector<float> areas;
    for (int c = 0; c < g.cell_count(); ++c) {
        if (dot(g.center(c), centre) < nearest) continue;
        out.cells.push_back(c);
        if (d.land[c] && !d.lake[c]) {
            areas.push_back(d.basin_km2[c]);
            out.most_km2 = std::max<double>(out.most_km2, d.basin_km2[c]);
        }
    }
    out.least_km2 = 2.0 * out.cell_km2;
    if (areas.size() > kMostCourses) {
        std::nth_element(areas.begin(), areas.begin() + kMostCourses, areas.end(), std::greater<float>());
        out.least_km2 = std::max<double>(out.least_km2, areas[kMostCourses]);
    }
    return out;
}

// The donor that brings the most water: the main stream a course is drawn from.
int main_donor(const Drainage &d, int c) {
    int best = -1;
    for (int i = d.donor_offsets[c]; i < d.donor_offsets[c + 1]; ++i) {
        const int k = d.donors[i];
        if (best < 0 || d.basin_km2[k] > d.basin_km2[best]) best = k;
    }
    return best;
}

Vec3 node_of(const ProcessWorld &w, const Drainage &d, const std::vector<uint8_t> &cut, int c) {
    if (!d.land[c] || d.lake[c]) return w.grid->center(c);
    return river_node(*w.grid, w.seed, c, main_donor(d, c), d.receiver[c], &w.elevation, cut[c] ? w.fine.get() : nullptr);
}

// Lines of the courses `kind_of` names (-1: not drawn), each run of one kind and size a single line.
void course_lines(const ProcessWorld &w, const Drainage &d, const Window &win, const std::function<int(int)> &kind_of,
                  std::vector<PreviewLine> &out) {
    const HexGrid &g = *w.grid;
    const std::vector<uint8_t> cut = cut_cells(w.guides, w.elevation);
    std::vector<int> key(static_cast<size_t>(g.cell_count()), -1);
    const double span = std::log(std::max(1.01, win.most_km2 / win.least_km2));
    for (int c : win.cells) {
        if (!d.land[c] || d.lake[c] || d.basin_km2[c] < win.least_km2) continue;
        const int kind = kind_of(c);
        if (kind < 0) continue;
        const int width = std::clamp(static_cast<int>(4.0 * std::log(d.basin_km2[c] / win.least_km2) / span), 0, 3);
        key[c] = kind * 4 + width;
    }
    std::vector<int> above(static_cast<size_t>(g.cell_count()), -1);  // the drawn cell whose line runs on into this one
    for (int c : win.cells) {
        const int r = key[c] >= 0 ? d.receiver[c] : -1;
        if (r >= 0 && key[r] >= 0 && (above[r] < 0 || d.basin_km2[c] > d.basin_km2[above[r]])) above[r] = c;
    }
    for (int c : win.cells) {
        if (key[c] < 0 || (above[c] >= 0 && key[above[c]] == key[c])) continue;
        PreviewLine line;
        line.kind = static_cast<PreviewLineKind>(key[c] / 4);
        line.width = key[c] % 4;
        line.points.push_back(node_of(w, d, cut, c));
        for (int x = c;;) {
            const int r = d.receiver[x];
            if (r < 0) {  // the sea: run on to the shore
                for (int e = g.neighbor_begin(x); e < g.neighbor_end(x); ++e)
                    if (!d.land[g.neighbor(e)]) {
                        line.points.push_back(normalize(g.center(x) * 0.4 + g.center(g.neighbor(e)) * 0.6));
                        break;
                    }
                break;
            }
            line.points.push_back(node_of(w, d, cut, r));
            if (key[r] != key[x] || above[r] != x) break;
            x = r;
        }
        if (line.points.size() > 1) out.push_back(std::move(line));
    }
}

// The divides between the basins in view: the sea's inlets and, within a great one, its main tributaries.
void divide_lines(const ProcessWorld &w, const Drainage &d, const Window &win, std::vector<PreviewLine> &out) {
    const HexGrid &g = *w.grid;
    const double large = std::max(20.0 * win.cell_km2, win.cell_km2 * static_cast<double>(win.cells.size()) / 45.0);
    std::vector<int32_t> label(static_cast<size_t>(g.cell_count()), -1);
    for (auto it = d.order.rbegin(); it != d.order.rend(); ++it) {  // the cell downstream comes first
        const int c = *it, r = d.receiver[c];
        if (r < 0)
            label[c] = d.basin_km2[c] >= large ? c : -1;
        else if (d.basin_km2[c] >= large && d.basin_km2[r] >= d.basin_km2[c] + large)
            label[c] = c;  // a great tributary joins the main stream here
        else
            label[c] = label[r];
    }
    // Edges between cells of two basins, as the corners of their hexes, then joined end to end.
    std::vector<Vec3> corners;
    std::map<uint64_t, int> corner_ids;
    auto corner = [&](int a, int b, int c) {
        int k[3] = {a, b, c};
        std::sort(k, k + 3);
        const uint64_t id = (static_cast<uint64_t>(k[0]) << 42) | (static_cast<uint64_t>(k[1]) << 21) | static_cast<uint64_t>(k[2]);
        auto [at, fresh] = corner_ids.emplace(id, static_cast<int>(corners.size()));
        if (fresh) corners.push_back(normalize(g.center(a) + g.center(b) + g.center(c)));
        return at->second;
    };
    std::vector<std::pair<int, int>> edges;
    for (int c : win.cells) {
        if (!d.land[c] || label[c] < 0) continue;
        for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
            const int n = g.neighbor(e);
            if (n < c || !d.land[n] || label[n] < 0 || label[n] == label[c]) continue;
            // A tributary's mouth is not a divide.
            if (d.receiver[c] == n || d.receiver[n] == c) continue;
            int ends[2], found = 0;
            for (int f = g.neighbor_begin(c); f < g.neighbor_end(c) && found < 2; ++f) {
                const int k = g.neighbor(f);
                for (int h = g.neighbor_begin(n); h < g.neighbor_end(n); ++h)
                    if (g.neighbor(h) == k) {
                        ends[found++] = corner(c, n, k);
                        break;
                    }
            }
            if (found == 2) edges.emplace_back(ends[0], ends[1]);
        }
    }
    std::vector<std::vector<int>> at_corner(corners.size());
    for (size_t i = 0; i < edges.size(); ++i) {
        at_corner[static_cast<size_t>(edges[i].first)].push_back(static_cast<int>(i));
        at_corner[static_cast<size_t>(edges[i].second)].push_back(static_cast<int>(i));
    }
    std::vector<uint8_t> used(edges.size(), 0);
    auto walk = [&](int start) {
        PreviewLine line;
        line.kind = PreviewLineKind::Divide;
        line.points.push_back(corners[static_cast<size_t>(start)]);
        for (int at = start;;) {
            int next = -1;
            for (int i : at_corner[static_cast<size_t>(at)])
                if (!used[static_cast<size_t>(i)]) {
                    next = i;
                    break;
                }
            if (next < 0) break;
            used[static_cast<size_t>(next)] = 1;
            at = edges[static_cast<size_t>(next)].first == at ? edges[static_cast<size_t>(next)].second
                                                              : edges[static_cast<size_t>(next)].first;
            line.points.push_back(corners[static_cast<size_t>(at)]);
            if (at_corner[static_cast<size_t>(at)].size() != 2) break;
        }
        if (line.points.size() > 1) out.push_back(std::move(line));
    };
    for (size_t v = 0; v < corners.size(); ++v)
        if (at_corner[v].size() != 2)
            for (size_t k = 0; k < at_corner[v].size(); ++k) walk(static_cast<int>(v));
    for (size_t v = 0; v < corners.size(); ++v) walk(static_cast<int>(v));  // the rings left over
}

void water_spots(const ProcessWorld &w, const Drainage &d, const Window &win, ProcessLayer &out) {
    std::vector<uint8_t> seen(d.water_bodies.size(), 0);
    std::vector<const WaterBody *> lakes;
    const double large = std::max(20.0 * win.cell_km2, win.cell_km2 * static_cast<double>(win.cells.size()) / 45.0);
    for (int c : win.cells) {
        if (d.lake_id[c] >= 0 && !seen[static_cast<size_t>(d.lake_id[c])]) {
            seen[static_cast<size_t>(d.lake_id[c])] = 1;
            lakes.push_back(&d.water_bodies[static_cast<size_t>(d.lake_id[c])]);
        }
        if (d.land[c] && d.receiver[c] < 0 && d.river(c) && d.basin_km2[c] >= large)
            out.spots.push_back({PreviewSpotKind::Mouth, w.grid->center(c), d.flow_km3[c] * kM3PerSKm3});
    }
    std::sort(lakes.begin(), lakes.end(), [](const WaterBody *a, const WaterBody *b) { return a->area_km2 > b->area_km2; });
    for (size_t i = 0; i < lakes.size() && i < kMostLakeSpots; ++i) {
        const WaterBody &lake = *lakes[i];
        if (lake.closed) {
            Vec3 middle{};
            for (int c : lake.cells) middle = middle + w.grid->center(c);
            out.spots.push_back({PreviewSpotKind::ClosedBasin, normalize(middle), lake.area_km2});
        } else if (lake.outlet_cell >= 0) {
            out.spots.push_back({PreviewSpotKind::LakeOutlet, w.grid->center(lake.outlet_cell), lake.outflow_km3 * kM3PerSKm3});
        }
    }
}

// What the water of the view amounts to.
void describe(const Drainage &d, const Window &win, ProcessLayer &out) {
    double flow = 0.0, gathers = 0.0;
    int open = 0, closed = 0;
    std::vector<uint8_t> seen(d.water_bodies.size(), 0);
    for (int c : win.cells) {
        if (d.land[c] && !d.lake[c] && d.flow_km3[c] > flow) {
            flow = d.flow_km3[c];
            gathers = d.basin_km2[c];
        }
        if (d.lake_id[c] >= 0 && !seen[static_cast<size_t>(d.lake_id[c])]) {
            seen[static_cast<size_t>(d.lake_id[c])] = 1;
            ++(d.water_bodies[static_cast<size_t>(d.lake_id[c])].closed ? closed : open);
        }
    }
    if (flow >= drainage::kRiverKm3)
        out.notes.push_back("The largest river in view carries about " + about(flow * kM3PerSKm3) + " m³ a second from " +
                            about(gathers) + " km² of country.");
    else
        out.notes.push_back("Too little rain gathers here to make a river. The thin lines show where water would run.");
    if (open + closed > 0) {
        std::string lakes = std::to_string(open) + (open == 1 ? " lake spills on" : " lakes spill on");
        if (closed > 0) lakes += "; " + std::to_string(closed) + (closed == 1 ? " keeps its water" : " keep their water");
        out.notes.push_back(lakes + ".");
    }
}

// What a forecast would change, in words.
void foretell(const ProcessWorld &now, const Drainage &before, const ProcessWorld &then, const Drainage &after,
              const std::vector<std::pair<int32_t, int32_t>> &course, const Window &win, ProcessLayer &out) {
    const HexGrid &g = *now.grid;
    std::vector<std::string> notes;
    if (!course.empty()) {
        double cut = 0.0, climb = 0.0, lowest = 1e30;
        int deepest = -1;
        size_t followed = 0;
        for (const auto &[from, to] : course) {
            if (after.receiver[from] == to) ++followed;
            for (int c : {from, to}) {
                const double depth = now.elevation[c] - then.elevation[c];
                if (depth > cut) {
                    cut = depth;
                    deepest = c;
                }
                lowest = std::min<double>(lowest, now.elevation[c]);
                climb = std::max(climb, now.elevation[c] - lowest);
            }
        }
        const int end = course.back().first;
        const double carries = after.flow_km3[end];
        if (followed < course.size())
            notes.push_back("Water would not follow the whole line: where it cannot be made to fall, it finds its own way.");
        if (carries >= drainage::kRiverKm3)
            notes.push_back("A river of about " + about(carries * kM3PerSKm3) + " m³ a second would run down your line.");
        else
            notes.push_back("Little rain gathers above this line: the bed would be dry most of the year.");
        if (climb > 30.0)
            notes.push_back("Your line crosses ground " + about(climb) + " m higher than the way behind it. The water can pass only through the cut.");
        if (cut > 60.0 && deepest >= 0) {
            notes.push_back("At its deepest the channel is cut " + about(cut) + " m into the land.");
            out.spots.push_back({PreviewSpotKind::Cut, g.center(deepest), cut});
        }
    }
    double gained = 0.0, lost = 0.0, lake_before = 0.0, lake_after = 0.0;
    for (int c : win.cells) {
        const bool was = before.land[c] && !before.lake[c] && before.river(c);
        const bool is = after.land[c] && !after.lake[c] && after.river(c);
        const bool moved = before.receiver[c] != after.receiver[c];
        const double km = std::sqrt(win.cell_km2 * 2.0 / std::sqrt(3.0));
        if (is && (!was || moved)) gained += km;
        if (was && (!is || moved)) lost += km;
        if (before.lake[c]) lake_before += win.cell_km2;
        if (after.lake[c]) lake_after += win.cell_km2;
    }
    if (gained + lost > 0.0)
        notes.push_back("About " + about(gained) + " km of river would be new and " + about(lost) + " km would go.");
    else if (course.empty())
        notes.push_back("No river in view would change its course.");
    if (lake_after > lake_before + win.cell_km2)
        notes.push_back("About " + about(lake_after - lake_before) + " km² of new lake would gather.");
    else if (lake_before > lake_after + win.cell_km2)
        notes.push_back("About " + about(lake_before - lake_after) + " km² of lake would drain away.");
    notes.push_back("The rain is taken as it falls today.");
    out.notes = std::move(notes);
}

}  // namespace

bool propose(const ProcessWorld &now, const PathOrder *path, const AreaOrder *area, ProcessWorld &then,
             std::vector<std::pair<int32_t, int32_t>> *course) {
    then = now;
    auto fine = std::make_shared<FineRelief>(now.fine ? *now.fine : FineRelief());
    const ReliefLimits limits = relief_limits(now.radius_km);
    if (course) course->clear();
    if (path) {
        PathOrder order = *path;
        if (!canonical_path(order, now.radius_km)) return false;
        order.seed = shape_seed(now.seed, now.next_id);
        std::vector<std::pair<int32_t, int32_t>> cut;
        shape_path(*now.grid, now.radius_km, then.elevation, *fine, order, now.sea_m, limits, &cut);
        follow_course(then.guides, cut);
        if (course) *course = std::move(cut);
    } else if (area) {
        AreaOrder order = *area;
        canonical_area(order);
        order.seed = shape_seed(now.seed, now.next_id);
        shape_area(*now.grid, now.radius_km, then.elevation, *fine, order, now.sea_m, limits);
    } else {
        return false;
    }
    then.fine = std::move(fine);
    return true;
}

ProcessLayer DrainageProcess::show(const ProcessWorld &now, const ProcessWorld *then,
                                   const std::vector<std::pair<int32_t, int32_t>> &course, const Vec3 &centre,
                                   double reach_km) const {
    ProcessLayer out;
    const Drainage before = drain(now);
    const Window win = window_of(now, before, centre, reach_km);
    const auto plain = [](const Drainage &d, int c) {
        return static_cast<int>(d.river(c) ? PreviewLineKind::River : PreviewLineKind::Stream);
    };
    if (!then) {
        divide_lines(now, before, win, out.lines);
        course_lines(now, before, win, [&](int c) { return plain(before, c); }, out.lines);
        water_spots(now, before, win, out);
        describe(before, win, out);
        return out;
    }
    out.forecast = true;
    const Drainage after = drain(*then);
    const auto changed = [&](int c) { return before.receiver[c] != after.receiver[c] || before.river(c) != after.river(c); };
    divide_lines(*then, after, win, out.lines);
    course_lines(*then, after, win, [&](int c) { return changed(c) ? -1 : plain(after, c); }, out.lines);
    course_lines(now, before, win,
                 [&](int c) {
                     return changed(c) && (before.river(c) || !after.river(c)) ? static_cast<int>(PreviewLineKind::Lost) : -1;
                 },
                 out.lines);
    course_lines(*then, after, win,
                 [&](int c) {
                     return changed(c) && (after.river(c) || !before.river(c)) ? static_cast<int>(PreviewLineKind::Gained) : -1;
                 },
                 out.lines);
    water_spots(*then, after, win, out);
    foretell(now, before, *then, after, course, win, out);
    return out;
}

}  // namespace societas
