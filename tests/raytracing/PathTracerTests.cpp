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

TEST_CASE("Path trace accumulation reset reports invalidating changes",
          "[raytracing][pathtracer]")
{
    const lg::rt::PathTraceHistoryKey previous{
        .extent = {.width = 320U, .height = 180U},
        .camera_revision = 1U,
        .scene_revision = 2U,
        .material_revision = 3U,
        .lighting_revision = 4U,
        .denoiser_revision = 5U,
    };
    auto current = previous;
    current.extent.width = 640U;
    current.camera_revision = 2U;
    current.material_revision = 4U;

    const auto reset =
        lg::rt::evaluate_path_trace_accumulation_reset(previous, current);

    REQUIRE(reset.should_reset);
    REQUIRE(reset.reasons.size() == 3U);
    REQUIRE(reset.reasons[0] == "resolution");
    REQUIRE(reset.reasons[1] == "camera");
    REQUIRE(reset.reasons[2] == "material");
}

TEST_CASE("Path trace HDR accumulation averages in linear space",
          "[raytracing][pathtracer]")
{
    const glm::vec3 average{2.0F, 1.0F, 0.5F};
    const glm::vec3 sample{4.0F, 3.0F, 2.5F};

    const auto accumulated = lg::rt::accumulate_hdr_sample(average, sample, 3U);

    REQUIRE(accumulated.r == Catch::Approx(2.5F));
    REQUIRE(accumulated.g == Catch::Approx(1.5F));
    REQUIRE(accumulated.b == Catch::Approx(1.0F));
}

TEST_CASE("Path trace RNG is deterministic per seed and advances state",
          "[raytracing][pathtracer]")
{
    std::uint32_t a = 123U;
    std::uint32_t b = 123U;

    const float first_a = lg::rt::path_trace_random01(a);
    const float second_a = lg::rt::path_trace_random01(a);
    const float first_b = lg::rt::path_trace_random01(b);

    REQUIRE(first_a == Catch::Approx(first_b));
    REQUIRE(first_a >= 0.0F);
    REQUIRE(first_a < 1.0F);
    REQUIRE(second_a != Catch::Approx(first_a));
}

TEST_CASE("Path trace cosine hemisphere samples stay above surface",
          "[raytracing][pathtracer]")
{
    const auto sample = lg::rt::cosine_weighted_hemisphere_sample(0.25F, 0.5F);

    REQUIRE(sample.z > 0.0F);
    REQUIRE(sample.x * sample.x + sample.y * sample.y + sample.z * sample.z ==
            Catch::Approx(1.0F));
}

TEST_CASE("Path trace sampling debug colors expose changing patterns",
          "[raytracing][pathtracer]")
{
    const auto a = lg::rt::path_trace_sampling_debug_color(
        lg::rt::PathTraceSamplingDebugMode::pixel_hash, 1U, 2U, 3U, 4U);
    const auto b = lg::rt::path_trace_sampling_debug_color(
        lg::rt::PathTraceSamplingDebugMode::pixel_hash, 2U, 2U, 3U, 4U);

    REQUIRE((a.r != b.r || a.g != b.g || a.b != b.b));
    REQUIRE(a.r >= 0.0F);
    REQUIRE(a.r < 1.0F);
}

TEST_CASE("Path trace MIS power heuristic can be toggled",
          "[raytracing][pathtracer]")
{
    REQUIRE(lg::rt::mis_power_heuristic(0.5F, 0.5F, true) ==
            Catch::Approx(0.5F));
    REQUIRE(lg::rt::mis_power_heuristic(0.25F, 0.75F, true) ==
            Catch::Approx(0.1F));
    REQUIRE(lg::rt::mis_power_heuristic(0.25F, 0.75F, false) ==
            Catch::Approx(1.0F));
}

TEST_CASE("Path trace materials evaluate direct light and emission",
          "[raytracing][pathtracer]")
{
    const lg::rt::PathTraceMaterial diffuse{
        .type = lg::rt::PathTraceMaterialType::diffuse,
        .albedo = {0.8F, 0.4F, 0.2F},
    };
    const lg::rt::PathTraceDirectLightSettings settings{
        .direct_light_sampling = true,
        .multiple_importance_sampling = false,
    };

    const auto lit = lg::rt::shade_path_trace_direct_light(
        diffuse, glm::vec3{2.0F, 2.0F, 2.0F}, 0.5F, settings);
    REQUIRE(lit.r == Catch::Approx(0.8F));
    REQUIRE(lit.g == Catch::Approx(0.4F));
    REQUIRE(lit.b == Catch::Approx(0.2F));

    const lg::rt::PathTraceMaterial emissive{
        .type = lg::rt::PathTraceMaterialType::emissive,
        .emission = {4.0F, 3.0F, 2.0F},
    };
    const auto emitted = lg::rt::shade_path_trace_direct_light(
        emissive, glm::vec3{1.0F}, 1.0F, settings);
    REQUIRE(emitted.r == Catch::Approx(4.0F));
    REQUIRE(emitted.g == Catch::Approx(3.0F));
    REQUIRE(emitted.b == Catch::Approx(2.0F));
}
