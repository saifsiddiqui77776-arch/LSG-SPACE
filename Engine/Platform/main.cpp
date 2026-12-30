#include <android_native_app_glue.h>
#include "Camera/LookController.h"
#include "Core/FrameTimer.h"
#include "Core/Log.h"
#include "Renderer/Renderer.h"

namespace {
struct App {
    lsg::Renderer renderer;
    lsg::LookController look;
    float lastX = 0, lastY = 0;
    int pointer = -1;
    bool visible = true;
};

void onCommand(android_app* a, int32_t cmd) {
    App& app = *static_cast<App*>(a->userData);
    if (cmd == APP_CMD_INIT_WINDOW && a->window && !app.renderer.init(a->window))
        LSG_ERROR("renderer init failed");
    if (cmd == APP_CMD_TERM_WINDOW) app.renderer.detach();
    if (cmd == APP_CMD_WINDOW_RESIZED || cmd == APP_CMD_CONFIG_CHANGED ||
        cmd == APP_CMD_WINDOW_REDRAW_NEEDED) app.renderer.resize();
    if (cmd == APP_CMD_LOW_MEMORY) app.renderer.trimMemory();
    if (cmd == APP_CMD_RESUME) app.visible = true;
    if (cmd == APP_CMD_PAUSE) {
        app.visible = false;
        app.look.release();
        app.look.stop();
    }
}

int32_t onInput(android_app* a, AInputEvent* e) {
    if (AInputEvent_getType(e) != AINPUT_EVENT_TYPE_MOTION) return 0;
    App& app = *static_cast<App*>(a->userData);
    const int action = AMotionEvent_getAction(e) & AMOTION_EVENT_ACTION_MASK;
    const float x = AMotionEvent_getX(e, 0), y = AMotionEvent_getY(e, 0);
    const int id = AMotionEvent_getPointerId(e, 0);
    if (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_CANCEL) {
        app.look.release();
        return 1;
    }
    if (action == AMOTION_EVENT_ACTION_DOWN) app.look.press();
    else if (action == AMOTION_EVENT_ACTION_MOVE && id == app.pointer)
        app.look.drag((x - app.lastX) * 0.003f, (y - app.lastY) * 0.003f);
    app.pointer = id;
    app.lastX = x;
    app.lastY = y;
    return 1;
}
}

void android_main(android_app* a) {
    App app;
    a->userData = &app;
    a->onAppCmd = onCommand;
    a->onInputEvent = onInput;
    lsg::FrameTimer timer;
    double elapsed = 0;
    int frames = 0;
    while (!a->destroyRequested) {
        int events = 0;
        android_poll_source* source = nullptr;
        // Block while there is nothing to draw, to save battery.
        const int timeout = (app.visible && app.renderer.ready()) ? 0 : -1;
        if (ALooper_pollOnce(timeout, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(a, source);
            continue;
        }
        if (!app.visible || !app.renderer.ready()) continue;
        const double dt = timer.tick();
        app.look.update(static_cast<float>(dt));
        app.renderer.draw(app.look.yaw, app.look.pitch);
        elapsed += dt;
        if (++frames, elapsed >= 2.0) {
            LSG_INFO("%s fps %.1f", app.renderer.api() == lsg::Api::Vulkan ? "Vulkan" : "GLES", frames / elapsed);
            elapsed = 0;
            frames = 0;
        }
    }
    app.renderer.shutdown();
}
