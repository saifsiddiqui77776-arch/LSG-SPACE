#pragma once
#include "Graphics/StarView.h"
#include "Graphics/VulkanDevice.h"
#include "Universe/StarField.h"

namespace lsg {
// One frame in flight: all swapchain framebuffers share one HDR attachment.
class VulkanStars {
public:
    explicit VulkanStars(VulkanDevice& vk) : vk_(vk) {}
    VulkanStars(const VulkanStars&) = delete;
    VulkanStars& operator=(const VulkanStars&) = delete;
    ~VulkanStars();
    void init(std::span<const Star> stars, VkFormat format, VkImageLayout finalLayout);
    void prepareTarget(VkExtent2D extent);
    void releaseTarget();
    void record(VkCommandBuffer commands, VkFramebuffer target, VkExtent2D extent,
                const Frame& frame);
    VkRenderPass pass{};
    VkImageView hdrView{},depthView{};
private:
    void makePipeline(bool display,bool terrain=false);
    VulkanDevice& vk_;
    VkPipelineLayout layout_{}, displayLayout_{};
    VkPipeline pipeline_{}, displayPipeline_{},planetPipeline_{};
    VkDescriptorSetLayout inputLayout_{};
    VkDescriptorPool pool_{};
    VkDescriptorSet input_{};
    VkImage hdr_{},depth_{};
    VkDeviceMemory hdrMemory_{},depthMemory_{};
    VkDeviceSize indexOffset_{},vertexOffset_{};
    std::weak_ptr<const planet::Mesh> uploaded_;
    VkDeviceMemory memory_{};
    VkBuffer buffer_{};
    uint32_t count_{};
    universe::Location location_{};
};

struct VulkanTarget {
    VkImageView view{};
    VkFramebuffer framebuffer{};
    void init(VkDevice device, const VulkanStars& stars, VkImage image, VkFormat format, VkExtent2D size);
    void destroy(VkDevice device);
};
} // namespace lsg
