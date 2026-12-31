#pragma once
#include <array>
#include <cmath>
#include <string_view>
#include <cstddef>
#include "Astronomy/Orbit.h"

namespace lsg::astro {
inline constexpr double solarMassKg = 1.98847e30;
inline constexpr double solarRadiusKm = 695700;
inline constexpr double day = 86400;

enum class Type { Star, Planet, Moon };
struct Spin {
    double tilt=0, periodSec=0; // zero holds orientation, negative is retrograde
    Quat at(double seconds, const Orbit& orbit) const {
        const double angle=periodSec ? tau*(std::remainder(seconds,periodSec)/periodSec) : 0;
        return orbit.plane()*Quat::fromAxisAngle({0,0,1},tilt)*Quat::fromAxisAngle({0,1,0},angle);
    }
};

struct Body {
    std::string_view name;
    Type type;
    size_t parent; // The primary is its own root. Parents precede satellites.
    double massKg, radiusKm;
    Orbit orbit{};
    Spin spin{};
};

template<size_t N>
bool validSystem(const std::array<Body,N>& bodies) {
    if (!N || bodies[0].type != Type::Star || bodies[0].parent != 0) return false;
    for (size_t i=0; i<N; ++i) {
        const auto& b=bodies[i];
        if (!std::isfinite(b.spin.tilt) || !std::isfinite(b.spin.periodSec)) return false;
        if (b.name.empty() || !std::isfinite(b.massKg) || b.massKg<=0 ||
            !std::isfinite(b.radiusKm) || b.radiusKm<=0 || (i && b.parent>=i)) return false;
        if (i && bodies[b.parent].type != (b.type==Type::Moon ? Type::Planet : Type::Star)) return false;
        if (i && (!b.orbit.at(0,b.massKg+bodies[b.parent].massKg) ||
            b.orbit.axisKm*(1-b.orbit.eccentricity)<=b.radiusKm+bodies[b.parent].radiusKm)) return false;
        for (size_t j=0; j<i; ++j) if (bodies[j].name==b.name) return false;
    }
    return true;
}

// Fictional system. These physical parameters never depend on display size.
inline constexpr std::array amber{
    Body{"Amber",Type::Star,0,0.32*solarMassKg,0.36*solarRadiusKm},
    Body{"Pelagos",Type::Planet,0,3.6e25,12500,{15e6,0.08,0.50,0.72,-0.78},{0.32,4*day}}
};
} // namespace lsg::astro
