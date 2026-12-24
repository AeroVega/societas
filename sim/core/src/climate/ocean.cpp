#include "societas/climate/ocean.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <mutex>

#include "societas/util/check.h"
#include "societas/util/half.h"
#include "societas/util/parallel.h"
#include "societas/util/vec3.h"

namespace societas {

// --- The solver ------------------------------------------------------------------------

namespace {

// The nearest cell one level up, for every cell of a level: how the solver's
// rows gather into coarser ones. The same for every planet, so built once.
const std::vector<int32_t> &parents_of(int level) {
    static std::array<std::vector<int32_t>, HexGrid::kMaxLevel + 1> tables;
    static std::mutex guard;
    std::lock_guard<std::mutex> lock(guard);
    std::vector<int32_t> &t = tables[static_cast<size_t>(level)];
    if (t.empty()) {
        const auto fine = HexGrid::get(level), coarse = HexGrid::get(level - 1);
        t.resize(fine->cell_count());
        for (int c = 0; c < fine->cell_count(); ++c) t[c] = coarse->cell_at(fine->center(c));
    }
    return t;
}

struct Level {
    SparseMatrix a;
    std::vector<double> inv_diag;
    std::vector<int32_t> up;  // each row's row one level up
    std::vector<double> x, b, r;
};

void find_diagonal(Level &l) {
    l.inv_diag.assign(l.a.rows, 0.0);
    for (int i = 0; i < l.a.rows; ++i)
        for (int k = l.a.offsets[i]; k < l.a.offsets[i + 1]; ++k)
            if (l.a.cols[k] == i && std::fabs(l.a.vals[k]) > 1e-300) l.inv_diag[i] = 1.0 / l.a.vals[k];
}

// The rows gathered: a coarse row is the sum of its members' rows, with their
// columns gathered the same way.
SparseMatrix gather(const SparseMatrix &a, const std::vector<int32_t> &up, int rows) {
    SparseMatrix c;
    c.rows = rows;
    c.offsets.assign(rows + 1, 0);
    std::vector<int32_t> first(rows + 1, 0), members(a.rows);
    for (int i = 0; i < a.rows; ++i) ++first[up[i] + 1];
    for (int i = 0; i < rows; ++i) first[i + 1] += first[i];
    {
        std::vector<int32_t> fill(first.begin(), first.end() - 1);
        for (int i = 0; i < a.rows; ++i) members[fill[up[i]]++] = i;
    }
    std::vector<int32_t> at(rows, -1);
    c.cols.reserve(static_cast<size_t>(rows) * 8);
    c.vals.reserve(static_cast<size_t>(rows) * 8);
    for (int i = 0; i < rows; ++i) {
        const int32_t begin = static_cast<int32_t>(c.cols.size());
        for (int m = first[i]; m < first[i + 1]; ++m) {
            const int row = members[m];
            for (int k = a.offsets[row]; k < a.offsets[row + 1]; ++k) {
                const int32_t col = up[a.cols[k]];
                if (at[col] < begin) {
                    at[col] = static_cast<int32_t>(c.cols.size());
                    c.cols.push_back(col);
                    c.vals.push_back(a.vals[k]);
                } else {
                    c.vals[at[col]] += a.vals[k];
                }
            }
        }
        c.offsets[i + 1] = static_cast<int32_t>(c.cols.size());
    }
    return c;
}

void multiply(const SparseMatrix &a, const std::vector<double> &x, std::vector<double> &y) {
    parallel_for(a.rows, parallel_threads(), [&](int b, int e) {
        for (int i = b; i < e; ++i) {
            double s = 0.0;
            for (int k = a.offsets[i]; k < a.offsets[i + 1]; ++k) s += a.vals[k] * x[a.cols[k]];
            y[i] = s;
        }
    }, 8192);
}

void sweep(const Level &l, std::vector<double> &x, const std::vector<double> &b, bool forward) {
    const SparseMatrix &a = l.a;
    for (int n = 0; n < a.rows; ++n) {
        const int i = forward ? n : a.rows - 1 - n;
        double s = b[i];
        for (int k = a.offsets[i]; k < a.offsets[i + 1]; ++k) s -= a.vals[k] * x[a.cols[k]];
        x[i] += s * l.inv_diag[i];
    }
}

void cycle(std::vector<Level> &levels, size_t at) {
    Level &l = levels[at];
    std::fill(l.x.begin(), l.x.end(), 0.0);
    if (at + 1 == levels.size()) {
        for (int k = 0; k < 24; ++k) {
            sweep(l, l.x, l.b, true);
            sweep(l, l.x, l.b, false);
        }
        return;
    }
    sweep(l, l.x, l.b, true);
    // The coarser levels are a quarter the size each, so visiting them twice
    // costs little, and gathering rows whole needs it.
    const int visits = at == 0 ? 1 : 2;
    for (int v = 0; v < visits; ++v) {
        multiply(l.a, l.x, l.r);
        Level &up = levels[at + 1];
        std::fill(up.b.begin(), up.b.end(), 0.0);
        for (int i = 0; i < l.a.rows; ++i) up.b[l.up[i]] += l.b[i] - l.r[i];
        cycle(levels, at + 1);
        // Whole-row gathering makes the coarse system too stiff: reach a bit farther.
        constexpr double kReach = 1.5;
        for (int i = 0; i < l.a.rows; ++i) l.x[i] += kReach * up.x[l.up[i]];
        sweep(l, l.x, l.b, false);
    }
}

double dot_of(const std::vector<double> &a, const std::vector<double> &b) {
    double s = 0.0;
    for (size_t i = 0; i < a.size(); ++i) s += a[i] * b[i];
    return s;
}

}  // namespace

int solve_sparse(const SparseMatrix &a, const std::vector<double> &b, std::vector<double> &x, int level,
                 const std::vector<int32_t> &cells, double tolerance, int max_iterations, double *residual) {
    const int n = a.rows;
    x.assign(n, 0.0);
    if (residual) *residual = 0.0;
    const double b_norm = std::sqrt(dot_of(b, b));
    if (n == 0 || b_norm <= 0.0) return 0;

    std::vector<Level> levels(1);
    levels[0].a = a;
    std::vector<int32_t> cell(cells);
    for (int lv = level; lv > 1 && levels.back().a.rows > 60; --lv) {
        const std::vector<int32_t> &parent = parents_of(lv);
        Level &l = levels.back();
        std::vector<int32_t> row_of(HexGrid::cell_count_for_level(lv - 1), -1), next_cell;
        l.up.resize(l.a.rows);
        for (int i = 0; i < l.a.rows; ++i) {
            if (cell[i] < 0) {
                l.up[i] = static_cast<int32_t>(next_cell.size());
                next_cell.push_back(-1);
                continue;
            }
            int32_t &row = row_of[parent[cell[i]]];
            if (row < 0) {
                row = static_cast<int32_t>(next_cell.size());
                next_cell.push_back(parent[cell[i]]);
            }
            l.up[i] = row;
        }
        Level up;
        up.a = gather(l.a, l.up, static_cast<int>(next_cell.size()));
        levels.push_back(std::move(up));
        cell = std::move(next_cell);
    }
    for (Level &l : levels) {
        find_diagonal(l);
        l.x.assign(l.a.rows, 0.0);
        l.b.assign(l.a.rows, 0.0);
        l.r.assign(l.a.rows, 0.0);
    }
    auto precondition = [&](const std::vector<double> &in, std::vector<double> &out) {
        levels[0].b = in;
        cycle(levels, 0);
        out = levels[0].x;
    };

    // BiCGStab, preconditioned from the right.
    std::vector<double> r(b), r0(b), p(n, 0.0), v(n, 0.0), s(n), t(n), ph(n), sh(n);
    double rho = 1.0, alpha = 1.0, omega = 1.0;
    int it = 0;
    double r_norm = b_norm;
    for (; it < max_iterations && r_norm > tolerance * b_norm; ++it) {
        const double rho1 = dot_of(r0, r);
        if (std::fabs(rho1) < 1e-300) break;
        const double beta = rho1 / rho * alpha / omega;
        for (int i = 0; i < n; ++i) p[i] = r[i] + beta * (p[i] - omega * v[i]);
        precondition(p, ph);
        multiply(a, ph, v);
        const double r0v = dot_of(r0, v);
        if (std::fabs(r0v) < 1e-300) break;
        alpha = rho1 / r0v;
        for (int i = 0; i < n; ++i) s[i] = r[i] - alpha * v[i];
        precondition(s, sh);
        multiply(a, sh, t);
        const double tt = dot_of(t, t);
        omega = tt > 0.0 ? dot_of(t, s) / tt : 0.0;
        for (int i = 0; i < n; ++i) {
            x[i] += alpha * ph[i] + omega * sh[i];
            r[i] = s[i] - omega * t[i];
        }
        r_norm = std::sqrt(dot_of(r, r));
        rho = rho1;
        if (omega == 0.0) {
            ++it;
            break;
        }
    }
    if (residual) *residual = r_norm / b_norm;
    return it;
}

// --- The sea ------------------------------------------------------------------------------

namespace {

int find_root(std::vector<int32_t> &p, int c) {
    int r = c;
    while (p[r] != r) r = p[r];
    while (p[c] != r) {
        const int next = p[c];
        p[c] = r;
        c = next;
    }
    return r;
}

double soft_limit(double v, double limit) { return limit * std::tanh(v / limit); }

// The land as the sea meets it.
struct Landmasses {
    std::vector<int32_t> mass;      // fine: each land cell's landmass (-1: sea)
    int fine_masses = 0;
    std::vector<uint8_t> wet;       // coarse: 1 where the solution has sea
    std::vector<int32_t> dry_mass;  // coarse: a dry cell's landmass, by its fine number
    std::vector<float> drag;        // coarse: the floor's and the banks' drag, 1 in the open deep
};

Landmasses read_landmasses(const GridMapping &map, const std::vector<float> &elev, double sea, const OceanTuning &tu) {
    const HexGrid &fg = map.fine();
    const int n = map.coarse().cell_count(), nf = fg.cell_count(), threads = parallel_threads();
    Landmasses l;
    // Landmasses, on the fine grid: a strait or a land bridge one fine cell
    // wide decides what is one landmass and what is two.
    std::vector<int32_t> &mass = l.mass;
    int &fine_masses = l.fine_masses;
    mass.assign(nf, -1);
    {
        std::vector<int32_t> root(nf);
        for (int f = 0; f < nf; ++f) root[f] = f;
        for (int f = 0; f < nf; ++f) {
            if (!(elev[f] > sea)) continue;
            for (int e = fg.neighbor_begin(f); e < fg.neighbor_end(f); ++e) {
                const int g = fg.neighbor(e);
                if (g < f || !(elev[g] > sea)) continue;
                const int a = find_root(root, f), b = find_root(root, g);
                if (a != b) root[std::max(a, b)] = std::min(a, b);
            }
        }
        for (int f = 0; f < nf; ++f) {
            if (!(elev[f] > sea)) continue;
            const int r = find_root(root, f);
            if (mass[r] < 0) mass[r] = fine_masses++;
            mass[f] = mass[r];
        }
    }

    // Coarse cells: sea or land, whose land, and how much the floor and the
    // banks drag. A cell where water passes between two landmasses counts as
    // sea even where land is most of it; one that a land bridge cuts in two
    // counts as land even where water is.
    std::vector<float> &drag = l.drag;
    std::vector<int32_t> &dry_mass = l.dry_mass;
    drag.assign(n, 1.0f);
    dry_mass.assign(n, -1);
    l.wet.assign(n, 0);
    parallel_for(n, threads, [&](int b, int e) {
        std::vector<int32_t> cells, part;
        for (int c = b; c < e; ++c) {
            cells.clear();
            for (int k = map.child_begin(c); k < map.child_end(c); ++k) cells.push_back(map.child(k));
            const int m = static_cast<int>(cells.size());
            int land = 0, best = -1, best_count = 0, second_count = 0;
            double depth = 0.0;
            std::array<std::pair<int32_t, int32_t>, 8> found{};
            int kinds = 0;
            for (const int f : cells) {
                if (mass[f] < 0) {
                    depth += sea - elev[f];
                    continue;
                }
                ++land;
                int k = 0;
                while (k < kinds && found[k].first != mass[f]) ++k;
                if (k == kinds) {
                    if (kinds == static_cast<int>(found.size())) continue;
                    found[kinds++] = {mass[f], 0};
                }
                ++found[k].second;
            }
            for (int k = 0; k < kinds; ++k) {
                if (found[k].second > best_count) {
                    second_count = best_count;
                    best_count = found[k].second;
                    best = found[k].first;
                } else {
                    second_count = std::max(second_count, found[k].second);
                }
            }
            const int water = m - land;
            bool wet = 2 * land < m;
            if (!wet && water > 0 && second_count > 0) wet = true;  // a strait
            if (wet && 5 * land >= m && kinds >= 1) {
                // Is the water here in two pieces that the land keeps apart?
                part.assign(m, -1);
                int pieces = 0;
                for (int i = 0; i < m; ++i) {
                    if (mass[cells[i]] >= 0 || part[i] >= 0) continue;
                    std::array<int, 64> stack{};
                    int top = 0;
                    stack[top++] = i;
                    part[i] = pieces;
                    while (top > 0) {
                        const int at = stack[--top];
                        for (int ei = fg.neighbor_begin(cells[at]); ei < fg.neighbor_end(cells[at]); ++ei)
                            for (int j = 0; j < m; ++j)
                                if (cells[j] == fg.neighbor(ei) && part[j] < 0 && mass[cells[j]] < 0 && top < 64) {
                                    part[j] = pieces;
                                    stack[top++] = j;
                                }
                    }
                    ++pieces;
                }
                if (pieces > 1 && second_count == 0) wet = false;  // a land bridge
            }
            l.wet[c] = wet ? 1 : 0;
            if (!wet) {
                dry_mass[c] = best;
            } else {
                const double share = std::max(0.08, static_cast<double>(water) / m);
                const double d = water > 0 ? depth / water : 1000.0;
                drag[c] = static_cast<float>((1.0 + tu.shelf_depth_m / (std::max(0.0, d) + 25.0)) / (share * share));
            }
        }
    }, 256);
    return l;
}

// The flow at a cell from its stream function: along the contours, high on the right.
template <typename V>
void flow_at(const HexGrid &g, const V &value, int c, double radius_m, double &u, double &v) {
    double a11 = 0, a12 = 0, a22 = 0, b1 = 0, b2 = 0;
    for (int e = g.neighbor_begin(c); e < g.neighbor_end(c); ++e) {
        const double s = g.neighbor_distance(e) * radius_m;
        const double de = g.neighbor_dir_east(e) * s, dn = g.neighbor_dir_north(e) * s;
        const double d = static_cast<double>(value[g.neighbor(e)]) - value[c];
        a11 += de * de;
        a12 += de * dn;
        a22 += dn * dn;
        b1 += de * d;
        b2 += dn * d;
    }
    const double det = a11 * a22 - a12 * a12;
    u = v = 0.0;
    if (std::fabs(det) < 1e-9) return;
    v = (a22 * b1 - a12 * b2) / det;
    u = -(a11 * b2 - a12 * b1) / det;
}

// Radians the spin turns the wind's drift: none on a planet that hardly turns.
double drift_turn(double rotation_hours) { return 0.7 * std::clamp(1.0 - (rotation_hours - 24.0) / 400.0, 0.0, 1.0); }

// What is left of a flow that would run into land: only its part along the
// shore. `land(k)`: how much land the neighbour holds beyond the cell itself.
template <typename L>
void keep_off(const HexGrid &g, int c, const L &land, double &u, double &v) {
    double nx = 0.0, ny = 0.0;
    for (int k = g.neighbor_begin(c); k < g.neighbor_end(c); ++k) {
        const double d = land(g.neighbor(k));
        nx += d * g.neighbor_dir_east(k);
        ny += d * g.neighbor_dir_north(k);
    }
    const double l = std::hypot(nx, ny);
    if (l < 1e-3) return;
    const double into = (u * nx + v * ny) / l;
    if (into <= 0.0) return;
    u -= into * nx / l;
    v -= into * ny / l;
}

void solve_ocean_with(const GridMapping &map, const OceanInput &in, const Landmasses &l, OceanFlow &out,
                      const OceanTuning &tu) {
    const HexGrid &cg = map.coarse();
    const int n = cg.cell_count();
    const std::vector<float> &wu = *in.wind_east, &wv = *in.wind_north;
    const double radius_m = in.radius_km * 1000.0;
    const int threads = parallel_threads();

    out.stream.assign(n, 0.0f);
    out.landmass.assign(n, -1);
    out.heat.assign(n, 0.0f);
    out.landmasses = 0;
    out.iterations = 0;
    out.residual = 0.0;

    const std::vector<int32_t> &dry_mass = l.dry_mass;
    const std::vector<float> &drag = l.drag;
    const int fine_masses = l.fine_masses;
    out.wet = l.wet;
    int wet_cells = 0;
    for (int c = 0; c < n; ++c) wet_cells += out.wet[c];
    if (wet_cells == 0) return;

    // One unknown per sea cell, one per landmass that fills a coarse cell.
    std::vector<int32_t> dof(n, -1), dof_cell, mass_dof(fine_masses, -1);
    std::vector<double> mass_area;
    for (int c = 0; c < n; ++c)
        if (out.wet[c]) {
            dof[c] = static_cast<int32_t>(dof_cell.size());
            dof_cell.push_back(c);
        }
    const int first_mass = static_cast<int>(dof_cell.size());
    for (int c = 0; c < n; ++c) {
        if (out.wet[c]) continue;
        const int m = std::max(0, dry_mass[c]);
        if (mass_dof[m] < 0) {
            mass_dof[m] = static_cast<int32_t>(dof_cell.size());
            dof_cell.push_back(-1);
            mass_area.push_back(0.0);
        }
        dof[c] = mass_dof[m];
        out.landmass[c] = mass_dof[m] - first_mass;
        mass_area[out.landmass[c]] += cg.area(c);
    }
    out.landmasses = static_cast<int>(mass_area.size());
    const int unknowns = static_cast<int>(dof_cell.size());

    // The balance above, tested against each unknown's tent function over the
    // triangles that join cell centres. The pressure drops out, round islands
    // too, because its push along a closed coast adds up to nothing.
    const double spin = kTwoPi / (std::max(1.0, in.rotation_hours) * 3600.0);
    const double cell_m = std::sqrt(4.0 * kPi / n) * radius_m;
    // A western current no thinner than the grid can carry: its width is
    // drag / (change of the spin's turn with latitude).
    const double beta = 2.0 * spin / radius_m;
    const double base_drag = std::max(tu.drag_per_s, 0.85 * beta * cell_m);
    std::vector<Vec3> push(n);
    parallel_for(n, threads, [&](int b, int e) {
        for (int c = b; c < e; ++c) {
            const double speed = std::hypot(wu[c], wv[c]);
            const double k = tu.wind_push * speed / 36.0;  // the push grows with the square of the wind
            push[c] = cg.east(c) * (wu[c] * k) + cg.north(c) * (wv[c] * k);
        }
    }, 1024);
    // Node-level rows: the diagonal, then the neighbours in their order.
    const int entries = cg.total_neighbor_entries();
    std::vector<double> near(entries, 0.0), diag(n, 0.0), rhs(n, 0.0);
    parallel_for(n, threads, [&](int b, int e) {
        for (int c = b; c < e; ++c) {
            const int nb = cg.neighbor_begin(c), cnt = cg.neighbor_count(c);
            for (int k = 0; k < cnt; ++k) {
                // The triangle (c, neighbour k, neighbour k + 1), counter-clockwise.
                const int k1 = (k + 1) % cnt;
                const int p = cg.neighbor(nb + k), q = cg.neighbor(nb + k1);
                const Vec3 &pc = cg.center(c), &pp = cg.center(p), &pq = cg.center(q);
                const Vec3 ec = pq - pp, ep = pc - pq, eq = pp - pc;
                const Vec3 normal = cross(eq, pq - pc);
                const double twice = length(normal);
                const double turn = 2.0 * spin * (pc.z + pp.z + pq.z) / 3.0;
                const double d = base_drag * (drag[c] + drag[p] + drag[q]) / 3.0;
                const double quarter = d / (2.0 * twice);
                diag[c] += quarter * dot(ec, ec);
                near[nb + k] += quarter * dot(ec, ep) - 0.5 * turn;
                near[nb + k1] += quarter * dot(ec, eq) + 0.5 * turn;
                rhs[c] -= 0.5 * radius_m * dot((push[c] + push[p] + push[q]) / 3.0, ec);
            }
        }
    }, 1024);
    SparseMatrix a;
    a.rows = unknowns;
    a.offsets.assign(unknowns + 1, 0);
    std::vector<double> b(unknowns, 0.0);
    {
        // Rows of the sea cells, then of the landmasses (the sum of their cells' rows).
        std::vector<std::vector<int32_t>> members(out.landmasses);
        for (int c = 0; c < n; ++c)
            if (!out.wet[c]) members[out.landmass[c]].push_back(c);
        std::vector<int32_t> at(unknowns, -1);
        a.cols.reserve(static_cast<size_t>(wet_cells) * 7 + 4096);
        a.vals.reserve(a.cols.capacity());
        auto add_row = [&](int c, int32_t begin) {
            auto put = [&](int32_t col, double v) {
                if (at[col] < begin) {
                    at[col] = static_cast<int32_t>(a.cols.size());
                    a.cols.push_back(col);
                    a.vals.push_back(v);
                } else {
                    a.vals[at[col]] += v;
                }
            };
            put(dof[c], diag[c]);
            for (int k = cg.neighbor_begin(c); k < cg.neighbor_end(c); ++k) put(dof[cg.neighbor(k)], near[k]);
        };
        for (int i = 0; i < unknowns; ++i) {
            const int32_t begin = static_cast<int32_t>(a.cols.size());
            if (dof_cell[i] >= 0) {
                add_row(dof_cell[i], begin);
                b[i] = rhs[dof_cell[i]];
            } else {
                for (const int c : members[i - first_mass]) {
                    add_row(c, begin);
                    b[i] += rhs[c];
                }
            }
            a.offsets[i + 1] = static_cast<int32_t>(a.cols.size());
        }
    }
    std::vector<double> x;
    out.iterations = solve_sparse(a, b, x, cg.level(), dof_cell, 2e-4, 60, &out.residual);

    // Measured from the largest landmass.
    double zero = 0.0;
    if (out.landmasses > 0) {
        const int largest = static_cast<int>(std::max_element(mass_area.begin(), mass_area.end()) - mass_area.begin());
        zero = x[first_mass + largest];
    }
    std::vector<double> psi(n);
    for (int c = 0; c < n; ++c) {
        psi[c] = x[dof[c]] - zero;
        out.stream[c] = static_cast<float>(psi[c]);
    }

    // --- Warmth ---
    // Water leaves with the warmth of where it was and gives it up on the way:
    // u . grad(T) = (rest - T) / carry. What it gives up is the heat it brings.
    std::vector<double> rest(n, 0.0), warm(n, 0.0);
    double sun_mean = 0.0, area = 0.0;
    for (int c = 0; c < n; ++c) {
        sun_mean += cg.area(c) * (*in.annual_sun)[c];
        area += cg.area(c);
    }
    sun_mean /= area;
    parallel_for(n, threads, [&](int bb, int e) {
        for (int c = bb; c < e; ++c) {
            rest[c] = tu.kelvin_per_wm2 * ((*in.annual_sun)[c] - sun_mean);
            if (!out.wet[c]) continue;
            // Wind that draws the surface water off a coast brings up the cold deep.
            double du, dv, off = 0.0, land = 0.0;
            // The whole wind-driven layer moves at a right angle to the wind.
            const double side = cg.latitude(c) >= 0.0 ? 1.0 : -1.0;
            const double away = std::min(1.0, std::fabs(std::sin(cg.latitude(c))) * 8.0) * (drift_turn(in.rotation_hours) / 0.7);
            du = wv[c] * side * away;
            dv = -wu[c] * side * away;
            for (int k = cg.neighbor_begin(c); k < cg.neighbor_end(c); ++k) {
                if (out.wet[cg.neighbor(k)]) continue;
                off -= du * cg.neighbor_dir_east(k) + dv * cg.neighbor_dir_north(k);
                land += 1.0;
            }
            if (land > 0.0) rest[c] -= tu.upwelling_k * std::clamp(off / land / 5.0, 0.0, 1.0);
        }
    }, 1024);
    warm = rest;
    {
        const double fade = 1.0 / (tu.carry_days * 86400.0);
        const double r2 = radius_m * radius_m;
        std::vector<double> inflow(entries, 0.0), total(n, 0.0);
        auto corner = [&](int entry) {
            const int *three = cg.corner_cells(cg.cell_corner(entry));
            double s = 0.0, dry = 0.0;
            int lands = 0;
            for (int i = 0; i < 3; ++i) {
                s += psi[three[i]];
                if (!out.wet[three[i]]) {
                    dry += psi[three[i]];
                    ++lands;
                }
            }
            return lands > 0 ? dry / lands : s / 3.0;  // no water through a coast
        };
        parallel_for(n, threads, [&](int bb, int e) {
            for (int c = bb; c < e; ++c) {
                if (!out.wet[c]) continue;
                const int nb = cg.neighbor_begin(c), cnt = cg.neighbor_count(c);
                double sum = 0.0;
                for (int k = 0; k < cnt; ++k) {
                    if (!out.wet[cg.neighbor(nb + k)]) continue;
                    // Water out through this side: from the right-hand corner to the left.
                    const double outward = corner(nb + (k + cnt - 1) % cnt) - corner(nb + k);
                    const double rate = std::max(0.0, -outward) / (cg.area(c) * r2);
                    // Eddies mix neighbours a little.
                    const double mix = 600.0 / (cell_m * cell_m);
                    inflow[nb + k] = rate + mix;
                    sum += rate + mix;
                }
                total[c] = sum + fade;
            }
        }, 512);
        for (int pass = 0; pass < 24; ++pass) {
            double change = 0.0;
            for (int i = 0; i < first_mass; ++i) {
                const int c = dof_cell[pass % 2 == 0 ? i : first_mass - 1 - i];
                double s = fade * rest[c];
                for (int k = cg.neighbor_begin(c); k < cg.neighbor_end(c); ++k)
                    if (inflow[k] > 0.0) s += inflow[k] * warm[cg.neighbor(k)];
                const double next = s / total[c];
                change = std::max(change, std::fabs(next - warm[c]));
                warm[c] = next;
            }
            if (change < 0.01) break;
        }
        double sum = 0.0, wet_area = 0.0;
        for (int i = 0; i < first_mass; ++i) {
            const int c = dof_cell[i];
            const double base = tu.kelvin_per_wm2 * ((*in.annual_sun)[c] - sun_mean);
            const double h = soft_limit(tu.heat_wm2_per_k * (warm[c] - base), tu.heat_limit_wm2);
            out.heat[c] = static_cast<float>(h);
            sum += h * cg.area(c);
            wet_area += cg.area(c);
        }
        // Moving heat about makes none.
        const float mean = static_cast<float>(sum / wet_area);
        for (int i = 0; i < first_mass; ++i) out.heat[dof_cell[i]] -= mean;
    }
}

void show_ocean_with(const GridMapping &map, const OceanInput &in, const std::vector<float> &land_share,
                     const Landmasses &l, OceanFlow &out, const OceanTuning &tu) {
    const HexGrid &cg = map.coarse();
    const HexGrid &fg = map.fine();
    const int n = cg.cell_count(), nf = fg.cell_count(), threads = parallel_threads();
    out.east.assign(n, 0.0f);
    out.north.assign(n, 0.0f);
    out.fine_east.assign(nf, 0.0f);
    out.fine_north.assign(nf, 0.0f);
    if (static_cast<int>(out.stream.size()) != n) return;
    SOCIETAS_CHECK(in.elevation && static_cast<int>(in.elevation->size()) == nf, "ocean: elevation size mismatch");
    const std::vector<float> &wu = *in.wind_east, &wv = *in.wind_north, &psi = out.stream;
    const double radius_m = in.radius_km * 1000.0;
    const std::vector<int32_t> &mass = l.mass;
    const int fine_masses = l.fine_masses;
    out.wet = l.wet;
    // The surface water the wind drags along, turned by the spin.
    const double turned = drift_turn(in.rotation_hours);
    auto drift_at = [&](double lat, double u, double v, double &du, double &dv) {
        const double t = -turned * std::tanh(std::sin(lat) * 6.0);  // right of the wind in the north
        du = tu.drift_share * (u * std::cos(t) - v * std::sin(t));
        dv = tu.drift_share * (u * std::sin(t) + v * std::cos(t));
    };
    parallel_for(n, threads, [&](int bb, int e) {
        for (int c = bb; c < e; ++c) {
            if (!out.wet[c]) continue;
            double u, v, du, dv;
            flow_at(cg, psi, c, radius_m, u, v);
            drift_at(cg.latitude(c), wu[c], wv[c], du, dv);
            double open = 0.0;
            for (int k = cg.neighbor_begin(c); k < cg.neighbor_end(c); ++k) open += out.wet[cg.neighbor(k)];
            open /= cg.neighbor_count(c);
            u += du * open * open;
            v += dv * open * open;
            keep_off(cg, c, [&](int k) { return land_share[k] - land_share[c]; }, u, v);
            const double speed = std::hypot(u, v);
            const double k = speed > 1e-9 ? soft_limit(speed, tu.max_speed_ms) / speed : 0.0;
            out.east[c] = static_cast<float>(u * k);
            out.north[c] = static_cast<float>(v * k);
        }
    }, 512);

    // --- The fine coast ---
    // The coarse solution read at the fine cells, corrected so that every
    // fine landmass holds one value: the correction is the landmass's value
    // less the coarse reading there, fading out over ~100 km of water. The
    // flow then runs along the coast as drawn, round every island.
    std::vector<float> fine_psi(nf), shore(nf, 0.0f);
    std::vector<uint8_t> band(nf, 0);
    {
        parallel_for(nf, threads, [&](int bb, int e) {
            for (int f = bb; f < e; ++f) fine_psi[f] = map.interpolate_at(psi.data(), f);
        });
        // Each landmass's own value, from the coarse cells it fills.
        std::vector<double> value_of(fine_masses, 0.0);
        std::vector<uint8_t> filled(fine_masses, 0);
        for (int c = 0; c < n; ++c)
            if (!l.wet[c] && l.dry_mass[c] >= 0) {
                value_of[l.dry_mass[c]] = psi[c];
                filled[l.dry_mass[c]] = 1;
            }
        // The islets no coarse cell shows take the mean of the reading over them.
        std::vector<double> sum(fine_masses, 0.0), count(fine_masses, 0.0);
        for (int f = 0; f < nf; ++f)
            if (mass[f] >= 0 && !filled[mass[f]]) {
                sum[mass[f]] += fine_psi[f];
                count[mass[f]] += 1.0;
            }
        std::vector<float> fix(nf, 0.0f);
        std::vector<int32_t> active, ring;
        parallel_for(nf, threads, [&](int bb, int e) {
            for (int f = bb; f < e; ++f) {
                if (mass[f] >= 0) {
                    const double value = filled[mass[f]] ? value_of[mass[f]] : sum[mass[f]] / count[mass[f]];
                    fix[f] = static_cast<float>(value - fine_psi[f]);
                    shore[f] = 1.0f;
                    continue;
                }
                for (int k = fg.neighbor_begin(f); k < fg.neighbor_end(f) && !band[f]; ++k)
                    band[f] = mass[fg.neighbor(k)] >= 0 ? 1 : 0;
            }
        });
        for (int f = 0; f < nf; ++f)
            if (band[f]) ring.push_back(f);
        active = ring;
        for (int step = 0; step < 7; ++step) {
            std::vector<int32_t> next;
            for (const int f : ring)
                for (int k = fg.neighbor_begin(f); k < fg.neighbor_end(f); ++k) {
                    const int g = fg.neighbor(k);
                    if (mass[g] < 0 && !band[g]) {
                        band[g] = 1;
                        next.push_back(g);
                    }
                }
            active.insert(active.end(), next.begin(), next.end());
            ring = std::move(next);
        }
        std::sort(active.begin(), active.end());
        const double fine_cell = std::sqrt(4.0 * kPi / nf) * radius_m;
        const double reach = 9.0e4 / fine_cell;  // in cells
        const float hold = static_cast<float>(4.0 / (reach * reach));
        std::vector<float> next_fix(active.size()), next_shore(active.size());
        for (int pass = 0; pass < 14; ++pass) {
            parallel_for(static_cast<int>(active.size()), threads, [&](int bb, int e) {
                for (int i = bb; i < e; ++i) {
                    const int f = active[i];
                    float s = 0.0f, sh = 0.0f;
                    for (int k = fg.neighbor_begin(f); k < fg.neighbor_end(f); ++k) {
                        s += fix[fg.neighbor(k)];
                        sh += shore[fg.neighbor(k)];
                    }
                    const float w = 1.0f / (static_cast<float>(fg.neighbor_count(f)) + hold);
                    next_fix[i] = s * w;
                    next_shore[i] = sh * w;
                }
            }, 2048);
            parallel_for(static_cast<int>(active.size()), threads, [&](int bb, int e) {
                for (int i = bb; i < e; ++i) {
                    fix[active[i]] = next_fix[i];
                    shore[active[i]] = next_shore[i];
                }
            }, 4096);
        }
        parallel_for(nf, threads, [&](int bb, int e) {
            for (int f = bb; f < e; ++f) fine_psi[f] += fix[f];
        });
    }
    parallel_for(nf, threads, [&](int bb, int e) {
        for (int f = bb; f < e; ++f) {
            if (mass[f] >= 0) continue;
            double u, v, du, dv;
            flow_at(fg, fine_psi, f, radius_m, u, v);
            const double we = map.interpolate_at(wu.data(), f), wn = map.interpolate_at(wv.data(), f);
            drift_at(fg.latitude(f), we, wn, du, dv);
            const double open = std::clamp(1.0 - shore[f], 0.0, 1.0);
            u += du * open;
            v += dv * open;
            if (shore[f] > 0.0f) keep_off(fg, f, [&](int k) { return mass[k] >= 0 ? 1.0 : 0.0; }, u, v);
            const double speed = std::hypot(u, v);
            const double k = speed > 1e-9 ? soft_limit(speed, tu.max_speed_ms) / speed : 0.0;
            out.fine_east[f] = static_cast<float>(u * k);
            out.fine_north[f] = static_cast<float>(v * k);
        }
    });
}

}  // namespace

void solve_ocean(const GridMapping &map, const OceanInput &in, OceanFlow &out, const OceanTuning &tu) {
    const int nf = map.fine().cell_count();
    SOCIETAS_CHECK(in.elevation && static_cast<int>(in.elevation->size()) == nf, "ocean: elevation size mismatch");
    SOCIETAS_CHECK(in.wind_east && in.wind_north && in.annual_sun, "ocean: winds and sunlight needed");
    const Landmasses l = read_landmasses(map, *in.elevation, in.sea_level_m, tu);
    solve_ocean_with(map, in, l, out, tu);
}

void show_ocean(const GridMapping &map, const OceanInput &in, const std::vector<float> &land_share, OceanFlow &out,
                const OceanTuning &tu) {
    const int n = map.coarse().cell_count(), nf = map.fine().cell_count();
    if (static_cast<int>(out.stream.size()) != n) {
        out.east.assign(n, 0.0f);
        out.north.assign(n, 0.0f);
        out.fine_east.assign(nf, 0.0f);
        out.fine_north.assign(nf, 0.0f);
        return;
    }
    SOCIETAS_CHECK(in.elevation && static_cast<int>(in.elevation->size()) == nf, "ocean: elevation size mismatch");
    const Landmasses l = read_landmasses(map, *in.elevation, in.sea_level_m, tu);
    show_ocean_with(map, in, land_share, l, out, tu);
}

void solve_and_show_ocean(const GridMapping &map, const OceanInput &in, const std::vector<float> &land_share,
                          OceanFlow &out, bool quantize_heat, const OceanTuning &tu) {
    const int nf = map.fine().cell_count();
    SOCIETAS_CHECK(in.elevation && static_cast<int>(in.elevation->size()) == nf, "ocean: elevation size mismatch");
    SOCIETAS_CHECK(in.wind_east && in.wind_north && in.annual_sun, "ocean: winds and sunlight needed");
    const Landmasses l = read_landmasses(map, *in.elevation, in.sea_level_m, tu);
    solve_ocean_with(map, in, l, out, tu);
    if (quantize_heat) {
        for (float &h : out.heat) h = half_to_float(float_to_half(h));
    }
    show_ocean_with(map, in, land_share, l, out, tu);
}

}  // namespace societas
