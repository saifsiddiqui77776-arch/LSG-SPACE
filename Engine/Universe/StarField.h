#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>
#include "Universe/Sky.h"
#include "Universe/Stellar.h"
#include "Universe/Address.h"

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

// Mix a nearby volume with distant galactic sites. Compress apparent flux so
// unresolved distant populations remain visible at small mobile resolutions.
inline void fillStarField(universe::Location location,std::span<Star> out) {
    const auto g=location.host();
    const auto observer=location.observer(g);
    uint32_t index=0;
    for (auto& star : out) {
        ++index;
        if (location.systemIndex==index) ++index;
        const auto source=universe::stellar(g,index);
        universe::Random r{universe::mix(source.seed+1)^universe::mix(location.systemIndex.value_or(0))};
        auto delta=g.site(index).pc-observer;
        if (r.unit()<.71 || delta.length()<1e-6) delta=r.ball()*90;
        if (delta.length()<1e-6) delta={0,0,-1};
        const double distance=delta.length();
        const Vec3d p=sky::toWorld(delta)*(50/distance);
        const auto tint=stellarTint(float(source.kelvin));
        const double fluxAtTenPc=100*source.luminositySolar/(distance*distance);
        const double factor=std::clamp(.57+.075*std::log10(fluxAtTenPc),.05,1.);
        const float brightness=std::min(1.f,float(std::pow(r.unit(),3)*(.45+factor)));
        const float magnitude = 6.45f - 5.25f*brightness;
        const float flux = relativeFlux(magnitude);
        star = {float(p.x),float(p.y),float(p.z),float(tint.x)*flux,float(tint.y)*flux,
                float(tint.z)*flux,1.55f+2.85f*brightness};
    }
}

inline void fillStarField(universe::Seed seed, std::span<Star> out) {
    fillStarField(universe::Location{seed,0,{}},out);
}

inline std::vector<Star> makeStarField(universe::Seed seed, int count) {
    if (count <= 0) return {};
    std::vector<Star> out(count);
    fillStarField(seed, out);
    return out;
}
}
