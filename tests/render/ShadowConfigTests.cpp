#include "render/ShadowConfig.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>

#include <glm/ext/matrix_transform.hpp>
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

TEST_CASE("Directional shadow bounds follow scene geometry and snap to texels",
          "[render][shadow]")
{
    using namespace lg::render;
    const std::array lights{
        DirectionalLight{.direction = {0.0F, 0.0F, -1.0F}},
    };
    std::array draws{
        DrawPacket{.mesh_handle = MeshHandle{0, 1},
                   .local_bounds_sphere = {0.0F, 0.0F, 0.0F, 2.0F}},
    };
    constexpr std::uint32_t resolution = 512;
    constexpr float texel = 4.0F / (resolution - 4);
    auto project = [&](glm::vec3 offset) {
        draws.front().model = glm::translate(glm::mat4{1.0F}, offset);
        return shadow_gpu_data(lights, {}, draws, resolution);
    };

    const auto origin = project({});
    const auto before_texel = project({texel * 0.25F, 0.0F, 0.0F});
    const auto next_texel = project({texel, 0.0F, 0.0F});
    REQUIRE(origin.parameters.z == Catch::Approx(texel));
    REQUIRE(before_texel.light_view_projection == origin.light_view_projection);
    const auto shift = next_texel.light_view_projection[3].x -
                       origin.light_view_projection[3].x;
    REQUIRE(shift == Catch::Approx(-2.0F / resolution));

    const auto distant = project({140.0F, -75.0F, 48.0F}).light_view_projection;
    const auto front = distant * glm::vec4{140.0F, -75.0F, 50.0F, 1.0F};
    const auto back = distant * glm::vec4{140.0F, -75.0F, 46.0F, 1.0F};
    REQUIRE(front.z < 1.0F);
    REQUIRE(front.z > back.z);
    REQUIRE(back.z > 0.0F);
    REQUIRE(front.x == Catch::Approx(0.0F).margin(1.0F / resolution));
    REQUIRE(front.y == Catch::Approx(0.0F).margin(1.0F / resolution));
}
