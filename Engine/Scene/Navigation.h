#pragma once
#include "Astronomy/System.h"
#include "Scene/Frame.h"
#include "Scene/Scene.h"

namespace lsg {
// The two navigation references are synthetic. Both live in the same local
// space as the camera; only the sky stays fixed at infinity during travel.
class Navigation {
public:
    Navigation() {
        scene_.setLocal(primary_, {{-0.9, 0.48, -8}});
        update(0);
    }
    Camera camera;
    Controls controls;

    void update(double dt) {
        if (!std::isfinite(dt) || dt < 0) return;
        dt = std::min(dt, 0.1);
        seconds_ += dt*64000;
        const auto& world=astro::amber[1];
        const auto orbit=world.orbit.at(seconds_,world.massKg+astro::amber[0].massKg);
        if (!orbit) return;
        wind_ = std::remainder(wind_ + dt*0.018, 2*std::numbers::pi);
        frame_.wind = float(wind_);
        scene_.setLocal(pivot_, {orbit->km*(2.57/world.orbit.axisKm)});
        scene_.setLocal(lights_[1], {{},world.spin.at(seconds_,world.orbit)});
        const Target* tracked = nullptr;
        for (size_t i = 0; i < lights_.size(); ++i) {
            auto& beacon = frame_.beacons[i];
            const auto id = lights_[i];
            const auto transform = scene_.transform(id, space_);
            beacon = {};
            if (!transform || !scene_.active(id)) continue;
            beacon.target = {transform->position, transform->scale * scene_.find(id)->object.radius,
                             transform->rotation};
            beacon.selected = selected_ == id;
            if (beacon.selected && camera.mode() != Camera::Mode::Free) tracked = &beacon.target;
        }
        camera.update(dt, tracked, controls.speed());
        frame_.camera = camera.pose();
        frame_.showSky = scene_.active(sky_);
        frame_.showControls = true;
        frame_.hud = controls.hud;
        frame_.hud.mode = camera.mode();
    }

    const Frame& frame() const { return frame_; }

    void action(Controls::Action action, Layout layout) {
        switch (action) {
        case Controls::Action::Reset:
            controls.cancel(camera);
            camera.reset();
            selected_ = 0;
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
            ObjectId hit = 0;
            for (size_t i = 0; i < lights_.size(); ++i) {
                const auto& target = frame_.beacons[i].target;
                const auto v = pose.toView(target.center);
                const double depth = v.dot(dir);
                const double slop = depth * layout.unit * 0.55 / focal;
                if (depth > 0 && depth < nearest && target.radius > 0 && v.length() > target.radius &&
                    v.cross(dir).length() <= std::max(slop, target.radius)) {
                    nearest = depth;
                    hit = lights_[i];
                }
            }
            // A tap changes the highlight only. Never translate the camera
            // with a moving target unless the user explicitly presses Focus.
            if (hit) {
                if (camera.mode() != Camera::Mode::Free) camera.freeFly();
                selected_ = hit;
            }
            break;
        }
        case Controls::Action::None: break;
        }
    }

private:
    void track(size_t index) {
        const auto target=frame_.beacons[index].target;
        if (camera.focus(target,index==1 ? 3.6*target.radius : 0)) selected_ = lights_[index];
    }
    Scene scene_;
    ObjectId space_ = scene_.create();
    ObjectId sky_ = scene_.create(space_, {Kind::Sky,"Sky"});
    ObjectId primary_ = scene_.create(space_, {Kind::Beacon,std::string(astro::amber[0].name),0.52});
    ObjectId pivot_ = scene_.create(primary_);
    std::array<ObjectId,2> lights_{primary_, scene_.create(pivot_, {Kind::Beacon,std::string(astro::amber[1].name),0.38})};
    ObjectId selected_ = 0; // No ring; Focus still defaults to the blue target.
    double seconds_ = 0, wind_ = 0;
    Frame frame_;
};
} // namespace lsg
