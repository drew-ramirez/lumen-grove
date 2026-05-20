#include "raytracing/RayTraceShadows.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("Shadow ray construction offsets hit point and normalizes direction",
          "[raytracing][shadows]")
{
    const auto ray = lg::rt::make_shadow_ray(
        glm::vec3{1.0F, 2.0F, 3.0F}, glm::vec3{0.0F, 2.0F, 0.0F}, 12.0F);

    REQUIRE(ray.direction.y == Catch::Approx(1.0F));
    REQUIRE(ray.origin.y == Catch::Approx(2.001F));
    REQUIRE(ray.t_min == Catch::Approx(0.001F));
    REQUIRE(ray.t_max == Catch::Approx(12.0F));
}

TEST_CASE("Shadow ray plan requires primary dispatch and secondary recursion",
          "[raytracing][shadows]")
{
    const lg::rt::PrimaryVisibilityDispatch primary{
        .should_dispatch = true,
        .extent = {.width = 128U, .height = 128U},
    };
    const lg::rt::RayTracingPipelinePlan pipeline{
        .should_create = true,
        .max_recursion_depth = 2U,
    };

    const auto plan = lg::rt::plan_shadow_ray_trace(
        primary,
        pipeline,
        lg::rt::make_shadow_ray(
            glm::vec3{0.0F}, glm::vec3{1.0F, 0.0F, 0.0F}, 10.0F));

    REQUIRE(plan.should_trace);
    REQUIRE(plan.ray.direction.x == Catch::Approx(1.0F));

    auto shallow_pipeline = pipeline;
    shallow_pipeline.max_recursion_depth = 1U;
    const auto shallow = lg::rt::plan_shadow_ray_trace(
        primary,
        shallow_pipeline,
        lg::rt::make_shadow_ray(
            glm::vec3{0.0F}, glm::vec3{1.0F, 0.0F, 0.0F}, 10.0F));

    REQUIRE_FALSE(shallow.should_trace);
    REQUIRE(shallow.skip_reason.find("recursion depth") != std::string::npos);
}

TEST_CASE("Hard shadow visibility is binary", "[raytracing][shadows]")
{
    REQUIRE(lg::rt::hard_shadow_visibility(false) == Catch::Approx(1.0F));
    REQUIRE(lg::rt::hard_shadow_visibility(true) == Catch::Approx(0.0F));
}

TEST_CASE("Hard shadow composite preserves lit color and applies ambient floor",
          "[raytracing][shadows]")
{
    const std::array<float, 3> base{0.8F, 0.4F, 0.2F};

    const auto lit = lg::rt::apply_hard_shadow(base, 1.0F);
    REQUIRE(lit[0] == Catch::Approx(0.8F));
    REQUIRE(lit[1] == Catch::Approx(0.4F));
    REQUIRE(lit[2] == Catch::Approx(0.2F));

    const auto shadowed = lg::rt::apply_hard_shadow(base, 0.0F, 0.25F);
    REQUIRE(shadowed[0] == Catch::Approx(0.2F));
    REQUIRE(shadowed[1] == Catch::Approx(0.1F));
    REQUIRE(shadowed[2] == Catch::Approx(0.05F));
}
