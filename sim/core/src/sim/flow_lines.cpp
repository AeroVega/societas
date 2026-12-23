#include "societas/sim/flow_lines.h"

#include <algorithm>
#include <cmath>

#include "societas/sim/region.h"
#include "societas/util/check.h"

namespace societas {

namespace {

struct Sample {
    Vec3 way{0.0, 0.0, 0.0};  // m/s, tangent to the sphere
    double speed = 0.0, tint = 0.0;
    bool inside = false;
};

Sample sample(const FlowField &f, const Vec3 &p) {
    int ids[3];
    double w[3];
    cell_weights(*f.grid, p, ids, w);
    Sample s;
    double ground = 0.0;
    for (int k = 0; k < 3; ++k) {
        const size_t c = static_cast<size_t>(ids[k]);
        const Vec3 up = f.grid->center(ids[k]);
        Vec3 e{-up.y, up.x, 0.0};
        const double l = length(e);
        e = l > 1e-9 ? e * (1.0 / l) : Vec3{1.0, 0.0, 0.0};
        const Vec3 n = cross(up, e);
        s.way = s.way + e * (w[k] * (*f.east)[c]) + n * (w[k] * (*f.north)[c]);
        if (f.tint) s.tint += w[k] * (*f.tint)[c];
        if (f.elevation) ground += w[k] * (*f.elevation)[c];
    }
    s.way = s.way - p * dot(s.way, p);
    s.speed = length(s.way);
    s.inside = !f.elevation || ground < f.sea_m;
    return s;
}

// The points already drawn, in cubes as wide as the lines' distance.
class Crowd {
public:
    explicit Crowd(double spacing) : n_(std::clamp(static_cast<int>(std::ceil(2.02 / spacing)), 4, 160)), size_(2.02 / n_) {
        boxes_.resize(static_cast<size_t>(n_) * n_ * n_);
    }
    void add(const Vec3 &p) { boxes_[at(axis(p.x), axis(p.y), axis(p.z))].push_back(p); }
    bool near(const Vec3 &p, double reach) const {
        const double r2 = reach * reach;
        const int x = axis(p.x), y = axis(p.y), z = axis(p.z);
        for (int k = std::max(0, z - 1); k <= std::min(n_ - 1, z + 1); ++k)
            for (int j = std::max(0, y - 1); j <= std::min(n_ - 1, y + 1); ++j)
                for (int i = std::max(0, x - 1); i <= std::min(n_ - 1, x + 1); ++i)
                    for (const Vec3 &q : boxes_[at(i, j, k)]) {
                        const Vec3 d = p - q;
                        if (dot(d, d) < r2) return true;
                    }
        return false;
    }

private:
    int axis(double v) const { return std::clamp(static_cast<int>((v + 1.01) / size_), 0, n_ - 1); }
    size_t at(int x, int y, int z) const { return (static_cast<size_t>(z) * n_ + y) * n_ + x; }
    int n_;
    double size_;
    std::vector<std::vector<Vec3>> boxes_;
};

}  // namespace

FlowLines trace_flow(const FlowField &f, double spacing, double longest, double min_speed) {
    SOCIETAS_CHECK(f.grid && f.east && f.north, "a flow needs a field");
    SOCIETAS_CHECK(spacing > 1e-3 && spacing < 1.0, "flow lines need a distance between them");
    FlowLines out;
    out.starts.push_back(0);
    Crowd crowd(spacing);
    const double step = spacing * 0.22;
    const int most = std::max(4, static_cast<int>(longest / step));
    // Starting points spread evenly over the sphere, taken in an order that
    // jumps around it, the same one every time: a flow that changes a little
    // moves its lines a little.
    const int seeds = static_cast<int>(4.0 * kPi / (spacing * spacing) * 1.6);
    const double golden = kPi * (3.0 - std::sqrt(5.0));
    int64_t stride = static_cast<int64_t>(seeds * 0.6180339887) | 1;
    auto shares = [&](int64_t a, int64_t b) {
        while (b) { const int64_t t = a % b; a = b; b = t; }
        return a != 1;
    };
    while (shares(stride, seeds)) stride += 2;

    struct Bead { Vec3 p; float speed, tint; };
    std::vector<Bead> ahead, behind;
    for (int64_t n = 0; n < seeds; ++n) {
        const int64_t i = n * stride % seeds;
        const double z = 1.0 - (2.0 * i + 1.0) / seeds, r = std::sqrt(std::max(0.0, 1.0 - z * z));
        const Vec3 seed{r * std::cos(golden * i), r * std::sin(golden * i), z};
        const Sample first = sample(f, seed);
        if (!first.inside || first.speed < min_speed || crowd.near(seed, spacing)) continue;
        auto follow = [&](double sign, std::vector<Bead> &line, const std::vector<Bead> &other) {
            line.clear();
            Vec3 p = seed;
            Sample s = first;
            for (int k = 0; k < most / 2; ++k) {
                const Vec3 mid = normalize(p + s.way * (sign * 0.5 * step / s.speed));
                const Sample m = sample(f, mid);
                if (!m.inside || m.speed < min_speed) return;
                const Vec3 next = normalize(p + m.way * (sign * step / m.speed));
                const Sample t = sample(f, next);
                if (!t.inside || t.speed < min_speed || crowd.near(next, spacing * 0.55)) return;
                // Round an eddy once, not for ever.
                const double close = spacing * 0.5;
                for (int b = 0; b + 6 < static_cast<int>(line.size()); ++b)
                    if (length(line[static_cast<size_t>(b)].p - next) < close) return;
                for (size_t b = 6; b < other.size(); ++b)
                    if (length(other[b].p - next) < close) return;
                p = next;
                s = t;
                line.push_back({p, static_cast<float>(s.speed), static_cast<float>(s.tint)});
            }
        };
        follow(1.0, ahead, {});
        follow(-1.0, behind, ahead);
        if (ahead.size() + behind.size() < 7) continue;
        auto put = [&](const Bead &b) {
            out.points.push_back(b.p);
            out.speed.push_back(b.speed);
            out.tint.push_back(b.tint);
            crowd.add(b.p);
        };
        for (auto b = behind.rbegin(); b != behind.rend(); ++b) put(*b);
        put({seed, static_cast<float>(first.speed), static_cast<float>(first.tint)});
        for (const Bead &b : ahead) put(b);
        out.starts.push_back(static_cast<int32_t>(out.points.size()));
    }
    return out;
}

}  // namespace societas
