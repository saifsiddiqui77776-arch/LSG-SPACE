#include <android_native_app_glue.h>
#include "Scene/Navigation.h"
#include "Core/FrameTimer.h"
#include "Core/Log.h"
#include "Renderer/Renderer.h"

namespace {
struct App {
    lsg::Renderer renderer;
    lsg::Navigation navigation;
    lsg::FrameTimer timer;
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
    if (cmd == APP_CMD_RESUME || cmd == APP_CMD_INIT_WINDOW) app.timer.reset();
    if (cmd == APP_CMD_PAUSE) app.visible = false;
    if (cmd == APP_CMD_PAUSE || cmd == APP_CMD_TERM_WINDOW || cmd == APP_CMD_LOST_FOCUS ||
        cmd == APP_CMD_WINDOW_RESIZED || cmd == APP_CMD_CONFIG_CHANGED)
        app.navigation.controls.cancel(app.navigation.camera);
}

int32_t onInput(android_app* a, AInputEvent* e) {
    if (AInputEvent_getType(e) != AINPUT_EVENT_TYPE_MOTION) return 0;
    App& app = *static_cast<App*>(a->userData);
    auto& nav = app.navigation;
    auto& controls = nav.controls;
    const auto code = AMotionEvent_getAction(e);
    const int action = code & AMOTION_EVENT_ACTION_MASK;
    if (action == AMOTION_EVENT_ACTION_CANCEL || !a->window || !app.visible) {
        controls.cancel(nav.camera);
        return 1;
    }
    const lsg::Layout layout{float(ANativeWindow_getWidth(a->window)), float(ANativeWindow_getHeight(a->window))};
    const size_t index = (code & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    const size_t count = AMotionEvent_getPointerCount(e);
    std::array<lsg::Finger, 32> points;
    if (layout.unit <= 0 || count > points.size() || index >= count) return 0;
    for (size_t i = 0; i < count; ++i)
        points[i] = {AMotionEvent_getPointerId(e,i), AMotionEvent_getX(e,i), AMotionEvent_getY(e,i)};
    const double seconds = AMotionEvent_getEventTime(e) * 1e-9;
    if (action == AMOTION_EVENT_ACTION_DOWN || action == AMOTION_EVENT_ACTION_POINTER_DOWN)
        controls.down(nav.camera, layout, points[index], seconds);
    else if (action == AMOTION_EVENT_ACTION_MOVE)
        controls.motion(nav.camera, layout, {points.data(),count});
    else if (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_POINTER_UP)
        nav.action(controls.up(nav.camera, layout, points[index], seconds), layout);
    else return 0;
    return 1;
}
}

void android_main(android_app* a) {
    App app;
    a->userData = &app;
    a->onAppCmd = onCommand;
    a->onInputEvent = onInput;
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
        const double dt = app.timer.tick(1.0);
        app.navigation.update(dt);
        app.renderer.draw(app.navigation.frame());
        elapsed += dt;
        if (++frames, elapsed >= 2.0) {
            LSG_INFO("%s fps %.1f", app.renderer.api() == lsg::Api::Vulkan ? "Vulkan" : "GLES", frames / elapsed);
            elapsed = 0;
            frames = 0;
        }
    }
    app.renderer.shutdown();
}
