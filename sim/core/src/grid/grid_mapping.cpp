#include "societas/grid/grid_mapping.h"

#include <algorithm>
#include <cmath>

namespace societas {

namespace {

// Barycentric weights of direction d in the flat triangle (a, b, c), via the
// intersection of the ray with the triangle's plane. Returns false if d lies
// outside (with a small tolerance).
bool barycentric(const Vec3 &d, const Vec3 &a, const Vec3 &b, const Vec3 &c, double w[3]) {
    const Vec3 n = cross(b - a, c - a);
    const double denom = dot(d, n);
    if (denom <= 0.0) return false;
    const Vec3 p = d * (dot(a, n) / denom);
    const double nn = dot(n, n);
    w[1] = dot(cross(p - a, c - a), n) / nn;
    w[2] = dot(cross(b - a, p - a), n) / nn;
    w[0] = 1.0 - w[1] - w[2];
    const double eps = -1e-9;
    return w[0] >= eps && w[1] >= eps && w[2] >= eps;
}

}  // namespace

GridMapping::GridMapping(std::shared_ptr<const HexGrid> fine, std::shared_ptr<const HexGrid> coarse)
    : fine_(std::move(fine)), coarse_(std::move(coarse)) {
    const int nf = fine_->cell_count();
    const int nc = coarse_->cell_count();
    parent_.resize(nf);
    icell_.resize(static_cast<size_t>(nf) * 3);
    iweight_.resize(static_cast<size_t>(nf) * 3);
    child_off_.assign(nc + 1, 0);

    for (int f = 0; f < nf; ++f) {
        const Vec3 &d = fine_->center(f);
        const int p = coarse_->cell_at(d);
        parent_[f] = p;
        child_off_[p + 1]++;

        // Find the coarse triangle (p, n_k, n_k+1) containing d.
        const int b = coarse_->neighbor_begin(p), cnt = coarse_->neighbor_count(p);
        bool found = false;
        for (int k = 0; k < cnt && !found; ++k) {
            const int q = coarse_->neighbor(b + k);
            const int r = coarse_->neighbor(b + (k + 1) % cnt);
            double w[3];
            if (barycentric(d, coarse_->center(p), coarse_->center(q), coarse_->center(r), w)) {
                const int ids[3] = {p, q, r};
                double sum = 0.0;
                for (int i = 0; i < 3; ++i) { w[i] = std::max(0.0, w[i]); sum += w[i]; }
                for (int i = 0; i < 3; ++i) {
                    icell_[3 * f + i] = ids[i];
                    iweight_[3 * f + i] = static_cast<float>(w[i] / sum);
                }
                found = true;
            }
        }
        if (!found) {  // numerically on an edge: fall back to the parent alone
            for (int i = 0; i < 3; ++i) {
                icell_[3 * f + i] = p;
                iweight_[3 * f + i] = i == 0 ? 1.0f : 0.0f;
            }
        }
    }
    for (int c = 0; c < nc; ++c) child_off_[c + 1] += child_off_[c];
    children_.resize(nf);
    std::vector<int> fill(child_off_.begin(), child_off_.end() - 1);
    for (int f = 0; f < nf; ++f) children_[fill[parent_[f]]++] = f;
}

void GridMapping::restrict_mean(const float *fine_values, float *coarse_out) const {
    const int nc = coarse_->cell_count();
    for (int c = 0; c < nc; ++c) {
        double sum = 0.0, wsum = 0.0;
        for (int e = child_off_[c]; e < child_off_[c + 1]; ++e) {
            const int f = children_[e];
            const double a = fine_->area(f);
            sum += a * fine_values[f];
            wsum += a;
        }
        coarse_out[c] = wsum > 0.0 ? static_cast<float>(sum / wsum) : 0.0f;
    }
}

void GridMapping::interpolate(const float *coarse_values, float *fine_out) const {
    const int nf = fine_->cell_count();
    for (int f = 0; f < nf; ++f) fine_out[f] = interpolate_at(coarse_values, f);
}

}  // namespace societas
