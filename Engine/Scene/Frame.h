#pragma once
#include "Camera/Controls.h"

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
};
} // namespace lsg
