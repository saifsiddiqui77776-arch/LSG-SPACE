<h1 align="center">
  <img src="Docs/images/lsg-space.webp" width="100%" alt="LSG SPACE — 3D Universe Explorer. Concept art of sunrise over a planet.">
</h1>

<p align="center">
  <a href="https://github.com/saifsiddiqui77776-arch/LSG-SPACE/actions/workflows/android-build.yml"><img alt="Android build status" src="https://github.com/saifsiddiqui77776-arch/LSG-SPACE/actions/workflows/android-build.yml/badge.svg?branch=main"></a>
  &nbsp; <strong>Android 7.0+</strong> &nbsp;·&nbsp; C++20 &nbsp;·&nbsp; Vulkan &nbsp;·&nbsp; OpenGL ES 3
</p>

<p align="center">
  <a href="https://github.com/saifsiddiqui77776-arch/LSG-SPACE/actions/workflows/android-build.yml?query=branch%3Amain">Debug builds</a> &nbsp;·&nbsp;
  <a href="Docs/Graphics.md">Graphics notes</a> &nbsp;·&nbsp;
  <a href="ROADMAP.md">Roadmap</a>
</p>

**LSG SPACE** is a 3D universe explorer for Android built with a custom C++ engine. Drag to look around a sky of up to 6,000 stars, pinch to zoom and use the joystick to fly. Tap the amber star or the planet to select it. Press the crosshair to follow it, then drag to orbit. See the [camera controls](Docs/CameraScene.md#try-the-controls) for tracking, surface movement and reset.

![Amber and Pelagos with a spiral galaxy and emission cloud](Docs/images/phase7.webp)

*Phase 7 · A 1600 × 720 offscreen Vulkan frame on a Mali-G57 MC2. The top banner is concept art.*

## Try it on Android

You'll need an ARM device running Android 7.0 (API 24) or newer with OpenGL ES 3.0 support. The app tries Vulkan first and falls back to OpenGL ES if needed.

1. Sign in to GitHub and open [Android builds on `main`](https://github.com/saifsiddiqui77776-arch/LSG-SPACE/actions/workflows/android-build.yml?query=branch%3Amain).
2. Open the latest successful run. Under **Artifacts**, download **`lsg-space-debug`**.
3. Extract the ZIP and install `app-debug.apk`. Open **LSG SPACE** and swipe in any direction.

These are development builds. If Android reports a signing conflict, uninstalling the previous debug build lets you install the new one. This clears the old app's local data.

## How the sky works

- **A repeatable sky per system.** A [seeded generator](Engine/Universe/StarField.h) projects local and galactic samples onto the sky. Stellar temperature, luminosity and distance influence their appearance.
- **Two rendering paths.** [Vulkan and OpenGL ES](Engine/Graphics/) draw each star as a small camera-facing quad. Both use the same [shader sources](Engine/Shaders/) and the same touch input.
- **A bounded cache.** The [renderer](Engine/Renderer/Renderer.cpp) keeps up to 256 KiB of star data on the CPU. Android can reclaim that memory while the active GPU buffer keeps the sky visible.

**[Phase 7 tour](Docs/UniverseDesign.md):** Tap the spiral to cycle through six fictional systems. Tap the planet icon to switch worlds within a system. Hold the spiral and release to return to Amber. One star, planet and moon appear together at compressed distances. Pause with the top bar, tap −/+ for speed, or drag the multiplier to shift time. See [orbital physics](Docs/PhysicsDesign.md), [validation status](PROJECT_STATE.md) and [roadmap](ROADMAP.md).

## Build and test

<details>
<summary><strong>Build the Android APK</strong></summary>

Use JDK 17, Gradle 8.9, Android SDK 35, NDK 27.2.12479018 and CMake 3.22.1. From the repository root:

```sh
gradle -p Android assembleDebug
```

Output: `Android/app/build/outputs/apk/debug/app-debug.apk` for `arm64-v8a` and `armeabi-v7a`. The [CI workflow](.github/workflows/android-build.yml) lists the SDK setup steps.

</details>

<details>
<summary><strong>Run the C++ tests</strong></summary>

With CMake 3.22+ and a C++20 compiler, run these commands from the repository root:

```sh
cmake -S . -B build-host -DLSG_HOST_TESTS=ON
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

The fourteen host suites cover math, vectors, core utilities, jobs, memory, graphics, the scene graph, camera, space environment, touch navigation, planetary geometry, terrain streaming, astronomy and procedural generation. The optional [Android GPU suite](Docs/Graphics.md#verification) compares pixels from both renderers and checks presentation across window changes.

</details>
