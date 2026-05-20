#include "raytracing/ShaderBindingTable.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("SBT layout aligns records and regions from device limits",
          "[raytracing][sbt]")
{
    const lg::rt::RayTracingLimits limits{
        .shader_group_handle_size = 32U,
        .shader_group_handle_alignment = 32U,
        .shader_group_base_alignment = 64U,
    };

    const auto layout = lg::rt::make_shader_binding_table_layout(
        limits,
        lg::rt::SbtGroupCounts{.raygen = 1U, .miss = 2U, .hit = 3U},
        0x1000U);

    REQUIRE(layout.record_stride == 32U);
    REQUIRE(layout.raygen.deviceAddress == 0x1000U);
    REQUIRE(layout.raygen.size == 64U);
    REQUIRE(layout.miss.deviceAddress == 0x1040U);
    REQUIRE(layout.miss.size == 64U);
    REQUIRE(layout.hit.deviceAddress == 0x1080U);
    REQUIRE(layout.hit.size == 128U);
    REQUIRE(layout.callable.stride == 0U);
    REQUIRE(layout.total_size == 256U);
}

TEST_CASE("SBT layout handles non-power record sizes with align up",
          "[raytracing][sbt]")
{
    REQUIRE(lg::rt::align_up(33U, 32U) == 64U);

    const lg::rt::RayTracingLimits limits{
        .shader_group_handle_size = 33U,
        .shader_group_handle_alignment = 32U,
        .shader_group_base_alignment = 128U,
    };
    const auto layout = lg::rt::make_shader_binding_table_layout(
        limits,
        lg::rt::SbtGroupCounts{
            .raygen = 1U, .miss = 1U, .hit = 1U, .callable = 1U});

    REQUIRE(layout.record_stride == 64U);
    REQUIRE(layout.raygen.size == 128U);
    REQUIRE(layout.callable.stride == 64U);
    REQUIRE(layout.total_size == 512U);
}
