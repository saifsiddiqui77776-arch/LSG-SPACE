#include <cstdio>
#include <vector>
#include "Graphics/VulkanStars.h"
#include "Graphics/GlesBackend.h"
#include "WindowTest.h"

using namespace lsg;
namespace {
constexpr uint32_t w = 320, h = 180;
constexpr VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;
using Pixels = std::vector<unsigned char>;

struct Offscreen {
    VulkanDevice vk;
    VulkanTarget target;
    VkImage image{};
    VkBuffer readback{};
    VkDeviceMemory color{}, cpu{};
    VkCommandBuffer cmd{};

    VkDeviceMemory allocate(VkMemoryRequirements req, VkMemoryPropertyFlags flags) {
        VkMemoryAllocateInfo info{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        info.allocationSize = req.size;
        info.memoryTypeIndex = vk.memoryType(req.memoryTypeBits, flags);
        VkDeviceMemory memory{};
        vkCheck(vkAllocateMemory(vk.device, &info, nullptr, &memory), "test memory");
        return memory;
    }

    void init() {
        vk.open(nullptr);
        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(vk.gpu, &props);
        std::printf("Vulkan: %s\n", props.deviceName);
        auto d = vk.device;
        VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = format;
        info.extent = {w, h, 1};
        info.mipLevels = info.arrayLayers = 1;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        vkCheck(vkCreateImage(d, &info, nullptr, &image), "test image");
        VkMemoryRequirements req{};
        vkGetImageMemoryRequirements(d, image, &req);
        color = allocate(req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        vkCheck(vkBindImageMemory(d, image, color, 0), "test image memory");
        VkBufferCreateInfo buf{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        buf.size = w * h * 4;
        buf.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        vkCheck(vkCreateBuffer(d, &buf, nullptr, &readback), "readback buffer");
        vkGetBufferMemoryRequirements(d, readback, &req);
        cpu = allocate(req, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        vkCheck(vkBindBufferMemory(d, readback, cpu, 0), "readback memory");
        VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        alloc.commandPool = vk.pool;
        alloc.commandBufferCount = 1;
        vkCheck(vkAllocateCommandBuffers(d, &alloc, &cmd), "test commands");
    }

    Pixels render(VulkanStars& stars, float yaw) {
        vkCheck(vkResetCommandBuffer(cmd, 0), "reset test commands");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        vkCheck(vkBeginCommandBuffer(cmd, &begin), "begin test commands");
        stars.record(cmd, target.framebuffer, {w,h}, yaw, 0.2f);
        VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             0, 1, &barrier, 0, nullptr, 0, nullptr);
        VkBufferImageCopy region{};
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        region.imageExtent = {w,h,1};
        vkCmdCopyImageToBuffer(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback, 1, &region);
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
                             0, 1, &barrier, 0, nullptr, 0, nullptr);
        vkCheck(vkEndCommandBuffer(cmd), "end test commands");
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &cmd;
        vkCheck(vkQueueSubmit(vk.queue, 1, &submit, VK_NULL_HANDLE), "test submit");
        vkCheck(vkQueueWaitIdle(vk.queue), "test completion");
        void* raw = nullptr;
        vkCheck(vkMapMemory(vk.device, cpu, 0, VK_WHOLE_SIZE, 0, &raw), "read pixels");
        auto p = static_cast<unsigned char*>(raw);
        Pixels result(p, p + w*h*4);
        vkUnmapMemory(vk.device, cpu);
        return result;
    }

    ~Offscreen() {
        if (!vk.device) return;
        target.destroy(vk.device);
        vkDestroyBuffer(vk.device, readback, nullptr);
        vkFreeMemory(vk.device, cpu, nullptr);
        vkDestroyImage(vk.device, image, nullptr);
        vkFreeMemory(vk.device, color, nullptr);
    }
};
}

int main() try {
    auto data = makeStarField(20261231u, 6000);
    Offscreen scene;
    scene.init();
    VulkanStars stars(scene.vk);
    stars.init(data, format, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    scene.target.init(scene.vk.device, stars.pass, scene.image, format, {w,h});
    auto first = scene.render(stars, 0);
    auto second = scene.render(stars, 0.7f);
    if (first == second || first != scene.render(stars, 0)) return 1;
    int bright = 0;
    for (size_t i = 0; i < first.size(); i += 4) bright += first[i] > 64;
    std::printf("Vulkan bright pixels: %d\n", bright);
    if (bright < 100 || bright > int(w*h/2)) return 1;
    GlesBackend gl;
    for (int i = 0; i < 3; ++i) {
        gl.attachOffscreen(w, h, data);
        if (!i) std::printf("GLES: %s\n", glGetString(GL_VERSION));
        gl.draw(i == 1 ? 0.7f : 0, 0.2f);
        Pixels pixels(w*h*4);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        if (glGetError() != GL_NO_ERROR) return 1;
        const auto& expected = i == 1 ? second : first;
        int differences = 0;
        for (uint32_t y = 0; y < h; ++y) {
            for (uint32_t x = 0; x < w; ++x) {
                const auto a = 4 * (w*y + x), b = 4 * (w*(h-1-y) + x);
                for (int c = 0; c < 3; ++c)
                    differences += std::abs(int(expected[a+c]) - pixels[b+c]) > 8;
            }
        }
        std::printf("Frame %d: %d of %u channel samples differ by >8\n", i, differences, w*h*3);
        if (differences > int(w*h*3 / 100)) return 1;
        gl.detach();
    }
    return windowTest() ? 0 : 1;
} catch (const GraphicsError&) {
    std::fprintf(stderr, "GPU operation failed, see LSGSpace logs\n");
    return 1;
}
