# Phase 5 · Planetary engine

![Orbit view of Pelagos, rendered offscreen on Mali-G57 MC2](images/phase5.webp)

Pelagos is a fictional world. Tap the planet to select it without moving the view. The crosshair follows it and approaches to 3.6 radii if farther away. Drag to orbit, pinch to change the field of view, or push the stick to approach. After focus settles, hold the crosshair for 0.55 seconds and release to enter surface mode. Drag down to see the ground. Reset returns to the wide view.

## Geometry and streaming

- `Engine/Planet/Mesh.h` projects integer grids on six cube faces onto a unit sphere. Each tile has 12 × 12 cells, 169 surface vertices and 52 skirt vertices. One shared 16-bit index buffer draws up to 144 tiles in one call. Radial skirts reach 0.984 radii, below the sea-level chord of a root cell. They cover gaps at mixed resolutions; they do not morph between levels.
- `Terrain.h` evaluates seven octaves of seeded 3D value noise, warping and ridges in the same direction space for every face and level. Signed elevations are limited to ±0.022 radii. Submerged vertices sit at sea level and retain bed elevation as a material input. The surface camera stays at 1.08 radii, above the maximum peak; free flight retains its existing lack of collision protection.
- `Stream.cpp` bounds patches for frustum and horizon tests, allowing peaks beyond the sea-level tangent. A priority queue refines the largest estimated error first, up to level eight. The estimate projects sphere curvature and an empirical terrain slope into pixels with a 0.9-pixel target. This is a heuristic; the mobile budget can stop subdivision sooner.
- The render thread can construct up to six coarse roots. One job worker builds descendants with at most 24 jobs outstanding. Visible children replace a parent together. Snapshots remain immutable until the visible set changes. The 448-entry LRU stores up to 1,584,128 bytes of vertex payload, excluding bookkeeping, jobs and snapshots. Low-memory handling cancels pending work and drops the CPU caches.
- Vulkan reuses a coherent vertex range after its single frame fence. GLES streams changed snapshots to a separate VAO. Depth testing uses D16 for the mesh, with near and far planes relative to the planet. The star and planet still draw in distance order. Both APIs use the existing HDR and display paths. Vulkan and the GLES HDR path add two depth bytes per pixel before driver overhead; the direct ES path requests a depth-capable EGL surface.

## Light and materials

`StarView.h` supplies the direction to the amber star. `Planet.glsl` shades the indexed mesh in planet coordinates. Terrain slope, height, latitude and procedural detail control rock, vegetation, dry soil, snow and polar ice. The underlying surface has a fixed tilt. The orbit is still the short scripted demonstration from Phase 3.

- **Air:** a Rayleigh phase term, forward aerosol lobe, grazing-angle haze, twilight colors and an exponential limb outside sea level. These approximate single scattering; no density integration or multiple scattering is performed.
- **Clouds:** view rays sample two moving procedural layers at 1.025 and 1.036 radii. A separate ray toward the star estimates a shadow from the lower layer. These layers are composited over terrain and stop at its silhouette. There is no weather simulation or volumetric flight through clouds.
- **Water:** signed bed elevation controls shelf color and the shoreline. The shader adds animated ripples, angle-dependent reflection, sun glint and polar ice. The ocean uses the sea-level surface of the mesh. Waves change the shading only.

`Frame` exposes independent atmosphere, cloud and water switches for rendering tests. There are no user-facing graphics settings yet. The demo contains one planet. Other planet types, physical orbital motion, ring systems and advanced atmospheric rendering belong to later phases.

## Verification

Local code revision `7cffcfe`: 12 host suites and the Android GPU suite passed. Clang undefined-behavior sanitizer checks passed for the planet, LOD and navigation executables. To reproduce the local GPU run on a compatible Android Termux setup:

```sh
cmake -S . -B build-phase5 -G Ninja -DLSG_HOST_TESTS=ON -DLSG_GPU_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-phase5 -j4
ctest --test-dir build-phase5 --output-on-failure
export LD_PRELOAD=/system/lib64/libvulkan.so:/system/lib64/libandroid.so:/system/lib64/libmediandk.so:/system/lib64/libEGL.so:/system/lib64/libGLESv3.so
build-phase5/test_gpu build-phase5/ocean.rgba landscape
build-phase5/test_gpu build-phase5/tall.rgba portrait
```

- Geometry tests check winding, cube boundaries, skirt depth, deterministic elevation and parent/child agreement. The LOD test turns the camera away, approaches the surface, moves around the planet, saturates the cache and trims with work pending. The navigation test checks automatic approach as well as the earlier tap-without-following behavior.
- On Mali-G57 MC2, 12 frames per size were compared between Vulkan and ES 3.2. The largest per-frame counts of RGB channel differences exceeding 8/255 were 3 of 172,800 at 320 × 180, 21 of 3,456,000 at 1600 × 720 and 78 of 2,764,800 at 720 × 1280. The test also exercised direct ES tone mapping, six presentations per API at each of three ImageReader window sizes, resize and memory trimming.
- With the sky off, the inner disk had no black pixels in the tested coarse and refined views. In landscape the feature comparisons detected 21,151 atmospheric pixels outside terrain, 167,442 pixels brightened by clouds and 237,575 blue water pixels changed from the dry world. The checks use thresholds in `Tests/Graphics/test_gpu.cpp`; they measure visible differences, not physical accuracy.
- The raw files contain four Vulkan RGBA8 frames: wide view, pan/zoom, focused planet and surface. The image above is the third landscape frame encoded as WebP. The test zooms before focusing; a fresh launch uses a wider field of view.

The GPU suite runs outside the installed NativeActivity. Still to confirm on the APK: orbit and surface controls, LOD changes during travel, rotation and Home/resume. Sustained frame rate, thermal load, other GPUs and actual low-memory notifications were not measured.

### Off-axis clipping reported on the first APK

Three landscape screenshots of `68c9f56` showed the background through the planet with the star selected and tracking off. The terrain shader used radial distance to place the near plane. Away from the optical axis that distance exceeds camera-space depth, clipping the front of the mesh. Back faces could cover the hole at coarse LOD. The near plane now uses the center's forward depth `-sphere.z`, keeping the existing 1.05-radius margin for peaks. No change to orbital motion, lighting, selection or LOD was required.

With the preload above, `build-phase5/test_gpu build-phase5/after.rgba phone transit` saves three 2000 × 900 Vulkan frames approximating the report. The test also renders the planet alone on black at coarse and refined LOD in both APIs. It checks independent ray intersections with a sphere of 97% of sea-level radius to allow for the faceted silhouette. The small CTest run requests phone-level subdivision to exercise the same failure.

Before the fix, the two nearer refined views had 40,924 of 65,996 and 48,851 of 74,210 uncovered pixels respectively on both APIs. The new default GPU test also failed on the old shader. After the fix all 13 local suites passed. The three poses at both LODs had zero uncovered samples on Vulkan and GLES at 2000 × 900, 1600 × 720 and 720 × 1280. The full scene comparison now includes 15 frames per size. The first pose illustrates why a coverage test alone cannot detect every incorrectly visible back face.

The user confirmed that the phone retest of the moving planet passed on the [99ceaa5 debug APK](https://github.com/saifsiddiqui77776-arch/LSG-SPACE/actions/runs/52894746010). This confirmation covers the reported clipping issue. The active backend, surface controls, rotation and Home/resume were not separately confirmed.
