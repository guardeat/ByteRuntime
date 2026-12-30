// ByteECS and ByteMath, siblings or fetched, build with this project's compiler, standard and options.

#include <bytee/ecs/ecs.hpp>
#include <bytee/math/transform.hpp>

#include <doctest/doctest.h>

TEST_CASE("Transforms are components") {
    bytee::ecs::World world;
    const bytee::ecs::Entity entity = world.create<bytee::math::Transform>();
    world.get<bytee::math::Transform>(entity).translation = {1.0f, 2.0f, 3.0f};
    CHECK(world.get<bytee::math::Transform>(entity).translation == bytee::math::Vec3{1.0f, 2.0f, 3.0f});
}
