# ByteRuntime — Roadmap

One step per prompt. Each step: plan → implement → from-scratch build of every preset, tests, benchmarks build (zero
noise) → one commit.

## Phase 1 — Core
- [x] **Step 0 — Rules & design.** `CLAUDE.md`, `docs/architecture.md`, `docs/roadmap.md`.
- [x] **Step 1 — Build system.** CMake, presets, warnings as errors, sanitizers, format targets, doctest, ByteECS and
  ByteMath from siblings or pinned, `config.hpp`, `error.hpp`, CI on Linux, macOS and Windows.
  - 1a: CMake, presets, options, dependencies (siblings, and pinned downloads without them)
  - 1b: `runtime_base`: `BYTEE_RUNTIME_ASSERT`, `Error`, `Result`; unit and death tests
  - 1c: CI
- [x] **Step 2 — Hierarchy.** `detail::Hierarchy`: links, order, orphans, reused indices. Random test against a naive
  model.
  - 2a: links: set, clear, parent, children in order, cycles
  - 2b: orphans: entities destroyed behind the hierarchy's back, reused indices
  - 2c: the parents-first order, cached
- [x] **Step 3 — Scene & transforms.** `Scene`, `LocalTransform`, `WorldTransform`, `update()`, `flush()`, `destroy()`.
  Zero-allocation and death tests; benchmark.
  - 3a: `Scene`: create, destroy, parents, `KeepTransform`, `flush()`
  - 3b: `update()`, `compute_world_transform()`
  - 3c: benchmark at 100k entities, flat and deep
- [x] **Step 4 — Prefabs.** The copy function in ByteECS (own commit there), `Scene::copy()`, `Prefab`,
  `instantiate()`, entity remapping.
- [x] **Step 5 — Jobs.** `JobPool`, `parallel_for`; `parallel_each` in ByteECS (own commit there) that takes any such
  pool. TSan tests; benchmark.

## Phase 2 — Connections
- [x] **Step 6 — Physics.** `runtime_physics`: bodies and entities in step, cleanup, blending between steps. Tests on
  `bytee::physics_scripted` and Jolt.
- [x] **Step 7 — Animation.** `runtime_anim`: characters placed by entities, root motion, attachments to joints.
- [x] **Step 8 — Rendering.** `runtime_render`: meshes of entities in a frame, entities as tags. `runtime_skinning`: the
  meshes of animated characters.
- [x] **Step 9 — Sample.** `01_yard`: a small game using everything; also played by a test, without a window.
- [x] **Step 10 — Physics on the job pool.** `ScenePhysics::update(scene, seconds, jobs)` on BytePhysics's
  `step(seconds, jobs)`; a physics-heavy benchmark.
- [x] **Step 11 — The finished ByteRender.** Its Step 19 and ByteAnimation as it is now; point and spot lights as
  components.

## Later
- `runtime_app`: the main loop, ready-made
- Physics characters (`physics::CharacterId`) and ragdolls (`anim::PhysicalCharacter`) as components
- Saving and loading scenes and prefabs (needs a registry of component types: C++23 has no reflection)
- Skipping unchanged subtrees in `update()`, parallel `update()` (measure first)
- Running systems at the same time
