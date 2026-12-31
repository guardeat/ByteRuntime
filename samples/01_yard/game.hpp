#pragma once

// The yard: a robot pushes crates off a platform while others watch. The game without its window: it takes what the
// player wants and fills a frame with what is seen.

#include "robot.hpp"

#include <bytee/physics/ids.hpp>
#include <bytee/render/camera.hpp>
#include <bytee/render/frame.hpp>
#include <bytee/runtime/job_pool.hpp>
#include <bytee/runtime/prefab.hpp>
#include <bytee/runtime/scene.hpp>
#include <bytee/runtime/scene_physics.hpp>
#include <bytee/runtime/scene_skinning.hpp>

#include <cstddef>

namespace yard {

namespace ecs = bytee::ecs;
namespace physics = bytee::physics;

// What the player wants, this frame.
struct Controls {
    math::Vec2 move; // x: right, y: away from the camera; at most 1 long
    bool jump = false;
};

// What things look like. Default ids draw nothing: enough for a game nobody sees.
struct Looks {
    render::MeshId box; // 1 m wide, for everything that is one
    render::MeshId robot;
    render::MaterialId ground;
    render::MaterialId wood;
    render::MaterialId iron;
    render::MaterialId player;
    render::MaterialId crowd;
    render::MaterialId glow;
};

// Component: a crate that counts.
struct Crate {};

class Game {
private:
    Looks looks_;
    RobotKind robot_;
    runtime::JobPool jobs_;
    runtime::Scene scene_;
    runtime::ScenePhysics physics_;
    runtime::SceneSkinning skinning_;
    runtime::Prefab crate_;
    ecs::Entity player_;
    physics::CharacterId player_body_;
    float player_heading_ = 0.0f; // radians about +Y; 0 faces +Z
    ecs::Entity sweeper_;
    int round_ = 0;
    std::size_t fallen_ = 0;
    float cheering_left_ = 0.0f; // seconds

public:
    explicit Game(const Looks& looks);

    void update(const Controls& controls, float seconds);
    // Fills the empty frame; returns from where it is seen.
    [[nodiscard]] render::Camera show(render::Frame& frame);

    [[nodiscard]] const runtime::Scene& scene() const noexcept { return scene_; }
    [[nodiscard]] math::Vec3 player_position() const;
    [[nodiscard]] std::size_t fallen() const noexcept { return fallen_; } // crates, since the start
    [[nodiscard]] int round() const noexcept { return round_; }

private:
    ecs::Entity add_box(math::Vec3 center, math::Vec3 size, render::MaterialId material);
    ecs::Entity add_robot(const math::Transform& place, render::MaterialId material);
    void build_yard();
    void build_player();
    void build_crowd();
    void start_round();

    void advance(const Controls& controls, float seconds);
    void move_player(const Controls& controls, float seconds);
    void turn_sweeper(float seconds);
    void collect_fallen();
    void update_crowd(float seconds);
};

} // namespace yard
