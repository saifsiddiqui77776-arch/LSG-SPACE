# Phase 2 graphics

For the current HDR passes, sky shading and additional GPU checks see [Phase 4](SpaceEnvironment.md).

`Engine/Renderer/Renderer.cpp` owns the active backend and the CPU star cache. A native window starts on Vulkan unless a previous error switched this renderer to OpenGL ES. The renderer releases the old producer before attaching EGL, retries one failed GLES context and then waits for a new window if recovery fails.

## Frame and window lifetime

- Vulkan uses one graphics/present queue, FIFO presentation, one submission in flight and a render-complete semaphore per swapchain image. Resize invalidates the swapchain. Detaching releases the surface and its images. The device and compatible star pipeline can be reused.
- GLES requests ES 3.2 and accepts ES 3.0 or later. It keeps the context, program and vertex buffer when the EGL surface changes.
- Both backends use the same 3D positions, projection and camera pose. `StarView.h` adjusts the Vulkan Y axis and depth range. Each star is a four-vertex instanced quad with additive blending. [Phase 3](CameraScene.md) adds the nearby references and controls.
- `Engine/Shaders/Compile.cmake` embeds the shared GLSL sources for GLES and compiles Vulkan SPIR-V with the NDK host tool `glslc`. The local GPU suite uses `glslangValidator` instead.

## Verification

The Phase 2 host build ran six unit suites. The graphics suite checks recovery, image count, surface size and projection conventions. The Android CI build also compiles the app and shaders for arm64-v8a and armeabi-v7a.

On a 64-bit Android Termux environment with the Android headers, CMake, Ninja and `glslangValidator`, run:

```sh
cmake -S . -B build-graphics -G Ninja -DLSG_HOST_TESTS=ON -DLSG_GPU_TESTS=ON
cmake --build build-graphics
ctest --test-dir build-graphics -V
```

On Mali-G57 MC2, all seven suites passed. Three 320×180 offscreen frames had zero RGB samples differing by more than 8/255 between Vulkan and ES 3.2. Both backends presented six frames per Android ImageReader window at 320×240, 480×240 and 320×240. The test also requests resize and clears the CPU cache on the Vulkan path.

ImageReader does not exercise the full NativeActivity lifecycle. For the installed APK, verify visible stars, smooth swipe and glide, rotation without stretching, and a working view after Home and resume. A screenshot shows the scene; only the `LSGSpace` log identifies the active backend. Forced driver loss and device-wide low-memory events remain untested.
