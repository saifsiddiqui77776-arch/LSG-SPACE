#pragma once
#include <compare>
#include <optional>
#include "Universe/Galaxy.h"

namespace lsg::universe {
// Version 1. The complete path is the identifier; generated random values and
// transient scene handles are never used as persistent keys. Null = Amber.
struct Location {
    Seed root=defaultSeed;
    uint32_t galaxyIndex=0;
    std::optional<uint32_t> systemIndex;
    auto operator<=>(const Location&) const = default;

    Galaxy host() const { return galaxy(root,galaxyIndex); }
    Vec3d observer(const Galaxy& g) const {
        return systemIndex ? g.site(*systemIndex).pc : Vec3d{-.23,0,.49}*g.radiusPc;
    }
};
} // namespace lsg::universe
