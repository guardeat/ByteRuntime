// ByteRuntime micro-benchmarks: a frame of a scene in different shapes.
//   bytee_runtime_benchmarks [--quick]   (--quick: 1,000 entities instead of 100,000, for automated runs)
// Build with the release preset for meaningful numbers.

#include <bytee/runtime/job_pool.hpp>
#include <bytee/runtime/prefab.hpp>
#include <bytee/runtime/scene.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <format>
#include <limits>
#include <string_view>
#include <vector>

namespace ecs = bytee::ecs;
namespace runtime = bytee::runtime;

namespace {

// Best of several runs, in nanoseconds.
template <class Function_>
double best_of(int runs, Function_&& function) {
    double best = std::numeric_limits<double>::max();
    for (int run = 0; run < runs; ++run) {
        const auto start = std::chrono::steady_clock::now();
        function();
        const std::chrono::duration<double, std::nano> elapsed = std::chrono::steady_clock::now() - start;
        best = std::min(best, elapsed.count());
    }
    return best;
}

void report(std::string_view name, std::size_t count, double nanoseconds) {
    std::printf("%-44.*s %8.2f ns/entity %8.3f ms\n", static_cast<int>(name.size()), name.data(),
                nanoseconds / static_cast<double>(count), nanoseconds / 1e6);
}

// `count` entities in chains of `depth` (1: all roots).
std::vector<ecs::Entity> fill(runtime::Scene& scene, std::size_t count, std::size_t depth) {
    std::vector<ecs::Entity> entities;
    entities.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        entities.push_back(i % depth == 0 ? scene.create({.translation = {1.0f, 2.0f, 3.0f}})
                                          : scene.create({.translation = {0.1f, 0.0f, 0.0f}}, entities.back()));
    }
    return entities;
}

void fill_below(runtime::Scene& scene, ecs::Entity parent, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        scene.create({.translation = {0.1f, 0.0f, 0.0f}}, parent);
    }
}

void benchmark_shape(std::string_view name, std::size_t count, std::size_t depth) {
    runtime::Scene scene;
    const std::vector<ecs::Entity> entities = fill(scene, count, depth);
    scene.update();
    report(name, count, best_of(20, [&] { scene.update(); }));
}

// A loop over components, on the calling thread and on the pool.
void benchmark_jobs(std::size_t count) {
    struct Spring {
        float position = 1.0f;
        float velocity = 0.0f;
    };
    const auto swing = [](Spring& spring) {
        for (int step = 0; step < 20; ++step) {
            spring.velocity -= std::sin(spring.position) * 0.01f;
            spring.position += spring.velocity * 0.01f;
        }
    };
    ecs::World world;
    const std::vector<ecs::Entity> entities = world.bulk().create<Spring>(count);
    runtime::JobPool jobs;
    report("each", count, best_of(20, [&] { world.each<Spring>(swing); }));
    report(std::format("parallel_each, {} threads", jobs.thread_count() + 1), count,
           best_of(20, [&] { world.parallel_each<Spring>(jobs, 1024, swing); }));
    std::printf("parallel_for with nothing to do: %.2f us\n",
                best_of(1000, [&] { jobs.parallel_for(100, 1, [](std::size_t, std::size_t) {}); }) / 1000.0);
}

} // namespace

int main(int argc, char** argv) {
    const bool quick = argc > 1 && std::string_view{argv[1]} == "--quick";
    const std::size_t count = quick ? 1'000 : 100'000;
    std::printf("ByteRuntime benchmarks, %zu entities\n", count);

    benchmark_jobs(count);
    benchmark_shape("update, all roots", count, 1);
    benchmark_shape("update, pairs", count, 2);
    benchmark_shape("update, chains of 10", count, 10);
    benchmark_shape("update, chains of 100", count, 100);

    runtime::Prefab prefab;
    fill_below(prefab.scene, prefab.root, 9);
    runtime::Scene crowd;
    report("instantiate a prefab of 10", count, best_of(1, [&] {
               for (std::size_t i = 0; i < count; i += 10) {
                   static_cast<void>(crowd.instantiate(prefab));
               }
           }));

    runtime::Scene scene;
    std::vector<ecs::Entity> entities;
    report("create, chains of 10", count, best_of(1, [&] { entities = fill(scene, count, 10); }));
    report("update after a link changed, chains of 10", count, best_of(20, [&] {
               scene.set_parent(entities[1], entities[1 + 10]);
               scene.set_parent(entities[1], entities[0]);
               scene.update();
           }));
    report("destroy, chains of 10", count, best_of(1, [&] {
               for (std::size_t root = 0; root < count; root += 10) {
                   scene.destroy(entities[root]);
               }
           }));
}
