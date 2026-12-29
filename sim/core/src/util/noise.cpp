#include "societas/util/noise.h"

#include <algorithm>
#include <cmath>

#include "societas/util/rng.h"

namespace societas {

namespace {
inline double fade(double t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); }
inline double lerp(double t, double a, double b) { return a + t * (b - a); }
// The sixteen slopes, as the shares of x, y and z in each. (A table and no branches: which slope comes next
// cannot be guessed, and wrong guesses took most of the time.)
constexpr double kSlopes[16][3] = {{1, 1, 0}, {-1, 1, 0}, {1, -1, 0}, {-1, -1, 0}, {1, 0, 1}, {-1, 0, 1}, {1, 0, -1}, {-1, 0, -1},
                                   {0, 1, 1}, {0, -1, 1}, {0, 1, -1}, {0, -1, -1}, {1, 1, 0}, {0, -1, 1}, {-1, 1, 0}, {0, -1, -1}};
inline double grad(int hash, double x, double y, double z) {
    const double *s = kSlopes[hash & 15];
    return s[0] * x + s[1] * y + s[2] * z;
}
// std::floor is a call into the library on the plainest processors this is built for.
inline int floor_int(double x) {
    const int i = static_cast<int>(x);
    return i - (x < i);
}
}  // namespace

GradientNoise::GradientNoise(uint64_t seed) {
    Rng rng(seed ^ 0x6E6F697365ull);
    std::array<uint8_t, 256> p;
    for (int i = 0; i < 256; ++i) p[i] = static_cast<uint8_t>(i);
    for (int i = 255; i > 0; --i) {  // Fisher-Yates with the owned generator
        const int j = static_cast<int>(rng.below(static_cast<uint32_t>(i + 1)));
        std::swap(p[i], p[j]);
    }
    for (int i = 0; i < 512; ++i) perm_[i] = p[i & 255];
}

double GradientNoise::at(const Vec3 &pos) const {
    const int ix = floor_int(pos.x), iy = floor_int(pos.y), iz = floor_int(pos.z);
    const int X = ix & 255, Y = iy & 255, Z = iz & 255;
    const double x = pos.x - ix, y = pos.y - iy, z = pos.z - iz;
    const double u = fade(x), v = fade(y), w = fade(z);
    const int A = perm_[X] + Y, AA = perm_[A] + Z, AB = perm_[A + 1] + Z;
    const int B = perm_[X + 1] + Y, BA = perm_[B] + Z, BB = perm_[B + 1] + Z;
    return lerp(w,
                lerp(v, lerp(u, grad(perm_[AA], x, y, z), grad(perm_[BA], x - 1, y, z)),
                     lerp(u, grad(perm_[AB], x, y - 1, z), grad(perm_[BB], x - 1, y - 1, z))),
                lerp(v, lerp(u, grad(perm_[AA + 1], x, y, z - 1), grad(perm_[BA + 1], x - 1, y, z - 1)),
                     lerp(u, grad(perm_[AB + 1], x, y - 1, z - 1), grad(perm_[BB + 1], x - 1, y - 1, z - 1))));
}

double GradientNoise::fbm(const Vec3 &p, int octaves, double lacunarity, double gain) const {
    double sum = 0.0, amp = 1.0, norm = 0.0, freq = 1.0;
    for (int o = 0; o < octaves; ++o) {
        // Offset each octave so their lattices do not line up.
        const Vec3 off{17.31 * o, -9.17 * o, 5.71 * o};
        sum += amp * at(p * freq + off);
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return sum / norm;
}

double GradientNoise::ridged(const Vec3 &p, int octaves, double lacunarity, double gain) const {
    double sum = 0.0, amp = 1.0, norm = 0.0, freq = 1.0, weight = 1.0;
    for (int o = 0; o < octaves; ++o) {
        const Vec3 off{-3.71 * o, 11.13 * o, 7.77 * o};
        double r = 1.0 - std::fabs(at(p * freq + off));
        r = r * r * weight;
        weight = std::min(1.0, std::max(0.0, r * 2.0));
        sum += amp * r;
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return sum / norm;
}

}  // namespace societas
