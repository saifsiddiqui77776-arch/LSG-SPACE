#pragma once
#include <algorithm>
#include <cstdint>
#include "Graphics/StarView.h"

namespace lsg {
constexpr uint32_t imageCount(uint32_t minimum, uint32_t maximum) {
    // A zero maximum is unbounded. FIFO can use an extra image for rendering.
    return minimum == maximum || minimum == UINT32_MAX ? minimum : minimum + 1;
}

constexpr uint32_t surfaceSize(uint32_t current, uint32_t minimum, uint32_t maximum, int requested) {
    if (current != UINT32_MAX) return current;
    return requested <= 0 ? 0 : std::clamp(uint32_t(requested), minimum, maximum);
}

// One fallback per session and one context-recovery attempt until a frame
// succeeds. Unrecoverable failures wait for the next native window.
struct Recovery {
    Api api = Api::Vulkan;
    bool retried = false;
    bool failed() {
        if (api == Api::Vulkan) {
            api = Api::GLES;
            return true;
        }
        if (retried) return false;
        retried = true;
        return true;
    }
};
} // namespace lsg
