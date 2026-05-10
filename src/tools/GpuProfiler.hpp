#pragma once

#include <volk.h>

#include <cstddef>
#include <cstdint>

namespace lg::tools {

[[nodiscard]] std::size_t
estimate_tiny_renderer_gpu_bytes(VkExtent2D swapchain_extent,
                                 std::size_t swapchain_image_count,
                                 std::uint32_t mesh_index_count,
                                 std::uint32_t texture_mip_levels);

} // namespace lg::tools
