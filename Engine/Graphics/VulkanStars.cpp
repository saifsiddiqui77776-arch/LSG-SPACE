#include "Graphics/VulkanStars.h"
#include <cstddef>
#include <cstring>

namespace lsg {
namespace {
constexpr uint32_t vertex[] = {
#include "vert.vk.inc"
};
constexpr uint32_t fragment[] = {
#include "frag.vk.inc"
};

struct Shader {
    VkDevice device;
    VkShaderModule module{};
    Shader(VkDevice d, std::span<const uint32_t> code) : device(d) {
        VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize = code.size_bytes();
        info.pCode = code.data();
        vkCheck(vkCreateShaderModule(device, &info, nullptr, &module), "shader module");
    }
    ~Shader() { vkDestroyShaderModule(device, module, nullptr); }
};
}

void VulkanStars::init(std::span<const Star> stars, VkFormat format, VkImageLayout finalLayout) {
    const auto device = vk_.device;
    count_ = static_cast<uint32_t>(stars.size());
    VkBufferCreateInfo buf{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    buf.size = stars.size_bytes();
    buf.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    vkCheck(vkCreateBuffer(device, &buf, nullptr, &buffer_), "star buffer");
    VkMemoryRequirements req{};
    vkGetBufferMemoryRequirements(device, buffer_, &req);
    VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    alloc.allocationSize = req.size;
    alloc.memoryTypeIndex = vk_.memoryType(req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    vkCheck(vkAllocateMemory(device, &alloc, nullptr, &memory_), "vertex allocation");
    vkCheck(vkBindBufferMemory(device, buffer_, memory_, 0), "vertex bind");
    void* data = nullptr;
    vkCheck(vkMapMemory(device, memory_, 0, buf.size, 0, &data), "vertex mapping");
    std::memcpy(data, stars.data(), stars.size_bytes());
    vkUnmapMemory(device, memory_);

    VkAttachmentDescription color{};
    color.format = format;
    color.samples = VK_SAMPLE_COUNT_1_BIT;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color.finalLayout = finalLayout;
    VkAttachmentReference reference{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &reference;
    VkSubpassDependency dep{};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.srcStageMask = dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
    VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rp.attachmentCount = rp.subpassCount = rp.dependencyCount = 1;
    rp.pAttachments = &color;
    rp.pSubpasses = &subpass;
    rp.pDependencies = &dep;
    vkCheck(vkCreateRenderPass(device, &rp, nullptr, &pass), "star render pass");
    makePipeline();
}

void VulkanStars::makePipeline() {
    const auto device = vk_.device;
    VkPushConstantRange camera{VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(StarView)};
    VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &camera;
    vkCheck(vkCreatePipelineLayout(device, &layout, nullptr, &layout_), "camera layout");
    Shader vs(device, vertex), fs(device, fragment);
    VkPipelineShaderStageCreateInfo stages[2]{};
    for (int i = 0; i < 2; ++i) {
        stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[i].stage = i ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_VERTEX_BIT;
        stages[i].module = i ? fs.module : vs.module;
        stages[i].pName = "main";
    }
    VkVertexInputBindingDescription binding{0, sizeof(Star), VK_VERTEX_INPUT_RATE_INSTANCE};
    VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Star, x)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Star, r)},
        {2, 0, VK_FORMAT_R32_SFLOAT, offsetof(Star, size)}
    };
    VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount = 1;
    input.pVertexBindingDescriptions = &binding;
    input.vertexAttributeDescriptionCount = 3;
    input.pVertexAttributeDescriptions = attributes;
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = viewport.scissorCount = 1;
    VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = states;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo samples{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState additive{};
    additive.blendEnable = VK_TRUE;
    additive.srcColorBlendFactor = additive.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    additive.dstColorBlendFactor = additive.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    additive.colorWriteMask = 0xf;
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = 1;
    blend.pAttachments = &additive;
    VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &input;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pDynamicState = &dynamic;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &samples;
    info.pColorBlendState = &blend;
    info.layout = layout_;
    info.renderPass = pass;
    vkCheck(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline_), "star pipeline");
}

void VulkanStars::record(VkCommandBuffer cmd, VkFramebuffer target, VkExtent2D extent,
                         const Frame& frame) const {
    VkClearValue clear{};
    clear.color = {{7.f / 255, 9.f / 255, 16.f / 255, 1}};
    VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    begin.renderPass = pass;
    begin.framebuffer = target;
    begin.renderArea.extent = extent;
    begin.clearValueCount = 1;
    begin.pClearValues = &clear;
    vkCmdBeginRenderPass(cmd, &begin, VK_SUBPASS_CONTENTS_INLINE);
    const VkViewport viewport{0, 0, float(extent.width), float(extent.height), 0, 1};
    vkCmdSetViewport(cmd, 0, 1, &viewport);
    vkCmdSetScissor(cmd, 0, 1, &begin.renderArea);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
    const VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &buffer_, &offset);
    drawScene(Api::Vulkan, extent.width, extent.height, frame, [&](const StarView& view) {
        vkCmdPushConstants(cmd, layout_, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(view), &view);
        vkCmdDraw(cmd, 4, view.kind == 0 ? count_ : 1, 0, 0);
    });
    vkCmdEndRenderPass(cmd);
}

VulkanStars::~VulkanStars() {
    const auto d = vk_.device;
    vkDestroyPipeline(d, pipeline_, nullptr);
    vkDestroyPipelineLayout(d, layout_, nullptr);
    vkDestroyRenderPass(d, pass, nullptr);
    vkDestroyBuffer(d, buffer_, nullptr);
    vkFreeMemory(d, memory_, nullptr);
}

void VulkanTarget::init(VkDevice device, VkRenderPass pass, VkImage image, VkFormat format, VkExtent2D size) {
    VkImageViewCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    info.image = image;
    info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    info.format = format;
    info.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCheck(vkCreateImageView(device, &info, nullptr, &view), "image view");
    VkFramebufferCreateInfo frame{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    frame.renderPass = pass;
    frame.attachmentCount = 1;
    frame.pAttachments = &view;
    frame.width = size.width;
    frame.height = size.height;
    frame.layers = 1;
    vkCheck(vkCreateFramebuffer(device, &frame, nullptr, &framebuffer), "framebuffer");
}

void VulkanTarget::destroy(VkDevice device) {
    vkDestroyFramebuffer(device, framebuffer, nullptr);
    vkDestroyImageView(device, view, nullptr);
    *this = {};
}
} // namespace lsg
