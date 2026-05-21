#include "raytracing/GltfRtScene.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

#include <glm/geometric.hpp>

namespace lg::rt {

namespace {

[[nodiscard]] std::uint32_t
optional_texture(const std::optional<std::uint32_t>& texture) noexcept
{
    return texture.value_or(invalid_gltf_rt_texture);
}

[[nodiscard]] bool has_any_texture(const assets::ImportedMaterial& material)
{
    return material.base_color_texture || material.metallic_roughness_texture ||
           material.normal_texture || material.occlusion_texture ||
           material.emissive_texture;
}

[[nodiscard]] bool is_opaque_for_blas(const assets::ImportedMaterial& material)
{
    return material.alpha_mode == assets::AlphaMode::opaque &&
           material.base_color_factor.a >= 1.0F;
}

[[nodiscard]] PathTraceMaterialType
path_material_type(const assets::ImportedMaterial& material)
{
    if (glm::length(material.emissive_factor) > 0.0F) {
        return PathTraceMaterialType::emissive;
    }
    if (material.metallic_factor >= 0.5F) {
        return PathTraceMaterialType::metal;
    }
    return PathTraceMaterialType::diffuse;
}

[[nodiscard]] GltfRtMaterialRecord
make_material_record(const assets::ImportedMaterial& material)
{
    return GltfRtMaterialRecord{
        .name = material.name,
        .raster_material = assets::material_gpu_data(material),
        .path_material =
            PathTraceMaterial{
                .type = path_material_type(material),
                .albedo = glm::vec3{material.base_color_factor},
                .emission = material.emissive_factor,
                .roughness = std::clamp(material.roughness_factor, 0.04F, 1.0F),
                .metallic = std::clamp(material.metallic_factor, 0.0F, 1.0F),
            },
        .alpha_mode = material.alpha_mode,
        .alpha_cutoff = material.alpha_cutoff,
        .double_sided = material.double_sided,
        .opaque_for_blas = is_opaque_for_blas(material),
        .base_color_texture = optional_texture(material.base_color_texture),
        .metallic_roughness_texture =
            optional_texture(material.metallic_roughness_texture),
        .normal_texture = optional_texture(material.normal_texture),
        .emissive_texture = optional_texture(material.emissive_texture),
    };
}

[[nodiscard]] std::uint32_t
valid_material_index(std::size_t material_count,
                     std::uint32_t requested,
                     std::vector<std::string>& warnings)
{
    if (requested < material_count) {
        return requested;
    }
    warnings.push_back("glTF primitive referenced an invalid material index");
    return 0U;
}

} // namespace

GltfRtSceneData build_gltf_rt_scene_data(const assets::ImportedScene& scene)
{
    GltfRtSceneData data{
        .warnings = scene.warnings,
    };

    data.materials.reserve(scene.materials.size());
    for (const auto& material : scene.materials) {
        data.materials.push_back(make_material_record(material));
        if (material.alpha_mode == assets::AlphaMode::blend) {
            data.warnings.push_back(
                "alpha-blended glTF material uses raster fallback sorting");
        }
        if (has_any_texture(material)) {
            data.warnings.push_back(
                "glTF RT material keeps texture IDs; shader sampling is not "
                "wired yet");
        }
    }
    if (data.materials.empty()) {
        data.materials.push_back(
            make_material_record(assets::ImportedMaterial{}));
    }

    data.meshes.reserve(scene.primitives.size());
    for (std::uint32_t primitive_index = 0U;
         primitive_index < scene.primitives.size();
         ++primitive_index) {
        const auto& primitive = scene.primitives[primitive_index];
        const auto material_index = valid_material_index(
            data.materials.size(), primitive.material_index, data.warnings);
        const auto& material = data.materials[material_index];
        data.meshes.push_back(GltfRtMeshRecord{
            .primitive_index = primitive_index,
            .material_index = material_index,
            .vertex_count =
                static_cast<std::uint32_t>(primitive.mesh.vertices.size()),
            .index_count =
                static_cast<std::uint32_t>(primitive.mesh.indices.size()),
            .triangle_count =
                static_cast<std::uint32_t>(primitive.mesh.indices.size() / 3U),
            .opaque_for_blas = material.opaque_for_blas,
        });
    }

    std::uint32_t object_id = 1U;
    for (std::uint32_t node_index = 0U; node_index < scene.nodes.size();
         ++node_index) {
        const auto& node = scene.nodes[node_index];
        for (const auto primitive_index : node.primitive_indices) {
            if (primitive_index >= data.meshes.size()) {
                data.warnings.push_back(
                    "glTF node referenced an invalid primitive index");
                continue;
            }
            const auto& mesh = data.meshes[primitive_index];
            data.instances.push_back(GltfRtInstanceRecord{
                .node_index = node_index,
                .primitive_index = primitive_index,
                .blas_index = primitive_index,
                .material_index = mesh.material_index,
                .object_id = object_id++,
                .world_from_node = node.world_from_node,
            });
        }
    }

    if (data.meshes.empty()) {
        data.warnings.push_back("glTF scene contains no RT mesh primitives");
    }
    if (data.instances.empty()) {
        data.warnings.push_back("glTF scene contains no RT instances");
    }
    return data;
}

} // namespace lg::rt
