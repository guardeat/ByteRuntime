// Programmer errors against the scene.

#include "cases.hpp"

#include <bytee/runtime/scene.hpp>

namespace bytee::tests::death {

void destroy_twice() {
    runtime::Scene scene;
    const ecs::Entity entity = scene.create();
    scene.destroy(entity);
    scene.destroy(entity);
}

void parent_without_transform() {
    runtime::Scene scene;
    const ecs::Entity score = scene.world().create<>();
    const ecs::Entity entity = scene.create();
    scene.set_parent(score, entity);
}

void parent_with_zero_scale() {
    runtime::Scene scene;
    const ecs::Entity flat = scene.create({.scale = {1.0f, 0.0f, 1.0f}});
    scene.set_parent(scene.create(), flat);
}

void parent_below_child() {
    runtime::Scene scene;
    const ecs::Entity a = scene.create();
    const ecs::Entity b = scene.create({}, a);
    const ecs::Entity c = scene.create({}, b);
    scene.set_parent(a, c);
}

void parent_of_itself() {
    runtime::Scene scene;
    const ecs::Entity entity = scene.create();
    scene.set_parent(entity, entity);
}

} // namespace bytee::tests::death
