#include "render/ShadowConfig.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Shadow resolution is clamped to renderer-supported range",
          "[render][shadow]")
{
    REQUIRE(lg::render::clamp_shadow_resolution(64) ==
            lg::render::min_shadow_resolution);
    REQUIRE(lg::render::clamp_shadow_resolution(2048) == 2048);
    REQUIRE(lg::render::clamp_shadow_resolution(8192) ==
            lg::render::max_shadow_resolution);
}

TEST_CASE("Shadow GPU data exposes enable and bias controls",
          "[render][shadow]")
{
    const lg::render::ShadowSettings settings{
        .enabled = false,
        .depth_bias = 0.012F,
    };

    const auto gpu_data = lg::render::shadow_gpu_data({}, settings);

    REQUIRE(gpu_data.parameters.x == 0.0F);
    REQUIRE(gpu_data.parameters.y == 0.012F);
}
