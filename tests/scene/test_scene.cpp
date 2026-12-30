// Creating, destroying and linking entities through the scene.

#include <bytee/runtime/scene.hpp>

#include <doctest/doctest.h>

#include <numbers>
#include <utility>
#include <vector>

namespace ecs = bytee::ecs;
namespace math = bytee::math;
namespace runtime = bytee::runtime;
using runtime::KeepTransform;
using runtime::LocalTransform;
using runtime::WorldTransform;
using Entities = std::vector<ecs::Entity>;

namespace {

Entities children_of(const runtime::Scene& scene, ecs::Entity entity) {
    Entities children;
    for (const ecs::Entity child : scene.children(entity)) {
        children.push_back(child);
    }
    return children;
}

const math::Quat k_quarter_turn = math::from_axis_angle({0.0f, 1.0f, 0.0f}, std::numbers::pi_v<float> / 2.0f);

// Logs its destruction.
struct Tracked {
    int id = 0;
    std::vector<int>* log = nullptr;

    Tracked(int number, std::vector<int>& destroyed)
        : id(number)
        , log(&destroyed) {}
    Tracked(Tracked&& other) noexcept
        : id(other.id)
        , log(std::exchange(other.log, nullptr)) {}
    Tracked& operator=(Tracked&&) = delete;
    ~Tracked() {
        if (log != nullptr) {
            log->push_back(id);
        }
    }
};

} // namespace

TEST_CASE("A new entity knows its place at once") {
    runtime::Scene scene;
    const ecs::Entity tank = scene.create({.translation = {4.0f, 0.0f, 0.0f}, .rotation = k_quarter_turn});
    const ecs::Entity turret = scene.create({.translation = {0.0f, 1.0f, 2.0f}}, tank);
    CHECK(scene.parent(turret) == tank);
    CHECK_FALSE(scene.parent(tank).has_value());
    CHECK(children_of(scene, tank) == Entities{turret});
    CHECK(scene.world().get<LocalTransform>(turret).value.translation == math::Vec3{0.0f, 1.0f, 2.0f});
    // A quarter turn around Y takes +Z to +X.
    CHECK(math::approx_equal(scene.world().get<WorldTransform>(turret).value().translation, {6.0f, 1.0f, 0.0f}));
}

TEST_CASE("Destroying an entity destroys everything below it, children first") {
    std::vector<int> destroyed;
    runtime::Scene scene;
    const ecs::Entity root = scene.create();
    const ecs::Entity tank = scene.create({}, root);
    const ecs::Entity turret = scene.create({}, tank);
    const ecs::Entity barrel = scene.create({}, turret);
    scene.world().emplace<Tracked>(tank, 1, destroyed);
    scene.world().emplace<Tracked>(turret, 2, destroyed);
    scene.world().emplace<Tracked>(barrel, 3, destroyed);
    scene.destroy(tank);
    CHECK(destroyed == std::vector{3, 2, 1});
    CHECK(scene.world().size() == 1);
    CHECK(children_of(scene, root).empty());
}

TEST_CASE("Children of an entity destroyed in the world go with the next flush or update") {
    runtime::Scene scene;
    const ecs::Entity tank = scene.create();
    const ecs::Entity turret = scene.create({}, tank);
    const ecs::Entity barrel = scene.create({}, turret);
    const ecs::Entity bystander = scene.create();

    SUBCASE("deferred, then flush") {
        auto deferred = scene.world().defer();
        deferred.destroy(tank);
        scene.flush();
    }
    SUBCASE("directly, then update") {
        scene.world().destroy(tank);
        CHECK_FALSE(scene.parent(turret).has_value());
        CHECK(scene.world().contains(turret));
        scene.update();
    }
    SUBCASE("the middle one, then the first through the scene") {
        scene.world().destroy(turret);
        CHECK(children_of(scene, tank).empty());
        scene.destroy(tank);
    }
    CHECK_FALSE(scene.world().contains(tank));
    CHECK_FALSE(scene.world().contains(turret));
    CHECK_FALSE(scene.world().contains(barrel));
    CHECK(scene.world().contains(bystander));
}

TEST_CASE("A child can be saved from its destroyed parent, and stays where it was") {
    runtime::Scene scene;
    const ecs::Entity tank = scene.create({.translation = {5.0f, 0.0f, 0.0f}});
    const ecs::Entity turret = scene.create({.translation = {0.0f, 1.0f, 0.0f}}, tank);
    const ecs::Entity flag = scene.create({.translation = {0.0f, 1.0f, 0.0f}}, turret);
    scene.world().destroy(tank);
    SUBCASE("while its parent's index is free") {}
    SUBCASE("after its parent's index was taken") {
        const ecs::Entity bird = scene.create();
        REQUIRE(bird.index == tank.index);
        const ecs::Entity feather = scene.create({}, bird);
        CHECK(children_of(scene, bird) == Entities{feather});
    }
    CHECK(math::approx_equal(scene.compute_world_transform(flag).translation, {5.0f, 2.0f, 0.0f}));
    scene.clear_parent(turret);
    scene.update();
    REQUIRE(scene.world().contains(flag));
    CHECK(math::approx_equal(scene.world().get<WorldTransform>(turret).value().translation, {5.0f, 1.0f, 0.0f}));
    CHECK(math::approx_equal(scene.world().get<WorldTransform>(flag).value().translation, {5.0f, 2.0f, 0.0f}));
}

TEST_CASE("KeepTransform decides what a new parent changes") {
    runtime::Scene scene;
    const math::Transform hand{
        .translation = {1.0f, 2.0f, 3.0f}, .rotation = k_quarter_turn, .scale = {2.0f, 3.0f, 4.0f}};
    const math::Transform sword{.translation = {7.0f, 0.0f, 0.0f},
                                .rotation = math::from_axis_angle({1.0f, 0.0f, 0.0f}, 0.4f)};
    const ecs::Entity parent = scene.create(hand);
    const ecs::Entity child = scene.create(sword);

    SUBCASE("world: it stays where it is") {
        scene.set_parent(child, parent);
        CHECK(math::approx_equal(scene.compute_world_transform(child), sword, 1e-5f));
        CHECK_FALSE(math::approx_equal(scene.world().get<LocalTransform>(child).value, sword, 1e-2f));
        scene.clear_parent(child);
        CHECK(math::approx_equal(scene.world().get<LocalTransform>(child).value, sword, 1e-5f));
    }
    SUBCASE("world: it uses where the parents are now, not at the last update") {
        scene.world().get<LocalTransform>(parent).value.translation.x = 50.0f;
        scene.set_parent(child, parent);
        CHECK(math::approx_equal(scene.compute_world_transform(child), sword, 1e-4f));
    }
    SUBCASE("local: it jumps to the place under the parent") {
        scene.set_parent(child, parent, KeepTransform::Local);
        CHECK(scene.world().get<LocalTransform>(child).value == sword);
        CHECK(math::approx_equal(scene.compute_world_transform(child), hand * sword, 1e-5f));
        scene.clear_parent(child, KeepTransform::Local);
        CHECK(scene.compute_world_transform(child) == sword);
    }
}

TEST_CASE("A scene can be moved") {
    runtime::Scene first;
    const ecs::Entity parent = first.create({.translation = {1.0f, 0.0f, 0.0f}});
    const ecs::Entity child = first.create({.translation = {1.0f, 0.0f, 0.0f}}, parent);
    runtime::Scene second = std::move(first);
    second.update();
    CHECK(second.world().get<WorldTransform>(child).value().translation.x == 2.0f);
    second.destroy(parent);
    CHECK(second.world().empty());
}
