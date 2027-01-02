#include "game.hpp"

#include "must.hpp"

#include <bytee/runtime/light.hpp>
#include <bytee/runtime/scene_animation.hpp>
#include <bytee/runtime/scene_render.hpp>
#include <bytee/runtime/transform.hpp>

#include <algorithm>
#include <cmath>

namespace yard {

namespace {

using runtime::Animator;
using runtime::LocalTransform;
using runtime::MeshInstance;
using runtime::RigidBody;

constexpr float k_yard_size = 12.0f;
constexpr float k_crate_size = 0.8f;
constexpr float k_sweeper_reach = 2.2f; // crates stand farther out
constexpr float k_lost_below = -8.0f;   // meters: what is lower has fallen
constexpr float k_jump_speed = 5.0f;    // m/s
constexpr int k_crowd_size = 14;
constexpr physics::Capsule k_player_shape{.radius = 0.3f, .half_height = 0.5f * k_robot_height - 0.3f};
constexpr math::Vec3 k_start{0.0f, 0.0f, 4.0f}; // nearest to the camera

struct Watching {}; // component of the crowd

math::Vec3 cube(float size) {
    return {size, size, size};
}

// `radius` meters from the middle.
math::Vec3 on_circle(float angle, float radius) {
    return {radius * std::sin(angle), 0.0f, radius * std::cos(angle)};
}

physics::World make_world() {
    return must(physics::World::create());
}

} // namespace

Game::Game(const Looks& looks)
    : looks_(looks)
    , physics_(make_world()) {
    // The crate: a box and a band around it, copied for every one that is needed.
    ecs::World& parts = crate_.scene.world();
    parts.emplace<Crate>(crate_.root);
    parts.emplace<RigidBody>(
        crate_.root,
        physics::BodyDesc{.shape = physics::Box{.half_extents = cube(0.5f * k_crate_size)}, .mass = 10.0f});
    const ecs::Entity wood = crate_.scene.create({.scale = cube(k_crate_size)}, crate_.root);
    parts.emplace<MeshInstance>(wood, looks_.box, looks_.wood);
    const ecs::Entity band = crate_.scene.create({.scale = {1.03f, 0.15f, 1.03f}}, wood);
    parts.emplace<MeshInstance>(band, looks_.box, looks_.iron);

    build_yard();
    build_player();
    build_crowd();
    start_round();
    runtime::update_animation(scene_, 0.0f); // puts the eyes into the heads, for a picture before the first update
    scene_.update();
}

ecs::Entity Game::add_box(math::Vec3 center, math::Vec3 size, render::MaterialId material) {
    const ecs::Entity entity = scene_.create({.translation = center, .scale = size});
    scene_.world().emplace<MeshInstance>(entity, looks_.box, material);
    return entity;
}

ecs::Entity Game::add_robot(const math::Transform& place, render::MaterialId material) {
    const ecs::Entity robot = scene_.create(place);
    Animator& animator = scene_.world().emplace<Animator>(robot, anim::Character{robot_.skeleton});
    must(animator.character.play(robot_.move));
    scene_.world().emplace<runtime::SkinnedMesh>(
        robot, runtime::SkinnedMesh{.mesh = looks_.robot, .material = material, .skin = &robot_.skin});

    // Its eyes: a bar of light in the head.
    const ecs::Entity eyes = scene_.create({}, robot);
    scene_.world().emplace<runtime::JointAttachment>(
        eyes, *robot_.skeleton.find_joint("head"),
        math::Transform{.translation = {0.0f, 0.20f, 0.17f}, .scale = {0.28f, 0.06f, 0.02f}});
    scene_.world().emplace<MeshInstance>(eyes, looks_.box, looks_.glow);
    return robot;
}

void Game::build_yard() {
    const math::Vec3 size{k_yard_size, 1.0f, k_yard_size};
    const ecs::Entity ground = add_box({0.0f, -0.5f, 0.0f}, size, looks_.ground);
    scene_.world().emplace<RigidBody>(ground, physics::BodyDesc{.shape = physics::Box{.half_extents = 0.5f * size},
                                                                .motion = physics::MotionType::Static});

    // A bar on a turning post: only the post is turned, the bar and its body follow.
    sweeper_ = scene_.create();
    const math::Vec3 bar_size{k_sweeper_reach, 0.25f, 0.25f};
    const ecs::Entity bar = scene_.create({.translation = {0.5f * k_sweeper_reach, 0.3f, 0.0f}}, sweeper_);
    scene_.world().emplace<RigidBody>(bar, physics::BodyDesc{.shape = physics::Box{.half_extents = 0.5f * bar_size},
                                                             .motion = physics::MotionType::Kinematic});
    scene_.world().emplace<MeshInstance>(scene_.create({.scale = bar_size}, bar), looks_.box, looks_.iron);
    add_box({0.0f, 0.4f, 0.0f}, {0.3f, 0.8f, 0.3f}, looks_.iron);
}

void Game::build_player() {
    player_heading_ = math::k_pi; // away from the camera
    player_ = add_robot({.translation = k_start}, looks_.player);
    player_body_ = must(physics_.world().create_character({.capsule = k_player_shape, .position = k_start}));

    const ecs::Entity lamp = scene_.create({}, player_);
    scene_.world().emplace<runtime::JointAttachment>(
        lamp, *robot_.skeleton.find_joint("right_hand"),
        math::Transform{.translation = {0.0f, -0.15f, 0.0f}, .scale = cube(0.16f)});
    scene_.world().emplace<MeshInstance>(lamp, looks_.box, looks_.glow);
    scene_.world().emplace<runtime::PointLight>(
        lamp, runtime::PointLight{.color = {1.0f, 0.75f, 0.35f}, .intensity = 0.6f, .range = 5.0f});
}

void Game::build_crowd() {
    for (int i = 0; i < k_crowd_size; ++i) {
        // Around the yard, but not between it and the camera.
        const float around = (static_cast<float>(i) + 0.5f) / k_crowd_size;
        const float angle = math::k_pi * (0.35f + 1.3f * around);
        const math::Vec3 place = on_circle(angle, 11.0f + static_cast<float>(i % 2));
        const float height = 0.5f + 0.5f * static_cast<float>(i % 2);
        add_box(place + math::Vec3{0.0f, 0.5f * height - 1.5f, 0.0f}, {1.4f, 2.0f + height, 1.4f}, looks_.ground);
        const math::Transform seat{.translation = place + math::Vec3{0.0f, height - 0.5f, 0.0f},
                                   .rotation = math::from_axis_angle(math::axis::y, angle + math::k_pi)};
        const ecs::Entity robot = add_robot(seat, looks_.crowd);
        scene_.world().emplace<Watching>(robot);
        // Nobody moves in step.
        scene_.world().get<Animator>(robot).character.set_playback_rate(0.8f + 0.1f * static_cast<float>(i % 5));
    }
}

void Game::start_round() {
    ++round_;
    constexpr int k_places = 9;
    const int crates = 4 + 2 * round_;
    for (int i = 0; i < crates; ++i) {
        const float angle = math::k_two_pi * (static_cast<float>(i % k_places) + 0.5f) / k_places;
        const math::Vec3 place = on_circle(angle, i % 2 == 0 ? 4.6f : 3.6f);
        const float height = (0.5f + static_cast<float>(i / k_places)) * k_crate_size;
        must(scene_.instantiate(crate_, {.translation = place + math::Vec3{0.0f, height, 0.0f}}));
    }
}

void Game::update(const Controls& controls, float seconds) {
    // A long frame is several short ones.
    constexpr float k_longest = 1.0f / 30.0f;
    while (seconds > 0.0f) {
        advance(controls, std::min(seconds, k_longest));
        seconds -= k_longest;
    }
}

void Game::advance(const Controls& controls, float seconds) {
    move_player(controls, seconds);
    turn_sweeper(seconds);
    must(physics_.update(scene_, seconds, jobs_));
    collect_fallen();
    update_crowd(seconds);
    runtime::update_animation(scene_, seconds, jobs_);
    scene_.update();
}

void Game::move_player(const Controls& controls, float seconds) {
    physics::World& world = physics_.world();
    const math::Vec3 wanted = math::Vec3{controls.move.x, 0.0f, -controls.move.y} * k_walk_speed;
    world.move_character(player_body_, wanted + math::Vec3{0.0f, controls.jump ? k_jump_speed : 0.0f, 0.0f}, seconds);
    if (world.character(player_body_).position.y < k_lost_below) {
        world.set_character_transform(player_body_, k_start, {});
    }

    if (math::length(wanted) > 0.1f) {
        constexpr float k_turn_speed = 12.0f; // 1/s: how fast what is missing of the turn is made up
        const float turn = math::wrap_angle(std::atan2(wanted.x, wanted.z) - player_heading_);
        player_heading_ = math::wrap_angle(player_heading_ + turn * std::min(1.0f, k_turn_speed * seconds));
    }
    math::Transform& place = scene_.world().get<LocalTransform>(player_).value;
    place.translation = world.character(player_body_).position;
    place.rotation = math::from_axis_angle(math::axis::y, player_heading_);
    scene_.world().get<Animator>(player_).character.set("speed", math::length(wanted));
}

void Game::turn_sweeper(float seconds) {
    constexpr float k_turn = 1.2f; // radians per second
    math::Quat& rotation = scene_.world().get<LocalTransform>(sweeper_).value.rotation;
    rotation = math::normalize(rotation * math::from_axis_angle(math::axis::y, k_turn * seconds));
}

void Game::collect_fallen() {
    ecs::World& world = scene_.world();
    const std::size_t before = fallen_;
    world.each<const ecs::Entity, const Crate, const LocalTransform>(
        [&](ecs::Entity entity, const Crate&, const LocalTransform& local) {
            if (local.value.translation.y < k_lost_below) {
                world.defer().destroy(entity); // its parts follow with the flush
                ++fallen_;
            }
        });
    scene_.flush();
    if (fallen_ != before) {
        if (cheering_left_ <= 0.0f) {
            world.each<Animator, const Watching>(
                [this](Animator& animator, const Watching&) { must(animator.character.play(robot_.cheer)); });
        }
        cheering_left_ = 1.5f;
    }
    if (world.query<const Crate>().empty()) {
        start_round();
    }
}

void Game::update_crowd(float seconds) {
    if (cheering_left_ <= 0.0f) {
        return;
    }
    cheering_left_ -= seconds;
    if (cheering_left_ <= 0.0f) {
        scene_.world().each<Animator, const Watching>(
            [this](Animator& animator, const Watching&) { must(animator.character.play(robot_.move)); });
    }
}

render::Camera Game::show(render::Frame& frame) {
    frame.sky = render::Sky{};
    frame.sun = render::Sun{.direction = {-0.5f, -0.8f, -0.45f}, .shadow_distance = 45.0f};
    runtime::add_meshes(scene_, frame);
    skinning_.add_meshes(scene_, frame);
    runtime::add_lights(scene_, frame);
    // It leans after the player, but never follows them down.
    const math::Vec3 player = player_position();
    const math::Vec3 target{0.3f * player.x, 0.0f, 0.3f * player.z - 0.5f};
    return render::camera_looking_at(target + math::Vec3{0.0f, 8.0f, 11.0f}, target);
}

math::Vec3 Game::player_position() const {
    return scene_.world().get<LocalTransform>(player_).value.translation;
}

} // namespace yard
