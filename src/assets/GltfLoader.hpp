#pragma once

#include "assets/ImageLoader.hpp"
#include "render/Materials.hpp"
#include "render/Mesh.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace lg::assets {

enum class TextureSemantic {
    base_color_srgb,
    metallic_roughness_linear,
    normal_linear,
    occlusion_linear,
    emissive_srgb,
};

enum class AlphaMode {
    opaque,
    mask,
    blend,
};

enum class TextureWrap {
    repeat,
    clamp_to_edge,
    mirrored_repeat,
};

enum class TextureFilter {
    nearest,
    linear,
};

enum class TextureMipFilter {
    none,
    nearest,
    linear,
};

struct ImportedSampler {
    TextureWrap wrap_s{TextureWrap::repeat};
    TextureWrap wrap_t{TextureWrap::repeat};
    TextureFilter min_filter{TextureFilter::linear};
    TextureFilter mag_filter{TextureFilter::linear};
    TextureMipFilter mip_filter{TextureMipFilter::linear};
};

struct ImportedTexture {
    std::filesystem::path source_path{};
    TextureSemantic semantic{TextureSemantic::base_color_srgb};
    ImportedSampler sampler{};
    std::optional<std::uint32_t> embedded_image{};
};

struct ImportedMaterial {
    std::string name{};
    glm::vec4 base_color_factor{1.0F, 1.0F, 1.0F, 1.0F};
    float metallic_factor{1.0F};
    float roughness_factor{1.0F};
    glm::vec3 emissive_factor{0.0F, 0.0F, 0.0F};
    float alpha_cutoff{0.5F};
    AlphaMode alpha_mode{AlphaMode::opaque};
    bool double_sided{false};
    std::optional<std::uint32_t> base_color_texture{};
    std::optional<std::uint32_t> metallic_roughness_texture{};
    std::optional<std::uint32_t> normal_texture{};
    std::optional<std::uint32_t> occlusion_texture{};
    std::optional<std::uint32_t> emissive_texture{};
};

struct ImportedPrimitive {
    std::string name{};
    render::MeshData mesh{};
    std::uint32_t material_index{0};
};

struct ImportedNode {
    std::string name{};
    glm::mat4 local_from_parent{1.0F};
    glm::mat4 world_from_node{1.0F};
    std::vector<std::uint32_t> primitive_indices{};
    std::vector<std::uint32_t> children{};
};

struct ImportedScene {
    std::vector<ImportedMaterial> materials{};
    std::vector<ImportedTexture> textures{};
    std::vector<ImportedPrimitive> primitives{};
    std::vector<ImportedNode> nodes{};
    std::vector<std::uint32_t> root_nodes{};
    std::vector<std::string> warnings{};
    std::vector<ImageData> embedded_images{};
};

[[nodiscard]] ImportedScene load_gltf_scene(const std::filesystem::path& path);
[[nodiscard]] render::MeshData
merge_gltf_primitives(const ImportedScene& scene);
[[nodiscard]] render::MaterialGpuData
material_gpu_data(const ImportedMaterial& material);

} // namespace lg::assets
