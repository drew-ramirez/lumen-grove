#include "render/GpuScene.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>

TEST_CASE("GPU instance layout matches shader storage contract",
          "[render][gpu-scene]")
{
    REQUIRE(sizeof(lg::render::GpuInstance) == 160);
    REQUIRE(offsetof(lg::render::GpuInstance, world_from_local) == 0);
    REQUIRE(offsetof(lg::render::GpuInstance, previous_world_from_local) == 64);
    REQUIRE(offsetof(lg::render::GpuInstance, bounds_sphere) == 128);
    REQUIRE(offsetof(lg::render::GpuInstance, mesh_index) == 144);
    REQUIRE(offsetof(lg::render::GpuInstance, material_index) == 148);
    REQUIRE(offsetof(lg::render::GpuInstance, object_id) == 152);
    REQUIRE(offsetof(lg::render::GpuInstance, flags) == 156);
}

TEST_CASE("GPU material layout matches shader storage contract",
          "[render][gpu-scene]")
{
    REQUIRE(sizeof(lg::render::GpuMaterial) == 64);
    REQUIRE(offsetof(lg::render::GpuMaterial, base_color_factor) == 0);
    REQUIRE(offsetof(lg::render::GpuMaterial, pbr_factors) == 16);
    REQUIRE(offsetof(lg::render::GpuMaterial, emissive_factor) == 32);
    REQUIRE(offsetof(lg::render::GpuMaterial, base_color_texture) == 48);
    REQUIRE(offsetof(lg::render::GpuMaterial, metallic_roughness_texture) ==
            52);
    REQUIRE(offsetof(lg::render::GpuMaterial, normal_texture) == 56);
    REQUIRE(offsetof(lg::render::GpuMaterial, occlusion_texture) == 60);
}

TEST_CASE("GPU scene builder assigns stable object ids", "[render][gpu-scene]")
{
    const std::array draws{
        lg::render::DrawPacket{
            .mesh_handle = lg::render::MeshHandle{5, 1},
            .sort_key = 10,
        },
        lg::render::DrawPacket{
            .mesh_handle = lg::render::MeshHandle{7, 1},
            .sort_key = 20,
        },
    };

    const auto scene =
        lg::render::build_gpu_scene(draws,
                                    lg::render::MaterialGpuData{},
                                    lg::render::TextureSlotIndices{
                                        .base_color = 2,
                                        .normal = 4,
                                    });

    REQUIRE(scene.instances.size() == 2);
    REQUIRE(scene.materials.size() == 1);
    REQUIRE(scene.instances[0].mesh_index == 5);
    REQUIRE(scene.instances[0].object_id == 0);
    REQUIRE(scene.instances[1].mesh_index == 7);
    REQUIRE(scene.instances[1].object_id == 1);
    REQUIRE(scene.materials[0].base_color_texture == 2);
    REQUIRE(scene.materials[0].normal_texture == 4);
}
