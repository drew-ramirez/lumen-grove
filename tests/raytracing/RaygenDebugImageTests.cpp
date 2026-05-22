#include "raytracing/RaygenDebugImage.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Raygen debug dispatch requires a ready RT pipeline and extent",
          "[raytracing][raygen]")
{
    const lg::rt::RayTracingPipelinePlan ready_pipeline{
        .should_create = true,
    };

    const auto dispatch = lg::rt::plan_raygen_debug_dispatch(
        ready_pipeline,
        lg::rt::RaygenDebugExtent{.width = 128U, .height = 64U});

    REQUIRE(dispatch.should_dispatch);
    REQUIRE((dispatch.required_output_usage & VK_IMAGE_USAGE_STORAGE_BIT) !=
            0U);
    REQUIRE(dispatch.extent.width == 128U);

    const auto invalid = lg::rt::plan_raygen_debug_dispatch(
        ready_pipeline, lg::rt::RaygenDebugExtent{.width = 0U, .height = 64U});

    REQUIRE_FALSE(invalid.should_dispatch);
    REQUIRE(invalid.skip_reason.find("non-zero") != std::string::npos);
}

TEST_CASE("Raygen debug dispatch preserves pipeline skip reason",
          "[raytracing][raygen]")
{
    const lg::rt::RayTracingPipelinePlan unsupported_pipeline{
        .skip_reason = "RT pipeline unsupported",
    };

    const auto dispatch = lg::rt::plan_raygen_debug_dispatch(
        unsupported_pipeline,
        lg::rt::RaygenDebugExtent{.width = 128U, .height = 64U});

    REQUIRE_FALSE(dispatch.should_dispatch);
    REQUIRE(dispatch.skip_reason.find("RT pipeline unsupported") !=
            std::string::npos);
}

TEST_CASE("Raygen debug CPU reference matches shader gradient math",
          "[raytracing][raygen]")
{
    const auto color = lg::rt::raygen_debug_gradient_color(
        1U, 2U, lg::rt::RaygenDebugExtent{.width = 4U, .height = 8U});

    REQUIRE(color[0] == Catch::Approx(0.375F));
    REQUIRE(color[1] == Catch::Approx(0.3125F));
    REQUIRE(color[2] == Catch::Approx(0.25F));
    REQUIRE(color[3] == Catch::Approx(1.0F));
}
