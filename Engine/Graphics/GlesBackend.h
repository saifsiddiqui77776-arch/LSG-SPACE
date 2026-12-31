#pragma once
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include "Graphics/Backend.h"

namespace lsg {
class GlesBackend final : public Backend {
public:
    explicit GlesBackend(bool allowHdr = true) : allowHdr_(allowHdr) {}
    bool hdrActive() const { return framebuffer_ != 0; }
    GlesBackend(const GlesBackend&) = delete;
    GlesBackend& operator=(const GlesBackend&) = delete;
    ~GlesBackend() override;
    void attach(ANativeWindow* window, std::span<const Star> data) override;
    void attachOffscreen(int width, int height, std::span<const Star> data);
    void detach() override;
    void resize() override;
    bool drawable() const override { return width_ > 0 && height_ > 0; }
    void draw(const Frame& frame) override;
private:
    void open(ANativeWindow* window, int width, int height, std::span<const Star> data);
    void upload(std::span<const Star> data);
    void releaseTarget();
    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLContext context_ = EGL_NO_CONTEXT;
    EGLSurface surface_ = EGL_NO_SURFACE;
    EGLConfig config_{};
    EGLint width_{}, height_{};
    GLuint program_{}, vao_{}, vbo_{};
    GLuint framebuffer_{}, color_{}, depth_{};
    GLuint planetVao_{}, vertices_{}, indices_{};
    std::weak_ptr<const planet::Mesh> uploaded_;
    GLint directExposure_{};
    GLint mvp_{}, params_{}, rect_{}, sphere_{}, spin_{};
    GLsizei count_{};
    universe::Location location_{};
    bool offscreen_{};
    bool allowHdr_;
};
} // namespace lsg
