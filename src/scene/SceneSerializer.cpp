#include "scene/SceneSerializer.hpp"

#include <array>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

namespace lg::scene {
namespace {

using Json = nlohmann::json;

constexpr std::string_view scene_schema = "lumen_grove.scene";
constexpr int scene_version = 1;

[[nodiscard]] const Json& optional_object(const Json& object, const char* key)
{
    static const auto empty = Json::object();
    const auto field = object.find(key);
    if (field == object.end()) {
        return empty;
    }
    if (!field->is_object()) {
        throw std::runtime_error("Scene field '" + std::string{key} +
                                 "' must be an object.");
    }
    return *field;
}

[[nodiscard]] const Json& optional_array(const Json& object, const char* key)
{
    static const auto empty = Json::array();
    const auto field = object.find(key);
    if (field == object.end()) {
        return empty;
    }
    if (!field->is_array()) {
        throw std::runtime_error("Scene field '" + std::string{key} +
                                 "' must be an array.");
    }
    return *field;
}

[[nodiscard]] float number(const Json& value, const char* key)
{
    if (!value.is_number()) {
        throw std::runtime_error("Scene field '" + std::string{key} +
                                 "' must contain a number.");
    }
    const auto result = value.get<double>();
    if (!std::isfinite(result) ||
        std::abs(result) > std::numeric_limits<float>::max()) {
        throw std::runtime_error("Scene field '" + std::string{key} +
                                 "' contains an out-of-range number.");
    }
    return static_cast<float>(result);
}

[[nodiscard]] float
number_field(const Json& object, const char* key, float fallback)
{
    const auto field = object.find(key);
    return field == object.end() ? fallback : number(*field, key);
}

template <std::size_t Size>
[[nodiscard]] std::array<float, Size> numbers(const Json& value,
                                              const char* key)
{
    if (!value.is_array() || value.size() != Size) {
        throw std::runtime_error("Scene field '" + std::string{key} +
                                 "' has the wrong array size.");
    }
    std::array<float, Size> result{};
    for (std::size_t index = 0; index < Size; ++index) {
        result[index] = number(value.at(index), key);
    }
    return result;
}

template <glm::length_t Length>
[[nodiscard]] glm::vec<Length, float> vector_field(
    const Json& object, const char* key, glm::vec<Length, float> fallback)
{
    const auto field = object.find(key);
    if (field == object.end()) {
        return fallback;
    }
    const auto components = numbers<Length>(*field, key);
    for (glm::length_t index = 0; index < Length; ++index) {
        fallback[index] = components[static_cast<std::size_t>(index)];
    }
    return fallback;
}

template <glm::length_t Length>
[[nodiscard]] Json encode_vector(const glm::vec<Length, float>& value)
{
    auto components = Json::array();
    for (glm::length_t index = 0; index < Length; ++index) {
        components.push_back(value[index]);
    }
    return components;
}

[[nodiscard]] glm::quat orientation_field(const Json& transform)
{
    const auto field = transform.find("rotation");
    if (field == transform.end()) {
        return glm::quat{1.0F, 0.0F, 0.0F, 0.0F};
    }
    const auto [x, y, z, w] = numbers<4>(*field, "rotation");
    const glm::quat orientation{w, x, y, z};
    if (std::abs(glm::dot(orientation, orientation) - 1.0F) > 0.001F) {
        throw std::runtime_error("Scene rotation must be a unit quaternion.");
    }
    return glm::normalize(orientation);
}

[[nodiscard]] std::optional<glm::mat4> matrix_field(const Json& transform)
{
    const auto field = transform.find("matrix");
    if (field == transform.end()) {
        return std::nullopt;
    }
    const auto components = numbers<16>(*field, "matrix");
    glm::mat4 matrix{1.0F};
    std::size_t index = 0;
    for (glm::length_t column = 0; column < 4; ++column) {
        for (glm::length_t row = 0; row < 4; ++row) {
            matrix[column][row] = components[index++];
        }
    }
    return matrix;
}

[[nodiscard]] Json encode_matrix(const glm::mat4& matrix)
{
    auto components = Json::array();
    for (glm::length_t column = 0; column < 4; ++column) {
        for (glm::length_t row = 0; row < 4; ++row) {
            components.push_back(matrix[column][row]);
        }
    }
    return components;
}

[[nodiscard]] std::uint32_t sort_key_field(const Json& object,
                                           std::uint32_t fallback)
{
    const auto field = object.find("sortKey");
    if (field == object.end()) {
        return fallback;
    }
    if (!field->is_number_integer()) {
        throw std::runtime_error("Scene sortKey must be an unsigned integer.");
    }
    const auto value = field->get<double>();
    if (value < 0.0 || value > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("Scene sortKey is out of range.");
    }
    return static_cast<std::uint32_t>(value);
}

constexpr std::array mesh_names{
    std::pair{"cube", &SceneMeshHandles::cube},
    std::pair{"sphere", &SceneMeshHandles::sphere},
    std::pair{"obj_model", &SceneMeshHandles::obj_model},
    std::pair{"gltf_model", &SceneMeshHandles::gltf_model},
};

[[nodiscard]] render::MeshHandle mesh_for_name(std::string_view name,
                                               const SceneMeshHandles& meshes)
{
    for (const auto& [label, member] : mesh_names) {
        if (label == name) {
            return meshes.*member;
        }
    }
    throw std::runtime_error("Scene references unknown mesh '" +
                             std::string{name} + "'.");
}

[[nodiscard]] std::string_view mesh_name(render::MeshHandle handle,
                                         const SceneMeshHandles& meshes)
{
    for (const auto& [label, member] : mesh_names) {
        if (handle == meshes.*member) {
            return label;
        }
    }
    throw std::runtime_error("Scene mesh has no serializable name.");
}

[[nodiscard]] Scene decode_scene(const Json& document,
                                 const SceneMeshHandles& meshes)
{
    if (!document.is_object()) {
        throw std::runtime_error("Scene JSON must be an object.");
    }
    const bool legacy =
        !document.contains("schema") && !document.contains("version");
    if (!legacy) {
        if (document.at("schema").get<std::string>() != scene_schema) {
            throw std::runtime_error("Unrecognized scene JSON schema.");
        }
        const auto& version = document.at("version");
        if (!version.is_number_integer() || version != scene_version) {
            throw std::runtime_error("Unsupported scene JSON version.");
        }
    }

    const auto& entities = document.at(legacy ? "objects" : "entities");
    if (!entities.is_array()) {
        throw std::runtime_error("Scene entities must be an array.");
    }

    Scene scene{};
    std::unordered_map<std::string, EntityId> entity_ids{};
    std::vector<std::pair<EntityId, std::string>> pending_parents{};
    for (const auto& object : entities) {
        if (!object.is_object()) {
            throw std::runtime_error("Scene entity must be an object.");
        }
        const auto id = object.at(legacy ? "name" : "id").get<std::string>();
        if (!legacy && id.empty()) {
            throw std::runtime_error("Scene entity ID is empty.");
        }
        const auto& transform =
            legacy ? object : optional_object(object, "transform");
        const auto mesh =
            legacy || object.contains("mesh")
                ? mesh_for_name(object.at("mesh").get<std::string>(), meshes)
                : render::MeshHandle{};
        const auto entity = scene.add(Renderable{
            .name = object.value("name", id),
            .mesh = mesh,
            .local_bounds_sphere = vector_field<4>(
                object, "localBoundsSphere", {0.0F, 0.0F, 0.0F, 1.0F}),
            .position = vector_field<3>(transform, "translation", {}),
            .scale = vector_field<3>(transform, "scale", {1.0F, 1.0F, 1.0F}),
            .rotation_axis =
                vector_field<3>(transform, "rotationAxis", {0.0F, 1.0F, 0.0F}),
            .rotation_speed = number_field(transform, "rotationSpeed", 0.0F),
            .sort_key = sort_key_field(
                object, static_cast<std::uint32_t>(scene.renderable_count())),
            .fixed_local_from_parent = matrix_field(transform),
            .orientation = orientation_field(transform),
            .persistent_id = legacy ? std::string{} : id,
        });
        const auto inserted = entity_ids.emplace(id, entity).second;
        if (!legacy && !inserted) {
            throw std::runtime_error("Scene entity ID '" + id +
                                     "' is duplicated.");
        }
        if (const auto parent = object.find("parent");
            parent != object.end() && !parent->is_null()) {
            pending_parents.emplace_back(entity, parent->get<std::string>());
        }
    }

    for (const auto& [child, source_id] : pending_parents) {
        const auto parent = entity_ids.find(source_id);
        if (parent == entity_ids.end()) {
            throw std::runtime_error(
                "Scene object references missing parent '" + source_id + "'.");
        }
        scene.set_parent(child, parent->second);
    }

    const auto& lights = optional_object(document, "lights");
    for (const auto& light : optional_array(lights, "directional")) {
        if (!light.is_object()) {
            throw std::runtime_error(
                "Scene directional light must be an object.");
        }
        const DirectionalLight defaults{};
        scene.add_directional_light(DirectionalLight{
            .direction = vector_field(light, "direction", defaults.direction),
            .intensity = number_field(light, "intensity", defaults.intensity),
            .color = vector_field(light, "color", defaults.color),
        });
    }
    for (const auto& light : optional_array(lights, "point")) {
        if (!light.is_object()) {
            throw std::runtime_error("Scene point light must be an object.");
        }
        const PointLight defaults{};
        scene.add_point_light(PointLight{
            .position = vector_field(light, "position", defaults.position),
            .radius = number_field(light, "radius", defaults.radius),
            .color = vector_field(light, "color", defaults.color),
            .intensity = number_field(light, "intensity", defaults.intensity),
        });
    }
    return scene;
}

[[nodiscard]] std::unordered_map<std::uint32_t, std::string>
serialized_ids(std::span<const Renderable> entities)
{
    std::unordered_map<std::uint32_t, std::string> ids{};
    std::unordered_set<std::string> used{};
    for (const auto& entity : entities) {
        if (entity.persistent_id.empty()) {
            continue;
        }
        if (!used.insert(entity.persistent_id).second) {
            throw std::runtime_error("Scene entity ID '" +
                                     entity.persistent_id + "' is duplicated.");
        }
        ids.emplace(entity.id.index(), entity.persistent_id);
    }
    for (const auto& entity : entities) {
        if (!entity.persistent_id.empty()) {
            continue;
        }
        auto id = "entity-" + std::to_string(entity.id.index()) + "-" +
                  std::to_string(entity.id.generation());
        while (!used.insert(id).second) {
            id += '_';
        }
        ids.emplace(entity.id.index(), std::move(id));
    }
    return ids;
}

} // namespace

Scene load_scene_json(std::string_view json, const SceneMeshHandles& meshes)
{
    try {
        return decode_scene(Json::parse(json), meshes);
    } catch (const Json::exception& error) {
        throw std::runtime_error("Invalid scene JSON: " +
                                 std::string{error.what()});
    }
}

Scene load_scene_file(const std::filesystem::path& path,
                      const SceneMeshHandles& meshes)
{
    std::ifstream file{path, std::ios::binary};
    if (!file) {
        throw std::runtime_error("Failed to open scene file: " + path.string());
    }
    std::ostringstream source{};
    source << file.rdbuf();
    if (file.bad()) {
        throw std::runtime_error("Failed to read scene file: " + path.string());
    }
    return load_scene_json(source.str(), meshes);
}

std::string save_scene_json(const Scene& scene, const SceneMeshHandles& meshes)
{
    const auto renderables = scene.renderables();
    const auto ids = serialized_ids(renderables);
    auto entities = Json::array();
    for (const auto& renderable : renderables) {
        const auto& rotation = renderable.orientation;
        Json transform{
            {"translation", encode_vector(renderable.position)},
            {"scale", encode_vector(renderable.scale)},
            {"rotation", {rotation.x, rotation.y, rotation.z, rotation.w}},
            {"rotationAxis", encode_vector(renderable.rotation_axis)},
            {"rotationSpeed", renderable.rotation_speed},
        };
        if (const auto& matrix = renderable.fixed_local_from_parent) {
            transform["matrix"] = encode_matrix(*matrix);
        }
        Json entity{
            {"id", ids.at(renderable.id.index())},
            {"name", renderable.name},
            {"transform", std::move(transform)},
            {"sortKey", renderable.sort_key},
            {"localBoundsSphere",
             encode_vector(renderable.local_bounds_sphere)},
        };
        if (renderable.mesh) {
            entity["mesh"] = mesh_name(renderable.mesh, meshes);
        }
        if (renderable.parent) {
            entity["parent"] = ids.at(renderable.parent->index());
        }
        entities.push_back(std::move(entity));
    }

    auto directionals = Json::array();
    for (const auto& light : scene.directional_lights()) {
        directionals.push_back({
            {"direction", encode_vector(light.direction)},
            {"color", encode_vector(light.color)},
            {"intensity", light.intensity},
        });
    }
    auto points = Json::array();
    for (const auto& light : scene.point_lights()) {
        points.push_back({
            {"position", encode_vector(light.position)},
            {"color", encode_vector(light.color)},
            {"radius", light.radius},
            {"intensity", light.intensity},
        });
    }
    Json document{
        {"schema", scene_schema},
        {"version", scene_version},
        {"entities", std::move(entities)},
        {"lights",
         {{"directional", std::move(directionals)},
          {"point", std::move(points)}}},
    };
    return document.dump(2) + '\n';
}

} // namespace lg::scene
