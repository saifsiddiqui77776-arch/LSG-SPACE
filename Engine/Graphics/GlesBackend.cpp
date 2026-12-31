#include "Graphics/GlesBackend.h"
#include "Core/Log.h"
#include <cstddef>

namespace lsg {
namespace {
const char* vertex =
#include "vert.gl.inc"
;
const char* fragment =
#include "frag.gl.inc"
;

void eglCheck(bool ok, const char* operation) {
    if (ok) return;
    LSG_ERROR("%s failed: EGL 0x%x", operation, eglGetError());
    throw GraphicsError{};
}

void glCheck(const char* operation) {
    const GLenum error = glGetError();
    if (error == GL_NO_ERROR) return;
    LSG_ERROR("%s failed: GL 0x%x", operation, error);
    throw GraphicsError{};
}

void addShader(GLuint program, GLenum stage, const char* version, const char* source) {
    const GLuint shader = glCreateShader(stage);
    const char* parts[] = {version, source};
    glShaderSource(shader, 2, parts, nullptr);
    glCompileShader(shader);
    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        char log[1024]{};
        glGetShaderInfoLog(shader, sizeof log, nullptr, log);
        LSG_ERROR("GL shader %x: %s", stage, log);
        glDeleteShader(shader);
        throw GraphicsError{};
    }
    glAttachShader(program, shader);
    glDeleteShader(shader);
}
}

std::unique_ptr<Backend> makeGles() { return std::make_unique<GlesBackend>(); }

void GlesBackend::attach(ANativeWindow* window, std::span<const Star> data) {
    open(window, 0, 0, data);
}

void GlesBackend::attachOffscreen(int width, int height, std::span<const Star> data) {
    open(nullptr, width, height, data);
}

void GlesBackend::open(ANativeWindow* window, int width, int height, std::span<const Star> data) {
    offscreen_ = !window;
    if (context_ == EGL_NO_CONTEXT) {
        display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        eglCheck(eglInitialize(display_, nullptr, nullptr), "initialize display");
        const EGLint attributes[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE,
            window ? EGL_WINDOW_BIT : EGL_PBUFFER_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
            EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE};
        EGLint count = 0;
        eglCheck(eglChooseConfig(display_, attributes, &config_, 1, &count) && count, "choose config");
        const EGLint preferred[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 2, EGL_NONE};
        context_ = eglCreateContext(display_, config_, EGL_NO_CONTEXT, preferred);
        if (context_ == EGL_NO_CONTEXT) {
            eglGetError();
            const EGLint compatible[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
            context_ = eglCreateContext(display_, config_, EGL_NO_CONTEXT, compatible);
        }
        eglCheck(context_ != EGL_NO_CONTEXT, "create ES context");
    }
    const EGLint size[] = {EGL_WIDTH, width, EGL_HEIGHT, height, EGL_NONE};
    surface_ = window ? eglCreateWindowSurface(display_, config_, reinterpret_cast<EGLNativeWindowType>(window), nullptr)
                      : eglCreatePbufferSurface(display_, config_, size);
    eglCheck(surface_ != EGL_NO_SURFACE, "create EGL surface");
    eglCheck(eglMakeCurrent(display_, surface_, surface_, context_), "bind ES context");
    if (!program_) upload(data);
    resize();
}

void GlesBackend::upload(std::span<const Star> data) {
    GLint major = 0, minor = 0, limit = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &limit);
    LSG_INFO("OpenGL ES %d.%d: %s, max texture %d", major, minor, glGetString(GL_RENDERER), limit);
    if (major < 3) throw GraphicsError{};
    const char* version = major > 3 || minor >= 2 ? "#version 320 es\n" : "#version 300 es\n";
    program_ = glCreateProgram();
    addShader(program_, GL_VERTEX_SHADER, version, vertex);
    addShader(program_, GL_FRAGMENT_SHADER, version, fragment);
    glLinkProgram(program_);
    GLint linked = 0;
    glGetProgramiv(program_, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[1024]{};
        glGetProgramInfoLog(program_, sizeof log, nullptr, log);
        LSG_ERROR("GL program link: %s", log);
        throw GraphicsError{};
    }
    mvp_ = glGetUniformLocation(program_, "mvp");
    params_ = glGetUniformLocation(program_, "params");
    rect_ = glGetUniformLocation(program_, "rect");
    sphere_ = glGetUniformLocation(program_, "sphere");
    spin_ = glGetUniformLocation(program_, "spin");
    directExposure_ = glGetUniformLocation(program_, "directExposure");
    if (mvp_ < 0 || params_ < 0 || rect_ < 0 || sphere_ < 0 || spin_ < 0 || directExposure_ < 0)
        throw GraphicsError{};
    glGenVertexArrays(1, &vao_);
    glBindVertexArray(vao_);
    glGenBuffers(1, &vbo_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, data.size_bytes(), data.data(), GL_STATIC_DRAW);
    const size_t offsets[] = {offsetof(Star, x), offsetof(Star, r), offsetof(Star, size)};
    for (GLuint i = 0; i < 3; ++i) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, i == 2 ? 1 : 3, GL_FLOAT, GL_FALSE, sizeof(Star),
                              reinterpret_cast<const void*>(offsets[i]));
        glVertexAttribDivisor(i, 1);
    }
    count_ = static_cast<GLsizei>(data.size());
    const auto topology=planet::indices();
    glGenVertexArrays(1,&planetVao_);
    glBindVertexArray(planetVao_);
    glGenBuffers(1,&vertices_);
    glBindBuffer(GL_ARRAY_BUFFER,vertices_);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(planet::Vertex),nullptr);
    glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(planet::Vertex),
                          reinterpret_cast<const void*>(offsetof(planet::Vertex,height)));
    glGenBuffers(1,&indices_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,indices_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,topology.size()*sizeof(uint16_t),topology.data(),GL_STATIC_DRAW);
    glCheck("GL star upload");
}

void GlesBackend::releaseTarget() {
    glDeleteFramebuffers(1,&framebuffer_);
    glDeleteTextures(1,&color_);
    glDeleteRenderbuffers(1,&depth_);
    framebuffer_ = color_ = depth_ = 0;
}

void GlesBackend::resize() {
    const auto oldWidth = width_, oldHeight = height_;
    eglCheck(eglQuerySurface(display_, surface_, EGL_WIDTH, &width_), "surface width");
    eglCheck(eglQuerySurface(display_, surface_, EGL_HEIGHT, &height_), "surface height");
    if (oldWidth == width_ && oldHeight == height_) return;
    releaseTarget();
    if (!allowHdr_ || !drawable()) return;
    glGenTextures(1,&color_);
    glBindTexture(GL_TEXTURE_2D,color_);
    glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA16F,width_,height_);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D,0);
    glGenFramebuffers(1,&framebuffer_);
    glBindFramebuffer(GL_FRAMEBUFFER,framebuffer_);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,color_,0);
    glGenRenderbuffers(1,&depth_);
    glBindRenderbuffer(GL_RENDERBUFFER,depth_);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT16,width_,height_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth_);
    const auto status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    const auto error = glGetError();
    if (error != GL_NO_ERROR || status != GL_FRAMEBUFFER_COMPLETE) {
        LSG_INFO("ES HDR unavailable (0x%x, 0x%x), mapping layers directly",status,error);
        releaseTarget();
    }
}

void GlesBackend::draw(const Frame& frame) {
    if (width_ < 1 || height_ < 1) return;
    if (location_!=frame.location) {
        glBindBuffer(GL_ARRAY_BUFFER,vbo_);
        auto* stars=static_cast<Star*>(glMapBufferRange(GL_ARRAY_BUFFER,0,count_*sizeof(Star),
                                        GL_MAP_WRITE_BIT|GL_MAP_INVALIDATE_BUFFER_BIT));
        if (!stars) throw GraphicsError{};
        fillStarField(frame.location,{stars,size_t(count_)});
        if (!glUnmapBuffer(GL_ARRAY_BUFFER)) throw GraphicsError{};
        location_=frame.location;
    }
    glViewport(0, 0, width_, height_);
    glBindFramebuffer(GL_FRAMEBUFFER,framebuffer_);
    glClearColor(0,0,0,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(program_);
    glBindVertexArray(vao_);
    glUniform1f(directExposure_,hdrActive() ? 0.f : frame.safeExposure());
    auto drawQuad = [&](const StarView& view) {
        glUniformMatrix4fv(mvp_, 1, GL_FALSE, view.mvp.m.data());
        glUniform4f(params_, view.invWidth, view.invHeight, view.kind, view.state);
        glUniform4fv(rect_, 1, view.rect.data());
        glUniform4fv(sphere_, 1, view.sphere.data());
        glUniform4fv(spin_, 1, view.spin.data());
        if (view.kind==planetPass) {
            const auto& mesh=frame.terrain;
            if (mesh->size()>planet::maxTiles) throw GraphicsError{};
            glBindVertexArray(planetVao_);
            if (uploaded_.lock()!=mesh) {
                glBindBuffer(GL_ARRAY_BUFFER,vertices_);
                glBufferData(GL_ARRAY_BUFFER,mesh->size()*sizeof(planet::Tile),mesh->data(),GL_STREAM_DRAW);
                uploaded_=mesh;
            }
            glEnable(GL_DEPTH_TEST);
            glDrawElements(GL_TRIANGLES,mesh->size()*planet::indicesPerTile,GL_UNSIGNED_SHORT,nullptr);
            glDisable(GL_DEPTH_TEST);
            glBindVertexArray(vao_);
            return;
        }
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, view.kind == 0 ? count_ : 1);
    };
    drawScene(Api::GLES,width_,height_,frame,drawQuad);
    if (hdrActive()) {
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glBindTexture(GL_TEXTURE_2D,color_);
    }
    drawDisplay(width_,height_,frame,hdrActive(),drawQuad);
    glBindTexture(GL_TEXTURE_2D,0);
    glCheck("GL star draw");
    if (!offscreen_) eglCheck(eglSwapBuffers(display_, surface_), "present ES frame");
}

void GlesBackend::detach() {
    if (surface_ == EGL_NO_SURFACE) return;
    if (eglGetCurrentContext() == context_) releaseTarget();
    width_ = height_ = 0;
    eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroySurface(display_, surface_);
    surface_ = EGL_NO_SURFACE;
}

GlesBackend::~GlesBackend() {
    detach();
    // The context exclusively owns this program, VAO and buffer.
    if (context_ != EGL_NO_CONTEXT) eglDestroyContext(display_, context_);
    if (display_ != EGL_NO_DISPLAY) eglTerminate(display_);
}
} // namespace lsg
