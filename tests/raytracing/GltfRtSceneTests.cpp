#include "raytracing/GltfRtScene.hpp"

#include <algorithm>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace {

[[nodiscard]] lg::render::MeshData make_quad_mesh()
{
    lg::render::MeshData mesh{};
    mesh.vertices.resize(4U);
    mesh.indices = {0U, 1U, 2U, 0U, 2U, 3U};
    return mesh;
}

} // namespace

TEST_CASE("glTF RT adapter maps imported materials to path trace records",
          "[raytracing][gltf]")
{
    lg::assets::ImportedScene scene{};
    scene.materials.push_back(lg::assets::ImportedMaterial{
        .name = "brushed metal",
        .base_color_factor = {0.8F, 0.7F, 0.6F, 1.0F},
        .metallic_factor = 1.0F,
        .roughness_factor = 0.2F,
    });
    scene.materials.push_back(lg::assets::ImportedMaterial{
        .name = "emitter",
        .base_color_factor = {1.0F, 1.0F, 1.0F, 1.0F},
        .metallic_factor = 0.0F,
        .roughness_factor = 0.5F,
        .emissive_factor = {4.0F, 3.0F, 2.0F},
        .alpha_mode = lg::assets::AlphaMode::blend,
        .base_color_texture = 4U,
    });

    const auto data = lg::rt::build_gltf_rt_scene_data(scene);

    REQUIRE(data.materials.size() == 2U);
    REQUIRE(data.materials[0].path_material.type ==
            lg::rt::PathTraceMaterialType::metal);
    REQUIRE(data.materials[0].path_material.albedo.r == Catch::Approx(0.8F));
    REQUIRE(data.materials[0].opaque_for_blas);
    REQUIRE(data.materials[1].path_material.type ==
            lg::rt::PathTraceMaterialType::emissive);
    REQUIRE(data.materials[1].path_material.emission.g == Catch::Approx(3.0F));
    REQUIRE_FALSE(data.materials[1].opaque_for_blas);
    REQUIRE(data.materials[1].base_color_texture == 4U);
    REQUIRE(std::any_of(data.warnings.begin(),
                        data.warnings.end(),
                        [](const std::string& warning) {
                            return warning.find("alpha-blended") !=
                                   std::string::npos;
                        }));
    REQUIRE(std::any_of(data.warnings.begin(),
                        data.warnings.end(),
                        [](const std::string& warning) {
                            return warning.find("texture IDs") !=
                                   std::string::npos;
                        }));
}

TEST_CASE("glTF RT adapter maps primitives and node instances",
          "[raytracing][gltf]")
{
    lg::assets::ImportedScene scene{};
    scene.materials.push_back(lg::assets::ImportedMaterial{
        .name = "matte",
        .metallic_factor = 0.0F,
        .roughness_factor = 0.8F,
    });
    scene.primitives.push_back(lg::assets::ImportedPrimitive{
        .name = "quad",
        .mesh = make_quad_mesh(),
        .material_index = 0U,
    });
    scene.nodes.resize(1U);
    scene.nodes[0].name = "node";
    scene.nodes[0].world_from_node[3].x = 2.0F;
    scene.nodes[0].primitive_indices = {0U};

    const auto data = lg::rt::build_gltf_rt_scene_data(scene);

    REQUIRE(data.meshes.size() == 1U);
    REQUIRE(data.meshes[0].primitive_index == 0U);
    REQUIRE(data.meshes[0].vertex_count == 4U);
    REQUIRE(data.meshes[0].index_count == 6U);
    REQUIRE(data.meshes[0].triangle_count == 2U);
    REQUIRE(data.meshes[0].opaque_for_blas);
    REQUIRE(data.instances.size() == 1U);
    REQUIRE(data.instances[0].node_index == 0U);
    REQUIRE(data.instances[0].primitive_index == 0U);
    REQUIRE(data.instances[0].blas_index == 0U);
    REQUIRE(data.instances[0].material_index == 0U);
    REQUIRE(data.instances[0].object_id == 1U);
    REQUIRE(data.instances[0].world_from_node[3].x == Catch::Approx(2.0F));
}
