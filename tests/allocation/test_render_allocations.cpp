// Filling a frame allocates the short lists of ByteECS's queries, however much there is to see.

#include "allocation/allocation_counter.hpp"

#include <bytee/runtime/scene_animation.hpp>
#include <bytee/runtime/scene_render.hpp>
#include <bytee/runtime/scene_skinning.hpp>

#include <doctest/doctest.h>

#include <cstddef>

namespace anim = bytee::anim;
namespace ecs = bytee::ecs;
namespace render = bytee::render;
namespace runtime = bytee::runtime;
using bytee::tests::allocations_of;

namespace {

anim::Skeleton make_skeleton() {
    anim::SkeletonBuilder joints;
    joints.add({.name = "root"}).add({.name = "tip", .parent = "root"});
    return *joints.build();
}

// Of the second frame: the first makes the buffers grow.
std::size_t allocations_of_a_frame(int characters, int crates) {
    const anim::Skeleton skeleton = make_skeleton();
    const runtime::Skin skin = runtime::make_skin(skeleton);
    runtime::Scene scene;
    for (int i = 0; i < crates; ++i) {
        scene.world().emplace<runtime::MeshInstance>(scene.create());
    }
    for (int i = 0; i < characters; ++i) {
        const ecs::Entity hero = scene.create();
        scene.world().emplace<runtime::Animator>(hero, anim::Character{skeleton});
        scene.world().emplace<runtime::SkinnedMesh>(hero, runtime::SkinnedMesh{.skin = &skin});
    }
    render::Frame frame;
    runtime::SceneSkinning skinning;
    const auto fill = [&] {
        frame.clear();
        runtime::add_meshes(scene, frame);
        skinning.add_meshes(scene, frame);
    };
    fill();
    return allocations_of(fill);
}

} // namespace

TEST_CASE("Filling a frame allocates the same for one object as for a thousand") {
    CHECK(allocations_of_a_frame(100, 1000) == allocations_of_a_frame(1, 1));
}
