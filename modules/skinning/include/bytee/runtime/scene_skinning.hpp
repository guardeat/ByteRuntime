#pragma once

// Meshes that follow the poses of animated characters (docs/architecture.md §8).
//
//   const runtime::Skin skin = runtime::make_skin(skeleton);      // shared by every character with this mesh
//   level.world().emplace<runtime::Animator>(hero, anim::Character{skeleton});
//   level.world().emplace<runtime::SkinnedMesh>(hero, body, leather, &skin);
//
//   runtime::SceneSkinning skinning;                              // kept: its memory is reused
//   // every frame, after update_animation() and scene.update():
//   runtime::add_meshes(level, frame);
//   skinning.add_meshes(level, frame);

#include <bytee/anim/pose.hpp>
#include <bytee/anim/skeleton.hpp>
#include <bytee/math/mat.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/frame.hpp>
#include <bytee/render/ids.hpp>
#include <bytee/runtime/scene.hpp>

#include <vector>

namespace bytee::runtime {

// A joint of a mesh's skin.
struct SkinJoint {
    anim::JointIndex joint = 0; // which joint of the skeleton it is
    math::Mat4 inverse_bind;    // from the mesh as it was modeled into that joint's own space
};

// How a mesh hangs on a skeleton: what render::SkinVertex::joints count, in that order. From a glTF file: the joints
// and inverse bind matrices of its anim::GltfSkin.
struct Skin {
    std::vector<SkinJoint> joints;
};

// For a mesh modeled around `skeleton` in its rest pose, whose vertices name the skeleton's own joints.
[[nodiscard]] Skin make_skin(const anim::Skeleton& skeleton);

// Component of an entity with an Animator, or of a child of one (asserted): the character wears this mesh. A character
// of several meshes has a child for each; their own places do not matter, the mesh is where the character is.
struct SkinnedMesh {
    render::MeshId mesh;
    render::MaterialId material;             // none: plain grey
    const Skin* skin = nullptr;              // not null (asserted); outlives the component
    math::Vec4 tint{1.0f, 1.0f, 1.0f, 1.0f}; // multiplies the material's color; linear, 0 to 1
};

class SceneSkinning {
private:
    std::vector<math::Mat4> model_;  // buffer: the character's joints in model space
    std::vector<math::Mat4> joints_; // buffer: what the frame gets, in the skin's order

public:
    // Adds every SkinnedMesh in its character's current pose, at the character's world transform, as of the last
    // scene.update(). The tag is the SkinnedMesh's entity (to_tag()).
    void add_meshes(const Scene& scene, render::Frame& frame);

private:
    void compute_joints(const anim::Skeleton& skeleton, const anim::Pose& pose, const Skin& skin);
};

} // namespace bytee::runtime
