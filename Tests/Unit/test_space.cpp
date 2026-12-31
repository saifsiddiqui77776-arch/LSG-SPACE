#include <cstdio>
#include <vector>
#include "Graphics/StarView.h"
#include "Universe/StarField.h"

using namespace lsg;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

int main() {
    CHECK(std::abs(relativeFlux(1)/relativeFlux(6)-100) < 1e-4);
    CHECK(stellarTint(3200).x > stellarTint(3200).z);
    CHECK(stellarTint(12000).x < stellarTint(12000).z);
    auto field = makeStarField(20261231,6000);
    auto other = makeStarField(20261230,6000);
    CHECK(field[0].x != other[0].x);
    int plane = 0, bright = 0, warm = 0;
    for (size_t i=0; i<field.size(); ++i) {
        const auto& s = field[i];
        const Vec3d p{s.x,s.y,s.z};
        CHECK(std::abs(p.length()-50) < 1e-4 && s.size > 1 && s.size < 5);
        CHECK(s.r > 0 && s.g > 0 && s.b > 0);
        plane += std::abs(sky::fromWorld(p).y) < 5;
        bright += std::max({s.r,s.g,s.b}) > 1;
        warm += s.r > s.b;
    }
    CHECK(plane > 1500 && plane < 2400);
    CHECK(bright > 500 && bright < 1500);
    CHECK(warm > 2000 && warm < 5000);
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
        frame.exposure = NAN;
        CHECK(frame.safeExposure()==1);
        frame.exposure = -5;
        CHECK(frame.safeExposure()==0.0625f);
        frame.exposure = 100;
        frame.showControls = true;
        auto display = [&](bool hdr) {
            passes.clear();
            drawDisplay(720,1280,frame,hdr,[&](const auto& view){ passes.push_back(view); });
        };
        display(true);
        CHECK(passes.size()==8 && passes[0].kind==8 && passes[0].state==16 && passes[1].kind==3);
        CHECK(passes.back().kind==11 && passes.back().state==2);
        display(false);
        CHECK(passes.size()==7 && passes[0].kind==3 && passes[5].kind==12);
    }
    return failures ? 1 : 0;
}
