#include "raytracing/RayTracingPipeline.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

[[nodiscard]] lg::rt::RayTracingCapabilities pipeline_caps()
{
    return lg::rt::RayTracingCapabilities{
        .extensions =
            {
                .acceleration_structure = true,
                .ray_tracing_pipeline = true,
                .buffer_device_address = true,
                .deferred_host_operations = true,
                .spirv_1_4 = true,
                .shader_float_controls = true,
            },
        .features =
            {
                .acceleration_structure = true,
                .ray_tracing_pipeline = true,
                .buffer_device_address = true,
            },
        .limits =
            {
                .shader_group_handle_size = 32U,
                .shader_group_handle_alignment = 32U,
                .shader_group_base_alignment = 64U,
                .max_ray_recursion_depth = 2U,
            },
    };
}

} // namespace

TEST_CASE("RT pipeline plan is created only for supported devices",
          "[raytracing][pipeline]")
{
    const auto request =
        lg::rt::make_basic_ray_tracing_pipeline_request(1U, 1U, 1U, 0x2000U);
    const auto plan =
        lg::rt::plan_ray_tracing_pipeline(pipeline_caps(), request);

    REQUIRE(plan.should_create);
    REQUIRE(plan.shader_group_count == 3U);
    REQUIRE(plan.max_recursion_depth == 1U);
    REQUIRE(plan.sbt_layout.raygen.deviceAddress == 0x2000U);
    REQUIRE(plan.sbt_layout.hit.size == 64U);
}

TEST_CASE("RT pipeline plan reports capability gate failures",
          "[raytracing][pipeline]")
{
    auto capabilities = pipeline_caps();
    capabilities.force_disabled = true;

    const auto plan = lg::rt::plan_ray_tracing_pipeline(
        capabilities, lg::rt::make_basic_ray_tracing_pipeline_request());

    REQUIRE_FALSE(plan.should_create);
    REQUIRE(plan.skip_reason.find("forced disabled") != std::string::npos);
}

TEST_CASE("RT pipeline plan validates shader group and recursion contracts",
          "[raytracing][pipeline]")
{
    const auto capabilities = pipeline_caps();

    auto missing_hit = lg::rt::make_basic_ray_tracing_pipeline_request(1U, 0U);
    const auto missing_hit_plan =
        lg::rt::plan_ray_tracing_pipeline(capabilities, missing_hit);
    REQUIRE_FALSE(missing_hit_plan.should_create);

    auto too_deep = lg::rt::make_basic_ray_tracing_pipeline_request(1U, 1U, 3U);
    const auto too_deep_plan =
        lg::rt::plan_ray_tracing_pipeline(capabilities, too_deep);
    REQUIRE_FALSE(too_deep_plan.should_create);
}
