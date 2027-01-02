#include "societas/sim/carved.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>

namespace societas {
namespace {

double ease(double from, double to, double x) {
    const double t = std::clamp((x - from) / (to - from), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

Vec3 lattice_hash(int64_t cx, int64_t cy, int64_t cz) {
    uint32_t x = static_cast<uint32_t>(cx) * 1664525u + 1013904223u;
    uint32_t y = static_cast<uint32_t>(cy) * 1664525u + 1013904223u;
    uint32_t z = static_cast<uint32_t>(cz) * 1664525u + 1013904223u;
    x += y * z; y += z * x; z += x * y;
    x ^= x >> 16; y ^= y >> 16; z ^= z >> 16;
    x += y * z; y += z * x; z += x * y;
    constexpr double k = 1.0 / 16777215.0;
    return {(x >> 8) * k, (y >> 8) * k, (z >> 8) * k};
}

struct Lattice {
    int64_t i[3];
    double f[3], w[3][2], dw[3];
    explicit Lattice(const Vec3 &p) {
        const double at[3] = {p.x, p.y, p.z};
        for (int a = 0; a < 3; ++a) {
            const double fl = std::floor(at[a]), t = at[a] - fl;
            i[a] = static_cast<int64_t>(fl);
            f[a] = t;
            w[a][1] = t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
            w[a][0] = 1.0 - w[a][1];
            dw[a] = 30.0 * t * t * (t * (t - 2.0) + 1.0);
        }
    }
};

// Smooth noise, about -1 to 1, and its slope.
double noise_and_slope(const Vec3 &p, Vec3 &d, int64_t joins = 0) {
    const Lattice l(p);
    double v = 0.0;
    d = {};
    for (int k = 0; k < 8; ++k) {
        const int ox = k & 1, oy = (k >> 1) & 1, oz = k >> 2;
        const auto cell = [&](int64_t i) { return joins ? i % joins : i; };
        const Vec3 g = lattice_hash(cell(l.i[0] + ox), cell(l.i[1] + oy), cell(l.i[2] + oz)) * 2.0 - Vec3{1.0, 1.0, 1.0};
        const double wx = l.w[0][ox], wy = l.w[1][oy], wz = l.w[2][oz];
        const double at = dot(g, Vec3{l.f[0] - ox, l.f[1] - oy, l.f[2] - oz});
        const double ww = wx * wy * wz;
        v += ww * at;
        d = d + g * ww + Vec3{(ox ? l.dw[0] : -l.dw[0]) * wy * wz, wx * (oy ? l.dw[1] : -l.dw[1]) * wz, wx * wy * (oz ? l.dw[2] : -l.dw[2])} * at;
    }
    d = d * 1.6;
    return v * 1.6;
}

std::unique_ptr<const WornLand> g_worn;

struct Sheet {
    double height = 0.0, dx = 0.0, dy = 0.0, ridge = 0.0;  // the slopes: for each time the sheet's width
};

// The sheet at (x, y) in its own widths, smooth across its texels.
Sheet sheet_at(const WornLand &w, double x, double y) {
    const double tx = (x - std::floor(x)) * w.side - 0.5, ty = (y - std::floor(y)) * w.side - 0.5;
    const double fx = std::floor(tx), fy = std::floor(ty), u = tx - fx, v = ty - fy;
    const auto weights = [](double t, double *a, double *d) {
        const double s = 1.0 - t;
        a[0] = s * s * s / 6.0, a[1] = (3.0 * t * t * t - 6.0 * t * t + 4.0) / 6.0;
        a[3] = t * t * t / 6.0, a[2] = (3.0 * s * s * s - 6.0 * s * s + 4.0) / 6.0;
        d[0] = -0.5 * s * s, d[1] = 1.5 * t * t - 2.0 * t, d[2] = -1.5 * s * s + 2.0 * s, d[3] = 0.5 * t * t;
    };
    double ax[4], ay[4], bx[4], by[4];
    weights(u, ax, bx);
    weights(v, ay, by);
    const int mask = w.side - 1, ix = static_cast<int>(fx) - 1, iy = static_cast<int>(fy) - 1;
    Sheet out;
    for (int j = 0; j < 4; ++j) {
        const size_t row = static_cast<size_t>((iy + j) & mask) * static_cast<size_t>(w.side);
        for (int i = 0; i < 4; ++i) {
            const size_t at = row + static_cast<size_t>((ix + i) & mask);
            const double h = w.height[at];
            out.height += ax[i] * ay[j] * h;
            out.dx += bx[i] * ay[j] * h;
            out.dy += ax[i] * by[j] * h;
            out.ridge += ax[i] * ay[j] * w.ridge[at];
        }
    }
    out.dx *= w.side;
    out.dy *= w.side;
    return out;
}

// The sheet laid over the planet from three sides, `wide_km` to a width: its height, its slope for each km
// and how near a crest. `pick` chooses which stretch of it lies where, so that no two regions look alike.
void lay_sheet(const WornLand &w, const Vec3 &up, const Vec3 &q, double wide_km, double pick, double &height, Vec3 &slope, double &ridge) {
    const double a[3] = {std::abs(up.x), std::abs(up.y), std::abs(up.z)};
    const double top = std::max({a[0], a[1], a[2]});
    double share[3], sum = 0.0;
    for (int i = 0; i < 3; ++i) {
        const double s = std::max(a[i] - top + 0.12, 0.0);
        sum += share[i] = s * s;
    }
    const double k = std::floor(pick), f = ease(0.36, 0.64, pick - k);
    height = ridge = 0.0;
    slope = {};
    double power = 0.0;
    for (int i = 0; i < 3; ++i) {
        if (share[i] <= 0.0) continue;
        const double x = (i == 0 ? q.y : i == 1 ? q.z : q.x) / wide_km, y = (i == 0 ? q.z : i == 1 ? q.x : q.y) / wide_km;
        for (int n = 0; n < 2; ++n) {
            const double part = share[i] / sum * (n == 0 ? 1.0 - f : f);
            if (part <= 0.0) continue;
            const Vec3 o = lattice_hash(static_cast<int64_t>(k) + n, i, 17);
            const Sheet at = sheet_at(w, x + o.x, y + o.y);
            height += part * at.height;
            ridge += part * at.ridge;
            const Vec3 d = i == 0 ? Vec3{0.0, at.dx, at.dy} : i == 1 ? Vec3{at.dy, 0.0, at.dx} : Vec3{at.dx, at.dy, 0.0};
            slope = slope + d * (part / wide_km);
            power += part * part;
        }
    }
    const double lift = 1.0 / std::sqrt(std::max(power, 1e-6));  // two stretches mixed are no lower than one
    height *= lift;
    slope = slope * lift;
}

// The land's hard beds (terrain_relief.gdshaderinc has the same): m between two, and how much of that the cliff takes.
constexpr double kBedM = 230.0, kCliff = 0.16;

// How far the ground here stands in steps.
double tableland(const Vec3 &q, double height_m, double lean, double inland) {
    Vec3 d;
    const double where = noise_and_slope(q / 780.0 + Vec3{52.6, 52.6, 52.6}, d) + 0.5 * noise_and_slope(q / 260.0 + Vec3{9.9, 9.9, 9.9}, d);
    return 0.92 * inland * ease(0.02, 0.24, where) * ease(70.0, 190.0, height_m) * ease(5.0, 15.0, lean) * (1.0 - ease(16.0, 32.0, lean));
}

}  // namespace

bool WornLand::use(const uint8_t *bytes, size_t size) {
    if (g_worn) return true;
    uint32_t side = 0;
    float low = 0.0f, high = 0.0f;
    if (!bytes || size < 16 || std::memcmp(bytes, "WORN", 4) != 0) return false;
    std::memcpy(&side, bytes + 4, 4);
    std::memcpy(&low, bytes + 8, 4);
    std::memcpy(&high, bytes + 12, 4);
    if (side < 4 || side > 8192 || (side & (side - 1)) != 0 || !(high > low)) return false;
    const size_t n = static_cast<size_t>(side) * side;
    if (size != 16 + 3 * n) return false;
    auto w = std::make_unique<WornLand>();
    w->side = static_cast<int>(side);
    w->height.resize(n);
    w->ridge.resize(n);
    const uint8_t *h = bytes + 16, *r = h + 2 * n;
    for (size_t i = 0; i < n; ++i) {
        w->height[i] = low + (high - low) * static_cast<float>(h[2 * i] | (h[2 * i + 1] << 8)) / 65535.0f;
        w->ridge[i] = static_cast<float>(r[i]) / 127.5f - 1.0f;
    }
    g_worn = std::move(w);
    return true;
}

const WornLand *WornLand::in_use() { return g_worn.get(); }

Carved carve_land(const Vec3 &q, Vec3 slope, double height_m, double inland_km, double strength) {
    Carved out;
    const double raised = std::max(strength, 0.55) * ease(0.0, 90.0, height_m);
    if (raised <= 0.0) return out;
    const Vec3 up = normalize(q);
    const double inland = ease(-2.0, 34.0, inland_km);
    const double tall = std::clamp(height_m, 0.0, 3400.0);
    const auto shifted = [&](double lam, double by) { return q / lam + Vec3{by, by, by}; };
    Vec3 d;
    // Broad swells, which no stream made.
    const double swell = raised * inland * (20.0 + 0.060 * tall);
    double h = swell * noise_and_slope(shifted(170.0, 3.1), d);
    slope = slope + d * (swell / 170.0);
    const double calm = noise_and_slope(shifted(1150.0, 14.8), d);
    if (g_worn) {
        const Vec3 bent = q + Vec3{noise_and_slope(shifted(540.0, 5.2), d), noise_and_slope(shifted(540.0, 21.7), d), noise_and_slope(shifted(540.0, 33.9), d)} * 60.0;
        const double pick = 2.6 * noise_and_slope(shifted(1500.0, 40.3), d);
        const double lean = length(slope - up * dot(slope, up));
        const double tops = raised * (1.0 - 0.55 * ease(45.0, 130.0, lean)) * (0.60 + 0.40 * inland) * (62.0 + 0.140 * tall) * (0.27 + 0.83 * ease(0.8, 15.0, lean)) *
                            (0.34 + 1.10 * ease(-0.36, 0.46, calm));
        double wide, fine, r_wide, r_fine;
        Vec3 s;
        lay_sheet(*g_worn, up, bent, 640.0, pick, wide, s, r_wide);
        h += tops * wide;
        slope = slope + s * tops;
        slope = slope - up * dot(slope, up);
        // The same country again a tenth as wide, on the slopes above all.
        const double steep = length(slope);
        const double spurs = tops * 0.125 * (0.60 + 0.60 * ease(4.0, 45.0, steep)) + raised * std::min(0.24 * tall, 24.0) * ease(1.0, 34.0, steep) * (0.35 + 0.95 * ease(-0.38, 0.42, noise_and_slope(shifted(210.0, 27.4), d)));
        lay_sheet(*g_worn, up, q, 96.0, 7.0 + pick, fine, s, r_fine);
        h += spurs * fine;
        out.ridge = std::clamp(r_wide + 0.40 * r_fine, -1.0, 1.0) * ease(10.0, 140.0, tops);
    }
    // Tablelands: beds of hard rock hold the ground in steps, a cliff at the edge of each.
    const double steps = tableland(q, height_m + h, length(slope - up * dot(slope, up)), inland);
    if (steps > 0.0) {
        const double at = (height_m + h + 150.0 * noise_and_slope(shifted(105.0, 71.3), d)) / kBedM, bed = std::floor(at), f = at - bed;
        const double hard = ease(0.62, 0.90, lattice_hash(static_cast<int64_t>(bed), 5, 71).x) * ease(-0.12, 0.30, noise_and_slope(shifted(44.0, 13.7), d));
        h += steps * hard * kBedM * (ease(0.5 - kCliff, 0.5 + kCliff, f) - f);
    }
    // Low ground is not cut deeper than it stands, nor does it carry peaks.
    const double most = h > 0.0 ? 30.0 + 1.6 * height_m : 0.85 * height_m;
    out.add_m = h / (1.0 + std::abs(h) / std::max(most, 1.0));
    return out;
}

double mountain_strength(double height_m, double rise_m) {
    return ease(700.0, 2700.0, height_m) * (0.30 + 0.70 * ease(200.0, 900.0, rise_m));
}

double rock_hardness(const Vec3 &q) {
    const auto soft = [&](double lam, double by) {
        constexpr double kJoin = 24.0;  // (as far as the painter's noise texture runs before it repeats)
        const auto wrap = [](double x) { return x - std::floor(x / kJoin) * kJoin; };
        return joined_noise({wrap(q.x / lam + by), wrap(q.y / lam + by), wrap(q.z / lam + by)}, 24)[0];
    };
    const double mid = soft(420.0, 8.1);
    const double a = 1.25 * soft(1500.0, 2.7) + 0.55 * mid, b = 1.25 * soft(1100.0, 31.3) + 0.45 * mid;
    const double granite = ease(0.05, 0.50, -a), basalt = ease(0.18, 0.58, -b), limestone = ease(0.12, 0.55, b);
    return 0.90 + 0.25 * std::max(granite, basalt) - 0.12 * limestone * (1.0 - granite);
}

double mountains_m(const Vec3 &q, double height_m, double rise_m, double strength) {
    const double lift = mountain_strength(height_m, rise_m) * std::clamp(strength, 0.0, 1.3);
    if (lift <= 0.0 || !g_worn) return 0.0;
    const Vec3 up = normalize(q);
    const double hard = rock_hardness(q);
    Vec3 d, s;
    const auto noise = [&](double lam, double by) { return noise_and_slope(q / lam + Vec3{by, by, by}, d); };
    // (the sheet is read from another stretch every few tens of km, and a little bent, so that no range repeats)
    const Vec3 bent = q + Vec3{noise(31.0, 4.4), noise(31.0, 15.9), noise(31.0, 27.3)} * 2.2;
    const double pick = 31.0 + 4.5 * noise(170.0, 61.7);
    double z, ridge;
    lay_sheet(*g_worn, up, bent, 52.0, pick, z, s, ridge);
    // Its valleys are filled to a floor at the country's own height, where the rivers, lakes and towns are: a
    // stream's narrow one lower down, and a broad trough in the high country, where ice has been.
    const double floor = -0.85 + 0.40 * ease(2200.0, 3800.0, height_m), round = 0.28, over = z - floor;
    const double stands = over >= round ? over : over <= -round ? 0.0 : (over + round) * (over + round) / (4.0 * round);
    const double face = std::clamp((over + round) / (2.0 * round), 0.0, 1.0);
    const double high = 430.0 * lift * hard;
    double h = high * stands;
    // Spurs and gullies on its sides, and crags on the steep of those. Hard rock breaks sharper.
    const double lean = high * face * length(s - up * dot(s, up));
    const double spurs = 72.0 * lift * hard * ease(70.0, 380.0, lean);
    if (spurs > 0.0) {
        lay_sheet(*g_worn, up, q, 13.7, 9.0 + pick, z, s, ridge);
        h += spurs * z * face;
        const double crags = 11.0 * lift * hard * hard * ease(150.0, 480.0, lean);
        if (crags > 0.0) {
            lay_sheet(*g_worn, up, q, 3.1, 23.0 + 9.0 * noise(7.0, 9.2), z, s, ridge);
            h += crags * z * face;
        }
    }
    return h;
}

std::array<double, 4> joined_noise(const Vec3 &p, int cells) {
    Vec3 d;
    const double v = noise_and_slope(p, d, cells);
    return {v, d.x, d.y, d.z};
}

}  // namespace societas
