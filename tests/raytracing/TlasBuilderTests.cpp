#include "raytracing/TlasBuilder.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <glm/gtc/matrix_transform.hpp>

TEST_CASE("TLAS instance input maps renderer identity and transform",
          "[raytracing][tlas]")
{
    lg::render::GpuInstance instance{};
    instance.material_index = 7U;
    instance.object_id = 42U;
    instance.world_from_local =
        glm::translate(glm::mat4{1.0F}, glm::vec3{1.0F, 2.0F, 3.0F});

    const auto input = lg::rt::make_tlas_instance_input(
        lg::render::MeshHandle{5U, 1U}, 2U, instance, 3U);
    const auto check = lg::rt::validate_tlas_instance_input(input);

    REQUIRE(check.valid);
    REQUIRE(input.blas_index == 2U);
    REQUIRE(input.instance_custom_index == 42U);
    REQUIRE(input.material_index == 7U);
    REQUIRE(input.hit_group_offset == 3U);
    REQUIRE(input.transform.matrix[0][3] == Catch::Approx(1.0F));
    REQUIRE(input.transform.matrix[1][3] == Catch::Approx(2.0F));
    REQUIRE(input.transform.matrix[2][3] == Catch::Approx(3.0F));
}

TEST_CASE("TLAS instance input rejects invalid handles and masks",
          "[raytracing][tlas]")
{
    lg::render::GpuInstance instance{};
    auto input = lg::rt::make_tlas_instance_input(
        lg::render::MeshHandle{}, lg::rt::invalid_blas_index, instance);
    input.mask = 0U;

    const auto check = lg::rt::validate_tlas_instance_input(input);

    REQUIRE_FALSE(check.valid);
    REQUIRE(check.errors.size() == 3U);
}

TEST_CASE("TLAS build plan is gated by capabilities and instance validity",
          "[raytracing][tlas]")
{
    lg::render::GpuInstance instance{};
    const auto input = lg::rt::make_tlas_instance_input(
        lg::render::MeshHandle{5U, 1U}, 2U, instance);
    lg::rt::RayTracingCapabilities unavailable{};

    lg::rt::RayTracingCapabilities supported{};
    supported.extensions.acceleration_structure = true;
    supported.extensions.buffer_device_address = true;
    supported.features.acceleration_structure = true;
    supported.features.buffer_device_address = true;

    const auto skipped = lg::rt::plan_tlas_build(unavailable, {&input, 1U});
    const auto planned = lg::rt::plan_tlas_build(supported, {&input, 1U});
    const auto empty = lg::rt::plan_tlas_build(supported, {});

    REQUIRE_FALSE(skipped.should_build);
    REQUIRE(skipped.skip_reason == "acceleration structures unavailable");
    REQUIRE(planned.should_build);
    REQUIRE(planned.instance_count == 1U);
    REQUIRE(planned.allow_refit);
    REQUIRE_FALSE(empty.should_build);
    REQUIRE(empty.skip_reason == "no TLAS instances");
}
