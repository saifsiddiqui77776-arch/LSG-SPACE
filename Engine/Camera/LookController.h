#pragma once
#include <algorithm>
#include <cmath>

namespace lsg {
// Drag to look around; keeps gliding after release, independent of frame rate.
class LookController {
    static constexpr float kDamping = 4.0f;  // per second
    float vx_ = 0, vy_ = 0, px_ = 0, py_ = 0;
    bool touching_ = false;
    void turn(float dx, float dy) {
        yaw += dx;
        pitch = std::clamp(pitch + dy, -1.5f, 1.5f);
    }
public:
    float yaw = 0, pitch = 0;
    void press() { touching_ = true; stop(); }
    void release() { touching_ = false; }
    void stop() { vx_ = vy_ = px_ = py_ = 0; }
    void drag(float dx, float dy) { px_ += dx; py_ += dy; }
    void update(float dt) {
        if (dt <= 0) return;
        if (touching_ || px_ != 0 || py_ != 0) {
            turn(px_, py_);
            vx_ = 0.5f * (vx_ + px_ / dt);
            vy_ = 0.5f * (vy_ + py_ / dt);
            px_ = py_ = 0;
        } else {
            const float decay = std::exp(-kDamping * dt), k = (1 - decay) / kDamping;
            turn(vx_ * k, vy_ * k);
            vx_ *= decay;
            vy_ *= decay;
        }
    }
};
}
