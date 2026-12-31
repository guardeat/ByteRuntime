// What a scene puts into a frame.

#include <bytee/runtime/prefab.hpp>
#include <bytee/runtime/scene_render.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <thread>

namespace ecs = bytee::ecs;
namespace math = bytee::math;
namespace render = bytee::render;
namespace runtime = bytee::runtime;
using runtime::LocalTransform;
using runtime::MeshInstance;

namespace {

// Ids are names: a frame takes any.
constexpr render::MeshId k_box{3, 1};
constexpr render::MeshId k_ball{4, 1};
constexpr render::MaterialId k_wood{7, 2};

const render::Object& object_of(const render::Frame& frame, ecs::Entity entity) {
    const auto found = std::ranges::find(frame.objects(), runtime::to_tag(entity), &render::Object::tag);
    REQUIRE(found != frame.objects().end());
    return *found;
}

} // namespace

TEST_CASE("Every mesh is in the frame where its entity is in the world") {
    runtime::Scene scene;
    const ecs::Entity table = scene.create({.translation = {5.0f, 0.0f, 0.0f}, .scale = {2.0f, 2.0f, 2.0f}});
    const ecs::Entity cup = scene.create({.translation = {0.0f, 1.0f, 0.0f}}, table);
    scene.create(); // nothing to see
    scene.world().emplace<MeshInstance>(table, k_box, k_wood);
    scene.world().emplace<MeshInstance>(cup, MeshInstance{.mesh = k_ball, .tint = {1.0f, 0.0f, 0.0f, 1.0f}});
    scene.update();
    render::Frame frame;
    runtime::add_meshes(scene, frame);

    REQUIRE(frame.objects().size() == 2);
    const render::Object& drawn_table = object_of(frame, table);
    CHECK(drawn_table.mesh == k_box);
    CHECK(drawn_table.material == k_wood);
    CHECK(drawn_table.tint == math::Vec4{1.0f, 1.0f, 1.0f, 1.0f});
    CHECK(drawn_table.transform == scene.world().get<LocalTransform>(table).value);
    const render::Object& drawn_cup = object_of(frame, cup);
    CHECK(drawn_cup.mesh == k_ball);
    CHECK_FALSE(drawn_cup.material.is_valid());
    CHECK(drawn_cup.tint == math::Vec4{1.0f, 0.0f, 0.0f, 1.0f});
    CHECK(drawn_cup.transform.translation == math::Vec3{5.0f, 2.0f, 0.0f});
    CHECK(drawn_cup.transform.scale == math::Vec3{2.0f, 2.0f, 2.0f});
}

TEST_CASE("Meshes are added to what the frame has; without the component nothing is seen") {
    runtime::Scene scene;
    const ecs::Entity crate = scene.create();
    scene.world().emplace<MeshInstance>(crate, k_box, k_wood);
    render::Frame frame;
    frame.add({.mesh = k_ball});
    runtime::add_meshes(scene, frame);
    CHECK(frame.objects().size() == 2);

    frame.clear();
    scene.world().detach<MeshInstance>(crate);
    runtime::add_meshes(scene, frame);
    CHECK(frame.objects().empty());
}

TEST_CASE("Instances of a prefab are seen") {
    runtime::Prefab lamp;
    lamp.scene.world().emplace<MeshInstance>(lamp.root, k_box, k_wood);
    lamp.scene.world().emplace<MeshInstance>(lamp.scene.create({.translation = {0.0f, 1.0f, 0.0f}}, lamp.root), k_ball,
                                             k_wood);
    runtime::Scene scene;
    REQUIRE(scene.instantiate(lamp, {.translation = {1.0f, 0.0f, 0.0f}}).has_value());
    REQUIRE(scene.instantiate(lamp, {.translation = {2.0f, 0.0f, 0.0f}}).has_value());
    scene.update();
    render::Frame frame;
    runtime::add_meshes(scene, frame);
    CHECK(frame.objects().size() == 4);
    CHECK(std::ranges::count(frame.objects(), math::Vec3{2.0f, 1.0f, 0.0f},
                             [](const render::Object& object) { return object.transform.translation; }) == 1);
}

TEST_CASE("A tag names its entity") {
    runtime::Scene scene;
    const ecs::Entity first = scene.create();
    scene.destroy(first);
    const ecs::Entity second = scene.create(); // the same index again
    REQUIRE(second.index == first.index);
    CHECK(runtime::to_tag(first) != runtime::to_tag(second));
    CHECK(runtime::entity_of(runtime::to_tag(second)) == second);
    constexpr ecs::Entity k_largest{.index = 0xFFFF'FFFEu, .generation = 0xFFFF'FFFFu};
    CHECK(runtime::entity_of(runtime::to_tag(k_largest)) == k_largest);
    CHECK_FALSE(runtime::entity_of(0).has_value());
}

TEST_CASE("A filled frame can be read on another thread while the scene goes on") {
    runtime::Scene scene;
    const ecs::Entity crate = scene.create({.translation = {1.0f, 0.0f, 0.0f}});
    scene.world().emplace<MeshInstance>(crate, k_box, k_wood);
    render::Frame frame;
    runtime::add_meshes(scene, frame);
    math::Vec3 seen;
    std::thread drawing{[&] { seen = frame.objects().front().transform.translation; }};
    scene.world().get<LocalTransform>(crate).value.translation = {9.0f, 0.0f, 0.0f};
    scene.update();
    scene.destroy(crate);
    drawing.join();
    CHECK(seen == math::Vec3{1.0f, 0.0f, 0.0f});
}
