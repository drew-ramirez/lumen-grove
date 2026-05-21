#include "raytracing/HybridRayQueryDebug.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Hybrid ray query debug path prefers ray query gate",
          "[raytracing][rayquery]")
{
    const lg::rt::RayQueryShaderGate gate{
        .enabled = true,
    };
    const auto plan = lg::rt::plan_hybrid_ray_query_debug_path(
        gate,
        lg::rt::HybridRayQueryDebugSettings{
            .enabled = true,
            .compare_with_raster = true,
            .overlay_alpha = 1.5F,
        },
        true);

    REQUIRE(plan.mode == lg::rt::HybridRayQueryDebugMode::ray_query_debug);
    REQUIRE(plan.overlay_alpha == Catch::Approx(1.0F));
    REQUIRE(plan.status.find("raster comparison") != std::string::npos);
}

TEST_CASE("Hybrid ray query debug path falls back to raster explicitly",
          "[raytracing][rayquery]")
{
    const lg::rt::RayQueryShaderGate gate{
        .skip_reason = "ray query unsupported",
    };
    const auto plan = lg::rt::plan_hybrid_ray_query_debug_path(
        gate, lg::rt::HybridRayQueryDebugSettings{}, true);

    REQUIRE(plan.mode == lg::rt::HybridRayQueryDebugMode::raster_fallback);
    REQUIRE(plan.status.find("ray query unsupported") != std::string::npos);
}

TEST_CASE("Hybrid ray query debug color highlights mismatches",
          "[raytracing][rayquery]")
{
    const lg::rt::HybridRayQueryDebugPlan ray_query_plan{
        .mode = lg::rt::HybridRayQueryDebugMode::ray_query_debug,
    };

    const auto mismatch =
        lg::rt::hybrid_ray_query_debug_color(true, false, ray_query_plan);
    REQUIRE(mismatch[0] == Catch::Approx(1.0F));

    const auto lit =
        lg::rt::hybrid_ray_query_debug_color(false, false, ray_query_plan);
    REQUIRE(lit[2] > lit[0]);

    const lg::rt::HybridRayQueryDebugPlan fallback_plan{
        .mode = lg::rt::HybridRayQueryDebugMode::raster_fallback,
    };
    const auto fallback =
        lg::rt::hybrid_ray_query_debug_color(false, true, fallback_plan);
    REQUIRE(fallback[0] == Catch::Approx(0.08F));
}
