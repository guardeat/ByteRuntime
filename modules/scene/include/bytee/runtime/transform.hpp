#pragma once

// Where an entity is. Scene::create() gives an entity both components.

#include <bytee/math/transform.hpp>

namespace bytee::runtime {

// The place relative to the parent; for an entity without one, the place in the world. Yours to write.
struct LocalTransform {
    math::Transform value;
};

// The place in the world as of the last Scene::update(), which is the only one to write it.
class WorldTransform {
private:
    math::Transform value_;

public:
    [[nodiscard]] const math::Transform& value() const noexcept { return value_; }

private:
    friend class Scene;
};

} // namespace bytee::runtime
