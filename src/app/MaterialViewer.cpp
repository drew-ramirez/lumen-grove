#include "app/MaterialViewer.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <string>
#include <utility>

namespace lg {
namespace {

[[nodiscard]] render::MaterialGpuData
make_material(glm::vec4 base_color,
              float metallic,
              float roughness,
              glm::vec3 emissive = glm::vec3{0.0F})
{
    return render::MaterialGpuData{
        .base_color = base_color,
        .pbr_factors = {metallic,
                        roughness,
                        1.0F,
                        static_cast<float>(render::MaterialDebugMode::lit)},
        .emissive = glm::vec4{emissive, 0.0F},
        .ibl_parameters = {1.0F, 0.35F, 1.0F, 0.0F},
    };
}

const std::array presets{
    MaterialViewerPreset{
        .name = "brushed-gold",
        .material = make_material({1.0F, 0.76F, 0.33F, 1.0F}, 1.0F, 0.32F),
        .light_direction = {-0.35F, -0.85F, -0.4F},
        .exposure = 1.1F,
    },
    MaterialViewerPreset{
        .name = "painted-ceramic",
        .material = make_material({0.82F, 0.18F, 0.12F, 1.0F}, 0.0F, 0.48F),
        .light_direction = {-0.2F, -0.9F, 0.25F},
        .exposure = 1.0F,
    },
    MaterialViewerPreset{
        .name = "emissive-check",
        .material = make_material(
            {0.08F, 0.1F, 0.14F, 1.0F}, 0.0F, 0.65F, {0.15F, 0.45F, 0.95F}),
        .light_direction = {-0.45F, -0.75F, -0.35F},
        .exposure = 0.9F,
    },
};

} // namespace

std::span<const MaterialViewerPreset> material_viewer_presets() noexcept
{
    return presets;
}

std::filesystem::path material_viewer_preset_path()
{
    return std::filesystem::path{LG_SOURCE_DIR} /
           "data/scenes/material_viewer.json";
}

scene::Scene create_material_viewer_scene(const scene::SceneMeshHandles& meshes)
{
    scene::Scene scene{};
    scene.add(scene::Renderable{
        .name = "roughness_reference_sphere",
        .mesh = meshes.sphere,
        .position = {-2.25F, 0.0F, -1.45F},
        .scale = {0.95F, 0.95F, 0.95F},
        .sort_key = 0,
    });
    scene.add(scene::Renderable{
        .name = "edge_response_cube",
        .mesh = meshes.cube,
        .position = {-0.15F, -0.05F, -1.4F},
        .scale = {0.85F, 0.85F, 0.85F},
        .rotation_axis = {0.2F, 1.0F, 0.15F},
        .rotation_speed = static_cast<float>(std::numbers::pi) * 0.08F,
        .sort_key = 1,
    });
    scene.add(scene::Renderable{
        .name = "sample_gltf_model",
        .mesh = meshes.gltf_model,
        .position = {2.25F, -0.08F, -1.35F},
        .scale = {68.0F, 68.0F, 68.0F},
        .rotation_axis = {0.0F, 1.0F, 0.0F},
        .rotation_speed = static_cast<float>(std::numbers::pi) * 0.05F,
        .sort_key = 2,
    });

    scene.add_directional_light(scene::DirectionalLight{
        .direction = presets.front().light_direction,
        .intensity = 1.35F,
        .color = {1.0F, 0.96F, 0.88F},
    });
    scene.add_point_light(scene::PointLight{
        .position = {-1.75F, 0.95F, 0.35F},
        .radius = 3.6F,
        .color = {0.4F, 0.62F, 1.0F},
        .intensity = 1.4F,
    });
    scene.add_point_light(scene::PointLight{
        .position = {1.7F, 0.75F, -2.0F},
        .radius = 2.8F,
        .color = {1.0F, 0.48F, 0.28F},
        .intensity = 1.0F,
    });
    return scene;
}

scene::Scene
create_spacetime_showcase_scene(const scene::SceneMeshHandles& meshes,
                                SpacetimeShowcaseMaterials materials,
                                glm::vec3 black_hole_position)
{
    (void)meshes;
    (void)materials;

    scene::Scene scene{};
    const glm::vec3 black_hole = black_hole_position;

    scene.add_directional_light(scene::DirectionalLight{
        .direction = {-0.18F, -0.72F, -0.66F},
        .intensity = 1.25F,
        .color = {0.92F, 0.97F, 1.0F},
    });
    scene.add_point_light(scene::PointLight{
        .position = black_hole + glm::vec3{-1.2F, 0.9F, 0.45F},
        .radius = 3.6F,
        .color = {0.32F, 0.78F, 1.0F},
        .intensity = 1.5F,
    });
    scene.add_point_light(scene::PointLight{
        .position = black_hole + glm::vec3{1.2F, -0.45F, -0.65F},
        .radius = 3.8F,
        .color = {1.0F, 0.56F, 0.24F},
        .intensity = 1.35F,
    });
    return scene;
}

} // namespace lg
