#pragma once
#include <cstdint>
#include "Mathematics/Mat4.h"

namespace lsg {
enum class Api { Vulkan, GLES };
struct StarView {
    Mat4 mvp;
    float invWidth, invHeight;
};
static_assert(sizeof(StarView) == 72);

inline StarView starView(Api api, uint32_t width, uint32_t height, float yaw, float pitch) {
    auto projection = Mat4::perspective(1.05f, float(width) / float(height), 0.1f, 100.f);
    if (api == Api::Vulkan) {
        // Positive viewport height flips Y. Vulkan clip depth is [0,w].
        projection.m[5] *= -1;
        projection.m[10] = (projection.m[10] - 1.f) * 0.5f;
        projection.m[14] *= 0.5f;
    }
    return {projection * Mat4::rotationX(pitch) * Mat4::rotationY(yaw), 1.f / width, 1.f / height};
}
} // namespace lsg
