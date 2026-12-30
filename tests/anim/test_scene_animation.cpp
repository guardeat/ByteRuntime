// Characters as entities: root motion moves them, joints hold things, threads change nothing.

#include <bytee/anim/clip_builder.hpp>
#include <bytee/runtime/job_pool.hpp>
#include <bytee/runtime/scene_animation.hpp>

#include <doctest/doctest.h>

#include <numbers>
#include <vector>

namespace anim = bytee::anim;
namespace ecs = bytee::ecs;
namespace math = bytee::math;
namespace runtime = bytee::runtime;
using runtime::Animator;
using runtime::JointAttachment;
using runtime::LocalTransform;
using runtime::WorldTransform;

namespace {

constexpr float k_quarter = std::numbers::pi_v<float> / 2.0f;

// Hips -> arm -> hand. The clip walks 2 m/s along +Z while the arm turns a quarter around Z in its second.
struct Walker {
    anim::Skeleton skeleton;
    anim::Clip walk;

    Walker()
        : skeleton(make_skeleton())
        , walk(make_walk(skeleton)) {}

    static anim::Skeleton make_skeleton() {
        anim::SkeletonBuilder builder;
        builder.add({.name = "hips", .rest = {.translation = {0.0f, 1.0f, 0.0f}}})
            .add({.name = "arm", .parent = "hips", .rest = {.translation = {0.0f, 0.5f, 0.0f}}})
            .add({.name = "hand", .parent = "arm", .rest = {.translation = {1.0f, 0.0f, 0.0f}}});
        return *builder.build();
    }
    static anim::Clip make_walk(const anim::Skeleton& skeleton) {
        anim::ClipBuilder builder{skeleton, "walk"};
        builder.translation("hips", {{0.0f, math::Vec3{0, 1, 0}}, {1.0f, math::Vec3{0, 1, 2}}})
            .rotation("arm", {{0.0f, math::Quat{}}, {1.0f, math::from_axis_angle({0, 0, 1}, k_quarter)}});
        return *builder.build();
    }

    ecs::Entity spawn(runtime::Scene& scene, const math::Transform& place = {}) const {
        const ecs::Entity entity = scene.create(place);
        Animator& animator =
            scene.world().emplace<Animator>(entity, anim::Character{skeleton, {.root_motion_joint = "hips"}});
        REQUIRE(animator.character.play(walk).has_value());
        return entity;
    }
    [[nodiscard]] anim::JointIndex joint(const char* name) const { return *skeleton.find_joint(name); }
};

} // namespace

TEST_CASE("Root motion moves the entity where it faces, at its scale") {
    const Walker walker;
    runtime::Scene scene;
    const ecs::Entity straight = walker.spawn(scene);
    // Turned a quarter to the left (+Z becomes +X) and half as large.
    const ecs::Entity turned = walker.spawn(scene, {.translation = {0.0f, 3.0f, 0.0f},
                                                    .rotation = math::from_axis_angle({0, 1, 0}, k_quarter),
                                                    .scale = {0.5f, 0.5f, 0.5f}});
    const ecs::Entity still = walker.spawn(scene);
    scene.world().get<Animator>(still).moves_entity = false;
    for (int i = 0; i < 6; ++i) { // 1.5 s: over the loop's seam
        runtime::update_animation(scene, 0.25f);
    }
    const auto place = [&](ecs::Entity entity) { return scene.world().get<LocalTransform>(entity).value.translation; };
    CHECK(math::approx_equal(place(straight), {0.0f, 0.0f, 3.0f}, 1e-3f));
    CHECK(math::approx_equal(place(turned), {1.5f, 3.0f, 0.0f}, 1e-3f));
    CHECK(place(still) == math::Vec3{});
}

TEST_CASE("Joints hold what is attached to them, and what is below that") {
    const Walker walker;
    runtime::Scene scene;
    const ecs::Entity hero = walker.spawn(scene, {.translation = {10.0f, 0.0f, 0.0f}});
    const ecs::Entity sword = scene.create({}, hero);
    const ecs::Entity gem = scene.create({.translation = {0.0f, 1.0f, 0.0f}}, sword);
    scene.world().emplace<JointAttachment>(sword, walker.joint("hand"), math::Transform{.translation = {1, 0, 0}});
    runtime::update_animation(scene, 0.5f);
    scene.world().get<Animator>(hero).character.set_playback_rate(0.0f);
    runtime::update_animation(scene, 0.0f);
    scene.update();
    // Half-way: the arm at 45 degrees from the shoulder (1.5 m up), the sword's middle 2 m along it, 1 m walked.
    const float along = 2.0f * std::numbers::sqrt2_v<float> / 2.0f;
    const auto place = [&](ecs::Entity entity) {
        return scene.world().get<WorldTransform>(entity).value().translation;
    };
    CHECK(math::approx_equal(place(sword), {10.0f + along, 1.5f + along, 1.0f}, 1e-3f));
    CHECK(math::approx_equal(place(gem), {10.0f + along / 2.0f, 1.5f + 1.5f * along, 1.0f}, 1e-3f));

    // Dropped: it stays there while the character goes on.
    scene.clear_parent(sword);
    scene.world().get<Animator>(hero).character.set_playback_rate(1.0f);
    const math::Vec3 dropped = place(sword);
    runtime::update_animation(scene, 0.25f);
    scene.update();
    CHECK(math::approx_equal(place(sword), dropped, 1e-4f));
}

TEST_CASE("joint_transform agrees with to_model for every joint") {
    const Walker walker;
    anim::Pose pose{walker.skeleton};
    pose.set_local(0, {{1, 2, 3}, math::from_axis_angle({0, 1, 0}, 0.3f), {2, 1, 1}});
    pose.set_local(1, {{0, 1, 0}, math::from_axis_angle({1, 0, 0}, 0.7f), {1, 3, 1}});
    std::vector<math::Transform> model(walker.skeleton.joint_count());
    anim::to_model(walker.skeleton, pose, model);
    for (anim::JointIndex joint = 0; joint < model.size(); ++joint) {
        CHECK(runtime::joint_transform(walker.skeleton, pose, joint) == model[joint]);
    }
}

TEST_CASE("Characters on several threads end up exactly where they do on one") {
    const Walker walker;
    runtime::Scene alone;
    runtime::Scene shared;
    runtime::JobPool jobs{{.threads = 3}};
    std::vector<ecs::Entity> entities;
    for (int i = 0; i < 40; ++i) {
        const math::Transform place{.rotation = math::from_axis_angle({0, 1, 0}, 0.1f * static_cast<float>(i))};
        entities.push_back(walker.spawn(alone, place));
        REQUIRE(walker.spawn(shared, place) == entities.back());
    }
    for (int frame = 0; frame < 30; ++frame) {
        runtime::update_animation(alone, 0.05f);
        runtime::update_animation(shared, 0.05f, jobs);
    }
    for (const ecs::Entity entity : entities) {
        REQUIRE(alone.world().get<LocalTransform>(entity).value == shared.world().get<LocalTransform>(entity).value);
    }
}
