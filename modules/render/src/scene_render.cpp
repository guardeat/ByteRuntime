#include <bytee/runtime/config.hpp>
#include <bytee/runtime/scene_render.hpp>
#include <bytee/runtime/transform.hpp>

namespace bytee::runtime {

void add_meshes(const Scene& scene, render::Frame& frame) {
    BYTEE_RUNTIME_ASSERT(scene.world().query<const MeshInstance>().without<WorldTransform>().empty(),
                         "add_meshes: an entity has a MeshInstance but no transforms");
    scene.world().each<const ecs::Entity, const MeshInstance, const WorldTransform>(
        [&frame](ecs::Entity entity, const MeshInstance& instance, const WorldTransform& world) {
            frame.add({.mesh = instance.mesh,
                       .material = instance.material,
                       .transform = world.value(),
                       .tint = instance.tint,
                       .tag = to_tag(entity)});
        });
}

} // namespace bytee::runtime
