#include <cstdio>
#include <string_view>
#include <vector>
#include "Graphics/VulkanStars.h"
#include "Graphics/GlesBackend.h"
#include "WindowTest.h"
#include "Planet/Prepare.h"

using namespace lsg;
namespace {
uint32_t w = 320, h = 180;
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

    Pixels render(VulkanStars& stars, const Frame& frame) {
        vkCheck(vkResetCommandBuffer(cmd, 0), "reset test commands");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        vkCheck(vkBeginCommandBuffer(cmd, &begin), "begin test commands");
        stars.record(cmd, target.framebuffer, {w,h}, frame);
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

// Recreate the phone report: a stationary camera zoomed in on the selected
// star, with the planet crossing both sides at different orbital depths.
Frame offAxis(double phase) {
    Navigation nav;
    auto frame=nav.frame();
    frame.beacons[2]={};
    // Retain the original failing positions independently of the ephemeris.
    frame.beacons[1].target.center=frame.beacons[0].target.center+
        Quat::fromAxisAngle({0,1,0},phase).rotate({2.35,-0.83,0});
    frame.beacons[1].toStar={};
    frame.camera.position={-1.2,-0.04,0};
    frame.camera.fov=2*std::atan(0.18);
    frame.beacons[0].selected=true;
    return frame;
}

// Test the projected disk independently of shader clip-space calculations.
// Even the inscribed sphere of the coarse mesh covers these rays. Leave a
// margin for the faceted limb. Disable sky, UI and star for the black clear.
bool solidDisk(const Frame& frame,const Pixels& pixels,bool flip,const char* api) {
    const auto& target=frame.beacons[1].target;
    const auto center=frame.camera.toView(target.center);
    const double focal=h/(2*std::tan(frame.camera.fov/2));
    const double inner=0.97*target.radius;
    int total=0,holes=0;
    for (uint32_t y=0; y<h; ++y) for (uint32_t x=0; x<w; ++x) {
        Vec3d ray{x+0.5-w*0.5,h*0.5-y-0.5,-focal};
        const auto cross=center.cross(ray);
        if (cross.dot(cross)>inner*inner*ray.dot(ray)) continue;
        ++total;
        const auto p=4*((flip ? h-1-y : y)*w+x);
        if (!(pixels[p] || pixels[p+1] || pixels[p+2])) ++holes;
    }
    std::printf("%s off-axis planet x=%.2f z=%.2f: %d/%d uncovered pixels\n",
                api,center.x,center.z,holes,total);
    return total>100 && holes==0;
}
}

int main(int argc, char** argv) try {
    if (argc >= 3) {
        if (std::string_view(argv[2]) == "portrait") { w = 720; h = 1280; }
        else if (std::string_view(argv[2]) == "landscape") { w = 1600; h = 720; }
        else if (std::string_view(argv[2]) == "phone") { w = 2000; h = 900; }
        else return 1;
    }
    auto data = makeStarField(20261231u, 6000);
    Offscreen scene;
    scene.init();
    VulkanStars stars(scene.vk);
    stars.init(data, format, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    stars.prepareTarget({w,h});
    scene.target.init(scene.vk.device, stars, scene.image, format, {w,h});
    Navigation nav;
    std::array<Frame,32> frames{};
    frames[21].location={0,2,35};
    frames[22].showStars=false;
    frames[22].showDeepSpace=false;
    frames[1].camera.orientation = Quat::fromAxisAngle({0,1,0}, -0.7);
    frames[2] = nav.frame();
    nav.camera.pan(0.1,0.02);
    nav.camera.zoom(1.7);
    for (int i = 0; i < 60; ++i) nav.update(1./60);
    frames[3] = nav.frame();
    const Layout layout{float(w),float(h)};
    Navigation tour;
    tour.clock.toggle();
    for (int i=24;i<30;++i) {
        tour.action(Controls::Action::NextSystem,layout);
        frames[i]=tour.frame();
        if (i==24 || i==25) {
            tour.action(Controls::Action::Focus,layout);
            for (int j=0;j<120;++j) tour.update(1./60);
            frames[i+6]=tour.frame();
        }
    }
    nav.action(Controls::Action::Focus, layout);
    for (int i = 0; i < 90; ++i) nav.update(1./60);
    frames[4] = nav.frame();
    nav.action(Controls::Action::Surface, layout);
    for (int i = 0; i < 120; ++i) nav.update(1./60);
    nav.camera.press();
    nav.camera.turn(0,0.42);
    nav.update(0.02);
    frames[5] = nav.frame();
    frames[6].showStars = false;
    frames[7].exposure = 0.25f;
    frames[8].exposure = 4.f;
    frames[9].beacons[0].target = {{0,0,-3},1};
    Navigation selection;
    const auto blue = selection.frame().beacons[1].target.center;
    const double focal = h/(2*std::tan(selection.frame().camera.fov/2));
    selection.controls.tap = {1,float(w*0.5-focal*blue.x/blue.z),float(h*0.5+focal*blue.y/blue.z)};
    selection.action(Controls::Action::Pick,layout);
    selection.update(0);
    frames[10] = selection.frame();
    for (int i=0; i<840; ++i) selection.update(1./60);
    frames[11] = selection.frame();
    frames[12]=offAxis(2.46);
    frames[13]=offAxis(3.86);
    frames[14]=offAxis(5.36);
    // Force exact alignments: the moon must cover a more distant star and
    // disappear behind the same star when their depths are reversed.
    for (int i : {15,16,17}) {
        frames[i].showSky=false;
        frames[i].beacons[0].target={{0,0,-6},1.7};
        if (i!=17) frames[i].beacons[2].target={{0,0,i==15 ? -3. : -10.},0.7};
    }
    Navigation lunar;
    lunar.clock.toggle();
    const auto rock=lunar.frame().beacons[2].target.center;
    lunar.controls.tap={3,float(w*0.5-focal*rock.x/rock.z),float(h*0.5+focal*rock.y/rock.z)};
    lunar.action(Controls::Action::Pick,layout);
    lunar.action(Controls::Action::Focus,layout);
    for (int i=0; i<150; ++i) lunar.update(1./60);
    frames[18]=lunar.frame();
    if (!frames[18].beacons[2].selected || !frames[18].hud.paused) return 1;
    lunar.controls.hud.shiftDays=-1.25f;
    lunar.update(0);
    frames[19]=lunar.frame();
    lunar.controls.hud.shiftDays=0;
    lunar.clock.normal();
    lunar.clock.slower();
    lunar.clock.toggle();
    lunar.update(0);
    frames[20]=lunar.frame();
    // Fit the same horizontal projections in portrait.
    if (w<h) for (int i=12; i<15; ++i) frames[i].camera.fov=2*std::atan(0.18*2.22*h/w);
    planet::Stream terrain;
    for (size_t i=0; i<frames.size(); ++i) {
        auto& frame=frames[i];
        if (!frame.beacons[1].target.radius) continue;
        // Keep phone-level subdivision even for CTest's small readback:
        // coarse back faces can mask the hole when the front is clipped.
        const double scale=i>=12 && i<15 ? std::max(1.0,2000.0/w) : 1.0;
        do {
            planet::prepare(terrain,frame,w*scale,h*scale);
            std::this_thread::yield();
        } while (terrain.pending());
    }
    if (!frames[4].terrain || frames[4].terrain->size()<=6 || frames[5].terrain->empty()) return 1;
    for (int i : {10,11}) {
        if (!frames[i].beacons[1].selected || frames[i].hud.mode != Camera::Mode::Free) return 1;
    }
    if (argc >= 2) {
        const bool selectionStrip = argc == 4 && std::string_view(argv[3]) == "selection";
        const bool transit = argc == 4 && std::string_view(argv[3]) == "transit";
        const bool lunarStrip = argc == 4 && std::string_view(argv[3]) == "moon";
        const bool galaxies = argc == 4 && std::string_view(argv[3]) == "tour";
        auto* file = std::fopen(argv[1], "wb");
        if (!file) return 1;
        const size_t start=galaxies ? 24 : lunarStrip ? 18 : transit ? 12 : selectionStrip ? 10 : 2;
        const size_t end=galaxies ? 32 : lunarStrip ? 21 : transit ? 15 : selectionStrip ? 12 : 6;
        for (size_t i=start; i<end; ++i) {
            auto image = scene.render(stars, frames[i]);
            if (std::fwrite(image.data(), 1, image.size(), file) != image.size()) return 1;
        }
        if (std::fclose(file)) return 1;
    }
    bool coveredDisks=true;
    {
        GlesBackend es;
        es.attachOffscreen(w,h,data);
        for (int i=12; i<15; ++i) {
            auto probe=frames[i];
            probe.showSky=probe.showControls=probe.atmosphere=false;
            probe.beacons[0].target.radius=0;
            terrain.trim();
            planet::prepare(terrain,probe,w,h);
            for (int pass=0; pass<2; ++pass) {
                if (pass) probe.terrain=frames[i].terrain;
                coveredDisks &= solidDisk(probe,scene.render(stars,probe),false,"Vulkan");
                es.draw(probe);
                Pixels pixels(w*h*4);
                glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
                if (glGetError()!=GL_NO_ERROR) return 1;
                coveredDisks &= solidDisk(probe,pixels,true,"GLES");
            }
        }
    }
    if (!coveredDisks) return 1;
    const auto foreground=scene.render(stars,frames[15]);
    const auto isolated=scene.render(stars,frames[17]);
    if (scene.render(stars,frames[16])!=isolated || foreground==isolated) return 1;
    const auto mid=4*(w*(h/2)+w/2);
    if (foreground[mid]<10 || foreground[mid]>75 || isolated[mid]<150) return 1;
    auto lunarPaused=scene.render(stars,frames[18]);
    const auto lunarSlow=scene.render(stars,frames[20]);
    int changed=0;
    for (size_t i=0; i<lunarPaused.size(); i+=4) {
        if (lunarPaused[i]==lunarSlow[i]) continue;
        if (i/(w*4)>layout.timeY+layout.unit) return 1;
        ++changed;
    }
    std::printf("Time bar changed %d pixels\n",changed);
    if (changed<20 || lunarPaused[mid]<10) return 1;
    auto first = scene.render(stars, frames[0]);
    if (scene.render(stars,frames[21])==first || scene.render(stars,frames[23])!=first) return 1;
    if (scene.render(stars,frames[22])==scene.render(stars,frames[6])) return 1;
    for (int i:{30,31}) {
        auto probe=frames[i];
        probe.beacons[0]=probe.beacons[2]={};
        probe.showSky=probe.showControls=false;
        probe.beacons[1].selected=false;
        const auto image=scene.render(stars,probe);
        int lit=0, warm=0;
        for (size_t p=0;p<image.size();p+=4) {
            lit+=image[p]>5;
            warm+=image[p]>image[p+2]+30;
        }
        std::printf("Tour %d: lit %d, warm %d\n",i,lit,warm);
        if (lit<int(h*h/12) || warm<20) return 1;
    }
    Frame bare=frames[4];
    bare.beacons[2]={};
    bare.showSky=bare.showControls=false;
    bare.beacons[1].selected=false;
    auto weather=scene.render(stars,bare);
    bare.wind+=0.32f;
    auto shifted=scene.render(stars,bare);
    bare.wind-=0.32f;
    bare.clouds=false;
    auto atmosphere=scene.render(stars,bare);
    bare.atmosphere=false;
    auto ground=scene.render(stars,bare);
    bare.oceans=false;
    auto dry=scene.render(stars,bare);
    int halo=0, covered=0, clouds=0, drifting=0, ocean=0, land=0;
    for (size_t i=0; i<ground.size(); i+=4) {
        ocean+=ground[i+2]>ground[i]+30 && std::abs(int(dry[i])-ground[i])>15;
        land+=ground[i]==dry[i] && ground[i]>70;
        clouds+=weather[i]>atmosphere[i]+15;
        drifting+=std::abs(int(weather[i])-shifted[i])>15;
        halo+=ground[i+2]==0 && atmosphere[i+2]>30;
        covered+=ground[i+2]>0;
    }
    std::printf("Terrain, halo, cloud, drift pixels: %d, %d, %d, %d\n",covered,halo,clouds,drifting);
    std::printf("Blue water and unchanged bright land: %d, %d\n",ocean,land);
    if (ocean<covered/12 || land<covered/20) return 1;
    if (clouds<covered/50 || drifting<covered/50) return 1;
    if (halo<50 || covered<int(w*h/10)) return 1;
    // With a black background a hole between patches would be exactly black.
    // Include an intermediate LOD and the fully refined view.
    bare.oceans=true;
    terrain.trim();
    planet::prepare(terrain,bare,w,h);
    auto coarse=scene.render(stars,bare);
    const float inner=h/(2*std::tan(bare.camera.fov/2))*0.276f;
    for (uint32_t y=0; y<h; ++y) for (uint32_t x=0; x<w; ++x) {
        if (std::hypot(x-w*0.5f,y-h*0.5f)>=inner) continue;
        const auto p=4*(w*y+x);
        if (!ground[p+2] || !coarse[p+2]) return 1;
    }
    // Compare the actual star disc, excluding the moving blue target and halo.
    const auto sun = frames[10].beacons[0].target.center;
    const int cx = int(w*0.5-focal*sun.x/sun.z), cy = int(h*0.5+focal*sun.y/sun.z);
    const int radius = int(0.03*focal);
    const auto selected = scene.render(stars,frames[10]);
    const auto later = scene.render(stars,frames[11]);
    if (selected == later || selected == scene.render(stars,frames[2])) return 1;
    for (int y=cy-radius; y<=cy+radius; ++y) {
        for (int x=cx-radius; x<=cx+radius; ++x) {
            const auto p = 4*(y*w+x);
            for (int c=0; c<3; ++c) if (selected[p+c] != later[p+c]) return 1;
        }
    }
    if (first == scene.render(stars, frames[1]) || first != scene.render(stars, frames[0])) return 1;
    Frame translated;
    translated.camera.position = {1e21,-1e21,500};
    if (first != scene.render(stars,translated)) return 1;
    Frame overlay;
    overlay.showSky = false;
    overlay.showControls = true;
    auto hud = scene.render(stars,overlay);
    overlay.exposure = 8;
    if (hud != scene.render(stars,overlay)) return 1;
    auto background = scene.render(stars,frames[6]);
    auto dim = scene.render(stars,frames[7]);
    auto high = scene.render(stars,frames[8]);
    int sources = 0, highlights = 0, dust = 0, shadows = 0;
    for (size_t i=0; i<first.size(); i+=4) {
        if (dim[i] > first[i] || first[i] > high[i]) return 1;
        // At exposure 1 Reinhard maps radiance 1 to 180/255. Values above
        // that must survive blending without clamping until the second pass.
        highlights += first[i] > 200 && high[i] > first[i];
        sources += first[i] > background[i]+20;
        dust += background[i+2] > 45;
        shadows += background[i+2] < 20;
    }
    std::printf("Star pixels %d, HDR highlights %d, bright/dark sky %d/%d\n",sources,highlights,dust,shadows);
    if (sources < 100 || highlights < 10 || dust < 100 || shadows < 100) return 1;
    int bright = 0;
    for (size_t i = 0; i < first.size(); i += 4) bright += first[i] > 64;
    std::printf("Vulkan bright pixels: %d\n", bright);
    if (bright < 100 || bright > int(w*h/2)) return 1;
    GlesBackend gl;
    for (int i = 0; i < int(frames.size()); ++i) {
        gl.attachOffscreen(w, h, data);
        if (!i) std::printf("GLES: %s, HDR: %d\n", glGetString(GL_VERSION),gl.hdrActive());
        if (!gl.hdrActive()) return 1;
        gl.draw(frames[i]);
        Pixels pixels(w*h*4);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        if (glGetError() != GL_NO_ERROR) return 1;
        const auto expected = scene.render(stars, frames[i]);
        if (i == 2 && expected == first) return 1;
        if (i == 4 && expected[4*(w*(h/2)+w/2)+2] < 65) return 1;
        if (i == 9) {
            const auto center = 4*(w*(h/2)+w/2);
            if (expected[center] < 150 || expected[center] < expected[center+2]+50) return 1;
        }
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
    GlesBackend direct(false);
    direct.attachOffscreen(w,h,data);
    if (direct.hdrActive()) return 1;
    direct.draw(frames[2]);
    Pixels fallback(w*h*4);
    glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,fallback.data());
    int visible = 0;
    for (size_t i=0; i<fallback.size(); i+=4) visible += fallback[i] > 100;
    if (glGetError()!=GL_NO_ERROR || visible < 100 || visible > int(w*h/2)) return 1;
    direct.detach();
    std::printf("GLES direct mapping: %d bright pixels\n",visible);
    scene.target.destroy(scene.vk.device);
    return windowTest() ? 0 : 1;
} catch (const GraphicsError&) {
    std::fprintf(stderr, "GPU operation failed, see LSGSpace logs\n");
    return 1;
}
