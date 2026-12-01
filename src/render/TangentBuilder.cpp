#include "render/TangentBuilder.hpp"

#include <mikktspace.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include <glm/geometric.hpp>

namespace lg::render {
namespace {

[[nodiscard]] glm::vec3 unit_normal(glm::vec3 normal)
{
    const auto length_squared = glm::dot(normal, normal);
    return std::isfinite(length_squared) && length_squared > 0.00000001F
               ? normal / std::sqrt(length_squared)
               : glm::vec3{0.0F, 1.0F, 0.0F};
}

[[nodiscard]] glm::vec4 fallback_tangent(glm::vec3 normal)
{
    const auto n = unit_normal(normal);
    const auto reference = std::abs(n.y) < 0.9F ? glm::vec3{0.0F, 1.0F, 0.0F}
                                                : glm::vec3{1.0F, 0.0F, 0.0F};
    return {glm::normalize(glm::cross(reference, n)), 1.0F};
}

[[nodiscard]] bool valid_indices(const MeshData& mesh, std::size_t first)
{
    return mesh.indices[first] < mesh.vertices.size() &&
           mesh.indices[first + 1U] < mesh.vertices.size() &&
           mesh.indices[first + 2U] < mesh.vertices.size();
}

[[nodiscard]] bool has_tangent_space(const MeshData& mesh, std::size_t first)
{
    const auto& a = mesh.vertices[mesh.indices[first]];
    const auto& b = mesh.vertices[mesh.indices[first + 1U]];
    const auto& c = mesh.vertices[mesh.indices[first + 2U]];
    const auto uv_ab = b.uv - a.uv;
    const auto uv_ac = c.uv - a.uv;
    const auto uv_area = uv_ab.x * uv_ac.y - uv_ab.y * uv_ac.x;
    const auto area =
        glm::cross(b.position - a.position, c.position - a.position);
    const auto area_squared = glm::dot(area, area);
    return std::isfinite(uv_area) && uv_area != 0.0F &&
           std::isfinite(area_squared) && area_squared > 0.0F;
}

struct TangentCorners {
    const MeshData& mesh;
    std::vector<std::size_t> faces;
    std::vector<glm::vec4> tangents;

    [[nodiscard]] std::size_t offset(int face, int corner) const
    {
        return faces[static_cast<std::size_t>(face)] +
               static_cast<std::size_t>(corner);
    }

    [[nodiscard]] const Vertex& vertex(int face, int corner) const
    {
        return mesh.vertices[mesh.indices[offset(face, corner)]];
    }
};

[[nodiscard]] TangentCorners& corners(const SMikkTSpaceContext* context)
{
    return *static_cast<TangentCorners*>(context->m_pUserData);
}

void generate_corner_tangents(TangentCorners& job)
{
    if (job.faces.empty()) {
        return;
    }
    // MikkTSpace packs the face and corner into one signed int.
    if (job.faces.size() >
        static_cast<std::size_t>(std::numeric_limits<int>::max() / 4)) {
        throw std::overflow_error(
            "Mesh has too many faces to generate tangents.");
    }
    SMikkTSpaceInterface interface{
        .m_getNumFaces =
            [](const SMikkTSpaceContext* context) {
                return static_cast<int>(corners(context).faces.size());
            },
        .m_getNumVerticesOfFace = [](const SMikkTSpaceContext*,
                                     int) { return 3; },
        .m_getPosition =
            [](const SMikkTSpaceContext* context,
               float* output,
               int face,
               int corner) {
                const auto& p = corners(context).vertex(face, corner).position;
                output[0] = p.x;
                output[1] = p.y;
                output[2] = p.z;
            },
        .m_getNormal =
            [](const SMikkTSpaceContext* context,
               float* output,
               int face,
               int corner) {
                const auto n =
                    unit_normal(corners(context).vertex(face, corner).normal);
                output[0] = n.x;
                output[1] = n.y;
                output[2] = n.z;
            },
        .m_getTexCoord =
            [](const SMikkTSpaceContext* context,
               float* output,
               int face,
               int corner) {
                const auto& uv = corners(context).vertex(face, corner).uv;
                output[0] = uv.x;
                output[1] = uv.y;
            },
        .m_setTSpaceBasic =
            [](const SMikkTSpaceContext* context,
               const float* tangent,
               float sign,
               int face,
               int corner) {
                auto& corner_data = corners(context);
                const glm::vec3 t{tangent[0], tangent[1], tangent[2]};
                const auto length_squared = glm::dot(t, t);
                if (std::isfinite(length_squared) && length_squared > 0.0F) {
                    corner_data.tangents[corner_data.offset(face, corner)] =
                        glm::vec4{t, sign};
                }
            },
        .m_setTSpace = nullptr,
    };
    const SMikkTSpaceContext context{
        .m_pInterface = &interface,
        .m_pUserData = &job,
    };
    if (genTangSpaceDefault(&context) == 0) {
        throw std::runtime_error(
            "Failed to generate MikkTSpace mesh tangents.");
    }
}

} // namespace

void generate_tangents(MeshData& data)
{
    TangentCorners job{
        .mesh = data,
        .faces = {},
        .tangents =
            std::vector<glm::vec4>(data.indices.size(), glm::vec4{0.0F}),
    };
    job.faces.reserve(data.indices.size() / 3U);
    for (std::size_t first = 0; first + 2U < data.indices.size(); first += 3U) {
        if (valid_indices(data, first) && has_tangent_space(data, first)) {
            job.faces.push_back(first);
        }
    }
    generate_corner_tangents(job);

    // The first frame for each vertex keeps its index. Additional frames need
    // distinct vertices so each triangle interpolates the correct tangent.
    const auto vertex_count = data.vertices.size();
    std::vector<glm::vec4> primary(vertex_count, glm::vec4{0.0F});
    auto indices = data.indices;
    std::vector<Vertex> split_vertices;
    std::unordered_multimap<std::uint32_t, std::size_t> splits;
    for (std::size_t first = 0; first + 2U < indices.size(); first += 3U) {
        if (!valid_indices(data, first)) {
            continue;
        }
        for (std::size_t corner = first; corner < first + 3U; ++corner) {
            const auto original = data.indices[corner];
            const auto& vertex = data.vertices[original];
            auto tangent = job.tangents[corner];
            if (tangent.w == 0.0F) {
                tangent = fallback_tangent(vertex.normal);
            }
            if (primary[original].w == 0.0F) {
                primary[original] = tangent;
            } else if (primary[original] != tangent) {
                const auto [begin, end] = splits.equal_range(original);
                auto matching = begin;
                while (matching != end &&
                       split_vertices[matching->second].tangent != tangent) {
                    ++matching;
                }
                if (matching == end) {
                    if (vertex_count + split_vertices.size() >
                        std::numeric_limits<std::uint32_t>::max()) {
                        throw std::overflow_error("Mesh tangent seams exceed "
                                                  "the vertex index range.");
                    }
                    matching = splits.emplace(original, split_vertices.size());
                    split_vertices.push_back(vertex);
                    split_vertices.back().tangent = tangent;
                }
                indices[corner] =
                    static_cast<std::uint32_t>(vertex_count + matching->second);
            }
        }
    }

    data.vertices.reserve(vertex_count + split_vertices.size());
    for (std::size_t index = 0; index < vertex_count; ++index) {
        auto& vertex = data.vertices[index];
        vertex.tangent = primary[index].w == 0.0F
                             ? fallback_tangent(vertex.normal)
                             : primary[index];
    }
    data.vertices.insert(
        data.vertices.end(), split_vertices.begin(), split_vertices.end());
    data.indices.swap(indices);
}

} // namespace lg::render
