#include <cstdio>
#include "Astronomy/Units.h"
#include "Mathematics/Quat.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

int main() {
    using namespace lsg;
    const Quat q = Quat::fromAxisAngle({0, 0, 2}, units::kPi / 2);
    CHECK((q.rotate({1, 0, 0}) - Vec3d{0, 1, 0}).length() < 1e-12);
    CHECK(((q * q).rotate({1, 0, 0}) - Vec3d{-1, 0, 0}).length() < 1e-12);
    CHECK(std::fabs(units::kKmPerParsec / units::kKmPerLightYear - 3.261563777) < 1e-8);
    // 1 km must survive at 1 AU from the origin.
    const Vec3d far{units::kKmPerAu, 0, 0};
    CHECK(std::fabs((far + Vec3d{1, 0, 0} - far).x - 1.0) < 1e-6);
    std::printf("failures: %d\n", failures);
    return failures ? 1 : 0;
}
