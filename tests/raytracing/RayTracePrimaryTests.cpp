#include "raytracing/RayTracePrimary.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Primary visibility dispatch requires pipeline, TLAS, and extent",
          "[raytracing][primary]")
{
    const lg::rt::RayTracingPipelinePlan ready_pipeline{
        .should_create = true,
    };
    const lg::rt::TlasBuildPlan ready_tlas{
        .should_build = true,
        .instance_count = 1U,
    };

    const auto dispatch = lg::rt::plan_primary_visibility_dispatch(
        ready_pipeline,
        ready_tlas,
        lg::rt::RaygenDebugExtent{.width = 320U, .height = 180U});

    REQUIRE(dispatch.should_dispatch);
    REQUIRE(dispatch.requires_tlas);
    REQUIRE(dispatch.extent.height == 180U);

    const auto invalid_extent = lg::rt::plan_primary_visibility_dispatch(
        ready_pipeline,
        ready_tlas,
        lg::rt::RaygenDebugExtent{.width = 320U, .height = 0U});

    REQUIRE_FALSE(invalid_extent.should_dispatch);
    REQUIRE(invalid_extent.skip_reason.find("non-zero") != std::string::npos);
}

TEST_CASE(
    "Primary visibility dispatch preserves pipeline and TLAS skip reasons",
    "[raytracing][primary]")
{
    const lg::rt::RayTracingPipelinePlan skipped_pipeline{
        .skip_reason = "RT pipeline unsupported",
    };
    const lg::rt::TlasBuildPlan ready_tlas{
        .should_build = true,
        .instance_count = 1U,
    };

    const auto pipeline_skip = lg::rt::plan_primary_visibility_dispatch(
        skipped_pipeline,
        ready_tlas,
        lg::rt::RaygenDebugExtent{.width = 64U, .height = 64U});

    REQUIRE_FALSE(pipeline_skip.should_dispatch);
    REQUIRE(pipeline_skip.skip_reason.find("RT pipeline unsupported") !=
            std::string::npos);

    const lg::rt::RayTracingPipelinePlan ready_pipeline{
        .should_create = true,
    };
    const lg::rt::TlasBuildPlan skipped_tlas{
        .skip_reason = "TLAS unsupported",
    };

    const auto tlas_skip = lg::rt::plan_primary_visibility_dispatch(
        ready_pipeline,
        skipped_tlas,
        lg::rt::RaygenDebugExtent{.width = 64U, .height = 64U});

    REQUIRE_FALSE(tlas_skip.should_dispatch);
    REQUIRE(tlas_skip.skip_reason.find("TLAS unsupported") !=
            std::string::npos);
}

TEST_CASE("Primary visibility CPU reference mirrors hit and miss colors",
          "[raytracing][primary]")
{
    const auto hit = lg::rt::primary_visibility_color(true, 0.25F);
    REQUIRE(hit[0] == Catch::Approx(0.9F));
    REQUIRE(hit[1] == Catch::Approx(0.35F));
    REQUIRE(hit[2] == Catch::Approx(0.18F));

    const auto miss = lg::rt::primary_visibility_color(false, 0.5F);
    REQUIRE(miss[0] == Catch::Approx(0.09F));
    REQUIRE(miss[1] == Catch::Approx(0.14F));
    REQUIRE(miss[2] == Catch::Approx(0.23F));
}
