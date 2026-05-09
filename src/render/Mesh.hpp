#pragma once

#include "vk/Buffer.hpp"

#include <volk.h>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include <glm/vec3.hpp>

namespace lg::render {

struct Vertex {
    glm::vec3 position{};
    glm::vec3 color{};
};

[[nodiscard]] VkVertexInputBindingDescription vertex_binding_description();
[[nodiscard]] std::array<VkVertexInputAttributeDescription, 2>
vertex_attribute_descriptions();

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

} // namespace lg::render
