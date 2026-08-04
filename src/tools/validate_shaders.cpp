#include "vk/ShaderInterface.hpp"

#include <filesystem>
#include <iostream>
#include <span>
#include <string>
#include <vector>

namespace {

struct ShaderValidationCase {
    lg::vk::ShaderInterfaceSpec spec{};
    std::vector<std::filesystem::path> sources{};
};

[[nodiscard]] std::filesystem::path shader_dir()
{
    return std::filesystem::path{LG_SOURCE_DIR} / "shaders";
}

[[nodiscard]] std::filesystem::path shader_path(const char* relative_path)
{
    return shader_dir() / relative_path;
}

[[nodiscard]] std::vector<ShaderValidationCase> validation_cases()
{
    return {
        ShaderValidationCase{
            .spec = lg::vk::make_triangle_shader_spec(),
            .sources = {shader_path("raster/triangle.vert"),
                        shader_path("raster/triangle.frag")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_basic_mesh_shader_spec(),
            .sources = {shader_path("raster/mesh.vert"),
                        shader_path("raster/mesh.frag")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_textured_mesh_shader_spec(),
            .sources = {shader_path("raster/textured.vert"),
                        shader_path("raster/textured.frag")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_shadow_shader_spec(),
            .sources = {shader_path("raster/shadow_depth.vert")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_skybox_shader_spec(),
            .sources = {shader_path("raster/skybox.vert"),
                        shader_path("raster/skybox.frag")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_tone_map_shader_spec(),
            .sources = {shader_path("post/fullscreen.vert"),
                        shader_path("post/tonemap.frag")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_bloom_extract_shader_spec(),
            .sources = {shader_path("post/fullscreen.vert"),
                        shader_path("post/bright_extract.frag")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_bloom_blur_shader_spec(),
            .sources = {shader_path("post/fullscreen.vert"),
                        shader_path("post/blur.frag")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_compute_image_shader_spec(),
            .sources = {shader_path("compute/first_image.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_buffer_update_shader_spec(),
            .sources = {shader_path("compute/buffer_update.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_particle_update_shader_spec(),
            .sources = {shader_path("compute/particle_update.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_particle_billboard_shader_spec(),
            .sources = {shader_path("raster/particle_billboard.vert"),
                        shader_path("raster/particle_billboard.frag")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_spatial_hash_reset_shader_spec(),
            .sources = {shader_path("compute/spatial_hash_reset.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_spatial_hash_build_shader_spec(),
            .sources = {shader_path("compute/spatial_hash_build.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_particle_collision_shader_spec(),
            .sources = {shader_path("compute/particle_collision.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_boids_update_shader_spec(),
            .sources = {shader_path("compute/boids_update.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_boid_billboard_shader_spec(),
            .sources = {shader_path("raster/boid_billboard.vert"),
                        shader_path("raster/boid_billboard.frag")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_cloth_integrate_shader_spec(),
            .sources = {shader_path("compute/cloth_integrate.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_cloth_constraints_shader_spec(),
            .sources = {shader_path("compute/cloth_constraints.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_cloth_points_shader_spec(),
            .sources = {shader_path("raster/cloth_points.vert"),
                        shader_path("raster/cloth_points.frag")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_sdf_preview_shader_spec(),
            .sources = {shader_path("compute/sdf_preview.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_terrain_heightmap_shader_spec(),
            .sources = {shader_path("compute/terrain_heightmap.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_terrain_grid_shader_spec(),
            .sources = {shader_path("raster/terrain_grid.vert"),
                        shader_path("raster/terrain_grid.frag")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_field_update_shader_spec(),
            .sources = {shader_path("compute/field_update.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_field_brush_shader_spec(),
            .sources = {shader_path("compute/field_brush.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_path_trace_shader_spec(),
            .sources = {shader_path("compute/pathtrace_spheres.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_atrous_denoise_shader_spec(),
            .sources = {shader_path("post/atrous_denoise.comp")},
        },
        ShaderValidationCase{
            .spec = lg::vk::make_spacetime_black_hole_shader_spec(),
            .sources = {shader_path("spacetime/showcase.comp")},
        },
    };
}

} // namespace

int main()
{
    bool ok = true;
    for (const auto& test_case : validation_cases()) {
        const auto diagnostics = lg::vk::validate_shader_sources(
            test_case.spec, test_case.sources, shader_dir());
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
