#include <cstdio>
#include "Astronomy/System.h"
using namespace lsg::astro;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main() {
    CHECK(validSystem(amber));
    auto broken=amber;
    broken[1].parent=1;
    CHECK(!validSystem(broken));
    broken=amber;
    broken[1].type=Type::Moon;
    CHECK(!validSystem(broken));
    broken=amber;
    broken[0].massKg=NAN;
    CHECK(!validSystem(broken));
    broken=amber;
    broken[1].name=broken[0].name;
    CHECK(!validSystem(broken));
}
