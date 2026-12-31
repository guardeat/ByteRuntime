// The yard: push every crate off the platform. Arrow keys or WASD walk, Space jumps, Escape ends.

#include "game.hpp"
#include "loading.hpp"
#include "robot.hpp"
#include "sample.hpp"

#include <bytee/render/color.hpp>

#include <optional>
#include <utility>

namespace core = bytee::core;
namespace platform = bytee::platform;

namespace yard {

namespace {

Controls read_controls(const platform::Keyboard& keyboard) {
    using platform::Key;
    const auto held = [&keyboard](Key key, Key other) {
        return keyboard.down(key) || keyboard.down(other) ? 1.0f : 0.0f;
    };
    const math::Vec2 move{held(Key::D, Key::Right) - held(Key::A, Key::Left),
                          held(Key::W, Key::Up) - held(Key::S, Key::Down)};
    const float length = math::length(move);
    return {.move = length > 1.0f ? move / length : move, .jump = keyboard.pressed(Key::Space)};
}

class YardSample final : public bytee::samples::Scene {
private:
    std::optional<Game> game_; // from load() on

public:
    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        const Looks looks{
            .box = loader.mesh(render::make_box({0.5f, 0.5f, 0.5f})),
            .robot = loader.mesh(make_robot_mesh()),
            .ground = loader.material({.base_color = render::srgb(0x8FA38A), .roughness = 0.9f}),
            .wood = loader.material({.base_color = render::srgb(0xC98F4E), .roughness = 0.8f}),
            .iron = loader.material({.base_color = render::srgb(0x5A6270), .metallic = 1.0f, .roughness = 0.45f}),
            .player = loader.material({.base_color = render::srgb(0xE4572E), .roughness = 0.35f}),
            .crowd = loader.material({.base_color = render::srgb(0x4F7CAC), .roughness = 0.5f}),
            .glow = loader.material({.base_color = {}, .emissive = {1.0f, 0.85f, 0.4f}}),
        };
        game_.emplace(looks);
        return std::move(loader).result();
    }

    render::Camera update(float seconds, const platform::Input& input, render::Frame& frame) override {
        game_->update(read_controls(input.keyboard), seconds);
        return game_->show(frame);
    }
};

} // namespace

} // namespace yard

int main(int argc, char** argv) {
    yard::YardSample sample;
    return bytee::samples::run_sample("ByteRuntime: the yard", sample, argc, argv);
}
