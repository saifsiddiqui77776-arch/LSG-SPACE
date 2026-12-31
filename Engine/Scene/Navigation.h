#pragma once
#include "Astronomy/System.h"
#include "Astronomy/Clock.h"
#include "Scene/Frame.h"
#include "Scene/Scene.h"

namespace lsg {
// Compressed orrery: independent axis and radius scales keep small bodies
// selectable. The physics model never reads these display coordinates.
class Navigation {
public:
    Navigation() {
        for (size_t i=0; i<lights_.size(); ++i) {
            const auto& b=astro::amber[i];
            centers_[i]=scene_.create(i ? centers_[b.parent] : space_);
            lights_[i]=scene_.create(centers_[i],{Kind::Beacon,std::string(b.name),radii[i]});
        }
        scene_.setLocal(centers_[0], {{-0.9, 0.48, -8}});
        update(0);
    }
    Camera camera;
    Controls controls;
    astro::Clock clock;

    void update(double dt) {
        if (!std::isfinite(dt) || dt < 0) return;
        if (!controls.hud.shiftDays) clock.advance(dt);
        const double seconds=clock.seconds()+controls.hud.shiftDays*astro::day;
        const auto states=astro::evaluate(astro::amber,seconds);
        if (!states) return;
        frame_.wind = float(std::remainder(seconds/(60*astro::day),1.)*astro::tau);
        const Target* tracked = nullptr;
        for (size_t i = 0; i < lights_.size(); ++i) {
            const auto& state=(*states)[i];
            if (i) scene_.setLocal(centers_[i],{state.relative.km*(axes[i]/astro::amber[i].orbit.axisKm)});
            scene_.setLocal(lights_[i],{{},state.orientation});
            auto& beacon = frame_.beacons[i];
            const auto id = lights_[i];
            const auto transform = scene_.transform(id, space_);
            beacon = {};
            if (!transform || !scene_.active(id)) continue;
            beacon.target = {transform->position, transform->scale * scene_.find(id)->object.radius,
                             transform->rotation};
            const auto light=(*states)[0].absolute.km-state.absolute.km;
            if (light.length()>0) beacon.toStar=light*(1/light.length());
            beacon.selected = selected_ == id;
            if (beacon.selected && camera.mode() != Camera::Mode::Free) tracked = &beacon.target;
        }
        camera.update(dt, tracked, controls.speed());
        frame_.camera = camera.pose();
        frame_.showSky = scene_.active(sky_);
        frame_.showControls = true;
        frame_.hud = controls.hud;
        frame_.hud.mode = camera.mode();
        frame_.hud.timeRate=float(clock.rate());
        frame_.hud.paused=clock.paused();
    }

    const Frame& frame() const { return frame_; }

    void action(Controls::Action action, Layout layout) {
        switch (action) {
        case Controls::Action::ToggleTime: clock.toggle(); break;
        case Controls::Action::Slower: clock.slower(); break;
        case Controls::Action::Faster: clock.faster(); break;
        case Controls::Action::Normal: clock.normal(); break;
        case Controls::Action::Epoch: clock.seek(0); break;
        case Controls::Action::Seek:
            clock.seek(clock.seconds()+controls.hud.shiftDays*astro::day);
            controls.hud.shiftDays=0;
            break;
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
            else {
                const auto it=std::find(lights_.begin(),lights_.end(),selected_);
                track(it==lights_.end() ? 1 : size_t(it-lights_.begin()));
            }
            break;
        case Controls::Action::Pick: {
            const auto pose = camera.pose();
            const double focal = layout.height / (2*std::tan(pose.fov/2));
            const Vec3d ray{controls.tap.x-layout.width/2, layout.height/2-controls.tap.y, -focal};
            const auto dir = ray * (1/ray.length());
            double nearest = INFINITY;
            bool direct=false;
            ObjectId hit = 0;
            for (size_t i = 0; i < lights_.size(); ++i) {
                const auto& target = frame_.beacons[i].target;
                const auto v = pose.toView(target.center);
                const double depth = v.dot(dir);
                const double slop = depth * layout.unit * 0.55 / focal;
                const double offset=v.cross(dir).length();
                if (depth<=0 || target.radius<=0 || v.length()<=target.radius ||
                    offset>std::max(slop,target.radius)) continue;
                // A nearby moon's touch tolerance must not steal a direct planet hit.
                const bool disk=offset<=target.radius;
                const double distance=disk ? depth-std::sqrt(target.radius*target.radius-offset*offset) : offset/depth;
                if ((disk && !direct) || (disk==direct && distance<nearest)) {
                    nearest = distance;
                    direct = disk;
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
        if (camera.focus(target,index ? 3.6*target.radius : 0)) selected_ = lights_[index];
    }
    Scene scene_;
    ObjectId space_ = scene_.create();
    ObjectId sky_ = scene_.create(space_, {Kind::Sky,"Sky"});
    static constexpr std::array radii{0.52,0.38,0.12}, axes{0.,2.57,0.92};
    std::array<ObjectId,astro::amber.size()> centers_{}, lights_{};
    ObjectId selected_ = 0; // No ring; Focus still defaults to the blue target.
    Frame frame_;
};
} // namespace lsg
