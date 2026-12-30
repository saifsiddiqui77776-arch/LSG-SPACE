#include <cstdio>
#include "Scene/Scene.h"

using namespace lsg;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main() {
    Scene scene;
    const auto a = scene.create(), b = scene.create(a), c = scene.create(b);
    CHECK(a && b && c && scene.find(c)->parent == b);
    CHECK(!scene.create(99) && !scene.reparent(a, 99));
    CHECK(!scene.reparent(a, c) && !scene.reparent(a, a));
    CHECK(!scene.remove(0) && !scene.reparent(0, c));
    CHECK(scene.reparent(b, 0) && scene.reparent(b, 0));
    CHECK(scene.find(0)->children.size() == 2 && scene.find(a)->children.empty());
    auto leaf = c;
    for (int i = 0; i < 10000; ++i) leaf = scene.create(leaf);
    CHECK(scene.remove(b) && !scene.remove(b));
    CHECK(!scene.find(c) && !scene.find(leaf) && scene.find(a));
    CHECK(scene.create() > leaf);
    CHECK(!scene.create(a, {Kind::Beacon, "invalid", -1}));
    const auto light = scene.create(a, {Kind::Beacon, "A", 0.3});
    CHECK(scene.find(light)->object.name == "A" && scene.active(light));
    CHECK(scene.setEnabled(a, false) && !scene.active(light));
    CHECK(scene.reparent(light, 0) && scene.active(light));
    CHECK(!scene.setEnabled(0, false) && scene.remove(light) && !scene.active(light));
    const auto group = scene.create(a), point = scene.create(group);
    CHECK(!scene.setLocal(a, {{}, {}, 0}) && !scene.setLocal(a, {{NAN, 0, 0}}));
    CHECK(!scene.setLocal(group, {{}, {0,0,0,0}}));
    CHECK(scene.setLocal(a, {{1e21, 0, 0}}));
    CHECK(scene.setLocal(group, {{0.125, 0, 0}, {2, 0, 0, 2}, 4}));
    CHECK(scene.setLocal(point, {{1, 0, 0}, {}, 0.5}));
    const auto local = scene.transform(point, a);
    CHECK(local && local->scale == 2 && (local->position - Vec3d{0.125,4,0}).length() < 1e-12);
    const Vec3d p{1,2,3};
    CHECK((local->inversePoint(local->apply(p)) - p).length() < 1e-12);
    CHECK(scene.transform(point)->position.x == 1e21 && !scene.transform(a, point));
    CHECK(scene.setLocal(group, {{2,0,0}}) && scene.transform(point,a)->position.x == 3);
    CHECK(scene.reparent(point, 0) && scene.transform(point)->position.x == 1);
}
