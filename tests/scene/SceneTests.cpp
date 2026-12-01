#include "scene/Scene.hpp"

#include "render/Mesh.hpp"
#include "scene/SceneSerializer.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace {

struct TestMeshes {
    lg::render::Mesh cube{};
    lg::render::Mesh sphere{};
    lg::render::Mesh obj{};
    lg::render::Mesh gltf{};
    lg::scene::SceneMeshHandles handles{
        .cube = lg::render::MeshHandle{0, 1},
        .sphere = lg::render::MeshHandle{1, 1},
        .obj_model = lg::render::MeshHandle{2, 1},
        .gltf_model = lg::render::MeshHandle{3, 1},
    };

    [[nodiscard]] const lg::render::Mesh*
    resolve(lg::render::MeshHandle handle) const
    {
        if (handle == handles.cube) {
            return &cube;
        }
        if (handle == handles.sphere) {
            return &sphere;
        }
        if (handle == handles.obj_model) {
            return &obj;
        }
        if (handle == handles.gltf_model) {
            return &gltf;
        }
        return nullptr;
    }
};

} // namespace

TEST_CASE("Demo scene produces deterministic draw packets", "[scene]")
{
    const TestMeshes meshes{};
    auto scene = lg::scene::create_demo_scene(meshes.handles);
    const auto resolver = [&meshes](lg::render::MeshHandle handle) {
        return meshes.resolve(handle);
    };

    const auto first = scene.build_draw_packets(resolver, 0.0);
    const auto second = scene.build_draw_packets(resolver, 0.0);

    REQUIRE(scene.renderable_count() == 10);
    REQUIRE(first.size() == scene.renderable_count());
    REQUIRE(second.size() == first.size());
    for (std::size_t index = 0; index < first.size(); ++index) {
        REQUIRE(first[index].sort_key == second[index].sort_key);
        REQUIRE(first[index].mesh == second[index].mesh);
        REQUIRE(first[index].mesh_handle == second[index].mesh_handle);
    }
}

TEST_CASE("Removing a scene object removes one draw packet", "[scene]")
{
    const TestMeshes meshes{};
    auto scene = lg::scene::create_demo_scene(meshes.handles);
    const auto original_count = scene.renderable_count();

    REQUIRE(scene.remove("simple_pyramid"));

    const auto draws = scene.build_draw_packets(
        [&meshes](lg::render::MeshHandle handle) {
            return meshes.resolve(handle);
        },
        0.0);
    REQUIRE(scene.renderable_count() == original_count - 1U);
    REQUIRE(draws.size() == original_count - 1U);
}

TEST_CASE("Scene draw packets apply parent transforms", "[scene]")
{
    const TestMeshes meshes{};
    lg::scene::Scene scene{};
    const auto parent = scene.add(lg::scene::Renderable{
        .name = "parent",
        .mesh = meshes.handles.cube,
        .position = {2.0F, 0.0F, 0.0F},
        .sort_key = 0,
    });
    const auto child = scene.add(lg::scene::Renderable{
        .name = "child",
        .mesh = meshes.handles.sphere,
        .position = {0.0F, 3.0F, 0.0F},
        .sort_key = 1,
    });
    scene.set_parent(child, parent);

    const auto draws = scene.build_draw_packets(
        [&meshes](lg::render::MeshHandle handle) {
            return meshes.resolve(handle);
        },
        0.0);

    REQUIRE(draws.size() == 2);
    REQUIRE(draws[1].model[3].x == Catch::Approx(2.0F).margin(0.0001F));
    REQUIRE(draws[1].model[3].y == Catch::Approx(3.0F).margin(0.0001F));
    REQUIRE(draws[1].model[3].z == Catch::Approx(0.0F).margin(0.0001F));
}

TEST_CASE("Scene draw packets carry material identity and local bounds",
          "[scene]")
{
    const TestMeshes meshes{};
    const auto material = lg::render::MaterialHandle{4, 1};
    const auto pipeline = lg::render::PipelineHandle{8, 1};
    lg::scene::Scene scene{};
    scene.add(lg::scene::Renderable{
        .name = "materialized",
        .mesh = meshes.handles.cube,
        .material = material,
        .pipeline = pipeline,
        .local_bounds_sphere = {1.0F, 2.0F, 3.0F, 4.0F},
        .sort_key = 0,
    });

    const auto draws = scene.build_draw_packets(
        [&meshes](lg::render::MeshHandle handle) {
            return meshes.resolve(handle);
        },
        0.0);

    REQUIRE(draws.size() == 1);
    REQUIRE(draws.front().material_handle == material);
    REQUIRE(draws.front().pipeline_handle == pipeline);
    REQUIRE(draws.front().local_bounds_sphere.x ==
            Catch::Approx(1.0F).margin(0.0001F));
    REQUIRE(draws.front().local_bounds_sphere.w ==
            Catch::Approx(4.0F).margin(0.0001F));
}

TEST_CASE("Scene draw packets can use fixed imported local matrices", "[scene]")
{
    const TestMeshes meshes{};
    lg::scene::Scene scene{};
    glm::mat4 imported{1.0F};
    imported[3] = glm::vec4{5.0F, 6.0F, 7.0F, 1.0F};
    scene.add(lg::scene::Renderable{
        .name = "imported",
        .mesh = meshes.handles.gltf_model,
        .position = {100.0F, 100.0F, 100.0F},
        .rotation_speed = 10.0F,
        .sort_key = 0,
        .fixed_local_from_parent = imported,
    });

    const auto draws = scene.build_draw_packets(
        [&meshes](lg::render::MeshHandle handle) {
            return meshes.resolve(handle);
        },
        12.0);

    REQUIRE(draws.size() == 1);
    REQUIRE(draws.front().model[3].x == Catch::Approx(5.0F).margin(0.0001F));
    REQUIRE(draws.front().model[3].y == Catch::Approx(6.0F).margin(0.0001F));
    REQUIRE(draws.front().model[3].z == Catch::Approx(7.0F).margin(0.0001F));
}

TEST_CASE("Scene rejects cyclic parent transforms", "[scene]")
{
    lg::scene::Scene scene{};
    const auto parent = scene.add(lg::scene::Renderable{.name = "parent"});
    const auto child = scene.add(lg::scene::Renderable{.name = "child"});

    scene.set_parent(child, parent);

    REQUIRE_THROWS_AS(scene.set_parent(parent, child), std::runtime_error);
}

TEST_CASE("Scene JSON loads mesh references and parent names", "[scene]")
{
    const TestMeshes meshes{};
    const auto scene = lg::scene::load_scene_json(
        R"({
          "objects": [
            { "name": "root", "mesh": "cube", "translation": [1, 0, 0] },
            { "name": "child", "mesh": "sphere", "parent": "root",
              "translation": [0, 2, 0], "scale": [0.5, 0.5, 0.5] }
          ]
        })",
        meshes.handles);

    const auto draws = scene.build_draw_packets(
        [&meshes](lg::render::MeshHandle handle) {
            return meshes.resolve(handle);
        },
        0.0);

    REQUIRE(scene.renderable_count() == 2);
    REQUIRE(scene.renderables()[1].parent == scene.renderables()[0].id);
    REQUIRE(draws[1].mesh == &meshes.sphere);
    REQUIRE(draws[1].model[3].x == Catch::Approx(1.0F).margin(0.0001F));
    REQUIRE(draws[1].model[3].y == Catch::Approx(2.0F).margin(0.0001F));
}

TEST_CASE("Scene JSON round-trips renderable layout", "[scene]")
{
    const TestMeshes meshes{};
    lg::scene::Scene scene{};
    const auto parent = scene.add(lg::scene::Renderable{
        .name = "root",
        .mesh = meshes.handles.cube,
        .position = {1.0F, 2.0F, 3.0F},
        .rotation_speed = 0.75F,
        .sort_key = 12,
    });
    glm::mat4 imported{1.0F};
    imported[3].y = 0.5F;
    const auto child = scene.add(lg::scene::Renderable{
        .name = "child",
        .mesh = meshes.handles.gltf_model,
        .position = {0.0F, 0.5F, 0.0F},
        .fixed_local_from_parent = imported,
    });
    scene.set_parent(child, parent);

    const auto saved = lg::scene::save_scene_json(scene, meshes.handles);
    const auto loaded = lg::scene::load_scene_json(saved, meshes.handles);

    REQUIRE(loaded.renderable_count() == 2);
    REQUIRE(loaded.renderables()[0].name == "root");
    REQUIRE(loaded.renderables()[0].rotation_speed == 0.75F);
    REQUIRE(loaded.renderables()[0].sort_key == 12);
    REQUIRE(loaded.renderables()[1].mesh == meshes.handles.gltf_model);
    REQUIRE(loaded.renderables()[1].parent == loaded.renderables()[0].id);
    REQUIRE(loaded.renderables()[1].fixed_local_from_parent == imported);
}

TEST_CASE("Scene JSON reports bad mesh references", "[scene]")
{
    const TestMeshes meshes{};

    try {
        (void)lg::scene::load_scene_json(
            R"({ "objects": [{ "name": "bad", "mesh": "missing" }] })",
            meshes.handles);
        FAIL("Expected bad scene mesh reference to throw.");
    } catch (const std::runtime_error& error) {
        const std::string_view message{error.what()};
        REQUIRE(message.find("unknown mesh 'missing'") !=
                std::string_view::npos);
    }
}

TEST_CASE("Legacy scene JSON fixture loads with its original hierarchy",
          "[scene]")
{
    const TestMeshes meshes{};
    const auto scene = lg::scene::load_scene_file(
        std::filesystem::path{LG_SOURCE_DIR} / "data/scenes/test_scene.json",
        meshes.handles);
    REQUIRE(scene.renderable_count() == 2);
    REQUIRE(scene.renderables()[0].name == "root_cube");
    REQUIRE(scene.renderables()[1].parent == scene.renderables()[0].id);
}

TEST_CASE("Scene entity slots reject stale parents and preserve live children",
          "[scene]")
{
    lg::scene::SceneWorld scene{};
    const auto removed = scene.add({.name = "removed"});
    const auto child = scene.add({.name = "child", .parent = removed});
    const auto grandchild = scene.add({.name = "grandchild", .parent = child});

    SECTION("Remove by ID")
    {
        REQUIRE(scene.remove(removed));
    }
    SECTION("Remove by name")
    {
        REQUIRE(scene.remove(scene.renderable(removed)->name));
    }
    const auto replacement = scene.add({.name = "replacement"});

    REQUIRE(replacement.index() == removed.index());
    REQUIRE(replacement.generation() != removed.generation());
    REQUIRE(scene.renderable(removed) == nullptr);
    REQUIRE_FALSE(scene.remove(removed));
    REQUIRE_THROWS_AS(scene.set_parent(child, removed), std::runtime_error);
    REQUIRE_THROWS_AS(scene.add({.parent = removed}), std::runtime_error);
    REQUIRE_FALSE(scene.renderable(child)->parent.has_value());
    REQUIRE(scene.renderable(grandchild)->parent == child);

    scene.set_parent(child, replacement);
    REQUIRE_THROWS_AS(scene.set_parent(replacement, grandchild),
                      std::runtime_error);
    scene.set_parent(child, std::nullopt);
    REQUIRE_FALSE(scene.renderable(child)->parent.has_value());
}

TEST_CASE("Scene resolves a deep hierarchy with parents added last", "[scene]")
{
    lg::scene::SceneWorld scene{};
    constexpr std::uint32_t depth = 2048;
    auto child = scene.add({.position = {1.0F, 0.0F, 0.0F}});
    for (std::uint32_t level = 1; level < depth; ++level) {
        const auto parent =
            scene.add({.position = {1.0F, 0.0F, 0.0F}, .sort_key = level});
        scene.set_parent(child, parent);
        child = parent;
    }

    const auto draws = scene.build_draw_packets(
        [](lg::render::MeshHandle) { return nullptr; }, 0.0);
    REQUIRE(draws.size() == depth);
    REQUIRE(draws.front().model[3].x == static_cast<float>(depth));
    REQUIRE(draws.back().model[3].x == 1.0F);
}

TEST_CASE("Scene copies preserve file references and existing saves", "[scene]")
{
    namespace fs = std::filesystem;
    const auto directory =
        fs::temp_directory_path() /
        ("lumen_grove_scene_copy_" +
         std::to_string(
             std::chrono::steady_clock::now().time_since_epoch().count()));
    const auto source = directory / "sample" / "original.lgscene.json";
    const auto copy = directory / "user" / "edited.lgscene.json";
    struct Fixture {
        const fs::path& directory;
        const fs::path& source;
        const fs::path& copy;
        ~Fixture()
        {
            std::error_code ignored;
            for (const auto& path : {copy,
                                     source,
                                     copy.parent_path(),
                                     source.parent_path(),
                                     directory}) {
                fs::remove(path, ignored);
            }
        }
    };
    REQUIRE(fs::create_directory(directory));
    const Fixture fixture{directory, source, copy};
    REQUIRE(fs::create_directory(source.parent_path()));
    REQUIRE(fs::create_directory(copy.parent_path()));
    constexpr auto original = R"({
      "schema": "lumen_grove.scene",
      "version": 1,
      "metadata": {"environment": "assets/sky.hdr"},
      "assets": {
        "meshes": {"wall": {"path": "assets/room.glb", "primitive": 2}},
        "textures": {"tint": "assets/tint.png"},
        "materials": {"paint": {"textures": {"baseColor": "tint"}}}
      },
      "entities": [{
        "id": "wall",
        "mesh": "wall",
        "material": "paint",
        "audio": {"clip": "assets/chime.wav"},
        "physics": {"sensor": true},
        "sceneExit": {"scene": "assets/next.lgscene.json"}
      }],
      "lights": {"point": [{"position": [0, 1, 0]}]}
    })";
    {
        std::ofstream input{source, std::ios::binary};
        input << original;
        input.close();
        REQUIRE(input);
    }
    auto scene = lg::scene::load_scene_file(source, {});
    REQUIRE(scene.point_light_count() == 1);
    scene.point_lights().front().position.y = 2.0F;

    lg::scene::save_scene_copy(scene, {}, source, copy);
    const auto loaded = lg::scene::load_scene_file(copy, {});
    const auto original_asset = [&](const fs::path& relative) {
        return fs::weakly_canonical(source.parent_path() / "assets" / relative);
    };
    const auto copied_asset = [&](const fs::path& relative) {
        return fs::weakly_canonical(copy.parent_path() / relative);
    };
    REQUIRE(copied_asset(loaded.assets().meshes.at("wall").path) ==
            original_asset("room.glb"));
    REQUIRE(loaded.assets().meshes.at("wall").primitive == 2);
    REQUIRE(copied_asset(loaded.assets().textures.at("tint")) ==
            original_asset("tint.png"));
    REQUIRE(loaded.assets().materials.at("paint").base_color_texture == "tint");
    REQUIRE(copied_asset(loaded.metadata().environment) ==
            original_asset("sky.hdr"));
    REQUIRE(loaded.renderable_count() == 1);
    REQUIRE(loaded.renderables().front().gameplay.audio);
    REQUIRE(copied_asset(loaded.renderables().front().gameplay.audio->clip) ==
            original_asset("chime.wav"));
    REQUIRE(loaded.renderables().front().gameplay.scene_exit);
    REQUIRE(
        copied_asset(loaded.renderables().front().gameplay.scene_exit->scene) ==
        original_asset("next.lgscene.json"));
    REQUIRE(loaded.point_light_count() == 1);
    REQUIRE(loaded.point_lights().front().position.y == 2.0F);

    scene.point_lights().front().position.y = 3.0F;
    REQUIRE_THROWS_AS(lg::scene::save_scene_copy(scene, {}, source, source),
                      std::runtime_error);
    REQUIRE_THROWS_AS(lg::scene::save_scene_copy(scene, {}, source, copy),
                      std::runtime_error);
    REQUIRE(lg::scene::load_scene_file(source, {})
                .point_lights()
                .front()
                .position.y == 1.0F);
    REQUIRE(lg::scene::load_scene_file(copy, {})
                .point_lights()
                .front()
                .position.y == 2.0F);
    REQUIRE(std::distance(fs::directory_iterator(copy.parent_path()),
                          fs::directory_iterator{}) == 1);
}

TEST_CASE("Versioned scene JSON preserves IDs, escaped names and orientation",
          "[scene]")
{
    const TestMeshes meshes{};
    constexpr std::string_view name = R"(same "name" with braces })";
    const auto scene = lg::scene::load_scene_json(
        R"({
          "schema": "lumen_grove.scene",
          "version": 1,
          "entities": [
            {"id": "child", "name": "same \"name\" with braces }",
             "mesh": "cube", "parent": "root",
             "transform": {"translation": [1, 0, 0]}},
            {"id": "root", "name": "same \"name\" with braces }",
             "transform": {"rotation": [0, 0, 0.70710678, 0.70710678]}}
          ],
          "lights": {"point": [{"radius": 4.0, "intensity": 2.0}]}
        })",
        meshes.handles);
    const auto saved = lg::scene::save_scene_json(scene, meshes.handles);
    const auto loaded = lg::scene::load_scene_json(saved, meshes.handles);
    const auto nodes = loaded.renderables();

    REQUIRE(nodes.size() == 2);
    REQUIRE(nodes[0].name == name);
    REQUIRE(nodes[1].name == name);
    REQUIRE(nodes[0].persistent_id == "child");
    REQUIRE(nodes[1].persistent_id == "root");
    REQUIRE(nodes[0].parent == nodes[1].id);
    REQUIRE(loaded.point_light_count() == 1);
    REQUIRE(loaded.point_lights().front().radius == 4.0F);
    REQUIRE(loaded.point_lights().front().intensity == 2.0F);
    const auto draws = loaded.build_draw_packets(
        [&meshes](lg::render::MeshHandle handle) {
            return meshes.resolve(handle);
        },
        0.0);
    REQUIRE(draws.front().mesh == &meshes.cube);
    REQUIRE(draws.front().model[3].x == Catch::Approx(0.0F).margin(0.0001F));
    REQUIRE(draws.front().model[3].y == Catch::Approx(1.0F).margin(0.0001F));
}

TEST_CASE("Scene JSON rejects invalid versions and malformed entity fields",
          "[scene]")
{
    const TestMeshes meshes{};
    const auto load = [&meshes](std::string_view json) {
        return lg::scene::load_scene_json(json, meshes.handles);
    };
    REQUIRE_THROWS_AS(
        load(R"({"schema":"lumen_grove.scene","version":2,"entities":[]})"),
        std::runtime_error);
    REQUIRE_THROWS_AS(
        load(R"({"objects":[{"name":"bad","mesh":"cube","scale":[1,"2",3]}]})"),
        std::runtime_error);
    REQUIRE_THROWS_AS(
        load(R"({"schema":"lumen_grove.scene","version":1,"entities":
          [{"id":"duplicate"},{"id":"duplicate"}]})"),
        std::runtime_error);
}

TEST_CASE(
    "Scene JSON preserves authored assets after binding runtime resources",
    "[scene][assets]")
{
    auto scene = lg::scene::load_scene_json(
        R"({
          "schema": "lumen_grove.scene",
          "version": 1,
          "metadata": {"name": "Workshop", "author": "Level team",
                       "environment": "../world/studio.hdr", "exposure": 1.25},
          "assets": {
            "meshes": {"tool": {"path": "../models/caf\u00e9.glb", "primitive": 2}},
            "textures": {"finish": "textures/finish.dds"},
            "materials": {"paint": {"metallic": 0.7, "roughness": 0.3,
                                     "textures": {"baseColor": "finish"}}}
          },
          "entities": [{"id": "tool", "mesh": "tool", "material": "paint",
            "physics": {"bodyType": "dynamic",
                        "collider": {"shape": "sphere", "radius": 0.5}},
            "audio": {"clip": "../audio/tool.ogg", "gain": 0.4},
            "custom": {"interactable": {"actions": ["pickUp", "inspect"]}}
          }]
        })",
        {});
    const auto& entity = scene.renderables().front();
    REQUIRE_FALSE(entity.mesh);
    REQUIRE(entity.gameplay.physics.has_value());
    REQUIRE(entity.gameplay.audio.has_value());
    scene.bind_render_assets(entity.id,
                             lg::render::MeshHandle{20, 2},
                             lg::render::MaterialHandle{30, 4},
                             {0.0F, 0.0F, 0.0F, 1.0F});

    const auto reloaded =
        lg::scene::load_scene_json(lg::scene::save_scene_json(scene, {}), {});
    const auto& restored = reloaded.renderables().front();
    REQUIRE(restored.mesh_asset == "tool");
    REQUIRE(restored.material_asset == "paint");
    REQUIRE_FALSE(restored.mesh);
    REQUIRE(reloaded.assets().meshes.at("tool").path.generic_u8string() ==
            u8"../models/caf\u00e9.glb");
    REQUIRE(reloaded.assets().meshes.at("tool").primitive == 2);
    REQUIRE(reloaded.assets().textures.at("finish") == "textures/finish.dds");
    REQUIRE(reloaded.assets().materials.at("paint").base_color_texture ==
            "finish");
    REQUIRE(reloaded.metadata().name == "Workshop");
    REQUIRE(reloaded.metadata().exposure == 1.25F);
    REQUIRE(restored.gameplay.audio->clip == "../audio/tool.ogg");
    REQUIRE(restored.gameplay.custom == entity.gameplay.custom);
}

TEST_CASE("Scene JSON reports dangling authored asset IDs", "[scene][assets]")
{
    REQUIRE_THROWS_WITH(
        lg::scene::load_scene_json(
            R"({"schema":"lumen_grove.scene","version":1,
                "assets":{"materials":{"paint":{"textures":{"normal":"absent"}}}},
                "entities":[]})",
            {}),
        "Scene material 'paint' references unknown normal texture 'absent'.");
    REQUIRE_THROWS_WITH(lg::scene::load_scene_json(
                            R"({"schema":"lumen_grove.scene","version":1,
                "entities":[{"id":"object","material":"absent"}]})",
                            {}),
                        "Scene references unknown material 'absent'.");
}
