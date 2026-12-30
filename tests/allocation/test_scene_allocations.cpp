// What a frame of a scene allocates.

#include "allocation/allocation_counter.hpp"

#include <bytee/runtime/scene.hpp>

#include <doctest/doctest.h>

#include <new>

namespace ecs = bytee::ecs;
namespace runtime = bytee::runtime;
using bytee::tests::allocations_of;

TEST_CASE("The replaced operator new counts") {
    // Called directly: the compiler may leave out a new-expression whose memory nobody uses.
    CHECK(allocations_of([] { ::operator delete(::operator new(8)); }) == 1);
}

TEST_CASE("update() allocates only what a ByteECS query does, however many entities there are") {
    runtime::Scene scene;
    const auto query = [&] {
        scene.world().each<const runtime::LocalTransform, runtime::WorldTransform>(
            [](const runtime::LocalTransform&, runtime::WorldTransform&) {});
    };
    for (const int count : {10, 5000}) {
        ecs::Entity parent = scene.create();
        for (int i = 0; i < count; ++i) {
            const ecs::Entity child = scene.create({}, parent);
            if (i % 10 == 0) {
                parent = child;
            }
        }
        scene.update(); // grows the buffers
        CHECK(allocations_of([&] { scene.update(); }) == allocations_of(query));
    }
}

TEST_CASE("Destroying reuses its buffer") {
    runtime::Scene scene;
    const auto make_pair = [&] {
        const ecs::Entity parent = scene.create();
        static_cast<void>(scene.create({}, parent));
        return parent;
    };
    scene.destroy(make_pair()); // grows the buffers
    for (int round = 0; round < 100; ++round) {
        const ecs::Entity parent = make_pair();
        REQUIRE(allocations_of([&] { scene.destroy(parent); }) == 0);
    }
}
