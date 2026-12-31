#include "Graphics/VulkanStars.h"
#include "Graphics/Presentation.h"
#include <vector>

namespace lsg {
namespace {
VkSurfaceFormatKHR chooseFormat(VulkanDevice& vk) {
    uint32_t n = 0;
    vkCheck(vkGetPhysicalDeviceSurfaceFormatsKHR(vk.gpu, vk.surface, &n, nullptr), "count formats");
    std::vector<VkSurfaceFormatKHR> formats(n);
    vkCheck(vkGetPhysicalDeviceSurfaceFormatsKHR(vk.gpu, vk.surface, &n, formats.data()), "surface formats");
    for (auto format : formats) {
        if (format.colorSpace != VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) continue;
        if (format.format == VK_FORMAT_UNDEFINED) format.format = VK_FORMAT_R8G8B8A8_UNORM;
        // The tone mapper encodes the output. Avoid a second sRGB conversion.
        if (format.format != VK_FORMAT_R8G8B8A8_UNORM && format.format != VK_FORMAT_B8G8R8A8_UNORM) continue;
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(vk.gpu, format.format, &props);
        if (props.optimalTilingFeatures & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT) return format;
    }
    LSG_ERROR("No compatible Vulkan display format");
    throw GraphicsError{};
}

struct SwapImage {
    VulkanTarget target;
    // Presentation can outlive the submit fence. Reuse only after reacquiring
    // this exact image, when its previous presentation has consumed the signal.
    VkSemaphore rendered{};
};

class VulkanBackend final : public Backend {
public:
    ~VulkanBackend() override { detach(); }
    void attach(ANativeWindow* window, std::span<const Star> data) override;
    void detach() override;
    void resize() override { dirty_ = true; }
    bool drawable() const override { return dirty_ || chain_; }
    void draw(const Frame& scene) override;
private:
    void rebuild();
    void releaseImages();
    void invalidate();

    VulkanDevice vk_;
    std::unique_ptr<VulkanStars> stars_;
    ANativeWindow* window_{};
    VkSurfaceFormatKHR format_{};
    VkExtent2D extent_{};
    VkSwapchainKHR chain_{};
    VkCommandBuffer cmd_{};
    VkFence finished_{};
    VkSemaphore acquired_{};
    std::vector<SwapImage> frames_;
    bool dirty_{};
    unsigned invalidations_{};
};

void VulkanBackend::attach(ANativeWindow* window, std::span<const Star> data) {
    window_ = window;
    vk_.open(window);
    auto format = chooseFormat(vk_);
    if (!stars_ || format_.format != format.format) {
        stars_ = std::make_unique<VulkanStars>(vk_);
        stars_->init(data, format.format, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    }
    format_ = format;
    invalidations_ = 0;
    rebuild();
}

void VulkanBackend::releaseImages() {
    auto d = vk_.device;
    if (!d) return;
    if (cmd_) vkFreeCommandBuffers(d, vk_.pool, 1, &cmd_);
    cmd_ = VK_NULL_HANDLE;
    for (auto& frame : frames_) {
        frame.target.destroy(d);
        vkDestroySemaphore(d, frame.rendered, nullptr);
    }
    frames_.clear();
    if (stars_) stars_->releaseTarget();
    vkDestroyFence(d, finished_, nullptr);
    vkDestroySemaphore(d, acquired_, nullptr);
    vkDestroySwapchainKHR(d, chain_, nullptr);
    chain_ = VK_NULL_HANDLE;
    finished_ = VK_NULL_HANDLE;
    acquired_ = VK_NULL_HANDLE;
}

void VulkanBackend::detach() {
    if (!window_) return;
    if (vk_.device) vkDeviceWaitIdle(vk_.device);
    releaseImages();
    vk_.detach();
    window_ = nullptr;
}

void VulkanBackend::rebuild() {
    const auto d = vk_.device;
    if (chain_) {
        vkCheck(vkDeviceWaitIdle(d), "wait before swapchain resize");
        releaseImages();
    }
    VkSurfaceCapabilitiesKHR caps{};
    vkCheck(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vk_.gpu, vk_.surface, &caps), "surface capabilities");
    extent_.width = surfaceSize(caps.currentExtent.width, caps.minImageExtent.width,
                                caps.maxImageExtent.width, ANativeWindow_getWidth(window_));
    extent_.height = surfaceSize(caps.currentExtent.height, caps.minImageExtent.height,
                                 caps.maxImageExtent.height, ANativeWindow_getHeight(window_));
    dirty_ = false;
    if (!extent_.width || !extent_.height) return;
    if (!(caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)) throw GraphicsError{};
    VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = vk_.surface;
    info.minImageCount = imageCount(caps.minImageCount, caps.maxImageCount);
    info.imageFormat = format_.format;
    info.imageColorSpace = format_.colorSpace;
    info.imageExtent = extent_;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    info.preTransform = caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR
                      ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR : caps.currentTransform;
    info.compositeAlpha = (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)
        ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
        : static_cast<VkCompositeAlphaFlagBitsKHR>(caps.supportedCompositeAlpha & -caps.supportedCompositeAlpha);
    info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    info.clipped = VK_TRUE;
    vkCheck(vkCreateSwapchainKHR(d, &info, nullptr, &chain_), "create swapchain");
    uint32_t n = 0;
    vkCheck(vkGetSwapchainImagesKHR(d, chain_, &n, nullptr), "count swapchain images");
    std::vector<VkImage> images(n);
    vkCheck(vkGetSwapchainImagesKHR(d, chain_, &n, images.data()), "get swapchain images");
    frames_.resize(n);
    stars_->prepareTarget(extent_);
    VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (uint32_t i = 0; i < n; ++i) {
        frames_[i].target.init(d, *stars_, images[i], format_.format, extent_);
        vkCheck(vkCreateSemaphore(d, &semaphore, nullptr, &frames_[i].rendered), "present semaphore");
    }
    vkCheck(vkCreateSemaphore(d, &semaphore, nullptr, &acquired_), "acquire semaphore");
    VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    vkCheck(vkCreateFence(d, &fence, nullptr, &finished_), "frame fence");
    VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    alloc.commandPool = vk_.pool;
    alloc.commandBufferCount = 1;
    vkCheck(vkAllocateCommandBuffers(d, &alloc, &cmd_), "frame command buffer");
    LSG_INFO("Vulkan swapchain %ux%u, %u images", extent_.width, extent_.height, n);
}

void VulkanBackend::invalidate() {
    if (++invalidations_ > 3) {
        LSG_ERROR("Repeated out-of-date Vulkan surface");
        throw GraphicsError{};
    }
    dirty_ = true;
}

void VulkanBackend::draw(const Frame& scene) {
    if (dirty_) rebuild();
    if (!chain_) return;
    const auto d = vk_.device;
    // One submission in flight bounds latency and makes command buffer reuse explicit.
    vkCheck(vkWaitForFences(d, 1, &finished_, VK_TRUE, 1000000000ULL), "frame fence wait");
    uint32_t index = 0;
    VkResult acquired = vkAcquireNextImageKHR(d, chain_, 50000000ULL, acquired_, VK_NULL_HANDLE, &index);
    if (acquired == VK_TIMEOUT || acquired == VK_NOT_READY) return;
    if (acquired == VK_ERROR_OUT_OF_DATE_KHR) return invalidate();
    if (acquired != VK_SUBOPTIMAL_KHR) vkCheck(acquired, "acquire image");
    auto& frame = frames_[index];
    vkCheck(vkResetCommandBuffer(cmd_, 0), "reset frame commands");
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkCheck(vkBeginCommandBuffer(cmd_, &begin), "begin frame");
    stars_->record(cmd_, frame.target.framebuffer, extent_, scene);
    vkCheck(vkEndCommandBuffer(cmd_), "end frame");
    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.waitSemaphoreCount = submit.commandBufferCount = submit.signalSemaphoreCount = 1;
    submit.pWaitSemaphores = &acquired_;
    submit.pWaitDstStageMask = &waitStage;
    submit.pCommandBuffers = &cmd_;
    submit.pSignalSemaphores = &frame.rendered;
    vkCheck(vkResetFences(d, 1, &finished_), "reset frame fence");
    vkCheck(vkQueueSubmit(vk_.queue, 1, &submit, finished_), "submit frame");
    VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    present.waitSemaphoreCount = present.swapchainCount = 1;
    present.pWaitSemaphores = &frame.rendered;
    present.pSwapchains = &chain_;
    present.pImageIndices = &index;
    VkResult result = vkQueuePresentKHR(vk_.queue, &present);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) return invalidate();
    if (result != VK_SUBOPTIMAL_KHR) vkCheck(result, "present frame");
    // Some Android drivers always report SUBOPTIMAL for compositor rotation.
    // Rebuild once, then accept valid images until resize or OUT_OF_DATE.
    if (acquired == VK_SUBOPTIMAL_KHR || result == VK_SUBOPTIMAL_KHR) {
        if (!invalidations_) invalidate();
    } else invalidations_ = 0;
}
}

std::unique_ptr<Backend> makeVulkan() { return std::make_unique<VulkanBackend>(); }
} // namespace lsg
