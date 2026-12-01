#include "app/MaterialViewer.hpp"

#include "assets/AssetManager.hpp"
#include "assets/AssetPaths.hpp"
#include "assets/GltfLoader.hpp"
#include "render/Mesh.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

TEST_CASE("Material viewer presets expose PBR inspection defaults",
          "[app][material-viewer]")
{
    const auto presets = lg::material_viewer_presets();

    REQUIRE(presets.size() == 3);
    REQUIRE(presets.front().material.pbr_factors.x == 1.0F);
    REQUIRE(presets.front().material.pbr_factors.y > 0.0F);
    REQUIRE(presets.front().exposure > 0.0F);
}

TEST_CASE("Material viewer scene places sphere cube and glTF model",
          "[app][material-viewer]")
{
    const lg::render::Mesh cube{};
    const lg::render::Mesh sphere{};
    const lg::render::Mesh obj{};
    const lg::render::Mesh gltf{};
    const lg::scene::SceneMeshHandles handles{
        .cube = lg::render::MeshHandle{0, 1},
        .sphere = lg::render::MeshHandle{1, 1},
        .obj_model = lg::render::MeshHandle{2, 1},
        .gltf_model = lg::render::MeshHandle{3, 1},
    };

    const auto scene = lg::create_material_viewer_scene(handles);
    const auto draws = scene.build_draw_packets(
        [&](lg::render::MeshHandle handle) -> const lg::render::Mesh* {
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
        },
        0.0);

    REQUIRE(scene.renderable_count() == 3);
    REQUIRE(scene.directional_light_count() == 1);
    REQUIRE(scene.point_light_count() == 2);
    REQUIRE(draws.size() == 3);
    REQUIRE(draws[0].mesh == &sphere);
    REQUIRE(draws[1].mesh == &cube);
    REQUIRE(draws[2].mesh == &gltf);
}

TEST_CASE(
    "Spacetime showcase scene keeps the default source free of demo meshes",
    "[app][spacetime]")
{
    const lg::scene::SceneMeshHandles handles{
        .cube = lg::render::MeshHandle{0, 1},
        .sphere = lg::render::MeshHandle{1, 1},
        .obj_model = lg::render::MeshHandle{2, 1},
        .gltf_model = lg::render::MeshHandle{3, 1},
    };
    const lg::SpacetimeShowcaseMaterials materials{
        .gold = lg::render::MaterialHandle{4, 1},
        .cyan = lg::render::MaterialHandle{5, 1},
        .magenta = lg::render::MaterialHandle{6, 1},
        .white = lg::render::MaterialHandle{7, 1},
        .black = lg::render::MaterialHandle{8, 1},
    };

    const glm::vec3 black_hole_position{0.0F, 0.0F, -5.2F};
    const auto scene = lg::create_spacetime_showcase_scene(
        handles, materials, black_hole_position);

    REQUIRE(scene.renderable_count() == 0U);
    REQUIRE(scene.directional_light_count() == 1);
    REQUIRE(scene.point_light_count() == 2);
    REQUIRE(black_hole_position.z < -1.0F);
}

TEST_CASE("Material viewer preset manifest is present",
          "[app][material-viewer]")
{
    REQUIRE(
        std::filesystem::is_regular_file(lg::material_viewer_preset_path()));
}

TEST_CASE("MaterialViewer asset paths select Boom Box glTF textures",
          "[app][material-viewer][assets]")
{
    const auto paths = lg::assets::material_viewer_asset_paths();
    const auto expected_gltf =
        lg::assets::asset_path("models/gltf/boombox/BoomBox.gltf");

    REQUIRE(paths.gltf_model.lexically_normal() ==
            expected_gltf.lexically_normal());
    REQUIRE(std::filesystem::is_regular_file(paths.gltf_model));

    const auto scene = lg::assets::load_gltf_scene(paths.gltf_model);
    REQUIRE(!scene.materials.empty());
    const auto& material = scene.materials.front();
    REQUIRE(material.base_color_texture);
    REQUIRE(material.normal_texture);

    const auto base_color_path =
        scene.textures.at(*material.base_color_texture).source_path;
    const auto normal_path =
        scene.textures.at(*material.normal_texture).source_path;

    REQUIRE(base_color_path.filename() == "BoomBox_baseColor.png");
    REQUIRE(normal_path.filename() == "BoomBox_normal.png");
    REQUIRE(std::filesystem::is_regular_file(base_color_path));
    REQUIRE(std::filesystem::is_regular_file(normal_path));
}
