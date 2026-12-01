#include "render/Camera.hpp"
#include "render/LightGizmos.hpp"

#include <catch2/catch_test_macros.hpp>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>

TEST_CASE("World projection maps clip center to screen center",
          "[render][gizmos]")
{
    const auto projected = lg::render::project_world_to_screen(
        {0.0F, 0.0F, 0.5F}, glm::mat4{1.0F}, VkExtent2D{800, 600});

    REQUIRE(projected.visible);
    REQUIRE(projected.screen.x == 400.0F);
    REQUIRE(projected.screen.y == 300.0F);
    REQUIRE(projected.depth == 0.5F);
}

TEST_CASE("World projection reports offscreen points", "[render][gizmos]")
{
    const auto projected = lg::render::project_world_to_screen(
        {2.0F, 0.0F, 0.5F}, glm::mat4{1.0F}, VkExtent2D{800, 600});

    REQUIRE_FALSE(projected.visible);
    REQUIRE(projected.screen.x > 800.0F);
}

TEST_CASE("World projection maps positive NDC Y toward top of screen",
          "[render][gizmos]")
{
    const auto projected = lg::render::project_world_to_screen(
        {0.0F, 1.0F, 0.5F}, glm::mat4{1.0F}, VkExtent2D{800, 600});

    REQUIRE(projected.visible);
    REQUIRE(projected.screen.y == 0.0F);
}

TEST_CASE("Directional gizmo anchor is opposite the light ray direction",
          "[render][gizmos]")
{
    const auto anchor =
        lg::render::directional_gizmo_anchor({0.0F, -2.0F, 0.0F});

    REQUIRE(anchor.y > 0.0F);
    REQUIRE(glm::length(anchor) == 2.0F);
}

TEST_CASE("Gizmo projects world up and reports reversed depth",
          "[render][gizmos]")
{
    const lg::Camera camera{.position = {0.0F, 0.0F, 0.0F}};
    const auto view_projection =
        lg::camera_gpu_data(camera, 1.0F).view_projection;
    const VkExtent2D extent{600, 600};
    const auto above = lg::render::project_world_to_screen(
        {0.0F, 0.5F, -2.0F}, view_projection, extent);
    const auto below = lg::render::project_world_to_screen(
        {0.0F, -0.5F, -4.0F}, view_projection, extent);

    REQUIRE(above.visible);
    REQUIRE(below.visible);
    REQUIRE(above.screen.y < 300.0F);
    REQUIRE(below.screen.y > 300.0F);
    REQUIRE(above.depth > below.depth);
}
