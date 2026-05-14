#include "render/GpuScene.hpp"

#include "render/Handle.hpp"

#include <cstddef>

namespace lg::render {

GpuMaterial make_gpu_material(MaterialGpuData material,
                              TextureSlotIndices textures)
{
    return GpuMaterial{
        .base_color_factor = material.base_color,
        .pbr_factors = material.pbr_factors,
        .emissive_factor = material.emissive,
        .base_color_texture = textures.base_color,
        .metallic_roughness_texture = textures.metallic_roughness,
        .normal_texture = textures.normal,
        .occlusion_texture = textures.occlusion,
    };
}

GpuSceneData build_gpu_scene(std::span<const DrawPacket> draws,
                             MaterialGpuData default_material,
                             TextureSlotIndices textures)
{
    GpuSceneData scene{};
    scene.materials.push_back(make_gpu_material(default_material, textures));
    scene.instances.reserve(draws.size());

    for (std::size_t index = 0; index < draws.size(); ++index) {
        const auto& draw = draws[index];
        scene.instances.push_back(GpuInstance{
            .world_from_local = draw.model,
            .previous_world_from_local = draw.model,
            .bounds_sphere = {0.0F, 0.0F, 0.0F, 1.0F},
            .mesh_index = draw.mesh_handle.is_valid() ? draw.mesh_handle.index()
                                                      : invalid_handle_index,
            .material_index = 0,
            .object_id = static_cast<std::uint32_t>(index),
            .flags = 0,
        });
    }

    return scene;
}

} // namespace lg::render
