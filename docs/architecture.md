# ByteRuntime — Architecture

## 1. Goals
- **The missing top**: ByteECS stores entities, BytePhysics moves bodies, ByteAnimation poses characters, ByteRender
  draws. ByteRuntime is where they meet: what exists, where it is, what belongs to what, and which threads do the work.
- **Nothing to get wrong**: links and transforms cannot disagree, a stale parent cannot be followed, and destroying
  something never leaves pieces behind.
- **Pay for what you use**: every part is its own target with only the dependencies it needs.

One project instead of ByteRuntime + ByteJobs (decided 2026-12-30): both are small and have the same user, the game.

Not goals: a game object class hierarchy, automatic scheduling of systems, scripting, an editor.

## 2. Example
```cpp
runtime::Scene level;
const ecs::Entity tank = level.create({.translation = {4.0f, 0.0f, 0.0f}});
const ecs::Entity turret = level.create({.translation = {0.0f, 1.2f, 0.0f}}, tank); // child of tank
level.world().emplace<Health>(tank, 100);                                          // game data: plain ByteECS

// every frame
level.world().each<runtime::LocalTransform, const Turret>([&](runtime::LocalTransform& local, const Turret& aim) {
    local.value.rotation = aim.rotation;
});
level.update();                                                                    // world transforms are now current
const math::Transform muzzle = level.world().get<runtime::WorldTransform>(turret).value();

level.destroy(tank);                                                               // the turret goes with it
```

## 3. Scene
- `Scene` owns an `ecs::World` and a `detail::Hierarchy`. `world()` gives full access: components, queries, `defer()`.
- `create(local = {}, parent = none)` makes an entity with `LocalTransform` and `WorldTransform`. Entities made directly
  in the world (`world().create<...>()`) are fine too: without a `LocalTransform` they simply have no place, and cannot
  have a parent or children (asserted).
- Movable, not copyable. A program may have several scenes (a level, a menu, a preview); entities do not cross them.
- One thread at a time; read-only use from several threads is safe while nobody writes, as in ByteECS.

## 4. Hierarchy
- **Links live in one place, outside the world**: a table indexed by `Entity::index`, one node per entity that has or had
  a parent or children: `{entity, parent, first_child, last_child, previous, next}`. Not components, because:
  - ByteECS has no destroy hooks. Links stored in components vanish with `world().destroy(parent)` and leave its
    siblings and children pointing nowhere; links in our table survive and can be cleaned up.
  - Reparenting does not move the entity to another archetype.
- API: `set_parent(child, parent, KeepTransform)`, `clear_parent(child, KeepTransform)`, `parent(entity)`
  (`std::optional`), `children(entity)` (a range, in the order they were added), `is_ancestor(a, b)`.
  `KeepTransform::World` (default) keeps the entity where it is and changes its local transform;
  `KeepTransform::Local` keeps the local transform, so the entity jumps to its place under the new parent.
- Cycles are programmer errors (asserted by walking up from the parent).
- **A child never outlives its parent.** `Scene::destroy(entity)` destroys the subtree at once, children first. When a
  parent was destroyed behind the scene's back (`world().destroy()`, `defer().destroy()`), its descendants are orphans:
  the next `update()` or `flush()` destroys them. `Scene::flush()` is `world().flush()` plus that sweep. Giving an orphan
  a parent, or none, before that saves it and what is below it.
- Every node remembers its whole `Entity`, not just the index. If an index is reused before the sweep, the generation
  differs: the old node's children are marked as orphans before the new entity gets the slot.

## 5. Transforms
- `LocalTransform { math::Transform value; }` — written by the user. `WorldTransform` — written only by the scene;
  users read `value()`.
- Both are ByteMath transforms (translation, rotation, scale), not matrices: 40 bytes, cheap to compose and invert, and
  what physics and animation use. As everywhere in the family, non-uniform scale on a parent drops the shear.
- `update()`:
  1. sweep orphans;
  2. every entity: `WorldTransform = LocalTransform` (one linear pass over the columns; right for roots);
  3. every node with a parent, parents first: `world = parent.world * local`.
  The parents-first order is cached and rebuilt only after links changed.
- Between updates `WorldTransform` holds the last update's value. `compute_world_transform(entity)` walks up the parents
  and is always current, for the few cases that cannot wait.
- Everything is recomputed every frame: 100,000 entities take 0.08 ms as roots and 0.76 ms in chains of 100 (M5 Pro,
  release). Skipping what did not move needs change tracking ByteECS does not have, and is not worth it at this price.
- An orphan's place, until it is destroyed or saved, is its last world transform: its parent's local transform is gone.

## 6. Prefabs
- `Scene::copy(source, entity, place, parent)` copies a subtree with all its components, from another scene or the same
  one. A `Prefab` is nothing more than a scene with a root, built with the functions every scene has:
  ```cpp
  runtime::Prefab tank;
  tank.scene.world().emplace<Health>(tank.root, 100);
  const ecs::Entity turret = tank.scene.create({.translation = {0.0f, 1.2f, 0.0f}}, tank.root);
  tank.scene.world().emplace<Turret>(turret);

  const auto enemy = level.instantiate(tank, {.translation = {9.0f, 0.0f, 0.0f}}); // copy() of its root
  level.world().get<Health>(*enemy).points = 50;                                   // instances are ordinary entities
  ```
- Instances are copies without a link back: changing the prefab later changes new instances only.
- `place` is applied on top of the root's own local transform, so a prefab that is scaled stays scaled.
- A component that cannot be copied is an error that names it, and nothing is created.
- Components that hold entities of the copied group must point to the copies: a type says so by providing
  `void remap_entities(const ecs::EntityMap&)`. Without it, it keeps the value.
- The copying itself is ByteECS's `bulk().copy()`; ByteRuntime adds links and places.

## 7. Jobs
```cpp
runtime::JobPool jobs;                                       // a thread per core, the calling one included
jobs.parallel_for(bullets.size(), 256, [&](std::size_t begin, std::size_t end) {
    for (std::size_t i = begin; i < end; ++i) { bullets[i].fly(seconds); }
});                                                          // returns when all of it is done
```
- `parallel_for(count, range_size, function)` splits a loop into ranges; the caller works too and returns when all are
  done. No allocation: the loop lives on the caller's stack.
- **The same result with any number of threads**: ranges depend only on `count` and `range_size`, and each range writes
  its own data. Zero threads run everything on the caller, which is also how to debug.
- While a loop runs, another one (inside a range, or from another thread) runs on its caller alone: no deadlock, no
  surprise.
- One pool per program, passed to whoever uses it. The libraries below do not know it: they accept any object with
  this `parallel_for` (ByteECS's `parallel_each`, BytePhysics's `World::step(seconds, jobs)`), so physics and game take
  turns on the same threads. Any pool with that function can stand in for `JobPool`.
- What runs in parallel is one system's loop, not several systems at once. Running systems together needs every system to
  declare what it reads and writes; that is added only if loops turn out not to be enough.

## 8. Connections
Each is its own target, built when its library is available. The user calls them; they never call each other. What needs
two of them is a target above both: `runtime_skinning`.

| Target | Does |
|---|---|
| `bytee::runtime_physics` | kinematic bodies follow entities before a step, entities follow dynamic bodies after it; destroys the bodies of destroyed entities; blends the last two steps for rendering |
| `bytee::runtime_anim` | places characters by their entity, applies root motion, attaches entities to joints |
| `bytee::runtime_render` | fills a frame with what is seen, at its world transform |
| `bytee::runtime_skinning` | adds the meshes of animated characters, in their poses |

- **Physics** (`ScenePhysics`): a component describes the body (`RigidBody`), the connection makes it, and destroys it when
  the component or its entity is gone. A description can be copied, so prefabs have bodies; ids of bodies live only in the
  connection, so no copy can share one.
- A dynamic body's place is written to the `LocalTransform`; a `LocalTransform` that differs from what was written was
  moved by the user, and teleports the body. Still one way to move anything.
- A kinematic body gets the whole frame's movement spread over the frame's steps, so what it pushes sees its real speed.
- Dynamic bodies must be roots: physics moves them in the world, a parent would move them again (asserted).
- Constraints made in the physics world are the user's: destroyed before the entities whose bodies they hold.
- `update(scene, seconds, jobs)` shares the work of the steps with the job pool, up to
  `physics::WorldDesc::threads` of its threads (4) and none when few bodies move; bodies move the same without it.
- **Animation** (`update_animation()`): the character is a component (`Animator`) and its model stands at the entity. What
  the character takes out of its pose moves the entity. A `JointAttachment` on a child writes the child's
  `LocalTransform` from the joint. Characters are independent, so they can be updated on several threads.
- **Rendering** (`add_meshes()`): a `MeshInstance` names a mesh and a material; the function adds one object per component
  to a `render::Frame`. The frame is the user's: sun, sky, camera and debug lines are set on it directly, they need no
  entities. It is a copy of what is seen, so it can be drawn on another thread while the game computes the next one.
- Every object carries its entity as the tag: `render::explain()` can be asked about an entity, and the renderer's
  report names one (`to_tag()`, `entity_of()`).
- **Lights** (`add_lights()`): a `PointLight` or `SpotLight` shines from its entity; a spot light along its -Z, like
  cameras and glTF's lights. The component has no place of its own, so there is one way to move a light, too.
- Culling and sorting take the job pool as well: `renderer.draw(graph, frame, view, jobs)`.
- What never moves is better a static group of ByteRender (`Assets::add_static_group()`) than thousands of entities.
- **Skinning** (`SceneSkinning`): a `SkinnedMesh` on the character's entity, or on a child for each further mesh, and a
  `Skin` that says which joint of the skeleton each joint of the mesh is. Joint matrices are computed as matrices, not
  transforms, so uneven scales are exact. Neither animation nor rendering knows this target.

A frame, in the user's code:
```
input → game systems → physics (fixed steps) → animation → scene.update() → fill the frame → draw
```
`runtime_app` (later) wraps this loop for programs that want it ready-made; nothing else depends on it.

## 9. Layout
```
modules/jobs/       include/bytee/runtime/job_pool.hpp, src/
modules/scene/      include/bytee/runtime/{scene,transform,prefab}.hpp, src/
modules/physics/    include/bytee/runtime/scene_physics.hpp, src/
modules/anim/       include/bytee/runtime/scene_animation.hpp, src/
modules/render/     include/bytee/runtime/scene_render.hpp, src/
modules/skinning/   include/bytee/runtime/scene_skinning.hpp, src/
modules/base/       include/bytee/runtime/{config,error}.hpp (asserts, Result)
tests/  benchmarks/  samples/  docs/
```
All are static libraries. Samples take their window, GPU and loop from the helpers of ByteRender's samples, compiled from its
source tree.

## 10. Testing
- The hierarchy is tested against a naive model (random create / reparent / destroy, in the world and in the scene,
  including reused indices): same parents, same children, same world transforms after every update.
- Death tests for cycles and misuse; zero-allocation test for `update()`; benchmarks at 100k entities, flat and deep,
  and at 10,000 falling boxes on one thread and on the job pool.
- The connections: physics against BytePhysics' scripted implementation (exact) and Jolt (real movement); animation
  against `anim::to_model()`, and on several threads against one.
- Rendering and skinning: what the filled frame holds, without a GPU; that a frame is drawn right is ByteRender's to test.
- The sample game is a library without window or GPU, and a test plays it.
- The job pool: every index runs exactly once, for any count, range size and number of threads; nested loops; results
  equal to the single-threaded ones; all of it under TSan.
