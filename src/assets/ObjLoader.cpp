#include "assets/ObjLoader.hpp"

#include "core/PathText.hpp"
#include "render/TangentBuilder.hpp"

#include <tiny_obj_loader.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace lg::assets {
namespace {

class ObjMaterialReader final : public tinyobj::MaterialReader {
  public:
    explicit ObjMaterialReader(const std::filesystem::path& directory)
        : directory_{directory}
    {
    }

    bool operator()(const std::string& name,
                    std::vector<tinyobj::material_t>* materials,
                    std::map<std::string, int>* indices,
                    std::string* warning,
                    std::string* error) override
    {
        std::filesystem::path material_path;
        try {
            material_path = path_from_utf8(name);
        } catch (const std::filesystem::filesystem_error&) {
            material_path = std::filesystem::path{name};
        }
        std::ifstream material_file{directory_ / material_path};
        return tinyobj::MaterialStreamReader{material_file}(
            name, materials, indices, warning, error);
    }

  private:
    std::filesystem::path directory_;
};

[[nodiscard]] glm::vec3 read_position(const tinyobj::attrib_t& attrib,
                                      int index,
                                      const std::string& filename)
{
    if (index < 0) {
        throw std::runtime_error("OBJ '" + filename +
                                 "' contains a face without a position.");
    }

    const auto offset = static_cast<std::size_t>(index) * 3U;
    if (offset + 2U >= attrib.vertices.size()) {
        throw std::runtime_error("OBJ '" + filename +
                                 "' contains an out-of-range position index.");
    }
    return glm::vec3{
        attrib.vertices[offset],
        attrib.vertices[offset + 1U],
        attrib.vertices[offset + 2U],
    };
}

[[nodiscard]] glm::vec3 read_normal_or_default(const tinyobj::attrib_t& attrib,
                                               int index)
{
    if (index < 0) {
        return glm::vec3{0.0F, 1.0F, 0.0F};
    }

    const auto offset = static_cast<std::size_t>(index) * 3U;
    if (offset + 2U >= attrib.normals.size()) {
        return glm::vec3{0.0F, 1.0F, 0.0F};
    }

    const glm::vec3 normal{
        attrib.normals[offset],
        attrib.normals[offset + 1U],
        attrib.normals[offset + 2U],
    };
    if (glm::length(normal) <= 0.0001F) {
        return glm::vec3{0.0F, 1.0F, 0.0F};
    }
    return glm::normalize(normal);
}

[[nodiscard]] glm::vec2 read_uv_or_default(const tinyobj::attrib_t& attrib,
                                           int index)
{
    if (index < 0) {
        return glm::vec2{0.0F, 0.0F};
    }

    const auto offset = static_cast<std::size_t>(index) * 2U;
    if (offset + 1U >= attrib.texcoords.size()) {
        return glm::vec2{0.0F, 0.0F};
    }

    return glm::vec2{
        attrib.texcoords[offset],
        1.0F - attrib.texcoords[offset + 1U],
    };
}

} // namespace

render::MeshData load_obj_mesh_data(const std::filesystem::path& path)
{
    const auto filename = path_utf8(path);
    std::ifstream file{path};
    if (!file) {
        throw std::runtime_error("Failed to open OBJ '" + filename + "'.");
    }
    tinyobj::attrib_t attrib{};
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warning;
    std::string error;
    ObjMaterialReader read_material{path.parent_path()};
    if (!tinyobj::LoadObj(&attrib,
                          &shapes,
                          &materials,
                          &warning,
                          &error,
                          &file,
                          &read_material)) {
        throw std::runtime_error("Failed to load OBJ '" + filename +
                                 "': " + error);
    }
    if (shapes.empty()) {
        throw std::runtime_error("OBJ '" + filename + "' contains no shapes.");
    }

    render::MeshData data{};
    for (const auto& shape : shapes) {
        std::size_t index_offset = 0;
        for (const auto vertices_in_face : shape.mesh.num_face_vertices) {
            if (vertices_in_face != 3) {
                throw std::runtime_error(
                    "OBJ '" + filename +
                    "' contains a non-triangle face after triangulation.");
            }

            for (std::size_t vertex = 0; vertex < 3U; ++vertex) {
                const auto obj_index =
                    shape.mesh.indices[index_offset + vertex];
                const auto normal =
                    read_normal_or_default(attrib, obj_index.normal_index);
                const glm::vec3 color =
                    glm::clamp(normal * 0.5F + glm::vec3{0.5F},
                               glm::vec3{0.15F},
                               glm::vec3{1.0F});
                data.vertices.push_back(render::Vertex{
                    .position =
                        read_position(attrib, obj_index.vertex_index, filename),
                    .color = color,
                    .normal = normal,
                    .uv = read_uv_or_default(attrib, obj_index.texcoord_index),
                });
                data.indices.push_back(
                    static_cast<std::uint32_t>(data.indices.size()));
            }
            index_offset += static_cast<std::size_t>(vertices_in_face);
        }
    }

    if (data.vertices.empty() || data.indices.empty()) {
        throw std::runtime_error("OBJ '" + filename +
                                 "' produced no mesh data.");
    }
    render::generate_tangents(data);
    return data;
}

} // namespace lg::assets
