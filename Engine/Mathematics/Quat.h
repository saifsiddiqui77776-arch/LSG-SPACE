#pragma once
#include "Mathematics/Vec3.h"

namespace lsg {
// Unit quaternion rotation.
struct Quat {
    double w = 1, x = 0, y = 0, z = 0;
    static Quat fromAxisAngle(const Vec3d& axis, double angle) {
        const double len = axis.length();
        if (len == 0) return {};
        const double s = std::sin(angle / 2) / len;
        return {std::cos(angle / 2), axis.x * s, axis.y * s, axis.z * s};
    }
    Quat operator*(const Quat& b) const {
        return {w * b.w - x * b.x - y * b.y - z * b.z,
                w * b.x + x * b.w + y * b.z - z * b.y,
                w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w};
    }
    Vec3d rotate(const Vec3d& v) const {
        const Vec3d q{x, y, z};
        const Vec3d t = q.cross(v) * 2.0;
        return v + t * w + q.cross(t);
    }
};
}
