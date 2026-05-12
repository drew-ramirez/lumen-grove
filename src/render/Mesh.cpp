#include "render/Mesh.hpp"

#include "render/TangentBuilder.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>

namespace lg::render {
namespace {

template <typename T>
[[nodiscard]] std::span<const std::byte> as_bytes(std::span<const T> data)
{
    return std::as_bytes(data);
}

} // namespace

VkVertexInputBindingDescription vertex_binding_description()
{
    return VkVertexInputBindingDescription{
        .binding = 0,
        .stride = sizeof(Vertex),
        .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
    };
}

std::array<VkVertexInputAttributeDescription, 5> vertex_attribute_descriptions()
{
    return std::array{
        VkVertexInputAttributeDescription{
            .location = 0,
            .binding = 0,
            .format = VK_FORMAT_R32G32B32_SFLOAT,
            .offset = offsetof(Vertex, position),
        },
        VkVertexInputAttributeDescription{
            .location = 1,
            .binding = 0,
            .format = VK_FORMAT_R32G32B32_SFLOAT,
            .offset = offsetof(Vertex, color),
        },
        VkVertexInputAttributeDescription{
            .location = 2,
            .binding = 0,
            .format = VK_FORMAT_R32G32B32_SFLOAT,
            .offset = offsetof(Vertex, normal),
        },
        VkVertexInputAttributeDescription{
            .location = 3,
            .binding = 0,
            .format = VK_FORMAT_R32G32_SFLOAT,
            .offset = offsetof(Vertex, uv),
        },
        VkVertexInputAttributeDescription{
            .location = 4,
            .binding = 0,
            .format = VK_FORMAT_R32G32B32A32_SFLOAT,
            .offset = offsetof(Vertex, tangent),
        },
    };
}

Mesh::Mesh(vk::Buffer vertex_buffer,
           vk::Buffer index_buffer,
           std::uint32_t index_count)
    : vertex_buffer_{std::move(vertex_buffer)},
      index_buffer_{std::move(index_buffer)}, index_count_{index_count}
{
}

Mesh create_cube_mesh(const vk::Allocator& allocator, const vk::Device& device)
{
    const glm::vec3 white{1.0F, 1.0F, 1.0F};
    const std::array<Vertex, 24> vertices{
        Vertex{{-0.5F, -0.5F, -0.5F}, white, {0.0F, 0.0F, -1.0F}, {0.0F, 0.0F}},
        Vertex{{0.5F, -0.5F, -0.5F}, white, {0.0F, 0.0F, -1.0F}, {1.0F, 0.0F}},
        Vertex{{0.5F, 0.5F, -0.5F}, white, {0.0F, 0.0F, -1.0F}, {1.0F, 1.0F}},
        Vertex{{-0.5F, 0.5F, -0.5F}, white, {0.0F, 0.0F, -1.0F}, {0.0F, 1.0F}},
        Vertex{{0.5F, -0.5F, -0.5F}, white, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F}},
        Vertex{{0.5F, -0.5F, 0.5F}, white, {1.0F, 0.0F, 0.0F}, {1.0F, 0.0F}},
        Vertex{{0.5F, 0.5F, 0.5F}, white, {1.0F, 0.0F, 0.0F}, {1.0F, 1.0F}},
        Vertex{{0.5F, 0.5F, -0.5F}, white, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F}},
        Vertex{{0.5F, -0.5F, 0.5F}, white, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F}},
        Vertex{{-0.5F, -0.5F, 0.5F}, white, {0.0F, 0.0F, 1.0F}, {1.0F, 0.0F}},
        Vertex{{-0.5F, 0.5F, 0.5F}, white, {0.0F, 0.0F, 1.0F}, {1.0F, 1.0F}},
        Vertex{{0.5F, 0.5F, 0.5F}, white, {0.0F, 0.0F, 1.0F}, {0.0F, 1.0F}},
        Vertex{{-0.5F, -0.5F, 0.5F}, white, {-1.0F, 0.0F, 0.0F}, {0.0F, 0.0F}},
        Vertex{{-0.5F, -0.5F, -0.5F}, white, {-1.0F, 0.0F, 0.0F}, {1.0F, 0.0F}},
        Vertex{{-0.5F, 0.5F, -0.5F}, white, {-1.0F, 0.0F, 0.0F}, {1.0F, 1.0F}},
        Vertex{{-0.5F, 0.5F, 0.5F}, white, {-1.0F, 0.0F, 0.0F}, {0.0F, 1.0F}},
        Vertex{{-0.5F, 0.5F, -0.5F}, white, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F}},
        Vertex{{0.5F, 0.5F, -0.5F}, white, {0.0F, 1.0F, 0.0F}, {1.0F, 0.0F}},
        Vertex{{0.5F, 0.5F, 0.5F}, white, {0.0F, 1.0F, 0.0F}, {1.0F, 1.0F}},
        Vertex{{-0.5F, 0.5F, 0.5F}, white, {0.0F, 1.0F, 0.0F}, {0.0F, 1.0F}},
        Vertex{{-0.5F, -0.5F, 0.5F}, white, {0.0F, -1.0F, 0.0F}, {0.0F, 0.0F}},
        Vertex{{0.5F, -0.5F, 0.5F}, white, {0.0F, -1.0F, 0.0F}, {1.0F, 0.0F}},
        Vertex{{0.5F, -0.5F, -0.5F}, white, {0.0F, -1.0F, 0.0F}, {1.0F, 1.0F}},
        Vertex{{-0.5F, -0.5F, -0.5F}, white, {0.0F, -1.0F, 0.0F}, {0.0F, 1.0F}},
    };
    const std::array<std::uint32_t, 36> indices{
        0,  1,  2,  2,  3,  0,  4,  5,  6,  6,  7,  4,  8,  9,  10, 10, 11, 8,
        12, 13, 14, 14, 15, 12, 16, 17, 18, 18, 19, 16, 20, 21, 22, 22, 23, 20,
    };

    MeshData data{
        .vertices = std::vector<Vertex>{vertices.begin(), vertices.end()},
        .indices = std::vector<std::uint32_t>{indices.begin(), indices.end()},
    };
    generate_tangents(data);
    return create_mesh_from_data(allocator, device, data, "Cube");
}

MeshData create_uv_sphere_mesh_data(std::uint32_t segments, std::uint32_t rings)
{
    if (segments < 3U || rings < 2U) {
        throw std::runtime_error(
            "UV sphere requires at least 3 segments and 2 rings.");
    }

    MeshData data{};
    const glm::vec3 white{1.0F, 1.0F, 1.0F};
    for (std::uint32_t ring = 0; ring <= rings; ++ring) {
        const float v = static_cast<float>(ring) / static_cast<float>(rings);
        const float theta = v * static_cast<float>(std::numbers::pi);
        const float sin_theta = std::sin(theta);
        const float cos_theta = std::cos(theta);

        for (std::uint32_t segment = 0; segment <= segments; ++segment) {
            const float u =
                static_cast<float>(segment) / static_cast<float>(segments);
            const float phi = u * 2.0F * static_cast<float>(std::numbers::pi);
            const glm::vec3 normal{
                std::cos(phi) * sin_theta,
                cos_theta,
                std::sin(phi) * sin_theta,
            };
            data.vertices.push_back(Vertex{
                .position = normal * 0.5F,
                .color = white,
                .normal = normal,
                .uv = {u, v},
            });
        }
    }

    const auto stride = segments + 1U;
    for (std::uint32_t ring = 0; ring < rings; ++ring) {
        for (std::uint32_t segment = 0; segment < segments; ++segment) {
            const auto a = ring * stride + segment;
            const auto b = a + stride;
            data.indices.insert(data.indices.end(),
                                {a, b, a + 1U, a + 1U, b, b + 1U});
        }
    }

    generate_tangents(data);
    return data;
}

Mesh create_uv_sphere_mesh(const vk::Allocator& allocator,
                           const vk::Device& device)
{
    return create_mesh_from_data(
        allocator, device, create_uv_sphere_mesh_data(), "Material Sphere");
}
Mesh create_mesh_from_data(const vk::Allocator& allocator,
                           const vk::Device& device,
                           const MeshData& data,
                           std::string_view debug_name)
{
    if (data.vertices.empty() || data.indices.empty()) {
        throw std::runtime_error("Cannot create a mesh from empty data.");
    }

    auto vertex_buffer = vk::create_gpu_buffer_from_data(
        allocator,
        device,
        as_bytes(std::span{data.vertices}),
        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
        std::string{debug_name} + " Vertex Buffer");
    auto index_buffer = vk::create_gpu_buffer_from_data(
        allocator,
        device,
        as_bytes(std::span{data.indices}),
        VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
        std::string{debug_name} + " Index Buffer");

    return Mesh{std::move(vertex_buffer),
                std::move(index_buffer),
                static_cast<std::uint32_t>(data.indices.size())};
}

} // namespace lg::render
