#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "societas/util/vec3.h"

namespace societas {

// Icosahedral hex-sphere on the unit sphere (technical design 2.1 to 2.3).
//
// Level L has subdivision frequency n = 2^L and 10 n^2 + 2 cells: every
// vertex of the subdivided icosahedron is a cell, 12 of them pentagons. Cells
// are Voronoi cells of their centers: each cell corner is the circumcenter of
// one triangle of the subdivision.
//
// Everything above this module sees cells only through this interface: dense
// ids 0..N-1, per-cell geometry, and neighbors in counter-clockwise order
// (seen from outside the sphere). Distances and areas are on the unit sphere
// (radians and steradians); multiply by the planet radius (squared) to get
// physical units, so one grid serves every planet size.
class HexGrid {
public:
    static constexpr int kMaxLevel = 9;

    // Builds the grid for a level (0..kMaxLevel). Deterministic.
    explicit HexGrid(int level);

    // Shared immutable grid for a level, built once per process and cached.
    static std::shared_ptr<const HexGrid> get(int level);

    int level() const { return level_; }
    int frequency() const { return n_; }
    int cell_count() const { return static_cast<int>(centers_.size()); }
    static int cell_count_for_level(int level) {
        const int n = 1 << level;
        return 10 * n * n + 2;
    }

    const Vec3 &center(int cell) const { return centers_[cell]; }
    // Radians. Latitude in [-pi/2, pi/2], longitude in (-pi, pi], east positive.
    float latitude(int cell) const { return lat_[cell]; }
    float longitude(int cell) const { return lon_[cell]; }
    // Steradians on the unit sphere. All areas sum to 4 pi.
    double area(int cell) const { return area_[cell]; }
    const std::vector<double> &areas() const { return area_; }

    // Neighbors in compressed rows: cell c owns entries
    // [neighbor_begin(c), neighbor_end(c)), counter-clockwise from outside.
    int neighbor_begin(int cell) const { return offsets_[cell]; }
    int neighbor_end(int cell) const { return offsets_[cell + 1]; }
    int neighbor_count(int cell) const { return offsets_[cell + 1] - offsets_[cell]; }
    bool is_pentagon(int cell) const { return neighbor_count(cell) == 5; }
    int neighbor(int entry) const { return neighbors_[entry]; }
    // Per neighbor entry: great-circle distance between centers (radians),
    // unit direction toward the neighbor in the cell's local east/north frame,
    // and length of the shared cell edge (radians).
    float neighbor_distance(int entry) const { return ndist_[entry]; }
    float neighbor_dir_east(int entry) const { return ndir_e_[entry]; }
    float neighbor_dir_north(int entry) const { return ndir_n_[entry]; }
    float edge_length(int entry) const { return edge_len_[entry]; }
    int total_neighbor_entries() const { return static_cast<int>(neighbors_.size()); }

    // Corners: corner entry k of cell c (same row layout as neighbors) lies
    // between neighbor k and neighbor k+1. Corners are shared by the three
    // cells around them and have global ids 0..corner_count()-1.
    int corner_count() const { return static_cast<int>(corners_.size()); }
    const Vec3 &corner(int corner_id) const { return corners_[corner_id]; }
    int cell_corner(int entry) const { return cell_corners_[entry]; }
    // The three cells that meet at a corner.
    const int *corner_cells(int corner_id) const { return &corner_cells_[3 * corner_id]; }

    // Local tangent frame at a cell: unit east and north vectors.
    Vec3 east(int cell) const;
    Vec3 north(int cell) const;

    // Cell whose center is nearest to the direction (need not be unit length).
    // Constant-time face lookup plus a short greedy walk.
    int cell_at(const Vec3 &direction) const;
    // Same result for nearby samples, starting the walk at the previous cell.
    int cell_near(const Vec3 &direction, int previous) const;
    // Fast inline path when `unit_dir` is already normalized.
    int cell_near_unit(const Vec3 &unit_dir, int previous) const {
        if (previous >= 0 && previous < static_cast<int>(centers_.size())) {
            int cell = previous;
            double cur = dot(unit_dir, centers_[cell]);
            for (int step = 0;; ++step) {
                int next = cell;
                const int end = offsets_[cell + 1];
                for (int k = offsets_[cell]; k < end; ++k) {
                    const int n = neighbors_[k];
                    const double dd = dot(unit_dir, centers_[n]);
                    if (dd == cur) return cell_at_unit(unit_dir);
                    if (dd > cur) { cur = dd; next = n; }
                }
                if (next == cell) return cell;
                if (step >= 3) return cell_at_unit(unit_dir);
                cell = next;
            }
        }
        return cell_at_unit(unit_dir);
    }
    // Nearest cell by exhaustive search. For tests.
    int cell_at_brute_force(const Vec3 &direction) const;

    // FNV-1a hash of the geometry and topology, for determinism checks.
    uint64_t fingerprint() const;

private:
    void build();
    int cell_at_unit(const Vec3 &d) const;

    int level_;
    int n_;
    std::vector<Vec3> centers_;
    std::vector<float> lat_, lon_;
    std::vector<double> area_;
    std::vector<int> offsets_;
    std::vector<int> neighbors_;
    std::vector<float> ndist_, ndir_e_, ndir_n_, edge_len_;
    std::vector<Vec3> corners_;
    std::vector<int> cell_corners_;
    std::vector<int> corner_cells_;

    // Icosahedron faces used by cell_at.
    struct Face {
        int v[3];
        Vec3 a, b, c, normal, centroid;
    };
    std::vector<Face> faces_;
    std::vector<int> face_point_ids_;  // per face, (n+1)(n+2)/2 vertex ids
    int face_point_index(int i, int j) const;
};

}  // namespace societas
