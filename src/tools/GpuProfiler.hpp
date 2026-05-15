#pragma once

#include <volk.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace lg::tools {

[[nodiscard]] std::size_t
estimate_tiny_renderer_gpu_bytes(VkExtent2D swapchain_extent,
                                 std::size_t swapchain_image_count,
                                 std::uint32_t mesh_index_count,
                                 std::uint32_t texture_mip_levels);

struct GpuPassTiming {
    std::string name{};
    double gpu_time_ms{0.0};
};

struct GpuFrameProfile {
    double cpu_frame_time_ms{0.0};
    double gpu_frame_time_ms{0.0};
    std::vector<GpuPassTiming> passes{};
};

[[nodiscard]] double
sum_gpu_pass_time_ms(std::span<const GpuPassTiming> pass_timings) noexcept;
[[nodiscard]] GpuFrameProfile
make_gpu_frame_profile(double cpu_frame_time_ms,
                       std::span<const GpuPassTiming> pass_timings);

} // namespace lg::tools
