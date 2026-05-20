#pragma once

#include "raytracing/RayTracingCapabilities.hpp"

#include <span>
#include <string>
#include <vector>

#include <volk.h>

namespace lg::rt {

struct RayTracingDeviceQuery {
    RayTracingCapabilities capabilities{};
    std::vector<std::string> device_extensions{};
};

[[nodiscard]] RayTracingExtensionSupport
ray_tracing_extension_support_from_names(std::span<const char* const> names);
[[nodiscard]] RayTracingDeviceQuery
query_optional_vulkan_ray_tracing_capabilities(VkPhysicalDevice physical_device,
                                               bool force_disabled = false);

} // namespace lg::rt
