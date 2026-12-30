#include <cstdio>
#include "Scene/Navigation.h"

using namespace lsg;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main() {
    Navigation nav;
    auto& c = nav.controls;
    auto& camera = nav.camera;
    const Layout l{1080,1920};
    auto touch = [&](Finger p, double duration = 0.1) {
        c.down(camera,l,p,1);
        nav.action(c.up(camera,l,p,1+duration),l);
    };
    auto advance = [&] { for (int i = 0; i < 120; ++i) nav.update(1./60); };
    const Finger reset{3,l.reset.x,l.reset.y}, focus{3,l.focus.x,l.focus.y};
    const auto start = nav.frame().beacons[1].target.center;
    touch(focus);
    advance();
    const auto& f = nav.frame();
    CHECK(f.hud.mode == Camera::Mode::Orbit && f.beacons[1].selected);
    CHECK((f.beacons[1].target.center - start).length() > 0.8);
    CHECK(f.camera.toView(f.beacons[1].target.center).cross({0,0,1}).length() < 1e-6);
    touch(focus, 0.8);
    advance();
    CHECK(f.hud.mode == Camera::Mode::Surface);
    touch(reset);
    nav.update(0.016);
    CHECK(f.hud.mode == Camera::Mode::Free && f.camera.position.length() == 0);
    const float focal = l.height/(2*std::tan(f.camera.fov/2));
    touch({2,l.width/2-0.9f*focal/8,l.height/2-0.48f*focal/8});
    advance();
    CHECK(f.beacons[0].selected && !f.beacons[1].selected);
    touch(reset);
    c.down(camera,l,{7,400,900},0);
    c.down(camera,l,{9,600,900},0);
    c.motion(camera,l,std::array<Finger,2>{{{9,700,900},{7,300,900}}});
    advance();
    CHECK(std::abs(f.camera.fov - 0.525) < 1e-6 && f.camera.position.length() == 0);
    c.motion(camera,l,std::array<Finger,2>{{{9,770,900},{7,370,900}}});
    c.up(camera,l,{7,370,900},1);
    nav.update(0.016);
    CHECK(f.camera.position.x < 0 && f.camera.orientation.y == 0);
    c.down(camera,l,{4,l.stick.x,l.stick.y-l.unit},1);
    c.motion(camera,l,std::array<Finger,1>{{{9,850,950}}});
    nav.update(0.016);
    CHECK(f.camera.orientation.y < 0 && f.camera.position.z < 0);
    c.cancel(camera);
    const auto pos = f.camera.position;
    advance();
    CHECK((f.camera.position-pos).length() == 0 && !f.hud.stickY);
    touch({5,l.speed.x,l.speed.y});
    CHECK(c.speed() == 3);
}
