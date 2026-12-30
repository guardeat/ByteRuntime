// Programmer errors against the physics connection.

#include "cases.hpp"

#include <bytee/runtime/scene_physics.hpp>

namespace bytee::tests::death {

namespace {

const runtime::RigidBody k_ball{{.shape = physics::Sphere{.radius = 0.5f}}};

} // namespace

void dynamic_body_with_parent() {
    runtime::Scene scene;
    runtime::ScenePhysics physics{*physics::World::create()};
    const ecs::Entity parent = scene.create();
    scene.world().emplace<runtime::RigidBody>(scene.create({}, parent), k_ball);
    static_cast<void>(physics.update(scene, 0.0f));
}

void body_without_transform() {
    runtime::Scene scene;
    runtime::ScenePhysics physics{*physics::World::create()};
    scene.world().emplace<runtime::RigidBody>(scene.world().create<>(), k_ball);
    static_cast<void>(physics.update(scene, 0.0f));
}

} // namespace bytee::tests::death
