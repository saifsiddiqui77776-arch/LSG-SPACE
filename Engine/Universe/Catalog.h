#pragma once
#include "Universe/Address.h"
#include "Universe/World.h"
#include "Universe/Nebula.h"

namespace lsg::universe {
// The root seed and parent indices, including kind, identify an object even
// when another branch happens to draw the same random terrain seed.
enum class Level { Universe, Galaxy, Nebula, System, Star, Planet, Moon };
struct Address {
    Seed root;
    Level level=Level::Universe;
    uint32_t galaxyIndex=0, systemIndex=0, planetIndex=0, nebulaIndex=0;
    auto operator<=>(const Address&) const = default;

    std::optional<Address> parent() const {
        switch (level) {
        case Level::Universe: return {};
        case Level::Galaxy: return Address{root};
        case Level::System: case Level::Nebula: return Address{root,Level::Galaxy,galaxyIndex};
        case Level::Star: return Address{root,Level::System,galaxyIndex,systemIndex};
        case Level::Planet: return Address{root,Level::Star,galaxyIndex,systemIndex};
        case Level::Moon: return Address{root,Level::Planet,galaxyIndex,systemIndex,planetIndex};
        }
        return {};
    }
};

struct Branch {
    Location location;
    uint32_t planetIndex;
    System system;
    World planet, satellite;
    Address id() const {
        return {location.root,Level::Moon,location.galaxyIndex,*location.systemIndex,planetIndex};
    }
    auto bodies() const { return std::array{system.star.primary(),planet.body,satellite.body}; }
};

// Resolve just one parent chain. No global object table or traversal required.
inline std::optional<Branch> resolve(Location where,uint32_t planetIndex) {
    const auto host=where.host();
    if (!where.systemIndex || *where.systemIndex>=host.systems) return {};
    const auto system=systemFor(stellar(host,*where.systemIndex));
    if (planetIndex>=system.count) return {};
    const auto p=system.planet(planetIndex);
    return Branch{where,planetIndex,system,p,moon(p,system.star)};
}

// Reproducible entry points chosen for distinct materials and clear sightlines
// at the epoch. All physical properties come from the normal generator.
struct Stop { uint32_t galaxyIndex, systemIndex, planetIndex; };
inline constexpr std::array tour{
    Stop{0,95,2},Stop{1,364,0},Stop{2,274,2},Stop{3,1406,6},Stop{4,529,0},Stop{5,22,5}
};
} // namespace lsg::universe
