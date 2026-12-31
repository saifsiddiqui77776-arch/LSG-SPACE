#include <cstdio>
#include "Scene/Navigation.h"

using namespace lsg;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

// Replay the phone report over a full revolution. The selection ring should
// move with the blue target while the star stays at its original screen point.
static int selectionTest(Layout layout) {
    Navigation nav, untouched;
    nav.clock.faster();
    untouched.clock.faster();
    const auto& frame = nav.frame();
    auto tap = [&](Finger p) {
        nav.controls.down(nav.camera,layout,p,0);
        nav.action(nav.controls.up(nav.camera,layout,p,0.1),layout);
        nav.update(0);
    };
    auto project = [&](int i) {
        const auto v = frame.camera.toView(frame.beacons[i].target.center);
        const double scale = layout.height / (-2*v.z*std::tan(frame.camera.fov/2));
        return Finger{2,float(layout.width/2+scale*v.x),float(layout.height/2-scale*v.y)};
    };
    const auto sun = project(0);
    const Finger focus{3,layout.focus.x,layout.focus.y};
    const auto moon=project(2);
    const auto state=astro::evaluate(astro::amber,0).value();
    CHECK((frame.beacons[2].toStar*state[2].absolute.km.length()+state[2].absolute.km).length()<1e-7);
    CHECK(moon.x>0 && moon.x<layout.width && moon.y>0 && moon.y<layout.height);
    tap(moon);
    CHECK(frame.beacons[2].selected && frame.camera.position.length()==0);
    tap(focus);
    for (int i=0; i<150; ++i) nav.update(1./60);
    CHECK(frame.hud.mode==Camera::Mode::Orbit && frame.beacons[2].selected);
    CHECK(std::abs(frame.camera.toView(frame.beacons[2].target.center).z+3.6*frame.beacons[2].target.radius)<1e-5);
    tap({3,layout.reset.x,layout.reset.y});
    for (int i=0; i<150; ++i) untouched.update(1./60);
    CHECK(!frame.beacons[0].selected && !frame.beacons[1].selected);
    tap(project(1));
    CHECK(frame.beacons[1].selected && frame.hud.mode == Camera::Mode::Free);
    bool crossed = false;
    for (int i=0; i<1800; ++i) {
        nav.update(1./60);
        untouched.update(1./60);
        CHECK(frame.beacons[1].selected && !frame.beacons[0].selected);
        CHECK(frame.camera.position.length() == 0);
        CHECK(project(0).x == sun.x && project(0).y == sun.y);
        CHECK((frame.beacons[1].target.center-untouched.frame().beacons[1].target.center).length() < 1e-10);
        crossed |= project(1).x < sun.x;
    }
    CHECK(crossed && project(1).x > sun.x);
    tap(focus);
    for (int i=0; i<120; ++i) nav.update(1./60);
    CHECK(frame.hud.mode == Camera::Mode::Orbit && frame.beacons[1].selected);
    // The new close orbit can put the star behind the camera. Follow until
    // its center is on screen and outside the planet's projected disk.
    auto starVisible = [&] {
        const auto p=project(0);
        const double focal=layout.height/(2*std::tan(frame.camera.fov/2));
        return frame.camera.toView(frame.beacons[0].target.center).z<0 && p.x>0 && p.x<layout.width &&
               p.y>0 && p.y<layout.height/2 && std::hypot(p.x-layout.width/2,p.y-layout.height/2)>0.32*focal;
    };
    for (int i=0; i<1800 && !starVisible(); ++i) nav.update(1./60);
    CHECK(starVisible());
    const auto position = frame.camera.position;
    tap(project(0));
    nav.update(0.1);
    CHECK(frame.hud.mode == Camera::Mode::Free && frame.beacons[0].selected);
    CHECK((frame.camera.position-position).length() < 1e-10);
    tap(focus);
    for (int i=0; i<120; ++i) nav.update(1./60);
    CHECK(frame.hud.mode == Camera::Mode::Orbit && frame.beacons[0].selected);
    tap(focus);
    CHECK(frame.hud.mode == Camera::Mode::Free && frame.beacons[0].selected);
    tap({3,layout.reset.x,layout.reset.y});
    CHECK(!frame.beacons[0].selected && !frame.beacons[1].selected);
    return 0;
}

static int timeTest(Layout l) {
    Navigation nav;
    const auto& f=nav.frame();
    auto button=[&](float x){ return Finger{5,l.width/2+x*l.unit,l.timeY}; };
    auto tap=[&](float x,double hold=0.05) {
        auto p=button(x);
        nav.controls.down(nav.camera,l,p,0);
        nav.action(nav.controls.up(nav.camera,l,p,hold),l);
        nav.update(0);
    };
    tap(-4.6);
    const auto start=f.beacons;
    nav.action(Controls::Action::Focus,l);
    for (int i=0; i<150; ++i) nav.update(1./60);
    CHECK(f.hud.paused && f.hud.mode==Camera::Mode::Orbit && f.wind==0);
    for (size_t i=0; i<start.size(); ++i)
        CHECK((start[i].target.center-f.beacons[i].target.center).length()==0);
    tap(1);
    CHECK(f.hud.timeRate==1);
    tap(-2.6);
    CHECK(f.hud.timeRate==0.25f && f.hud.paused);
    tap(-4.6);
    nav.update(0.5);
    CHECK(nav.clock.seconds()==0.125);
    tap(4.6);
    nav.update(0.5);
    CHECK(nav.clock.seconds()==0.625);
    for (int i=0; i<8; ++i) tap(4.6);
    CHECK(f.hud.timeRate==64000 && !f.hud.paused);
    tap(-4.6);
    nav.controls.down(nav.camera,l,button(1),0);
    nav.controls.motion(nav.camera,l,std::array{button(-1)});
    nav.update(0.1);
    const auto preview=f.beacons[1].target.center;
    CHECK(f.hud.shiftDays==-2 && (preview-start[1].target.center).length()>1);
    nav.action(nav.controls.up(nav.camera,l,button(-1),1),l);
    nav.update(0);
    CHECK(f.hud.shiftDays==0 && nav.clock.seconds()==0.625-2*astro::day);
    CHECK((preview-f.beacons[1].target.center).length()<1e-12);
    CHECK(f.camera.toView(preview).cross({0,0,1}).length()<1e-6);
    tap(1,0.8);
    CHECK(nav.clock.seconds()==0 && f.hud.paused);
    CHECK((f.beacons[2].target.center-start[2].target.center).length()==0);
    nav.controls.down(nav.camera,l,button(1),0);
    nav.controls.motion(nav.camera,l,std::array{button(3)});
    nav.controls.cancel(nav.camera);
    nav.update(0.1);
    CHECK(f.hud.shiftDays==0 && nav.clock.seconds()==0 && f.hud.paused);
    return 0;
}

static int tourTest(Layout l) {
    Navigation nav;
    nav.clock.toggle();
    auto press=[&](Circle c,double duration=.1) {
        const Finger p{2,c.x,c.y};
        nav.controls.down(nav.camera,l,p,0);
        nav.action(nav.controls.up(nav.camera,l,p,duration),l);
        nav.update(0);
    };
    const auto& frame=nav.frame();
    const auto start=frame.beacons[1].target.center;
    std::array<bool,8> seen{};
    int stop=0;
    for (const auto& entry:universe::tour) {
        press(l.systems);
        ++stop;
        CHECK(frame.hud.system==stop && frame.hud.paused && frame.hud.mode==Camera::Mode::Free);
        CHECK(frame.location.systemIndex==entry.systemIndex && frame.location.galaxyIndex==entry.galaxyIndex);
        const auto first=frame.landscape;
        const auto branch=universe::resolve(frame.location,entry.planetIndex).value();
        for (uint32_t i=0;i<branch.system.count;++i) {
            auto p=branch.system.planet((entry.planetIndex+i)%branch.system.count);
            CHECK(frame.landscape.seed==uint32_t(p.seed) && frame.material==p.type);
            CHECK(!frame.beacons[1].selected);
            seen[int(p.type)]=true;
            press(l.focus);
            for (int j=0;j<110;++j) nav.update(1./60);
            CHECK(frame.hud.mode==Camera::Mode::Orbit && frame.beacons[1].selected);
            press(l.worlds);
        }
        CHECK(frame.landscape==first);
    }
    for (bool value:seen) CHECK(value);
    press(l.systems);
    CHECK(frame.hud.system==0 && (frame.beacons[1].target.center-start).length()==0);
    press(l.systems);
    press(l.systems,.8);
    CHECK(!frame.location.systemIndex && frame.landscape==planet::Terrain{});
    return 0;
}

int main() {
    CHECK(tourTest({2000,900})==0 && tourTest({1080,1920})==0);
    CHECK(timeTest({2000,900})==0 && timeTest({1080,1920})==0);
    CHECK(selectionTest({2000,900}) == 0);
    CHECK(selectionTest({1080,1920}) == 0);
    Navigation nav;
    nav.clock.faster();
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
    CHECK(std::abs((f.camera.position-f.beacons[1].target.center).length()/f.beacons[1].target.radius-3.6)<0.002);
    CHECK((f.beacons[1].target.center - start).length() > 0.8);
    CHECK(f.camera.toView(f.beacons[1].target.center).cross({0,0,1}).length() < 1e-6);
    touch(focus, 0.8);
    advance();
    CHECK(f.hud.mode == Camera::Mode::Surface);
    const auto groundPosition=[&]{
        const auto& target=f.beacons[1].target;
        return Transform{target.center,target.orientation}.inversePoint(f.camera.position);
    };
    advance();
    const auto fixed=groundPosition();
    advance();
    CHECK((fixed-groundPosition()).length()<1e-8);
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
