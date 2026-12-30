#pragma once
#include <android/native_window.h>
#include <vulkan/vulkan.h>
#ifndef VK_KHR_android_surface
#include <vulkan/vulkan_android.h>
#endif
#include "Core/Log.h"
#include "Graphics/Backend.h"

namespace lsg {
inline void vkCheck(VkResult result, const char* operation) {
    if (result == VK_SUCCESS) return;
    LSG_ERROR("%s failed: VkResult %d", operation, int(result));
    throw GraphicsError{};
}

// Owns one graphics queue. Null window selects offscreen rendering for tests.
class VulkanDevice {
public:
    VulkanDevice() = default;
    VulkanDevice(const VulkanDevice&) = delete;
    VulkanDevice& operator=(const VulkanDevice&) = delete;
    ~VulkanDevice();
    void open(ANativeWindow* window);
    void detach();
    uint32_t memoryType(uint32_t bits, VkMemoryPropertyFlags required) const;

    VkInstance instance{};
    VkSurfaceKHR surface{};
    VkPhysicalDevice gpu{};
    VkDevice device{};
    uint32_t family{};
    VkQueue queue{};
    VkCommandPool pool{};
private:
    bool supports(VkPhysicalDevice candidate, uint32_t index) const;
};
} // namespace lsg
