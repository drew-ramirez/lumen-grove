#pragma once

#include "render/DrawPacket.hpp"
#include "render/Handle.hpp"
#include "render/Lighting.hpp"
#include "scene/GameplayComponents.hpp"

#include <cstdint>
#include <optional>
#include <string>

#include <glm/ext/quaternion_float.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::render {
class Mesh;
}

namespace lg::scene {

struct EntityIdTag {};
using EntityId = render::Handle<EntityIdTag>;

struct SceneMeshHandles {
    render::MeshHandle cube{};
    render::MeshHandle sphere{};
    render::MeshHandle obj_model{};
    render::MeshHandle gltf_model{};
};

struct Renderable {
    std::string name{};
    render::MeshHandle mesh{};
    render::MaterialHandle material{};
    render::PipelineHandle pipeline{};
    glm::vec4 local_bounds_sphere{0.0F, 0.0F, 0.0F, 1.0F};
    glm::vec3 position{};
    glm::vec3 scale{1.0F, 1.0F, 1.0F};
    glm::vec3 rotation_axis{0.0F, 1.0F, 0.0F};
    float rotation_speed{0.0F};
    std::uint32_t sort_key{0};
    std::optional<EntityId> parent{};
    std::optional<glm::mat4> fixed_local_from_parent{};
    glm::quat orientation{1.0F, 0.0F, 0.0F, 0.0F};
    std::string persistent_id{};
    std::string mesh_asset{};
    std::string material_asset{};
    GameplayComponents gameplay{};
    EntityId id{};
};

using DirectionalLight = render::DirectionalLight;
using PointLight = render::PointLight;

} // namespace lg::scene
