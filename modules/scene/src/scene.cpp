#include <bytee/runtime/config.hpp>
#include <bytee/runtime/prefab.hpp>
#include <bytee/runtime/scene.hpp>

#include <cstddef>
#include <ranges>
#include <vector>

namespace bytee::runtime {

namespace {

// Used by asserts only.
[[nodiscard, maybe_unused]] bool has_transforms(const ecs::World& world, ecs::Entity entity) {
    return world.contains(entity) && world.has<LocalTransform>(entity) && world.has<WorldTransform>(entity);
}

// The local transform that puts a child of `parent` at `world`: parent * result == world, whatever the scales.
[[nodiscard]] math::Transform relative_to(const math::Transform& parent, const math::Transform& world) {
    BYTEE_RUNTIME_ASSERT(parent.scale.x != 0.0f && parent.scale.y != 0.0f && parent.scale.z != 0.0f,
                         "set_parent: a parent with a zero scale cannot keep its child's place");
    return {math::inverse_transform_point(parent, world.translation),
            math::normalize(math::conjugate(parent.rotation) * world.rotation), world.scale / parent.scale};
}

} // namespace

ecs::Entity Scene::create(const math::Transform& local, std::optional<ecs::Entity> parent) {
    const ecs::Entity entity = world_.create<LocalTransform, WorldTransform>();
    world_.get<LocalTransform>(entity).value = local;
    if (parent) {
        set_parent(entity, *parent, KeepTransform::Local);
    }
    world_.get<WorldTransform>(entity).value_ = compute_world_transform(entity);
    return entity;
}

Result<ecs::Entity> Scene::copy(const Scene& source, ecs::Entity entity, const math::Transform& place,
                                std::optional<ecs::Entity> parent) {
    BYTEE_RUNTIME_ASSERT(has_transforms(source.world_, entity), "copy: entity {} must be alive and have transforms",
                         entity.index);
    // Everything to copy, parents before their children, and where each one's parent is in the list.
    std::vector<ecs::Entity> originals{entity};
    std::vector<std::size_t> parents{0};
    for (std::size_t i = 0; i < originals.size(); ++i) {
        if (const ecs::ComponentInfo* info = source.world_.find_uncopyable(originals[i])) {
            return make_error(ErrorCode::NotSupported, "copy: component {} cannot be copied", info->name);
        }
        for (const ecs::Entity child : source.children(originals[i])) {
            originals.push_back(child);
            parents.push_back(i);
        }
    }

    const std::vector<ecs::Entity> copies = world_.bulk().copy(source.world_, originals);
    LocalTransform& local = world_.get<LocalTransform>(copies[0]);
    local.value = place * local.value;
    if (parent) {
        set_parent(copies[0], *parent, KeepTransform::Local);
    }
    world_.get<WorldTransform>(copies[0]).value_ = compute_world_transform(copies[0]);
    for (std::size_t i = 1; i < copies.size(); ++i) {
        const ecs::Entity above = copies[parents[i]];
        hierarchy_.set_parent(copies[i], above);
        world_.get<WorldTransform>(copies[i]).value_ =
            world_.get<WorldTransform>(above).value_ * world_.get<LocalTransform>(copies[i]).value;
    }
    return copies[0];
}

Result<ecs::Entity> Scene::instantiate(const Prefab& prefab, const math::Transform& place,
                                       std::optional<ecs::Entity> parent) {
    return copy(prefab.scene, prefab.root, place, parent);
}

void Scene::destroy(ecs::Entity entity) {
    BYTEE_RUNTIME_ASSERT(world_.contains(entity), "destroy: entity ({}, {}) is not alive", entity.index,
                         entity.generation);
    hierarchy_.take_subtree(entity, removed_);
    destroy_removed();
}

void Scene::set_parent(ecs::Entity child, ecs::Entity parent, KeepTransform keep) {
    BYTEE_RUNTIME_ASSERT(has_transforms(world_, child) && has_transforms(world_, parent),
                         "set_parent: entities {} and {} must be alive and have transforms", child.index, parent.index);
    if (keep == KeepTransform::World) {
        const math::Transform world = compute_world_transform(child);
        world_.get<LocalTransform>(child).value = relative_to(compute_world_transform(parent), world);
    }
    hierarchy_.set_parent(child, parent);
}

void Scene::clear_parent(ecs::Entity child, KeepTransform keep) {
    BYTEE_RUNTIME_ASSERT(has_transforms(world_, child), "clear_parent: entity {} must be alive and have transforms",
                         child.index);
    if (keep == KeepTransform::World) {
        world_.get<LocalTransform>(child).value = compute_world_transform(child);
    }
    hierarchy_.clear_parent(child);
}

std::optional<ecs::Entity> Scene::parent(ecs::Entity entity) const noexcept {
    const std::optional<ecs::Entity> parent = hierarchy_.parent(entity);
    return parent && world_.contains(entity) && world_.contains(*parent) ? parent : std::nullopt;
}

void Scene::update() {
    destroy_orphans();
    // Everything as if it had no parent, in one pass over the columns; then the children again, after their parents.
    world_.each<const LocalTransform, WorldTransform>(
        [](const LocalTransform& local, WorldTransform& world) { world.value_ = local.value; });
    hierarchy_.for_each_child([this](ecs::Entity child, ecs::Entity parent) {
        WorldTransform& world = world_.get<WorldTransform>(child);
        world.value_ = world_.get<WorldTransform>(parent).value_ * world.value_;
    });
}

void Scene::flush() {
    world_.flush();
    destroy_orphans();
}

math::Transform Scene::compute_world_transform(ecs::Entity entity) const {
    const math::Transform& local = world_.get<LocalTransform>(entity).value;
    const std::optional<ecs::Entity> parent = hierarchy_.parent(entity);
    if (!parent) {
        return hierarchy_.is_orphan(entity) ? world_.get<WorldTransform>(entity).value() : local;
    }
    if (!world_.contains(*parent)) {
        return world_.get<WorldTransform>(entity).value(); // the parent's place is gone: where it was last
    }
    return compute_world_transform(*parent) * local;
}

void Scene::destroy_orphans() {
    hierarchy_.sweep(world_, removed_);
    destroy_removed();
}

void Scene::destroy_removed() {
    for (const ecs::Entity entity : removed_ | std::views::reverse) {
        if (world_.contains(entity)) {
            world_.destroy(entity);
        }
    }
    removed_.clear();
}

} // namespace bytee::runtime
