// World transforms after update().

#include <bytee/runtime/scene.hpp>

#include <doctest/doctest.h>

#include <random>
#include <vector>

namespace ecs = bytee::ecs;
namespace math = bytee::math;
namespace runtime = bytee::runtime;
using runtime::KeepTransform;
using runtime::LocalTransform;
using runtime::WorldTransform;

namespace {

const math::Transform& world_of(const runtime::Scene& scene, ecs::Entity entity) {
    return scene.world().get<WorldTransform>(entity).value();
}

} // namespace

TEST_CASE("Children move with their parents") {
    runtime::Scene scene;
    const ecs::Entity tank = scene.create();
    const ecs::Entity turret = scene.create({.translation = {0.0f, 1.0f, 0.0f}}, tank);
    const ecs::Entity barrel = scene.create({.translation = {0.0f, 0.0f, 2.0f}}, turret);
    scene.world().get<LocalTransform>(tank).value.translation = {10.0f, 0.0f, 0.0f};
    CHECK(world_of(scene, barrel).translation == math::Vec3{0.0f, 1.0f, 2.0f}); // as of the last update
    CHECK(scene.compute_world_transform(barrel).translation == math::Vec3{10.0f, 1.0f, 2.0f});
    scene.update();
    CHECK(world_of(scene, tank).translation == math::Vec3{10.0f, 0.0f, 0.0f});
    CHECK(world_of(scene, turret).translation == math::Vec3{10.0f, 1.0f, 0.0f});
    CHECK(world_of(scene, barrel).translation == math::Vec3{10.0f, 1.0f, 2.0f});
}

TEST_CASE("Entities without transforms, or with other components, take part as they should") {
    struct Speed {
        float value = 1.0f;
    };
    runtime::Scene scene;
    const ecs::Entity score = scene.world().create<Speed>();
    const ecs::Entity made_by_hand = scene.world().create<LocalTransform, WorldTransform, Speed>();
    scene.world().get<LocalTransform>(made_by_hand).value.translation.x = 3.0f;
    const ecs::Entity child = scene.create({.translation = {1.0f, 0.0f, 0.0f}}, made_by_hand);
    scene.update();
    CHECK(scene.world().contains(score));
    CHECK(world_of(scene, child).translation.x == 4.0f);
}

TEST_CASE("update() gives every entity the transform its ancestors' locals say, whatever changed before") {
    std::mt19937 random{7};
    std::uniform_real_distribution<float> number{-1.0f, 1.0f};
    const auto some_transform = [&] {
        return math::Transform{
            .translation = {number(random), number(random), number(random)},
            .rotation = math::normalize(math::Quat{number(random), number(random), number(random), 1.5f}),
            .scale = {1.0f + 0.5f * number(random), 1.0f + 0.5f * number(random), 1.0f + 0.5f * number(random)}};
    };
    runtime::Scene scene;
    std::vector<ecs::Entity> alive;
    const auto pick = [&] { return alive[random() % alive.size()]; };
    for (int frame = 0; frame < 200; ++frame) {
        for (int change = 0; change < 8; ++change) {
            const auto action = random() % 100;
            if (alive.size() < 5 || action < 40) {
                alive.push_back(action % 2 == 0 && !alive.empty() ? scene.create(some_transform(), pick())
                                                                  : scene.create(some_transform()));
            } else if (action < 65) {
                const ecs::Entity child = pick();
                const ecs::Entity parent = pick();
                if (child != parent && !scene.is_ancestor(child, parent)) {
                    scene.set_parent(child, parent, KeepTransform::Local);
                }
            } else if (action < 90) {
                scene.world().get<LocalTransform>(pick()).value = some_transform();
            } else {
                const ecs::Entity entity = pick();
                action % 2 == 0 ? scene.destroy(entity) : scene.world().destroy(entity);
                std::erase_if(alive, [&](ecs::Entity other) { return !scene.world().contains(other); });
                scene.flush();
                std::erase_if(alive, [&](ecs::Entity other) { return !scene.world().contains(other); });
            }
        }
        scene.update();
        for (const ecs::Entity entity : alive) {
            REQUIRE(world_of(scene, entity) == scene.compute_world_transform(entity)); // the same operations: exact
        }
    }
}
