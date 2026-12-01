#pragma once

#include <volk.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace lg::vk {
class Allocator;
class Device;
} // namespace lg::vk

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

[[nodiscard]] double gpu_timestamp_delta_ms(std::uint64_t start,
                                            std::uint64_t end,
                                            std::uint32_t valid_bits,
                                            float period_ns) noexcept;

class GpuProfiler {
  public:
    GpuProfiler(const vk::Device& device, std::size_t frame_count);
    ~GpuProfiler();

    GpuProfiler(const GpuProfiler&) = delete;
    GpuProfiler& operator=(const GpuProfiler&) = delete;
    [[nodiscard]] bool timestamps_supported() const noexcept
    {
        return timestamp_bits_ != 0;
    }

    class ScopedPass {
      public:
        ~ScopedPass();

        ScopedPass(const ScopedPass&) = delete;
        ScopedPass& operator=(const ScopedPass&) = delete;

      private:
        friend class GpuProfiler;
        ScopedPass() = default;
        ScopedPass(VkCommandBuffer command_buffer,
                   VkQueryPool query_pool,
                   std::uint32_t end_query) noexcept;

        VkCommandBuffer command_buffer_{VK_NULL_HANDLE};
        VkQueryPool query_pool_{VK_NULL_HANDLE};
        std::uint32_t end_query_{0};
    };

    void begin_frame(VkCommandBuffer command_buffer,
                     std::size_t frame_index,
                     bool enabled = true);
    [[nodiscard]] ScopedPass time_pass(VkCommandBuffer command_buffer,
                                       std::size_t frame_index,
                                       std::string_view name);
    void end_frame(VkCommandBuffer command_buffer, std::size_t frame_index);

    // Read after the fence for this frame slot has signaled.
    [[nodiscard]] std::optional<GpuFrameProfile>
    read_completed_frame(std::size_t frame_index) const;

  private:
    static constexpr std::uint32_t max_passes = 32;
    static constexpr std::uint32_t frame_query_count = 2;
    static constexpr std::uint32_t query_count =
        frame_query_count + 2 * max_passes;

    struct FrameQueries {
        VkQueryPool pool{VK_NULL_HANDLE};
        std::array<std::string, max_passes> pass_names{};
        std::uint32_t pass_count{0};
        bool recording{false};
        bool complete{false};
    };

    void destroy_queries() noexcept;

    VkDevice device_{VK_NULL_HANDLE};
    std::uint32_t timestamp_bits_{0};
    float timestamp_period_ns_{0.0F};
    std::vector<FrameQueries> frames_{};
};

struct GpuHeapBudget {
    VkDeviceSize usage_bytes{0};
    VkDeviceSize budget_bytes{0};
    bool device_local{false};
};

struct GpuMemoryBudget {
    std::array<GpuHeapBudget, VK_MAX_MEMORY_HEAPS> heaps{};
    std::uint32_t heap_count{0};
    bool driver_reported{false};
};

[[nodiscard]] GpuMemoryBudget
read_gpu_memory_budget(const vk::Allocator& allocator,
                       std::uint32_t frame_index) noexcept;

} // namespace lg::tools
