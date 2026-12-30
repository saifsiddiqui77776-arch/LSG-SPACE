#include <cstdio>
#include "Mathematics/Mat4.h"
#include "Universe/StarField.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

int main() {
    using lsg::Mat4;
    const Mat4 r = Mat4::rotationY(0.7f), p = r * Mat4::identity();
    for (int i = 0; i < 16; ++i) CHECK(std::fabs(p.m[i] - r.m[i]) < 1e-6f);
    const Mat4 back = r * Mat4::rotationY(-0.7f), id = Mat4::identity();
    for (int i = 0; i < 16; ++i) CHECK(std::fabs(back.m[i] - id.m[i]) < 1e-6f);
    const auto a = lsg::makeStarField(42, 100), b = lsg::makeStarField(42, 100);
    CHECK(a.size() == 100);
    for (size_t i = 0; i < a.size(); ++i) {
        CHECK(a[i].x == b[i].x && a[i].z == b[i].z);
        CHECK(std::fabs(std::sqrt(a[i].x * a[i].x + a[i].y * a[i].y + a[i].z * a[i].z) - 50) < 0.01f);
    }
    std::printf("failures: %d\n", failures);
    return failures ? 1 : 0;
}
