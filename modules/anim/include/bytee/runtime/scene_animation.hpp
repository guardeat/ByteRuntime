#pragma once

// Animated characters as entities, and entities held by their joints (docs/architecture.md §8).
//
//   const ecs::Entity hero = level.create({.translation = {2.0f, 0.0f, 0.0f}});
//   auto& animator = level.world().emplace<runtime::Animator>(hero, anim::Character{skeleton, options});
//   if (auto playing = animator.character.play(walk); !playing) { ... }
//
//   const ecs::Entity sword = level.create({}, hero);
//   level.world().emplace<runtime::JointAttachment>(sword, *skeleton.find_joint("right_hand"));
//
//   // every frame:
//   runtime::update_animation(level, seconds); // or (level, seconds, jobs): characters on several threads
//   level.update();                            // the hero has walked on, the sword is in the hand
//
// The model stands at its entity: a joint's place in the world is the entity's world transform * the joint in model
// space. A model in centimeters is an entity with scale 0.01.

#include <bytee/anim/character.hpp>
#include <bytee/anim/skeleton.hpp>
#include <bytee/ecs/parallel.hpp>
#include <bytee/math/transform.hpp>
#include <bytee/runtime/scene.hpp>
#include <bytee/runtime/transform.hpp>

#include <cstddef>

namespace bytee::runtime {

// Component: the entity is this character. Its skeleton and programs must outlive it. It cannot be copied (neither can
// prefabs with it): a character's state is its own.
struct Animator {
    anim::Character character;
    // Whether the motion the character takes out of its pose (CharacterOptions::extract_root_motion) moves the entity.
    // Off when something else moves it: a dynamic body, or a physics character given that speed.
    bool moves_entity = true;
};

// Component of a child of an entity with an Animator (asserted): it is held by the joint. Its LocalTransform is written
// by update_animation().
struct JointAttachment {
    anim::JointIndex joint = 0;
    math::Transform offset; // relative to the joint
};

// `joint` of `pose` in model space, for a single joint; for all of them: anim::to_model().
[[nodiscard]] math::Transform joint_transform(const anim::Skeleton& skeleton, const anim::Pose& pose,
                                              anim::JointIndex joint);

namespace detail {
void update_animator(Animator& animator, LocalTransform& local, float seconds);
void place_attachments(Scene& scene);
} // namespace detail

// Once per frame, before scene.update(): advances every character by `seconds`, moves its entity, and places what its
// joints hold.
void update_animation(Scene& scene, float seconds);

// The same with the characters on several threads. Characters may share skeletons, clips and programs.
template <ecs::ParallelLoops Jobs_>
void update_animation(Scene& scene, float seconds, Jobs_& jobs) {
    constexpr std::size_t k_range = 4; // a character is some microseconds of work
    scene.world().parallel_each<Animator, LocalTransform>(
        jobs, k_range,
        [seconds](Animator& animator, LocalTransform& local) { detail::update_animator(animator, local, seconds); });
    detail::place_attachments(scene);
}

} // namespace bytee::runtime
