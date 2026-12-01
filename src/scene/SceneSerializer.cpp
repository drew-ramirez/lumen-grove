#include "scene/SceneSerializer.hpp"

#include "core/PathText.hpp"
#include "scene/GameplayComponentJson.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace lg::scene {
namespace {

using Json = nlohmann::json;
namespace fs = std::filesystem;

constexpr std::string_view scene_schema = "lumen_grove.scene";
constexpr int scene_version = 1;

struct SceneAssetPaths {
    fs::path source_directory{};
    fs::path destination_directory{};

    [[nodiscard]] std::string encode(const fs::path& path) const
    {
        if (source_directory.empty() || path.is_absolute()) {
            return path_utf8(path);
        }
        const auto target = fs::absolute(source_directory / path);
        std::error_code error;
        const auto relative =
            fs::relative(target, destination_directory, error);
        return path_utf8(error || relative.empty() ? target : relative);
    }
};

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

[[nodiscard]] std::uint32_t unsigned_integer(const Json& value, const char* key)
{
    if (!value.is_number_integer()) {
        throw std::runtime_error("Scene field '" + std::string{key} +
                                 "' must be an unsigned integer.");
    }
    const auto result = value.get<double>();
    if (result < 0.0 || result > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("Scene field '" + std::string{key} +
                                 "' is out of range.");
    }
    return static_cast<std::uint32_t>(result);
}

[[nodiscard]] std::uint32_t sort_key_field(const Json& object,
                                           std::uint32_t fallback)
{
    const auto field = object.find("sortKey");
    return field == object.end() ? fallback
                                 : unsigned_integer(*field, "sortKey");
}

[[nodiscard]] std::string asset_id(std::string id)
{
    if (id.empty() || id.find('\0') != std::string::npos) {
        throw std::runtime_error("Scene asset ID must have a name.");
    }
    return id;
}

[[nodiscard]] float material_factor(const Json& value, const char* key)
{
    const auto factor = number(value, key);
    if (factor < 0.0F || factor > 1.0F) {
        throw std::runtime_error("Scene material factor '" + std::string{key} +
                                 "' must be between zero and one.");
    }
    return factor;
}

[[nodiscard]] std::filesystem::path asset_path(const Json& value)
{
    const auto path = value.get<std::string>();
    if (path.empty() || path.find('\0') != std::string::npos) {
        throw std::runtime_error("Scene asset path must have a file name.");
    }
    return path_from_utf8(path);
}

constexpr std::array material_texture_fields{
    std::pair{"baseColor", &SceneMaterialAsset::base_color_texture},
    std::pair{"metallicRoughness",
              &SceneMaterialAsset::metallic_roughness_texture},
    std::pair{"normal", &SceneMaterialAsset::normal_texture},
    std::pair{"occlusion", &SceneMaterialAsset::occlusion_texture},
    std::pair{"emissive", &SceneMaterialAsset::emissive_texture},
};

[[nodiscard]] SceneMaterialAsset decode_material(const Json& value)
{
    if (!value.is_object()) {
        throw std::runtime_error("Scene material must be an object.");
    }
    SceneMaterialAsset material{};
    if (value.contains("baseColor")) {
        material.base_color = vector_field<4>(value, "baseColor", {});
    }
    if (value.contains("metallic")) {
        material.metallic = material_factor(value.at("metallic"), "metallic");
    }
    if (value.contains("roughness")) {
        material.roughness =
            material_factor(value.at("roughness"), "roughness");
    }
    if (value.contains("emissive")) {
        material.emissive = vector_field<3>(value, "emissive", {});
    }
    const auto& textures = optional_object(value, "textures");
    for (const auto& [key, member] : material_texture_fields) {
        if (const auto texture = textures.find(key);
            texture != textures.end()) {
            material.*member = asset_id(texture->get<std::string>());
        }
    }
    return material;
}

[[nodiscard]] Json encode_material(const SceneMaterialAsset& material)
{
    auto result = Json::object();
    if (material.base_color) {
        result["baseColor"] = encode_vector(*material.base_color);
    }
    if (material.metallic) {
        result["metallic"] = *material.metallic;
    }
    if (material.roughness) {
        result["roughness"] = *material.roughness;
    }
    if (material.emissive) {
        result["emissive"] = encode_vector(*material.emissive);
    }
    auto textures = Json::object();
    for (const auto& [key, member] : material_texture_fields) {
        if (!(material.*member).empty()) {
            textures[key] = material.*member;
        }
    }
    if (!textures.empty()) {
        result["textures"] = std::move(textures);
    }
    return result;
}

void validate_material_textures(const SceneAssetCatalog& catalog)
{
    for (const auto& [name, material] : catalog.materials) {
        for (const auto& [key, member] : material_texture_fields) {
            const auto& texture = material.*member;
            if (!texture.empty() && !catalog.textures.contains(texture)) {
                throw std::runtime_error("Scene material '" + name +
                                         "' references unknown " + key +
                                         " texture '" + texture + "'.");
            }
        }
    }
}

[[nodiscard]] SceneAssetCatalog decode_assets(const Json& document)
{
    SceneAssetCatalog catalog{};
    const auto& assets = optional_object(document, "assets");
    for (const auto& [id, value] : optional_object(assets, "meshes").items()) {
        SceneMeshAsset mesh{};
        if (value.is_object()) {
            mesh.path = asset_path(value.at("path"));
            if (const auto primitive = value.find("primitive");
                primitive != value.end()) {
                mesh.primitive = unsigned_integer(*primitive, "primitive");
            }
        } else {
            mesh.path = asset_path(value);
        }
        catalog.meshes.emplace(asset_id(id), std::move(mesh));
    }
    for (const auto& [id, value] :
         optional_object(assets, "textures").items()) {
        catalog.textures.emplace(asset_id(id), asset_path(value));
    }
    for (const auto& [id, value] :
         optional_object(assets, "materials").items()) {
        catalog.materials.emplace(asset_id(id), decode_material(value));
    }
    validate_material_textures(catalog);
    return catalog;
}

[[nodiscard]] Json encode_assets(const SceneAssetCatalog& catalog,
                                 const SceneAssetPaths& paths)
{
    validate_material_textures(catalog);
    auto assets = Json::object();
    for (const auto& [id, mesh] : catalog.meshes) {
        const auto path = paths.encode(mesh.path);
        assets["meshes"][id] =
            mesh.primitive
                ? Json{{"path", path}, {"primitive", *mesh.primitive}}
                : Json(path);
    }
    for (const auto& [id, path] : catalog.textures) {
        assets["textures"][id] = paths.encode(path);
    }
    for (const auto& [id, material] : catalog.materials) {
        assets["materials"][id] = encode_material(material);
    }
    return assets;
}

[[nodiscard]] SceneMetadata decode_metadata(const Json& document)
{
    const auto& fields = optional_object(document, "metadata");
    SceneMetadata metadata{
        .name = fields.value("name", std::string{}),
        .author = fields.value("author", std::string{}),
        .generator = fields.value("generator", std::string{}),
    };
    if (fields.contains("environment")) {
        metadata.environment = asset_path(fields.at("environment"));
    }
    if (fields.contains("exposure")) {
        metadata.exposure = number(fields.at("exposure"), "exposure");
    }
    return metadata;
}

[[nodiscard]] Json encode_metadata(const SceneMetadata& metadata,
                                   const SceneAssetPaths& paths)
{
    auto fields = Json::object();
    if (!metadata.name.empty()) {
        fields["name"] = metadata.name;
    }
    if (!metadata.author.empty()) {
        fields["author"] = metadata.author;
    }
    if (!metadata.generator.empty()) {
        fields["generator"] = metadata.generator;
    }
    if (!metadata.environment.empty()) {
        fields["environment"] = paths.encode(metadata.environment);
    }
    if (metadata.exposure) {
        fields["exposure"] = *metadata.exposure;
    }
    return fields;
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

void validate_switch_targets(std::span<const Renderable> entities)
{
    std::unordered_set<std::string_view> doors;
    for (const auto& entity : entities) {
        if (entity.gameplay.door && !entity.persistent_id.empty()) {
            doors.insert(entity.persistent_id);
        }
    }
    for (const auto& entity : entities) {
        const auto& control = entity.gameplay.switch_control;
        if (control && !doors.contains(control->door)) {
            throw std::runtime_error("Switch '" + entity.name +
                                     "' references missing door '" +
                                     control->door + "'.");
        }
    }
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
    if (!legacy) {
        scene.assets() = decode_assets(document);
        scene.metadata() = decode_metadata(document);
    }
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
        render::MeshHandle mesh{};
        std::string mesh_asset;
        std::string material_asset;
        if (legacy || object.contains("mesh")) {
            auto mesh_id = asset_id(object.at("mesh").get<std::string>());
            if (scene.assets().meshes.contains(mesh_id)) {
                mesh_asset = std::move(mesh_id);
            } else {
                mesh = mesh_for_name(mesh_id, meshes);
            }
        }
        if (!legacy && object.contains("material")) {
            material_asset = asset_id(object.at("material").get<std::string>());
            if (!scene.assets().materials.contains(material_asset)) {
                throw std::runtime_error("Scene references unknown material '" +
                                         material_asset + "'.");
            }
        }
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
            .mesh_asset = std::move(mesh_asset),
            .material_asset = std::move(material_asset),
            .gameplay = legacy ? GameplayComponents{}
                               : decode_gameplay_components(object),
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

    validate_switch_targets(scene.renderables());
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

[[nodiscard]] std::string encode_scene(const Scene& scene,
                                       const SceneMeshHandles& meshes,
                                       const SceneAssetPaths& paths)
{
    const auto renderables = scene.renderables();
    const auto ids = serialized_ids(renderables);
    validate_switch_targets(renderables);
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
        if (!renderable.mesh_asset.empty()) {
            if (!scene.assets().meshes.contains(renderable.mesh_asset)) {
                throw std::runtime_error(
                    "Scene references unknown mesh asset '" +
                    renderable.mesh_asset + "'.");
            }
            entity["mesh"] = renderable.mesh_asset;
        } else if (renderable.mesh) {
            entity["mesh"] = mesh_name(renderable.mesh, meshes);
        }
        if (!renderable.material_asset.empty()) {
            if (!scene.assets().materials.contains(renderable.material_asset)) {
                throw std::runtime_error("Scene references unknown material '" +
                                         renderable.material_asset + "'.");
            }
            entity["material"] = renderable.material_asset;
        }
        if (renderable.parent) {
            entity["parent"] = ids.at(renderable.parent->index());
        }
        encode_gameplay_components(entity, renderable.gameplay);
        if (!paths.source_directory.empty()) {
            if (const auto& audio = renderable.gameplay.audio) {
                entity["audio"]["clip"] = paths.encode(audio->clip);
            }
            if (const auto& exit = renderable.gameplay.scene_exit) {
                entity["sceneExit"]["scene"] = paths.encode(exit->scene);
            }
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
    auto assets = encode_assets(scene.assets(), paths);
    if (!assets.empty()) {
        document["assets"] = std::move(assets);
    }
    auto metadata = encode_metadata(scene.metadata(), paths);
    if (!metadata.empty()) {
        document["metadata"] = std::move(metadata);
    }
    return document.dump(2) + '\n';
}

void publish_scene_copy(const fs::path& staged, const fs::path& destination)
{
    std::error_code error;
#ifdef _WIN32
    if (!MoveFileW(staged.c_str(), destination.c_str())) {
        error = {static_cast<int>(GetLastError()), std::system_category()};
    }
#else
    fs::create_hard_link(staged, destination, error);
#endif
    if (error == std::errc::file_exists) {
        throw fs::filesystem_error(
            "A file already exists here. Choose a new name",
            destination,
            error);
    }
    if (error) {
        throw fs::filesystem_error(
            "Could not save scene copy", destination, error);
    }
}

void write_scene_copy(const fs::path& destination, const std::string& json)
{
    static std::atomic_uint64_t sequence{0};
    const auto staging_directory =
        destination.parent_path() /
        (".lg-save-" +
         std::to_string(
             std::chrono::steady_clock::now().time_since_epoch().count()) +
         "-" +
         std::to_string(sequence.fetch_add(1, std::memory_order_relaxed)));
    const auto staged = staging_directory / "scene";
    if (!fs::create_directory(staging_directory)) {
        throw std::runtime_error("Could not prepare a temporary scene file.");
    }

    const auto cleanup = [&] {
        std::error_code ignored;
        fs::remove(staged, ignored);
        fs::remove(staging_directory, ignored);
    };
    try {
        std::ofstream file{staged, std::ios::binary};
        file.write(json.data(), static_cast<std::streamsize>(json.size()));
        file.close();
        if (!file) {
            throw std::runtime_error("Could not write scene copy to " +
                                     path_utf8(destination));
        }
        publish_scene_copy(staged, destination);
    } catch (...) {
        cleanup();
        throw;
    }
    cleanup();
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

Scene load_scene_file(const fs::path& path, const SceneMeshHandles& meshes)
{
    std::ifstream file{path, std::ios::binary};
    if (!file) {
        throw std::runtime_error("Failed to open scene file: " +
                                 path_utf8(path));
    }
    std::ostringstream source{};
    source << file.rdbuf();
    if (file.bad()) {
        throw std::runtime_error("Failed to read scene file: " +
                                 path_utf8(path));
    }
    return load_scene_json(source.str(), meshes);
}

std::string save_scene_json(const Scene& scene, const SceneMeshHandles& meshes)
{
    return encode_scene(scene, meshes, {});
}

void save_scene_copy(const Scene& scene,
                     const SceneMeshHandles& meshes,
                     const fs::path& source_path,
                     const fs::path& destination_path)
{
    if (source_path.filename().empty() || destination_path.filename().empty()) {
        throw std::runtime_error("Choose a file name for the scene copy.");
    }
    const auto destination = fs::absolute(destination_path);
    const SceneAssetPaths paths{
        .source_directory = fs::absolute(source_path).parent_path(),
        .destination_directory = destination.parent_path(),
    };
    write_scene_copy(destination, encode_scene(scene, meshes, paths));
}

} // namespace lg::scene
