#include "render/TangentBuilder.hpp"

#include <cstddef>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace lg::render {
namespace {

[[nodiscard]] glm::vec3 fallback_tangent(glm::vec3 normal)
{
    const glm::vec3 n = glm::length(normal) > 0.0001F
                            ? glm::normalize(normal)
                            : glm::vec3{0.0F, 1.0F, 0.0F};
    const glm::vec3 reference = glm::abs(n.y) < 0.9F
                                    ? glm::vec3{0.0F, 1.0F, 0.0F}
                                    : glm::vec3{1.0F, 0.0F, 0.0F};
    return glm::normalize(glm::cross(reference, n));
}

void accumulate_triangle(const Vertex& v0,
                         const Vertex& v1,
                         const Vertex& v2,
                         glm::vec3& tangent,
                         glm::vec3& bitangent)
{
    const glm::vec3 edge1 = v1.position - v0.position;
    const glm::vec3 edge2 = v2.position - v0.position;
    const glm::vec2 delta_uv1 = v1.uv - v0.uv;
    const glm::vec2 delta_uv2 = v2.uv - v0.uv;
    const float determinant =
        delta_uv1.x * delta_uv2.y - delta_uv1.y * delta_uv2.x;

    if (glm::abs(determinant) <= 0.000001F) {
        tangent = fallback_tangent(v0.normal);
        bitangent = glm::cross(v0.normal, tangent);
        return;
    }

    const float inverse = 1.0F / determinant;
    tangent = (edge1 * delta_uv2.y - edge2 * delta_uv1.y) * inverse;
    bitangent = (edge2 * delta_uv1.x - edge1 * delta_uv2.x) * inverse;
}

} // namespace

void generate_tangents(MeshData& data)
{
    std::vector<glm::vec3> tangents(data.vertices.size(), glm::vec3{0.0F});
    std::vector<glm::vec3> bitangents(data.vertices.size(), glm::vec3{0.0F});

    for (std::size_t index = 0; index + 2U < data.indices.size(); index += 3U) {
        const auto i0 = data.indices[index];
        const auto i1 = data.indices[index + 1U];
        const auto i2 = data.indices[index + 2U];
        if (i0 >= data.vertices.size() || i1 >= data.vertices.size() ||
            i2 >= data.vertices.size()) {
            continue;
        }

        glm::vec3 tangent{};
        glm::vec3 bitangent{};
        accumulate_triangle(data.vertices[i0],
                            data.vertices[i1],
                            data.vertices[i2],
                            tangent,
                            bitangent);
        tangents[i0] += tangent;
        tangents[i1] += tangent;
        tangents[i2] += tangent;
        bitangents[i0] += bitangent;
        bitangents[i1] += bitangent;
        bitangents[i2] += bitangent;
    }

    for (std::size_t index = 0; index < data.vertices.size(); ++index) {
        auto& vertex = data.vertices[index];
        const glm::vec3 normal = glm::length(vertex.normal) > 0.0001F
                                     ? glm::normalize(vertex.normal)
                                     : glm::vec3{0.0F, 1.0F, 0.0F};
        glm::vec3 tangent = tangents[index];
        if (glm::length(tangent) <= 0.0001F) {
            tangent = fallback_tangent(normal);
        }
        tangent = glm::normalize(tangent - normal * glm::dot(normal, tangent));
        const float handedness =
            glm::dot(glm::cross(normal, tangent), bitangents[index]) < 0.0F
                ? -1.0F
                : 1.0F;
        vertex.tangent = glm::vec4{tangent, handedness};
    }
}

} // namespace lg::render
