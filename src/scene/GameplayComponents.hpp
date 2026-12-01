#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <variant>

#include <glm/vec3.hpp>

namespace lg::scene {

enum class PhysicsBodyType {
    static_body,
    kinematic,
    dynamic,
};

struct BoxCollider {
    glm::vec3 half_extents{0.5F};
};

struct SphereCollider {
    float radius{0.5F};
};

struct CapsuleCollider {
    float radius{0.5F};
    float half_height{0.5F};
};

using PhysicsCollider =
    std::variant<BoxCollider, SphereCollider, CapsuleCollider>;

struct PhysicsComponent {
    PhysicsBodyType body_type{PhysicsBodyType::static_body};
    PhysicsCollider collider{};
    float mass{1.0F};
    float friction{0.5F};
    float restitution{0.0F};
    bool sensor{false};
};

struct AudioComponent {
    std::filesystem::path clip{};
    float gain{1.0F};
    float pitch{1.0F};
    bool looping{false};
    bool play_on_start{false};
    bool spatial{true};
};

struct PlayerComponent {
    CapsuleCollider collider{0.35F, 0.5F};
    float move_speed{4.0F};
};

struct SwitchComponent {
    std::string door{};
    float reach{1.6F};
};

struct DoorComponent {
    glm::vec3 open_offset{};
    float open_seconds{0.45F};
};

struct SceneExitComponent {
    std::filesystem::path scene{};
};

struct GameplayComponents {
    std::optional<PhysicsComponent> physics{};
    std::optional<AudioComponent> audio{};
    // Each named component holds a complete serialized JSON value.
    std::map<std::string, std::string> custom{};
    std::optional<PlayerComponent> player{};
    std::optional<SwitchComponent> switch_control{};
    std::optional<DoorComponent> door{};
    std::optional<SceneExitComponent> scene_exit{};
};

} // namespace lg::scene
