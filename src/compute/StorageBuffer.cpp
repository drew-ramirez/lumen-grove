#include "compute/StorageBuffer.hpp"

#include <limits>

namespace lg::compute {

VkDeviceSize storage_buffer_byte_size(VkDeviceSize element_size,
                                      std::uint32_t element_count) noexcept
{
    if (element_size == 0U || element_count == 0U) {
        return 0U;
    }
    const auto max_size = std::numeric_limits<VkDeviceSize>::max();
    if (element_size > max_size / element_count) {
        return max_size;
    }
    return element_size * element_count;
}

StorageBufferDesc make_storage_buffer_desc(VkDeviceSize element_size,
                                           std::uint32_t element_count) noexcept
{
    return StorageBufferDesc{
        .element_size = element_size,
        .element_count = element_count,
        .byte_size = storage_buffer_byte_size(element_size, element_count),
        .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                 VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                 VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
    };
}

StorageBufferDesc
make_readback_buffer_desc(VkDeviceSize element_size,
                          std::uint32_t element_count) noexcept
{
    return StorageBufferDesc{
        .element_size = element_size,
        .element_count = element_count,
        .byte_size = storage_buffer_byte_size(element_size, element_count),
        .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
    };
}

} // namespace lg::compute
