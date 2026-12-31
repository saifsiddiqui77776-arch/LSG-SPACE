#pragma once
#include <memory>
#include "Camera/Controls.h"
#include "Planet/Mesh.h"

namespace lsg {
struct Beacon {
    Target target{};
    Quat orientation{};
    bool selected = false;
};

struct Frame {
    CameraPose camera;
    std::array<Beacon,2> beacons{};
    Hud hud{};
    bool showControls = false;
    bool showSky = true;
    bool showStars = true;
    float exposure = 1;
    std::shared_ptr<const planet::Mesh> terrain;
    bool atmosphere = true;

    float safeExposure() const {
        return std::isfinite(exposure) ? std::clamp(exposure,0.0625f,16.f) : 1.f;
    }
};
} // namespace lsg
