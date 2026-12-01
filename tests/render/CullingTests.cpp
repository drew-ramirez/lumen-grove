#include "render/Camera.hpp"
#include "render/Culling.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>

#include <glm/ext/matrix_transform.hpp>

TEST_CASE("Frustum culling accepts sphere inside identity clip volume",
          "[render][culling]")
{
    const auto frustum =
        lg::render::frustum_from_view_projection(glm::mat4{1.0F});

    REQUIRE(lg::render::intersects(
        frustum, lg::render::SphereBounds{.center = {0.0F, 0.0F, 0.5F}}));
    REQUIRE_FALSE(lg::render::intersects(
        frustum, lg::render::SphereBounds{.center = {3.0F, 0.0F, 0.5F}}));
}

TEST_CASE("World sphere bounds include transform scale", "[render][culling]")
{
    const auto transform =
        glm::scale(glm::translate(glm::mat4{1.0F}, {1.0F, 2.0F, 3.0F}),
                   {2.0F, 3.0F, 4.0F});

    const auto bounds = lg::render::transform_bounds(
        lg::render::SphereBounds{.center = {0.5F, 0.0F, 0.0F}, .radius = 2.0F},
        transform);

    REQUIRE(bounds.center.x == Catch::Approx(2.0F).margin(0.0001F));
    REQUIRE(bounds.center.y == Catch::Approx(2.0F).margin(0.0001F));
    REQUIRE(bounds.center.z == Catch::Approx(3.0F).margin(0.0001F));
    REQUIRE(bounds.radius == Catch::Approx(8.0F).margin(0.0001F));
}

TEST_CASE("Reversed depth keeps camera near and far frustum bounds",
          "[render][culling]")
{
    const lg::Camera camera{
        .position = {0.0F, 0.0F, 0.0F},
        .near_plane = 0.5F,
        .far_plane = 10000.0F,
    };
    const auto frustum = lg::render::frustum_from_view_projection(
        lg::camera_gpu_data(camera, 1.0F).view_projection);

    REQUIRE(lg::render::intersects(
        frustum, {.center = {0.0F, 0.0F, -2.0F}, .radius = 0.0F}));
    REQUIRE(lg::render::intersects(
        frustum, {.center = {0.0F, 0.0F, -9000.0F}, .radius = 0.0F}));
    REQUIRE_FALSE(lg::render::intersects(
        frustum, {.center = {0.0F, 0.0F, -0.25F}, .radius = 0.0F}));
    REQUIRE_FALSE(lg::render::intersects(
        frustum, {.center = {0.0F, 0.0F, -11000.0F}, .radius = 0.0F}));
}

TEST_CASE("CPU culling filters draw packets outside the frustum",
          "[render][culling]")
{
    const auto frustum =
        lg::render::frustum_from_view_projection(glm::mat4{1.0F});
    const std::array draws{
        lg::render::DrawPacket{
            .model = glm::translate(glm::mat4{1.0F}, {0.0F, 0.0F, 0.5F}),
            .sort_key = 1,
        },
        lg::render::DrawPacket{
            .model = glm::translate(glm::mat4{1.0F}, {4.0F, 0.0F, 0.5F}),
            .sort_key = 2,
        },
    };

    const auto visible = lg::render::cull_draw_packets(draws, frustum);

    REQUIRE(visible.size() == 1);
    REQUIRE(visible.front().sort_key == 1);
}
