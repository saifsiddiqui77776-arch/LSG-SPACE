# State
Phase 0: done. Actions build green; app runs on a phone (star field).
Phase 1 (Core Engine): done. All five local and CI test suites passed.
- 1.1 (Vec3d, Quat, units): done, merged.
- 1.2 (frame timer, logging, gliding look control): done. CI green, phone test passed.
- 1.3 (job system): done. Local and CI tests passed for worker threads, priority queues, cancellation, futures and shutdown. Phone screenshot confirms star field rendering. The renderer does not use the job system yet.
- 1.4 (memory management): done. User confirmed the phone test passed on build ad1a583 (star field, swipe and resume). Low-memory notifications were not independently verified on the phone.
  - MemoryBudget tracks live and peak payload bytes for C++ PMR containers. It excludes allocator overhead, cache metadata and GPU memory.
  - The render thread caches up to 256 KiB of star data across surface changes. On Android low-memory notifications it drops the CPU copy; the active GL buffer stays valid.
  - Allocation fallback: 6,000, 3,000, then 1,500 stars. If none fit, renderer initialization fails cleanly.

Phase 2 (Graphics Foundation): phone test passed; screenshot pending before merge of PR #5.
- Vulkan is preferred. If it fails, the renderer switches to OpenGL ES 3 for the session.
- Both backends draw the 3D star field from shared shader sources. The renderer keeps GPU resources across ordinary window changes and handles resize, detach and reattach.
- Local verification: six unit suites and the Android GPU suite passed on Mali-G57 MC2. See [graphics notes](Docs/Graphics.md) for scope and limitations.
- Build 301c537: both Android Actions checks passed, including all six CI unit suites. The user confirmed the installed APK passed the phone test. The active backend in the app was not independently verified.
Next after verification: Phase 3 (Camera and Scene System).
Not present: HDR, planets, UI, release signing.
