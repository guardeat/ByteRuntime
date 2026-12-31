#include "robot.hpp"

#include "must.hpp"

#include <bytee/anim/clip_builder.hpp>
#include <bytee/anim/motion.hpp>
#include <bytee/anim/pose.hpp>

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace yard {

namespace {

// A box of the body, hanging on one joint.
struct Part {
    std::string_view joint;
    math::Vec3 center; // from the joint
    math::Vec3 half_size;
};

constexpr std::array k_parts{
    Part{"hips", {0.0f, 0.30f, 0.0f}, {0.24f, 0.28f, 0.15f}},
    Part{"head", {0.0f, 0.18f, 0.0f}, {0.19f, 0.15f, 0.17f}},
    Part{"left_arm", {0.0f, -0.25f, 0.0f}, {0.07f, 0.30f, 0.08f}},
    Part{"right_arm", {0.0f, -0.25f, 0.0f}, {0.07f, 0.30f, 0.08f}},
    Part{"left_leg", {0.0f, -0.35f, 0.0f}, {0.09f, 0.35f, 0.10f}},
    Part{"right_leg", {0.0f, -0.35f, 0.0f}, {0.09f, 0.35f, 0.10f}},
};

anim::Skeleton make_skeleton() {
    anim::SkeletonBuilder joints;
    joints.add({.name = "hips", .rest = {.translation = {0.0f, 0.70f, 0.0f}}})
        .add({.name = "head", .parent = "hips", .rest = {.translation = {0.0f, 0.60f, 0.0f}}})
        .add({.name = "left_arm", .parent = "hips", .rest = {.translation = {0.32f, 0.50f, 0.0f}}})
        .add({.name = "right_arm", .parent = "hips", .rest = {.translation = {-0.32f, 0.50f, 0.0f}}})
        .add({.name = "right_hand", .parent = "right_arm", .rest = {.translation = {0.0f, -0.55f, 0.0f}}})
        .add({.name = "left_leg", .parent = "hips", .rest = {.translation = {0.12f, 0.0f, 0.0f}}})
        .add({.name = "right_leg", .parent = "hips", .rest = {.translation = {-0.12f, 0.0f, 0.0f}}});
    return must(joints.build());
}

// There and back: forward for positive angles.
void swing(anim::ClipBuilder& clip, std::string_view joint, float angle, float seconds) {
    const math::Quat forward = math::from_axis_angle(math::axis::x, -angle);
    const math::Quat back = math::from_axis_angle(math::axis::x, angle);
    clip.rotation(joint, {{0.0f, forward}, {0.5f * seconds, back}, {seconds, forward}});
}

anim::Clip make_idle(const anim::Skeleton& skeleton) {
    anim::ClipBuilder clip{skeleton, "idle"};
    swing(clip, "left_arm", 0.06f, 3.0f);
    swing(clip, "right_arm", -0.06f, 3.0f);
    clip.rotation("head", {{0.0f, math::from_axis_angle(math::axis::y, -0.25f)},
                           {1.5f, math::from_axis_angle(math::axis::y, 0.25f)},
                           {3.0f, math::from_axis_angle(math::axis::y, -0.25f)}});
    return must(clip.build());
}

anim::Clip make_walk(const anim::Skeleton& skeleton) {
    constexpr float k_seconds = 0.6f;
    anim::ClipBuilder clip{skeleton, "walk"};
    swing(clip, "left_leg", 0.7f, k_seconds);
    swing(clip, "right_leg", -0.7f, k_seconds);
    swing(clip, "left_arm", -0.6f, k_seconds);
    swing(clip, "right_arm", 0.6f, k_seconds);
    return must(clip.build());
}

anim::Clip make_cheer(const anim::Skeleton& skeleton) {
    constexpr float k_seconds = 0.5f;
    anim::ClipBuilder clip{skeleton, "cheer"};
    const auto raised = [](float angle) { return math::from_axis_angle(math::axis::z, angle); };
    clip.rotation("left_arm", {{0.0f, raised(2.4f)}, {0.5f * k_seconds, raised(3.0f)}, {k_seconds, raised(2.4f)}})
        .rotation("right_arm", {{0.0f, raised(-2.4f)}, {0.5f * k_seconds, raised(-3.0f)}, {k_seconds, raised(-2.4f)}})
        .translation(
            "hips",
            {{0.0f, {0.0f, 0.70f, 0.0f}}, {0.5f * k_seconds, {0.0f, 1.00f, 0.0f}}, {k_seconds, {0.0f, 0.70f, 0.0f}}});
    return must(clip.build());
}

anim::Program make_move(const anim::Skeleton& skeleton, const anim::Clip& idle, const anim::Clip& walk) {
    anim::MotionBuilder motions{skeleton};
    const anim::ParamId speed = motions.param("speed");
    return must(
        motions.compile(motions.blend_space(speed, {{0.0f, motions.clip(idle)}, {k_walk_speed, motions.clip(walk)}})));
}

} // namespace

RobotKind::RobotKind()
    : skeleton(make_skeleton())
    , idle(make_idle(skeleton))
    , walk(make_walk(skeleton))
    , cheer(make_cheer(skeleton))
    , move(make_move(skeleton, idle, walk))
    , skin(runtime::make_skin(skeleton)) {}

render::MeshData make_robot_mesh() {
    const anim::Skeleton skeleton = make_skeleton();
    std::vector<math::Transform> rest(skeleton.joint_count());
    anim::to_model(skeleton, anim::Pose{skeleton}, rest);
    render::MeshData robot;
    for (const Part& part : k_parts) {
        const anim::JointIndex joint = *skeleton.find_joint(part.joint);
        const render::MeshData box = render::make_box(part.half_size);
        const auto first = static_cast<std::uint32_t>(robot.vertices.size());
        for (render::Vertex vertex : box.vertices) {
            vertex.position += rest[joint].translation + part.center;
            robot.vertices.push_back(vertex);
            robot.skin.push_back({.joints = {joint}, .weights = {1.0f}});
        }
        for (const std::uint32_t index : box.indices) {
            robot.indices.push_back(first + index);
        }
    }
    return robot;
}

} // namespace yard
