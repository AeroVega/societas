#pragma once
#include <cstdint>

namespace societas {

// Seeded pseudo-random generator owned by whoever needs it (never global).
// SplitMix64 for seeding and mixing, xoshiro256** for the stream. Both are
// fully specified integer algorithms, so streams are identical on every
// platform and run.
inline uint64_t splitmix64(uint64_t &state) {
    uint64_t z = (state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

// Stateless mix of a value, for hashing coordinates and seeds together.
inline uint64_t hash64(uint64_t x) {
    uint64_t s = x;
    return splitmix64(s);
}

class Rng {
public:
    explicit Rng(uint64_t seed = 0) { reseed(seed); }

    void reseed(uint64_t seed) {
        uint64_t s = seed;
        for (auto &v : s_) v = splitmix64(s);
    }

    uint64_t next_u64() {
        const uint64_t result = rotl(s_[1] * 5, 7) * 9;
        const uint64_t t = s_[1] << 17;
        s_[2] ^= s_[0];
        s_[3] ^= s_[1];
        s_[1] ^= s_[2];
        s_[0] ^= s_[3];
        s_[2] ^= t;
        s_[3] = rotl(s_[3], 45);
        return result;
    }

    // Uniform double in [0, 1).
    double next_double() { return static_cast<double>(next_u64() >> 11) * (1.0 / 9007199254740992.0); }
    double uniform(double lo, double hi) { return lo + (hi - lo) * next_double(); }
    // Uniform integer in [0, n).
    uint32_t below(uint32_t n) { return static_cast<uint32_t>((next_u64() >> 32) * n >> 32); }

private:
    static uint64_t rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
    uint64_t s_[4];
};

}  // namespace societas
