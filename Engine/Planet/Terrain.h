#pragma once
#include <algorithm>
#include "Planet/Mesh.h"

namespace lsg::planet {
inline constexpr float relief = 0.022f;

// Sample a continuous 3D field on the unit sphere. All octaves use the
// same coordinates at a shared sample, independent of face and LOD.
struct Terrain {
    uint32_t seed = 31982;
    float seaOffset=0, amplitude=1;
    bool operator==(const Terrain&) const = default;

    double noise(Vec3d p) const {
        auto fade = [](double x) { return x*x*(3-2*x); };
        const int x = int(std::floor(p.x)), y = int(std::floor(p.y)), z = int(std::floor(p.z));
        const double u = fade(p.x-x), v = fade(p.y-y), w = fade(p.z-z);
        auto value = [&](int i,int j,int k) {
            uint32_t n = seed ^ (uint32_t(x+i)*0x9e3779b9u) ^ (uint32_t(y+j)*0x85ebca6bu)
                              ^ (uint32_t(z+k)*0xc2b2ae35u);
            n ^= n >> 16;
            n *= 0x7feb352du;
            n ^= n >> 15;
            n *= 0x846ca68bu;
            n ^= n >> 16;
            return n*(2.0/4294967295.0)-1;
        };
        auto plane = [&](int k) {
            return (1-v)*((1-u)*value(0,0,k)+u*value(1,0,k))
                      + v*((1-u)*value(0,1,k)+u*value(1,1,k));
        };
        return (1-w)*plane(0)+w*plane(1);
    }

    float operator()(Vec3d n) const {
        if (amplitude==0) return 0;
        Vec3d p = n*2.85 + Vec3d{7.3,13.9,4.5};
        const double warp = noise(p*1.7);
        p = p + Vec3d{0.36,-0.31,0.42}*warp;
        double land = -0.09, weight = 0.78;
        for (int i=0; i<7; ++i) {
            land += weight*noise(p);
            weight *= 0.54;
            p = p*2.07;
        }
        double ridge = 1-std::abs(noise(n*15+Vec3d{warp,warp,0}));
        ridge *= ridge;
        const double peaks = std::clamp((land-0.12)*2.5,0.0,1.0)*ridge*ridge;
        return std::clamp(float(0.012*land+0.014*peaks)*amplitude+seaOffset,-relief,relief);
    }
};
} // namespace lsg::planet
