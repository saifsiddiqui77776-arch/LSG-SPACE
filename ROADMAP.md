# Roadmap
0 Foundation, 1 Core, 2 Graphics (Vulkan), 3 Camera/Scene, 4 Space environment,
5 Planets, 6 Astronomy, 7 Procedural universe, 8 Advanced objects, 9 Exploration,
10 Advanced rendering, 11 UI, 12 Optimization, 13 Testing, 14 Release

## Phase 4 · Space environment

Sky projection → seeded star field → galactic background and dust → stellar appearance → HDR and tone mapping.
See [implementation and validation](Docs/SpaceEnvironment.md) and [current status](PROJECT_STATE.md).

## Phase 5 · Planetary engine

Cube-sphere mesh → seeded elevation → streaming terrain LOD → surface shaders → atmosphere → clouds → oceans.
See [planet design and checks](Docs/PlanetaryEngine.md).

## Phase 6 · Astronomical systems

Star systems → Keplerian motion → axial rotation → moon systems → gravity and escape speed → simulation time.
See [physics and controls](Docs/PhysicsDesign.md) and [validation status](PROJECT_STATE.md).

## Phase 7 · Procedural universe

Galaxy structure → stellar distribution → generated planets and moons → nebulae → repeatable seeds → universe hierarchy.
See [generator, tour controls and validation](Docs/UniverseDesign.md).
