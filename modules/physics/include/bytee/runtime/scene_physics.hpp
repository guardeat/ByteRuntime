#pragma once

// ScenePhysics: gives entities bodies in a BytePhysics world and keeps both in step (docs/architecture.md §8).
//
//   runtime::ScenePhysics physics{*physics::World::create({.layers = layers})};
//   const ecs::Entity ball = level.create({.translation = {0.0f, 5.0f, 0.0f}});
//   level.world().emplace<runtime::RigidBody>(ball, physics::BodyDesc{.shape = physics::Sphere{.radius = 0.1f}});
//
//   // every frame:
//   if (auto steps = physics.update(level, seconds, jobs); !steps) { ... } // the ball falls; jobs: a JobPool, or none
//   level.update();
//
//   physics.world().add_impulse(*physics.body(ball), {0.0f, 0.0f, 2.0f});
//   for (const physics::ContactEvent& contact : physics.world().contacts()) { ... physics.entity(contact.a) ... }
//
// A body lives as long as its entity has a RigidBody. Dynamic bodies move their entity, which is a root (asserted);
// entities move their kinematic bodies, wherever their parents take them. Writing the LocalTransform of an entity with
// a dynamic body teleports the body. Static bodies stay where they were created. Remove the RigidBody to destroy a
// body, never in the world directly; constraints that hold it must be gone by then.

#include <bytee/ecs/entity.hpp>
#include <bytee/math/transform.hpp>
#include <bytee/physics/fixed_stepper.hpp>
#include <bytee/physics/parallel_for.hpp>
#include <bytee/physics/world.hpp>
#include <bytee/runtime/error.hpp>
#include <bytee/runtime/scene.hpp>

#include <concepts>
#include <cstdint>
#include <expected>
#include <optional>
#include <utility>
#include <vector>

namespace bytee::runtime {

// Component: the entity has this body, from the next ScenePhysics::update() on. The body starts at the entity's place;
// `transform` and `user_data` of the description are not used. The entity's scale does not change the shape. Later
// changes go to the body itself (ScenePhysics::body()), not to this description. Prefabs can have it.
struct RigidBody {
    physics::BodyDesc body;
};

class ScenePhysics {
private:
    struct Link {
        ecs::Entity entity;
        physics::BodyId body;
        math::Transform previous; // the body's place before the last step
        math::Transform current;  // and after it
        math::Transform shown;    // dynamic: what the entity was given; different now: the user moved it
    };

    physics::World world_;
    physics::FixedStepper stepper_;
    std::vector<Link> links_;
    std::vector<std::optional<std::uint32_t>> link_of_; // by entity index: where in links_

public:
    // The world is this object's from now on; its bodies' user_data belongs to it, for bodies of entities.
    explicit ScenePhysics(physics::World world, const physics::FixedStepperDesc& stepper = {}) noexcept
        : world_(std::move(world))
        , stepper_(stepper) {}

    [[nodiscard]] physics::World& world() noexcept { return world_; }
    [[nodiscard]] const physics::World& world() const noexcept { return world_; }
    [[nodiscard]] physics::FixedStepper& stepper() noexcept { return stepper_; }

    // The entity's body; none before the first update() with its RigidBody, and after its last.
    [[nodiscard]] std::optional<physics::BodyId> body(ecs::Entity entity) const noexcept;
    // Whose body it is; none for bodies made in the world directly.
    [[nodiscard]] std::optional<ecs::Entity> entity(physics::BodyId body) const noexcept;

    // Once per frame, before scene.update(), always with the same scene: makes and destroys bodies, takes the fixed
    // steps that fit into `seconds`, and places the entities of dynamic bodies between the last two steps, so that
    // movement is smooth at any frame rate. Returns the steps taken. When a body cannot be made, nothing is stepped and
    // the error names its entity.
    //
    // `before_step(dt)` is for work per step (forces, characters), `after_step(dt)` for the step's contacts. Both may
    // change anything; entities they give a RigidBody get their body in the next update().
    //
    // `parallel_for`: threads the steps share their work with; pass a JobPool as it is.
    template <std::invocable<float> BeforeStep_, std::invocable<float> AfterStep_>
    [[nodiscard]] Result<std::uint32_t> update(Scene& scene, float seconds, BeforeStep_&& before_step,
                                               AfterStep_&& after_step, const physics::ParallelFor& parallel_for = {}) {
        remove_bodies(scene);
        if (const Result<void> added = add_bodies(scene); !added) {
            return std::unexpected{added.error()};
        }
        std::uint32_t steps_left = count_steps(seconds);
        const std::uint32_t steps = stepper_.advance(seconds, [&](float dt) {
            before_step(dt);
            begin_step(scene, dt * static_cast<float>(steps_left));
            world_.step(dt, parallel_for);
            end_step();
            after_step(dt);
            steps_left = steps_left > 1 ? steps_left - 1 : 1;
        });
        show(scene);
        return steps;
    }
    [[nodiscard]] Result<std::uint32_t> update(Scene& scene, float seconds,
                                               const physics::ParallelFor& parallel_for = {}) {
        return update(scene, seconds, [](float) {}, [](float) {}, parallel_for);
    }

private:
    void remove_bodies(const Scene& scene);
    [[nodiscard]] Result<void> add_bodies(Scene& scene);
    [[nodiscard]] Result<void> add_body(const Scene& scene, ecs::Entity entity, const RigidBody& rigid_body);
    // How many steps the stepper will take for `seconds`; at least 1.
    [[nodiscard]] std::uint32_t count_steps(float seconds) const noexcept;
    // Sends kinematic bodies to their entities, to arrive in `seconds`, and dynamic ones where the user put theirs.
    void begin_step(Scene& scene, float seconds);
    void end_step();
    void take_user_moves(Scene& scene);
    void show(Scene& scene);
};

} // namespace bytee::runtime
