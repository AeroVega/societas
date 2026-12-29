#include "societas/util/noise.h"

#include <algorithm>
#include <cmath>
#if defined(__SSE2__)
#include <emmintrin.h>
#endif

#include "societas/util/rng.h"

namespace societas {

namespace {
inline double fade(double t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); }
inline double lerp(double t, double a, double b) { return a + t * (b - a); }
// The sixteen slopes, as the shares of x, y and z in each. (A table and no branches: which slope comes next
// cannot be guessed, and wrong guesses took most of the time.)
constexpr double kSlopes[16][3] = {{1, 1, 0}, {-1, 1, 0}, {1, -1, 0}, {-1, -1, 0}, {1, 0, 1}, {-1, 0, 1}, {1, 0, -1}, {-1, 0, -1},
                                   {0, 1, 1}, {0, -1, 1}, {0, 1, -1}, {0, -1, -1}, {1, 1, 0}, {0, -1, 1}, {-1, 1, 0}, {0, -1, -1}};
inline double grad(int hash15, double x, double y, double z) {
    const double *s = kSlopes[hash15];
    return s[0] * x + s[1] * y + s[2] * z;
}
// std::floor is a call into the library on the plainest processors this is built for.
inline int floor_int(double x) {
    const int i = static_cast<int>(x);
    return i - (x < i);
}

#if defined(__SSE2__)
inline __m128d fade2(__m128d t) {
    const __m128d c6 = _mm_set1_pd(6.0);
    const __m128d c15 = _mm_set1_pd(15.0);
    const __m128d c10 = _mm_set1_pd(10.0);
    const __m128d t2 = _mm_mul_pd(t, t);
    const __m128d t3 = _mm_mul_pd(t2, t);
    const __m128d inner = _mm_add_pd(_mm_mul_pd(t, _mm_sub_pd(_mm_mul_pd(t, c6), c15)), c10);
    return _mm_mul_pd(t3, inner);
}

inline __m128d lerp2(__m128d t, __m128d a, __m128d b) {
    return _mm_add_pd(a, _mm_mul_pd(t, _mm_sub_pd(b, a)));
}

inline __m128d grad2(int h0, int h1, __m128d x, __m128d y, __m128d z) {
    const double *s0 = kSlopes[h0];
    const double *s1 = kSlopes[h1];
    const __m128d sx = _mm_set_pd(s1[0], s0[0]);
    const __m128d sy = _mm_set_pd(s1[1], s0[1]);
    const __m128d sz = _mm_set_pd(s1[2], s0[2]);
    return _mm_add_pd(_mm_add_pd(_mm_mul_pd(sx, x), _mm_mul_pd(sy, y)), _mm_mul_pd(sz, z));
}

inline __m128d at2_sse(const uint8_t *perm, const uint8_t *perm15, const Vec3 &p0, const Vec3 &p1) {
    const int ix0 = floor_int(p0.x), iy0 = floor_int(p0.y), iz0 = floor_int(p0.z);
    const int ix1 = floor_int(p1.x), iy1 = floor_int(p1.y), iz1 = floor_int(p1.z);
    const int X0 = ix0 & 255, Y0 = iy0 & 255, Z0 = iz0 & 255;
    const int X1 = ix1 & 255, Y1 = iy1 & 255, Z1 = iz1 & 255;
    const __m128d x = _mm_set_pd(p1.x - ix1, p0.x - ix0);
    const __m128d y = _mm_set_pd(p1.y - iy1, p0.y - iy0);
    const __m128d z = _mm_set_pd(p1.z - iz1, p0.z - iz0);
    const __m128d one = _mm_set1_pd(1.0);
    const __m128d xm1 = _mm_sub_pd(x, one);
    const __m128d ym1 = _mm_sub_pd(y, one);
    const __m128d zm1 = _mm_sub_pd(z, one);
    const __m128d u = fade2(x), v = fade2(y), w = fade2(z);
    const int A0 = perm[X0] + Y0, AA0 = perm[A0] + Z0, AB0 = perm[A0 + 1] + Z0;
    const int B0 = perm[X0 + 1] + Y0, BA0 = perm[B0] + Z0, BB0 = perm[B0 + 1] + Z0;
    const int A1 = perm[X1] + Y1, AA1 = perm[A1] + Z1, AB1 = perm[A1 + 1] + Z1;
    const int B1 = perm[X1 + 1] + Y1, BA1 = perm[B1] + Z1, BB1 = perm[B1 + 1] + Z1;
    const __m128d c0 = lerp2(v,
                             lerp2(u, grad2(perm15[AA0], perm15[AA1], x, y, z), grad2(perm15[BA0], perm15[BA1], xm1, y, z)),
                             lerp2(u, grad2(perm15[AB0], perm15[AB1], x, ym1, z), grad2(perm15[BB0], perm15[BB1], xm1, ym1, z)));
    const __m128d c1 = lerp2(v,
                             lerp2(u, grad2(perm15[AA0 + 1], perm15[AA1 + 1], x, y, zm1), grad2(perm15[BA0 + 1], perm15[BA1 + 1], xm1, y, zm1)),
                             lerp2(u, grad2(perm15[AB0 + 1], perm15[AB1 + 1], x, ym1, zm1), grad2(perm15[BB0 + 1], perm15[BB1 + 1], xm1, ym1, zm1)));
    return lerp2(w, c0, c1);
}
#endif
}  // namespace

GradientNoise::GradientNoise(uint64_t seed) {
    Rng rng(seed ^ 0x6E6F697365ull);
    std::array<uint8_t, 256> p;
    for (int i = 0; i < 256; ++i) p[i] = static_cast<uint8_t>(i);
    for (int i = 255; i > 0; --i) {  // Fisher-Yates with the owned generator
        const int j = static_cast<int>(rng.below(static_cast<uint32_t>(i + 1)));
        std::swap(p[i], p[j]);
    }
    for (int i = 0; i < 512; ++i) {
        perm_[i] = p[i & 255];
        perm15_[i] = static_cast<uint8_t>(perm_[i] & 15);
    }
}

double GradientNoise::at(const Vec3 &pos) const {
    const int ix = floor_int(pos.x), iy = floor_int(pos.y), iz = floor_int(pos.z);
    const int X = ix & 255, Y = iy & 255, Z = iz & 255;
    const double x = pos.x - ix, y = pos.y - iy, z = pos.z - iz;
    const double u = fade(x), v = fade(y), w = fade(z);
    const int A = perm_[X] + Y, AA = perm_[A] + Z, AB = perm_[A + 1] + Z;
    const int B = perm_[X + 1] + Y, BA = perm_[B] + Z, BB = perm_[B + 1] + Z;
    return lerp(w,
                lerp(v, lerp(u, grad(perm15_[AA], x, y, z), grad(perm15_[BA], x - 1, y, z)),
                     lerp(u, grad(perm15_[AB], x, y - 1, z), grad(perm15_[BB], x - 1, y - 1, z))),
                lerp(v, lerp(u, grad(perm15_[AA + 1], x, y, z - 1), grad(perm15_[BA + 1], x - 1, y, z - 1)),
                     lerp(u, grad(perm15_[AB + 1], x, y - 1, z - 1), grad(perm15_[BB + 1], x - 1, y - 1, z - 1))));
}

double GradientNoise::fbm(const Vec3 &p, int octaves, double lacunarity, double gain) const {
    double sum = 0.0, amp = 1.0, norm = 0.0, freq = 1.0;
    int o = 0;
#if defined(__SSE2__)
    for (; o + 1 < octaves; o += 2) {
        const Vec3 off0{17.31 * o, -9.17 * o, 5.71 * o};
        const Vec3 p0 = p * freq + off0;
        const double amp0 = amp;
        amp *= gain;
        freq *= lacunarity;
        const Vec3 off1{17.31 * (o + 1), -9.17 * (o + 1), 5.71 * (o + 1)};
        const Vec3 p1 = p * freq + off1;
        const __m128d r = at2_sse(perm_.data(), perm15_.data(), p0, p1);
        sum += amp0 * _mm_cvtsd_f64(r);
        norm += amp0;
        sum += amp * _mm_cvtsd_f64(_mm_unpackhi_pd(r, r));
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
#endif
    for (; o < octaves; ++o) {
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
