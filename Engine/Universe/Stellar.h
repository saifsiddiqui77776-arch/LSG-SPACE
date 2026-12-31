#pragma once
#include "Universe/Galaxy.h"
#include "Astronomy/System.h"

namespace lsg::universe {
enum class Stage { RedDwarf, Yellow, White, BlueGiant, RedGiant, Supergiant, WhiteDwarf, Neutron, Protostar };
struct Stellar {
    Seed seed;
    Stage stage;
    char spectral;
    double massSolar, radiusSolar, kelvin, luminositySolar, ageGyr;
    astro::Body primary() const {
        return {"Primary",astro::Type::Star,0,massSolar*astro::solarMassKg,radiusSolar*astro::solarRadiusKm};
    }
};

inline Stellar stellar(const Galaxy& g,uint32_t index) {
    // Illustrative, brightness-biased sample. Columns: cumulative probability,
    // mass, radius, temperature and age bounds. Compact remnants use D/N tags.
    struct Range { double limit,m0,m1,r0,r1,t0,t1,a0,a1; };
    constexpr Range ranges[]{
        {.51,.1,.6,.14,.62,2600,3900,.05,13},
        {.76,.72,1.15,.78,1.23,4850,6200,.05,6},
        {.91,1.16,2.6,1.25,2.5,6300,10400,.01,.65},
        {.93,8,18,5,13,14000,31500,.001,.009},
        {.96,.86,2,12,85,3100,4800,1.5,11},
        {.965,10,30,180,810,3300,5400,.003,.018},
        {.988,.5,1.2,.008,.015,4800,26000,1,13},
        {.99,1.2,2.1,1.55e-5,2e-5,1e5,9e5,.001,1},
        {1,.14,1.4,1.6,4,2500,4900,.00001,.001}
    };
    const Seed seed=mix(g.seed^mix(0x5354415200000000ULL+index));
    Random r{seed};
    const double p=r.unit();
    int k=0;
    while (p>=ranges[k].limit) ++k;
    const auto& row=ranges[k];
    const double f=r.unit(), t=std::lerp(row.t0,row.t1,f);
    const double radius=std::lerp(row.r0,row.r1,k<4 ? f : r.unit());
    const double mass=std::lerp(row.m0,row.m1,k<4 ? f : r.unit());
    const char spectral=k==6 ? 'D' : k==7 ? 'N' : t>=30000 ? 'O' : t>=10000 ? 'B' :
                        t>=7500 ? 'A' : t>=6000 ? 'F' : t>=5200 ? 'G' : t>=3700 ? 'K' : 'M';
    const double ratio=t/5772;
    return {seed,Stage(k),spectral,mass,radius,t,radius*radius*ratio*ratio*ratio*ratio,r.range(row.a0,row.a1)};
}
} // namespace lsg::universe
