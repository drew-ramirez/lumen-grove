#include "raytracing/RayTracingContext.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>

TEST_CASE("Vulkan RT extension name mapping recognizes required extensions",
          "[raytracing][vulkan][capabilities]")
{
    constexpr std::array names{
        VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
        VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME,
        VK_KHR_RAY_QUERY_EXTENSION_NAME,
        VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME,
        VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
        VK_KHR_SPIRV_1_4_EXTENSION_NAME,
        VK_KHR_SHADER_FLOAT_CONTROLS_EXTENSION_NAME,
    };

    const auto support =
        lg::rt::ray_tracing_extension_support_from_names(names);

    REQUIRE(support.acceleration_structure);
    REQUIRE(support.ray_tracing_pipeline);
    REQUIRE(support.ray_query);
    REQUIRE(support.buffer_device_address);
    REQUIRE(support.deferred_host_operations);
    REQUIRE(support.spirv_1_4);
    REQUIRE(support.shader_float_controls);
}

TEST_CASE("Vulkan RT optional query handles null physical device as fallback",
          "[raytracing][vulkan][capabilities]")
{
    const auto query = lg::rt::query_optional_vulkan_ray_tracing_capabilities(
        VK_NULL_HANDLE, true);

    REQUIRE(query.capabilities.force_disabled);
    REQUIRE(query.device_extensions.empty());
    REQUIRE_FALSE(lg::rt::supports_ray_tracing_pipeline(query.capabilities));
    REQUIRE(lg::rt::classify_ray_tracing_mode(query.capabilities) ==
            lg::rt::RayTracingMode::compute_path_tracing_only);
}
