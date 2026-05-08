#pragma once

#include <volk.h>

namespace lg::vk {

[[nodiscard]] VkSemaphore create_binary_semaphore(VkDevice device);
[[nodiscard]] VkFence create_signaled_fence(VkDevice device);

} // namespace lg::vk
