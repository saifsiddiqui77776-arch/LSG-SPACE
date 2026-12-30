#pragma once
#include "Scene/Frame.h"
#include "Scene/Scene.h"

namespace lsg {
// The two navigation references are synthetic. Both live in the same local
// space as the camera; only the sky stays fixed at infinity during travel.
class Navigation {
public:
    Navigation() {
        scene_.setLocal(primary_, {{-0.9, 0.48, -8}});
        scene_.setLocal(lights_[1], {{2.35, -0.83, 0}});
        update(0);
    }
    Camera camera;
    Controls controls;

    void update(double dt) {
        if (!std::isfinite(dt) || dt < 0) return;
        dt = std::min(dt, 0.1);
        phase_ = std::remainder(phase_ + dt*0.23, 2*std::numbers::pi);
        scene_.setLocal(pivot_, {{}, Quat::fromAxisAngle({0,1,0},phase_)});
        const Target* tracked = nullptr;
        for (size_t i = 0; i < lights_.size(); ++i) {
            auto& beacon = frame_.beacons[i];
            const auto id = lights_[i];
            const auto transform = scene_.transform(id, space_);
            beacon = {};
            if (!transform || !scene_.active(id)) continue;
            beacon.target = {transform->position, transform->scale * scene_.find(id)->object.radius};
            beacon.orientation = transform->rotation;
            if (selected_ == id) tracked = &beacon.target;
        }
        camera.update(dt, tracked, controls.speed());
        frame_.camera = camera.pose();
        frame_.showSky = scene_.active(sky_);
        frame_.showControls = true;
        frame_.hud = controls.hud;
        frame_.hud.mode = camera.mode();
        for (size_t i = 0; i < lights_.size(); ++i)
            frame_.beacons[i].selected = camera.mode() != Camera::Mode::Free && selected_ == lights_[i];
    }

    const Frame& frame() const { return frame_; }

    void action(Controls::Action action, Layout layout) {
        switch (action) {
        case Controls::Action::Reset:
            controls.cancel(camera);
            camera.reset();
            selected_ = lights_[1];
            break;
        case Controls::Action::Surface:
            camera.surface();
            break;
        case Controls::Action::Focus:
            if (camera.mode() != Camera::Mode::Free) camera.freeFly();
            else track(selected_ == primary_ ? 0 : 1);
            break;
        case Controls::Action::Pick: {
            const auto pose = camera.pose();
            const double focal = layout.height / (2*std::tan(pose.fov/2));
            const Vec3d ray{controls.tap.x-layout.width/2, layout.height/2-controls.tap.y, -focal};
            const auto dir = ray * (1/ray.length());
            double nearest = INFINITY;
            for (size_t i = 0; i < lights_.size(); ++i) {
                const auto& target = frame_.beacons[i].target;
                const auto v = pose.toView(target.center);
                const double depth = v.dot(dir);
                const double slop = depth * layout.unit * 0.55 / focal;
                if (depth > 0 && depth < nearest && target.radius > 0 &&
                    v.cross(dir).length() <= std::max(slop, target.radius)) {
                    nearest = depth;
                    track(i);
                }
            }
            break;
        }
        case Controls::Action::None: break;
        }
    }

private:
    void track(size_t index) {
        if (camera.focus(frame_.beacons[index].target)) selected_ = lights_[index];
    }
    Scene scene_;
    ObjectId space_ = scene_.create();
    ObjectId sky_ = scene_.create(space_, {Kind::Sky,"Sky"});
    ObjectId primary_ = scene_.create(space_, {Kind::Beacon,"Amber",0.52});
    ObjectId pivot_ = scene_.create(primary_);
    std::array<ObjectId,2> lights_{primary_, scene_.create(pivot_, {Kind::Beacon,"Ice",0.23})};
    ObjectId selected_ = lights_[1];
    double phase_ = 0;
    Frame frame_;
};
} // namespace lsg
