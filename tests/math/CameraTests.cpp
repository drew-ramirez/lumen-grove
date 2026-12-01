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

TEST_CASE("Camera projection maps near to one and finite far to zero",
          "[math][camera]")
{
    const lg::Camera camera{};

    const auto projection = lg::camera_projection_matrix(camera, 16.0F / 9.0F);
    const auto near_clip =
        projection * glm::vec4{0.0F, 0.0F, -camera.near_plane, 1.0F};
    const auto far_clip =
        projection * glm::vec4{0.0F, 0.0F, -camera.far_plane, 1.0F};
    const auto middle_clip =
        projection * glm::vec4{0.0F, 0.0F, -2.0F * camera.near_plane, 1.0F};
    const float near_depth = near_clip.z / near_clip.w;
    const float far_depth = far_clip.z / far_clip.w;

    REQUIRE(projection[1][1] > 0.0F);
    REQUIRE(near_depth == Catch::Approx(1.0F).margin(0.0001F));
    REQUIRE(far_depth == Catch::Approx(0.0F).margin(0.0001F));
    REQUIRE(middle_clip.z / middle_clip.w < near_depth);
    REQUIRE(middle_clip.z / middle_clip.w > far_depth);
}

TEST_CASE("Yaw rotates camera forward toward positive X", "[math][camera]")
{
    lg::Camera camera{};
    camera.yaw_radians = glm::half_pi<float>();

    const auto basis = lg::camera_basis(camera);

    REQUIRE(basis.forward.x == Catch::Approx(1.0F).margin(0.0001F));
    REQUIRE(basis.forward.z == Catch::Approx(0.0F).margin(0.0001F));
}

TEST_CASE("Fly camera movement is frame-time scaled", "[math][camera]")
{
    lg::Camera camera{};
    const auto start = camera.position;

    lg::update_fly_camera(camera,
                          lg::CameraControlState{
                              .move_forward = true,
                              .delta_seconds = 0.5F,
                          },
                          lg::CameraController{.move_speed = 4.0F});

    REQUIRE(camera.position.x == Catch::Approx(start.x).margin(0.0001F));
    REQUIRE(camera.position.y == Catch::Approx(start.y).margin(0.0001F));
    REQUIRE(camera.position.z == Catch::Approx(start.z - 2.0F).margin(0.0001F));
}

TEST_CASE("Fly camera mouse look and pitch clamp are applied", "[math][camera]")
{
    lg::Camera camera{};
    constexpr float pitch_limit = 0.25F;

    lg::update_fly_camera(camera,
                          lg::CameraControlState{
                              .look_enabled = true,
                              .mouse_delta_x = 10.0F,
                              .mouse_delta_y = -1000.0F,
                          },
                          lg::CameraController{
                              .move_speed = 1.0F,
                              .mouse_sensitivity = 0.01F,
                              .pitch_limit_radians = pitch_limit,
                          });

    REQUIRE(camera.yaw_radians == Catch::Approx(0.1F).margin(0.0001F));
    REQUIRE(camera.pitch_radians == Catch::Approx(pitch_limit).margin(0.0001F));
}
