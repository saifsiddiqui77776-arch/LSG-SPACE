#pragma once
#include <algorithm>
#include "Universe/Stellar.h"

namespace lsg::universe {
// Values are shared with the terrain shader. Zero retains the Pelagos material.
enum class WorldType { Terrestrial, Desert, Ocean, Ice, Volcanic, Gas, IceGiant, Barren, RockyMoon };
enum class Air { Vacuum, Nitrogen, CarbonDioxide, Steam, Hydrogen, Methane };
enum class Crust { Silicate, Sand, Water, Ice, Basalt, Fluid, Regolith };
struct World {
    Seed seed;
    astro::Body body;
    WorldType type;
    Air air;
    Crust crust;
    double temperatureK, waterFraction, gravityMps2, periodSec;
};

struct System {
    Stellar star;
    uint32_t count;
    double firstAu, spacing;

    World planet(uint32_t i) const {
        const Seed seed=mix(star.seed^mix(0x504c414e00000000ULL+i));
        Random r{seed};
        const double au=firstAu*std::pow(spacing,i);
        const double temp=278*std::pow(star.luminositySolar,.25)/std::sqrt(au)*r.range(.88,1.13);
        const double roll=r.unit();
        const bool giant=i>0 && roll<.31;
        const auto type=giant ? (temp<140 && roll<.18 ? WorldType::IceGiant : WorldType::Gas) :
            roll>.88 ? WorldType::Barren : temp>610 ? WorldType::Volcanic : temp<235 ? WorldType::Ice :
            temp>345 || roll<.35 ? WorldType::Desert : roll>.69 ? WorldType::Ocean : WorldType::Terrestrial;
        constexpr Air air[]{Air::Nitrogen,Air::CarbonDioxide,Air::Steam,Air::Methane,
                            Air::CarbonDioxide,Air::Hydrogen,Air::Methane,Air::Vacuum};
        constexpr Crust crust[]{Crust::Silicate,Crust::Sand,Crust::Water,Crust::Ice,
                                Crust::Basalt,Crust::Fluid,Crust::Fluid,Crust::Regolith};
        const double water=type==WorldType::Ocean ? r.range(.84,.99) :
                           type==WorldType::Terrestrial ? r.range(.32,.73) : 0;
        const double radius=giant ? (type==WorldType::Gas ? r.range(42000,78000) : r.range(18000,31000)) :
                            type==WorldType::Barren ? r.range(600,2700) : r.range(2800,10700);
        const double density=giant ? r.range(720,1800) : r.range(3200,6100); // kg/m³
        const double mass=4*units::kPi/3*radius*radius*radius*1e9*density;
        const astro::Orbit orbit{au*units::kKmPerAu,r.range(.008,.12),r.range(.24,.59),
                                 r.range(.31,.68),r.range(-.3,.3),r.range(0,astro::tau)};
        const astro::Spin spin{r.range(.02,1.1),r.range(.36,giant ? .8 : 5)*astro::day};
        return {seed,{"Planet",astro::Type::Planet,0,mass,radius,orbit,spin},type,air[int(type)],
                crust[int(type)],temp,water,astro::surface(mass,radius)->gravityMps2,
                orbit.period(star.primary().massKg+mass)};
    }
};

inline System systemFor(Stellar star) {
    Random r{mix(star.seed^0x4f52424954ULL)};
    // Keep periapsis outside even a supergiant, with room inside the Hill
    // sphere for a satellite. Axis ratio >= 1.65 separates adjacent apsides.
    const auto primary=star.primary();
    const double first=std::max({.15*std::cbrt(star.massSolar),4*primary.radiusKm/units::kKmPerAu,
                                 r.range(.1,.38)*std::sqrt(star.luminositySolar)});
    return {star,4+uint32_t(r.unit()*5),first,r.range(1.65,2.24)};
}

inline World moon(const World& parent,const Stellar& star) {
    const Seed seed=mix(parent.seed^0x4d4f4f4eULL);
    Random r{seed};
    const auto& p=parent.body;
    const double hill=p.orbit.axisKm*(1-p.orbit.eccentricity)*std::cbrt(p.massKg/(3*star.primary().massKg));
    const double radius=p.radiusKm*r.range(.046,.18);
    const double mass=4*units::kPi/3*radius*radius*radius*1e9*r.range(2400,4100);
    const double axis=std::min(p.radiusKm*r.range(5,26),hill*.31);
    const astro::Orbit orbit{axis,r.range(.001,.06),p.orbit.inclination+.12,p.orbit.node,0,r.unit()*astro::tau};
    const double period=orbit.period(p.massKg+mass);
    return {seed,{"Moon",astro::Type::Moon,1,mass,radius,orbit,{.04,period}},WorldType::RockyMoon,
            Air::Vacuum,Crust::Regolith,parent.temperatureK,0,astro::surface(mass,radius)->gravityMps2,period};
}
} // namespace lsg::universe
