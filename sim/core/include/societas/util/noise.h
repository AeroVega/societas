#pragma once
#include <array>
#include <cstdint>

#include "societas/util/vec3.h"

namespace societas {

// Seeded 3D gradient noise (Perlin's improved noise with a seeded
// permutation). A continuous function of position, so anything sampled from
// it on the sphere looks the same at every grid resolution.
class GradientNoise {
public:
    explicit GradientNoise(uint64_t seed);

    // Roughly in [-1, 1].
    double at(const Vec3 &p) const;
    // Fractal sum of octaves, normalized to roughly [-1, 1].
    double fbm(const Vec3 &p, int octaves, double lacunarity = 2.0, double gain = 0.5) const;
    // Ridged multifractal in [0, 1]: sharp crests where the noise crosses zero.
    double ridged(const Vec3 &p, int octaves, double lacunarity = 2.0, double gain = 0.5) const;

private:
    std::array<uint8_t, 512> perm_;
    std::array<uint8_t, 512> perm15_;
};

}  // namespace societas
