#pragma once

// The robot everyone in the yard is: its skeleton, how it moves, and its mesh, all made in code.

#include <bytee/anim/clip.hpp>
#include <bytee/anim/program.hpp>
#include <bytee/anim/skeleton.hpp>
#include <bytee/render/mesh.hpp>
#include <bytee/runtime/scene_skinning.hpp>

namespace yard {

namespace anim = bytee::anim;
namespace math = bytee::math;
namespace render = bytee::render;
namespace runtime = bytee::runtime;

inline constexpr float k_robot_height = 1.6f; // it stands on its origin and faces +Z
inline constexpr float k_walk_speed = 4.0f;   // m/s at which walking looks right

// Shared by all robots. Clips, programs and characters point into it: it stays where it is.
struct RobotKind {
    anim::Skeleton skeleton;
    anim::Clip idle;
    anim::Clip walk;
    anim::Clip cheer;
    anim::Program move; // idle to walk, by the parameter "speed" (m/s)
    runtime::Skin skin;

    RobotKind();
    RobotKind(const RobotKind&) = delete;
    RobotKind& operator=(const RobotKind&) = delete;
};

[[nodiscard]] render::MeshData make_robot_mesh();

} // namespace yard
