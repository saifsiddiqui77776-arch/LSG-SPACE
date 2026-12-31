# Phase 3 · Camera and scene

## Try the controls

The original blue navigation sphere is now [Pelagos](PlanetaryEngine.md), a fictional planet orbiting the amber star. The crosshair approaches the planet automatically from a distance. Their sizes and motion are illustrative. Background stars stay at infinity, so nearby objects show parallax when you move. The design and validation sections below describe the earlier Phase 3 implementation.

| Input | Result |
| --- | --- |
| Drag on the sky | Look around. Lift to glide, touch again to brake. |
| Pinch or spread | Change the vertical field of view smoothly (0.2–1.65 radians). |
| Slide two fingers together | Pan in the view plane. Panning releases an orbit lock. |
| Lower-left stick | Fly forward/back and strafe. You can look with a second finger. In orbit, move closer/farther and turn around the target. |
| Chevrons | Cycle movement speed: normal → fast → slow. The lit arrows show the setting. |
| Tap a sphere | Select it with a ring and release any camera lock. The view stays where it is. The blue sphere continues around the amber star. |
| Crosshair | Center and follow the selected object (defaults to blue). Drag to orbit. Tap the crosshair again to release tracking and keep the ring. Blue indicates active tracking. |
| Hold crosshair for at least 0.55 seconds, then release while in orbit | Descend to a fixed height above the sphere. Green indicates surface mode. Look down to see surface detail. Use the stick to move over the surface. |
| Circular arrow | Clear the selection and reset position, view and zoom. The reference motion continues and the speed setting is retained. |

## Design

`Scene` owns a tree on the app thread. ID zero is its permanent root. Object IDs are unique for the lifetime of that scene. Reparenting preserves the local transform and rejects cycles. Disabling a parent hides its branch. Removal iteratively frees descendants; retain IDs across edits instead of pointers to nodes.

`Transform` applies positive uniform scale, then a normalized quaternion and translation. `Scene::transform(id, frame)` composes up to an ancestor on demand. `Navigation` queries both references in the camera's local space. Position subtraction and rotation use doubles before packing GPU floats. This keeps small offsets when both objects share a distant ancestor. Travel across multiple astronomical reference frames, persistent catalog IDs and automatic sector changes remain future work.

The camera looks down local −Z with +Y up. Focus eases into orbit; the camera follows target translation and allows independent rotation. Surface movement transports a tangent frame along arcs and enforces a minimum distance of 1.08 radii. Collision protection applies to the tracked sphere in orbit and surface modes. Free flight can pass through a sphere, which is hidden from inside. Terrain collision requires the planetary engine.

`Controls` tracks pointer IDs separately for the stick, buttons and up to two view fingers. Pause, focus loss, resize, detach and cancel clear active input. Camera state survives ordinary surface recreation within the activity. Navigation and speed reset after process recreation. Button remapping and persistent settings remain outside this phase.

`Frame` carries the camera pose, two reference spheres and the control state by value. `drawScene` draws the sky, sorts the two spheres by distance, then draws controls. Both APIs use the same shader source and top-left pixel layout. The vertex constants occupy 128 bytes. Premultiplied alpha permits opaque spheres and translucent controls while retaining additive stars with zero source alpha. The sphere grid is evaluated from ray intersections and local rotation. This pass is limited to the two references; general meshes and depth-buffered terrain are future work.

## Validation

Use the [host test instructions](../README.md#build-and-test) and [GPU instructions](Graphics.md#verification). The optional GPU test accepts one output path to write four consecutive 320×180 Vulkan frames as raw RGBA8: initial, pan/zoom, orbit and surface.

- Scene: invalid and stale IDs, cycle prevention, reparenting, visibility, 10,000-level removal, normalized rotation and preservation of local offsets under a `1e21` translation.
- Camera: 30 vs 120 Hz travel, damping, zoom bounds, target following, orbit clearance, surface motion over several revolutions and lost target recovery.
- Integration: simulated touches, pointer reordering, handoff after pinch, simultaneous stick and drag, tap selection, focus, surface, reset, speed and cancellation.
- Local run on Mali-G57 MC2: 10/10 suites passed. The scene, camera and navigation executables also passed with undefined-behavior sanitization. Six Vulkan/ES 3.2 frame comparisons had at most 3 of 172,800 RGB samples per frame differing by more than 8/255. Both backends presented six frames each at 320×240, 480×240 and 320×240 using Android ImageReader.
- Phone screenshots supplied after the [e2649c6 build](https://github.com/saifsiddiqui77776-arch/LSG-SPACE/actions/runs/52854838974) show the two references, joystick and buttons in landscape. One view shows no selection. The other shows the blue reference centered inside the selection ring with the crosshair button highlighted.
- Remaining manual checks: gesture smoothness, surface movement, screen rotation and Home/resume. Still images do not establish these behaviors or identify the active graphics backend.
