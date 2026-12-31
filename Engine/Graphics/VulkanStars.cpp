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
constexpr uint32_t resolve[] = {
#include "display.vk.inc"
};
constexpr VkFormat hdrFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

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
    const auto topology=planet::indices();
    indexOffset_=stars.size_bytes();
    vertexOffset_=indexOffset_+topology.size()*sizeof(uint16_t);
    buf.size = vertexOffset_+planet::maxTiles*sizeof(planet::Tile);
    buf.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT|VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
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
    std::memcpy(static_cast<char*>(data)+indexOffset_,topology.data(),topology.size()*sizeof(uint16_t));
    vkUnmapMemory(device, memory_);

    VkFormatProperties props{};
    vkGetPhysicalDeviceFormatProperties(vk_.gpu,hdrFormat,&props);
    if (!(props.optimalTilingFeatures & VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT)) {
        LSG_ERROR("Vulkan RGBA16F blending unavailable");
        throw GraphicsError{};
    }
    VkAttachmentDescription colors[3]{};
    VkAttachmentReference outputs[2]{};
    VkSubpassDescription subpasses[2]{};
    for (uint32_t i=0; i<2; ++i) {
        colors[i].format = i ? format : hdrFormat;
        colors[i].samples = VK_SAMPLE_COUNT_1_BIT;
        colors[i].loadOp = i ? VK_ATTACHMENT_LOAD_OP_DONT_CARE : VK_ATTACHMENT_LOAD_OP_CLEAR;
        colors[i].storeOp = i ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
        colors[i].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        colors[i].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        colors[i].finalLayout = i ? finalLayout : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        outputs[i] = {i,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        subpasses[i].pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpasses[i].colorAttachmentCount = 1;
        subpasses[i].pColorAttachments = &outputs[i];
    }
    colors[2]=colors[0];
    colors[2].format=VK_FORMAT_D16_UNORM;
    colors[2].finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    VkAttachmentReference depth{2,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    subpasses[0].pDepthStencilAttachment=&depth;
    VkAttachmentReference input{0,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    subpasses[1].inputAttachmentCount = 1;
    subpasses[1].pInputAttachments = &input;
    constexpr auto outputStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    constexpr auto colorAccess = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
    VkSubpassDependency dependencies[]{
        {VK_SUBPASS_EXTERNAL,0,outputStage,outputStage|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|
            VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,0,colorAccess|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT|
            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT,0},
        {VK_SUBPASS_EXTERNAL,1,outputStage,outputStage,0,colorAccess,0},
        {0,1,outputStage,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
         VK_ACCESS_INPUT_ATTACHMENT_READ_BIT,VK_DEPENDENCY_BY_REGION_BIT}
    };
    VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    rp.attachmentCount = 3;
    rp.subpassCount = 2;
    rp.dependencyCount = 3;
    rp.pAttachments = colors;
    rp.pSubpasses = subpasses;
    rp.pDependencies = dependencies;
    vkCheck(vkCreateRenderPass(device, &rp, nullptr, &pass), "star render pass");
    VkDescriptorSetLayoutBinding binding{0,VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
    VkDescriptorSetLayoutCreateInfo set{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    set.bindingCount = 1;
    set.pBindings = &binding;
    vkCheck(vkCreateDescriptorSetLayout(device,&set,nullptr,&inputLayout_),"HDR input layout");
    VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT,1};
    VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pool.poolSizeCount = pool.maxSets = 1;
    pool.pPoolSizes = &size;
    vkCheck(vkCreateDescriptorPool(device,&pool,nullptr,&pool_),"HDR pool");
    VkDescriptorSetAllocateInfo sets{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    sets.descriptorPool = pool_;
    sets.descriptorSetCount = 1;
    sets.pSetLayouts = &inputLayout_;
    vkCheck(vkAllocateDescriptorSets(device,&sets,&input_),"HDR input");
    makePipeline(false);
    makePipeline(false,true);
    makePipeline(true);
}

void VulkanStars::prepareTarget(VkExtent2D extent) {
    const auto device = vk_.device;
    VkImageCreateInfo image{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    image.imageType = VK_IMAGE_TYPE_2D;
    image.format = hdrFormat;
    image.extent = {extent.width,extent.height,1};
    image.mipLevels = image.arrayLayers = 1;
    image.samples = VK_SAMPLE_COUNT_1_BIT;
    image.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT |
                  VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT;
    vkCheck(vkCreateImage(device,&image,nullptr,&hdr_),"HDR target");
    VkMemoryRequirements req{};
    vkGetImageMemoryRequirements(device,hdr_,&req);
    VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    alloc.allocationSize = req.size;
    alloc.memoryTypeIndex = vk_.memoryType(req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    vkCheck(vkAllocateMemory(device,&alloc,nullptr,&hdrMemory_),"HDR memory");
    vkCheck(vkBindImageMemory(device,hdr_,hdrMemory_,0),"bind HDR memory");
    VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    view.image = hdr_;
    view.viewType = VK_IMAGE_VIEW_TYPE_2D;
    view.format = hdrFormat;
    view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    vkCheck(vkCreateImageView(device,&view,nullptr,&hdrView),"HDR view");
    VkDescriptorImageInfo info{VK_NULL_HANDLE,hdrView,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = input_;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT;
    write.pImageInfo = &info;
    vkUpdateDescriptorSets(device,1,&write,0,nullptr);
    image.format=VK_FORMAT_D16_UNORM;
    image.usage=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT;
    vkCheck(vkCreateImage(device,&image,nullptr,&depth_),"depth target");
    vkGetImageMemoryRequirements(device,depth_,&req);
    alloc.allocationSize=req.size;
    alloc.memoryTypeIndex=vk_.memoryType(req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    vkCheck(vkAllocateMemory(device,&alloc,nullptr,&depthMemory_),"depth memory");
    vkCheck(vkBindImageMemory(device,depth_,depthMemory_,0),"bind depth memory");
    view.image=depth_;
    view.format=image.format;
    view.subresourceRange.aspectMask=VK_IMAGE_ASPECT_DEPTH_BIT;
    vkCheck(vkCreateImageView(device,&view,nullptr,&depthView),"depth view");
}

void VulkanStars::releaseTarget() {
    vkDestroyImageView(vk_.device,depthView,nullptr);
    vkDestroyImage(vk_.device,depth_,nullptr);
    vkFreeMemory(vk_.device,depthMemory_,nullptr);
    depthView=VK_NULL_HANDLE;
    depth_=VK_NULL_HANDLE;
    depthMemory_=VK_NULL_HANDLE;
    vkDestroyImageView(vk_.device,hdrView,nullptr);
    vkDestroyImage(vk_.device,hdr_,nullptr);
    vkFreeMemory(vk_.device,hdrMemory_,nullptr);
    hdrView = VK_NULL_HANDLE;
    hdr_ = VK_NULL_HANDLE;
    hdrMemory_ = VK_NULL_HANDLE;
}

void VulkanStars::makePipeline(bool display,bool terrain) {
    const auto device = vk_.device;
    VkPushConstantRange camera{VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(StarView)};
    VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &camera;
    layout.setLayoutCount = display ? 1 : 0;
    layout.pSetLayouts = &inputLayout_;
    auto& pipelineLayout = display ? displayLayout_ : layout_;
    auto& pipeline = terrain ? planetPipeline_ : display ? displayPipeline_ : pipeline_;
    if (!terrain) vkCheck(vkCreatePipelineLayout(device, &layout, nullptr, &pipelineLayout), "camera layout");
    Shader vs(device, vertex), fs(device,display ? std::span<const uint32_t>(resolve) : std::span<const uint32_t>(fragment));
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
    if (terrain) {
        binding={0,sizeof(planet::Vertex),VK_VERTEX_INPUT_RATE_VERTEX};
        attributes[1].offset=0;
        attributes[2].offset=offsetof(planet::Vertex,height);
    }
    input.vertexBindingDescriptionCount = 1;
    input.pVertexBindingDescriptions = &binding;
    input.vertexAttributeDescriptionCount = 3;
    input.pVertexAttributeDescriptions = attributes;
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = terrain ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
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
    VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depth.depthTestEnable=depth.depthWriteEnable=terrain;
    depth.depthCompareOp=VK_COMPARE_OP_LESS;
    info.pDepthStencilState=&depth;
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &input;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pDynamicState = &dynamic;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &samples;
    info.pColorBlendState = &blend;
    info.layout = pipelineLayout;
    info.subpass = display ? 1 : 0;
    info.renderPass = pass;
    vkCheck(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline), "star pipeline");
}

void VulkanStars::record(VkCommandBuffer cmd, VkFramebuffer target, VkExtent2D extent,
                         const Frame& frame) {
    // The single frame fence has completed before recording starts.
    if (location_!=frame.location) {
        void* data=nullptr;
        vkCheck(vkMapMemory(vk_.device,memory_,0,indexOffset_,0,&data),"star field mapping");
        fillStarField(frame.location,{static_cast<Star*>(data),count_});
        vkUnmapMemory(vk_.device,memory_);
        location_=frame.location;
    }
    if (frame.terrain && !frame.terrain->empty() && uploaded_.lock()!=frame.terrain) {
        if (frame.terrain->size()>planet::maxTiles) throw GraphicsError{};
        void* data=nullptr;
        vkCheck(vkMapMemory(vk_.device,memory_,0,VK_WHOLE_SIZE,0,&data),"terrain mapping");
        std::memcpy(static_cast<char*>(data)+vertexOffset_,frame.terrain->data(),frame.terrain->size()*sizeof(planet::Tile));
        vkUnmapMemory(vk_.device,memory_);
        uploaded_=frame.terrain;
    }
    VkClearValue clear[3]{};
    clear[0].color = {{0,0,0,1}};
    clear[2].depthStencil={1,0};
    VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    begin.renderPass = pass;
    begin.framebuffer = target;
    begin.renderArea.extent = extent;
    begin.clearValueCount = 3;
    begin.pClearValues = clear;
    vkCmdBeginRenderPass(cmd, &begin, VK_SUBPASS_CONTENTS_INLINE);
    const VkViewport viewport{0, 0, float(extent.width), float(extent.height), 0, 1};
    vkCmdSetViewport(cmd, 0, 1, &viewport);
    vkCmdSetScissor(cmd, 0, 1, &begin.renderArea);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
    const VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &buffer_, &offset);
    auto layout = layout_;
    auto drawQuad = [&](const StarView& view) {
        vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(view), &view);
        if (view.kind==planetPass) {
            vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,planetPipeline_);
            vkCmdBindVertexBuffers(cmd,0,1,&buffer_,&vertexOffset_);
            vkCmdBindIndexBuffer(cmd,buffer_,indexOffset_,VK_INDEX_TYPE_UINT16);
            vkCmdDrawIndexed(cmd,frame.terrain->size()*planet::indicesPerTile,1,0,0,0);
            vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline_);
            vkCmdBindVertexBuffers(cmd,0,1,&buffer_,&offset);
            return;
        }
        vkCmdDraw(cmd, 4, view.kind == 0 ? count_ : 1, 0, 0);
    };
    drawScene(Api::Vulkan,extent.width,extent.height,frame,drawQuad);
    vkCmdNextSubpass(cmd,VK_SUBPASS_CONTENTS_INLINE);
    layout = displayLayout_;
    vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,displayPipeline_);
    vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_GRAPHICS,layout,0,1,&input_,0,nullptr);
    drawDisplay(extent.width,extent.height,frame,true,drawQuad);
    vkCmdEndRenderPass(cmd);
}

VulkanStars::~VulkanStars() {
    const auto d = vk_.device;
    releaseTarget();
    vkDestroyPipeline(d,displayPipeline_,nullptr);
    vkDestroyPipelineLayout(d,displayLayout_,nullptr);
    vkDestroyDescriptorPool(d,pool_,nullptr);
    vkDestroyDescriptorSetLayout(d,inputLayout_,nullptr);
    vkDestroyPipeline(d, pipeline_, nullptr);
    vkDestroyPipeline(d,planetPipeline_,nullptr);
    vkDestroyPipelineLayout(d, layout_, nullptr);
    vkDestroyRenderPass(d, pass, nullptr);
    vkDestroyBuffer(d, buffer_, nullptr);
    vkFreeMemory(d, memory_, nullptr);
}

void VulkanTarget::init(VkDevice device, const VulkanStars& stars, VkImage image, VkFormat format, VkExtent2D size) {
    VkImageViewCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    info.image = image;
    info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    info.format = format;
    info.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCheck(vkCreateImageView(device, &info, nullptr, &view), "image view");
    VkFramebufferCreateInfo frame{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    frame.renderPass = stars.pass;
    VkImageView attachments[]{stars.hdrView,view,stars.depthView};
    frame.attachmentCount = 3;
    frame.pAttachments = attachments;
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
