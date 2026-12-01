#include "render/ShadowConfig.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>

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

TEST_CASE("Directional shadow projection reverses the depth range",
          "[render][shadow]")
{
    const std::array lights{
        lg::render::DirectionalLight{.direction = {0.0F, 0.0F, -1.0F}},
    };
    const auto light_matrix =
        lg::render::shadow_gpu_data(lights, {}).light_view_projection;
    const auto near_clip = light_matrix * glm::vec4{0.0F, 0.0F, 9.9F, 1.0F};
    const auto far_clip = light_matrix * glm::vec4{0.0F, 0.0F, -14.0F, 1.0F};
    const auto up_clip = light_matrix * glm::vec4{0.0F, 1.0F, 0.0F, 1.0F};

    REQUIRE(near_clip.z / near_clip.w == Catch::Approx(1.0F).margin(0.0001F));
    REQUIRE(far_clip.z / far_clip.w == Catch::Approx(0.0F).margin(0.0001F));
    REQUIRE(up_clip.y / up_clip.w > 0.0F);
}
