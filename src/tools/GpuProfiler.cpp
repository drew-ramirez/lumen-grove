#include "tools/GpuProfiler.hpp"

#include <algorithm>
#include <numeric>

namespace lg::tools {

std::size_t estimate_tiny_renderer_gpu_bytes(VkExtent2D swapchain_extent,
                                             std::size_t swapchain_image_count,
                                             std::uint32_t mesh_index_count,
                                             std::uint32_t texture_mip_levels)
{
    constexpr std::size_t rgba8_bytes = 4;
    constexpr std::size_t depth_bytes = 4;
    constexpr std::size_t conservative_vertex_bytes = 44;
    constexpr std::size_t index_bytes = 4;
    constexpr std::size_t checker_base_bytes = 4 * 4 * rgba8_bytes;

    const auto pixels = static_cast<std::size_t>(swapchain_extent.width) *
                        static_cast<std::size_t>(swapchain_extent.height);
    const auto swapchain_bytes =
        pixels * rgba8_bytes * std::max<std::size_t>(swapchain_image_count, 1);
    const auto depth_image_bytes = pixels * depth_bytes;
    const auto mesh_bytes = static_cast<std::size_t>(mesh_index_count) *
                            (conservative_vertex_bytes + index_bytes);
    const auto texture_bytes =
        checker_base_bytes *
        std::max<std::size_t>(static_cast<std::size_t>(texture_mip_levels), 1);

    return swapchain_bytes + depth_image_bytes + mesh_bytes + texture_bytes;
}

double
sum_gpu_pass_time_ms(std::span<const GpuPassTiming> pass_timings) noexcept
{
    return std::accumulate(pass_timings.begin(),
                           pass_timings.end(),
                           0.0,
                           [](double total, const GpuPassTiming& timing) {
                               return total + std::max(timing.gpu_time_ms, 0.0);
                           });
}

GpuFrameProfile
make_gpu_frame_profile(double cpu_frame_time_ms,
                       std::span<const GpuPassTiming> pass_timings)
{
    return GpuFrameProfile{
        .cpu_frame_time_ms = cpu_frame_time_ms,
        .gpu_frame_time_ms = sum_gpu_pass_time_ms(pass_timings),
        .passes = std::vector<GpuPassTiming>{pass_timings.begin(),
                                             pass_timings.end()},
    };
}

} // namespace lg::tools
