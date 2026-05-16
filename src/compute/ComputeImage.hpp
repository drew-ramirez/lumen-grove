#pragma once

#include "compute/Dispatch.hpp"

#include <volk.h>

#include <cstdint>

namespace lg::compute {

inline constexpr WorkgroupSize compute_image_local_size{16U, 16U, 1U};

struct ComputeImageSettings {
    bool enabled{true};
    std::uint32_t debug_mode{0U};
};

struct ComputeImageStats {
    VkExtent2D extent{1U, 1U};
    VkFormat format{VK_FORMAT_UNDEFINED};
    bool storage_format_supported{false};
    WorkgroupSize local_size{compute_image_local_size};
    DispatchGroups groups{1U, 1U, 1U};
};

[[nodiscard]] ComputeImageStats make_compute_image_stats(
    VkExtent2D extent, VkFormat format, bool storage_format_supported) noexcept;

} // namespace lg::compute
