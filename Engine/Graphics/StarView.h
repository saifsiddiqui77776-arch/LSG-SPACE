#pragma once
#include <cstdint>
#include "Mathematics/Mat4.h"
#include "Scene/Frame.h"
#include "Universe/Sky.h"

namespace lsg {
enum class Api { Vulkan, GLES };
inline constexpr float planetPass=9;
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

// Radiance pass: sky, additive stars, then distant-to-near navigation spheres.
template<class Draw>
void drawScene(Api api, uint32_t width, uint32_t height, const Frame& frame, Draw draw) {
    auto view = starView(api,width,height,frame.camera);
    const auto center = [&](int i) { return frame.camera.toView(frame.beacons[i].target.center); };
    std::array order{0,1,2};
    std::sort(order.begin(),order.end(),[&](int a,int b){ return center(a).length()>center(b).length(); });
    const double focal = height / (2*std::tan(frame.camera.fov/2));
    if (frame.showSky) {
        StarView skyView = view;
        skyView.kind = -1;
        skyView.state = float(focal);
        skyView.rect = {width*0.5f,height*0.5f,width*0.5f,height*0.5f};
        if (frame.showDeepSpace) {
            const auto& g=frame.sky.distant;
            const auto& gas=frame.sky.cloud;
            const auto v=gas.centerPc-frame.sky.observerPc;
            const auto d=v*(1/v.length());
            skyView.sphere={float(d.x),float(d.y),float(d.z),float(v.length()/gas.radiusPc)};
            skyView.spin={float(g.shape),float(g.arms),float(g.winding),float(g.phase)};
            skyView.mvp.m[12]=float(gas.type);
            skyView.mvp.m[13]=float(gas.density);
            skyView.mvp.m[14]=float(g.dust);
        }
        // Map the screen ray back to sky coordinates, ignoring translation.
        const auto& q = frame.camera.orientation;
        int column = 0;
        for (Vec3d axis : {Vec3d{1,0,0},Vec3d{0,1,0},Vec3d{0,0,1}}) {
            const auto v = sky::fromWorld(q.rotate(axis));
            skyView.mvp.m[column] = float(v.x);
            skyView.mvp.m[column+1] = float(v.y);
            skyView.mvp.m[column+2] = float(v.z);
            column += 4;
        }
        draw(skyView);
        if (frame.showStars) draw(view);
    }
    for (int i : order) {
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
        const auto& q = light.target.orientation;
        const auto spin = Quat{q.w,-q.x,-q.y,-q.z} * frame.camera.orientation;
        view.spin = {float(spin.x),float(spin.y),float(spin.z),float(spin.w)};
        view.sphere = {float(v.x/r),float(v.y/r),float(v.z/r),light.selected ? 1.f : 0.f};
        view.kind = i==2 ? 10.f : float(i+1);
        view.state = float(focal);
        if (i==0) {
            view.mvp.m[12]=float(frame.stellarColor.x);
            view.mvp.m[13]=float(frame.stellarColor.y);
            view.mvp.m[14]=float(frame.stellarColor.z);
            draw(view);
        } else {
            // The same 128-byte block is reused for the indexed terrain pass.
            // Analytic disks use a view-space light; the mesh uses local space.
            const auto& camera=frame.camera.orientation;
            const Quat worldToView{camera.w,-camera.x,-camera.y,-camera.z};
            auto sun=light.toStar.length()>0 ? worldToView.rotate(light.toStar) : center(0)-v;
            sun=sun.length()>0 ? sun*(1/sun.length()) : Vec3d{0,0,1};
            view.mvp.m[12]=float(sun.x);
            view.mvp.m[13]=float(sun.y);
            view.mvp.m[14]=float(sun.z);
            view.mvp.m[15]=frame.atmosphere ? 1.f : 0.f;
            draw(view);
            if (i!=1 || !frame.terrain || frame.terrain->empty()) continue;
            sun=spin.rotate(sun);
            view.rect={float(sun.x),float(sun.y),float(sun.z),frame.wind};
            view.mvp.m[15]+=float(2*frame.clouds+4*frame.oceans);
            // Mesh lighting uses rect. The spare column carries the material.
            view.mvp.m[12]=float(frame.material);
            view.mvp.m[13]=float(frame.landscape.seed%4096)/4096.f;
            view.kind=planetPass;
            draw(view);
        }
    }
}

// The lower capability ES path maps each layer directly, skipping the resolve.
// Controls always use display colors, independent of the scene exposure.
template<class Draw>
void drawDisplay(uint32_t width, uint32_t height, const Frame& frame, bool resolve, Draw draw) {
    StarView view{Mat4::identity(),1.f/width,1.f/height,8,frame.safeExposure()};
    if (resolve) {
        view.rect = {width*0.5f,height*0.5f,width*0.5f,height*0.5f};
        draw(view);
    }
    if (!frame.showControls) return;
    const Layout layout{float(width),float(height)};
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
    control(layout.systems,12,float(hud.system));
    if (hud.system) control(layout.worlds,13,float(hud.world+1));
    // A single quad for the clock. Pack the decimal digits once per frame;
    // 10 = multiplication sign, 11 = d, 12 = minus, +16 = decimal point.
    const bool seeking=hud.shiftDays!=0;
    const float value=seeking ? std::abs(hud.shiftDays) : hud.timeRate;
    const bool fraction=seeking || value<1;
    int number=int(std::round(value*(fraction ? 100.f : 1.f)));
    std::array<float,8> glyph{};
    int count=0;
    do {
        glyph[count]=float(number%10)+(fraction && count==2 ? 16.f : 0.f);
        number/=10;
        ++count;
    } while ((number || (fraction && count<3)) && count<6);
    if (hud.shiftDays<0) glyph[count++]=12;
    std::reverse(glyph.begin(),glyph.begin()+count);
    glyph[count++]=seeking ? 11 : 10;
    std::copy_n(glyph.begin(),4,view.sphere.begin());
    std::copy_n(glyph.begin()+4,4,view.spin.begin());
    view.kind=11;
    view.state=hud.paused ? -float(count) : float(count);
    view.rect={width*0.5f,layout.timeY,5.8f*layout.unit,layout.unit};
    draw(view);
}
} // namespace lsg
