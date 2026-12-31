#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>
#include "Universe/Sky.h"

namespace lsg {
struct Star { float x, y, z, r, g, b, size; };

// Approximate linear RGB swatches from cool red to hot blue-white.
// Peak-normalized so the apparent magnitude controls brightness independently.
inline Vec3d stellarTint(float kelvin) {
    constexpr float temperatures[]{2800,4200,5800,7500,10500,22000};
    constexpr Vec3d colors[]{{1,.30,.09},{1,.58,.32},{1,.89,.74},
                             {.84,.90,1},{.57,.72,1},{.35,.54,1}};
    for (int i=1; i<6; ++i) {
        if (kelvin <= temperatures[i]) {
            const double t = std::max(0.f,(kelvin-temperatures[i-1])/(temperatures[i]-temperatures[i-1]));
            return colors[i-1]*(1-t) + colors[i]*t;
        }
    }
    return colors[5];
}

inline float relativeFlux(float magnitude) {
    return std::pow(10.f, -0.4f*(magnitude-4.f));
}

// Synthetic apparent magnitudes, with many faint sources and a few bright ones.
// Draw each record independently so smaller cache tiers preserve the prefix.
inline void fillStarField(uint32_t seed, std::span<Star> out) {
    uint32_t s = seed ? seed : 1;
    auto rnd = [&s] {  // xorshift32, value in [0,1)
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (s >> 8) * (1.0f / 16777216.0f);
    };
    for (auto& star : out) {
        const float longitude = 6.2831853f*rnd();
        float y = 2*rnd()-1;
        // A uniform sphere plus an overdensity along the same plane as the dust.
        if (rnd() < .39f) y = (y+rnd()+rnd()-1)*.135f;
        const float q = std::sqrt(1-y*y);
        const Vec3d p = sky::toWorld({q*std::sin(longitude),y,-q*std::cos(longitude)})*50;
        const float t = rnd();
        const auto tint = stellarTint(2900 + 5300*t + 13400*std::pow(t,9.f));
        const float brightness = std::pow(rnd(),4.f);
        const float magnitude = 6.45f - 5.25f*brightness;
        const float flux = relativeFlux(magnitude);
        star = {float(p.x),float(p.y),float(p.z),float(tint.x)*flux,float(tint.y)*flux,
                float(tint.z)*flux,1.55f+2.85f*brightness};
    }
}

inline std::vector<Star> makeStarField(uint32_t seed, int count) {
    if (count <= 0) return {};
    std::vector<Star> out(count);
    fillStarField(seed, out);
    return out;
}
}
