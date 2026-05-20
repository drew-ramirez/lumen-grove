#include "raytracing/RayTracingContext.hpp"

#include <algorithm>
#include <cstring>

namespace lg::rt {
namespace {

[[nodiscard]] bool contains_extension(std::span<const char* const> names,
                                      const char* required) noexcept
{
    return std::ranges::any_of(names, [required](const char* name) {
        return std::strcmp(name, required) == 0;
    });
}

[[nodiscard]] std::vector<const char*>
extension_name_views(const std::vector<VkExtensionProperties>& extensions)
{
    std::vector<const char*> names{};
    names.reserve(extensions.size());
    for (const auto& extension : extensions) {
        names.push_back(extension.extensionName);
    }
    return names;
}

} // namespace

RayTracingExtensionSupport
ray_tracing_extension_support_from_names(std::span<const char* const> names)
{
    return RayTracingExtensionSupport{
        .acceleration_structure = contains_extension(
            names, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME),
        .ray_tracing_pipeline = contains_extension(
            names, VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME),
        .ray_query = contains_extension(names, VK_KHR_RAY_QUERY_EXTENSION_NAME),
        .buffer_device_address = contains_extension(
            names, VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME),
        .deferred_host_operations = contains_extension(
            names, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME),
        .spirv_1_4 = contains_extension(names, VK_KHR_SPIRV_1_4_EXTENSION_NAME),
        .shader_float_controls = contains_extension(
            names, VK_KHR_SHADER_FLOAT_CONTROLS_EXTENSION_NAME),
    };
}

RayTracingDeviceQuery
query_optional_vulkan_ray_tracing_capabilities(VkPhysicalDevice physical_device,
                                               bool force_disabled)
{
    RayTracingDeviceQuery result{};
    result.capabilities.force_disabled = force_disabled;
    if (physical_device == VK_NULL_HANDLE) {
        return result;
    }

    std::uint32_t extension_count{0U};
    if (vkEnumerateDeviceExtensionProperties(
            physical_device, nullptr, &extension_count, nullptr) !=
        VK_SUCCESS) {
        return result;
    }

    std::vector<VkExtensionProperties> extensions(extension_count);
    if (extension_count > 0U &&
        vkEnumerateDeviceExtensionProperties(
            physical_device, nullptr, &extension_count, extensions.data()) !=
            VK_SUCCESS) {
        return result;
    }
    extensions.resize(extension_count);
    result.device_extensions.reserve(extensions.size());
    for (const auto& extension : extensions) {
        result.device_extensions.emplace_back(extension.extensionName);
    }
    const auto extension_names = extension_name_views(extensions);
    result.capabilities.extensions =
        ray_tracing_extension_support_from_names(extension_names);

    VkPhysicalDeviceBufferDeviceAddressFeatures buffer_device_address{};
    buffer_device_address.sType =
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES;

    VkPhysicalDeviceRayQueryFeaturesKHR ray_query{};
    ray_query.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR;
    ray_query.pNext = &buffer_device_address;

    VkPhysicalDeviceRayTracingPipelineFeaturesKHR ray_tracing_pipeline{};
    ray_tracing_pipeline.sType =
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_FEATURES_KHR;
    ray_tracing_pipeline.pNext = &ray_query;

    VkPhysicalDeviceAccelerationStructureFeaturesKHR acceleration_structure{};
    acceleration_structure.sType =
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR;
    acceleration_structure.pNext = &ray_tracing_pipeline;

    VkPhysicalDeviceFeatures2 features{};
    features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
    features.pNext = &acceleration_structure;
    vkGetPhysicalDeviceFeatures2(physical_device, &features);

    result.capabilities.features = RayTracingFeatureSupport{
        .acceleration_structure =
            acceleration_structure.accelerationStructure == VK_TRUE,
        .ray_tracing_pipeline =
            ray_tracing_pipeline.rayTracingPipeline == VK_TRUE,
        .ray_query = ray_query.rayQuery == VK_TRUE,
        .buffer_device_address =
            buffer_device_address.bufferDeviceAddress == VK_TRUE,
    };

    VkPhysicalDeviceRayTracingPipelinePropertiesKHR pipeline_properties{};
    pipeline_properties.sType =
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_TRACING_PIPELINE_PROPERTIES_KHR;

    VkPhysicalDeviceAccelerationStructurePropertiesKHR
        acceleration_properties{};
    acceleration_properties.sType =
        VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;
    acceleration_properties.pNext = &pipeline_properties;

    VkPhysicalDeviceProperties2 properties{};
    properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    properties.pNext = &acceleration_properties;
    vkGetPhysicalDeviceProperties2(physical_device, &properties);

    result.capabilities.limits = RayTracingLimits{
        .shader_group_handle_size = pipeline_properties.shaderGroupHandleSize,
        .shader_group_handle_alignment =
            pipeline_properties.shaderGroupHandleAlignment,
        .shader_group_base_alignment =
            pipeline_properties.shaderGroupBaseAlignment,
        .max_ray_recursion_depth = pipeline_properties.maxRayRecursionDepth,
        .min_acceleration_structure_scratch_offset_alignment =
            acceleration_properties
                .minAccelerationStructureScratchOffsetAlignment,
    };

    return result;
}

} // namespace lg::rt
