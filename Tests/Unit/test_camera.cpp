#include <cstdio>
#include "Camera/Camera.h"

using namespace lsg;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static double travel(int fps) {
    Camera camera;
    camera.move(0,1);
    for (int i = 0; i < fps; ++i) camera.update(1.0/fps);
    camera.move(0,0);
    for (int i = 0; i < fps; ++i) camera.update(1.0/fps);
    return camera.pose().position.z;
}

int main() {
    CHECK(std::abs(travel(30) + 4) < 0.0001 && std::abs(travel(30) - travel(120)) < 1e-10);
    Camera camera;
    camera.pan(0.2,0.3);
    camera.zoom(100);
    for (int i = 0; i < 120; ++i) camera.update(1./60);
    CHECK(camera.pose().position.x < 0 && camera.pose().position.y > 0);
    CHECK(std::abs(camera.pose().fov - 0.2) < 1e-6);
    camera.reset();
    CHECK(camera.pose().position.length() == 0 && camera.pose().fov == 1.05);
    CHECK(!camera.surface() && !camera.focus({{},1}));
    Target target{{2, 1, 4}, 0.5};
    CHECK(camera.focus(target));
    for (int i = 0; i < 100; ++i) camera.update(1./60, &target);
    CHECK(camera.mode() == Camera::Mode::Orbit);
    auto point = camera.pose().toView(target.center);
    CHECK(std::hypot(point.x,point.y) < 1e-6 && point.z < -4);
    camera.press();
    camera.turn(1,0.2f);
    target.center.x += 3;
    camera.update(0.02, &target);
    CHECK((camera.pose().toView(target.center) - point).length() < 1e-6);
    camera.release();
    camera.move(0,1);
    for (int i = 0; i < 240; ++i) camera.update(1./60, &target);
    CHECK(std::abs(camera.pose().toView(target.center).length() - 0.575) < 1e-6);
    CHECK(camera.surface());
    camera.move(0,1);
    for (int i = 0; i < 2000; ++i) {
        camera.update(1./60, &target);
        CHECK((camera.pose().position - target.center).length() > target.radius);
    }
    point = camera.pose().toView(target.center);
    CHECK(std::abs(point.y + 0.54) < 1e-5 && std::abs(point.z) < 0.001);
    camera.update(0.01);
    CHECK(camera.mode() == Camera::Mode::Free);
    const auto pos = camera.pose().position;
    camera.update(1);
    CHECK((camera.pose().position - pos).length() < 1e-10);
}
