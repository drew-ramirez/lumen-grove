#include "gameplay/RoomGameplay.hpp"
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

TEST_CASE("A nearby switch opens its door from the authored local position",
          "[gameplay]")
{
    using namespace lg::scene;
    SceneWorld scene;
    const auto frame = scene.add(Renderable{.position = {8.0F, 1.0F, 0.0F}});
    auto closed = glm::mat4{1.0F};
    closed[3] = {0.0F, 0.25F, 0.0F, 1.0F};
    const auto first = scene.add(Renderable{
        .parent = frame,
        .fixed_local_from_parent = closed,
        .persistent_id = "near-door",
        .gameplay =
            {
                .physics =
                    PhysicsComponent{.body_type = PhysicsBodyType::kinematic},
                .door = DoorComponent{.open_offset = {0.0F, 3.0F, 0.0F},
                                      .open_seconds = 0.5F},
            },
    });
    const auto second = scene.add(Renderable{
        .persistent_id = "far-door",
        .gameplay =
            {
                .physics =
                    PhysicsComponent{.body_type = PhysicsBodyType::kinematic},
                .door = DoorComponent{.open_offset = {0.0F, 3.0F, 0.0F}},
            },
    });
    scene.add(Renderable{
        .position = {9.4F, 1.0F, 0.0F},
        .gameplay = {.switch_control =
                         SwitchComponent{.door = "far-door", .reach = 1.2F}},
    });
    scene.add(Renderable{
        .position = {0.5F, 0.0F, 0.0F},
        .parent = frame,
        .gameplay = {.switch_control = SwitchComponent{.door = "near-door"}},
    });

    lg::gameplay::RoomGameplay gameplay{scene};
    const auto first_y = [&] {
        return (*scene.renderable(first)->fixed_local_from_parent)[3].y;
    };
    const glm::vec3 out_of_range{4.0F, 1.0F, 0.0F};
    REQUIRE_FALSE(gameplay.nearby_switch(scene, 0.0, std::nullopt));
    REQUIRE_FALSE(gameplay.nearby_switch(scene, 0.0, out_of_range));
    gameplay.prepare_tick(scene, 0.125, 0.125, out_of_range, true);
    REQUIRE(first_y() == 0.25F);

    const glm::vec3 between_switches{8.7F, 1.0F, 0.0F};
    REQUIRE(gameplay.nearby_switch(scene, 0.125, between_switches));
    gameplay.prepare_tick(scene, 0.25, 0.125, between_switches, true);
    REQUIRE(first_y() > 0.25F);
    REQUIRE(first_y() < 3.25F);
    REQUIRE(scene.renderable(second)->position.y == 0.0F);

    const glm::vec3 near_first_only{8.0F, 1.0F, 0.0F};
    REQUIRE_FALSE(gameplay.nearby_switch(scene, 0.25, near_first_only));
    gameplay.prepare_tick(scene, 0.50, 0.25, near_first_only, false);
    gameplay.prepare_tick(scene, 0.75, 0.25, near_first_only, true);
    REQUIRE(first_y() == 3.25F);
    gameplay.prepare_tick(scene, 1.0, 0.25, near_first_only, true);
    REQUIRE(first_y() == 3.25F);
    REQUIRE(scene.world_matrices(1.0)[1][3].y == 4.25F);
}

TEST_CASE("A moving door clears the player path to a scene exit", "[gameplay]")
{
    using namespace lg::scene;
    SceneWorld scene;
    scene.add(Renderable{
        .position = {0.0F, -0.5F, 0.0F},
        .gameplay = {.physics =
                         PhysicsComponent{
                             .collider = BoxCollider{{10.0F, 0.5F, 3.0F}}}},
    });
    scene.add(Renderable{
        .position = {1.5F, 1.25F, 0.0F},
        .persistent_id = "door",
        .gameplay =
            {
                .physics =
                    PhysicsComponent{
                        .body_type = PhysicsBodyType::kinematic,
                        .collider = BoxCollider{{0.25F, 1.25F, 2.0F}},
                    },
                .door = DoorComponent{.open_offset = {0.0F, 3.0F, 0.0F}},
            },
    });
    scene.add(Renderable{
        .position = {0.5F, 1.0F, 0.0F},
        .gameplay = {.switch_control = SwitchComponent{.door = "door"}},
    });
    const auto exit = scene.add(Renderable{
        .position = {3.5F, 1.0F, 0.0F},
        .gameplay =
            {
                .physics =
                    PhysicsComponent{
                        .collider = BoxCollider{{0.55F, 1.0F, 1.0F}},
                        .sensor = true,
                    },
                .scene_exit = SceneExitComponent{.scene = "next.lgscene.json"},
            },
    });
    scene.add(Renderable{
        .position = {-2.0F, 0.92F, 0.0F},
        .gameplay = {.player = PlayerComponent{}},
    });
    lg::gameplay::RoomGameplay gameplay{scene};
    lg::physics::PhysicsWorld physics{scene};
    double elapsed = 0.0;
    int exit_entries = 0;
    const auto step = [&](glm::vec2 movement = {}, bool interact = false) {
        elapsed += tick_seconds;
        gameplay.prepare_tick(
            scene, elapsed, tick_seconds, physics.player_position(), interact);
        physics.step(scene, elapsed, tick_seconds, movement);
        if (const auto next =
                gameplay.entered_exit(scene, physics.entered_triggers())) {
            REQUIRE(*next == "next.lgscene.json");
            REQUIRE(physics.entered_triggers().size() == 1);
            REQUIRE(physics.entered_triggers().front() == exit);
            ++exit_entries;
        }
    };

    for (int tick = 0; tick < 75; ++tick) {
        step({1.0F, 0.0F});
    }
    REQUIRE(exit_entries == 0);
    REQUIRE(physics.player_position()->x == Catch::Approx(0.88F).margin(0.05F));
    REQUIRE(gameplay.nearby_switch(scene, elapsed, physics.player_position()));
    step({}, true);
    for (int tick = 0; tick < 32; ++tick) {
        step();
    }
    for (int tick = 0; tick < 35; ++tick) {
        step({1.0F, 0.0F});
    }
    REQUIRE(physics.player_position()->x > 3.1F);
    REQUIRE(exit_entries == 1);
    step();
    REQUIRE(physics.entered_triggers().empty());
    REQUIRE(exit_entries == 1);
}

TEST_CASE("A switch must reference a real door", "[gameplay]")
{
    using namespace lg::scene;
    SceneWorld scene;
    scene.add(Renderable{.persistent_id = "crate"});
    scene.add(Renderable{
        .name = "Switch",
        .gameplay = {.switch_control = SwitchComponent{.door = "crate"}},
    });
    REQUIRE_THROWS_AS(lg::gameplay::RoomGameplay{scene}, std::runtime_error);
}
