#pragma once
#include <algorithm>
#include <chrono>

namespace lsg {
// Seconds since the previous tick, capped so a pause cannot cause a huge jump.
class FrameTimer {
    using Clock = std::chrono::steady_clock;
    Clock::time_point last_ = Clock::now();
public:
    void reset() { last_=Clock::now(); }
    double tick(double cap=0.1) {
        const auto now = Clock::now();
        const double dt = std::chrono::duration<double>(now - last_).count();
        last_ = now;
        return std::clamp(dt, 0.0, cap);
    }
};
}
