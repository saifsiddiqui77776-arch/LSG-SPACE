#include <cstdio>
#include "Planet/Stream.h"

using namespace lsg;
using namespace lsg::planet;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main() {
    Stream terrain;
    View view{{0,0,35},{},600,800,360};
    auto far = terrain.update(view);
    CHECK(far->size()<=6 && !far->empty() && terrain.pending()==0);
    CHECK(terrain.update(view)==far);
    view.eye.z=1.08;
    CHECK(view.error({5,3,4,4})<0); // far hemisphere
    CHECK(view.error({4,3,4,4})>0);
    view.toCamera=Quat::fromAxisAngle({0,1,0},3.14159);
    CHECK(terrain.update(view)->empty());
    view.toCamera={};
    for (int i=0; i<10; ++i) {
        auto q=Quat::fromAxisAngle({0,1,0},0.61*i);
        view.eye=q.rotate({0,0,1.08});
        view.toCamera={q.w,-q.x,-q.y,-q.z};
        auto first=terrain.update(view);
        CHECK(!first->empty() && terrain.pending()>0);
        while (terrain.pending()) {
            CHECK(terrain.pending()<=Stream::queueLimit);
            std::this_thread::yield();
            auto snapshot=terrain.update(view);
            CHECK(snapshot->size()<=maxTiles && !snapshot->empty());
            CHECK(terrain.cached()<=Stream::capacity);
        }
        auto close = terrain.update(view);
        CHECK(close->size()>far->size() && terrain.update(view)==close);
        int depth=0;
        for (auto k:terrain.visible()) depth=std::max(depth,k.level);
        CHECK(depth>=4 && depth<=maxLevel);
    }
    CHECK(terrain.cached()==Stream::capacity);
    terrain.trim();
    CHECK(terrain.cached()==0 && terrain.pending()==0 && terrain.visible().empty());
    CHECK(!terrain.update(view)->empty());
    CHECK(terrain.pending()>0);
    const Terrain gas{42,0,0};
    auto switched=terrain.update(view,gas);
    while (terrain.pending()) switched=terrain.update(view,gas);
    CHECK(switched && !switched->empty());
    for (const auto& tile:*switched) for (const auto& v:tile) CHECK(v.height==0);
    CHECK(terrain.update(view)!=switched);
    terrain.trim();
    CHECK(!terrain.pending() && !far->empty());
}
