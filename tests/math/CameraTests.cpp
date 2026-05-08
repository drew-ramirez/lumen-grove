#include "render/Camera.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <glm/gtc/constants.hpp>
#include <glm/vec4.hpp>

TEST_CASE("Default camera basis uses right-handed -Z forward convention",
          "[math][camera]")
{
    const lg::Camera camera{};

    const auto basis = lg::camera_basis(camera);

    REQUIRE(basis.forward.x == Catch::Approx(0.0F).margin(0.0001F));
    REQUIRE(basis.forward.y == Catch::Approx(0.0F).margin(0.0001F));
    REQUIRE(basis.forward.z == Catch::Approx(-1.0F).margin(0.0001F));
    REQUIRE(basis.right.x == Catch::Approx(1.0F).margin(0.0001F));
    REQUIRE(basis.up.y == Catch::Approx(1.0F).margin(0.0001F));
}

TEST_CASE("Camera projection uses Vulkan clip-space Y correction",
          "[math][camera]")
{
    const lg::Camera camera{};

    const auto projection = lg::camera_projection_matrix(camera, 16.0F / 9.0F);
    const auto near_clip =
        projection * glm::vec4{0.0F, 0.0F, -camera.near_plane, 1.0F};
    const auto far_clip =
        projection * glm::vec4{0.0F, 0.0F, -camera.far_plane, 1.0F};
    const float near_depth = near_clip.z / near_clip.w;
    const float far_depth = far_clip.z / far_clip.w;

    REQUIRE(projection[1][1] < 0.0F);
    REQUIRE(near_depth == Catch::Approx(0.0F).margin(0.0001F));
    REQUIRE(far_depth == Catch::Approx(1.0F).margin(0.0001F));
}

TEST_CASE("Yaw rotates camera forward toward positive X", "[math][camera]")
{
    lg::Camera camera{};
    camera.yaw_radians = glm::half_pi<float>();

    const auto basis = lg::camera_basis(camera);

    REQUIRE(basis.forward.x == Catch::Approx(1.0F).margin(0.0001F));
    REQUIRE(basis.forward.z == Catch::Approx(0.0F).margin(0.0001F));
}
