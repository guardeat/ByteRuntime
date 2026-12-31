// Programmer errors against the rendering connection.

#include "cases.hpp"

#include <bytee/runtime/scene_render.hpp>

namespace bytee::tests::death {

void mesh_without_transform() {
    runtime::Scene scene;
    static_cast<void>(scene.world().create<runtime::MeshInstance>());
    render::Frame frame;
    runtime::add_meshes(scene, frame);
}

} // namespace bytee::tests::death
