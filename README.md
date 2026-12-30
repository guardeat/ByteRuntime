# ByteRuntime

What a game is built on, in C++23: the scene (places, parents and children, prefabs), a job pool, and the connections
to physics, animation and rendering. The top of the ByteEngine family; the libraries below it stay usable alone.

**The scene, prefabs, jobs, physics and animation work; drawing waits for ByteRender.** See the [plan](docs/roadmap.md).

```cpp
#include <bytee/runtime/scene.hpp>

runtime::Scene level;
const ecs::Entity tank = level.create({.translation = {4.0f, 0.0f, 0.0f}});
const ecs::Entity turret = level.create({.translation = {0.0f, 1.2f, 0.0f}}, tank); // child of tank
level.world().emplace<Health>(tank, 100);                                           // game data: plain ByteECS

level.world().get<runtime::LocalTransform>(tank).value.translation.x += 1.0f;
level.update();                                                                     // once per frame
level.world().get<runtime::WorldTransform>(turret).value();                         // moved along

const auto second = level.copy(level, tank, {.translation = {0.0f, 0.0f, 5.0f}});   // with its turret; see also Prefab

level.destroy(tank);                                                                // and the turret with it
```

A frame with everything:
```cpp
runtime::JobPool jobs;                                             // a thread per core
runtime::ScenePhysics physics{*physics::World::create()};
level.world().emplace<runtime::RigidBody>(crate, physics::BodyDesc{.shape = physics::Box{.half_extents = {1, 1, 1}}});
level.world().emplace<runtime::Animator>(hero, anim::Character{skeleton});
level.world().emplace<runtime::JointAttachment>(sword, *skeleton.find_joint("right_hand"));

level.world().parallel_each<Enemy>(jobs, 256, [&](Enemy& enemy) { enemy.think(seconds); }); // your systems
if (const auto steps = physics.update(level, seconds); !steps) { /* a body could not be made: steps.error() */ }
runtime::update_animation(level, seconds, jobs);
level.update();
```

| CMake target | For |
|---|---|
| `bytee::runtime_scene` | scene, transforms, prefabs |
| `bytee::runtime_jobs` | the job pool |
| `bytee::runtime_physics` | bodies for entities; also link `bytee::physics_jolt` |
| `bytee::runtime_anim` | animated characters, things in their hands |

## Build and test
```sh
cmake --preset debug && cmake --build --preset debug && ctest --preset debug      # presets: debug release asan tsan
```
Requirements: CMake 3.25+ and a C++23 compiler with `<flat_map>` (Apple Clang 17+, Clang 20+ with libc++, GCC 15+, or a
recent MSVC). The other ByteEngine libraries ([ByteECS](https://github.com/guardeat/ByteECS),
[ByteMath](https://github.com/guardeat/ByteMath), [BytePhysics](https://github.com/guardeat/BytePhysics),
[ByteAnimation](https://github.com/guardeat/ByteAnimation)) are taken from directories next to ByteRuntime when they
exist, else fetched. `-DBYTEE_RUNTIME_BUILD_PHYSICS=OFF` and `-DBYTEE_RUNTIME_BUILD_ANIM=OFF` leave a connection out.

Moved the directory? Configure once with `cmake --fresh --preset <preset>` (CMake older than 3.30: delete `build/`).

- Rules: [`CLAUDE.md`](CLAUDE.md)
- Design: [`docs/architecture.md`](docs/architecture.md)
- Plan: [`docs/roadmap.md`](docs/roadmap.md)

## License
MIT — see [LICENSE](LICENSE).
