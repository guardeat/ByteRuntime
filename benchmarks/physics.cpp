// A scene that is mostly physics: a field of towers that fall over, on one thread and on the job pool.
//   bytee_runtime_physics_benchmarks [--quick]   (--quick: 200 boxes instead of 10,000, for automated runs)
// Build with the release preset for meaningful numbers.

#include "best_of.hpp"

#include <bytee/runtime/job_pool.hpp>
#include <bytee/runtime/scene.hpp>
#include <bytee/runtime/scene_physics.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace physics = bytee::physics;
namespace runtime = bytee::runtime;
using bytee::benchmarks::best_of;

namespace {

constexpr float k_step = 1.0f / 60.0f;

// Towers of ten boxes, each a little off the one below it, so that they fall over and into each other.
void build_towers(runtime::Scene& scene, std::size_t boxes) {
    const bytee::ecs::Entity floor = scene.create({.translation = {0.0f, -0.5f, 0.0f}});
    scene.world().emplace<runtime::RigidBody>(floor,
                                              physics::BodyDesc{.shape = physics::Box{.half_extents = {200, 0.5f, 200}},
                                                                .motion = physics::MotionType::Static});
    constexpr std::size_t k_height = 10;
    constexpr std::size_t k_row = 32;
    for (std::size_t i = 0; i < boxes; ++i) {
        const std::size_t tower = i / k_height;
        const auto level = static_cast<float>(i % k_height);
        const bytee::ecs::Entity box =
            scene.create({.translation = {1.5f * static_cast<float>(tower % k_row) + 0.15f * level,
                                          0.25f + 0.5f * level, 1.5f * static_cast<float>(tower / k_row)}});
        scene.world().emplace<runtime::RigidBody>(
            box, physics::BodyDesc{.shape = physics::Box{.half_extents = {0.25f, 0.25f, 0.25f}}});
    }
}

class Towers {
private:
    runtime::Scene scene_;
    runtime::ScenePhysics physics_;

public:
    Towers(std::size_t boxes, std::uint32_t threads)
        : physics_(*physics::World::create({.capacity = {.bodies = static_cast<std::uint32_t>(boxes) + 1,
                                                         .body_pairs = 65536,
                                                         .contact_constraints = 65536},
                                            .threads = threads})) {
        build_towers(scene_, boxes);
    }

    void frame(const physics::ParallelFor& parallel_for) {
        if (!physics_.update(scene_, k_step, parallel_for)) {
            std::puts("a body could not be made");
            std::exit(1);
        }
    }
};

void report(const char* name, std::size_t boxes, std::uint32_t threads, const physics::ParallelFor& parallel_for) {
    constexpr int k_frames = 120; // making the towers is part of the first
    const double nanoseconds = best_of(3, [&] {
        Towers towers{boxes, threads};
        for (int frame = 0; frame < k_frames; ++frame) {
            towers.frame(parallel_for);
        }
    });
    std::printf("%-32s %8.3f ms/frame\n", name, nanoseconds / k_frames / 1e6);
}

} // namespace

int main(int argc, char** argv) {
    const bool quick = argc > 1 && std::string_view{argv[1]} == "--quick";
    const std::size_t boxes = quick ? 200 : 10'000;
    runtime::JobPool jobs;
    std::printf("ByteRuntime physics, %zu boxes\n", boxes);
    report("one thread", boxes, 1, {});
    report("the job pool, up to 4 threads", boxes, physics::WorldDesc{}.threads, jobs);
    report("the job pool, up to 16 threads", boxes, 16, jobs);
}
