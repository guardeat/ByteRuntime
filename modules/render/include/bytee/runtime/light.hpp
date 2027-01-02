#pragma once

// Lights as components (docs/architecture.md §8).
//
//   level.world().emplace<runtime::PointLight>(lantern, runtime::PointLight{.color = {1.0f, 0.7f, 0.4f}, .range
//   = 6.0f});
//
//   // every frame, after scene.update():
//   runtime::add_lights(level, frame);
//
// A light shines from its entity, wherever its parents or a JointAttachment take it. The entity's scale does not change
// the light. What intensity and range mean, and how many lights a picture can have: bytee/render/lights.hpp. The sun
// and the sky are not things in a scene: set them on the frame.

#include <bytee/math/vec.hpp>
#include <bytee/render/frame.hpp>
#include <bytee/runtime/scene.hpp>

namespace bytee::runtime {

// Component: shines in every direction. Prefabs can have it.
struct PointLight {
    math::Vec3 color{1.0f, 1.0f, 1.0f}; // linear
    float intensity = 1.0f;
    float range = 10.0f;
};

// Component: shines along the entity's -Z, the way a camera looks. Prefabs can have it.
struct SpotLight {
    math::Vec3 color{1.0f, 1.0f, 1.0f}; // linear
    float intensity = 1.0f;
    float range = 10.0f;
    float inner_angle = 0.3f; // radians from the direction: full light within
    float outer_angle = 0.5f; // none beyond
};

// Adds every light at its entity's world transform, as of the last scene.update(). An entity with a light has a place
// (asserted).
void add_lights(const Scene& scene, render::Frame& frame);

} // namespace bytee::runtime
