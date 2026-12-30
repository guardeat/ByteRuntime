// ScenePhysics against the scripted implementation: which bodies exist, and who tells whom where to be. Nothing falls
// here: kinematic bodies arrive where they are sent, and dynamic ones stay where they are put.

#include <bytee/physics/scripted.hpp>
#include <bytee/runtime/prefab.hpp>
#include <bytee/runtime/scene_physics.hpp>

#include <doctest/doctest.h>

#include <array>
#include <vector>

namespace ecs = bytee::ecs;
namespace math = bytee::math;
namespace physics = bytee::physics;
namespace runtime = bytee::runtime;
using physics::MotionType;
using runtime::LocalTransform;
using runtime::RigidBody;

namespace {

constexpr float k_step = 0.25f; // exact in binary, so that times add up

RigidBody ball(MotionType motion = MotionType::Dynamic) {
    return {{.shape = physics::Sphere{.radius = 0.5f}, .motion = motion}};
}

runtime::ScenePhysics make_physics(const physics::WorldDesc& desc = {}) {
    return runtime::ScenePhysics{*physics::World::create(desc), {.step = k_step}};
}

math::Vec3 local_of(const runtime::Scene& scene, ecs::Entity entity) {
    return scene.world().get<LocalTransform>(entity).value.translation;
}

} // namespace

TEST_CASE("A body lives as long as its entity has a RigidBody") {
    runtime::Scene scene;
    runtime::ScenePhysics physics = make_physics();
    const ecs::Entity first = scene.create({.translation = {1.0f, 2.0f, 3.0f}, .scale = {4.0f, 4.0f, 4.0f}});
    const ecs::Entity second = scene.create();
    const ecs::Entity third = scene.create();
    for (const ecs::Entity entity : {first, second, third}) {
        scene.world().emplace<RigidBody>(entity, ball());
    }
    CHECK_FALSE(physics.body(first).has_value());
    REQUIRE(physics.update(scene, 0.0f).has_value());
    REQUIRE(physics.body(first).has_value());
    CHECK(physics.world().body_count() == 3);
    CHECK(physics.world().transform(*physics.body(first)) == math::Transform{.translation = {1.0f, 2.0f, 3.0f}});
    CHECK(physics.entity(*physics.body(first)) == first);

    REQUIRE(physics.update(scene, 0.0f).has_value());
    CHECK(physics.world().body_count() == 3); // not again

    scene.destroy(first);
    CHECK_FALSE(physics.body(scene.create()).has_value()); // has the first one's index, and its body still exists
    scene.world().detach<RigidBody>(second);
    REQUIRE(physics.update(scene, 0.0f).has_value());
    CHECK(physics.world().body_count() == 1);
    CHECK_FALSE(physics.body(first).has_value());
    CHECK_FALSE(physics.body(second).has_value());
    CHECK(physics.entity(*physics.body(third)) == third);

    // Bodies made in the gaps do not mix with those that stayed.
    std::vector<ecs::Entity> all{third};
    for (int i = 0; i < 3; ++i) {
        all.push_back(scene.create());
        scene.world().emplace<RigidBody>(all.back(), ball());
    }
    REQUIRE(physics.update(scene, 0.0f).has_value());
    for (const ecs::Entity entity : all) {
        REQUIRE(physics.body(entity).has_value());
        CHECK(physics.entity(*physics.body(entity)) == entity);
    }
}

TEST_CASE("Bodies made in the world directly belong to no entity") {
    runtime::Scene scene;
    runtime::ScenePhysics physics = make_physics();
    scene.world().emplace<RigidBody>(scene.create(), ball());
    REQUIRE(physics.update(scene, 0.0f).has_value());
    const physics::BodyId own = *physics.world().create_body(ball().body); // user_data 0
    CHECK_FALSE(physics.entity(own).has_value());
    CHECK_FALSE(physics.entity({}).has_value());
}

TEST_CASE("Kinematic bodies follow their entity, wherever its parents take it") {
    runtime::Scene scene;
    runtime::ScenePhysics physics = make_physics();
    const ecs::Entity ship = scene.create();
    const ecs::Entity door = scene.create({.translation = {0.0f, 1.0f, 0.0f}}, ship);
    scene.world().emplace<RigidBody>(door, ball(MotionType::Kinematic));
    REQUIRE(physics.update(scene, k_step) == 1u);
    scene.world().get<LocalTransform>(ship).value.translation.x = 5.0f;
    REQUIRE(physics.update(scene, k_step) == 1u);
    CHECK(physics.world().transform(*physics.body(door)).translation == math::Vec3{5.0f, 1.0f, 0.0f});
    CHECK(local_of(scene, door) == math::Vec3{0.0f, 1.0f, 0.0f}); // the entity leads: untouched
}

TEST_CASE("Entities follow their dynamic body, between its last two places") {
    runtime::Scene scene;
    runtime::ScenePhysics physics = make_physics();
    const ecs::Entity entity = scene.create({.scale = {2.0f, 2.0f, 2.0f}});
    scene.world().emplace<RigidBody>(entity, ball());
    REQUIRE(physics.update(scene, 0.0f) == 0u);
    // Moves 1 m in every step.
    const auto advance = [&](float seconds) {
        return physics.update(
            scene, seconds,
            [&](float) {
                const physics::BodyId body = *physics.body(entity);
                math::Transform place = physics.world().transform(body);
                place.translation.x += 1.0f;
                physics.world().set_transform(body, place);
            },
            [](float) {});
    };
    REQUIRE(advance(k_step) == 1u);
    CHECK(local_of(scene, entity).x == 0.0f); // exactly at the step before
    REQUIRE(advance(0.5f * k_step) == 0u);
    CHECK(local_of(scene, entity).x == 0.5f);
    REQUIRE(advance(k_step) == 1u);
    CHECK(local_of(scene, entity).x == 1.5f);
    REQUIRE(advance(2.0f * k_step) == 2u);
    CHECK(local_of(scene, entity).x == 3.5f);
    CHECK(scene.world().get<LocalTransform>(entity).value.scale == math::Vec3{2.0f, 2.0f, 2.0f});
}

TEST_CASE("Moving the entity of a dynamic body teleports the body") {
    runtime::Scene scene;
    runtime::ScenePhysics physics = make_physics();
    const ecs::Entity entity = scene.create();
    scene.world().emplace<RigidBody>(entity, ball());
    REQUIRE(physics.update(scene, k_step).has_value());
    const auto place = [&] { return physics.world().transform(*physics.body(entity)).translation.x; };
    const auto move_to = [&](float x) { scene.world().get<LocalTransform>(entity).value.translation.x = x; };

    move_to(7.0f);
    SUBCASE("in a frame without a step") {
        REQUIRE(physics.update(scene, 0.1f * k_step) == 0u);
    }
    SUBCASE("in a frame with a step: it is there at once, not on its way") {
        REQUIRE(physics.update(scene, 1.5f * k_step) == 1u);
    }
    CHECK(place() == 7.0f);
    CHECK(local_of(scene, entity).x == 7.0f);

    // From a callback too.
    REQUIRE(physics.update(scene, k_step, [&](float) { move_to(8.0f); }, [](float) {}) == 1u);
    CHECK(place() == 8.0f);
    REQUIRE(physics.update(scene, k_step, [](float) {}, [&](float) { move_to(9.0f); }) == 1u);
    CHECK(place() == 9.0f);
    CHECK(local_of(scene, entity).x == 9.0f);
}

TEST_CASE("Callbacks may destroy and create entities") {
    runtime::Scene scene;
    runtime::ScenePhysics physics = make_physics();
    std::vector<ecs::Entity> balls;
    for (int i = 0; i < 6; ++i) {
        balls.push_back(scene.create());
        scene.world().emplace<RigidBody>(balls.back(), ball(i % 2 == 0 ? MotionType::Dynamic : MotionType::Kinematic));
    }
    const auto destroy_one = [&](float) {
        scene.destroy(balls.back());
        balls.pop_back();
    };
    REQUIRE(physics.update(scene, 2.0f * k_step, destroy_one, destroy_one) == 2u);
    CHECK(physics.world().body_count() == 2);
    for (const ecs::Entity entity : balls) {
        CHECK(physics.entity(*physics.body(entity)) == entity);
    }
    const auto spawn = [&](float) { scene.world().emplace<RigidBody>(scene.create(), ball()); };
    REQUIRE(physics.update(scene, k_step, spawn, [](float) {}) == 1u);
    CHECK(physics.world().body_count() == 2);
    REQUIRE(physics.update(scene, 0.0f).has_value());
    CHECK(physics.world().body_count() == 3);
}

TEST_CASE("Contacts name entities") {
    runtime::Scene scene;
    runtime::ScenePhysics physics = make_physics();
    const ecs::Entity a = scene.create();
    const ecs::Entity b = scene.create();
    scene.world().emplace<RigidBody>(a, ball());
    scene.world().emplace<RigidBody>(b, ball(MotionType::Static));
    REQUIRE(physics.update(scene, 0.0f).has_value());
    const std::array events{physics::ContactEvent{.a = *physics.body(a), .b = *physics.body(b)}};
    physics::scripted::set_contacts(physics.world(), events);
    int contacts = 0;
    const auto count = [&](float) {
        for (const physics::ContactEvent& contact : physics.world().contacts()) {
            CHECK(physics.entity(contact.a) == a);
            CHECK(physics.entity(contact.b) == b);
            ++contacts;
        }
    };
    REQUIRE(physics.update(scene, 2.0f * k_step, [](float) {}, count) == 2u);
    CHECK(contacts == 1);
}

TEST_CASE("Every instance of a prefab gets its own body") {
    runtime::Prefab crate;
    crate.scene.world().emplace<RigidBody>(crate.root, ball());
    runtime::Scene scene;
    runtime::ScenePhysics physics = make_physics();
    const ecs::Entity first = *scene.instantiate(crate, {.translation = {1.0f, 0.0f, 0.0f}});
    REQUIRE(physics.update(scene, 0.0f).has_value());
    const ecs::Entity second = *scene.copy(scene, first, {.translation = {1.0f, 0.0f, 0.0f}});
    REQUIRE(physics.update(scene, 0.0f).has_value());
    CHECK(physics.body(first) != physics.body(second));
    CHECK(physics.world().transform(*physics.body(second)).translation.x == 2.0f);
}

TEST_CASE("A body that cannot be made is an error naming its entity, and nothing is stepped") {
    runtime::Scene scene;
    const ecs::Entity entity = scene.create();
    SUBCASE("an impossible description") {
        runtime::ScenePhysics physics = make_physics();
        scene.world().emplace<RigidBody>(entity, RigidBody{{.shape = physics::Sphere{.radius = -1.0f}}});
        const auto steps = physics.update(scene, k_step);
        REQUIRE_FALSE(steps.has_value());
        CHECK(steps.error().code == runtime::ErrorCode::InvalidArgument);
        CHECK(steps.error().message.starts_with("body of entity 0: "));
        CHECK(physics::scripted::step_count(physics.world()) == 0);
        scene.world().get<RigidBody>(entity) = ball(); // repaired
        CHECK(physics.update(scene, k_step) == 1u);
    }
    SUBCASE("a full world") {
        runtime::ScenePhysics physics = make_physics({.capacity = {.bodies = 1}});
        scene.world().emplace<RigidBody>(entity, ball());
        scene.world().emplace<RigidBody>(scene.create(), ball());
        const auto steps = physics.update(scene, k_step);
        REQUIRE_FALSE(steps.has_value());
        CHECK(steps.error().code == runtime::ErrorCode::CapacityExceeded);
    }
}
