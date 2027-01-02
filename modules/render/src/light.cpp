#include <bytee/math/quat.hpp>
#include <bytee/render/lights.hpp>
#include <bytee/runtime/config.hpp>
#include <bytee/runtime/light.hpp>
#include <bytee/runtime/transform.hpp>

namespace bytee::runtime {

void add_lights(const Scene& scene, render::Frame& frame) {
    BYTEE_RUNTIME_ASSERT(scene.world().query<const PointLight>().without<WorldTransform>().empty() &&
                             scene.world().query<const SpotLight>().without<WorldTransform>().empty(),
                         "add_lights: an entity has a light but no transforms");
    scene.world().each<const PointLight, const WorldTransform>(
        [&frame](const PointLight& light, const WorldTransform& world) {
            frame.add_light(render::PointLight{.position = world.value().translation,
                                               .color = light.color,
                                               .intensity = light.intensity,
                                               .range = light.range});
        });
    scene.world().each<const SpotLight, const WorldTransform>(
        [&frame](const SpotLight& light, const WorldTransform& world) {
            frame.add_light(render::SpotLight{.position = world.value().translation,
                                              .direction = world.value().rotation * -math::axis::z,
                                              .color = light.color,
                                              .intensity = light.intensity,
                                              .range = light.range,
                                              .inner_angle = light.inner_angle,
                                              .outer_angle = light.outer_angle});
        });
}

} // namespace bytee::runtime
