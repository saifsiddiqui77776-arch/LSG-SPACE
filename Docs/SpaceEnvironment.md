# Phase 4 · Space environment

![Vulkan view of the warm star and blue navigation target in front of a tilted dust lane](images/phase4.webp)

The picture is an offscreen Vulkan capture at 1600 × 720 on Mali-G57 MC2. The sky and both nearby targets are fictional. Tap the amber star to select it, press the crosshair to track it, push the stick forward to approach, then drag to orbit. The blue sphere retains its grid for movement checks. See [controls](CameraScene.md#try-the-controls).

## What the renderer draws

1. **Sky.** `StarView.h` reconstructs a direction from the pixel location, focal length and camera rotation. The sky ignores translation. `Sky.h` defines the tilted coordinate frame shared by the star generator and sky shader. Normalized directions avoid a texture seam at the meridian.
2. **Star field.** Up to 6,000 instanced quads sample a uniform sphere with an extra concentration around the galactic plane. The fixed seed and shorter prefixes keep the 3,000 and 1,500 star memory tiers consistent. The full instance payload uses 168,000 bytes. The sphere radius is a projection convention; these stars have no simulated distances or individual orbits.
3. **Deep space.** The background uses direction-dependent value noise at several scales for diffuse light, knots of emission and a dark dust lane. The disk and core are analytic. These are distant sky features; flying toward them will not enter a volume.
4. **Stellar appearance.** Synthetic magnitudes set relative peak flux via `10^(-0.4 × (m − 4))`. A five-magnitude difference gives a 100:1 ratio. Temperature swatches approximate warm through blue-white stars. Point size, halos and the amber target's spotted surface, limb darkening and corona are artistic choices. Surface detail is fixed to the target. The blue reference still follows the camera demo's scripted motion. No catalog, stellar evolution, surface physics or planetary terrain is implied.
5. **HDR and tone mapping.** Scene light accumulates in a linear RGBA16F target with additive stars and opaque target surfaces. `Frame::exposure` scales it before per-channel Reinhard compression, `x/(1+x)`, and approximate gamma-2 encoding. The default exposure is 1; finite settings are limited to 1/16–16. The output is 8-bit SDR. The controls draw after tone mapping. Exposure is an engine setting with no user-facing slider yet.

## GPU lifetime and compatibility

- Vulkan uses two subpasses with a pixel-local input attachment dependency. One transient HDR image is shared by all swapchain framebuffers because only one submission is in flight. Resizing or detaching releases framebuffers before the shared image. Devices without RGBA16F blending follow the renderer's existing GLES recovery path.
- OpenGL ES renders to an RGBA16F texture, checks framebuffer completeness and fetches the corresponding texel in the display pass. It releases the target on detach and recreates it after size changes. When the float target is unavailable, each layer is tone mapped before standard blending. Overlapping highlights can clip in this compatibility mode.
- The additional target costs approximately `width × height × 8` bytes before driver overhead or tile optimizations (about 8.8 MiB at 1600 × 720). This GPU allocation is separate from the CPU star cache. No texture downloads or additional libraries are required.

## Verification

Run the [host tests](../README.md#build-and-test) and [Android GPU tests](Graphics.md#verification). The GPU executable accepts an optional raw RGBA8 output file followed by `landscape` or `portrait`. With the same library preload as CTest:

```sh
export LD_PRELOAD=/system/lib64/libvulkan.so:/system/lib64/libandroid.so:/system/lib64/libmediandk.so:/system/lib64/libEGL.so:/system/lib64/libGLESv3.so
build-graphics/test_gpu landscape.rgba landscape
build-graphics/test_gpu portrait.rgba portrait
```

Each file contains four consecutive Vulkan images: starting view, pan/zoom, tracking the blue target and surface mode. The default test size is 320 × 180.

Local results for `fa1b02c`:

- All ten host suites and the Android GPU suite passed. The space suite also passed with Clang undefined-behavior sanitization. It checks the sky basis, translation independence, zoom, star distribution, magnitude scaling, temperature colors, draw order and exposure limits.
- Mali-G57 MC2, Vulkan and ES 3.2: ten poses/settings per resolution, including a close-up, background alone and exposures 0.25, 1 and 4. At 320 × 180, at most 3 of 172,800 RGB samples per frame differed by more than 8/255. At 1600 × 720 and 720 × 1280, zero samples exceeded that threshold. The tests also checked repeatability, above-unit highlights, unchanged controls under exposure changes and a forced direct GLES draw.
- Each backend presented six frames at each of 320 × 240, 480 × 240 and 320 × 240 through Android ImageReader. This exercises resize and reattachment; the Vulkan run also drops the CPU cache.
- Still to verify on the installed APK: smooth swipe and zoom, approach, rotation, and Home/resume. The offscreen comparisons do not measure sustained FPS, battery use or thermal performance. Other GPUs and actual unsupported-float hardware remain untested.

### Selection regression after phone feedback

On `14184b9` a tap started camera tracking. Following the blue sphere put it at the center of the screen, making the star appear to orbit it. A tap now selects without following. The crosshair explicitly enables that moving view. The scripted motion is unchanged.

The navigation test reproduced the automatic lock before the fix. It now compares 1,800 frames with and without selection at both 2000 × 900 and 1080 × 1920. The projected star stays fixed as the selected sphere completes a revolution. The GPU test compares the star's central pixels immediately after selection and 14 simulated seconds later. To save those two Vulkan frames use `build-graphics/test_gpu selected.rgba landscape selection` with the preload above.

The user confirmed the selection retest passed on the [78f74d2 APK](https://github.com/saifsiddiqui77776-arch/LSG-SPACE/actions/runs/52877826592). Both landscape screenshots show the same star and sky positions with the crosshair inactive. The selection ring stays on the blue sphere, visible to the left of the star in one image and to its right in the other.
