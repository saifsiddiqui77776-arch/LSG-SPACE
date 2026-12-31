#pragma once
#include "Universe/Galaxy.h"
#include "Universe/Sky.h"

namespace lsg::universe {
enum class Gas { Emission, Reflection, Dark, Planetary, Remnant };
struct Nebula {
    Seed seed;
    Gas type;
    Vec3d centerPc;
    double radiusPc, density;
};

inline Nebula nebula(const Galaxy& g,uint32_t index) {
    const Seed seed=mix(g.seed^mix(0x4741530000000000ULL+index));
    Random r{seed};
    const Gas type=Gas(index%5);
    const bool young=index%5<3;
    const auto center=young && g.shape!=Shape::Elliptical ? g.disk(r,true,type==Gas::Dark)*g.radiusPc :
                                                          g.site(index).pc;
    return {seed,type,center,type==Gas::Planetary ? r.range(.2,1.1) : r.range(8,64),
            r.range(.55,1)*(!young ? 1 : g.dust)};
}

struct SkyFeatures {
    Galaxy distant;
    Nebula cloud;
    Vec3d observerPc;
};

// Compose a local cloud with a distant galaxy portrait. The angular sizes
// are illustrative, independent of the intergalactic position scale.
inline SkyFeatures skyFeatures(Seed seed,uint32_t hostIndex,uint32_t view,Vec3d observerPc) {
    const auto g=galaxy(seed,hostIndex);
    auto gas=nebula(g,view%5);
    Random r{gas.seed};
    const auto aim=sky::fromWorld({r.range(.21,.4),r.range(-.08,.11),-1});
    gas.centerPc=observerPc+aim*(gas.radiusPc/r.range(.24,.39));
    return {galaxy(seed,view+6),gas,observerPc};
}
} // namespace lsg::universe
