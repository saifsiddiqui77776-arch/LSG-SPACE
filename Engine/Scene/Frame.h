#pragma once
#include <memory>
#include "Camera/Controls.h"
#include "Planet/Terrain.h"
#include "Universe/World.h"
#include "Universe/Nebula.h"
#include "Universe/Address.h"

namespace lsg {
struct Beacon {
    Target target{};
    bool selected = false;
    Vec3d toStar{}; // world-space unit direction before display scaling
};

struct Frame {
    CameraPose camera;
    std::array<Beacon,3> beacons{}; // primary, terrain planet, rocky moon
    Hud hud{};
    bool showControls = false;
    bool showSky = true;
    bool showStars = true;
    bool showDeepSpace = true;
    universe::Location location{};
    universe::SkyFeatures sky=universe::skyFeatures(location.root,0,0,location.observer(location.host()));
    float exposure = 1;
    std::shared_ptr<const planet::Mesh> terrain;
    planet::Terrain landscape{};
    universe::WorldType material=universe::WorldType::Terrestrial;
    Vec3d stellarColor{1,.54,.19};
    void setWorld(const universe::World& world) {
        using Type=universe::WorldType;
        material=world.type;
        atmosphere=world.air!=universe::Air::Vacuum;
        clouds=atmosphere && material!=Type::Desert && material!=Type::Volcanic;
        oceans=world.waterFraction>0;
        const bool giant=material==Type::Gas || material==Type::IceGiant;
        const float offset=oceans ? float((.55-world.waterFraction)*.019) : .009f;
        landscape={uint32_t(world.seed),offset,giant ? 0.f : material==Type::Volcanic ? 1.4f : 1.f};
    }
    bool atmosphere = true;
    bool clouds = true;
    bool oceans = true;
    float wind = 0;

    float safeExposure() const {
        return std::isfinite(exposure) ? std::clamp(exposure,0.0625f,16.f) : 1.f;
    }
};
} // namespace lsg
