#include "assets/GltfLoader.hpp"

#include "render/TangentBuilder.hpp"

#include <fastgltf/core.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <fastgltf/tools.hpp>
#include <fastgltf/types.hpp>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::assets {
namespace {

[[nodiscard]] std::string load_error_message(const std::filesystem::path& path,
                                             fastgltf::Error error)
{
    return "Failed to load glTF '" + path.string() + "': " +
           std::string{fastgltf::getErrorName(error)} + " (" +
           std::string{fastgltf::getErrorMessage(error)} + ")";
}

template <typename String>
[[nodiscard]] std::string to_std_string(const String& value)
{
    return std::string{value.begin(), value.end()};
}

template <typename T>
[[nodiscard]] std::vector<T> read_accessor(const fastgltf::Asset& asset,
                                           std::size_t accessor_index)
{
    const auto& accessor = asset.accessors.at(accessor_index);
    std::vector<T> values(accessor.count);
    std::size_t index = 0;
    fastgltf::iterateAccessor<T>(
        asset, accessor, [&values, &index](const T& value) {
            values.at(index++) = value;
        });
    return values;
}

[[nodiscard]] ImportedPrimitive
import_primitive(const fastgltf::Asset& asset,
                 const fastgltf::Mesh& mesh,
                 const fastgltf::Primitive& primitive,
                 std::uint32_t primitive_index)
{
    if (primitive.type != fastgltf::PrimitiveType::Triangles) {
        throw std::runtime_error(
            "glTF primitive uses a non-triangle topology.");
    }

    const auto position_attribute = primitive.findAttribute("POSITION");
    if (position_attribute == primitive.attributes.end()) {
        throw std::runtime_error("glTF primitive is missing POSITION data.");
    }

    const auto positions =
        read_accessor<glm::vec3>(asset, position_attribute->accessorIndex);
    const auto normal_attribute = primitive.findAttribute("NORMAL");
    const auto uv_attribute = primitive.findAttribute("TEXCOORD_0");
    const auto tangent_attribute = primitive.findAttribute("TANGENT");
    const std::vector<glm::vec3> normals =
        normal_attribute == primitive.attributes.end()
            ? std::vector<glm::vec3>(positions.size(), {0.0F, 1.0F, 0.0F})
            : read_accessor<glm::vec3>(asset, normal_attribute->accessorIndex);
    const std::vector<glm::vec2> uvs =
        uv_attribute == primitive.attributes.end()
            ? std::vector<glm::vec2>(positions.size(), {0.0F, 0.0F})
            : read_accessor<glm::vec2>(asset, uv_attribute->accessorIndex);
    const std::vector<glm::vec4> tangents =
        tangent_attribute == primitive.attributes.end()
            ? std::vector<glm::vec4>(positions.size(),
                                     {1.0F, 0.0F, 0.0F, 1.0F})
            : read_accessor<glm::vec4>(asset, tangent_attribute->accessorIndex);

    render::MeshData mesh_data{};
    mesh_data.vertices.reserve(positions.size());
    for (std::size_t index = 0; index < positions.size(); ++index) {
        mesh_data.vertices.push_back(render::Vertex{
            .position = positions[index],
            .color = {1.0F, 1.0F, 1.0F},
            .normal = index < normals.size() ? normals[index]
                                             : glm::vec3{0.0F, 1.0F, 0.0F},
            .uv = index < uvs.size() ? uvs[index] : glm::vec2{0.0F, 0.0F},
            .tangent = index < tangents.size()
                           ? tangents[index]
                           : glm::vec4{1.0F, 0.0F, 0.0F, 1.0F},
        });
    }

    if (primitive.indicesAccessor) {
        mesh_data.indices =
            read_accessor<std::uint32_t>(asset, *primitive.indicesAccessor);
    } else {
        mesh_data.indices.reserve(mesh_data.vertices.size());
        for (std::size_t index = 0; index < mesh_data.vertices.size();
             ++index) {
            mesh_data.indices.push_back(static_cast<std::uint32_t>(index));
        }
    }

    if (tangent_attribute == primitive.attributes.end()) {
        render::generate_tangents(mesh_data);
    }

    return ImportedPrimitive{
        .name = mesh.name.empty()
                    ? "primitive_" + std::to_string(primitive_index)
                    : to_std_string(mesh.name) + "_" +
                          std::to_string(primitive_index),
        .mesh = std::move(mesh_data),
        .material_index = primitive.materialIndex
                              ? static_cast<std::uint32_t>(
                                    *primitive.materialIndex)
                              : 0U,
    };
}

void append_mesh_primitives(ImportedScene& scene,
                            const fastgltf::Asset& asset,
                            std::size_t mesh_index)
{
    const auto& mesh = asset.meshes.at(mesh_index);
    for (const auto& primitive : mesh.primitives) {
        scene.primitives.push_back(import_primitive(
            asset, mesh, primitive, static_cast<std::uint32_t>(
                                     scene.primitives.size())));
    }
}

} // namespace

ImportedScene load_gltf_scene(const std::filesystem::path& path)
{
    auto data = fastgltf::GltfDataBuffer::FromPath(path);
    if (const auto error = data.error(); error != fastgltf::Error::None) {
        throw std::runtime_error(load_error_message(path, error));
    }

    fastgltf::Parser parser{};
    constexpr auto options = fastgltf::Options::LoadExternalBuffers |
                             fastgltf::Options::GenerateMeshIndices;
    auto asset = parser.loadGltf(data.get(), path.parent_path(), options);
    if (const auto error = asset.error(); error != fastgltf::Error::None) {
        throw std::runtime_error(load_error_message(path, error));
    }

    ImportedScene scene{};
    const auto scene_index = asset->defaultScene.value_or(0U);
    if (scene_index >= asset->scenes.size()) {
        throw std::runtime_error("glTF default scene index is out of range.");
    }

    const auto& source_scene = asset->scenes.at(scene_index);
    for (const auto node_index : source_scene.nodeIndices) {
        const auto& node = asset->nodes.at(node_index);
        if (node.meshIndex) {
            append_mesh_primitives(scene, asset.get(), *node.meshIndex);
        }
    }

    if (scene.primitives.empty()) {
        throw std::runtime_error("glTF scene contains no mesh primitives.");
    }
    return scene;
}

render::MeshData merge_gltf_primitives(const ImportedScene& scene)
{
    render::MeshData merged{};
    for (const auto& primitive : scene.primitives) {
        const auto base_vertex =
            static_cast<std::uint32_t>(merged.vertices.size());
        merged.vertices.insert(merged.vertices.end(),
                               primitive.mesh.vertices.begin(),
                               primitive.mesh.vertices.end());
        merged.indices.reserve(merged.indices.size() +
                               primitive.mesh.indices.size());
        for (const auto index : primitive.mesh.indices) {
            merged.indices.push_back(base_vertex + index);
        }
    }
    return merged;
}

} // namespace lg::assets