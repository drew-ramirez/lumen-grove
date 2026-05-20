#include "raytracing/RayTraceReflections.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Reflection ray construction reflects incident direction",
          "[raytracing][reflections]")
{
    const auto ray = lg::rt::make_reflection_ray(glm::vec3{0.0F},
                                                 glm::vec3{0.0F, -1.0F, 1.0F},
                                                 glm::vec3{0.0F, 1.0F, 0.0F},
                                                 1.5F,
                                                 20.0F);

    REQUIRE(ray.direction.y > 0.0F);
    REQUIRE(ray.direction.z > 0.0F);
    REQUIRE(ray.origin.y == Catch::Approx(0.001F));
    REQUIRE(ray.roughness == Catch::Approx(1.0F));
}

TEST_CASE(
    "Reflection ray plan requires primary dispatch and secondary recursion",
    "[raytracing][reflections]")
{
    const lg::rt::PrimaryVisibilityDispatch primary{
        .should_dispatch = true,
        .extent = {.width = 128U, .height = 128U},
    };
    const lg::rt::RayTracingPipelinePlan pipeline{
        .should_create = true,
        .max_recursion_depth = 2U,
    };

    const auto ray = lg::rt::make_reflection_ray(glm::vec3{0.0F},
                                                 glm::vec3{0.0F, -1.0F, 1.0F},
                                                 glm::vec3{0.0F, 1.0F, 0.0F},
                                                 0.2F,
                                                 10.0F);
    const auto plan = lg::rt::plan_reflection_ray_trace(primary, pipeline, ray);

    REQUIRE(plan.should_trace);
    REQUIRE(plan.ray.roughness == Catch::Approx(0.2F));

    auto shallow_pipeline = pipeline;
    shallow_pipeline.max_recursion_depth = 1U;
    const auto shallow =
        lg::rt::plan_reflection_ray_trace(primary, shallow_pipeline, ray);

    REQUIRE_FALSE(shallow.should_trace);
    REQUIRE(shallow.skip_reason.find("recursion depth") != std::string::npos);
}

TEST_CASE("Reflection blend clamps reflectance", "[raytracing][reflections]")
{
    const std::array<float, 3> base{0.2F, 0.4F, 0.6F};
    const std::array<float, 3> reflected{1.0F, 0.0F, 0.2F};

    const auto half = lg::rt::blend_reflection(base, reflected, 0.5F);
    REQUIRE(half[0] == Catch::Approx(0.6F));
    REQUIRE(half[1] == Catch::Approx(0.2F));
    REQUIRE(half[2] == Catch::Approx(0.4F));

    const auto clamped = lg::rt::blend_reflection(base, reflected, 2.0F);
    REQUIRE(clamped[0] == Catch::Approx(1.0F));
    REQUIRE(clamped[1] == Catch::Approx(0.0F));
    REQUIRE(clamped[2] == Catch::Approx(0.2F));
}

TEST_CASE("Reflection composite selects hardware or environment fallback",
          "[raytracing][reflections]")
{
    const lg::rt::ReflectionRayPlan hardware_ready{
        .should_trace = true,
    };
    const auto hardware_plan =
        lg::rt::plan_reflection_composite(hardware_ready, true, 0.5F);

    REQUIRE(hardware_plan.mode == lg::rt::ReflectionCompositeMode::hardware_rt);
    REQUIRE(hardware_plan.reflectance == Catch::Approx(0.5F));

    const lg::rt::ReflectionRayPlan skipped{
        .skip_reason = "reflection ray requires max recursion depth",
    };
    const auto fallback_plan =
        lg::rt::plan_reflection_composite(skipped, true, 0.25F);

    REQUIRE(fallback_plan.mode ==
            lg::rt::ReflectionCompositeMode::environment_fallback);
    REQUIRE(fallback_plan.fallback_reason.find("recursion depth") !=
            std::string::npos);
}

TEST_CASE("Reflection composite blends selected source",
          "[raytracing][reflections]")
{
    const std::array<float, 3> base{0.2F, 0.2F, 0.2F};
    const std::array<float, 3> hardware{1.0F, 0.0F, 0.0F};
    const std::array<float, 3> environment{0.0F, 0.0F, 1.0F};

    const lg::rt::ReflectionCompositePlan hardware_plan{
        .mode = lg::rt::ReflectionCompositeMode::hardware_rt,
        .reflectance = 0.5F,
    };
    const auto hardware_color = lg::rt::composite_reflection_or_fallback(
        base, hardware, environment, hardware_plan);
    REQUIRE(hardware_color[0] == Catch::Approx(0.6F));
    REQUIRE(hardware_color[2] == Catch::Approx(0.1F));

    const lg::rt::ReflectionCompositePlan fallback_plan{
        .mode = lg::rt::ReflectionCompositeMode::environment_fallback,
        .reflectance = 0.5F,
    };
    const auto fallback_color = lg::rt::composite_reflection_or_fallback(
        base, hardware, environment, fallback_plan);
    REQUIRE(fallback_color[0] == Catch::Approx(0.1F));
    REQUIRE(fallback_color[2] == Catch::Approx(0.6F));
}
