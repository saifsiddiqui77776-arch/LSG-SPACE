#pragma once
#include <cstdint>
#include "Mathematics/Mat4.h"
#include "Scene/Frame.h"

namespace lsg {
enum class Api { Vulkan, GLES };
struct StarView {
    Mat4 mvp;
    float invWidth, invHeight, kind = 0, state = 0;
    std::array<float,4> rect{}, sphere{}, spin{};
};
static_assert(sizeof(StarView) == 128); // Vulkan 1.0 minimum push constant capacity

inline StarView starView(Api api, uint32_t width, uint32_t height, const CameraPose& camera) {
    auto projection = Mat4::perspective(float(camera.fov), float(width) / float(height), 0.1f, 100.f);
    if (api == Api::Vulkan) {
        // Positive viewport height flips Y. Vulkan clip depth is [0,w].
        projection.m[5] *= -1;
        projection.m[10] = (projection.m[10] - 1.f) * 0.5f;
        projection.m[14] *= 0.5f;
    }
    Mat4 rotation = Mat4::identity();
    const auto& q = camera.orientation;
    const Vec3d axes[]{q.rotate({1,0,0}), q.rotate({0,1,0}), q.rotate({0,0,1})};
    for (int i = 0; i < 3; ++i) {
        rotation.m[i] = float(axes[i].x);
        rotation.m[4+i] = float(axes[i].y);
        rotation.m[8+i] = float(axes[i].z);
    }
    return {projection * rotation, 1.f / width, 1.f / height};
}

// Sky, distant-to-near navigation spheres, then screen-space controls. Both
// backends submit the same quads and interpret the same top-left pixel layout.
template<class Draw>
void drawScene(Api api, uint32_t width, uint32_t height, const Frame& frame, Draw draw) {
    auto view = starView(api,width,height,frame.camera);
    if (frame.showSky) draw(view);
    const Layout layout{float(width),float(height)};
    const auto center = [&](int i) { return frame.camera.toView(frame.beacons[i].target.center); };
    const int first = center(0).length() > center(1).length() ? 0 : 1;
    const double focal = height / (2*std::tan(frame.camera.fov/2));
    for (int i : {first, 1-first}) {
        const auto& light = frame.beacons[i];
        const auto v = center(i);
        const double r = light.target.radius, depth = -v.z;
        if (r <= 0 || depth <= -r || v.length() <= r) continue;
        const float x = width*0.5f, y = height*0.5f;
        view.rect = {x,y,x,y};
        // Bound the glow conservatively by the projected box at its near side.
        if (depth > 3*r) {
            const double pad = focal*2.5*r/(depth-2.5*r);
            const double dx = v.x/depth, dy = -v.y/depth;
            const double cx = x+focal*dx, cy = y+focal*dy;
            const double rx = pad*(1+std::abs(dx)), ry = pad*(1+std::abs(dy));
            if (cx+rx < 0 || cx-rx > width || cy+ry < 0 || cy-ry > height) continue;
            view.rect = {float(cx),float(cy),float(rx),float(ry)};
        }
        const auto& q = light.orientation;
        const auto spin = Quat{q.w,-q.x,-q.y,-q.z} * frame.camera.orientation;
        view.spin = {float(spin.x),float(spin.y),float(spin.z),float(spin.w)};
        view.sphere = {float(v.x/r),float(v.y/r),float(v.z/r),light.selected ? 1.f : 0.f};
        view.kind = float(i+1);
        view.state = float(focal);
        draw(view);
    }
    if (!frame.showControls) return;
    auto control = [&](Circle c, float kind, float state = 0) {
        view.kind = kind;
        view.state = state;
        view.rect = {c.x,c.y,c.radius,c.radius};
        draw(view);
    };
    const auto& hud = frame.hud;
    const auto& pad = layout.stick;
    control(pad,3);
    control({pad.x+pad.radius*0.62f*hud.stickX, pad.y+pad.radius*0.62f*hud.stickY, pad.radius*0.36f},4);
    control(layout.focus,5,float(hud.mode));
    control(layout.reset,6);
    control(layout.speed,7,float(hud.speed));
}
} // namespace lsg
