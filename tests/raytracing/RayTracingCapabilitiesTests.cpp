#include "raytracing/RayTracingCapabilities.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

[[nodiscard]] lg::rt::RayTracingCapabilities full_pipeline_caps()
{
    return lg::rt::RayTracingCapabilities{
        .extensions =
            {
                .acceleration_structure = true,
                .ray_tracing_pipeline = true,
                .ray_query = true,
                .buffer_device_address = true,
                .deferred_host_operations = true,
                .spirv_1_4 = true,
                .shader_float_controls = true,
            },
        .features =
            {
                .acceleration_structure = true,
                .ray_tracing_pipeline = true,
                .ray_query = true,
                .buffer_device_address = true,
            },
        .limits =
            {
                .shader_group_handle_size = 32U,
                .shader_group_handle_alignment = 32U,
                .shader_group_base_alignment = 64U,
                .max_ray_recursion_depth = 2U,
                .min_acceleration_structure_scratch_offset_alignment = 256U,
            },
    };
}

} // namespace

TEST_CASE("Ray tracing capability classification prefers full RT pipeline",
          "[raytracing][capabilities]")
{
    const auto capabilities = full_pipeline_caps();

    REQUIRE(lg::rt::supports_acceleration_structures(capabilities));
    REQUIRE(lg::rt::supports_ray_query(capabilities));
    REQUIRE(lg::rt::supports_ray_tracing_pipeline(capabilities));
    REQUIRE(lg::rt::classify_ray_tracing_mode(capabilities) ==
            lg::rt::RayTracingMode::rt_pipeline);
    REQUIRE(lg::rt::missing_ray_tracing_pipeline_requirements(capabilities)
                .empty());
}

TEST_CASE("Ray tracing capability classification distinguishes fallback tiers",
          "[raytracing][capabilities]")
{
    auto ray_query_only = full_pipeline_caps();
    ray_query_only.extensions.ray_tracing_pipeline = false;
    ray_query_only.features.ray_tracing_pipeline = false;

    auto compute_only = full_pipeline_caps();
    compute_only.extensions.ray_query = false;
    compute_only.extensions.ray_tracing_pipeline = false;
    compute_only.features.ray_query = false;
    compute_only.features.ray_tracing_pipeline = false;

    auto no_rt = compute_only;
    no_rt.compute_path_tracer_available = false;

    REQUIRE(lg::rt::classify_ray_tracing_mode(ray_query_only) ==
            lg::rt::RayTracingMode::ray_query_only);
    REQUIRE(lg::rt::classify_ray_tracing_mode(compute_only) ==
            lg::rt::RayTracingMode::compute_path_tracing_only);
    REQUIRE(lg::rt::classify_ray_tracing_mode(no_rt) ==
            lg::rt::RayTracingMode::no_rt);
}

TEST_CASE("Ray tracing force disabled reports missing requirement",
          "[raytracing][capabilities]")
{
    auto capabilities = full_pipeline_caps();
    capabilities.force_disabled = true;

    const auto missing =
        lg::rt::missing_ray_tracing_pipeline_requirements(capabilities);

    REQUIRE_FALSE(lg::rt::supports_ray_tracing_pipeline(capabilities));
    REQUIRE(lg::rt::classify_ray_tracing_mode(capabilities) ==
            lg::rt::RayTracingMode::compute_path_tracing_only);
    REQUIRE(missing.front() == "forced disabled");
}
