#pragma once
#include <cmath>
#include <cstdint>
#include "Astronomy/Units.h"
#include "Mathematics/Vec3.h"

namespace lsg::universe {
using Seed = uint64_t;
inline constexpr Seed defaultSeed = 20261231;
// SplitMix64 finalizer. Each indexed sample owns its stream, so generating a
// small prefix or skipping a whole branch never changes another sample.
constexpr Seed mix(Seed x) {
    x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;
    x=(x^(x>>27))*0x94d049bb133111ebULL;
    return x^(x>>31);
}
struct Random {
    Seed state;
    double unit() { return (mix(state+=0x9e3779b97f4a7c15ULL)>>11)*0x1p-53; }
    double range(double a,double b) { return a+(b-a)*unit(); }
    double scatter() {
        const double a=unit(), b=unit(), c=unit();
        return a+b+c-1.5;
    }
    Vec3d ball() {
        const double y=range(-1,1), a=unit()*2*units::kPi, r=std::sqrt(1-y*y);
        return Vec3d{r*std::cos(a),y,r*std::sin(a)}*std::cbrt(unit());
    }
};

enum class Shape { Spiral, Barred, Elliptical, Lenticular, Irregular, Dwarf };
enum class Region { Core, Disk, Arm, Bar, Cluster, Halo };
struct Site { Vec3d pc; Region region; };
struct Galaxy {
    Seed seed;
    Shape shape;
    Vec3d centerMpc;
    double radiusPc, winding, phase, dust;
    uint32_t systems, arms;

    // Logarithmic arms in XZ, +Y north. Dust lies just inside the bright ridge.
    Vec3d disk(Random& r,bool onArm,bool lane=false) const {
        const double inner=shape==Shape::Barred ? .28 : .09;
        const double radial=r.range(inner,1), height=r.scatter();
        double a=r.unit()*2*units::kPi;
        if (onArm && arms) {
            a=phase+std::floor(r.unit()*arms)*2*units::kPi/arms+winding*std::log(radial/inner)
              +(lane ? -.13 : 0)+r.scatter()*(lane ? .06 : .26);
        }
        return {radial*std::cos(a),height*(lane ? .012 : .046),radial*std::sin(a)};
    }

    Site site(uint32_t index) const {
        Random r{mix(seed+index)};
        const double t=r.unit();
        const bool diffuse=shape==Shape::Irregular || shape==Shape::Dwarf;
        if (t<.055) return {r.ball()*radiusPc*1.45,Region::Halo};
        if (t<(diffuse ? .53 : .14)) {
            Random group{mix(seed^0x434c5553544552ULL^(index%(diffuse ? 7u : 48u)))};
            auto center=diffuse || shape==Shape::Elliptical ? group.ball()*.8 : disk(group,true);
            return {(center+r.ball()*(diffuse ? .19 : .014))*radiusPc,Region::Cluster};
        }
        if (diffuse || shape==Shape::Elliptical || t<.28) {
            Vec3d p=r.ball();
            p.y*=shape==Shape::Dwarf ? .84 : .56;
            p.z*=.82;
            const double scale=diffuse ? 1 : (shape==Shape::Elliptical ? r.unit() : .17)*r.unit();
            return {p*(scale*radiusPc),Region::Core};
        }
        if (shape==Shape::Barred && t<.42) {
            const double x=r.range(-.3,.3), z=r.scatter()*.058;
            const double c=std::cos(phase), s=std::sin(phase);
            return {Vec3d{x*c-z*s,r.scatter()*.04,x*s+z*c}*radiusPc,Region::Bar};
        }
        const bool arm=arms && t>.55;
        return {disk(r,arm)*radiusPc,arm ? Region::Arm : Region::Disk};
    }
};

inline Galaxy galaxy(Seed root,uint32_t index) {
    const Seed seed=mix(root^mix(0x47414c0000000000ULL+index));
    Random r{seed};
    const Shape shape=Shape(index%6);
    const Vec3d cell{double(index%1024),double(index/1024%1024),double(index>>20)};
    const double radius=shape==Shape::Dwarf ? r.range(350,2300) : r.range(4500,31000);
    const uint32_t arms=shape==Shape::Barred ? 2 : shape==Shape::Spiral ? 2+uint32_t(r.unit()*3) : 0;
    return {seed,shape,cell*2+r.ball()*.72,radius,r.range(1.6,3.5),r.unit()*2*units::kPi,
            r.range(.43,1)*(shape==Shape::Elliptical ? .06 : 1),
            uint32_t(radius*r.range(22,119)),arms};
}
} // namespace lsg::universe
