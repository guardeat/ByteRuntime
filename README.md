# ByteRuntime

What a game is built on, in C++23: the scene (places, parents and children, prefabs), a job pool, and the connections
to physics, animation and rendering. The top of the ByteEngine family; the libraries below it stay usable alone.

**Early: only the parent-child links exist so far, not yet the scene.** See the [plan](docs/roadmap.md).

## Build and test
```sh
cmake --preset debug && cmake --build --preset debug && ctest --preset debug      # presets: debug release asan tsan
```
Requirements: CMake 3.25+ and a C++23 compiler with `<flat_map>` (Apple Clang 17+, Clang 20+ with libc++, GCC 15+, or a
recent MSVC). [ByteECS](https://github.com/guardeat/ByteECS) and [ByteMath](https://github.com/guardeat/ByteMath) are
taken from directories next to ByteRuntime when they exist, else fetched.

Moved the directory? Configure once with `cmake --fresh --preset <preset>` (CMake older than 3.30: delete `build/`).

- Rules: [`CLAUDE.md`](CLAUDE.md)
- Design: [`docs/architecture.md`](docs/architecture.md)
- Plan: [`docs/roadmap.md`](docs/roadmap.md)

## License
MIT — see [LICENSE](LICENSE).
