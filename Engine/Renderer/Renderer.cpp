#include "Renderer/Renderer.h"
#include <android/log.h>
#include "Mathematics/Mat4.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "LSGSpace", __VA_ARGS__)

namespace lsg {
namespace {
const char* kVertex = R"(#version 300 es
layout(location=0) in vec3 pos;
layout(location=1) in vec3 col;
layout(location=2) in float size;
uniform mat4 mvp;
out vec3 v;
void main() { v = col; gl_Position = mvp * vec4(pos, 1.0); gl_PointSize = size; })";

const char* kFragment = R"(#version 300 es
precision mediump float;
in vec3 v;
out vec4 o;
void main() {
    float d = length(gl_PointCoord - 0.5) * 2.0;
    o = vec4(v, 1.0 - smoothstep(0.3, 1.0, d));
})";

GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        LOG("shader error: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}
}

bool Renderer::init(ANativeWindow* window) {
    shutdown();
    display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(display_, nullptr, nullptr)) return false;
    const EGLint cfgAttr[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE,
        EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    EGLConfig config;
    EGLint n = 0;
    if (!eglChooseConfig(display_, cfgAttr, &config, 1, &n) || n < 1) { shutdown(); return false; }
    const EGLint ctxAttr[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context_ = eglCreateContext(display_, config, EGL_NO_CONTEXT, ctxAttr);
    surface_ = eglCreateWindowSurface(display_, config, window, nullptr);
    if (context_ == EGL_NO_CONTEXT || surface_ == EGL_NO_SURFACE ||
        !eglMakeCurrent(display_, surface_, surface_, context_)) { shutdown(); return false; }
    LOG("GL: %s", reinterpret_cast<const char*>(glGetString(GL_VERSION)));

    const GLuint vs = compile(GL_VERTEX_SHADER, kVertex), fs = compile(GL_FRAGMENT_SHADER, kFragment);
    program_ = glCreateProgram();
    glAttachShader(program_, vs);
    glAttachShader(program_, fs);
    glLinkProgram(program_);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint linked = 0;
    glGetProgramiv(program_, GL_LINK_STATUS, &linked);
    if (!linked) { LOG("program link failed"); shutdown(); return false; }
    mvp_ = glGetUniformLocation(program_, "mvp");

    const auto stars = loadStarField(starCache_, 20261231u);
    if (stars.empty()) {
        LOG("CPU star allocation failed");
        shutdown();
        return false;
    }
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    glGenBuffers(1, &vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, stars.size_bytes(), stars.data(), GL_STATIC_DRAW);
    const GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        LOG("star buffer setup failed: 0x%x", error);
        shutdown();
        return false;
    }
    count_ = static_cast<int>(stars.size());
    const auto memory = starCache_.stats();
    LOG("star cache CPU %zu/%zu bytes, peak %zu; VBO payload %zu bytes",
        memory.used, memory.limit, memory.peak, stars.size_bytes());
    const int sizes[] = {3, 3, 1};
    size_t offset = 0;
    for (GLuint i = 0; i < 3; ++i) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, sizeof(Star),
                              reinterpret_cast<void*>(offset));
        offset += sizes[i] * sizeof(float);
    }
    return true;
}

void Renderer::draw(float yaw, float pitch) {
    if (!ready()) return;
    EGLint w = 1, h = 1;
    eglQuerySurface(display_, surface_, EGL_WIDTH, &w);
    eglQuerySurface(display_, surface_, EGL_HEIGHT, &h);
    glViewport(0, 0, w, h);
    glClearColor(7 / 255.f, 9 / 255.f, 16 / 255.f, 1);  // #070910
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    const Mat4 mvp = Mat4::perspective(1.05f, float(w) / float(h > 0 ? h : 1), 0.1f, 100.f) *
                     Mat4::rotationX(pitch) * Mat4::rotationY(yaw);
    glUseProgram(program_);
    glUniformMatrix4fv(mvp_, 1, GL_FALSE, mvp.m.data());
    glBindVertexArray(vao_);
    glDrawArrays(GL_POINTS, 0, count_);
    if (!eglSwapBuffers(display_, surface_)) {
        LOG("swap failed: 0x%x", eglGetError());
        shutdown();
    }
}

void Renderer::trimMemory() {
    // glBufferData copies its input. The live VBO needs no CPU backing copy.
    const auto bytes = starCache_.stats().used;
    starCache_.clear();
    LOG("released %zu CPU star cache bytes", bytes);
}

void Renderer::shutdown() {
    if (display_ == EGL_NO_DISPLAY) return;
    // Destroying the context frees its GL objects.
    eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (surface_ != EGL_NO_SURFACE) eglDestroySurface(display_, surface_);
    if (context_ != EGL_NO_CONTEXT) eglDestroyContext(display_, context_);
    eglTerminate(display_);
    display_ = EGL_NO_DISPLAY;
    surface_ = EGL_NO_SURFACE;
    context_ = EGL_NO_CONTEXT;
    program_ = vao_ = vbo_ = 0;
    count_ = 0;
}
}
