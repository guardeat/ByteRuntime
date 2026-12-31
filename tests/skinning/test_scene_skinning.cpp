// Characters in a frame: their meshes follow the pose.

#include <bytee/anim/clip_builder.hpp>
#include <bytee/runtime/scene_animation.hpp>
#include <bytee/runtime/scene_render.hpp>
#include <bytee/runtime/scene_skinning.hpp>

#include <doctest/doctest.h>

#include <numbers>
#include <span>
#include <vector>

namespace anim = bytee::anim;
namespace ecs = bytee::ecs;
namespace math = bytee::math;
namespace render = bytee::render;
namespace runtime = bytee::runtime;
using runtime::Animator;
using runtime::SkinnedMesh;

namespace {

constexpr float k_quarter = std::numbers::pi_v<float> / 2.0f;
constexpr render::MeshId k_body{1, 1};
constexpr render::MeshId k_hat{2, 1};

// Hips (1 m up) -> arm (0.5 m above) -> hand (1 m to the side).
anim::Skeleton make_skeleton() {
    anim::SkeletonBuilder builder;
    builder.add({.name = "hips", .rest = {.translation = {0.0f, 1.0f, 0.0f}}})
        .add({.name = "arm", .parent = "hips", .rest = {.translation = {0.0f, 0.5f, 0.0f}}})
        .add({.name = "hand", .parent = "arm", .rest = {.translation = {1.0f, 0.0f, 0.0f}}});
    return *builder.build();
}

// The arm is raised: turned a quarter around Z.
anim::Clip make_raised(const anim::Skeleton& skeleton) {
    anim::ClipBuilder builder{skeleton, "raised"};
    builder.rotation("arm", {{0.0f, math::from_axis_angle({0, 0, 1}, k_quarter)}});
    return *builder.build();
}

ecs::Entity spawn(runtime::Scene& scene, const anim::Skeleton& skeleton, const anim::Clip& clip,
                  const math::Transform& place) {
    const ecs::Entity entity = scene.create(place);
    Animator& animator = scene.world().emplace<Animator>(entity, anim::Character{skeleton, {.halflife = 1e-4f}});
    REQUIRE(animator.character.play(clip).has_value());
    return entity;
}

} // namespace

TEST_CASE("A mesh in the rest pose stays as it was modeled") {
    const anim::Skeleton skeleton = make_skeleton();
    const runtime::Skin skin = runtime::make_skin(skeleton);
    runtime::Scene scene;
    const ecs::Entity hero = scene.create();
    scene.world().emplace<Animator>(hero, anim::Character{skeleton});
    scene.world().emplace<SkinnedMesh>(hero, SkinnedMesh{.mesh = k_body, .skin = &skin});
    render::Frame frame;
    runtime::SceneSkinning{}.add_meshes(scene, frame);
    REQUIRE(frame.skinned_objects().size() == 1);
    const std::span<const math::Mat4> joints = frame.joints(frame.skinned_objects().front());
    REQUIRE(joints.size() == 3);
    for (const math::Mat4& joint : joints) {
        CHECK(math::approx_equal(joint, math::Mat4{}, 1e-5f));
    }
}

TEST_CASE("Vertices go where their joints take them, and the mesh where its character is") {
    const anim::Skeleton skeleton = make_skeleton();
    const anim::Clip raised = make_raised(skeleton);
    const runtime::Skin skin = runtime::make_skin(skeleton);
    // As a glTF file may have it: joints in its own order, not all of them.
    const runtime::Skin hat_skin{.joints = {skin.joints[2], skin.joints[0]}};
    runtime::Scene scene;
    const ecs::Entity hero =
        spawn(scene, skeleton, raised, {.translation = {10.0f, 0.0f, 0.0f}, .scale = {2.0f, 2.0f, 2.0f}});
    scene.world().emplace<SkinnedMesh>(hero, SkinnedMesh{.mesh = k_body, .skin = &skin});
    const ecs::Entity hat = scene.create({.translation = {0.0f, 99.0f, 0.0f}}, hero); // its own place does not matter
    scene.world().emplace<SkinnedMesh>(
        hat, SkinnedMesh{.mesh = k_hat, .material = {5, 1}, .skin = &hat_skin, .tint = {0.0f, 1.0f, 0.0f, 1.0f}});
    runtime::update_animation(scene, 1.0f);
    scene.update();
    render::Frame frame;
    runtime::SceneSkinning skinning;
    skinning.add_meshes(scene, frame);
    REQUIRE(frame.skinned_objects().size() == 2);
    CHECK(frame.objects().empty());

    const bool hat_first = frame.skinned_objects()[0].object.mesh == k_hat;
    const render::SkinnedObject& body_drawn = frame.skinned_objects()[hat_first ? 1 : 0];
    const render::SkinnedObject& hat_drawn = frame.skinned_objects()[hat_first ? 0 : 1];
    CHECK(body_drawn.object.tag == runtime::to_tag(hero));
    CHECK(body_drawn.object.transform.translation == math::Vec3{10.0f, 0.0f, 0.0f});
    CHECK(body_drawn.object.transform.scale == math::Vec3{2.0f, 2.0f, 2.0f});
    CHECK(hat_drawn.object.tag == runtime::to_tag(hat));
    CHECK(hat_drawn.object.material == render::MaterialId{5, 1});
    CHECK(hat_drawn.object.tint == math::Vec4{0.0f, 1.0f, 0.0f, 1.0f});
    CHECK(hat_drawn.object.transform == body_drawn.object.transform);

    // Modeled at the hand, (1, 1.5, 0); with the arm raised it is above the shoulder.
    const auto body = frame.joints(body_drawn);
    CHECK(math::approx_equal(math::transform_point(body[2], {1.0f, 1.5f, 0.0f}), {0.0f, 2.5f, 0.0f}, 1e-3f));
    CHECK(math::approx_equal(math::transform_point(body[0], {0.0f, 1.0f, 0.0f}), {0.0f, 1.0f, 0.0f}, 1e-3f));
    const auto worn = frame.joints(hat_drawn);
    REQUIRE(worn.size() == 2);
    CHECK(worn[0] == body[2]);
    CHECK(worn[1] == body[0]);
}

TEST_CASE("Uneven scales reach the vertices exactly") {
    anim::SkeletonBuilder builder;
    builder.add({.name = "root", .rest = {.scale = {1.0f, 3.0f, 1.0f}}})
        .add({.name = "tip", .parent = "root", .rest = {.rotation = math::from_axis_angle({0, 0, 1}, 0.5f)}});
    const anim::Skeleton skeleton = *builder.build();
    const runtime::Skin skin = runtime::make_skin(skeleton);
    runtime::Scene scene;
    const ecs::Entity hero = scene.create();
    scene.world().emplace<Animator>(hero, anim::Character{skeleton});
    scene.world().emplace<SkinnedMesh>(hero, SkinnedMesh{.mesh = k_body, .skin = &skin});
    render::Frame frame;
    runtime::SceneSkinning{}.add_meshes(scene, frame);
    for (const math::Mat4& joint : frame.joints(frame.skinned_objects().front())) {
        CHECK(math::approx_equal(joint, math::Mat4{}, 1e-5f));
    }
}
