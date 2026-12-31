#pragma once
#include <memory>
#include "Camera/Controls.h"
#include "Planet/Mesh.h"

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
    float exposure = 1;
    std::shared_ptr<const planet::Mesh> terrain;
    bool atmosphere = true;
    bool clouds = true;
    bool oceans = true;
    float wind = 0;

    float safeExposure() const {
        return std::isfinite(exposure) ? std::clamp(exposure,0.0625f,16.f) : 1.f;
    }
};
} // namespace lsg
