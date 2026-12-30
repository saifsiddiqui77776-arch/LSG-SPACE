#include <android_native_app_glue.h>
#include <algorithm>
#include "Renderer/Renderer.h"

namespace {
struct App {
    lsg::Renderer renderer;
    float yaw = 0, pitch = 0, lastX = 0, lastY = 0;
    int pointer = -1;
    bool visible = true;
};

void onCommand(android_app* a, int32_t cmd) {
    App& app = *static_cast<App*>(a->userData);
    if (cmd == APP_CMD_INIT_WINDOW && a->window) app.renderer.init(a->window);
    if (cmd == APP_CMD_TERM_WINDOW) app.renderer.shutdown();
    if (cmd == APP_CMD_RESUME) app.visible = true;
    if (cmd == APP_CMD_PAUSE) app.visible = false;
}

int32_t onInput(android_app* a, AInputEvent* e) {
    if (AInputEvent_getType(e) != AINPUT_EVENT_TYPE_MOTION) return 0;
    App& app = *static_cast<App*>(a->userData);
    const int action = AMotionEvent_getAction(e) & AMOTION_EVENT_ACTION_MASK;
    const float x = AMotionEvent_getX(e, 0), y = AMotionEvent_getY(e, 0);
    const int id = AMotionEvent_getPointerId(e, 0);
    if (action == AMOTION_EVENT_ACTION_MOVE && id == app.pointer) {
        app.yaw += (x - app.lastX) * 0.003f;
        app.pitch = std::clamp(app.pitch + (y - app.lastY) * 0.003f, -1.5f, 1.5f);
    }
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
    while (!a->destroyRequested) {
        int events = 0;
        android_poll_source* source = nullptr;
        // Block while there is nothing to draw, to save battery.
        const int timeout = (app.visible && app.renderer.ready()) ? 0 : -1;
        if (ALooper_pollOnce(timeout, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(a, source);
            continue;
        }
        if (app.visible) app.renderer.draw(app.yaw, app.pitch);
    }
    app.renderer.shutdown();
}
