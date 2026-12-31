#pragma once
#include <optional>
#include "Mathematics/Vec3.h"

namespace lsg::astro {
inline constexpr double G = 6.67430e-20; // km^3 / (kg s^2), CODATA 2018
inline constexpr double mu(double kg) { return G*kg; }

struct Surface {
    double gravityMps2;
    double escapeKmPerSec;
};

// Spherical, non-rotating body. Excludes centrifugal and tidal corrections.
inline std::optional<Surface> surface(double kg,double radiusKm) {
    if (!(kg>0 && radiusKm>0)) return {};
    const double potential=mu(kg)/radiusKm;
    Surface result{1000*potential/radiusKm,std::sqrt(2*potential)};
    if (!(result.gravityMps2>0) || !std::isfinite(result.gravityMps2) ||
        !std::isfinite(result.escapeKmPerSec)) return {};
    return result;
}

// Point mass acceleration in km/s². Offset points from the source to the
// test body. A coincident sample is undefined, not a zero-gravity result.
inline std::optional<Vec3d> acceleration(double kg,Vec3d offsetKm) {
    const double r=offsetKm.length();
    if (!(kg>0 && r>0) || !std::isfinite(r)) return {};
    const double g=mu(kg)/r/r;
    if (!(g>0) || !std::isfinite(g)) return {};
    return offsetKm*(1/r)*(-g);
}
} // namespace lsg::astro
