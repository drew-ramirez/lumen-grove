#include "tools/GpuProfiler.hpp"

#include "vk/Device.hpp"
#include "vk/Memory.hpp"

#include <algorithm>
#include <limits>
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

double gpu_timestamp_delta_ms(std::uint64_t start,
                              std::uint64_t end,
                              std::uint32_t valid_bits,
                              float period_ns) noexcept
{
    if (valid_bits == 0U) {
        return 0.0;
    }
    constexpr auto full_width = std::numeric_limits<std::uint64_t>::digits;
    const auto mask = valid_bits >= full_width
                          ? std::numeric_limits<std::uint64_t>::max()
                          : (std::uint64_t{1} << valid_bits) - 1U;
    const auto elapsed_ticks = (end - start) & mask;
    return static_cast<double>(elapsed_ticks) * static_cast<double>(period_ns) /
           1'000'000.0;
}

GpuProfiler::GpuProfiler(const vk::Device& device, std::size_t frame_count)
    : device_{device.logical_device()}, frames_(frame_count)
{
    const auto physical_device = device.physical_device();
    std::uint32_t family_count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(
        physical_device, &family_count, nullptr);
    std::vector<VkQueueFamilyProperties> families(family_count);
    vkGetPhysicalDeviceQueueFamilyProperties(
        physical_device, &family_count, families.data());
    const auto graphics_family = device.queue_families().graphics;
    if (graphics_family >= family_count) {
        return;
    }
    timestamp_bits_ = families[graphics_family].timestampValidBits;
    if (timestamp_bits_ == 0U) {
        return;
    }

    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(physical_device, &properties);
    timestamp_period_ns_ = properties.limits.timestampPeriod;

    const VkQueryPoolCreateInfo create_info{
        .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .queryType = VK_QUERY_TYPE_TIMESTAMP,
        .queryCount = query_count,
        .pipelineStatistics = 0,
    };
    for (auto& frame : frames_) {
        if (vkCreateQueryPool(device_, &create_info, nullptr, &frame.pool) !=
            VK_SUCCESS) {
            destroy_queries();
            return;
        }
    }
}

GpuProfiler::~GpuProfiler()
{
    destroy_queries();
}

void GpuProfiler::destroy_queries() noexcept
{
    for (auto& frame : frames_) {
        if (frame.pool != VK_NULL_HANDLE) {
            vkDestroyQueryPool(device_, frame.pool, nullptr);
            frame.pool = VK_NULL_HANDLE;
        }
    }
}

GpuProfiler::ScopedPass::ScopedPass(VkCommandBuffer command_buffer,
                                    VkQueryPool query_pool,
                                    std::uint32_t end_query) noexcept
    : command_buffer_{command_buffer}, query_pool_{query_pool},
      end_query_{end_query}
{
}

GpuProfiler::ScopedPass::~ScopedPass()
{
    if (query_pool_ != VK_NULL_HANDLE) {
        vkCmdWriteTimestamp2(command_buffer_,
                             VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT,
                             query_pool_,
                             end_query_);
    }
}

void GpuProfiler::begin_frame(VkCommandBuffer command_buffer,
                              std::size_t frame_index,
                              bool enabled)
{
    auto& frame = frames_.at(frame_index);
    frame.pass_count = 0;
    frame.complete = false;
    frame.recording = enabled && frame.pool != VK_NULL_HANDLE;
    if (!frame.recording) {
        return;
    }
    vkCmdResetQueryPool(command_buffer, frame.pool, 0, query_count);
    vkCmdWriteTimestamp2(
        command_buffer, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, frame.pool, 0);
}

GpuProfiler::ScopedPass GpuProfiler::time_pass(VkCommandBuffer command_buffer,
                                               std::size_t frame_index,
                                               std::string_view name)
{
    auto& frame = frames_.at(frame_index);
    if (!frame.recording || frame.pass_count == max_passes) {
        return ScopedPass{};
    }
    frame.pass_names[frame.pass_count] = name;
    const auto start_query = frame_query_count + 2 * frame.pass_count++;
    vkCmdWriteTimestamp2(command_buffer,
                         VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT,
                         frame.pool,
                         start_query);
    return ScopedPass{command_buffer, frame.pool, start_query + 1U};
}

void GpuProfiler::end_frame(VkCommandBuffer command_buffer,
                            std::size_t frame_index)
{
    auto& frame = frames_.at(frame_index);
    if (!frame.recording) {
        return;
    }
    vkCmdWriteTimestamp2(
        command_buffer, VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, frame.pool, 1);
    frame.complete = true;
    frame.recording = false;
}

std::optional<GpuFrameProfile>
GpuProfiler::read_completed_frame(std::size_t frame_index) const
{
    const auto& frame = frames_.at(frame_index);
    if (!frame.complete) {
        return std::nullopt;
    }
    std::array<std::uint64_t, query_count> ticks{};
    const auto written_query_count = frame_query_count + 2 * frame.pass_count;
    const auto result = vkGetQueryPoolResults(device_,
                                              frame.pool,
                                              0,
                                              written_query_count,
                                              ticks.size() * sizeof(ticks[0]),
                                              ticks.data(),
                                              sizeof(ticks[0]),
                                              VK_QUERY_RESULT_64_BIT);
    if (result != VK_SUCCESS) {
        return std::nullopt;
    }
    const auto duration_ms = [&](std::uint32_t start, std::uint32_t end) {
        return gpu_timestamp_delta_ms(
            ticks[start], ticks[end], timestamp_bits_, timestamp_period_ns_);
    };
    GpuFrameProfile profile{.gpu_frame_time_ms = duration_ms(0, 1)};
    profile.passes.reserve(frame.pass_count);
    for (std::uint32_t pass = 0; pass < frame.pass_count; ++pass) {
        const auto start = frame_query_count + 2 * pass;
        profile.passes.push_back(GpuPassTiming{
            .name = frame.pass_names[pass],
            .gpu_time_ms = duration_ms(start, start + 1U),
        });
    }
    return profile;
}

GpuMemoryBudget read_gpu_memory_budget(const vk::Allocator& allocator,
                                       std::uint32_t frame_index) noexcept
{
    const auto handle = allocator.handle();
    if (handle == VK_NULL_HANDLE) {
        return {};
    }

    vmaSetCurrentFrameIndex(handle, frame_index);
    const VkPhysicalDeviceMemoryProperties* memory_properties = nullptr;
    vmaGetMemoryProperties(handle, &memory_properties);
    std::array<VmaBudget, VK_MAX_MEMORY_HEAPS> budgets{};
    vmaGetHeapBudgets(handle, budgets.data());

    GpuMemoryBudget profile{
        .heap_count = memory_properties->memoryHeapCount,
        .driver_reported = allocator.has_memory_budget_extension(),
    };
    for (std::uint32_t heap = 0; heap < profile.heap_count; ++heap) {
        profile.heaps[heap] = GpuHeapBudget{
            .usage_bytes = budgets[heap].usage,
            .budget_bytes = budgets[heap].budget,
            .device_local = (memory_properties->memoryHeaps[heap].flags &
                             VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0,
        };
    }
    return profile;
}

} // namespace lg::tools
