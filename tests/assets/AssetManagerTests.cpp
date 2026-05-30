#include "assets/AssetManager.hpp"

#include "assets/GltfLoader.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <string>

TEST_CASE("Asset handles reject stale generations", "[assets][handles]")
{
    lg::assets::AssetManager assets{};
    const auto first = assets.add_mesh("test mesh", lg::render::Mesh{});

    REQUIRE(assets.is_alive(first));
    assets.destroy(first);
    REQUIRE_FALSE(assets.is_alive(first));

    const auto second =
        assets.add_mesh("test mesh reloaded", lg::render::Mesh{});

    REQUIRE(second.index() == first.index());
    REQUIRE(second.generation() > first.generation());
    REQUIRE(assets.is_alive(second));
    REQUIRE_FALSE(assets.is_alive(first));
}

TEST_CASE("Asset debug snapshot lists renderer resource types",
          "[assets][debug]")
{
    lg::assets::AssetManager assets{};
    (void)assets.add_mesh("Material Sphere", lg::render::Mesh{});
    (void)assets.add_texture("Checker Base Color Texture",
                             lg::render::Texture{});
    (void)assets.add_material("Material Viewer Material",
                              lg::render::MaterialGpuData{});
    (void)assets.add_scene("Material Viewer Scene", lg::scene::Scene{});
    (void)assets.register_pipeline("Mesh Opaque Pipeline");

    const auto snapshot = assets.debug_snapshot();
    const auto has_name = [&snapshot](std::string name) {
        return std::any_of(snapshot.records.begin(),
                           snapshot.records.end(),
                           [&name](const auto& record) {
                               return record.name == name && record.alive;
                           });
    };

    REQUIRE(has_name("Material Sphere"));
    REQUIRE(has_name("Checker Base Color Texture"));
    REQUIRE(has_name("Material Viewer Material"));
    REQUIRE(has_name("Material Viewer Scene"));
    REQUIRE(has_name("Mesh Opaque Pipeline"));
    REQUIRE(assets.live_asset_count() == 5);
    REQUIRE(assets.live_pipeline_count() == 1);
}

TEST_CASE("Asset materials retain texture handle descriptors",
          "[assets][materials]")
{
    lg::assets::AssetManager assets{};
    const auto base_color = assets.add_texture("white", lg::render::Texture{});
    const auto normal = assets.add_texture("normal", lg::render::Texture{});
    const auto handle = assets.add_material(
        "textured material",
        lg::render::MaterialDesc{
            .textures =
                lg::render::MaterialTextureHandles{
                    .base_color = base_color,
                    .normal = normal,
                },
            .alpha_mode = lg::render::MaterialAlphaMode::mask,
            .alpha_cutoff = 0.25F,
            .double_sided = true,
        });

    const auto* material = assets.material_desc(handle);

    REQUIRE(material != nullptr);
    REQUIRE(material->textures.base_color == base_color);
    REQUIRE(material->textures.normal == normal);
    REQUIRE(material->alpha_mode == lg::render::MaterialAlphaMode::mask);
    REQUIRE(material->alpha_cutoff == 0.25F);
    REQUIRE(material->double_sided);
    REQUIRE(assets.material(handle) == &material->gpu_data);
}

TEST_CASE("Asset manager lists live material handles", "[assets][materials]")
{
    lg::assets::AssetManager assets{};
    const auto stale =
        assets.add_material("stale", lg::render::MaterialGpuData{});
    assets.destroy(stale);
    const auto live =
        assets.add_material("live", lg::render::MaterialGpuData{});

    const auto handles = assets.live_material_handles();

    REQUIRE(handles.size() == 1U);
    REQUIRE(handles.front() == live);
}

TEST_CASE("glTF scene planner preserves primitive materials and transforms",
          "[assets][gltf][scene]")
{
    lg::assets::ImportedScene imported{};
    imported.materials.resize(2U);
    imported.primitives.push_back(lg::assets::ImportedPrimitive{
        .name = "body",
        .mesh =
            lg::render::MeshData{
                .vertices =
                    {
                        lg::render::Vertex{.position = {-1.0F, 0.0F, 0.0F}},
                        lg::render::Vertex{.position = {1.0F, 0.0F, 0.0F}},
                        lg::render::Vertex{.position = {0.0F, 2.0F, 0.0F}},
                    },
                .indices = {0U, 1U, 2U},
            },
        .material_index = 1U,
    });
    imported.nodes.resize(1U);
    imported.nodes[0].name = "node";
    imported.nodes[0].world_from_node[3].x = 3.0F;
    imported.nodes[0].primitive_indices = {0U};

    const std::array primitive_meshes{lg::render::MeshHandle{7, 1}};
    const std::array materials{lg::render::MaterialHandle{2, 1},
                               lg::render::MaterialHandle{3, 1}};

    const auto plan = lg::assets::plan_gltf_render_scene(
        imported, primitive_meshes, materials);
    const auto draws = plan.scene.build_draw_packets(
        [](lg::render::MeshHandle) -> const lg::render::Mesh* {
            return nullptr;
        },
        1.0);

    REQUIRE(plan.stats.primitive_count == 1U);
    REQUIRE(plan.stats.material_count == 2U);
    REQUIRE(plan.scene.renderable_count() == 1U);
    REQUIRE(draws.size() == 1U);
    REQUIRE(draws.front().mesh_handle == primitive_meshes.front());
    REQUIRE(draws.front().material_handle == materials.back());
    REQUIRE(draws.front().model[3].x == 3.0F);
    REQUIRE(draws.front().local_bounds_sphere.w > 1.0F);
    REQUIRE(plan.scene.directional_light_count() == 1U);
    REQUIRE(plan.scene.point_light_count() == 2U);
}
