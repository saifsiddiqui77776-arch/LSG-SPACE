#pragma once
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace lsg {
struct Star { float x, y, z, r, g, b, size; };

// Deterministic: same seed gives the same sky. Colours are artistic, not catalogue data.
inline void fillStarField(uint32_t seed, std::span<Star> out) {
    uint32_t s = seed ? seed : 1;
    auto rnd = [&s] {  // xorshift32, value in [0,1)
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (s >> 8) * (1.0f / 16777216.0f);
    };
    for (auto& star : out) {
        const float z = 2 * rnd() - 1, a = 6.2831853f * rnd(), q = std::sqrt(1 - z * z);
        const float t = rnd(), b = rnd();
        star = {50 * q * std::cos(a), 50 * q * std::sin(a), 50 * z,
                t < 0.5f ? 1.0f : 0.65f, 0.8f, t < 0.5f ? 0.6f : 1.0f,
                1.5f + 5 * b * b * b};
    }
}

inline std::vector<Star> makeStarField(uint32_t seed, int count) {
    if (count <= 0) return {};
    std::vector<Star> out(count);
    fillStarField(seed, out);
    return out;
}
}
