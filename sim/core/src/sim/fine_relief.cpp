#include "societas/sim/fine_relief.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "societas/sim/region.h"
#include "societas/terrain/brush.h"
#include "societas/util/parallel.h"
#include "societas/util/rng.h"

namespace societas {

namespace {

constexpr int kSide = FineTile::kSide;

double lattice_uv(int i) { return -1.0 + 2.0 * static_cast<double>(i) / FineRelief::kLattice; }

uint64_t print_of(const FineTile &t) {
    uint64_t h = kFnvOffset;
    // Eight bytes at a time: a tile is 3 KB and edits touch many.
    const auto *p = reinterpret_cast<const uint8_t *>(&t);
    for (size_t i = 0; i + 8 <= sizeof(FineTile); i += 8) {
        uint64_t v;
        std::memcpy(&v, p + i, 8);
        h = (h ^ v) * 1099511628211ull;
        h ^= h >> 29;
    }
    return h;
}

bool blank(const FineTile &t) {
    for (int i = 0; i < kSide * kSide; ++i)
        if (t.height[i] || t.rough[i]) return false;
    return true;
}

// Catmull-Rom weights: through the lattice's own values, smooth between them.
void cubic(double t, double w[4]) {
    const double t2 = t * t, t3 = t2 * t;
    w[0] = -0.5 * t3 + t2 - 0.5 * t;
    w[1] = 1.5 * t3 - 2.5 * t2 + 1.0;
    w[2] = -1.5 * t3 + 2.0 * t2 + 0.5 * t;
    w[3] = 0.5 * t3 - 0.5 * t2;
}

}  // namespace

const FineTile *FineRelief::tile(int face, int tx, int ty) const {
    const int32_t i = index_[key_of(face, tx, ty)];
    return i < 0 ? nullptr : tiles_[static_cast<size_t>(i)].tile.get();
}

bool FineRelief::at(const Vec3 &dir, double &height_out, double &rough_out) const {
    height_out = 0.0;
    rough_out = 1.0;
    if (tiles_.empty()) return false;
    int face;
    double u, v;
    dir_to_cube_face(dir, face, u, v);
    const double fi = (u + 1.0) * 0.5 * kLattice, fj = (v + 1.0) * 0.5 * kLattice;
    const int i0 = std::clamp(static_cast<int>(std::floor(fi)), 0, kLattice - 1);
    const int j0 = std::clamp(static_cast<int>(std::floor(fj)), 0, kLattice - 1);
    // Untouched ground (nearly all of it) is found by up to four lookups.
    const int ta = std::max(0, i0 - 1) / kSide, tb = std::min(kLattice, i0 + 2) / kSide;
    const int sa = std::max(0, j0 - 1) / kSide, sb = std::min(kLattice, j0 + 2) / kSide;
    if (!tile(face, ta, sa) && !tile(face, tb, sa) && !tile(face, ta, sb) && !tile(face, tb, sb)) return false;
    double wi[4], wj[4];
    cubic(fi - i0, wi);
    cubic(fj - j0, wj);
    double h = 0.0, r = 0.0;
    for (int b = 0; b < 4; ++b) {
        for (int a = 0; a < 4; ++a) {
            int i = i0 + a - 1, j = j0 + b - 1, f = face;
            if (i < 0 || j < 0 || i > kLattice || j > kLattice) {
                // One step past the face's edge: the neighbouring face's nearest point.
                double pu, pv;
                dir_to_cube_face(cube_face_dir(face, lattice_uv(i), lattice_uv(j)), f, pu, pv);
                i = std::clamp(static_cast<int>(std::lround((pu + 1.0) * 0.5 * kLattice)), 0, kLattice);
                j = std::clamp(static_cast<int>(std::lround((pv + 1.0) * 0.5 * kLattice)), 0, kLattice);
            }
            const FineTile *t = tile(f, i / kSide, j / kSide);
            if (!t) continue;
            const int k = (j % kSide) * kSide + i % kSide;
            h += wi[a] * wj[b] * t->height[k];
            r += wi[a] * wj[b] * t->rough[k];
        }
    }
    height_out = h * FineTile::kUnitM;
    rough_out = std::clamp(1.0 + r / 100.0, 0.0, 2.3);
    return true;
}

double FineRelief::height_m(const Vec3 &dir) const {
    double h, r;
    at(dir, h, r);
    return h;
}

double FineRelief::rough(const Vec3 &dir) const {
    double h, r;
    at(dir, h, r);
    return r;
}

std::array<uint8_t, FineRelief::kBlocks * FineRelief::kBlocks> FineRelief::most_of(const FineTile &t) {
    std::array<uint8_t, kBlocks * kBlocks> out{};
    constexpr int kBlock = kSide / kBlocks;
    for (int j = 0; j < kSide; ++j)
        for (int i = 0; i < kSide; ++i) {
            uint8_t &m = out[static_cast<size_t>((j / kBlock) * kBlocks + i / kBlock)];
            const double metres = std::abs(static_cast<int>(t.height[j * kSide + i])) * FineTile::kUnitM;
            m = std::max(m, static_cast<uint8_t>(std::min(255.0, std::ceil(metres / 4.0))));
        }
    return out;
}

double FineRelief::reach_m(const Vec3 &dir) const {
    if (tiles_.empty()) return 0.0;
    constexpr int kFace = FineRelief::kLattice / kSide * kBlocks;  // blocks along a cube face
    int face;
    double u, v;
    dir_to_cube_face(dir, face, u, v);
    const double fi = (u + 1.0) * 0.5 * kFace - 0.5, fj = (v + 1.0) * 0.5 * kFace - 0.5;
    const int i0 = static_cast<int>(std::floor(fi)), j0 = static_cast<int>(std::floor(fj));
    // Each block's value is the most of the nine round it, so that a block that holds a
    // height gives it in full everywhere inside, and the way down begins beyond.
    int most[4][4];
    for (int b = 0; b < 4; ++b)
        for (int a = 0; a < 4; ++a) {
            int i = i0 + a - 1, j = j0 + b - 1, f = face;
            if (i < 0 || j < 0 || i >= kFace || j >= kFace) {
                double pu, pv;
                dir_to_cube_face(cube_face_dir(face, -1.0 + 2.0 * (i + 0.5) / kFace, -1.0 + 2.0 * (j + 0.5) / kFace), f, pu, pv);
                i = std::clamp(static_cast<int>((pu + 1.0) * 0.5 * kFace), 0, kFace - 1);
                j = std::clamp(static_cast<int>((pv + 1.0) * 0.5 * kFace), 0, kFace - 1);
            }
            const int32_t at = index_[key_of(f, i / kBlocks, j / kBlocks)];
            most[b][a] = at < 0 ? 0 : tiles_[static_cast<size_t>(at)].most[static_cast<size_t>((j % kBlocks) * kBlocks + i % kBlocks)];
        }
    auto nine = [&](int a, int b) {
        int m = 0;
        for (int y = b; y < b + 3; ++y)
            for (int x = a; x < a + 3; ++x) m = std::max(m, most[y][x]);
        return static_cast<double>(m);
    };
    auto ease = [](double t) { return t * t * (3.0 - 2.0 * t); };
    const double s = ease(fi - i0), t = ease(fj - j0);
    return 4.0 * ((nine(0, 0) * (1.0 - s) + nine(1, 0) * s) * (1.0 - t) + (nine(0, 1) * (1.0 - s) + nine(1, 1) * s) * t);
}

void FineRelief::set_tile(uint32_t key, std::shared_ptr<const FineTile> t) {
    if (index_.empty()) index_.assign(static_cast<size_t>(6) * kTiles * kTiles, -1);
    const int32_t at = index_[key];
    if (at >= 0) {
        if (t) {
            tiles_[at].print = print_of(*t);
            tiles_[at].most = most_of(*t);
            tiles_[at].tile = std::move(t);
            return;
        }
        tiles_.erase(tiles_.begin() + at);
        index_[key] = -1;
        for (size_t i = at; i < tiles_.size(); ++i) index_[tiles_[i].key] = static_cast<int32_t>(i);
        return;
    }
    if (!t || tiles_.size() >= kMaxTiles) return;
    Entry e{key, std::move(t), 0, {}};
    e.print = print_of(*e.tile);
    e.most = most_of(*e.tile);
    auto it = std::lower_bound(tiles_.begin(), tiles_.end(), key, [](const Entry &a, uint32_t k) { return a.key < k; });
    it = tiles_.insert(it, std::move(e));
    for (size_t i = it - tiles_.begin(); i < tiles_.size(); ++i) index_[tiles_[i].key] = static_cast<int32_t>(i);
}

void FineRelief::refresh_serial() {
    if (tiles_.empty()) {
        index_.clear();
        serial_ = 0;
        return;
    }
    uint64_t h = kFnvOffset;
    for (const Entry &e : tiles_) {
        fnv1a(h, &e.key, sizeof(e.key));
        fnv1a(h, &e.print, sizeof(e.print));
    }
    serial_ = h ? h : 1;
}

std::vector<Vec3> FineRelief::changed(const FineRelief &a, const FineRelief &b) {
    std::vector<Vec3> out;
    for (const Patch &p : changed_patches(a, b))
        out.push_back(cube_face_dir(p.face, lattice_uv(std::min(kLattice, p.tx * kSide + kSide / 2)),
                                    lattice_uv(std::min(kLattice, p.ty * kSide + kSide / 2))));
    return out;
}

std::vector<FineRelief::Patch> FineRelief::changed_patches(const FineRelief &a, const FineRelief &b) {
    std::vector<Patch> out;
    auto add = [&](uint32_t key) {
        out.push_back({static_cast<int>(key / (kTiles * kTiles)), static_cast<int>(key % kTiles),
                       static_cast<int>(key / kTiles) % kTiles});
    };
    size_t i = 0, j = 0;
    while (i < a.tiles_.size() || j < b.tiles_.size()) {
        if (j >= b.tiles_.size() || (i < a.tiles_.size() && a.tiles_[i].key < b.tiles_[j].key)) add(a.tiles_[i++].key);
        else if (i >= a.tiles_.size() || b.tiles_[j].key < a.tiles_[i].key) add(b.tiles_[j++].key);
        else {
            if (a.tiles_[i].tile != b.tiles_[j].tile && a.tiles_[i].print != b.tiles_[j].print) add(a.tiles_[i].key);
            ++i;
            ++j;
        }
    }
    return out;
}

void FineRelief::replace_changed(const FineRelief &from, const FineRelief &to) {
    size_t i = 0, j = 0;
    std::vector<std::pair<uint32_t, std::shared_ptr<const FineTile>>> put;
    while (i < from.tiles_.size() || j < to.tiles_.size()) {
        if (j >= to.tiles_.size() || (i < from.tiles_.size() && from.tiles_[i].key < to.tiles_[j].key)) put.emplace_back(from.tiles_[i++].key, nullptr);
        else if (i >= from.tiles_.size() || to.tiles_[j].key < from.tiles_[i].key) { put.emplace_back(to.tiles_[j].key, to.tiles_[j].tile); ++j; }
        else {
            if (from.tiles_[i].tile != to.tiles_[j].tile) put.emplace_back(to.tiles_[j].key, to.tiles_[j].tile);
            ++i;
            ++j;
        }
    }
    for (auto &[key, t] : put) set_tile(key, std::move(t));
    refresh_serial();
}

void FineRelief::save(ByteWriter &w) const {
    w.put<uint32_t>(static_cast<uint32_t>(tiles_.size()));
    for (const Entry &e : tiles_) {
        w.put(e.key);
        w.put_raw(e.tile.get(), sizeof(FineTile));
    }
}

bool FineRelief::load(ByteReader &r) {
    *this = FineRelief{};
    uint32_t n = 0;
    if (!r.get(n) || n > kMaxTiles || n > r.remaining() / sizeof(FineTile)) return false;
    if (n == 0) return true;
    index_.assign(static_cast<size_t>(6) * kTiles * kTiles, -1);
    tiles_.reserve(n);
    for (uint32_t i = 0; i < n; ++i) {
        Entry e{};
        auto t = std::make_shared<FineTile>();
        if (!r.get(e.key) || e.key >= index_.size() || (i > 0 && e.key <= tiles_.back().key) ||
            !r.get_raw(t.get(), sizeof(FineTile)))
            return false;
        e.print = print_of(*t);
        e.most = most_of(*t);
        e.tile = std::move(t);
        index_[e.key] = static_cast<int32_t>(i);
        tiles_.push_back(std::move(e));
    }
    refresh_serial();
    return true;
}

// Gathers one edit's new tiles, then puts them in place.
class FineEdit {
public:
    explicit FineEdit(FineRelief &fine) : fine_(fine) {}

    struct Patch {
        int face, i0, i1, j0, j1;  // lattice points, inclusive
    };

    // The faces' lattice rectangles that hold every point within `angle` of `center`.
    static std::vector<Patch> patches(const Vec3 &center, double angle) {
        std::vector<Patch> out;
        const double reach = std::cos(std::min(kPi, angle));
        for (int face = 0; face < 6; ++face) {
            // A coarse scan of the face, then the rectangle round what it found, a step wider.
            constexpr int kScan = 64;
            int a0 = kScan + 1, a1 = -1, b0 = kScan + 1, b1 = -1;
            for (int b = 0; b <= kScan; ++b)
                for (int a = 0; a <= kScan; ++a) {
                    const Vec3 d = cube_face_dir(face, -1.0 + 2.0 * a / kScan, -1.0 + 2.0 * b / kScan);
                    if (dot(d, center) < reach) continue;
                    a0 = std::min(a0, a);
                    a1 = std::max(a1, a);
                    b0 = std::min(b0, b);
                    b1 = std::max(b1, b);
                }
            int f;
            double u, v;
            dir_to_cube_face(center, f, u, v);
            const double steps = angle / (kPi / 2.0) * FineRelief::kLattice;
            Patch p{face, FineRelief::kLattice + 1, -1, FineRelief::kLattice + 1, -1};
            if (a1 >= 0) {
                constexpr int s = FineRelief::kLattice / kScan;
                p = {face, (a0 - 1) * s, (a1 + 1) * s, (b0 - 1) * s, (b1 + 1) * s};
            }
            if (f == face) {
                // The equiangular map stretches angles by at most the square root of 2.
                const double i = (u + 1.0) * 0.5 * FineRelief::kLattice, j = (v + 1.0) * 0.5 * FineRelief::kLattice;
                const int r = static_cast<int>(std::ceil(steps * 1.45)) + 1;
                const Patch q{face, static_cast<int>(i) - r, static_cast<int>(i) + r + 1, static_cast<int>(j) - r,
                              static_cast<int>(j) + r + 1};
                if (a1 < 0) p = q;
                else p = {face, std::max(p.i0, q.i0), std::min(p.i1, q.i1), std::max(p.j0, q.j0), std::min(p.j1, q.j1)};
            } else if (a1 < 0) {
                // Too small for the scan: it may still reach over this face's edge from the next one.
                double pu, pv;
                int pf;
                bool found = false;
                for (int k = 0; k < 16 && !found; ++k) {
                    const double t = kTwoPi * k / 16.0;
                    const Vec3 e = east_at(center), n = cross(center, e);
                    const Vec3 d = normalize(center + (e * std::cos(t) + n * std::sin(t)) * angle);
                    dir_to_cube_face(d, pf, pu, pv);
                    found = pf == face;
                }
                if (!found) continue;
                const int r = static_cast<int>(std::ceil(steps * 3.0)) + 2;
                const int i = static_cast<int>((pu + 1.0) * 0.5 * FineRelief::kLattice),
                          j = static_cast<int>((pv + 1.0) * 0.5 * FineRelief::kLattice);
                p = {face, i - r, i + r, j - r, j + r};
            }
            p.i0 = std::max(0, p.i0);
            p.j0 = std::max(0, p.j0);
            p.i1 = std::min(FineRelief::kLattice, p.i1);
            p.j1 = std::min(FineRelief::kLattice, p.j1);
            if (p.i0 <= p.i1 && p.j0 <= p.j1) out.push_back(p);
        }
        return out;
    }

    // `add` metres and a detail strength at one lattice point.
    void put(int face, int i, int j, double add, double rough, double rough_share) {
        const uint32_t key = FineRelief::key_of(face, i / kSide, j / kSide);
        auto it = open_.find(key);
        if (it == open_.end()) {
            auto t = std::make_shared<FineTile>();
            const int32_t at = fine_.index_.empty() ? -1 : fine_.index_[key];
            if (at >= 0) *t = *fine_.tiles_[at].tile;
            else {
                if (fine_.tiles_.size() + fresh_ >= FineRelief::kMaxTiles) {
                    full = true;
                    return;
                }
                ++fresh_;
                *t = FineTile{};
            }
            it = open_.emplace(key, std::move(t)).first;
        }
        const int k = (j % kSide) * kSide + i % kSide;
        const double h = it->second->height[k] * FineTile::kUnitM + add;
        it->second->height[k] = static_cast<int16_t>(std::lround(std::clamp(h / FineTile::kUnitM, -32000.0, 32000.0)));
        const double r = it->second->rough[k];
        it->second->rough[k] = static_cast<int8_t>(std::lround(std::clamp(r + (rough - r) * rough_share, -100.0, 127.0)));
    }

    void finish() {
        std::vector<uint32_t> keys;
        for (const auto &[key, t] : open_) keys.push_back(key);
        std::sort(keys.begin(), keys.end());
        for (uint32_t key : keys) {
            auto &t = open_[key];
            fine_.set_tile(key, blank(*t) ? nullptr : std::shared_ptr<const FineTile>(std::move(t)));
        }
        fine_.refresh_serial();
    }

    // Every stored tile, rewritten by `f(tile, direction of each point)`.
    template <typename F>
    static void rewrite(FineRelief &fine, F &&f) {
        std::vector<std::shared_ptr<const FineTile>> next(fine.tiles_.size());
        parallel_for(static_cast<int>(fine.tiles_.size()), parallel_threads(), [&](int b, int e) {
            for (int i = b; i < e; ++i) {
                auto t = std::make_shared<FineTile>(*fine.tiles_[i].tile);
                const int key = static_cast<int>(fine.tiles_[i].key), n = FineRelief::kTiles;
                f(*t, key / (n * n), key % n, (key / n) % n);
                next[i] = std::move(t);
            }
        }, 16);
        std::vector<uint32_t> keys;
        for (const auto &e : fine.tiles_) keys.push_back(e.key);
        for (size_t i = 0; i < keys.size(); ++i)
            fine.set_tile(keys[i], blank(*next[i]) ? nullptr : std::move(next[i]));
        fine.refresh_serial();
    }

    bool full = false;

private:
    FineRelief &fine_;
    std::unordered_map<uint32_t, std::shared_ptr<FineTile>> open_;
    size_t fresh_ = 0;
};

ReliefEdit apply_relief(const HexGrid &grid, double planet_radius_km, std::vector<float> &elevation, FineRelief &fine,
                        const Vec3 &center_in, double reach_km, const ReliefFunction &f, const ReliefLimits &limits,
                        bool cells_only) {
    ReliefEdit out;
    const Vec3 center = normalize(center_in);
    const double reach = std::min(kPi, reach_km / planet_radius_km);
    const double cos_reach = std::cos(reach);
    const double cell_angle = std::sqrt(4.0 * kPi / grid.cell_count());
    const bool detailed = !cells_only;

    auto ground = [&](const int ids[3], const double w[3], double fine_m) {
        return w[0] * elevation[ids[0]] + w[1] * elevation[ids[1]] + w[2] * elevation[ids[2]] + fine_m;
    };
    // The edit at every lattice point in reach.
    struct Point {
        int face, i, j;
        int ids[3];
        float w[3];
        float add, rough, share;
    };
    std::vector<Point> points;
    std::unordered_map<int, std::pair<double, int>> sums;  // cell -> sum and count of the lattice points it holds
    if (detailed) {
        // The cells' interpolation carries their means past the reach by up to a cell: that is taken back too.
        const double wide = std::min(kPi, reach + 1.3 * cell_angle), cos_wide = std::cos(wide);
        // Neighbouring points mostly share a cell: the last one's sum is kept to hand.
        std::pair<double, int> *sum = nullptr;
        int sum_cell = -1;
        for (const FineEdit::Patch &p : FineEdit::patches(center, wide)) {
            const int rows = p.j1 - p.j0 + 1;
            std::vector<std::vector<Point>> found(rows);
            parallel_for(rows, parallel_threads(), [&](int b, int e) {
                for (int row = b; row < e; ++row) {
                    const int j = p.j0 + row;
                    for (int i = p.i0; i <= p.i1; ++i) {
                        const Vec3 d = cube_face_dir(p.face, lattice_uv(i), lattice_uv(j));
                        const double near = dot(d, center);
                        if (near < cos_wide) continue;
                        Point q;
                        q.face = p.face;
                        q.i = i;
                        q.j = j;
                        double w[3];
                        cell_weights(grid, d, q.ids, w);
                        // Past the reach nothing is asked for, so the ground there is not read.
                        ReliefChange c;
                        if (near >= cos_reach) {
                            double h, r;
                            fine.at(d, h, r);
                            c = f(d, ground(q.ids, w, h));
                        }
                        for (int k = 0; k < 3; ++k) q.w[k] = static_cast<float>(w[k]);
                        q.add = static_cast<float>(c.add_m);
                        q.rough = static_cast<float>(c.rough);
                        q.share = static_cast<float>(c.rough_share);
                        found[row].push_back(q);
                    }
                }
            }, 8);
            for (auto &row : found)
                for (const Point &q : row) {
                    // A point on a face's edge is held by both faces: it counts once.
                    points.push_back(q);
                    if (q.i == FineRelief::kLattice || q.j == FineRelief::kLattice) continue;
                    if (q.ids[0] != sum_cell) {
                        sum_cell = q.ids[0];
                        sum = &sums.try_emplace(sum_cell, 0.0, 0).first->second;  // stays put as the map grows
                    }
                    sum->first += q.add;
                    ++sum->second;
                }
        }
    }
    // Each cell's mean of the edit. A cell on the rim of the reach, or finer than the lattice,
    // is sampled at its centre and six points round it instead.
    std::unordered_map<int, float> mean;
    const double lattice_angle = (kPi / 2.0) / FineRelief::kLattice;
    const double per_cell = cell_angle * cell_angle / (lattice_angle * lattice_angle);  // lattice points in a cell, about
    {
        const BrushFootprint fp = brush_footprint(grid, planet_radius_km, center,
                                                  reach_km + 0.8 * cell_angle * planet_radius_km);
        std::vector<float> value(fp.cells.size(), 0.0f);
        parallel_for(static_cast<int>(fp.cells.size()), parallel_threads(), [&](int b, int e) {
            for (int k = b; k < e; ++k) {
                const int c = fp.cells[k];
                if (detailed && per_cell > 40.0) {
                    const auto it = sums.find(c);
                    if (it == sums.end()) continue;
                    // Points outside the reach add nothing, but count toward the cell's ground.
                    const double cell_points = grid.area(c) / (lattice_angle * lattice_angle);
                    value[k] = static_cast<float>(it->second.first / std::max<double>(it->second.second, 0.85 * cell_points));
                    continue;
                }
                const Vec3 at = grid.center(c), east = east_at(at), north = cross(at, east);
                double sum = 0.0;
                for (int s = 0; s < 7; ++s) {
                    Vec3 d = at;
                    if (s > 0) {
                        const double t = kTwoPi * (s - 0.5) / 6.0;
                        d = normalize(at + (east * std::cos(t) + north * std::sin(t)) * (0.36 * cell_angle));
                    }
                    if (dot(d, center) < cos_reach) continue;
                    int ids[3];
                    double w[3], h, r;
                    cell_weights(grid, d, ids, w);
                    fine.at(d, h, r);
                    sum += f(d, ground(ids, w, h)).add_m;
                }
                value[k] = static_cast<float>(sum / 7.0);
            }
        }, 64);
        for (size_t k = 0; k < fp.cells.size(); ++k) {
            if (value[k] == 0.0f) continue;
            const int c = fp.cells[k];
            const double want = static_cast<double>(elevation[c]) + value[k], kept = limits.clamp(want);
            if (kept != want) out.limited = true;
            const float to = static_cast<float>(kept);
            if (to == elevation[c]) continue;
            out.cells.push_back(c);
            out.before.push_back(elevation[c]);
            mean.emplace(c, static_cast<float>(static_cast<double>(to) - elevation[c]));
            elevation[c] = to;
        }
    }
    if (points.empty()) return out;
    // What the cells could not hold. An edit they hold to a couple of metres leaves nothing.
    double worst = 0.0;
    bool textured = false;
    int ids[3] = {-1, -1, -1};
    float moved[3] = {};
    for (Point &q : points) {
        double held = 0.0;
        for (int k = 0; k < 3; ++k) {
            if (q.ids[k] != ids[k]) {
                ids[k] = q.ids[k];
                const auto it = mean.find(ids[k]);
                moved[k] = it != mean.end() ? it->second : 0.0f;
            }
            held += q.w[k] * moved[k];
        }
        q.add = static_cast<float>(q.add - held);
        worst = std::max(worst, std::fabs(static_cast<double>(q.add)));
        textured = textured || q.share > 0.004f;
    }
    if (worst < 1.0 && !textured) return out;
    FineEdit edit(fine);
    for (const Point &q : points)
        if (std::fabs(q.add) >= 0.25f || q.share > 0.004f) edit.put(q.face, q.i, q.j, q.add, q.rough, q.share);
    edit.finish();
    out.full = edit.full;
    return out;
}

ReliefEdit shift_cells(const HexGrid &grid, double planet_radius_km, std::vector<float> &elevation, FineRelief &fine,
                       const std::vector<std::pair<int32_t, float>> &delta_m, const ReliefLimits &limits) {
    (void)planet_radius_km;
    ReliefEdit out;
    std::unordered_map<int, float> moved;
    for (const auto &[c, by] : delta_m) {
        const float to = static_cast<float>(limits.clamp(static_cast<double>(elevation[c]) + by));
        if (to == elevation[c]) continue;
        out.cells.push_back(c);
        out.before.push_back(elevation[c]);
        moved.emplace(c, to - elevation[c]);
        elevation[c] = to;
    }
    if (out.cells.empty()) return out;
    // The interpolation of these cells reaches as far as their neighbours' centres.
    std::unordered_map<uint64_t, float> take;
    std::vector<uint64_t> order;
    const double cell_angle = std::sqrt(4.0 * kPi / grid.cell_count());
    for (int32_t c : out.cells)
        for (const FineEdit::Patch &p : FineEdit::patches(grid.center(c), 1.35 * cell_angle))
            for (int j = p.j0; j <= p.j1; ++j)
                for (int i = p.i0; i <= p.i1; ++i) {
                    const uint64_t key = (static_cast<uint64_t>(p.face) << 32) | (static_cast<uint64_t>(j) << 16) | static_cast<uint64_t>(i);
                    if (take.count(key)) continue;
                    int ids[3];
                    double w[3], held = 0.0;
                    cell_weights(grid, cube_face_dir(p.face, lattice_uv(i), lattice_uv(j)), ids, w);
                    for (int k = 0; k < 3; ++k) {
                        const auto it = moved.find(ids[k]);
                        if (it != moved.end()) held += w[k] * it->second;
                    }
                    take.emplace(key, static_cast<float>(held));
                    order.push_back(key);
                }
    FineEdit edit(fine);
    for (uint64_t key : order) {
        const float held = take[key];
        if (std::fabs(held) >= 0.25f)
            edit.put(static_cast<int>(key >> 32), static_cast<int>(key & 0xFFFF), static_cast<int>((key >> 16) & 0xFFFF), -held, 0.0, 0.0);
    }
    edit.finish();
    out.full = edit.full;
    return out;
}

void wear_relief(FineRelief &fine, double share, const std::function<double(const Vec3 &)> &where) {
    if (fine.empty() || !(share > 0.0)) return;
    FineEdit::rewrite(fine, [&](FineTile &t, int face, int tx, int ty) {
        for (int j = 0; j < kSide; ++j)
            for (int i = 0; i < kSide; ++i) {
                const int k = j * kSide + i;
                int h = t.height[k], r = t.rough[k];
                if (!h && !r) continue;
                double s = share;
                if (where) s *= where(cube_face_dir(face, lattice_uv(tx * kSide + i), lattice_uv(ty * kSide + j)));
                if (!(s > 0.0)) continue;
                const int dh = std::max(1, static_cast<int>(std::lround(std::abs(h) * s)));
                h = h > 0 ? std::max(0, h - dh) : std::min(0, h + dh);
                const int dr = std::max(1, static_cast<int>(std::lround(std::abs(r) * s)));
                r = r > 0 ? std::max(0, r - dr) : std::min(0, r + dr);
                t.height[k] = static_cast<int16_t>(h);
                t.rough[k] = static_cast<int8_t>(r);
            }
    });
}

}  // namespace societas
