# ByteRuntime — Project Rules

ByteRuntime is the top of the ByteEngine family in C++23 (namespace `bytee::runtime`): what a game is built on. It holds
the scene (places, parents and children, prefabs), the job pool, and the connections between the scene and physics,
animation and rendering. Each part is its own CMake target; a program links only what it uses. **Correctness, ease of
use and performance — none optional.**

- Design: `docs/architecture.md`
- Plan: `docs/roadmap.md`

## Workflow
1. One roadmap step at a time. Never implement beyond the current step.
2. Plan the step before coding it; discuss design changes first, update `docs/architecture.md`, then implement.
3. Every step ends with a from-scratch build of **every preset** (`debug`, `release`, `asan`, `tsan`), tests
   passing, benchmarks building, `format_check` clean — then **one commit**. Judge every stage by its **exit code**,
   not only by searching logs for warnings.
4. If a step reveals a problem with an earlier decision, stop and raise it — never silently work around it.
5. A change another ByteEngine library needs is made there, in its own commit, by its rules — never worked around here.

## Zero-noise policy (100% clean)
- Configure, build, link and tests produce **zero warnings** (compiler, linker, CMake, third-party build scripts).
- Running tests and benchmarks produces no output beyond their own results.
- Fix root causes. Suppressing a message is only acceptable when it is provably harmless, and is documented where done.
- Code touching object lifetimes is verified under ASan+UBSan; anything claiming thread safety also under TSan.

## Architecture rules (non-negotiable)
1. **Nothing below depends on ByteRuntime.** ByteMath, ByteECS, BytePhysics, ByteAnimation, ByteGPU and ByteRender stay
   usable alone. Where they can use several threads they take an object that splits loops; ByteRuntime's pool is one.
2. Layering inside: `runtime_jobs` (no dependency), `runtime_scene` (ByteECS, ByteMath) ← one connection per library
   (`runtime_physics`, `runtime_anim`, `runtime_render`) ← user code. Jobs and scene do not know each other; connections
   never include each other. What joins two libraries is a target above both connections (`runtime_skinning`).
3. **Game data stays in components.** ByteRuntime adds no entity classes, no scripts and no update callbacks: game code is
   systems over `scene.world()`.
4. **One truth per fact.** Links live only in the scene's hierarchy; a place is written only through `LocalTransform`;
   `WorldTransform` is derived from both and read-only to users.
5. **A child never outlives its parent**, however the parent was destroyed (architecture §4).
6. **No static classes, no singletons, no global mutable state.** A program may have any number of scenes, and passes
   its job pool to whoever uses it. **No library starts threads the program did not ask for.**
7. No virtual dispatch. A system is a plain function; the order of work in a frame is the user's code, not a scheduler
   of ours.
8. The library does not log. Failures return `Result<T>`; programmer errors assert.

## Code organization (enforced in review)
1. **Public headers carry only the public API.** Internals live in `include/bytee/runtime/detail/` (needed by inline code)
   or in private headers under `src/`.
2. **No parallel arrays where a struct fits**; collections hold structs.
3. **No sentinel values** in the API. "None" is `std::optional`, an empty range, or an invalid `Entity`.
4. **One implementation per rule.** How a world transform is made from a parent's is written once.
5. **Small units.** Guidelines: a file ≤ ~300 lines, a function ≤ ~50 lines, one responsibility per class.
6. **Don't churn good code.**

### Glossary (use these words consistently)
| Term | Meaning |
|---|---|
| world | the ByteECS world: entities and components (`ecs::World`) |
| scene | a world plus the hierarchy of its entities (`Scene`) |
| root | an entity without a parent |
| subtree | an entity and everything below it |
| local transform | the place relative to the parent; a root's is its place in the world (`LocalTransform`) |
| world transform | the place in the world, as of the last `update()` (`WorldTransform`) |
| orphan | an entity whose parent was destroyed; destroyed by the next `update()` or `flush()` |
| prefab | a subtree kept as a template (`Prefab`) |
| instance | the entities one `instantiate()` made |
| connection | an optional target connecting scenes to another ByteEngine library |
| job pool | the program's worker threads (`JobPool`) |
| range | a contiguous part of a loop, run by one thread |

## Performance rules
- No heap allocation, exceptions, RTTI, virtual calls or locks in per-frame calls (`update()`, `parallel_for()`, the
  connections' per-frame functions) once their buffers have grown; the zero-allocation tests check it. Only
  the job pool may lock, to put its threads to sleep and wake them. Known exception: a ByteECS query allocates its
  short list of archetypes, so `update()`
  and the connections do too (the tests check that it is nothing more).
- Entities without parent and children pay only for a copy in `update()`.
- Asserts compile out in Release. Release builds use LTO.
- Measure before and after optimizations that complicate code; keep benchmarks in `benchmarks/`.

## Error handling
- The library never throws.
- Fallible operations return `Result<T>` (`std::expected<T, Error>`), created with
  `make_error(ErrorCode::X, "message {}", args...)`.
- Programmer errors: `BYTEE_RUNTIME_ASSERT(condition, "message {}", args...)` — on in Debug, compiled out otherwise
  (`BYTEE_RUNTIME_ASSERTS`: `AUTO` / `ON` / `OFF`).
- No `dynamic_cast` / `typeid`.

## Code style
- Types, classes, enums, concepts: `PascalCase` — `Scene`, `LocalTransform`, `KeepTransform::World`
- Functions, variables: `snake_case` — `set_parent()`, `update()`
- **Template parameters: `PascalCase_` (trailing underscore)** — `template <class Component_>`
- Private members: trailing underscore — `nodes_`. Public fields of plain structs: plain — `local.value`
- Constants: `k_` prefix — `k_epsilon`
- Macros: `BYTEE_RUNTIME_` prefix, `UPPER_SNAKE_CASE`
- Namespaces (all lowercase): `bytee::runtime`, internals in `bytee::runtime::detail`; `bytee::ecs` and
  `bytee::math` spelled out.
- Files: `snake_case.hpp` / `.cpp`, one main type per file; public headers under `include/bytee/runtime/`. CMake
  modules: `snake_case.cmake`.
- Formatting enforced by `.clang-format` (4 spaces, 120 columns). Warnings are errors.
- Comments: plain `//`, explaining why and contracts (units, spaces, when a value is up to date); no Doxygen markup.

### Class / struct layout
In this order, omitting empty sections:
```cpp
class Example {
public:   // 1. public types: nested types and `using` aliases used outside the class
private:  // 2. member variables, plus private nested types used only internally
public:   // 3. public functions: constructors, destructor, operators, methods
private:  // 4. private functions, private constructors, friend declarations
};
```
Plain-data structs list their fields first, then any functions.

## Modern C++ (C++23)
- `std::span` instead of pointer + count; `std::expected` (as `Result<T>`) for fallible operations; `std::format`
  for messages.
- `enum class` always. `[[nodiscard]]`, `constexpr`, `noexcept` where they apply. Designated initializers for
  descriptions.
- `std::source_location` instead of `__FILE__` / `__LINE__`.
- No owning raw pointers or naked `new` / `delete`.
- Templates when they are the right fit, **always constrained with concepts**.

## Platforms & toolchain
- macOS, Linux, Windows.
- C++23 with `<flat_map>` (ByteECS needs it): Apple Clang 17+, Clang 20+ (libc++), GCC 15+, MSVC with `<flat_map>`.
- Minimum CMake 3.25. ByteECS and ByteMath from the sibling directories when there are any, else fetched, like doctest:
  via `FetchContent`, pinned by version or commit and SHA-256.
