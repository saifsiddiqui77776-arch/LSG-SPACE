#include <cstdio>
#include "Astronomy/System.h"
#include "Astronomy/Units.h"
#include "Astronomy/Clock.h"
using namespace lsg::astro;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main() {
    Clock coarse,fine;
    for (int i=0; i<600; ++i) coarse.advance(1./30);
    for (int i=0; i<2400; ++i) fine.advance(1./120);
    CHECK(coarse.seconds()==fine.seconds());
    CHECK(!fine.seek(NAN) && !fine.seek(1e14));
    CHECK(fine.seek(1e11));
    fine.normal();
    fine.slower();
    for (int i=0; i<120; ++i) fine.advance(1./120);
    fine.advance(-1);
    fine.advance(INFINITY);
    CHECK(fine.seconds()==1e11+0.25);
    CHECK(validSystem(amber));
    auto broken=amber;
    broken[1].parent=1;
    CHECK(!validSystem(broken));
    broken=amber;
    broken[1].type=Type::Moon;
    CHECK(!validSystem(broken));
    broken=amber;
    broken[0].massKg=NAN;
    CHECK(!validSystem(broken));
    broken=amber;
    broken[1].name=broken[0].name;
    CHECK(!validSystem(broken));
    const Orbit earth{lsg::units::kKmPerAu,0.0167};
    CHECK(std::abs(earth.period(solarMassKg)/day-365.25)<0.02);
    CHECK(!earth.at(NAN,solarMassKg) && !earth.at(0,-1));
    Orbit invalid=earth;
    invalid.eccentricity=1;
    CHECK(!invalid.at(1,solarMassKg));
    for (double e : {0.,0.08,0.87,0.9999}) {
        const Orbit orbit{15e6,e,0.51,0.3,0.2};
        const double p=orbit.period(solarMassKg), a=orbit.axisKm;
        const auto start=orbit.at(0,solarMassKg).value();
        CHECK(std::abs(start.km.length()-a*(1-e))<1e-7);
        CHECK(std::abs(orbit.at(p/2,solarMassKg)->km.length()-a*(1+e))<1e-7);
        CHECK((orbit.at(-p,solarMassKg)->km-start.km).length()<1e-7);
        const auto h=start.km.cross(start.kmPerSec);
        CHECK(std::abs(h.y/h.length()-std::cos(orbit.inclination))<1e-12);
        for (int i=-80; i<=80; ++i) {
            const auto s=orbit.at(i*p/80,solarMassKg).value();
            CHECK((s.km.cross(s.kmPerSec)-h).length()<h.length()*1e-9);
            const double energy=s.kmPerSec.dot(s.kmPerSec)/2-G*solarMassKg/s.km.length();
            CHECK(std::abs(energy/(-G*solarMassKg/(2*a))-1)<1e-8);
        }
    }
    const auto pair=earth.binary(40*day,solarMassKg,solarMassKg/2).value();
    CHECK((pair[0].km*2+pair[1].km).length()<1e-8);
    CHECK((pair[0].kmPerSec*2+pair[1].kmPerSec).length()<1e-12);
    CHECK(!earth.binary(0,solarMassKg,-1));
    const auto& world=amber[1];
    const auto spin=[&](double t){ return world.spin.at(t,world.orbit); };
    const auto axis=world.orbit.plane().rotate({0,1,0});
    CHECK(std::abs(axis.dot(spin(0).rotate({0,1,0}))-std::cos(world.spin.tilt))<1e-12);
    const auto noon=spin(0).rotate({1,0,0});
    CHECK((noon+spin(2*day).rotate({1,0,0})).length()<1e-12);
    CHECK((noon-spin(4*day).rotate({1,0,0})).length()<1e-12);
    const auto epoch=evaluate(amber,0).value();
    const double month=amber[2].orbit.period(world.massKg+amber[2].massKg);
    const auto later=evaluate(amber,month).value();
    CHECK((later[2].absolute.km-later[1].absolute.km-epoch[2].relative.km).length()<1e-7);
    CHECK((later[2].absolute.kmPerSec-later[1].absolute.kmPerSec-epoch[2].relative.kmPerSec).length()<1e-10);
    CHECK((later[2].absolute.km-epoch[2].absolute.km).length()>1e6);
    auto fast=amber;
    fast[1].spin.periodSec=1;
    CHECK((evaluate(fast,123.4)->at(2).absolute.km-evaluate(amber,123.4)->at(2).absolute.km).length()==0);
    const double kg=5.9722e24, km=6371;
    const auto ground=surface(kg,km).value();
    CHECK(std::abs(ground.gravityMps2-9.82)<0.01);
    CHECK(std::abs(ground.escapeKmPerSec-11.186)<0.005);
    CHECK(!surface(kg,0) && !surface(-kg,km) && !surface(INFINITY,km));
    CHECK(!acceleration(kg,{}) && !acceleration(NAN,{0,0,km}));
    const auto g=acceleration(kg,{0,2*km,0}).value();
    CHECK(g.x==0 && g.z==0 && std::abs(4000*g.y+ground.gravityMps2)<1e-12);
    for (size_t i : {1,2}) {
        const auto& b=amber[i];
        const double parent=amber[b.parent].massKg;
        const auto minus=evaluate(amber,-1).value(), plus=evaluate(amber,1).value();
        const auto dv=(plus[i].relative.kmPerSec-minus[i].relative.kmPerSec)*0.5;
        const auto expected=epoch[i].parentGravityKmPerSec2*(1+b.massKg/parent);
        CHECK((dv-expected).length()<1e-8*expected.length());
    }
}
