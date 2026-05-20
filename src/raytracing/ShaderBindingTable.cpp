#include "raytracing/ShaderBindingTable.hpp"

namespace lg::rt {
namespace {

[[nodiscard]] VkDeviceSize region_size(VkDeviceSize stride,
                                       std::uint32_t count,
                                       VkDeviceSize base_alignment) noexcept
{
    return align_up(stride * count, base_alignment);
}

} // namespace

VkDeviceSize align_up(VkDeviceSize value, VkDeviceSize alignment) noexcept
{
    if (alignment <= 1U) {
        return value;
    }
    return ((value + alignment - 1U) / alignment) * alignment;
}

ShaderBindingTableLayout
make_shader_binding_table_layout(const RayTracingLimits& limits,
                                 SbtGroupCounts groups,
                                 VkDeviceAddress base_address) noexcept
{
    const VkDeviceSize stride = align_up(limits.shader_group_handle_size,
                                         limits.shader_group_handle_alignment);
    const VkDeviceSize base_alignment = limits.shader_group_base_alignment;

    ShaderBindingTableLayout layout{
        .record_stride = stride,
    };

    VkDeviceAddress cursor = base_address;
    layout.raygen = VkStridedDeviceAddressRegionKHR{
        .deviceAddress = cursor,
        .stride = stride,
        .size = region_size(stride, groups.raygen, base_alignment),
    };
    cursor += layout.raygen.size;

    layout.miss = VkStridedDeviceAddressRegionKHR{
        .deviceAddress = cursor,
        .stride = stride,
        .size = region_size(stride, groups.miss, base_alignment),
    };
    cursor += layout.miss.size;

    layout.hit = VkStridedDeviceAddressRegionKHR{
        .deviceAddress = cursor,
        .stride = stride,
        .size = region_size(stride, groups.hit, base_alignment),
    };
    cursor += layout.hit.size;

    layout.callable = VkStridedDeviceAddressRegionKHR{
        .deviceAddress = cursor,
        .stride = groups.callable == 0U ? 0U : stride,
        .size = region_size(stride, groups.callable, base_alignment),
    };
    layout.total_size = layout.raygen.size + layout.miss.size +
                        layout.hit.size + layout.callable.size;
    return layout;
}

} // namespace lg::rt
