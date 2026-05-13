#include "app/MaterialViewer.hpp"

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

TEST_CASE("Material viewer preset manifest is present",
          "[app][material-viewer]")
{
    REQUIRE(
        std::filesystem::is_regular_file(lg::material_viewer_preset_path()));
}
