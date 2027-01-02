// Programmer errors against the rendering connection.

#include "cases.hpp"

#include <bytee/runtime/light.hpp>
#include <bytee/runtime/scene_render.hpp>

namespace bytee::tests::death {

void light_without_transform() {
    runtime::Scene scene;
    static_cast<void>(scene.world().create<runtime::SpotLight>());
    render::Frame frame;
    runtime::add_lights(scene, frame);
}

void mesh_without_transform() {
    runtime::Scene scene;
    static_cast<void>(scene.world().create<runtime::MeshInstance>());
    render::Frame frame;
    runtime::add_meshes(scene, frame);
}

} // namespace bytee::tests::death
