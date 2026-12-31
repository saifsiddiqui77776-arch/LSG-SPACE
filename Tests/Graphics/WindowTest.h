#pragma once
#include <media/NdkImageReader.h>
#include <cstdio>
#include <memory>
#include "Renderer/Renderer.h"
#include "Scene/Navigation.h"
#include "Planet/Prepare.h"

namespace lsg {
// Android's ImageReader gives both producers a real ANativeWindow without
// needing a second Activity. Consume each frame before requesting another.
inline bool windowTest() {
    Renderer renderer;
    Navigation navigation;
    planet::Stream terrain;
    auto gl = makeGles();
    const auto data = makeStarField(20261231u, 6000);
    for (int width : {320, 480, 320}) {
        AImageReader* raw = nullptr;
        if (AImageReader_new(width, 240, AIMAGE_FORMAT_RGBA_8888, 3, &raw) != AMEDIA_OK) return false;
        std::unique_ptr<AImageReader, decltype(&AImageReader_delete)> reader(raw, AImageReader_delete);
        ANativeWindow* window = nullptr;
        if (AImageReader_getWindow(raw, &window) != AMEDIA_OK) return false;
        for (auto api : {Api::Vulkan, Api::GLES}) {
            if (api == Api::Vulkan) {
                if (!renderer.init(window) || renderer.api() != api || !renderer.ready()) return false;
            } else gl->attach(window, data);
            for (int i = 0; i < 6; ++i) {
                navigation.update(0.05);
                if (api == Api::Vulkan) {
                    if (i == 2) renderer.resize();
                    if (i == 4) renderer.trimMemory();
                    renderer.draw(navigation.frame());
                    if (renderer.api() != api) return false;
                } else {
                    if (i == 2) gl->resize();
                    auto frame=navigation.frame();
                    planet::prepare(terrain,frame,width,240);
                    gl->draw(frame);
                }
                AImage* image = nullptr;
                if (AImageReader_acquireNextImage(raw, &image) != AMEDIA_OK) return false;
                std::unique_ptr<AImage, decltype(&AImage_delete)> frame(image, AImage_delete);
                uint8_t* pixels = nullptr;
                int length = 0, stride = 0;
                if (AImage_getPlaneData(image, 0, &pixels, &length) != AMEDIA_OK ||
                    AImage_getPlaneRowStride(image, 0, &stride) != AMEDIA_OK ||
                    stride < width * 4 || length < 239 * stride + width * 4) return false;
                int lit = 0;
                for (int y = 0; y < 240; ++y)
                    for (int x = 0; x < width; ++x) lit += pixels[y * stride + 4*x] > 64;
                if (lit < 100 || lit > width * 120) return false;
            }
            if (api == Api::Vulkan) renderer.detach();
            else gl->detach();
            std::printf("%s: 6 native window frames at %dx240\n", api == Api::Vulkan ? "Vulkan" : "GLES", width);
        }
        if (renderer.ready()) return false;
    }
    renderer.shutdown();
    return true;
}
} // namespace lsg
