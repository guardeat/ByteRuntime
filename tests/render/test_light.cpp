// The lights a scene puts into a frame.

#include <bytee/math/quat.hpp>
#include <bytee/runtime/light.hpp>
#include <bytee/runtime/prefab.hpp>

#include <doctest/doctest.h>

namespace ecs = bytee::ecs;
namespace math = bytee::math;
namespace render = bytee::render;
namespace runtime = bytee::runtime;

TEST_CASE("A light shines from its entity, wherever its parent takes it, whatever the scale") {
    runtime::Scene scene;
    const ecs::Entity cart = scene.create({.translation = {5.0f, 0.0f, 0.0f}, .scale = {2.0f, 2.0f, 2.0f}});
    const ecs::Entity lantern = scene.create({.translation = {0.0f, 1.0f, 0.0f}}, cart);
    scene.world().emplace<runtime::PointLight>(
        lantern, runtime::PointLight{.color = {1.0f, 0.5f, 0.25f}, .intensity = 3.0f, .range = 6.0f});
    scene.update();
    render::Frame frame;
    runtime::add_lights(scene, frame);

    REQUIRE(frame.point_lights().size() == 1);
    CHECK(frame.spot_lights().empty());
    const render::PointLight& light = frame.point_lights().front();
    CHECK(light.position == math::Vec3{5.0f, 2.0f, 0.0f});
    CHECK(light.color == math::Vec3{1.0f, 0.5f, 0.25f});
    CHECK(light.intensity == 3.0f);
    CHECK(light.range == 6.0f);
}

TEST_CASE("A spot light shines along the -Z of its entity") {
    runtime::Scene scene;
    const ecs::Entity head = scene.create({.rotation = math::from_axis_angle(math::axis::y, 0.5f * math::k_pi)});
    const ecs::Entity torch = scene.create({.translation = {0.0f, 2.0f, 0.0f}}, head);
    scene.world().emplace<runtime::SpotLight>(
        torch, runtime::SpotLight{.intensity = 2.0f, .range = 20.0f, .inner_angle = 0.1f, .outer_angle = 0.2f});
    scene.update();
    render::Frame frame;
    runtime::add_lights(scene, frame);

    REQUIRE(frame.spot_lights().size() == 1);
    CHECK(frame.point_lights().empty());
    const render::SpotLight& light = frame.spot_lights().front();
    CHECK(math::approx_equal(light.position, math::Vec3{0.0f, 2.0f, 0.0f}, 1e-5f));
    CHECK(math::approx_equal(light.direction, math::Vec3{-1.0f, 0.0f, 0.0f}, 1e-5f)); // a quarter turn to the left
    CHECK(light.intensity == 2.0f);
    CHECK(light.range == 20.0f);
    CHECK(light.inner_angle == 0.1f);
    CHECK(light.outer_angle == 0.2f);
}

TEST_CASE("Instances of a prefab shine, until the component is gone") {
    runtime::Prefab lamp;
    lamp.scene.world().emplace<runtime::PointLight>(lamp.scene.create({.translation = {0.0f, 3.0f, 0.0f}}, lamp.root));
    runtime::Scene scene;
    REQUIRE(scene.instantiate(lamp, {.translation = {1.0f, 0.0f, 0.0f}}).has_value());
    const auto second = scene.instantiate(lamp, {.translation = {2.0f, 0.0f, 0.0f}});
    REQUIRE(second.has_value());
    scene.update();
    render::Frame frame;
    runtime::add_lights(scene, frame);
    CHECK(frame.point_lights().size() == 2);

    frame.clear();
    scene.destroy(*second);
    runtime::add_lights(scene, frame);
    REQUIRE(frame.point_lights().size() == 1);
    CHECK(frame.point_lights().front().position == math::Vec3{1.0f, 3.0f, 0.0f});
}
