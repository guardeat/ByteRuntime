#pragma once

// What a scene looks like, as a frame ByteRender draws (docs/architecture.md §8).
//
//   level.world().emplace<runtime::MeshInstance>(crate, box, wood); // ids from render::Assets
//
//   // every frame, after scene.update():
//   frame.clear();
//   frame.sun = render::Sun{};
//   runtime::add_meshes(level, frame);
//   renderer.draw(graph, frame, {.camera = camera, .target = window});
//
// The frame is a copy of what is seen: once it is filled, the scene may change while another thread draws the frame.

#include <bytee/ecs/entity.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/frame.hpp>
#include <bytee/render/ids.hpp>
#include <bytee/runtime/scene.hpp>

#include <cstdint>
#include <optional>

namespace bytee::runtime {

// Component: this mesh is seen where the entity is. Removing it hides the entity. Prefabs can have it.
struct MeshInstance {
    render::MeshId mesh;
    render::MaterialId material;             // none: plain grey
    math::Vec4 tint{1.0f, 1.0f, 1.0f, 1.0f}; // multiplies the material's color; linear, 0 to 1
};

// Adds every MeshInstance at its entity's world transform, as of the last scene.update(). An entity with a MeshInstance
// has a place (asserted). Skinned meshes: scene_skinning.hpp.
void add_meshes(const Scene& scene, render::Frame& frame);

// Everything added to a frame carries its entity as the tag, so that ByteRender's answers can be read:
//   render::explain(assets, frame, camera, picture, runtime::to_tag(crate));      // why is it not visible?
//   runtime::entity_of(renderer.report().problems.front().first_tag);             // which entity has the problem?
[[nodiscard]] constexpr std::uint64_t to_tag(ecs::Entity entity) noexcept {
    return (std::uint64_t{entity.generation} << 32u) | entity.index;
}
// None for 0, the tag of what has none.
[[nodiscard]] constexpr std::optional<ecs::Entity> entity_of(std::uint64_t tag) noexcept {
    if (tag == 0) {
        return std::nullopt;
    }
    return ecs::Entity{.index = static_cast<std::uint32_t>(tag), .generation = static_cast<std::uint32_t>(tag >> 32u)};
}

} // namespace bytee::runtime
