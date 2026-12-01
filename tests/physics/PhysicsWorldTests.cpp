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

TEST_CASE("Player crosses a trigger and stops at a solid wall", "[physics]")
{
    using namespace lg::scene;
    SceneWorld scene;
    scene.add(Renderable{
        .name = "floor",
        .position = {0.0F, -0.5F, 0.0F},
        .gameplay = {.physics =
                         PhysicsComponent{
                             .collider = BoxCollider{{10.0F, 0.5F, 10.0F}},
                         }},
    });
    scene.add(Renderable{
        .name = "wall",
        .position = {4.5F, 2.0F, 0.0F},
        .gameplay = {.physics =
                         PhysicsComponent{
                             .collider = BoxCollider{{0.25F, 2.0F, 10.0F}},
                         }},
    });
    const auto trigger = scene.add(Renderable{
        .name = "trigger",
        .position = {2.0F, 1.0F, 0.0F},
        .gameplay = {.physics =
                         PhysicsComponent{
                             .collider = BoxCollider{{0.5F, 1.0F, 0.5F}},
                             .sensor = true,
                         }},
    });
    const auto player = scene.add(Renderable{
        .name = "player",
        .position = {0.0F, 2.0F, 0.0F},
        .gameplay = {.player = PlayerComponent{}},
    });
    scene.add(Renderable{
        .name = "player child",
        .position = {0.0F, 0.25F, 0.0F},
        .parent = player,
    });

    lg::physics::PhysicsWorld physics{scene};
    double elapsed = 0.0;
    const auto step = [&](glm::vec2 movement = {}) {
        elapsed += tick_seconds;
        physics.step(scene, elapsed, tick_seconds, movement);
    };

    REQUIRE(physics.player_position());
    REQUIRE(physics.player_position()->y == 2.0F);
    for (int tick = 0; tick < 60; ++tick) {
        step();
        REQUIRE(physics.entered_triggers().empty());
    }
    REQUIRE(physics.player_position()->y == Catch::Approx(0.87F).margin(0.03F));

    const auto before = *physics.player_position();
    step({1.0F, 0.0F});
    const auto after = *physics.player_position();
    REQUIRE(after.x == Catch::Approx(before.x + 4.0F / 60.0F).margin(0.002F));
    const auto matrices =
        scene.world_matrices(elapsed, physics.transforms(0.5));
    REQUIRE(matrices[3][3].x == Catch::Approx((before.x + after.x) / 2.0F));
    REQUIRE(matrices[4][3].x == Catch::Approx(matrices[3][3].x));
    REQUIRE(matrices[4][3].y == Catch::Approx(matrices[3][3].y + 0.25F));

    const auto walk = [&](float direction, int ticks) {
        int entries = 0;
        for (int tick = 0; tick < ticks; ++tick) {
            step({direction, 0.0F});
            for (const auto entered : physics.entered_triggers()) {
                REQUIRE(entered == trigger);
                ++entries;
            }
        }
        return entries;
    };
    REQUIRE(walk(1.0F, 100) == 1);
    REQUIRE(physics.player_position()->x == Catch::Approx(3.88F).margin(0.04F));

    REQUIRE(walk(-1.0F, 60) == 1);
    REQUIRE(physics.player_position()->x < 0.0F);
    REQUIRE(physics.entered_triggers().empty());
}

TEST_CASE("A sensor below the player reports overlap without supporting them",
          "[physics]")
{
    using namespace lg::scene;
    SceneWorld scene;
    const auto trigger = scene.add(Renderable{
        .name = "sensor floor",
        .gameplay = {.physics =
                         PhysicsComponent{
                             .collider = BoxCollider{{5.0F, 0.5F, 5.0F}},
                             .sensor = true,
                         }},
    });
    scene.add(Renderable{
        .name = "player",
        .position = {0.0F, 2.0F, 0.0F},
        .gameplay = {.player = PlayerComponent{}},
    });
    lg::physics::PhysicsWorld physics{scene};

    int entries = 0;
    for (int tick = 1; tick <= 90; ++tick) {
        physics.step(scene, tick * tick_seconds, tick_seconds);
        for (const auto entered : physics.entered_triggers()) {
            REQUIRE(entered == trigger);
            ++entries;
        }
    }
    REQUIRE(entries == 1);
    REQUIRE(physics.player_position()->y < -5.0F);
    REQUIRE(physics.entered_triggers().empty());
}

TEST_CASE("Player diagonal input is normalized in a scene without bodies",
          "[physics]")
{
    using namespace lg::scene;
    SceneWorld scene;
    scene.add(Renderable{
        .name = "player",
        .gameplay = {.player = PlayerComponent{}},
    });
    lg::physics::PhysicsWorld physics{scene};

    physics.step(scene, tick_seconds, tick_seconds, {1.0F, 1.0F});
    REQUIRE(physics.body_count() == 0);
    const auto position = *physics.player_position();
    REQUIRE(position.x == Catch::Approx(4.0F / (60.0F * 1.41421356237F)));
    REQUIRE(position.z == Catch::Approx(position.x));
    REQUIRE(position.y < 0.0F);
}
