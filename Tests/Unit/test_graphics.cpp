#include <cmath>
#include <cstdio>
#include "Graphics/Presentation.h"

using namespace lsg;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

int main() {
    Recovery state;
    CHECK(state.api == Api::Vulkan);
    CHECK(state.failed() && state.api == Api::GLES);
    CHECK(state.failed());
    CHECK(!state.failed());
    CHECK(imageCount(2, 0) == 3);
    CHECK(imageCount(2, 2) == 2);
    CHECK(imageCount(1, 3) == 2);
    CHECK(surfaceSize(640, 1, 1080, 720) == 640);
    CHECK(surfaceSize(UINT32_MAX, 16, 1920, 2048) == 1920);
    CHECK(surfaceSize(UINT32_MAX, 16, 1920, 1) == 16);
    CHECK(surfaceSize(UINT32_MAX, 16, 1920, 0) == 0);
    CHECK(surfaceSize(0, 16, 1920, 1024) == 0);
    const auto vk = starView(Api::Vulkan, 1920, 1080, 0, 0);
    const auto gl = starView(Api::GLES, 1920, 1080, 0, 0);
    CHECK(vk.mvp.m[0] == gl.mvp.m[0]);
    CHECK(vk.mvp.m[5] == -gl.mvp.m[5]);
    CHECK(std::abs(vk.invHeight * 1080 - 1) < 1e-6f);
    auto depth = [](const StarView& view, float distance) {
        return (view.mvp.m[14] - distance * view.mvp.m[10]) / distance;
    };
    CHECK(std::abs(depth(vk, 0.1f)) < 1e-5f);
    CHECK(std::abs(depth(gl, 0.1f) + 1) < 1e-5f);
    CHECK(std::abs(depth(vk, 100) - 1) < 1e-5f);
    CHECK(std::abs(depth(gl, 100) - 1) < 1e-5f);
    std::printf("failures: %d\n", failures);
    return failures ? 1 : 0;
}
