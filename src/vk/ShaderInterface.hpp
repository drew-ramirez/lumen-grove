#pragma once

#include <volk.h>

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace lg::vk {

struct ShaderDescriptorBindingSpec {
    std::uint32_t set{0};
    std::uint32_t binding{0};
    VkDescriptorType descriptor_type{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER};
    VkShaderStageFlags stages{0};
    std::string name{};
};

struct ShaderPushConstantSpec {
    VkShaderStageFlags stages{0};
    std::uint32_t size{0};
    std::string name{};
};

struct ShaderVertexInputSpec {
    std::uint32_t location{0};
    VkFormat format{VK_FORMAT_UNDEFINED};
    std::string name{};
};

struct ShaderInterfaceSpec {
    std::string name{};
    std::vector<ShaderDescriptorBindingSpec> descriptors{};
    std::vector<ShaderPushConstantSpec> push_constants{};
    std::vector<ShaderVertexInputSpec> vertex_inputs{};
};

struct ScannedDescriptorBinding {
    std::uint32_t set{0};
    std::uint32_t binding{0};
    VkDescriptorType descriptor_type{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER};
    VkShaderStageFlags stages{0};
    std::string name{};
};

struct ScannedPushConstant {
    VkShaderStageFlags stages{0};
    std::string name{};
};

struct ScannedVertexInput {
    std::uint32_t location{0};
    std::string name{};
};

struct ShaderSourceScan {
    std::filesystem::path source_path{};
    VkShaderStageFlags stage{0};
    std::vector<ScannedDescriptorBinding> descriptors{};
    std::vector<ScannedPushConstant> push_constants{};
    std::vector<ScannedVertexInput> vertex_inputs{};
};

[[nodiscard]] std::string
load_shader_source_with_includes(const std::filesystem::path& path,
                                 const std::filesystem::path& include_root);

[[nodiscard]] ShaderSourceScan
scan_shader_source(const std::filesystem::path& path,
                   VkShaderStageFlags stage,
                   const std::filesystem::path& include_root);

[[nodiscard]] ShaderSourceScan
scan_shader_source_text(std::string_view source, VkShaderStageFlags stage);

[[nodiscard]] std::vector<std::string>
validate_shader_interface(const ShaderInterfaceSpec& spec,
                          std::span<const ShaderSourceScan> scans);

[[nodiscard]] std::vector<std::string>
validate_shader_sources(const ShaderInterfaceSpec& spec,
                        std::span<const std::filesystem::path> sources,
                        const std::filesystem::path& include_root);

void require_shader_sources(const ShaderInterfaceSpec& spec,
                            std::span<const std::filesystem::path> sources,
                            const std::filesystem::path& include_root);

[[nodiscard]] ShaderInterfaceSpec make_textured_mesh_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_basic_mesh_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_shadow_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_skybox_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_tone_map_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_bloom_extract_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_bloom_blur_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_triangle_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_compute_image_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_buffer_update_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_particle_update_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_particle_billboard_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_spatial_hash_reset_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_spatial_hash_build_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_particle_collision_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_boids_update_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_boid_billboard_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_cloth_integrate_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_cloth_constraints_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_cloth_points_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_sdf_preview_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_terrain_heightmap_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_terrain_grid_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_field_update_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_field_brush_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_path_trace_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_atrous_denoise_shader_spec();
[[nodiscard]] ShaderInterfaceSpec make_spacetime_black_hole_shader_spec();

} // namespace lg::vk
