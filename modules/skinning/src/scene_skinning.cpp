#include <bytee/runtime/config.hpp>
#include <bytee/runtime/scene_animation.hpp>
#include <bytee/runtime/scene_render.hpp>
#include <bytee/runtime/scene_skinning.hpp>

#include <optional>

namespace bytee::runtime {

namespace {

// The entity whose Animator poses the mesh of `entity`: itself, or its parent.
std::optional<ecs::Entity> find_character(const Scene& scene, ecs::Entity entity) {
    if (scene.world().has<Animator>(entity)) {
        return entity;
    }
    const std::optional<ecs::Entity> parent = scene.parent(entity);
    return parent && scene.world().has<Animator>(*parent) ? parent : std::nullopt;
}

} // namespace

Skin make_skin(const anim::Skeleton& skeleton) {
    std::vector<math::Mat4> rest(skeleton.joint_count());
    anim::to_model_matrices(skeleton, anim::Pose{skeleton}, rest);
    Skin skin;
    skin.joints.reserve(rest.size());
    for (const math::Mat4& joint : rest) {
        skin.joints.push_back(
            {.joint = static_cast<anim::JointIndex>(skin.joints.size()), .inverse_bind = math::inverse(joint)});
    }
    return skin;
}

void SceneSkinning::add_meshes(const Scene& scene, render::Frame& frame) {
    scene.world().each<const ecs::Entity, const SkinnedMesh>([&](ecs::Entity entity, const SkinnedMesh& mesh) {
        const std::optional<ecs::Entity> character = find_character(scene, entity);
        BYTEE_RUNTIME_ASSERT(character.has_value(), "skinned mesh: neither entity {} nor its parent has an Animator",
                             entity.index);
        BYTEE_RUNTIME_ASSERT(mesh.skin != nullptr, "skinned mesh: entity {} has no skin", entity.index);
        const anim::Character& animated = scene.world().get<Animator>(*character).character;
        compute_joints(animated.skeleton(), animated.pose(), *mesh.skin);
        frame.add({.mesh = mesh.mesh,
                   .material = mesh.material,
                   .transform = scene.world().get<WorldTransform>(*character).value(),
                   .tint = mesh.tint,
                   .tag = to_tag(entity)},
                  joints_);
    });
}

void SceneSkinning::compute_joints(const anim::Skeleton& skeleton, const anim::Pose& pose, const Skin& skin) {
    model_.resize(skeleton.joint_count());
    anim::to_model_matrices(skeleton, pose, model_);
    joints_.clear();
    for (const SkinJoint& joint : skin.joints) {
        BYTEE_RUNTIME_ASSERT(joint.joint < model_.size(), "skinned mesh: its skin has joint {}, the skeleton only {}",
                             joint.joint, model_.size());
        joints_.push_back(model_[joint.joint] * joint.inverse_bind);
    }
}

} // namespace bytee::runtime
