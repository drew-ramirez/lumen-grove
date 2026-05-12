#pragma once

#include "vk/Buffer.hpp"

#include <volk.h>

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::render {

struct Vertex {
    glm::vec3 position{};
    glm::vec3 color{};
    glm::vec3 normal{0.0F, 1.0F, 0.0F};
    glm::vec2 uv{};
    glm::vec4 tangent{1.0F, 0.0F, 0.0F, 1.0F};
};

[[nodiscard]] VkVertexInputBindingDescription vertex_binding_description();
[[nodiscard]] std::array<VkVertexInputAttributeDescription, 5>
vertex_attribute_descriptions();

struct MeshData {
    std::vector<Vertex> vertices{};
    std::vector<std::uint32_t> indices{};
};

class Mesh {
  public:
    Mesh() = default;
    Mesh(vk::Buffer vertex_buffer,
         vk::Buffer index_buffer,
         std::uint32_t index_count);

    [[nodiscard]] VkBuffer vertex_buffer() const noexcept
    {
        return vertex_buffer_.handle();
    }
    [[nodiscard]] VkBuffer index_buffer() const noexcept
    {
        return index_buffer_.handle();
    }
    [[nodiscard]] std::uint32_t index_count() const noexcept
    {
        return index_count_;
    }

  private:
    vk::Buffer vertex_buffer_{};
    vk::Buffer index_buffer_{};
    std::uint32_t index_count_{0};
};

[[nodiscard]] Mesh create_cube_mesh(const vk::Allocator& allocator,
                                    const vk::Device& device);
[[nodiscard]] MeshData create_uv_sphere_mesh_data(std::uint32_t segments = 32,
                                                  std::uint32_t rings = 16);
[[nodiscard]] Mesh create_uv_sphere_mesh(const vk::Allocator& allocator,
                                         const vk::Device& device);
[[nodiscard]] Mesh create_mesh_from_data(const vk::Allocator& allocator,
                                         const vk::Device& device,
                                         const MeshData& data,
                                         std::string_view debug_name);

} // namespace lg::render
