#include "Graphics/VulkanDevice.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace lsg {
namespace {
bool swapchainSupported(VkPhysicalDevice gpu) {
    uint32_t n = 0;
    if (vkEnumerateDeviceExtensionProperties(gpu, nullptr, &n, nullptr) != VK_SUCCESS) return false;
    std::vector<VkExtensionProperties> props(n);
    if (vkEnumerateDeviceExtensionProperties(gpu, nullptr, &n, props.data()) != VK_SUCCESS) return false;
    return std::any_of(props.begin(), props.end(), [](auto& p) {
        return std::strcmp(p.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0;
    });
}
}

bool VulkanDevice::supports(VkPhysicalDevice candidate, uint32_t index) const {
    if (!surface) return true;
    VkBool32 present = VK_FALSE;
    return vkGetPhysicalDeviceSurfaceSupportKHR(candidate, index, surface, &present) == VK_SUCCESS && present;
}

void VulkanDevice::open(ANativeWindow* window) {
    if (!instance) {
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName = "LSG SPACE";
        app.apiVersion = VK_API_VERSION_1_0;
        const char* extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
        VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        info.pApplicationInfo = &app;
        info.enabledExtensionCount = window ? 2 : 0;
        info.ppEnabledExtensionNames = extensions;
        vkCheck(vkCreateInstance(&info, nullptr, &instance), "create instance");
    }
    if (window) {
        VkAndroidSurfaceCreateInfoKHR info{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
        info.window = window;
        vkCheck(vkCreateAndroidSurfaceKHR(instance, &info, nullptr, &surface), "create Android surface");
    }
    if (device) {
        if (!supports(gpu, family)) throw GraphicsError{};
        return;
    }
    uint32_t n = 0;
    vkCheck(vkEnumeratePhysicalDevices(instance, &n, nullptr), "count devices");
    std::vector<VkPhysicalDevice> devices(n);
    vkCheck(vkEnumeratePhysicalDevices(instance, &n, devices.data()), "enumerate devices");
    for (auto candidate : devices) {
        if (surface && !swapchainSupported(candidate)) continue;
        uint32_t count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, nullptr);
        std::vector<VkQueueFamilyProperties> families(count);
        vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, families.data());
        for (uint32_t i = 0; i < count; ++i) {
            if (!(families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) || !supports(candidate, i)) continue;
            gpu = candidate;
            family = i;
            break;
        }
        if (gpu) break;
    }
    if (!gpu) {
        LSG_ERROR("No compatible Vulkan graphics queue");
        throw GraphicsError{};
    }
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(gpu, &props);
    VkPhysicalDeviceFeatures features{};
    vkGetPhysicalDeviceFeatures(gpu, &features);
    LSG_INFO("Vulkan %u.%u: %s, max texture %u, largePoints %u", VK_VERSION_MAJOR(props.apiVersion),
             VK_VERSION_MINOR(props.apiVersion), props.deviceName, props.limits.maxImageDimension2D,
             features.largePoints);
    const float priority = 1;
    VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    q.queueFamilyIndex = family;
    q.queueCount = 1;
    q.pQueuePriorities = &priority;
    const char* swapchain = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    VkDeviceCreateInfo info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &q;
    info.enabledExtensionCount = window ? 1 : 0;
    info.ppEnabledExtensionNames = &swapchain;
    vkCheck(vkCreateDevice(gpu, &info, nullptr, &device), "create device");
    vkGetDeviceQueue(device, family, 0, &queue);
    VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    poolInfo.queueFamilyIndex = family;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    vkCheck(vkCreateCommandPool(device, &poolInfo, nullptr, &pool), "create command pool");
}

uint32_t VulkanDevice::memoryType(uint32_t bits, VkMemoryPropertyFlags required) const {
    VkPhysicalDeviceMemoryProperties memory{};
    vkGetPhysicalDeviceMemoryProperties(gpu, &memory);
    for (uint32_t i = 0; i < memory.memoryTypeCount; ++i) {
        if ((bits & (1u << i)) && (memory.memoryTypes[i].propertyFlags & required) == required) return i;
    }
    LSG_ERROR("No Vulkan memory type for flags %u", required);
    throw GraphicsError{};
}

void VulkanDevice::detach() {
    if (surface) vkDestroySurfaceKHR(instance, surface, nullptr);
    surface = VK_NULL_HANDLE;
}

VulkanDevice::~VulkanDevice() {
    if (device) {
        vkDestroyCommandPool(device, pool, nullptr);
        vkDestroyDevice(device, nullptr);
    }
    detach();
    if (instance) vkDestroyInstance(instance, nullptr);
}
} // namespace lsg
