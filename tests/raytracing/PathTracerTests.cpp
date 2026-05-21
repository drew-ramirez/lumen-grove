#include "raytracing/PathTracer.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Compute path trace dispatch is independent from hardware RT support",
          "[raytracing][pathtracer]")
{
    const lg::rt::RayTracingCapabilities capabilities{
        .compute_path_tracer_available = true,
        .force_disabled = true,
    };
    const auto plan = lg::rt::plan_compute_path_trace_dispatch(
        capabilities,
        lg::rt::PathTraceSettings{
            .extent = {.width = 320U, .height = 180U},
            .samples_per_frame = 2U,
            .max_bounces = 3U,
            .rng_seed = 42U,
        });

    REQUIRE(plan.should_dispatch);
    REQUIRE(plan.settings.rng_seed == 42U);
    REQUIRE((plan.targets.accumulation & VK_IMAGE_USAGE_STORAGE_BIT) != 0U);
}

TEST_CASE("Compute path trace dispatch validates extent samples and bounces",
          "[raytracing][pathtracer]")
{
    const lg::rt::RayTracingCapabilities capabilities{
        .compute_path_tracer_available = true,
    };

    auto zero_extent = lg::rt::PathTraceSettings{
        .extent = {.width = 0U, .height = 180U},
    };
    REQUIRE_FALSE(
        lg::rt::plan_compute_path_trace_dispatch(capabilities, zero_extent)
            .should_dispatch);

    auto zero_samples = lg::rt::PathTraceSettings{
        .extent = {.width = 320U, .height = 180U},
        .samples_per_frame = 0U,
    };
    REQUIRE_FALSE(
        lg::rt::plan_compute_path_trace_dispatch(capabilities, zero_samples)
            .should_dispatch);
}

TEST_CASE("Path trace uniforms carry deterministic sample state",
          "[raytracing][pathtracer]")
{
    const lg::rt::RayTracingCapabilities capabilities{};
    const auto plan = lg::rt::plan_compute_path_trace_dispatch(
        capabilities,
        lg::rt::PathTraceSettings{
            .extent = {.width = 16U, .height = 16U},
            .max_bounces = 4U,
            .rng_seed = 0U,
        });
    const auto uniforms = lg::rt::make_path_trace_uniforms(plan, 7U, 12U);

    REQUIRE(uniforms.frame_index == 7U);
    REQUIRE(uniforms.accumulated_samples == 12U);
    REQUIRE(uniforms.max_bounces == 4U);
    REQUIRE(uniforms.rng_seed == 1U);
}

TEST_CASE("Analytic path traced scene distinguishes sphere ground and sky",
          "[raytracing][pathtracer]")
{
    const auto scene = lg::rt::make_default_analytic_path_trace_scene();
    const glm::vec3 origin{0.0F, 0.0F, -4.0F};

    const auto sphere = lg::rt::sample_analytic_path_trace_scene(
        scene, origin, glm::vec3{0.0F, 0.0F, 1.0F});
    REQUIRE(sphere.r > sphere.b);

    const auto ground = lg::rt::sample_analytic_path_trace_scene(
        scene, origin, glm::vec3{0.0F, -0.5F, 1.0F});
    REQUIRE(ground.r == Catch::Approx(scene.ground_albedo.r * 0.55F));

    const auto sky = lg::rt::sample_analytic_path_trace_scene(
        scene, origin, glm::vec3{0.0F, 1.0F, 0.0F});
    REQUIRE(sky.b > 0.0F);
}
