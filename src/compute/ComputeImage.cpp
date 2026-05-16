#include "compute/ComputeImage.hpp"

namespace lg::compute {

ComputeImageStats make_compute_image_stats(
    VkExtent2D extent, VkFormat format, bool storage_format_supported) noexcept
{
    if (extent.width == 0U) {
        extent.width = 1U;
    }
    if (extent.height == 0U) {
        extent.height = 1U;
    }

    return ComputeImageStats{
        .extent = extent,
        .format = format,
        .storage_format_supported = storage_format_supported,
        .local_size = compute_image_local_size,
        .groups = make_dispatch_groups(
            DispatchExtent{.x = extent.width, .y = extent.height, .z = 1U},
            compute_image_local_size),
    };
}

} // namespace lg::compute
