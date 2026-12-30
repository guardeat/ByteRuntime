#include <bytee/runtime/config.hpp>
#include <bytee/runtime/scene_animation.hpp>

#include <optional>

namespace bytee::runtime {

math::Transform joint_transform(const anim::Skeleton& skeleton, const anim::Pose& pose, anim::JointIndex joint) {
    const anim::JointIndex parent = skeleton.parent(joint);
    // From the root down, as anim::to_model() does: with uneven scales the order of multiplying matters.
    return parent == anim::k_no_parent ? pose.local(joint)
                                       : joint_transform(skeleton, pose, parent) * pose.local(joint);
}

void detail::update_animator(Animator& animator, LocalTransform& local, float seconds) {
    animator.character.update(seconds);
    if (animator.moves_entity) {
        local.value.translation += math::transform_vector(local.value, animator.character.extracted_motion());
    }
}

void detail::place_attachments(Scene& scene) {
    scene.world().each<const ecs::Entity, const JointAttachment, LocalTransform>(
        [&scene](ecs::Entity entity, const JointAttachment& attachment, LocalTransform& local) {
            const std::optional<ecs::Entity> parent = scene.parent(entity);
            if (!parent) {
                return; // dropped, or its character is gone: it stays where it is
            }
            const Animator* animator = scene.world().try_get<Animator>(*parent);
            BYTEE_RUNTIME_ASSERT(animator != nullptr, "attachment: the parent of entity {} has no Animator",
                                 entity.index);
            const anim::Character& character = animator->character;
            local.value = joint_transform(character.skeleton(), character.pose(), attachment.joint) * attachment.offset;
        });
}

void update_animation(Scene& scene, float seconds) {
    scene.world().each<Animator, LocalTransform>(
        [seconds](Animator& animator, LocalTransform& local) { detail::update_animator(animator, local, seconds); });
    detail::place_attachments(scene);
}

} // namespace bytee::runtime
