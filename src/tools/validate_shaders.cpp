#include "assets/AssetPaths.hpp"
#include "vk/ShaderInterface.hpp"

#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

struct ShaderValidationCase {
    lg::vk::ShaderInterfaceSpec spec{};
    std::vector<std::filesystem::path> modules{};
};

using lg::assets::shader_path;

[[nodiscard]] std::vector<ShaderValidationCase> validation_cases()
{
    return {
        ShaderValidationCase{
            .spec = lg::vk::make_triangle_shader_spec(),
            .modules = {shader_path("raster/triangle.vert.spv"),
                        shader_path("raster/triangle.frag.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_basic_mesh_shader_spec(),
            .modules = {shader_path("raster/mesh.vert.spv"),
                        shader_path("raster/mesh.frag.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_textured_mesh_shader_spec(),
            .modules = {shader_path("raster/textured.vert.spv"),
                        shader_path("raster/textured.frag.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_shadow_shader_spec(),
            .modules = {shader_path("raster/shadow_depth.vert.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_skybox_shader_spec(),
            .modules = {shader_path("raster/skybox.vert.spv"),
                        shader_path("raster/skybox.frag.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_tone_map_shader_spec(),
            .modules = {shader_path("post/fullscreen.vert.spv"),
                        shader_path("post/tonemap.frag.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_bloom_extract_shader_spec(),
            .modules = {shader_path("post/fullscreen.vert.spv"),
                        shader_path("post/bright_extract.frag.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_bloom_blur_shader_spec(),
            .modules = {shader_path("post/fullscreen.vert.spv"),
                        shader_path("post/blur.frag.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_compute_image_shader_spec(),
            .modules = {shader_path("compute/first_image.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_buffer_update_shader_spec(),
            .modules = {shader_path("compute/buffer_update.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_particle_update_shader_spec(),
            .modules = {shader_path("compute/particle_update.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_particle_billboard_shader_spec(),
            .modules = {shader_path("raster/particle_billboard.vert.spv"),
                        shader_path("raster/particle_billboard.frag.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_spatial_hash_reset_shader_spec(),
            .modules = {shader_path("compute/spatial_hash_reset.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_spatial_hash_build_shader_spec(),
            .modules = {shader_path("compute/spatial_hash_build.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_particle_collision_shader_spec(),
            .modules = {shader_path("compute/particle_collision.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_boids_update_shader_spec(),
            .modules = {shader_path("compute/boids_update.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_boid_billboard_shader_spec(),
            .modules = {shader_path("raster/boid_billboard.vert.spv"),
                        shader_path("raster/boid_billboard.frag.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_cloth_integrate_shader_spec(),
            .modules = {shader_path("compute/cloth_integrate.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_cloth_constraints_shader_spec(),
            .modules = {shader_path("compute/cloth_constraints.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_cloth_points_shader_spec(),
            .modules = {shader_path("raster/cloth_points.vert.spv"),
                        shader_path("raster/cloth_points.frag.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_sdf_preview_shader_spec(),
            .modules = {shader_path("compute/sdf_preview.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_terrain_heightmap_shader_spec(),
            .modules = {shader_path("compute/terrain_heightmap.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_terrain_grid_shader_spec(),
            .modules = {shader_path("raster/terrain_grid.vert.spv"),
                        shader_path("raster/terrain_grid.frag.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_field_update_shader_spec(),
            .modules = {shader_path("compute/field_update.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_field_brush_shader_spec(),
            .modules = {shader_path("compute/field_brush.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_path_trace_shader_spec(),
            .modules = {shader_path("compute/pathtrace_spheres.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_atrous_denoise_shader_spec(),
            .modules = {shader_path("post/atrous_denoise.comp.spv")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_spacetime_black_hole_shader_spec(),
            .modules = {shader_path("spacetime/showcase.comp.spv")},
        },
    };
}

} // namespace

int main()
{
    bool ok = true;
    for (const auto& test_case : validation_cases()) {
        const auto diagnostics =
            lg::vk::validate_shader_modules(test_case.spec, test_case.modules);
        for (const auto& diagnostic : diagnostics) {
            ok = false;
            std::cerr << diagnostic << '\n';
        }
    }

    if (!ok) {
        return 1;
    }

    std::cout << "Shader interfaces validated\n";
    return 0;
}
