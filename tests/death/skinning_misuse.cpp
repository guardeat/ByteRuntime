// Programmer errors against skinned meshes.

#include "cases.hpp"

#include <bytee/runtime/scene_animation.hpp>
#include <bytee/runtime/scene_skinning.hpp>

namespace bytee::tests::death {

namespace {

anim::Skeleton make_skeleton() {
    anim::SkeletonBuilder joints;
    joints.add({.name = "root"});
    return *joints.build();
}

void draw_character(const runtime::Skin* skin) {
    const anim::Skeleton skeleton = make_skeleton();
    runtime::Scene scene;
    const ecs::Entity hero = scene.create();
    scene.world().emplace<runtime::Animator>(hero, anim::Character{skeleton});
    scene.world().emplace<runtime::SkinnedMesh>(hero, runtime::SkinnedMesh{.skin = skin});
    render::Frame frame;
    runtime::SceneSkinning{}.add_meshes(scene, frame);
}

} // namespace

void skinned_mesh_without_character() {
    const runtime::Skin skin;
    runtime::Scene scene;
    const ecs::Entity stone = scene.create();
    scene.world().emplace<runtime::SkinnedMesh>(scene.create({}, stone), runtime::SkinnedMesh{.skin = &skin});
    render::Frame frame;
    runtime::SceneSkinning{}.add_meshes(scene, frame);
}

void skinned_mesh_without_skin() {
    draw_character(nullptr);
}

void skin_of_another_skeleton() {
    const runtime::Skin skin{.joints = {{.joint = 1}}};
    draw_character(&skin);
}

} // namespace bytee::tests::death
