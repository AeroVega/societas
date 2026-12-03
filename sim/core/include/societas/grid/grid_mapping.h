#pragma once
#include <memory>
#include <vector>

#include "societas/grid/hex_grid.h"

namespace societas {

// Links between a fine grid and a coarser grid (technical design 2.2: layers
// may run at different levels). Every fine cell has one parent, the coarse
// cell whose center is nearest; every coarse cell lists its children. For
// smooth upsampling each fine cell also has barycentric weights over the
// three coarse cells of the coarse triangle that contains it.
class GridMapping {
public:
    GridMapping(std::shared_ptr<const HexGrid> fine, std::shared_ptr<const HexGrid> coarse);

    const HexGrid &fine() const { return *fine_; }
    const HexGrid &coarse() const { return *coarse_; }

    int parent(int fine_cell) const { return parent_[fine_cell]; }
    int child_begin(int coarse_cell) const { return child_off_[coarse_cell]; }
    int child_end(int coarse_cell) const { return child_off_[coarse_cell + 1]; }
    int child(int entry) const { return children_[entry]; }

    // Interpolation: fine value = sum over k of weight(f, k) * coarse[interp_cell(f, k)].
    int interp_cell(int fine_cell, int k) const { return icell_[3 * fine_cell + k]; }
    float interp_weight(int fine_cell, int k) const { return iweight_[3 * fine_cell + k]; }

    // Area-weighted mean of a fine field over each coarse cell's children.
    void restrict_mean(const float *fine_values, float *coarse_out) const;
    // Smooth upsampling of a coarse field to the fine grid.
    void interpolate(const float *coarse_values, float *fine_out) const;
    float interpolate_at(const float *coarse_values, int fine_cell) const {
        const int *c = &icell_[3 * fine_cell];
        const float *w = &iweight_[3 * fine_cell];
        return w[0] * coarse_values[c[0]] + w[1] * coarse_values[c[1]] + w[2] * coarse_values[c[2]];
    }

private:
    std::shared_ptr<const HexGrid> fine_, coarse_;
    std::vector<int> parent_;
    std::vector<int> child_off_, children_;
    std::vector<int> icell_;
    std::vector<float> iweight_;
};

}  // namespace societas
