#pragma once

#include <volk.h>

#include <cstdint>

namespace lg::vk {

[[nodiscard]] VkCommandPool
create_command_pool(VkDevice device, std::uint32_t queue_family_index);
[[nodiscard]] VkCommandBuffer
allocate_primary_command_buffer(VkDevice device, VkCommandPool command_pool);

} // namespace lg::vk
