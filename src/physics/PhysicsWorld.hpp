#pragma once

#include "scene/Scene.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace lg::physics {

class PhysicsWorld {
  public:
    PhysicsWorld() noexcept;
    explicit PhysicsWorld(const scene::SceneWorld& scene,
                          double elapsed_seconds = 0.0);
    ~PhysicsWorld();

    PhysicsWorld(const PhysicsWorld&) = delete;
    PhysicsWorld& operator=(const PhysicsWorld&) = delete;
    PhysicsWorld(PhysicsWorld&&) noexcept;
    PhysicsWorld& operator=(PhysicsWorld&&) noexcept;

    void step(const scene::SceneWorld& scene,
              double elapsed_seconds,
              double timestep,
              glm::vec2 player_movement = {});
    [[nodiscard]] std::optional<glm::vec3> player_position() const noexcept;
    [[nodiscard]] std::span<const scene::EntityId>
    entered_triggers() const noexcept;
    [[nodiscard]] std::vector<scene::WorldTransform>
    transforms(double interpolation) const;
    [[nodiscard]] std::size_t body_count() const noexcept;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace lg::physics
