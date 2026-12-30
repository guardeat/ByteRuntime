// What a frame of the connections allocates: ByteECS's queries, and nothing else.

#include "allocation/allocation_counter.hpp"

#include <bytee/anim/clip_builder.hpp>
#include <bytee/runtime/scene_animation.hpp>
#include <bytee/runtime/scene_physics.hpp>

#include <doctest/doctest.h>

#include <cstddef>

namespace anim = bytee::anim;
namespace ecs = bytee::ecs;
namespace physics = bytee::physics;
namespace runtime = bytee::runtime;
using bytee::tests::allocations_of;
using runtime::LocalTransform;

namespace {

// MSVC's debug library allocates for its iterator checks where the same code allocates nothing in release: there the
// numbers say nothing about ours.
#if defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL > 0
constexpr bool k_checked_iterators = true;
#else
constexpr bool k_checked_iterators = false;
#endif

} // namespace

TEST_CASE("A frame of physics allocates only what one query does") {
    runtime::Scene scene;
    runtime::ScenePhysics physics{*physics::World::create()};
    for (int i = 0; i < 100; ++i) {
        const auto motion = i % 2 == 0 ? physics::MotionType::Dynamic : physics::MotionType::Kinematic;
        scene.world().emplace<runtime::RigidBody>(
            scene.create(), runtime::RigidBody{{.shape = physics::Sphere{.radius = 0.5f}, .motion = motion}});
    }
    REQUIRE(physics.update(scene, 0.1f).has_value());
    const std::size_t query = allocations_of([&] {
        scene.world().each<const ecs::Entity, const runtime::RigidBody>([](ecs::Entity, const runtime::RigidBody&) {});
    });
    CHECK(allocations_of([&] { static_cast<void>(physics.update(scene, 0.1f)); }) == query);
}

TEST_CASE("A frame of animation allocates only what its two queries do" * doctest::skip(k_checked_iterators)) {
    anim::SkeletonBuilder joints;
    joints.add({.name = "root"});
    const anim::Skeleton skeleton = *joints.build();
    anim::ClipBuilder keys{skeleton, "slide"};
    keys.translation("root", {{0.0f, {}}, {1.0f, {0.0f, 0.0f, 1.0f}}});
    const anim::Clip slide = *keys.build();
    runtime::Scene scene;
    for (int i = 0; i < 20; ++i) {
        const ecs::Entity hero = scene.create();
        auto& animator =
            scene.world().emplace<runtime::Animator>(hero, anim::Character{skeleton, {.root_motion_joint = "root"}});
        REQUIRE(animator.character.play(slide).has_value());
        scene.world().emplace<runtime::JointAttachment>(scene.create({}, hero));
    }
    runtime::update_animation(scene, 0.1f);
    const std::size_t queries = allocations_of([&] {
        scene.world().each<runtime::Animator, LocalTransform>([](runtime::Animator&, LocalTransform&) {});
        scene.world().each<const ecs::Entity, const runtime::JointAttachment, LocalTransform>(
            [](ecs::Entity, const runtime::JointAttachment&, LocalTransform&) {});
    });
    CHECK(allocations_of([&] { runtime::update_animation(scene, 0.1f); }) == queries);
}
