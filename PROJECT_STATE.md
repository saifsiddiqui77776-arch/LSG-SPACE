# State
Phase 0: done. Actions build green; app runs on a phone (star field).
Phase 1: in progress.
- 1.1 (Vec3d, Quat, units): done, merged.
- 1.2 (frame timer, logging, gliding look control): done. CI green, phone test passed.
Pending in Phase 1: job system, memory management.
Not present: Vulkan, HDR, planets, UI, release signing, Docs/.
Limits: GL resources are rebuilt on every surface change; Renderer.cpp has its own log macro.
