#pragma once
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/native_window.h>
#include "Universe/StarFieldCache.h"

namespace lsg {
class Renderer {
public:
    bool init(ANativeWindow* window);
    void draw(float yaw, float pitch);
    void trimMemory();
    void shutdown();
    bool ready() const { return surface_ != EGL_NO_SURFACE; }
private:
    StarFieldCache starCache_{256 * 1024};
    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLSurface surface_ = EGL_NO_SURFACE;
    EGLContext context_ = EGL_NO_CONTEXT;
    GLuint program_ = 0, vao_ = 0, vbo_ = 0;
    GLint mvp_ = -1;
    int count_ = 0;
};
}
