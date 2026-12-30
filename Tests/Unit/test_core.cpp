#include <cstdio>
#include "Camera/LookController.h"
#include "Core/FrameTimer.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

static float glide(int fps) {
    lsg::LookController c;
    c.press();
    c.drag(0.1f, 0);
    c.update(0.02f);
    c.release();
    for (int i = 0; i < fps; ++i) c.update(1.0f / fps);
    return c.yaw;
}

int main() {
    CHECK(glide(30) > 0.5f);
    CHECK(std::fabs(glide(30) - glide(120)) < 1e-4f);
    lsg::FrameTimer t;
    const double dt = t.tick();
    CHECK(dt >= 0 && dt <= 0.1);
    std::printf("failures: %d\n", failures);
    return failures ? 1 : 0;
}
