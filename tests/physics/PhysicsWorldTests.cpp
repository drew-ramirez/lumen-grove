#include "physics/PhysicsWorld.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace {

constexpr double tick_seconds = 1.0 / 60.0;

[[nodiscard]] lg::scene::SceneWorld falling_sphere(bool floor_is_sensor)
{
    using namespace lg::scene;
    SceneWorld scene;
    scene.add(Renderable{
        .name = "floor",
        .position = {0.0F, -0.5F, 0.0F},
        .gameplay = {.physics =
                         PhysicsComponent{
                             .collider = BoxCollider{{8.0F, 0.5F, 8.0F}},
                             .sensor = floor_is_sensor,
                         }},
    });
    const auto ball = scene.add(Renderable{
        .name = "ball",
        .position = {0.0F, 3.0F, 0.0F},
        .gameplay = {.physics =
                         PhysicsComponent{
                             .body_type = PhysicsBodyType::dynamic,
                             .collider = SphereCollider{0.5F},
                         }},
    });
    scene.add(Renderable{
        .name = "child",
        .position = {0.0F, 0.25F, 0.0F},
        .parent = ball,
    });
    return scene;
}

} // namespace

TEST_CASE(
    "Jolt scene bodies collide and render with interpolated child transforms",
    "[physics]")
{
    const auto scene = falling_sphere(false);
    lg::physics::PhysicsWorld physics{scene};
    REQUIRE(physics.body_count() == 2);
    physics.step(scene, tick_seconds, tick_seconds);
    const auto before = physics.transforms(0.0);
    const auto current = physics.transforms(1.0);
    const auto halfway = physics.transforms(0.5);
    REQUIRE(before[1].matrix[3].y == 3.0F);
    REQUIRE(current[1].matrix[3].y < before[1].matrix[3].y);
    REQUIRE(
        halfway[1].matrix[3].y ==
        Catch::Approx(0.5F * (before[1].matrix[3].y + current[1].matrix[3].y)));

    for (int tick = 2; tick <= 180; ++tick) {
        physics.step(scene, tick * tick_seconds, tick_seconds);
    }
    const auto poses = physics.transforms(1.0);
    const auto matrices = scene.world_matrices(180 * tick_seconds, poses);
    REQUIRE(matrices[1][3].y == Catch::Approx(0.5F).margin(0.03F));
    REQUIRE(matrices[2][3].y == Catch::Approx(0.75F).margin(0.04F));
}

TEST_CASE("Jolt sensors do not block dynamic scene bodies", "[physics]")
{
    const auto scene = falling_sphere(true);
    lg::physics::PhysicsWorld physics{scene};
    for (int tick = 1; tick <= 120; ++tick) {
        physics.step(scene, tick * tick_seconds, tick_seconds);
    }
    REQUIRE(physics.transforms(1.0)[1].matrix[3].y < -1.0F);
}
