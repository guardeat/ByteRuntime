// The game played without a window: every part of ByteRuntime at once.

#include "game.hpp"

#include <bytee/runtime/transform.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <limits>

using namespace yard;

namespace {

constexpr float k_frame = 1.0f / 60.0f;

math::Vec2 on_ground(math::Vec3 place) {
    return {place.x, -place.z}; // as Controls::move has it
}

math::Vec2 nearest_crate(const Game& game) {
    const math::Vec2 player = on_ground(game.player_position());
    math::Vec2 nearest;
    float distance = std::numeric_limits<float>::max();
    game.scene().world().each<const Crate, const runtime::LocalTransform>(
        [&](const Crate&, const runtime::LocalTransform& local) {
            const math::Vec2 crate = on_ground(local.value.translation);
            if (local.value.translation.y > 0.0f && math::length(crate - player) < distance) {
                distance = math::length(crate - player);
                nearest = crate;
            }
        });
    return nearest;
}

// Goes to the inner side of the nearest crate, then pushes it outwards.
Controls play(const Game& game) {
    const math::Vec2 player = on_ground(game.player_position());
    const math::Vec2 crate = nearest_crate(game);
    const math::Vec2 outwards = crate / std::max(math::length(crate), 0.01f);
    const math::Vec2 to_crate = crate - player;
    const bool behind = math::dot(to_crate / std::max(math::length(to_crate), 0.01f), outwards) > 0.9f;
    const math::Vec2 way = behind ? to_crate : crate - outwards * 1.2f - player;
    return {.move = way / std::max(math::length(way), 1.0f), .jump = false};
}

} // namespace

TEST_CASE("Crates can be pushed off, and count") {
    Game game{{}};
    REQUIRE(game.round() == 1);
    REQUIRE(game.scene().world().query<const Crate>().size() == 6);
    for (int frame = 0; frame < 60 * 60 && game.fallen() < 2; ++frame) {
        game.update(play(game), k_frame);
    }
    CHECK(game.fallen() >= 2);
    CHECK(game.scene().world().query<const Crate>().size() == 6 - game.fallen());
}

TEST_CASE("Crates nobody touches stay") {
    Game game{{}};
    game.update({}, 20.0f);
    CHECK(game.fallen() == 0);
}

TEST_CASE("Who walks off the platform starts again") {
    Game game{{}};
    const math::Vec3 start = game.player_position();
    float lowest = 0.0f;
    for (int frame = 0; frame < 120 || lowest > -7.0f; ++frame) {
        REQUIRE(frame < 600);
        game.update({.move = {0.0f, -1.0f}}, k_frame);
        lowest = std::min(lowest, game.player_position().y);
    }
    game.update({}, 0.5f);
    CHECK(math::approx_equal(game.player_position(), start, 0.2f));
}

TEST_CASE("Everyone is in the picture") {
    Game game{{}};
    render::Frame frame;
    static_cast<void>(game.show(frame));
    CHECK(frame.skinned_objects().size() == 15); // the player and the crowd
    CHECK(frame.objects().size() > 6 * 2);       // crates and their bands, and the rest
    CHECK(frame.point_lights().size() == 1);     // in the player's hand
    // Lamps and eyes are in their places, at their size, from the first picture on.
    CHECK(std::ranges::none_of(frame.objects(), [](const render::Object& object) {
        return object.transform.scale == math::Vec3{1.0f, 1.0f, 1.0f};
    }));
}
