#pragma once

#include <volk.h>

#include <cstddef>
#include <cstdint>
#include <span>

#include <glm/vec4.hpp>

namespace lg::compute {

struct GpuParticle {
    glm::vec4 position_lifetime{};
    glm::vec4 velocity_size{};
    glm::vec4 color{1.0F};
};

struct BufferUpdateElement {
    glm::vec4 value{};
};

struct StorageBufferDesc {
    VkDeviceSize element_size{0};
    std::uint32_t element_count{0};
    VkDeviceSize byte_size{0};
    VkBufferUsageFlags usage{0};
};

[[nodiscard]] VkDeviceSize
storage_buffer_byte_size(VkDeviceSize element_size,
                         std::uint32_t element_count) noexcept;
[[nodiscard]] StorageBufferDesc
make_storage_buffer_desc(VkDeviceSize element_size,
                         std::uint32_t element_count) noexcept;
[[nodiscard]] StorageBufferDesc
make_readback_buffer_desc(VkDeviceSize element_size,
                          std::uint32_t element_count) noexcept;

template <typename T>
[[nodiscard]] std::span<const std::byte>
as_storage_bytes(std::span<const T> values) noexcept
{
    return std::as_bytes(values);
}

} // namespace lg::compute
