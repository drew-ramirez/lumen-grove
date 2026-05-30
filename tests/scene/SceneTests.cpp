#include "scene/Scene.hpp"

#include "render/Mesh.hpp"
#include "scene/SceneSerializer.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <filesystem>
#include <stdexcept>
#include <string_view>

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
    REQUIRE(scene.renderables()[1].parent == 0U);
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
    });
    const auto child = scene.add(lg::scene::Renderable{
        .name = "child",
        .mesh = meshes.handles.gltf_model,
        .position = {0.0F, 0.5F, 0.0F},
    });
    scene.set_parent(child, parent);

    const auto saved = lg::scene::save_scene_json(scene, meshes.handles);
    const auto loaded = lg::scene::load_scene_json(saved, meshes.handles);

    REQUIRE(loaded.renderable_count() == 2);
    REQUIRE(loaded.renderables()[0].name == "root");
    REQUIRE(loaded.renderables()[1].mesh == meshes.handles.gltf_model);
    REQUIRE(loaded.renderables()[1].parent == 0U);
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

TEST_CASE("Scene JSON fixture is present", "[scene]")
{
    REQUIRE(std::filesystem::is_regular_file(
        std::filesystem::path{LG_SOURCE_DIR} / "data/scenes/test_scene.json"));
}
