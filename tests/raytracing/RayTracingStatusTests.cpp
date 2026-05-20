#include "raytracing/RayTracingStatus.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Ray tracing runtime status reports compute fallback",
          "[raytracing][status]")
{
    const lg::rt::RayTracingCapabilities capabilities{};

    const auto status = lg::rt::make_ray_tracing_runtime_status(capabilities);

    REQUIRE(status.active_mode ==
            lg::rt::RayTracingMode::compute_path_tracing_only);
    REQUIRE_FALSE(status.hardware_rt_available);
    REQUIRE_FALSE(status.ray_query_available);
    REQUIRE(status.ui_label == "compute path tracing only");
    REQUIRE(status.log_line.find("VK_KHR_acceleration_structure") !=
            std::string::npos);
}

TEST_CASE("Ray tracing runtime status reports forced off full hardware",
          "[raytracing][status]")
{
    lg::rt::RayTracingCapabilities capabilities{};
    capabilities.extensions.acceleration_structure = true;
    capabilities.extensions.ray_tracing_pipeline = true;
    capabilities.extensions.buffer_device_address = true;
    capabilities.extensions.deferred_host_operations = true;
    capabilities.extensions.spirv_1_4 = true;
    capabilities.extensions.shader_float_controls = true;
    capabilities.features.acceleration_structure = true;
    capabilities.features.ray_tracing_pipeline = true;
    capabilities.features.buffer_device_address = true;
    capabilities.limits.shader_group_handle_size = 32U;
    capabilities.limits.shader_group_handle_alignment = 32U;
    capabilities.limits.shader_group_base_alignment = 64U;
    capabilities.limits.max_ray_recursion_depth = 2U;
    capabilities.force_disabled = true;

    const auto status = lg::rt::make_ray_tracing_runtime_status(capabilities);

    REQUIRE(status.forced_off);
    REQUIRE_FALSE(status.hardware_rt_available);
    REQUIRE(status.log_line.find("forced off") != std::string::npos);
}
