#include "scene/SceneSerializer.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {

lg::scene::Scene load_entity(std::string_view components)
{
    return lg::scene::load_scene_json(
        R"({"schema":"lumen_grove.scene","version":1,"entities":[{"id":"actor",)" +
            std::string{components} + "}]}",
        {});
}

} // namespace

TEST_CASE("Scene JSON round-trips authored gameplay components",
          "[scene][gameplay]")
{
    const auto authored = load_entity(R"(
        "physics": {
            "bodyType": "dynamic",
            "collider": {"shape": "capsule", "radius": 0.5, "halfHeight": 0.75},
            "mass": 3,
            "friction": 0.25,
            "restitution": 0.5,
            "sensor": true
        },
        "audio": {
            "clip": "audio/\u00e9lan.ogg",
            "gain": 0.75,
            "pitch": 1.25,
            "looping": true,
            "playOnStart": true,
            "spatial": false
        },
        "custom": {
            "quest": {"steps": [0, true, null, {"name": "grove"}]},
            "checkpoint": 18446744073709551615,
            "reset": null
        })");

    const auto copy = lg::scene::load_scene_json(
        lg::scene::save_scene_json(authored, {}), {});
    const auto& components = copy.renderables().front().gameplay;
    REQUIRE(components.physics.has_value());
    const auto& physics = *components.physics;
    REQUIRE(physics.body_type == lg::scene::PhysicsBodyType::dynamic);
    REQUIRE(physics.mass == 3.0F);
    REQUIRE(physics.friction == 0.25F);
    REQUIRE(physics.restitution == 0.5F);
    REQUIRE(physics.sensor);
    REQUIRE(
        std::holds_alternative<lg::scene::CapsuleCollider>(physics.collider));
    const auto& collider =
        std::get<lg::scene::CapsuleCollider>(physics.collider);
    REQUIRE(collider.radius == 0.5F);
    REQUIRE(collider.half_height == 0.75F);

    REQUIRE(components.audio.has_value());
    const auto& audio = *components.audio;
    REQUIRE(audio.clip == std::filesystem::path{u8"audio/\u00e9lan.ogg"});
    REQUIRE(audio.gain == 0.75F);
    REQUIRE(audio.pitch == 1.25F);
    REQUIRE(audio.looping);
    REQUIRE(audio.play_on_start);
    REQUIRE_FALSE(audio.spatial);

    REQUIRE(components.custom.at("quest") ==
            R"({"steps":[0,true,null,{"name":"grove"}]})");
    REQUIRE(components.custom.at("checkpoint") == "18446744073709551615");
    REQUIRE(components.custom.at("reset") == "null");
}

TEST_CASE("Scene JSON distinguishes optional gameplay components and defaults",
          "[scene][gameplay]")
{
    const auto absent = load_entity(R"("name": "Nothing")");
    const auto serialized = lg::scene::save_scene_json(absent, {});
    const auto loaded = lg::scene::load_scene_json(serialized, {});
    const auto& components = loaded.renderables().front().gameplay;
    REQUIRE_FALSE(components.physics);
    REQUIRE_FALSE(components.audio);
    REQUIRE_FALSE(components.switch_control);
    REQUIRE_FALSE(components.door);
    REQUIRE_FALSE(components.scene_exit);
    REQUIRE(components.custom.empty());

    const auto populated = load_entity(R"("physics": {},
                                          "audio": {"clip": "sound/loop.wav"})");
    const auto& defaults = populated.renderables().front().gameplay;
    REQUIRE(defaults.physics.has_value());
    REQUIRE(defaults.physics->body_type ==
            lg::scene::PhysicsBodyType::static_body);
    REQUIRE(std::holds_alternative<lg::scene::BoxCollider>(
        defaults.physics->collider));
    REQUIRE(defaults.physics->mass == 1.0F);
    REQUIRE(defaults.audio.has_value());
    REQUIRE(defaults.audio->gain == 1.0F);
    REQUIRE(defaults.audio->spatial);
    REQUIRE_FALSE(defaults.audio->looping);
}

TEST_CASE("Scene JSON round-trips authored player dimensions and speed",
          "[scene][gameplay]")
{
    const auto scene = load_entity(
        R"("player": {"radius": 0.25, "halfHeight": 0.625, "moveSpeed": 3})");
    const auto copy =
        lg::scene::load_scene_json(lg::scene::save_scene_json(scene, {}), {});
    const auto player = copy.renderables().front().gameplay.player;
    REQUIRE(player);
    REQUIRE(player->collider.radius == 0.25F);
    REQUIRE(player->collider.half_height == 0.625F);
    REQUIRE(player->move_speed == 3.0F);
}

TEST_CASE("Scene JSON rejects malformed gameplay fields", "[scene][gameplay]")
{
    constexpr std::array<std::string_view, 26> malformed{
        R"("physics": null)",
        R"("physics": {"bodyType": "rigid"})",
        R"("physics": {"bodyType": "dynamic", "mass": 0})",
        R"("physics": {"collider": {"shape": "tube"}})",
        R"("physics": {"collider": {"shape": "sphere", "radius": -1}})",
        R"("physics": {"collider": {"halfExtents": [1, 2]}})",
        R"("physics": {"collider": {"halfExtents": [1, 0, 3]}})",
        R"("physics": {"restitution": 1.5})",
        R"("audio": {})",
        R"("audio": {"clip": "clip.wav", "pitch": 0})",
        R"("audio": {"clip": "clip.wav", "gain": "0.5"})",
        R"("audio": {"clip": "clip.wav", "looping": 1})",
        R"("player": null)",
        R"("player": {"moveSpeed": 0})",
        R"("player": {}, "physics": {})",
        R"("custom": [])",
        R"("custom": {"": {}})",
        R"("switch": {})",
        R"("switch": {"door": "unknown"})",
        R"("door": {"openOffset": [0, 2, 0]})",
        R"("physics": {"bodyType": "kinematic", "sensor": true}, "door": {"openOffset": [0, 2, 0]})",
        R"("physics": {"bodyType": "kinematic"}, "door": {"openOffset": [0, 0, 0]})",
        R"("physics": {"bodyType": "kinematic"}, "door": {"openOffset": [0, 2, 0], "openSeconds": 0})",
        R"("physics": {}, "sceneExit": {"scene": "next.lgscene.json"})",
        R"("physics": {"sensor": true}, "sceneExit": {"scene": "rooms/"})",
        R"("physics": {"sensor": true}, "sceneExit": {"scene": "room\u0000copy.lgscene.json"})",
    };
    for (const auto input : malformed) {
        CAPTURE(input);
        REQUIRE_THROWS_AS(load_entity(input), std::runtime_error);
    }
}

TEST_CASE("Scene JSON round-trips switches, doors and scene exits",
          "[scene][gameplay]")
{
    const auto authored = lg::scene::load_scene_json(
        R"({
            "schema": "lumen_grove.scene",
            "version": 1,
            "entities": [
                {"id": "control", "switch": {"door": "north-door"}},
                {"id": "north-door", "physics": {"bodyType": "kinematic"},
                 "door": {"openOffset": [0, 2.5, 0], "openSeconds": 0.75}},
                {"id": "threshold", "physics": {"sensor": true},
                 "sceneExit": {"scene": "rooms/suite \u00e9lan.lgscene.json"}}
            ]
        })",
        {});
    auto reopened = lg::scene::load_scene_json(
        lg::scene::save_scene_json(authored, {}), {});
    const auto entities = reopened.renderables();
    REQUIRE(entities.size() == 3);
    auto* control = reopened.renderable(entities[0].id);
    REQUIRE(control->gameplay.switch_control);
    REQUIRE(control->gameplay.switch_control->door ==
            entities[1].persistent_id);
    REQUIRE(control->gameplay.switch_control->reach == 1.6F);
    REQUIRE(entities[1].gameplay.door);
    REQUIRE(entities[1].gameplay.door->open_offset ==
            glm::vec3(0.0F, 2.5F, 0.0F));
    REQUIRE(entities[1].gameplay.door->open_seconds == 0.75F);
    REQUIRE(entities[2].gameplay.scene_exit);
    REQUIRE(entities[2].gameplay.scene_exit->scene ==
            std::filesystem::path{u8"rooms/suite \u00e9lan.lgscene.json"});

    SECTION("the switch reach must be positive")
    {
        control->gameplay.switch_control->reach = 0.0F;
    }
    SECTION("the switch target must still have a door component")
    {
        control->gameplay.switch_control->door = entities[2].persistent_id;
    }
    REQUIRE_THROWS_AS(lg::scene::save_scene_json(reopened, {}),
                      std::runtime_error);
}

TEST_CASE("Scene JSON validates gameplay components when saving",
          "[scene][gameplay]")
{
    lg::scene::Scene scene{};
    lg::scene::Renderable entity{};
    SECTION("custom components require a complete JSON value")
    {
        entity.gameplay.custom.emplace("quest", "{");
    }
    SECTION("numeric component fields must be finite")
    {
        entity.gameplay.physics.emplace().mass =
            std::numeric_limits<float>::infinity();
    }
    scene.add(std::move(entity));
    REQUIRE_THROWS_AS(lg::scene::save_scene_json(scene, {}),
                      std::runtime_error);
}
