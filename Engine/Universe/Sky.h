#pragma once
#include "Mathematics/Vec3.h"

namespace lsg::sky {
// The synthetic galactic plane is tilted relative to the navigation frame.
// Local +Y points to its pole; the default view looks roughly along -Z.
inline constexpr Vec3d east{0.8, 0.6, 0};
inline constexpr Vec3d pole{-0.594, 0.792, 0.14106735979665894};
inline const Vec3d back = east.cross(pole);

inline Vec3d toWorld(Vec3d d) { return east*d.x + pole*d.y + back*d.z; }
inline Vec3d fromWorld(Vec3d d) { return {east.dot(d),pole.dot(d),back.dot(d)}; }
} // namespace lsg::sky
