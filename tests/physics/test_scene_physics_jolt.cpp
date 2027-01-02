// ScenePhysics with real physics: things fall, land, and are pushed.

#include <bytee/runtime/job_pool.hpp>
#include <bytee/runtime/scene_physics.hpp>

#include <doctest/doctest.h>

#include <cmath>
#include <vector>

namespace ecs = bytee::ecs;
namespace math = bytee::math;
namespace physics = bytee::physics;
namespace runtime = bytee::runtime;
using physics::MotionType;
using runtime::LocalTransform;
using runtime::RigidBody;

namespace {

const RigidBody k_floor{{.shape = physics::Box{.half_extents = {20.0f, 0.5f, 20.0f}}, .motion = MotionType::Static}};
const RigidBody k_ball{{.shape = physics::Sphere{.radius = 0.5f}}};

} // namespace

TEST_CASE("A ball falls onto the floor and its entity goes with it, smoothly at any frame rate") {
    runtime::Scene scene;
    runtime::ScenePhysics physics{*physics::World::create()};
    const ecs::Entity floor = scene.create({.translation = {0.0f, -0.5f, 0.0f}});
    const ecs::Entity ball = scene.create({.translation = {0.0f, 5.0f, 0.0f}});
    const ecs::Entity hat = scene.create({.translation = {0.0f, 1.0f, 0.0f}}, ball);
    scene.world().emplace<RigidBody>(floor, k_floor);
    scene.world().emplace<RigidBody>(ball, k_ball);
    const float frame = 1.0f / 144.0f;
    float height = 5.0f;
    float largest_fall = 0.0f;
    bool landed = false;
    for (int i = 0; i < 3 * 144; ++i) {
        REQUIRE(physics
                    .update(
                        scene, frame, [](float) {},
                        [&](float) {
                            for (const physics::ContactEvent& contact : physics.world().contacts()) {
                                landed |= physics.entity(contact.a) == ball || physics.entity(contact.b) == ball;
                            }
                        })
                    .has_value());
        scene.update();
        const float now = scene.world().get<LocalTransform>(ball).value.translation.y;
        largest_fall = std::max(largest_fall, height - now);
        height = now;
    }
    CHECK(landed);
    CHECK(height == doctest::Approx(0.5f).epsilon(0.05));
    // About 9.4 m/s at the end of the fall: 0.065 m per frame. Steps shown as they come would be 0.16 m.
    CHECK(largest_fall < 0.08f);
    CHECK(scene.world().get<runtime::WorldTransform>(hat).value().translation.y > 0.4f); // the ball may have rolled
}

TEST_CASE("A kinematic body pushes at the speed of its entity, at any frame rate") {
    for (const float frame : {1.0f / 20.0f, 1.0f / 60.0f}) { // three steps per frame, and one
        runtime::Scene scene;
        runtime::ScenePhysics physics{*physics::World::create({.gravity = {}})};
        const ecs::Entity pusher = scene.create();
        const ecs::Entity ball = scene.create({.translation = {1.5f, 0.0f, 0.0f}});
        scene.world().emplace<RigidBody>(pusher, RigidBody{{.shape = physics::Box{.half_extents = {0.5f, 0.5f, 0.5f}},
                                                            .motion = MotionType::Kinematic}});
        scene.world().emplace<RigidBody>(ball, k_ball);
        const float speed = 2.0f;
        float fastest = 0.0f;
        for (float time = 0.0f; time < 1.0f; time += frame) {
            scene.world().get<LocalTransform>(pusher).value.translation.x += speed * frame;
            REQUIRE(physics
                        .update(
                            scene, frame, [](float) {},
                            [&](float) {
                                fastest = std::max(fastest, physics.world().linear_velocity(*physics.body(pusher)).x);
                            })
                        .has_value());
        }
        CHECK(fastest == doctest::Approx(speed).epsilon(0.02)); // not three times that, then standing still
        CHECK(physics.world().linear_velocity(*physics.body(ball)).x > 0.9f * speed);
    }
}

TEST_CASE("Entities end up in exactly the same places with the job pool and without") {
    const auto fall = [](const physics::ParallelFor& parallel_for) {
        runtime::Scene scene;
        runtime::ScenePhysics physics{*physics::World::create()};
        scene.world().emplace<RigidBody>(scene.create({.translation = {0.0f, -0.5f, 0.0f}}), k_floor);
        std::vector<ecs::Entity> balls;
        for (int i = 0; i < 600; ++i) { // in heaps of ten
            const auto level = static_cast<float>(i % 10);
            balls.push_back(
                scene.create({.translation = {2.0f * static_cast<float>(i / 10 % 10) + 0.1f * level, 1.0f + level,
                                              2.0f * static_cast<float>(i / 100) + 0.05f * level}}));
            scene.world().emplace<RigidBody>(balls.back(), k_ball);
        }
        for (int frame = 0; frame < 150; ++frame) {
            REQUIRE(physics.update(scene, 1.0f / 72.0f, parallel_for).has_value());
        }
        std::vector<math::Vec3> places;
        for (const ecs::Entity ball : balls) {
            places.push_back(scene.world().get<LocalTransform>(ball).value.translation);
        }
        return places;
    };
    runtime::JobPool jobs{{.threads = 3}};
    CHECK(fall(jobs) == fall({}));
}
