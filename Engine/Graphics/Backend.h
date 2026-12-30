#pragma once
#include <memory>
#include "Graphics/StarView.h"
#include "Universe/StarField.h"

struct ANativeWindow;
namespace lsg {
struct GraphicsError {};

// The app thread owns the window from INIT_WINDOW until TERM_WINDOW. Each
// backend uploads its own copy of the data before attach() returns.
class Backend {
public:
    virtual ~Backend() = default;
    virtual void attach(ANativeWindow* window, std::span<const Star> data) = 0;
    virtual void detach() = 0;
    virtual void resize() = 0;
    virtual bool drawable() const = 0;
    virtual void draw(float yaw, float pitch) = 0;
};
std::unique_ptr<Backend> makeVulkan();
std::unique_ptr<Backend> makeGles();
} // namespace lsg
