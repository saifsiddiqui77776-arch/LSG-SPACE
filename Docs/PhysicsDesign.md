# Phase 6 · Astronomical systems

Amber and its satellites are fictional. The simulation uses kilograms, kilometres, seconds and radians, with +Y north. Draw sizes and orbital distances are scaled separately so the bodies remain visible on a phone. Camera speed is in scene units. Never use a rendered distance or radius as a physics input.

## Design and acceptance checks

1. Store physical parameters in a parent-first table. Reject invalid masses, radii, names and parents.
2. Evaluate bound two-body orbits at an absolute time. Check apsides, period closure, inclination, binary centre of mass and conserved quantities.
3. Rotate terrain about a tilted axis. A stationary surface camera should retain its local coordinates.
4. Compose satellite orbits with the planet's translation, independent of daily spin. Verify picking, focus, illumination and occlusion in both graphics APIs.
5. Check gravitational acceleration, escape speed and surface gravity against known reference values.
6. Separate navigation time from simulation time. Exercise pause, resume, slow, normal, fast and custom time through touch input. Check both aspect ratios and the packaged app.

![Silex selected, with Pelagos behind it during a time preview](images/phase6.webp)

This 2000 × 900 Vulkan capture shows the selected moon while previewing a shift of −1.25 days. It comes from the offscreen Android GPU test.

## Controls

The top bar shows the simulation rate. At the default 14,400×, one second advances the system by four hours. A Pelagos year takes about 123 seconds of foreground time. At 64,000× it takes about 28 seconds.

| Gesture | Effect |
| --- | --- |
| Tap pause or play | Freeze or resume orbits, spin and wind. Navigation remains live. |
| Tap − or + | Step between 0.25×, 1×, 60×, 3,600×, 14,400× and 64,000×. The lower chevrons still affect camera speed only. |
| Tap the number | Set real-time speed (1×), retaining pause state. |
| Drag the number horizontally | Preview an offset in days; release to apply. Right advances and left rewinds. Drag back to the starting point to clear the offset. One sixteenth of the shorter screen dimension equals a day. |
| Hold the number for 0.55 s and release without dragging | Return to the initial epoch. The circular reset button resets the camera only. |
| Tap a body and then the crosshair | Follow it. The moon is the small grey disk near Pelagos. Pause first to make selection easier. Hold the crosshair after focus settles to enter surface mode. |

## Model

`Engine/Astronomy/System.h` holds one fixed example. The primary defines the inertial origin. These are rounded values for spherical bodies:

| Body | Mass (kg) | Radius (km) | Semi-major axis (km) | Period (days) | Surface gravity (m/s²) | Escape speed (km/s) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Amber | 6.3631e29 | 250,452 | — | — | 677.06 | 582.36 |
| Pelagos | 3.6e25 | 12,500 | 15,000,000 | 20.500 | 15.38 | 19.61 |
| Silex | 4.2e23 | 3,150 | 165,000 | 3.126 | 2.83 | 4.22 |

`Orbit.h` uses `T = 2π √(a³ / G(M+m))`. Each orbit is evaluated from its own epoch anomaly, reducing elapsed time modulo the period before solving `E − e sin(E) = M_anomaly`. Newton steps are bracketed on [−π, π]. The orbital plane starts in XZ, with motion from +X toward −Z. Rotations apply periapsis, inclination and ascending node in that order. The solver supplies relative position and velocity, and can split a two-body state about the barycentre for a binary. Binary motion is tested in the engine; the installed scene has one star.

The planet's eccentricity is 0.08 and its spin axis tilts 0.32 radians from the orbit normal. A rotation takes four days. Its terrain, lighting and surface camera share a body orientation. The moon's eccentricity is 0.035 and its spin period approximates its orbital period. Its parent contributes translation and velocity only. Gravity uses `G = 6.67430 × 10⁻²⁰ km³ kg⁻¹ s⁻²`, acceleration `−GM r/|r|³` and escape speed `√(2GM/R)`. Surface values are engine data; no information panel is included.

The planet and moon follow independent two-body solutions. This omits multi-body perturbations, tides, general relativity, long-term stability analysis and gravitational effects on the free camera. The moon's craters are shading on a sphere. Illumination uses physical star directions. Radii (0.52, 0.38, 0.12) and orbital axes (2.57, 0.92) in the view are illustrative, so visual alignments cannot predict eclipses. There are no cast eclipse shadows. Only Pelagos uses terrain streaming.

`Clock.h` accepts signed seconds within ±10¹² of a fictional epoch and uses compensated addition. `main.cpp` resets frame timing on resume and window initialization. Foreground intervals count up to one second per frame; camera motion keeps its 0.1 s limit. Time settings are in memory only. Simulation time can diverge from wall time during stalls or suspension.

## Local validation

Code `b849d19`: 14/14 suites passed including Mali-G57 MC2 Vulkan and OpenGL ES 3.2. Clang UBSan passed for astronomy, camera and navigation. Tests cover a one-AU reference year, eccentricities through 0.9999, conservation of energy and angular momentum, binary mass balance, spin and surface drift, parent-relative moon closure, Earth gravity and escape speed, finite differences of orbital velocity, invalid input, timing and gesture replay in both orientations.

The GPU suite compared 21 frames per size, including foreground and hidden moons, selection, a negative time preview, paused and slow rates. At 2000 × 900, 1600 × 720 and 720 × 1280, the largest counts per frame of RGB channel differences above 8/255 were respectively 345, 190 and 470. The three Phase 5 off-axis poses had zero uncovered inner-disk samples at both terrain detail levels on both APIs. Direct GLES and native window changes were also exercised. This does not establish sustained FPS, battery impact or installed activity behaviour.

```sh
cmake -S . -B build-phase6 -G Ninja -DLSG_HOST_TESTS=ON -DLSG_GPU_TESTS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-phase6 -j4
ctest --test-dir build-phase6 --output-on-failure
export LD_PRELOAD=/system/lib64/libvulkan.so:/system/lib64/libandroid.so:/system/lib64/libmediandk.so:/system/lib64/libEGL.so:/system/lib64/libGLESv3.so
build-phase6/test_gpu build-phase6/moon.rgba phone moon
build-phase6/test_gpu build-phase6/land.rgba landscape
build-phase6/test_gpu build-phase6/tall.rgba portrait
```

## Installed APK

The user confirmed the [38af7f1 debug build](https://github.com/saifsiddiqui77776-arch/LSG-SPACE/actions/runs/52899441941) passed the phone test. Their 2000 × 900 landscape screenshot shows Amber, Silex and Pelagos together, the camera controls and a rate of 3,600×. The active graphics API, tracking motion, orientation changes and Home/resume were not separately verified.
