#include "scene/SceneSerializer.hpp"

#include <charconv>
#include <fstream>
#include <optional>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace lg::scene {
namespace {

constexpr std::string_view number_pattern = "([-+0-9.eE]+)";

[[nodiscard]] std::string read_file(const std::filesystem::path& path)
{
    std::ifstream file{path};
    if (!file) {
        throw std::runtime_error("Failed to open scene file: " + path.string());
    }

    std::ostringstream stream{};
    stream << file.rdbuf();
    return stream.str();
}

[[nodiscard]] std::size_t find_array_end(std::string_view text,
                                         std::size_t begin)
{
    std::size_t depth = 0;
    for (std::size_t index = begin; index < text.size(); ++index) {
        if (text[index] == '[') {
            ++depth;
        } else if (text[index] == ']') {
            --depth;
            if (depth == 0) {
                return index;
            }
        }
    }
    return std::string_view::npos;
}

[[nodiscard]] std::optional<std::string>
optional_string(std::string_view object, std::string_view key)
{
    const std::regex pattern{"\"" + std::string{key} +
                             "\"\\s*:\\s*\"([^\"]*)\""};
    std::cmatch match{};
    if (!std::regex_search(
            object.data(), object.data() + object.size(), match, pattern)) {
        return std::nullopt;
    }
    return match[1].str();
}

[[nodiscard]] std::string required_string(std::string_view object,
                                          std::string_view key)
{
    auto value = optional_string(object, key);
    if (!value) {
        throw std::runtime_error("Scene object is missing string field '" +
                                 std::string{key} + "'.");
    }
    return *value;
}

[[nodiscard]] float parse_float(std::string_view text, std::string_view key)
{
    float value = 0.0F;
    const auto* first = text.data();
    const auto* last = first + text.size();
    const auto result = std::from_chars(first, last, value);
    if (result.ec != std::errc{} || result.ptr != last) {
        throw std::runtime_error("Scene field '" + std::string{key} +
                                 "' contains an invalid number.");
    }
    return value;
}

[[nodiscard]] glm::vec3
vec3_field(std::string_view object, std::string_view key, glm::vec3 fallback)
{
    const std::regex pattern{"\"" + std::string{key} + "\"\\s*:\\s*\\[\\s*" +
                             std::string{number_pattern} + "\\s*,\\s*" +
                             std::string{number_pattern} + "\\s*,\\s*" +
                             std::string{number_pattern} + "\\s*\\]"};
    std::cmatch match{};
    if (!std::regex_search(
            object.data(), object.data() + object.size(), match, pattern)) {
        return fallback;
    }
    return glm::vec3{parse_float(match[1].str(), key),
                     parse_float(match[2].str(), key),
                     parse_float(match[3].str(), key)};
}

[[nodiscard]] float
float_field(std::string_view object, std::string_view key, float fallback)
{
    const std::regex pattern{"\"" + std::string{key} + "\"\\s*:\\s*" +
                             std::string{number_pattern}};
    std::cmatch match{};
    if (!std::regex_search(
            object.data(), object.data() + object.size(), match, pattern)) {
        return fallback;
    }
    return parse_float(match[1].str(), key);
}

[[nodiscard]] render::MeshHandle mesh_for_name(std::string_view name,
                                               const SceneMeshHandles& meshes)
{
    if (name == "cube") {
        return meshes.cube;
    }
    if (name == "sphere") {
        return meshes.sphere;
    }
    if (name == "obj_model") {
        return meshes.obj_model;
    }
    if (name == "gltf_model") {
        return meshes.gltf_model;
    }
    throw std::runtime_error("Scene references unknown mesh '" +
                             std::string{name} + "'.");
}

[[nodiscard]] std::string mesh_name(render::MeshHandle handle,
                                    const SceneMeshHandles& meshes)
{
    if (handle == meshes.cube) {
        return "cube";
    }
    if (handle == meshes.sphere) {
        return "sphere";
    }
    if (handle == meshes.obj_model) {
        return "obj_model";
    }
    if (handle == meshes.gltf_model) {
        return "gltf_model";
    }
    return "unknown";
}

} // namespace

Scene load_scene_json(std::string_view json, const SceneMeshHandles& meshes)
{
    const auto objects_key = json.find("\"objects\"");
    if (objects_key == std::string_view::npos) {
        throw std::runtime_error("Scene JSON is missing an objects array.");
    }

    const auto array_begin = json.find('[', objects_key);
    const auto array_end = find_array_end(json, array_begin);
    if (array_begin == std::string_view::npos ||
        array_end == std::string_view::npos) {
        throw std::runtime_error("Scene objects array is malformed.");
    }

    const std::string objects{
        json.substr(array_begin + 1, array_end - array_begin - 1)};
    const std::regex object_pattern{"\\{[^{}]*\\}"};
    Scene scene{};
    std::unordered_map<std::string, std::uint32_t> indices{};
    std::vector<std::pair<std::uint32_t, std::string>> pending_parents{};

    for (auto it = std::sregex_iterator{objects.begin(),
                                        objects.end(),
                                        object_pattern};
         it != std::sregex_iterator{};
         ++it) {
        const std::string object = it->str();
        const auto name = required_string(object, "name");
        const auto index = scene.add(Renderable{
            .name = name,
            .mesh = mesh_for_name(required_string(object, "mesh"), meshes),
            .position = vec3_field(object, "translation", {}),
            .scale = vec3_field(object, "scale", {1.0F, 1.0F, 1.0F}),
            .rotation_axis =
                vec3_field(object, "rotationAxis", {0.0F, 1.0F, 0.0F}),
            .rotation_speed = float_field(object, "rotationSpeed", 0.0F),
            .sort_key = static_cast<std::uint32_t>(scene.renderable_count()),
        });
        indices.emplace(name, index);
        if (auto parent = optional_string(object, "parent")) {
            pending_parents.emplace_back(index, *parent);
        }
    }

    for (const auto& [child, parent_name] : pending_parents) {
        const auto parent = indices.find(parent_name);
        if (parent == indices.end()) {
            throw std::runtime_error(
                "Scene object references missing parent '" + parent_name +
                "'.");
        }
        scene.set_parent(child, parent->second);
    }

    return scene;
}

Scene load_scene_file(const std::filesystem::path& path,
                      const SceneMeshHandles& meshes)
{
    return load_scene_json(read_file(path), meshes);
}

std::string save_scene_json(const Scene& scene, const SceneMeshHandles& meshes)
{
    std::ostringstream stream{};
    stream << "{\n  \"objects\": [\n";
    const auto renderables = scene.renderables();
    for (std::size_t index = 0; index < renderables.size(); ++index) {
        const auto& object = renderables[index];
        stream << "    { \"name\": \"" << object.name << "\", \"mesh\": \""
               << mesh_name(object.mesh, meshes) << "\", \"translation\": ["
               << object.position.x << ", " << object.position.y << ", "
               << object.position.z << "], \"scale\": [" << object.scale.x
               << ", " << object.scale.y << ", " << object.scale.z << "]";
        if (object.parent && *object.parent < renderables.size()) {
            stream << ", \"parent\": \"" << renderables[*object.parent].name
                   << "\"";
        }
        stream << " }" << (index + 1U == renderables.size() ? "\n" : ",\n");
    }
    stream << "  ]\n}\n";
    return stream.str();
}

} // namespace lg::scene
