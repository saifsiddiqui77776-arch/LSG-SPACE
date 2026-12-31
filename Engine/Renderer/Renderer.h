#pragma once
#include "Graphics/Backend.h"
#include "Graphics/Presentation.h"
#include "Universe/StarFieldCache.h"
#include "Planet/Stream.h"

namespace lsg {
class Renderer {
public:
    bool init(ANativeWindow* window);
    void resize();
    void detach();
    void draw(const Frame& frame);
    void trimMemory();
    void shutdown();
    bool ready() const { return window_ && backend_ && backend_->drawable(); }
    Api api() const { return recovery_.api; }
private:
    bool attach();
    bool recover();
    Recovery recovery_;
    ANativeWindow* window_{};
    std::unique_ptr<Backend> backend_;
    std::unique_ptr<planet::Stream> terrain_;
    StarFieldCache starCache_{256 * 1024};
};
}
