#pragma once

#include "scene/Scene.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace lg::gameplay {

class RoomGameplay {
  public:
    RoomGameplay() = default;
    explicit RoomGameplay(const scene::SceneWorld& scene);

    void prepare_tick(scene::SceneWorld& scene,
                      double elapsed_seconds,
                      double timestep,
                      std::optional<glm::vec3> player_position,
                      bool interact_pressed);
    [[nodiscard]] bool
    nearby_switch(const scene::SceneWorld& scene,
                  double elapsed_seconds,
                  std::optional<glm::vec3> player_position) const;
    [[nodiscard]] std::optional<std::filesystem::path>
    entered_exit(const scene::SceneWorld& scene,
                 std::span<const scene::EntityId> entered_triggers) const;

  private:
    struct Door {
        scene::EntityId entity{};
        glm::vec3 closed_position{};
        scene::DoorComponent motion{};
        std::optional<double> opening_time{};
    };

    struct Switch {
        scene::EntityId entity{};
        std::size_t door_index{0};
        float reach{0.0F};
    };

    [[nodiscard]] std::optional<std::size_t>
    nearest_door(const scene::SceneWorld& scene,
                 double elapsed_seconds,
                 std::optional<glm::vec3> player_position) const;

    std::vector<Door> doors_{};
    std::vector<Switch> switches_{};
};

} // namespace lg::gameplay
