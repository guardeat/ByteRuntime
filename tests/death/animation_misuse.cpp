// Programmer errors against the animation connection.

#include "cases.hpp"

#include <bytee/runtime/scene_animation.hpp>

namespace bytee::tests::death {

void attached_to_no_character() {
    runtime::Scene scene;
    const ecs::Entity stone = scene.create();
    scene.world().emplace<runtime::JointAttachment>(scene.create({}, stone));
    runtime::update_animation(scene, 0.1f);
}

} // namespace bytee::tests::death
