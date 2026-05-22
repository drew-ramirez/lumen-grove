#pragma once

#include "assets/GltfLoader.hpp"
#include "raytracing/PathTracer.hpp"
#include "render/Materials.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>

namespace lg::rt {

inline constexpr std::uint32_t invalid_gltf_rt_texture{
    std::numeric_limits<std::uint32_t>::max()};

struct GltfRtMeshRecord {
    std::uint32_t primitive_index{0U};
    std::uint32_t material_index{0U};
    std::uint32_t vertex_count{0U};
    std::uint32_t index_count{0U};
    std::uint32_t triangle_count{0U};
    bool opaque_for_blas{true};
};

struct GltfRtMaterialRecord {
    std::string name{};
    render::MaterialGpuData raster_material{};
    PathTraceMaterial path_material{};
    assets::AlphaMode alpha_mode{assets::AlphaMode::opaque};
    float alpha_cutoff{0.5F};
    bool double_sided{false};
    bool opaque_for_blas{true};
    std::uint32_t base_color_texture{invalid_gltf_rt_texture};
    std::uint32_t metallic_roughness_texture{invalid_gltf_rt_texture};
    std::uint32_t normal_texture{invalid_gltf_rt_texture};
    std::uint32_t emissive_texture{invalid_gltf_rt_texture};
};

struct GltfRtInstanceRecord {
    std::uint32_t node_index{0U};
    std::uint32_t primitive_index{0U};
    std::uint32_t blas_index{0U};
    std::uint32_t material_index{0U};
    std::uint32_t object_id{0U};
    glm::mat4 world_from_node{1.0F};
};

struct GltfRtSceneData {
    std::vector<GltfRtMeshRecord> meshes{};
    std::vector<GltfRtMaterialRecord> materials{};
    std::vector<GltfRtInstanceRecord> instances{};
    std::vector<std::string> warnings{};
};

[[nodiscard]] GltfRtSceneData
build_gltf_rt_scene_data(const assets::ImportedScene& scene);

} // namespace lg::rt
