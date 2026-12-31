#pragma once
#include <numbers>
#include <optional>
#include <array>
#include "Mathematics/Quat.h"

namespace lsg::astro {
inline constexpr double G = 6.67430e-20; // km^3 / (kg s^2), CODATA 2018
inline constexpr double tau = 2*std::numbers::pi;

struct State {
    Vec3d km, kmPerSec;
    State scaled(double s) const { return {km*s,kmPerSec*s}; }
};

struct Orbit {
    double axisKm, eccentricity;
    double inclination=0, node=0, periapsis=0, meanAtEpoch=0;

    Quat plane() const {
        return Quat::fromAxisAngle({0,1,0},node) * Quat::fromAxisAngle({1,0,0},inclination)
             * Quat::fromAxisAngle({0,1,0},periapsis);
    }

    double period(double totalKg) const {
        return tau*axisKm*std::sqrt(axisKm/(G*totalKg));
    }

    std::optional<State> at(double seconds, double totalKg) const {
        const double a=axisKm, e=eccentricity;
        if (!(a>0 && totalKg>0 && e>=0 && e<1) || !std::isfinite(seconds) ||
            !std::isfinite(meanAtEpoch) || !std::isfinite(inclination) ||
            !std::isfinite(node) || !std::isfinite(periapsis)) return {};
        const double p=period(totalKg);
        if (!std::isfinite(p) || p<=0) return {};
        const double mean=std::remainder(std::remainder(meanAtEpoch,tau) +
                                         tau*(std::remainder(seconds,p)/p),tau);
        // Kepler's equation is monotone for e<1. Bound Newton's steps even
        // for very eccentric orbits and fall back to interval halving.
        double lo=-tau/2, hi=tau/2, E=mean;
        for (int i=0; i<64; ++i) {
            const double f=E-e*std::sin(E)-mean;
            if (f==0) break;
            if (f>0) hi=E; else lo=E;
            const double next=E-f/(1-e*std::cos(E));
            if (std::abs(next-E)<1e-15) break;
            E=next>lo && next<hi ? next : (lo+hi)*0.5;
        }
        const double c=std::cos(E), s=std::sin(E), b=a*std::sqrt((1-e)*(1+e));
        const double rate=(tau/p)/(1-e*c);
        const auto q=plane();
        State result{q.rotate({a*(c-e),0,-b*s}), q.rotate({-a*s*rate,0,-b*c*rate})};
        if (!std::isfinite(result.km.length()) || !std::isfinite(result.kmPerSec.length())) return {};
        return result;
    }

    // Split the relative state about a common barycentre (e.g. binary stars).
    std::optional<std::array<State,2>> binary(double seconds,double firstKg,double secondKg) const {
        if (!(firstKg>0 && secondKg>0)) return {};
        const double sum=firstKg+secondKg;
        auto relative=at(seconds,sum);
        if (!relative) return {};
        return std::array{relative->scaled(-secondKg/sum), relative->scaled(firstKg/sum)};
    }
};
} // namespace lsg::astro
