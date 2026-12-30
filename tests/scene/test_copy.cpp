// Copying parts of scenes, and prefabs.

#include <bytee/runtime/prefab.hpp>
#include <bytee/runtime/scene.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ecs = bytee::ecs;
namespace math = bytee::math;
namespace runtime = bytee::runtime;
using runtime::LocalTransform;
using runtime::WorldTransform;
using Entities = std::vector<ecs::Entity>;

namespace {

struct Name {
    std::string text;
};

struct Aim {
    ecs::Entity target;
    void remap_entities(const ecs::EntityMap& copies) { target = copies(target); }
};

struct Socket {
    std::unique_ptr<int> handle;
};

Entities children_of(const runtime::Scene& scene, ecs::Entity entity) {
    Entities children;
    for (const ecs::Entity child : scene.children(entity)) {
        children.push_back(child);
    }
    return children;
}

math::Vec3 place_of(const runtime::Scene& scene, ecs::Entity entity) {
    return scene.world().get<WorldTransform>(entity).value().translation;
}

// A tank with a turret and a flag, the turret with a barrel that aims at the flag.
runtime::Prefab make_tank() {
    runtime::Prefab tank;
    tank.scene.world().emplace<Name>(tank.root, "tank");
    const ecs::Entity turret = tank.scene.create({.translation = {0.0f, 1.0f, 0.0f}}, tank.root);
    const ecs::Entity flag = tank.scene.create({.translation = {0.0f, 3.0f, 0.0f}}, tank.root);
    const ecs::Entity barrel = tank.scene.create({.translation = {0.0f, 0.0f, 2.0f}}, turret);
    tank.scene.world().emplace<Name>(turret, "turret");
    tank.scene.world().emplace<Name>(flag, "flag");
    tank.scene.world().emplace<Aim>(barrel, flag);
    return tank;
}

} // namespace

TEST_CASE("Instances have the prefab's shape, components and places") {
    const runtime::Prefab tank = make_tank();
    runtime::Scene level;
    const ecs::Entity ground = level.create({.translation = {100.0f, 0.0f, 0.0f}});
    const auto first = level.instantiate(tank, {.translation = {5.0f, 0.0f, 0.0f}});
    const auto second = level.instantiate(tank, {.translation = {7.0f, 0.0f, 0.0f}}, ground);
    REQUIRE(first.has_value());
    REQUIRE(second.has_value());
    CHECK(level.world().size() == 9);
    CHECK_FALSE(level.parent(*first).has_value());
    CHECK(level.parent(*second) == ground);

    for (const ecs::Entity instance : {*first, *second}) {
        const float x = instance == *first ? 5.0f : 107.0f;
        CHECK(level.world().get<Name>(instance).text == "tank");
        const Entities parts = children_of(level, instance);
        REQUIRE(parts.size() == 2);
        CHECK(level.world().get<Name>(parts[0]).text == "turret");
        CHECK(level.world().get<Name>(parts[1]).text == "flag");
        const Entities barrels = children_of(level, parts[0]);
        REQUIRE(barrels.size() == 1);
        CHECK(level.world().get<Aim>(barrels[0]).target == parts[1]);    // its own flag
        CHECK(place_of(level, barrels[0]) == math::Vec3{x, 1.0f, 2.0f}); // at once, without update()
    }
    level.update();
    CHECK(place_of(level, children_of(level, *second)[1]) == math::Vec3{107.0f, 3.0f, 0.0f});

    level.world().get<Name>(*first).text = "changed";
    CHECK(level.world().get<Name>(*second).text == "tank");
    CHECK(tank.scene.world().get<Name>(tank.root).text == "tank");
    level.destroy(*first);
    CHECK(level.world().size() == 5);
}

TEST_CASE("A place is added on top of the root's own transform") {
    runtime::Prefab giant;
    giant.scene.world().get<LocalTransform>(giant.root).value.scale = {3.0f, 3.0f, 3.0f};
    runtime::Scene level;
    const auto instance = level.instantiate(giant, {.translation = {1.0f, 0.0f, 0.0f}});
    REQUIRE(instance.has_value());
    const math::Transform& local = level.world().get<LocalTransform>(*instance).value;
    CHECK(local.translation == math::Vec3{1.0f, 0.0f, 0.0f});
    CHECK(local.scale == math::Vec3{3.0f, 3.0f, 3.0f});
}

TEST_CASE("Part of a scene can be copied within it") {
    runtime::Scene level;
    const ecs::Entity house = level.create({.translation = {1.0f, 0.0f, 0.0f}});
    const ecs::Entity room = level.create({.translation = {0.0f, 1.0f, 0.0f}}, house);
    const ecs::Entity lamp = level.create({.translation = {0.0f, 1.0f, 0.0f}}, room);
    const ecs::Entity stranger = level.create();
    level.world().emplace<Aim>(lamp, stranger);

    const auto second_room = level.copy(level, room, {.translation = {0.0f, 0.0f, 4.0f}}, house);
    REQUIRE(second_room.has_value());
    CHECK(children_of(level, house) == Entities{room, *second_room});
    const Entities lamps = children_of(level, *second_room);
    REQUIRE(lamps.size() == 1);
    CHECK(lamps[0] != lamp);
    CHECK(place_of(level, lamps[0]) == math::Vec3{1.0f, 2.0f, 4.0f});
    CHECK(level.world().get<Aim>(lamps[0]).target == stranger); // not copied: still the same one

    // Into its own subtree: the copy is of what was there before.
    const auto inner = level.copy(level, house, {}, lamp);
    REQUIRE(inner.has_value());
    CHECK(level.is_ancestor(house, *inner));
    level.destroy(house);
    CHECK(level.world().size() == 1);
}

TEST_CASE("Children destroyed in the source's world are not copied, nor what was below them") {
    runtime::Prefab tank = make_tank();
    tank.scene.world().destroy(children_of(tank.scene, tank.root)[0]);
    runtime::Scene level;
    const auto instance = level.instantiate(tank);
    REQUIRE(instance.has_value());
    CHECK(level.world().size() == 2);
}

TEST_CASE("A component that cannot be copied is an error, and nothing is made") {
    runtime::Prefab tank = make_tank();
    const ecs::Entity turret = children_of(tank.scene, tank.root)[0];
    tank.scene.world().emplace<Socket>(turret, std::make_unique<int>(1));
    runtime::Scene level;
    const auto instance = level.instantiate(tank);
    REQUIRE_FALSE(instance.has_value());
    CHECK(instance.error().code == runtime::ErrorCode::NotSupported);
    CHECK(instance.error().message.contains("Socket"));
    CHECK(level.world().empty());
}

TEST_CASE("A prefab can be moved") {
    runtime::Prefab first = make_tank();
    const runtime::Prefab second = std::move(first);
    runtime::Scene level;
    CHECK(level.instantiate(second).has_value());
    CHECK(level.world().size() == 4);
}
