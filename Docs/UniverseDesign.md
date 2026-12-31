# Phase 7 · Procedural universe

![Amber in front of a spiral galaxy and an emission cloud](images/phase7.webp)

The app opens at Amber. The spiral at the upper left of the **sky** is a distant galaxy. The small circular **button** at the upper left of the screen advances through six generated systems. These are fictional objects. The two pictures here are offscreen Vulkan captures from Mali-G57 MC2, at 1600 × 720 and 2000 × 900.

## Try the tour

1. Pause the clock if you want the bodies to stay still. Hold the time readout for 0.55 seconds and release to return to the initial epoch.
2. Tap the spiral button. The first stop shows a white star, a banded giant and a moon. Use the crosshair to approach the planet. Drag to orbit. The [existing camera and time controls](PhysicsDesign.md#controls) still work.
3. Tap the upper-right planet button to cycle through the current system's worlds. Each change clears selection and resets the camera. The clock keeps its time, rate and pause state. The dot around each button advances with the index.
4. Tap the spiral again to change systems. Hold it for 0.55 seconds and release to return to Amber. Both buttons move below the clock on narrow screens. Amber has no planet cycle button.

![First generated planet in focus with star and moon](images/phase7-giant.webp)

| Stop | Host galaxy | System index | Starting planet (zero-based) | Type | Planets |
| --- | --- | ---: | ---: | --- | ---: |
| 1 | Spiral | 95 | 2 | Gas giant | 4 |
| 2 | Barred spiral | 364 | 0 | Volcanic | 4 |
| 3 | Elliptical | 274 | 2 | Ocean | 6 |
| 4 | Lenticular | 1406 | 6 | Ice giant | 7 |
| 5 | Irregular | 529 | 0 | Desert | 8 |
| 6 | Dwarf | 22 | 5 | Ice | 7 |

These six addresses were chosen for variety and visibility at the epoch. All 36 planets and their moons use the generator. Only one star, planet and moon are active at once. Sky points are visual samples. The buttons provide a fixed tour; arbitrary destination search, bookmarks, continuous interstellar navigation and data panels are outside Phase 7.

## Generator and constraints

- **7.1 Galaxies.** `Engine/Universe/Galaxy.h` assigns one jittered position per two-megaparsec cell. Morphology cycles by galaxy index. Radius, population, arm pitch, phase, and dust vary by seed. `site(i)` samples in local parsecs: a core, halo, clusters and, where appropriate, a disk, logarithmic arms and a central bar. Irregular and dwarf samples emphasize loose groups. Populations count representative systems. The engine does not allocate a table the size of a galaxy.
- **7.2 Stars.** `Stellar.h` draws nine illustrative populations with bounded masses, radii, effective temperatures and ages. Luminosity in solar units is `R²(T/5772 K)⁴`; spectral letters use approximate temperature thresholds with separate remnant labels. These are static samples, without evolutionary tracks. `StarField.h` mixes local sky samples and galactic sites. Temperature controls tint; distance, luminosity and a visibility distribution set compressed brightness. A lower-quality buffer preserves the full field's prefix. On a location change, the render thread regenerates up to 6,000 points once into the existing mapped GPU buffer. There is no per-frame regeneration or extra CPU copy. Switch latency has not been benchmarked.
- **7.3 Worlds.** `World.h` generates four to eight planets per star with bounded eccentricities and geometric spacing. Temperature uses a scaled blackbody estimate with seeded variation. Density and radius determine mass. Composition, atmosphere class, nominal water fraction, tilt and rotation are per world. Each has one rocky satellite; the orbital axis is capped at 31% of the planet's pericentre Hill radius. The [Phase 6 solver](PhysicsDesign.md#model) computes poses, periods and gravity. Non-crossing apsides do not prove long-term stability. Companions, asteroids, rings and comets are absent from the tour.
- **Surfaces.** `Frame::setWorld` selects material, water, air, clouds and terrain parameters. Terrain changes cancel queued work and discard old tiles. Jobs capture the new terrain by value. `Planet.glsl` shades terrestrial, ocean, desert, ice, volcanic, barren and two giant materials. Giant surfaces are cloud decks. Water fraction biases sea level; it is not a measured area. River channels and lava are shader patterns. The moon uses the existing crater shader. There is no erosion, fluid flow or climate simulation.
- **7.4 Nebulae.** `Nebula.h` samples emission, reflection, dark, planetary and remnant clouds in local parsecs. For visibility, the sky places a representative cloud near the viewing direction and projects a separate distant galaxy at an illustrative angular size. `Star.frag` uses layered noise, dust attenuation, shell profiles and the galaxy's arm parameters. These are sky features at infinity. Their placement is illustrative and does not follow the catalogue's intergalactic distances. The underlying diffuse band is shared across the tour.
- **7.5 Seeds.** Generator version 1 uses the fixed offline root `20261231` and independently mixed 64-bit streams. Zero is valid. Changes to traversal order and memory tier do not reseed siblings. Integer mixing has fixed test vectors. Floating-point functions can vary slightly between toolchains. The root is compiled into this build; the app does not save the last stop or offer seed editing.
- **7.6 Hierarchy.** `Address.h` and `Catalog.h` separate procedural addresses from temporary scene handles. Stable identity includes root, kind and parent indices: universe → galaxy → system → star → planet → moon, or galaxy → nebula. `resolve` rejects absent or out-of-range system and planet indices and materializes just the requested chain. `Navigation` switches that chain into a local scene in compressed units. Physical calculations never add a megaparsec offset to a planetary orbit. Amber is the original hand-authored reference.

## Validation

Local code `3eacb4f`: 15/15 suites passed. The universe suite checks 36,000 sites across all six shapes, all nine stellar populations, all eight planet types plus moons, 1,500 system families, address ancestry, bad indices, seed changes and repeatability. Navigation replays every stop and planet, focus and return in portrait and landscape. The LOD test switches terrain while jobs are outstanding. Clang UBSan passed on universe, navigation and LOD.

The GPU suite compared 32 frames per resolution on Vulkan and OpenGL ES 3.2, including all six systems, two close-ups, changed star buffers and a return to the original sky. The maximum RGB channel counts differing by more than 8/255 in a frame were 344 at 2000 × 900, 190 at 1600 × 720 and 470 at 720 × 1280. The test also exercised the direct GLES path and Android ImageReader resize and reattach. An initial phone-size test found two black river pixels inside the shaded disk. Adding ambient river light restored zero uncovered inner-disk pixels across all three off-axis views on both APIs and both detail levels.

```sh
cmake -S . -B build-phase7 -G Ninja -DLSG_HOST_TESTS=ON -DLSG_GPU_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-phase7 -j4
ctest --test-dir build-phase7 --output-on-failure
export LD_PRELOAD=/system/lib64/libvulkan.so:/system/lib64/libandroid.so:/system/lib64/libmediandk.so:/system/lib64/libEGL.so:/system/lib64/libGLESv3.so
build-phase7/test_gpu build-phase7/phone.rgba phone tour
build-phase7/test_gpu build-phase7/land.rgba landscape
build-phase7/test_gpu build-phase7/tall.rgba portrait tour
```

`tour` writes six wide and two focused Vulkan frames in RGBA8 order. Installed activity checks, sustained FPS, battery, thermals and other devices require separate evidence. See [project status](../PROJECT_STATE.md).
