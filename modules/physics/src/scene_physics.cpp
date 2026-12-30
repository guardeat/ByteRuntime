#include <bytee/runtime/config.hpp>
#include <bytee/runtime/scene_physics.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace bytee::runtime {

namespace {

// Where a body goes for an entity at `place`: bodies have no scale, and rotations of exactly unit length.
[[nodiscard]] math::Transform body_place(const math::Transform& place) {
    return {.translation = place.translation, .rotation = math::normalize(place.rotation)};
}

[[nodiscard]] bool same_place(const math::Transform& a, const math::Transform& b) {
    return a.translation == b.translation && a.rotation == b.rotation;
}

[[nodiscard]] ErrorCode to_runtime(physics::ErrorCode code) {
    switch (code) {
    case physics::ErrorCode::InvalidArgument: return ErrorCode::InvalidArgument;
    case physics::ErrorCode::CapacityExceeded: return ErrorCode::CapacityExceeded;
    }
    return ErrorCode::InvalidArgument;
}

// An entity in a body's user_data.
[[nodiscard]] std::uint64_t pack(ecs::Entity entity) {
    return std::uint64_t{entity.generation} << 32 | entity.index;
}
[[nodiscard]] ecs::Entity unpack(std::uint64_t user_data) {
    return {.index = static_cast<std::uint32_t>(user_data), .generation = static_cast<std::uint32_t>(user_data >> 32)};
}

} // namespace

std::optional<physics::BodyId> ScenePhysics::body(ecs::Entity entity) const noexcept {
    if (entity.index >= link_of_.size() || !link_of_[entity.index]) {
        return std::nullopt;
    }
    const Link& link = links_[*link_of_[entity.index]];
    return link.entity == entity ? std::optional{link.body} : std::nullopt;
}

std::optional<ecs::Entity> ScenePhysics::entity(physics::BodyId body) const noexcept {
    if (!world_.contains(body)) {
        return std::nullopt;
    }
    const ecs::Entity entity = unpack(world_.user_data(body));
    return this->body(entity) == body ? std::optional{entity} : std::nullopt; // else the user's own body and data
}

void ScenePhysics::remove_bodies(const Scene& scene) {
    for (std::size_t i = 0; i < links_.size();) {
        const Link& link = links_[i];
        if (scene.world().try_get<RigidBody>(link.entity) != nullptr) {
            ++i;
            continue;
        }
        world_.destroy_body(link.body);
        link_of_[link.entity.index].reset();
        if (i + 1 < links_.size()) {
            links_[i] = links_.back();
            link_of_[links_[i].entity.index] = static_cast<std::uint32_t>(i);
        }
        links_.pop_back();
    }
}

Result<void> ScenePhysics::add_bodies(Scene& scene) {
    Result<void> result;
    scene.world().each<const ecs::Entity, const RigidBody>([&](ecs::Entity entity, const RigidBody& rigid_body) {
        if (result && !body(entity)) {
            result = add_body(scene, entity, rigid_body);
        }
    });
    return result;
}

Result<void> ScenePhysics::add_body(const Scene& scene, ecs::Entity entity, const RigidBody& rigid_body) {
    BYTEE_RUNTIME_ASSERT(scene.world().has<LocalTransform>(entity),
                         "physics: entity {} has a RigidBody but no transforms", entity.index);
    const math::Transform place = scene.compute_world_transform(entity);
    physics::BodyDesc desc = rigid_body.body;
    desc.transform = body_place(place);
    desc.user_data = pack(entity);
    const physics::Result<physics::BodyId> body = world_.create_body(desc);
    if (!body) {
        return make_error(to_runtime(body.error().code), "body of entity {}: {}", entity.index, body.error().message);
    }
    if (entity.index >= link_of_.size()) {
        link_of_.resize(entity.index + 1);
    }
    link_of_[entity.index] = static_cast<std::uint32_t>(links_.size());
    links_.push_back({.entity = entity,
                      .body = *body,
                      .previous = desc.transform,
                      .current = desc.transform,
                      .shown = scene.world().get<LocalTransform>(entity).value});
    return {};
}

std::uint32_t ScenePhysics::count_steps(float seconds) const noexcept {
    const float steps = std::floor(stepper_.alpha() + seconds / stepper_.step());
    return static_cast<std::uint32_t>(std::clamp(steps, 1.0f, static_cast<float>(stepper_.max_steps())));
}

void ScenePhysics::begin_step(Scene& scene, float seconds) {
    remove_bodies(scene);
    take_user_moves(scene);
    for (const Link& link : links_) {
        if (world_.motion_type(link.body) == physics::MotionType::Kinematic) {
            world_.move_kinematic(link.body, body_place(scene.compute_world_transform(link.entity)), seconds);
        }
    }
}

void ScenePhysics::end_step() {
    for (Link& link : links_) {
        link.previous = link.current;
        link.current = world_.transform(link.body);
    }
}

void ScenePhysics::take_user_moves(Scene& scene) {
    for (Link& link : links_) {
        if (world_.motion_type(link.body) != physics::MotionType::Dynamic) {
            continue;
        }
        BYTEE_RUNTIME_ASSERT(!scene.parent(link.entity), "physics: entity {} has a dynamic body and a parent",
                             link.entity.index);
        const math::Transform& local = scene.world().get<LocalTransform>(link.entity).value;
        if (!same_place(local, link.shown)) {
            const math::Transform place = body_place(local);
            world_.set_transform(link.body, place);
            link.previous = link.current = place; // it did not travel there
            link.shown = local;
        }
    }
}

void ScenePhysics::show(Scene& scene) {
    remove_bodies(scene);
    take_user_moves(scene);
    const float alpha = stepper_.alpha();
    for (Link& link : links_) {
        math::Transform& local = scene.world().get<LocalTransform>(link.entity).value;
        if (world_.motion_type(link.body) == physics::MotionType::Dynamic) {
            const math::Transform place = math::lerp(link.previous, link.current, alpha);
            local.translation = place.translation;
            local.rotation = place.rotation;
        }
        link.shown = local;
    }
}

} // namespace bytee::runtime
