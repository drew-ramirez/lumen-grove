#include "render/Mesh.hpp"

#include <cstddef>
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

std::array<VkVertexInputAttributeDescription, 2> vertex_attribute_descriptions()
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
    const std::array<Vertex, 8> vertices{
        Vertex{{-0.5F, -0.5F, -0.5F}, {0.95F, 0.18F, 0.16F}},
        Vertex{{0.5F, -0.5F, -0.5F}, {0.12F, 0.74F, 0.35F}},
        Vertex{{0.5F, 0.5F, -0.5F}, {0.15F, 0.38F, 0.96F}},
        Vertex{{-0.5F, 0.5F, -0.5F}, {0.95F, 0.82F, 0.22F}},
        Vertex{{-0.5F, -0.5F, 0.5F}, {0.96F, 0.45F, 0.15F}},
        Vertex{{0.5F, -0.5F, 0.5F}, {0.24F, 0.78F, 0.86F}},
        Vertex{{0.5F, 0.5F, 0.5F}, {0.76F, 0.42F, 0.95F}},
        Vertex{{-0.5F, 0.5F, 0.5F}, {0.88F, 0.88F, 0.92F}},
    };
    const std::array<std::uint32_t, 36> indices{
        0, 1, 2, 2, 3, 0, 1, 5, 6, 6, 2, 1, 5, 4, 7, 7, 6, 5,
        4, 0, 3, 3, 7, 4, 3, 2, 6, 6, 7, 3, 4, 5, 1, 1, 0, 4,
    };

    auto vertex_buffer =
        vk::create_gpu_buffer_from_data(allocator,
                                        device,
                                        as_bytes(std::span{vertices}),
                                        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                        "Cube Vertex Buffer");
    auto index_buffer =
        vk::create_gpu_buffer_from_data(allocator,
                                        device,
                                        as_bytes(std::span{indices}),
                                        VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                                        "Cube Index Buffer");

    return Mesh{std::move(vertex_buffer),
                std::move(index_buffer),
                static_cast<std::uint32_t>(indices.size())};
}

} // namespace lg::render
