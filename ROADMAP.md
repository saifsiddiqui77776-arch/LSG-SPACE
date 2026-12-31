# Roadmap
0 Foundation, 1 Core, 2 Graphics (Vulkan), 3 Camera/Scene, 4 Space environment,
5 Planets, 6 Astronomy, 7 Procedural universe, 8 Advanced objects, 9 Exploration,
10 Advanced rendering, 11 UI, 12 Optimization, 13 Testing, 14 Release

## Phase 4 · Space environment

Sky projection → seeded star field → galactic background and dust → stellar appearance → HDR and tone mapping.
See [implementation and validation](Docs/SpaceEnvironment.md) and [current status](PROJECT_STATE.md).

## Phase 5 · Planetary engine

Cube-sphere mesh → seeded elevation → streaming terrain LOD → surface shaders → atmosphere → clouds → oceans.
See [planet design and checks](Docs/PlanetaryEngine.md). The demo keeps its scripted orbit. Physical orbits, rotation, moons, gravity and simulation time belong to Phase 6.
