#include <cstdio>
#include <vector>
#include "Graphics/StarView.h"

using namespace lsg;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

int main() {
    const Vec3d v{1.5, -2, 3};
    CHECK((sky::toWorld(sky::fromWorld(v))-v).length() < 1e-12);
    for (auto api : {Api::Vulkan,Api::GLES}) {
        Frame frame;
        frame.camera.orientation = Quat::fromAxisAngle({0,1,0},0.73);
        std::vector<StarView> passes;
        auto render = [&] {
            passes.clear();
            drawScene(api,720,1280,frame,[&](const auto& view){ passes.push_back(view); });
        };
        render();
        CHECK(passes.size()==2 && passes[0].kind==-1 && passes[1].kind==0);
        const auto skyPass = passes.at(0);
        const auto& m = skyPass.mvp.m;
        const Vec3d forward{-m[8],-m[9],-m[10]};
        CHECK((sky::toWorld(forward)-frame.camera.orientation.rotate({0,0,-1})).length() < 1e-6);
        frame.camera.position = {1e22,0,-1e23};
        render();
        CHECK(m == passes[0].mvp.m);
        frame.camera.fov *= 0.5;
        render();
        CHECK(passes[0].state > skyPass.state*2);
        frame.showSky = false;
        render();
        CHECK(passes.empty());
    }
    return failures ? 1 : 0;
}
