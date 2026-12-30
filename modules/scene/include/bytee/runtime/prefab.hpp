#pragma once

// Prefab: something to make many of, built once with the same functions as a scene.
//
//   runtime::Prefab tank;
//   tank.scene.world().emplace<Health>(tank.root, 100);
//   const ecs::Entity turret = tank.scene.create({.translation = {0.0f, 1.2f, 0.0f}}, tank.root);
//
//   const runtime::Result<ecs::Entity> enemy = level.instantiate(tank, {.translation = {9.0f, 0.0f, 0.0f}});
//
// Instances are ordinary entities without a link back: changing the prefab changes later instances only.

#include <bytee/ecs/entity.hpp>
#include <bytee/runtime/scene.hpp>

namespace bytee::runtime {

struct Prefab {
    Scene scene;
    ecs::Entity root = scene.create(); // it and what is below it make an instance; other entities do not
};

} // namespace bytee::runtime
