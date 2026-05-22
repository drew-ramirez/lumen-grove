#include "raytracing/RayQueryGate.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

[[nodiscard]] lg::rt::RayTracingCapabilities ray_query_caps()
{
    return lg::rt::RayTracingCapabilities{
        .extensions =
            {
                .acceleration_structure = true,
                .ray_query = true,
                .buffer_device_address = true,
            },
        .features =
            {
                .acceleration_structure = true,
                .ray_query = true,
                .buffer_device_address = true,
            },
    };
}

} // namespace

TEST_CASE("Ray query shader gate is independent from RT pipeline support",
          "[raytracing][rayquery]")
{
    const auto gate =
        lg::rt::plan_ray_query_shader_gate(ray_query_caps(), true);

    REQUIRE(gate.enabled);
    REQUIRE(gate.requires_acceleration_structure);
    REQUIRE(gate.requires_ray_query_feature);
}

TEST_CASE("Ray query shader gate reports unsupported and uncompiled states",
          "[raytracing][rayquery]")
{
    auto unsupported = ray_query_caps();
    unsupported.features.ray_query = false;

    const auto unsupported_gate =
        lg::rt::plan_ray_query_shader_gate(unsupported, true);
    REQUIRE_FALSE(unsupported_gate.enabled);
    REQUIRE(unsupported_gate.skip_reason == "ray query unsupported");

    const auto uncompiled_gate =
        lg::rt::plan_ray_query_shader_gate(ray_query_caps(), false);
    REQUIRE_FALSE(uncompiled_gate.enabled);
    REQUIRE(uncompiled_gate.skip_reason.find("not compiled") !=
            std::string::npos);
}
