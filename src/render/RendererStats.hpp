#pragma once

#include "tools/GpuProfiler.hpp"

#include <volk.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace lg::render {

struct RendererStats {
    double frame_time_ms{0.0};
    double fps{0.0};
    VkFormat swapchain_format{VK_FORMAT_UNDEFINED};
    VkFormat hdr_color_format{VK_FORMAT_UNDEFINED};
    VkExtent2D swapchain_extent{};
    std::size_t swapchain_image_count{0};
    std::uint32_t draw_count{0};
    std::uint32_t submitted_draw_count{0};
    std::uint32_t instance_count{0};
    std::uint32_t visible_instance_count{0};
    std::uint32_t scene_primitive_count{0};
    std::uint32_t scene_material_count{0};
    std::uint32_t scene_texture_count{0};
    double gpu_frame_time_ms{0.0};
    std::uint32_t gpu_timed_pass_count{0};
    std::uint32_t directional_light_count{0};
    std::uint32_t point_light_count{0};
    std::uint32_t texture_mip_levels{0};
    std::uint32_t shadow_resolution{0};
    bool shadows_enabled{false};
    VkExtent2D bloom_extent{};
    bool bloom_enabled{false};
    std::size_t asset_count{0};
    std::size_t pipeline_count{0};
    std::size_t estimated_gpu_bytes{0};
    std::span<const tools::GpuPassTiming> gpu_pass_timings{};
    tools::GpuMemoryBudget gpu_memory{};
    bool gpu_timestamps_supported{false};
};

} // namespace lg::render
