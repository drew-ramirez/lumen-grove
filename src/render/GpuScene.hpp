#pragma once

#include "render/DrawPacket.hpp"
#include "render/Materials.hpp"

#include <cstdint>
#include <span>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace lg::render {

struct TextureSlotIndices {
    std::uint32_t base_color{0};
    std::uint32_t metallic_roughness{0};
    std::uint32_t normal{0};
    std::uint32_t occlusion{0};
};

// Mirrors shaders/common/gpu_scene.glsl. Keep field order and offset tests in
// sync before using this data from storage buffers.
struct alignas(16) GpuInstance {
    glm::mat4 world_from_local{1.0F};
    glm::mat4 previous_world_from_local{1.0F};
    glm::vec4 bounds_sphere{0.0F, 0.0F, 0.0F, 1.0F};
    std::uint32_t mesh_index{0};
    std::uint32_t material_index{0};
    std::uint32_t object_id{0};
    std::uint32_t flags{0};
};

struct alignas(16) GpuMaterial {
    glm::vec4 base_color_factor{1.0F, 1.0F, 1.0F, 1.0F};
    glm::vec4 pbr_factors{0.0F, 0.55F, 1.0F, 0.0F};
    glm::vec4 emissive_factor{0.0F, 0.0F, 0.0F, 0.0F};
    std::uint32_t base_color_texture{0};
    std::uint32_t metallic_roughness_texture{0};
    std::uint32_t normal_texture{0};
    std::uint32_t occlusion_texture{0};
};

static_assert(sizeof(GpuInstance) == 160);
static_assert(sizeof(GpuMaterial) == 64);

struct GpuSceneData {
    std::vector<GpuInstance> instances{};
    std::vector<GpuMaterial> materials{};
};

[[nodiscard]] GpuMaterial make_gpu_material(MaterialGpuData material,
                                            TextureSlotIndices textures = {});
[[nodiscard]] GpuSceneData build_gpu_scene(std::span<const DrawPacket> draws,
                                           MaterialGpuData default_material,
                                           TextureSlotIndices textures = {});

} // namespace lg::render
