#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace lsg::astro {
class Clock {
public:
    static constexpr std::array rates{0.25,1.,60.,3600.,14400.,64000.};
    double rate() const { return rates[index_]; }
    double seconds() const { return seconds_; }
    bool paused() const { return paused_; }
    void toggle() { paused_=!paused_; }
    void faster() { if (index_+1<rates.size()) ++index_; }
    void slower() { if (index_) --index_; }
    void normal() { index_=1; }
    bool seek(double seconds) {
        if (!std::isfinite(seconds) || std::abs(seconds)>1e12) return false;
        seconds_=seconds;
        compensation_=0;
        return true;
    }
    void advance(double dt) {
        if (paused_ || !std::isfinite(dt) || dt<=0) return;
        // Compensated sum keeps small slow-motion ticks after large seeks.
        const double step=dt*rate()-compensation_;
        const double next=seconds_+step;
        if (std::abs(next)>1e12) { paused_=true; return; }
        compensation_=(next-seconds_)-step;
        seconds_=next;
    }
private:
    double seconds_=0, compensation_=0;
    size_t index_=4;
    bool paused_=false;
};
} // namespace lsg::astro
