#include "Renderer/Renderer.h"
#include "Core/Log.h"
#include "Planet/Prepare.h"
#include <android/native_window.h>

namespace lsg {
bool Renderer::init(ANativeWindow* window) {
    detach();
    window_ = window;
    recovery_.retried = false;
    return window_ && attach();
}

bool Renderer::attach() {
    const auto stars = loadStarField(starCache_, universe::defaultSeed);
    if (stars.empty()) {
        LSG_ERROR("CPU star allocation failed");
        backend_.reset();
        return false;
    }
    do {
        try {
            if (!backend_) backend_ = api() == Api::Vulkan ? makeVulkan() : makeGles();
            backend_->attach(window_, stars);
            const auto memory = starCache_.stats();
            LSG_INFO("%s attached, %zu stars, CPU cache %zu/%zu bytes, peak %zu",
                     api() == Api::Vulkan ? "Vulkan" : "GLES", stars.size(),
                     memory.used, memory.limit, memory.peak);
            return true;
        } catch (const GraphicsError&) {
            LSG_ERROR("Graphics initialization failed");
        } catch (const std::bad_alloc&) {
            LSG_ERROR("Graphics allocation failed");
        }
    } while (recover());
    return false;
}

bool Renderer::recover() {
    // Release the old producer before connecting EGL to the same native window.
    backend_.reset();
    if (!recovery_.failed()) {
        LSG_ERROR("Waiting for a new window after repeated graphics errors");
        return false;
    }
    LSG_INFO("Recovering with OpenGL ES");
    return true;
}

void Renderer::draw(const Frame& frame) {
    if (!ready()) return;
    try {
        if (!terrain_) terrain_=std::make_unique<planet::Stream>();
        auto prepared=frame;
        planet::prepare(*terrain_,prepared,ANativeWindow_getWidth(window_),ANativeWindow_getHeight(window_));
        backend_->draw(prepared);
        recovery_.retried = false;
        return;
    } catch (const GraphicsError&) {
        LSG_ERROR("Graphics frame failed");
    } catch (const std::bad_alloc&) {
        LSG_ERROR("Graphics frame allocation failed");
        terrain_.reset();
    } catch (const std::system_error& error) {
        LSG_ERROR("Terrain worker failed: %s",error.what());
        terrain_.reset();
    }
    if (recover()) attach();
}

void Renderer::resize() {
    if (!window_ || !backend_) return;
    try {
        backend_->resize();
    } catch (const GraphicsError&) {
        if (recover()) attach();
    }
}

void Renderer::detach() {
    if (window_ && backend_) backend_->detach();
    window_ = nullptr;
}

void Renderer::trimMemory() {
    if (terrain_) terrain_->trim();
    starCache_.clear();
    if (!window_) backend_.reset();
    LSG_INFO("Cleared star and terrain caches");
}

void Renderer::shutdown() {
    detach();
    terrain_.reset();
    backend_.reset();
    starCache_.clear();
}
} // namespace lsg
