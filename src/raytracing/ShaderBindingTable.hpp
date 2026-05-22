#pragma once

#include "raytracing/RayTracingCapabilities.hpp"

#include <cstdint>

#include <volk.h>

namespace lg::rt {

struct SbtGroupCounts {
    std::uint32_t raygen{1U};
    std::uint32_t miss{1U};
    std::uint32_t hit{1U};
    std::uint32_t callable{0U};
};

struct ShaderBindingTableLayout {
    VkDeviceSize record_stride{0U};
    VkDeviceSize total_size{0U};
    VkStridedDeviceAddressRegionKHR raygen{};
    VkStridedDeviceAddressRegionKHR miss{};
    VkStridedDeviceAddressRegionKHR hit{};
    VkStridedDeviceAddressRegionKHR callable{};
};

[[nodiscard]] VkDeviceSize align_up(VkDeviceSize value,
                                    VkDeviceSize alignment) noexcept;
[[nodiscard]] ShaderBindingTableLayout
make_shader_binding_table_layout(const RayTracingLimits& limits,
                                 SbtGroupCounts groups,
                                 VkDeviceAddress base_address = 0U) noexcept;

} // namespace lg::rt
