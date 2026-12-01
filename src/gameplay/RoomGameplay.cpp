#include "gameplay/RoomGameplay.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>

#include <glm/geometric.hpp>

namespace lg::gameplay {

RoomGameplay::RoomGameplay(const scene::SceneWorld& scene)
{
    std::unordered_map<std::string, std::size_t> door_indices;
    for (const auto& entity : scene.renderables()) {
        if (const auto& door = entity.gameplay.door) {
            if (!entity.persistent_id.empty() &&
                !door_indices.emplace(entity.persistent_id, doors_.size())
                     .second) {
                throw std::runtime_error("Duplicate door ID '" +
                                         entity.persistent_id + "'.");
            }
            const auto position =
                entity.fixed_local_from_parent
                    ? glm::vec3{(*entity.fixed_local_from_parent)[3]}
                    : entity.position;
            doors_.push_back({entity.id, position, *door});
        }
    }
    for (const auto& entity : scene.renderables()) {
        if (const auto& control = entity.gameplay.switch_control) {
            const auto door = door_indices.find(control->door);
            if (door == door_indices.end()) {
                throw std::runtime_error("Switch '" + entity.name +
                                         "' references unknown door '" +
                                         control->door + "'.");
            }
            switches_.push_back({entity.id, door->second, control->reach});
        }
    }
}

std::optional<std::size_t>
RoomGameplay::nearest_door(const scene::SceneWorld& scene,
                           double elapsed_seconds,
                           std::optional<glm::vec3> player_position) const
{
    if (!player_position) {
        return std::nullopt;
    }
    const auto entities = scene.renderables();
    std::vector<glm::mat4> matrices;
    std::optional<std::size_t> nearest;
    auto nearest_distance = std::numeric_limits<float>::infinity();
    for (const auto& control : switches_) {
        const auto& door = doors_[control.door_index];
        const auto* entity = scene.renderable(control.entity);
        if (door.opening_time || !entity || !scene.renderable(door.entity)) {
            continue;
        }
        if (matrices.empty()) {
            matrices = scene.world_matrices(elapsed_seconds);
        }
        const auto index = static_cast<std::size_t>(entity - entities.data());
        const auto delta = glm::vec3{matrices[index][3]} - *player_position;
        const auto distance = glm::dot(delta, delta);
        if (distance <= control.reach * control.reach &&
            distance < nearest_distance) {
            nearest_distance = distance;
            nearest = control.door_index;
        }
    }
    return nearest;
}

bool RoomGameplay::nearby_switch(const scene::SceneWorld& scene,
                                 double elapsed_seconds,
                                 std::optional<glm::vec3> player_position) const
{
    return nearest_door(scene, elapsed_seconds, player_position).has_value();
}

void RoomGameplay::prepare_tick(scene::SceneWorld& scene,
                                double elapsed_seconds,
                                double timestep,
                                std::optional<glm::vec3> player_position,
                                bool interact_pressed)
{
    if (interact_pressed) {
        if (const auto nearest =
                nearest_door(scene, elapsed_seconds, player_position)) {
            doors_[*nearest].opening_time = 0.0;
        }
    }
    for (auto& door : doors_) {
        if (!door.opening_time ||
            *door.opening_time >= door.motion.open_seconds) {
            continue;
        }
        auto* entity = scene.renderable(door.entity);
        if (!entity) {
            continue;
        }
        const auto duration = static_cast<double>(door.motion.open_seconds);
        auto& time = *door.opening_time;
        time = std::min(time + timestep, duration);
        const auto progress = static_cast<float>(time / duration);
        const auto eased = progress * progress * (3.0F - 2.0F * progress);
        const auto position =
            door.closed_position + door.motion.open_offset * eased;
        if (auto& matrix = entity->fixed_local_from_parent) {
            auto& translation = (*matrix)[3];
            translation = glm::vec4{position, translation.w};
        } else {
            entity->position = position;
        }
    }
}

std::optional<std::filesystem::path> RoomGameplay::entered_exit(
    const scene::SceneWorld& scene,
    std::span<const scene::EntityId> entered_triggers) const
{
    for (const auto id : entered_triggers) {
        const auto* entity = scene.renderable(id);
        if (entity && entity->gameplay.scene_exit) {
            return entity->gameplay.scene_exit->scene;
        }
    }
    return std::nullopt;
}

} // namespace lg::gameplay
