#pragma once
#include "Mathematics/Quat.h"

namespace lsg {
// Uniform scale keeps composition closed even with rotated children.
struct Transform {
    Vec3d position{};
    Quat rotation{};
    double scale = 1;

    bool normalize() {
        auto& q = rotation;
        const double n = std::hypot(std::hypot(q.w, q.x), std::hypot(q.y, q.z));
        if (!std::isfinite(n) || n == 0 || !std::isfinite(scale) || scale <= 0 ||
            !std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
            return false;
        q = {q.w / n, q.x / n, q.y / n, q.z / n};
        return true;
    }
    Vec3d apply(Vec3d point) const { return position + rotation.rotate(point * scale); }
    Vec3d inversePoint(Vec3d point) const {
        const auto& q = rotation;
        return Quat{q.w, -q.x, -q.y, -q.z}.rotate(point - position) * (1 / scale);
    }
    Transform compose(const Transform& child) const {
        return {apply(child.position), rotation * child.rotation, scale * child.scale};
    }
};
} // namespace lsg
