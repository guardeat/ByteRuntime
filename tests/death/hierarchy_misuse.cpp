// Programmer errors against the hierarchy.

#include "cases.hpp"

#include <bytee/runtime/detail/hierarchy.hpp>

void bytee::tests::death::parent_below_child() {
    ecs::World world;
    runtime::detail::Hierarchy hierarchy;
    const ecs::Entity a = world.create<>();
    const ecs::Entity b = world.create<>();
    const ecs::Entity c = world.create<>();
    hierarchy.set_parent(b, a);
    hierarchy.set_parent(c, b);
    hierarchy.set_parent(a, c);
}

void bytee::tests::death::parent_of_itself() {
    ecs::World world;
    runtime::detail::Hierarchy hierarchy;
    const ecs::Entity entity = world.create<>();
    hierarchy.set_parent(entity, entity);
}
