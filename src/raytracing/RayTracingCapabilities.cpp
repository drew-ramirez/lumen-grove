#include "raytracing/RayTracingCapabilities.hpp"

namespace lg::rt {

bool supports_acceleration_structures(
    const RayTracingCapabilities& capabilities) noexcept
{
    return !capabilities.force_disabled &&
           capabilities.extensions.acceleration_structure &&
           capabilities.extensions.buffer_device_address &&
           capabilities.features.acceleration_structure &&
           capabilities.features.buffer_device_address;
}

bool supports_ray_tracing_pipeline(
    const RayTracingCapabilities& capabilities) noexcept
{
    return supports_acceleration_structures(capabilities) &&
           capabilities.extensions.ray_tracing_pipeline &&
           capabilities.extensions.deferred_host_operations &&
           capabilities.extensions.spirv_1_4 &&
           capabilities.extensions.shader_float_controls &&
           capabilities.features.ray_tracing_pipeline &&
           capabilities.limits.shader_group_handle_size > 0U &&
           capabilities.limits.shader_group_handle_alignment > 0U &&
           capabilities.limits.shader_group_base_alignment > 0U &&
           capabilities.limits.max_ray_recursion_depth > 0U;
}

bool supports_ray_query(const RayTracingCapabilities& capabilities) noexcept
{
    return supports_acceleration_structures(capabilities) &&
           capabilities.extensions.ray_query && capabilities.features.ray_query;
}

RayTracingMode
classify_ray_tracing_mode(const RayTracingCapabilities& capabilities) noexcept
{
    if (supports_ray_tracing_pipeline(capabilities)) {
        return RayTracingMode::rt_pipeline;
    }
    if (supports_ray_query(capabilities)) {
        return RayTracingMode::ray_query_only;
    }
    if (capabilities.compute_path_tracer_available) {
        return RayTracingMode::compute_path_tracing_only;
    }
    return RayTracingMode::no_rt;
}

std::vector<std::string> missing_ray_tracing_pipeline_requirements(
    const RayTracingCapabilities& capabilities)
{
    std::vector<std::string> missing{};
    if (capabilities.force_disabled) {
        missing.emplace_back("forced disabled");
    }
    if (!capabilities.extensions.acceleration_structure) {
        missing.emplace_back("VK_KHR_acceleration_structure");
    }
    if (!capabilities.extensions.ray_tracing_pipeline) {
        missing.emplace_back("VK_KHR_ray_tracing_pipeline");
    }
    if (!capabilities.extensions.buffer_device_address) {
        missing.emplace_back("VK_KHR_buffer_device_address");
    }
    if (!capabilities.extensions.deferred_host_operations) {
        missing.emplace_back("VK_KHR_deferred_host_operations");
    }
    if (!capabilities.extensions.spirv_1_4) {
        missing.emplace_back("VK_KHR_spirv_1_4");
    }
    if (!capabilities.extensions.shader_float_controls) {
        missing.emplace_back("VK_KHR_shader_float_controls");
    }
    if (!capabilities.features.acceleration_structure) {
        missing.emplace_back("accelerationStructure feature");
    }
    if (!capabilities.features.ray_tracing_pipeline) {
        missing.emplace_back("rayTracingPipeline feature");
    }
    if (!capabilities.features.buffer_device_address) {
        missing.emplace_back("bufferDeviceAddress feature");
    }
    if (capabilities.limits.shader_group_handle_size == 0U) {
        missing.emplace_back("shaderGroupHandleSize");
    }
    if (capabilities.limits.shader_group_handle_alignment == 0U) {
        missing.emplace_back("shaderGroupHandleAlignment");
    }
    if (capabilities.limits.shader_group_base_alignment == 0U) {
        missing.emplace_back("shaderGroupBaseAlignment");
    }
    if (capabilities.limits.max_ray_recursion_depth == 0U) {
        missing.emplace_back("maxRayRecursionDepth");
    }
    return missing;
}

std::string ray_tracing_mode_name(RayTracingMode mode)
{
    switch (mode) {
    case RayTracingMode::no_rt:
        return "no RT";
    case RayTracingMode::ray_query_only:
        return "ray query only";
    case RayTracingMode::rt_pipeline:
        return "RT pipeline";
    case RayTracingMode::compute_path_tracing_only:
        return "compute path tracing only";
    }
    return "unknown";
}

} // namespace lg::rt
