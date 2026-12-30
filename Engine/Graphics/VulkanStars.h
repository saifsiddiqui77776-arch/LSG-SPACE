#pragma once
#include "Graphics/StarView.h"
#include "Graphics/VulkanDevice.h"
#include "Universe/StarField.h"

namespace lsg {
// One immutable instance buffer and one pipeline per device and target format.
class VulkanStars {
public:
    explicit VulkanStars(VulkanDevice& vk) : vk_(vk) {}
    VulkanStars(const VulkanStars&) = delete;
    VulkanStars& operator=(const VulkanStars&) = delete;
    ~VulkanStars();
    void init(std::span<const Star> stars, VkFormat format, VkImageLayout finalLayout);
    void record(VkCommandBuffer commands, VkFramebuffer target, VkExtent2D extent,
                float yaw, float pitch) const;
    VkRenderPass pass{};
private:
    void makePipeline();
    VulkanDevice& vk_;
    VkPipelineLayout layout_{};
    VkPipeline pipeline_{};
    VkDeviceMemory memory_{};
    VkBuffer buffer_{};
    uint32_t count_{};
};

struct VulkanTarget {
    VkImageView view{};
    VkFramebuffer framebuffer{};
    void init(VkDevice device, VkRenderPass pass, VkImage image, VkFormat format, VkExtent2D size);
    void destroy(VkDevice device);
};
} // namespace lsg
