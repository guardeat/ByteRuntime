#pragma once

// Scene: a ByteECS world whose entities have places, parents and children (docs/architecture.md §3-5).
//
//   runtime::Scene level;
//   const ecs::Entity tank = level.create({.translation = {4.0f, 0.0f, 0.0f}});
//   const ecs::Entity turret = level.create({.translation = {0.0f, 1.2f, 0.0f}}, tank);
//   level.world().emplace<Health>(tank, 100); // game data: plain ByteECS
//
//   level.world().get<runtime::LocalTransform>(tank).value.translation.x += 1.0f;
//   level.update();
//   level.world().get<runtime::WorldTransform>(turret).value(); // moved along
//
//   level.destroy(tank); // and the turret with it
//
// A child never outlives its parent. When a parent is destroyed directly in the world (world().destroy(), defer()), its
// descendants stay until the next update() or flush() destroys them; giving one a new parent, or none, before that
// saves it.
//
// One thread at a time; only reading, on any number of threads, is safe while nobody writes.

#include <bytee/ecs/world.hpp>
#include <bytee/math/transform.hpp>
#include <bytee/runtime/detail/hierarchy.hpp>
#include <bytee/runtime/error.hpp>
#include <bytee/runtime/transform.hpp>

#include <optional>
#include <ranges>
#include <vector>

namespace bytee::runtime {

struct Prefab;

// What stays the same when an entity gets another parent.
enum class KeepTransform {
    World, // it stays where it is; its local transform changes
    Local, // its local transform stays; it moves to that place under the new parent
};

class Scene {
private:
    ecs::World world_;
    detail::Hierarchy hierarchy_;
    std::vector<ecs::Entity> removed_; // buffer of destroy() and flush()

public:
    // Everything about components: queries, attach, defer... Entities made here take part in the scene when they have a
    // LocalTransform and a WorldTransform.
    [[nodiscard]] ecs::World& world() noexcept { return world_; }
    [[nodiscard]] const ecs::World& world() const noexcept { return world_; }

    // A new entity at `local`, relative to `parent` if there is one. Its world transform is right at once.
    ecs::Entity create(const math::Transform& local = {}, std::optional<ecs::Entity> parent = std::nullopt);
    // Copies `entity` and everything below it, with all components, from `source`: another scene or this one. The copy
    // becomes a child of `parent` if there is one, else a root, and `place` is added on top of its local transform: a
    // copy without a place has the original's. Returns the copy of `entity`; nothing is made when a component cannot be
    // copied (NotSupported). Components that hold entities follow to the copies if they say so (ecs::EntityMap).
    [[nodiscard]] Result<ecs::Entity> copy(const Scene& source, ecs::Entity entity, const math::Transform& place = {},
                                           std::optional<ecs::Entity> parent = std::nullopt);
    // copy() of a prefab's root.
    [[nodiscard]] Result<ecs::Entity> instantiate(const Prefab& prefab, const math::Transform& place = {},
                                                  std::optional<ecs::Entity> parent = std::nullopt);
    // Destroys the entity and everything below it, children before their parents.
    void destroy(ecs::Entity entity);

    // Both entities have transforms, and `parent` is not `child` or below it (asserted). KeepTransform::World needs a
    // parent without a zero scale (asserted).
    void set_parent(ecs::Entity child, ecs::Entity parent, KeepTransform keep = KeepTransform::World);
    void clear_parent(ecs::Entity child, KeepTransform keep = KeepTransform::World);

    // Only living entities; of a destroyed entity: none.
    [[nodiscard]] std::optional<ecs::Entity> parent(ecs::Entity entity) const noexcept;
    // A range of entities, in the order they were added. Valid until links or entities change.
    [[nodiscard]] auto children(ecs::Entity entity) const noexcept {
        return hierarchy_.children(entity) |
               std::views::filter([world = &world_](ecs::Entity child) { return world->contains(child); });
    }
    [[nodiscard]] bool is_ancestor(ecs::Entity ancestor, ecs::Entity entity) const noexcept {
        return hierarchy_.is_ancestor(ancestor, entity);
    }

    // Once per frame, after everything moved: destroys what lost its parent, then computes every world transform.
    void update();
    // world().flush(), then destroys what lost its parent.
    void flush();

    // The entity's place in the world right now, from its and its ancestors' local transforms: for the few cases that
    // cannot wait for update(). Costs a step per ancestor.
    [[nodiscard]] math::Transform compute_world_transform(ecs::Entity entity) const;

private:
    void destroy_orphans();
    void destroy_removed();
};

} // namespace bytee::runtime
